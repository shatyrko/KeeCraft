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

#ifndef KEEPASSXC_CLOSEBUTTON_H
#define KEEPASSXC_CLOSEBUTTON_H

#include "ModernTheme.h"
#include "gui/Icons.h"

#include <QPushButton>

// The cross of a dialog, red with a white cross under the pointer
class CloseButton final : public QPushButton
{
public:
    explicit CloseButton(const QString& name, QWidget* parent)
        : QPushButton(parent)
    {
        setObjectName(name);
        setFixedSize(30, 30);
        setIconSize(QSize(16, 16));
        setFocusPolicy(Qt::NoFocus);
        setAutoDefault(false);
        setHot(false);
    }

    static QString hoverStyle()
    {
        return QStringLiteral(
            "QPushButton:hover { background: #e5484d; } QPushButton:pressed { background: #c93b40; }");
    }

protected:
    void enterEvent(QEnterEvent* event) override
    {
        setHot(true);
        QPushButton::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        setHot(false);
        QPushButton::leaveEvent(event);
    }

private:
    void setHot(bool hot)
    {
        const auto cross = icons()->icon(QStringLiteral("ui-close"));
        setIcon(hot ? ModernTheme::tintedIcon(cross, iconSize(), Qt::white) : cross);
    }
};

#endif // KEEPASSXC_CLOSEBUTTON_H
