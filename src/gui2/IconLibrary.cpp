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

#include "IconLibrary.h"

#include "core/Resources.h"
#include "gui2/ModernTheme.h"

#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <numeric>

namespace
{
    struct Library
    {
        QList<LibraryIcon> symbols;
        QList<LibraryIcon> logos;

        Library()
        {
            QFile file(resources()->dataPath(QStringLiteral("iconlibrary/index.json")));
            if (!QImageReader::supportedImageFormats().contains("webp") || !file.open(QIODevice::ReadOnly)) {
                return;
            }
            const auto index = QJsonDocument::fromJson(file.readAll()).object();
            read(index, QStringLiteral("general"), symbols);
            read(index, QStringLiteral("logos"), logos);
        }

        static void read(const QJsonObject& index, const QString& folder, QList<LibraryIcon>& icons)
        {
            const auto entries = index.value(folder).toArray();
            icons.reserve(entries.size());
            for (const auto& value : entries) {
                const auto entry = value.toObject();
                const auto file = entry.value(QStringLiteral("file")).toString();
                auto words = entry.value(QStringLiteral("name")).toString();
                const auto name = words;
                for (const auto& term : entry.value(QStringLiteral("terms")).toArray()) {
                    words += QLatin1Char(' ') + term.toString();
                }
                icons.append({resources()->dataPath(QStringLiteral("iconlibrary/%1/%2.webp").arg(folder, file)),
                              name,
                              IconLibrary::searchForm(words)});
            }
        }
    };
} // namespace

namespace IconLibrary
{
    const QList<LibraryIcon>& icons(Section section)
    {
        static const Library library;
        return section == Section::Symbols ? library.symbols : library.logos;
    }

    QString searchForm(const QString& text)
    {
        // Without accents, so that "peche" finds "pêche"
        QString result;
        for (const auto& character : text.normalized(QString::NormalizationForm_D)) {
            if (!character.isMark()) {
                result.append(character.toLower());
            }
        }
        return result.simplified();
    }

    QList<int> search(const QList<LibraryIcon>& icons, const QString& query)
    {
        const auto form = searchForm(query);
        QList<int> found;
        if (form.isEmpty()) {
            found.resize(icons.size());
            std::iota(found.begin(), found.end(), 0);
            return found;
        }
        const auto words = form.split(QLatin1Char(' '));
        for (int i = 0; i < icons.size(); ++i) {
            if (std::all_of(words.cbegin(), words.cend(), [&](const QString& word) {
                    return icons.at(i).words.contains(word);
                })) {
                found.append(i);
            }
        }
        std::stable_partition(found.begin(), found.end(), [&](int i) { return icons.at(i).words.startsWith(form); });
        return found;
    }
} // namespace IconLibrary

IconLibraryModel::IconLibraryModel(IconLibrary::Section section, qreal devicePixelRatio, QObject* parent)
    : QAbstractListModel(parent)
    , m_icons(IconLibrary::icons(section))
    , m_shown(IconLibrary::search(m_icons, {}))
    , m_ratio(devicePixelRatio)
{
}

void IconLibraryModel::setQuery(const QString& query)
{
    beginResetModel();
    m_shown = IconLibrary::search(m_icons, query);
    endResetModel();
}

const LibraryIcon& IconLibraryModel::iconAt(int row) const
{
    return m_icons.at(m_shown.at(row));
}

int IconLibraryModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_shown.size();
}

QVariant IconLibraryModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_shown.size()) {
        return {};
    }
    const int number = m_shown.at(index.row());
    const auto& icon = m_icons.at(number);
    if (role == Qt::ToolTipRole || role == Qt::AccessibleTextRole) {
        return icon.name;
    }
    if (role == Qt::DecorationRole) {
        auto it = m_pixmaps.constFind(number);
        if (it == m_pixmaps.constEnd()) {
            it = m_pixmaps.insert(number, ModernTheme::fitIcon(QPixmap(icon.path), 28, m_ratio));
        }
        return *it;
    }
    return {};
}
