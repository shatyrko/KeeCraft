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

#ifndef KEEPASSXC_GUI2_SYNCVIEW_H
#define KEEPASSXC_GUI2_SYNCVIEW_H

#include "VaultSync.h"

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QTimer>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

// How a vault is synced, the paired devices with the state of their vaults, and pairing
class SyncView final : public QDialog
{
    Q_OBJECT

public:
    // Without a path there is no open vault to set up
    SyncView(VaultSync* sync, const QString& vaultPath, QWidget* parent);
    ~SyncView() override;

protected:
    void changeEvent(QEvent* event) override;

private:
    struct Peer
    {
        bool answered = false;
        QString error;
        QList<SyncService::RemoteVault> vaults;
        QHash<QString, QString> results; // What the last sync of a vault did
        QSet<QString> failed;
    };

    void buildVaultCard(QVBoxLayout* layout);
    void buildPairing();
    void applyStyle();
    void updateMode();
    void updateDevices();
    void addPeer(const SyncStore::Peer& peer);
    void addNearby();
    void buildOwnName(QVBoxLayout* layout);
    void showOwnName(bool editing = false);
    void startPairing(const QString& address, quint16 port, const QString& name, const QString& icon = {});
    void pairByAddress();
    void next();
    void startSync();
    void say(const QString& text, bool error = false);
    static QString stateText(SyncService::State state);
    static QString outcomeText(SyncService::Outcome outcome);

    QPointer<VaultSync> m_sync; // The window may be gone first
    QString m_path;
    QStackedWidget* m_pages = nullptr;
    QButtonGroup* m_modes = nullptr;
    QLabel* m_modeText = nullptr;
    QWidget* m_devicesPart = nullptr;
    QVBoxLayout* m_devices = nullptr;
    QLineEdit* m_address = nullptr;
    QLabel* m_message = nullptr;
    QLabel* m_ownIcon = nullptr;
    QLabel* m_ownName = nullptr;
    QLineEdit* m_ownEdit = nullptr;
    QPushButton* m_ownRename = nullptr;
    QLabel* m_pairIcon = nullptr;
    QLabel* m_pairTitle = nullptr;
    QLabel* m_pairCode = nullptr;
    QLabel* m_pairText = nullptr;
    QPushButton* m_pairSame = nullptr;
    QHash<QString, Peer> m_peers;
    QTimer m_devicesTimer;
    QStringList m_waiting; // Devices to ask, one after the other
    QString m_asking;
    QString m_busyPeer;
    QString m_busyVault;
};

// The changes of both sides before they are merged
class SyncChangesView final : public QDialog
{
    Q_OBJECT

public:
    SyncChangesView(const Merger::ChangeList& here, const Merger::ChangeList& there, QWidget* parent);
};

#endif // KEEPASSXC_GUI2_SYNCVIEW_H
