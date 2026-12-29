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

#include "SyncChannel.h"

#include "SyncStore.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QPointer>
#include <QScopeGuard>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslSocket>
#include <QtEndian>

namespace
{
    constexpr qint64 MaxMessage = 1024 * 1024;
    constexpr qint64 MaxStrangerMessage = 16 * 1024;
    constexpr qint64 MaxFile = 256LL * 1024 * 1024;
    constexpr int ConnectMs = 10 * 1000;
    constexpr int SilenceMs = 30 * 1000;
    constexpr int UserSilenceMs = 120 * 1000;
} // namespace

SyncChannel::SyncChannel(QSslSocket* socket, QObject* parent)
    : QObject(parent)
    , m_socket(socket)
{
    m_socket->setParent(this);
    m_socket->setReadBufferSize(4 * 1024 * 1024);
    m_silence.setSingleShot(true);
    m_silence.setInterval(m_socket->isEncrypted() ? SilenceMs : ConnectMs);
    connect(&m_silence, &QTimer::timeout, this, [this] { fail(tr("The other device does not answer.")); });
    // Queued: the socket is still busy inside of its signals and must not be closed or deleted from there
    connect(m_socket, &QSslSocket::encrypted, this, &SyncChannel::rememberPeer);
    connect(
        m_socket,
        &QSslSocket::encrypted,
        this,
        [this] {
            if (m_closed) {
                return;
            }
            if (peerFingerprint().isEmpty()) {
                fail(tr("The other device did not identify itself."));
                return;
            }
            m_silence.start(SilenceMs);
            emit ready();
        },
        Qt::QueuedConnection);
    connect(m_socket, &QSslSocket::readyRead, this, &SyncChannel::readMore, Qt::QueuedConnection);
    connect(m_socket, &QSslSocket::bytesWritten, &m_silence, qOverload<>(&QTimer::start));
    connect(
        m_socket,
        &QSslSocket::disconnected,
        this,
        [this] { fail(tr("The other device closed the connection.")); },
        Qt::QueuedConnection);
    connect(
        m_socket, &QSslSocket::errorOccurred, this, [this] { fail(m_socket->errorString()); }, Qt::QueuedConnection);
    // One request at a time: the next one is read when the answer is on its way
    connect(m_socket, &QSslSocket::bytesWritten, this, &SyncChannel::readMore, Qt::QueuedConnection);
    connect(m_socket, &QSslSocket::encryptedBytesWritten, this, &SyncChannel::readMore, Qt::QueuedConnection);
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, [this] { fail(tr("The other device took too long.")); });
    rememberPeer();
    if (m_socket->isEncrypted()) {
        // The first message may be there already
        QMetaObject::invokeMethod(this, &SyncChannel::readMore, Qt::QueuedConnection);
    }
    m_silence.start();
}

QSslConfiguration SyncChannel::configuration(const QByteArray& certificate, const QByteArray& privateKey)
{
    auto result = QSslConfiguration::defaultConfiguration();
    result.setProtocol(QSsl::TlsV1_3OrLater);
    result.setLocalCertificate(QSslCertificate(certificate));
    result.setPrivateKey(QSslKey(privateKey, QSsl::Ec));
    // There is no authority to ask. TLS proves that the other side owns its certificate, and whoever uses the channel
    // compares the fingerprint with the paired devices.
    result.setPeerVerifyMode(QSslSocket::QueryPeer); // security-audit-ok: the fingerprint is pinned
    result.setCaCertificates({});
    result.setSslOption(QSsl::SslOptionDisableSessionTickets, true);
    return result;
}

QString SyncChannel::peerFingerprint() const
{
    return m_fingerprint;
}

void SyncChannel::rememberPeer()
{
    if (m_socket->isEncrypted()) {
        m_fingerprint = SyncStore::fingerprintOf(m_socket->peerCertificate().toDer());
        bool isV4 = false;
        const QHostAddress v4(m_socket->peerAddress().toIPv4Address(&isV4));
        m_address = isV4 ? v4.toString() : m_socket->peerAddress().toString();
    }
}

QString SyncChannel::address() const
{
    return m_address;
}

quint16 SyncChannel::port() const
{
    return m_socket->peerPort();
}

void SyncChannel::setTrusted(bool trusted)
{
    m_trusted = trusted;
}

void SyncChannel::setWaitingForUser(bool waiting)
{
    m_silence.start(waiting ? UserSilenceMs : SilenceMs);
}

void SyncChannel::setDeadline(int milliseconds)
{
    milliseconds > 0 && !m_closed ? m_deadline.start(milliseconds) : m_deadline.stop();
}

void SyncChannel::send(const QJsonObject& message, const QByteArray& file)
{
    if (m_closed) {
        return;
    }
    auto header = message;
    if (!file.isEmpty()) {
        header.insert(QStringLiteral("size"), file.size());
    }
    const auto json = QJsonDocument(header).toJson(QJsonDocument::Compact);
    QByteArray length(4, Qt::Uninitialized);
    qToBigEndian(static_cast<quint32>(json.size()), length.data());
    m_socket->write(length + json);
    if (!file.isEmpty()) {
        m_socket->write(file);
    }
}

void SyncChannel::sendError(const QString& code, const QString& text)
{
    send({{QStringLiteral("type"), QStringLiteral("error")},
          {QStringLiteral("code"), code},
          {QStringLiteral("message"), text}});
}

void SyncChannel::close()
{
    if (m_closed) {
        return;
    }
    m_closed = true;
    m_silence.stop();
    m_deadline.stop();
    m_socket->disconnectFromHost(); // Sends what is still waiting
    emit closed({});
}

void SyncChannel::fail(const QString& reason)
{
    if (m_closed) {
        return;
    }
    m_closed = true;
    m_silence.stop();
    m_deadline.stop();
    m_socket->abort();
    emit closed(reason);
}

void SyncChannel::readMore()
{
    if (m_reading) {
        return;
    }
    m_reading = true;
    const QPointer<SyncChannel> alive(this);
    const auto done = qScopeGuard([alive] {
        if (alive) {
            alive->m_reading = false;
        }
    });
    // Whole messages count as a sign of life, single bytes do not
    const auto isAlive = [this] {
        if (m_silence.interval() == SilenceMs) {
            m_silence.start();
        }
    };
    while (alive && !m_closed) {
        if (m_socket->bytesToWrite() + m_socket->encryptedBytesToWrite() > 0) {
            return;
        }
        if (m_fileSize >= 0) {
            isAlive();
            if (m_fileSize > m_socket->readBufferSize()) {
                m_socket->setReadBufferSize(m_fileSize);
            }
            if (m_socket->bytesAvailable() < m_fileSize) {
                return;
            }
            const auto file = m_socket->read(m_fileSize);
            const auto message = std::exchange(m_message, {});
            m_fileSize = -1;
            emit received(message, file);
            continue;
        }
        const auto start = m_socket->peek(4);
        if (start.size() < 4) {
            return;
        }
        const qint64 length = qFromBigEndian<quint32>(start.constData());
        if (length < 2 || length > (m_trusted ? MaxMessage : MaxStrangerMessage)) {
            fail(tr("The other device sent something unexpected."));
            return;
        }
        if (m_socket->bytesAvailable() < 4 + length) {
            return;
        }
        isAlive();
        m_socket->skip(4);
        const auto document = QJsonDocument::fromJson(m_socket->read(length));
        const auto message = document.object();
        const auto type = message.value(QLatin1String("type")).toString();
        if (type.isEmpty()) {
            fail(tr("The other device sent something unexpected."));
            return;
        }
        // Only these two carry a file; "size" elsewhere is information
        if (type == QLatin1String("file") || type == QLatin1String("put")) {
            const auto size = message.value(QLatin1String("size")).toInteger(-1);
            if (!m_trusted || size <= 0 || size > MaxFile) {
                fail(tr("The other device sent something unexpected."));
                return;
            }
            m_message = message;
            m_fileSize = size;
            continue;
        }
        emit received(message, {});
    }
}
