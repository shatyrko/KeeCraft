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

#ifndef KEEWARDEN_SYNCFILE_H
#define KEEWARDEN_SYNCFILE_H

#include <QByteArray>
#include <optional>

// Looks at the part of a vault file that anyone can write without its key, before the file is accepted
namespace SyncFile
{
    // What it costs to open the file, whoever wrote it
    struct Cost
    {
        quint64 memory = 0; // Argon2: bytes
        quint64 rounds = 0; // Argon2: times that the memory is filled
        quint64 lanes = 0; // Argon2
        quint64 aesRounds = 0;
    };

    // Nothing if it is no vault file that can be read here
    std::optional<Cost> cost(const QByteArray& file);
    // Not more expensive than the limits, or than the vault is already
    bool isAcceptable(const QByteArray& file, const QByteArray& current);
} // namespace SyncFile

#endif // KEEWARDEN_SYNCFILE_H
