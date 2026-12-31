/*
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

#include "ScrollVeil.h"

#include "Glass.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>

#include <algorithm>

ScrollVeil::ScrollVeil(QWidget* bar, QScrollArea* area)
    : QWidget(area->parentWidget())
    , m_bar(bar)
    , m_area(area)
{
    setObjectName(QStringLiteral("scrollVeil"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    lower();
    bar->installEventFilter(this);
    area->installEventFilter(this);
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { refresh(); });
}

bool ScrollVeil::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Resize || event->type() == QEvent::Move || event->type() == QEvent::Show) {
        place();
    }
    if (event->type() == QEvent::Show && object == m_area && Glass::on()) {
        // The first time takes longer. Now nobody notices, while scrolling they do.
        QTimer::singleShot(250, this, [this] {
            if (m_area->widget() && isVisible() && height() > 0) {
                glass(height());
            }
        });
    }
    return QWidget::eventFilter(object, event);
}

void ScrollVeil::place()
{
    const int top = m_bar->y();
    setGeometry(m_area->x(), top, m_area->width(), std::max(0, m_area->y() - top));
    refresh();
}

void ScrollVeil::refresh()
{
    const auto* content = m_area->widget();
    const int scrolled = m_area->verticalScrollBar()->value();
    if (!content || scrolled <= 0 || !isVisible() || height() <= 0 || !Glass::on()) {
        if (!m_picture.isNull()) {
            m_picture = {};
            update();
        }
        return;
    }
    m_picture = glass(scrolled);
    update();
}

QPixmap ScrollVeil::glass(int scrolled)
{
    const auto* content = m_area->widget();
    const int shown = std::min(height(), scrolled);
    const qreal ratio = devicePixelRatioF();
    QPixmap behind((QSizeF(size()) * ratio).toSize());
    behind.setDevicePixelRatio(ratio);
    behind.fill(Qt::transparent);
    m_area->widget()->render(&behind,
                             QPoint(content->x(), height() - shown),
                             QRect(0, scrolled - shown, content->width(), shown),
                             QWidget::DrawChildren);
    if (!m_frost) {
        m_frost = std::make_unique<Glass::Frost>(behind, 0.5);
    } else {
        m_frost->setPicture(behind);
    }

    constexpr int Radius = 16;
    const QRect pane = rect().adjusted(8, 8, -8, 0);
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const auto sheet = m_frost->pane(pane, Radius, dark ? QColor(24, 24, 32, 150) : QColor(250, 250, 255, 196));

    QPixmap picture(behind.size());
    picture.setDevicePixelRatio(ratio);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHint(QPainter::Antialiasing);
    // Beside the round corners the form goes on
    QPainterPath corners;
    corners.addRect(0, height() - Radius, width(), Radius);
    QPainterPath round;
    round.addRoundedRect(pane, Radius, Radius);
    painter.save();
    painter.setClipPath(corners.subtracted(round));
    painter.drawPixmap(0, 0, behind);
    painter.restore();
    // It appears with the first steps
    painter.setOpacity(std::min(1.0, scrolled / 24.0));
    painter.drawImage(pane.topLeft(), sheet);
    painter.end();
    return picture;
}

void ScrollVeil::paintEvent(QPaintEvent*)
{
    if (m_picture.isNull()) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(0, 0, m_picture);
}
