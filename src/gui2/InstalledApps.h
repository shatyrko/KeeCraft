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

#ifndef KEEWARDEN_INSTALLEDAPPS_H
#define KEEWARDEN_INSTALLEDAPPS_H

#include <QIcon>
#include <QStringList>

// The apps of this computer, from their desktop files
namespace InstalledApps
{
    // Reads the desktop files again
    void reload();
    // The icon of the app that one of these names clearly means, the best name first. Null when it is not certain.
    // A name can be that of the app, of its command or of its desktop file, or an ID that starts with the latter.
    QIcon icon(const QStringList& names);
} // namespace InstalledApps

#endif // KEEWARDEN_INSTALLEDAPPS_H
