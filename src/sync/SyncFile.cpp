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

#include "SyncFile.h"

#include <QtEndian>
#include <algorithm>

namespace
{
    constexpr quint64 MaxMemory = 1024ULL * 1024 * 1024;
    constexpr quint64 MaxWork = 16 * MaxMemory; // Memory times rounds
    constexpr quint64 MaxLanes = 64;
    constexpr quint64 MaxAesRounds = 500ULL * 1000 * 1000;

    constexpr int TransformRoundsField = 6; // KDBX 3
    constexpr int KdfParametersField = 11; // KDBX 4

    class Reader
    {
    public:
        explicit Reader(const QByteArray& data)
            : m_data(data)
        {
        }
        bool ok() const
        {
            return m_ok;
        }
        QByteArray bytes(quint64 count)
        {
            if (!m_ok || count > static_cast<quint64>(m_data.size() - m_at)) {
                m_ok = false;
                return {};
            }
            const auto result = m_data.mid(m_at, static_cast<qsizetype>(count));
            m_at += static_cast<qsizetype>(count);
            return result;
        }
        template <typename T> T number()
        {
            const auto raw = bytes(sizeof(T));
            return m_ok ? qFromLittleEndian<T>(raw.constData()) : T(0);
        }

    private:
        const QByteArray m_data;
        qsizetype m_at = 0;
        bool m_ok = true;
    };

    // A value that is given twice counts with the higher one: which of them is used does not matter then
    bool readParameters(const QByteArray& map, SyncFile::Cost* cost)
    {
        Reader reader(map);
        reader.number<quint16>(); // Version
        while (reader.ok()) {
            const auto type = reader.number<quint8>();
            if (type == 0) {
                return reader.ok();
            }
            const auto name = reader.bytes(reader.number<quint32>());
            const auto value = reader.bytes(reader.number<quint32>());
            quint64* target = name == "M"   ? &cost->memory
                              : name == "I" ? &cost->rounds
                              : name == "P" ? &cost->lanes
                              : name == "R" ? &cost->aesRounds
                                            : nullptr;
            if (!target) {
                continue;
            }
            quint64 number = 0;
            if ((type == 0x04 || type == 0x0C) && value.size() == 4) {
                number = qFromLittleEndian<quint32>(value.constData());
            } else if ((type == 0x05 || type == 0x0D) && value.size() == 8) {
                number = qFromLittleEndian<quint64>(value.constData());
            } else {
                return false; // Text would be read as a number too
            }
            *target = std::max(*target, number);
        }
        return false;
    }
} // namespace

std::optional<SyncFile::Cost> SyncFile::cost(const QByteArray& file)
{
    Reader reader(file);
    if (reader.bytes(8) != QByteArray::fromHex("03d9a29a67fb4bb5")) {
        return {};
    }
    const auto major = reader.number<quint32>() >> 16;
    if (major < 2 || major > 4) {
        return {};
    }
    Cost cost;
    while (reader.ok()) {
        const auto field = reader.number<quint8>();
        const auto data = reader.bytes(major == 4 ? reader.number<quint32>() : reader.number<quint16>());
        if (!reader.ok()) {
            break;
        }
        if (field == 0) {
            return cost;
        }
        if (major == 4 && field == KdfParametersField && !readParameters(data, &cost)) {
            return {};
        }
        if (major < 4 && field == TransformRoundsField) {
            if (data.size() != 8) {
                return {};
            }
            cost.aesRounds = std::max(cost.aesRounds, qFromLittleEndian<quint64>(data.constData()));
        }
    }
    return {};
}

bool SyncFile::isAcceptable(const QByteArray& file, const QByteArray& current)
{
    const auto wanted = cost(file);
    if (!wanted) {
        return false;
    }
    const auto own = cost(current).value_or(Cost());
    const auto work = [](const Cost& cost) {
        // Without an overflow
        return cost.rounds && cost.memory > ~0ULL / cost.rounds ? ~0ULL : cost.memory * cost.rounds;
    };
    return wanted->memory <= std::max(MaxMemory, own.memory) && work(*wanted) <= std::max(MaxWork, work(own))
           && wanted->rounds <= std::max(MaxWork / (1024 * 1024), own.rounds)
           && wanted->lanes <= std::max(MaxLanes, own.lanes)
           && wanted->aesRounds <= std::max(MaxAesRounds, own.aesRounds);
}
