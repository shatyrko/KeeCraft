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

#ifndef KEEWARDEN_SYNCDISCOVERY_H
#define KEEWARDEN_SYNCDISCOVERY_H

#include <QHash>
#include <QObject>
#include <QVariant>

class QDBusMessage;

// Announces this device in the local network and finds others, through the Avahi service of the system.
// What it finds are hints: who a device is only its certificate can tell.
class SyncDiscovery final : public QObject
{
    Q_OBJECT

public:
    struct Device
    {
        QString name;
        QString idStart; // The first characters of the fingerprint
        QString address;
        quint16 port = 0;
        QString icon;
    };

    explicit SyncDiscovery(QObject* parent = nullptr);
    ~SyncDiscovery() override;

    // False without Avahi: devices can still be added by address
    bool start();
    void stop();
    bool announce(const QString& name, const QString& fingerprint, quint16 port, const QString& icon = {});
    void stopAnnouncing();
    QList<Device> devices() const;

    static constexpr int IdStartLength = 16;

signals:
    void changed();

private slots:
    void
    itemNew(int interface, int protocol, const QString& name, const QString& type, const QString& domain, uint flags);
    void itemRemove(int interface,
                    int protocol,
                    const QString& name,
                    const QString& type,
                    const QString& domain,
                    uint flags);
    void resolved(const QDBusMessage& reply);

private:
    QString m_browser;
    QString m_entryGroup;
    QHash<QString, Device> m_devices; // By interface, protocol and name
};

#endif // KEEWARDEN_SYNCDISCOVERY_H
