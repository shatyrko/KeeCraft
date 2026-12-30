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

#include "SyncView.h"

#include "ModernTheme.h"
#include "gui/Icons.h"
#include "sync/SyncName.h"

#include <QApplication>
#include <QButtonGroup>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
    QLabel* text(const QString& content, const QString& role, QWidget* parent)
    {
        auto* label = new QLabel(parent);
        label->setTextFormat(Qt::PlainText);
        label->setText(content);
        label->setProperty("role", role);
        label->setWordWrap(true);
        return label;
    }

    QPushButton* button(const QString& title, const QString& name, QWidget* parent, const char* role = nullptr)
    {
        auto* result = new QPushButton(title, parent);
        result->setObjectName(name);
        result->setAutoDefault(false);
        if (role) {
            result->setProperty("role", QLatin1String(role));
        }
        return result;
    }

    void setDeviceIcon(QLabel* label, const QString& icon)
    {
        const int size = label->width() * 5 / 9;
        label->setPixmap(icons()->icon(SyncName::picture(icon)).pixmap(QSize(size, size), label->devicePixelRatioF()));
        label->setProperty("icon", icon);
    }

    QLabel* deviceIcon(const QString& icon, QWidget* parent, int size = 36)
    {
        auto* label = new QLabel(parent);
        label->setTextFormat(Qt::PlainText);
        label->setObjectName(size > 40 ? QStringLiteral("syncBigIcon") : QStringLiteral("syncIcon"));
        label->setFixedSize(size, size);
        label->setAlignment(Qt::AlignCenter);
        setDeviceIcon(label, icon);
        return label;
    }

    QFrame* card(QWidget* parent)
    {
        auto* frame = new QFrame(parent);
        frame->setObjectName(QStringLiteral("syncCard"));
        auto* layout = new QVBoxLayout(frame);
        layout->setContentsMargins(14, 10, 14, 10);
        layout->setSpacing(6);
        return frame;
    }

    QString dialogStyle(const QString& name)
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        const auto css = ModernTheme::buildStylesheet(c)
                         + QStringLiteral(R"(
            QDialog#%1 { background: %2; }
            QFrame#syncCard { background: %3; border: 1px solid %4; border-radius: 10px; }
            QScrollArea#syncScroll, QWidget#syncPage, QStackedWidget { background: transparent; border: none; }
            QPushButton#syncMode { padding: 5px 14px; }
            QPushButton#syncMode:checked { background: %5; color: %6; border-color: %7; }
            QLabel#syncIcon { background: %5; border-radius: 18px; }
            QLabel#syncBigIcon { background: %5; border-radius: 36px; }
            QLabel#syncCode { color: %6; font-size: 34px; font-weight: 600; }
            QLabel#syncMessage[error="true"] { color: %8; }
        )")
                               .arg(name,
                                    ModernTheme::dialogBackground(c),
                                    ModernTheme::cardBackground(c),
                                    c.divider.name(QColor::HexArgb),
                                    c.sidebarSelectionBg.name(QColor::HexArgb),
                                    c.primaryText.name(),
                                    c.accent.name(),
                                    c.dangerText.name());
        return ModernTheme::withoutPlates(css);
    }
} // namespace

SyncView::SyncView(VaultSync* sync, const QString& vaultPath, QWidget* parent)
    : QDialog(parent)
    , m_sync(sync)
    , m_path(vaultPath)
{
    setObjectName(QStringLiteral("syncView"));
    setWindowTitle(tr("Sync"));
    resize(540, 600);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 6, 20, 18);
    root->setSpacing(10);
    m_pages = new QStackedWidget(this);
    root->addWidget(m_pages, 1);

    auto* scroll = new QScrollArea(m_pages);
    scroll->setObjectName(QStringLiteral("syncScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* page = new QWidget(scroll);
    page->setObjectName(QStringLiteral("syncPage"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    if (!m_path.isEmpty()) {
        buildVaultCard(layout);
    }

    m_devicesPart = new QWidget(page);
    m_devicesPart->setObjectName(QStringLiteral("syncPage"));
    auto* part = new QVBoxLayout(m_devicesPart);
    part->setContentsMargins(0, 0, 0, 0);
    part->setSpacing(8);
    buildOwnName(part);
    auto* header = new QHBoxLayout;
    header->addWidget(text(tr("Devices"), QStringLiteral("sectionHeader"), m_devicesPart), 1);
    auto* again = button(tr("Check Again"), QStringLiteral("syncRefresh"), m_devicesPart, "linkAction");
    connect(again, &QPushButton::clicked, this, [this] {
        for (const auto& peer : m_sync->store().peers()) {
            m_peers.remove(peer.id);
            m_waiting.append(peer.id);
        }
        m_waiting.removeDuplicates();
        updateDevices();
        next();
    });
    header->addWidget(again);
    part->addLayout(header);
    m_devices = new QVBoxLayout;
    m_devices->setSpacing(8);
    part->addLayout(m_devices);

    auto* byAddress = new QHBoxLayout;
    byAddress->setSpacing(8);
    m_address = new QLineEdit(m_devicesPart);
    m_address->setObjectName(QStringLiteral("syncAddress"));
    m_address->setPlaceholderText(tr("Name or IP address, for example with Tailscale"));
    byAddress->addWidget(m_address, 1);
    auto* add = button(tr("Pair"), QStringLiteral("syncAddressPair"), m_devicesPart);
    connect(add, &QPushButton::clicked, this, &SyncView::pairByAddress);
    connect(m_address, &QLineEdit::returnPressed, this, &SyncView::pairByAddress);
    byAddress->addWidget(add);
    part->addLayout(byAddress);
    layout->addWidget(m_devicesPart);
    layout->addStretch();
    scroll->setWidget(page);
    m_pages->addWidget(scroll);
    buildPairing();

    m_message = text({}, QStringLiteral("infoText"), this);
    m_message->setObjectName(QStringLiteral("syncMessage"));
    m_message->hide();
    root->addWidget(m_message);

    auto& service = m_sync->service();
    connect(&service,
            &SyncService::pairingCodeReady,
            this,
            [this](const QString& code, const QString& name, const QString& icon) {
                setDeviceIcon(m_pairIcon, icon);
                m_pairTitle->setText(tr("Does “%1” show the same code?").arg(name));
                m_pairCode->setText(code);
                m_pairText->setText(
                    tr("Confirm on both devices. If the codes differ, someone else may be in between."));
                m_pairSame->show();
                m_pairSame->setEnabled(true);
                say({});
                m_pages->setCurrentIndex(1);
            });
    connect(&service, &SyncService::pairingFinished, this, [this](const QString& peerId, const QString& error) {
        m_pages->setCurrentIndex(0);
        if (peerId.isEmpty()) {
            say(error, true);
        } else {
            m_address->clear();
            say(tr("Paired with “%1”.").arg(m_sync->store().peer(peerId)->name));
            m_peers.remove(peerId);
            m_waiting.append(peerId);
        }
        updateDevices();
        next();
    });
    connect(&service, &SyncService::peerAnswered, this, [this](const QString& peerId, const auto& vaults) {
        auto& peer = m_peers[peerId];
        peer.answered = true;
        peer.error.clear();
        peer.vaults = vaults;
        updateDevices();
    });
    connect(&service, &SyncService::peerFailed, this, [this](const QString& peerId, const QString& error) {
        m_peers[peerId].error = error;
        updateDevices();
    });
    connect(&service,
            &SyncService::syncFinished,
            this,
            [this](const QString& peerId, const QString& vaultId, SyncService::Outcome outcome, const QString& error) {
                auto& peer = m_peers[peerId];
                const bool failed = outcome == SyncService::Outcome::Failed;
                peer.results.insert(vaultId, failed ? error : outcomeText(outcome));
                failed ? static_cast<void>(peer.failed.insert(vaultId))
                       : static_cast<void>(peer.failed.remove(vaultId));
                m_waiting.append(peerId); // Its list is out of date now
            });
    connect(&service, &SyncService::ready, this, [this] {
        m_asking.clear();
        m_busyPeer.clear();
        m_busyVault.clear();
        updateDevices();
        next();
    });
    // Many of them at once are one change on the screen
    m_devicesTimer.setSingleShot(true);
    m_devicesTimer.setInterval(200);
    connect(&m_devicesTimer, &QTimer::timeout, this, &SyncView::updateDevices);
    connect(m_sync, &VaultSync::devicesChanged, this, [this] {
        if (!m_devicesTimer.isActive()) {
            m_devicesTimer.start();
        }
    });

    m_sync->setPageOpen(true);
    showOwnName(); // It gets one the first time
    for (const auto& peer : m_sync->store().peers()) {
        m_waiting.append(peer.id);
    }
    updateMode();
    applyStyle();
    if (!m_sync->networkError().isEmpty()) {
        say(tr("Other devices cannot reach this one: %1").arg(m_sync->networkError()), true);
    }
    // Devices report themselves within moments; their addresses are better than the remembered ones
    QTimer::singleShot(600, this, &SyncView::next);
}

SyncView::~SyncView()
{
    if (m_sync) {
        m_sync->service().disconnect(this);
        m_sync->setPageOpen(false);
    }
}

void SyncView::buildVaultCard(QVBoxLayout* layout)
{
    auto* frame = card(this);
    auto* inside = static_cast<QVBoxLayout*>(frame->layout());
    inside->addWidget(text(tr("Sync “%1”").arg(ModernTheme::vaultName(m_path)), QStringLiteral("fieldValue"), frame));
    auto* row = new QHBoxLayout;
    row->setSpacing(6);
    m_modes = new QButtonGroup(this);
    const QList<QPair<SyncStore::Mode, QString>> modes{{SyncStore::Mode::Off, tr("Off")},
                                                       {SyncStore::Mode::Internal, tr("Internal")},
                                                       {SyncStore::Mode::External, tr("External")}};
    for (const auto& [mode, title] : modes) {
        auto* choice = button(title, QStringLiteral("syncMode"), frame);
        choice->setCheckable(true);
        m_modes->addButton(choice, static_cast<int>(mode));
        row->addWidget(choice);
    }
    row->addStretch();
    inside->addLayout(row);
    m_modeText = text({}, QStringLiteral("infoText"), frame);
    inside->addWidget(m_modeText);
    layout->addWidget(frame);
    connect(m_modes, &QButtonGroup::idClicked, this, [this](int id) {
        QString error;
        const bool set = m_sync->setMode(m_path, static_cast<SyncStore::Mode>(id), &error);
        say(error, !set);
        updateMode();
    });
}

void SyncView::buildOwnName(QVBoxLayout* layout)
{
    layout->addWidget(text(tr("This device"), QStringLiteral("sectionHeader"), m_devicesPart));
    auto* frame = card(m_devicesPart);
    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    m_ownIcon = deviceIcon({}, frame);
    row->addWidget(m_ownIcon);
    auto* names = new QVBoxLayout;
    names->setSpacing(1);
    m_ownName = text({}, QStringLiteral("fieldValue"), frame);
    m_ownName->setObjectName(QStringLiteral("syncOwnName"));
    names->addWidget(m_ownName);
    m_ownEdit = new QLineEdit(frame);
    m_ownEdit->setObjectName(QStringLiteral("syncOwnEdit"));
    m_ownEdit->setMaxLength(40);
    m_ownEdit->setAccessibleName(tr("Name of this device"));
    names->addWidget(m_ownEdit);
    names->addWidget(text(tr("Other devices see this name"), QStringLiteral("infoText"), frame));
    row->addLayout(names, 1);
    auto* roll = button({}, QStringLiteral("syncOwnRandom"), frame, "iconAction");
    roll->setIcon(icons()->icon(QStringLiteral("ui-dice")));
    roll->setIconSize(QSize(18, 18));
    roll->setFixedSize(30, 30);
    roll->setToolTip(ModernTheme::plainToolTip(tr("Another random name")));
    roll->setAccessibleName(tr("Another random name"));
    connect(roll, &QPushButton::clicked, this, [this] {
        m_sync->renameDevice();
        showOwnName();
    });
    row->addWidget(roll, 0, Qt::AlignVCenter);
    m_ownRename = button({}, QStringLiteral("syncOwnRename"), frame);
    const auto save = [this] {
        if (m_ownEdit->isHidden()) {
            showOwnName(true);
            return;
        }
        if (const auto name = m_ownEdit->text().trimmed(); !name.isEmpty() && name != m_ownName->text()) {
            m_sync->renameDevice(name);
        }
        showOwnName();
    };
    connect(m_ownRename, &QPushButton::clicked, this, save);
    connect(m_ownEdit, &QLineEdit::returnPressed, this, save);
    row->addWidget(m_ownRename, 0, Qt::AlignVCenter);
    static_cast<QVBoxLayout*>(frame->layout())->addLayout(row);
    layout->addWidget(frame);
    showOwnName();
}

void SyncView::showOwnName(bool editing)
{
    const auto& store = m_sync->store();
    setDeviceIcon(m_ownIcon, store.deviceIcon());
    m_ownName->setText(store.deviceName());
    m_ownName->setVisible(!editing);
    m_ownEdit->setVisible(editing);
    m_ownRename->setText(editing ? tr("Save") : tr("Rename"));
    if (editing) {
        m_ownEdit->setText(store.deviceName());
        m_ownEdit->selectAll();
        m_ownEdit->setFocus();
    }
}

void SyncView::buildPairing()
{
    auto* page = new QWidget(m_pages);
    page->setObjectName(QStringLiteral("syncPage"));
    auto* layout = new QVBoxLayout(page);
    layout->setSpacing(12);
    layout->addStretch();
    m_pairIcon = deviceIcon({}, page, 72);
    layout->addWidget(m_pairIcon, 0, Qt::AlignHCenter);
    m_pairTitle = text({}, QStringLiteral("entryTitle"), page);
    m_pairCode = text({}, QStringLiteral("infoText"), page);
    m_pairCode->setObjectName(QStringLiteral("syncCode"));
    m_pairText = text({}, QStringLiteral("infoText"), page);
    for (auto* label : {m_pairTitle, m_pairCode, m_pairText}) {
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
    }
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch();
    auto* cancel = button(tr("Cancel"), QStringLiteral("syncPairCancel"), page);
    connect(cancel, &QPushButton::clicked, this, [this] { m_sync->service().confirmPairing(false); });
    buttons->addWidget(cancel);
    m_pairSame = button(tr("Same Code"), QStringLiteral("syncPairSame"), page, "primaryAction");
    connect(m_pairSame, &QPushButton::clicked, this, [this] {
        m_pairSame->setEnabled(false);
        m_pairText->setText(tr("Waiting for the other device…"));
        m_sync->service().confirmPairing(true);
    });
    buttons->addWidget(m_pairSame);
    buttons->addStretch();
    layout->addLayout(buttons);
    layout->addStretch();
    m_pages->addWidget(page);
}

void SyncView::updateMode()
{
    auto mode = SyncStore::Mode::Internal;
    if (m_modes) {
        mode = m_sync->store().vaultAt(m_path).mode;
        m_modes->button(static_cast<int>(mode))->setChecked(true);
        switch (mode) {
        case SyncStore::Mode::Off:
            m_modeText->setText(tr("This vault is not synced."));
            break;
        case SyncStore::Mode::Internal:
            m_modeText->setText(tr("KeeWarden syncs this vault with your paired devices when you press Sync. It has to "
                                   "be unlocked on both. Choose "
                                   "Internal on the other device too, for a copy of the same vault."));
            break;
        case SyncStore::Mode::External:
            m_modeText->setText(tr("Syncthing or another program moves the file. KeeWarden only loads it again when it "
                                   "changes."));
            break;
        }
    }
    m_devicesPart->setVisible(mode == SyncStore::Mode::Internal);
    updateDevices();
}

QString SyncView::stateText(SyncService::State state)
{
    switch (state) {
    case SyncService::State::UpToDate:
        return tr("Up to date");
    case SyncService::State::NewerThere:
        return tr("Newer on the other device");
    case SyncService::State::NewerHere:
        return tr("Newer on this device");
    case SyncService::State::ChangedOnBoth:
        break;
    }
    return tr("Different on both devices");
}

QString SyncView::outcomeText(SyncService::Outcome outcome)
{
    switch (outcome) {
    case SyncService::Outcome::Received:
        return tr("Received the newer version");
    case SyncService::Outcome::Sent:
        return tr("Sent the newer version");
    case SyncService::Outcome::Merged:
        return tr("Merged the changes of both devices");
    case SyncService::Outcome::Canceled:
        return tr("Canceled, nothing was changed");
    case SyncService::Outcome::AlreadyEqual:
    case SyncService::Outcome::Failed:
        break;
    }
    return {};
}

void SyncView::updateDevices()
{
    while (auto* item = m_devices->takeAt(0)) {
        if (auto* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    const auto peers = m_sync->store().peers();
    for (const auto& peer : peers) {
        addPeer(peer);
    }
    addNearby();
    if (m_devices->count() == 0) {
        auto* frame = card(m_devicesPart);
        frame->layout()->addWidget(
            text(m_sync->canFindDevices()
                     ? tr("No devices found yet. Open the Sync page on the other device, in the same network.")
                     : tr("Devices cannot be found automatically, because the Avahi service does not run. Enter the "
                          "address of the other device."),
                 QStringLiteral("infoText"),
                 frame));
        m_devices->addWidget(frame);
    }
}

void SyncView::addPeer(const SyncStore::Peer& peer)
{
    const auto known = m_peers.value(peer.id);
    auto* frame = card(m_devicesPart);
    frame->setProperty("peer", peer.id);
    auto* inside = static_cast<QVBoxLayout*>(frame->layout());
    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    top->addWidget(deviceIcon(peer.icon, frame));
    top->addWidget(text(peer.name, QStringLiteral("fieldValue"), frame), 1);
    auto* remove = button(tr("Remove"), QStringLiteral("syncRemove"), frame, "linkAction");
    remove->setEnabled(m_busyPeer != peer.id);
    connect(remove, &QPushButton::clicked, this, [this, peer] {
        const bool saved = m_sync->store().removePeer(peer.id);
        m_peers.remove(peer.id);
        m_waiting.removeAll(peer.id);
        if (saved) {
            say(tr("“%1” can no longer sync with this device.").arg(peer.name));
        } else {
            say(tr("“%1” is removed, but this could not be saved. It would be trusted again after a restart. Check the "
                   "free space and try again.")
                    .arg(peer.name),
                true);
        }
        // The button that was clicked is on this card
        QMetaObject::invokeMethod(this, &SyncView::updateDevices, Qt::QueuedConnection);
    });
    top->addWidget(remove);
    inside->addLayout(top);

    int shown = 0;
    for (const auto& remote : known.vaults) {
        const auto vault = m_sync->store().internalVault(remote.id);
        QByteArray data;
        if (vault.id.isEmpty() || !SyncStore::readFile(vault.path, &data, nullptr)) {
            continue;
        }
        ++shown;
        const auto state =
            SyncService::compare(SyncStore::sha256(data), remote.sha256, m_sync->store().base(peer.id, remote.id));
        const bool running = m_busyPeer == peer.id && m_busyVault == remote.id;
        const auto result = known.results.value(remote.id);
        const bool upToDate = state == SyncService::State::UpToDate;
        const bool openHere = m_sync->isOpen(vault);
        auto status = running ? tr("Syncing…") : stateText(state);
        if (!running && !result.isEmpty()) {
            status =
                known.failed.contains(remote.id) ? result : status + QStringLiteral(". ") + result + QLatin1Char('.');
        }
        if (!running && !upToDate && !openHere) {
            status = stateText(state) + QStringLiteral(". ") + tr("Locked on this device: unlock it first.");
        } else if (!running && !upToDate && remote.locked) {
            status = stateText(state) + QStringLiteral(". ")
                     + tr("Locked on the other device: unlock it there, then choose Check Again.");
        }
        auto* row = new QHBoxLayout;
        auto* names = new QVBoxLayout;
        names->setSpacing(1);
        names->addWidget(text(vault.name, QStringLiteral("fieldValue"), frame));
        auto* line = text(status, QStringLiteral("infoText"), frame);
        line->setObjectName(QStringLiteral("syncState"));
        names->addWidget(line);
        row->addLayout(names, 1);
        auto* sync = button(tr("Sync"), QStringLiteral("syncNow"), frame, "primaryAction");
        sync->setProperty("vault", remote.id);
        sync->setEnabled(m_busyVault.isEmpty() && !upToDate && openHere && !remote.locked);
        connect(sync, &QPushButton::clicked, this, [this, peerId = peer.id, vaultId = remote.id] {
            // The button that was clicked is replaced
            QMetaObject::invokeMethod(
                this,
                [this, peerId, vaultId] {
                    if (m_sync->service().isSyncing() && m_asking.isEmpty()) {
                        return;
                    }
                    m_busyPeer = peerId;
                    m_busyVault = vaultId;
                    updateDevices();
                    startSync();
                },
                Qt::QueuedConnection);
        });
        row->addWidget(sync, 0, Qt::AlignVCenter);
        inside->addLayout(row);
    }
    if (shown == 0 || !known.error.isEmpty()) {
        const auto state = !known.error.isEmpty() ? tr("Not reachable. %1").arg(known.error)
                           : known.answered
                               ? tr("No vault in common yet. Choose Internal for the same vault on the other device.")
                               : tr("Looking for it…");
        auto* line = text(state, QStringLiteral("infoText"), frame);
        line->setObjectName(QStringLiteral("syncState"));
        inside->addWidget(line);
    }
    m_devices->addWidget(frame);
}

void SyncView::addNearby()
{
    const auto peers = m_sync->store().peers();
    for (const auto& device : m_sync->nearbyDevices()) {
        if (std::any_of(peers.cbegin(), peers.cend(), [&device](const auto& peer) {
                return peer.id.startsWith(device.idStart);
            })) {
            continue;
        }
        auto* frame = card(m_devicesPart);
        auto* row = new QHBoxLayout;
        auto* names = new QVBoxLayout;
        names->setSpacing(1);
        row->setSpacing(10);
        row->addWidget(deviceIcon(device.icon, frame));
        names->addWidget(text(device.name, QStringLiteral("fieldValue"), frame));
        names->addWidget(text(tr("Found nearby, not paired"), QStringLiteral("infoText"), frame));
        row->addLayout(names, 1);
        auto* pair = button(tr("Pair"), QStringLiteral("syncPair"), frame);
        connect(pair, &QPushButton::clicked, this, [this, device] {
            startPairing(device.address, device.port, device.name, device.icon);
        });
        row->addWidget(pair, 0, Qt::AlignVCenter);
        static_cast<QVBoxLayout*>(frame->layout())->addLayout(row);
        m_devices->addWidget(frame);
    }
}

void SyncView::startPairing(const QString& address, quint16 port, const QString& name, const QString& icon)
{
    if (m_sync->service().isPairing()) {
        return;
    }
    setDeviceIcon(m_pairIcon, icon);
    m_pairTitle->setText(tr("Connecting to “%1”…").arg(name));
    m_pairCode->clear();
    m_pairText->setText(tr("The Sync page must be open on the other device."));
    m_pairSame->hide();
    say({});
    m_pages->setCurrentIndex(1);
    m_sync->service().pair(address, port);
}

void SyncView::pairByAddress()
{
    // Also "name:port" and "[IPv6]:port"
    const auto entered = m_address->text().trimmed();
    if (entered.isEmpty()) {
        return;
    }
    const bool bareIpv6 = entered.count(QLatin1Char(':')) > 1 && !entered.startsWith(QLatin1Char('['));
    const QUrl url(QStringLiteral("sync://") + (bareIpv6 ? QLatin1Char('[') + entered + QLatin1Char(']') : entered));
    if (!url.isValid() || url.host().isEmpty() || !url.path().isEmpty() || !url.userInfo().isEmpty()) {
        say(tr("Enter a name or an IP address."), true);
        return;
    }
    startPairing(url.host(), static_cast<quint16>(url.port(SyncService::DefaultPort)), url.host());
}

void SyncView::next()
{
    if (m_waiting.isEmpty() || m_sync->service().isSyncing() || !m_busyVault.isEmpty()) {
        return;
    }
    m_asking = m_waiting.takeFirst();
    m_sync->refresh(m_asking);
}

void SyncView::startSync()
{
    if (!m_asking.isEmpty() && m_asking != m_busyPeer) {
        m_waiting.append(m_asking); // It is interrupted, so later again
    }
    m_asking.clear();
    // Copies: both are cleared when it ends
    m_sync->sync(QString(m_busyPeer), QString(m_busyVault));
}

void SyncView::say(const QString& content, bool error)
{
    m_message->setText(content);
    m_message->setProperty("error", error);
    m_message->setVisible(!content.isEmpty());
    m_message->style()->unpolish(m_message);
    m_message->style()->polish(m_message);
}

void SyncView::applyStyle()
{
    const auto css = dialogStyle(objectName());
    if (css != styleSheet()) {
        setStyleSheet(css);
    }
}

void SyncView::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyStyle();
    }
}

SyncChangesView::SyncChangesView(const Merger::ChangeList& here, const Merger::ChangeList& there, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("syncChangesView"));
    setWindowTitle(tr("Changes on Both Devices"));
    resize(480, 440);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 6, 20, 18);
    root->setSpacing(10);
    root->addWidget(text(tr("Both copies are merged. If an entry was changed on both devices, the newer version is "
                            "kept and the older one goes to its history."),
                         QStringLiteral("infoText"),
                         this));
    const auto addList = [this, root](const QString& title, const Merger::ChangeList& changes, const QString& name) {
        root->addWidget(text(title, QStringLiteral("sectionHeader"), this));
        QStringList lines;
        for (const auto& change : changes) {
            auto what = change.title().isEmpty() ? change.group() : change.title();
            if (what.isEmpty()) {
                what = change.details();
            }
            const auto line = QStringLiteral("%1: %2").arg(change.typeString(), what);
            if (!lines.contains(line)) {
                lines.append(line);
            }
        }
        auto* list = new QPlainTextEdit(lines.isEmpty() ? tr("Nothing") : lines.join(QLatin1Char('\n')), this);
        list->setObjectName(name);
        list->setReadOnly(true);
        root->addWidget(list, 1);
    };
    addList(tr("Changes for this device"), here, QStringLiteral("syncChangesHere"));
    addList(tr("Changes for the other device"), there, QStringLiteral("syncChangesThere"));
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch();
    auto* cancel = button(tr("Cancel"), QStringLiteral("syncChangesCancel"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancel);
    auto* merge = button(tr("Merge"), QStringLiteral("syncChangesMerge"), this, "primaryAction");
    merge->setDefault(true);
    connect(merge, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(merge);
    root->addLayout(buttons);
    setStyleSheet(dialogStyle(objectName()));
}
