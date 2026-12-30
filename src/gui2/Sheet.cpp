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

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QLayout>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QShortcut>
#include <QTimer>
#include <QtMath>

#include <algorithm>
#include <cmath>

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

    QColor dimmed()
    {
        return QColor(0, 0, 0, ModernTheme::colors(QApplication::palette()).dark ? 120 : 80);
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
            constexpr int Shadow = 20;
            update(m_area.adjusted(-Shadow, -Shadow, Shadow, Shadow));
            m_area = area;
            update(m_area.adjusted(-Shadow, -Shadow, Shadow, Shadow));
        }
    }

    QRect area() const
    {
        return m_area;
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
        if (m_sheet->m_frost) {
            painter.setRenderHint(QPainter::Antialiasing);
            paintShadow(painter, m_area);
            painter.drawImage(m_area.topLeft(), m_sheet->paneAt(m_area));
        }
        painter.drawPixmap(m_area.topLeft() - QPoint(m_before, m_before), m_dialog);
    }

private:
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
    int m_before = 0;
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
    // The dialog may already have chosen where to start
    QTimer::singleShot(0, this, [this] {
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
        static constexpr const char* Wanted = "sheetSize";
        if (!m_dialog->property(Wanted).isValid()) {
            m_dialog->setProperty(Wanted, wanted);
        }
        wanted = m_dialog->property(Wanted).toSize();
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

QRect Sheet::areaAt(const QPoint& start) const
{
    const int step = wholePixels(devicePixelRatioF());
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
    update();
}

QImage Sheet::paneAt(const QRect& area) const
{
    const bool dark = ModernTheme::colors(QApplication::palette()).dark;
    return m_frost->pane(area, radius(), dark ? QColor(24, 24, 32, 150) : QColor(250, 250, 255, 170));
}

bool Sheet::drag(const QWidget* dialog, const QPoint& way)
{
    for (auto* sheet : sheets()) {
        if (sheet->m_dialog == dialog) {
            if (!sheet->m_dragged) {
                sheet->m_dragged = new Dragged(sheet);
                sheet->m_dragged->show();
            }
            sheet->m_dragged->moveTo(sheet->areaAt(sheet->m_dragged->start() + QPoint(1, 1) + way));
            return true;
        }
    }
    return false;
}

void Sheet::drop(const QWidget* dialog)
{
    for (auto* sheet : sheets()) {
        if (sheet->m_dialog == dialog) {
            sheet->drop();
        }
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
