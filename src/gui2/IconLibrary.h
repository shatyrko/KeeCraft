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

#ifndef KEEPASSXC_ICONLIBRARY_H
#define KEEPASSXC_ICONLIBRARY_H

#include <QAbstractListModel>
#include <QHash>
#include <QPixmap>

struct LibraryIcon
{
    QString path;
    QString name;
    QString words; // What a search looks at, in simple lower case letters
};

namespace IconLibrary
{
    enum class Section
    {
        Symbols,
        Logos
    };

    // Empty when the icons are not installed or this Qt cannot read them
    const QList<LibraryIcon>& icons(Section section);
    QString searchForm(const QString& text);
    // Icons with all words of the query, the ones whose name starts with it first
    QList<int> search(const QList<LibraryIcon>& icons, const QString& query);
} // namespace IconLibrary

// Reads each picture only when it comes into view
class IconLibraryModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    IconLibraryModel(IconLibrary::Section section, qreal devicePixelRatio, QObject* parent);

    void setQuery(const QString& query);
    const LibraryIcon& iconAt(int row) const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    const QList<LibraryIcon>& m_icons;
    QList<int> m_shown;
    qreal m_ratio;
    mutable QHash<int, QPixmap> m_pixmaps;
};

#endif // KEEPASSXC_ICONLIBRARY_H
