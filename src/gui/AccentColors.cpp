/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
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

#include "AccentColors.h"

#include "core/Config.h"

#include <QApplication>
#include <QPainter>

#include <algorithm>

namespace
{
    // Dark text has to stay readable on every one of them
    constexpr int SwatchSize = 16;
    constexpr QRgb TextOnAccent = 0xff1e1e2e;

    bool isDark(const QPalette& palette)
    {
        return palette.color(QPalette::Window).lightness() < 128;
    }
} // namespace

const QList<AccentColor>& AccentColor::all()
{
    static const QList<AccentColor> colors{
        {QStringLiteral("lavender"), QObject::tr("Lavender"), QColor(0xb4, 0xbe, 0xfe), QColor(0x72, 0x87, 0xfd)},
        {QStringLiteral("violet"), QObject::tr("Violet"), QColor(0xcb, 0xa6, 0xf7), QColor(0xa9, 0x7b, 0xf5)},
        {QStringLiteral("blue"), QObject::tr("Blue"), QColor(0x89, 0xb4, 0xfa), QColor(0x5b, 0x9b, 0xf8)},
        {QStringLiteral("teal"), QObject::tr("Teal"), QColor(0x94, 0xe2, 0xd5), QColor(0x3f, 0xbf, 0xb0)},
        {QStringLiteral("green"), QObject::tr("Green"), QColor(0xa6, 0xe3, 0xa1), QColor(0x6c, 0xc2, 0x67)},
        {QStringLiteral("yellow"), QObject::tr("Yellow"), QColor(0xf9, 0xe2, 0xaf), QColor(0xe5, 0xb0, 0x4a)},
        {QStringLiteral("orange"), QObject::tr("Orange"), QColor(0xfa, 0xb3, 0x87), QColor(0xfb, 0x8c, 0x4a)},
        {QStringLiteral("red"), QObject::tr("Red"), QColor(0xf3, 0x8b, 0xa8), QColor(0xee, 0x7f, 0x93)},
        {QStringLiteral("pink"), QObject::tr("Pink"), QColor(0xf5, 0xc2, 0xe7), QColor(0xec, 0x8f, 0xd0)},
        {QStringLiteral("gray"), QObject::tr("Gray"), QColor(0xba, 0xba, 0xc4), QColor(0xa0, 0xa0, 0xac)}};
    return colors;
}

const AccentColor& AccentColor::current()
{
    const auto id = config()->get(Config::GUI_AccentColor).toString();
    const auto found =
        std::find_if(all().cbegin(), all().cend(), [&id](const AccentColor& accent) { return accent.id == id; });
    return found != all().cend() ? *found : all().first();
}

void AccentColor::applyTo(QPalette& palette)
{
    const auto color = current().color(isDark(palette));
    palette.setColor(QPalette::Active, QPalette::Highlight, color);
    palette.setColor(QPalette::Inactive, QPalette::Highlight, color);
    // All of them are light
    palette.setColor(QPalette::Active, QPalette::HighlightedText, TextOnAccent);
    palette.setColor(QPalette::Inactive, QPalette::HighlightedText, TextOnAccent);
}

QIcon AccentColor::swatch() const
{
    QIcon icon;
    for (const int ratio : {1, 2, 3}) {
        QPixmap pixmap(SwatchSize * ratio, SwatchSize * ratio);
        pixmap.setDevicePixelRatio(ratio);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color(isDark(QApplication::palette())));
        painter.drawEllipse(QRectF(1.5, 1.5, SwatchSize - 3, SwatchSize - 3));
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

AccentButton::AccentButton(const AccentColor& accent, QWidget* parent)
    : QAbstractButton(parent)
    , m_accent(accent)
{
    setObjectName(QStringLiteral("accent_%1").arg(accent.id));
    setCheckable(true);
    setAutoExclusive(true);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setToolTip(accent.name);
    setAccessibleName(accent.name);
    setFixedSize(sizeHint());
}

QSize AccentButton::sizeHint() const
{
    return {26, 26};
}

void AccentButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto color = m_accent.color(isDark(QApplication::palette()));
    const QRectF area(rect());
    if (isChecked() || hasFocus()) {
        painter.setPen(QPen(isChecked() ? color : palette().color(QPalette::Text), 2));
        painter.drawEllipse(area.adjusted(1.5, 1.5, -1.5, -1.5));
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    const qreal inset = isChecked() || hasFocus() ? 5 : underMouse() ? 3 : 4;
    painter.drawEllipse(area.adjusted(inset, inset, -inset, -inset));
}
