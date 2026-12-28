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

#ifndef KEEPASSXC_ACCENTCOLORS_H
#define KEEPASSXC_ACCENTCOLORS_H

#include <QAbstractButton>
#include <QColor>
#include <QIcon>
#include <QList>
#include <QPalette>
#include <QString>

// The color of selected things, switches and main buttons
struct AccentColor
{
    QString id; // As in the settings file
    QString name;
    QColor onDark;
    QColor onLight;

    static const QList<AccentColor>& all();
    // The one from the settings, lavender when that one is unknown
    static const AccentColor& current();
    static void applyTo(QPalette& palette);

    QColor color(bool dark) const
    {
        return dark ? onDark : onLight;
    }
    QIcon swatch() const;
};

// One of the colors to choose from in the settings
class AccentButton final : public QAbstractButton
{
    Q_OBJECT

public:
    AccentButton(const AccentColor& accent, QWidget* parent);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    AccentColor m_accent;
};

#endif // KEEPASSXC_ACCENTCOLORS_H
