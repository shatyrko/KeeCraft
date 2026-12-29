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

#ifndef KEEWARDEN_SYNCSTORE_H
#define KEEWARDEN_SYNCSTORE_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

// What this device knows about syncing: its own certificate, the paired devices and the vaults. Kept in one folder.
class SyncStore final
{
public:
    enum class Mode
    {
        Off,
        Internal,
        External
    };

    struct Peer
    {
        QString id; // Fingerprint of its certificate
        QString name;
        QString address; // Where it was last reached; only a hint
        quint16 port = 0;
        QString icon;
    };

    struct Vault
    {
        QString path;
        QString id; // Of the root group; known once the vault was open
        QString name;
        Mode mode = Mode::Off;
    };

    explicit SyncStore(const QString& directory = defaultDirectory());
    static QString defaultDirectory();

    // Makes the certificate the first time
    bool prepareIdentity(QString* error);
    QByteArray certificate() const;
    QByteArray privateKey() const;
    QString fingerprint() const;
    static QString fingerprintOf(const QByteArray& certificateDer);

    QString deviceName() const;
    QString deviceIcon() const;
    void setDeviceName(const QString& name, const QString& icon = {});

    QList<Peer> peers() const;
    const Peer* peer(const QString& id) const;
    void savePeer(const Peer& peer);
    // It may have a new name since the last time
    void renamePeer(const QString& id, const QString& name, const QString& icon);
    // False if that could not be written down: after a restart the device would be trusted again
    bool removePeer(const QString& id);
    // A name from the network, fit for the screen
    static QString cleanName(const QString& name);
    static QString cleanIcon(const QString& icon);

    QList<Vault> vaults() const;
    Vault vaultAt(const QString& path) const;
    Vault internalVault(const QString& id) const;
    void saveVault(const Vault& vault);

    // SHA-256 of the file when this device and the other one last had the same
    QString base(const QString& peerId, const QString& vaultId) const;
    void setBase(const QString& peerId, const QString& vaultId, const QString& sha256);

    // Files that a vault had here before. If one of them comes back it is old, whatever the other device says.
    void remember(const QString& vaultId, const QString& sha256);
    bool wasHere(const QString& vaultId, const QString& sha256) const;
    bool belongsToOther(const QString& vaultId, const QString& sha256) const;

    static QString sha256(const QByteArray& data);
    static bool readFile(const QString& path, QByteArray* data, QString* error);
    // Keeps a copy of the file, then replaces it in one step, unless it is no longer the expected one
    bool replaceFile(const Vault& vault, const QByteArray& data, const QString& expected, QString* error) const;
    // The last ones stay, and the first one of each day, so that many in a row cannot push out a good file
    bool backUp(const Vault& vault, const QByteArray& data, QString* error) const;
    QString backupDirectory() const;

private:
    void load();
    bool store() const;
    static bool makePrivateDirectory(const QString& path);

    QString m_directory;
    QByteArray m_certificate;
    QByteArray m_privateKey;
    QString m_deviceName;
    QString m_deviceIcon;
    QList<Peer> m_peers;
    QList<Vault> m_vaults;
    QHash<QString, QString> m_bases;
    QHash<QString, QStringList> m_history;
};

#endif // KEEWARDEN_SYNCSTORE_H
