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

#ifndef KEEPASSXC_WINDOWFRAME_H
#define KEEPASSXC_WINDOWFRAME_H

#include <QPointer>
#include <QWidget>

class QLabel;
class QSplitter;

// The strip at the top of a dialog without a system title bar: it moves the dialog, names it and closes it
class TitleBar final : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(QWidget* window);

    // Continues the columns below up to the edge of the window, while that page is shown
    void setColumns(QSplitter* columns);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void updateTitle();
    void applyStyle();

    QWidget* m_window;
    QLabel* m_title = nullptr;
    QPointer<QSplitter> m_columns;
    QPoint m_pressed;
    bool m_dragging = false;
    bool m_moving = false; // A dialog inside of the main window
};

namespace WindowFrame
{
    // Takes the system title bar off a window and lets its edges resize it
    void install(QWidget* window);
    // Lets the window be moved by whatever is empty along its upper edge, for a window without a strip on top
    void installDragArea(QWidget* window, int height);
    // The same for every dialog that opens from now on, with a title and a close button on top
    void installOnDialogs();
} // namespace WindowFrame

#endif // KEEPASSXC_WINDOWFRAME_H
