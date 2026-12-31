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

#ifndef KEEPASSXC_SYSTEMKEYRING_H
#define KEEPASSXC_SYSTEMKEYRING_H

#include <QDBusConnection>
#include <QDateTime>
#include <QObject>
#include <QPair>

#include <functional>
#include <memory>

class QDBusMessage;
class QDBusVariant;

// The passwords that this computer keeps outside of the vault: those of the apps, from the Secret Service (GNOME
// Keyring, for example), and those of the Wi-Fi networks, from NetworkManager. It only reads. Names come first, a
// password is fetched when somebody asks for it and is not kept here.
class SystemKeyring final : public QObject
{
    Q_OBJECT

public:
    enum class Kind
    {
        App,
        Wifi
    };

    struct Item
    {
        Kind kind = Kind::App;
        QString id; // The D-Bus path
        QString title;
        QString subtitle;
        QList<QPair<QString, QString>> fields; // Name and value, none of them secret
        QStringList appNames; // What can tell which app it belongs to, the best first
        QString secretGroup; // Wi-Fi: the part of the settings with the password, empty without one
        bool locked = false;
        QDateTime created;
        QDateTime modified;
        QDateTime lastUsed;

        bool operator==(const Item&) const = default;
    };

    struct Secret
    {
        QString text;
        QString error; // Empty when it worked
    };

    explicit SystemKeyring(QObject* parent = nullptr);
    ~SystemKeyring() override;

    // Which D-Bus connections new objects use. Tests must not see the keyring of the person who runs them.
    static void setConnections(const QDBusConnection& session, const QDBusConnection& system);

    // Looks for all items again. changed() follows if something is different.
    void reload();
    // Forgets everything, answers that are still on their way are dropped
    void clear();

    const QList<Item>& items() const;
    int count(Kind kind) const;
    bool hasLocked() const;

    void fetchSecret(const Item& item, QObject* receiver, std::function<void(const Secret&)> done);
    // Asks the system to unlock, it shows its own password window
    void unlock();

signals:
    void changed();

private slots:
    void unlockFinished(bool dismissed, const QDBusVariant& result);

private:
    struct Session;
    using Handler = std::function<void(const QDBusMessage&)>;

    void call(const QDBusConnection& connection, const QDBusMessage& message, Handler handler, int timeout = -1);
    void load(const QDBusConnection& connection, const QDBusMessage& message, Handler handler);
    void loadApps();
    void loadWifi();
    void loadDone();
    void fetchAppSecret(const Item& item, std::function<void(const Secret&)> done, int attempts);
    void fetchWifiSecret(const Item& item, std::function<void(const Secret&)> done);

    QDBusConnection m_sessionBus;
    QDBusConnection m_systemBus;
    QList<Item> m_items;
    QList<Item> m_found;
    QStringList m_lockedCollections;
    QStringList m_foundLocked;
    int m_generation = 0; // Of clear()
    int m_loadGeneration = 0;
    int m_pending = 0;
};

#endif // KEEPASSXC_SYSTEMKEYRING_H
