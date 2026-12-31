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

#include "EntryIconButton.h"

#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QPainter>

EntryIconButton::EntryIconButton(bool canChange, QWidget* parent)
    : QPushButton(parent)
    , m_canChange(canChange)
{
    setFixedSize(Side + 4 + (canChange ? Room : 0), Side + 2 * Room);
    setIconSize(QSize(Side, Side));
    if (canChange) {
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
        setToolTip(tr("Change icon"));
        setAccessibleName(tr("Change icon"));
    } else {
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
}

void EntryIconButton::paintEvent(QPaintEvent*)
{
    const auto pixmap = icon().pixmap(iconSize(), devicePixelRatioF(), QIcon::Normal);
    if (pixmap.isNull()) {
        return;
    }
    // Pictures have different widths, but all of them start where the fields start
    const auto fitted = ModernTheme::fitIcon(pixmap, Side, devicePixelRatioF());
    const auto size = fitted.deviceIndependentSize();
    const QPointF start(m_canChange ? Room : 0, (height() - size.height()) / 2);
    QPainter painter(this);
    if (m_canChange && isEnabled() && (underMouse() || hasFocus())) {
        auto light = ModernTheme::colors(QApplication::palette()).accent;
        light.setAlphaF(0.35F);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(light);
        painter.drawRoundedRect(QRectF(0, 0, size.width() + 2 * Room, height()), 10, 10);
    }
    painter.drawPixmap(start, fitted);
}
