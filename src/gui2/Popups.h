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

#ifndef KEEPASSXC_GUI2_POPUPS_H
#define KEEPASSXC_GUI2_POPUPS_H

#include <QRect>

class QMenu;
class QWidget;

// Nested menus open next to their parent, with a small gap, and drop-down lists look and work like the other menus.
namespace Popups
{
    // Around every menu, see-through, for its shadow. It takes no clicks.
    constexpr int Shadow = 14;

    void install();
    // In the middle below the widget and at least as wide
    void openBelow(QMenu* menu, QWidget* widget);
    // At the right of the widget, or of a part of it, and level with its top
    void openBeside(QMenu* menu, QWidget* widget, const QRect& part = {});
    // The menu opens in the middle below this, which can also be the menu it belongs to
    void centerBelow(QMenu* menu, QWidget* widget);
    // The menu of a button ends at the right where the button ends
    void endWithButton(QMenu* menu);
    // For lists of any length, such as tags and folders: more than fits can be scrolled
    void scrollWhenLong(QMenu* menu);
    // Where the entries are seen, without the arrows at the ends of a long menu
    QRect visibleArea(const QMenu* menu);
} // namespace Popups

#endif // KEEPASSXC_GUI2_POPUPS_H
