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

#ifndef KEEPASSXC_ENTRYICONBUTTON_H
#define KEEPASSXC_ENTRYICONBUTTON_H

#include <QPushButton>

// The icon of an entry. In the editor it can be clicked to change it, and lights up then.
class EntryIconButton final : public QPushButton
{
    Q_OBJECT

public:
    static constexpr int Side = 32;
    // Around the icon for the light, only if it can be changed. The one at the left is outside of the column.
    static constexpr int Room = 4;

    EntryIconButton(bool canChange, QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const bool m_canChange;
};

#endif // KEEPASSXC_ENTRYICONBUTTON_H
