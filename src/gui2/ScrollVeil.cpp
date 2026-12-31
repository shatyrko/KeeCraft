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

#include <QEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>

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
        if (event->type() == QEvent::Show && object == m_area && !m_ready && Glass::on()) {
            // The letters in this small size take a moment the first time. Now nobody notices, while scrolling they do.
            m_ready = true;
            QTimer::singleShot(250, this, [this] {
                if (m_area->widget()) {
                    small(0, m_area->widget()->height(), m_area->widget()->height());
                }
            });
        }
    }
    return QWidget::eventFilter(object, event);
}

void ScrollVeil::place()
{
    const int top = m_bar->y();
    setGeometry(m_area->x(), top, m_area->width(), std::max(0, m_area->y() - top));
    refresh();
}

// "shown" lines of the content from "from" on, at the lower end of a picture that is "high" high
QImage ScrollVeil::small(int from, int shown, int high) const
{
    // A quarter of the size is enough for something blurred, and quick
    constexpr qreal Small = 0.25;
    auto* content = m_area->widget();
    QImage picture((QSizeF(width(), high) * Small).toSize().expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.scale(Small, Small);
    content->render(
        &painter, QPoint(content->x(), high - shown), QRect(0, from, content->width(), shown), QWidget::DrawChildren);
    return picture;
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
    const int shown = std::min(height(), scrolled);
    auto picture = small(scrolled - shown, shown, height());
    const auto resized = [](const QImage& image, const QSize& size) {
        return image.scaled(size.expandedTo({1, 1}), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    };
    picture = resized(resized(picture, picture.size() / 2), picture.size());
    // Clear at the edge of the form, gone at the edge of the window
    QPainter painter(&picture);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    QLinearGradient fade(0, 0, 0, picture.height());
    fade.setColorAt(0, QColor(0, 0, 0, 0));
    fade.setColorAt(0.35, QColor(0, 0, 0, 70));
    fade.setColorAt(1, QColor(0, 0, 0, 190));
    painter.fillRect(picture.rect(), fade);
    painter.end();
    m_picture = QPixmap::fromImage(picture);
    update();
}

void ScrollVeil::paintEvent(QPaintEvent*)
{
    if (m_picture.isNull()) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(rect(), m_picture);
}
