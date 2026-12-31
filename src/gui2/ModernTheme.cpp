/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *  Copyright (C) 2026 wmdanor (KeePassWM)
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

#include "ModernTheme.h"
#include "Glass.h"
#include "gui/KMessageWidget.h"
#include "gui2/Popups.h"

#include "gui/Icons.h"

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QEvent>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHash>
#include <QIcon>
#include <QIconEngine>
#include <QImage>
#include <QLabel>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTextDocument>
#include <QTimer>
#include <QWindow>

#include <algorithm>
#include <cmath>

static void ensureModernResources()
{
    Q_INIT_RESOURCE(modern);
}

namespace
{
    int menuRadius()
    {
        return Glass::on() ? 12 : 10;
    }

    // Styled menus ask for the "active" look of an icon, which is colored for buttons and not for the highlight.
    class MenuIconEngine : public QIconEngine
    {
    public:
        explicit MenuIconEngine(QIcon icon)
            : m_icon(std::move(icon))
        {
        }

        void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
        {
            m_icon.paint(painter, rect, Qt::AlignCenter, mode == QIcon::Disabled ? mode : QIcon::Normal, state);
        }

        QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
        {
            QPixmap pixmap(size);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            paint(&painter, QRect(QPoint(0, 0), size), mode, state);
            return pixmap;
        }

        QIconEngine* clone() const override
        {
            return new MenuIconEngine(m_icon);
        }

    private:
        QIcon m_icon;
    };

    bool s_compactView = false;
    bool s_stripedRows = true;

    // Changes numbers for the compact view and remembers the original ones. Numbers that somebody else set in the
    // meantime count as the new original.
    QList<int> respace(QObject* object, const char* key, const QList<int>& now, const QList<int>& tight)
    {
        const auto saved = object->property(key).value<QList<QList<int>>>();
        const bool ours = saved.size() == 2 && saved.at(1) == now;
        if (!s_compactView) {
            object->setProperty(key, {});
            return ours ? saved.at(0) : now;
        }
        if (ours) {
            return now;
        }
        object->setProperty(key, QVariant::fromValue(QList<QList<int>>{now, tight}));
        return tight;
    }

    int tighter(int value, qreal factor)
    {
        return value > 2 ? std::max(2, qRound(value * factor)) : value;
    }

    void respaceLayout(QLayout* layout)
    {
        const auto m = layout->contentsMargins();
        const QList<int> margins{m.top(), m.bottom()};
        const auto newMargins =
            respace(layout, "roomyMargins", margins, {tighter(m.top(), 0.5), tighter(m.bottom(), 0.5)});
        if (newMargins != margins) {
            layout->setContentsMargins(m.left(), newMargins.at(0), m.right(), newMargins.at(1));
        }

        auto* box = qobject_cast<QBoxLayout*>(layout);
        auto* grid = qobject_cast<QGridLayout*>(layout);
        auto* form = qobject_cast<QFormLayout*>(layout);
        const bool vertical =
            box && (box->direction() == QBoxLayout::TopToBottom || box->direction() == QBoxLayout::BottomToTop);
        if (vertical || grid || form) {
            const int gap = vertical ? box->spacing() : grid ? grid->verticalSpacing() : form->verticalSpacing();
            const int newGap = respace(layout, "roomySpacing", {gap}, {tighter(gap, 0.6)}).constFirst();
            if (newGap != gap) {
                if (vertical) {
                    box->setSpacing(newGap);
                } else if (grid) {
                    grid->setVerticalSpacing(newGap);
                } else {
                    form->setVerticalSpacing(newGap);
                }
            }
        }
        for (int i = 0; i < layout->count(); ++i) {
            if (auto* inner = layout->itemAt(i)->layout()) {
                respaceLayout(inner);
            }
        }
    }

    // A widget and the layouts right inside it. Its children get their own turn.
    void respaceWidget(QWidget* widget)
    {
        if (widget->layout()) {
            respaceLayout(widget->layout());
        }
        if (qobject_cast<QLabel*>(widget)) {
            const auto m = widget->contentsMargins();
            const QList<int> margins{m.top(), m.bottom()};
            const auto changed =
                respace(widget, "roomyMargins", margins, {tighter(m.top(), 0.5), tighter(m.bottom(), 0.5)});
            if (changed != margins) {
                widget->setContentsMargins(m.left(), changed.at(0), m.right(), changed.at(1));
            }
        } else if (qobject_cast<QPushButton*>(widget)) {
            const auto low = widget->minimumSize();
            // Only buttons of a fixed height, and square ones stay square
            if (low.height() == widget->maximumHeight() && low.height() > 0 && low.height() <= 40) {
                const bool square = low.width() == low.height() && low.width() == widget->maximumWidth();
                const int height =
                    respace(widget, "roomyHeight", {low.height()}, {tighter(low.height(), 0.87)}).constFirst();
                if (height != low.height()) {
                    widget->setFixedHeight(height);
                    if (square) {
                        widget->setFixedWidth(height);
                    }
                }
            }
        } else if (widget->objectName() == QLatin1String("settingsRow")) {
            const int height = widget->minimumHeight();
            const int changed = respace(widget, "roomyHeight", {height}, {tighter(height, 0.74)}).constFirst();
            if (changed != height) {
                widget->setMinimumHeight(changed);
            }
        }
    }

    // Off is the same grey for all of them and on is green, also while it cannot be changed
    void paintSwitch(const QCheckBox* box)
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        const bool glass = Glass::on();
        const bool checked = box->isChecked();
        QStyleOptionButton option;
        option.initFrom(box);
        const auto place = box->style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, box);
        QRectF track(0, 0, 36, 22);
        track.moveCenter(QRectF(place).center());

        QPainter painter(const_cast<QCheckBox*>(box));
        painter.setRenderHint(QPainter::Antialiasing);
        if (box->hasFocus()) {
            painter.setPen(QPen(c.linkText, 1.5));
            painter.drawRoundedRect(track.adjusted(0.75, 0.75, -0.75, -0.75), 10.25, 10.25);
            track.adjust(2.5, 2.5, -2.5, -2.5);
        }
        painter.setOpacity(box->isEnabled() ? 1.0 : 0.5);
        const qreal radius = track.height() / 2;
        QColor fill = c.dark ? QColor(0x4d, 0x4d, 0x57) : QColor(0xcf, 0xcf, 0xd8);
        if (checked) {
            fill = QColor(c.dark ? QStringLiteral("#2fb457") : QStringLiteral("#34c759"));
        } else if (glass) {
            fill = c.dark ? QColor(255, 255, 255, 34) : QColor(0, 0, 0, 46);
        }
        painter.setPen(Qt::NoPen);
        if (glass) {
            QLinearGradient body(track.topLeft(), track.bottomLeft());
            auto low = fill;
            low.setAlphaF(fill.alphaF() * (checked ? 0.72F : 0.55F));
            body.setColorAt(0, low);
            body.setColorAt(1, fill);
            painter.setBrush(body);
            painter.drawRoundedRect(track, radius, radius);
            QLinearGradient edge(track.topLeft(), track.bottomLeft());
            if (c.dark) {
                edge.setColorAt(0, QColor(255, 255, 255, checked ? 130 : 90));
                edge.setColorAt(0.5, QColor(255, 255, 255, 30));
                edge.setColorAt(1, QColor(255, 255, 255, checked ? 80 : 55));
            } else {
                edge.setColorAt(0, QColor(0, 0, 0, 46));
                edge.setColorAt(1, QColor(0, 0, 0, 20));
            }
            painter.setPen(QPen(edge, 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(track.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5, radius - 0.5);
        } else {
            painter.setBrush(fill);
            painter.drawRoundedRect(track, radius, radius);
        }
        // A drop of glass is a little wider than high
        const qreal height = track.height() - 5;
        QRectF knob(0, track.top() + 2.5, glass ? height + 4 : height, height);
        knob.moveLeft(checked ? track.right() - 2.5 - knob.width() : track.left() + 2.5);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 40));
        painter.drawRoundedRect(knob.translated(0, 0.8), height / 2, height / 2);
        painter.setBrush(checked || !glass || !c.dark ? QColor(255, 255, 255) : QColor(226, 226, 234));
        painter.drawRoundedRect(knob, height / 2, height / 2);
    }

    QString rgbaCss(const QColor& color, qreal alpha)
    {
        return QStringLiteral("rgba(%1, %2, %3, %4)")
            .arg(color.red())
            .arg(color.green())
            .arg(color.blue())
            .arg(QString::number(std::clamp(alpha, 0.0, 1.0), 'f', 3));
    }

    // The messages of the engine bring loud boxes of their own. Here they look like WidgetNotice.
    void restyleNotice(QFrame* content, KMessageWidget* notice)
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        QColor tint = c.accent;
        QColor sign;
        switch (notice->messageType()) {
        case KMessageWidget::Positive:
            tint = QColor(QStringLiteral("#6fcf97"));
            break;
        case KMessageWidget::Warning:
            tint = QColor(QStringLiteral("#f2c94c"));
            sign = c.dark ? tint : QColor(QStringLiteral("#a87400"));
            break;
        case KMessageWidget::Error:
            tint = sign = c.dangerText;
            break;
        default:
            break;
        }
        const auto look =
            QStringLiteral(".QFrame { background: %1; border: 1px solid %2; border-radius: 10px;"
                           " margin: 0; padding: 6px 8px; }"
                           ".QLabel { color: %3; background: transparent; }")
                .arg(rgbaCss(tint, c.dark ? 0.12 : 0.18), rgbaCss(tint, c.dark ? 0.35 : 0.7), c.primaryText.name());
        if (content->styleSheet() != look) {
            notice->setIcon(sign.isValid() ? icons()->icon(QStringLiteral("ui-caution"), true, sign) : QIcon());
            content->setStyleSheet(look);
        }
    }

    // Drawn once for each size, it is needed again with every step of the pointer
    void paintMenuShadow(QPainter& painter, const QWidget* menu)
    {
        const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        const qreal ratio = menu->devicePixelRatioF();
        const auto key = QStringLiteral("menuShadow|%1|%2|%3|%4")
                             .arg(menu->width())
                             .arg(menu->height())
                             .arg(ratio)
                             .arg((dark ? 1 : 0) + 2 * menuRadius());
        QPixmap shadow;
        if (!QPixmapCache::find(key, &shadow)) {
            shadow = QPixmap((QSizeF(menu->size()) * ratio).toSize());
            shadow.setDevicePixelRatio(ratio);
            shadow.fill(Qt::transparent);
            constexpr int M = Popups::Shadow;
            const auto panel = QRectF(menu->rect()).adjusted(M, M, -M, -M);
            QPainter soft(&shadow);
            soft.setRenderHint(QPainter::Antialiasing);
            soft.setPen(Qt::NoPen);
            soft.setBrush(QColor(0, 0, 0, dark ? 11 : 5));
            for (int i = 0; i < M - 3; ++i) {
                soft.drawRoundedRect(panel.adjusted(-i, -i + 3, i, i + 3), menuRadius() + i, menuRadius() + i);
            }
            // The narrow dark line between two menus
            soft.setBrush(QColor(0, 0, 0, dark ? 90 : 12));
            soft.drawRoundedRect(panel.adjusted(-1, -1, 1, 1), menuRadius() + 1, menuRadius() + 1);
            // Nothing below the menu itself, which may be see-through
            soft.setCompositionMode(QPainter::CompositionMode_Clear);
            soft.drawRoundedRect(panel.adjusted(0.5, 0.5, -0.5, -0.5), menuRadius(), menuRadius());
            soft.end();
            QPixmapCache::insert(key, shadow);
        }
        painter.drawPixmap(0, 0, shadow);
    }

    QColor blend(const QColor& a, const QColor& b, qreal weightA);

    // Round and of the same size in both states, which borders of a style sheet are not
    void paintRadio(const QRadioButton* button)
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        QStyleOptionButton option;
        option.initFrom(button);
        option.text = button->text();
        option.icon = button->icon();
        option.iconSize = button->iconSize();
        const auto text = button->isEnabled() ? c.primaryText : blend(c.primaryText, c.cardBg, c.dark ? 0.58 : 0.50);
        option.palette.setColor(QPalette::WindowText, text);
        option.palette.setColor(QPalette::ButtonText, text);
        const auto place = button->style()->subElementRect(QStyle::SE_RadioButtonIndicator, &option, button);
        QPainter painter(const_cast<QRadioButton*>(button));
        auto label = option;
        label.rect = button->style()->subElementRect(QStyle::SE_RadioButtonContents, &option, button);
        button->style()->drawControl(QStyle::CE_RadioButtonLabel, &label, &painter, button);

        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(button->isEnabled() ? 1.0 : 0.5);
        QRectF circle(0, 0, 16, 16);
        circle.moveCenter(QRectF(place).center());
        // Everything stays inside of the circle, there is no room around it
        const bool focused = button->hasFocus() && button->window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const bool lit = button->isEnabled() && (button->underMouse() || focused);
        if (button->isChecked()) {
            if (focused) {
                painter.setPen(QPen(c.linkText, 1.5));
                painter.drawEllipse(circle.adjusted(0.75, 0.75, -0.75, -0.75));
                circle.adjust(2.5, 2.5, -2.5, -2.5);
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(c.accent);
            painter.drawEllipse(circle);
            painter.setBrush(c.accentText);
            painter.drawEllipse(circle.center(), 3, 3);
        } else {
            painter.setPen(QPen(lit ? c.accent : blend(c.primaryText, c.cardBg, c.dark ? 0.38 : 0.34), 1));
            painter.setBrush(c.paneBg);
            painter.drawEllipse(circle.adjusted(0.5, 0.5, -0.5, -0.5));
        }
    }

    class MenuPolish : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::Paint && object->property("role") == QLatin1String("switch")) {
                if (const auto* box = qobject_cast<QCheckBox*>(object)) {
                    paintSwitch(box);
                    return true;
                }
            }
            if (event->type() == QEvent::Show || event->type() == QEvent::StyleChange) {
                auto* notice = object->isWidgetType() ? qobject_cast<KMessageWidget*>(object->parent()) : nullptr;
                if (auto* content = notice ? qobject_cast<QFrame*>(object) : nullptr) {
                    restyleNotice(content, notice);
                }
            }
            if (event->type() == QEvent::Paint && object->isWidgetType()) {
                const auto* window = static_cast<QWidget*>(object)->window();
                if (window != object && window != m_rendered && window->property(PictureKey).isValid()) {
                    return true; // Already in the picture that fades in
                }
            }
            if (event->type() == QEvent::Paint) {
                if (const auto* radio = qobject_cast<QRadioButton*>(object)) {
                    paintRadio(radio);
                    return true;
                }
            }
            if (event->type() == QEvent::Paint && isMenu(object)) {
                auto* menu = static_cast<QWidget*>(object);
                if (m_rendered != menu && paintFading(menu)) {
                    return true;
                }
                QPainter painter(menu);
                paintMenuShadow(painter, menu);
                if (!qobject_cast<QMenu*>(menu) && !Glass::on()) {
                    // Style sheets leave out the background of a see-through window that is no menu
                    const auto c = ModernTheme::colors(QApplication::palette());
                    constexpr qreal M = Popups::Shadow + 0.5;
                    painter.setRenderHint(QPainter::Antialiasing);
                    painter.setPen(c.cardBorder);
                    painter.setBrush(c.cardBg);
                    painter.drawRoundedRect(QRectF(menu->rect()).adjusted(M, M, -M, -M), menuRadius(), menuRadius());
                }
            }
            if ((event->type() == QEvent::Show || event->type() == QEvent::Resize) && isMenu(object)) {
                auto* menu = static_cast<QWidget*>(object);
                constexpr int M = Popups::Shadow;
                if (auto* handle = menu->windowHandle()) {
                    // The shadow lies over other things that can be clicked
                    handle->setMask(QRegion(menu->rect().adjusted(M, M, -M, -M)));
                }
                if (event->type() == QEvent::Show) {
                    Glass::attach(menu, menuRadius(), M);
                    fadeIn(menu);
                }
            }
            if (event->type() == QEvent::Paint) {
                if (!object->isWidgetType() || !Glass::on()) {
                    return false;
                }
                const bool menu = isMenu(object);
                if (menu || object->objectName() == QLatin1String("vaultBar")) {
                    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
                    auto* widget = static_cast<QWidget*>(object);
                    if (menu) {
                        Glass::pane(widget,
                                    menuRadius(),
                                    Popups::Shadow,
                                    dark ? QColor(24, 24, 32, 165) : QColor(255, 255, 255, 178),
                                    dark ? QColor(255, 255, 255, 62) : QColor(0, 0, 0, 42));
                    } else {
                        // With the pointer on the name the edge lights up, nothing appears inside
                        const bool active = widget->property("active").toBool();
                        auto edge = QApplication::palette().color(QPalette::Highlight);
                        edge.setAlpha(dark ? 190 : 230);
                        Glass::pane(widget,
                                    std::min({20.0, widget->width() / 2.0, widget->height() / 2.0}),
                                    0,
                                    dark ? QColor(0, 0, 0, active ? 96 : 72)
                                         : QColor(255, 255, 255, active ? 190 : 140),
                                    active ? edge
                                    : dark ? QColor(255, 255, 255, 62)
                                           : QColor(0, 0, 0, 42));
                    }
                } else if (static_cast<QWidget*>(object)->style()->inherits("QStyleSheetStyle")) {
                    Glass::control(static_cast<QWidget*>(object));
                }
                return false;
            }
            if (event->type() != QEvent::Polish && event->type() != QEvent::Show) {
                return false;
            }
            if (s_compactView && event->type() == QEvent::Show && object->isWidgetType()) {
                respaceWidget(static_cast<QWidget*>(object));
            }
            auto* menu = qobject_cast<QMenu*>(object);
            if (!menu || !menu->style()->inherits("QStyleSheetStyle")) {
                return false;
            }
            if (event->type() == QEvent::Polish) {
                // Without this the area outside of the rounded corners is filled
                menu->setAttribute(Qt::WA_TranslucentBackground);
                return false;
            }

            for (auto* action : menu->actions()) {
                const auto icon = action->icon();
                // Only single-color icons take the color of the text
                if (icon.isMask() && action->property(IconKey).toLongLong() != icon.cacheKey()) {
                    QIcon menuIcon(new MenuIconEngine(icon));
                    menuIcon.setIsMask(true);
                    action->setIcon(menuIcon);
                    action->setProperty(IconKey, menuIcon.cacheKey());
                }
            }
            return false;
        }

    private:
        static constexpr const char* IconKey = "menuIconKey";
        static constexpr const char* FadeKey = "menuFadeStart";
        static constexpr const char* PictureKey = "menuFadePicture";
        static constexpr const char* BehindKey = "menuFadeBehind";

        // Also the help of the search, which opens like one
        static bool isMenu(const QObject* object)
        {
            if (!object->isWidgetType()) {
                return false;
            }
            return (qobject_cast<const QMenu*>(object)
                    && static_cast<const QWidget*>(object)->style()->inherits("QStyleSheetStyle"))
                   || object->objectName() == QLatin1String("searchHelpPopup");
        }

        // Wayland has no opacity for windows, so the first pictures are painted fainter. The menu works all the time.
        // The blur of the compositor can't fade, it would be a dark block that waits for its menu. So a glass menu
        // comes with a blurred picture of its own, which melts away over the real blur once it hides everything.
        void fadeIn(QWidget* menu)
        {
            menu->setProperty(BehindKey, {});
            menu->setProperty(FadeKey, {});
            if (!menu->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, menu)) {
                return;
            }
            if (Glass::on()) {
                const auto behind = Glass::behind(menu);
                if (behind.isNull()) {
                    return;
                }
                menu->setProperty(BehindKey, behind);
                Glass::setBlurred(menu, false);
            }
            if (!m_clock.isValid()) {
                m_clock.start();
            }
            menu->setProperty(FadeKey, -1); // Counts from the first picture
            auto* timer = menu->findChild<QTimer*>(QStringLiteral("menuFade"), Qt::FindDirectChildrenOnly);
            if (!timer) {
                timer = new QTimer(menu);
                timer->setObjectName(QStringLiteral("menuFade"));
                timer->setInterval(4);
                connect(timer, &QTimer::timeout, menu, [this, menu, timer] {
                    const qreal done = faded(menu);
                    if (done >= 1) {
                        Glass::setBlurred(menu, true);
                    }
                    if (done >= fadeEnd(menu) || !menu->isVisible()) {
                        timer->stop();
                        for (const auto* key : {FadeKey, PictureKey, BehindKey}) {
                            menu->setProperty(key, {});
                        }
                    } else {
                        takePicture(menu);
                    }
                    menu->update();
                });
            }
            takePicture(menu);
            timer->start();
        }

        // Never while the menu is being painted: Qt doesn't paint a widget inside of its own painting
        void takePicture(QWidget* menu)
        {
            const qreal ratio = menu->devicePixelRatioF();
            QPixmap picture((QSizeF(menu->size()) * ratio).toSize());
            picture.setDevicePixelRatio(ratio);
            picture.fill(Qt::transparent);
            const auto behind = menu->property(BehindKey).value<QPixmap>();
            if (!behind.isNull()) {
                constexpr qreal M = Popups::Shadow;
                QPainter painter(&picture);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setPen(Qt::NoPen);
                painter.setBrush(QBrush(behind));
                painter.setOpacity(std::clamp((fadeEnd(menu) - faded(menu)) / Melting, 0.0, 1.0));
                painter.drawRoundedRect(QRectF(menu->rect()).adjusted(M, M, -M, -M), menuRadius(), menuRadius());
            }
            m_rendered = menu;
            menu->render(&picture, {}, {}, QWidget::DrawChildren);
            m_rendered = nullptr;
            menu->setProperty(PictureKey, picture);
        }

        // In lengths of the fade
        static qreal fadeEnd(const QWidget* menu)
        {
            return menu->property(BehindKey).isValid() ? 1 + Melting : 1;
        }

        qreal faded(const QWidget* menu) const
        {
            constexpr qreal Duration = 150;
            const auto start = menu->property(FadeKey);
            if (start.isValid() && start.toLongLong() < 0) {
                return 0;
            }
            return start.isValid() ? qreal(m_clock.elapsed() - start.toLongLong()) / Duration : 1 + Melting;
        }

        bool paintFading(QWidget* menu)
        {
            if (menu->property(FadeKey).toLongLong() < 0) {
                menu->setProperty(FadeKey, m_clock.elapsed());
            }
            // To the end the picture has to match the blur, which changes with the timer
            if (!menu->property(PictureKey).isValid()) {
                return false;
            }
            QPainter painter(menu);
            painter.setOpacity(std::min(faded(menu), 1.0));
            painter.drawPixmap(0, 0, menu->property(PictureKey).value<QPixmap>());
            return true;
        }

        static constexpr qreal Melting = 0.8;
        QElapsedTimer m_clock;
        const QWidget* m_rendered = nullptr;
    };

    QColor blend(const QColor& a, const QColor& b, qreal weightA)
    {
        const qreal t = std::clamp(weightA, 0.0, 1.0);
        return QColor::fromRgbF(a.redF() * t + b.redF() * (1.0 - t),
                                a.greenF() * t + b.greenF() * (1.0 - t),
                                a.blueF() * t + b.blueF() * (1.0 - t),
                                a.alphaF() * t + b.alphaF() * (1.0 - t));
    }

    QString css(const QColor& color)
    {
        return color.name(QColor::HexArgb);
    }

} // namespace

namespace ModernTheme
{
    QString plainToolTip(const QString& text)
    {
        return Qt::mightBeRichText(text) ? Qt::convertFromPlainText(text, Qt::WhiteSpaceNormal) : text;
    }

    QString vaultName(const QString& path)
    {
        const QFileInfo file(path);
        const bool known = file.suffix().compare(QLatin1String("kdbx"), Qt::CaseInsensitive) == 0;
        return known && !file.completeBaseName().isEmpty() ? file.completeBaseName() : file.fileName();
    }

    void makeHeading(QAction* action)
    {
        action->setEnabled(false);
        auto font = QApplication::font("QMenu");
        font.setPointSizeF(8.5);
        font.setWeight(QFont::DemiBold);
        action->setFont(font);
    }

    QString plainActionText(QString text)
    {
        return text.replace(QLatin1Char('&'), QLatin1String("&&"));
    }

    ModernColors colors(const QPalette& palette)
    {
        ModernColors c;
        const auto highlight = palette.color(QPalette::Highlight);
        const auto highlightedText = palette.color(QPalette::HighlightedText);

        // Quiet neutrals. Only the accent comes from the palette, so that color means "selected" or "act here".
        c.dark = palette.color(QPalette::Window).lightness() < 128;
        const auto pick = [&c](const char* dark, const char* light) {
            return QColor(QLatin1String(c.dark ? dark : light));
        };
        c.windowBg = pick("#232327", "#f4f4f7");
        c.paneBg = pick("#1b1b1e", "#ffffff");
        c.cardBg = pick("#29292e", "#ffffff");
        c.cardBorder = pick("#3a3a41", "#dadae1");
        c.divider = pick("#2b2b30", "#ebebef");
        c.pillBg = pick("#2d2d33", "#f0f0f4");
        c.hoverBg = pick("#29292e", "#efeff3");
        c.primaryText = pick("#ebebef", "#1c1c21");
        c.labelText = pick("#a3a3ad", "#62626c");
        c.infoText = pick("#8a8a95", "#73737e");
        c.linkText = pick("#8db4ff", "#1f5fd0");
        c.accent = highlight;
        c.accentText = highlightedText;
        c.selectionBg = blend(c.accent, c.paneBg, c.dark ? 0.22 : 0.20);
        c.sidebarSelectionBg = pick("#36363d", "#e3e3e9");
        if (Glass::on()) {
            // Glass: everything that lies on a pane is a little light or shade, not a color of its own
            const auto veil = [&c](qreal dark, qreal light) {
                return c.dark ? QColor::fromRgbF(1, 1, 1, float(dark)) : QColor::fromRgbF(0, 0, 0, float(light));
            };
            c.cardBorder = veil(0.17, 0.14);
            c.divider = veil(0.09, 0.08);
            c.pillBg = veil(0.10, 0.07);
            c.hoverBg = veil(0.08, 0.06);
            c.sidebarSelectionBg = veil(0.16, 0.12);
            c.selectionBg = c.accent;
            c.selectionBg.setAlphaF(0.30f);
            c.labelText = pick("#c3c3cd", "#4a4a54");
            c.infoText = pick("#b0b0bb", "#5a5a65");
        }

        c.strengthBad = c.dark ? QColor(QStringLiteral("#f27474")) : QColor(QStringLiteral("#c93737"));
        c.strengthWeak = c.dark ? QColor(QStringLiteral("#f0a44b")) : QColor(QStringLiteral("#b86614"));
        c.strengthGood = c.dark ? QColor(QStringLiteral("#56c27f")) : QColor(QStringLiteral("#277e4b"));
        c.strengthExcellent = c.dark ? QColor(QStringLiteral("#5ed18f")) : QColor(QStringLiteral("#1a6b3d"));
        c.dangerText = c.dark ? QColor(QStringLiteral("#ff8a8a")) : QColor(QStringLiteral("#b92b2b"));
        c.dangerBg = rgbaCss(c.dangerText, c.dark ? 0.18 : 0.12).isEmpty() ? c.pillBg : c.dangerText;
        c.dangerBg.setAlphaF(c.dark ? 0.18 : 0.12);
        return c;
    }

    QString strengthQualityName(VaultSession::PasswordStrength::Quality quality)
    {
        switch (quality) {
        case VaultSession::PasswordStrength::Quality::Bad:
            return QStringLiteral("bad");
        case VaultSession::PasswordStrength::Quality::Poor:
            return QStringLiteral("poor");
        case VaultSession::PasswordStrength::Quality::Weak:
            return QStringLiteral("weak");
        case VaultSession::PasswordStrength::Quality::Good:
            return QStringLiteral("good");
        case VaultSession::PasswordStrength::Quality::Excellent:
            return QStringLiteral("excellent");
        case VaultSession::PasswordStrength::Quality::Empty:
            return QStringLiteral("empty");
        }
        return QStringLiteral("empty");
    }

    QColor strengthColor(const ModernColors& c, VaultSession::PasswordStrength::Quality quality)
    {
        switch (quality) {
        case VaultSession::PasswordStrength::Quality::Empty:
            return c.infoText;
        case VaultSession::PasswordStrength::Quality::Bad:
        case VaultSession::PasswordStrength::Quality::Poor:
            return c.strengthBad;
        case VaultSession::PasswordStrength::Quality::Weak:
            return c.strengthWeak;
        case VaultSession::PasswordStrength::Quality::Good:
            return c.strengthGood;
        case VaultSession::PasswordStrength::Quality::Excellent:
            return c.strengthExcellent;
        }
        return c.infoText;
    }

    QString strengthPillStylesheet(const ModernColors& c, VaultSession::PasswordStrength::Quality quality)
    {
        return QStringLiteral("background: %1; color: %2; border: 1px solid %3; border-radius: %4px; "
                              "padding: 2px 8px; font-size: 8.5pt; font-weight: 600;")
            .arg(c.pillBg.name(QColor::HexArgb), strengthColor(c, quality).name(), c.cardBorder.name(QColor::HexArgb))
            .arg(RadiusControl);
    }

    QString strengthProgressBarStylesheet(const ModernColors& c, VaultSession::PasswordStrength::Quality quality)
    {
        return QStringLiteral("QProgressBar { background: %1; border: none; border-radius: %3px; }"
                              "QProgressBar::chunk { background: %2; border-radius: %3px; }")
            .arg(c.divider.name(QColor::HexArgb), strengthColor(c, quality).name())
            .arg(RadiusTrack);
    }

    void installMenuPolish()
    {
        static QPointer<MenuPolish> polish;
        if (!polish) {
            polish = new MenuPolish(qApp);
            qApp->installEventFilter(polish);
        }
    }

    bool compactView()
    {
        return s_compactView;
    }

    void setCompactView(bool compact)
    {
        if (s_compactView == compact) {
            return;
        }
        s_compactView = compact;
        for (auto* widget : QApplication::allWidgets()) {
            respaceWidget(widget);
        }
    }

    void setStripedRows(bool striped)
    {
        s_stripedRows = striped;
    }

    void paintNarrowLine(QPainter* painter, const QRect& row)
    {
        const auto c = colors(QApplication::palette());
        painter->fillRect(QRectF(row.left() + 8, row.top() + ModernTheme::NarrowTitleHeight / 2, 18, 1),
                          c.dark || Glass::on() ? c.cardBorder : c.cardBorder.darker(104));
    }

    // Without the empty border. Pictures have borders of different widths, not even the same on all sides, and would
    // look small or out of line next to others.
    static QPixmap withoutBorder(const QPixmap& icon)
    {
        static QHash<qint64, QRect> known;
        auto found = known.constFind(icon.cacheKey());
        if (found == known.cend()) {
            const auto image = icon.toImage().convertToFormat(QImage::Format_ARGB32);
            int left = image.width();
            int right = -1;
            int top = image.height();
            int bottom = -1;
            for (int y = 0; y < image.height(); ++y) {
                const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
                for (int x = 0; x < image.width(); ++x) {
                    if (qAlpha(line[x]) > 25) {
                        left = std::min(left, x);
                        right = std::max(right, x);
                        top = std::min(top, y);
                        bottom = std::max(bottom, y);
                    }
                }
            }
            if (known.size() > 4000) {
                known.clear();
            }
            const auto seen = right < 0 ? image.rect() : QRect(QPoint(left, top), QPoint(right, bottom));
            found = known.insert(icon.cacheKey(), seen);
        }
        return *found == QRect(QPoint(0, 0), icon.size()) ? icon : icon.copy(*found);
    }

    QPixmap fitIcon(const QPixmap& whole, int size, qreal devicePixelRatio)
    {
        if (whole.isNull()) {
            return {};
        }
        const auto icon = withoutBorder(whole);
        const auto fitted = icon.size().scaled(QSize(size, size) * devicePixelRatio, Qt::KeepAspectRatio);
        auto result =
            fitted == icon.size() ? icon : icon.scaled(fitted, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        result.setDevicePixelRatio(devicePixelRatio);
        return result;
    }

    void drawTileIcon(QPainter* painter, const QRect& tile, const QPixmap& icon, int size)
    {
        const auto fitted = fitIcon(icon, size, painter->device()->devicePixelRatioF());
        const auto fittedSize = fitted.deviceIndependentSize();
        const auto center = QRectF(tile).center();
        painter->drawPixmap(QPointF(center.x() - fittedSize.width() / 2, center.y() - fittedSize.height() / 2), fitted);
    }

    void paintIcon(QPainter* painter, const QRect& rect, const QIcon& icon, const QColor& color)
    {
        const auto ratio = painter->device()->devicePixelRatioF();
        auto pixmap = icon.pixmap(rect.size(), ratio);
        if (icon.isMask() && !pixmap.isNull()) {
            QPainter tint(&pixmap);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(QRectF(QPointF(0, 0), pixmap.deviceIndependentSize()), color);
        }
        painter->drawPixmap(rect, pixmap);
    }

    QIcon tintedIcon(const QIcon& icon, const QSize& size, const QColor& color)
    {
        QIcon tinted;
        for (const int ratio : {1, 2, 3}) {
            QPixmap pixmap(size * ratio);
            pixmap.setDevicePixelRatio(ratio);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            paintIcon(&painter, QRect(QPoint(0, 0), size), icon, color);
            painter.end();
            tinted.addPixmap(pixmap);
        }
        return tinted;
    }

    QIcon chevron(bool up)
    {
        return QIcon(QStringLiteral(":/modern/icons/chevron-%1-%2.svg")
                         .arg(up ? QStringLiteral("up") : QStringLiteral("down"),
                              colors(QApplication::palette()).dark ? QStringLiteral("dark") : QStringLiteral("light")));
    }

    QIcon plusIcon(const QColor& color)
    {
        constexpr int Size = 16;
        QIcon icon;
        for (const int ratio : {1, 2, 3}) {
            QPixmap pixmap(QSize(Size, Size) * ratio);
            pixmap.setDevicePixelRatio(ratio);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(color, 2.6, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(8, 2.3), QPointF(8, 13.7));
            painter.drawLine(QPointF(2.3, 8), QPointF(13.7, 8));
            painter.end();
            icon.addPixmap(pixmap);
        }
        return icon;
    }

    QColor onAccent(const ModernColors& c)
    {
        return Glass::on() ? c.primaryText : c.accentText;
    }

    QString dialogBackground(const ModernColors& c)
    {
        return Glass::on() ? QStringLiteral("transparent") : css(c.paneBg);
    }

    QString cardBackground(const ModernColors& c)
    {
        if (!Glass::on()) {
            return css(c.windowBg);
        }
        return c.dark ? QStringLiteral("rgba(0,0,0,0.20)") : QStringLiteral("rgba(255,255,255,0.55)");
    }

    // Buttons and fields are painted by Glass::control, so their own background and border go
    QString withoutPlates(const QString& css)
    {
        if (!Glass::on()) {
            return css;
        }
        static const QRegularExpression rule(QStringLiteral("([^{}]*)\\{([^{}]*)\\}"));
        static const QRegularExpression ours(
            QStringLiteral("\\b(QPushButton|QLineEdit|QPlainTextEdit|QComboBox|QSpinBox|QDateTimeEdit)\\b"));
        static const QRegularExpression back(QStringLiteral("background(-color)?:[^;]*;"));
        static const QRegularExpression edge(QStringLiteral("(border(?:-\\w+)?: ?[\\d.]+px solid )[^;]*;"));
        static const QRegularExpression edgeColor(QStringLiteral("border-color:[^;]*;"));
        QString result;
        result.reserve(css.size());
        auto it = rule.globalMatch(css);
        while (it.hasNext()) {
            const auto match = it.next();
            const auto who = match.captured(1);
            auto what = match.captured(2);
            if (who.contains(ours) && !who.contains(QLatin1String("::"))
                && !who.contains(QLatin1String("QAbstractItemView")) && !who.contains(QLatin1String("#windowClose"))) {
                what.replace(back, QStringLiteral("background: transparent;"));
                what.replace(edge, QStringLiteral("\\1transparent;"));
                what.replace(edgeColor, QStringLiteral("border-color: transparent;"));
            }
            result += who + QLatin1Char('{') + what + QLatin1Char('}');
        }
        return result;
    }

    QString buildStylesheet(const ModernColors& c)
    {
        ensureModernResources();
        const QString chevronDown = c.dark ? QStringLiteral(":/modern/icons/chevron-down-dark.svg")
                                           : QStringLiteral(":/modern/icons/chevron-down-light.svg");
        const QString chevronUp = c.dark ? QStringLiteral(":/modern/icons/chevron-up-dark.svg")
                                         : QStringLiteral(":/modern/icons/chevron-up-light.svg");

        const auto baseCss = QStringLiteral(R"(
            QWidget#modernBody {
                background: %6;
                color: %2;
            }
            QWidget#sidebarPane {
                background: %1;
            }
            QDialog#modernDialog, QDialog[modernDialog="true"] {
                background: %1;
                color: %2;
            }
            QLabel[role="paneTitle"] {
                color: %2;
                font-weight: 600;
                font-size: 12pt;
            }
            QLabel[role="entryTitle"] {
                color: %2;
                font-weight: 600;
                font-size: 17pt;
            }
            QLabel[role="sectionHeader"] {
                color: %2;
                font-weight: 600;
                font-size: 10pt;
            }
            QLabel[role="fieldLabel"] {
                color: %3;
                font-size: 10pt;
            }
            QLabel[role="fieldValue"] {
                color: %2;
                font-size: 10pt;
            }
            QLabel[role="fieldMono"] {
                color: %2;
                font-size: 10pt;
            }
            QLabel[role="totpCode"] {
                color: %2;
                font-weight: 600;
                font-size: 15pt;
            }
            QLabel[role="urlValue"] {
                color: %5;
                font-size: 10pt;
            }
            QLabel[role="infoText"] {
                color: %4;
                font-size: 9pt;
            }
            QLabel[role="errorText"], QLabel#editorError {
                color: %11;
                font-size: 9pt;
                font-weight: 600;
            }
            QTreeWidget#groupTree, QListWidget#entryList, QListWidget#keyringList {
                background: transparent;
                border: none;
                padding: 0px;
                outline: 0;
            }
            QListWidget#entryList, QListWidget#keyringList {
                padding-right: 10px;
            }
            QListWidget#customFieldsList {
                background: transparent;
                color: %2;
                border: none;
                padding: 0px;
                outline: 0;
            }
            QListWidget#iconStandardList,
            QListWidget#iconCustomList,
            QListView#iconSymbolList,
            QListView#iconLogoList {
                background: transparent;
                color: %2;
                border: none;
                outline: 0;
            }
            QListWidget#iconStandardList::item,
            QListWidget#iconCustomList::item,
            QListView#iconSymbolList::item,
            QListView#iconLogoList::item {
                border-radius: 8px;
                padding: 4px;
            }
            QListWidget#iconStandardList::item:hover,
            QListWidget#iconCustomList::item:hover,
            QListView#iconSymbolList::item:hover,
            QListView#iconLogoList::item:hover {
                background: %14;
            }
            QListWidget#iconStandardList::item:selected,
            QListWidget#iconCustomList::item:selected,
            QListView#iconSymbolList::item:selected,
            QListView#iconLogoList::item:selected {
                background: %12;
                color: %15;
            }
            QScrollArea#detailScroll, QWidget#detailViewport, QWidget#entryDetails,
            QScrollArea#keyringScroll, QWidget#keyringViewport, QWidget#keyringDetails,
            QScrollArea#unlockScroll, QWidget#unlockViewport, QWidget#typeFields {
                background: transparent;
                border: none;
            }
            QSplitter::handle {
                background: %9;
            }
            QFrame#fieldCard, QFrame#batchSelectionCard, QFrame#detailSshKeyCard {
                background: transparent;
                border: none;
            }
            QFrame#qrFrame {
                background: #ffffff;
                border: 1px solid %7;
                border-radius: 10px;
            }
            QFrame#fieldDivider {
                background: %9;
                border: none;
                min-height: 1px;
                max-height: 1px;
            }
            QFrame#entryIconTile {
                background: transparent;
                border: none;
            }
            QWidget[role="generatorDrawer"] {
                background: %6;
                border: 1px solid %7;
                border-radius: 8px;
            }
            QLineEdit, QPlainTextEdit, QComboBox, QSpinBox, QDateTimeEdit {
                background: %6;
                color: %2;
                border: 1px solid %7;
                border-radius: 6px;
                padding: 5px 8px;
            }
            QTextEdit#noteText {
                background: transparent;
                color: %2;
                border: none;
                padding: 0px;
            }
            QPlainTextEdit {
                background-color: %6;
                padding: 6px 8px;
            }
            QLineEdit:disabled, QPlainTextEdit:disabled, QComboBox:disabled, QSpinBox:disabled, QDateTimeEdit:disabled {
                color: %4;
                border: 1px solid %9;
            }
            QComboBox QAbstractItemView {
                background: %8;
                color: %2;
                border: 1px solid %7;
                padding: 4px;
                outline: 0;
                selection-background-color: %12;
                selection-color: %15;
            }
            QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QSpinBox:focus, QDateTimeEdit:focus {
                border: 1px solid %12;
            }
            QLabel#badgePill, QLabel#tagPill, QLabel#viewExpiryPill {
                background: %10;
                color: %3;
                border: none;
                border-radius: 6px;
                padding: 2px 8px;
                font-size: 9pt;
            }
            QLabel#viewExpiryPill[soon="true"] {
                background: %17;
                color: %20;
            }
            QLabel#expiredPill {
                background: %13;
                color: %11;
                border: none;
                border-radius: 6px;
                padding: 2px 8px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QLabel#strengthPill {
                background: %10;
                border: 1px solid %7;
                border-radius: 6px;
                padding: 2px 8px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QPushButton {
                background: %10;
                color: %2;
                border: 1px solid transparent;
                border-radius: 6px;
                padding: 4px 10px;
            }
            QPushButton:hover {
                background: %7;
                border: 1px solid transparent;
            }
            QPushButton:disabled {
                background: transparent;
                color: %4;
                border: 1px solid transparent;
            }
            QPushButton[role="primaryAction"], QPushButton:default {
                background: %12;
                color: %15;
                border: 1px solid transparent;
                border-radius: 6px;
            }
            /* Not for every default button: the one that is pressed becomes it, and would no longer have room */
            QPushButton[role="primaryAction"] {
                font-weight: 600;
                padding: 4px 12px;
            }
            QPushButton[role="primaryAction"]:hover, QPushButton:default:hover {
                background: %16;
                border: 1px solid transparent;
            }
            QPushButton[role="primaryAction"]:disabled, QPushButton:default:disabled {
                background: %10;
                color: %4;
                border: 1px solid %9;
            }
            QPushButton[role="subtleAction"] {
                background: %10;
                color: %2;
                border: 1px solid transparent;
                border-radius: 6px;
                padding: 4px 10px;
            }
            QPushButton[role="subtleAction"]:hover {
                background: %7;
                border: 1px solid transparent;
            }
            QPushButton[role="subtleAction"]:checked {
                background: %12;
                color: %15;
                border: 1px solid transparent;
            }
            QPushButton[role="subtleAction"]:disabled {
                background: transparent;
                color: %4;
                border: 1px solid transparent;
            }
            QPushButton[role="dangerAction"] {
                background: %13;
                color: %11;
                border: 1px solid %13;
                border-radius: 6px;
                padding: 4px 10px;
                font-weight: 600;
            }
            QPushButton[role="dangerAction"]:hover {
                background: %13;
                border: 1px solid %11;
            }
            QPushButton[role="dangerAction"]:disabled {
                background: transparent;
                color: %4;
                border: 1px solid %9;
            }
            QPushButton[role="filterChip"] {
                background: %10;
                color: %3;
                border: 1px solid transparent;
                border-radius: 6px;
                padding: 3px 11px;
                min-height: 20px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QPushButton[role="filterChip"]:hover {
                background: %14;
                color: %2;
            }
            QPushButton[role="filterChip"]:checked {
                background: %12;
                color: %15;
                border: 1px solid %12;
                font-weight: 600;
            }
            QScrollArea#quickFilterChipScroll, QWidget#quickFilterChipContainer {
                background: transparent;
                border: none;
            }
            QPushButton#sortButton {
                border-radius: 16px;
                padding: 0px;
            }
            QPushButton#sortButton::menu-indicator {
                image: none;
                width: 0px;
            }
            QPushButton#viewFavoriteButton, QPushButton#viewMoreButton {
                border-radius: 15px;
                padding: 0px;
            }
            QPushButton#viewFavoriteButton[favorite="true"] {
                background: %10;
                border-color: %17;
            }
            QPushButton#viewFavoriteButton[favorite="true"]:hover {
                background: %7;
                border-color: %18;
            }
            QProgressBar#totpProgressBar, QProgressBar#strengthProgressBar,
            QProgressBar#quickUnlockProgressBar {
                background: %9;
                border: none;
                border-radius: 3px;
            }
            QProgressBar#totpProgressBar::chunk, QProgressBar#strengthProgressBar::chunk,
            QProgressBar#quickUnlockProgressBar::chunk {
                background: %12;
                border-radius: 3px;
            }
            QSlider::groove:horizontal {
                height: 4px;
                background: %9;
                border: none;
                border-radius: 2px;
            }
            QSlider::sub-page:horizontal {
                height: 4px;
                background: %12;
                border: none;
                border-radius: 2px;
            }
            QSlider::handle:horizontal {
                width: 14px;
                height: 14px;
                margin: -5px 0;
                background: %8;
                border: 2px solid %12;
                border-radius: 7px;
            }
            QSlider::handle:horizontal:hover {
                background: %12;
            }
            QMenu {
                background: %8;
                color: %2;
                border: 1px solid %7;
                border-radius: 10px;
                margin: 14px; /* Popups::Shadow */
                padding: 5px;
            }
            QMenu::item {
                padding: 6px 24px 6px 10px;
                border-radius: 5px;
                background: transparent;
            }
            QMenu::icon {
                left: 8px;
            }
            QMenu::item:selected {
                background: %19;
                color: %2;
            }
            QMenu::item:disabled {
                color: %4;
            }
            QMenu::separator {
                height: 1px;
                background: %9;
                margin: 5px 8px;
            }
        )")
                                 .arg(c.windowBg.name(),
                                      c.primaryText.name(),
                                      c.labelText.name(),
                                      c.infoText.name(),
                                      c.linkText.name(),
                                      c.paneBg.name(),
                                      c.cardBorder.name(QColor::HexArgb),
                                      c.cardBg.name(),
                                      c.divider.name(QColor::HexArgb),
                                      c.pillBg.name(QColor::HexArgb),
                                      c.dangerText.name(),
                                      c.accent.name(),
                                      rgbaCss(c.dangerText, c.dark ? 0.18 : 0.10),
                                      c.hoverBg.name(QColor::HexArgb),
                                      c.accentText.name(),
                                      (c.dark ? c.accent.lighter(114) : c.accent.darker(108)).name(),
                                      rgbaCss(QColor(QStringLiteral("#f59e0b")), c.dark ? 0.18 : 0.14),
                                      c.dark ? QStringLiteral("#f59e0b") : QStringLiteral("#d97706"),
                                      blend(c.primaryText, c.cardBg, c.dark ? 0.12 : 0.08).name(),
                                      c.strengthWeak.name());

        const auto controlsCss =
            QStringLiteral(R"(
            QComboBox {
                padding: 5px 26px 5px 8px;
            }
            QComboBox#entrySortCombo {
                border-radius: 6px;
                padding: 3px 22px 3px 8px;
                font-size: 8.5pt;
                min-height: 20px;
            }
            QComboBox::drop-down {
                subcontrol-origin: padding;
                subcontrol-position: top right;
                width: 22px;
                border: none;
                border-top-right-radius: 6px;
                border-bottom-right-radius: 6px;
                background: transparent;
            }
            QComboBox::down-arrow {
                image: url(%1);
                width: 10px;
                height: 10px;
            }
            QComboBox[onlyText="true"] {
                padding: 5px 1px;
            }
            QComboBox[onlyText="true"]::drop-down {
                width: 0px;
            }
            QComboBox[onlyText="true"]::down-arrow {
                image: none;
                width: 0px;
            }
            QDateTimeEdit {
                padding: 5px 26px 5px 8px;
            }
            QDateTimeEdit::drop-down {
                subcontrol-origin: padding;
                subcontrol-position: top right;
                width: 22px;
                border: none;
                border-top-right-radius: 6px;
                border-bottom-right-radius: 6px;
                background: transparent;
            }
            QDateTimeEdit::down-arrow {
                image: url(%1);
                width: 10px;
                height: 10px;
            }
            QCalendarWidget QWidget {
                alternate-background-color: %6;
                background: %11;
                color: %3;
            }
            QCalendarWidget QAbstractItemView:enabled {
                background: %6;
                color: %3;
                selection-background-color: %7;
                selection-color: %10;
            }
            QCalendarWidget QToolButton {
                color: %3;
                background: transparent;
                border: 1px solid transparent;
                border-radius: 5px;
                padding: 4px 6px;
            }
            QCalendarWidget QToolButton:hover {
                background: %8;
            }
            QCalendarWidget QToolButton::menu-indicator {
                image: none;
            }
            QCalendarWidget#dayPicker, QCalendarWidget#dayPicker QWidget {
                alternate-background-color: transparent;
            }
            QCalendarWidget#dayPicker QWidget#qt_calendar_navigationbar,
            QCalendarWidget#dayPicker QAbstractItemView, QCalendarWidget#dayPicker QAbstractItemView:enabled {
                background: transparent;
                selection-background-color: transparent;
            }
            QSpinBox {
                padding: 4px 24px 4px 8px;
            }
            QSpinBox::up-button {
                subcontrol-origin: border;
                subcontrol-position: top right;
                width: 18px;
                margin: 3px 3px 0px 0px;
                border: none;
                border-radius: 3px;
                background: transparent;
            }
            QSpinBox::down-button {
                subcontrol-origin: border;
                subcontrol-position: bottom right;
                width: 18px;
                margin: 0px 3px 3px 0px;
                border: none;
                border-radius: 3px;
                background: transparent;
            }
            QSpinBox::up-button:hover, QSpinBox::down-button:hover {
                background: %8;
            }
            QSpinBox::up-arrow {
                image: url(%2);
                width: 9px;
                height: 9px;
            }
            QSpinBox::down-arrow {
                image: url(%1);
                width: 9px;
                height: 9px;
            }
            QCheckBox {
                spacing: 7px;
                color: %3;
            }
            QCheckBox:disabled {
                color: %9;
            }
            QCheckBox::indicator {
                width: 16px;
                height: 16px;
                border: 1px solid %5;
                border-radius: 4px;
                background: %6;
            }
            QCheckBox::indicator:hover {
                border: 1px solid %7;
            }
            QCheckBox::indicator:checked {
                background: %7;
                border: 1px solid %7;
                image: url(:/modern/icons/checkmark-light.svg);
            }
            QCheckBox::indicator:disabled {
                background: %11;
                border: 1px solid %4;
            }
            QRadioButton {
                spacing: 7px;
                color: %3;
            }
            QRadioButton:disabled {
                color: %9;
            }
            QRadioButton::indicator { /* Painted by paintRadio */
                width: 18px;
                height: 18px;
                border: none;
                background: transparent;
            }
            QPushButton[hasMenu="true"] {
                padding-right: 22px;
            }
            QPushButton::menu-indicator {
                image: url(%1);
                subcontrol-origin: padding;
                subcontrol-position: right center;
                width: 10px;
                height: 10px;
                right: 6px;
            }
        )")
                .arg(chevronDown,
                     chevronUp,
                     c.primaryText.name(),
                     (c.dark ? blend(c.primaryText, c.cardBg, 0.28) : blend(c.primaryText, c.cardBg, 0.24)).name(),
                     (c.dark ? blend(c.primaryText, c.cardBg, 0.38) : blend(c.primaryText, c.cardBg, 0.34)).name(),
                     c.paneBg.name(),
                     c.accent.name(),
                     c.hoverBg.name(QColor::HexArgb),
                     (c.dark ? blend(c.primaryText, c.cardBg, 0.58) : blend(c.primaryText, c.cardBg, 0.50)).name(),
                     c.accentText.name(),
                     c.cardBg.name());

        const auto strengthCss = QStringLiteral(R"(
            QLabel#viewPasswordStrength {
                font-size: 9pt;
                color: %3;
            }
            QLabel#detailSshAgentStatusPill {
                background: %1;
                color: %3;
                border: 1px solid %2;
                border-radius: 6px;
                padding: 2px 8px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QLabel#detailSshAgentStatusPill[agentState="loaded"] {
                color: %6;
                border-color: %6;
            }
            QLabel#viewPasswordStrength[strengthQuality="empty"] {
                color: %3;
            }
            QLabel#viewPasswordStrength[strengthQuality="bad"],
            QLabel#viewPasswordStrength[strengthQuality="poor"] {
                color: %4;
            }
            QLabel#viewPasswordStrength[strengthQuality="weak"] {
                color: %5;
            }
            QLabel#viewPasswordStrength[strengthQuality="good"] {
                color: %6;
            }
            QLabel#viewPasswordStrength[strengthQuality="excellent"] {
                color: %7;
            }
            QProgressBar#strengthProgressBar[strengthQuality="empty"]::chunk {
                background: %3;
            }
            QProgressBar#strengthProgressBar[strengthQuality="bad"]::chunk,
            QProgressBar#strengthProgressBar[strengthQuality="poor"]::chunk {
                background: %4;
            }
            QProgressBar#strengthProgressBar[strengthQuality="weak"]::chunk {
                background: %5;
            }
            QProgressBar#strengthProgressBar[strengthQuality="good"]::chunk {
                background: %6;
            }
            QProgressBar#strengthProgressBar[strengthQuality="excellent"]::chunk {
                background: %7;
            }
        )")
                                     .arg(c.pillBg.name(QColor::HexArgb),
                                          c.cardBorder.name(QColor::HexArgb),
                                          c.infoText.name(),
                                          c.strengthBad.name(),
                                          c.strengthWeak.name(),
                                          c.strengthGood.name(),
                                          c.strengthExcellent.name());

        const auto phase3Css = QStringLiteral(R"(
            QToolButton#searchHelpButton {
                background: %1;
                color: %3;
                border: 1px solid %2;
                border-radius: 6px;
                min-width: 24px;
                min-height: 24px;
                font-weight: 600;
            }
            QToolButton#searchHelpButton:hover {
                background: %4;
                color: %5;
            }
            QToolButton#searchHelpButton:pressed {
                background: %6;
                color: %7;
                border: 1px solid %6;
            }
            QFrame#searchHelpPopup {
                background: %8;
                border: 1px solid %2;
                border-radius: 10px;
                margin: 14px;
            }
        )")
                                   .arg(c.pillBg.name(QColor::HexArgb),
                                        c.cardBorder.name(QColor::HexArgb),
                                        c.labelText.name(),
                                        c.hoverBg.name(QColor::HexArgb),
                                        c.primaryText.name(),
                                        c.accent.name(),
                                        c.accentText.name(),
                                        c.cardBg.name());

        const auto autoTypeCss = QStringLiteral(R"(
            QDialog#modernAutoTypeDialog {
                background: %1;
            }
            QFrame#autoTypeCard {
                background: %2;
                border: 1px solid %3;
                border-radius: 10px;
            }
            QLabel#autoTypeWindowContextLabel {
                color: %4;
                font-size: 8.5pt;
            }
            QLineEdit#autoTypeSearchInput {
                background: %5;
                border: 1px solid %3;
                border-radius: 8px;
                padding: 8px 10px 8px 30px;
                font-size: 10pt;
                color: %6;
            }
            QLineEdit#autoTypeSearchInput:focus {
                border: 1px solid %7;
            }
            QPushButton#autoTypeAllEntriesButton {
                background: %8;
                color: %9;
                border: 1px solid %3;
                border-radius: 8px;
                padding: 7px 12px;
                font-weight: 600;
            }
            QPushButton#autoTypeAllEntriesButton:checked {
                background: %7;
                color: %10;
                border: 1px solid %7;
            }
            QListWidget#autoTypeEntryList {
                background: %5;
                border: 1px solid %3;
                border-radius: 8px;
                padding: 4px;
                outline: none;
            }
            QFrame#autoTypeActionBar {
                background: %5;
                border: 1px solid %3;
                border-radius: 8px;
            }
            QFrame#autoTypeActionBar QPushButton {
                padding: 5px 10px;
                border-radius: 6px;
                font-size: 8.5pt;
            }
            QPushButton#autoTypePrimaryButton {
                background: %7;
                color: %10;
                border: 1px solid %7;
                border-radius: 6px;
                padding: 6px 14px;
                font-weight: 600;
            }
            QPushButton#autoTypePrimaryButton:hover {
                background: %11;
                border: 1px solid %11;
            }
            QPushButton#autoTypePrimaryButton:disabled {
                background: %8;
                color: %4;
                border: 1px solid %3;
            }
            QLabel#autoTypeHintLabel {
                color: %4;
                font-size: 8pt;
            }
            QDialog#modernQuickUnlockDialog {
                background: %1;
            }
            QFrame#quickUnlockCard {
                background: %2;
                border: 1px solid %3;
                border-radius: 10px;
            }
            QLabel#quickUnlockTitle {
                color: %6;
                font-size: 12pt;
                font-weight: 700;
            }
            QLabel#quickUnlockDbLabel, QLabel#quickUnlockSubtitleLabel, QLabel#quickUnlockAuthSummaryLabel {
                color: %4;
                font-size: 8.5pt;
            }
            QLineEdit#quickUnlockPasswordInput {
                background: %5;
                border: 1px solid %3;
                border-radius: 8px;
                padding: 6px 10px;
                font-size: 10pt;
                color: %6;
            }
            QLineEdit#quickUnlockPasswordInput:focus {
                border: 1px solid %7;
            }
            QLabel#quickUnlockHintLabel {
                color: %4;
                font-size: 8pt;
            }
        )")
                                     .arg(c.windowBg.name(),
                                          c.cardBg.name(),
                                          c.cardBorder.name(QColor::HexArgb),
                                          c.infoText.name(),
                                          c.paneBg.name(),
                                          c.primaryText.name(),
                                          c.accent.name(),
                                          c.pillBg.name(QColor::HexArgb),
                                          c.labelText.name(),
                                          c.accentText.name(),
                                          (c.dark ? c.accent.lighter(114) : c.accent.darker(108)).name());

        const auto tabCss = QStringLiteral(R"(
            QTabWidget#groupEditTabs::pane {
                background: %1;
                border: 1px solid %2;
                border-radius: 8px;
                top: -1px;
                padding: 8px;
            }
            QTabWidget#groupEditTabs QTabBar::tab {
                background: %3;
                color: %4;
                border: 1px solid %2;
                border-bottom: none;
                border-top-left-radius: 6px;
                border-top-right-radius: 6px;
                padding: 6px 14px;
                margin-right: 4px;
                font-weight: 500;
            }
            QTabWidget#groupEditTabs QTabBar::tab:selected {
                background: %1;
                color: %5;
                font-weight: 600;
            }
            QTabWidget#groupEditTabs QTabBar::tab:hover:!selected {
                background: %6;
            }
        )")
                                .arg(c.cardBg.name(),
                                     c.cardBorder.name(QColor::HexArgb),
                                     c.pillBg.name(QColor::HexArgb),
                                     c.labelText.name(),
                                     c.primaryText.name(),
                                     c.hoverBg.name(QColor::HexArgb));

        const auto syncCss = QStringLiteral(R"(
            QPushButton#syncButton[syncState="synced"] {
                background: %11;
                color: %8;
                border: 1px solid %13;
                font-weight: 600;
            }
            QPushButton#syncButton[syncState="synced"]:hover {
                background: %12;
                border: 1px solid %8;
            }
            QPushButton#syncButton[syncState="pending"] {
                background: %14;
                color: %9;
                border: 1px solid %16;
                font-weight: 600;
            }
            QPushButton#syncButton[syncState="pending"]:hover {
                background: %15;
                border: 1px solid %9;
            }
            QPushButton#syncButton[syncState="never"] {
                background: %6;
                color: %4;
                border: 1px solid %2;
            }
            QPushButton#syncButton[syncState="never"]:hover {
                background: %20;
                color: %3;
                border: 1px solid %7;
            }
            QPushButton#syncButton[syncState="syncing"],
            QPushButton#syncButton[syncState="syncing"]:disabled {
                background: %17;
                color: %3;
                border: 1px solid %7;
                font-weight: 600;
            }
            QPushButton#syncButton[syncState="error"] {
                background: %18;
                color: %10;
                border: 1px solid %10;
                font-weight: 600;
            }
            QPushButton#syncButton[syncState="error"]:hover {
                background: %19;
                border: 1px solid %10;
            }
            QFrame#syncStatusBanner {
                background: %1;
                border: 1px solid %2;
                border-radius: 10px;
                padding: 0px;
            }
            QFrame#syncStatusBanner[bannerState="syncing"] {
                background: %22;
                border: 1px solid %7;
            }
            QFrame#syncStatusBanner[bannerState="success"] {
                background: %23;
                border: 1px solid %24;
            }
            QFrame#syncStatusBanner[bannerState="error"] {
                background: %25;
                border: 1px solid %10;
            }
            QFrame#syncStatusBanner[bannerState="canceled"] {
                background: %1;
                border: 1px solid %2;
            }
            QLabel#syncBannerTitle {
                color: %3;
                font-weight: 600;
                font-size: 9pt;
            }
            QFrame#syncStatusBanner[bannerState="success"] QLabel#syncBannerTitle {
                color: %8;
            }
            QFrame#syncStatusBanner[bannerState="error"] QLabel#syncBannerTitle {
                color: %10;
            }
            QLabel#syncBannerDetail {
                color: %3;
                font-size: 8.5pt;
            }
            QFrame#syncStatusBanner[bannerState="syncing"] QLabel#syncBannerDetail,
            QFrame#syncStatusBanner[bannerState="canceled"] QLabel#syncBannerDetail {
                color: %4;
            }
            QProgressBar#syncBannerProgress {
                background: %21;
                border: none;
                border-radius: 3px;
            }
            QProgressBar#syncBannerProgress::chunk {
                background: %7;
                border-radius: 3px;
            }
            QFrame#syncStatusBanner QPushButton {
                background: %1;
                color: %3;
                border: 1px solid %2;
                border-radius: 5px;
                padding: 3px 10px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QFrame#syncStatusBanner QPushButton:hover {
                background: %20;
                border: 1px solid %7;
            }
            QFrame#syncStatusCard {
                background: %6;
                border: 1px solid %2;
                border-radius: 8px;
            }
            QLabel#syncCardStateLabel {
                color: %3;
                font-weight: 700;
                font-size: 9.5pt;
            }
            QLabel#syncCardStateLabel[syncState="synced"] {
                color: %8;
            }
            QLabel#syncCardStateLabel[syncState="pending"] {
                color: %9;
            }
            QLabel#syncCardStateLabel[syncState="syncing"] {
                color: %7;
            }
            QLabel#syncCardStateLabel[syncState="error"] {
                color: %10;
            }
            QLabel#syncCardProfileBadge {
                background: %1;
                color: %4;
                border: 1px solid %2;
                border-radius: 5px;
                padding: 1px 7px;
                font-size: 8pt;
                font-weight: 600;
            }
            QLabel#syncCardLastSync {
                color: %3;
                font-size: 8.5pt;
            }
            QLabel#syncCardDetail {
                color: %4;
                font-size: 8.5pt;
            }
            QLabel#syncCardDetail[syncState="error"] {
                color: %10;
            }
            QLabel#syncCardRemoteNote {
                color: %5;
                font-size: 8pt;
            }
        )")
                                 .arg(c.cardBg.name(),
                                      c.cardBorder.name(QColor::HexArgb),
                                      c.primaryText.name(),
                                      c.labelText.name(),
                                      c.infoText.name(),
                                      c.pillBg.name(QColor::HexArgb),
                                      c.accent.name(),
                                      c.strengthGood.name(),
                                      c.strengthWeak.name(),
                                      c.dangerText.name(),
                                      rgbaCss(c.strengthGood, c.dark ? 0.16 : 0.10),
                                      rgbaCss(c.strengthGood, c.dark ? 0.24 : 0.17),
                                      rgbaCss(c.strengthGood, c.dark ? 0.50 : 0.42),
                                      rgbaCss(c.strengthWeak, c.dark ? 0.20 : 0.12),
                                      rgbaCss(c.strengthWeak, c.dark ? 0.28 : 0.19),
                                      rgbaCss(c.strengthWeak, c.dark ? 0.58 : 0.48),
                                      rgbaCss(c.accent, c.dark ? 0.22 : 0.13),
                                      rgbaCss(c.dangerText, c.dark ? 0.20 : 0.11),
                                      rgbaCss(c.dangerText, c.dark ? 0.28 : 0.18),
                                      c.hoverBg.name(QColor::HexArgb),
                                      c.divider.name(QColor::HexArgb),
                                      blend(c.accent, c.cardBg, c.dark ? 0.24 : 0.13).name(),
                                      blend(c.strengthGood, c.cardBg, c.dark ? 0.22 : 0.12).name(),
                                      blend(c.strengthGood, c.cardBorder, 0.72).name(),
                                      blend(c.dangerText, c.cardBg, c.dark ? 0.24 : 0.12).name());

        const auto layoutCss =
            QStringLiteral(R"(
            QLineEdit#searchLineEdit, QLineEdit#keyringSearch {
                background: %1;
                border: 1px solid transparent;
                border-radius: 8px;
                padding: 6px 8px;
            }
            QLineEdit#searchLineEdit:focus, QLineEdit#keyringSearch:focus {
                border: 1px solid %5;
            }
            QPushButton[role="iconAction"] {
                background: transparent;
                border: none;
                border-radius: 6px;
                padding: 0px;
            }
            QPushButton[role="iconAction"]:hover, QPushButton[role="iconAction"]:checked,
            QPushButton[role="iconAction"]:pressed {
                background: %2;
            }
            QPushButton[role="iconAction"]:focus {
                border: 1px solid %5;
            }
            QPushButton[role="iconAction"]::menu-indicator, QPushButton#viewMoreButton::menu-indicator {
                image: none;
                width: 0px;
            }
            QPushButton[role="linkAction"] {
                background: transparent;
                border: none;
                color: %3;
                padding: 4px 0px;
                text-align: left;
            }
            QPushButton[role="linkAction"]:hover {
                color: %4;
            }
            QPushButton[role="linkAction"]:disabled {
                color: %3;
            }
            QFrame#vaultBar {
                background: %7;
                border: 1px solid %8;
                border-radius: 20px;
            }
            QFrame#vaultBar[narrow="true"] {
                border-radius: 17px;
            }
            QLabel#vaultInitial {
                background: %12;
                color: %4;
                border-radius: 13px;
                font-weight: 600;
            }
            QFrame#vaultBar QPushButton[role="iconAction"] {
                border-radius: 14px;
            }
            QFrame#vaultSwitch {
                background: transparent;
                border: none;
                border-radius: 8px;
            }
            QFrame#vaultBar[active="true"] {
                background: %2;
            }
            QPushButton#lockButton[role="iconAction"] {
                background: %10;
            }
            QPushButton#lockButton[role="iconAction"]:hover {
                background: %11;
            }
            QLabel#vaultNameLabel {
                color: %4;
                font-weight: 600;
            }
            QPushButton#newEntryButton {
                border-radius: 16px;
                padding: 0px;
            }
            QPushButton#syncButton[syncState], QPushButton#syncButton[syncState]:hover,
            QPushButton#syncButton[syncState]:disabled {
                background: transparent;
                border: none;
                color: %3;
                padding: 0px;
                font-size: 9pt;
                font-weight: 400;
                text-align: left;
            }
            QPushButton#syncButton[syncState="error"] {
                color: %6;
            }
            QPushButton#syncButton::menu-indicator {
                image: none;
                width: 0px;
            }
            QMenu#editorExpiryMenu::right-arrow {
                image: url(:/modern/icons/chevron-down-%9.svg);
                width: 12px;
                height: 12px;
                margin-right: 6px;
            }
            QMenu::right-arrow {
                image: url(:/modern/icons/chevron-right-%9.svg);
                width: 12px;
                height: 12px;
                margin-right: 6px;
            }
            QFrame#toast {
                background: %7;
                border: 1px solid %8;
                border-radius: 10px;
            }
            QLabel#toastText {
                color: %4;
            }
        )")
                .arg(c.pillBg.name(QColor::HexArgb),
                     (c.dark ? QColor(QStringLiteral("#36363d")) : QColor(QStringLiteral("#e6e6ec"))).name(),
                     c.labelText.name(),
                     c.primaryText.name(),
                     c.accent.name(),
                     c.dangerText.name(),
                     c.cardBg.name(),
                     c.cardBorder.name(QColor::HexArgb),
                     c.dark ? QStringLiteral("dark") : QStringLiteral("light"))
                .arg(blend(c.dangerText, c.cardBg, c.dark ? 0.20 : 0.12).name(),
                     blend(c.dangerText, c.cardBg, c.dark ? 0.36 : 0.24).name(),
                     rgbaCss(c.accent, c.dark ? 0.32 : 0.24));

        const QString templateCss =
            QStringLiteral(
                "QFrame#templateFieldRow { background: %1; border: 1px solid %2; border-radius: 6px; }"
                "QToolButton[role=\"templateRowIconBtn\"] { background: transparent; border: 1px solid transparent; "
                "border-radius: 4px; color: %3; font-weight: 600; padding: 0px; }"
                "QToolButton[role=\"templateRowIconBtn\"]:hover { background: %4; border-color: %2; }"
                "QToolButton[role=\"templateRowIconBtn\"]:disabled { color: %5; }"
                "QListWidget#templateManagerList { background: %6; border: none; outline: 0; }")
                .arg(c.paneBg.name(),
                     c.cardBorder.name(QColor::HexArgb),
                     c.primaryText.name(),
                     c.hoverBg.name(QColor::HexArgb),
                     c.infoText.name(),
                     c.cardBg.name());

        const QString updateCss = QStringLiteral(R"(
            QFrame#updateIdentityCard, QFrame#updateProgressCard, QFrame#updateReleaseCard {
                background: %1;
                border: 1px solid %2;
                border-radius: 10px;
            }
            QLabel#updateIdentityVersionLabel, QLabel#updateReleaseTitle {
                color: %3;
                font-size: 10pt;
                font-weight: 700;
            }
            QLabel#updateIdentityKeyLabel[keyState="ok"] {
                color: %4;
                font-size: 8.5pt;
            }
            QLabel#updateIdentityKeyLabel[keyState="missing"] {
                color: %8;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QLabel#updateStatusLabel[statusKind="error"] {
                color: %9;
                font-weight: 600;
            }
            QProgressBar#updateProgressBar {
                background: %10;
                border: none;
                border-radius: 3px;
            }
            QProgressBar#updateProgressBar::chunk {
                background: %6;
                border-radius: 3px;
            }
            QTabWidget#updateChannelTabs::pane {
                background: %11;
                border: 1px solid %2;
                border-radius: 8px;
                top: -1px;
                padding: 4px;
            }
            QTabWidget#updateChannelTabs QTabBar::tab {
                background: %5;
                color: %4;
                border: 1px solid %2;
                border-bottom: none;
                border-top-left-radius: 6px;
                border-top-right-radius: 6px;
                padding: 6px 14px;
                margin-right: 4px;
                font-weight: 500;
            }
            QTabWidget#updateChannelTabs QTabBar::tab:selected {
                background: %1;
                color: %3;
                font-weight: 600;
            }
            QTabWidget#updateChannelTabs QTabBar::tab:hover:!selected {
                background: %12;
            }
            QScrollArea#updateStableScroll, QScrollArea#updatePreviewScroll,
            QWidget#updateStableContent, QWidget#updatePreviewContent {
                background: transparent;
                border: none;
            }
            QLabel#updateReleaseBadge {
                background: %5;
                color: %4;
                border: 1px solid %2;
                border-radius: 6px;
                padding: 1px 7px;
                font-size: 8pt;
                font-weight: 600;
            }
            QLabel#updateReleaseBadge[badgeKind="latest"],
            QLabel#updateReleaseBadge[badgeKind="update"] {
                background: %13;
                color: %17;
                border: 1px solid %17;
            }
            QLabel#updateReleaseBadge[badgeKind="installed"] {
                background: %14;
                color: %7;
                border: 1px solid %7;
            }
            QLabel#updateReleaseBadge[badgeKind="rollback"],
            QLabel#updateReleaseBadge[badgeKind="preview"],
            QLabel#updateReleaseBadge[badgeKind="warning"] {
                background: %15;
                color: %8;
                border: 1px solid %8;
            }
            QFrame#updateAvailableBanner {
                background: %16;
                border: 1px solid %6;
                border-radius: 10px;
                padding: 0px;
            }
            QLabel#updateBannerTitle {
                color: %17;
                font-weight: 700;
                font-size: 9pt;
            }
            QLabel#updateBannerDetail {
                color: %3;
                font-size: 8.5pt;
            }
            QFrame#updateAvailableBanner QPushButton {
                background: %1;
                color: %3;
                border: 1px solid %2;
                border-radius: 5px;
                padding: 3px 10px;
                font-size: 8.5pt;
                font-weight: 600;
            }
            QFrame#updateAvailableBanner QPushButton:hover {
                background: %12;
                border: 1px solid %6;
            }
        )")
                                      .arg(c.cardBg.name(),
                                           c.cardBorder.name(QColor::HexArgb),
                                           c.primaryText.name(),
                                           c.labelText.name(),
                                           c.pillBg.name(QColor::HexArgb),
                                           c.accent.name(),
                                           c.strengthGood.name(),
                                           c.strengthWeak.name(),
                                           c.dangerText.name(),
                                           c.divider.name(QColor::HexArgb),
                                           c.paneBg.name(),
                                           c.hoverBg.name(QColor::HexArgb),
                                           rgbaCss(c.accent, c.dark ? 0.22 : 0.12),
                                           rgbaCss(c.strengthGood, c.dark ? 0.20 : 0.12),
                                           rgbaCss(c.strengthWeak, c.dark ? 0.20 : 0.12),
                                           blend(c.accent, c.cardBg, c.dark ? 0.20 : 0.10).name(),
                                           (c.dark ? c.strengthExcellent : c.accent.darker(115)).name());

        const auto compactCss = !s_compactView ? QString() : QStringLiteral(R"(
            QLabel[role="entryTitle"] { font-size: 14pt; }
            QLineEdit, QPlainTextEdit, QComboBox, QSpinBox, QDateTimeEdit { padding: 2px 7px; }
            QPlainTextEdit { padding: 3px 7px; }
            QPushButton, QPushButton[role="subtleAction"], QPushButton[role="dangerAction"] { padding: 2px 9px; }
            QPushButton[role="primaryAction"] { padding: 2px 11px; }
            /* Half of the height. With more than that the corners are not round at all. */
            QPushButton#sortButton, QPushButton#newEntryButton { border-radius: 14px; }
            QPushButton#viewFavoriteButton, QPushButton#viewMoreButton,
            QFrame#vaultBar QPushButton[role="iconAction"] { border-radius: 13px; }
            QMenu::item { padding: 3px 24px 3px 10px; }
            QMenu::separator { margin: 3px 8px; }
        )");

        const auto glassCss =
            !Glass::on()
                ? QString()
                : QStringLiteral(R"(
            QWidget#modernBody, QWidget#sidebarPane, QSplitter::handle { background: transparent; }
            QLineEdit, QPlainTextEdit, QComboBox, QSpinBox, QDateTimeEdit, QPushButton {
                background: transparent;
                border-color: transparent;
            }
            QPushButton[role="primaryAction"], QPushButton:default, QPushButton:checked,
            QPushButton[role="filterChip"]:checked, QPushButton[role="subtleAction"]:checked {
                color: %1;
            }
            QDialog[onGlass="true"], QDialog#modernDialog[onGlass="true"] { background: transparent; }
            QMenu { background: transparent; border: 1px solid transparent; border-radius: 12px; }
            QFrame#searchHelpPopup { background: transparent; border: 1px solid transparent; border-radius: 12px; }
            QPushButton[role="iconAction"]:focus { border: none; outline: none; }
            QFrame#customFieldsListFrame { background: rgba(0,0,0,%4); }
            QMenu::item { border-radius: 7px; }
            QMenu::item:selected { background: %2; }
            QFrame#toast { background: %3; }
            QFrame#vaultBar, QFrame#vaultBar[active="true"] { background: transparent; border: 1px solid transparent; }
            QLineEdit#searchLineEdit { padding: 5px 10px; }
        )")
                      .arg(c.primaryText.name(),
                           c.dark ? QStringLiteral("rgba(255,255,255,0.10)") : QStringLiteral("rgba(0,0,0,0.07)"),
                           c.dark ? QStringLiteral("rgba(30,30,38,0.94)") : QStringLiteral("rgba(255,255,255,0.94)"),
                           c.dark ? QStringLiteral("0.22") : QStringLiteral("0.03"));

        return withoutPlates(baseCss + controlsCss + strengthCss + phase3Css + autoTypeCss + tabCss + syncCss
                             + templateCss + updateCss + layoutCss + compactCss + glassCss);
    }

    void paintFoldArrow(QPainter* painter, QPointF center, qreal degrees, const QColor& color)
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(center);
        painter->rotate(degrees);
        painter->setPen(QPen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawPolyline(QPolygonF{QPointF(-1.5, -3), QPointF(1.5, 0), QPointF(-1.5, 3)});
        painter->restore();
    }
} // namespace ModernTheme

namespace
{
    bool isNarrow(const QWidget* sidebar)
    {
        return sidebar && sidebar->property(ModernTheme::NarrowProperty).toBool();
    }

    // The title of the tags stands for all of them, the other titles are only a line
    bool isTagsTitle(const QModelIndex& index)
    {
        return !index.data(ModernTheme::SectionRole).toString().isEmpty()
               && !index.data(Qt::DecorationRole).value<QIcon>().isNull();
    }

} // namespace

SidebarDelegate::SidebarDelegate(QObject* parent)
    : QStyledItemDelegate(parent)
{
}

QPointF SidebarDelegate::sectionArrow(const QRect& row, const QModelIndex& index) const
{
    const auto contentRect = row.adjusted(8, s_compactView ? 6 : 10, -8, s_compactView ? 0 : -2);
    auto font = qobject_cast<QWidget*>(parent()) ? static_cast<QWidget*>(parent())->font() : QApplication::font();
    font.setPointSizeF(std::max(8.0, font.pointSizeF() - 1.0));
    font.setWeight(QFont::Medium);
    const QFontMetrics metrics(font);
    const auto text = metrics.elidedText(index.data().toString(), Qt::ElideRight, contentRect.width() - 16);
    return {qreal(contentRect.left() + metrics.horizontalAdvance(text) + 10), qreal(contentRect.center().y() + 1)};
}

void SidebarDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const auto* drop = GlassDrop::of(option.widget);
    const bool dropped = drop && !drop->prepare(painter, index);
    if (index.data(ModernTheme::LiftedRole).toBool()) {
        painter->setOpacity(0.3); // It is being dragged, this is where it came from
    }

    // The palette of a styled list carries its transparent background, so ask the application
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto kind = static_cast<ModernTheme::SidebarKind>(index.data(ModernTheme::KindRole).toInt());
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
    auto smallFont = option.font;
    smallFont.setPointSizeF(std::max(8.0, smallFont.pointSizeF() - 1.0));

    const bool narrow = isNarrow(option.widget);
    if (narrow && kind == ModernTheme::SidebarKind::SectionHeader) {
        ModernTheme::paintNarrowLine(painter, option.rect);
        if (isTagsTitle(index)) {
            const auto place = ModernTheme::narrowTitleIcon(option.rect);
            if (hovered) {
                if (Glass::on()) {
                    Glass::hover(painter, place, 10);
                } else {
                    auto fill = c.sidebarSelectionBg;
                    fill.setAlphaF(0.5);
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(fill);
                    painter->drawRoundedRect(place, ModernTheme::RadiusControl, ModernTheme::RadiusControl);
                }
            }
            const auto color = index.data(ModernTheme::IconColorRole).value<QColor>();
            ModernTheme::paintIcon(painter,
                                   QRect(place.left() + 8, place.center().y() - 9, 18, 18),
                                   index.data(Qt::DecorationRole).value<QIcon>(),
                                   c.dark ? color.lighter(125) : color);
        }
        painter->restore();
        return;
    }
    if (kind == ModernTheme::SidebarKind::SectionHeader) {
        const auto contentRect = option.rect.adjusted(8, s_compactView ? 6 : 10, -8, s_compactView ? 0 : -2);
        const auto color = hovered && index.data(ModernTheme::CollapsibleRole).toBool() ? c.primaryText : c.infoText;
        smallFont.setWeight(QFont::Medium);
        painter->setFont(smallFont);
        painter->setPen(color);
        const QFontMetrics metrics(smallFont);
        const auto text = metrics.elidedText(index.data().toString(), Qt::ElideRight, contentRect.width() - 16);
        painter->drawText(contentRect, Qt::AlignLeft | Qt::AlignVCenter, text);

        if (index.data(ModernTheme::CollapsibleRole).toBool()) {
            if (!option.widget
                || option.widget->property(ModernTheme::FoldingProperty).toPersistentModelIndex() != index) {
                ModernTheme::paintFoldArrow(painter,
                                            sectionArrow(option.rect, index),
                                            index.data(ModernTheme::ExpandedRole).toBool() ? 90 : 0,
                                            color);
            }
        }
        painter->restore();
        return;
    }

    const auto rowRect = option.rect.adjusted(0, 1, 0, -1);
    if (hovered && !selected && Glass::on()) {
        Glass::hover(painter, rowRect, 10);
    } else if ((selected && !dropped) || (hovered && !selected)) {
        painter->setPen(Qt::NoPen);
        auto fill = c.sidebarSelectionBg;
        if (!selected) {
            fill.setAlphaF(0.5);
        }
        painter->setBrush(fill);
        painter->drawRoundedRect(rowRect, ModernTheme::RadiusControl, ModernTheme::RadiusControl);
    }

    const auto contentRect = rowRect.adjusted(8, 0, -8, 0);
    int left = contentRect.left();
    const auto icon = index.data(Qt::DecorationRole).value<QIcon>();
    if (!icon.isNull()) {
        const auto letter = narrow ? index.data(ModernTheme::LetterRole).toString() : QString();
        const int size = !letter.isEmpty() ? 20 : narrow ? 18 : 17;
        const QRect iconRect(left - (letter.isEmpty() ? 0 : 1), contentRect.center().y() - size / 2, size, size);
        auto color = index.data(ModernTheme::IconColorRole).value<QColor>();
        if (!color.isValid()) {
            color = c.labelText;
        } else if (c.dark) {
            color = color.lighter(125);
        }
        ModernTheme::paintIcon(painter, iconRect, icon, color);
        left += size + 9;
        if (!letter.isEmpty()) {
            auto font = option.font;
            font.setPixelSize(8);
            font.setWeight(QFont::Bold);
            painter->setFont(font);
            painter->setPen(c.primaryText);
            // The middle of the open front of the folder
            painter->drawText(QRectF(iconRect).adjusted(0, 3, 0, 0), Qt::AlignCenter, letter);
        }
    }
    if (narrow) {
        painter->restore();
        return;
    }

    int right = contentRect.right();
    const int count = index.data(ModernTheme::CountRole).toInt();
    if (count > 0) {
        const auto countText = QString::number(count);
        painter->setFont(smallFont);
        if (index.data(ModernTheme::DangerCountRole).toBool()) {
            painter->setPen(c.dangerText);
        } else if (index.data(ModernTheme::WarnCountRole).toBool()) {
            painter->setPen(c.strengthWeak);
        } else {
            painter->setPen(c.infoText);
        }
        painter->drawText(contentRect, Qt::AlignRight | Qt::AlignVCenter, countText);
        right -= QFontMetrics(smallFont).horizontalAdvance(countText) + 8;
    }

    auto textFont = option.font;
    if (selected) {
        textFont.setWeight(QFont::Medium);
    }
    painter->setFont(textFont);
    painter->setPen(c.primaryText);
    const QRect textRect(left, contentRect.top(), std::max(0, right - left), contentRect.height());
    painter->drawText(textRect,
                      Qt::AlignLeft | Qt::AlignVCenter,
                      QFontMetrics(textFont).elidedText(index.data().toString(), Qt::ElideRight, textRect.width()));

    painter->restore();
}

QSize SidebarDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const auto kind = static_cast<ModernTheme::SidebarKind>(index.data(ModernTheme::KindRole).toInt());
    const bool header = kind == ModernTheme::SidebarKind::SectionHeader;
    if (header && isNarrow(option.widget)) {
        return {option.rect.width(),
                ModernTheme::NarrowTitleHeight + (isTagsTitle(index) ? (s_compactView ? 25 : 32) : 0)};
    }
    const int height = s_compactView ? (header ? 28 : 25) : (header ? 36 : 32);
    return QSize(option.rect.width(), height);
}

QRect ModernTheme::narrowTitleIcon(const QRect& row)
{
    return row.adjusted(0, ModernTheme::NarrowTitleHeight + 1, 0, -1);
}

EntryListDelegate::EntryListDelegate(QObject* parent)
    : QStyledItemDelegate(parent)
{
}

void EntryListDelegate::setCompactMode(bool compact)
{
    m_compact = compact;
}

bool EntryListDelegate::compactMode() const
{
    return m_compact;
}

void EntryListDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const auto* drop = GlassDrop::of(option.widget);
    const bool dropped = drop && !drop->prepare(painter, index);

    // The palette of a styled list carries its transparent background, so ask the application
    const auto c = ModernTheme::colors(QApplication::palette());
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
    if (hovered && !selected && Glass::on()) {
        Glass::hover(painter, option.rect.adjusted(0, 1, 0, -1), 10);
    } else if ((selected && !dropped) || (hovered && !selected)) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(selected ? c.selectionBg : c.hoverBg);
        painter->drawRoundedRect(option.rect.adjusted(0, 1, 0, -1), 8, 8);
    } else if (s_stripedRows && !Glass::on() && index.row() % 2) {
        // Every other row is a little darker, so that the eye stays in its line
        painter->setPen(Qt::NoPen);
        painter->setBrush(c.dark ? QColor(255, 255, 255, 9) : QColor(QStringLiteral("#f7f7fa")));
        painter->drawRoundedRect(option.rect.adjusted(0, 1, 0, -1), 8, 8);
    }

    const auto contentRect = option.rect.adjusted(10, 0, -10, 0);
    const int iconSize = m_compact ? (s_compactView ? 17 : 18) : (s_compactView ? 22 : 24);
    const QRect iconRect(contentRect.left(), contentRect.center().y() - iconSize / 2, iconSize, iconSize);
    const auto pixmap = index.data(ModernTheme::IconPixmapRole).value<QPixmap>();
    if (!pixmap.isNull()) {
        ModernTheme::drawTileIcon(painter, iconRect, pixmap, iconSize);
    }

    auto subFont = option.font;
    subFont.setPointSizeF(std::max(7.5, subFont.pointSizeF() - 1.0));

    // Quiet marks on the right
    int right = contentRect.right();
    const auto drawMark = [&](const QString& iconName, const QColor& color) {
        constexpr int Size = 14;
        ModernTheme::paintIcon(painter,
                               QRect(right - Size, contentRect.center().y() - Size / 2, Size, Size),
                               icons()->icon(iconName),
                               color);
        right -= Size + 6;
    };
    if (index.data(ModernTheme::IsFavoriteRole).toBool()) {
        drawMark(QStringLiteral("ui-star-filled"),
                 QColor(c.dark ? QStringLiteral("#f0b44c") : QStringLiteral("#c77d0a")));
    }
    if (index.data(ModernTheme::HasTotpRole).toBool()) {
        drawMark(QStringLiteral("totp"), c.infoText);
    }
    if (index.data(ModernTheme::ExpiredRole).toBool()) {
        drawMark(QStringLiteral("entry-expire"), c.dangerText);
    }

    const int left = iconRect.right() + (m_compact ? 10 : 12);
    const int width = std::max(0, right - left);
    auto titleFont = option.font;
    titleFont.setWeight(QFont::Medium);
    const QFontMetrics titleMetrics(titleFont);
    const QFontMetrics subMetrics(subFont);
    const auto title = titleMetrics.elidedText(index.data(ModernTheme::TitleRole).toString(), Qt::ElideRight, width);
    const auto subtitle = index.data(ModernTheme::SubtitleRole).toString();

    painter->setFont(titleFont);
    painter->setPen(c.primaryText);
    if (subtitle.isEmpty() || m_compact) {
        // One line: the subtitle follows the title if there is room
        painter->drawText(
            QRect(left, contentRect.top(), width, contentRect.height()), Qt::AlignLeft | Qt::AlignVCenter, title);
        const int used = titleMetrics.horizontalAdvance(title) + 10;
        if (!subtitle.isEmpty() && width - used > 40) {
            painter->setFont(subFont);
            painter->setPen(selected ? c.labelText : c.infoText);
            painter->drawText(QRect(left + used, contentRect.top(), width - used, contentRect.height()),
                              Qt::AlignRight | Qt::AlignVCenter,
                              subMetrics.elidedText(subtitle, Qt::ElideRight, width - used));
        }
    } else {
        const int textHeight = titleMetrics.height() + 1 + subMetrics.height();
        const int top = contentRect.top() + (contentRect.height() - textHeight) / 2;
        painter->drawText(QRect(left, top, width, titleMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, title);
        painter->setFont(subFont);
        painter->setPen(selected ? c.labelText : c.infoText);
        painter->drawText(QRect(left, top + titleMetrics.height() + 1, width, subMetrics.height()),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          subMetrics.elidedText(subtitle, Qt::ElideRight, width));
    }

    painter->restore();
}

QSize EntryListDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& /*index*/) const
{
    const int height = m_compact ? (s_compactView ? 26 : 34) : (s_compactView ? 40 : 52);
    return QSize(option.rect.width(), height);
}
