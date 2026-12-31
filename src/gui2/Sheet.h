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

#ifndef KEEPASSXC_GUI2_SHEET_H
#define KEEPASSXC_GUI2_SHEET_H

#include "Glass.h"

#include <QDialog>
#include <QImage>
#include <QPixmap>
#include <QPointer>
#include <QWidget>

#include <memory>
#include <optional>

// Shows a dialog inside of the main window, over its dimmed content, so that the app stays one window for the desktop.
class Sheet final : public QWidget
{
    Q_OBJECT

public:
    // Instead of show() and exec() of the dialog. It gets a window of its own while the main window cannot be seen.
    static void show(QDialog* dialog);
    static int exec(QDialog* dialog);
    // The dialog in front, if there is one
    static QDialog* active();
    // It comes up when it opens and sinks away when it closes
    static void setFloating(QDialog* dialog);
    // At once: what it shows must not be seen any longer
    static void endFloating();
    // Moves the dialog over the main window, that far from where it was, until it is dropped. False if it is a window
    // of its own.
    static bool drag(const QWidget* dialog, const QPoint& way);
    static void drop(const QWidget* dialog);
    // Moves the right and lower edge that far from where they were, until it is dropped
    void resizeBy(const QSize& more);
    void endResize();

    ~Sheet() override;

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    class Corners;
    class Dragged;
    class Floating;
    class Grip;
    class Shortcuts;

    Sheet(QWidget* window, QDialog* dialog, bool executing);
    static QWidget* hostOf(const QDialog* dialog);
    void open();
    void release();
    void place();
    // There, or as near as the dialog can still be reached with the pointer
    QRect areaAt(const QPoint& start, bool wholeStep = true) const;
    void putAt(const QPoint& start);
    void drop();
    void settle();
    QImage paneAt(const QRectF& area) const;
    static QColor paneTint();
    void placeGrips();
    bool resizable() const;
    static void paintShadow(QPainter& painter, const QRect& area);
    void keepFocus(const QWidget* now);
    void focusEdge(bool last);
    QPixmap behind() const;
    void floatDialog(bool opens);
    QPixmap emptyPicture(const QSize& size) const;
    QPixmap windowPicture() const;
    QPixmap dialogPicture(int before, int after) const;

    QPointer<QDialog> m_dialog;
    QPointer<QWidget> m_owner; // What the dialog belonged to
    QPointer<QWidget> m_previousFocus;
    QPixmap m_behind; // The window without the dialog
    std::unique_ptr<Glass::Frost> m_frost;
    QImage m_pane;
    std::optional<QPoint> m_spot; // Where the user moved it
    QWidget* m_frame = nullptr;
    Corners* m_corners = nullptr;
    Dragged* m_dragged = nullptr;
    QList<Grip*> m_grips;
    std::optional<QSize> m_sizing; // What it was when the user began to change it
    bool m_executing;
    bool m_ownSize;
    bool m_placing = false;
};

#endif // KEEPASSXC_GUI2_SHEET_H
