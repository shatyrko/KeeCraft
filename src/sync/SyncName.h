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

#ifndef KEEWARDEN_SYNCNAME_H
#define KEEWARDEN_SYNCNAME_H

#include <QString>
#include <QStringList>

// What a device is called, such as "Brave Banana" with a banana. The name of the computer stays private.
namespace SyncName
{
    struct Name
    {
        QString name;
        QString icon; // One of icons()
    };

    // Not the current one
    Name random(const QString& current = {});
    // The words that devices exchange. They are part of the protocol.
    QStringList icons();
    // Of the picture for that word, also when the word is unknown
    QString picture(const QString& icon);
} // namespace SyncName

#endif // KEEWARDEN_SYNCNAME_H
