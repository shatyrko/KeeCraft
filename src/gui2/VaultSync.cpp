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

#include "VaultSync.h"

#include "ModernTheme.h"
#include "core/Database.h"
#include "core/Group.h"
#include "format/KeePass2Reader.h"
#include "keeshare/KeeShare.h"
#include "sync/SyncName.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QScopeGuard>
#include <thread>

namespace
{
    constexpr int HashedBytes = 1024; // What Database::fileBlockHash() is about

    QSharedPointer<Database> read(const QByteArray& file, const QSharedPointer<const CompositeKey>& key, QString* error)
    {
        auto db = QSharedPointer<Database>::create();
        QBuffer buffer;
        buffer.setData(file);
        buffer.open(QIODevice::ReadOnly);
        KeePass2Reader reader;
        if (!reader.readDatabase(&buffer, key, db.data())) {
            if (error) {
                *error = reader.errorString();
            }
            return {};
        }
        db->markAsTemporaryDatabase();
        return db;
    }

    bool isSameVault(const Database& db, const SyncStore::Vault& vault)
    {
        // Two vaults may have the same password
        return db.rootGroup() && db.rootGroup()->uuid().toString(QUuid::WithoutBraces) == vault.id;
    }
} // namespace

VaultSync::VaultSync(Window window, QObject* parent)
    : QObject(parent)
    , m_window(std::move(window))
    , m_service(&m_store, this)
{
    connect(&m_discovery, &SyncDiscovery::changed, this, &VaultSync::devicesChanged);
    connect(&m_service, &SyncService::vaultReplaced, this, [this](const QString& path) { m_window.reload(path); });
    updateNetwork();
}

SyncStore& VaultSync::store()
{
    return m_store;
}

SyncService& VaultSync::service()
{
    return m_service;
}

bool VaultSync::canFindDevices() const
{
    return m_finds;
}

QString VaultSync::networkError() const
{
    return m_networkError;
}

QList<SyncDiscovery::Device> VaultSync::nearbyDevices() const
{
    auto devices = m_discovery.devices();
    const auto own = m_store.fingerprint();
    devices.removeIf([&own](const auto& device) { return own.startsWith(device.idStart); });
    return devices;
}

bool VaultSync::setMode(const QString& path, SyncStore::Mode mode, QString* error)
{
    auto vault = m_store.vaultAt(path);
    vault.mode = mode;
    if (mode == SyncStore::Mode::Internal) {
        const auto* session = m_window.session(path);
        const auto db = session ? session->legacyDatabase() : QSharedPointer<Database>();
        if (!db) {
            *error = tr("Unlock this vault first.");
            return false;
        }
        vault.id = db->rootGroup()->uuid().toString(QUuid::WithoutBraces);
        vault.name = ModernTheme::vaultName(path);
        const auto known = m_store.internalVault(vault.id);
        if (!known.id.isEmpty() && known.path != vault.path && !QFileInfo::exists(known.path)) {
            // It was moved or renamed
            m_store.saveVault({known.path, {}, {}, SyncStore::Mode::Off});
        } else if (!known.id.isEmpty() && known.path != vault.path) {
            *error = tr("Another copy of this vault on this computer is synced already: %1").arg(known.path);
            return false;
        }
    }
    m_store.saveVault(vault);
    updateNetwork();
    return true;
}

void VaultSync::setPageOpen(bool open)
{
    m_pageOpen = open;
    updateNetwork();
    m_service.setPairingAllowed(open);
}

void VaultSync::updateNetwork()
{
    const auto vaults = m_store.vaults();
    const bool wanted = m_pageOpen || std::any_of(vaults.cbegin(), vaults.cend(), [](const SyncStore::Vault& vault) {
                            return vault.mode == SyncStore::Mode::Internal;
                        });
    if (!wanted) {
        m_service.stopListening();
        m_discovery.stopAnnouncing();
        m_discovery.stop();
        m_finds = false;
        return;
    }
    if (m_service.port()) {
        return;
    }
    m_networkError.clear();
    m_finds = m_discovery.start();
    if (m_service.listen(SyncService::DefaultPort, &m_networkError) && m_finds) {
        announce();
    }
}

void VaultSync::announce()
{
    m_discovery.announce(m_store.deviceName(), m_store.fingerprint(), m_service.port(), m_store.deviceIcon());
}

void VaultSync::renameDevice(const QString& name)
{
    if (name.trimmed().isEmpty()) {
        const auto chosen = SyncName::random(m_store.deviceName());
        m_store.setDeviceName(chosen.name, chosen.icon);
    } else {
        m_store.setDeviceName(name);
    }
    if (m_finds && m_service.port()) {
        announce();
    }
}

void VaultSync::updateAddress(const QString& peerId)
{
    for (const auto& device : m_discovery.devices()) {
        if (peerId.startsWith(device.idStart)) {
            m_service.setAddressHint(peerId, device.address, device.port);
            return;
        }
    }
}

void VaultSync::refresh(const QString& peerId)
{
    updateAddress(peerId);
    m_service.refresh(peerId);
}

void VaultSync::sync(const QString& peerId, const QString& vaultId)
{
    updateAddress(peerId);
    // Saving runs an event loop, and a refresh must not end in there
    m_service.stopRefresh();
    const auto vault = m_store.internalVault(vaultId);
    auto* session = m_window.session(vault.path);
    if (session && session->hasChanges() && !m_window.isEditing(vault.path)) {
        // What is not in the file would not reach the other device. A failure shows as unsaved changes.
        m_window.save(vault.path);
    }
    m_service.sync(peerId, vaultId);
}

bool VaultSync::isOpen(const SyncStore::Vault& vault) const
{
    const auto* session = m_window.session(vault.path);
    return session && session->legacyDatabase();
}

bool VaultSync::isBusy(const SyncStore::Vault& vault) const
{
    const auto* session = m_window.session(vault.path);
    return session && (session->isBusy() || session->hasChanges() || m_window.isEditing(vault.path));
}

bool VaultSync::canOpen(const SyncStore::Vault& vault, const QByteArray& file) const
{
    const auto* session = m_window.session(vault.path);
    const auto db = session ? session->legacyDatabase() : QSharedPointer<Database>();
    if (!db) {
        return false;
    }
    // In a thread of its own, because opening runs an event loop: here nothing else may happen until it is done
    bool opens = false;
    std::thread([&, key = db->key()] {
        const auto other = read(file, key, nullptr);
        opens = other && isSameVault(*other, vault);
    }).join();
    return opens;
}

SyncHost::MergeResult VaultSync::merge(const SyncStore::Vault& vault, const QByteArray& file, QString* error)
{
    const auto* session = m_window.session(vault.path);
    const auto db = session ? session->legacyDatabase() : QSharedPointer<Database>();
    if (!db) {
        *error = tr("The vault was locked meanwhile.");
        return MergeResult::Failed;
    }
    // First, because opening the files already lets other things happen
    m_window.merging(vault.path, true);
    const auto done = qScopeGuard([this, &vault] { m_window.merging(vault.path, false); });
    const auto isStillOpen = [this, &vault, &db] {
        const auto* now = m_window.session(vault.path);
        return now && now->legacyDatabase() == db;
    };
    const auto other = read(file, db->key(), error);
    if (!other) {
        return MergeResult::DifferentKey;
    }
    if (!isSameVault(*other, vault)) {
        *error = tr("The other device sent a different vault.");
        return MergeResult::Failed;
    }
    if (!isStillOpen()) {
        *error = tr("The vault was locked meanwhile.");
        return MergeResult::Failed;
    }

    Merger toHere(other.data(), db.data());
    // Otherwise entries that one side deleted for good come back from the other
    toHere.setForcedMergeMode(Group::Synchronize);
    Merger toThere(db.data(), other.data());
    toThere.setForcedMergeMode(Group::Synchronize);
    const auto here = toHere.merge(true);
    if (!m_window.confirmChanges(here, toThere.merge(true))) {
        return MergeResult::Canceled;
    }
    // A vault that is open in the background may not have loaded the last change of its file
    QByteArray own;
    if (!SyncStore::readFile(vault.path, &own, error)) {
        return MergeResult::Failed;
    }
    QSharedPointer<Database> onDisk;
    if (QCryptographicHash::hash(own.left(HashedBytes), QCryptographicHash::Md5) != db->fileBlockHash()) {
        onDisk = read(own, db->key(), error);
        if (!onDisk) {
            return MergeResult::Failed;
        }
    }
    // It may have been locked while the changes were on the screen
    if (!isStillOpen()) {
        *error = tr("The vault was locked meanwhile.");
        return MergeResult::Failed;
    }
    const bool sharingPaused = KeeShare::instance()->setSharingEnabled(db, false);
    if (onDisk) {
        Merger fromDisk(onDisk.data(), db.data());
        fromDisk.setForcedMergeMode(Group::Synchronize);
        fromDisk.merge();
        db->setIgnoreFileChangesUntilSaved(true);
    }
    toHere.merge();
    // Always a new file: the other device refuses one that it had before
    db->markAsModified();
    const bool saved = m_window.session(vault.path)->save(error);
    if (sharingPaused) {
        KeeShare::instance()->setSharingEnabled(db, true);
    }
    return saved ? MergeResult::Merged : MergeResult::Failed;
}
