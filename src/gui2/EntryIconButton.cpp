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
#include <QHash>
#include <QPainter>

#include <algorithm>
#include <array>

namespace
{
    // The color that a picture has most of. Gray pictures have none.
    QColor mainColor(const QPixmap& picture)
    {
        static QHash<qint64, QColor> known;
        if (const auto found = known.constFind(picture.cacheKey()); found != known.cend()) {
            return *found;
        }
        const auto image = picture.toImage()
                               .scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_ARGB32);
        struct Share
        {
            double weight = 0;
            double red = 0;
            double green = 0;
            double blue = 0;
        };
        std::array<Share, 12> shares;
        double all = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const auto color = image.pixelColor(x, y);
                all += color.alphaF();
                if (color.hsvHue() < 0) {
                    continue;
                }
                const double weight = color.alphaF() * color.hsvSaturationF() * color.valueF();
                auto& share = shares[static_cast<size_t>(color.hsvHue() / 30 % 12)];
                share.weight += weight;
                share.red += weight * color.redF();
                share.green += weight * color.greenF();
                share.blue += weight * color.blueF();
            }
        }
        const auto& most = *std::max_element(
            shares.cbegin(), shares.cend(), [](const Share& a, const Share& b) { return a.weight < b.weight; });
        QColor color;
        if (most.weight > all * 0.06) {
            color = QColor::fromRgbF(static_cast<float>(most.red / most.weight),
                                     static_cast<float>(most.green / most.weight),
                                     static_cast<float>(most.blue / most.weight));
        }
        if (known.size() > 2000) {
            known.clear();
        }
        known.insert(picture.cacheKey(), color);
        return color;
    }

    // Only for trying them out: 1 plain, 2 gray tile, 3 tile in the color of the icon, 4 the same but round
    int lookOfTile()
    {
        static const int look = qEnvironmentVariableIntValue("KEEWARDEN_ICON");
        return look >= 1 && look <= 4 ? look : 3;
    }
} // namespace

EntryIconButton::EntryIconButton(bool canChange, QWidget* parent)
    : QPushButton(parent)
    , m_canChange(canChange)
{
    setFixedSize(Side, Side);
    setIconSize(QSize(32, 32));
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
    const auto c = ModernTheme::colors(QApplication::palette());
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const bool active = m_canChange && isEnabled() && (underMouse() || hasFocus());
    const int look = lookOfTile();
    const auto pixmap = icon().pixmap(iconSize(), devicePixelRatioF(), QIcon::Normal);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    auto color = look >= 3 && !pixmap.isNull() ? mainColor(pixmap) : QColor();
    if (!color.isValid()) {
        color = dark ? QColor(Qt::white) : QColor(Qt::black);
        color.setAlphaF(dark ? 0.10F : 0.05F);
    } else {
        if (dark) {
            // Lighter than the icon, so that the icon stands out from it
            color.setHsvF(color.hsvHueF(), color.hsvSaturationF() * 0.6F, 1.0F);
        }
        color.setAlphaF(dark ? 0.22F : 0.15F);
    }
    if (look != 1 || active) {
        auto line = color;
        line.setAlphaF(std::min(1.0F, color.alphaF() * 1.8F));
        if (active) {
            color.setAlphaF(std::min(1.0F, color.alphaF() * 1.7F));
            line = c.accent;
        }
        const qreal width = active ? 2 : 1;
        const auto tile = QRectF(rect()).adjusted(width / 2, width / 2, -width / 2, -width / 2);
        const qreal radius = look == 4 ? tile.height() / 2 : 10;
        painter.setPen(QPen(line, width));
        painter.setBrush(color);
        painter.drawRoundedRect(tile, radius, radius);
    }
    if (pixmap.isNull()) {
        return;
    }
    if (look == 1) {
        // Without a tile the picture itself starts where the fields start
        const auto fitted = ModernTheme::fitIcon(pixmap, 32, devicePixelRatioF());
        const auto size = fitted.deviceIndependentSize();
        painter.drawPixmap(QPointF(active ? 2 : 0, (height() - size.height()) / 2), fitted);
    } else {
        ModernTheme::drawTileIcon(&painter, rect(), pixmap, look == 4 ? 22 : 24);
    }
}
