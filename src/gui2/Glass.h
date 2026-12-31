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

#ifndef KEEPASSXC_GUI2_GLASS_H
#define KEEPASSXC_GUI2_GLASS_H

#include <QAbstractItemView>
#include <QElapsedTimer>
#include <QEvent>
#include <QImage>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QTimer>

#include <functional>
#include <memory>

class QPainter;

// The see-through look: panes of glass, painted by the app, over the desktop that the compositor blurs. It is only for
// desktops that can blur behind a window. Elsewhere on() is false and the simple look is used.
namespace Glass
{
    // Whether this desktop can blur behind windows
    bool available();
    // Whether the user chose this look
    void setWanted(bool wanted);
    // Chosen, and possible right now
    bool on();

    struct Lens
    {
        qreal bevel = 12; // width of the curved edge
        qreal bend = 10; // how far the picture moves at the very edge
        qreal zoom = 1; // of the flat middle
        qreal fringe = 0.10; // red and blue bend a little differently
    };

    // Asks the compositor to blur what is behind this window, or no longer to do it
    void attach(QWidget* window, int radius, int margin = 0);
    // Switches the blur of an attached window off and on again, from its next picture on
    void setBlurred(QWidget* window, bool blurred);
    // What the main window shows behind this menu, blurred by the app itself and without holes. Null if it has none.
    QPixmap behind(const QWidget* menu);
    // The rounded pane of a menu or bar, with an even hairline
    void pane(QWidget* widget, qreal radius, qreal margin, const QColor& fill, const QColor& line);
    // The glass of a button or field, below what the widget itself paints
    void control(QWidget* widget);
    // The plate of a text field, for something else that looks like one
    void field(QWidget* widget);
    // The row under the pointer
    void hover(QPainter* painter, const QRectF& row, qreal radius);
    // Paints the sheets of glass of the main window
    void paintBody(QWidget* body, QWidget* sheetFrom, QWidget* sheetTo);
    // The picture as seen through a thick pane. "shape" is in logical pixels of the picture.
    QImage refract(const QImage& picture, const QRectF& shape, qreal radius, const Lens& lens);
    void rim(QPainter& painter, const QRectF& rect, qreal radius, qreal strength);

    // A pane over a picture: blurred in the middle, clear and bent along the edge. It can move over the picture.
    struct Bend;

    class Frost
    {
    public:
        explicit Frost(const QPixmap& picture);
        QImage pane(const QRectF& area, qreal radius, const QColor& tint);
        // Without the bent rim, for a pane that changes its size all the time
        void paintFlat(QPainter& painter, const QRect& area, qreal radius, const QColor& tint) const;

    private:
        qreal m_ratio;
        QImage m_clear;
        QImage m_soft;
        QColor m_tint;
        QImage m_tintedClear;
        QImage m_tintedSoft;
        QImage m_middle;
        QImage m_rim;
        std::shared_ptr<const Bend> m_bend;
        QSize m_bendSize;
    };
} // namespace Glass

// The selected row of a list is a drop of glass. It glides to the next row.
class GlassDrop : public QObject
{
public:
    using RowPainter = std::function<void(QPainter*, const QModelIndex&)>;

    GlassDrop(QAbstractItemView* view, qreal radius, RowPainter paintRow);
    static GlassDrop* of(const QWidget* view);
    // Where it belongs, without a way there
    void settle();
    // For delegates: leaves the place under the drop alone. False if the drop shows this row's selection.
    bool prepare(QPainter* painter, const QModelIndex& index) const;
    // After the rows. "clip": only there, everywhere if it is null
    void paint(const QRect& clip = {});
    bool rests() const;
    // The rows that have scrolled out above the view, up to this height. The painter counts like the view.
    void paintAbove(QPainter& painter, int height);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    bool event(QEvent* event) override;

private:
    static constexpr auto AfterKey = QEvent::Type(QEvent::User + 71);

    void follow();
    void start();
    bool animates() const;
    QModelIndex held() const;
    QRectF place() const;
    void tick();
    void paintDrop(QPainter& painter, const QRectF& drop);
    void paintRows(QPainter& painter, const QRectF& drop);

    QAbstractItemView* m_view;
    qreal m_radius;
    RowPainter m_paintRow;
    QTimer m_timer;
    QElapsedTimer m_clock;
    QPersistentModelIndex m_index;
    QRectF m_last;
    qreal m_offset = 0;
    qreal m_speed = 0;
    bool m_inside = false;
    qreal m_left = 0; // Seconds at an even speed
    // While a key is held the view glides, too
    QElapsedTimer m_sinceKey;
    qreal m_pace = 0.04; // Seconds from one step to the next
    bool m_repeated = false;
    bool m_scrolling = false;
    qreal m_scroll = 0;
    int m_scrollBefore = 0;
    int m_scrollSet = 0;
    int m_scrollTarget = 0;
};

#endif // KEEPASSXC_GUI2_GLASS_H
