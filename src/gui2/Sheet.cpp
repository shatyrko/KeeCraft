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
    constexpr int Radius = 12;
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
        constexpr int size = Radius + Beyond;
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
    dialog->setAutoFillBackground(true);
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
    const QPoint start((width() - wanted.width()) / 2 / step * step, (height() - wanted.height()) / 2 / step * step);
    const auto area = QRect(start, wanted).adjusted(-1, -1, 1, 1);
    m_frame->setGeometry(area);
    m_dialog->setGeometry(QRect(QPoint(1, 1), wanted));
    m_corners->setGeometry(area.adjusted(-Corners::Beyond, -Corners::Beyond, Corners::Beyond, Corners::Beyond));
    m_corners->setBehind(behind());
    m_placing = false;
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

void Sheet::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), dimmed());
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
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
