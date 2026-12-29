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

#ifndef KEEWARDEN_SYNCSERVICE_H
#define KEEWARDEN_SYNCSERVICE_H

#include "SyncStore.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <functional>

class QSslServer;
class SyncChannel;

// What syncing needs from the open vaults
class SyncHost
{
public:
    enum class MergeResult
    {
        Merged,
        Canceled, // By the person who looked at the changes
        DifferentKey,
        Failed
    };

    virtual ~SyncHost() = default;
    // Unlocked. A locked vault cannot check what it gets, so nothing is synced with it.
    virtual bool isOpen(const SyncStore::Vault& vault) const = 0;
    // Has changes that are not in its file yet, or something is being edited
    virtual bool isBusy(const SyncStore::Vault& vault) const = 0;
    // Whether this is a file of the same vault, with the same key
    virtual bool canOpen(const SyncStore::Vault& vault, const QByteArray& file) const = 0;
    // Merges the other file into the open vault and saves it
    virtual MergeResult merge(const SyncStore::Vault& vault, const QByteArray& file, QString* error) = 0;
};

// Pairs with other devices and keeps vault files the same. The messages are described in the sync protocol, version 1.
class SyncService final : public QObject
{
    Q_OBJECT

public:
    static constexpr quint16 DefaultPort = 47823;

    enum class State
    {
        UpToDate,
        NewerThere,
        NewerHere,
        ChangedOnBoth
    };
    Q_ENUM(State)

    struct RemoteVault
    {
        QString id;
        QString name;
        QString sha256;
        QString modified;
        bool busy = false;
        bool locked = false;
    };

    enum class Outcome
    {
        AlreadyEqual,
        Received,
        Sent,
        Merged,
        Canceled,
        Failed
    };
    Q_ENUM(Outcome)

    SyncService(SyncStore* store, SyncHost* host, QObject* parent = nullptr);
    ~SyncService() override;

    // Another port if this one is taken. Port 0 takes any.
    bool listen(quint16 port, QString* error);
    void stopListening();
    quint16 port() const; // 0 while it does not listen

    // Others may start pairing only while the person looks at the page
    void setPairingAllowed(bool allowed);
    void pair(const QString& address, quint16 port);
    // The answer to pairingCodeReady()
    void confirmPairing(bool same);
    bool isPairing() const;

    // Asks a paired device for its vaults; the answer is peerAnswered() or peerFailed()
    void refresh(const QString& peerId);
    // Where a paired device seems to be right now. It is tried first and never replaces the known address: anyone in
    // the network can claim it.
    void setAddressHint(const QString& peerId, const QString& address, quint16 port);
    void stopRefresh(); // Without ready()
    void sync(const QString& peerId, const QString& vaultId);
    bool isSyncing() const;

    static State compare(const QString& here, const QString& there, const QString& base);
    static QString pairingCommit(const QByteArray& nonce);
    static QString pairingCode(const QByteArray& initiator,
                               const QByteArray& responder,
                               const QByteArray& initiatorNonce,
                               const QByteArray& responderNonce);

signals:
    // The person compares the code with the other screen
    void pairingCodeReady(const QString& code, const QString& deviceName, const QString& deviceIcon);
    void pairingFinished(const QString& peerId, const QString& error);
    void peerAnswered(const QString& peerId, const QList<SyncService::RemoteVault>& vaults);
    void peerFailed(const QString& peerId, const QString& error);
    void
    syncFinished(const QString& peerId, const QString& vaultId, SyncService::Outcome outcome, const QString& error);
    // A sync takes the place of a refresh that is still running.
    // After refresh() and sync(), whatever came of them: the next one may start
    void ready();
    // The file was replaced by another device
    void vaultReplaced(const QString& path);

private:
    struct Pairing;
    struct Job;
    using Answer = std::function<void(const QJsonObject&, const QByteArray&)>;

    void accept();
    void serve(SyncChannel* channel, const QJsonObject& message, const QByteArray& file);
    void serveList(SyncChannel* channel);
    void serveGet(SyncChannel* channel, const QString& id);
    void servePut(SyncChannel* channel, const QJsonObject& message, const QByteArray& file);
    void serveSynced(SyncChannel* channel, const QJsonObject& message);

    SyncChannel* open(const QString& address, quint16 port);
    QJsonObject hello() const;
    static bool speaksOurVersion(const QJsonObject& hello);

    void pairingMessage(const QJsonObject& message);
    void showPairingCode();
    void completePairing();
    void endPairing(const QString& error);

    void startJob(const QString& peerId, const QString& vaultId);
    void ask(const QJsonObject& message, const QByteArray& file, Answer answer);
    void compareJob(const QJsonObject& vaults);
    void receiveJob(bool merge);
    void sendJob(const QString& expected);
    void connectJob();
    void retryJob();
    void askForList();
    bool isSyncing(const QString& vaultId) const;
    void endJob(Outcome outcome, const QString& error = {});
    static QString lockedThere();
    static QString differentKey();
    static QString errorText(const QJsonObject& message);

    SyncStore* m_store;
    SyncHost* m_host;
    QSslServer* m_server = nullptr;
    QList<QPointer<SyncChannel>> m_guests;
    QHash<SyncChannel*, bool> m_greeted;
    std::unique_ptr<Pairing> m_pairing;
    std::unique_ptr<Job> m_job;
    QHash<QString, QPair<QString, quint16>> m_hints;
    bool m_receiving = false; // A file from another device is being checked
    bool m_pairingAllowed = false;
    int m_failedPairings = 0;
    qint64 m_pairingBlockedUntil = 0;
};

#endif // KEEWARDEN_SYNCSERVICE_H
