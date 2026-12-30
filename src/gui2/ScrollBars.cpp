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

#include "ScrollBars.h"

#include "gui2/ModernTheme.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScrollBar>
#include <QTimer>
#include <QVariantAnimation>

#include <algorithm>

namespace
{
    // Shows the position of a real scroll bar, which itself takes up no room
    class FloatingBar final : public QWidget
    {
    public:
        FloatingBar(QAbstractScrollArea* area, Qt::Orientation orientation)
            : QWidget(area)
            , m_area(area)
            , m_bar(orientation == Qt::Vertical ? area->verticalScrollBar() : area->horizontalScrollBar())
            , m_vertical(orientation == Qt::Vertical)
        {
            setObjectName(QStringLiteral("floatingScrollBar"));
            setCursor(Qt::ArrowCursor);
            setFocusPolicy(Qt::NoFocus);
            hide();

            m_bar->setStyleSheet(QStringLiteral("QScrollBar { width: 0px; height: 0px; margin: 0px; border: none; }"));
            m_pause.setSingleShot(true);
            m_pause.setInterval(900);
            connect(&m_pause, &QTimer::timeout, this, [this] {
                if (m_pressed || underMouse()) {
                    m_pause.start();
                } else {
                    m_fade.start();
                }
            });
            m_fade.setStartValue(1.0);
            m_fade.setEndValue(0.0);
            m_fade.setDuration(200);
            connect(&m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
                m_opacity = value.toReal();
                update();
            });
            connect(&m_fade, &QVariantAnimation::finished, this, &QWidget::hide);
            connect(m_bar, &QScrollBar::valueChanged, this, [this] { reveal(); });
            connect(m_bar, &QScrollBar::rangeChanged, this, [this] {
                if (!scrollable()) {
                    hide();
                }
                update();
            });
            area->viewport()->installEventFilter(this);
        }

    protected:
        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::Resize || event->type() == QEvent::Move) {
                place();
            }
            return QWidget::eventFilter(object, event);
        }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            auto color = ModernTheme::colors(QApplication::palette()).infoText;
            color.setAlphaF((m_pressed || underMouse() ? 0.9 : 0.6) * m_opacity);
            painter.setBrush(color);
            painter.drawRoundedRect(handle(), Thickness / 2.0, Thickness / 2.0);
        }

        void enterEvent(QEnterEvent*) override
        {
            update();
        }

        void leaveEvent(QEvent*) override
        {
            update();
        }

        void mousePressEvent(QMouseEvent* event) override
        {
            if (event->button() != Qt::LeftButton) {
                return;
            }
            const auto thumb = handle();
            const auto at = along(event->position());
            const auto start = along(thumb.topLeft());
            if (at < start) {
                m_bar->triggerAction(QAbstractSlider::SliderPageStepSub);
            } else if (at > start + length(thumb.size())) {
                m_bar->triggerAction(QAbstractSlider::SliderPageStepAdd);
            } else {
                m_pressed = true;
                m_grip = at - start;
                update();
            }
        }

        void mouseMoveEvent(QMouseEvent* event) override
        {
            if (!m_pressed) {
                return;
            }
            const auto free = length(QSizeF(size())) - 2 * Gap - length(handle().size());
            if (free > 0) {
                const auto part = std::clamp((along(event->position()) - m_grip - Gap) / free, 0.0, 1.0);
                m_bar->setValue(m_bar->minimum() + qRound(part * (m_bar->maximum() - m_bar->minimum())));
            }
        }

        void mouseReleaseEvent(QMouseEvent*) override
        {
            m_pressed = false;
            m_pause.start();
            update();
        }

    private:
        static constexpr int Width = 12; // Of what the pointer can take hold of
        static constexpr int Thickness = 4;
        static constexpr qreal Shortest = 96;
        static constexpr int Gap = 3;

        qreal along(const QPointF& point) const
        {
            return m_vertical ? point.y() : point.x();
        }

        qreal length(const QSizeF& size) const
        {
            return m_vertical ? size.height() : size.width();
        }

        bool scrollable() const
        {
            const auto policy = m_vertical ? m_area->verticalScrollBarPolicy() : m_area->horizontalScrollBarPolicy();
            return policy != Qt::ScrollBarAlwaysOff && m_bar->maximum() > m_bar->minimum();
        }

        QRectF handle() const
        {
            const qreal track = length(QSizeF(size())) - 2 * Gap;
            const qreal range = m_bar->maximum() - m_bar->minimum();
            const auto size = std::min(
                track,
                std::max(std::min(Shortest, track / 2), track * m_bar->pageStep() / (range + m_bar->pageStep())));
            const auto start = Gap + (range > 0 ? (track - size) * (m_bar->value() - m_bar->minimum()) / range : 0.0);
            // Some lists have it at their very edge, in the middle between what they show and the next pane
            const qreal inset =
                m_area->property("scrollBarInset").isValid() ? m_area->property("scrollBarInset").toReal() : 3;
            const qreal across = isRightToLeft() && m_vertical ? inset : Width - inset - Thickness;
            return m_vertical ? QRectF(across, start, Thickness, size) : QRectF(start, across, size, Thickness);
        }

        void place()
        {
            const auto view = m_area->viewport()->geometry();
            if (!m_vertical) {
                setGeometry(view.left(), view.bottom() + 1 - Width, view.width(), Width);
            } else if (m_area->isRightToLeft()) {
                setGeometry(view.left(), view.top(), Width, view.height());
            } else {
                setGeometry(view.right() + 1 - Width, view.top(), Width, view.height());
            }
        }

        void reveal()
        {
            if (!scrollable() || !m_area->isVisible()) {
                return;
            }
            m_fade.stop();
            m_opacity = 1.0;
            place();
            raise();
            show();
            update();
            m_pause.start();
        }

        QAbstractScrollArea* m_area;
        QScrollBar* m_bar;
        QTimer m_pause;
        QVariantAnimation m_fade;
        qreal m_opacity = 1.0;
        qreal m_grip = 0;
        bool m_vertical;
        bool m_pressed = false;
    };

    class Installer final : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::Polish) {
                auto* area = qobject_cast<QAbstractScrollArea*>(object);
                if (area
                    && !area->findChild<QWidget*>(QStringLiteral("floatingScrollBar"), Qt::FindDirectChildrenOnly)) {
                    new FloatingBar(area, Qt::Vertical);
                    new FloatingBar(area, Qt::Horizontal);
                }
            }
            return false;
        }
    };
} // namespace

namespace ScrollBars
{
    void install()
    {
        static QPointer<Installer> installer;
        if (!installer) {
            installer = new Installer(qApp);
            qApp->installEventFilter(installer);
        }
    }
} // namespace ScrollBars
