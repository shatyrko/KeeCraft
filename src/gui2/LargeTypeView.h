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

#ifndef KEEPASSXC_LARGETYPEVIEW_H
#define KEEPASSXC_LARGETYPEVIEW_H

#include <QWidget>

class QPushButton;

// Where the numbered cells go: one row while they stay readable, else as few even rows as keep them large.
struct LargeTypeLayout
{
    LargeTypeLayout(int characterCount, QSizeF available);

    int columns = 1;
    int rows = 1;
    QSizeF tile;

    // A checkerboard, whatever the number of columns
    bool isTinted(int index) const
    {
        return (index / columns + index % columns) % 2 == 1;
    }
};

// A panel with a secret in large type, one numbered cell per character, for typing it on another device.
// The cross, any key, any click, or switching to another window closes it.
class LargeTypeView final : public QWidget
{
    Q_OBJECT

public:
    static LargeTypeView* open(QWidget* window, const QString& title, const QString& fieldName, const QString& secret);
    static void closeAll();
    // An emoji or a letter with combining marks counts as one character
    static QStringList splitCharacters(const QString& text);

    ~LargeTypeView() override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    LargeTypeView(QWidget* window, const QString& title, const QString& fieldName, const QString& secret);

    QString m_title;
    QString m_fieldName;
    QStringList m_characters;
    QPushButton* m_close = nullptr;
};

#endif // KEEPASSXC_LARGETYPEVIEW_H
