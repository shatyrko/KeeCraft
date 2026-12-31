/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *  Copyright (C) 2026 Oleksiy Shatyrko
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 or (at your option)
 *  version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// refraction() is adapted from the liquid glass effect of Umbriel (MIT), see share/umbriel/LICENSE-liquid-glass.txt

#include "Glass.h"

#include "core/Config.h"
#include "gui2/CloseButton.h"
#include "gui2/EntryIconButton.h"
#include "gui2/LockButton.h"
#include "gui2/ModernTheme.h"
#include "gui2/Padlock.h"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPlatformSurfaceEvent>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QStyle>
#include <QTreeView>
#include <QWindow>

#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#ifdef KPXC_GLASS
#include "ext-background-effect-v1.h"
#include <qpa/qplatformwindow_p.h>
#include <wayland-client.h>
#endif

namespace
{
    bool s_wanted = false;

#ifdef KPXC_GLASS
    using WaylandWindow = QNativeInterface::Private::QWaylandWindow;

    struct Compositor
    {
        wl_compositor* regions = nullptr;
        ext_background_effect_manager_v1* effects = nullptr;
        bool blurs = false;

        static Compositor& get()
        {
            static Compositor compositor;
            return compositor;
        }

    private:
        Compositor()
        {
            auto* wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
            if (!wayland) {
                return;
            }
            regions = wayland->compositor();
            wl_display* display = wayland->display();
            // A queue of its own: waiting for the answer must not run the events of Qt
            wl_event_queue* queue = wl_display_create_queue(display);
            auto* wrapper = static_cast<wl_display*>(wl_proxy_create_wrapper(display));
            wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper), queue);
            wl_registry* registry = wl_display_get_registry(wrapper);
            wl_proxy_wrapper_destroy(wrapper);
            static const wl_registry_listener onGlobal = {
                [](void* data, wl_registry* from, uint32_t name, const char* interface, uint32_t) {
                    auto* self = static_cast<Compositor*>(data);
                    if (std::strcmp(interface, ext_background_effect_manager_v1_interface.name) != 0) {
                        return;
                    }
                    self->effects = static_cast<ext_background_effect_manager_v1*>(
                        wl_registry_bind(from, name, &ext_background_effect_manager_v1_interface, 1));
                    static const ext_background_effect_manager_v1_listener onAbilities = {
                        [](void* self, ext_background_effect_manager_v1*, uint32_t flags) {
                            static_cast<Compositor*>(self)->blurs =
                                flags & EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR;
                        }};
                    ext_background_effect_manager_v1_add_listener(self->effects, &onAbilities, self);
                },
                [](void*, wl_registry*, uint32_t) {}};
            wl_registry_add_listener(registry, &onGlobal, this);
            wl_display_roundtrip_queue(display, queue);
            wl_display_roundtrip_queue(display, queue);
            wl_registry_destroy(registry);
            if (effects) {
                wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(effects), nullptr);
            }
            wl_event_queue_destroy(queue);
        }
    };

    // The scale of the app itself. The compositor does not know about it.
    qreal ownScale()
    {
        const int percent = config()->get(Config::GUI_ScalePercent).toInt();
        bool ok = false;
        const auto outside = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble(&ok);
        return percent > 0 ? percent / 100.0 : ok && outside > 0 ? outside : 1.0;
    }

    class WindowGlass final : public QObject
    {
    public:
        explicit WindowGlass(QWindow* window)
            : QObject(window)
            , m_window(window)
        {
            window->installEventFilter(this);
            follow();
        }

        ~WindowGlass() override
        {
            drop();
        }

        void setShape(int radius, int margin)
        {
            if (m_radius == radius && m_margin == margin) {
                return;
            }
            m_radius = radius;
            m_margin = margin;
            apply();
        }

        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::Resize) {
                apply();
            } else if (event->type() == QEvent::Expose) {
                follow();
            } else if (event->type() == QEvent::PlatformSurface) {
                const auto type = static_cast<QPlatformSurfaceEvent*>(event)->surfaceEventType();
                if (type == QPlatformSurfaceEvent::SurfaceCreated) {
                    follow();
                } else {
                    drop();
                }
            }
            return false;
        }

        void setOn(bool on)
        {
            if (m_on != on) {
                m_on = on;
                apply();
            }
        }

    private:
        void follow()
        {
            auto* native = m_window->nativeInterface<WaylandWindow>();
            if (!native || native == m_native) {
                return;
            }
            m_native = native;
            connect(native, &WaylandWindow::surfaceCreated, this, [this] { apply(); });
            connect(native, &WaylandWindow::surfaceDestroyed, this, [this] { drop(); });
            apply();
        }

        void drop()
        {
            if (m_effect) {
                ext_background_effect_surface_v1_destroy(m_effect);
            }
            m_effect = nullptr;
        }

        void apply()
        {
            auto& compositor = Compositor::get();
            if (!compositor.blurs || !m_native || !m_native->surface()) {
                return;
            }
            if (!m_effect) {
                m_effect =
                    ext_background_effect_manager_v1_get_background_effect(compositor.effects, m_native->surface());
            }
            const qreal scale = ownScale();
            // One pixel less on each side of a menu, or steps would show outside of its round corners
            const int in = m_radius > 0 ? 1 : 0;
            const int inset = in + m_margin;
            const QRect area = QRect(QPoint(0, 0), m_window->size()).adjusted(inset, inset, -inset, -inset);
            const int left = qRound(area.x() * scale);
            const int width = qRound(area.width() * scale);
            const int top = qRound(area.y() * scale);
            const int height = qRound(area.height() * scale);
            const int radius = std::max(0, std::min({qRound(m_radius * scale), width / 2, height / 2}));
            wl_region* region = wl_compositor_create_region(compositor.regions);
            if (m_on) {
                wl_region_add(region, left, top + radius, width, height - 2 * radius);
            }
            for (int row = 0; m_on && row < radius; ++row) {
                const double up = radius - row - 0.5;
                const int side = int(std::ceil(radius - std::sqrt(radius * radius - up * up)));
                wl_region_add(region, left + side, top + row, width - 2 * side, 1);
                wl_region_add(region, left + side, top + height - row - 1, width - 2 * side, 1);
            }
            ext_background_effect_surface_v1_set_blur_region(m_effect, region);
            wl_region_destroy(region);
            m_window->requestUpdate();
        }

        QWindow* m_window;
        QPointer<WaylandWindow> m_native;
        ext_background_effect_surface_v1* m_effect = nullptr;
        int m_radius = 0;
        int m_margin = 0;
        bool m_on = true;
    };

#endif // KPXC_GLASS

    bool isDark()
    {
        return QApplication::palette().color(QPalette::Window).lightness() < 128;
    }

    // How far a ray is moved, 0 to 1: Snell's law on an edge with the profile of a squircle. s is 1 at the very edge.
    float refraction(float s)
    {
        constexpr float Index = 1.5f;
        const float rise = s * s * s;
        const float run = std::pow(std::max(1.0f - rise * s, 0.0f), 0.75f);
        const float length = std::hypot(rise, run);
        const float x = rise / length;
        const float y = run / length;
        const float sine = x / Index;
        const float cosine = std::sqrt(1.0f - sine * sine);
        return (x * cosine - y * sine) / (y * cosine + x * sine) / std::sqrt(Index * Index - 1.0f);
    }

    struct Pixel
    {
        float v[4];
    };

    Pixel sample(const QImage& image, float x, float y)
    {
        x = std::clamp(x - 0.5f, 0.0f, float(image.width() - 1));
        y = std::clamp(y - 0.5f, 0.0f, float(image.height() - 1));
        const int x0 = int(x);
        const int y0 = int(y);
        const int x1 = std::min(x0 + 1, image.width() - 1);
        const int y1 = std::min(y0 + 1, image.height() - 1);
        const float fx = x - x0;
        const float fy = y - y0;
        const auto* a = image.constScanLine(y0);
        const auto* b = image.constScanLine(y1);
        Pixel p{};
        for (int c = 0; c < 4; ++c) {
            const float up = a[x0 * 4 + c] * (1 - fx) + a[x1 * 4 + c] * fx;
            const float down = b[x0 * 4 + c] * (1 - fx) + b[x1 * 4 + c] * fx;
            p.v[c] = up * (1 - fy) + down * fy;
        }
        return p;
    }
} // namespace

namespace Glass
{
    bool available()
    {
#ifdef KPXC_GLASS
        return Compositor::get().blurs;
#else
        return false;
#endif
    }

    void setWanted(bool wanted)
    {
        s_wanted = wanted;
    }

    bool on()
    {
        return s_wanted && available();
    }

    void attach(QWidget* widget, int radius, int margin)
    {
#ifdef KPXC_GLASS
        auto* window = widget->windowHandle();
        if (!window) {
            return;
        }
        for (auto* child : window->children()) {
            if (auto* glass = dynamic_cast<WindowGlass*>(child)) {
                glass->setShape(radius, margin);
                glass->setOn(on());
                return;
            }
        }
        if (available()) {
            auto* glass = new WindowGlass(window);
            glass->setShape(radius, margin);
            glass->setOn(on());
        }
#else
        Q_UNUSED(widget)
        Q_UNUSED(radius)
        Q_UNUSED(margin)
#endif
    }

    void setBlurred(QWidget* widget, bool blurred)
    {
#ifdef KPXC_GLASS
        const auto* window = widget->windowHandle();
        const auto children = window ? window->children() : QObjectList();
        for (auto* child : children) {
            if (auto* glass = dynamic_cast<WindowGlass*>(child)) {
                glass->setOn(blurred && on());
            }
        }
#else
        Q_UNUSED(widget)
        Q_UNUSED(blurred)
#endif
    }

    QPixmap behind(const QWidget* menu)
    {
        auto* host = menu->parentWidget();
        while (host && (!host->isWindow() || host->windowType() == Qt::Popup) && host->parentWidget()) {
            host = host->parentWidget();
        }
        if (!host || host->windowType() == Qt::Popup) {
            host = QApplication::activeWindow();
        }
        if (!host || !host->isVisible() || host->windowType() == Qt::Popup) {
            return {};
        }
        const qreal ratio = menu->devicePixelRatioF();
        QPixmap picture((QSizeF(menu->size()) * ratio).toSize());
        picture.setDevicePixelRatio(ratio);
        // The desktop behind the window is unknown, this comes close
        picture.fill(isDark() ? QColor(24, 24, 32) : QColor(240, 240, 245));
        const QRect place(host->mapFromGlobal(menu->mapToGlobal(QPoint(0, 0))), menu->size());
        const auto seen = place & host->rect();
        if (!seen.isEmpty()) {
            host->render(&picture,
                         seen.topLeft() - place.topLeft(),
                         seen,
                         QWidget::DrawWindowBackground | QWidget::DrawChildren);
        }
        // Small and large again a few times is a soft blur
        const auto resized = [](const QImage& image, const QSize& size) {
            return image.scaled(size.expandedTo({1, 1}), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        };
        const auto sharp = picture.toImage();
        auto small = resized(sharp, sharp.size() / 6).convertToFormat(QImage::Format_RGB32);
        // Umbriel makes what it blurs a little darker and flatter
        for (int y = 0; y < small.height(); ++y) {
            auto* line = reinterpret_cast<QRgb*>(small.scanLine(y));
            const auto tone = [](int value) { return std::max(0, value * 9 / 10 - 13); };
            for (int x = 0; x < small.width(); ++x) {
                line[x] = qRgb(tone(qRed(line[x])), tone(qGreen(line[x])), tone(qBlue(line[x])));
            }
        }
        auto soft = QPixmap::fromImage(resized(resized(resized(small, small.size() / 3), small.size()), sharp.size()));
        soft.setDevicePixelRatio(ratio);
        return soft;
    }

    // Whole pixels of the screen on all four sides, or at a scale like 133% every side looks different
    static QRectF snapped(const QPainter& painter, const QRectF& rect)
    {
        const auto device = painter.deviceTransform();
        const auto on = device.mapRect(rect);
        const QRectF whole(QPointF(std::ceil(on.left() - 0.05), std::ceil(on.top() - 0.05)),
                           QPointF(std::floor(on.right() + 0.05), std::floor(on.bottom() + 0.05)));
        return device.inverted().mapRect(whole);
    }

    static qreal hairline(const QPainter& painter)
    {
        const qreal scale = painter.deviceTransform().m11();
        return std::max(1, qRound(scale)) / scale;
    }

    static void shape(QPainter& painter, const QRectF& area, qreal radius, const QBrush& fill, const QBrush& line)
    {
        painter.setRenderHint(QPainter::Antialiasing);
        const auto rect = snapped(painter, area);
        const qreal thin = hairline(painter);
        radius = std::min({radius, rect.width() / 2, rect.height() / 2});
        // The outline is a ring that is filled, so its corners are as even as its sides
        QPainterPath outer;
        outer.addRoundedRect(rect, radius, radius);
        QPainterPath inner;
        const qreal in = std::max(0.0, radius - thin);
        inner.addRoundedRect(rect.adjusted(thin, thin, -thin, -thin), in, in);
        painter.fillPath(outer, fill);
        painter.fillPath(outer.subtracted(inner), line);
    }

    void pane(QWidget* widget, qreal radius, qreal margin, const QColor& fill, const QColor& line)
    {
        QPainter painter(widget);
        shape(painter, QRectF(widget->rect()).adjusted(margin, margin, -margin, -margin), radius, fill, line);
    }

    static QColor withAlpha(QColor color, qreal alpha)
    {
        color.setAlphaF(float(alpha));
        return color;
    }

    void field(QWidget* widget)
    {
        const bool dark = isDark();
        const bool on = widget->isEnabled();
        const bool focused = widget->hasFocus();
        QPainter painter(widget);
        const QRectF area(widget->rect());
        const bool search = widget->objectName().contains(QLatin1String("search"), Qt::CaseInsensitive);
        const qreal radius = search ? area.height() / 2 : 9;
        QColor line = dark ? QColor(255, 255, 255, on ? 46 : 24) : QColor(0, 0, 0, on ? 44 : 22);
        if (focused) {
            line = QApplication::palette().color(QPalette::Highlight);
        }
        // Pressed into the sheet: darker at the top, a little light at the bottom
        QLinearGradient fill(area.topLeft(), area.bottomLeft());
        fill.setColorAt(0, dark ? QColor(0, 0, 0, 100) : QColor(255, 255, 255, 120));
        fill.setColorAt(1, dark ? QColor(0, 0, 0, 56) : QColor(255, 255, 255, 190));
        shape(painter, area, radius, fill, line);
    }

    static void button(QAbstractButton* button)
    {
        const auto* push = qobject_cast<QPushButton*>(button);
        const auto role = button->property("role").toString();
        const auto name = button->objectName();
        const bool dark = isDark();
        const bool on = button->isEnabled();
        const bool down = button->isDown() || (push && push->menu() && push->menu()->isVisible());
        const bool over = on && button->underMouse();
        const bool icon = role == QLatin1String("iconAction");
        const bool focused = button->hasFocus() && button->window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const auto c = ModernTheme::colors(QApplication::palette());

        QColor tint;
        // A yellow star already says that it is on
        const bool star = name == QLatin1String("viewFavoriteButton");
        if ((!icon && !star && button->isChecked()) || (push && push->isDefault())
            || role == QLatin1String("primaryAction")) {
            tint = c.accent;
        } else if (const auto* lock = dynamic_cast<const LockButton*>(button)) {
            tint = lock->tint();
        } else if (role == QLatin1String("dangerAction")) {
            tint = c.dangerText;
        }
        if (icon && !tint.isValid() && !button->isChecked() && !over && !down && !focused) {
            return;
        }

        QPainter painter(button);
        const QRectF area(button->rect());
        if (!on) {
            painter.setOpacity(0.45);
        }
        const qreal radius = area.height() > 44 ? 12 : area.height() / 2;
        qreal light = dark ? 0.15 : 0.62;
        if (over) {
            light += dark ? 0.13 : 0.30;
        }
        QLinearGradient fill(area.topLeft(), area.bottomLeft());
        const auto mix = [&](qreal strength) {
            if (!tint.isValid()) {
                return withAlpha(Qt::white, std::min(1.0, light * strength));
            }
            const qreal more = (tint == c.accent ? (dark ? 0.50 : 0.62) : (dark ? 0.30 : 0.22)) + (over ? 0.18 : 0.0);
            return withAlpha(tint, std::min(1.0, more * strength));
        };
        fill.setColorAt(0, mix(down ? 0.6 : 1.15));
        fill.setColorAt(1, mix(down ? 1.0 : 0.65));
        // Light from above, caught again by the lower edge
        QLinearGradient line(area.topLeft(), area.bottomLeft());
        if (dark) {
            line.setColorAt(0, withAlpha(Qt::white, down ? 0.16 : 0.46));
            line.setColorAt(0.5, withAlpha(Qt::white, 0.14));
            line.setColorAt(1, withAlpha(Qt::white, down ? 0.40 : 0.24));
        } else {
            line.setColorAt(0, withAlpha(Qt::black, down ? 0.26 : 0.12));
            line.setColorAt(1, withAlpha(Qt::black, down ? 0.14 : 0.26));
        }
        shape(painter, area, radius, fill, focused ? QBrush(c.accent) : QBrush(line));
    }

    void control(QWidget* widget)
    {
        if (auto* push = qobject_cast<QPushButton*>(widget)) {
            static const QSet<QString> plain{QStringLiteral("syncButton"), QStringLiteral("aboutTab")};
            const auto role = push->property("role").toString();
            if (!plain.contains(push->objectName()) && role != QLatin1String("linkAction") && !push->isFlat()
                && !dynamic_cast<Padlock*>(push) && !dynamic_cast<CloseButton*>(push)
                && !dynamic_cast<EntryIconButton*>(push)) {
                button(push);
            }
        } else if (widget->objectName() == QLatin1String("transformBenchmarkButton")) {
            button(static_cast<QAbstractButton*>(widget));
        } else if (auto* line = qobject_cast<QLineEdit*>(widget)) {
            if (line->hasFrame()) {
                field(widget);
            }
        } else if (qobject_cast<QPlainTextEdit*>(widget) || qobject_cast<QComboBox*>(widget)
                   || qobject_cast<QAbstractSpinBox*>(widget)) {
            field(widget);
        }
    }

    void hover(QPainter* painter, const QRectF& row, qreal radius)
    {
        // Shade behind light text and light behind dark text: the text gets clearer, never paler
        const bool dark = isDark();
        shape(*painter,
              row,
              radius,
              dark ? QColor(0, 0, 0, 82) : QColor(255, 255, 255, 120),
              dark ? QColor(255, 255, 255, 38) : QColor(0, 0, 0, 26));
    }

    void rim(QPainter& painter, const QRectF& rect, qreal radius, qreal strength)
    {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        const auto white = [strength](qreal alpha) {
            return QColor::fromRgbF(1, 1, 1, float(std::min(1.0, alpha * strength)));
        };
        // Light from the top left runs along the edge and leaves on the far side
        QLinearGradient hair(rect.topLeft(), rect.topLeft() + QPointF(rect.width(), rect.height()));
        hair.setColorAt(0.0, white(0.75));
        hair.setColorAt(0.28, white(0.22));
        hair.setColorAt(0.7, white(0.12));
        hair.setColorAt(1.0, white(0.50));
        painter.setPen(QPen(hair, 1));
        painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5, radius - 0.5);
        for (int i = 1; i <= 5; ++i) {
            QLinearGradient sheen(rect.topLeft(), rect.bottomLeft());
            const qreal fade = std::exp(-i / 2.0);
            sheen.setColorAt(0.0, white(0.22 * fade));
            sheen.setColorAt(0.35, white(0.0));
            sheen.setColorAt(0.75, white(0.0));
            sheen.setColorAt(1.0, white(0.12 * fade));
            painter.setPen(QPen(sheen, 1));
            const qreal in = 0.5 + i;
            painter.drawRoundedRect(
                rect.adjusted(in, in, -in, -in), std::max(1.0, radius - in), std::max(1.0, radius - in));
        }
        painter.restore();
    }

    // How much of the wallpaper the left panel covers. The sheet lies on top of that.
    constexpr qreal DenseDark = 0.62;
    constexpr qreal DenseLight = 0.62;

    // All of the main window, without the sheet
    static void paintWindow(QPainter& painter, const QRectF& all, bool dark, bool whole)
    {
        // The clear pane
        painter.fillRect(all, dark ? QColor(12, 12, 18, 104) : QColor(255, 255, 255, 118));

        // The desktop cuts the corners of the window, and does not know about the scale of the app
        const qreal corner = 12 / ownScale();

        // Toward the middle the pane gets denser. The bent rim stays clear.
        constexpr int Steps = 14;
        const qreal dense = dark ? DenseDark : DenseLight;
        const qreal each = 1 - std::pow(1 - dense, 1.0 / Steps);
        painter.setPen(Qt::NoPen);
        painter.setBrush(dark ? QColor::fromRgbF(0.055f, 0.055f, 0.08f, float(each))
                              : QColor::fromRgbF(1, 1, 1, float(each)));
        for (int i = 0; i < Steps; ++i) {
            const qreal in = 3 + i * 1.4;
            // As round as the window, or its corners would stay darker than its sides
            const qreal round = std::max<qreal>(6, corner - in);
            painter.drawRoundedRect(all.adjusted(in, in, -in, -in), round, round);
        }

        if (whole) {
            QPainterPath corners;
            corners.addRect(all);
            corners.addRoundedRect(all, corner, corner);
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::black);
            painter.drawPath(corners); // What is in both of them stays free
        }
        rim(painter, all, corner, dark ? 0.55 : 0.9);
    }

    void paintBody(QWidget* body, QWidget* sheetFrom, QWidget* sheetTo)
    {
        const bool dark = isDark();
        const QRectF all(body->rect());
        QRectF sheet = all.adjusted(10, 10, -10, -10);
        if (sheetFrom && sheetFrom->isVisible()) {
            sheet.setLeft(sheetFrom->mapTo(body, QPoint(0, 0)).x());
            sheet.setRight(sheetTo->mapTo(body, QPoint(sheetTo->width(), 0)).x());
        }
        const qreal split = sheetTo && sheetTo->isVisible() ? sheetTo->mapTo(body, QPoint(0, 0)).x() : 0;
        // Drawn once, then only copied until something about it changes. The pane alone is kept, too: while the left
        // panel changes its width, only what moves is drawn again.
        static QPixmap window;
        static QPixmap ready;
        static QRectF readySheet;
        static qreal readySplit = 0;
        static bool readyDark = false;
        static bool readyWhole = false;
        // On the whole screen the desktop does not cut the corners
        const bool whole = body->window()->isFullScreen() || body->window()->isMaximized();
        const qreal ratio = body->devicePixelRatioF();
        const QSize device = (all.size() * ratio).toSize();
        const auto show = [&] {
            QPainter onto(body);
            onto.setCompositionMode(QPainter::CompositionMode_Source);
            onto.drawPixmap(0, 0, ready);
        };
        if (ready.size() == device && ready.devicePixelRatio() == ratio && readySheet == sheet && readyDark == dark
            && readySplit == split && readyWhole == whole) {
            show();
            return;
        }
        const bool sameWindow =
            window.size() == device && window.devicePixelRatio() == ratio && readyDark == dark && readyWhole == whole;
        QRegion moved = body->rect();
        if (sameWindow && readySheet.top() == sheet.top() && readySheet.right() == sheet.right()
            && readySheet.bottom() == sheet.bottom()) {
            const QRect to = sheet.toRect();
            const int from = int(std::min(readySheet.left(), sheet.left()));
            const int until = int(std::max(readySheet.left(), sheet.left()));
            moved = QRegion(from - 10, 0, until - from + 104, body->height()); // The edge, until its light is even
            moved += QRect(from, to.top() - 10, to.right() - from + 10, 20);
            moved += QRect(from, to.bottom() - 10, to.right() - from + 10, 22);
            moved += QRect(to.right() - 10, 0, 20, body->height());
            for (const qreal x : {readySplit, split}) {
                moved += QRect(int(x) - 3, 0, 6, body->height());
            }
        }
        readySheet = sheet;
        readySplit = split;
        readyDark = dark;
        readyWhole = whole;
        if (!sameWindow) {
            window = QPixmap(device);
            window.setDevicePixelRatio(ratio);
            window.fill(Qt::transparent);
            QPainter painter(&window);
            painter.setRenderHint(QPainter::Antialiasing);
            paintWindow(painter, all, dark, whole);
            painter.end();
            ready = window;
        }
        QPainter painter(&ready);
        painter.setClipRegion(moved);
        if (sameWindow) {
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.drawPixmap(0, 0, window);
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        }
        painter.setRenderHint(QPainter::Antialiasing);

        // The dense sheet the text is on
        constexpr qreal Radius = 16;
        for (int i = 7; i >= 1; --i) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, dark ? 9 : 4));
            painter.drawRoundedRect(sheet.adjusted(-i, -i + 2, i, i + 2), Radius + i, Radius + i);
        }
        QLinearGradient fill(sheet.topLeft(), sheet.bottomLeft());
        fill.setColorAt(0, dark ? QColor(26, 26, 32, 158) : QColor(255, 255, 255, 178));
        fill.setColorAt(1, dark ? QColor(16, 16, 22, 178) : QColor(250, 250, 255, 198));
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(sheet, Radius, Radius);
        {
            // No line between the left panel and the sheet: the light on the edge comes up slowly
            constexpr int Slow = 90;
            const int top = int(sheet.top());
            const int left = int(sheet.left());
            const QRect slow(left, top, Slow, body->height() - top);
            QPixmap edge((QSizeF(slow.size()) * ratio).toSize());
            edge.setDevicePixelRatio(ratio);
            edge.fill(Qt::transparent);
            QPainter onto(&edge);
            onto.translate(-slow.topLeft());
            rim(onto, sheet, Radius, dark ? 0.55 : 1.0);
            QLinearGradient fade(sheet.left() + 6, 0, sheet.left() + Slow, 0);
            fade.setColorAt(0, Qt::transparent);
            fade.setColorAt(1, Qt::black);
            onto.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            onto.fillRect(slow, fade);
            onto.end();
            painter.drawPixmap(slow.topLeft(), edge);
            painter.save();
            painter.setClipRect(QRect(left + Slow, 0, body->width(), body->height()), Qt::IntersectClip);
            rim(painter, sheet, Radius, dark ? 0.55 : 1.0);
            painter.restore();
        }
        if (split > sheet.left() + 40) {
            // A groove between the list and the entry, cut into the sheet: a dark side and a lit side
            const qreal thin = std::max(1, qRound(ratio)) / ratio;
            const qreal x = std::floor(split * ratio) / ratio;
            const auto side = [&](qreal at, const QColor& color) {
                auto none = color;
                none.setAlpha(0);
                QLinearGradient along(0, sheet.top(), 0, sheet.bottom());
                along.setColorAt(0, none);
                along.setColorAt(0.09, color);
                along.setColorAt(0.91, color);
                along.setColorAt(1, none);
                painter.fillRect(QRectF(at, sheet.top(), thin, sheet.height()), along);
            };
            side(x - thin, dark ? QColor(0, 0, 0, 150) : QColor(0, 0, 0, 40));
            side(x, dark ? QColor(255, 255, 255, 34) : QColor(255, 255, 255, 230));
        }
        painter.end();
        show();
    }

    // Which place of the picture is seen, how far red and blue are apart from it, and how much of the pixel is glass
    struct Seen
    {
        float x;
        float y;
        float fringeX;
        float fringeY;
        float cover;
    };

    // Calls bent(x, y, where) for every pixel of the glass, with the place in the picture that is seen there, and
    // flat(y, from, to) for the runs in the middle that show what is right behind them
    template <typename Bent, typename Flat>
    void throughLens(const QSize& size,
                     float ratio,
                     const QRectF& shape,
                     qreal radius,
                     const Lens& lens,
                     const Bent& bent,
                     const Flat& flatRun)
    {
        const float cx = float(shape.center().x()) * ratio;
        const float cy = float(shape.center().y()) * ratio;
        const float hw = float(shape.width()) * ratio / 2;
        const float hh = float(shape.height()) * ratio / 2;
        const float r = std::min({float(radius) * ratio, hw, hh});
        const float bevel = std::min({float(lens.bevel) * ratio, hw, hh});
        const float bend = float(lens.bend) * ratio;
        const float soft = std::min({r + bevel, hw, hh});
        const auto box = [&](float x, float y, float round) {
            const float qx = std::abs(x) - hw + round;
            const float qy = std::abs(y) - hh + round;
            return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - round;
        };
        const int top = std::max(0, int(cy - hh) - 1);
        const int bottom = std::min(size.height(), int(cy + hh) + 2);
        const int left = std::max(0, int(cx - hw) - 1);
        const int right = std::min(size.width(), int(cx + hw) + 2);
        for (int y = top; y < bottom; ++y) {
            // The flat middle is only copied
            const float flat = std::max(bevel, r) + 2;
            const bool middle = lens.zoom == 1 && std::abs(y + 0.5f - cy) < hh - flat && hw > flat;
            const int from = middle ? int(cx - hw + flat) + 1 : right;
            const int to = middle ? int(cx + hw - flat) : right;
            if (from < to) {
                flatRun(y, from, to);
            }
            for (int x = left; x < right; ++x) {
                if (x == from && from < to) {
                    x = to;
                }
                const float px = x + 0.5f - cx;
                const float py = y + 0.5f - cy;
                const float d = box(px, py, r);
                const float cover = std::clamp(0.5f - d, 0.0f, 1.0f);
                if (cover <= 0) {
                    continue;
                }
                const float zx = cx + px / float(lens.zoom);
                const float zy = cy + py / float(lens.zoom);
                const float s = std::clamp(1.0f + d / bevel, 0.0f, 1.0f);
                if (s <= 0.02f) {
                    bent(x, y, Seen{zx, zy, 0, 0, cover});
                } else {
                    float nx = box(px + 1, py, soft) - box(px - 1, py, soft);
                    float ny = box(px, py + 1, soft) - box(px, py - 1, soft);
                    const float length = std::max(std::hypot(nx, ny), 0.001f);
                    const float move = refraction(s) * bend;
                    nx *= move / length;
                    ny *= move / length;
                    const float f = float(lens.fringe);
                    bent(x, y, Seen{zx - nx, zy - ny, -nx * f, -ny * f, cover});
                }
            }
        }
    }

    void paintSeen(uchar* pixel, const QImage& source, const Seen& seen)
    {
        auto out = sample(source, seen.x, seen.y);
        if (seen.fringeX != 0 || seen.fringeY != 0) {
            const auto blue = sample(source, seen.x + seen.fringeX, seen.y + seen.fringeY);
            const auto red = sample(source, seen.x - seen.fringeX, seen.y - seen.fringeY);
            out = {{blue.v[0], out.v[1], red.v[2], std::max({blue.v[3], out.v[3], red.v[3]})}};
        }
        for (int c = 0; c < 4; ++c) {
            pixel[c] = uchar(std::clamp(out.v[c] * seen.cover + 0.5f, 0.0f, 255.0f));
        }
    }

    QImage emptyLike(const QImage& picture)
    {
        QImage result(picture.size(), QImage::Format_ARGB32_Premultiplied);
        result.setDevicePixelRatio(picture.devicePixelRatio());
        result.fill(Qt::transparent);
        return result;
    }

    QImage refract(const QImage& picture, const QRectF& shape, qreal radius, const Lens& lens)
    {
        const auto source = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        auto result = emptyLike(source);
        throughLens(
            source.size(),
            float(picture.devicePixelRatio()),
            shape,
            radius,
            lens,
            [&](int x, int y, const Seen& seen) { paintSeen(result.scanLine(y) + x * 4, source, seen); },
            [&](int y, int from, int to) {
                std::memcpy(result.scanLine(y) + from * 4, source.constScanLine(y) + from * 4, size_t(to - from) * 4);
            });
        return result;
    }

    // The same for a glass that keeps its size: what is seen where is worked out only once, and in whole numbers
    struct Bend
    {
        // Between four pixels, in steps of 1/256
        struct Place
        {
            qint32 at;
            quint16 right;
            quint16 down;
        };
        struct Point
        {
            qint32 at;
            qint32 cover;
            Place green;
            Place blue;
            Place red;
        };
        struct Run
        {
            int at;
            int length;
        };
        QSize size;
        std::vector<Point> points;
        std::vector<Run> runs;

        Bend(const QSize& area, float ratio, const QRectF& shape, qreal radius, const Lens& lens)
            : size(area)
        {
            if (size.width() < 2 || size.height() < 2) {
                return;
            }
            throughLens(
                size,
                ratio,
                shape,
                radius,
                lens,
                [&](int x, int y, const Seen& seen) {
                    points.push_back({y * size.width() + x,
                                      qRound(seen.cover * 256),
                                      place(seen.x, seen.y),
                                      place(seen.x + seen.fringeX, seen.y + seen.fringeY),
                                      place(seen.x - seen.fringeX, seen.y - seen.fringeY)});
                },
                [&](int y, int from, int to) { runs.push_back({y * size.width() + from, to - from}); });
        }

        Place place(float x, float y) const
        {
            x = std::clamp(x - 0.5f, 0.0f, float(size.width() - 1));
            y = std::clamp(y - 0.5f, 0.0f, float(size.height() - 1));
            const int left = std::min(int(x), size.width() - 2);
            const int top = std::min(int(y), size.height() - 2);
            return {top * size.width() + left, quint16(qRound((x - left) * 256)), quint16(qRound((y - top) * 256))};
        }

        // Two of the four channels at a time
        static quint32 mix(quint32 a, quint32 b, quint32 share)
        {
            constexpr quint32 Two = 0x00ff00ff;
            constexpr quint32 Half = 0x00800080;
            const quint32 low = (((a & Two) * (256 - share) + (b & Two) * share + Half) >> 8) & Two;
            const quint32 high = (((a >> 8) & Two) * (256 - share) + ((b >> 8) & Two) * share + Half) & ~Two;
            return low | high;
        }

        // The lines of a 32 bit picture follow each other without a gap
        QImage apply(const QImage& source) const
        {
            auto result = emptyLike(source);
            if (source.size() != size) {
                return result;
            }
            const auto* from = reinterpret_cast<const quint32*>(source.constBits());
            auto* to = reinterpret_cast<quint32*>(result.bits());
            for (const auto& run : runs) {
                std::memcpy(to + run.at, from + run.at, size_t(run.length) * 4);
            }
            const int width = size.width();
            const auto seen = [&](const Place& place) {
                const auto* pixel = from + place.at;
                return mix(
                    mix(pixel[0], pixel[1], place.right), mix(pixel[width], pixel[width + 1], place.right), place.down);
            };
            for (const auto& point : points) {
                auto color =
                    (seen(point.green) & 0xff00ff00) | (seen(point.blue) & 0x000000ff) | (seen(point.red) & 0x00ff0000);
                // Where the colours come from different places, none may be stronger than the picture is solid there
                const quint32 most = std::max({(color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff});
                if (most > color >> 24) {
                    color = (color & 0x00ffffff) | (most << 24);
                }
                if (point.cover < 256) {
                    color = mix(0, color, quint32(point.cover));
                }
                to[point.at] = color;
            }
            return result;
        }
    };

    Frost::Frost(const QPixmap& picture)
        : m_ratio(picture.devicePixelRatio())
        , m_clear(picture.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied))
    {
        m_clear.setDevicePixelRatio(1);
        // Small and large again a few times is a soft blur
        auto small = m_clear.scaled(m_clear.size() / 6, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        small = small.scaled(small.size() / 3, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                    .scaled(small.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_soft = small.scaled(m_clear.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    void Frost::paintFlat(QPainter& painter, const QRect& area, qreal radius, const QColor& tint) const
    {
        auto soft = QPixmap::fromImage(m_soft);
        soft.setDevicePixelRatio(m_ratio);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QBrush(soft));
        painter.drawRoundedRect(area, radius, radius);
        painter.setBrush(tint);
        painter.drawRoundedRect(area, radius, radius);
        rim(painter, area, radius, isDark() ? 0.8 : 1.0);
    }

    QImage Frost::pane(const QRectF& area, qreal radius, const QColor& tint)
    {
        const QRect device(qRound(area.x() * m_ratio),
                           qRound(area.y() * m_ratio),
                           qRound(area.width() * m_ratio),
                           qRound(area.height() * m_ratio));
        if (m_rim.size() != device.size()) {
            // The rim stays clear, so one sees the picture bend
            m_rim = QImage(device.size(), QImage::Format_ARGB32_Premultiplied);
            m_rim.fill(Qt::black);
            QPainter cut(&m_rim);
            cut.setRenderHint(QPainter::Antialiasing);
            cut.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            cut.setPen(Qt::NoPen);
            cut.setBrush(QColor(0, 0, 0, 58));
            for (int i = 0; i < 12; ++i) {
                const qreal in = (12 + i * 1.6) * m_ratio;
                cut.drawRoundedRect(
                    QRectF(m_rim.rect()).adjusted(in, in, -in, -in), radius * m_ratio, radius * m_ratio);
            }
        }
        if (m_tint != tint) {
            // Colored and mixed for the middle once, so that a dialog can be dragged without much work
            m_tint = tint;
            m_tintedClear = m_clear;
            QPainter(&m_tintedClear).fillRect(m_clear.rect(), tint);
            m_tintedSoft = m_soft;
            QPainter(&m_tintedSoft).fillRect(m_soft.rect(), tint);
            m_middle = m_tintedSoft;
            QPainter painter(&m_middle);
            painter.setOpacity(qAlpha(m_rim.pixel(m_rim.rect().center())) / 255.0);
            painter.drawImage(0, 0, m_tintedClear);
        }
        auto mixed = m_middle.copy(device);
        {
            const auto all = mixed.rect();
            const int wide = std::min(qCeil((30 + radius) * m_ratio), std::min(all.width(), all.height()) / 2);
            const int high = all.height() - 2 * wide;
            QPainter painter(&mixed);
            for (const auto& strip : {QRect(0, 0, all.width(), wide),
                                      QRect(0, all.height() - wide, all.width(), wide),
                                      QRect(0, wide, wide, high),
                                      QRect(all.width() - wide, wide, wide, high)}) {
                if (strip.isEmpty()) {
                    continue;
                }
                const auto from = strip.translated(device.topLeft());
                auto edge = m_tintedClear.copy(from);
                QPainter cut(&edge);
                cut.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                cut.drawImage(QPoint(0, 0), m_rim, strip);
                cut.end();
                painter.setCompositionMode(QPainter::CompositionMode_Source);
                painter.drawImage(strip.topLeft(), m_tintedSoft, from);
                painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
                painter.drawImage(strip.topLeft(), edge);
            }
        }
        mixed.setDevicePixelRatio(m_ratio);
        const QRectF shape(QPointF(0, 0), QSizeF(area.size()));
        if (!m_bend || m_bendSize != device.size()) {
            m_bendSize = device.size();
            m_bend = std::make_shared<const Bend>(m_bendSize, float(m_ratio), shape, radius, Lens{26, 40, 1, 0.08});
        }
        auto result = m_bend->apply(mixed);
        QPainter painter(&result);
        rim(painter, shape, radius, isDark() ? 0.8 : 1.0);
        return result;
    }
} // namespace Glass

GlassDrop::GlassDrop(QAbstractItemView* view, qreal radius, RowPainter paintRow)
    : QObject(view)
    , m_view(view)
    , m_radius(radius)
    , m_paintRow(std::move(paintRow))
{
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(7);
    connect(&m_timer, &QTimer::timeout, this, [this] { tick(); });
    view->setProperty("glassDrop", QVariant::fromValue<QObject*>(this));
    view->installEventFilter(this);
    view->viewport()->installEventFilter(this);
    // All of it: the way there is longer than the two rows
    const auto again = [view] { view->viewport()->update(); };
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, again);
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, again);
}

GlassDrop* GlassDrop::of(const QWidget* view)
{
    return view && Glass::on() ? static_cast<GlassDrop*>(view->property("glassDrop").value<QObject*>()) : nullptr;
}

void GlassDrop::settle()
{
    m_timer.stop();
    if (std::exchange(m_scrolling, false)) {
        m_view->verticalScrollBar()->setValue(m_scrollTarget);
    }
    m_offset = m_speed = m_left = 0;
    m_index = held();
    m_last = place();
}

QModelIndex GlassDrop::held() const
{
    const auto index = m_view->currentIndex();
    const auto* selection = m_view->selectionModel();
    return index.isValid() && selection && selection->isSelected(index) ? index : QModelIndex();
}

QRectF GlassDrop::place() const
{
    const auto index = held();
    const auto row = index.isValid() ? m_view->visualRect(index) : QRect();
    if (row.isEmpty()) {
        return {};
    }
    // Fast drops are longer and thinner
    const qreal stretch = std::min(10.0, std::abs(m_speed) * 0.006);
    return QRectF(row)
        .adjusted(0, 1, 0, -1)
        .translated(0, m_offset + (m_scrolling ? m_scrollSet - m_scroll : 0)) // The view only scrolls in whole units
        .adjusted(stretch * 0.15, -stretch, -stretch * 0.15, stretch);
}

bool GlassDrop::prepare(QPainter* painter, const QModelIndex& index) const
{
    if (!m_inside) {
        const auto drop = place();
        if (!drop.isEmpty()) {
            QPainterPath around;
            around.setFillRule(Qt::OddEvenFill);
            around.addRect(QRectF(m_view->viewport()->rect()).adjusted(-50, -1000, 50, 50));
            around.addRoundedRect(drop, m_radius, m_radius);
            painter->setClipPath(around, Qt::IntersectClip);
        }
    }
    return index != held();
}

// Before anything is painted: the rows leave out the place where the drop is
void GlassDrop::follow()
{
    const auto index = held();
    if (QModelIndex(m_index) == index) {
        return;
    }
    const bool glide = m_index.isValid() && index.isValid() && !m_last.isEmpty();
    const auto left = QRectF(glide ? m_view->visualRect(m_index) : QRect());
    const qreal from = left.isEmpty() ? m_last.center().y() : left.center().y() + m_offset;
    m_index = index;
    const auto row = QRectF(index.isValid() ? m_view->visualRect(index) : QRect());
    if (!glide || row.isEmpty()) {
        return;
    }
    const qreal far = m_view->viewport()->height();
    m_offset = std::clamp(from - row.center().y(), -far, far);
    if (std::abs(m_offset) <= 1 || !animates()) {
        m_offset = 0;
        return;
    }
    if (m_repeated) {
        m_left = 1.5 * m_pace;
        m_speed = 0;
    }
    start();
}

void GlassDrop::start()
{
    if (!m_timer.isActive()) {
        m_clock.start();
        m_timer.start();
    }
    m_view->viewport()->update();
}

bool GlassDrop::animates() const
{
    return m_view->isVisible() && m_view->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, m_view);
}

bool GlassDrop::eventFilter(QObject* object, QEvent* event)
{
    if (!Glass::on()) {
        return false;
    }
    if (object == m_view->viewport()) {
        if (event->type() == QEvent::Paint) {
            follow();
        }
    } else if (event->type() == QEvent::KeyPress) {
        m_repeated = static_cast<QKeyEvent*>(event)->isAutoRepeat();
        if (m_repeated && m_sinceKey.isValid()) {
            m_pace = 0.7 * m_pace + 0.3 * std::clamp(m_sinceKey.elapsed() / 1000.0, 0.01, 0.08);
        } else {
            m_pace = 0.04;
        }
        m_sinceKey.start();
        m_scrollBefore = m_view->verticalScrollBar()->value();
        // As soon as the view has done what the key says, and before it is painted
        QCoreApplication::postEvent(this, new QEvent(AfterKey), Qt::HighEventPriority);
    }
    return false;
}

bool GlassDrop::event(QEvent* event)
{
    if (event->type() != AfterKey) {
        return QObject::event(event);
    }
    auto* bar = m_view->verticalScrollBar();
    const int target = bar->value();
    if (target != m_scrollBefore && Glass::on() && animates()) {
        // The view has jumped there. It goes back and glides instead.
        if (!m_scrolling) {
            m_scroll = m_scrollBefore;
        }
        m_scrolling = true;
        m_scrollTarget = target;
        m_scrollSet = m_scrollBefore;
        bar->setValue(m_scrollBefore);
        m_left = m_repeated ? 1.5 * m_pace : 0.1;
        m_speed = 0;
        start();
    } else if (m_scrolling && target == m_scrollSet && held().isValid()
               && m_view->viewport()->rect().contains(m_view->visualRect(held()))) {
        m_scrolling = false; // The other direction, and the row is already there
    }
    follow();
    m_repeated = false;
    return true;
}

void GlassDrop::tick()
{
    const qreal step = std::min(0.03, m_clock.restart() / 1000.0);
    auto* bar = m_view->verticalScrollBar();
    if (m_scrolling && bar->value() != m_scrollSet) {
        m_scrolling = false; // Somebody else scrolls
    }
    if (m_left > 0) {
        // A held key: at an even speed, or each step would be seen as a jerk
        const qreal share = std::min(1.0, step / m_left);
        m_left -= step;
        m_offset -= m_offset * share;
        if (m_scrolling) {
            m_scroll += (m_scrollTarget - m_scroll) * share;
            m_scrollSet = qRound(m_scroll);
            bar->setValue(m_scrollSet);
            m_scrolling = share < 1;
        }
    } else {
        // A spring that swings a little past the row
        constexpr qreal Stiffness = 700;
        constexpr qreal Damping = 40;
        for (int i = 0; i < 4; ++i) {
            m_speed += (-Stiffness * m_offset - Damping * m_speed) * step / 4;
            m_offset += m_speed * step / 4;
        }
    }
    if (!m_scrolling && std::abs(m_offset) < 0.3 && std::abs(m_speed) < 8) {
        m_offset = m_speed = m_left = 0;
        m_timer.stop();
    }
    const auto now = place();
    m_view->viewport()->update(m_last.united(now).toAlignedRect().adjusted(-8, -8, 8, 8));
}

bool GlassDrop::rests() const
{
    return !m_timer.isActive();
}

void GlassDrop::paint(const QRect& clip)
{
    const auto drop = place();
    m_last = drop;
    auto* viewport = m_view->viewport();
    if (drop.isEmpty() || !drop.intersects(viewport->rect())) {
        return;
    }

    QPainter painter(viewport);
    if (!clip.isNull()) {
        painter.setClipRect(clip);
    }
    paintDrop(painter, drop);
}

void GlassDrop::paintAbove(QPainter& painter, int height)
{
    const int middle = m_view->viewport()->width() / 2;
    for (int y = -1; y >= -height;) {
        const auto row = m_view->indexAt(QPoint(middle, y));
        if (!row.isValid()) {
            y -= 2; // The room between two rows
            continue;
        }
        painter.save();
        m_paintRow(&painter, row);
        painter.restore();
        y = std::min(y, m_view->visualRect(row).top()) - 1;
    }
    const auto drop = place();
    if (!drop.isEmpty() && drop.top() < 0 && drop.bottom() > -height) {
        paintDrop(painter, drop);
    }
}

void GlassDrop::paintDrop(QPainter& painter, const QRectF& drop)
{
    const bool dark = isDark();
    const auto accent = QApplication::palette().color(QPalette::Highlight);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    if (!qobject_cast<QTreeView*>(m_view)) {
        // The large rows: only light that enters on the left and fades out, no thick edge
        QLinearGradient fill(drop.topLeft(), drop.topRight());
        fill.setColorAt(0, Glass::withAlpha(accent, dark ? 0.26 : 0.24));
        fill.setColorAt(1, Glass::withAlpha(accent, dark ? 0.07 : 0.08));
        QLinearGradient line(drop.topLeft(), drop.topRight());
        line.setColorAt(0, Glass::withAlpha(accent, dark ? 0.50 : 0.55));
        line.setColorAt(0.6, Glass::withAlpha(accent, 0.14));
        line.setColorAt(1, Glass::withAlpha(accent, 0.10));
        Glass::shape(painter, drop, m_radius, fill, line);
        paintRows(painter, drop);
        return;
    }
    if (!dark) {
        // A pale shadow would be cut off at the sides of the list, so here the row is only lighter than the pane
        QLinearGradient light(drop.topLeft(), drop.bottomLeft());
        light.setColorAt(0, QColor(255, 255, 255, 215));
        light.setColorAt(1, QColor(255, 255, 255, 165));
        QLinearGradient line(drop.topLeft(), drop.bottomLeft());
        line.setColorAt(0, QColor(0, 0, 0, 24));
        line.setColorAt(1, QColor(0, 0, 0, 52));
        Glass::shape(painter, drop, m_radius, light, line);
        paintRows(painter, drop);
        return;
    }
    for (int i = 4; i >= 1; --i) {
        painter.setBrush(QColor(0, 0, 0, 11));
        painter.drawRoundedRect(drop.adjusted(-i, -i + 1.5, i, i + 1.5), m_radius + i, m_radius + i);
    }
    QLinearGradient fill(drop.topLeft(), drop.bottomLeft());
    auto high = accent;
    auto low = accent;
    high.setAlphaF(0.34f);
    low.setAlphaF(0.20f);
    fill.setColorAt(0, high);
    fill.setColorAt(1, low);
    painter.setBrush(fill);
    painter.drawRoundedRect(drop, m_radius, m_radius);
    painter.fillPath(
        [&] {
            QPainterPath path;
            path.addRoundedRect(drop, m_radius, m_radius);
            return path;
        }(),
        QColor(255, 255, 255, 16));
    Glass::rim(painter, drop, m_radius, 0.85);
    paintRows(painter, drop);
}

void GlassDrop::paintRows(QPainter& painter, const QRectF& drop)
{
    auto* viewport = m_view->viewport();
    painter.save();
    m_inside = true;
    QPainterPath inside;
    inside.addRoundedRect(drop, m_radius, m_radius);
    painter.setClipPath(inside, painter.hasClipping() ? Qt::IntersectClip : Qt::ReplaceClip);
    QModelIndex last;
    for (qreal y = drop.top(); y < drop.bottom() + 9; y += 10) {
        const auto row = m_view->indexAt(QPoint(viewport->width() / 2, int(std::min(y, drop.bottom() - 1))));
        if (row.isValid() && row != last) {
            m_paintRow(&painter, row);
            last = row;
        }
    }
    m_inside = false;
    painter.restore();
}
