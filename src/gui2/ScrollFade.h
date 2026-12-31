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

#ifndef KEEPASSX_SCROLLFADE_H
#define KEEPASSX_SCROLLFADE_H

#include <QPixmap>
#include <QWidget>

class QAbstractItemView;

// In the look "Glass": what scrolls out of a list at the top goes on behind the controls above it. It gets more and
// more blurred and is gone at the edge of the window. It lies behind these controls and takes no clicks.
class ScrollFade final : public QWidget
{
public:
    // The view needs a GlassDrop, which knows how to paint its rows
    explicit ScrollFade(QAbstractItemView* view);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void place();
    void refresh();
    QImage picture() const;
    QPointF pixelShift() const;

    QAbstractItemView* m_view;
    QPixmap m_picture;
    bool m_old = true;
};

#endif // KEEPASSX_SCROLLFADE_H
