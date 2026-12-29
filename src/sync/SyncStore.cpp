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

#include "SyncStore.h"

#include "SyncName.h"

#include "crypto/Random.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSslCertificate>
#include <QStandardPaths>

#include <botan/data_src.h>
#include <botan/ec_group.h>
#include <botan/ecdsa.h>
#include <botan/pkcs8.h>
#include <botan/x509self.h>

namespace
{
    constexpr int KeptBackups = 10;
    constexpr int KeptDays = 30;
    constexpr int KeptHashes = 300;
    constexpr quint32 CertificateSeconds = 100U * 365 * 24 * 3600;

    void setError(QString* error, const QString& text)
    {
        if (error) {
            *error = text;
        }
    }

    bool writePrivate(const QString& path, const QByteArray& data)
    {
        QSaveFile file(path);
        return file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
               && file.write(data) == data.size() && file.commit();
    }

    QString modeName(SyncStore::Mode mode)
    {
        switch (mode) {
        case SyncStore::Mode::Internal:
            return QStringLiteral("internal");
        case SyncStore::Mode::External:
            return QStringLiteral("external");
        case SyncStore::Mode::Off:
            break;
        }
        return QStringLiteral("off");
    }

    SyncStore::Mode modeOf(const QString& name)
    {
        return name == QLatin1String("internal")   ? SyncStore::Mode::Internal
               : name == QLatin1String("external") ? SyncStore::Mode::External
                                                   : SyncStore::Mode::Off;
    }

    QString realPath(const QString& path)
    {
        const QFileInfo info(path);
        return info.exists() ? info.canonicalFilePath() : info.absoluteFilePath();
    }
} // namespace

SyncStore::SyncStore(const QString& directory)
    : m_directory(directory)
{
    for (const auto& path : {m_directory, backupDirectory()}) {
        if (QFile::exists(path)) {
            makePrivateDirectory(path);
        }
    }
    load();
}

QString SyncStore::defaultDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/keewarden/sync");
}

void SyncStore::load()
{
    QFile file(m_directory + QStringLiteral("/sync.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const auto root = QJsonDocument::fromJson(file.readAll()).object();
    m_deviceName = root.value(QLatin1String("name")).toString();
    m_deviceIcon = root.value(QLatin1String("icon")).toString();
    for (const auto& value : root.value(QLatin1String("peers")).toArray()) {
        const auto object = value.toObject();
        const Peer peer{object.value(QLatin1String("id")).toString(),
                        object.value(QLatin1String("name")).toString(),
                        object.value(QLatin1String("address")).toString(),
                        static_cast<quint16>(object.value(QLatin1String("port")).toInt()),
                        cleanIcon(object.value(QLatin1String("icon")).toString())};
        if (peer.id.size() == 64) {
            m_peers.append(peer);
        }
    }
    for (const auto& value : root.value(QLatin1String("vaults")).toArray()) {
        const auto object = value.toObject();
        m_vaults.append({object.value(QLatin1String("path")).toString(),
                         object.value(QLatin1String("id")).toString(),
                         object.value(QLatin1String("name")).toString(),
                         modeOf(object.value(QLatin1String("mode")).toString())});
    }
    const auto bases = root.value(QLatin1String("bases")).toObject();
    for (auto it = bases.begin(); it != bases.end(); ++it) {
        m_bases.insert(it.key(), it.value().toString());
    }
    const auto history = root.value(QLatin1String("history")).toObject();
    for (auto it = history.begin(); it != history.end(); ++it) {
        for (const auto& value : it.value().toArray()) {
            m_history[it.key()].append(value.toString());
        }
    }
}

bool SyncStore::store() const
{
    QJsonArray peers;
    for (const auto& peer : m_peers) {
        peers.append(QJsonObject{{QStringLiteral("id"), peer.id},
                                 {QStringLiteral("name"), peer.name},
                                 {QStringLiteral("address"), peer.address},
                                 {QStringLiteral("port"), peer.port},
                                 {QStringLiteral("icon"), peer.icon}});
    }
    QJsonArray vaults;
    for (const auto& vault : m_vaults) {
        vaults.append(QJsonObject{{QStringLiteral("path"), vault.path},
                                  {QStringLiteral("id"), vault.id},
                                  {QStringLiteral("name"), vault.name},
                                  {QStringLiteral("mode"), modeName(vault.mode)}});
    }
    QJsonObject bases;
    for (auto it = m_bases.begin(); it != m_bases.end(); ++it) {
        bases.insert(it.key(), it.value());
    }
    QJsonObject history;
    for (auto it = m_history.begin(); it != m_history.end(); ++it) {
        history.insert(it.key(), QJsonArray::fromStringList(it.value()));
    }
    const QJsonObject root{{QStringLiteral("name"), m_deviceName},
                           {QStringLiteral("icon"), m_deviceIcon},
                           {QStringLiteral("peers"), peers},
                           {QStringLiteral("vaults"), vaults},
                           {QStringLiteral("bases"), bases},
                           {QStringLiteral("history"), history}};
    return makePrivateDirectory(m_directory)
           && writePrivate(m_directory + QStringLiteral("/sync.json"), QJsonDocument(root).toJson());
}

bool SyncStore::makePrivateDirectory(const QString& path)
{
    // Even the names of the backups are nobody else's business
    return QDir().mkpath(path) && QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

bool SyncStore::prepareIdentity(QString* error)
{
    if (m_deviceName.isEmpty()) {
        const auto chosen = SyncName::random();
        setDeviceName(chosen.name, chosen.icon);
    }
    if (!m_certificate.isEmpty()) {
        return true;
    }
    const auto certificatePath = m_directory + QStringLiteral("/device.crt");
    const auto keyPath = m_directory + QStringLiteral("/device.key");
    if (QFile::exists(certificatePath) && QFile::exists(keyPath)) {
        // A damaged one is not replaced silently: every paired device would stop knowing this one
        return readFile(certificatePath, &m_certificate, error) && readFile(keyPath, &m_privateKey, error);
    }
    try {
        const auto rng = randomGen()->getRng();
        const Botan::ECDSA_PrivateKey key(*rng, Botan::EC_Group::from_name("secp256r1"));
        Botan::X509_Cert_Options options("KeePass sync device", CertificateSeconds);
        const auto certificate = Botan::X509::create_self_signed_cert(options, key, "SHA-256", *rng);
        m_certificate = QByteArray::fromStdString(certificate.PEM_encode());
        m_privateKey = QByteArray::fromStdString(Botan::PKCS8::PEM_encode(key));
    } catch (const std::exception& exception) {
        m_certificate.clear();
        m_privateKey.clear();
        setError(error, QString::fromUtf8(exception.what()));
        return false;
    }
    if (!makePrivateDirectory(m_directory) || !writePrivate(keyPath, m_privateKey)
        || !writePrivate(certificatePath, m_certificate)) {
        m_certificate.clear();
        m_privateKey.clear();
        setError(error, QObject::tr("Cannot write to %1.").arg(m_directory));
        return false;
    }
    return true;
}

QByteArray SyncStore::certificate() const
{
    return m_certificate;
}

QByteArray SyncStore::privateKey() const
{
    return m_privateKey;
}

QString SyncStore::fingerprint() const
{
    return m_certificate.isEmpty() ? QString() : fingerprintOf(QSslCertificate(m_certificate).toDer());
}

QString SyncStore::fingerprintOf(const QByteArray& certificateDer)
{
    return certificateDer.isEmpty() ? QString() : sha256(certificateDer);
}

QString SyncStore::deviceName() const
{
    return m_deviceName.isEmpty() ? QStringLiteral("KeeWarden") : m_deviceName;
}

QString SyncStore::deviceIcon() const
{
    return m_deviceIcon;
}

void SyncStore::setDeviceName(const QString& name, const QString& icon)
{
    if (!name.trimmed().isEmpty()) {
        m_deviceName = cleanName(name);
    }
    if (!icon.isEmpty()) {
        m_deviceIcon = cleanIcon(icon);
    }
    store();
}

QList<SyncStore::Peer> SyncStore::peers() const
{
    return m_peers;
}

const SyncStore::Peer* SyncStore::peer(const QString& id) const
{
    for (const auto& peer : m_peers) {
        if (!id.isEmpty() && peer.id == id) {
            return &peer;
        }
    }
    return nullptr;
}

void SyncStore::savePeer(const Peer& peer)
{
    for (auto& known : m_peers) {
        if (known.id == peer.id) {
            known = peer;
            store();
            return;
        }
    }
    m_peers.append(peer);
    store();
}

void SyncStore::renamePeer(const QString& id, const QString& name, const QString& icon)
{
    for (auto& known : m_peers) {
        if (known.id == id && (known.name != name || known.icon != icon)) {
            known.name = name;
            known.icon = icon;
            store();
        }
    }
}

bool SyncStore::removePeer(const QString& id)
{
    m_peers.removeIf([&id](const Peer& peer) { return peer.id == id; });
    m_bases.removeIf([&id](const auto& base) { return base.key().startsWith(id); });
    return store();
}

QString SyncStore::cleanName(const QString& name)
{
    QString result;
    for (const auto& character : name.left(60)) {
        if (character.isPrint()) {
            result.append(character);
        }
    }
    return result.trimmed().isEmpty() ? QObject::tr("Unnamed device") : result.trimmed();
}

QString SyncStore::cleanIcon(const QString& icon)
{
    return SyncName::icons().contains(icon) ? icon : QString();
}

QList<SyncStore::Vault> SyncStore::vaults() const
{
    return m_vaults;
}

SyncStore::Vault SyncStore::vaultAt(const QString& path) const
{
    const auto real = realPath(path);
    for (const auto& vault : m_vaults) {
        if (vault.path == real) {
            return vault;
        }
    }
    return {real, {}, {}, Mode::Off};
}

SyncStore::Vault SyncStore::internalVault(const QString& id) const
{
    for (const auto& vault : m_vaults) {
        if (vault.mode == Mode::Internal && !id.isEmpty() && vault.id == id) {
            return vault;
        }
    }
    return {};
}

void SyncStore::saveVault(const Vault& vault)
{
    auto saved = vault;
    saved.path = realPath(vault.path);
    m_vaults.removeIf([&saved](const Vault& known) { return known.path == saved.path; });
    if (saved.mode != Mode::Off) {
        m_vaults.append(saved);
    }
    store();
}

QString SyncStore::base(const QString& peerId, const QString& vaultId) const
{
    return m_bases.value(peerId + QLatin1Char('/') + vaultId);
}

void SyncStore::setBase(const QString& peerId, const QString& vaultId, const QString& sha256)
{
    m_bases.insert(peerId + QLatin1Char('/') + vaultId, sha256);
    remember(vaultId, sha256);
    store();
}

void SyncStore::remember(const QString& vaultId, const QString& sha256)
{
    auto& known = m_history[vaultId];
    if (known.contains(sha256)) {
        return;
    }
    known.append(sha256);
    while (known.size() > KeptHashes) {
        known.removeFirst();
    }
    store();
}

bool SyncStore::wasHere(const QString& vaultId, const QString& sha256) const
{
    return m_history.value(vaultId).contains(sha256);
}

bool SyncStore::belongsToOther(const QString& vaultId, const QString& sha256) const
{
    for (auto it = m_history.begin(); it != m_history.end(); ++it) {
        if (it.key() != vaultId && it.value().contains(sha256)) {
            return true;
        }
    }
    return false;
}

QString SyncStore::sha256(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

bool SyncStore::readFile(const QString& path, QByteArray* data, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, file.errorString());
        return false;
    }
    *data = file.readAll();
    if (file.error() != QFile::NoError || data->isEmpty()) {
        setError(error, QObject::tr("Cannot read %1.").arg(path));
        return false;
    }
    return true;
}

QString SyncStore::backupDirectory() const
{
    return m_directory + QStringLiteral("/backups");
}

bool SyncStore::backUp(const Vault& vault, const QByteArray& data, QString* error) const
{
    const QDir directory(backupDirectory());
    // Two vaults may have the same name
    const auto prefix = QFileInfo(vault.path).completeBaseName() + QLatin1Char('-')
                        + sha256(vault.path.toUtf8()).left(8) + QLatin1Char('-');
    const auto path =
        directory.filePath(prefix + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))
                           + QStringLiteral(".kdbx"));
    if (!makePrivateDirectory(directory.path()) || !writePrivate(path, data)) {
        setError(error, QObject::tr("Could not make a backup in %1.").arg(directory.path()));
        return false;
    }
    QStringList old;
    for (const auto& name : directory.entryList(QDir::Files, QDir::Name | QDir::Reversed)) {
        if (name.startsWith(prefix)) {
            old.append(name);
        }
    }
    QHash<QString, QString> firstOfDay;
    for (const auto& name : std::as_const(old)) {
        firstOfDay.insert(name.mid(prefix.size(), 8), name); // The newest ones come first
    }
    auto days = firstOfDay.keys();
    std::sort(days.begin(), days.end(), std::greater<>());
    QStringList kept = old.mid(0, KeptBackups);
    for (const auto& day : days.mid(0, KeptDays)) {
        kept.append(firstOfDay.value(day));
    }
    // Also if the clock was wrong
    kept.append(QFileInfo(path).fileName());
    for (const auto& name : std::as_const(old)) {
        if (!kept.contains(name)) {
            QFile::remove(directory.filePath(name));
        }
    }
    return true;
}

bool SyncStore::replaceFile(const Vault& vault, const QByteArray& data, const QString& expected, QString* error) const
{
    QByteArray current;
    if (!readFile(vault.path, &current, error) || !backUp(vault, current, error)) {
        return false;
    }
    QSaveFile file(vault.path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.flush()) {
        setError(error, file.errorString());
        return false;
    }
    // As late as possible: another program may have written meanwhile
    if (!readFile(vault.path, &current, error)) {
        return false;
    }
    if (sha256(current) != expected) {
        setError(error, QObject::tr("The file changed meanwhile."));
        return false;
    }
    if (!file.commit()) {
        setError(error, file.errorString());
        return false;
    }
    return true;
}
