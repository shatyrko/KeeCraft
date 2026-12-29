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

#ifndef KEEWARDEN_SYNCCHANNEL_H
#define KEEWARDEN_SYNCCHANNEL_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>

class QSslConfiguration;
class QSslSocket;

// One encrypted connection to another device: whole messages in both directions, each with a file if it has one
class SyncChannel final : public QObject
{
    Q_OBJECT

public:
    // Takes over the socket
    explicit SyncChannel(QSslSocket* socket, QObject* parent = nullptr);

    static QSslConfiguration configuration(const QByteArray& certificate, const QByteArray& privateKey);

    // Of the certificate that the other side proved to own; empty before the handshake
    QString peerFingerprint() const;
    QString address() const;
    quint16 port() const;

    void send(const QJsonObject& message, const QByteArray& file = {});
    void sendError(const QString& code, const QString& text = {});
    // Only a paired device may send files and long messages
    void setTrusted(bool trusted);
    // While a person has to do something the other side is silent for longer
    void setWaitingForUser(bool waiting);
    // However much it talks, a device that is not paired does not get more time than this. 0: no limit
    void setDeadline(int milliseconds);
    void close();

signals:
    void ready();
    void received(const QJsonObject& message, const QByteArray& file);
    // Once, also after close()
    void closed(const QString& reason);

private:
    void readMore();
    void fail(const QString& reason);
    void rememberPeer();

    QSslSocket* m_socket;
    QTimer m_silence;
    QTimer m_deadline;
    QString m_fingerprint; // Also known after the connection has ended
    QString m_address;
    QJsonObject m_message; // Its file is still on the way
    qint64 m_fileSize = -1;
    bool m_trusted = false;
    bool m_closed = false;
    bool m_reading = false; // A message is being answered, and that may run an event loop
};

#endif // KEEWARDEN_SYNCCHANNEL_H
