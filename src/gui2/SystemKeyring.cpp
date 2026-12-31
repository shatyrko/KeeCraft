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

#include "SystemKeyring.h"

#include "config-keepassx.h"

#include "core/Config.h"

#ifdef KPXC_FEATURE_FDOSECRETS
#include "fdosecrets/objects/SessionCipher.h"
#endif

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QPointer>
#include <QStringDecoder>

#include <algorithm>
#include <utility>

namespace
{
    const auto SecretService = QStringLiteral("org.freedesktop.secrets");
    const auto SecretPath = QStringLiteral("/org/freedesktop/secrets");
    const auto SecretPrefix = QStringLiteral("org.freedesktop.Secret.");
    const auto NetworkManager = QStringLiteral("org.freedesktop.NetworkManager");
    const auto NetworkManagerSettings = QStringLiteral("/org/freedesktop/NetworkManager/Settings");
    const auto WirelessSecurity = QStringLiteral("802-11-wireless-security");
    const auto Enterprise = QStringLiteral("802-1x");
    // A window with a question can be open for that long
    constexpr int QuestionTimeoutMs = 5 * 60 * 1000;
    // A new key exchange, in the rare case that both sides disagree about leading zeros in a key
    constexpr int SecretAttempts = 3;

    using NmSettings = QMap<QString, QVariantMap>;

    std::unique_ptr<std::pair<QDBusConnection, QDBusConnection>>& connections()
    {
        static std::unique_ptr<std::pair<QDBusConnection, QDBusConnection>> pair;
        return pair;
    }

    bool failed(const QDBusMessage& reply)
    {
        return reply.type() != QDBusMessage::ReplyMessage;
    }

    QDBusMessage
    secretCall(const QString& path, const QString& interface, const QString& method, const QVariantList& arguments = {})
    {
        auto message = QDBusMessage::createMethodCall(SecretService, path, interface, method);
        message.setArguments(arguments);
        // Starting a keyring is up to the system
        message.setAutoStartService(false);
        return message;
    }

    QDBusMessage allProperties(const QString& path, const QString& interface)
    {
        return secretCall(path,
                          QStringLiteral("org.freedesktop.DBus.Properties"),
                          QStringLiteral("GetAll"),
                          {SecretPrefix + interface});
    }

    QDBusMessage networkCall(const QString& path, const QString& interface, const QString& method)
    {
        auto message = QDBusMessage::createMethodCall(NetworkManager, path, interface, method);
        message.setAutoStartService(false);
        return message;
    }

    QDateTime fromSeconds(const QVariant& seconds)
    {
        const auto value = seconds.toULongLong();
        return value ? QDateTime::fromSecsSinceEpoch(static_cast<qint64>(value)) : QDateTime();
    }

    QString fieldName(const QString& attribute)
    {
        const auto name = attribute.toLower();
        if (name == QLatin1String("application") || name == QLatin1String("app")) {
            return SystemKeyring::tr("Application");
        }
        if (name == QLatin1String("username") || name == QLatin1String("user") || name == QLatin1String("account")) {
            return SystemKeyring::tr("Username");
        }
        if (name == QLatin1String("service")) {
            return SystemKeyring::tr("Service");
        }
        if (name == QLatin1String("server") || name == QLatin1String("host")) {
            return SystemKeyring::tr("Server");
        }
        if (name == QLatin1String("url") || name == QLatin1String("uri")) {
            return SystemKeyring::tr("URL");
        }
        return attribute;
    }

    // The well-known ones first, the rest by name
    int fieldRank(const QString& attribute)
    {
        static const QStringList order{QStringLiteral("application"),
                                       QStringLiteral("app"),
                                       QStringLiteral("service"),
                                       QStringLiteral("server"),
                                       QStringLiteral("host"),
                                       QStringLiteral("url"),
                                       QStringLiteral("uri"),
                                       QStringLiteral("username"),
                                       QStringLiteral("user"),
                                       QStringLiteral("account")};
        const auto index = order.indexOf(attribute.toLower());
        return index < 0 ? static_cast<int>(order.size()) : static_cast<int>(index);
    }

    SystemKeyring::Item appItem(const QString& path, const QVariantMap& properties)
    {
        SystemKeyring::Item item;
        item.kind = SystemKeyring::Kind::App;
        item.id = path;
        item.title = properties.value(QStringLiteral("Label")).toString().simplified();
        item.locked = properties.value(QStringLiteral("Locked")).toBool();
        item.created = fromSeconds(properties.value(QStringLiteral("Created")));
        item.modified = fromSeconds(properties.value(QStringLiteral("Modified")));

        const auto attributes = qdbus_cast<QMap<QString, QString>>(properties.value(QStringLiteral("Attributes")));
        auto names = attributes.keys();
        std::stable_sort(
            names.begin(), names.end(), [](const QString& a, const QString& b) { return fieldRank(a) < fieldRank(b); });
        for (const auto& name : std::as_const(names)) {
            const auto value = attributes.value(name);
            if (value.isEmpty() || name.startsWith(QLatin1String("xdg:"))) {
                continue;
            }
            item.fields.append({fieldName(name), value});
            if (item.subtitle.isEmpty() && value != item.title) {
                item.subtitle = value.simplified();
            }
        }
        for (const auto* name : {"application", "app", "app_id"}) {
            if (const auto value = attributes.value(QLatin1String(name)).simplified(); !value.isEmpty()) {
                item.appNames.append(value);
            }
        }
        const bool named = !item.appNames.isEmpty();
        for (const auto* name : {"xdg:schema", "service"}) {
            if (const auto value = attributes.value(QLatin1String(name)).simplified(); !value.isEmpty()) {
                item.appNames.append(value);
            }
        }
        // Many apps are built on Chromium and leave its name in the title
        if (!named && !item.title.isEmpty()) {
            item.appNames.append(item.title);
        }
        if (item.title.isEmpty()) {
            item.title = item.subtitle.isEmpty() ? SystemKeyring::tr("Untitled") : item.subtitle;
        }
        return item;
    }

    QString securityName(const QString& keyManagement)
    {
        if (keyManagement == QLatin1String("wpa-psk")) {
            return SystemKeyring::tr("WPA Personal");
        }
        if (keyManagement == QLatin1String("sae")) {
            return SystemKeyring::tr("WPA3 Personal");
        }
        if (keyManagement == QLatin1String("wpa-eap")) {
            return SystemKeyring::tr("WPA Enterprise");
        }
        if (keyManagement == QLatin1String("wpa-eap-suite-b-192")) {
            return SystemKeyring::tr("WPA3 Enterprise");
        }
        if (keyManagement == QLatin1String("none") || keyManagement == QLatin1String("ieee8021x")) {
            return SystemKeyring::tr("WEP");
        }
        if (keyManagement == QLatin1String("owe")) {
            return SystemKeyring::tr("Open, encrypted");
        }
        return keyManagement;
    }

    SystemKeyring::Item wifiItem(const QString& path, const NmSettings& settings)
    {
        const auto connection = settings.value(QStringLiteral("connection"));
        const auto security = settings.value(WirelessSecurity);
        const auto keyManagement = security.value(QStringLiteral("key-mgmt")).toString();
        const auto network = QString::fromUtf8(
            settings.value(QStringLiteral("802-11-wireless")).value(QStringLiteral("ssid")).toByteArray());

        SystemKeyring::Item item;
        item.kind = SystemKeyring::Kind::Wifi;
        item.id = path;
        item.title = network.isEmpty() ? connection.value(QStringLiteral("id")).toString() : network;
        item.subtitle = security.isEmpty() ? SystemKeyring::tr("Open network") : securityName(keyManagement);
        item.lastUsed = fromSeconds(connection.value(QStringLiteral("timestamp")));
        if (settings.contains(Enterprise)) {
            item.secretGroup = Enterprise;
            const auto identity = settings.value(Enterprise).value(QStringLiteral("identity")).toString();
            if (!identity.isEmpty()) {
                item.fields.append({SystemKeyring::tr("Username"), identity});
            }
        } else if (!security.isEmpty() && keyManagement != QLatin1String("owe")) {
            item.secretGroup = WirelessSecurity;
        }
        item.fields.append({SystemKeyring::tr("Security"), item.subtitle});
        return item;
    }

    // Not every secret is text
    QString secretText(const QByteArray& value)
    {
        QStringDecoder decoder(QStringDecoder::Utf8);
        const QString text = decoder(value);
        return decoder.hasError() || text.contains(QChar(0)) ? QString::fromLatin1(value.toBase64()) : text;
    }
} // namespace

SystemKeyring::SystemKeyring(QObject* parent)
    : QObject(parent)
    , m_sessionBus(connections() ? connections()->first : QDBusConnection::sessionBus())
    , m_systemBus(connections() ? connections()->second : QDBusConnection::systemBus())
{
}

SystemKeyring::~SystemKeyring() = default;

void SystemKeyring::setConnections(const QDBusConnection& session, const QDBusConnection& system)
{
    connections() = std::make_unique<std::pair<QDBusConnection, QDBusConnection>>(session, system);
}

const QList<SystemKeyring::Item>& SystemKeyring::items() const
{
    return m_items;
}

int SystemKeyring::count(Kind kind) const
{
    return static_cast<int>(
        std::count_if(m_items.cbegin(), m_items.cend(), [kind](const Item& item) { return item.kind == kind; }));
}

bool SystemKeyring::hasLocked() const
{
    return !m_lockedCollections.isEmpty();
}

void SystemKeyring::clear()
{
    ++m_generation;
    ++m_loadGeneration;
    m_pending = 0;
    m_items.clear();
    m_found.clear();
    m_lockedCollections.clear();
    m_foundLocked.clear();
}

void SystemKeyring::call(const QDBusConnection& connection, const QDBusMessage& message, Handler handler, int timeout)
{
    auto* watcher = new QDBusPendingCallWatcher(connection.asyncCall(message, timeout), this);
    connect(watcher,
            &QDBusPendingCallWatcher::finished,
            this,
            [this, handler = std::move(handler), generation = m_generation](QDBusPendingCallWatcher* finished) {
                finished->deleteLater();
                if (generation == m_generation) {
                    handler(finished->reply());
                }
            });
}

// One of the many questions of reload(), which is over when none is left
void SystemKeyring::load(const QDBusConnection& connection, const QDBusMessage& message, Handler handler)
{
    ++m_pending;
    call(connection,
         message,
         [this, handler = std::move(handler), generation = m_loadGeneration](const QDBusMessage& reply) {
             if (generation != m_loadGeneration) {
                 return;
             }
             if (!failed(reply)) {
                 handler(reply);
             }
             if (--m_pending == 0) {
                 loadDone();
             }
         });
}

void SystemKeyring::reload()
{
    if (!config()->get(Config::GUI_SystemKeyring).toBool()) {
        clear();
        emit changed();
        return;
    }
    ++m_loadGeneration;
    m_pending = 0;
    m_found.clear();
    m_foundLocked.clear();
#ifdef KPXC_FEATURE_FDOSECRETS
    if (m_sessionBus.isConnected()) {
        loadApps();
    }
#endif
    if (m_systemBus.isConnected()) {
        loadWifi();
    }
}

void SystemKeyring::loadApps()
{
    auto owner = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
                                                QStringLiteral("/org/freedesktop/DBus"),
                                                QStringLiteral("org.freedesktop.DBus"),
                                                QStringLiteral("GetNameOwner"));
    owner.setArguments({SecretService});
    load(m_sessionBus, owner, [this](const QDBusMessage& reply) {
        if (reply.arguments().value(0).toString() == m_sessionBus.baseService()) {
            return; // This app does that job itself, those passwords are in a vault
        }
        load(m_sessionBus, allProperties(SecretPath, QStringLiteral("Service")), [this](const QDBusMessage& service) {
            const auto properties = qdbus_cast<QVariantMap>(service.arguments().value(0));
            const auto collections =
                qdbus_cast<QList<QDBusObjectPath>>(properties.value(QStringLiteral("Collections")));
            for (const auto& collection : collections) {
                const auto path = collection.path();
                load(m_sessionBus,
                     allProperties(path, QStringLiteral("Collection")),
                     [this, path](const QDBusMessage& answer) {
                         const auto values = qdbus_cast<QVariantMap>(answer.arguments().value(0));
                         const auto items = qdbus_cast<QList<QDBusObjectPath>>(values.value(QStringLiteral("Items")));
                         if (values.value(QStringLiteral("Locked")).toBool()) {
                             m_foundLocked.append(path);
                             return; // Without names there is nothing to show yet
                         }
                         for (const auto& item : items) {
                             load(m_sessionBus,
                                  allProperties(item.path(), QStringLiteral("Item")),
                                  [this, id = item.path()](const QDBusMessage& found) {
                                      m_found.append(appItem(id, qdbus_cast<QVariantMap>(found.arguments().value(0))));
                                  });
                         }
                     });
            }
        });
    });
}

void SystemKeyring::loadWifi()
{
    const auto list = networkCall(NetworkManagerSettings,
                                  QStringLiteral("org.freedesktop.NetworkManager.Settings"),
                                  QStringLiteral("ListConnections"));
    load(m_systemBus, list, [this](const QDBusMessage& reply) {
        const auto paths = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().value(0));
        for (const auto& path : paths) {
            const auto settings = networkCall(path.path(),
                                              QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection"),
                                              QStringLiteral("GetSettings"));
            load(m_systemBus, settings, [this, id = path.path()](const QDBusMessage& answer) {
                const auto values = qdbus_cast<NmSettings>(answer.arguments().value(0));
                if (values.value(QStringLiteral("connection")).value(QStringLiteral("type")).toString()
                    == QLatin1String("802-11-wireless")) {
                    m_found.append(wifiItem(id, values));
                }
            });
        }
    });
}

void SystemKeyring::loadDone()
{
    std::sort(m_found.begin(), m_found.end(), [](const Item& a, const Item& b) {
        const int order = QString::localeAwareCompare(a.title.toLower(), b.title.toLower());
        return order ? order < 0 : a.id < b.id;
    });
    m_foundLocked.sort();
    if (m_found == m_items && m_foundLocked == m_lockedCollections) {
        return;
    }
    m_items = std::exchange(m_found, {});
    m_lockedCollections = std::exchange(m_foundLocked, {});
    emit changed();
}

void SystemKeyring::fetchSecret(const Item& item, QObject* receiver, std::function<void(const Secret&)> done)
{
    // Whoever asked can be gone by the time the answer comes
    auto guarded = [receiver = QPointer<QObject>(receiver), done = std::move(done)](const Secret& secret) {
        if (receiver) {
            done(secret);
        }
    };
    if (item.kind == Kind::Wifi) {
        fetchWifiSecret(item, std::move(guarded));
    } else {
        fetchAppSecret(item, std::move(guarded), SecretAttempts);
    }
}

void SystemKeyring::fetchAppSecret(const Item& item, std::function<void(const Secret&)> done, int attempts)
{
#ifdef KPXC_FEATURE_FDOSECRETS
    using Cipher = FdoSecrets::DhIetf1024Sha256Aes128CbcPkcs7;
    // The key of the other side is not known yet, any valid one does until then
    const auto cipher = std::make_shared<Cipher>(QByteArray(1, '\x04'));
    const auto open = secretCall(
        SecretPath,
        SecretPrefix + QStringLiteral("Service"),
        QStringLiteral("OpenSession"),
        {QString::fromLatin1(Cipher::Algorithm), QVariant::fromValue(QDBusVariant(cipher->negotiationOutput()))});
    call(m_sessionBus, open, [this, item, done, cipher, attempts](const QDBusMessage& reply) {
        const auto key = reply.arguments().value(0).value<QDBusVariant>().variant().toByteArray();
        const auto session = reply.arguments().value(1).value<QDBusObjectPath>();
        if (failed(reply) || !cipher->isValid() || key.isEmpty() || !cipher->updateClientPublicKey(key)) {
            done({{}, tr("The system keyring did not answer.")});
            return;
        }
        const auto get = secretCall(item.id,
                                    SecretPrefix + QStringLiteral("Item"),
                                    QStringLiteral("GetSecret"),
                                    {QVariant::fromValue(session)});
        call(m_sessionBus, get, [this, item, done, cipher, attempts, session](const QDBusMessage& answer) {
            call(m_sessionBus,
                 secretCall(session.path(), SecretPrefix + QStringLiteral("Session"), QStringLiteral("Close")),
                 [](const QDBusMessage&) {});
            if (failed(answer)) {
                const bool locked = answer.errorName().endsWith(QLatin1String(".IsLocked"));
                done({{},
                      locked ? tr("The system keyring is locked.")
                             : tr("The system keyring did not give the password.")});
                return;
            }
            const auto wire = qdbus_cast<FdoSecrets::wire::Secret>(answer.arguments().value(0));
            const FdoSecrets::Secret encrypted{nullptr, wire.parameters, wire.value, wire.contentType};
            const auto secret = cipher->decrypt(encrypted);
            // What could not be decrypted comes back as it was
            if (!secret.parameters.isEmpty()) {
                if (attempts > 1) {
                    fetchAppSecret(item, done, attempts - 1);
                } else {
                    done({{}, tr("The password could not be read.")});
                }
                return;
            }
            done({secretText(secret.value), {}});
        });
    });
#else
    Q_UNUSED(item)
    Q_UNUSED(attempts)
    done({{}, tr("The system keyring did not answer.")});
#endif
}

void SystemKeyring::fetchWifiSecret(const Item& item, std::function<void(const Secret&)> done)
{
    auto get = networkCall(
        item.id, QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection"), QStringLiteral("GetSecrets"));
    get.setArguments({item.secretGroup});
    // Some systems ask for the administrator password first
    get.setInteractiveAuthorizationAllowed(true);
    call(
        m_systemBus,
        get,
        [group = item.secretGroup, done](const QDBusMessage& reply) {
            if (failed(reply)) {
                done({{}, tr("The system did not give the password.")});
                return;
            }
            const auto values = qdbus_cast<NmSettings>(reply.arguments().value(0)).value(group);
            for (const auto& name : {QStringLiteral("psk"),
                                     QStringLiteral("password"),
                                     QStringLiteral("wep-key0"),
                                     QStringLiteral("wep-key1"),
                                     QStringLiteral("wep-key2"),
                                     QStringLiteral("wep-key3"),
                                     QStringLiteral("leap-password"),
                                     QStringLiteral("private-key-password")}) {
                const auto value = values.value(name).toString();
                if (!value.isEmpty()) {
                    done({value, {}});
                    return;
                }
            }
            done({{}, tr("The system does not keep a password for this network.")});
        },
        QuestionTimeoutMs);
}

void SystemKeyring::unlock()
{
    QList<QDBusObjectPath> paths;
    for (const auto& path : std::as_const(m_lockedCollections)) {
        paths.append(QDBusObjectPath(path));
    }
    if (paths.isEmpty()) {
        return;
    }
    const auto message = secretCall(
        SecretPath, SecretPrefix + QStringLiteral("Service"), QStringLiteral("Unlock"), {QVariant::fromValue(paths)});
    call(m_sessionBus, message, [this](const QDBusMessage& reply) {
        const auto prompt = reply.arguments().value(1).value<QDBusObjectPath>().path();
        if (failed(reply) || prompt.isEmpty() || prompt == QLatin1String("/")) {
            reload();
            return;
        }
        const auto interface = SecretPrefix + QStringLiteral("Prompt");
        m_sessionBus.connect(SecretService,
                             prompt,
                             interface,
                             QStringLiteral("Completed"),
                             this,
                             SLOT(unlockFinished(bool, QDBusVariant)));
        call(m_sessionBus,
             secretCall(prompt, interface, QStringLiteral("Prompt"), {QString()}),
             [](const QDBusMessage&) {});
    });
}

void SystemKeyring::unlockFinished(bool dismissed, const QDBusVariant&)
{
    if (!dismissed) {
        reload();
    }
}
