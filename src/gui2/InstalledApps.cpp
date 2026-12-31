/*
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

#include "InstalledApps.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>

namespace
{
    struct Known
    {
        QHash<QString, QString> ids; // Desktop file to icon
        QHash<QString, QString> names; // Name, command or window class to icon
        bool read = false;
    };

    Known& known()
    {
        static Known apps;
        return apps;
    }

    // "Google Chrome", "google-chrome" and "GoogleChrome" are the same
    QString plain(const QString& name)
    {
        QString result;
        for (const auto letter : name) {
            if (letter.isLetterOrNumber()) {
                result.append(letter.toLower());
            }
        }
        return result;
    }

    void add(QHash<QString, QString>& names, const QString& name, const QString& icon)
    {
        if (name.size() > 1 && !names.contains(name)) {
            names.insert(name, icon);
        }
    }

    void readFile(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return;
        }
        QHash<QString, QString> values;
        bool inside = false;
        while (!file.atEnd()) {
            const auto line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.startsWith(QLatin1Char('['))) {
                if (inside) {
                    break;
                }
                inside = line == QLatin1String("[Desktop Entry]");
            } else if (const auto sign = line.indexOf(QLatin1Char('=')); inside && sign > 0) {
                values.insert(line.left(sign).trimmed(), line.mid(sign + 1).trimmed());
            }
        }
        const auto icon = values.value(QStringLiteral("Icon"));
        if (icon.isEmpty() || values.value(QStringLiteral("Hidden")) == QLatin1String("true")
            || values.value(QStringLiteral("Type")) != QLatin1String("Application")) {
            return;
        }
        auto& apps = known();
        const auto id = QFileInfo(path).completeBaseName();
        add(apps.ids, id.toLower(), icon);
        add(apps.names, plain(id), icon);
        add(apps.names, plain(values.value(QStringLiteral("Name"))), icon);
        add(apps.names, plain(values.value(QStringLiteral("StartupWMClass"))), icon);
        // Only a program that is there for one app, not "env" or "flatpak"
        static const QStringList starters{QStringLiteral("env"),
                                          QStringLiteral("sh"),
                                          QStringLiteral("bash"),
                                          QStringLiteral("flatpak"),
                                          QStringLiteral("snap"),
                                          QStringLiteral("gtk-launch"),
                                          QStringLiteral("xdg-open"),
                                          QStringLiteral("python"),
                                          QStringLiteral("python3"),
                                          QStringLiteral("java"),
                                          QStringLiteral("wine"),
                                          QStringLiteral("electron")};
        const auto command = values.value(QStringLiteral("Exec")).section(QLatin1Char(' '), 0, 0);
        const auto program = QFileInfo(QString(command).remove(QLatin1Char('"'))).fileName();
        if (!starters.contains(program)) {
            add(apps.names, plain(program), icon);
        }
    }

    QIcon load(const QString& icon)
    {
        return QDir::isAbsolutePath(icon) ? (QFileInfo::exists(icon) ? QIcon(icon) : QIcon()) : QIcon::fromTheme(icon);
    }

    QString find(const QString& name)
    {
        const auto& apps = known();
        // An ID like org.gnome.Evolution.Data.Source belongs to org.gnome.Evolution
        for (auto id = name.toLower(); id.count(QLatin1Char('.')) >= 2; id = id.section(QLatin1Char('.'), 0, -2)) {
            if (const auto icon = apps.ids.value(id); !icon.isEmpty()) {
                return icon;
            }
        }
        // What apps add to their own name for the key to their data
        auto shortened = name.trimmed();
        for (const auto* ending : {" Safe Storage", " Keys", " Key", " Encryption", "-safe-storage"}) {
            if (shortened.endsWith(QLatin1String(ending), Qt::CaseInsensitive)) {
                shortened.chop(static_cast<int>(qstrlen(ending)));
                break;
            }
        }
        static const QHash<QString, QStringList> others{
            {QStringLiteral("chrome"), {QStringLiteral("googlechrome"), QStringLiteral("googlechromestable")}},
            {QStringLiteral("brave"), {QStringLiteral("bravebrowser")}},
            {QStringLiteral("code"), {QStringLiteral("visualstudiocode")}},
            {QStringLiteral("edge"), {QStringLiteral("microsoftedge")}},
            {QStringLiteral("microsoftedge"), {QStringLiteral("microsoftedgestable")}},
            {QStringLiteral("vscode"), {QStringLiteral("visualstudiocode"), QStringLiteral("code")}},
        };
        const auto key = plain(shortened);
        for (const auto& candidate : QStringList(key) + others.value(key)) {
            if (const auto icon = apps.names.value(candidate); !icon.isEmpty()) {
                return icon;
            }
        }
        return {};
    }
} // namespace

namespace InstalledApps
{
    void reload()
    {
        known() = {};
        known().read = true;
        // The folder of the person comes first
        for (const auto& folder : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            const QDir dir(folder);
            for (const auto& name : dir.entryList({QStringLiteral("*.desktop")}, QDir::Files | QDir::Readable)) {
                readFile(dir.filePath(name));
            }
        }
    }

    QIcon icon(const QStringList& names)
    {
        if (!known().read) {
            reload();
        }
        for (const auto& name : names) {
            if (const auto found = find(name); !found.isEmpty()) {
                if (const auto picture = load(found); !picture.isNull()) {
                    return picture;
                }
            }
        }
        return {};
    }
} // namespace InstalledApps
