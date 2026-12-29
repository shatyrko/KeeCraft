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

#include "SyncService.h"

#include "SyncChannel.h"
#include "SyncFile.h"
#include "crypto/Random.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QSet>
#include <QSslConfiguration>
#include <QSslServer>
#include <QSslSocket>
#include <QTimer>
#include <QtEndian>

namespace
{
    constexpr int NonceSize = 32;
    constexpr int MaxGuests = 8;
    constexpr int MaxStrangers = 4;
    constexpr int StrangerMs = 15 * 1000;
    constexpr int RevealMs = 10 * 1000;
    constexpr int ConfirmMs = 150 * 1000;
    constexpr int MaxAttempts = 3;
    constexpr int MaxTurns = 5; // Tries while the other device is syncing the same vault
    constexpr int TurnMs = 1000;
    constexpr int PairingPauseSeconds = 60;

    QString typeOf(const QJsonObject& message)
    {
        return message.value(QLatin1String("type")).toString();
    }

    QString text(const QJsonObject& message, const char* key)
    {
        return message.value(QLatin1String(key)).toString();
    }

    QJsonObject typed(const QString& type)
    {
        return {{QStringLiteral("type"), type}};
    }

    QString shownName(const QJsonObject& hello)
    {
        return SyncStore::cleanName(text(hello, "name"));
    }

    QString shownIcon(const QJsonObject& hello)
    {
        return SyncStore::cleanIcon(text(hello, "icon"));
    }
} // namespace

struct SyncService::Pairing
{
    QPointer<SyncChannel> channel;
    bool initiator = false;
    QString name;
    QString icon;
    QByteArray ownNonce;
    QByteArray otherNonce;
    QString commit;
    bool codeShown = false;
    bool confirmedHere = false;
    bool confirmedThere = false;
    quint16 port = 0;
};

struct SyncService::Job
{
    QPointer<SyncChannel> channel;
    QString peerId;
    QString vaultId; // Empty: only asks for the list
    Answer answer;
    QString here;
    QString there;
    int attempts = 0;
    int merges = 0;
    int turns = 0;
    bool reached = false;
    bool hintFailed = false;
    Outcome outcome = Outcome::AlreadyEqual;
};

SyncService::SyncService(SyncStore* store, SyncHost* host, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_host(host)
{
}

SyncService::~SyncService() = default;

bool SyncService::listen(quint16 port, QString* error)
{
    if (m_server) {
        return true;
    }
    if (!m_store->prepareIdentity(error)) {
        return false;
    }
    auto* server = new QSslServer(this);
    server->setSslConfiguration(SyncChannel::configuration(m_store->certificate(), m_store->privateKey()));
    server->setHandshakeTimeout(5 * 1000);
    server->setMaxPendingConnections(100);
    connect(server, &QTcpServer::pendingConnectionAvailable, this, &SyncService::accept);
    if (!server->listen(QHostAddress::Any, port) && !server->listen(QHostAddress::Any, 0)) {
        if (error) {
            *error = server->errorString();
        }
        delete server;
        return false;
    }
    m_server = server;
    return true;
}

void SyncService::stopListening()
{
    if (!m_server) {
        return;
    }
    delete std::exchange(m_server, nullptr);
    for (const auto& guest : std::exchange(m_guests, {})) {
        if (guest && !(m_pairing && m_pairing->channel == guest)) {
            guest->close();
        }
    }
}

quint16 SyncService::port() const
{
    return m_server ? m_server->serverPort() : 0;
}

QJsonObject SyncService::hello() const
{
    return {{QStringLiteral("type"), QStringLiteral("hello")},
            {QStringLiteral("versions"), QJsonArray{1}},
            {QStringLiteral("app"), QStringLiteral("KeeWarden")},
            {QStringLiteral("name"), m_store->deviceName()},
            {QStringLiteral("icon"), m_store->deviceIcon()},
            {QStringLiteral("port"), port()}};
}

bool SyncService::speaksOurVersion(const QJsonObject& hello)
{
    return typeOf(hello) == QLatin1String("hello") && hello.value(QLatin1String("versions")).toArray().contains(1);
}

// ---- The side that answers

void SyncService::accept()
{
    while (auto* socket = qobject_cast<QSslSocket*>(m_server->nextPendingConnection())) {
        m_guests.removeIf([](const auto& guest) { return guest.isNull(); });
        auto* channel = new SyncChannel(socket, this);
        // The handshake is over: QSslServer hands out encrypted connections only
        const bool trusted = m_store->peer(channel->peerFingerprint()) != nullptr;
        // Strangers cannot take the places of paired devices, nor keep each other out
        QList<QPointer<SyncChannel>> alike;
        for (const auto& guest : std::as_const(m_guests)) {
            if (guest->property("trusted").toBool() == trusted && !(m_pairing && m_pairing->channel == guest)) {
                alike.append(guest);
            }
        }
        if (alike.size() >= (trusted ? MaxGuests : MaxStrangers)) {
            alike.constFirst()->close();
        }
        m_guests.append(channel);
        channel->setProperty("trusted", trusted);
        channel->setTrusted(trusted);
        channel->setDeadline(trusted ? 0 : StrangerMs);
        connect(channel, &SyncChannel::closed, this, [this, channel](const QString& reason) {
            m_greeted.remove(channel);
            if (m_pairing && m_pairing->channel == channel) {
                endPairing(reason);
            }
            channel->deleteLater();
        });
        connect(channel, &SyncChannel::received, this, [this, channel](const QJsonObject& message, const auto& file) {
            serve(channel, message, file);
        });
        if (channel->peerFingerprint().isEmpty()) {
            channel->close();
        }
    }
}

void SyncService::serve(SyncChannel* channel, const QJsonObject& message, const QByteArray& file)
{
    const auto type = typeOf(message);
    if (!m_greeted.contains(channel)) {
        if (!speaksOurVersion(message)) {
            channel->sendError(QStringLiteral("version"));
            channel->close();
            return;
        }
        m_greeted.insert(channel, true);
        channel->setProperty("name", shownName(message));
        channel->setProperty("icon", shownIcon(message));
        m_store->renamePeer(channel->peerFingerprint(), shownName(message), shownIcon(message));
        channel->setProperty("port", message.value(QLatin1String("port")).toInt());
        channel->send(hello());
        return;
    }
    if (type == QLatin1String("pair")) {
        const auto now = QDateTime::currentSecsSinceEpoch();
        if (!m_pairingAllowed || m_pairing || now < m_pairingBlockedUntil) {
            channel->sendError(QStringLiteral("pairing"));
            channel->close();
            return;
        }
        m_pairing = std::make_unique<Pairing>();
        m_pairing->channel = channel;
        channel->setDeadline(RevealMs);
        m_pairing->name = channel->property("name").toString();
        m_pairing->icon = channel->property("icon").toString();
        m_pairing->port = static_cast<quint16>(channel->property("port").toInt());
        m_pairing->commit = text(message, "commit");
        m_pairing->ownNonce = randomGen()->randomArray(NonceSize);
        auto answer = typed(QStringLiteral("pair-nonce"));
        answer.insert(QStringLiteral("nonce"), QString::fromLatin1(m_pairing->ownNonce.toHex()));
        channel->send(answer);
        return;
    }
    if (m_pairing && m_pairing->channel == channel) {
        pairingMessage(message);
        return;
    }
    // Asked again each time: the device may have been removed while it is connected
    if (!m_store->peer(channel->peerFingerprint())) {
        channel->sendError(QStringLiteral("not-paired"));
        channel->close();
        return;
    }
    if (type == QLatin1String("list")) {
        serveList(channel);
    } else if (type == QLatin1String("get")) {
        serveGet(channel, text(message, "id"));
    } else if (type == QLatin1String("put")) {
        servePut(channel, message, file);
    } else if (type == QLatin1String("synced")) {
        serveSynced(channel, message);
    } else if (type != QLatin1String("error")) {
        channel->sendError(QStringLiteral("unsupported"));
    }
}

void SyncService::serveList(SyncChannel* channel)
{
    QJsonArray vaults;
    for (const auto& vault : m_store->vaults()) {
        QByteArray data;
        if (vault.mode != SyncStore::Mode::Internal || vault.id.isEmpty()
            || !SyncStore::readFile(vault.path, &data, nullptr)) {
            continue;
        }
        m_store->remember(vault.id, SyncStore::sha256(data));
        vaults.append(QJsonObject{
            {QStringLiteral("id"), vault.id},
            {QStringLiteral("name"), vault.name},
            {QStringLiteral("sha256"), SyncStore::sha256(data)},
            {QStringLiteral("size"), data.size()},
            {QStringLiteral("modified"), QFileInfo(vault.path).lastModified().toUTC().toString(Qt::ISODate)},
            {QStringLiteral("busy"), m_host->isBusy(vault)},
            {QStringLiteral("locked"), !m_host->isOpen(vault)}});
    }
    auto answer = typed(QStringLiteral("vaults"));
    answer.insert(QStringLiteral("vaults"), vaults);
    channel->send(answer);
}

void SyncService::serveGet(SyncChannel* channel, const QString& id)
{
    const auto vault = m_store->internalVault(id);
    QByteArray data;
    QString error;
    if (vault.id.isEmpty()) {
        channel->sendError(QStringLiteral("unknown-vault"));
    } else if (isSyncing(id)) {
        channel->sendError(QStringLiteral("syncing"));
    } else if (!m_host->isOpen(vault)) {
        channel->sendError(QStringLiteral("locked"));
    } else if (!SyncStore::readFile(vault.path, &data, &error)) {
        channel->sendError(QStringLiteral("failed"), error);
    } else {
        auto answer = typed(QStringLiteral("file"));
        answer.insert(QStringLiteral("id"), id);
        answer.insert(QStringLiteral("sha256"), SyncStore::sha256(data));
        channel->send(answer, data);
    }
}

void SyncService::servePut(SyncChannel* channel, const QJsonObject& message, const QByteArray& file)
{
    const auto vault = m_store->internalVault(text(message, "id"));
    const auto sha256 = SyncStore::sha256(file);
    const auto peerId = channel->peerFingerprint();
    const auto done = [&] {
        m_store->setBase(peerId, vault.id, sha256);
        auto answer = typed(QStringLiteral("done"));
        answer.insert(QStringLiteral("id"), vault.id);
        answer.insert(QStringLiteral("sha256"), sha256);
        channel->send(answer);
    };
    QByteArray current;
    QString error;
    if (vault.id.isEmpty()) {
        channel->sendError(QStringLiteral("unknown-vault"));
        return;
    }
    if (sha256 != text(message, "sha256") || m_store->belongsToOther(vault.id, sha256)) {
        channel->sendError(QStringLiteral("invalid"));
    } else if (m_receiving || isSyncing(vault.id)) {
        channel->sendError(QStringLiteral("syncing"));
    } else if (!m_host->isOpen(vault)) {
        channel->sendError(QStringLiteral("locked"));
    } else if (m_host->isBusy(vault)) {
        channel->sendError(QStringLiteral("busy"));
    } else if (!SyncStore::readFile(vault.path, &current, &error)) {
        channel->sendError(QStringLiteral("failed"), error);
    } else if (SyncStore::sha256(current) != text(message, "expected")) {
        channel->sendError(QStringLiteral("changed"));
    } else if (sha256 == text(message, "expected")) {
        done(); // The same file: no need to write it, or to make a backup
    } else if (m_store->wasHere(vault.id, sha256)) {
        channel->sendError(QStringLiteral("outdated"));
    } else if (!SyncFile::isAcceptable(file, current)) {
        channel->sendError(QStringLiteral("invalid"));
    } else {
        // Opening it takes a moment, and other things may happen meanwhile
        const QPointer<SyncChannel> alive(channel);
        bool opens = false;
        {
            QScopedValueRollback<bool> receiving(m_receiving, true);
            opens = m_host->canOpen(vault, file);
        }
        if (!alive) {
            return;
        }
        if (!m_host->isOpen(vault)) {
            channel->sendError(QStringLiteral("locked"));
        } else if (!opens) {
            channel->sendError(QStringLiteral("different-key"));
        } else if (!m_store->peer(peerId) || m_store->internalVault(vault.id).path != vault.path) {
            channel->sendError(QStringLiteral("unknown-vault"));
        } else if (isSyncing(vault.id)) {
            channel->sendError(QStringLiteral("syncing"));
        } else if (m_host->isBusy(vault)) {
            channel->sendError(QStringLiteral("busy"));
        } else if (!m_store->replaceFile(vault, file, text(message, "expected"), &error)) {
            channel->sendError(QStringLiteral("failed"), error);
        } else {
            done();
            emit vaultReplaced(vault.path);
        }
    }
}

void SyncService::serveSynced(SyncChannel* channel, const QJsonObject& message)
{
    const auto vault = m_store->internalVault(text(message, "id"));
    QByteArray current;
    if (vault.id.isEmpty()) {
        channel->sendError(QStringLiteral("unknown-vault"));
        return;
    }
    if (!SyncStore::readFile(vault.path, &current, nullptr) || SyncStore::sha256(current) != text(message, "sha256")) {
        channel->sendError(QStringLiteral("changed"));
        return;
    }
    m_store->setBase(channel->peerFingerprint(), vault.id, text(message, "sha256"));
    auto answer = typed(QStringLiteral("done"));
    answer.insert(QStringLiteral("id"), vault.id);
    answer.insert(QStringLiteral("sha256"), text(message, "sha256"));
    channel->send(answer);
}

// ---- Pairing

QString SyncService::pairingCommit(const QByteArray& nonce)
{
    return SyncStore::sha256(QByteArrayLiteral("kdbx-sync commit v1") + nonce);
}

QString SyncService::pairingCode(const QByteArray& initiator,
                                 const QByteArray& responder,
                                 const QByteArray& initiatorNonce,
                                 const QByteArray& responderNonce)
{
    const auto hash = QCryptographicHash::hash(QByteArrayLiteral("kdbx-sync code v1") + initiator + responder
                                                   + initiatorNonce + responderNonce,
                                               QCryptographicHash::Sha256);
    const auto number = qFromBigEndian<quint64>(hash.constData()) % 1000000;
    const auto digits = QString::number(number).rightJustified(6, QLatin1Char('0'));
    return digits.left(3) + QLatin1Char(' ') + digits.mid(3);
}

void SyncService::setPairingAllowed(bool allowed)
{
    m_pairingAllowed = allowed;
    if (!allowed && m_pairing) {
        confirmPairing(false);
    }
}

bool SyncService::isPairing() const
{
    return m_pairing != nullptr;
}

SyncChannel* SyncService::open(const QString& address, quint16 port)
{
    auto* socket = new QSslSocket(this);
    socket->setSslConfiguration(SyncChannel::configuration(m_store->certificate(), m_store->privateKey()));
    auto* channel = new SyncChannel(socket, this);
    connect(channel, &SyncChannel::closed, channel, &QObject::deleteLater);
    // Not before the caller has connected its slots
    QMetaObject::invokeMethod(
        socket,
        [socket, address, port] { socket->connectToHostEncrypted(address, port ? port : DefaultPort); },
        Qt::QueuedConnection);
    return channel;
}

void SyncService::pair(const QString& address, quint16 port)
{
    QString error;
    if (m_pairing) {
        return;
    }
    if (!m_store->prepareIdentity(&error)) {
        emit pairingFinished({}, error);
        return;
    }
    m_pairing = std::make_unique<Pairing>();
    m_pairing->initiator = true;
    m_pairing->port = port ? port : DefaultPort;
    m_pairing->ownNonce = randomGen()->randomArray(NonceSize);
    auto* channel = open(address, port);
    m_pairing->channel = channel;
    connect(channel, &SyncChannel::ready, this, [this, channel] {
        if (channel->peerFingerprint() == m_store->fingerprint()) {
            endPairing(tr("This is the same device."));
            return;
        }
        channel->send(hello());
    });
    connect(channel, &SyncChannel::received, this, [this, channel](const QJsonObject& message, const auto&) {
        if (m_pairing && m_pairing->channel == channel) {
            pairingMessage(message);
        }
    });
    connect(channel, &SyncChannel::closed, this, [this, channel](const QString& reason) {
        if (m_pairing && m_pairing->channel == channel) {
            endPairing(reason);
        }
    });
}

void SyncService::pairingMessage(const QJsonObject& message)
{
    const auto type = typeOf(message);
    auto& pairing = *m_pairing;
    if (type == QLatin1String("error")) {
        endPairing(errorText(message));
        return;
    }
    if (pairing.initiator && pairing.name.isEmpty()) {
        if (!speaksOurVersion(message)) {
            endPairing(tr("The other device uses a different version of sync."));
            return;
        }
        pairing.name = shownName(message);
        pairing.icon = shownIcon(message);
        auto start = typed(QStringLiteral("pair"));
        start.insert(QStringLiteral("commit"), pairingCommit(pairing.ownNonce));
        pairing.channel->send(start);
        return;
    }
    const auto nonce = QByteArray::fromHex(text(message, "nonce").toLatin1());
    if (pairing.initiator && type == QLatin1String("pair-nonce") && pairing.otherNonce.isEmpty()
        && nonce.size() == NonceSize) {
        pairing.otherNonce = nonce;
        auto reveal = typed(QStringLiteral("pair-reveal"));
        reveal.insert(QStringLiteral("nonce"), QString::fromLatin1(pairing.ownNonce.toHex()));
        pairing.channel->send(reveal);
        showPairingCode();
        return;
    }
    if (!pairing.initiator && type == QLatin1String("pair-reveal") && pairing.otherNonce.isEmpty()
        && nonce.size() == NonceSize && pairingCommit(nonce) == pairing.commit) {
        pairing.otherNonce = nonce;
        showPairingCode();
        return;
    }
    if (type == QLatin1String("pair-confirm") && pairing.codeShown) {
        pairing.confirmedThere = true;
        completePairing();
        return;
    }
    pairing.channel->sendError(QStringLiteral("pairing"));
    endPairing(tr("The other device sent something unexpected."));
}

void SyncService::showPairingCode()
{
    auto& pairing = *m_pairing;
    const auto own = QByteArray::fromHex(m_store->fingerprint().toLatin1());
    const auto other = QByteArray::fromHex(pairing.channel->peerFingerprint().toLatin1());
    const auto code = pairing.initiator ? pairingCode(own, other, pairing.ownNonce, pairing.otherNonce)
                                        : pairingCode(other, own, pairing.otherNonce, pairing.ownNonce);
    pairing.codeShown = true;
    pairing.channel->setWaitingForUser(true);
    pairing.channel->setDeadline(ConfirmMs);
    emit pairingCodeReady(code, pairing.name, pairing.icon);
}

void SyncService::confirmPairing(bool same)
{
    if (!m_pairing) {
        return;
    }
    if (!same) {
        if (m_pairing->channel) {
            m_pairing->channel->sendError(QStringLiteral("declined"));
        }
        endPairing(tr("Pairing canceled."));
        return;
    }
    if (m_pairing->codeShown && !m_pairing->confirmedHere) {
        m_pairing->confirmedHere = true;
        m_pairing->channel->send(typed(QStringLiteral("pair-confirm")));
        completePairing();
    }
}

void SyncService::completePairing()
{
    if (!m_pairing->confirmedHere || !m_pairing->confirmedThere) {
        return;
    }
    const auto pairing = std::move(m_pairing);
    const SyncStore::Peer peer{
        pairing->channel->peerFingerprint(), pairing->name, pairing->channel->address(), pairing->port, pairing->icon};
    m_store->savePeer(peer);
    m_failedPairings = 0;
    pairing->channel->close();
    emit pairingFinished(peer.id, {});
}

void SyncService::endPairing(const QString& error)
{
    const auto pairing = std::move(m_pairing);
    if (!pairing) {
        return;
    }
    // Only an attempt that showed a code was a chance to guess it. Others must not block pairing.
    if (!pairing->initiator && pairing->codeShown && ++m_failedPairings >= MaxAttempts) {
        m_failedPairings = 0;
        m_pairingBlockedUntil = QDateTime::currentSecsSinceEpoch() + PairingPauseSeconds;
    }
    if (pairing->channel) {
        pairing->channel->close();
    }
    emit pairingFinished({}, error.isEmpty() ? tr("The other device closed the connection.") : error);
}

// ---- The side that asks

SyncService::State SyncService::compare(const QString& here, const QString& there, const QString& base)
{
    if (here == there) {
        return State::UpToDate;
    }
    if (here == base) {
        return State::NewerThere;
    }
    return there == base ? State::NewerHere : State::ChangedOnBoth;
}

bool SyncService::isSyncing() const
{
    return m_job != nullptr;
}

bool SyncService::isSyncing(const QString& vaultId) const
{
    return m_job && m_job->vaultId == vaultId;
}

void SyncService::setAddressHint(const QString& peerId, const QString& address, quint16 port)
{
    m_hints.insert(peerId, {address, port});
}

void SyncService::refresh(const QString& peerId)
{
    startJob(peerId, {});
}

void SyncService::sync(const QString& peerId, const QString& vaultId)
{
    startJob(peerId, vaultId);
}

void SyncService::stopRefresh()
{
    // Looking at another device, which may not even answer, must not hold up a sync
    if (!m_job || !m_job->vaultId.isEmpty()) {
        return;
    }
    if (const auto refreshing = std::move(m_job); refreshing->channel) {
        refreshing->channel->close();
    }
}

void SyncService::startJob(const QString& peerId, const QString& vaultId)
{
    if (!vaultId.isEmpty()) {
        stopRefresh();
    }
    if (m_job) {
        return;
    }
    m_job = std::make_unique<Job>();
    m_job->peerId = peerId;
    m_job->vaultId = vaultId;
    QString error;
    if (!m_store->prepareIdentity(&error)) {
        endJob(Outcome::Failed, error);
        return;
    }
    connectJob();
}

void SyncService::connectJob()
{
    const auto* peer = m_store->peer(m_job->peerId);
    if (!peer) {
        endJob(Outcome::Failed, tr("This device is not paired."));
        return;
    }
    const auto hint = m_hints.value(peer->id);
    const bool useHint = !hint.first.isEmpty() && !m_job->hintFailed;
    auto* channel = useHint ? open(hint.first, hint.second) : open(peer->address, peer->port);
    m_job->channel = channel;
    // Whoever answers there is not the device: then to the address that worked before
    const auto tryKnownAddress = [this, channel, useHint] {
        if (!useHint) {
            return false;
        }
        m_job->hintFailed = true;
        m_job->channel.clear();
        channel->close();
        connectJob();
        return true;
    };
    connect(channel, &SyncChannel::ready, this, [this, channel, tryKnownAddress] {
        if (!m_job || m_job->channel != channel) {
            return;
        }
        // Whoever has this address now: only the paired certificate counts
        if (channel->peerFingerprint() != m_job->peerId) {
            if (tryKnownAddress()) {
                return;
            }
            endJob(Outcome::Failed, tr("Another device answered at this address."));
            return;
        }
        channel->setTrusted(true);
        m_job->reached = true;
        ask(hello(), {}, [this](const QJsonObject& answer, const QByteArray&) {
            if (!speaksOurVersion(answer)) {
                endJob(Outcome::Failed, tr("The other device uses a different version of sync."));
                return;
            }
            m_store->renamePeer(m_job->peerId, shownName(answer), shownIcon(answer));
            askForList();
        });
    });
    connect(channel, &SyncChannel::received, this, [this, channel](const QJsonObject& message, const auto& file) {
        if (!m_job || m_job->channel != channel || !m_job->answer) {
            return;
        }
        const auto answer = std::exchange(m_job->answer, {});
        if (typeOf(message) != QLatin1String("error")) {
            answer(message, file);
        } else if (text(message, "code") == QLatin1String("changed")) {
            retryJob();
        } else if (text(message, "code") == QLatin1String("outdated") && ++m_job->merges <= MaxAttempts) {
            // This file is an old one for the other device, for example from a backup. A merge loses nothing.
            receiveJob(true);
        } else if (text(message, "code") == QLatin1String("syncing") && m_store->fingerprint() < m_job->peerId
                   && ++m_job->turns <= MaxTurns) {
            // Both started at once. The one with the lower fingerprint waits for its turn, the other one gives up.
            QTimer::singleShot(TurnMs, channel, [this, channel] {
                if (m_job && m_job->channel == channel) {
                    askForList();
                }
            });
        } else {
            endJob(Outcome::Failed, errorText(message));
        }
    });
    connect(channel, &SyncChannel::closed, this, [this, channel, tryKnownAddress](const QString& reason) {
        if (m_job && m_job->channel == channel && !m_job->reached && tryKnownAddress()) {
            return;
        }
        if (m_job && m_job->channel == channel) {
            if (m_job->outcome == Outcome::Received) {
                // Both files are the same already, only the last message is missing
                endJob(Outcome::Received);
                return;
            }
            endJob(Outcome::Failed, reason.isEmpty() ? tr("The other device closed the connection.") : reason);
        }
    });
}

void SyncService::ask(const QJsonObject& message, const QByteArray& file, Answer answer)
{
    m_job->answer = std::move(answer);
    m_job->channel->send(message, file);
}

void SyncService::retryJob()
{
    if (++m_job->attempts >= MaxAttempts) {
        endJob(Outcome::Failed, tr("The vault keeps changing on the other device. Try again later."));
        return;
    }
    askForList();
}

void SyncService::askForList()
{
    ask(typed(QStringLiteral("list")), {}, [this](const QJsonObject& vaults, const QByteArray&) {
        compareJob(vaults);
    });
}

void SyncService::compareJob(const QJsonObject& vaults)
{
    QList<RemoteVault> found;
    QSet<QString> ids;
    for (const auto& value : vaults.value(QLatin1String("vaults")).toArray()) {
        const auto object = value.toObject();
        const auto id = text(object, "id");
        // Only what both have, and each once, however long the list is
        if (ids.contains(id) || m_store->internalVault(id).id.isEmpty()) {
            continue;
        }
        ids.insert(id);
        found.append({text(object, "id"),
                      text(object, "name"),
                      text(object, "sha256"),
                      text(object, "modified"),
                      object.value(QLatin1String("busy")).toBool(),
                      object.value(QLatin1String("locked")).toBool()});
    }
    // Equal now, so whichever changes next is the newer one
    for (const auto& remote : std::as_const(found)) {
        const auto vault = m_store->internalVault(remote.id);
        QByteArray data;
        if (!vault.id.isEmpty() && m_store->base(m_job->peerId, remote.id) != remote.sha256
            && SyncStore::readFile(vault.path, &data, nullptr) && SyncStore::sha256(data) == remote.sha256) {
            m_store->setBase(m_job->peerId, remote.id, remote.sha256);
        }
    }
    const QPointer<SyncService> alive(this);
    emit peerAnswered(m_job->peerId, found);
    if (!alive || !m_job) {
        return;
    }
    if (m_job->vaultId.isEmpty()) {
        endJob(Outcome::AlreadyEqual);
        return;
    }
    const auto remote = std::find_if(
        found.cbegin(), found.cend(), [this](const RemoteVault& vault) { return vault.id == m_job->vaultId; });
    const auto vault = m_store->internalVault(m_job->vaultId);
    QByteArray data;
    QString error;
    if (remote == found.cend() || vault.id.isEmpty()) {
        endJob(Outcome::Failed, tr("Internal sync is not turned on for this vault on both devices."));
        return;
    }
    if (!m_host->isOpen(vault)) {
        endJob(Outcome::Failed, tr("The vault is locked on this device. Unlock it first."));
        return;
    }
    if (remote->locked) {
        endJob(Outcome::Failed, lockedThere());
        return;
    }
    if (m_host->isBusy(vault)) {
        endJob(Outcome::Failed, tr("Save or cancel what you are editing first."));
        return;
    }
    if (!SyncStore::readFile(vault.path, &data, &error)) {
        endJob(Outcome::Failed, error);
        return;
    }
    m_job->here = SyncStore::sha256(data);
    m_store->remember(vault.id, m_job->here);
    m_job->there = remote->sha256;
    switch (compare(m_job->here, m_job->there, m_store->base(m_job->peerId, m_job->vaultId))) {
    case State::NewerThere:
        // A file that was replaced here before is not newer. Merging shows what it would change.
        receiveJob(m_store->wasHere(vault.id, m_job->there));
        return;
    case State::NewerHere:
        sendJob(m_job->there);
        return;
    case State::ChangedOnBoth:
        if (++m_job->merges > MaxAttempts) {
            endJob(Outcome::Failed, tr("The vault keeps changing on the other device. Try again later."));
            return;
        }
        receiveJob(true);
        return;
    case State::UpToDate:
        break;
    }
    // The outcome of an earlier attempt stays
    m_store->setBase(m_job->peerId, m_job->vaultId, m_job->here);
    auto synced = typed(QStringLiteral("synced"));
    synced.insert(QStringLiteral("id"), m_job->vaultId);
    synced.insert(QStringLiteral("sha256"), m_job->here);
    ask(synced, {}, [this](const QJsonObject&, const QByteArray&) { endJob(m_job->outcome); });
}

void SyncService::receiveJob(bool merge)
{
    auto get = typed(QStringLiteral("get"));
    get.insert(QStringLiteral("id"), m_job->vaultId);
    ask(get, {}, [this, merge](const QJsonObject& message, const QByteArray& file) {
        const auto vault = m_store->internalVault(m_job->vaultId);
        if (typeOf(message) != QLatin1String("file") || SyncStore::sha256(file) != text(message, "sha256")
            || m_store->belongsToOther(vault.id, SyncStore::sha256(file))) {
            endJob(Outcome::Failed, tr("The other device sent something unexpected."));
            return;
        }
        // Whatever was sent is what the other side has, also if it changed since the list
        const auto there = text(message, "sha256");
        QString error;
        QByteArray own;
        if (!SyncStore::readFile(vault.path, &own, &error)) {
            endJob(Outcome::Failed, error);
            return;
        }
        if (!SyncFile::isAcceptable(file, own)) {
            endJob(Outcome::Failed,
                   tr("The other device sent a file that is damaged or takes too much memory to open."));
            return;
        }
        if (!merge && m_store->wasHere(vault.id, there)) {
            retryJob(); // It changed since the list
            return;
        }
        if (!merge) {
            const auto channel = m_job->channel;
            const bool opens = m_host->canOpen(vault, file);
            // Opening it takes a moment, and other things may happen meanwhile
            if (!channel || !m_job || m_job->channel != channel) {
                return;
            }
            if (!m_host->isOpen(vault)) {
                endJob(Outcome::Failed, tr("The vault was locked meanwhile."));
                return;
            }
            if (m_host->isBusy(vault)) {
                endJob(Outcome::Failed, tr("Save or cancel what you are editing first."));
                return;
            }
            if (!opens) {
                endJob(Outcome::Failed, differentKey());
                return;
            }
            if (!m_store->replaceFile(vault, file, m_job->here, &error)) {
                endJob(Outcome::Failed, error);
                return;
            }
            m_store->setBase(m_job->peerId, m_job->vaultId, there);
            m_job->outcome = Outcome::Received;
            auto synced = typed(QStringLiteral("synced"));
            synced.insert(QStringLiteral("id"), m_job->vaultId);
            synced.insert(QStringLiteral("sha256"), there);
            ask(synced, {}, [this](const QJsonObject&, const QByteArray&) { endJob(Outcome::Received); });
            // Last, because loading the file again may take a while
            emit vaultReplaced(vault.path);
            return;
        }
        if (!m_store->backUp(vault, own, &error)) {
            endJob(Outcome::Failed, error);
            return;
        }
        // A person may look at the changes for as long as they like: the devices connect again after that
        const QPointer<SyncChannel> channel = std::exchange(m_job->channel, {});
        channel->close();
        const QPointer<SyncService> alive(this);
        const auto result = m_host->merge(vault, file, &error);
        if (!alive) {
            return;
        }
        switch (result) {
        case SyncHost::MergeResult::Canceled:
            endJob(Outcome::Canceled);
            return;
        case SyncHost::MergeResult::DifferentKey:
            endJob(Outcome::Failed, differentKey());
            return;
        case SyncHost::MergeResult::Failed:
            endJob(Outcome::Failed, error);
            return;
        case SyncHost::MergeResult::Merged:
            break;
        }
        // The own file holds everything of theirs now, so theirs is the older one from here on
        m_store->setBase(m_job->peerId, m_job->vaultId, there);
        m_job->outcome = Outcome::Merged;
        connectJob();
    });
}

void SyncService::sendJob(const QString& expected)
{
    const auto vault = m_store->internalVault(m_job->vaultId);
    QByteArray data;
    QString error;
    if (!SyncStore::readFile(vault.path, &data, &error)) {
        endJob(Outcome::Failed, error);
        return;
    }
    const auto sha256 = SyncStore::sha256(data);
    auto put = typed(QStringLiteral("put"));
    put.insert(QStringLiteral("id"), m_job->vaultId);
    put.insert(QStringLiteral("expected"), expected);
    put.insert(QStringLiteral("sha256"), sha256);
    ask(put, data, [this, sha256](const QJsonObject& answer, const QByteArray&) {
        if (text(answer, "sha256") != sha256) {
            endJob(Outcome::Failed, tr("The other device sent something unexpected."));
            return;
        }
        m_store->setBase(m_job->peerId, m_job->vaultId, sha256);
        endJob(m_job->outcome == Outcome::Merged ? Outcome::Merged : Outcome::Sent);
    });
}

void SyncService::endJob(Outcome outcome, const QString& error)
{
    const auto job = std::move(m_job);
    if (!job) {
        return;
    }
    if (job->channel) {
        job->channel->close();
    }
    if (outcome == Outcome::Failed && job->vaultId.isEmpty()) {
        emit peerFailed(job->peerId, error);
    } else if (!job->vaultId.isEmpty()) {
        emit syncFinished(job->peerId, job->vaultId, outcome, error);
    }
    emit ready();
}

QString SyncService::differentKey()
{
    return tr("The master password is not the same on both devices. Change it to the same one on both, then sync.");
}

QString SyncService::lockedThere()
{
    return tr("The vault is locked on the other device. Unlock it there first.");
}

QString SyncService::errorText(const QJsonObject& message)
{
    // The text of the other side is not shown: it is not ours
    const auto code = text(message, "code");
    if (code == QLatin1String("version")) {
        return tr("The other device uses a different version of sync.");
    }
    if (code == QLatin1String("pairing")) {
        return tr("The other device does not accept pairing now. Open its Sync page and try again.");
    }
    if (code == QLatin1String("declined")) {
        return tr("Pairing was canceled on the other device.");
    }
    if (code == QLatin1String("not-paired")) {
        return tr("The other device no longer knows this one. Remove it here and pair again.");
    }
    if (code == QLatin1String("unknown-vault")) {
        return tr("Internal sync is not turned on for this vault on both devices.");
    }
    if (code == QLatin1String("locked")) {
        return lockedThere();
    }
    if (code == QLatin1String("busy")) {
        return tr("The vault has unsaved changes on the other device. Save them there first.");
    }
    if (code == QLatin1String("syncing")) {
        return tr("The other device is syncing this vault right now.");
    }
    if (code == QLatin1String("outdated")) {
        return tr("The other device already had this version and replaced it.");
    }
    if (code == QLatin1String("different-key")) {
        return differentKey();
    }
    return tr("The other device could not finish this.");
}
