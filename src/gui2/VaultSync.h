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

#ifndef KEEPASSXC_GUI2_VAULTSYNC_H
#define KEEPASSXC_GUI2_VAULTSYNC_H

#include "core/Merger.h"
#include "core/VaultSession.h"
#include "sync/SyncDiscovery.h"
#include "sync/SyncService.h"

// Connects the vaults of the window with the sync of paired devices
class VaultSync final : public QObject, private SyncHost
{
    Q_OBJECT

public:
    // What only the window can do
    struct Window
    {
        std::function<VaultSession*(const QString& path)> session; // Null if that vault is not unlocked
        std::function<bool(const QString& path)> isEditing;
        std::function<void(const QString& path)> save;
        // Stops everything else that could change the open vault, until it is called with false
        std::function<void(const QString& path, bool merging)> merging;
        std::function<bool(const Merger::ChangeList& here, const Merger::ChangeList& there)> confirmChanges;
        std::function<void(const QString& path)> reload;
    };

    VaultSync(Window window, QObject* parent);

    SyncStore& store();
    SyncService& service();
    QList<SyncDiscovery::Device> nearbyDevices() const;
    bool canFindDevices() const;

    // Remembers the ID and the name too, so the vault must be open
    bool setMode(const QString& path, SyncStore::Mode mode, QString* error);
    // Others can reach this device while a vault uses internal sync or the page is open
    void setPageOpen(bool open);
    QString networkError() const;
    // Without a name it gets a new funny one
    void renameDevice(const QString& name = {});

    // Takes the address where the device was found last
    void refresh(const QString& peerId);
    void sync(const QString& peerId, const QString& vaultId);

    bool isOpen(const SyncStore::Vault& vault) const override;

signals:
    void devicesChanged();

private:
    bool isBusy(const SyncStore::Vault& vault) const override;
    bool canOpen(const SyncStore::Vault& vault, const QByteArray& file) const override;
    MergeResult merge(const SyncStore::Vault& vault, const QByteArray& file, QString* error) override;
    void updateNetwork();
    void announce();
    void updateAddress(const QString& peerId);

    Window m_window;
    SyncStore m_store;
    SyncService m_service;
    SyncDiscovery m_discovery;
    bool m_pageOpen = false;
    bool m_finds = false;
    QString m_networkError;
};

#endif // KEEPASSXC_GUI2_VAULTSYNC_H
