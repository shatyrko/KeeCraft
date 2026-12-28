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

#include <QDialog>
#include <QPixmap>
#include <QPointer>
#include <QWidget>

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

    ~Sheet() override;

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    class Corners;
    class Shortcuts;

    Sheet(QWidget* window, QDialog* dialog, bool executing);
    static QWidget* hostOf(const QDialog* dialog);
    void open();
    void release();
    void place();
    void keepFocus(const QWidget* now);
    void focusEdge(bool last);
    QPixmap behind() const;

    QPointer<QDialog> m_dialog;
    QPointer<QWidget> m_owner; // What the dialog belonged to
    QPointer<QWidget> m_previousFocus;
    QWidget* m_frame = nullptr;
    Corners* m_corners = nullptr;
    bool m_executing;
    bool m_ownSize;
    bool m_placing = false;
};

#endif // KEEPASSXC_GUI2_SHEET_H
