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

#include "ToolTips.h"

#include "gui2/ModernTheme.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QHelpEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPointer>

#include <algorithm>

namespace
{
    constexpr int Gap = 6;
    constexpr int EdgeMargin = 8;
    constexpr int MaxWidth = 380;

    class TipLabel final : public QLabel
    {
    public:
        TipLabel(const QString& text, QWidget* window)
            : QLabel(window)
        {
            setObjectName(QStringLiteral("toolTipLabel"));
            setAttribute(Qt::WA_TransparentForMouseEvents);
            setFocusPolicy(Qt::NoFocus);
            const auto c = ModernTheme::colors(QApplication::palette());
            m_fill = c.dark ? QColor(QStringLiteral("#36363d")) : c.primaryText;
            m_border = c.dark ? QColor(QStringLiteral("#4a4a53")) : c.primaryText;
            const auto ink = c.dark ? c.primaryText : QColor(QStringLiteral("#ffffff"));
            // Its own style, so that rules for the labels of a dialog do not reach it
            setStyleSheet(QStringLiteral("QLabel#toolTipLabel { color: %1; background: transparent; border: none; "
                                         "font-size: 9pt; font-weight: 400; padding: 5px 9px; }")
                              .arg(ink.name()));
            setText(text);
            ensurePolished();
            if (sizeHint().width() > MaxWidth) {
                setWordWrap(true);
                const int width = std::min(MaxWidth, window->width() - 2 * EdgeMargin);
                resize(width, heightForWidth(width));
            } else {
                resize(sizeHint());
            }
        }

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(m_border);
            painter.setBrush(m_fill);
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
            painter.end();
            QLabel::paintEvent(event);
        }

    private:
        QColor m_fill;
        QColor m_border;
    };

    class ToolTipFilter final : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            switch (event->type()) {
            case QEvent::ToolTip:
                return object->isWidgetType()
                       && showFor(static_cast<QWidget*>(object), static_cast<QHelpEvent*>(event));
            case QEvent::Leave:
            case QEvent::Hide:
                if (object == m_owner) {
                    hide();
                }
                break;
            case QEvent::MouseMove:
                // One view has many tooltips
                if (object == m_owner && m_label && !m_area.isEmpty()
                    && !m_area.contains(static_cast<QMouseEvent*>(event)->position().toPoint())) {
                    hide();
                }
                break;
            case QEvent::MouseButtonPress:
            case QEvent::KeyPress:
            case QEvent::Wheel:
            case QEvent::WindowDeactivate:
                hide();
                break;
            default:
                break;
            }
            return false;
        }

    private:
        bool showFor(QWidget* widget, const QHelpEvent* event)
        {
            auto* window = widget->window();
            if (window->inherits("QMenu") || window->windowType() == Qt::Popup) {
                return false;
            }
            auto text = widget->toolTip();
            auto area = widget->rect();
            auto* view = qobject_cast<QAbstractItemView*>(widget->parentWidget());
            if (view && view->viewport() == widget) {
                const auto index = view->indexAt(event->pos());
                text = index.data(Qt::ToolTipRole).toString();
                area = view->visualRect(index).intersected(widget->rect());
            }
            hide();
            if (text.isEmpty()) {
                return false;
            }

            m_label = new TipLabel(text, window);
            m_owner = widget;
            connect(widget, &QObject::destroyed, m_label, [this] { hide(); });
            m_area = area;
            const QRect target(widget->mapTo(window, area.topLeft()), area.size());
            // Next to the pointer on wide rows and fields, in the middle of buttons
            const int center = target.width() > 120 ? widget->mapTo(window, event->pos()).x() : target.center().x();
            const int maxX = std::max(EdgeMargin, window->width() - m_label->width() - EdgeMargin);
            if (const auto* source = view ? static_cast<QWidget*>(view) : widget;
                source->property(ModernTheme::NarrowProperty).toBool()) {
                // Below would be the next icon
                m_label->move(std::min(target.right() + Gap + EdgeMargin, maxX),
                              std::clamp(target.center().y() - m_label->height() / 2,
                                         EdgeMargin,
                                         std::max(EdgeMargin, window->height() - m_label->height() - EdgeMargin)));
                m_label->show();
                m_label->raise();
                return true;
            }
            int y = target.bottom() + Gap;
            if (y + m_label->height() > window->height() - EdgeMargin) {
                y = std::max(EdgeMargin, target.top() - Gap - m_label->height());
            }
            m_label->move(std::clamp(center - m_label->width() / 2, EdgeMargin, maxX), y);
            m_label->show();
            m_label->raise();
            return true;
        }

        void hide()
        {
            if (m_label) {
                m_label->hide();
                m_label->deleteLater();
                m_label.clear();
            }
            m_owner = nullptr;
        }

        QPointer<QLabel> m_label;
        QObject* m_owner = nullptr; // Only compared, never used
        QRect m_area;
    };
} // namespace

namespace ToolTips
{
    void install()
    {
        static QPointer<ToolTipFilter> filter;
        if (!filter) {
            filter = new ToolTipFilter(qApp);
            qApp->installEventFilter(filter);
        }
    }
} // namespace ToolTips
