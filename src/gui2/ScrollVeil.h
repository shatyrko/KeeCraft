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

#ifndef KEEPASSX_SCROLLVEIL_H
#define KEEPASSX_SCROLLVEIL_H

#include <QPixmap>
#include <QWidget>

class QScrollArea;

// In the look "Glass": what scrolled out at the top shines softly through the bar above, fainter toward the edge.
// It lies behind the bar and takes no clicks.
class ScrollVeil final : public QWidget
{
public:
    // Both have the same parent, "bar" is right above "area"
    ScrollVeil(QWidget* bar, QScrollArea* area);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void place();
    void refresh();
    QImage small(int from, int shown, int high) const;

    QWidget* m_bar;
    QScrollArea* m_area;
    QPixmap m_picture;
    bool m_ready = false;
};

#endif // KEEPASSX_SCROLLVEIL_H
