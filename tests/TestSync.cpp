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

#include "core/Database.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "core/Merger.h"
#include "crypto/Crypto.h"
#include "format/KeePass2Reader.h"
#include "keys/CompositeKey.h"
#include "keys/PasswordKey.h"
#include "sync/SyncChannel.h"
#include "sync/SyncDiscovery.h"
#include "sync/SyncService.h"

#include <QBuffer>
#include <QDir>
#include <QSignalSpy>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTemporaryDir>
#include <QTest>

using Outcome = SyncService::Outcome;

namespace
{
    QSharedPointer<CompositeKey> keyOf(const QString& password)
    {
        auto key = QSharedPointer<CompositeKey>::create();
        key->addKey(QSharedPointer<PasswordKey>::create(password));
        return key;
    }

    class Host final : public SyncHost
    {
    public:
        QString password = QStringLiteral("same");
        bool busy = false;
        bool refuses = false;
        std::function<void()> whileMerging;

        QSharedPointer<Database> read(const QByteArray& file) const
        {
            auto db = QSharedPointer<Database>::create();
            QBuffer buffer;
            buffer.setData(file);
            buffer.open(QIODevice::ReadOnly);
            KeePass2Reader reader;
            return reader.readDatabase(&buffer, keyOf(password), db.data()) ? db : QSharedPointer<Database>();
        }
        bool isBusy(const SyncStore::Vault&) const override
        {
            return busy;
        }
        bool canOpen(const SyncStore::Vault&, const QByteArray& file) const override
        {
            return !read(file).isNull();
        }
        MergeResult merge(const SyncStore::Vault& vault, const QByteArray& file, QString* error) override
        {
            const auto other = read(file);
            if (!other) {
                return MergeResult::DifferentKey;
            }
            if (whileMerging) {
                std::exchange(whileMerging, {})();
            }
            if (refuses) {
                return MergeResult::Canceled;
            }
            Database own;
            if (!own.open(vault.path, keyOf(password), error)) {
                return MergeResult::Failed;
            }
            Merger merger(other.data(), &own);
            merger.setForcedMergeMode(Group::Synchronize);
            merger.merge();
            return own.save(Database::Atomic, {}, error) ? MergeResult::Merged : MergeResult::Failed;
        }
    };

    struct Device
    {
        QTemporaryDir dir;
        SyncStore store;
        Host host;
        SyncService service;
        QString vault;

        explicit Device(const QString& name)
            : store(dir.filePath(QStringLiteral("sync")))
            , service(&store, &host)
            , vault(dir.filePath(QStringLiteral("Shared.kdbx")))
        {
            store.setDeviceName(name);
        }
        QString hash() const
        {
            QByteArray data;
            SyncStore::readFile(vault, &data, nullptr);
            return SyncStore::sha256(data);
        }
        void change(const std::function<void(Database&)>& edit) const
        {
            Database db;
            QString error;
            QVERIFY2(db.open(vault, keyOf(host.password), &error), qPrintable(error));
            edit(db);
            db.markAsModified();
            QVERIFY2(db.save(Database::Atomic, {}, &error), qPrintable(error));
        }
        QStringList titles() const
        {
            Database db;
            QStringList result;
            if (db.open(vault, keyOf(host.password), nullptr)) {
                for (const auto* entry : db.rootGroup()->entriesRecursive()) {
                    result.append(entry->title());
                }
            }
            result.sort();
            return result;
        }
        int backups() const
        {
            return static_cast<int>(QDir(store.backupDirectory()).entryList(QDir::Files).size());
        }
    };

    void addEntry(Database& db, const QString& title)
    {
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(title);
        entry->setGroup(db.rootGroup());
    }
} // namespace

class TestSync : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void testCodesOfTheProtocol();
    void testIdentityStays();
    void testPairing();
    void testPairingNeedsBothPeople();
    void testPairingOnlyWhileAllowed();
    void testPairingPausesAfterFailures();
    void testStrangerGetsNothing();
    void testDamagedMessages_data();
    void testDamagedMessages();
    void testOtherDeviceAtTheAddress();
    void testNewerThere();
    void testNewerHere();
    void testChangedOnBoth();
    void testDeletionReachesTheOtherDevice();
    void testFileChangesWhileMerging();
    void testBothStartAtOnce();
    void testConnectionLostHalfway();
    void testRefusals();
    void testOldBackupsGo();
    void testDiscovery();

private:
    void pairThem();
    Outcome syncNow(Device& from, Device& to, QString* error = nullptr);

    std::unique_ptr<Device> m_a;
    std::unique_ptr<Device> m_b;
    QString m_vaultId;
};

void TestSync::initTestCase()
{
    QVERIFY(Crypto::init());
    qRegisterMetaType<SyncService::Outcome>();
}

void TestSync::init()
{
    m_a = std::make_unique<Device>(QStringLiteral("Laptop"));
    m_b = std::make_unique<Device>(QStringLiteral("Mac"));
    Database db;
    QVERIFY(db.setKey(keyOf(QStringLiteral("same"))));
    addEntry(db, QStringLiteral("First"));
    QString error;
    QVERIFY2(db.saveAs(m_a->vault, Database::Atomic, {}, &error), qPrintable(error));
    QVERIFY(QFile::copy(m_a->vault, m_b->vault));
    m_vaultId = db.rootGroup()->uuid().toString(QUuid::WithoutBraces);
    for (auto* device : {m_a.get(), m_b.get()}) {
        device->store.saveVault({device->vault, m_vaultId, QStringLiteral("Shared"), SyncStore::Mode::Internal});
        QVERIFY2(device->service.listen(0, &error), qPrintable(error));
    }
}

void TestSync::cleanup()
{
    m_a.reset();
    m_b.reset();
}

void TestSync::pairThem()
{
    m_b->service.setPairingAllowed(true);
    QSignalSpy codeA(&m_a->service, &SyncService::pairingCodeReady);
    QSignalSpy codeB(&m_b->service, &SyncService::pairingCodeReady);
    QSignalSpy doneA(&m_a->service, &SyncService::pairingFinished);
    QSignalSpy doneB(&m_b->service, &SyncService::pairingFinished);
    m_a->service.pair(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_COMPARE(codeA.count(), 1);
    QTRY_COMPARE(codeB.count(), 1);
    QCOMPARE(codeA.at(0).at(0).toString(), codeB.at(0).at(0).toString());
    QCOMPARE(codeA.at(0).at(1).toString(), QStringLiteral("Mac"));
    QCOMPARE(codeB.at(0).at(1).toString(), QStringLiteral("Laptop"));
    m_a->service.confirmPairing(true);
    QTest::qWait(50);
    QVERIFY(m_a->store.peers().isEmpty() && m_b->store.peers().isEmpty());
    m_b->service.confirmPairing(true);
    QTRY_COMPARE(doneA.count(), 1);
    QTRY_COMPARE(doneB.count(), 1);
    QCOMPARE(doneA.at(0).at(1).toString(), QString());
    QCOMPARE(doneB.at(0).at(1).toString(), QString());
    QVERIFY(m_a->store.peer(m_b->store.fingerprint()));
    QVERIFY(m_b->store.peer(m_a->store.fingerprint()));
}

Outcome TestSync::syncNow(Device& from, Device& to, QString* error)
{
    QSignalSpy finished(&from.service, &SyncService::syncFinished);
    from.service.sync(to.store.fingerprint(), m_vaultId);
    if (finished.isEmpty() && !finished.wait(15000)) {
        return Outcome::Failed;
    }
    if (error) {
        *error = finished.at(0).at(3).toString();
    }
    return finished.at(0).at(2).value<Outcome>();
}

void TestSync::testCodesOfTheProtocol()
{
    // The same values as in the description, for the other app
    QCOMPARE(SyncService::pairingCommit(QByteArray(32, 0x33)),
             QStringLiteral("b92e95dc243cad0ef6440af2eb676e93c5fa08d80425735df6b6b62d74c700c6"));
    QCOMPARE(SyncService::pairingCode(
                 QByteArray(32, 0x11), QByteArray(32, 0x22), QByteArray(32, 0x33), QByteArray(32, 0x44)),
             QStringLiteral("848 518"));

    using State = SyncService::State;
    const auto a = QStringLiteral("a");
    const auto b = QStringLiteral("b");
    QCOMPARE(SyncService::compare(a, a, {}), State::UpToDate);
    QCOMPARE(SyncService::compare(a, b, a), State::NewerThere);
    QCOMPARE(SyncService::compare(a, b, b), State::NewerHere);
    QCOMPARE(SyncService::compare(a, b, {}), State::ChangedOnBoth);
    QCOMPARE(SyncService::compare(a, b, QStringLiteral("c")), State::ChangedOnBoth);
}

void TestSync::testIdentityStays()
{
    const auto id = m_a->store.fingerprint();
    QCOMPARE(id.size(), 64);
    QVERIFY(id != m_b->store.fingerprint());
    const auto directory = m_a->dir.filePath(QStringLiteral("sync"));
    SyncStore again(directory);
    QVERIFY(again.prepareIdentity(nullptr));
    QCOMPARE(again.fingerprint(), id);
    for (const auto& name : {"/device.key", "/sync.json"}) {
        QCOMPARE(QFile::permissions(directory + QLatin1String(name)) & (QFile::ReadGroup | QFile::ReadOther),
                 QFile::Permissions());
    }
}

void TestSync::testPairing()
{
    pairThem();
    const SyncStore again(m_a->dir.filePath(QStringLiteral("sync")));
    QVERIFY(again.peer(m_b->store.fingerprint()));
    m_a->store.removePeer(m_b->store.fingerprint());
    QVERIFY(m_a->store.peers().isEmpty());
}

void TestSync::testPairingNeedsBothPeople()
{
    m_b->service.setPairingAllowed(true);
    QSignalSpy codeB(&m_b->service, &SyncService::pairingCodeReady);
    QSignalSpy doneA(&m_a->service, &SyncService::pairingFinished);
    m_a->service.pair(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_COMPARE(codeB.count(), 1);
    m_a->service.confirmPairing(true);
    m_b->service.confirmPairing(false);
    QTRY_COMPARE(doneA.count(), 1);
    QVERIFY(!doneA.at(0).at(1).toString().isEmpty());
    QVERIFY(m_a->store.peers().isEmpty() && m_b->store.peers().isEmpty());
}

void TestSync::testPairingOnlyWhileAllowed()
{
    QSignalSpy codeB(&m_b->service, &SyncService::pairingCodeReady);
    QSignalSpy doneA(&m_a->service, &SyncService::pairingFinished);
    m_a->service.pair(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_COMPARE(doneA.count(), 1);
    QVERIFY(!doneA.at(0).at(1).toString().isEmpty());
    QCOMPARE(codeB.count(), 0);
}

void TestSync::testPairingPausesAfterFailures()
{
    m_b->service.setPairingAllowed(true);
    QSignalSpy codeB(&m_b->service, &SyncService::pairingCodeReady);
    QSignalSpy doneA(&m_a->service, &SyncService::pairingFinished);
    for (int i = 1; i <= 3; ++i) {
        m_a->service.pair(QStringLiteral("127.0.0.1"), m_b->service.port());
        QTRY_COMPARE(codeB.count(), i);
        m_b->service.confirmPairing(false);
        QTRY_COMPARE(doneA.count(), i);
    }
    m_a->service.pair(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_COMPARE(doneA.count(), 4);
    QCOMPARE(codeB.count(), 3);
}

void TestSync::testStrangerGetsNothing()
{
    // Knows the vault and the address, but only one side paired
    m_a->store.savePeer(
        {m_b->store.fingerprint(), QStringLiteral("Mac"), QStringLiteral("127.0.0.1"), m_b->service.port()});
    const auto before = m_b->hash();
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Intruder")); });
    QString error;
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    QVERIFY(!error.isEmpty());
    QCOMPARE(m_b->hash(), before);
}

void TestSync::testDamagedMessages_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("too long") << QByteArray::fromHex("7fffffff");
    QTest::newRow("empty") << QByteArray::fromHex("00000000");
    QTest::newRow("no JSON") << QByteArray::fromHex("00000004") + "abcd";
    QTest::newRow("no type") << QByteArray::fromHex("00000002") + "{}";
    const QByteArray file = R"({"type":"put","size":99999999999})";
    QTest::newRow("file of a stranger") << QByteArray::fromHex("000000") + static_cast<char>(file.size()) + file;
    QTest::newRow("no hello") << QByteArray::fromHex("0000000f") + R"({"type":"list"})";
}

void TestSync::testDamagedMessages()
{
    QFETCH(QByteArray, bytes);
    QSslSocket socket;
    socket.setSslConfiguration(SyncChannel::configuration(m_a->store.certificate(), m_a->store.privateKey()));
    QSignalSpy gone(&socket, &QSslSocket::disconnected);
    socket.connectToHostEncrypted(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_VERIFY(socket.isEncrypted());
    socket.write(bytes);
    QTRY_COMPARE(gone.count(), 1);
    // It still answers others
    pairThem();
}

void TestSync::testOtherDeviceAtTheAddress()
{
    pairThem();
    Device other(QStringLiteral("Other"));
    QVERIFY(other.service.listen(0, nullptr));
    auto peer = *m_a->store.peer(m_b->store.fingerprint());
    peer.port = other.service.port();
    m_a->store.savePeer(peer);
    QString error;
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    QVERIFY(!error.isEmpty());
}

void TestSync::testNewerThere()
{
    pairThem();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
    m_b->change([](Database& db) { addEntry(db, QStringLiteral("From the Mac")); });
    QSignalSpy replaced(&m_a->service, &SyncService::vaultReplaced);
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Received);
    QCOMPARE(replaced.count(), 1);
    QCOMPARE(m_a->hash(), m_b->hash());
    QCOMPARE(m_a->titles(), (QStringList{QStringLiteral("First"), QStringLiteral("From the Mac")}));
    QCOMPARE(m_a->backups(), 1);
    // The other one knows it too
    QCOMPARE(m_b->store.base(m_a->store.fingerprint(), m_vaultId), m_b->hash());
    QCOMPARE(syncNow(*m_b, *m_a), Outcome::AlreadyEqual);
}

void TestSync::testNewerHere()
{
    pairThem();
    // Looking is enough to know that both are equal
    m_a->service.refresh(m_b->store.fingerprint());
    QTRY_VERIFY(!m_a->service.isSyncing());
    QCOMPARE(m_a->store.base(m_b->store.fingerprint(), m_vaultId), m_a->hash());
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("From the laptop")); });
    const auto mine = m_a->hash();
    QSignalSpy replaced(&m_b->service, &SyncService::vaultReplaced);
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Sent);
    QCOMPARE(replaced.count(), 1);
    QCOMPARE(m_a->hash(), mine);
    QCOMPARE(m_b->hash(), mine);
    QCOMPARE(m_b->backups(), 1);
}

void TestSync::testChangedOnBoth()
{
    pairThem();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Laptop")); });
    m_b->change([](Database& db) { addEntry(db, QStringLiteral("Mac")); });

    m_a->host.refuses = true;
    const auto before = m_a->hash();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Canceled);
    QCOMPARE(m_a->hash(), before);

    m_a->host.refuses = false;
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Merged);
    QCOMPARE(m_a->hash(), m_b->hash());
    QCOMPARE(m_b->titles(), (QStringList{QStringLiteral("First"), QStringLiteral("Laptop"), QStringLiteral("Mac")}));
    QCOMPARE(syncNow(*m_b, *m_a), Outcome::AlreadyEqual);
}

void TestSync::testDeletionReachesTheOtherDevice()
{
    pairThem();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
    QTest::qWait(1100); // The file counts in whole seconds
    m_b->change([](Database& db) { delete db.rootGroup()->findEntryByPath(QStringLiteral("/First")); });
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Laptop")); });
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Merged);
    QCOMPARE(m_a->titles(), QStringList{QStringLiteral("Laptop")});
    QCOMPARE(m_b->titles(), QStringList{QStringLiteral("Laptop")});
}

void TestSync::testFileChangesWhileMerging()
{
    pairThem();
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Laptop")); });
    m_b->change([](Database& db) { addEntry(db, QStringLiteral("Mac")); });
    // Nothing of it may be lost, and the other device does not have to wait
    m_a->host.whileMerging = [this] { m_b->change([](Database& db) { addEntry(db, QStringLiteral("Late")); }); };
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::Merged);
    QCOMPARE(m_a->hash(), m_b->hash());
    QCOMPARE(m_b->titles(),
             (QStringList{
                 QStringLiteral("First"), QStringLiteral("Laptop"), QStringLiteral("Late"), QStringLiteral("Mac")}));
}

void TestSync::testBothStartAtOnce()
{
    pairThem();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Laptop")); });
    m_b->change([](Database& db) { addEntry(db, QStringLiteral("Mac")); });
    QSignalSpy doneA(&m_a->service, &SyncService::syncFinished);
    QSignalSpy doneB(&m_b->service, &SyncService::syncFinished);
    m_a->service.sync(m_b->store.fingerprint(), m_vaultId);
    m_b->service.sync(m_a->store.fingerprint(), m_vaultId);
    QTRY_VERIFY_WITH_TIMEOUT(doneA.count() == 1 && doneB.count() == 1, 20000);
    // One of them may have to give up, but nothing is lost and the next time settles it
    QVERIFY(syncNow(*m_a, *m_b) != Outcome::Failed);
    QCOMPARE(m_a->hash(), m_b->hash());
    const QStringList all{QStringLiteral("First"), QStringLiteral("Laptop"), QStringLiteral("Mac")};
    QCOMPARE(m_a->titles(), all);
}

void TestSync::testConnectionLostHalfway()
{
    pairThem();
    const auto before = m_b->hash();
    // A paired device whose connection ends in the middle of the file
    QSslSocket socket;
    socket.setSslConfiguration(SyncChannel::configuration(m_a->store.certificate(), m_a->store.privateKey()));
    socket.connectToHostEncrypted(QStringLiteral("127.0.0.1"), m_b->service.port());
    QTRY_VERIFY(socket.isEncrypted());
    const auto send = [&socket](const QByteArray& json) {
        socket.write(QByteArray::fromHex(QByteArray::number(json.size(), 16).rightJustified(8, '0')) + json);
    };
    send(R"({"type":"hello","versions":[1],"name":"Laptop"})");
    QTRY_VERIFY(socket.bytesAvailable() > 0);
    QByteArray file;
    QVERIFY(SyncStore::readFile(m_a->vault, &file, nullptr));
    send(R"({"type":"put","id":")" + m_vaultId.toLatin1() + R"(","expected":")" + before.toLatin1() + R"(","sha256":")"
         + SyncStore::sha256(file).toLatin1() + R"(","size":)" + QByteArray::number(file.size()) + "}");
    socket.write(file.left(file.size() / 2));
    QTRY_COMPARE(socket.bytesToWrite() + socket.encryptedBytesToWrite(), 0);
    socket.abort();
    QTest::qWait(200);
    QCOMPARE(m_b->hash(), before);
    QCOMPARE(m_b->backups(), 0);
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
}

void TestSync::testRefusals()
{
    pairThem();
    QCOMPARE(syncNow(*m_a, *m_b), Outcome::AlreadyEqual);
    m_a->change([](Database& db) { addEntry(db, QStringLiteral("Laptop")); });
    const auto before = m_b->hash();
    QString error;

    m_b->host.busy = true;
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    QVERIFY(!error.isEmpty());
    m_b->host.busy = false;

    m_a->host.busy = true;
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    m_a->host.busy = false;

    // Another master password is never written over the one that is known there
    m_a->change([](Database& db) { QVERIFY(db.setKey(keyOf(QStringLiteral("other")))); });
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    QCOMPARE(m_b->hash(), before);

    // External and Off are not offered to anyone
    m_b->store.saveVault({m_b->vault, m_vaultId, QStringLiteral("Shared"), SyncStore::Mode::External});
    QSignalSpy answered(&m_a->service, &SyncService::peerAnswered);
    m_a->service.refresh(m_b->store.fingerprint());
    QTRY_COMPARE(answered.count(), 1);
    QVERIFY(answered.at(0).at(1).value<QList<SyncService::RemoteVault>>().isEmpty());
    QTRY_VERIFY(!m_a->service.isSyncing());
    QCOMPARE(syncNow(*m_a, *m_b, &error), Outcome::Failed);
    QCOMPARE(m_b->hash(), before);
}

void TestSync::testOldBackupsGo()
{
    const SyncStore::Vault vault{m_a->vault, m_vaultId, QStringLiteral("Shared"), SyncStore::Mode::Internal};
    for (int i = 0; i < 13; ++i) {
        QVERIFY(m_a->store.backUp(vault, QByteArray::number(i), nullptr));
        QTest::qWait(3);
    }
    QCOMPARE(m_a->backups(), 10);
    // Not the expected file: it stays as it is
    const auto before = m_a->hash();
    QVERIFY(!m_a->store.replaceFile(vault, QByteArrayLiteral("new"), QStringLiteral("something else"), nullptr));
    QCOMPARE(m_a->hash(), before);
}

void TestSync::testDiscovery()
{
    if (!qEnvironmentVariableIsSet("KEECRAFT_TEST_DISCOVERY")) {
        QSKIP("Announces something in the real network, so only if KEECRAFT_TEST_DISCOVERY is set");
    }
    SyncDiscovery one;
    SyncDiscovery two;
    QVERIFY(one.start() && two.start());
    const auto idOne = m_a->store.fingerprint();
    const auto idTwo = m_b->store.fingerprint();
    // The same name twice, as with two computers called "laptop"
    QVERIFY(one.announce(QStringLiteral("KeeCraft Test"), idOne, m_a->service.port()));
    QVERIFY(two.announce(QStringLiteral("KeeCraft Test"), idTwo, m_b->service.port()));
    const auto find = [&one](const QString& id) {
        for (const auto& device : one.devices()) {
            if (id.startsWith(device.idStart)) {
                return device;
            }
        }
        return SyncDiscovery::Device();
    };
    QTRY_VERIFY_WITH_TIMEOUT(find(idTwo).port == m_b->service.port(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(find(idOne).port == m_a->service.port(), 10000);

    // It can be reached at the address that was found
    m_b->service.setPairingAllowed(true);
    QSignalSpy code(&m_b->service, &SyncService::pairingCodeReady);
    m_a->service.pair(find(idTwo).address, find(idTwo).port);
    QTRY_COMPARE(code.count(), 1);

    two.stopAnnouncing();
    QTRY_VERIFY_WITH_TIMEOUT(find(idTwo).port == 0, 10000);
}

QTEST_GUILESS_MAIN(TestSync)
#include "TestSync.moc"
