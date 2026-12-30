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

#include "WindowFrame.h"

#include "CloseButton.h"
#include "gui/Icons.h"
#include "gui2/ModernTheme.h"
#include "gui2/Sheet.h"

#include <QApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <QWindow>

namespace
{
    constexpr int EdgeWidth = 5;
    constexpr int CornerWidth = 12;

    // Watches the native window, because its children would otherwise see the mouse at the edges first
    class EdgeResizer final : public QObject
    {
    public:
        explicit EdgeResizer(QWidget* window)
            : QObject(window)
            , m_window(window)
        {
            window->installEventFilter(this);
            attach();
        }

        ~EdgeResizer() override
        {
            setCursorFor({});
        }

        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (object == m_window) {
                if (event->type() == QEvent::Show || event->type() == QEvent::WinIdChange) {
                    attach();
                } else if (event->type() == QEvent::Hide) {
                    setCursorFor({});
                }
                return false;
            }
            if (object != m_handle) {
                return false;
            }
            switch (event->type()) {
            case QEvent::MouseMove: {
                auto* mouse = static_cast<QMouseEvent*>(event);
                if (mouse->buttons() == Qt::NoButton) {
                    setCursorFor(edgesAt(mouse->position()));
                }
                return false;
            }
            case QEvent::MouseButtonPress: {
                auto* mouse = static_cast<QMouseEvent*>(event);
                const auto edges = edgesAt(mouse->position());
                if (mouse->button() == Qt::LeftButton && edges) {
                    setCursorFor({});
                    return m_handle->startSystemResize(edges);
                }
                return false;
            }
            case QEvent::Leave:
                setCursorFor({});
                return false;
            default:
                return false;
            }
        }

    private:
        void attach()
        {
            auto* handle = m_window->windowHandle();
            if (handle && handle != m_handle) {
                m_handle = handle;
                handle->installEventFilter(this);
            }
        }

        Qt::Edges edgesAt(QPointF pos) const
        {
            const bool fixed = m_window->minimumSize() == m_window->maximumSize();
            if (fixed || m_window->isMaximized() || m_window->isFullScreen()) {
                return {};
            }
            const auto size = m_handle->size();
            const bool nearX = pos.x() < EdgeWidth || pos.x() >= size.width() - EdgeWidth;
            const bool nearY = pos.y() < EdgeWidth || pos.y() >= size.height() - EdgeWidth;
            if (!nearX && !nearY) {
                return {};
            }
            Qt::Edges edges;
            const int reachX = nearY ? CornerWidth : EdgeWidth;
            const int reachY = nearX ? CornerWidth : EdgeWidth;
            edges.setFlag(Qt::LeftEdge, pos.x() < reachX);
            edges.setFlag(Qt::RightEdge, pos.x() >= size.width() - reachX);
            edges.setFlag(Qt::TopEdge, pos.y() < reachY);
            edges.setFlag(Qt::BottomEdge, pos.y() >= size.height() - reachY);
            return edges;
        }

        void setCursorFor(Qt::Edges edges)
        {
            if (edges == m_edges) {
                return;
            }
            if (m_edges) {
                QApplication::restoreOverrideCursor();
            }
            m_edges = edges;
            if (!edges) {
                return;
            }
            const bool horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
            const bool vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
            const bool falling = edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge);
            QApplication::setOverrideCursor(horizontal && vertical
                                                ? (falling ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor)
                                                : (horizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor));
        }

        QWidget* m_window;
        QPointer<QWindow> m_handle;
        Qt::Edges m_edges;
    };

    // Only presses that nothing in the window wants for itself get to the window
    class DragArea final : public QObject
    {
    public:
        DragArea(QWidget* window, int height)
            : QObject(window)
            , m_window(window)
            , m_height(height)
        {
            window->installEventFilter(this);
        }

        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (object != m_window) {
                return false;
            }
            if (event->type() == QEvent::MouseButtonPress) {
                auto* mouse = static_cast<QMouseEvent*>(event);
                m_pressed = mouse->position().toPoint();
                m_dragging = mouse->button() == Qt::LeftButton && m_pressed.y() < m_height;
            } else if (event->type() == QEvent::MouseMove && m_dragging) {
                auto* mouse = static_cast<QMouseEvent*>(event);
                if ((mouse->position().toPoint() - m_pressed).manhattanLength() >= QApplication::startDragDistance()) {
                    m_dragging = false;
                    m_window->windowHandle()->startSystemMove();
                }
            } else if (event->type() == QEvent::MouseButtonRelease) {
                m_dragging = false;
            }
            return false;
        }

    private:
        QWidget* m_window;
        int m_height;
        QPoint m_pressed;
        bool m_dragging = false;
    };

    class DialogFrames final : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            // Every dialog gets its title before it opens, and only until then the frame can change without a flicker
            if (event->type() == QEvent::WindowTitleChange) {
                auto* dialog = qobject_cast<QDialog*>(object);
                if (dialog && !dialog->testAttribute(Qt::WA_WState_Created)) {
                    dialog->setWindowFlag(Qt::FramelessWindowHint);
                }
            } else if (event->type() == QEvent::Polish) {
                auto* dialog = qobject_cast<QDialog*>(object);
                if (dialog && dialog->isWindow() && dialog->windowFlags().testFlag(Qt::FramelessWindowHint)
                    && dialog->layout() && !dialog->layout()->menuBar()) {
                    new EdgeResizer(dialog);
                    dialog->layout()->setMenuBar(new TitleBar(dialog));
                }
            }
            return false;
        }
    };
} // namespace

TitleBar::TitleBar(QWidget* window)
    : QWidget(window)
    , m_window(window)
{
    setObjectName(QStringLiteral("titleBar"));
    setFixedHeight(40);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 5, 8, 3);
    layout->setSpacing(2);
    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("titleBarText"));
    m_title->setTextFormat(Qt::PlainText);
    m_title->setProperty("role", QStringLiteral("sectionHeader"));
    m_title->setContentsMargins(8, 0, 8, 0);
    m_title->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addWidget(m_title, 1);

    auto* close = new CloseButton(QStringLiteral("windowClose"), this);
    close->setProperty("role", QStringLiteral("iconAction"));
    close->setToolTip(tr("Close"));
    close->setAccessibleName(tr("Close"));
    connect(close, &QPushButton::clicked, window, &QWidget::close);
    layout->addWidget(close);

    window->installEventFilter(this);
    applyStyle();
    updateTitle();
}

void TitleBar::applyStyle()
{
    // Its own style, because dialogs of the engine do not carry the one of the app
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto css =
        QStringLiteral("QPushButton { background: transparent; border: none; border-radius: 6px; padding: 0; }"
                       "QLabel { color: %1; font-size: 10pt; font-weight: 600; }")
            .arg(c.primaryText.name())
        + CloseButton::hoverStyle();
    if (css != styleSheet()) {
        setStyleSheet(css);
    }
}

void TitleBar::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        applyStyle();
        update();
    }
}

void TitleBar::setColumns(QSplitter* columns)
{
    m_columns = columns;
    columns->installEventFilter(this);
    connect(columns, &QSplitter::splitterMoved, this, qOverload<>(&QWidget::update));
    update();
}

bool TitleBar::eventFilter(QObject* object, QEvent* event)
{
    if (object == m_columns) {
        if (event->type() == QEvent::Show || event->type() == QEvent::Hide || event->type() == QEvent::Resize) {
            update();
        }
    } else if (event->type() == QEvent::WindowTitleChange) {
        updateTitle();
    }
    return QWidget::eventFilter(object, event);
}

void TitleBar::updateTitle()
{
    m_title->setText(m_window->windowTitle().remove(QStringLiteral("[*]")));
}

void TitleBar::paintEvent(QPaintEvent*)
{
    if (m_window->property("onGlass").toBool()) {
        return;
    }
    if (!m_columns || !m_columns->isVisible() || m_columns->count() < 2) {
        return;
    }
    const auto c = ModernTheme::colors(QApplication::palette());
    QPainter painter(this);
    painter.fillRect(rect(), c.paneBg);
    for (int i = 0; i + 1 < m_columns->count(); ++i) {
        const auto* column = m_columns->widget(i);
        const int right = column->mapTo(window(), QPoint(column->width(), 0)).x() - mapTo(window(), QPoint()).x();
        if (i == 0) {
            painter.fillRect(0, 0, right, height(), c.windowBg);
        }
        painter.fillRect(right, 0, m_columns->handleWidth(), height(), c.divider);
    }
}

void TitleBar::mousePressEvent(QMouseEvent* event)
{
    m_dragging = event->button() == Qt::LeftButton;
    m_moving = false;
    m_pressed = event->pos();
}

void TitleBar::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragging
        || (!m_moving && (event->pos() - m_pressed).manhattanLength() < QApplication::startDragDistance())) {
        return;
    }
    // This strip moves along, so what is left is always the way from where it was pressed
    if (Sheet::moveBy(m_window, event->pos() - m_pressed)) {
        m_moving = true;
        return;
    }
    m_dragging = false;
    if (auto* handle = window()->windowHandle()) {
        handle->startSystemMove();
    }
}

void TitleBar::mouseReleaseEvent(QMouseEvent*)
{
    m_dragging = m_moving = false;
}

namespace WindowFrame
{
    void install(QWidget* window)
    {
        window->setWindowFlag(Qt::FramelessWindowHint);
        new EdgeResizer(window);
    }

    void installDragArea(QWidget* window, int height)
    {
        new DragArea(window, height);
    }

    void installOnDialogs()
    {
        static QPointer<DialogFrames> frames;
        if (!frames) {
            frames = new DialogFrames(qApp);
            qApp->installEventFilter(frames);
        }
    }
} // namespace WindowFrame
