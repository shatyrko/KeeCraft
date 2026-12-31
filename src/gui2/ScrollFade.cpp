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

#include "ScrollFade.h"

#include "Glass.h"
#include "ModernTheme.h"

#include <QAbstractItemView>
#include <QEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace
{
    constexpr qreal MostBlur = 7; // At the edge of the window, in the measure of the interface

    // Every line has its own strength. The sum of any rectangle is known after one way over the picture, so a strong
    // blur takes no longer than a weak one.
    void blurLines(QImage& image, const std::vector<float>& radii)
    {
        const int width = image.width();
        const int height = image.height();
        const int row = (width + 1) * 4;
        std::vector<quint32> sums(size_t(row) * size_t(height + 1), 0);
        for (int y = 0; y < height; ++y) {
            const uchar* from = image.constScanLine(y);
            const quint32* above = sums.data() + size_t(y) * size_t(row);
            quint32* to = sums.data() + size_t(y + 1) * size_t(row);
            std::array<quint32, 4> line{};
            for (int x = 0; x < width; ++x) {
                for (int i = 0; i < 4; ++i) {
                    line[size_t(i)] += from[x * 4 + i];
                    to[(x + 1) * 4 + i] = above[(x + 1) * 4 + i] + line[size_t(i)];
                }
            }
        }
        for (int y = 0; y < height; ++y) {
            const float radius = radii[size_t(y)];
            if (radius < 0.05f) {
                continue;
            }
            const int whole = int(radius);
            const float rest = radius - float(whole);
            uchar* to = image.scanLine(y);
            const auto box = [&](int size, float share, std::array<float, 4>& color, int x) {
                const int left = std::max(0, x - size);
                const int right = std::min(width, x + size + 1);
                const int top = std::max(0, y - size);
                const int bottom = std::min(height, y + size + 1);
                const quint32* high = sums.data() + size_t(top) * size_t(row);
                const quint32* low = sums.data() + size_t(bottom) * size_t(row);
                const float each = share / float((right - left) * (bottom - top));
                for (int i = 0; i < 4; ++i) {
                    color[size_t(i)] +=
                        each * float(low[right * 4 + i] - low[left * 4 + i] - high[right * 4 + i] + high[left * 4 + i]);
                }
            };
            for (int x = 0; x < width; ++x) {
                std::array<float, 4> color{0.5f, 0.5f, 0.5f, 0.5f};
                box(whole, 1 - rest, color, x);
                box(whole + 1, rest, color, x);
                for (int i = 0; i < 4; ++i) {
                    to[x * 4 + i] = uchar(std::min(255.0f, color[size_t(i)]));
                }
            }
        }
    }
} // namespace

ScrollFade::ScrollFade(QAbstractItemView* view)
    : QWidget(view->parentWidget())
    , m_view(view)
    , m_list(view)
{
    watch();
    const auto again = [this] { refresh(); };
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, again);
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, again);
    connect(view->model(), &QAbstractItemModel::dataChanged, this, again);
    connect(view->model(), &QAbstractItemModel::layoutChanged, this, again);
    connect(view->model(), &QAbstractItemModel::modelReset, this, again);
    connect(view->model(), &QAbstractItemModel::rowsInserted, this, again);
    connect(view->model(), &QAbstractItemModel::rowsRemoved, this, again);
}

ScrollFade::ScrollFade(QScrollArea* page)
    : QWidget(page->parentWidget())
    , m_view(page)
    , m_page(page)
{
    watch();
}

void ScrollFade::watch()
{
    setObjectName(QStringLiteral("scrollFade"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    lower();
    m_view->installEventFilter(this);
    const auto again = [this] { refresh(); };
    connect(m_view->verticalScrollBar(), &QScrollBar::valueChanged, this, again);
    connect(m_view->verticalScrollBar(), &QScrollBar::rangeChanged, this, again);
}

bool ScrollFade::eventFilter(QObject* object, QEvent* event)
{
    switch (event->type()) {
    case QEvent::Resize:
    case QEvent::Move:
    case QEvent::Show:
        place();
        if (event->type() == QEvent::Show && m_page) {
            // The first time takes longer. Now nobody notices, while scrolling they do.
            QTimer::singleShot(250, this, [this] {
                if (possible() && isVisible()) {
                    picture();
                }
            });
        }
        break;
    case QEvent::PaletteChange:
    case QEvent::StyleChange:
    case QEvent::FontChange:
        refresh();
        break;
    default:
        break;
    }
    return QWidget::eventFilter(object, event);
}

bool ScrollFade::possible() const
{
    // The upper lines of the narrow sidebar stay where they are, nothing gets above them
    if (m_view->property(ModernTheme::NarrowProperty).toBool()) {
        return false;
    }
    return height() > 0 && (m_list ? GlassDrop::of(m_list) != nullptr : Glass::on() && m_page->widget());
}

void ScrollFade::place()
{
    setGeometry(m_view->x(), 0, m_view->width(), std::max(0, m_view->y()));
    refresh();
}

void ScrollFade::refresh()
{
    m_old = true;
    update();
}

// How far this widget begins behind the edge of a pixel
QPointF ScrollFade::pixelShift() const
{
    const qreal ratio = devicePixelRatioF();
    const QPointF start = QPointF(mapTo(window(), QPoint(0, 0))) * ratio;
    return QPointF(start.x() - std::floor(start.x()), start.y() - std::floor(start.y())) / ratio;
}

QImage ScrollFade::picture() const
{
    const qreal ratio = devicePixelRatioF();
    // On the same pixels as the window, or the rows would jump a little where they come in
    const QPointF shift = pixelShift();
    QImage image((QSizeF(size()) * ratio).toSize() + QSize(1, 1), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.translate(shift);
        painter.translate(m_view->viewport()->mapTo(m_view, QPoint(0, 0)) + QPoint(0, height()));
        if (m_list) {
            GlassDrop::of(m_list)->paintAbove(painter, height());
        } else {
            auto* content = m_page->widget();
            const int above = std::max(0, -content->y());
            const int shown = std::min(height(), above);
            content->render(&painter,
                            QPoint(content->x(), -shown),
                            QRect(0, above - shown, content->width(), shown),
                            QWidget::DrawChildren);
        }
    }
    const int lines = image.height();
    std::vector<float> radii(size_t(lines), 0);
    for (int y = 0; y < lines; ++y) {
        const float way = 1 - (float(y) + 0.5f) / float(lines); // 0 at the list, 1 at the edge of the window
        radii[size_t(y)] = std::pow(way, 0.75f) * float(MostBlur * ratio) / 1.4f;
    }
    // Twice, once alone leaves edges
    blurLines(image, radii);
    blurLines(image, radii);
    for (int y = 0; y < lines; ++y) {
        const float way = 1 - (float(y) + 0.5f) / float(lines);
        const int share = int(std::pow(1 - way, 2.2f) * 256);
        uchar* line = image.scanLine(y);
        for (int x = 0; x < image.width() * 4; ++x) {
            line[x] = uchar(line[x] * share >> 8);
        }
    }
    return image;
}

void ScrollFade::paintEvent(QPaintEvent*)
{
    if (m_view->verticalScrollBar()->value() <= 0 || !possible()) {
        m_picture = {};
        m_old = true;
        return;
    }
    if (m_old) {
        m_picture = QPixmap::fromImage(picture());
        m_old = false;
    }
    QPainter(this).drawPixmap(-pixelShift(), m_picture);
}
