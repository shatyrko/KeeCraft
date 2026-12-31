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

#include "Sheet.h"

#include "gui/DialogyWidget.h"
#include "gui2/ModernTheme.h"
#include "gui2/WindowFrame.h"

#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QHash>
#include <QKeyEvent>
#include <QLayout>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QShortcut>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace
{
    int radius()
    {
        return Glass::on() ? 18 : 12;
    }
    constexpr int Margin = 20; // At least this much of the main window stays around it

    // In the order they were opened
    QList<Sheet*>& sheets()
    {
        static QList<Sheet*> list;
        return list;
    }

    // With a fractional scale only every so many units are whole pixels. Edges between two of them leave a line of what
    // is behind when only a part is painted again.
    int wholePixels(qreal ratio)
    {
        for (int step = 1; step <= 20; ++step) {
            if (std::abs(step * ratio - std::round(step * ratio)) < 0.005) {
                return step;
            }
        }
        return 1;
    }

    constexpr const char* WantedSize = "sheetSize";

    // The sizes the user gave dialogs, until the app is closed
    QHash<QString, QSize>& chosenSizes()
    {
        static QHash<QString, QSize> sizes;
        return sizes;
    }

    QColor dimmed()
    {
        return QColor(0, 0, 0, ModernTheme::colors(QApplication::palette()).dark ? 120 : Glass::on() ? 46 : 80);
    }
} // namespace

// Child widgets have square corners, so what is behind them is painted over the outside of the round ones. It reaches a
// little further than the dialog and uses a picture of the whole window: with a fractional scale the edges are between
// two pixels, and a line would be left otherwise.
class Sheet::Corners final : public QWidget
{
public:
    static constexpr int Beyond = 2;

    explicit Corners(QWidget* parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        m_again.setSingleShot(true);
        m_again.setInterval(0);
        connect(&m_again, &QTimer::timeout, this, [this] {
            m_repeated = true;
            update(corners());
        });
    }

    void setBehind(const QPixmap& window)
    {
        m_behind = window;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        // When only a part of the dialog was painted, its edge may have been rounded to a row of pixels outside of that
        // part. The whole corners, which begin further out, put that right.
        if (m_repeated) {
            m_repeated = false;
        } else if (event->region().intersects(corners())) {
            m_again.start();
        }
        if (Glass::on()) {
            return; // The pane has an edge of its own
        }
        const int Radius = radius();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto frame = QRectF(rect()).adjusted(Beyond, Beyond, -Beyond, -Beyond);
        // Everything around the round rectangle. Subtracting one path from another loses a row of pixels here.
        QPainterPath around;
        around.setFillRule(Qt::OddEvenFill);
        around.addRect(rect());
        around.addRoundedRect(frame, Radius, Radius);
        painter.save();
        painter.setClipPath(around);
        painter.drawPixmap(-mapTo(window(), QPoint(0, 0)), m_behind);
        painter.restore();
        painter.setPen(ModernTheme::colors(QApplication::palette()).cardBorder);
        painter.drawRoundedRect(frame.adjusted(0.5, 0.5, -0.5, -0.5), Radius - 0.5, Radius - 0.5);
    }

private:
    QRegion corners() const
    {
        const int size = radius() + Beyond;
        QRegion region;
        for (const int x : {0, width() - size}) {
            for (const int y : {0, height() - size}) {
                region += QRect(x, y, size, size);
            }
        }
        return region;
    }

    QPixmap m_behind;
    QTimer m_again;
    bool m_repeated = false;
};

// Stands in for the dialog while it is dragged: a picture of the window and one of the dialog. To paint all the
// controls again at every step takes too long. The dialog itself waits below and keeps the mouse.
class Sheet::Dragged final : public QWidget
{
public:
    explicit Dragged(Sheet* sheet)
        : QWidget(sheet)
        , m_sheet(sheet)
        , m_area(sheet->m_frame->geometry())
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        // Nothing below has to be painted
        setAttribute(Qt::WA_OpaquePaintEvent);
        setGeometry(sheet->rect());

        const auto* host = sheet->window();
        m_window = empty(size());
        sheet->window()->render(&m_window, {}, QRegion(), QWidget::DrawWindowBackground);
        for (auto* object : host->children()) {
            if (object == sheet) {
                break;
            }
            auto* child = qobject_cast<QWidget*>(object);
            if (child && !child->isWindow() && !child->isHidden()) {
                child->render(&m_window, child->pos(), QRegion(), QWidget::DrawChildren);
            }
        }
        QPainter(&m_window).fillRect(rect(), dimmed());

        // The frame is one unit larger than the dialog, which lies on whole pixels of the screen
        m_before = wholePixels(devicePixelRatioF()) - 1;
        const QPoint inset(m_before, m_before);
        const auto size = m_area.size() + QSize(m_before, m_before);
        m_dialog = empty(size);
        sheet->m_frame->render(&m_dialog, inset, QRegion(), QWidget::DrawChildren);
        if (!sheet->m_frost) {
            auto round = empty(size);
            QPainter painter(&round);
            painter.setRenderHint(QPainter::Antialiasing);
            const auto frame = QRectF(inset, m_area.size());
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::black);
            painter.drawRoundedRect(frame, radius(), radius());
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.drawPixmap(0, 0, m_dialog);
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            painter.setPen(ModernTheme::colors(QApplication::palette()).cardBorder);
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(frame.adjusted(0.5, 0.5, -0.5, -0.5), radius() - 0.5, radius() - 0.5);
            painter.end();
            m_dialog = round;
        }
    }

    void moveTo(const QRect& area)
    {
        if (area != m_area) {
            repaintAround(m_area);
            m_area = area;
            repaintAround(m_area);
        }
    }

    QRect area() const
    {
        return m_area;
    }

    // The rest of the way to where the dialog can lie on whole pixels
    void glideTo(const QRect& area, const std::function<void()>& arrived)
    {
        m_glide.stop();
        m_glide.disconnect(this);
        m_glide.setDuration(90);
        m_glide.setStartValue(m_area.topLeft());
        m_glide.setEndValue(area.topLeft());
        m_glide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_glide, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            moveTo(QRect(value.toPoint(), m_area.size()));
        });
        connect(&m_glide, &QVariantAnimation::finished, this, arrived);
        m_glide.start();
    }

    bool gliding() const
    {
        return m_glide.state() == QAbstractAnimation::Running;
    }

    // Where the dialog was when the drag began
    QPoint start() const
    {
        return m_start;
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        // The window may be see-through, so its picture replaces what was there
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawPixmap(0, 0, m_window);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        // Pictures can lie on any pixel of the screen, so that they follow the pointer closely
        const qreal ratio = devicePixelRatioF();
        const auto whole = [ratio](int length) { return std::round((length + 1) * ratio) / ratio - 1; };
        const QRectF area(QPointF(whole(m_area.x()), whole(m_area.y())), m_area.size());
        if (m_sheet->m_frost) {
            painter.setRenderHint(QPainter::Antialiasing);
            paintShadow(painter, m_area);
            painter.drawImage(area.topLeft(), m_sheet->paneAt(area));
        }
        painter.drawPixmap(area.topLeft() - QPointF(m_before, m_before), m_dialog);
    }

private:
    // The edges of what is painted again lie on whole pixels, or each step leaves a line there
    void repaintAround(const QRect& area)
    {
        constexpr int Shadow = 20;
        // Wayland counts in units of its own between ours and the pixels, these are whole ones in all of them
        int step = 60;
        while (std::abs(step * devicePixelRatioF() - std::round(step * devicePixelRatioF())) > 0.02) {
            step *= 2;
            if (step > 240) {
                update();
                return;
            }
        }
        const auto wide = area.adjusted(-Shadow, -Shadow, Shadow, Shadow);
        const auto down = [step](int at) { return qFloor(at / qreal(step)) * step; };
        const auto up = [step](int at) { return qCeil(at / qreal(step)) * step; };
        update(QRect(QPoint(down(wide.left()), down(wide.top())),
                     QPoint(up(wide.right() + 1) - 1, up(wide.bottom() + 1) - 1)));
    }

    QPixmap empty(const QSize& size) const
    {
        const auto ratio = devicePixelRatioF();
        QPixmap pixmap(QSize(qCeil(size.width() * ratio), qCeil(size.height() * ratio)));
        pixmap.setDevicePixelRatio(ratio);
        pixmap.fill(Qt::transparent);
        return pixmap;
    }

    Sheet* m_sheet;
    QRect m_area;
    const QPoint m_start = m_area.topLeft();
    QPixmap m_window;
    QPixmap m_dialog;
    QVariantAnimation m_glide;
    int m_before = 0;
};

// The right edge, the lower edge and the corner between them change the size of the dialog
class Sheet::Grip final : public QWidget
{
public:
    Grip(Sheet* sheet, Qt::Edges edges)
        : QWidget(sheet)
        , m_sheet(sheet)
        , m_edges(edges)
    {
        setObjectName(QStringLiteral("sheetGrip"));
        setCursor(edges == Qt::RightEdge    ? Qt::SizeHorCursor
                  : edges == Qt::BottomEdge ? Qt::SizeVerCursor
                                            : Qt::SizeFDiagCursor);
    }

    void placeOn(const QRect& frame)
    {
        constexpr int Thin = 7;
        constexpr int Corner = 18;
        if (m_edges == Qt::RightEdge) {
            setGeometry(frame.right() - Thin + 3, frame.top() + 40, Thin, frame.height() - 40 - Corner);
        } else if (m_edges == Qt::BottomEdge) {
            setGeometry(frame.left() + Corner, frame.bottom() - Thin + 3, frame.width() - 2 * Corner, Thin);
        } else {
            setGeometry(frame.right() - Corner + 3, frame.bottom() - Corner + 3, Corner, Corner);
        }
        raise();
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        m_held = event->button() == Qt::LeftButton;
        m_pressed = event->globalPosition().toPoint();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (m_held) {
            const auto way = event->globalPosition().toPoint() - m_pressed;
            m_sheet->resizeBy(
                QSize(m_edges.testFlag(Qt::RightEdge) ? way.x() : 0, m_edges.testFlag(Qt::BottomEdge) ? way.y() : 0));
        }
    }

    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (std::exchange(m_held, false)) {
            m_sheet->endResize();
        }
    }

private:
    Sheet* m_sheet;
    Qt::Edges m_edges;
    QPoint m_pressed;
    bool m_held = false;
};

// The shortcuts of the main window do not work while something is in front of it
class Sheet::Shortcuts final : public QObject
{
public:
    using QObject::QObject;

    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() != QEvent::ShortcutOverride || !object->isWidgetType()) {
            return false;
        }
        const auto* dialog = active();
        if (!dialog || static_cast<QWidget*>(object)->window() != dialog->window()) {
            return false;
        }
        const QKeySequence pressed(static_cast<QKeyEvent*>(event)->keyCombination());
        if (pressed == QKeySequence(Qt::Key_F11)) {
            return false; // Full screen concerns the window, not what is behind the dialog
        }
        const auto shortcuts = dialog->findChildren<QShortcut*>();
        const auto actions = dialog->findChildren<QAction*>();
        if (std::any_of(shortcuts.cbegin(), shortcuts.cend(), [&](const auto* s) { return s->key() == pressed; })
            || std::any_of(actions.cbegin(), actions.cend(), [&](const auto* a) { return a->shortcut() == pressed; })) {
            return false;
        }
        event->accept();
        return true;
    }
};

QWidget* Sheet::hostOf(const QDialog* dialog)
{
    auto* window = dialog->parentWidget() ? dialog->parentWidget()->window() : nullptr;
    return qobject_cast<QMainWindow*>(window) && window->isVisible() && !window->isMinimized() ? window : nullptr;
}

void Sheet::show(QDialog* dialog)
{
    if (dialog->isVisible()) {
        if (dialog->isWindow()) {
            dialog->showNormal();
        }
        dialog->window()->raise();
        dialog->window()->activateWindow();
        return;
    }
    if (auto* window = hostOf(dialog)) {
        (new Sheet(window, dialog, false))->open();
    } else {
        dialog->show();
    }
}

int Sheet::exec(QDialog* dialog)
{
    auto* window = hostOf(dialog);
    if (!window) {
        return dialog->exec();
    }
    QPointer<Sheet> sheet = new Sheet(window, dialog, true);
    sheet->open();
    const QPointer<QDialog> guard(dialog);
    const int result = dialog->exec();
    if (sheet) {
        sheet->release();
        delete sheet;
    }
    return guard ? result : static_cast<int>(QDialog::Rejected);
}

QDialog* Sheet::active()
{
    for (auto it = sheets().crbegin(); it != sheets().crend(); ++it) {
        if ((*it)->m_dialog && !(*it)->m_dialog->isHidden()) {
            return (*it)->m_dialog;
        }
    }
    return nullptr;
}

Sheet::Sheet(QWidget* window, QDialog* dialog, bool executing)
    : QWidget(window)
    , m_dialog(dialog)
    , m_owner(dialog->parentWidget())
    , m_previousFocus(window->focusWidget())
    , m_executing(executing)
    , m_ownSize(dialog->testAttribute(Qt::WA_Resized))
{
    static QPointer<Shortcuts> shortcuts;
    if (!shortcuts) {
        shortcuts = new Shortcuts(qApp);
        qApp->installEventFilter(shortcuts);
    }

    setObjectName(QStringLiteral("sheet"));
    m_frame = new QWidget(this);
    m_corners = new Corners(this);

    const auto size = dialog->size();
    dialog->setParent(m_frame, Qt::Widget);
    dialog->setAttribute(Qt::WA_Moved);
    if (m_ownSize) {
        dialog->resize(size);
    }
    if (const auto chosen = chosenSizes().constFind(dialog->objectName());
        !dialog->objectName().isEmpty() && chosen != chosenSizes().cend()) {
        m_ownSize = true;
        dialog->setProperty(WantedSize, *chosen);
    }
    for (const auto edges : {Qt::Edges(Qt::RightEdge), Qt::Edges(Qt::BottomEdge), Qt::RightEdge | Qt::BottomEdge}) {
        m_grips.append(new Grip(this, edges));
    }
    if (dialog->layout() && !dialog->layout()->menuBar()) {
        dialog->layout()->setMenuBar(new TitleBar(dialog));
    }

    window->installEventFilter(this);
    dialog->installEventFilter(this);
    connect(dialog, &QObject::destroyed, this, [this] {
        hide();
        if (!m_executing) {
            deleteLater();
        }
    });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) { keepFocus(now); });
    sheets().append(this);
}

Sheet::~Sheet()
{
    sheets().removeOne(this);
}

void Sheet::open()
{
    m_dialog->ensurePolished();
    if (m_previousFocus) {
        m_previousFocus->clearFocus();
    }
    place();
    m_corners->raise();
    QWidget::show();
    raise();
    if (!m_executing) {
        m_dialog->show();
    }
    // A question starts on its own default button, often the one that changes nothing. Return must not press another.
    QPointer<QPushButton> answer;
    if (qobject_cast<QMessageBox*>(m_dialog)) {
        const auto buttons = m_dialog->findChildren<QPushButton*>();
        const auto found = std::find_if(
            buttons.cbegin(), buttons.cend(), [](const QPushButton* button) { return button->isDefault(); });
        if (found != buttons.cend()) {
            answer = *found;
        }
    }
    // The dialog may already have chosen where to start
    QTimer::singleShot(0, this, [this, answer] {
        if (answer && active() == m_dialog) {
            answer->setFocus(Qt::OtherFocusReason);
        }
        if (m_dialog && active() == m_dialog && !m_dialog->isAncestorOf(window()->focusWidget())) {
            focusEdge(false);
        }
    });
}

// The dialog lives on without the sheet, for example until the code that asked has read the answers
void Sheet::release()
{
    window()->removeEventFilter(this);
    hide();
    sheets().removeOne(this);
    if (m_dialog) {
        m_dialog->removeEventFilter(this);
        m_dialog->setParent(m_owner, Qt::Dialog);
    }
    if (m_previousFocus && m_previousFocus->isVisible()) {
        m_previousFocus->setFocus();
    }
}

void Sheet::place()
{
    if (m_placing || !m_dialog) {
        return;
    }
    drop();
    m_placing = true;
    setGeometry(window()->rect());
    const auto room = size() - QSize(2 * Margin, 2 * Margin);
    m_dialog->setMinimumSize(m_dialog->minimumSize().boundedTo(room));
    auto wanted = m_dialog->size();
    if (!m_ownSize) {
        wanted = m_dialog->sizeHint().expandedTo(m_dialog->minimumSize()).boundedTo(m_dialog->maximumSize());
        if (const auto* layout = m_dialog->layout(); layout && layout->hasHeightForWidth()) {
            wanted.setHeight(std::max(wanted.height(), layout->totalHeightForWidth(wanted.width())));
        }
    } else {
        if (!m_dialog->property(WantedSize).isValid()) {
            m_dialog->setProperty(WantedSize, wanted);
        }
        wanted = m_dialog->property(WantedSize).toSize().expandedTo(m_dialog->minimumSizeHint());
    }
    wanted = wanted.boundedTo(room);
    // On whole pixels of the screen, see wholePixels()
    const int step = wholePixels(devicePixelRatioF());
    const auto fit = [step](int length, int most) {
        const int more = (length + step - 1) / step * step;
        return more <= most ? more : std::max(step, most / step * step);
    };
    wanted = {fit(wanted.width(), room.width()), fit(wanted.height(), room.height())};
    const bool glass = Glass::on();
    m_dialog->setAutoFillBackground(!glass);
    m_dialog->setAttribute(Qt::WA_NoSystemBackground, glass);
    if (m_dialog->property("onGlass").toBool() != glass) {
        m_dialog->setProperty("onGlass", glass);
        m_dialog->style()->unpolish(m_dialog);
        m_dialog->style()->polish(m_dialog);
    }
    for (auto* page : m_dialog->findChildren<DialogyWidget*>()) {
        page->setAutoFillBackground(!glass);
    }
    m_dialog->setGeometry(QRect(QPoint(1, 1), wanted));
    m_frame->resize(wanted + QSize(2, 2));
    m_behind = behind();
    m_frost.reset(glass ? new Glass::Frost(m_behind) : nullptr);
    if (glass) {
        QPainterPath round;
        round.addRoundedRect(QRectF(m_frame->rect()), radius(), radius());
        m_frame->setMask(QRegion(round.toFillPolygon().toPolygon()));
    } else {
        m_frame->clearMask();
        m_pane = {};
    }
    m_corners->setBehind(m_behind);
    putAt(m_spot.value_or(QPoint((width() - wanted.width()) / 2, (height() - wanted.height()) / 2)));
    m_placing = false;
}

QRect Sheet::areaAt(const QPoint& start, bool wholeStep) const
{
    const int step = wholeStep ? wholePixels(devicePixelRatioF()) : 1;
    const auto dialog = m_dialog->size();
    // The close button and some of the title stay in the window
    constexpr int Title = 40;
    constexpr int Handle = 160;
    const int x = std::clamp(start.x(), std::min(0, Handle - dialog.width()), std::max(0, width() - dialog.width()));
    const int y = std::clamp(start.y(), 0, std::max(0, height() - Title));
    return QRect(QPoint(qRound(x / qreal(step)) * step, qRound(y / qreal(step)) * step), dialog).adjusted(-1, -1, 1, 1);
}

void Sheet::putAt(const QPoint& start)
{
    const auto area = areaAt(start);
    m_frame->setGeometry(area);
    m_corners->setGeometry(area.adjusted(-Corners::Beyond, -Corners::Beyond, Corners::Beyond, Corners::Beyond));
    m_corners->update();
    if (m_frost) {
        m_pane = paneAt(area);
    }
    placeGrips();
    update();
}

void Sheet::placeGrips()
{
    const bool wanted = resizable();
    for (auto* grip : m_grips) {
        grip->setVisible(wanted);
        grip->placeOn(m_frame->geometry());
    }
}

// Not what is only as large as its few lines
bool Sheet::resizable() const
{
    if (!m_dialog || m_dialog->minimumSize() == m_dialog->maximumSize()) {
        return false;
    }
    const auto areas = m_dialog->findChildren<QAbstractScrollArea*>();
    return m_ownSize || std::any_of(areas.cbegin(), areas.cend(), [](const auto* area) {
               return area->sizePolicy().verticalPolicy() & QSizePolicy::ExpandFlag;
           });
}

void Sheet::resizeBy(const QSize& more)
{
    if (!m_dialog) {
        return;
    }
    if (!m_sizing) {
        drop();
        m_sizing = m_dialog->size();
        // From now on it stays where it is, not in the middle
        m_spot = m_frame->pos() + QPoint(1, 1);
        m_ownSize = true;
        m_frame->clearMask();
    }
    const auto room = size() - QSize(m_spot->x() + 6, m_spot->y() + 6);
    const auto least = m_dialog->minimumSizeHint().expandedTo(m_dialog->minimumSize()).expandedTo({240, 160});
    const auto wanted = (*m_sizing + more).boundedTo(room.boundedTo(m_dialog->maximumSize())).expandedTo(least);
    if (wanted == m_dialog->size()) {
        return;
    }
    m_placing = true;
    m_dialog->resize(wanted);
    m_frame->resize(wanted + QSize(2, 2));
    m_corners->setGeometry(
        m_frame->geometry().adjusted(-Corners::Beyond, -Corners::Beyond, Corners::Beyond, Corners::Beyond));
    m_dialog->setProperty(WantedSize, wanted);
    placeGrips();
    m_placing = false;
    update();
}

void Sheet::endResize()
{
    if (!m_sizing || !m_dialog) {
        return;
    }
    m_sizing.reset();
    if (!m_dialog->objectName().isEmpty()) {
        chosenSizes().insert(m_dialog->objectName(), m_dialog->size());
    }
    place();
}

QColor Sheet::paneTint()
{
    return ModernTheme::colors(QApplication::palette()).dark ? QColor(24, 24, 32, 150) : QColor(250, 250, 255, 196);
}

QImage Sheet::paneAt(const QRectF& area) const
{
    return m_frost->pane(area, radius(), paneTint());
}

bool Sheet::drag(const QWidget* dialog, const QPoint& way)
{
    for (auto* sheet : sheets()) {
        if (sheet->m_dialog == dialog) {
            if (sheet->m_dragged && sheet->m_dragged->gliding()) {
                sheet->drop();
            }
            if (!sheet->m_dragged) {
                sheet->m_dragged = new Dragged(sheet);
                sheet->m_dragged->show();
            }
            sheet->m_dragged->moveTo(sheet->areaAt(sheet->m_dragged->start() + QPoint(1, 1) + way, false));
            return true;
        }
    }
    return false;
}

void Sheet::drop(const QWidget* dialog)
{
    for (auto* sheet : sheets()) {
        if (sheet->m_dialog == dialog) {
            sheet->settle();
        }
    }
}

// The dialog itself can only lie on whole pixels, which may be a few further
void Sheet::settle()
{
    if (!m_dragged) {
        return;
    }
    const auto area = areaAt(m_dragged->area().topLeft() + QPoint(1, 1), true);
    if (area == m_dragged->area() || !style()->styleHint(QStyle::SH_Widget_Animate, nullptr, this)) {
        drop();
    } else {
        m_dragged->glideTo(area, [this] { QTimer::singleShot(0, this, [this] { drop(); }); });
    }
}

void Sheet::drop()
{
    if (!m_dragged) {
        return;
    }
    const auto spot = m_dragged->area().topLeft() + QPoint(1, 1);
    delete m_dragged;
    m_dragged = nullptr;
    m_spot = spot;
    putAt(spot);
}

// What the dialog itself does not use must not reach the window, which would let itself be moved by it
void Sheet::mousePressEvent(QMouseEvent* event)
{
    event->setAccepted(m_frame->geometry().contains(event->position().toPoint()));
}

QPixmap Sheet::behind() const
{
    const auto* host = qobject_cast<QMainWindow*>(window());
    const auto ratio = devicePixelRatioF();
    QPixmap pixmap(QSize(qCeil(width() * ratio), qCeil(height() * ratio)));
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(ModernTheme::colors(QApplication::palette()).paneBg);
    if (auto* content = host->centralWidget()) {
        content->render(&pixmap, content->pos());
    }
    for (auto* sheet : sheets()) {
        if (sheet == this) {
            break;
        }
        if (sheet->window() == host && !sheet->isHidden()) {
            sheet->render(&pixmap, {}, QRegion(), QWidget::DrawChildren);
        }
    }
    QPainter painter(&pixmap);
    painter.fillRect(rect(), dimmed());
    return pixmap;
}

void Sheet::keepFocus(const QWidget* now)
{
    if (!now || !m_dialog || active() != m_dialog || now->window() != window() || m_dialog->isAncestorOf(now)
        || now == m_dialog) {
        return;
    }
    focusEdge(QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier));
}

void Sheet::focusEdge(bool last)
{
    QWidget* edge = nullptr;
    for (auto* next = m_dialog->nextInFocusChain(); next && next != m_dialog; next = next->nextInFocusChain()) {
        if (m_dialog->isAncestorOf(next) && (next->focusPolicy() & Qt::TabFocus) && next->isVisible()
            && next->isEnabled()) {
            edge = next;
            if (!last) {
                break;
            }
        }
    }
    (edge ? edge : m_dialog.data())->setFocus(last ? Qt::BacktabFocusReason : Qt::TabFocusReason);
}

bool Sheet::eventFilter(QObject* object, QEvent* event)
{
    if (object == m_dialog) {
        if (event->type() == QEvent::Hide && m_dialog->isHidden()) {
            hide();
            if (!m_executing) {
                QTimer::singleShot(0, this, [this] {
                    release();
                    deleteLater();
                });
            }
        } else if (event->type() == QEvent::LayoutRequest && !m_ownSize) {
            QTimer::singleShot(0, this, [this] { place(); });
        }
    } else if (event->type() == QEvent::Resize) {
        place();
    } else if (event->type() == QEvent::Close && m_executing && m_dialog && active() == m_dialog) {
        // The code that waits for the answer has to finish first
        event->ignore();
        m_dialog->reject();
        if (!m_dialog || m_dialog->isHidden()) {
            QTimer::singleShot(0, window(), &QWidget::close);
        }
        return true;
    }
    return QWidget::eventFilter(object, event);
}

void Sheet::paintShadow(QPainter& painter, const QRect& area)
{
    const int Radius = radius();
    painter.save();
    // The pane covers the middle
    painter.setClipRegion(QRegion(area.adjusted(-20, -20, 20, 20)) - area.adjusted(Radius, Radius, -Radius, -Radius),
                          Qt::IntersectClip);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 12));
    for (int i = 14; i >= 2; i -= 2) {
        painter.drawRoundedRect(QRectF(area).adjusted(-i, -i + 4, i, i + 4), Radius + i, Radius + i);
    }
    painter.restore();
}

void Sheet::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), dimmed());
    painter.setRenderHint(QPainter::Antialiasing);
    const int Radius = radius();
    painter.setPen(Qt::NoPen);
    if (m_frost) {
        paintShadow(painter, m_frame->geometry());
        if (m_sizing) {
            m_frost->paintFlat(painter, m_frame->geometry(), radius(), paneTint());
            return;
        }
        painter.drawImage(QPointF(m_frame->pos()), m_pane);
        return;
    }
    painter.setBrush(ModernTheme::colors(QApplication::palette()).cardBorder);
    painter.drawRoundedRect(m_frame->geometry(), Radius, Radius);
}

void Sheet::keyPressEvent(QKeyEvent* event)
{
    event->accept();
}

void Sheet::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_dialog && isVisible()) {
        QTimer::singleShot(0, this, [this] { place(); });
    }
}
