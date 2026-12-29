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

#include "SyncDiscovery.h"

#include "SyncStore.h"

#include <QtGlobal>

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QSet>

namespace
{
    const QString Service = QStringLiteral("org.freedesktop.Avahi");
    const QString ServerInterface = QStringLiteral("org.freedesktop.Avahi.Server");
    const QString BrowserInterface = QStringLiteral("org.freedesktop.Avahi.ServiceBrowser");
    const QString GroupInterface = QStringLiteral("org.freedesktop.Avahi.EntryGroup");
    const QString ServiceType = QStringLiteral("_kdbx-sync._tcp");
    constexpr int AnyInterface = -1;
    constexpr int AnyProtocol = -1;
    constexpr int IPv4 = 0;
    constexpr int CallTimeoutMs = 3000;
    constexpr int MaxDevices = 50;

    QDBusMessage
    call(const QString& path, const QString& interface, const QString& method, const QVariantList& arguments)
    {
        auto message = QDBusMessage::createMethodCall(Service, path, interface, method);
        message.setArguments(arguments);
        return QDBusConnection::systemBus().call(message, QDBus::Block, CallTimeoutMs);
    }

    QString keyOf(int interface, int protocol, const QString& name)
    {
        return QStringLiteral("%1/%2/%3").arg(interface).arg(protocol).arg(name);
    }
} // namespace

SyncDiscovery::SyncDiscovery(QObject* parent)
    : QObject(parent)
{
}

SyncDiscovery::~SyncDiscovery()
{
    stopAnnouncing();
    stop();
}

bool SyncDiscovery::start()
{
    if (!m_browser.isEmpty()) {
        return true;
    }
    auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        return false;
    }
    // Before the browser exists: it reports what it already knows at once
    bus.connect(Service,
                {},
                BrowserInterface,
                QStringLiteral("ItemNew"),
                this,
                SLOT(itemNew(int, int, QString, QString, QString, uint)));
    bus.connect(Service,
                {},
                BrowserInterface,
                QStringLiteral("ItemRemove"),
                this,
                SLOT(itemRemove(int, int, QString, QString, QString, uint)));
    const auto reply = call(QStringLiteral("/"),
                            ServerInterface,
                            QStringLiteral("ServiceBrowserNew"),
                            {AnyInterface, IPv4, ServiceType, QStringLiteral("local"), 0U});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        stop();
        return false;
    }
    m_browser = reply.arguments().constFirst().value<QDBusObjectPath>().path();
    return true;
}

void SyncDiscovery::stop()
{
    auto bus = QDBusConnection::systemBus();
    bus.disconnect(Service,
                   {},
                   BrowserInterface,
                   QStringLiteral("ItemNew"),
                   this,
                   SLOT(itemNew(int, int, QString, QString, QString, uint)));
    bus.disconnect(Service,
                   {},
                   BrowserInterface,
                   QStringLiteral("ItemRemove"),
                   this,
                   SLOT(itemRemove(int, int, QString, QString, QString, uint)));
    if (!m_browser.isEmpty()) {
        call(std::exchange(m_browser, {}), BrowserInterface, QStringLiteral("Free"), {});
    }
    m_devices.clear();
}

bool SyncDiscovery::announce(const QString& name, const QString& fingerprint, quint16 port, const QString& icon)
{
    stopAnnouncing();
    const auto created = call(QStringLiteral("/"), ServerInterface, QStringLiteral("EntryGroupNew"), {});
    if (created.type() != QDBusMessage::ReplyMessage || created.arguments().isEmpty()) {
        return false;
    }
    const auto group = created.arguments().constFirst().value<QDBusObjectPath>().path();
    QDBusArgument text;
    text.beginArray(QMetaType(QMetaType::QByteArray));
    text << QByteArrayLiteral("v=1") << "id=" + fingerprint.left(IdStartLength).toLatin1();
    if (!icon.isEmpty()) {
        text << "icon=" + icon.toLatin1();
    }
    text.endArray();
    // Two devices may have the same name; the second one gets a number
    auto unique = name.toUtf8().left(60);
    for (int i = 2; i <= 5; ++i) {
        const auto added = call(group,
                                GroupInterface,
                                QStringLiteral("AddService"),
                                {AnyInterface,
                                 AnyProtocol,
                                 0U,
                                 QString::fromUtf8(unique),
                                 ServiceType,
                                 QString(),
                                 QString(),
                                 QVariant::fromValue(port),
                                 QVariant::fromValue(text)});
        if (added.type() == QDBusMessage::ReplyMessage
            && call(group, GroupInterface, QStringLiteral("Commit"), {}).type() == QDBusMessage::ReplyMessage) {
            m_entryGroup = group;
            return true;
        }
        if (!added.errorName().contains(QLatin1String("Collision"))) {
            break;
        }
        unique = name.toUtf8().left(56) + " (" + QByteArray::number(i) + ")";
    }
    call(group, GroupInterface, QStringLiteral("Free"), {});
    return false;
}

void SyncDiscovery::stopAnnouncing()
{
    if (!m_entryGroup.isEmpty()) {
        call(std::exchange(m_entryGroup, {}), GroupInterface, QStringLiteral("Free"), {});
    }
}

void SyncDiscovery::itemNew(int interface,
                            int protocol,
                            const QString& name,
                            const QString& type,
                            const QString& domain,
                            uint flags)
{
    Q_UNUSED(flags);
    if (type != ServiceType) {
        return;
    }
    auto message =
        QDBusMessage::createMethodCall(Service, QStringLiteral("/"), ServerInterface, QStringLiteral("ResolveService"));
    message.setArguments({interface, protocol, name, type, domain, IPv4, 0U});
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (!watcher->isError()) {
            resolved(watcher->reply());
        }
    });
}

void SyncDiscovery::resolved(const QDBusMessage& reply)
{
    // interface, protocol, name, type, domain, host, address protocol, address, port, text, flags
    const auto values = reply.arguments();
    if (values.size() < 10 || m_browser.isEmpty()) {
        return;
    }
    Device device{values.at(2).toString(), {}, values.at(7).toString(), static_cast<quint16>(values.at(8).toUInt())};
    for (const auto& text : qdbus_cast<QList<QByteArray>>(values.at(9))) {
        if (text.startsWith("id=")) {
            device.idStart = QString::fromLatin1(text.mid(3));
        } else if (text.startsWith("icon=")) {
            device.icon = SyncStore::cleanIcon(QString::fromLatin1(text.mid(5)));
        }
    }
    if (device.idStart.size() != IdStartLength || device.address.isEmpty() || device.port == 0) {
        return;
    }
    if (m_devices.size() >= MaxDevices) {
        return;
    }
    m_devices.insert(keyOf(values.at(0).toInt(), values.at(1).toInt(), device.name), device);
    emit changed();
}

void SyncDiscovery::itemRemove(int interface,
                               int protocol,
                               const QString& name,
                               const QString& type,
                               const QString& domain,
                               uint flags)
{
    Q_UNUSED(domain);
    Q_UNUSED(flags);
    if (type == ServiceType && m_devices.remove(keyOf(interface, protocol, name))) {
        emit changed();
    }
}

QList<SyncDiscovery::Device> SyncDiscovery::devices() const
{
    // One device may be found through several network cards
    QList<Device> result;
    QSet<QString> seen;
    for (const auto& device : m_devices) {
        if (!seen.contains(device.idStart)) {
            seen.insert(device.idStart);
            result.append(device);
        }
    }
    for (auto& device : result) {
        device.name = SyncStore::cleanName(device.name);
    }
    std::sort(result.begin(), result.end(), [](const Device& a, const Device& b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    return result;
}
#else
class QDBusMessage
{
};

SyncDiscovery::SyncDiscovery(QObject* parent)
    : QObject(parent)
{
}
SyncDiscovery::~SyncDiscovery() = default;
bool SyncDiscovery::start()
{
    return false;
}
void SyncDiscovery::stop()
{
}
bool SyncDiscovery::announce(const QString&, const QString&, quint16, const QString&)
{
    return false;
}
void SyncDiscovery::stopAnnouncing()
{
}
void SyncDiscovery::itemNew(int, int, const QString&, const QString&, const QString&, uint)
{
}
void SyncDiscovery::itemRemove(int, int, const QString&, const QString&, const QString&, uint)
{
}
void SyncDiscovery::resolved(const QDBusMessage&)
{
}
QList<SyncDiscovery::Device> SyncDiscovery::devices() const
{
    return {};
}
#endif
