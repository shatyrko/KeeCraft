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

#ifndef KEEPASSXC_GUI2_ABOUTVIEW_H
#define KEEPASSXC_GUI2_ABOUTVIEW_H

#include <QDialog>

// What the original About window says, in the look of this interface
class AboutView final : public QDialog
{
    Q_OBJECT

public:
    explicit AboutView(QWidget* parent);

protected:
    void changeEvent(QEvent* event) override;

private:
    void applyStyle();
};

#endif // KEEPASSXC_GUI2_ABOUTVIEW_H
