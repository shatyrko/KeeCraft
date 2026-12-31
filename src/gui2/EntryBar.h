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

#ifndef KEEWARDEN_ENTRYBAR_H
#define KEEWARDEN_ENTRYBAR_H

#include <QFrame>

class QHBoxLayout;
class QLabel;

// Icon and name of an entry at the top. The icon starts where the fields below start. All of the bars at the top of the
// window have the same height and margin, so that one line goes through the middle of everything there.
class EntryBar final : public QFrame
{
public:
    static constexpr int Height = 40;
    static constexpr int TopMargin = 12;

    explicit EntryBar(QWidget* parent);

    void setIcon(QWidget* icon);
    // A name that is too long gets dots, and is shown in full when the pointer is on it
    QLabel* setTitle(const QString& title);
    QString title() const;

private:
    QHBoxLayout* m_layout;
    QLabel* m_title = nullptr;
};

#endif // KEEWARDEN_ENTRYBAR_H
