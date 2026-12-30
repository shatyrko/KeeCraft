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

#include "gui/Icons.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QPainter>

EntryIconButton::EntryIconButton(Badge badge, QWidget* parent)
    : QPushButton(parent)
    , m_badge(badge)
{
    setFixedSize(52, 52);
    setIconSize(QSize(44, 44));
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
    setToolTip(tr("Change icon"));
    setAccessibleName(tr("Change icon"));
}

void EntryIconButton::paintEvent(QPaintEvent*)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool active = isEnabled() && (underMouse() || hasFocus());
    if (active) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(c.hoverBg);
        painter.drawRoundedRect(rect(), ModernTheme::RadiusContainer, ModernTheme::RadiusContainer);
    }
    const auto pixmap = icon().pixmap(iconSize(), devicePixelRatioF(), QIcon::Normal);
    if (!pixmap.isNull()) {
        ModernTheme::drawTileIcon(&painter, rect(), pixmap, iconSize().width());
    }
    if (active || (isEnabled() && m_badge == Badge::Always)) {
        const qreal size = width() < 44 ? 14 : 18;
        const qreal sign = size - 8;
        const QRectF badge(width() - size - 1, height() - size - 1, size, size);
        painter.setPen(QPen(c.paneBg, 1.5));
        painter.setBrush(c.accent);
        painter.drawEllipse(badge);
        ModernTheme::paintIcon(&painter,
                               QRectF(badge.left() + 4, badge.top() + 4, sign, sign).toRect(),
                               icons()->icon(QStringLiteral("entry-edit")),
                               c.accentText);
    }
}
