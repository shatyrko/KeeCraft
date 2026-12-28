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

// The icon of an entry, that can be changed by clicking it. A small pencil in the corner says so.
class EntryIconButton final : public QPushButton
{
    Q_OBJECT

public:
    enum class Badge
    {
        OnHover,
        Always
    };

    EntryIconButton(Badge badge, QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Badge m_badge;
};

#endif // KEEPASSXC_ENTRYICONBUTTON_H
