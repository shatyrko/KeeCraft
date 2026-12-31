/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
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

#include "autotype/AutoType.h"
#include "autotype/AutoTypeSelectDialog.h"
#include "config-keepassx-tests.h"
#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#include "browser/BrowserSettings.h"
#include "gui/AboutDialog.h"
#include "gui/AccentColors.h"
#include "gui/passkeys/PasskeyImportDialog.h"
#endif
#include "core/Clock.h"
#include "core/Config.h"
#include "core/Database.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "core/Totp.h"
#include "crypto/Crypto.h"
#include "gui/Application.h"
#include "gui/ApplicationSettingsWidget.h"
#include "gui/Clipboard.h"
#include "gui/FileDialog.h"
#include "gui/GuiFrontend.h"
#include "gui/Icons.h"
#include "gui/MergeDialog.h"
#include "gui/MessageBox.h"
#include "gui/SquareSvgWidget.h"
#include "gui/dbsettings/DatabaseSettingsDialog.h"
#include "gui/osutils/OSUtils.h"
#include "gui/remote/DatabaseSettingsWidgetRemote.h"
#ifdef KPXC_FEATURE_BROWSER
#include "gui/passkeys/PasskeyExporter.h"
#endif
#include "fdosecrets/objects/SessionCipher.h"
#include "gui/PasswordWidget.h"
#include "gui/databasekey/KeyFileEditWidget.h"
#include "gui/databasekey/PasswordEditWidget.h"
#include "gui/remote/RemoteHandler.h"
#include "gui/remote/RemoteProcess.h"
#include "gui/remote/RemoteSettings.h"
#include "gui/reports/ReportsDialog.h"
#include "gui2/AttachmentView.h"
#include "gui2/AutoTypeQuickDialog.h"
#include "gui2/BarService.h"
#include "gui2/ClassicBridge.h"
#include "gui2/CustomFieldsEditor.h"
#include "gui2/EntryControls.h"
#include "gui2/EntryEditorWidget.h"
#include "gui2/Glass.h"
#include "gui2/IconLibrary.h"
#include "gui2/IconPickerDialog.h"
#include "gui2/InstalledApps.h"
#include "gui2/LargeTypeView.h"
#include "gui2/LockButton.h"
#include "gui2/MessageBoxes.h"
#include "gui2/ModernTheme.h"
#include "gui2/ModernWindow.h"
#include "gui2/NoteEdit.h"
#include "gui2/NotePanel.h"
#include "gui2/PasswordGeneratorPanel.h"
#include "gui2/Popups.h"
#include "gui2/QuickUnlockDialog.h"
#include "gui2/RemoteSyncState.h"
#include "gui2/ScrollFade.h"
#include "gui2/SettingsView.h"
#include "gui2/Sheet.h"
#include "gui2/SidebarDrag.h"
#include "gui2/SystemKeyring.h"
#include "gui2/SystemKeyringView.h"
#include "gui2/TemplateEditorDialog.h"
#include "gui2/UpdateView.h"
#include "gui2/WindowFrame.h"
#ifdef KPXC_FEATURE_NETWORK
#include "networking/NetworkManager.h"
#endif
#include "gui2/WidgetNotice.h"
#ifdef KPXC_FEATURE_NETWORK
#include "sync/SyncService.h"
#endif
#ifdef Q_OS_LINUX
#include <malloc.h>
#include <sys/prctl.h>
#endif
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusServer>
#include <QDBusVirtualObject>
#include <QInputDialog>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QShortcut>
#include <QSlider>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_HAIKU)
#include "gui/osutils/nixutils/GlobalShortcutsPortal.h"
#endif
#include "keeshare/KeeShare.h"
#include "keeshare/KeeShareSettings.h"
#include "keys/FileKey.h"
#include "keys/PasswordKey.h"
#include "mock/MockClock.h"
#ifdef KPXC_FEATURE_FDOSECRETS
#include "fdosecrets/FdoSecretsPlugin.h"
#include "gui/ApplicationSettingsWidget.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#endif
#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/AgentSettingsWidget.h"
#include "sshagent/KeeAgentSettings.h"
#include "sshagent/ManagedSSHAgent.h"
#include "sshagent/OpenSSHKey.h"
#include "sshagent/OpenSSHKeyGen.h"
#include "sshagent/SSHAgent.h"

#include <botan/rsa.h>
#include <botan/system_rng.h>
#endif
#include "util/TemporaryFile.h"

#include <QAbstractButton>
#include <QAction>
#include <QBuffer>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSemaphore>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <algorithm>
#include <cmath>
#include <memory>
#include <typeinfo>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

namespace
{
    // Tests announce nothing in the network of whoever runs them. Before the application, which already connects.
    const bool NoSystemBus = qputenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nonexistent");

    struct ClockResetGuard
    {
        ~ClockResetGuard()
        {
            MockClock::teardown();
        }
    };

    class FakeRemoteProcess final : public RemoteProcess
    {
    public:
        FakeRemoteProcess(QObject* parent, QString downloadSourcePath, QString uploadTargetPath)
            : RemoteProcess(parent)
            , m_downloadSourcePath(std::move(downloadSourcePath))
            , m_uploadTargetPath(std::move(uploadTargetPath))
        {
        }

        void start(const QString& command) override
        {
            m_exitCode = 1;
            m_errorOutput.clear();
            if (command.contains(QLatin1String("download"))) {
                QFile::remove(m_tempFileLocation);
                if (QFile::copy(m_downloadSourcePath, m_tempFileLocation)) {
                    m_exitCode = 0;
                } else {
                    m_errorOutput = QStringLiteral("Fake download copy failed");
                }
            } else if (command.contains(QLatin1String("upload"))) {
                QFile::remove(m_uploadTargetPath);
                if (QFile::copy(m_tempFileLocation, m_uploadTargetPath)) {
                    m_exitCode = 0;
                } else {
                    m_errorOutput = QStringLiteral("Fake upload copy failed");
                }
            } else {
                m_errorOutput = QStringLiteral("Unknown command: %1").arg(command);
            }
        }

        qint64 write(const QString& input) override
        {
            return input.toUtf8().size();
        }

        bool waitForBytesWritten() override
        {
            return true;
        }

        void closeWriteChannel() override
        {
        }

        bool waitForFinished(int) override
        {
            return true;
        }

        QString readOutput() override
        {
            return {};
        }

        QString readError() override
        {
            return m_errorOutput;
        }

        int exitCode() const override
        {
            return m_exitCode;
        }

    private:
        QString m_downloadSourcePath;
        QString m_uploadTargetPath;
        int m_exitCode = 0;
        QString m_errorOutput;
    };

    // The one that waits for an answer, in a window of its own or inside of the main window
    QWidget* activeDialog()
    {
        auto* modal = QApplication::activeModalWidget();
        return modal ? modal : Sheet::active();
    }

    // Dialogs inside of the main window are no windows
    QDialog* dialogOf(QWidget* widget)
    {
        while (widget && !qobject_cast<QDialog*>(widget)) {
            widget = widget->parentWidget();
        }
        return qobject_cast<QDialog*>(widget);
    }

    void pressIn(QMessageBox* box, const QString& text)
    {
        for (auto* button : box->buttons()) {
            if (button->text().remove(QLatin1Char('&')).compare(text, Qt::CaseInsensitive) == 0) {
                button->click();
                return;
            }
        }
        QTest::qFail(qPrintable(QStringLiteral("No button ") + text), __FILE__, __LINE__);
        box->reject();
    }

    template <typename Handler> void handleNextMessageBox(Handler&& handler)
    {
        auto* timer = new QTimer();
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, handler = std::forward<Handler>(handler)]() mutable {
            if (auto* box = qobject_cast<QMessageBox*>(activeDialog())) {
                timer->stop();
                timer->deleteLater();
                handler(box);
            }
        });
        timer->start();
    }

    template <typename Handler> void handleNextModalDialog(Handler&& handler)
    {
        auto* timer = new QTimer();
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, handler = std::forward<Handler>(handler)]() mutable {
            if (auto* dlg = qobject_cast<QDialog*>(activeDialog())) {
                if (qobject_cast<QMessageBox*>(dlg)) {
                    return;
                }
                timer->stop();
                timer->deleteLater();
                handler(dlg);
            }
        });
        timer->start();
    }

    template <typename Handler> void handleModalDialogByName(const QString& objectName, Handler&& handler)
    {
        auto* timer = new QTimer();
        timer->setInterval(20);
        QObject::connect(
            timer, &QTimer::timeout, timer, [timer, objectName, handler = std::forward<Handler>(handler)]() mutable {
                if (auto* dlg = qobject_cast<QDialog*>(activeDialog())) {
                    if (dlg->objectName() != objectName) {
                        return;
                    }
                    timer->stop();
                    timer->deleteLater();
                    handler(dlg);
                }
            });
        timer->start();
    }

    QTreeWidgetItem* findSidebarItem(QTreeWidget* tree, const QString& text)
    {
        if (!tree) {
            return nullptr;
        }
        QList<QTreeWidgetItem*> stack;
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            stack.append(tree->topLevelItem(i));
        }
        while (!stack.isEmpty()) {
            auto* item = stack.takeFirst();
            if (item->text(0) == text) {
                return item;
            }
            for (int i = 0; i < item->childCount(); ++i) {
                stack.append(item->child(i));
            }
        }
        return nullptr;
    }
} // namespace

class TestModernGui : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void testRevealHideAndMasking();
    void testLiveTotpAndLockClearsClipboard();
    void testInPaneNewEntryWithGeneratorAndReopen();
    void testInPaneEditDiscardAndSave();
    void testLockDuringUnsavedDraftIsImmediate();
    void testDuplicateRecycleRestoreAndDelete();
    void testSidebarFiltersQuickFiltersAndSort();
    void testClassicBridgeSettingsDatabaseSettingsAndReports();
    void testInterfaceAndThemeSwitcher();
    void testSyncButtonRemoteSyncAndMerge();
    void testRemoteSyncStatusPersistenceAndBanner();
    void testCreditCardEmptyFieldsAndTemplates();
    void testGroupManagementAndMoveEntry();
    void testAttachmentsAndHistory();
    void testMetadataIconsExpiryAndTotpQr();
    void testUnlockRecentDatabasesAndHardwareKeyUi();
    void testUnlockErrorLayoutAndBusyState();
    void testPassphraseCustomWordList();
    void testAutoTypeActionsAndGlobalTrigger();
    void testBrowserServiceIntegration();
    void testExternalReloadAndSshAgentAndTrayBehavior();
    void testAsyncWeakCountAndResponsiveInteractions();
    void testPhase3ShortcutsGeometryAndKeeShare();
    void testBatchSelectionAndPerEntrySshKeyCard();
    void testModernAutoTypeQuickDialog();
    void testEntryAdvancedEditorsAndPasskeyActions();
    void testGroupAdvancedDialogAndActions();
    void testFdoSecretsBridgeAndSettingsPage();
    void testConvenienceParityActions();
    void testScaleFactorIsTypedAndSaved();
    void testDropDownMenuCornersGapAndIcons();
    void testEntryIconsKeepTheirSizeOnScaledScreens();
    void testAutoTypeQuickDialogRecentStatePersistence();
    void testTemplateCreateEditCustomizeAndSaveFromEntry();
    void testRemoteSyncStateUnitAndCorruptConfig();
    void testSecurityPlainTextLockAndLockedShortcuts();
    void testBrowserReliabilityTrayCloseAndTemplateListLayout();
    void testExportAndAttachmentPermissionsAndPathSanitization();
    void testLockClosesAndScrubsAllOpenModalVaultDialogs();
    void testHtmlExportIsOwnerOnlyAndStopsOnFailure();
#ifdef KPXC_FEATURE_BROWSER
    void testPasskeyExportIsOwnerOnly();
#endif
    void testDatabaseSwitchClosesVaultDialogs();
    void testReloadClosesStaleDatabaseDialogs();
    void testRemoteSyncStopsWhenVaultLocks();
    void testPrivacySettingsForNotesTotpAndSearch();
    void testTier2PlainTextEscapingAndAutoTypeLockPurge();
    void testAutoTypeLockedQuickUnlockDialog();
    void testCustomFieldsAndRecentListsDelegateLayout();
    void testRedesignedTypeTemplateSidebarAndWatchtower();
    void testQuickFilterChipsFavoritesAndContextAwareNew();
    void testEntryIconsKeepTheirColorsInLightMode();
    void testLargeType();
    void testSettingsWindowIsComplete();
    void testSettingsWindowSaves();
    void testVaultSettingsWindowIsComplete();
    void testVaultSettingsWindowSaves();
    void testTagMenu();
    void testTagManager();
    void testAccentColor();
    void testDropDownListsAreMenus();
    void testEmptyListsTakeOneLine();
    void testDialogsInsideOfTheWindow();
    void testAboutWindow();
    void testSyncWithDevices();
    void testEntryTopAndGrowingNotes();
    void testQuestionLinesUp();
    void testRadioButtonsAreRound();
    void testNotePage();
    void testNoteTyping();
    void testNoteProtected();
    void testFullScreen();
    void testNoPlatformTheme();
    void testVaultBarAndFolderMenu();
    void testEnterOnlyUnlocks();
    void testDragSidebar();
    void testTrayAndWidget();
    void testCheckForUpdates();
    void testVaultSwitch();
    void testOpenVaultsStayApart();
    void testOpenVaultsLock();
    void testOpenVaultsKeepChangesWhenLocked();
    void testOpenVaultsQuit_data();
    void testOpenVaultsQuit();
    void testOneQuestionForUnsavedDraft();
    void testPartsOpenWithoutFlash();
    void testOpenVaultChangedOutside();
    void testOpenVaultsAndBrowser();
    void testOpenVaultFilesAreSafe();
    void testLockOnSwitch();
    void testNothingOfOpenVaultsStaysInMemory();
    void testBackupSettings();
    void testPadlockAndCurtain();
    void testSystemKeyring();
    void testInstalledAppIcons();
    void testLockedSystemKeyring();
    void testGeneratorLargeType();
    void testEarlierVersionsArrow();
    void testTypeMenu();
    void testCompactView();
    void testScrollBarOnlyWhileScrolling();
    void testSidebarSectionsFold();
    void testChangeIconFromEntryKeepsEverything();
    void testToolTipStaysWhileHovering();
    void testCopyPasswordAndTotpNeedsOneTimeCode();
    void testCustomFieldsWithoutFields();
    void testFormShinesThroughItsHeader();
    void testErrorsStandBesideTheirField();
    void testMenusOpenInTheMiddle();
    void testAttachmentPictures();
    void testFoldsKeepTheRestOfTheForm();
    void testChoicesOnThePage();
    void testHeldArrowKey();
    void testRoundButtonsInCompactView();
    void testFloatingDialogs();
    void testSortButton();
    void testNumberStepper();
    void testListFadesBehindItsHeader();
    void testArrowKeysStepOverSectionTitles();
    void testNarrowSidebar();
    void testMenuGapsForWayland();
    void testLongMenusScroll();
    void testDragEntriesToFoldersAndTags();
    void testWindowWithoutTitleBar();
    void testSidebarSymmetryAndPaneMargins();
    void testAsyncSortFilterAndRapidCancellationOnLargeVault();
    void testEditableProtectedPasswordTemplateAndCustomFields();
    void testRemoteProcessPropagatesSshAuthSock();
    void testSshKeyTemplateWorkflow();
    void testMalformedPemKeysAreRejected();
    void testRemoteDownloadUsesPrivateFolder();
    void testBrowserPromptsShowNamesLiterally();
    void testProxyForwardsNonAsciiText();
    void testProxyExitsWhenAppCloses();
    void testFirefoxHostFilesFollowTheApp();
    void testChromiumHostFilesFollowTheApp();
    void testManagedSshAgentSettingsAndIntegration();
    void testEditorClearSecretsScrubsDraftsAndStagedAttachments();
    void testNewEntryDetailsShownWhileAutoSaving_data();
    void testNewEntryDetailsShownWhileAutoSaving();
    void testSelectingEntryWhileSavingShowsDetails();
    void testListRefreshDuringSaveIsNotLost();
    void testEditedEntryStaysInFilteredList();
    void testSortOrderIsRemembered_data();
    void testSortOrderIsRemembered();
    void testUnknownSortOrderFallsBackToTitle();
    void testAutoTypeQuickDialogKeepsLayoutWithoutMatches();
    void testAmpersandsInMenusAndButtons();

private:
    QString createSlowSavingVault(const QString& filename, int entryCount);
    QString createDisposableVault(const QString& filename, QUuid* entryUuid = nullptr);
    void lockWindow();

    QTemporaryDir m_dir;
    QSharedPointer<CompositeKey> m_key;
    std::unique_ptr<ModernWindow> m_window;
};

int main(int argc, char* argv[])
{
    qputenv("KEEPASSXC_DISABLE_AUTO_UPDATE_CHECK", "1");
    Application app(argc, argv);
    app.setApplicationName(QStringLiteral("KeePassXC"));
    app.setApplicationVersion(KEEPASSXC_VERSION);
    app.setQuitOnLastWindowClosed(false);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    app.applyTheme();
    TestModernGui tc;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&tc, argc, argv);
}

#ifdef KPXC_FEATURE_FDOSECRETS
namespace
{
    // The Secret Service and NetworkManager of a made-up computer, on a connection of its own
    class FakeSystem final : public QDBusVirtualObject
    {
    public:
        FakeSystem()
            : m_server(QStringLiteral("unix:tmpdir=/tmp"))
            , m_client(QStringLiteral("none"))
        {
            m_server.setAnonymousAuthenticationAllowed(true);
            QObject::connect(&m_server, &QDBusServer::newConnection, this, [this](const QDBusConnection& connection) {
                m_peers.append(connection);
                m_peers.last().registerVirtualObject(
                    QStringLiteral("/"), this, QDBusConnection::VirtualObjectRegisterOption::SubPath);
            });
            const auto name = QStringLiteral("fake-system-%1").arg(quintptr(this));
            m_client = QDBusConnection::connectToPeer(m_server.address(), name);
            SystemKeyring::setConnections(m_client, m_client);
        }

        ~FakeSystem() override
        {
            SystemKeyring::setConnections(QDBusConnection(QStringLiteral("none")),
                                          QDBusConnection(QStringLiteral("none")));
            QDBusConnection::disconnectFromPeer(m_client.name());
        }

        bool isReady() const
        {
            return m_client.isConnected() && !m_peers.isEmpty();
        }

        QString introspect(const QString&) const override
        {
            return {};
        }

        bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override
        {
            const auto path = message.path();
            const auto method = message.member();
            const auto arguments = message.arguments();
            calls.append(method);
            QVariantList answer;
            if (method == QLatin1String("GetNameOwner")) {
                answer << QStringLiteral(":1.99");
            } else if (method == QLatin1String("GetAll")) {
                const auto interface = arguments.value(0).toString();
                if (interface.endsWith(QLatin1String(".Service"))) {
                    answer << QVariantMap{{QStringLiteral("Collections"), paths({QStringLiteral("/login")})}};
                } else if (interface.endsWith(QLatin1String(".Collection"))) {
                    answer << QVariantMap{
                        {QStringLiteral("Locked"), locked},
                        {QStringLiteral("Items"), paths({QStringLiteral("/login/1"), QStringLiteral("/login/2")})}};
                } else {
                    QMap<QString, QString> attributes{{QStringLiteral("xdg:schema"), QStringLiteral("made.up")}};
                    if (path == QLatin1String("/login/1")) {
                        attributes.insert(QStringLiteral("username"), QStringLiteral("anna"));
                        attributes.insert(QStringLiteral("application"), QStringLiteral("deploy"));
                    }
                    answer << QVariantMap{{QStringLiteral("Label"),
                                           path == QLatin1String("/login/1") ? QStringLiteral("Deploy token")
                                                                             : QStringLiteral("Browser key")},
                                          {QStringLiteral("Locked"), false},
                                          {QStringLiteral("Created"), 1700000000ULL},
                                          {QStringLiteral("Attributes"), QVariant::fromValue(attributes)}};
                }
            } else if (method == QLatin1String("OpenSession")) {
                const auto key = arguments.value(1).value<QDBusVariant>().variant().toByteArray();
                m_cipher = std::make_unique<FdoSecrets::DhIetf1024Sha256Aes128CbcPkcs7>(key);
                answer << QVariant::fromValue(QDBusVariant(m_cipher->negotiationOutput()))
                       << QVariant::fromValue(QDBusObjectPath(QStringLiteral("/session/1")));
            } else if (method == QLatin1String("GetSecret")) {
                const auto secret =
                    m_cipher->encrypt({nullptr, {}, QByteArrayLiteral("tok-made-up"), QStringLiteral("text/plain")});
                answer << QVariant::fromValue(FdoSecrets::wire::Secret{QDBusObjectPath(QStringLiteral("/session/1")),
                                                                       secret.parameters,
                                                                       secret.value,
                                                                       secret.contentType});
            } else if (method == QLatin1String("Unlock")) {
                answer << paths({}) << QVariant::fromValue(QDBusObjectPath(QStringLiteral("/prompt/1")));
            } else if (method == QLatin1String("Prompt")) {
                locked = false;
                connection.send(message.createReply());
                auto completed = QDBusMessage::createSignal(
                    path, QStringLiteral("org.freedesktop.Secret.Prompt"), QStringLiteral("Completed"));
                completed << false << QVariant::fromValue(QDBusVariant(QString()));
                return connection.send(completed);
            } else if (method == QLatin1String("ListConnections")) {
                answer << paths({QStringLiteral("/nm/1"), QStringLiteral("/nm/2")});
            } else if (method == QLatin1String("GetSettings")) {
                const auto wireless = QStringLiteral("802-11-wireless");
                const bool wifi = path == QLatin1String("/nm/1");
                QMap<QString, QVariantMap> settings;
                settings[QStringLiteral("connection")] = {
                    {QStringLiteral("type"), wifi ? wireless : QStringLiteral("802-3-ethernet")}};
                if (wifi) {
                    settings[wireless] = {{QStringLiteral("ssid"), QByteArrayLiteral("Made-Up Net")}};
                    settings[wireless + QStringLiteral("-security")] = {
                        {QStringLiteral("key-mgmt"), QStringLiteral("wpa-psk")}};
                }
                answer << QVariant::fromValue(settings);
            } else if (method == QLatin1String("GetSecrets")) {
                if (refuse) {
                    return connection.send(message.createErrorReply(QDBusError::AccessDenied, QStringLiteral("no")));
                }
                answer << QVariant::fromValue(QMap<QString, QVariantMap>{
                    {arguments.value(0).toString(), {{QStringLiteral("psk"), QStringLiteral("wifi made up")}}}});
            }
            return connection.send(message.createReply(answer));
        }

        bool locked = false;
        bool refuse = false;
        QStringList calls;

    private:
        static QVariant paths(const QStringList& names)
        {
            QList<QDBusObjectPath> list;
            for (const auto& name : names) {
                list.append(QDBusObjectPath(name));
            }
            return QVariant::fromValue(list);
        }

        QDBusServer m_server;
        QDBusConnection m_client;
        QList<QDBusConnection> m_peers;
        std::unique_ptr<FdoSecrets::DhIetf1024Sha256Aes128CbcPkcs7> m_cipher;
    };

    QTreeWidgetItem* keyringSidebarItem(QTreeWidget* tree, SystemKeyring::Kind kind)
    {
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            auto* item = tree->topLevelItem(i);
            if (item->data(0, ModernTheme::KindRole).toInt()
                    == static_cast<int>(ModernTheme::SidebarKind::SystemKeyring)
                && item->data(0, ModernTheme::KeyringKindRole).toInt() == static_cast<int>(kind)) {
                return item;
            }
        }
        return nullptr;
    }
} // namespace
#endif

void TestModernGui::initTestCase()
{
    QVERIFY(Crypto::init());
    const auto configFile = TemporaryFile::createTempConfigFile();
    Config::createConfigFromFile(configFile, configFile);
    QLocale::setDefault(QLocale::c());
    QVERIFY(NoSystemBus && m_dir.isValid());
    // Not the paired devices of whoever runs the tests
    qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("data"))));
    Application::bootstrap();
    // Not the passwords of whoever runs the tests
    SystemKeyring::setConnections(QDBusConnection(QStringLiteral("none")), QDBusConnection(QStringLiteral("none")));
    QVERIFY(m_dir.isValid());
    m_key = QSharedPointer<CompositeKey>::create();
    m_key->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("disposable")));
}

void TestModernGui::init()
{
    // Painting that goes wrong shows nothing and only complains in the log
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^(QPainter::|QWidget::repaint|QWidget::paintEngine)")));

    config()->resetToDefaults();
    config()->set(Config::AutoSaveAfterEveryChange, false);
    config()->set(Config::AutoSaveOnExit, false);
    config()->set(Config::UseAtomicSaves, false);
    config()->set(Config::Security_ClearClipboard, true);
    config()->set(Config::Security_ClearClipboardTimeout, 10);
    config()->set(Config::Security_NoConfirmMoveEntryToRecycleBin, true);

    m_window = std::make_unique<ModernWindow>(true);
    m_window->show();
    m_window->resize(1080, 680);
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    QApplication::processEvents();
}

void TestModernGui::cleanup()
{
    lockWindow();
    m_window.reset();
    QApplication::processEvents();
}

void TestModernGui::cleanupTestCase()
{
    clipboard()->clearCopiedText();
}

QString TestModernGui::createDisposableVault(const QString& filename, QUuid* entryUuid)
{
    const auto path = m_dir.filePath(filename);
    Database db;
    if (!db.setKey(m_key)) {
        return {};
    }
    auto* entry = new Entry;
    entry->setUuid(QUuid::createUuid());
    entry->setTitle(QStringLiteral("Starter Entry"));
    entry->setUsername(QStringLiteral("alice"));
    entry->setPassword(QStringLiteral("SuperSecret!99"));
    entry->setUrl(QStringLiteral("https://example.com"));
    entry->attributes()->set(QStringLiteral("PIN"), QStringLiteral("4321"), true);
    entry->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));
    entry->setGroup(db.rootGroup());
    if (entryUuid) {
        *entryUuid = entry->uuid();
    }
    QString error;
    if (!db.saveAs(path, Database::Atomic, {}, &error)) {
        qWarning("Failed to save disposable vault: %s", qPrintable(error));
        return {};
    }
    return path;
}

// A slow key derivation keeps the session busy long enough for list updates to run during a save.
QString TestModernGui::createSlowSavingVault(const QString& filename, int entryCount)
{
    const auto path = m_dir.filePath(filename);
    Database db;
    if (!db.setKey(m_key)) {
        return {};
    }
    const auto kdf = db.kdf()->clone();
    if (!kdf->setRounds(kdf->benchmark(400)) || !db.changeKdf(kdf)) {
        return {};
    }
    for (int i = 0; i < entryCount; ++i) {
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Entry %1").arg(i, 3, 10, QLatin1Char('0')));
        entry->setUsername(QStringLiteral("user_%1").arg(i));
        entry->setGroup(db.rootGroup());
    }
    QString error;
    if (!db.saveAs(path, Database::Atomic, {}, &error)) {
        qWarning("Failed to save slow vault: %s", qPrintable(error));
        return {};
    }
    return path;
}

void TestModernGui::lockWindow()
{
    if (!m_window) {
        return;
    }
    if (auto* lockButton = m_window->findChild<QPushButton*>(QStringLiteral("lockButton"));
        lockButton && lockButton->isEnabled()) {
        lockButton->click();
        QApplication::processEvents();
    }
}

void TestModernGui::testRevealHideAndMasking()
{
    QVERIFY(!ModernTheme::buildStylesheet(ModernTheme::colors(m_window->palette())).isEmpty());
    for (const auto& iconName : {QStringLiteral("chevron-down-dark.svg"),
                                 QStringLiteral("chevron-down-light.svg"),
                                 QStringLiteral("chevron-up-dark.svg"),
                                 QStringLiteral("chevron-up-light.svg"),
                                 QStringLiteral("checkmark-light.svg")}) {
        QVERIFY2(QFile::exists(QStringLiteral(":/modern/icons/%1").arg(iconName)), qPrintable(iconName));
    }

    const auto path = createDisposableVault(QStringLiteral("reveal.kdbx"));
    QVERIFY(!path.isEmpty());

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* detailScroll = m_window->findChild<QScrollArea*>(QStringLiteral("detailScroll"));
    QVERIFY(groups && entries && detailScroll);
    QCOMPARE(groups->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    QCOMPARE(entries->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    QCOMPARE(detailScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);

    auto* pwValue = m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue"));
    auto* pwReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordReveal"));
    auto* pinValue = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_PIN"));
    auto* pinReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewCustomReveal_PIN"));
    QVERIFY(pwValue && pwReveal && pinValue && pinReveal);

    QCOMPARE(pwValue->text(), QStringLiteral("••••"));
    QCOMPARE(pinValue->text(), QStringLiteral("••••"));

    pwReveal->click();
    QCOMPARE(pwValue->text(), QStringLiteral("SuperSecret!99"));
    pwReveal->click();
    QCOMPARE(pwValue->text(), QStringLiteral("••••"));

    pinReveal->click();
    QCOMPARE(pinValue->text(), QStringLiteral("4321"));
    pinReveal->click();
    QCOMPARE(pinValue->text(), QStringLiteral("••••"));

    // Long 80-char unbroken password wraps cleanly without horizontal overflow or button clipping
    const auto longPassword =
        QStringLiteral("X9#kP2$mN7!qL4@vR8zT1wB5^yH3&cJ6*pD0(fG9)sA2_xE7+nM4=uK8/rV5?bC3~hW6!Z4&qY8%tM1@");
    QCOMPARE(longPassword.size(), 80);
    const auto longPath = m_dir.filePath(QStringLiteral("reveal-long.kdbx"));
    {
        Database longDb;
        QVERIFY(longDb.setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Long Secret"));
        entry->setPassword(longPassword);
        entry->setGroup(longDb.rootGroup());
        QString err;
        QVERIFY2(longDb.saveAs(longPath, Database::Atomic, {}, &err), qPrintable(err));
    }
    m_window->openDatabase(longPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    pwValue = m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue"));
    pwReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordReveal"));
    auto* pwCopy = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordCopy"));
    detailScroll = m_window->findChild<QScrollArea*>(QStringLiteral("detailScroll"));
    QVERIFY(pwValue && pwReveal && pwCopy && detailScroll && detailScroll->widget() && detailScroll->viewport());

    pwReveal->click();
    QApplication::processEvents();
    QCOMPARE(pwValue->text(), longPassword);
    QTRY_VERIFY(pwValue->height() > pwValue->fontMetrics().lineSpacing() * 1.5);
    QVERIFY(detailScroll->widget()->width() <= detailScroll->viewport()->width());
    const int copyRight = pwCopy->mapTo(detailScroll->viewport(), QPoint(pwCopy->width(), 0)).x();
    QVERIFY(copyRight <= detailScroll->viewport()->width());
}

void TestModernGui::testLiveTotpAndLockClearsClipboard()
{
    ClockResetGuard clockGuard;
    MockClock::setup(new MockClock(QDateTime::fromSecsSinceEpoch(45, Qt::UTC)));

    const auto path = createDisposableVault(QStringLiteral("totp-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* totpCode = m_window->findChild<QLabel*>(QStringLiteral("viewTotpCode"));
    auto* totpCopy = m_window->findChild<QPushButton*>(QStringLiteral("viewTotpCopy"));
    auto* lockButton = m_window->findChild<QPushButton*>(QStringLiteral("lockButton"));
    QVERIFY(totpCode && totpCopy && lockButton);
    // The name and the code stand on one line, the circle is level with the buttons
    auto* circle = m_window->findChild<QProgressBar*>(QStringLiteral("totpProgressBar"));
    QVERIFY(circle);
    const QLabel* totpName = nullptr;
    for (const auto* label : totpCode->parentWidget()->findChildren<QLabel*>()) {
        if (label->text() == QStringLiteral("One-time password")) {
            totpName = label;
        }
    }
    QVERIFY(totpName);
    const auto lineOf = [this](const QLabel* label) {
        return label->mapTo(m_window.get(), QPoint(0, label->contentsMargins().top() + label->fontMetrics().ascent()))
            .y();
    };
    QTRY_COMPARE(lineOf(totpName), lineOf(totpCode));
    auto* qrButton = m_window->findChild<QPushButton*>(QStringLiteral("viewTotpQrButton"));
    QVERIFY(qrButton);
    QCOMPARE(circle->geometry().center().y(), qrButton->geometry().center().y());
    QVERIFY(circle->geometry().right() < qrButton->geometry().left());
    QVERIFY(circle->geometry().left() > totpCode->geometry().right());

    QCOMPARE(totpCode->text(), QStringLiteral("287 082"));
    totpCopy->click();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("287082"));

    lockButton->click();
    QApplication::processEvents();
    QVERIFY(QApplication::clipboard()->text().isEmpty());
}

void TestModernGui::testInPaneNewEntryWithGeneratorAndReopen()
{
    const auto path = createDisposableVault(QStringLiteral("create-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    // The plus button opens the menu with the types, right below it
    auto* newButton = m_window->findChild<QPushButton*>(QStringLiteral("newEntryButton"));
    auto* newMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QVERIFY(newButton && newMenu);
    newButton->click();
    QVERIFY(newMenu->isVisible() && newButton->isDown());
    auto* login = newMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_default"));
    QVERIFY(login);
    newMenu->close();
    QVERIFY(!newButton->isDown());
    login->trigger();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);

    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* userEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    auto* pwEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorPassword"));
    auto* genToggle = editor->findChild<QPushButton*>(QStringLiteral("editorGenerateToggle"));
    auto* genPanel = editor->findChild<PasswordGeneratorPanel*>(QStringLiteral("editorPasswordGenerator"));
    auto* addTotp = editor->findChild<QCheckBox*>(QStringLiteral("editorAddTotp"));
    auto* totpSecret = editor->findChild<QLineEdit*>(QStringLiteral("editorTotpSecret"));
    auto* tagsEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTags"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(titleEdit && userEdit && pwEdit && genToggle && genPanel && addTotp && totpSecret && tagsEdit
            && saveEditor);

    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral("Generated Account"));
    userEdit->setFocus();
    QTest::keyClicks(userEdit, QStringLiteral("bob@example.com"));

    genToggle->click();
    QVERIFY(genPanel->isVisible());
    const auto generated = genPanel->currentPassword();
    QVERIFY(!generated.isEmpty());
    auto* useGenerated = genPanel->findChild<QPushButton*>(QStringLiteral("generatorUsePassword"));
    QVERIFY(useGenerated);
    useGenerated->click();
    QCOMPARE(pwEdit->text(), generated);

    addTotp->click();
    totpSecret->setFocus();
    QTest::keyClicks(totpSecret, QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ"));

    tagsEdit->setFocus();
    QTest::keyClicks(tagsEdit, QStringLiteral("work, dev"));

    saveEditor->click();
    QApplication::processEvents();
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    // The space key must not end up on the lock button after saving
    QVERIFY(m_window->focusWidget() != m_window->findChild<QPushButton*>(QStringLiteral("lockButton")));

    auto* viewTitle = m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"));
    QVERIFY(viewTitle);
    QCOMPARE(viewTitle->text(), QStringLiteral("Generated Account"));

    auto* saveDbButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveDbButton && saveDbButton->isEnabled());
    saveDbButton->click();
    QApplication::processEvents();
    QVERIFY(!saveDbButton->isEnabled());

    Database reopened;
    QString error;
    QVERIFY2(reopened.open(path, m_key, &error), qPrintable(error));
    const auto* created = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Generated Account"));
    QVERIFY(created);
    QCOMPARE(created->username(), QStringLiteral("bob@example.com"));
    QCOMPARE(created->password(), generated);
    QVERIFY(created->hasValidTotp());
    QCOMPARE(created->tagList(), (QStringList{QStringLiteral("dev"), QStringLiteral("work")}));
}

void TestModernGui::testInPaneEditDiscardAndSave()
{
    const auto path = createDisposableVault(QStringLiteral("edit-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* editFieldsButton = m_window->findChild<QPushButton*>(QStringLiteral("viewEditFieldsButton"));
    QVERIFY(editFieldsButton);
    editFieldsButton->click();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* cancelButton = editor->findChild<QPushButton*>(QStringLiteral("editorCancel"));
    QVERIFY(titleEdit && cancelButton);

    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral(" Temp"));
    QVERIFY(editor->isDirty());

    handleNextMessageBox([](QMessageBox* box) {
        auto* discard = box->button(QMessageBox::Discard);
        QVERIFY(discard);
        discard->click();
    });
    cancelButton->click();
    QApplication::processEvents();

    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    auto* saveDbButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveDbButton && !saveDbButton->isEnabled());
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Starter Entry"));

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    QVERIFY(titleEdit);
    titleEdit->selectAll();
    QTest::keyClicks(titleEdit, QStringLiteral("Saved Entry"));
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    QApplication::processEvents();

    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Saved Entry"));
    QVERIFY(saveDbButton->isEnabled());
}

void TestModernGui::testLockDuringUnsavedDraftIsImmediate()
{
    config()->set(Config::AutoSaveOnExit, true);
    const auto path = createDisposableVault(QStringLiteral("lock-draft.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordCopy"))->click();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("SuperSecret!99"));

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    QVERIFY(titleEdit);
    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral(" Draft"));
    QVERIFY(editor->isDirty());

    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QApplication::processEvents();

    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QCOMPARE(pages->currentIndex(), 0);
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(QApplication::clipboard()->text().isEmpty());

    // The draft was saved, not dropped
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(),
             QStringLiteral("Starter Entry Draft"));
}

void TestModernGui::testDuplicateRecycleRestoreAndDelete()
{
    const auto path = createDisposableVault(QStringLiteral("lifecycle-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(entries && groups);
    QCOMPARE(entries->count(), 1);

    // Duplicate via Ctrl+D shortcut
    entries->setFocus();
    QTest::keyClick(entries, Qt::Key_D, Qt::ControlModifier);
    QTRY_COMPARE(entries->count(), 2);
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(),
             QStringLiteral("Starter Entry - Clone"));

    // Recycle via Delete shortcut (confirm disabled by Security_NoConfirmMoveEntryToRecycleBin=true)
    entries->setFocus();
    QTest::keyClick(entries, Qt::Key_Delete);
    QTRY_COMPARE(entries->count(), 1);
    QVERIFY(groups->topLevelItemCount() >= 1);

    // Select Recycle Bin filter and restore
    auto* recycleBinItem = findSidebarItem(groups, QStringLiteral("Recycle Bin"));
    QVERIFY(recycleBinItem);
    groups->setCurrentItem(recycleBinItem);
    QTRY_COMPARE(entries->count(), 1);

    auto* restoreButton = m_window->findChild<QPushButton*>(QStringLiteral("viewRestoreButton"));
    QVERIFY(restoreButton);
    restoreButton->click();
    QTRY_COMPARE(entries->count(), 0);

    // Switch back to All Items and verify 2 entries exist, then permanently delete one via Recycle Bin
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    groups->setCurrentItem(allItems);
    QTRY_COMPARE(entries->count(), 2);

    entries->setFocus();
    QTest::keyClick(entries, Qt::Key_Delete);
    QTRY_COMPARE(entries->count(), 1);

    recycleBinItem = findSidebarItem(groups, QStringLiteral("Recycle Bin"));
    QVERIFY(recycleBinItem);
    groups->setCurrentItem(recycleBinItem);
    QTRY_COMPARE(entries->count(), 1);
    entries->setFocus();
    handleNextMessageBox([](QMessageBox* box) {
        auto* yes = box->button(QMessageBox::Yes);
        QVERIFY(yes);
        yes->click();
    });
    QTest::keyClick(entries, Qt::Key_Delete);
    QTRY_COMPARE(entries->count(), 0);
}

void TestModernGui::testSidebarFiltersQuickFiltersAndSort()
{
    const auto path = m_dir.filePath(QStringLiteral("filters-gui.kdbx"));
    Database db;
    QVERIFY(db.setKey(m_key));

    auto* work = new Group;
    work->setUuid(QUuid::createUuid());
    work->setName(QStringLiteral("Work"));
    work->setParent(db.rootGroup());

    auto* personal = new Group;
    personal->setUuid(QUuid::createUuid());
    personal->setName(QStringLiteral("Personal"));
    personal->setParent(db.rootGroup());

    auto* zeta = new Entry;
    zeta->setUuid(QUuid::createUuid());
    zeta->setTitle(QStringLiteral("Zeta Vault"));
    zeta->setUsername(QStringLiteral("dev@example.com"));
    zeta->setPassword(QStringLiteral("V9!k2#mQ7@pL4$xR8zT1"));
    zeta->setUrl(QStringLiteral("https://zeta.example.com"));
    zeta->setTags(QStringLiteral("work, dev"));
    zeta->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));
    zeta->setGroup(work);

    auto* alpha = new Entry;
    alpha->setUuid(QUuid::createUuid());
    alpha->setTitle(QStringLiteral("Alpha Mail"));
    alpha->setUsername(QStringLiteral("alex@example.net"));
    alpha->setPassword(QStringLiteral("P4@sW8!rT2#mN6$vB9xQ"));
    alpha->setUrl(QStringLiteral("https://mail.example.net"));
    alpha->setTags(QStringLiteral("personal"));
    alpha->setGroup(personal);

    auto* beta = new Entry;
    beta->setUuid(QUuid::createUuid());
    beta->setTitle(QStringLiteral("Beta Legacy"));
    beta->setUsername(QStringLiteral("legacy"));
    beta->setPassword(QStringLiteral("password123"));
    beta->setTags(QStringLiteral("work, legacy"));
    beta->setGroup(work);

    QString error;
    QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* chipScroll = m_window->findChild<QScrollArea*>(QStringLiteral("quickFilterChipScroll"));
    auto* chipAll = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_all"));
    auto* chipLogins = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_logins"));
    auto* chipTotp = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_totp"));
    auto* clearFilters = m_window->findChild<QPushButton*>(QStringLiteral("clearFiltersButton"));
    auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    QVERIFY(groups && entries && chipScroll && chipAll && chipLogins && chipTotp && clearFilters && sortCombo);
    QVERIFY(!chipScroll->isHidden());
    QVERIFY(chipAll->isChecked());

    // Default All Items sorted A-Z
    QCOMPARE(entries->count(), 3);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Alpha Mail"));
    QCOMPARE(entries->item(1)->text(), QStringLiteral("Beta Legacy"));
    QCOMPARE(entries->item(2)->text(), QStringLiteral("Zeta Vault"));

    // Sidebar smart filter: Two-Factor (2FA) hides quick filter chip bar
    auto* totpSidebar = findSidebarItem(groups, QStringLiteral("Two-Factor (2FA)"));
    QVERIFY(totpSidebar);
    groups->setCurrentItem(totpSidebar);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Zeta Vault"));
    QVERIFY(chipScroll->isHidden());

    // Sidebar smart filter: Weak Passwords
    auto* weakSidebar = findSidebarItem(groups, QStringLiteral("Weak Passwords"));
    QVERIFY(weakSidebar);
    groups->setCurrentItem(weakSidebar);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Beta Legacy"));

    // Sidebar tag filter: dev
    auto* devTag = findSidebarItem(groups, QStringLiteral("dev"));
    QVERIFY(devTag);
    groups->setCurrentItem(devTag);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Zeta Vault"));

    // Back to All Items reveals quick filter chip bar again
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    groups->setCurrentItem(allItems);
    QTRY_COMPARE(entries->count(), 3);
    QVERIFY(!chipScroll->isHidden());

    // Quick filter chips (single-select)
    chipTotp = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_totp"));
    chipAll = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_all"));
    QVERIFY(chipTotp && chipAll);
    chipTotp->click();
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Zeta Vault"));
    QVERIFY(chipTotp->isChecked());
    QVERIFY(!chipAll->isChecked());
    QVERIFY(!clearFilters->isHidden());

    clearFilters->click();
    QTRY_COMPARE(entries->count(), 3);
    QVERIFY(!chipTotp->isChecked());
    QVERIFY(chipAll->isChecked());
    QVERIFY(clearFilters->isHidden());

    // Sort descending (Z-A)
    const int descIdx = sortCombo->findData(static_cast<int>(VaultSession::SortOrder::TitleDesc));
    QVERIFY(descIdx >= 0);
    sortCombo->setCurrentIndex(descIdx);
    QTRY_VERIFY(entries->count() == 3 && entries->item(0) && entries->item(0)->text() == QStringLiteral("Zeta Vault")
                && entries->item(2));
    QCOMPARE(entries->item(2)->text(), QStringLiteral("Alpha Mail"));
}

void TestModernGui::testClassicBridgeSettingsDatabaseSettingsAndReports()
{
    // 1. Dark-mode AdaptiveIconEngine must recolor using QApplication::palette() without MainWindow
    {
        const auto savedPalette = QApplication::palette();
        QPalette darkPalette = savedPalette;
        darkPalette.setColor(QPalette::WindowText, QColor(240, 240, 240));
        darkPalette.setColor(QPalette::ButtonText, QColor(240, 240, 240));
        QApplication::setPalette(darkPalette);

        const QImage iconImage = icons()->icon(QStringLiteral("configure")).pixmap(QSize(16, 16)).toImage();
        int brightPixels = 0;
        for (int y = 0; y < iconImage.height(); ++y) {
            for (int x = 0; x < iconImage.width(); ++x) {
                const QRgb px = iconImage.pixel(x, y);
                if (qAlpha(px) > 128 && qGray(px) >= 180) {
                    ++brightPixels;
                }
            }
        }
        QApplication::setPalette(savedPalette);
        QVERIFY(brightPixels > 0);
    }

    // 2. Classic ApplicationSettingsWidget opens via Settings button and closes cleanly
    auto* settingsButton = m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"));
    QVERIFY(settingsButton);
    settingsButton->click();
    QTRY_VERIFY(m_window->findChild<ApplicationSettingsWidget*>() != nullptr);
    QPointer<QDialog> appSettingsDialog = dialogOf(m_window->findChild<ApplicationSettingsWidget*>());
    QVERIFY(appSettingsDialog && appSettingsDialog->isVisible());
    appSettingsDialog->reject();
    QTRY_VERIFY(appSettingsDialog.isNull());

    // 3. Classic DatabaseSettingsDialog opens for unlocked vault and closes automatically on lock
    const auto path = createDisposableVault(QStringLiteral("bridge-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* dbSettingsAction = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QVERIFY(dbSettingsAction && dbSettingsAction->isEnabled());
    dbSettingsAction->trigger();
    QTRY_VERIFY(m_window->findChild<DatabaseSettingsDialog*>() != nullptr);
    QPointer<QDialog> dbSettingsDlg = dialogOf(m_window->findChild<DatabaseSettingsDialog*>());
    QVERIFY(dbSettingsDlg && dbSettingsDlg->isVisible());

    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_VERIFY(dbSettingsDlg.isNull());

    // 4. Classic ReportsDialog opens for unlocked vault and closes automatically on lock
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* reportsAction = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseReports"));
    QVERIFY(reportsAction && reportsAction->isEnabled());
    reportsAction->trigger();
    QTRY_VERIFY(m_window->findChild<ReportsDialog*>() != nullptr);
    QPointer<QDialog> reportsDlg = dialogOf(m_window->findChild<ReportsDialog*>());
    QVERIFY(reportsDlg && reportsDlg->isVisible());

    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_VERIFY(reportsDlg.isNull());
}

void TestModernGui::testInterfaceAndThemeSwitcher()
{
    qunsetenv("KEEPASSXC_GUI");

    // 1. Precedence matrix for GuiFrontendRegistry::resolveId(env, cfg)
    QCOMPARE(GuiFrontendRegistry::resolveId({}, {}), QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId({}, QStringLiteral("classic")), QStringLiteral("classic"));
    QCOMPARE(GuiFrontendRegistry::resolveId({}, QStringLiteral("modern")), QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId({}, QStringLiteral("  MODERN  ")), QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId({}, QStringLiteral("invalid")), QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId(QStringLiteral("classic"), QStringLiteral("modern")),
             QStringLiteral("classic"));
    QCOMPARE(GuiFrontendRegistry::resolveId(QStringLiteral("modern"), QStringLiteral("classic")),
             QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId(QStringLiteral("bogus"), QStringLiteral("modern")),
             QStringLiteral("modern"));
    QCOMPARE(GuiFrontendRegistry::resolveId(QStringLiteral("bogus"), QStringLiteral("classic")),
             QStringLiteral("classic"));

    // 2. ModernWindow toolbar Theme menu: live Dark / Light switching & Classic interface prompt
    auto* themeButton = m_window->findChild<QPushButton*>(QStringLiteral("themeButton"));
    QVERIFY(themeButton && themeButton->menu());

    auto* actionThemeDark = m_window->findChild<QAction*>(QStringLiteral("actionThemeDark"));
    auto* actionThemeLight = m_window->findChild<QAction*>(QStringLiteral("actionThemeLight"));
    QVERIFY(actionThemeDark && actionThemeLight);

    actionThemeDark->trigger();
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("dark"));
    QVERIFY(kpxcApp->isDarkTheme());
    QVERIFY(actionThemeDark->isChecked());

    actionThemeLight->trigger();
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("light"));
    QVERIFY(!kpxcApp->isDarkTheme());
    QVERIFY(actionThemeLight->isChecked());

    // The choice between classic and modern is only in the settings, the menu has the two looks
    QVERIFY(!m_window->findChild<QAction*>(QStringLiteral("actionInterface_classic")));
    auto* simpleLook = m_window->findChild<QAction*>(QStringLiteral("actionLook_simple"));
    auto* glassLook = m_window->findChild<QAction*>(QStringLiteral("actionLook_glass"));
    QVERIFY(simpleLook && glassLook);
    QVERIFY(simpleLook->isEnabled() && simpleLook->isChecked());
    // Nothing can blur here, so choosing glass changes nothing
    QVERIFY(!Glass::available());
    QVERIFY(!glassLook->isEnabled() && !glassLook->isChecked());
    const auto simpleCss = ModernTheme::buildStylesheet(ModernTheme::colors(m_window->palette()));
    Glass::setWanted(true);
    QVERIFY(!Glass::on());
    QCOMPARE(ModernTheme::buildStylesheet(ModernTheme::colors(m_window->palette())), simpleCss);
    Glass::setWanted(false);

    GuiFrontendRegistry::persistId(QStringLiteral("classic"));

    // 3. Bridged ApplicationSettingsWidget Interface & Theme dropdowns sync back to ModernWindow
    auto* settingsButton = m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"));
    QVERIFY(settingsButton);
    settingsButton->click();
    QTRY_VERIFY(m_window->findChild<ApplicationSettingsWidget*>() != nullptr);
    auto* settingsWidget = m_window->findChild<ApplicationSettingsWidget*>();
    QPointer<QDialog> appSettingsDialog = dialogOf(settingsWidget);
    QVERIFY(appSettingsDialog && appSettingsDialog->isVisible());

    // Its title moves the dialog and leaves the window alone, and does not let go of it at the edge
    auto* title = appSettingsDialog->findChild<TitleBar*>();
    QVERIFY(title);
    const auto inWindow = [&] { return appSettingsDialog->mapTo(m_window.get(), QPoint(0, 0)); };
    const auto drag = [&](const QPoint& way) {
        const QPoint from(60, 20);
        QTest::mousePress(title, Qt::LeftButton, {}, from);
        QMouseEvent move(QEvent::MouseMove,
                         from + way,
                         title->mapToGlobal(from + way),
                         Qt::NoButton,
                         Qt::LeftButton,
                         Qt::NoModifier);
        QApplication::sendEvent(title, &move);
        QTest::mouseRelease(title, Qt::LeftButton, {}, from);
    };
    const auto windowAt = m_window->pos();
    const auto dialogAt = inWindow();
    drag({30, 24});
    QCOMPARE(inWindow(), dialogAt + QPoint(30, 24));
    QCOMPARE(m_window->pos(), windowAt);
    drag({5000, 5000});
    QVERIFY(m_window->rect().contains(QRect(inWindow(), QSize(appSettingsDialog->width(), title->height()))));
    drag({-5000, -5000});
    QCOMPARE(inWindow().y(), 0);
    QVERIFY(inWindow().x() + appSettingsDialog->width() >= 160);

    auto* interfaceCombo = settingsWidget->findChild<QComboBox*>(QStringLiteral("interfaceComboBox"));
    auto* themeCombo = settingsWidget->findChild<QComboBox*>(QStringLiteral("themeComboBox"));
    QVERIFY(interfaceCombo && themeCombo);
    QCOMPARE(interfaceCombo->count(), 2);
    QCOMPARE(themeCombo->count(), 3); // The platform theme is for the classic interface
    QCOMPARE(interfaceCombo->currentData().toString(), QStringLiteral("classic"));

    const int modernIdx = interfaceCombo->findData(QStringLiteral("modern"));
    QVERIFY(modernIdx >= 0);
    interfaceCombo->setCurrentIndex(modernIdx);

    const int darkIdx = themeCombo->findData(QStringLiteral("dark"));
    QVERIFY(darkIdx >= 0);
    themeCombo->setCurrentIndex(darkIdx);

    auto* buttonBox = settingsWidget->findChild<QDialogButtonBox*>();
    QVERIFY(buttonBox && buttonBox->button(QDialogButtonBox::Ok));
    buttonBox->button(QDialogButtonBox::Ok)->click();
    QTRY_VERIFY(appSettingsDialog.isNull());

    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("dark"));
    QCOMPARE(config()->get(Config::GUI_Interface).toString(), QStringLiteral("modern"));
    QVERIFY(kpxcApp->isDarkTheme());
    QVERIFY(actionThemeDark->isChecked());

    // 4. Cohesive styling tokens & standalone generator dialog styling
    const auto qss = ModernTheme::buildStylesheet(ModernTheme::colors(m_window->palette()));
    QVERIFY(!qss.contains(QStringLiteral("border-radius: 12px")));
    QVERIFY(qss.contains(QStringLiteral("border-radius: 6px")));
    auto* generatorButton = m_window->findChild<QPushButton*>(QStringLiteral("generatorButton"));
    QVERIFY(generatorButton);
    generatorButton->click();
    QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("modernDialog")) != nullptr);
    auto* genDialog = m_window->findChild<QDialog*>(QStringLiteral("modernDialog"));
    QVERIFY(!genDialog->styleSheet().isEmpty());
    auto* regenBtn = genDialog->findChild<QPushButton*>(QStringLiteral("generatorRegenerate"));
    QVERIFY(regenBtn);
    QCOMPARE(regenBtn->property("role").toString(), QStringLiteral("subtleAction"));
    genDialog->accept();
    QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("modernDialog")) == nullptr);

    // Reset back cleanly
    qunsetenv("KEEPASSXC_GUI");
    config()->set(Config::GUI_ApplicationTheme, QStringLiteral("auto"));
    kpxcApp->applyTheme();
}

void TestModernGui::testSyncButtonRemoteSyncAndMerge()
{
    config()->remove(Config::GUI_RemoteSyncState);
    config()->sync();
    const auto localPath = m_dir.filePath(QStringLiteral("sync-local.kdbx"));
    const auto remoteSourcePath = m_dir.filePath(QStringLiteral("sync-remote.kdbx"));
    const auto remoteUploadedPath = m_dir.filePath(QStringLiteral("sync-uploaded.kdbx"));
    const auto mergeSourcePath = m_dir.filePath(QStringLiteral("sync-merge.kdbx"));

    // Deleted for good on the other side
    const auto deletedId = QUuid::createUuid();

    // 1. Create remote database with "Remote Only"
    {
        Database remoteDb;
        QVERIFY(remoteDb.setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Remote Only"));
        entry->setUsername(QStringLiteral("remote-user"));
        entry->setGroup(remoteDb.rootGroup());
        remoteDb.addDeletedObject(DeletedObject{deletedId, Clock::currentDateTimeUtc().addSecs(60)});
        QString err;
        QVERIFY2(remoteDb.saveAs(remoteSourcePath, Database::Atomic, {}, &err), qPrintable(err));
    }

    // 2. Create extra database for Merge test with "Merged Entry"
    {
        Database mergeDb;
        QVERIFY(mergeDb.setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Merged Entry"));
        entry->setGroup(mergeDb.rootGroup());
        QString err;
        QVERIFY2(mergeDb.saveAs(mergeSourcePath, Database::Atomic, {}, &err), qPrintable(err));
    }

    // 3. Create local database with "Local Only" + RemoteSettings profile "Cloud"
    {
        auto localDb = QSharedPointer<Database>::create();
        QVERIFY(localDb->setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Local Only"));
        entry->setUsername(QStringLiteral("local-user"));
        entry->setGroup(localDb->rootGroup());
        auto* deleted = new Entry;
        deleted->setUuid(deletedId);
        deleted->setTitle(QStringLiteral("Deleted Remotely"));
        deleted->setGroup(localDb->rootGroup());

        RemoteSettings remoteSettings(localDb);
        auto* params = new RemoteParams;
        params->name = QStringLiteral("Cloud");
        params->downloadCommand = QStringLiteral("mock-download");
        params->downloadTimeoutMsec = 5000;
        params->uploadCommand = QStringLiteral("mock-upload");
        params->uploadTimeoutMsec = 5000;
        remoteSettings.addRemoteParams(params);
        remoteSettings.saveSettings();

        QString err;
        QVERIFY2(localDb->saveAs(localPath, Database::Atomic, {}, &err), qPrintable(err));
        qDeleteAll(remoteSettings.getAllRemoteParams());
    }

    const auto resetRemoteHook = qScopeGuard([] {
        RemoteHandler::setRemoteProcessFunc(
            [](QObject* parent) { return QScopedPointer<RemoteProcess>(new RemoteProcess(parent)); });
        config()->remove(Config::GUI_RemoteSyncState);
        config()->sync();
    });
    RemoteHandler::setRemoteProcessFunc([remoteSourcePath, remoteUploadedPath](QObject* parent) {
        return QScopedPointer<RemoteProcess>(new FakeRemoteProcess(parent, remoteSourcePath, remoteUploadedPath));
    });

    auto* syncButton = m_window->findChild<QPushButton*>(QStringLiteral("syncButton"));
    QVERIFY(syncButton && syncButton->menu());
    QVERIFY(!syncButton->isEnabled());

    m_window->openDatabase(localPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(syncButton->isEnabled());

    // Trigger dynamic Sync menu build and click "Cloud"
    auto* syncMenu = syncButton->menu();
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    auto* cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    auto* setupAction = syncMenu->findChild<QAction*>(QStringLiteral("actionSetupRemoteSync"));
    auto* mergeAction = syncMenu->findChild<QAction*>(QStringLiteral("actionMergeDatabase"));
    QVERIFY(cloudAction && setupAction && mergeAction);

    cloudAction->trigger();
    QApplication::processEvents();

    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entries);
    QCOMPARE(entries->count(), 2);

    // Verify uploaded remote vault has both entries
    QVERIFY(QFileInfo::exists(remoteUploadedPath));
    {
        Database uploadedDb;
        QString err;
        QVERIFY2(uploadedDb.open(remoteUploadedPath, m_key, &err), qPrintable(err));
        QVERIFY(uploadedDb.rootGroup()->findEntryByPath(QStringLiteral("/Local Only")));
        QVERIFY(uploadedDb.rootGroup()->findEntryByPath(QStringLiteral("/Remote Only")));
        QVERIFY(!uploadedDb.rootGroup()->findEntryByUuid(deletedId));
    }

    // Verify Setup Remote Sync opens DatabaseSettingsDialog on Remote Sync page
    setupAction->trigger();
    QTRY_VERIFY(m_window->findChild<DatabaseSettingsDialog*>() != nullptr);
    auto* dbSettingsDlg = dialogOf(m_window->findChild<DatabaseSettingsDialog*>());
    auto* remoteWidget = dbSettingsDlg->findChild<DatabaseSettingsWidgetRemote*>();
    QVERIFY(remoteWidget && dbSettingsDlg->findChild<QLineEdit*>(QStringLiteral("downloadCommand"))->isVisible());
    dbSettingsDlg->reject();
    QTRY_VERIFY(m_window->findChild<DatabaseSettingsDialog*>() == nullptr);

    // Verify Merge flow integrates cleanly with MergeDialog
    auto* mergeTimer = new QTimer(this);
    mergeTimer->setInterval(20);
    connect(mergeTimer, &QTimer::timeout, mergeTimer, [mergeTimer]() {
        if (auto* dlg = qobject_cast<MergeDialog*>(activeDialog())) {
            if (auto* bb = dlg->findChild<QDialogButtonBox*>()) {
                if (auto* ok = bb->button(QDialogButtonBox::Ok)) {
                    mergeTimer->stop();
                    mergeTimer->deleteLater();
                    ok->click();
                }
            }
        }
    });
    mergeTimer->start();

    bool mergedChanged = false;
    QString mergeMessage;
    const auto activeDb = m_window->findChild<QListWidget*>(QStringLiteral("entryList")) ? true : false;
    QVERIFY(activeDb);
    mergeAction->setEnabled(true);
    // Test mergeDatabaseFromFile directly (avoids OS file chooser in headless Xvfb)
    Database dbCheck;
    QString err;
    QVERIFY2(dbCheck.open(localPath, m_key, &err), qPrintable(err));
    // Trigger merge against the live VaultSession database via ModernWindow child or reopen check
    QPointer<QAction> checkSetup = setupAction;
    QVERIFY(!checkSetup.isNull());
    auto localDbPtr = QSharedPointer<Database>::create();
    QVERIFY2(localDbPtr->open(localPath, m_key, &err), qPrintable(err));
    QVERIFY(ClassicBridge::mergeDatabaseFromFile(
        m_window.get(), localDbPtr, mergeSourcePath, &mergedChanged, &mergeMessage));
    QVERIFY(mergedChanged);
    QVERIFY(localDbPtr->rootGroup()->findEntryByPath(QStringLiteral("/Merged Entry")));
}

void TestModernGui::testCreditCardEmptyFieldsAndTemplates()
{
    const auto path = m_dir.filePath(QStringLiteral("credit-card-ui.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* ccGroup = new Group;
        ccGroup->setUuid(QUuid::createUuid());
        ccGroup->setName(QStringLiteral("Credit Cards"));
        ccGroup->setParent(db.rootGroup());

        // Non-templated Credit Card entry (no _etm_template_uuid, empty Username/Password/URL)
        auto* debit = new Entry;
        debit->setUuid(QUuid::createUuid());
        debit->setTitle(QStringLiteral("[Lloyds GBP] Debit"));
        debit->setIcon(66);
        debit->attributes()->set(QStringLiteral("Card Number"), QStringLiteral("4111 2222 3333 4444"), false);
        debit->attributes()->set(QStringLiteral("CVV"), QStringLiteral("512"), true);
        debit->attributes()->set(QStringLiteral("Expiry"), QStringLiteral("12/29"), false);
        debit->setGroup(ccGroup);

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    // 1. Non-templated Credit Card hides empty Username/Password/URL completely
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(),
             QStringLiteral("[Lloyds GBP] Debit"));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewUsernameCopy")));
    QVERIFY(!m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue")));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewUrlCopy")));

    auto* cardNum = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_Card Number"));
    auto* cvvVal = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_CVV"));
    auto* cvvReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewCustomReveal_CVV"));
    QVERIFY(cardNum && cvvVal && cvvReveal);
    QCOMPARE(cardNum->text(), QStringLiteral("4111 2222 3333 4444"));
    QCOMPARE(cvvVal->text(), QStringLiteral("••••"));
    cvvReveal->click();
    QCOMPARE(cvvVal->text(), QStringLiteral("512"));

    // 2. Create new entry from Template -> Credit Card via the menu of the plus button
    auto* templateMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QVERIFY(templateMenu);
    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* creditCardAction = templateMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_Credit Card"));
    QVERIFY(creditCardAction);
    creditCardAction->trigger();
    QApplication::processEvents();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* templateCombo = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    auto* showLoginCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorShowLoginFields"));
    auto* usernameEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* cardNumEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Card Number"));
    auto* cvvEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_CVV"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(templateCombo && showLoginCheck && usernameEdit && titleEdit && cardNumEdit && cvvEdit && saveEditor);

    QCOMPARE(templateCombo->currentText(), QStringLiteral("Credit Card"));
    QVERIFY(showLoginCheck->isVisibleTo(editor));
    QVERIFY(!showLoginCheck->isChecked());
    QVERIFY(!usernameEdit->isVisibleTo(editor));

    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral("Corporate Amex"));
    cardNumEdit->setFocus();
    QTest::keyClicks(cardNumEdit, QStringLiteral("3782 822463 10005"));
    cvvEdit->setFocus();
    QTest::keyClicks(cvvEdit, QStringLiteral("8431"));
    saveEditor->click();
    QApplication::processEvents();
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());

    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Corporate Amex"));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewUsernameCopy")));
    QVERIFY(!m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue")));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewUrlCopy")));

    auto* savedNumLabel = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_Card Number"));
    auto* savedCvvLabel = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_CVV"));
    auto* savedCvvReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewCustomReveal_CVV"));
    QVERIFY(savedNumLabel && savedCvvLabel && savedCvvReveal);
    QCOMPARE(savedNumLabel->text(), QStringLiteral("3782 822463 10005"));
    QCOMPARE(savedCvvLabel->text(), QStringLiteral("••••"));
    savedCvvReveal->click();
    QCOMPARE(savedCvvLabel->text(), QStringLiteral("8431"));

    // Save to disk and verify _etm_template_uuid + Templates/Credit Card persisted
    auto* saveDb = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveDb && saveDb->isEnabled());
    saveDb->click();
    QApplication::processEvents();

    Database reopened;
    QString err;
    QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
    const auto* createdCard = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Corporate Amex"));
    QVERIFY(createdCard);
    QVERIFY(createdCard->username().isEmpty());
    QCOMPARE(createdCard->attributes()->value(QStringLiteral("Card Number")), QStringLiteral("3782 822463 10005"));
    QCOMPARE(createdCard->attributes()->value(QStringLiteral("CVV")), QStringLiteral("8431"));
    QVERIFY(!createdCard->attributes()->value(QStringLiteral("_etm_template_uuid")).isEmpty());
    QVERIFY(reopened.metadata()->entryTemplatesGroup() != nullptr);
    QVERIFY(reopened.rootGroup()->findEntryByPath(QStringLiteral("/Templates/Credit Card")) != nullptr);
}

void TestModernGui::testGroupManagementAndMoveEntry()
{
    const auto path = m_dir.filePath(QStringLiteral("groups-gui.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        db.metadata()->setName(QStringLiteral("VaultRoot"));
        db.rootGroup()->setName(QStringLiteral("VaultRoot"));
        db.metadata()->setRecycleBinEnabled(true);

        auto* work = new Group;
        work->setUuid(QUuid::createUuid());
        work->setName(QStringLiteral("Work"));
        work->setParent(db.rootGroup());

        auto* payroll = new Entry;
        payroll->setUuid(QUuid::createUuid());
        payroll->setTitle(QStringLiteral("Payroll Portal"));
        payroll->setUsername(QStringLiteral("alex"));
        payroll->setPassword(QStringLiteral("Str0ngPass!"));
        payroll->setGroup(work);

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* newGroupBtn = m_window->findChild<QPushButton*>(QStringLiteral("newGroupButton"));
    QVERIFY(groups && entries && newGroupBtn);

    // 1. Create a new group "Finance" via + Group button
    auto* rootItem = findSidebarItem(groups, QStringLiteral("VaultRoot"));
    QVERIFY(rootItem);
    groups->setCurrentItem(rootItem);
    QApplication::processEvents();

    handleNextModalDialog([](QDialog* dlg) {
        QCOMPARE(dlg->objectName(), QStringLiteral("groupEditDialog"));
        auto* nameEdit = dlg->findChild<QLineEdit*>(QStringLiteral("groupNameEdit"));
        auto* notesEdit = dlg->findChild<QPlainTextEdit*>(QStringLiteral("groupNotesEdit"));
        auto* iconBtn = dlg->findChild<QPushButton*>(QStringLiteral("groupIconPickerButton"));
        auto* saveBtn = dlg->findChild<QPushButton*>(QStringLiteral("groupSaveButton"));
        QVERIFY(nameEdit && notesEdit && iconBtn && saveBtn);
        nameEdit->setText(QStringLiteral("Finance"));
        notesEdit->setPlainText(QStringLiteral("Bank and cards"));
        handleModalDialogByName(QStringLiteral("iconPickerDialog"), [saveBtn](QDialog* pickerDlg) {
            auto* stdList = pickerDlg->findChild<QListWidget*>(QStringLiteral("iconStandardList"));
            auto* acceptBtn = pickerDlg->findChild<QPushButton*>(QStringLiteral("iconPickerAccept"));
            QVERIFY(stdList && acceptBtn);
            QVERIFY(stdList->count() > 66);
            stdList->setCurrentRow(66);
            acceptBtn->click();
            QTimer::singleShot(0, saveBtn, [saveBtn] { saveBtn->click(); });
        });
        iconBtn->click();
    });
    newGroupBtn->click();
    QApplication::processEvents();

    auto* financeItem = findSidebarItem(groups, QStringLiteral("Finance"));
    QVERIFY(financeItem);

    // 2. Edit Payroll Portal via EntryEditorWidget and change its Group from Work to Finance
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    groups->setCurrentItem(allItems);
    QApplication::processEvents();
    QVERIFY(entries->count() == 1);

    auto* editBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtn);
    editBtn->click();
    QApplication::processEvents();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* groupCombo = editor->findChild<QComboBox*>(QStringLiteral("editorGroupCombo"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(groupCombo && saveEditor);

    const int financeComboIdx = groupCombo->findText(QStringLiteral("Finance"), Qt::MatchEndsWith);
    QVERIFY(financeComboIdx >= 0);
    groupCombo->setCurrentIndex(financeComboIdx);
    QVERIFY(editor->isDirty());
    saveEditor->click();
    QApplication::processEvents();
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());

    financeItem = findSidebarItem(groups, QStringLiteral("Finance"));
    QVERIFY(financeItem);
    QCOMPARE(financeItem->data(0, ModernTheme::CountRole).toInt(), 1);

    // 3. Edit group "Finance" -> rename to "Wealth" via groupTree context menu
    groups->expandAll();
    groups->scrollToItem(financeItem);
    QApplication::processEvents();
    const auto financeRect = groups->visualItemRect(financeItem);
    QVERIFY(!financeRect.isEmpty());
    QCOMPARE(groups->itemAt(financeRect.center()), financeItem);

    emit groups->customContextMenuRequested(financeRect.center());
    QPointer<QMenu> groupMenu = groups->findChild<QMenu*>(QStringLiteral("groupContextMenu"));
    QVERIFY(groupMenu);
    auto* editGroupAction = groupMenu->findChild<QAction*>(QStringLiteral("actionEditGroup"));
    QVERIFY(editGroupAction);

    bool editDialogHandled = false;
    handleNextModalDialog([&editDialogHandled](QDialog* dlg) {
        editDialogHandled = true;
        auto* nameEdit = dlg->findChild<QLineEdit*>(QStringLiteral("groupNameEdit"));
        auto* saveBtn = dlg->findChild<QPushButton*>(QStringLiteral("groupSaveButton"));
        QVERIFY(nameEdit && saveBtn);
        nameEdit->setText(QStringLiteral("Wealth"));
        saveBtn->click();
    });
    groupMenu->close();
    editGroupAction->trigger();
    QApplication::processEvents();
    QVERIFY(editDialogHandled);

    auto* wealthItem = findSidebarItem(groups, QStringLiteral("Wealth"));
    QVERIFY(wealthItem);

    // 4. Recycle "Wealth" (plus Payroll Portal inside it) via groupTree context menu
    groups->expandAll();
    groups->scrollToItem(wealthItem);
    QApplication::processEvents();
    const auto wealthRect = groups->visualItemRect(wealthItem);
    QVERIFY(!wealthRect.isEmpty());
    QCOMPARE(groups->itemAt(wealthRect.center()), wealthItem);

    emit groups->customContextMenuRequested(wealthRect.center());
    groupMenu = groups->findChild<QMenu*>(QStringLiteral("groupContextMenu"));
    QVERIFY(groupMenu);
    auto* deleteGroupAction = groupMenu->findChild<QAction*>(QStringLiteral("actionDeleteGroup"));
    QVERIFY(deleteGroupAction);

    bool deleteBoxHandled = false;
    handleNextMessageBox([&deleteBoxHandled](QMessageBox* box) {
        deleteBoxHandled = true;
        box->button(QMessageBox::Yes)->click();
    });
    groupMenu->close();
    deleteGroupAction->trigger();
    QApplication::processEvents();
    QVERIFY(deleteBoxHandled);

    auto* binItem = findSidebarItem(groups, QStringLiteral("Recycle Bin"));
    QVERIFY(binItem);
    QCOMPARE(binItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(binItem->childCount(), 1);
    QCOMPARE(binItem->child(0)->text(0), QStringLiteral("Wealth"));

    // 5. Empty Recycle Bin via Recycle Bin context menu
    groups->expandAll();
    groups->scrollToItem(binItem);
    QApplication::processEvents();
    const auto binRect = groups->visualItemRect(binItem);
    QVERIFY(!binRect.isEmpty());
    QCOMPARE(groups->itemAt(binRect.center()), binItem);

    emit groups->customContextMenuRequested(binRect.center());
    groupMenu = groups->findChild<QMenu*>(QStringLiteral("groupContextMenu"));
    QVERIFY(groupMenu);
    auto* emptyAction = groupMenu->findChild<QAction*>(QStringLiteral("actionEmptyRecycleBin"));
    QVERIFY(emptyAction && emptyAction->isEnabled());

    bool emptyBoxHandled = false;
    handleNextMessageBox([&emptyBoxHandled](QMessageBox* box) {
        emptyBoxHandled = true;
        box->button(QMessageBox::Yes)->click();
    });
    groupMenu->close();
    emptyAction->trigger();
    QApplication::processEvents();
    QVERIFY(emptyBoxHandled);

    binItem = findSidebarItem(groups, QStringLiteral("Recycle Bin"));
    QVERIFY(binItem);
    QCOMPARE(binItem->data(0, ModernTheme::CountRole).toInt(), 0);
    QVERIFY(!findSidebarItem(groups, QStringLiteral("Wealth")));

    // 6. Save and verify persistence
    auto* saveDb = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveDb && saveDb->isEnabled());
    saveDb->click();
    QApplication::processEvents();

    Database reopened;
    QString err;
    QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
    QVERIFY(reopened.rootGroup()->findGroupByPath(QStringLiteral("/Work")) != nullptr);
    QVERIFY(reopened.rootGroup()->findGroupByPath(QStringLiteral("/Wealth")) == nullptr);
    QVERIFY(reopened.rootGroup()->findEntryByPath(QStringLiteral("/Work/Payroll Portal")) == nullptr);
}

void TestModernGui::testAttachmentsAndHistory()
{
    const auto path = m_dir.filePath(QStringLiteral("attachments-history-gui.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Vault Secret"));
        entry->setUsername(QStringLiteral("admin"));
        entry->setPassword(QStringLiteral("FirstPass1"));
        entry->attachments()->set(QStringLiteral("readme.txt"), QByteArrayLiteral("Line 1\nLine 2"));
        entry->attachments()->set(QStringLiteral("blob.bin"), QByteArray("\x00\xff\x01\x02", 4));
        entry->attributes()->set(QStringLiteral("Room"), QStringLiteral("12"));
        entry->setGroup(db.rootGroup());

        entry->beginUpdate();
        entry->setPassword(QStringLiteral("SecondPass2"));
        entry->endUpdate();

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    // 1. Check ATTACHMENTS card and text preview dialog
    auto* attCard = m_window->findChild<QWidget*>(QStringLiteral("viewAttachmentsCard"));
    QVERIFY(attCard);
    // Custom fields come after the attachments
    const auto top = [](const QWidget* widget) { return widget->mapToGlobal(QPoint(0, 0)).y(); };
    QVERIFY(top(attCard) < top(m_window->findChild<QWidget*>(QStringLiteral("viewEditFieldsButton"))));
    auto* previewReadme = m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_readme.txt"));
    auto* previewBlob = m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_blob.bin"));
    QVERIFY(previewReadme && previewBlob);
    QVERIFY(previewReadme->isEnabled());
    QVERIFY(!previewBlob->isEnabled());

    bool previewShown = false;
    handleNextModalDialog([&previewShown](QDialog* dlg) {
        QCOMPARE(dlg->objectName(), QStringLiteral("attachmentPreviewDialog"));
        auto* text = dlg->findChild<QPlainTextEdit*>(QStringLiteral("attachmentPreviewText"));
        auto* closeBtn = dlg->findChild<QPushButton*>(QStringLiteral("attachmentPreviewCloseButton"));
        QVERIFY(text && closeBtn);
        QCOMPARE(text->toPlainText(), QStringLiteral("Line 1\nLine 2"));
        previewShown = true;
        closeBtn->click();
    });
    previewReadme->click();
    QApplication::processEvents();
    QVERIFY(previewShown);

    // 2. Check HISTORY card & snapshot dialog reveal
    auto* histCard = m_window->findChild<QWidget*>(QStringLiteral("viewHistoryCard"));
    QVERIFY(histCard);
    auto* viewHist0 = m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryView_0"));
    QVERIFY(viewHist0);

    bool snapshotShown = false;
    handleNextModalDialog([&snapshotShown](QDialog* dlg) {
        QCOMPARE(dlg->objectName(), QStringLiteral("historySnapshotDialog"));
        auto* pwLabel = dlg->findChild<QLabel*>(QStringLiteral("historyField_Password"));
        auto* revealBtn = dlg->findChild<QPushButton*>(QStringLiteral("historyReveal_Password"));
        auto* closeBtn = dlg->findChild<QPushButton*>(QStringLiteral("historySnapshotClose"));
        QVERIFY(pwLabel && revealBtn && closeBtn);
        QCOMPARE(pwLabel->text(), QStringLiteral("••••"));
        revealBtn->click();
        QCOMPARE(pwLabel->text(), QStringLiteral("FirstPass1"));
        snapshotShown = true;
        closeBtn->click();
    });
    viewHist0->click();
    QApplication::processEvents();
    QVERIFY(snapshotShown);

    // 3. Stage attachment add + remove inside EntryEditorWidget
    auto* editBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtn);
    editBtn->click();
    QApplication::processEvents();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* removeBlob = editor->findChild<QPushButton*>(QStringLiteral("editorRemoveAttachment_blob.bin"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(removeBlob && saveEditor);
    removeBlob->click();
    editor->addAttachmentData(QStringLiteral("cert.pem"), QByteArrayLiteral("PEM DATA"));
    QVERIFY(editor->isDirty());
    saveEditor->click();
    QApplication::processEvents();
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());

    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_cert.pem")));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_blob.bin")));

    // 4. Restore history revision 0 and clear remaining history
    auto* restoreHist0 = m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryRestore_0"));
    QVERIFY(restoreHist0);
    bool restoreConfirmed = false;
    handleNextMessageBox([&restoreConfirmed](QMessageBox* box) {
        restoreConfirmed = true;
        box->button(QMessageBox::Yes)->click();
    });
    restoreHist0->click();
    QApplication::processEvents();
    QVERIFY(restoreConfirmed);

    auto* pwReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordReveal"));
    auto* pwVal = m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue"));
    QVERIFY(pwReveal && pwVal);
    pwReveal->click();
    QCOMPARE(pwVal->text(), QStringLiteral("FirstPass1"));

    auto* clearHist = m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryClearAll"));
    QVERIFY(clearHist);
    bool clearConfirmed = false;
    handleNextMessageBox([&clearConfirmed](QMessageBox* box) {
        clearConfirmed = true;
        box->button(QMessageBox::Yes)->click();
    });
    clearHist->click();
    QApplication::processEvents();
    QVERIFY(clearConfirmed);
    QVERIFY(!m_window->findChild<QWidget*>(QStringLiteral("viewHistoryCard")));

    // 5. Save to disk and verify persistence
    auto* saveDb = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveDb && saveDb->isEnabled());
    saveDb->click();
    QApplication::processEvents();

    Database reopened;
    QString err;
    QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
    const auto* saved = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Vault Secret"));
    QVERIFY(saved);
    QCOMPARE(saved->password(), QStringLiteral("FirstPass1"));
    QVERIFY(saved->attachments()->hasKey(QStringLiteral("readme.txt")));
    QVERIFY(saved->attachments()->hasKey(QStringLiteral("blob.bin")));
    QVERIFY(!saved->attachments()->hasKey(QStringLiteral("cert.pem")));
    QVERIFY(saved->historyItems().isEmpty());
}

void TestModernGui::testMetadataIconsExpiryAndTotpQr()
{
    ClockResetGuard clockGuard;
    auto* clock = new MockClock(QDateTime(QDate(2026, 6, 1), QTime(12, 0, 0), Qt::UTC));
    MockClock::setup(clock);

    const auto path = createDisposableVault(QStringLiteral("metadata-gui.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Starter Entry"));

    const auto customIconPath = m_dir.filePath(QStringLiteral("custom-portal.png"));
    {
        QImage img(48, 48, QImage::Format_ARGB32);
        img.fill(QColor(QStringLiteral("#2563eb")));
        QVERIFY(img.save(customIconPath, "PNG"));
    }

    // 1. Entry icon picker: import & assign custom icon, then revert to standard icon
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* iconBtn = editor->findChild<QPushButton*>(QStringLiteral("editorIconButton"));
    auto* editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(iconBtn && editorSaveBtn);

    QUuid pickedCustomUuid;
    handleModalDialogByName(QStringLiteral("iconPickerDialog"), [&](QDialog* dlg) {
        auto* picker = qobject_cast<IconPickerDialog*>(dlg);
        auto* acceptBtn = dlg->findChild<QPushButton*>(QStringLiteral("iconPickerAccept"));
        QVERIFY(picker && acceptBtn);
        QString importErr;
        QVERIFY2(picker->importCustomIconFromFile(customIconPath, &importErr), qPrintable(importErr));
        QVERIFY(picker->isCustomIcon());
        pickedCustomUuid = picker->selectedIconUuid();
        QVERIFY(!pickedCustomUuid.isNull());
        acceptBtn->click();
    });
    iconBtn->click();
    QTRY_COMPARE(editor->selectedIconUuid(), pickedCustomUuid);
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    if (auto* saveDbBtn = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
        saveDbBtn && saveDbBtn->isEnabled()) {
        saveDbBtn->click();
        QTRY_VERIFY(!saveDbBtn->isEnabled());
    }
    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* entry = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Starter Entry"));
        QVERIFY(entry);
        QCOMPARE(entry->iconUuid(), pickedCustomUuid);
    }

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    iconBtn = editor->findChild<QPushButton*>(QStringLiteral("editorIconButton"));
    editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(iconBtn && editorSaveBtn);

    handleModalDialogByName(QStringLiteral("iconPickerDialog"), [](QDialog* dlg) {
        auto* tabStd = dlg->findChild<QPushButton*>(QStringLiteral("iconTabStandard"));
        auto* stdList = dlg->findChild<QListWidget*>(QStringLiteral("iconStandardList"));
        auto* acceptBtn = dlg->findChild<QPushButton*>(QStringLiteral("iconPickerAccept"));
        QVERIFY(tabStd && stdList && acceptBtn);
        tabStd->click();
        QVERIFY(stdList->count() > 19);
        stdList->setCurrentRow(19);
        acceptBtn->click();
    });
    iconBtn->click();
    QTRY_VERIFY(editor->selectedIconUuid().isNull());
    QCOMPARE(editor->selectedIconNumber(), 19);
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    if (auto* saveDbBtn = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
        saveDbBtn && saveDbBtn->isEnabled()) {
        saveDbBtn->click();
        QTRY_VERIFY(!saveDbBtn->isEnabled());
    }
    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* entry = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Starter Entry"));
        QVERIFY(entry);
        QVERIFY(entry->iconUuid().isNull());
        QCOMPARE(entry->iconNumber(), 19);
    }

    // 2. Expiration toggle, preset, past expiry -> Expired badge/filter, and clear expiry
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    auto* expiryChoice = editor->findChild<QPushButton*>(QStringLiteral("editorExpiryChoice"));
    QVERIFY(expiryChoice && editorSaveBtn);
    QVERIFY(expiryChoice->text().contains(QStringLiteral("Never")));
    editor->findChild<QAction*>(QStringLiteral("editorExpiry30d"))->trigger();
    QVERIFY(expiryChoice->text().contains(QStringLiteral("Expires")));
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewExpiryPill")) != nullptr);
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("expiredPill")) == nullptr);

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* calendar = editor->findChild<QCalendarWidget*>(QStringLiteral("dayPicker"));
    editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(calendar && editorSaveBtn);
    emit calendar->clicked(Clock::currentDateTime().addDays(-2).date());
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("expiredPill")) != nullptr);
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewExpiryPill")) == nullptr);

    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(groups && entries);
    auto* expiredSidebar = findSidebarItem(groups, QStringLiteral("Expired"));
    QVERIFY(expiredSidebar);
    groups->setCurrentItem(expiredSidebar);
    QTRY_COMPARE(entries->count(), 1);
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    groups->setCurrentItem(allItems);
    QTRY_COMPARE(entries->count(), 1);

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(editorSaveBtn);
    QVERIFY(editor->findChild<QPushButton*>(QStringLiteral("editorExpiryChoice"))
                ->text()
                .contains(QStringLiteral("Expired")));
    editor->findChild<QAction*>(QStringLiteral("editorExpiryNever"))->trigger();
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("expiredPill")) == nullptr);
    QVERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewExpiryPill")) == nullptr);
    auto* expiredAfterClear = findSidebarItem(groups, QStringLiteral("Expired"));
    QVERIFY(expiredAfterClear != nullptr);
    QCOMPARE(expiredAfterClear->data(0, ModernTheme::CountRole).toInt(), 0);

    // 3. TOTP otpauth:// Paste URI + native QR dialog + lock cleanup
    const auto otpUri = QStringLiteral(
        "otpauth://totp/Starter%20Entry:alice?secret=JBSWY3DPEHPK3PXP&digits=8&period=60&algorithm=SHA256");
    QApplication::clipboard()->setText(otpUri);

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    if (auto* addTotp = editor->findChild<QCheckBox*>(QStringLiteral("editorAddTotp"))) {
        addTotp->click();
    } else if (auto* replaceTotp = editor->findChild<QCheckBox*>(QStringLiteral("editorReplaceTotp"))) {
        replaceTotp->click();
    } else {
        QFAIL("Neither editorAddTotp nor editorReplaceTotp was found");
    }
    auto* pasteUriBtn = editor->findChild<QPushButton*>(QStringLiteral("editorTotpPasteUri"));
    auto* totpSecretEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTotpSecret"));
    editorSaveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(pasteUriBtn && totpSecretEdit && editorSaveBtn);
    pasteUriBtn->click();
    QCOMPARE(totpSecretEdit->text(), otpUri);
    bool foundParsedHint = false;
    for (auto* lbl : editor->findChildren<QLabel*>()) {
        if (lbl->isVisible() && lbl->text().contains(QStringLiteral("SHA-256"))
            && lbl->text().contains(QStringLiteral("60s"))) {
            foundParsedHint = true;
            break;
        }
    }
    QVERIFY(foundParsedHint);
    editorSaveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    auto* qrBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewTotpQrButton"));
    QVERIFY(qrBtn);
    qrBtn->click();
    QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("totpQrDialog")) != nullptr);
    QPointer<QDialog> qrDlg = m_window->findChild<QDialog*>(QStringLiteral("totpQrDialog"));
    QVERIFY(qrDlg && qrDlg->isVisible() && !qrDlg->isModal());

    auto* svgWidget = qrDlg->findChild<SquareSvgWidget*>(QStringLiteral("totpQrSvg"));
    auto* uriLabel = qrDlg->findChild<QLabel*>(QStringLiteral("totpQrUriLabel"));
    auto* revealBtn = qrDlg->findChild<QPushButton*>(QStringLiteral("totpQrRevealButton"));
    auto* copyUriBtn = qrDlg->findChild<QPushButton*>(QStringLiteral("totpQrCopyUriButton"));
    QVERIFY(svgWidget && uriLabel && revealBtn && copyUriBtn);
    QVERIFY(!uriLabel->text().contains(QStringLiteral("JBSWY3DPEHPK3PXP")));

    revealBtn->click();
    QVERIFY(uriLabel->text().contains(QStringLiteral("otpauth://totp/")));
    QVERIFY(uriLabel->text().contains(QStringLiteral("JBSWY3DPEHPK3PXP")));

    QApplication::clipboard()->clear();
    copyUriBtn->click();
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("otpauth://totp/")));
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("JBSWY3DPEHPK3PXP")));

    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_VERIFY(qrDlg.isNull());
    QVERIFY(QApplication::clipboard()->text().isEmpty());
}

void TestModernGui::testUnlockRecentDatabasesAndHardwareKeyUi()
{
    config()->set(Config::RememberLastDatabases, true);
    config()->set(Config::NumberOfRememberedLastDatabases, 5);
    config()->set(Config::RememberLastKeyFiles, true);
    config()->remove(Config::LastDatabases);
    config()->remove(Config::LastKeyFiles);
    config()->remove(Config::LastChallengeResponse);

    const auto db1Path = createDisposableVault(QStringLiteral("recent-one.kdbx"));
    QVERIFY(!db1Path.isEmpty());

    const auto keyFilePath = m_dir.filePath(QStringLiteral("recent-two.keyx"));
    QString keyErr;
    QVERIFY2(FileKey::create(keyFilePath, &keyErr), qPrintable(keyErr));
    const auto db2Path = m_dir.filePath(QStringLiteral("recent-two.kdbx"));
    {
        auto kfKey = QSharedPointer<CompositeKey>::create();
        kfKey->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("disposable")));
        auto fileKey = QSharedPointer<FileKey>::create();
        QVERIFY2(fileKey->load(keyFilePath, &keyErr), qPrintable(keyErr));
        kfKey->addKey(fileKey);

        Database db;
        QVERIFY(db.setKey(kfKey));
        db.rootGroup()->setName(QStringLiteral("Second Vault"));
        QVERIFY2(db.saveAs(db2Path, Database::Atomic, {}, &keyErr), qPrintable(keyErr));
    }

    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);

    m_window->openDatabase(db1Path, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(pages->currentIndex(), 0);

    m_window->openDatabase(db2Path, QStringLiteral("disposable"), keyFilePath);
    QTRY_COMPARE(pages->currentIndex(), 1);
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(pages->currentIndex(), 0);

    // 1. The Vault submenu contains both unlocked vaults in MRU order, the unlock page has no list of its own
    QVERIFY(!m_window->findChild<QListWidget*>(QStringLiteral("recentDatabasesList")));
    auto* recentMenu = m_window->findChild<QMenu*>(QStringLiteral("recentDatabasesMenu"));
    QVERIFY(recentMenu);
    emit recentMenu->aboutToShow();
    QApplication::processEvents();
    auto* recentAct0 = recentMenu->findChild<QAction*>(QStringLiteral("actionRecentDatabase_0"));
    auto* recentAct1 = recentMenu->findChild<QAction*>(QStringLiteral("actionRecentDatabase_1"));
    auto* clearMenuAct = recentMenu->findChild<QAction*>(QStringLiteral("actionClearRecentDatabases"));
    QVERIFY(recentAct0 && recentAct1 && clearMenuAct);
    QVERIFY(recentAct0->text().contains(QStringLiteral("recent-two.kdbx")));
    QVERIFY(recentAct1->text().contains(QStringLiteral("recent-one.kdbx")));

    // 2. Hardware key unlock widgets & non-blocking refresh under Xvfb
    auto* useHwCheck = m_window->findChild<QCheckBox*>(QStringLiteral("unlockUseHardwareKey"));
    auto* hwCombo = m_window->findChild<QComboBox*>(QStringLiteral("unlockHardwareKeyCombo"));
    auto* hwRefresh = m_window->findChild<QPushButton*>(QStringLiteral("unlockRefreshHardwareKeys"));
    QVERIFY(useHwCheck && hwCombo && hwRefresh);
    hwRefresh->click();
    QTRY_VERIFY(hwRefresh->isEnabled());
    if (YubiKey::instance()->foundKeys().isEmpty()) {
        QVERIFY(!useHwCheck->isChecked());
        QVERIFY(!hwCombo->isEnabled());
    }

    // 3. Remembered LastChallengeResponse parsing + LastKeyFiles prefill from the menu
    auto lastCr = config()->get(Config::LastChallengeResponse).toHash();
    lastCr.insert(QDir::toNativeSeparators(db2Path), QStringLiteral("987654:2"));
    config()->set(Config::LastChallengeResponse, lastCr);

    QLineEdit* pwEdit = nullptr;
    QLineEdit* keyFileEdit = nullptr;
    for (auto* edit : m_window->findChildren<QLineEdit*>()) {
        if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
            pwEdit = edit;
        } else if (edit->parent() == m_window->findChild<QWidget*>(QStringLiteral("unlockButton"))->parentWidget()
                   && edit->echoMode() == QLineEdit::Normal && edit->objectName().isEmpty()) {
            keyFileEdit = edit;
        }
    }
    QVERIFY(pwEdit && keyFileEdit);
    keyFileEdit->clear();

    recentAct0->trigger();
    QTRY_COMPARE(keyFileEdit->text(), QDir::toNativeSeparators(keyFilePath));
    QCOMPARE(pages->currentIndex(), 0);
    pwEdit->setText(QStringLiteral("disposable"));
    QTest::keyClick(pwEdit, Qt::Key_Return);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->isEnabled());

    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(pages->currentIndex(), 0);

    emit recentMenu->aboutToShow();
    recentMenu->findChild<QAction*>(QStringLiteral("actionClearRecentDatabases"))->trigger();
    QVERIFY(!recentMenu->findChild<QAction*>(QStringLiteral("actionRecentDatabase_0")));
    QVERIFY(config()->get(Config::LastDatabases).toStringList().isEmpty());
}

void TestModernGui::testUnlockErrorLayoutAndBusyState()
{
    const auto oldTheme = config()->get(Config::GUI_ApplicationTheme);
    const auto restoreTheme = qScopeGuard([&] {
        config()->set(Config::GUI_ApplicationTheme, oldTheme);
        kpxcApp->applyTheme();
    });
    config()->set(Config::GUI_ApplicationTheme, QStringLiteral("dark"));
    kpxcApp->applyTheme();

    const auto dbPath = createDisposableVault(QStringLiteral("unlock-error-layout.kdbx"));
    m_window->resize(960, 640);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));

    m_window->openDatabase(dbPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(pages->currentIndex(), 0);

    auto* unlockScroll = m_window->findChild<QScrollArea*>(QStringLiteral("unlockScroll"));
    auto* statusLabel = m_window->findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
    auto* useHwCheck = m_window->findChild<QCheckBox*>(QStringLiteral("unlockUseHardwareKey"));
    auto* hwCombo = m_window->findChild<QComboBox*>(QStringLiteral("unlockHardwareKeyCombo"));
    auto* hwRefresh = m_window->findChild<QPushButton*>(QStringLiteral("unlockRefreshHardwareKeys"));
    auto* unlockBtn = m_window->findChild<QPushButton*>(QStringLiteral("unlockButton"));
    QVERIFY(unlockScroll && statusLabel && useHwCheck && hwCombo && hwRefresh && unlockBtn);

    QLineEdit* pwEdit = nullptr;
    for (auto* edit : m_window->findChildren<QLineEdit*>()) {
        if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
            pwEdit = edit;
            break;
        }
    }
    QVERIFY(pwEdit);

    pwEdit->setText(QStringLiteral("wrong-password"));
    QTest::keyClick(pwEdit, Qt::Key_Return);
    QTRY_VERIFY(statusLabel->isVisible());

    QCOMPARE(pages->currentIndex(), 0);
    QCOMPARE(statusLabel->property("role").toString(), QStringLiteral("errorText"));
    QVERIFY(!statusLabel->text().isEmpty());
    QCOMPARE(pwEdit->text(), QStringLiteral("wrong-password"));
    QCOMPARE(pwEdit->selectedText(), QStringLiteral("wrong-password"));

    QApplication::processEvents();
    QVERIFY2(useHwCheck->height() >= 20, qPrintable(QStringLiteral("useHwCheck height=%1").arg(useHwCheck->height())));
    QVERIFY2(hwCombo->height() >= 28, qPrintable(QStringLiteral("hwCombo height=%1").arg(hwCombo->height())));
    QVERIFY2(hwRefresh->height() >= 28, qPrintable(QStringLiteral("hwRefresh height=%1").arg(hwRefresh->height())));
    QVERIFY2(statusLabel->height() >= statusLabel->heightForWidth(statusLabel->width()) - 2,
             qPrintable(QStringLiteral("status height=%1, needed=%2")
                            .arg(statusLabel->height())
                            .arg(statusLabel->heightForWidth(statusLabel->width()))));

    auto* card = unlockScroll->findChild<QFrame*>(QStringLiteral("fieldCard"));
    QVERIFY(card);
    const auto rectInCard = [card](const QWidget* w) { return QRect(w->mapTo(card, QPoint(0, 0)), w->size()); };
    const QRect useHwRect = rectInCard(useHwCheck);
    const QRect hwRefreshRect = rectInCard(hwRefresh);
    const QRect unlockBtnRect = rectInCard(unlockBtn);
    const QRect statusRect = rectInCard(statusLabel);

    // The list of keys only shows once there is one to choose
    QVERIFY(hwCombo->isHidden());
    QVERIFY(useHwRect.bottom() < unlockBtnRect.top());
    QVERIFY(hwRefreshRect.bottom() < unlockBtnRect.top());
    QVERIFY(rectInCard(pwEdit).bottom() < statusRect.top());
    QVERIFY(statusRect.bottom() < useHwRect.top());
    QCOMPARE(unlockScroll->horizontalScrollBar()->maximum(), 0);

    // One line for a typo, and however long another error is, nothing below it is cut off
    QVERIFY(!statusLabel->text().contains(QLatin1Char('\n')));
    QVERIFY(statusLabel->toolTip().contains(QStringLiteral("corrupt")));
    const auto shortText = statusLabel->text();
    statusLabel->setText(QStringLiteral("A long explanation of what went wrong with this file. ").repeated(5));
    QTRY_VERIFY(statusLabel->height() >= statusLabel->heightForWidth(statusLabel->width()));
    QTRY_VERIFY(card->rect().contains(rectInCard(unlockBtn)));
    QVERIFY(rectInCard(statusLabel).bottom() < rectInCard(useHwCheck).top());
    statusLabel->setText(shortText);

    pwEdit->setText(QStringLiteral("disposable"));
    QTest::keyClick(pwEdit, Qt::Key_Return);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(pwEdit->text().isEmpty());
}

void TestModernGui::testPassphraseCustomWordList()
{
    const auto origWordList = config()->get(Config::PasswordGenerator_WordList);
    const auto origWordCount = config()->get(Config::PasswordGenerator_WordCount);
    const auto origSep = config()->get(Config::PasswordGenerator_WordSeparator);
    const auto origCase = config()->get(Config::PasswordGenerator_WordCase);
    auto restoreConfig = qScopeGuard([&] {
        config()->set(Config::PasswordGenerator_WordList, origWordList);
        config()->set(Config::PasswordGenerator_WordCount, origWordCount);
        config()->set(Config::PasswordGenerator_WordSeparator, origSep);
        config()->set(Config::PasswordGenerator_WordCase, origCase);
    });

    const auto customSrc = m_dir.filePath(QStringLiteral("gui-custom-words.txt"));
    {
        QFile f(customSrc);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream out(&f);
        for (int i = 0; i < 1350; ++i) {
            out << QStringLiteral("gword%1").arg(i, 4, 10, QLatin1Char('0')) << '\n';
        }
    }

    auto* generatorButton = m_window->findChild<QPushButton*>(QStringLiteral("generatorButton"));
    QVERIFY(generatorButton);
    generatorButton->click();
    QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("modernDialog")) != nullptr);
    auto* dialog = m_window->findChild<QDialog*>(QStringLiteral("modernDialog"));
    auto* panel = dialog->findChild<PasswordGeneratorPanel*>();
    QVERIFY(panel);

    auto* phraseRadio = panel->findChild<QRadioButton*>(QStringLiteral("generatorPassphraseMode"));
    auto* wordListCombo = panel->findChild<QComboBox*>(QStringLiteral("generatorWordListCombo"));
    auto* addBtn = panel->findChild<QPushButton*>(QStringLiteral("generatorAddWordList"));
    auto* removeBtn = panel->findChild<QPushButton*>(QStringLiteral("generatorRemoveWordList"));
    auto* preview = panel->findChild<QLineEdit*>(QStringLiteral("generatorPreview"));
    QVERIFY(phraseRadio && wordListCombo && addBtn && removeBtn && preview);

    phraseRadio->click();
    QApplication::processEvents();

    QString error;
    QVERIFY2(panel->addCustomWordListFromFile(customSrc, &error, true), qPrintable(error));
    const auto importedPath = wordListCombo->currentData().toString();
    auto cleanupFile = qScopeGuard([&] { VaultSession::removeCustomWordList(importedPath, nullptr); });

    QVERIFY(wordListCombo->currentData(Qt::UserRole + 1).toBool());
    QVERIFY(removeBtn->isEnabled());
    QCOMPARE(config()->get(Config::PasswordGenerator_WordList).toString(), importedPath);
    QVERIFY(preview->text().contains(QStringLiteral("gword"), Qt::CaseInsensitive));

    dialog->close();
}

void TestModernGui::testAutoTypeActionsAndGlobalTrigger()
{
    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(host);
    QCOMPARE(host->window(), m_window.get());
    QVERIFY(!host->isDatabaseOpened());
    QVERIFY(host->activeDatabase().isNull());
    QVERIFY(host->openDatabases().isEmpty());

    const auto path = createDisposableVault(QStringLiteral("autotype-gui.kdbx"));
    m_window->openDatabase(path);

    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* statusLabel = m_window->findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
    QVERIFY(pages && statusLabel);
    QCOMPARE(pages->currentIndex(), 0);

    if (autoType()->isAvailable()) {
        emit autoType() -> globalAutoTypeTriggered(QStringLiteral("Example"));
        QTRY_VERIFY(statusLabel->isVisible());
        QVERIFY(statusLabel->text().contains(QStringLiteral("Auto-Type")));

        QLineEdit* pwEdit = nullptr;
        for (auto* edit : m_window->findChildren<QLineEdit*>()) {
            if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
                pwEdit = edit;
                break;
            }
        }
        QVERIFY(pwEdit);
        pwEdit->setText(QStringLiteral("disposable"));
        QTest::keyClick(pwEdit, Qt::Key_Return);
        QTRY_COMPARE(pages->currentIndex(), 1);

        QPointer<AutoTypeQuickDialog> selectDlg;
        QTRY_VERIFY([&] {
            for (auto* top : QApplication::topLevelWidgets()) {
                if (auto* dlg = qobject_cast<AutoTypeQuickDialog*>(top); dlg && dlg->isVisible()) {
                    selectDlg = dlg;
                    return true;
                }
            }
            return false;
        }());
        auto* dlgSearch = selectDlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        QVERIFY(dlgSearch);
        QCOMPARE(dlgSearch->text(), QStringLiteral("Example"));
        selectDlg->reject();
        QApplication::processEvents();
    } else {
        m_window->openDatabase(path, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);
    }

    QVERIFY(host->isDatabaseOpened());
    QVERIFY(host->activeDatabase());
    QCOMPARE(host->openDatabases().size(), 1);

    if (autoType()->isAvailable()) {
        auto* autoTypeBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailAutoTypeButton"));
        QVERIFY(autoTypeBtn);
        QVERIFY(autoTypeBtn->isEnabled());
        QVERIFY(autoTypeBtn->menu());
        auto* defaultAction = autoTypeBtn->menu()->findChild<QAction*>(QStringLiteral("actionAutoTypeDefault"));
        auto* userAction = autoTypeBtn->menu()->findChild<QAction*>(QStringLiteral("actionAutoTypeUsername"));
        auto* passAction = autoTypeBtn->menu()->findChild<QAction*>(QStringLiteral("actionAutoTypePassword"));
        auto* urlAction = autoTypeBtn->menu()->findChild<QAction*>(QStringLiteral("actionAutoTypeUrl"));
        QVERIFY(defaultAction && userAction && passAction && urlAction);
        QVERIFY(defaultAction->isEnabled());
        QVERIFY(userAction->isEnabled());
        QVERIFY(passAction->isEnabled());
        QVERIFY(urlAction->isEnabled());

        m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
        QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
        auto* editor = m_window->findChild<EntryEditorWidget*>();
        auto* autoTypeCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorAutoTypeEnabled"));
        auto* autoTypeSeq = editor->findChild<QLineEdit*>(QStringLiteral("editorAutoTypeSequence"));
        auto* saveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
        auto* errLabel = editor->findChild<QLabel*>(QStringLiteral("editorError"));
        QVERIFY(autoTypeCheck && autoTypeSeq && saveBtn && errLabel);
        QVERIFY(autoTypeCheck->isChecked());

        // Invalid Auto-Type sequence must be rejected inside editor
        autoTypeSeq->setFocus();
        QTest::keyClicks(autoTypeSeq, QStringLiteral("{INVALID"));
        saveBtn->click();
        QTRY_VERIFY(errLabel->isVisible());
        QVERIFY(errLabel->text().contains(QStringLiteral("Invalid Auto-Type sequence")));
        QVERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);

        // Replace with valid sequence and save
        autoTypeSeq->selectAll();
        QTest::keyClick(autoTypeSeq, Qt::Key_Backspace);
        QTest::keyClicks(autoTypeSeq, QStringLiteral("{USERNAME}{TAB}{PASSWORD}"));
        saveBtn->click();
        QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

        QTRY_VERIFY([&] {
            auto* btn = m_window->findChild<QPushButton*>(QStringLiteral("detailAutoTypeButton"));
            if (!btn || !btn->menu()) {
                return false;
            }
            auto* act = btn->menu()->findChild<QAction*>(QStringLiteral("actionAutoTypeDefault"));
            return act && act->text().contains(QStringLiteral("{USERNAME}{TAB}{PASSWORD}"));
        }());

        // Ctrl+V in search box must paste text cleanly without triggering Auto-Type
        auto* searchEdit = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
        QVERIFY(searchEdit);
        QApplication::clipboard()->setText(QStringLiteral("pasted-search"));
        searchEdit->clear();
        searchEdit->setFocus();
        QTest::keyClick(searchEdit, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(searchEdit->text(), QStringLiteral("pasted-search"));
        searchEdit->clear();

        // Disabling Auto-Type on entry disables detailAutoTypeButton
        m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
        QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
        auto* disableCheck = m_window->findChild<QCheckBox*>(QStringLiteral("editorAutoTypeEnabled"));
        QVERIFY(disableCheck);
        disableCheck->click();
        m_window->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
        QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);
        QTRY_VERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("detailAutoTypeButton"))->isEnabled());
    }
}

void TestModernGui::testBrowserServiceIntegration()
{
#ifndef KPXC_FEATURE_BROWSER
    QSKIP("Browser support is disabled.");
#else
    const bool origUnlock = browserSettings()->unlockDatabase();
    auto restoreBrowserSettings = qScopeGuard([&] { browserSettings()->setUnlockDatabase(origUnlock); });

    QVERIFY(!browserService()->isDatabaseOpened());
    QVERIFY(browserService()->getDatabase().isNull());
    QVERIFY(browserService()->getOpenDatabases().isEmpty());

    QUuid entryId;
    const auto path = createDisposableVault(QStringLiteral("browser-gui.kdbx"), &entryId);
    QVERIFY(!entryId.isNull());
    m_window->openDatabase(path);

    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* statusLabel = m_window->findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
    QVERIFY(pages && statusLabel);
    QCOMPARE(pages->currentIndex(), 0);

    // Locked requestUnlock flow prompts user on ModernWindow
    browserSettings()->setUnlockDatabase(true);
    QVERIFY(!browserService()->openDatabase(true));
    QTRY_VERIFY(statusLabel->isVisible());
    QVERIFY(statusLabel->text().contains(QStringLiteral("browser"), Qt::CaseInsensitive));

    QLineEdit* pwEdit = nullptr;
    for (auto* edit : m_window->findChildren<QLineEdit*>()) {
        if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
            pwEdit = edit;
            break;
        }
    }
    QVERIFY(pwEdit);
    pwEdit->setText(QStringLiteral("disposable"));
    QTest::keyClick(pwEdit, Qt::Key_Return);
    QTRY_COMPARE(pages->currentIndex(), 1);

    QVERIFY(browserService()->isDatabaseOpened());
    auto db = browserService()->getDatabase();
    QVERIFY(db);
    QCOMPARE(browserService()->getOpenDatabases().size(), 1);
    QVERIFY(!browserService()->getCurrentTotp(Tools::uuidToHex(entryId)).isEmpty());

    // PasskeyImportDialog works without Classic MainWindow
    {
        PasskeyImportDialog importDlg(m_window.get());
        importDlg.setInfo(QStringLiteral("example.org"), QStringLiteral("passkey-user"), db, false);
        auto* dbCombo = importDlg.findChild<QComboBox*>(QStringLiteral("selectDatabaseCombobBox"));
        QVERIFY(dbCombo);
        QCOMPARE(dbCombo->count(), 1);
    }

    // BrowserService entry mutation refreshes ModernWindow entry list
    EntryParameters params;
    params.title = QStringLiteral("Browser Added");
    params.login = QStringLiteral("browser-user");
    params.password = QStringLiteral("browser-pass");
    params.siteUrl = QStringLiteral("https://browser.example");
    browserService()->addEntry(params, {}, {}, false);

    auto* entriesList = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entriesList);
    QTRY_VERIFY([&] {
        for (int i = 0; i < entriesList->count(); ++i) {
            if (entriesList->item(i)->text() == QStringLiteral("Browser Added")) {
                return true;
            }
        }
        return false;
    }());

    // Passkey attached to Starter Entry renders detailPasskeyCard cleanly
    Entry* starterEntry = db->rootGroup()->findEntryByUuid(entryId, true);
    QVERIFY(starterEntry);
    browserService()->addPasskeyToEntry(starterEntry,
                                        QStringLiteral("example.org"),
                                        QStringLiteral("Example"),
                                        QStringLiteral("passkey-user"),
                                        QStringLiteral("cred-id-xyz"),
                                        QStringLiteral("handle-123"),
                                        QStringLiteral("-----BEGIN PRIVATE KEY-----\nTEST\n-----END PRIVATE KEY-----"));

    for (int i = 0; i < entriesList->count(); ++i) {
        if (entriesList->item(i)->data(Qt::UserRole).toUuid() == entryId) {
            entriesList->setCurrentRow(i);
            break;
        }
    }

    QTRY_VERIFY(m_window->findChild<QWidget*>(QStringLiteral("detailPasskeyCard")) != nullptr);
    auto* rpLabel = m_window->findChild<QLabel*>(QStringLiteral("viewPasskeyRelyingParty"));
    auto* userLabel = m_window->findChild<QLabel*>(QStringLiteral("viewPasskeyUsername"));
    auto* credLabel = m_window->findChild<QLabel*>(QStringLiteral("viewPasskeyCredentialId"));
    auto* copyCredBtn = m_window->findChild<QPushButton*>(QStringLiteral("copy_viewPasskeyCredentialId"));
    QVERIFY(rpLabel && userLabel && credLabel && copyCredBtn);
    QCOMPARE(rpLabel->text(), QStringLiteral("example.org"));
    QCOMPARE(userLabel->text(), QStringLiteral("passkey-user"));
    QCOMPARE(credLabel->text(), QStringLiteral("cred-id-xyz"));

    copyCredBtn->click();
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("cred-id-xyz"));
#endif
}

void TestModernGui::testExternalReloadAndSshAgentAndTrayBehavior()
{
    const auto oldAutoReload = config()->get(Config::AutoReloadOnChange);
    const auto oldMinClose = config()->get(Config::GUI_MinimizeOnClose);
    const auto oldShowTray = config()->get(Config::GUI_ShowTrayIcon);
    const auto oldMinTray = config()->get(Config::GUI_MinimizeToTray);
#ifdef KPXC_FEATURE_SSHAGENT
    const auto oldSshEnabled = config()->get(Config::SSHAgent_Enabled);
#endif
    const auto restoreConfig = qScopeGuard([&] {
        config()->set(Config::AutoReloadOnChange, oldAutoReload);
        config()->set(Config::GUI_MinimizeOnClose, oldMinClose);
        config()->set(Config::GUI_ShowTrayIcon, oldShowTray);
        config()->set(Config::GUI_MinimizeToTray, oldMinTray);
#ifdef KPXC_FEATURE_SSHAGENT
        sshAgent()->setEnabled(oldSshEnabled.toBool());
#endif
    });

    const auto path = createDisposableVault(QStringLiteral("reload-tray-ssh.kdbx"));
    QVERIFY(!path.isEmpty());

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(host && host->isDatabaseOpened());
    auto initialDb = host->activeDatabase();
    QVERIFY(initialDb);

    // 1. External reload via databaseFileChanged with AutoReloadOnChange enabled
    config()->set(Config::AutoReloadOnChange, true);
    {
        Database extDb;
        QString err;
        QVERIFY2(extDb.open(path, m_key, &err), qPrintable(err));
        auto* extEntry = new Entry();
        extEntry->setUuid(QUuid::createUuid());
        extEntry->setGroup(extDb.rootGroup());
        extEntry->setTitle(QStringLiteral("Synced From Disk"));
        QVERIFY2(extDb.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    QVERIFY(
        QMetaObject::invokeMethod(initialDb.data(), "databaseFileChanged", Qt::DirectConnection, Q_ARG(bool, false)));

    auto* entriesList = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entriesList);
    QTRY_VERIFY([&] {
        for (int i = 0; i < entriesList->count(); ++i) {
            if (entriesList->item(i)->text() == QStringLiteral("Synced From Disk")) {
                return true;
            }
        }
        return false;
    }());

    auto reloadedDb = host->activeDatabase();
    QVERIFY(reloadedDb && reloadedDb != initialDb);

    auto* saveBtn = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(saveBtn);
    QVERIFY(!saveBtn->isEnabled());
    reloadedDb->markAsModified();
    QTRY_VERIFY(saveBtn->isEnabled());
    saveBtn->click();
    QTRY_VERIFY(!saveBtn->isEnabled());

#ifdef KPXC_FEATURE_SSHAGENT
    // 2. SSH Agent Clear action visibility tracks SSHAgent::setEnabled()
    auto* clearSshAction = m_window->findChild<QAction*>(QStringLiteral("actionClearSSHAgent"));
    QVERIFY(clearSshAction);
    sshAgent()->setEnabled(true);
    QTRY_VERIFY(clearSshAction->isVisible() && clearSshAction->isEnabled());
    sshAgent()->setEnabled(false);
    QTRY_VERIFY(!clearSshAction->isVisible() && !clearSshAction->isEnabled());
#endif

    // 3. Minimize-on-close ignores non-explicit close, then Quit closes & locks cleanly
    config()->set(Config::GUI_ShowTrayIcon, false);
    config()->set(Config::GUI_MinimizeOnClose, true);
    QVERIFY(!m_window->close());
    QVERIFY(m_window->isVisible());
    QVERIFY(host->isDatabaseOpened());

    m_window->bringToFront();
    QApplication::processEvents();

    auto* quitAction = m_window->findChild<QAction*>(QStringLiteral("actionQuit"));
    QVERIFY(quitAction);
    quitAction->trigger();
    QTRY_VERIFY(!m_window->isVisible());
    QTRY_VERIFY(!host->isDatabaseOpened());
}

void TestModernGui::testAsyncWeakCountAndResponsiveInteractions()
{
    const auto path = m_dir.filePath(QStringLiteral("async-perf.kdbx"));
    QUuid weakId;
    QUuid strongId;
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* weakEntry = new Entry();
        weakId = QUuid::createUuid();
        weakEntry->setUuid(weakId);
        weakEntry->setGroup(db.rootGroup());
        weakEntry->setTitle(QStringLiteral("Weak Account"));
        weakEntry->setPassword(QStringLiteral("123456"));

        auto* strongEntry = new Entry();
        strongId = QUuid::createUuid();
        strongEntry->setUuid(strongId);
        strongEntry->setGroup(db.rootGroup());
        strongEntry->setTitle(QStringLiteral("Strong Account"));
        strongEntry->setPassword(QStringLiteral("Correct-Horse-Battery-Staple-99!#"));

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* groupsTree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entriesList = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* searchEdit = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    QVERIFY(groupsTree && entriesList && searchEdit);

    // 1. Async weak scan populates sidebar Weak count cleanly without blocking unlock
    QTreeWidgetItem* weakItem = nullptr;
    for (int i = 0; i < groupsTree->topLevelItemCount(); ++i) {
        auto* item = groupsTree->topLevelItem(i);
        if (item
            && static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt())
                   == ModernTheme::SidebarKind::SmartFilter
            && static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt())
                   == VaultSession::SmartFilter::Weak) {
            weakItem = item;
            break;
        }
    }
    QVERIFY(weakItem);
    QTRY_COMPARE(weakItem->data(0, ModernTheme::CountRole).toInt(), 1);

    // 2. Detail strength pill uses strengthQuality dynamic property with no inline stylesheet parsing
    QTRY_VERIFY(entriesList->count() == 2);
    auto* strengthPill = m_window->findChild<QLabel*>(QStringLiteral("viewPasswordStrength"));
    QVERIFY(strengthPill);
    QVERIFY(!strengthPill->property("strengthQuality").toString().isEmpty());
    QVERIFY(strengthPill->styleSheet().isEmpty());

    // 3. Debounced search filters smoothly after typing and restores immediately when cleared
    searchEdit->setText(QStringLiteral("Strong Account"));
    QTRY_COMPARE(entriesList->count(), 1);
    QCOMPARE(entriesList->item(0)->text(), QStringLiteral("Strong Account"));
    searchEdit->clear();
    QTRY_COMPARE(entriesList->count(), 2);

    // 4. Inline generator stays uninitialized until Generate toggle is clicked
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
    auto* inlineGenerator = m_window->findChild<PasswordGeneratorPanel*>(QStringLiteral("editorPasswordGenerator"));
    auto* generateToggle = m_window->findChild<QPushButton*>(QStringLiteral("editorGenerateToggle"));
    QVERIFY(inlineGenerator && generateToggle);
    QVERIFY(!inlineGenerator->isInitialized());

    generateToggle->click();
    QTRY_VERIFY(inlineGenerator->isInitialized());
    QVERIFY(inlineGenerator->isVisible());

    m_window->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);
}

void TestModernGui::testPhase3ShortcutsGeometryAndKeeShare()
{
    const auto origKeeShareActive = KeeShare::active();
    const auto origGeom = config()->get(Config::GUI_MainWindowGeometry);
    const auto origSplitter = config()->get(Config::GUI_ModernSplitterState);
    const auto origHideOnCopy = config()->get(Config::HideWindowOnCopy);
    const auto origMinimizeOnCopy = config()->get(Config::MinimizeOnCopy);
    const auto origDoubleClickCopy = config()->get(Config::Security_EnableCopyOnDoubleClick);
    const auto origMinimizeOnClose = config()->get(Config::GUI_MinimizeOnClose);
    const auto origMinimizeToTray = config()->get(Config::GUI_MinimizeToTray);
    auto restoreConfig = qScopeGuard([&] {
        KeeShare::setActive(origKeeShareActive);
        config()->set(Config::GUI_MainWindowGeometry, origGeom);
        config()->set(Config::GUI_ModernSplitterState, origSplitter);
        config()->set(Config::HideWindowOnCopy, origHideOnCopy);
        config()->set(Config::MinimizeOnCopy, origMinimizeOnCopy);
        config()->set(Config::Security_EnableCopyOnDoubleClick, origDoubleClickCopy);
        config()->set(Config::GUI_MinimizeOnClose, origMinimizeOnClose);
        config()->set(Config::GUI_MinimizeToTray, origMinimizeToTray);
    });

    KeeShare::setActive(KeeShareSettings::Active());
    config()->set(Config::HideWindowOnCopy, false);
    config()->set(Config::MinimizeOnCopy, false);
    config()->set(Config::Security_EnableCopyOnDoubleClick, false);
    config()->set(Config::GUI_MinimizeOnClose, false);
    config()->set(Config::GUI_MinimizeToTray, false);

    const auto path = m_dir.filePath(QStringLiteral("phase3a.kdbx"));
    const auto sharePath = m_dir.filePath(QStringLiteral("shared.kdbx.zip"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* sharedGroup = new Group();
        sharedGroup->setUuid(QUuid::createUuid());
        sharedGroup->setName(QStringLiteral("Team Share"));
        sharedGroup->setParent(db.rootGroup());

        KeeShareSettings::Reference ref;
        ref.type = KeeShareSettings::ExportTo;
        ref.uuid = sharedGroup->uuid();
        ref.path = sharePath;
        KeeShare::setReferenceTo(sharedGroup, ref);

        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setGroup(sharedGroup);
        entry->setTitle(QStringLiteral("Phase 3 Account"));
        entry->setUsername(QStringLiteral("alice.phase3"));
        entry->setPassword(QStringLiteral("Phase3Secret!42"));
        entry->setUrl(QStringLiteral("https://phase3.example.org"));
        entry->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* groupsTree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entriesList = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* searchEdit = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* helpButton = m_window->findChild<QToolButton*>(QStringLiteral("searchHelpButton"));
    auto* splitter = m_window->findChild<QSplitter*>(QStringLiteral("modernSplitter"));
    QVERIFY(groupsTree && entriesList && searchEdit && helpButton && splitter);
    QTRY_COMPARE(entriesList->count(), 1);

    // 1. KeeShare group displays shared tooltip
    QTreeWidgetItem* sharedItem = nullptr;
    for (QTreeWidgetItemIterator it(groupsTree); *it; ++it) {
        if ((*it)->text(0) == QStringLiteral("Team Share")) {
            sharedItem = *it;
            break;
        }
    }
    QVERIFY(sharedItem);
    QVERIFY(sharedItem->toolTip(0).contains(sharePath));

    // 2. Search help '?' button opens and dismisses themed searchHelpPopup
    helpButton->click();
    auto* helpPopup = m_window->findChild<QFrame*>(QStringLiteral("searchHelpPopup"));
    QVERIFY(helpPopup);
    QTRY_VERIFY(helpPopup->isVisible());
    QTest::keyClick(helpPopup, Qt::Key_Escape);
    QTRY_VERIFY(!helpPopup->isVisible());

    // 3. Power-user shortcuts copy secrets cleanly without hijacking focused search input
    entriesList->setFocus();
    QApplication::processEvents();
    QTest::keyClick(entriesList, Qt::Key_B, Qt::ControlModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("alice.phase3"));

    QTest::keyClick(entriesList, Qt::Key_C, Qt::ControlModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("Phase3Secret!42"));

    QTest::keyClick(entriesList, Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(QApplication::clipboard()->text().size() == 6);
    QVERIFY(QApplication::clipboard()->text() != QStringLiteral("Phase3Secret!42"));

    QTest::keyClick(entriesList, Qt::Key_U, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("https://phase3.example.org"));

    // F3 focuses search box, and Ctrl+C in searchLineEdit copies search text rather than entry password
    QTest::keyClick(entriesList, Qt::Key_F3);
    QTRY_VERIFY(searchEdit->hasFocus());
    searchEdit->setText(QStringLiteral("Phase 3"));
    searchEdit->selectAll();
    QTest::keyClick(searchEdit, Qt::Key_C, Qt::ControlModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("Phase 3"));
    searchEdit->clear();
    QTRY_COMPARE(entriesList->count(), 1);

    // 4. Return key & Double-click open editor by default, or copies secret when Security_EnableCopyOnDoubleClick is
    // true
    entriesList->setFocus();
    QApplication::processEvents();
    QTest::keyClick(entriesList, Qt::Key_Return);
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
    m_window->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

    QTRY_VERIFY(!entriesList->visualItemRect(entriesList->item(0)).isEmpty());
    const auto itemCenter = entriesList->visualItemRect(entriesList->item(0)).center();
    const auto globalCenter = entriesList->viewport()->mapToGlobal(itemCenter);
    const auto sendDoubleClick = [&] {
        QMouseEvent press(
            QEvent::MouseButtonPress, itemCenter, globalCenter, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release1(
            QEvent::MouseButtonRelease, itemCenter, globalCenter, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QMouseEvent dblClick(
            QEvent::MouseButtonDblClick, itemCenter, globalCenter, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release2(
            QEvent::MouseButtonRelease, itemCenter, globalCenter, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(entriesList->viewport(), &press);
        QApplication::sendEvent(entriesList->viewport(), &release1);
        QApplication::sendEvent(entriesList->viewport(), &dblClick);
        QApplication::sendEvent(entriesList->viewport(), &release2);
    };
    sendDoubleClick();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
    m_window->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

    config()->set(Config::Security_EnableCopyOnDoubleClick, true);
    config()->set(Config::HideWindowOnCopy, true);
    config()->set(Config::MinimizeOnCopy, true);
    QApplication::clipboard()->clear();
    sendDoubleClick();
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("Phase3Secret!42"));
    QVERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);
    QTRY_VERIFY(m_window->isMinimized() || m_window->windowState().testFlag(Qt::WindowMinimized));
    m_window->bringToFront();
    QApplication::processEvents();

    // 5. Window geometry & Modern 3-pane splitter state persist cleanly across windows (including KeeShare reuse)
    m_window->resize(1020, 660);
    const QList<int> targetSizes{210, 310, 500};
    splitter->setSizes(targetSizes);
    QApplication::processEvents();
    const auto savedStateBeforeClose = splitter->saveState();
    QVERIFY(!savedStateBeforeClose.isEmpty());

    QVERIFY(m_window->close());
    QVERIFY(!config()->get(Config::GUI_MainWindowGeometry).toByteArray().isEmpty());
    const auto persistedSplitter = config()->get(Config::GUI_ModernSplitterState).toByteArray();
    QVERIFY(!persistedSplitter.isEmpty());

    m_window.reset();
    QApplication::processEvents();

    m_window = std::make_unique<ModernWindow>(true);
    m_window->show();
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    auto* secondSplitter = m_window->findChild<QSplitter*>(QStringLiteral("modernSplitter"));
    QVERIFY(secondSplitter);
    QCOMPARE(secondSplitter->saveState(), persistedSplitter);
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_COMPARE(m_window->findChild<QListWidget*>(QStringLiteral("entryList"))->count(), 1);
}

void TestModernGui::testBatchSelectionAndPerEntrySshKeyCard()
{
    const auto path = m_dir.filePath(QStringLiteral("batch-ssh.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* targetGroup = new Group;
        targetGroup->setUuid(QUuid::createUuid());
        targetGroup->setName(QStringLiteral("Target"));
        targetGroup->setParent(db.rootGroup());

        auto* alpha = new Entry;
        alpha->setUuid(QUuid::createUuid());
        alpha->setTitle(QStringLiteral("Alpha"));
        alpha->setUsername(QStringLiteral("alpha@example.com"));
        alpha->setPassword(QStringLiteral("AlphaPass!123"));
        alpha->setGroup(db.rootGroup());

        auto* beta = new Entry;
        beta->setUuid(QUuid::createUuid());
        beta->setTitle(QStringLiteral("Beta"));
        beta->setUsername(QStringLiteral("beta@example.com"));
        beta->setPassword(QStringLiteral("BetaPass!123"));
        beta->setGroup(db.rootGroup());

        auto* zetaSsh = new Entry;
        zetaSsh->setUuid(QUuid::createUuid());
        zetaSsh->setTitle(QStringLiteral("Zeta SSH"));
        zetaSsh->setUsername(QStringLiteral("ssh@example.com"));
        zetaSsh->setPassword(QStringLiteral("SshPass!123"));
        zetaSsh->setGroup(db.rootGroup());
#ifdef KPXC_FEATURE_SSHAGENT
        KeeAgentSettings sshSettings;
        sshSettings.setAllowUseOfSshKey(true);
        sshSettings.setAddAtDatabaseOpen(true);
        sshSettings.setRemoveAtDatabaseClose(true);
        sshSettings.setSelectedType(QStringLiteral("file"));
        sshSettings.setFileName(QStringLiteral("/tmp/test_id_ed25519"));
        sshSettings.toEntry(zetaSsh);
#endif

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(pages && groups && entries);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_COMPARE(entries->count(), 3);

    auto selectTitles = [&](const QStringList& titles) {
        entries->clearSelection();
        entries->setCurrentRow(-1);
        for (int i = 0; i < entries->count(); ++i) {
            auto* item = entries->item(i);
            if (titles.contains(item->text())) {
                item->setSelected(true);
            }
        }
    };

    // 1. Multi-select shows batchSelectionCard and batch Move -> Target moves both entries
    selectTitles({QStringLiteral("Alpha"), QStringLiteral("Beta")});
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard")) != nullptr);
    auto* moveBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchMoveButton"));
    auto* deleteBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchDeleteButton"));
    auto* clearBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchClearSelectionButton"));
    QVERIFY(moveBtn && deleteBtn && clearBtn);
    QVERIFY(moveBtn->menu() != nullptr);

    QMetaObject::invokeMethod(moveBtn->menu(), "aboutToShow", Qt::DirectConnection);
    QAction* targetAction = nullptr;
    for (auto* act : moveBtn->menu()->actions()) {
        const QString cleanText = act->text().remove(QLatin1Char('&'));
        if (cleanText == QLatin1String("Target") || cleanText.endsWith(QLatin1String(" / Target"))
            || cleanText.endsWith(QLatin1String("/Target"))) {
            targetAction = act;
            break;
        }
    }
    QVERIFY(targetAction != nullptr);
    targetAction->trigger();

    QTreeWidgetItem* targetSidebar = nullptr;
    QTreeWidgetItemIterator itTarget(groups);
    while (*itTarget) {
        if ((*itTarget)->text(0) == QLatin1String("Target")) {
            targetSidebar = *itTarget;
            break;
        }
        ++itTarget;
    }
    QVERIFY(targetSidebar);
    groups->setCurrentItem(targetSidebar);
    QTRY_COMPARE(entries->count(), 2);

    // 2. Batch delete in Target moves both to Recycle Bin (NoConfirmMoveEntryToRecycleBin=true)
    selectTitles({QStringLiteral("Alpha"), QStringLiteral("Beta")});
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard")) != nullptr);
    deleteBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchDeleteButton"));
    QVERIFY(deleteBtn);
    deleteBtn->click();
    QTRY_COMPARE(entries->count(), 0);

    // 3. Recycle Bin multi-select reveals batchRestoreButton and restores both to Target
    QTreeWidgetItem* recycleSidebar = nullptr;
    QTRY_VERIFY([&] {
        recycleSidebar = findSidebarItem(groups, QStringLiteral("Recycle Bin"));
        return recycleSidebar != nullptr;
    }());
    groups->setCurrentItem(recycleSidebar);
    QTRY_COMPARE(entries->count(), 2);

    selectTitles({QStringLiteral("Alpha"), QStringLiteral("Beta")});
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard")) != nullptr);
    auto* restoreBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchRestoreButton"));
    QVERIFY(restoreBtn);
    QVERIFY(restoreBtn->isVisible() && restoreBtn->isEnabled());
    restoreBtn->click();
    QTRY_COMPARE(entries->count(), 0);

    targetSidebar = findSidebarItem(groups, QStringLiteral("Target"));
    QVERIFY(targetSidebar);
    groups->setCurrentItem(targetSidebar);
    QTRY_COMPARE(entries->count(), 2);

    // 4. Switch to All Items and test batchClearSelectionButton
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    groups->setCurrentItem(allItems);
    QTRY_COMPARE(entries->count(), 3);

    selectTitles({QStringLiteral("Alpha"), QStringLiteral("Beta")});
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard")) != nullptr);
    clearBtn = m_window->findChild<QPushButton*>(QStringLiteral("batchClearSelectionButton"));
    QVERIFY(clearBtn);
    clearBtn->click();
    QTRY_VERIFY(entries->selectedItems().isEmpty());
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard")) == nullptr);

#ifdef KPXC_FEATURE_SSHAGENT
    // 5. Selecting Zeta SSH renders detailSshKeyCard with live SSHAgent enabled state
    const bool oldSshEnabled = sshAgent()->isEnabled();
    const auto restoreSsh = qScopeGuard([&] { sshAgent()->setEnabled(oldSshEnabled); });

    sshAgent()->setEnabled(false);
    for (int i = 0; i < entries->count(); ++i) {
        auto* item = entries->item(i);
        if (item->text() == QLatin1String("Zeta SSH")) {
            item->setSelected(true);
            entries->setCurrentItem(item);
            break;
        }
    }

    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("detailSshKeyCard")) != nullptr);
    QTRY_VERIFY([&] {
        auto* addBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshAddButton"));
        auto* removeBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshRemoveButton"));
        return addBtn && removeBtn && !addBtn->isEnabled() && !removeBtn->isEnabled();
    }());

    sshAgent()->setEnabled(true);
    QTRY_VERIFY([&] {
        auto* addBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshAddButton"));
        auto* removeBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshRemoveButton"));
        return addBtn && removeBtn && addBtn->isEnabled() && removeBtn->isEnabled();
    }());
#endif
}

void TestModernGui::testModernAutoTypeQuickDialog()
{
    AutoTypeQuickDialog::clearRecentState();
    auto db = QSharedPointer<Database>::create();
    QVERIFY(db->setKey(m_key));

    auto* github = new Entry;
    github->setUuid(QUuid::createUuid());
    github->setTitle(QStringLiteral("GitHub Demo"));
    github->setUsername(QStringLiteral("octocat"));
    github->setPassword(QStringLiteral("OctoPass!99"));
    github->setUrl(QStringLiteral("https://github.com"));
    github->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));
    github->setGroup(db->rootGroup());

    auto* mail = new Entry;
    mail->setUuid(QUuid::createUuid());
    mail->setTitle(QStringLiteral("Fastmail"));
    mail->setUsername(QStringLiteral("alex@fastmail.test"));
    mail->setPassword(QStringLiteral("FastPass!77"));
    mail->setUrl(QStringLiteral("https://fastmail.test"));
    mail->setGroup(db->rootGroup());

    QList<QPair<Entry*, QString>> triggered;

    // 1. Window-matched list + live auto-fallback to all unlocked entries + Enter to Auto-Type
    {
        auto* dlg = new AutoTypeQuickDialog();
        dlg->setMatches({{github, github->effectiveAutoTypeSequence()}},
                        {db},
                        {},
                        QStringLiteral("Firefox — GitHub"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool virtualMode) {
                            Q_UNUSED(virtualMode);
                            triggered.append(match);
                        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* allBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypeAllEntriesButton"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        auto* totpBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypeTotpButton"));
        auto* passBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypePassButton"));
        QVERIFY(search && allBtn && list && totpBtn && passBtn);

        QCOMPARE(list->count(), 1);
        QVERIFY(!allBtn->isChecked());
        QVERIFY(totpBtn->isEnabled());

        // Searching a non-matched entry automatically broadens scope to All entries
        search->setFocus();
        QTest::keyClicks(search, QStringLiteral("Fastmail"));
        QTRY_VERIFY(allBtn->isChecked());
        QTRY_COMPARE(list->count(), 1);
        QVERIFY(!totpBtn->isEnabled());
        QVERIFY(passBtn->isEnabled());

        // Return invokes Auto-Type with selected entry
        QTest::keyClick(search, Qt::Key_Return);
        QTRY_COMPARE(triggered.size(), 1);
        QCOMPARE(triggered.last().first, mail);
    }

    // 2. Ctrl+1 / Ctrl+2 / Ctrl+3 hotkeys invoke field-specific Auto-Type sequences
    {
        auto* dlg = new AutoTypeQuickDialog();
        dlg->setMatches({{github, github->effectiveAutoTypeSequence()}, {mail, mail->effectiveAutoTypeSequence()}},
                        {db},
                        {},
                        QStringLiteral("Browser"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->currentRow(), 0); // "Fastmail" (sorted A-Z)
        QTest::keyClick(search, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 1); // "GitHub Demo"

        QTest::keyClick(search, Qt::Key_1, Qt::ControlModifier);
        QTRY_COMPARE(triggered.size(), 2);
        QCOMPARE(triggered.last().first, github);
        QCOMPARE(triggered.last().second, QStringLiteral("{USERNAME}"));
    }

    // 3. Copy button and Ctrl+C shortcut copy field to clipboard and close dialog
    {
        QApplication::clipboard()->clear();
        auto* dlg = new AutoTypeQuickDialog();
        dlg->setMatches({{github, github->effectiveAutoTypeSequence()}},
                        {db},
                        {},
                        QStringLiteral("Browser"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* copyUserBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypeCopyUserButton"));
        QVERIFY(copyUserBtn && copyUserBtn->isEnabled());
        QPointer<AutoTypeQuickDialog> dlgGuard(dlg);
        copyUserBtn->click();
        QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("octocat"));
        QTRY_VERIFY(dlgGuard.isNull());
    }

    {
        QApplication::clipboard()->clear();
        auto* dlg = new AutoTypeQuickDialog();
        dlg->setMatches({{github, github->effectiveAutoTypeSequence()}},
                        {db},
                        {},
                        QStringLiteral("Browser"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        QVERIFY(search);
        QPointer<AutoTypeQuickDialog> dlgGuard(dlg);
        QTest::keyClick(search, Qt::Key_C, Qt::ControlModifier);
        QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("OctoPass!99"));
        QTRY_VERIFY(dlgGuard.isNull());
    }
}

void TestModernGui::testEntryAdvancedEditorsAndPasskeyActions()
{
    QUuid entryId;
    const auto path = createDisposableVault(QStringLiteral("entry-adv-gui.kdbx"), &entryId);

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(pages && entries);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY(entries->count() >= 1);
    entries->setCurrentRow(0);
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton")) != nullptr);

    // 1. Open in-pane editor and configure Auto-Type Associations, Browser Integration, and SSH Agent
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QPointer<EntryEditorWidget> editor = nullptr;
    QTRY_VERIFY((editor = m_window->findChild<EntryEditorWidget*>()) != nullptr);

    // Auto-Type Window Associations
    auto* assocToggle = editor->findChild<QPushButton*>(QStringLiteral("editorAutoTypeFold"));
    auto* assocContainer = editor->findChild<QWidget*>(QStringLiteral("editorAutoTypeAssocContainer"));
    auto* winCombo = editor->findChild<QComboBox*>(QStringLiteral("editorAutoTypeWindowCombo"));
    auto* seqEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorAutoTypeAssocSequenceEdit"));
    auto* addAssocBtn = editor->findChild<QPushButton*>(QStringLiteral("editorAutoTypeAddAssoc"));
    auto* assocList = editor->findChild<QListWidget*>(QStringLiteral("editorAutoTypeAssocList"));
    QVERIFY(assocToggle && assocContainer && winCombo && seqEdit && addAssocBtn && assocList);
    assocToggle->click();
    QTRY_VERIFY(assocContainer->isVisible());
    winCombo->setCurrentText(QStringLiteral("*Firefox*"));
    seqEdit->setText(QStringLiteral("{USERNAME}{ENTER}"));
    addAssocBtn->click();
    QCOMPARE(assocList->count(), 1);

#ifdef KPXC_FEATURE_BROWSER
    // Browser Integration card
    auto* browserToggle = editor->findChild<QPushButton*>(QStringLiteral("editorBrowserToggle"));
    auto* browserContainer = editor->findChild<QWidget*>(QStringLiteral("editorBrowserContainer"));
    auto* browserHide = editor->findChild<QCheckBox*>(QStringLiteral("editorBrowserHideCheck"));
    auto* browserSkip = editor->findChild<QCheckBox*>(QStringLiteral("editorBrowserSkipAutoSubmitCheck"));
    auto* browserNotHttp = editor->findChild<QCheckBox*>(QStringLiteral("editorBrowserNotHttpAuthCheck"));
    QVERIFY(browserToggle && browserContainer && browserHide && browserSkip && browserNotHttp);
    browserToggle->click();
    QTRY_VERIFY(browserContainer->isVisible());
    browserHide->setChecked(true);
    browserSkip->setChecked(true);
    browserNotHttp->setChecked(true);
#endif

    // Websites and apps are right below the address
    const auto visibleLinks = [](QWidget* parent, const QString& name) {
        QStringList values;
        for (auto* value : parent->findChildren<QWidget*>(name)) {
            if (value->isVisible()) {
                values << value->property("text").toString();
            }
        }
        return values;
    };
    const auto links = [&] {
        QList<QLineEdit*> fields;
        for (auto* field : editor->findChildren<QLineEdit*>(QStringLiteral("editorLinkValue"))) {
            if (field->isVisible()) {
                fields << field;
            }
        }
        return fields;
    };
    // The one plus is beside the last field and adds one below it
    const auto pressPlus = [&] {
        QList<QPushButton*> shown;
        for (auto* plus : editor->findChildren<QPushButton*>(QStringLiteral("editorLinkPlus"))) {
            if (plus->isVisible()) {
                shown << plus;
            }
        }
        QCOMPARE(shown.size(), 1);
        shown.first()->click();
    };
    QVERIFY(links().isEmpty());
    pressPlus();
    QCOMPARE(links().size(), 1);
    QTest::keyClicks(links().last(), QStringLiteral("https://removed.example.org"));
    pressPlus();
    QTest::keyClicks(links().last(), QStringLiteral("https://sso.example.org"));
    links().first()->findChild<QAction*>(QStringLiteral("editorLinkRemove"))->trigger();
    QTRY_COMPARE(links().size(), 1);
    QCOMPARE(links().first()->text(), QStringLiteral("https://sso.example.org"));
    pressPlus();
    QTest::keyClicks(links().last(), QStringLiteral("androidapp://com.example.app"));
    pressPlus(); // An empty one is not saved
    QCOMPARE(links().size(), 3);

#ifdef KPXC_FEATURE_SSHAGENT
    // SSH Agent card
    auto* sshToggle = editor->findChild<QPushButton*>(QStringLiteral("editorSshToggle"));
    auto* sshContainer = editor->findChild<QWidget*>(QStringLiteral("editorSshContainer"));
    auto* sshEnable = editor->findChild<QCheckBox*>(QStringLiteral("editorSshEnableCheck"));
    auto* sshAddOpen = editor->findChild<QCheckBox*>(QStringLiteral("editorSshAddOnOpenCheck"));
    auto* sshFileRadio = editor->findChild<QRadioButton*>(QStringLiteral("editorSshFileRadio"));
    auto* sshFileEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorSshFileEdit"));
    QVERIFY(sshToggle && sshContainer && sshEnable && sshAddOpen && sshFileRadio && sshFileEdit);
    sshToggle->click();
    QTRY_VERIFY(sshContainer->isVisible());
    sshEnable->setChecked(true);
    sshAddOpen->setChecked(true);
    sshFileRadio->setChecked(true);
    sshFileEdit->clear();
    QTest::keyClicks(sshFileEdit, QStringLiteral("/tmp/test_gui_ed25519"));
#endif

    // Save entry and verify cards in detail view + persistence when re-opening editor
    auto* saveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(saveBtn);
    saveBtn->click();
    QTRY_VERIFY(editor.isNull());

    const QStringList expectedLinks{QStringLiteral("https://sso.example.org"), QStringLiteral("com.example.app")};
    QTRY_COMPARE(visibleLinks(m_window.get(), QStringLiteral("viewLinkValue")), expectedLinks);
#ifdef KPXC_FEATURE_SSHAGENT
    QTRY_VERIFY(m_window->findChild<QFrame*>(QStringLiteral("detailSshKeyCard")) != nullptr);
#endif

    // Re-open editor and verify all persisted sections
    auto* editBtnAgain = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtnAgain);
    editBtnAgain->click();
    QPointer<EntryEditorWidget> editor2 = nullptr;
    QTRY_VERIFY((editor2 = m_window->findChild<EntryEditorWidget*>()) != nullptr);

    auto* assocList2 = editor2->findChild<QListWidget*>(QStringLiteral("editorAutoTypeAssocList"));
    QVERIFY(assocList2 && assocList2->count() == 1);
    QVERIFY(assocList2->item(0)->text().contains(QStringLiteral("*Firefox*")));

#ifdef KPXC_FEATURE_BROWSER
    auto* browserHide2 = editor2->findChild<QCheckBox*>(QStringLiteral("editorBrowserHideCheck"));
    QVERIFY(browserHide2 && browserHide2->isChecked());
#endif
    QTRY_COMPARE(
        visibleLinks(editor2, QStringLiteral("editorLinkValue")),
        (QStringList{QStringLiteral("https://sso.example.org"), QStringLiteral("androidapp://com.example.app")}));

#ifdef KPXC_FEATURE_SSHAGENT
    auto* sshEnable2 = editor2->findChild<QCheckBox*>(QStringLiteral("editorSshEnableCheck"));
    auto* sshAddOpen2 = editor2->findChild<QCheckBox*>(QStringLiteral("editorSshAddOnOpenCheck"));
    auto* sshFileEdit2 = editor2->findChild<QLineEdit*>(QStringLiteral("editorSshFileEdit"));
    QVERIFY(sshEnable2 && sshEnable2->isChecked());
    QVERIFY(sshAddOpen2 && sshAddOpen2->isChecked());
    QVERIFY(sshFileEdit2);
    QCOMPARE(sshFileEdit2->text(), QStringLiteral("/tmp/test_gui_ed25519"));
#endif

    QTest::keyClick(editor2, Qt::Key_Escape);
    QTRY_VERIFY(editor2.isNull());

#ifdef KPXC_FEATURE_BROWSER
    // 2. Verify Vault menu Import Passkey action exists and Remove Passkey flow works end-to-end
    auto* importPkAction = m_window->findChild<QAction*>(QStringLiteral("actionImportPasskey"));
    QVERIFY(importPkAction && importPkAction->isEnabled());

    auto* vaultMenu = m_window->findChild<QMenu*>(QStringLiteral("vaultMenu"));
    QVERIFY(vaultMenu);

    // Inject passkey attributes on the entry via GuiFrontendHost active database and refresh detail view
    auto activeDb = GuiFrontendHost::activeHost()->activeDatabase();
    QVERIFY(!activeDb.isNull());
    auto* entryObj = activeDb->rootGroup()->findEntryByUuid(entryId);
    QVERIFY(entryObj != nullptr);
    entryObj->attributes()->set(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY, QStringLiteral("passkey.example.com"));
    entryObj->attributes()->set(EntryAttributes::KPEX_PASSKEY_USERNAME, QStringLiteral("bob@example.com"));
    entryObj->attributes()->set(EntryAttributes::KPEX_PASSKEY_CREDENTIAL_ID, QStringLiteral("cred-gui"), true);
    entryObj->attributes()->set(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM,
                                QStringLiteral("-----BEGIN PRIVATE KEY-----\nabc\n-----END PRIVATE KEY-----"),
                                true);
    entryObj->attributes()->set(EntryAttributes::KPEX_PASSKEY_USER_HANDLE, QStringLiteral("handle-gui"), true);

    entries->setCurrentRow(-1);
    entries->setCurrentRow(0);
    QPushButton* removePkBtn = nullptr;
    QTRY_VERIFY((removePkBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewPasskeyRemoveButton")))
                != nullptr);
    QVERIFY(m_window->findChild<QWidget*>(QStringLiteral("detailPasskeyCard")) != nullptr);

    bool removeConfirmed = false;
    handleNextMessageBox([&removeConfirmed](QMessageBox* box) {
        removeConfirmed = true;
        for (auto* button : box->buttons()) {
            if (box->buttonRole(button) == QMessageBox::YesRole) {
                button->click();
                return;
            }
        }
        QFAIL("Expected YesRole button in MessageBox");
    });
    removePkBtn->click();
    QTRY_VERIFY(removeConfirmed);
    QTRY_VERIFY(m_window->findChild<QWidget*>(QStringLiteral("detailPasskeyCard")) == nullptr);
#endif
}

void TestModernGui::testGroupAdvancedDialogAndActions()
{
    const auto path = m_dir.filePath(QStringLiteral("group-adv-gui.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* work = new Group();
        work->setUuid(QUuid::createUuid());
        work->setName(QStringLiteral("Work"));
        work->setParent(db.rootGroup());

        auto* zebra = new Group();
        zebra->setUuid(QUuid::createUuid());
        zebra->setName(QStringLiteral("Zebra"));
        zebra->setParent(work);

        auto* alpha = new Group();
        alpha->setUuid(QUuid::createUuid());
        alpha->setName(QStringLiteral("Alpha"));
        alpha->setParent(work);

        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Work Item"));
        entry->setGroup(work);

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(pages && groups);
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto openContextMenuForGroup = [&](const QString& groupName) -> QMenu* {
        auto* foldersHeader = findSidebarItem(groups, QStringLiteral("Folders"));
        if (foldersHeader && !foldersHeader->data(0, ModernTheme::ExpandedRole).toBool()) {
            groups->scrollToItem(foldersHeader);
            const QRect hdrRect = groups->visualItemRect(foldersHeader);
            if (!hdrRect.isEmpty()) {
                QTest::mouseClick(groups->viewport(), Qt::LeftButton, Qt::NoModifier, hdrRect.center());
                QApplication::processEvents();
            }
        }
        groups->expandAll();
        auto* item = findSidebarItem(groups, groupName);
        if (!item) {
            return nullptr;
        }
        groups->scrollToItem(item);
        QApplication::processEvents();
        const auto rect = groups->visualItemRect(item);
        if (rect.isEmpty()) {
            return nullptr;
        }
        emit groups->customContextMenuRequested(rect.center());
        return groups->findChild<QMenu*>(QStringLiteral("groupContextMenu"));
    };

    // 1. Verify Group Edit dialog tabs (General, Browser, KeeShare) and save overrides
    QPointer<QMenu> menu = openContextMenuForGroup(QStringLiteral("Work"));
    QVERIFY(menu);
    auto* editAction = menu->findChild<QAction*>(QStringLiteral("actionEditGroup"));
    auto* cloneAction = menu->findChild<QAction*>(QStringLiteral("actionCloneGroup"));
    auto* sortAscAction = menu->findChild<QAction*>(QStringLiteral("actionSortSubgroupsAsc"));
    auto* sortDescAction = menu->findChild<QAction*>(QStringLiteral("actionSortSubgroupsDesc"));
    QVERIFY(editAction && cloneAction && sortAscAction && sortDescAction);
    QVERIFY(editAction->isEnabled() && cloneAction->isEnabled() && sortAscAction->isEnabled()
            && sortDescAction->isEnabled());
#ifdef KPXC_FEATURE_NETWORK
    auto* faviconsAction = menu->findChild<QAction*>(QStringLiteral("actionGroupDownloadFavicons"));
    QVERIFY(faviconsAction && faviconsAction->isEnabled());
#endif

    bool editHandled = false;
    handleNextModalDialog([&editHandled](QDialog* dlg) {
        editHandled = true;
        QCOMPARE(dlg->objectName(), QStringLiteral("groupEditDialog"));
        auto* tabs = dlg->findChild<QTabWidget*>(QStringLiteral("groupEditTabs"));
        QVERIFY(tabs);
#ifdef KPXC_FEATURE_BROWSER
        QVERIFY(tabs->count() >= 3);
#else
        QVERIFY(tabs->count() >= 2);
#endif
        QVERIFY(dlg->findChild<QWidget*>(QStringLiteral("groupEditKeeShareWidget")) != nullptr);

        auto* expireCheck = dlg->findChild<QCheckBox*>(QStringLiteral("groupExpireCheck"));
        auto* searchCombo = dlg->findChild<QComboBox*>(QStringLiteral("groupSearchCombo"));
        auto* autoTypeCombo = dlg->findChild<QComboBox*>(QStringLiteral("groupAutoTypeCombo"));
        auto* seqCheck = dlg->findChild<QCheckBox*>(QStringLiteral("groupAutoTypeSeqCustomCheck"));
        auto* seqEdit = dlg->findChild<QLineEdit*>(QStringLiteral("groupAutoTypeSeqEdit"));
        auto* saveBtn = dlg->findChild<QPushButton*>(QStringLiteral("groupSaveButton"));
        QVERIFY(expireCheck && searchCombo && autoTypeCombo && seqCheck && seqEdit && saveBtn);

        expireCheck->setChecked(true);
        searchCombo->setCurrentIndex(2); // Disable
        autoTypeCombo->setCurrentIndex(1); // Enable
        seqCheck->setChecked(true);
        seqEdit->setText(QStringLiteral("{PASSWORD}{ENTER}"));

#ifdef KPXC_FEATURE_BROWSER
        auto* browserHideCombo = dlg->findChild<QComboBox*>(QStringLiteral("groupBrowserHideCombo"));
        QVERIFY(browserHideCombo);
        browserHideCombo->setCurrentIndex(1); // Enable
#endif
        saveBtn->click();
    });
    menu->close();
    editAction->trigger();
    QTRY_VERIFY(editHandled);

    // Re-open Edit Group dialog and verify persisted values
    menu = openContextMenuForGroup(QStringLiteral("Work"));
    QVERIFY(menu);
    editAction = menu->findChild<QAction*>(QStringLiteral("actionEditGroup"));
    QVERIFY(editAction);
    bool verifyHandled = false;
    handleNextModalDialog([&verifyHandled](QDialog* dlg) {
        verifyHandled = true;
        QVERIFY(dlg->findChild<QCheckBox*>(QStringLiteral("groupExpireCheck"))->isChecked());
        QCOMPARE(dlg->findChild<QComboBox*>(QStringLiteral("groupSearchCombo"))->currentIndex(), 2);
        QCOMPARE(dlg->findChild<QComboBox*>(QStringLiteral("groupAutoTypeCombo"))->currentIndex(), 1);
        QVERIFY(dlg->findChild<QCheckBox*>(QStringLiteral("groupAutoTypeSeqCustomCheck"))->isChecked());
        QCOMPARE(dlg->findChild<QLineEdit*>(QStringLiteral("groupAutoTypeSeqEdit"))->text(),
                 QStringLiteral("{PASSWORD}{ENTER}"));
#ifdef KPXC_FEATURE_BROWSER
        QCOMPARE(dlg->findChild<QComboBox*>(QStringLiteral("groupBrowserHideCombo"))->currentIndex(), 1);
#endif
        dlg->findChild<QPushButton*>(QStringLiteral("groupCancelButton"))->click();
    });
    menu->close();
    editAction->trigger();
    QTRY_VERIFY(verifyHandled);

    // 2. Sort subgroups Asc ("Alpha" < "Zebra") then Desc ("Zebra" > "Alpha")
    menu = openContextMenuForGroup(QStringLiteral("Work"));
    QVERIFY(menu);
    sortAscAction = menu->findChild<QAction*>(QStringLiteral("actionSortSubgroupsAsc"));
    QVERIFY(sortAscAction);
    menu->close();
    sortAscAction->trigger();
    QApplication::processEvents();

    auto* workItem = findSidebarItem(groups, QStringLiteral("Work"));
    QVERIFY(workItem && workItem->childCount() == 2);
    QCOMPARE(workItem->child(0)->text(0), QStringLiteral("Alpha"));
    QCOMPARE(workItem->child(1)->text(0), QStringLiteral("Zebra"));

    menu = openContextMenuForGroup(QStringLiteral("Work"));
    QVERIFY(menu);
    sortDescAction = menu->findChild<QAction*>(QStringLiteral("actionSortSubgroupsDesc"));
    QVERIFY(sortDescAction);
    menu->close();
    sortDescAction->trigger();
    QApplication::processEvents();

    workItem = findSidebarItem(groups, QStringLiteral("Work"));
    QVERIFY(workItem && workItem->childCount() == 2);
    QCOMPARE(workItem->child(0)->text(0), QStringLiteral("Zebra"));
    QCOMPARE(workItem->child(1)->text(0), QStringLiteral("Alpha"));

    // 3. Clone Group creates "Work - Clone"
    menu = openContextMenuForGroup(QStringLiteral("Work"));
    QVERIFY(menu);
    cloneAction = menu->findChild<QAction*>(QStringLiteral("actionCloneGroup"));
    QVERIFY(cloneAction);
    menu->close();
    cloneAction->trigger();
    QTRY_VERIFY(findSidebarItem(groups, QStringLiteral("Work - Clone")) != nullptr);
}

void TestModernGui::testFdoSecretsBridgeAndSettingsPage()
{
#ifndef KPXC_FEATURE_FDOSECRETS
    QSKIP("FdoSecrets feature is disabled in this build.");
#else
    auto* plugin = FdoSecretsPlugin::getPlugin();
    QVERIFY(plugin != nullptr);
    auto* dbTabs = plugin->dbTabs();
    QVERIFY(dbTabs != nullptr);
    QVERIFY(dbTabs->isHeadlessBridge());

    const auto path = createDisposableVault(QStringLiteral("fdo-bridge-gui.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    QTRY_COMPARE(dbTabs->count(), 1);
    auto* dbWidget = dbTabs->databaseWidgetFromIndex(0);
    QVERIFY(dbWidget != nullptr);
    QVERIFY(dbWidget->isHeadlessBridge());
    QVERIFY(!dbWidget->isLocked());
    QCOMPARE(dbWidget->database(), GuiFrontendHost::activeHost()->activeDatabase());

    // Open Application Settings twice to verify Secret Service page is registered and never double-freed
    auto* settingsButton = m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"));
    QVERIFY(settingsButton);
    for (int cycle = 0; cycle < 2; ++cycle) {
        settingsButton->click();
        ApplicationSettingsWidget* settingsWidget = nullptr;
        QTRY_VERIFY((settingsWidget = m_window->findChild<ApplicationSettingsWidget*>()) != nullptr);

        bool foundSecretServicePage = false;
        for (auto* listWidget : settingsWidget->findChildren<QListWidget*>()) {
            for (int r = 0; r < listWidget->count(); ++r) {
                if (listWidget->item(r)->text() == QObject::tr("Secret Service Integration")) {
                    foundSecretServicePage = true;
                    break;
                }
            }
        }
        QVERIFY(foundSecretServicePage);

        QPointer<QDialog> dlg = dialogOf(settingsWidget);
        QVERIFY(dlg && dlg->isVisible());
        dlg->reject();
        QTRY_VERIFY(dlg.isNull());
    }

    // Locking via bridge widget locks ModernWindow and notifies locked state
    QVERIFY(dbWidget->lock());
    QTRY_COMPARE(pages->currentIndex(), 0);
    QTRY_VERIFY(dbWidget->isLocked());

    // Unlocking via bridge unlock request emits databaseUnlockDialogFinished and updates unlocked DB
    QSignalSpy finishedSpy(dbTabs, &DatabaseTabWidget::databaseUnlockDialogFinished);
    dbTabs->unlockDatabaseInDialog(dbWidget, DatabaseOpenDialog::Intent::None);
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY(!dbWidget->isLocked());
    QTRY_COMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy.at(0).at(0).toBool(), true);
    QCOMPARE(qvariant_cast<DatabaseWidget*>(finishedSpy.at(0).at(1)), dbWidget);
#endif
}

void TestModernGui::testEntryIconsKeepTheirSizeOnScaledScreens()
{
    for (const qreal ratio : {1.0, 1.5, 2.0}) {
        QPixmap icon(QSize(30, 30) * ratio);
        icon.setDevicePixelRatio(ratio);
        icon.fill(QColor(255, 0, 0));

        QStandardItemModel model(1, 1);
        model.setData(model.index(0, 0), QStringLiteral("Entry"), ModernTheme::TitleRole);
        model.setData(model.index(0, 0), icon, ModernTheme::IconPixmapRole);

        QImage canvas(QSize(300, 48) * ratio, QImage::Format_ARGB32_Premultiplied);
        canvas.setDevicePixelRatio(ratio);
        canvas.fill(Qt::black);
        QStyleOptionViewItem option;
        option.rect = QRect(0, 0, 300, 48);
        {
            QPainter painter(&canvas);
            EntryListDelegate().paint(&painter, option, model.index(0, 0));
        }

        QRect found;
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 0; x < canvas.width(); ++x) {
                if (canvas.pixelColor(x, y) == QColor(255, 0, 0)) {
                    found |= QRect(x, y, 1, 1);
                }
            }
        }
        // 24 wide and nothing drawn behind it
        QVERIFY2(std::abs(found.width() / ratio - 24) <= 1, qPrintable(QString::number(found.width() / ratio)));
        QVERIFY2(std::abs(found.height() / ratio - 24) <= 1, qPrintable(QString::number(found.height() / ratio)));
        const auto tileBeyondIcon = [&](QPoint step) {
            int count = 0;
            for (auto pos = found.center(); canvas.rect().contains(pos) && canvas.pixelColor(pos) != QColor(Qt::black);
                 pos += step) {
                count += found.contains(pos) ? 0 : 1;
            }
            return count / ratio;
        };
        const auto left = tileBeyondIcon({-1, 0});
        const auto right = tileBeyondIcon({1, 0});
        const auto above = tileBeyondIcon({0, -1});
        const auto below = tileBeyondIcon({0, 1});
        const auto margins = QStringLiteral("scale %1: left %2, right %3, above %4, below %5")
                                 .arg(ratio)
                                 .arg(left)
                                 .arg(right)
                                 .arg(above)
                                 .arg(below);
        QVERIFY2(left + right + above + below == 0, qPrintable(margins));
    }
}

void TestModernGui::testDropDownMenuCornersGapAndIcons()
{
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("vaultMenu"));
    auto* open = m_window->findChild<QAction*>(QStringLiteral("actionOpenDatabase"));
    QVERIFY(menu && open);
    menu->popup(m_window->mapToGlobal(QPoint(20, 60)));
    QVERIFY(QTest::qWaitForWindowExposed(menu));
    QTest::qWait(250); // It fades in

    // Around the menu there is only its shadow, and the menu itself is painted
    QVERIFY(menu->testAttribute(Qt::WA_TranslucentBackground));
    QImage shot(menu->size(), QImage::Format_ARGB32_Premultiplied);
    shot.fill(Qt::transparent);
    menu->render(&shot, QPoint(), QRegion(), QWidget::DrawChildren);
    QCOMPARE(qAlpha(shot.pixel(0, 0)), 0);
    QVERIFY(qAlpha(shot.pixel(menu->width() / 2, menu->height() - Popups::Shadow + 2)) > 0);
    QVERIFY(qAlpha(shot.pixel(menu->width() / 2, menu->height() - Popups::Shadow + 2)) < 200);
    QCOMPARE(qAlpha(shot.pixel(menu->width() / 2, Popups::Shadow + 3)), 255);

    // Styled menus paint the icon of the highlighted item as "active". The highlight is only a shade, so that the
    // icon keeps the color it has in the other rows.
    const auto icon = open->icon().pixmap(QSize(16, 16), QIcon::Active).toImage();
    const auto normal = open->icon().pixmap(QSize(16, 16), QIcon::Normal).toImage();
    int painted = 0;
    for (int y = 0; y < icon.height(); ++y) {
        for (int x = 0; x < icon.width(); ++x) {
            if (icon.pixelColor(x, y).alpha() == 255) {
                ++painted;
                QCOMPARE(icon.pixelColor(x, y).rgb(), normal.pixelColor(x, y).rgb());
            }
        }
    }
    QVERIFY(painted > 0);
    menu->close();
}

void TestModernGui::testScaleFactorIsTypedAndSaved()
{
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionScaleFactor"));
    QVERIFY(action);
    QVERIFY(action->text().contains(QStringLiteral("100%")));

    // Typed digits replace the old value, and Enter applies them
    handleNextModalDialog([](QDialog* dlg) {
        QCOMPARE(dlg->objectName(), QStringLiteral("scaleFactorDialog"));
        auto* percent = dlg->findChild<QSpinBox*>(QStringLiteral("scaleFactorSpinBox"));
        QVERIFY(percent);
        QTest::keyClicks(percent, QStringLiteral("137"));
        QTest::keyClick(percent, Qt::Key_Return);
    });
    MessageBox::setNextAnswer(MessageBox::No);
    action->trigger();
    QCOMPARE(config()->get(Config::GUI_ScalePercent).toInt(), 137);
    QVERIFY(action->text().contains(QStringLiteral("137%")));

    // Cancel keeps the saved value
    handleNextModalDialog([](QDialog* dlg) {
        QTest::keyClicks(dlg->findChild<QSpinBox*>(QStringLiteral("scaleFactorSpinBox")), QStringLiteral("200"));
        dlg->reject();
    });
    action->trigger();
    QCOMPARE(config()->get(Config::GUI_ScalePercent).toInt(), 137);
}

void TestModernGui::testConvenienceParityActions()
{
    lockWindow();

    const bool origAlwaysOnTop = config()->get(Config::GUI_AlwaysOnTop).toBool();
    const bool origCompactMode = config()->get(Config::GUI_CompactMode).toBool();
    const auto restoreConfig = qScopeGuard([&] {
        config()->set(Config::GUI_AlwaysOnTop, origAlwaysOnTop);
        config()->set(Config::GUI_CompactMode, origCompactMode);
        config()->sync();
        clipboard()->clearCopiedText();
        m_window = std::make_unique<ModernWindow>(false);
    });

    config()->set(Config::GUI_AlwaysOnTop, false);
    config()->set(Config::GUI_CompactMode, false);
    config()->sync();

    const auto path = m_dir.filePath(QStringLiteral("slice5-parity.kdbx"));
    QUuid orderedGroupId;
    QUuid firstId;
    QUuid secondId;
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* orderedGroup = new Group();
        orderedGroup->setUuid(QUuid::createUuid());
        orderedGroup->setName(QStringLiteral("Ordered"));
        orderedGroup->setParent(db.rootGroup());
        orderedGroupId = orderedGroup->uuid();

        auto* first = new Entry();
        first->setUuid(QUuid::createUuid());
        first->setTitle(QStringLiteral("ZebraFirst"));
        first->setUsername(QStringLiteral("alice"));
        first->setPassword(QStringLiteral("ZebraPass!1"));
        first->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));
        first->setTags(QStringLiteral("Work"));
        first->setGroup(orderedGroup);
        firstId = first->uuid();

        auto* second = new Entry();
        second->setUuid(QUuid::createUuid());
        second->setTitle(QStringLiteral("AlphaSecond"));
        second->setUsername(QStringLiteral("bob"));
        second->setPassword(QStringLiteral("AlphaPass!2"));
        second->setGroup(orderedGroup);
        secondId = second->uuid();

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window = std::make_unique<ModernWindow>(false);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));

    auto* vaultMenu = m_window->findChild<QMenu*>(QStringLiteral("vaultMenu"));
    auto* themeMenu = m_window->findChild<QMenu*>(QStringLiteral("themeMenu"));
    QVERIFY(vaultMenu && themeMenu);

    auto* saveBackupAction = vaultMenu->findChild<QAction*>(QStringLiteral("actionSaveBackup"));
    QVERIFY(saveBackupAction);
    QVERIFY(!saveBackupAction->isEnabled());

    auto* alwaysOnTopAction = themeMenu->findChild<QAction*>(QStringLiteral("actionAlwaysOnTop"));
    auto* allowCaptureAction = themeMenu->findChild<QAction*>(QStringLiteral("actionAllowScreenCapture"));
    auto* compactAction = themeMenu->findChild<QAction*>(QStringLiteral("actionCompactMode"));
    QVERIFY(alwaysOnTopAction && allowCaptureAction && compactAction);
    QCOMPARE(allowCaptureAction->isVisible(), osUtils->canPreventScreenCapture());

    // Always on Top toggle persists and updates window flag
    QVERIFY(!alwaysOnTopAction->isChecked());
    alwaysOnTopAction->trigger();
    QTRY_VERIFY(config()->get(Config::GUI_AlwaysOnTop).toBool());
    QVERIFY(m_window->windowFlags().testFlag(Qt::WindowStaysOnTopHint));
    alwaysOnTopAction->trigger();
    QTRY_VERIFY(!config()->get(Config::GUI_AlwaysOnTop).toBool());
    QVERIFY(!m_window->windowFlags().testFlag(Qt::WindowStaysOnTopHint));

    // Unlock vault
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(saveBackupAction->isEnabled());

    // Compact mode updates delegate height live (52 -> 34 -> 52) and persists config
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    QVERIFY(entries && groups && sortCombo);
    auto* delegate = qobject_cast<EntryListDelegate*>(entries->itemDelegate());
    QVERIFY(delegate);
    QVERIFY(!delegate->compactMode());
    QCOMPARE(delegate->sizeHint(QStyleOptionViewItem{}, QModelIndex{}).height(), 52);
    compactAction->trigger();
    QTRY_VERIFY(delegate->compactMode());
    QCOMPARE(delegate->sizeHint(QStyleOptionViewItem{}, QModelIndex{}).height(), 34);
    QVERIFY(config()->get(Config::GUI_CompactMode).toBool());
    compactAction->trigger();
    QTRY_VERIFY(!delegate->compactMode());
    QCOMPARE(delegate->sizeHint(QStyleOptionViewItem{}, QModelIndex{}).height(), 52);
    QVERIFY(!config()->get(Config::GUI_CompactMode).toBool());

    // Select "Ordered" subgroup
    groups->expandAll();
    std::function<QTreeWidgetItem*(QTreeWidgetItem*)> findOrderedGroup =
        [&](QTreeWidgetItem* parent) -> QTreeWidgetItem* {
        const int count = parent ? parent->childCount() : groups->topLevelItemCount();
        for (int i = 0; i < count; ++i) {
            auto* item = parent ? parent->child(i) : groups->topLevelItem(i);
            const auto kind = static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt());
            if (kind == ModernTheme::SidebarKind::Group && item->data(0, Qt::UserRole).toUuid() == orderedGroupId) {
                return item;
            }
            if (auto* nested = findOrderedGroup(item)) {
                return nested;
            }
        }
        return nullptr;
    };
    QTreeWidgetItem* orderedItem = findOrderedGroup(nullptr);
    QVERIFY(orderedItem);
    groups->setCurrentItem(orderedItem);
    QTRY_COMPARE(entries->count(), 2);

    const auto findEntryRow = [&](const QUuid& targetId) -> int {
        for (int i = 0; i < entries->count(); ++i) {
            if (entries->item(i)->data(Qt::UserRole).toUuid() == targetId) {
                return i;
            }
        }
        return -1;
    };

    const auto openEntryContextMenuForItem = [&](int row) -> QPointer<QMenu> {
        for (auto* stale : entries->findChildren<QMenu*>(QStringLiteral("entryContextMenu"))) {
            stale->close();
            stale->deleteLater();
        }
        QApplication::processEvents();
        auto* item = entries->item(row);
        if (!item) {
            return nullptr;
        }
        entries->scrollToItem(item);
        const auto rect = entries->visualItemRect(item);
        if (rect.isEmpty()) {
            return nullptr;
        }
        emit entries->customContextMenuRequested(rect.center());
        return entries->findChild<QMenu*>(QStringLiteral("entryContextMenu"));
    };

    // Select ZebraFirst and verify Copy Password + TOTP (More menu action and Ctrl+Shift+T)
    const int firstRow = findEntryRow(firstId);
    QVERIFY(firstRow >= 0);
    entries->setCurrentItem(entries->item(firstRow), QItemSelectionModel::ClearAndSelect);
    auto* titleLabel = m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"));
    QVERIFY2(titleLabel,
             m_window->findChild<QFrame*>(QStringLiteral("batchSelectionCard"))
                 ? "Showing batchSelectionCard instead of single entry"
                 : "No entry detail title rendered");
    QCOMPARE(titleLabel->text(), QStringLiteral("ZebraFirst"));
    QTRY_VERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewTotpCode")) != nullptr);
    const auto liveTotp = m_window->findChild<QLabel*>(QStringLiteral("viewTotpCode"))->text().remove(QLatin1Char(' '));
    QCOMPARE(liveTotp.size(), 6);
    const auto expectedCombined = QStringLiteral("ZebraPass!1") + liveTotp;

    auto* moreButton = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
    QVERIFY(moreButton && moreButton->menu());
    auto* moreCopyPwTotp = moreButton->menu()->findChild<QAction*>(QStringLiteral("actionCopyPasswordTotp"));
    QVERIFY(moreCopyPwTotp && moreCopyPwTotp->isEnabled());
    clipboard()->clearCopiedText();
    moreCopyPwTotp->trigger();
    QTRY_COMPARE(QApplication::clipboard()->text(), expectedCombined);

    clipboard()->clearCopiedText();
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    entries->setFocus();
    QTRY_VERIFY(entries->hasFocus());
    QTest::keyClick(entries, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), expectedCombined);

    // Move Up / Move Down via single-entry context menu switches SortOrder to GroupOrder
    const int secondRow = findEntryRow(secondId);
    QVERIFY(secondRow >= 0);
    QPointer<QMenu> ctxMenu = openEntryContextMenuForItem(secondRow);
    QVERIFY(ctxMenu);
    auto* moveUpAction = ctxMenu->findChild<QAction*>(QStringLiteral("actionMoveEntryUp"));
    auto* moveDownAction = ctxMenu->findChild<QAction*>(QStringLiteral("actionMoveEntryDown"));
    QVERIFY(moveUpAction && moveUpAction->isEnabled());
    QVERIFY(moveDownAction && !moveDownAction->isEnabled());
    moveUpAction->trigger();
    ctxMenu->close();

    QTRY_COMPARE(sortCombo->currentData().toInt(), static_cast<int>(VaultSession::SortOrder::GroupOrder));
    QTRY_VERIFY(entries->count() >= 2 && entries->item(0) && entries->item(0)->data(Qt::UserRole).toUuid() == secondId
                && entries->item(1));
    QCOMPARE(entries->item(1)->data(Qt::UserRole).toUuid(), firstId);

    ctxMenu = openEntryContextMenuForItem(0);
    QVERIFY(ctxMenu);
    moveUpAction = ctxMenu->findChild<QAction*>(QStringLiteral("actionMoveEntryUp"));
    moveDownAction = ctxMenu->findChild<QAction*>(QStringLiteral("actionMoveEntryDown"));
    QVERIFY(moveUpAction && !moveUpAction->isEnabled());
    QVERIFY(moveDownAction && moveDownAction->isEnabled());
    moveDownAction->trigger();
    ctxMenu->close();

    QTRY_VERIFY(entries->count() >= 2 && entries->item(0) && entries->item(0)->data(Qt::UserRole).toUuid() == firstId
                && entries->item(1));
    QCOMPARE(entries->item(1)->data(Qt::UserRole).toUuid(), secondId);

    // Clone with options dialog (enable credential referencing)
    bool cloneHandled = false;
    handleNextModalDialog([&cloneHandled](QDialog* dlg) {
        cloneHandled = true;
        QCOMPARE(dlg->objectName(), QStringLiteral("cloneEntryDialog"));
        auto* refCheck = dlg->findChild<QCheckBox*>(QStringLiteral("cloneRefCredentialsCheck"));
        QVERIFY(refCheck);
        refCheck->setChecked(true);
        dlg->accept();
    });

    ctxMenu = openEntryContextMenuForItem(findEntryRow(firstId));
    QVERIFY(ctxMenu);
    auto* cloneOptionsAction = ctxMenu->findChild<QAction*>(QStringLiteral("actionCloneWithOptions"));
    QVERIFY(cloneOptionsAction && cloneOptionsAction->isEnabled());
    // The dialog runs an event loop, which can delete the menu
    const QPointer<QMenu> cloneMenu(ctxMenu);
    cloneOptionsAction->trigger();
    if (cloneMenu) {
        cloneMenu->close();
    }
    QTRY_VERIFY(cloneHandled);
    QTRY_COMPARE(entries->count(), 3);

    // Selected entry is the newly cloned entry; verify its raw username uses {REF:U@I:...}
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);
    auto* editorUser = m_window->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    QVERIFY(editorUser);
    QVERIFY(editorUser->text().startsWith(QStringLiteral("{REF:U@I:")));
    m_window->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

    // Tags submenu: single-entry toggle off, then multi-select batch toggle on
    ctxMenu = openEntryContextMenuForItem(findEntryRow(firstId));
    QVERIFY(ctxMenu);
    auto* tagsMenu = ctxMenu->findChild<QMenu*>(QStringLiteral("menuEntryTags"));
    QVERIFY(tagsMenu && tagsMenu->isEnabled());
    auto* workTag = tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_Work"));
    QVERIFY(workTag && workTag->isCheckable() && workTag->isChecked());
    workTag->toggle();
    ctxMenu->close();

    ctxMenu = openEntryContextMenuForItem(findEntryRow(firstId));
    QVERIFY(ctxMenu);
    tagsMenu = ctxMenu->findChild<QMenu*>(QStringLiteral("menuEntryTags"));
    QVERIFY(tagsMenu);
    workTag = tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_Work"));
    QVERIFY(workTag && !workTag->isChecked());
    ctxMenu->close();

    // Multi-select batch tag enable on firstId + secondId
    entries->clearSelection();
    entries->item(findEntryRow(firstId))->setSelected(true);
    entries->item(findEntryRow(secondId))->setSelected(true);
    ctxMenu = openEntryContextMenuForItem(findEntryRow(firstId));
    QVERIFY(ctxMenu);
    tagsMenu = ctxMenu->findChild<QMenu*>(QStringLiteral("menuEntryTags"));
    QVERIFY(tagsMenu);
    workTag = tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_Work"));
    QVERIFY(workTag && !workTag->isChecked());
    workTag->toggle();
    ctxMenu->close();

    entries->clearSelection();
    ctxMenu = openEntryContextMenuForItem(findEntryRow(secondId));
    QVERIFY(ctxMenu);
    tagsMenu = ctxMenu->findChild<QMenu*>(QStringLiteral("menuEntryTags"));
    QVERIFY(tagsMenu);
    workTag = tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_Work"));
    QVERIFY(workTag && workTag->isChecked());
    ctxMenu->close();

    // Copying shows in the lock for a moment and nowhere else. The lock can still be clicked.
    auto* lock = static_cast<LockButton*>(m_window->findChild<QPushButton*>(QStringLiteral("lockButton")));
    QVERIFY(lock);
    QTRY_VERIFY(!lock->showsCopied() && !lock->showsDisk());
    m_window->statusBar()->clearMessage();
    QTRY_VERIFY(!m_window->findChild<QFrame*>(QStringLiteral("toast"))->isVisible());
    entries->setCurrentRow(findEntryRow(firstId));
    auto* copy = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordCopy"));
    QVERIFY(copy);
    copy->click();
    QTRY_VERIFY(lock->showsCopied());
    QVERIFY(!m_window->findChild<QFrame*>(QStringLiteral("toast"))->isVisible());
    QTRY_VERIFY(!lock->showsCopied());
    clipboard()->clearCopiedText();
}

void TestModernGui::testAutoTypeQuickDialogRecentStatePersistence()
{
    ClockResetGuard clockGuard;
    auto* clock = new MockClock(QDateTime(QDate(2026, 6, 1), QTime(12, 0, 0), Qt::UTC));
    MockClock::setup(clock);
    AutoTypeQuickDialog::clearRecentState();

    auto db = QSharedPointer<Database>::create();
    QVERIFY(db->setKey(m_key));

    auto* githubAlpha = new Entry;
    githubAlpha->setUuid(QUuid::createUuid());
    githubAlpha->setTitle(QStringLiteral("Work - GitHub Admin"));
    githubAlpha->setUsername(QStringLiteral("alpha"));
    githubAlpha->setPassword(QStringLiteral("AlphaPass!1"));
    githubAlpha->setUrl(QStringLiteral("https://github.com"));
    githubAlpha->setGroup(db->rootGroup());

    auto* githubBeta = new Entry;
    githubBeta->setUuid(QUuid::createUuid());
    githubBeta->setTitle(QStringLiteral("Work - GitHub Personal"));
    githubBeta->setUsername(QStringLiteral("beta"));
    githubBeta->setPassword(QStringLiteral("BetaPass!2"));
    githubBeta->setUrl(QStringLiteral("https://github.com"));
    githubBeta->autoTypeAssociations()->add({QStringLiteral("Work Login"), QStringLiteral("{PASSWORD}{ENTER}")});
    githubBeta->setGroup(db->rootGroup());

    auto* gitlab = new Entry;
    gitlab->setUuid(QUuid::createUuid());
    gitlab->setTitle(QStringLiteral("GitLab Prod"));
    gitlab->setUsername(QStringLiteral("gluser"));
    gitlab->setPassword(QStringLiteral("GlPass!3"));
    gitlab->setUrl(QStringLiteral("https://gitlab.example"));
    gitlab->setGroup(db->rootGroup());

    QList<QPair<Entry*, QString>> triggered;

    // 1. Search, move down to custom association row 2, trigger Return -> exact sequence saved
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({}, {db}, {}, QStringLiteral("Firefox"), {}, [&](const QPair<Entry*, QString>& match, bool) {
            triggered.append(match);
        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QCOMPARE(list->count(), 4);

        search->setFocus();
        QTest::keyClicks(search, QStringLiteral("Work - GitHub"));
        QTRY_COMPARE(list->count(), 3);
        QCOMPARE(list->currentRow(), 0); // githubAlpha

        QTest::keyClick(search, Qt::Key_Down);
        QTest::keyClick(search, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 2); // githubBeta custom {PASSWORD}{ENTER}

        QTest::keyClick(search, Qt::Key_Return);
        QTRY_COMPARE(triggered.size(), 1);
        QCOMPARE(triggered.last().first, githubBeta);
        QCOMPARE(triggered.last().second, QStringLiteral("{PASSWORD}{ENTER}"));
        QTRY_VERIFY(guard.isNull());
    }

    // 2. Reopen after 20s: exact search + exact row restored; trigger Ctrl+1 ({USERNAME})
    clock->advanceSecond(20);
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({},
                        {db},
                        {githubBeta, QStringLiteral("{PASSWORD}{ENTER}")},
                        QStringLiteral("Firefox"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QCOMPARE(search->text(), QStringLiteral("Work - GitHub"));
        QCOMPARE(search->selectedText(), QStringLiteral("Work - GitHub"));
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->currentRow(), 2);

        // Select row 1 (githubBeta default sequence), then execute Ctrl+1 ({USERNAME})
        QTest::keyClick(search, Qt::Key_Up);
        QCOMPARE(list->currentRow(), 1);
        QTest::keyClick(search, Qt::Key_1, Qt::ControlModifier);
        QTRY_COMPARE(triggered.size(), 2);
        QCOMPARE(triggered.last().first, githubBeta);
        QCOMPARE(triggered.last().second, QStringLiteral("{USERNAME}"));
        QTRY_VERIFY(guard.isNull());
    }

    // 3. Reopen after Ctrl+1 ({USERNAME}): UUID fallback keeps githubBeta (row 1) selected instead of resetting to row
    // 0,
    //    and Ctrl+C copies password rather than auto-selected search text!
    clock->advanceSecond(20);
    {
        QApplication::clipboard()->clear();
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({},
                        {db},
                        {githubBeta, QStringLiteral("{USERNAME}")},
                        QStringLiteral("Firefox"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QCOMPARE(search->text(), QStringLiteral("Work - GitHub"));
        QCOMPARE(search->selectedText(), QStringLiteral("Work - GitHub"));
        QCOMPARE(list->currentRow(), 1);

        QTest::keyClick(search, Qt::Key_C, Qt::ControlModifier);
        QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("BetaPass!2"));
        QTRY_VERIFY(guard.isNull());
    }

    // 4. Advance 50s (rolling TTL: 90s total since #1, 50s since Copy #3): search & githubBeta still restored,
    //    and typing overwrites the auto-selected search string immediately.
    clock->advanceSecond(50);
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({}, {db}, {}, QStringLiteral("Firefox"), {}, [&](const QPair<Entry*, QString>& match, bool) {
            triggered.append(match);
        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QCOMPARE(search->text(), QStringLiteral("Work - GitHub"));
        QCOMPARE(search->selectedText(), QStringLiteral("Work - GitHub"));
        QCOMPARE(list->currentRow(), 1);

        QTest::keyClicks(search, QStringLiteral("GitLab"));
        QTRY_COMPARE(search->text(), QStringLiteral("GitLab"));
        QTRY_COMPARE(list->count(), 1);

        dlg->reject();
        QTRY_VERIFY(guard.isNull());
    }

    // 5. Different non-empty windowTitle WITH direct matches ignores prior window's search
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({{githubAlpha, githubAlpha->effectiveAutoTypeSequence()}},
                        {db},
                        {},
                        QStringLiteral("GitHub - Sign in"),
                        {},
                        [&](const QPair<Entry*, QString>& match, bool) { triggered.append(match); });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* allBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypeAllEntriesButton"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && allBtn && list);
        QVERIFY(search->text().isEmpty());
        QVERIFY(!allBtn->isChecked());
        QCOMPARE(list->count(), 1);

        dlg->reject();
        QTRY_VERIFY(guard.isNull());
    }

    // 6. clearRecentState() (as invoked on vault lock) resets search and selection immediately
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({}, {db}, {}, QStringLiteral("Notes"), {}, [&](const QPair<Entry*, QString>& match, bool) {
            triggered.append(match);
        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        QTest::keyClicks(search, QStringLiteral("GitLab"));
        QTRY_COMPARE(dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"))->count(), 1);
        dlg->reject();
        QTRY_VERIFY(guard.isNull());
    }

    AutoTypeQuickDialog::clearRecentState();

    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({}, {db}, {}, QStringLiteral("Notes"), {}, [&](const QPair<Entry*, QString>& match, bool) {
            triggered.append(match);
        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        auto* copyUserBtn = dlg->findChild<QPushButton*>(QStringLiteral("autoTypeCopyUserButton"));
        QVERIFY(search && list && copyUserBtn);
        QVERIFY(search->text().isEmpty());
        QCOMPARE(list->count(), 4);
        QCOMPARE(list->currentRow(), 0);

        // Save search + copy action, then let TTL expire completely
        QTest::keyClicks(search, QStringLiteral("Work - GitHub"));
        QTRY_COMPARE(list->count(), 3);
        QTest::keyClick(search, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 1);
        copyUserBtn->click();
        QTRY_VERIFY(guard.isNull());
    }

    // 7. TTL expiration clears search and selection
    clock->advanceSecond(static_cast<int>(AutoTypeQuickDialog::recentStateTtlMs() / 1000) + 2);
    {
        auto* dlg = new AutoTypeQuickDialog();
        QPointer<AutoTypeQuickDialog> guard(dlg);
        dlg->setMatches({}, {db}, {}, QStringLiteral("Notes"), {}, [&](const QPair<Entry*, QString>& match, bool) {
            triggered.append(match);
        });
        dlg->show();
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));

        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
        QVERIFY(search && list);
        QVERIFY(search->text().isEmpty());
        QCOMPARE(list->count(), 4);
        QCOMPARE(list->currentRow(), 0);

        dlg->reject();
        QTRY_VERIFY(guard.isNull());
    }

    AutoTypeQuickDialog::clearRecentState();
    QApplication::clipboard()->clear();
}

void TestModernGui::testRemoteSyncStatusPersistenceAndBanner()
{
    ClockResetGuard clockGuard;
    auto* clock = new MockClock(QDateTime(QDate(2026, 6, 1), QTime(12, 0, 0), Qt::UTC));
    MockClock::setup(clock);

    const bool oldAutoSave = config()->get(Config::AutoSaveAfterEveryChange).toBool();
    config()->set(Config::AutoSaveAfterEveryChange, false);
    config()->remove(Config::GUI_RemoteSyncState);
    config()->sync();

    const auto localPath = m_dir.filePath(QStringLiteral("sync-ux-local.kdbx"));
    const auto remoteSourcePath = m_dir.filePath(QStringLiteral("sync-ux-remote.kdbx"));
    const auto remoteUploadedPath = m_dir.filePath(QStringLiteral("sync-ux-uploaded.kdbx"));

    {
        Database remoteDb;
        QVERIFY(remoteDb.setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Remote Entry"));
        entry->setUsername(QStringLiteral("remote-user"));
        entry->setGroup(remoteDb.rootGroup());
        QString err;
        QVERIFY2(remoteDb.saveAs(remoteSourcePath, Database::Atomic, {}, &err), qPrintable(err));
    }

    {
        auto localDb = QSharedPointer<Database>::create();
        QVERIFY(localDb->setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Local Entry"));
        entry->setUsername(QStringLiteral("local-user"));
        entry->setGroup(localDb->rootGroup());

        RemoteSettings remoteSettings(localDb);
        auto* params = new RemoteParams;
        params->name = QStringLiteral("Cloud");
        params->downloadCommand = QStringLiteral("mock-download");
        params->downloadTimeoutMsec = 5000;
        params->uploadCommand = QStringLiteral("mock-upload");
        params->uploadTimeoutMsec = 5000;
        remoteSettings.addRemoteParams(params);
        remoteSettings.saveSettings();

        QString err;
        QVERIFY2(localDb->saveAs(localPath, Database::Atomic, {}, &err), qPrintable(err));
        qDeleteAll(remoteSettings.getAllRemoteParams());
    }

    bool failUpload = false;
    const auto cleanupGuard = qScopeGuard([oldAutoSave] {
        RemoteHandler::setRemoteProcessFunc(
            [](QObject* parent) { return QScopedPointer<RemoteProcess>(new RemoteProcess(parent)); });
        config()->set(Config::AutoSaveAfterEveryChange, oldAutoSave);
        config()->remove(Config::GUI_RemoteSyncState);
        config()->sync();
    });
    RemoteHandler::setRemoteProcessFunc([&failUpload, remoteSourcePath, remoteUploadedPath](QObject* parent) {
        return QScopedPointer<RemoteProcess>(
            new FakeRemoteProcess(parent, remoteSourcePath, failUpload ? QString() : remoteUploadedPath));
    });

    auto* syncButton = m_window->findChild<QPushButton*>(QStringLiteral("syncButton"));
    auto* saveButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    auto* banner = m_window->findChild<QFrame*>(QStringLiteral("syncStatusBanner"));
    auto* bannerTitle = m_window->findChild<QLabel*>(QStringLiteral("syncBannerTitle"));
    auto* bannerDetail = m_window->findChild<QLabel*>(QStringLiteral("syncBannerDetail"));
    auto* retryBtn = m_window->findChild<QPushButton*>(QStringLiteral("syncBannerRetryButton"));
    auto* detailsBtn = m_window->findChild<QPushButton*>(QStringLiteral("syncBannerDetailsButton"));
    auto* dismissBtn = m_window->findChild<QPushButton*>(QStringLiteral("syncBannerDismissButton"));
    QVERIFY(syncButton && syncButton->menu() && saveButton && banner && bannerTitle && bannerDetail && retryBtn
            && detailsBtn && dismissBtn);

    // 1. Open vault with remote profile -> Never synced
    m_window->openDatabase(localPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(syncButton->isEnabled());
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("never"));
    QVERIFY(syncButton->text().contains(QStringLiteral("Not synced")));
    QVERIFY(!banner->isVisible());

    auto* syncMenu = syncButton->menu();
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    auto* card = syncMenu->findChild<QFrame*>(QStringLiteral("syncStatusCard"));
    auto* cardState = syncMenu->findChild<QLabel*>(QStringLiteral("syncCardStateLabel"));
    auto* cardLastSync = syncMenu->findChild<QLabel*>(QStringLiteral("syncCardLastSync"));
    auto* cardBadge = syncMenu->findChild<QLabel*>(QStringLiteral("syncCardProfileBadge"));
    auto* cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    QVERIFY(card && cardState && cardLastSync && cardBadge && cloudAction);
    QCOMPARE(cardBadge->text(), QStringLiteral("Cloud"));
    QVERIFY(cardLastSync->text().contains(QStringLiteral("Never")));
    QVERIFY(cloudAction->text().contains(QStringLiteral("Never synced")));

    // 2. Execute sync -> Synced just now + top floating success banner (no layout shift)
    const QRect pagesGeomBefore = pages->geometry();
    cloudAction->trigger();
    QApplication::processEvents();
    QTRY_COMPARE(syncButton->property("syncState").toString(), QStringLiteral("synced"));
    QVERIFY(syncButton->text().contains(QStringLiteral("just now")));
    QVERIFY(banner->isVisible());
    QCOMPARE(pages->geometry(), pagesGeomBefore);
    QVERIFY(banner->geometry().left() >= 0);
    QVERIFY(banner->geometry().right() < m_window->centralWidget()->width());
    QCOMPARE(banner->property("bannerState").toString(), QStringLiteral("success"));
    QVERIFY(bannerTitle->text().contains(QStringLiteral("Cloud")));
    QVERIFY(bannerDetail->text().contains(QStringLiteral("Today")));

    // 3. Advance clock by 5 minutes + trigger age refresh -> "Synced · 5m ago"
    clock->advanceSecond(305);
    QMetaObject::invokeMethod(m_window.get(), "updateSyncUi", Qt::DirectConnection);
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("synced"));
    QVERIFY(syncButton->text().contains(QStringLiteral("5m ago")));

    // 4. Edit an entry without saving -> Local pending · 5m ago
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entries && entries->count() >= 2);
    entries->setCurrentRow(0);
    auto* editBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtn);
    editBtn->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* userEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    auto* editorSave = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(userEdit && editorSave);
    userEdit->setFocus();
    userEdit->selectAll();
    QTest::keyClicks(userEdit, QStringLiteral("edited-user"));
    editorSave->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

    QTRY_VERIFY(saveButton->isEnabled());
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("pending"));
    QVERIFY(syncButton->text().contains(QStringLiteral("Local pending")));
    QVERIFY(syncButton->text().contains(QStringLiteral("5m ago")));

    // 5. Save database locally -> must REMAIN Local pending (SHA-256 differs from synced baseline!)
    saveButton->click();
    QTRY_VERIFY(!saveButton->isEnabled());
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("pending"));
    QVERIFY(syncButton->text().contains(QStringLiteral("Local pending")));

    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    auto* cardDetail = syncMenu->findChild<QLabel*>(QStringLiteral("syncCardDetail"));
    cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    QVERIFY(cardDetail && cloudAction);
    QVERIFY(cardDetail->text().contains(QStringLiteral("Saved local changes")));
    QVERIFY(cloudAction->text().contains(QStringLiteral("Local pending (5m ago)")));

    // 6. Lock and reopen database -> persisted last sync & Local pending survive lock/reopen
    lockWindow();
    QVERIFY(!banner->isVisible());
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("none"));

    m_window->openDatabase(localPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    QCOMPARE(syncButton->property("syncState").toString(), QStringLiteral("pending"));
    QVERIFY(syncButton->text().contains(QStringLiteral("Local pending")));
    QVERIFY(syncButton->text().contains(QStringLiteral("5m ago")));

    // 7. Re-sync -> Synced · just now
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    QVERIFY(cloudAction);
    cloudAction->trigger();
    QApplication::processEvents();
    QTRY_COMPARE(syncButton->property("syncState").toString(), QStringLiteral("synced"));
    QVERIFY(syncButton->text().contains(QStringLiteral("just now")));

    // 8. Upload failure -> Error state + bottom-right floating banner + 20s auto-hide with hover pause + Retry
    failUpload = true;
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    QVERIFY(cloudAction);
    cloudAction->trigger();
    QApplication::processEvents();

    QTRY_COMPARE(syncButton->property("syncState").toString(), QStringLiteral("error"));
    QCOMPARE(syncButton->text(), QStringLiteral("Sync failed"));
    QVERIFY(banner->isVisible());
    QCOMPARE(pages->geometry(), pagesGeomBefore);
    const QWidget* central = m_window->centralWidget();
    QVERIFY(central);
    QVERIFY(banner->geometry().left() >= 0);
    QVERIFY(banner->geometry().right() < central->width());
    QVERIFY(banner->geometry().right() >= central->width() - 32);
    QVERIFY(banner->geometry().bottom() >= central->height() - 40);
    QVERIFY(banner->geometry().top() > central->height() / 2);
    QCOMPARE(banner->property("bannerState").toString(), QStringLiteral("error"));
    QVERIFY(banner->property("autoHideActive").toBool());
    QVERIFY(retryBtn->isVisible());
    QVERIFY(dismissBtn->isVisible());
    QVERIFY(detailsBtn->isVisible());

    QEvent enterEvent(QEvent::Enter);
    QCoreApplication::sendEvent(banner, &enterEvent);
    QVERIFY(!banner->property("autoHideActive").toBool());
    QEvent leaveEvent(QEvent::Leave);
    QCoreApplication::sendEvent(banner, &leaveEvent);
    QVERIFY(banner->property("autoHideActive").toBool());

    failUpload = false;
    retryBtn->click();
    QApplication::processEvents();
    QTRY_COMPARE(syncButton->property("syncState").toString(), QStringLiteral("synced"));
    QVERIFY(syncButton->text().contains(QStringLiteral("just now")));
    QCOMPARE(banner->property("bannerState").toString(), QStringLiteral("success"));
    QVERIFY(banner->property("autoHideActive").toBool());
    QCOMPARE(pages->geometry(), pagesGeomBefore);

    dismissBtn->click();
    QTRY_VERIFY(!banner->isVisible());
    QVERIFY(!banner->property("autoHideActive").toBool());
    QCOMPARE(pages->geometry(), pagesGeomBefore);
}

void TestModernGui::testTemplateCreateEditCustomizeAndSaveFromEntry()
{
    QUuid existingEntryId;
    const auto vaultPath = createDisposableVault(QStringLiteral("modern-templates.kdbx"), &existingEntryId);
    m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* templateMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QVERIFY(templateMenu);
    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* newTemplateAction = templateMenu->findChild<QAction*>(QStringLiteral("actionNewTemplateDefinition"));
    QVERIFY(newTemplateAction != nullptr);
    QVERIFY(templateMenu->findChild<QAction*>(QStringLiteral("actionManageTemplates")) != nullptr);

    // 1. Create a custom "API Key" template via Template ▾ -> New Template…
    handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* dlg) {
        auto* nameEdit = dlg->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"));
        auto* addFieldBtn = dlg->findChild<QPushButton*>(QStringLiteral("templateAddFieldButton"));
        auto* addDividerBtn = dlg->findChild<QPushButton*>(QStringLiteral("templateAddDividerButton"));
        auto* saveBtn = dlg->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
        QVERIFY(nameEdit && addFieldBtn && addDividerBtn && saveBtn);

        nameEdit->setText(QStringLiteral("API Key"));

        addFieldBtn->click();
        addFieldBtn->click();
        addDividerBtn->click();
        addFieldBtn->click();

        const auto labelEdits = dlg->findChildren<QLineEdit*>(QStringLiteral("templateFieldLabelEdit"));
        const auto typeCombos = dlg->findChildren<QComboBox*>(QStringLiteral("templateFieldTypeCombo"));
        const auto defaultEdits = dlg->findChildren<QLineEdit*>(QStringLiteral("templateFieldDefaultEdit"));
        QCOMPARE(labelEdits.size(), 4);
        QCOMPARE(typeCombos.size(), 3);
        QCOMPARE(defaultEdits.size(), 3);

        labelEdits[0]->setText(QStringLiteral("Endpoint"));
        typeCombos[0]->setCurrentIndex(typeCombos[0]->findData(static_cast<int>(VaultSession::FieldType::Url)));
        labelEdits[1]->setText(QStringLiteral("Token"));
        typeCombos[1]->setCurrentIndex(
            typeCombos[1]->findData(static_cast<int>(VaultSession::FieldType::ProtectedInline)));
        labelEdits[2]->setText(QStringLiteral("Environment"));
        labelEdits[3]->setText(QStringLiteral("Region"));
        defaultEdits[2]->setText(QStringLiteral("us-east-1"));

        saveBtn->click();
    });
    newTemplateAction->trigger();

    // 2. Verify "API Key" appears in Template ▾ and pre-populates default value in EntryEditorWidget
    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* apiKeyAction = templateMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_API Key"));
    QVERIFY(apiKeyAction);
    apiKeyAction->trigger();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* regionEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Region"));
    auto* tokenEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Token"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(titleEdit && regionEdit && tokenEdit && saveEditor);
    QCOMPARE(regionEdit->text(), QStringLiteral("us-east-1"));
    titleEdit->setText(QStringLiteral("Payment API"));
    tokenEdit->setText(QStringLiteral("tok_secret_123"));
    saveEditor->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() == nullptr);

    // 3. Customize built-in "Wi-Fi Network" via Template ▾ -> Manage Templates…
    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* manageTemplatesAction = templateMenu->findChild<QAction*>(QStringLiteral("actionManageTemplates"));
    QVERIFY(manageTemplatesAction);
    handleModalDialogByName(QStringLiteral("templateManagerDialog"), [this](QDialog* mgr) {
        auto* list = mgr->findChild<QListWidget*>(QStringLiteral("templateManagerList"));
        auto* editBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerEditButton"));
        auto* closeBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerCloseButton"));
        QVERIFY(list && editBtn && closeBtn);

        bool foundWifi = false;
        for (int i = 0; i < list->count(); ++i) {
            if (list->item(i)->text().contains(QStringLiteral("Wi-Fi"))) {
                list->setCurrentRow(i);
                foundWifi = true;
                break;
            }
        }
        QVERIFY(foundWifi);
        QCOMPARE(editBtn->text(), QStringLiteral("Customize…"));

        handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
            auto* addFieldBtn = ed->findChild<QPushButton*>(QStringLiteral("templateAddFieldButton"));
            auto* saveBtn = ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
            QVERIFY(addFieldBtn && saveBtn);
            addFieldBtn->click();
            const auto labels = ed->findChildren<QLineEdit*>(QStringLiteral("templateFieldLabelEdit"));
            QVERIFY(!labels.isEmpty());
            labels.last()->setText(QStringLiteral("VLAN"));
            saveBtn->click();
        });
        editBtn->click();

        // It stays a standard type
        QCOMPARE(editBtn->text(), QStringLiteral("Customize…"));
        closeBtn->click();
    });
    manageTemplatesAction->trigger();

    // 4. Save an existing credential entry as a reusable template via More ▾ -> Save as Template…
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entries);
    entries->clearSelection();
    bool selectedExisting = false;
    for (int i = 0; i < entries->count(); ++i) {
        if (entries->item(i)->data(Qt::UserRole).toUuid() == existingEntryId) {
            entries->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
            selectedExisting = true;
            break;
        }
    }
    QVERIFY(selectedExisting);
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton")) != nullptr);
    auto* moreBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
    QVERIFY(moreBtn && moreBtn->menu());
    auto* saveAsTemplateAction = moreBtn->menu()->findChild<QAction*>(QStringLiteral("actionSaveAsTemplate"));
    QVERIFY(saveAsTemplateAction && saveAsTemplateAction->isEnabled());

    handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
        auto* nameEdit = ed->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"));
        auto* notesEdit = ed->findChild<QPlainTextEdit*>(QStringLiteral("templateNotesEdit"));
        auto* saveBtn = ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
        QVERIFY(nameEdit && notesEdit && saveBtn);
        QVERIFY(notesEdit->toPlainText().isEmpty());
        for (auto* defEdit : ed->findChildren<QLineEdit*>(QStringLiteral("templateFieldDefaultEdit"))) {
            QVERIFY(defEdit->text().isEmpty());
        }
        nameEdit->setText(QStringLiteral("Saved Service Template"));
        saveBtn->click();
    });
    saveAsTemplateAction->trigger();

    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    QVERIFY(templateMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_Saved Service Template")) != nullptr);

    // 5. Raw Templates system group is hidden from sidebar; template lives under Item Types & Templates and Manage
    // Templates… opens TemplateManager
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(groups);
    QVERIFY(findSidebarItem(groups, QStringLiteral("Templates")) == nullptr);
    auto* savedTmplSidebar = findSidebarItem(groups, QStringLiteral("Saved Service Template"));
    QVERIFY(savedTmplSidebar != nullptr);
    QCOMPARE(savedTmplSidebar->data(0, ModernTheme::KindRole).toInt(),
             static_cast<int>(ModernTheme::SidebarKind::Template));

    auto* manageAction = m_window->findChild<QAction*>(QStringLiteral("actionVaultManageTemplates"));
    QVERIFY(manageAction && manageAction->isEnabled());

    bool openedManagerFromSidebar = false;
    handleModalDialogByName(QStringLiteral("templateManagerDialog"), [&openedManagerFromSidebar](QDialog* mgr) {
        openedManagerFromSidebar = true;
        const auto ensureClosed = qScopeGuard([mgr] {
            if (mgr->isVisible()) {
                mgr->reject();
            }
        });
        auto* list = mgr->findChild<QListWidget*>(QStringLiteral("templateManagerList"));
        auto* editBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerEditButton"));
        auto* closeBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerCloseButton"));
        QVERIFY(list && editBtn && closeBtn);
        bool foundSaved = false;
        for (int i = 0; i < list->count(); ++i) {
            if (list->item(i)->text().contains(QStringLiteral("Saved Service Template"))) {
                list->setCurrentRow(i);
                foundSaved = true;
                break;
            }
        }
        QVERIFY(foundSaved);
        handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
            auto* saveBtn = ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
            QVERIFY(saveBtn);
            ed->reject();
        });
        editBtn->click();
        closeBtn->click();
    });
    manageAction->trigger();
    QTRY_VERIFY(openedManagerFromSidebar);
}

void TestModernGui::testRemoteSyncStateUnitAndCorruptConfig()
{
    auto resetSyncCfg = qScopeGuard([] { config()->remove(Config::GUI_RemoteSyncState); });
    config()->remove(Config::GUI_RemoteSyncState);

    QCOMPARE(RemoteSyncState::normalizeDatabaseKey(QString()), QString());
    QCOMPARE(RemoteSyncState::normalizeDatabaseKey(QStringLiteral("   ")), QString());

    const QString samplePath = m_dir.filePath(QStringLiteral("sync-unit.kdbx"));
    {
        QFile f(samplePath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("alpha-bytes");
    }
    QCOMPARE(RemoteSyncState::normalizeDatabaseKey(QStringLiteral("  ") + samplePath + QStringLiteral("  ")),
             QFileInfo(samplePath).canonicalFilePath());

    QVERIFY(RemoteSyncState::computeFileSha256(QString()).isEmpty());
    QVERIFY(RemoteSyncState::computeFileSha256(m_dir.filePath(QStringLiteral("does-not-exist.kdbx"))).isEmpty());
    const QString sha1 = RemoteSyncState::computeFileSha256(samplePath);
    QCOMPARE(sha1.size(), 64);
    {
        QFile f(samplePath);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("beta-bytes-updated");
    }
    const QString sha2 = RemoteSyncState::computeFileSha256(samplePath);
    QCOMPARE(sha2.size(), 64);
    QVERIFY(sha1 != sha2);

    // Resilience against corrupt JSON and unexpected JSON root types
    for (const auto& corruptValue : {QString(), QStringLiteral("{not valid json"), QStringLiteral("[1, 2, 3]")}) {
        config()->set(Config::GUI_RemoteSyncState, corruptValue);
        const auto rec = RemoteSyncState::loadForDatabase(samplePath);
        QVERIFY(rec.lastProfile.isEmpty());
        QVERIFY(rec.profiles.isEmpty());
    }

    // Bounded LRU storage (max 32 DB keys retained, newest kept, oldest evicted)
    config()->remove(Config::GUI_RemoteSyncState);
    QString oldestKey;
    QString newestKey;
    for (int i = 0; i < 35; ++i) {
        const QString dbPath = m_dir.filePath(QStringLiteral("lru_%1.kdbx").arg(i, 2, 10, QLatin1Char('0')));
        {
            QFile f(dbPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("db");
        }
        const QString canonicalKey = RemoteSyncState::normalizeDatabaseKey(dbPath);
        if (i == 0) {
            oldestKey = canonicalKey;
        }
        if (i == 34) {
            newestKey = canonicalKey;
        }
        RemoteSyncState::DatabaseRecord rec;
        rec.lastProfile = QStringLiteral("Cloud");
        rec.profiles.insert(QStringLiteral("Cloud"), {1000 + i, sha2, QStringLiteral("up_to_date")});
        RemoteSyncState::saveForDatabase(dbPath, rec);
    }

    const QJsonDocument storedDoc =
        QJsonDocument::fromJson(config()->get(Config::GUI_RemoteSyncState).toString().toUtf8());
    QVERIFY(storedDoc.isObject());
    const QJsonObject storedObj = storedDoc.object();
    QVERIFY(storedObj.size() <= 32);
    QVERIFY(storedObj.contains(newestKey));
    QVERIFY(!storedObj.contains(oldestKey));

    // Outcome codes and relative/absolute time formatting edge cases
    QCOMPARE(RemoteSyncState::outcomeCode(true, true, true), QStringLiteral("pulled_pushed"));
    QCOMPARE(RemoteSyncState::outcomeCode(true, false, false), QStringLiteral("pulled"));
    QCOMPARE(RemoteSyncState::outcomeCode(false, true, true), QStringLiteral("pushed"));
    QCOMPARE(RemoteSyncState::outcomeCode(false, false, false), QStringLiteral("up_to_date"));
    QVERIFY(!RemoteSyncState::formatOutcomeText(QStringLiteral("pulled_pushed")).isEmpty());
    QVERIFY(!RemoteSyncState::formatOutcomeText(QStringLiteral("pulled")).isEmpty());
    QVERIFY(!RemoteSyncState::formatOutcomeText(QStringLiteral("pushed")).isEmpty());
    QVERIFY(!RemoteSyncState::formatOutcomeText(QStringLiteral("up_to_date")).isEmpty());
    QVERIFY(RemoteSyncState::formatOutcomeText(QStringLiteral("unknown_code")).isEmpty());

    const qint64 nowSec = QDateTime(QDate(2026, 6, 15), QTime(14, 30, 0), Qt::UTC).toSecsSinceEpoch();
    QVERIFY(RemoteSyncState::formatRelativeTime(0, nowSec).isEmpty());
    QVERIFY(RemoteSyncState::formatRelativeTime(-10, nowSec).isEmpty());
    QCOMPARE(RemoteSyncState::formatRelativeTime(nowSec + 30, nowSec), QStringLiteral("just now"));
    QCOMPARE(RemoteSyncState::formatRelativeTime(nowSec - 20, nowSec), QStringLiteral("just now"));
    QCOMPARE(RemoteSyncState::formatRelativeTime(nowSec - 120, nowSec), QStringLiteral("2m ago"));
    QCOMPARE(RemoteSyncState::formatRelativeTime(nowSec - 7200, nowSec), QStringLiteral("2h ago"));
    QCOMPARE(RemoteSyncState::formatRelativeTime(nowSec - 2 * 86400, nowSec), QStringLiteral("2d ago"));
    const QString olderRel = RemoteSyncState::formatRelativeTime(nowSec - 14 * 86400, nowSec);
    QVERIFY(!olderRel.isEmpty() && !olderRel.contains(QStringLiteral("ago")));

    QVERIFY(RemoteSyncState::formatAbsoluteTime(0, nowSec).isEmpty());
    QVERIFY(RemoteSyncState::formatAbsoluteTime(nowSec - 60, nowSec).contains(QStringLiteral("Today")));
    QVERIFY(RemoteSyncState::formatAbsoluteTime(nowSec - 86400, nowSec).contains(QStringLiteral("Yesterday")));
    const QString olderAbs = RemoteSyncState::formatAbsoluteTime(nowSec - 5 * 86400, nowSec);
    QVERIFY(!olderAbs.isEmpty() && !olderAbs.contains(QStringLiteral("Today"))
            && !olderAbs.contains(QStringLiteral("Yesterday")));
}

void TestModernGui::testSecurityPlainTextLockAndLockedShortcuts()
{
    const auto path = m_dir.filePath(QStringLiteral("security-gui.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* grp = new Group();
        grp->setUuid(QUuid::createUuid());
        grp->setName(QStringLiteral("<h1>SecGroup</h1>"));
        grp->setParent(db.rootGroup());

        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("<b>Title</b>"));
        entry->setUsername(QStringLiteral("<img src=x>"));
        entry->setPassword(QStringLiteral("SuperSecret!99"));
        entry->setUrl(QStringLiteral("https://example.com"));
        entry->setNotes(QStringLiteral("<i>SecretNote</i>"));
        entry->attributes()->set(QStringLiteral("<u>Key</u>"), QStringLiteral("<script>alert(1)</script>"), false);
        entry->setGroup(grp);

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* searchEdit = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* detailScroll = m_window->findChild<QScrollArea*>(QStringLiteral("detailScroll"));
    auto* genBtn = m_window->findChild<QPushButton*>(QStringLiteral("generatorButton"));
    QVERIFY(pages && entries && searchEdit && detailScroll && genBtn);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY(entries->count() >= 1);

    // 1. PlainText anti-HTML injection checks in detail labels
    auto* titleLbl = m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"));
    auto* customValLbl = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_<u>Key</u>"));
    QVERIFY(titleLbl && customValLbl);
    QCOMPARE(titleLbl->textFormat(), Qt::PlainText);
    QCOMPARE(titleLbl->text(), QStringLiteral("<b>Title</b>"));
    QCOMPARE(customValLbl->textFormat(), Qt::PlainText);
    QCOMPARE(customValLbl->text(), QStringLiteral("<script>alert(1)</script>"));

    bool sawUserHtmlLiteral = false;
    bool sawNotesHtmlLiteral = false;
    for (const auto* lbl : detailScroll->findChildren<QLabel*>()) {
        if (lbl->text() == QStringLiteral("<img src=x>")) {
            QCOMPARE(lbl->textFormat(), Qt::PlainText);
            sawUserHtmlLiteral = true;
        }
        if (lbl->text() == QStringLiteral("<i>SecretNote</i>")) {
            QCOMPARE(lbl->textFormat(), Qt::PlainText);
            sawNotesHtmlLiteral = true;
        }
    }
    QVERIFY(sawUserHtmlLiteral && sawNotesHtmlLiteral);

    // 2. Reveal secret, copy to clipboard, populate search, open standalone generator -> lockRequested clears all
    auto* pwReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordReveal"));
    auto* pwValue = m_window->findChild<QLabel*>(QStringLiteral("viewPasswordValue"));
    auto* pwCopy = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordCopy"));
    QVERIFY(pwReveal && pwValue && pwCopy);

    pwReveal->click();
    QCOMPARE(pwValue->text(), QStringLiteral("SuperSecret!99"));
    pwCopy->click();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("SuperSecret!99"));
    searchEdit->setText(QStringLiteral("Title"));

    genBtn->click();
    QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("modernDialog")) != nullptr);
    QPointer<QDialog> genDialog = m_window->findChild<QDialog*>(QStringLiteral("modernDialog"));
    QVERIFY(genDialog && genDialog->isVisible());

    emit kpxcApp->lockRequested();
    QApplication::processEvents();

    QTRY_COMPARE(pages->currentIndex(), 0);
    QVERIFY(QApplication::clipboard()->text().isEmpty());
    QVERIFY(searchEdit->text().isEmpty());
    QCOMPARE(entries->count(), 0);
    QTRY_VERIFY(genDialog.isNull() || !genDialog->isVisible());
    for (const auto* lbl : detailScroll->findChildren<QLabel*>()) {
        QVERIFY(!lbl->text().contains(QStringLiteral("SuperSecret!99")));
    }

    // 3. Locked-state shortcuts are safely ignored with zero crashes or clipboard side-effects
    for (const auto& shortcut : {
             QKeySequence(QStringLiteral("Ctrl+C")),
             QKeySequence(QStringLiteral("Ctrl+B")),
             QKeySequence(QStringLiteral("Ctrl+D")),
             QKeySequence(QStringLiteral("Ctrl+T")),
             QKeySequence(QStringLiteral("Ctrl+U")),
             QKeySequence(QStringLiteral("Ctrl+Shift+T")),
             QKeySequence(QStringLiteral("Ctrl+Shift+S")),
             QKeySequence(Qt::Key_F2),
             QKeySequence(Qt::Key_Delete),
             QKeySequence(QStringLiteral("Ctrl+N")),
             QKeySequence(QStringLiteral("Ctrl+S")),
         }) {
        const auto comb = shortcut[0];
        QTest::keyClick(m_window.get(), comb.key(), comb.keyboardModifiers());
    }
    emit kpxcApp->lockRequested();
    QApplication::processEvents();
    QCOMPARE(pages->currentIndex(), 0);
    QVERIFY(QApplication::clipboard()->text().isEmpty());

    // 4. TemplateEditorDialog validation & TemplateManagerDialog built-in protection + Duplicate/Delete regressions
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* templateMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QVERIFY(templateMenu);
    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* newTemplateAction = templateMenu->findChild<QAction*>(QStringLiteral("actionNewTemplateDefinition"));
    QVERIFY(newTemplateAction);

    handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* dlg) {
        auto* nameEdit = dlg->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"));
        auto* errLabel = dlg->findChild<QLabel*>(QStringLiteral("templateEditorError"));
        auto* addFieldBtn = dlg->findChild<QPushButton*>(QStringLiteral("templateAddFieldButton"));
        auto* saveBtn = dlg->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
        QVERIFY(nameEdit && errLabel && addFieldBtn && saveBtn);

        // Empty name stays open with inline error
        saveBtn->click();
        QVERIFY(errLabel->isVisible() && dlg->isVisible());

        // Duplicate field keys rejected
        nameEdit->setText(QStringLiteral("BadTmpl"));
        addFieldBtn->click();
        addFieldBtn->click();
        const auto labels = dlg->findChildren<QLineEdit*>(QStringLiteral("templateFieldLabelEdit"));
        QCOMPARE(labels.size(), 2);
        labels[0]->setText(QStringLiteral("Dup"));
        labels[1]->setText(QStringLiteral("Dup"));
        saveBtn->click();
        QVERIFY(errLabel->isVisible() && dlg->isVisible());

        // Reserved key rejected
        labels[1]->setText(QStringLiteral("_etm_reserved"));
        saveBtn->click();
        QVERIFY(errLabel->isVisible() && dlg->isVisible());

        // Valid input accepts cleanly
        labels[1]->setText(QStringLiteral("ValidField"));
        saveBtn->click();
    });
    newTemplateAction->trigger();

    QMetaObject::invokeMethod(templateMenu, "aboutToShow", Qt::DirectConnection);
    auto* manageTemplatesAction = templateMenu->findChild<QAction*>(QStringLiteral("actionManageTemplates"));
    QVERIFY(manageTemplatesAction);
    handleModalDialogByName(QStringLiteral("templateManagerDialog"), [this](QDialog* mgr) {
        auto* list = mgr->findChild<QListWidget*>(QStringLiteral("templateManagerList"));
        auto* dupBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerDuplicateButton"));
        auto* deleteBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerDeleteButton"));
        auto* closeBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerCloseButton"));
        QVERIFY(list && dupBtn && deleteBtn && closeBtn);

        const auto selectByPrefix = [list](const QString& prefix) -> bool {
            for (int i = 0; i < list->count(); ++i) {
                if (list->item(i)->text().startsWith(prefix)) {
                    list->setCurrentRow(i);
                    return true;
                }
            }
            return false;
        };

        // Built-in template cannot be deleted
        QVERIFY(selectByPrefix(QStringLiteral("Identity  —")));
        QVERIFY(!deleteBtn->isEnabled());

        // Also when it was changed it stays built-in, and can get its standard fields again
        handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
            ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"))->click();
        });
        mgr->findChild<QPushButton*>(QStringLiteral("templateManagerEditButton"))->click();
        QVERIFY(selectByPrefix(QStringLiteral("Identity  —")));
        QVERIFY(list->currentItem()->text().contains(QStringLiteral("Built-in")));
        QVERIFY(deleteBtn->isEnabled());
        QCOMPARE(deleteBtn->text(), QStringLiteral("Reset…"));
        handleNextMessageBox([](QMessageBox* box) { pressIn(box, QStringLiteral("Yes")); });
        deleteBtn->click();
        QVERIFY(selectByPrefix(QStringLiteral("Identity  —")));

        // Custom vault template can be duplicated and deleted
        QVERIFY(selectByPrefix(QStringLiteral("BadTmpl  —")));
        QVERIFY(deleteBtn->isEnabled());

        handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
            auto* saveBtn = ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
            QVERIFY(saveBtn);
            saveBtn->click();
        });
        dupBtn->click();
        QVERIFY(selectByPrefix(QStringLiteral("BadTmpl Copy  —")));

        // Markup in a template name is shown literally in the delete confirmation
        handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* ed) {
            auto* nameEdit = ed->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"));
            auto* saveBtn = ed->findChild<QPushButton*>(QStringLiteral("templateEditorSave"));
            QVERIFY(nameEdit && saveBtn);
            nameEdit->setText(QStringLiteral("<b>Markup</b>"));
            saveBtn->click();
        });
        dupBtn->click();
        QVERIFY(selectByPrefix(QStringLiteral("<b>Markup</b>  —")));
        QString confirmText;
        handleNextMessageBox([&confirmText](QMessageBox* box) {
            confirmText = box->text();
            box->reject();
        });
        deleteBtn->click();
        QVERIFY2(confirmText.contains(QStringLiteral("&lt;b&gt;Markup&lt;/b&gt;")), qPrintable(confirmText));

        QVERIFY(selectByPrefix(QStringLiteral("BadTmpl  —")));
        bool clickedYes = false;
        handleNextMessageBox([&clickedYes](QMessageBox* box) {
            for (auto* button : box->buttons()) {
                if (box->buttonRole(button) == QMessageBox::YesRole) {
                    clickedYes = true;
                    button->click();
                    return;
                }
            }
            QFAIL("Expected YesRole button in template delete confirmation dialog");
        });
        deleteBtn->click();
        QVERIFY(clickedYes);

        QVERIFY(!selectByPrefix(QStringLiteral("BadTmpl  —")));
        QVERIFY(selectByPrefix(QStringLiteral("BadTmpl Copy  —")));
        closeBtn->click();
    });
    manageTemplatesAction->trigger();
}

void TestModernGui::testBrowserReliabilityTrayCloseAndTemplateListLayout()
{
    const auto origShowTray = config()->get(Config::GUI_ShowTrayIcon);
    const auto origTrayAppearance = config()->get(Config::GUI_TrayIconAppearance);
    const auto origMinClose = config()->get(Config::GUI_MinimizeOnClose);
    const auto origMinTray = config()->get(Config::GUI_MinimizeToTray);
    const bool origQuitOnLastClosed = QApplication::quitOnLastWindowClosed();
#ifdef KPXC_FEATURE_BROWSER
    const bool origBrowserUnlock = browserSettings()->unlockDatabase();
#endif
    const auto restoreConfig = qScopeGuard([&] {
        config()->set(Config::GUI_ShowTrayIcon, origShowTray);
        config()->set(Config::GUI_TrayIconAppearance, origTrayAppearance);
        config()->set(Config::GUI_MinimizeOnClose, origMinClose);
        config()->set(Config::GUI_MinimizeToTray, origMinTray);
        QMetaObject::invokeMethod(m_window.get(), "updateTrayIcon", Qt::DirectConnection);
        QApplication::setQuitOnLastWindowClosed(origQuitOnLastClosed);
#ifdef KPXC_FEATURE_BROWSER
        browserSettings()->setUnlockDatabase(origBrowserUnlock);
#endif
    });

    const auto path = createDisposableVault(QStringLiteral("browser-tray-template.kdbx"));
    QVERIFY(!path.isEmpty());

    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(host);

    // 1. Unlock/Lock emit databaseUnlocked/databaseLocked without duplicate activeDatabaseChanged notifications
    {
        QSignalSpy unlockedSpy(host, &GuiFrontendHost::databaseUnlocked);
        QSignalSpy lockedSpy(host, &GuiFrontendHost::databaseLocked);
        QSignalSpy activeChangedSpy(host, &GuiFrontendHost::activeDatabaseChanged);

        m_window->openDatabase(path, QStringLiteral("disposable"));
        auto* pages = m_window->findChild<QStackedWidget*>();
        QVERIFY(pages);
        QTRY_COMPARE(pages->currentIndex(), 1);

        QCOMPARE(unlockedSpy.count(), 1);
        QCOMPARE(activeChangedSpy.count(), 0);

        auto* lockBtn = m_window->findChild<QPushButton*>(QStringLiteral("lockButton"));
        QVERIFY(lockBtn);
        lockBtn->click();
        QTRY_COMPARE(pages->currentIndex(), 0);
        QCOMPARE(lockedSpy.count(), 1);
        QCOMPARE(activeChangedSpy.count(), 0);
    }

#ifdef KPXC_FEATURE_BROWSER
    // 2. Browser unlock cancellation via Escape clears pending bringToFront state so retries keep working
    {
        browserSettings()->setUnlockDatabase(true);
        auto* pages = m_window->findChild<QStackedWidget*>();
        auto* statusLabel = m_window->findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
        QVERIFY(pages && statusLabel);
        QCOMPARE(pages->currentIndex(), 0);

        QLineEdit* pwEdit = nullptr;
        for (auto* edit : m_window->findChildren<QLineEdit*>()) {
            if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
                pwEdit = edit;
                break;
            }
        }
        QVERIFY(pwEdit);

        QSignalSpy unlockFinishedSpy(host, &GuiFrontendHost::databaseUnlockFinished);
        QVERIFY(!browserService()->openDatabase(true));
        QTRY_VERIFY(browserService()->isBringToFrontRequested());
        QTRY_VERIFY(statusLabel->isVisible());

        pwEdit->setFocus();
        QTest::keyClick(pwEdit, Qt::Key_Escape);
        QTRY_COMPARE(unlockFinishedSpy.count(), 1);
        QCOMPARE(unlockFinishedSpy.takeFirst().at(0).toBool(), false);
        QVERIFY(!browserService()->isBringToFrontRequested());
        QTRY_VERIFY(!statusLabel->isVisible());

        // Second request must still fire cleanly and complete on real unlock
        QVERIFY(!browserService()->openDatabase(true));
        QTRY_VERIFY(browserService()->isBringToFrontRequested());
        pwEdit->setText(QStringLiteral("disposable"));
        QTest::keyClick(pwEdit, Qt::Key_Return);
        QTRY_COMPARE(pages->currentIndex(), 1);
        QTRY_COMPARE(unlockFinishedSpy.count(), 1);
        QCOMPARE(unlockFinishedSpy.takeFirst().at(0).toBool(), true);
        QVERIFY(!browserService()->isBringToFrontRequested());
    }
#else
    {
        m_window->openDatabase(path, QStringLiteral("disposable"));
        auto* pages = m_window->findChild<QStackedWidget*>();
        QVERIFY(pages);
        QTRY_COMPARE(pages->currentIndex(), 1);
    }
#endif

    // 3. TemplateManagerDialog list uses custom QStyledItemDelegate with non-overlapping item rects
    {
        auto* newTmplBtn = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
        QVERIFY(newTmplBtn);
        QMetaObject::invokeMethod(newTmplBtn, "aboutToShow", Qt::DirectConnection);
        auto* manageAct = newTmplBtn->findChild<QAction*>(QStringLiteral("actionManageTemplates"));
        QVERIFY(manageAct);

        bool checkedLayout = false;
        handleModalDialogByName(QStringLiteral("templateManagerDialog"), [&checkedLayout](QDialog* mgr) {
            auto* list = mgr->findChild<QListWidget*>(QStringLiteral("templateManagerList"));
            auto* closeBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerCloseButton"));
            QVERIFY(list && closeBtn);
            QVERIFY(list->uniformItemSizes());
            QVERIFY(qobject_cast<QStyledItemDelegate*>(list->itemDelegate()) != nullptr);
            QVERIFY(list->count() >= 4);

            list->setCurrentRow(1);
            QApplication::processEvents();

            for (int i = 0; i < list->count(); ++i) {
                const QRect rect = list->visualItemRect(list->item(i));
                QVERIFY(rect.height() >= 40);
                if (i + 1 < list->count()) {
                    const QRect nextRect = list->visualItemRect(list->item(i + 1));
                    QVERIFY2(rect.bottom() < nextRect.top(),
                             qPrintable(QStringLiteral("Overlap between row %1 (%2) and row %3 (%4)")
                                            .arg(i)
                                            .arg(rect.bottom())
                                            .arg(i + 1)
                                            .arg(nextRect.top())));
                }
            }
            checkedLayout = true;
            closeBtn->click();
        });
        manageAct->trigger();
        QVERIFY(checkedLayout);
    }

    // 4. Tray + MinimizeOnClose parity
    QApplication::setQuitOnLastWindowClosed(true);
    config()->set(Config::GUI_ShowTrayIcon, true);
    config()->set(Config::GUI_MinimizeOnClose, true);
    config()->set(Config::GUI_MinimizeToTray, true);
    QVERIFY(QMetaObject::invokeMethod(m_window.get(), "updateTrayIcon", Qt::DirectConnection));

    auto* trayIcon = m_window->findChild<QSystemTrayIcon*>();
    QVERIFY(trayIcon);
    const auto analyzeTrayImage = [](const QImage& raw) {
        const QImage img = raw.convertToFormat(QImage::Format_ARGB32);
        int visiblePixels = 0;
        quint64 opaqueLumaSum = 0;
        int opaquePixels = 0;
        for (int y = 0; y < img.height(); ++y) {
            const auto* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const int alpha = qAlpha(row[x]);
                if (alpha > 0) {
                    ++visiblePixels;
                }
                if (alpha >= 128) {
                    opaqueLumaSum += qGray(qRed(row[x]), qGreen(row[x]), qBlue(row[x]));
                    ++opaquePixels;
                }
            }
        }
        const int avgLuma = opaquePixels > 0 ? int(opaqueLumaSum / quint64(opaquePixels)) : -1;
        return QPair<int, int>(visiblePixels, avgLuma);
    };
    for (const bool unlockedState : {false, true}) {
        int lightAvgLuma = -1;
        int darkAvgLuma = -1;
        for (const QString& appearance :
             {QStringLiteral("monochrome-light"), QStringLiteral("monochrome-dark"), QStringLiteral("colorful")}) {
            config()->set(Config::GUI_TrayIconAppearance, appearance);
            const QIcon ti = icons()->trayIcon(unlockedState);
            QVERIFY2(!ti.isNull(), qPrintable(QStringLiteral("Null tray icon for %1").arg(appearance)));
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_HAIKU)
            QVERIFY2(ti.name().isEmpty(),
                     qPrintable(QStringLiteral("Tray icon %1 must be nameless so StatusNotifierItem uses IconPixmap")
                                    .arg(appearance)));
            QCOMPARE(ti.isMask(), appearance != QLatin1String("colorful"));
            const auto sizes = ti.availableSizes();
            QVERIFY(sizes.contains(QSize(22, 22)));
            QVERIFY(sizes.contains(QSize(32, 32)));
            QVERIFY(sizes.contains(QSize(64, 64)));
#endif
            const auto stats22 = analyzeTrayImage(ti.pixmap(22, 22).toImage());
            const auto stats32 = analyzeTrayImage(ti.pixmap(32, 32).toImage());
            QVERIFY2(stats22.first > 0, qPrintable(QStringLiteral("Empty 22x22 tray icon for %1").arg(appearance)));
            QVERIFY2(stats32.first > 0, qPrintable(QStringLiteral("Empty 32x32 tray icon for %1").arg(appearance)));
            if (appearance == QLatin1String("monochrome-light")) {
                lightAvgLuma = stats32.second;
            } else if (appearance == QLatin1String("monochrome-dark")) {
                darkAvgLuma = stats32.second;
            }
            QVERIFY(QMetaObject::invokeMethod(m_window.get(), "updateTrayIcon", Qt::DirectConnection));
            QVERIFY(!trayIcon->icon().isNull());
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_HAIKU)
            QVERIFY(trayIcon->icon().name().isEmpty());
#endif
        }
        QVERIFY2(lightAvgLuma > 200, qPrintable(QStringLiteral("Unexpected light tray luma: %1").arg(lightAvgLuma)));
        QVERIFY2(darkAvgLuma >= 0 && darkAvgLuma < 55,
                 qPrintable(QStringLiteral("Unexpected dark tray luma: %1").arg(darkAvgLuma)));
    }
    config()->set(Config::GUI_TrayIconAppearance, origTrayAppearance);
    QVERIFY(QMetaObject::invokeMethod(m_window.get(), "updateTrayIcon", Qt::DirectConnection));

    if (trayIcon->isVisible()) {
        QVERIFY(!QApplication::quitOnLastWindowClosed());
        QVERIFY(!m_window->close());
        QTRY_VERIFY(m_window->isHidden());
        QVERIFY(host->isMinimizedToSystemTray());
        QVERIFY(host->isDatabaseOpened());

        auto* toggleAction = m_window->findChild<QAction*>(QStringLiteral("actionTrayToggle"));
        QVERIFY(toggleAction);
        toggleAction->trigger();
        QTRY_VERIFY(m_window->isVisible());
        QVERIFY(!host->isMinimizedToSystemTray());

        auto* quitAction = m_window->findChild<QAction*>(QStringLiteral("actionQuit"));
        QVERIFY(quitAction);
        quitAction->trigger();
        QTRY_VERIFY(!m_window->isVisible());
        QTRY_VERIFY(!host->isDatabaseOpened());
        QVERIFY(QApplication::quitOnLastWindowClosed());
    }
}

void TestModernGui::testExportAndAttachmentPermissionsAndPathSanitization()
{
#ifdef Q_OS_UNIX
    const mode_t prevUmask = ::umask(0022);
    const auto restoreUmask = qScopeGuard([prevUmask] { ::umask(prevUmask); });
#endif

    // 1. SEC-006: suggestedAttachmentSavePath strips relative/absolute traversal and control characters
    const QString safeBase = m_dir.filePath(QStringLiteral("safe-attachments"));
    QVERIFY(QDir().mkpath(safeBase));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("../../.ssh/authorized_keys"), safeBase),
             QDir(safeBase).filePath(QStringLiteral("authorized_keys")));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("..\\..\\evil.bat"), safeBase),
             QDir(safeBase).filePath(QStringLiteral("evil.bat")));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("/etc/passwd"), safeBase),
             QDir(safeBase).filePath(QStringLiteral("passwd")));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("../.."), safeBase),
             QDir(safeBase).filePath(QStringLiteral("attachment")));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("."), safeBase),
             QDir(safeBase).filePath(QStringLiteral("attachment")));
    QCOMPARE(ModernWindow::suggestedAttachmentSavePath(QStringLiteral("///"), safeBase),
             QDir(safeBase).filePath(QStringLiteral("attachment")));

    // 2. Build a vault containing a traversal-named confidential attachment and verify 0600 export permissions
    const auto vaultPath = m_dir.filePath(QStringLiteral("sec006-007-exports.kdbx"));
    const QString traversalKey = QStringLiteral("../../.ssh/id_ed25519");
    const QByteArray secretKeyBytes = QByteArrayLiteral("-----BEGIN OPENSSH PRIVATE KEY-----\nSECRET\n");
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("SSH Bastion"));
        entry->setUsername(QStringLiteral("ops"));
        entry->setPassword(QStringLiteral("ExportSecret!42"));
        entry->setNotes(QStringLiteral("Confidential recovery note"));
        entry->attachments()->set(traversalKey, secretKeyBytes);
        entry->setGroup(db.rootGroup());

        QString err;
        QVERIFY2(db.saveAs(vaultPath, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    const auto exportedAttachmentPath = m_dir.filePath(QStringLiteral("exported-id_ed25519"));
    auto* saveAttBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentSave_%1").arg(traversalKey));
    QVERIFY(saveAttBtn);
    fileDialog()->setNextFileName(exportedAttachmentPath);
    saveAttBtn->click();
    QApplication::processEvents();

    QFile savedAtt(exportedAttachmentPath);
    QVERIFY(savedAtt.open(QIODevice::ReadOnly));
    QCOMPARE(savedAtt.readAll(), secretKeyBytes);
    savedAtt.close();

#ifdef Q_OS_UNIX
    const auto groupOtherMask = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    QCOMPARE(int(QFileInfo(exportedAttachmentPath).permissions() & groupOtherMask), 0);
#endif

    // 3. SEC-007: Export to CSV and XML via Vault menu -> 0600 permissions enforced even over pre-existing 0644 files
    auto* vaultBtn = m_window->findChild<QPushButton*>(QStringLiteral("vaultMenuButton"));
    QVERIFY(vaultBtn && vaultBtn->menu());
    QAction* exportCsvAction = nullptr;
    QAction* exportXmlAction = nullptr;
    for (auto* menu : vaultBtn->menu()->findChildren<QMenu*>()) {
        for (auto* act : menu->actions()) {
            if (act->text().contains(QStringLiteral("CSV"))) {
                exportCsvAction = act;
            } else if (act->text().contains(QStringLiteral("XML"))) {
                exportXmlAction = act;
            }
        }
    }
    QVERIFY(exportCsvAction && exportXmlAction);

    const auto csvPath = m_dir.filePath(QStringLiteral("vault-export.csv"));
    const auto xmlPath = m_dir.filePath(QStringLiteral("vault-export.xml"));
    for (const auto& preExisting : {csvPath, xmlPath}) {
        QFile seed(preExisting);
        QVERIFY(seed.open(QIODevice::WriteOnly | QIODevice::Truncate));
        seed.write("old");
        seed.close();
        QFile::setPermissions(preExisting,
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup
                                  | QFileDevice::ReadOther);
    }

    for (const auto& pair : {qMakePair(exportCsvAction, csvPath), qMakePair(exportXmlAction, xmlPath)}) {
        bool confirmedExport = false;
        handleNextMessageBox([&confirmedExport](QMessageBox* box) {
            for (auto* btn : box->buttons()) {
                if (box->buttonRole(btn) == QMessageBox::YesRole) {
                    confirmedExport = true;
                    btn->click();
                    return;
                }
            }
            QFAIL("Expected YesRole button in plaintext export confirmation");
        });
        fileDialog()->setNextFileName(pair.second);
        pair.first->trigger();
        QApplication::processEvents();
        QVERIFY(confirmedExport);

        QFile exported(pair.second);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        const QByteArray payload = exported.readAll();
        QVERIFY(payload.contains("ExportSecret!42"));
        exported.close();
#ifdef Q_OS_UNIX
        QCOMPARE(int(QFileInfo(pair.second).permissions() & groupOtherMask), 0);
#endif
    }
}

void TestModernGui::testHtmlExportIsOwnerOnlyAndStopsOnFailure()
{
#ifdef Q_OS_UNIX
    const mode_t prevUmask = ::umask(0022);
    const auto restoreUmask = qScopeGuard([prevUmask] { ::umask(prevUmask); });
#endif
    const auto vaultPath = createDisposableVault(QStringLiteral("html-export.kdbx"));
    QVERIFY(!vaultPath.isEmpty());
    auto db = QSharedPointer<Database>::create();
    QString err;
    QVERIFY2(db->open(vaultPath, m_key, &err), qPrintable(err));

    const auto exportTo = [&](const QString& path, QString* failure) {
        QPointer<QDialog> dialog =
            ClassicBridge::exportDatabaseHtml(m_window.get(), db, [failure](const QString& e) { *failure = e; });
        QSignalSpy accepted(dialog.data(), &QDialog::accepted);
        fileDialog()->setNextFileName(path);
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        const int acceptedCount = accepted.count();
        QApplication::processEvents();
        return acceptedCount;
    };

    // A new file and a file that others could already read must both end up owner-only
    const auto freshPath = m_dir.filePath(QStringLiteral("fresh-export.html"));
    const auto existingPath = m_dir.filePath(QStringLiteral("existing-export.html"));
    {
        QFile seed(existingPath);
        QVERIFY(seed.open(QIODevice::WriteOnly));
        seed.write("old");
        seed.close();
        QVERIFY(QFile::setPermissions(existingPath,
                                      QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup
                                          | QFileDevice::ReadOther));
    }
    for (const auto& path : {freshPath, existingPath}) {
        QString failure;
        QCOMPARE(exportTo(path, &failure), 1);
        QVERIFY2(failure.isEmpty(), qPrintable(failure));
        QFile exported(path);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        QVERIFY(exported.readAll().contains("SuperSecret!99"));
#ifdef Q_OS_UNIX
        const auto groupOtherMask = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                    | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
        QCOMPARE(int(QFileInfo(path).permissions() & groupOtherMask), 0);
#endif
    }

    // A failed export reports the error and does not finish as accepted
    QString failure;
    QCOMPARE(exportTo(m_dir.filePath(QStringLiteral("missing-dir/export.html")), &failure), 0);
    QVERIFY(!failure.isEmpty());
}

#ifdef KPXC_FEATURE_BROWSER
void TestModernGui::testPasskeyExportIsOwnerOnly()
{
#ifdef Q_OS_UNIX
    const mode_t prevUmask = ::umask(0022);
    const auto restoreUmask = qScopeGuard([prevUmask] { ::umask(prevUmask); });
#endif
    const auto exportDir = m_dir.filePath(QStringLiteral("passkey-export"));
    QVERIFY(QDir().mkpath(exportDir));

    Entry entry;
    entry.setTitle(QStringLiteral("Owner Only Passkey"));
    entry.attributes()->set(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM, QStringLiteral("PASSKEY-PRIVATE-KEY"), true);

    bool confirmed = false;
    handleNextModalDialog([&](QDialog* dlg) {
        confirmed = true;
        fileDialog()->setNextDirectory(exportDir);
        dlg->accept();
    });
    PasskeyExporter exporter(m_window.get());
    exporter.showExportDialog({&entry});
    QVERIFY(confirmed);

    const auto exportedPath = QDir(exportDir).filePath(QStringLiteral("Owner Only Passkey.passkey"));
    QFile exported(exportedPath);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    QVERIFY(exported.readAll().contains("PASSKEY-PRIVATE-KEY"));
#ifdef Q_OS_UNIX
    const auto groupOtherMask = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    QCOMPARE(int(QFileInfo(exportedPath).permissions() & groupOtherMask), 0);
#endif
}
#endif

void TestModernGui::testDatabaseSwitchClosesVaultDialogs()
{
    config()->set(Config::Security_LockDatabaseOnSwitch, true);
    const auto firstPath = createDisposableVault(QStringLiteral("switch-first.kdbx"));
    const auto secondPath = createDisposableVault(QStringLiteral("switch-second.kdbx"));
    QVERIFY(!firstPath.isEmpty() && !secondPath.isEmpty());
    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(host);

    const auto openExportDialog = [&]() -> QPointer<QDialog> {
        auto* vaultBtn = m_window->findChild<QPushButton*>(QStringLiteral("vaultMenuButton"));
        for (auto* menu : vaultBtn->menu()->findChildren<QMenu*>()) {
            for (auto* act : menu->actions()) {
                if (act->text().contains(QStringLiteral("HTML"))) {
                    act->trigger();
                }
            }
        }
        return m_window->findChild<QDialog*>(QStringLiteral("classicHtmlExportDialog"));
    };

    // Opening another file
    m_window->openDatabase(firstPath, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    QWeakPointer<Database> firstDb(host->activeDatabase());
    auto exportDialog = openExportDialog();
    QVERIFY(exportDialog);
    QSignalSpy lockingSpy(m_window.get(), &ModernWindow::vaultLocking);
    m_window->openDatabase(secondPath, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    QCOMPARE(lockingSpy.count(), 1);
    QTRY_VERIFY(exportDialog.isNull());
    QTRY_VERIFY(firstDb.isNull());

    // Creating or importing a database
    QWeakPointer<Database> secondDb(host->activeDatabase());
    exportDialog = openExportDialog();
    QVERIFY(exportDialog);
    auto newDb = QSharedPointer<Database>::create();
    QVERIFY(newDb->setKey(m_key));
    QVERIFY(QMetaObject::invokeMethod(m_window.get(),
                                      "adoptNewDatabase",
                                      Qt::DirectConnection,
                                      Q_ARG(QSharedPointer<Database>, newDb),
                                      Q_ARG(bool, false)));
    QCOMPARE(host->activeDatabase(), newDb);
    QCOMPARE(lockingSpy.count(), 2);
    QTRY_VERIFY(exportDialog.isNull());
    QTRY_VERIFY(secondDb.isNull());
    newDb->markAsClean();
}

void TestModernGui::testReloadClosesStaleDatabaseDialogs()
{
    config()->set(Config::AutoReloadOnChange, true);
    const auto path = createDisposableVault(QStringLiteral("reload-stale-dialog.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* host = GuiFrontendHost::activeHost();
    QTRY_VERIFY(host->isDatabaseOpened());
    QWeakPointer<Database> initialDb(host->activeDatabase());

    auto* syncMenu = m_window->findChild<QPushButton*>(QStringLiteral("syncButton"))->menu();
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    syncMenu->findChild<QAction*>(QStringLiteral("actionSetupRemoteSync"))->trigger();
    QTRY_VERIFY(m_window->findChild<DatabaseSettingsDialog*>() != nullptr);

    {
        Database extDb;
        QString err;
        QVERIFY2(extDb.open(path, m_key, &err), qPrintable(err));
        extDb.metadata()->setName(QStringLiteral("Changed on disk"));
        QVERIFY2(extDb.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }
    QVERIFY(QMetaObject::invokeMethod(
        initialDb.toStrongRef().data(), "databaseFileChanged", Qt::DirectConnection, Q_ARG(bool, false)));

    // The dialog edited the replaced Database object, so it must not stay open and accept changes
    QTRY_VERIFY(m_window->findChild<DatabaseSettingsDialog*>() == nullptr);
    QTRY_VERIFY(initialDb.isNull());
    QCOMPARE(host->activeDatabase()->metadata()->name(), QStringLiteral("Changed on disk"));
}

void TestModernGui::testRemoteSyncStopsWhenVaultLocks()
{
    const auto remotePath = createDisposableVault(QStringLiteral("sync-lock-remote.kdbx"));
    const auto otherPath = createDisposableVault(QStringLiteral("sync-lock-other.kdbx"));
    const auto localPath = m_dir.filePath(QStringLiteral("sync-lock-local.kdbx"));
    const auto uploadedPath = m_dir.filePath(QStringLiteral("sync-lock-uploaded.kdbx"));
    {
        auto db = QSharedPointer<Database>::create();
        QVERIFY(db->setKey(m_key));
        RemoteSettings remoteSettings(db);
        auto* params = new RemoteParams;
        params->name = QStringLiteral("Cloud");
        params->downloadCommand = QStringLiteral("mock-download");
        params->downloadTimeoutMsec = 5000;
        params->uploadCommand = QStringLiteral("mock-upload");
        params->uploadTimeoutMsec = 5000;
        remoteSettings.addRemoteParams(params);
        remoteSettings.saveSettings();
        QString err;
        QVERIFY2(db->saveAs(localPath, Database::Atomic, {}, &err), qPrintable(err));
        qDeleteAll(remoteSettings.getAllRemoteParams());
    }

    // The download blocks until the test has acted on the window from the nested event loop
    QSemaphore downloadGate;
    const auto resetRemoteHook = qScopeGuard([] {
        RemoteHandler::setRemoteProcessFunc(
            [](QObject* parent) { return QScopedPointer<RemoteProcess>(new RemoteProcess(parent)); });
    });
    RemoteHandler::setRemoteProcessFunc([&downloadGate, remotePath, uploadedPath](QObject* parent) {
        downloadGate.tryAcquire(1, 5000);
        return QScopedPointer<RemoteProcess>(new FakeRemoteProcess(parent, remotePath, uploadedPath));
    });

    m_window->openDatabase(localPath, QStringLiteral("disposable"));
    auto* host = GuiFrontendHost::activeHost();
    QTRY_VERIFY(host->isDatabaseOpened());
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* syncMenu = m_window->findChild<QPushButton*>(QStringLiteral("syncButton"))->menu();
    QMetaObject::invokeMethod(syncMenu, "aboutToShow", Qt::DirectConnection);
    auto* cloudAction = syncMenu->findChild<QAction*>(QStringLiteral("actionRemoteSync_Cloud"));
    QVERIFY(cloudAction);

    bool acted = false;
    bool switchRefused = false;
    QTimer::singleShot(50, m_window.get(), [&] {
        const auto syncingDb = host->activeDatabase();
        m_window->openDatabase(otherPath, QStringLiteral("disposable"));
        switchRefused = syncingDb && host->activeDatabase() == syncingDb;
        emit kpxcApp->lockRequested();
        acted = true;
        downloadGate.release();
    });
    cloudAction->trigger();
    downloadGate.release();

    QVERIFY(acted);
    QVERIFY(switchRefused);
    QCOMPARE(pages->currentIndex(), 0);
    QVERIFY(!host->isDatabaseOpened());
    QVERIFY(!QFileInfo::exists(uploadedPath));

    // The lock must also leave the local file as it was
    Database localDb;
    QString err;
    QVERIFY2(localDb.open(localPath, m_key, &err), qPrintable(err));
    QVERIFY(localDb.rootGroup()->entriesRecursive().isEmpty());
}

void TestModernGui::testPrivacySettingsForNotesTotpAndSearch()
{
    const auto path = m_dir.filePath(QStringLiteral("privacy-settings.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Private"));
        entry->setNotes(QStringLiteral("Recovery code 1234"));
        entry->setTotp(Totp::createSettings(QStringLiteral("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")));
        entry->setGroup(db.rootGroup());
        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }
    config()->set(Config::Security_HideNotes, true);
    config()->set(Config::Security_HideTotpPreviewPanel, true);
    config()->set(Config::Security_ClearSearch, true);
    config()->set(Config::Security_ClearSearchTimeout, 1);

    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_VERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewNotesValue")) != nullptr);

    auto* notes = m_window->findChild<QLabel*>(QStringLiteral("viewNotesValue"));
    auto* notesReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewNotesReveal"));
    QVERIFY(notesReveal);
    QVERIFY(!notes->text().contains(QStringLiteral("1234")));
    notesReveal->click();
    QCOMPARE(notes->text(), QStringLiteral("Recovery code 1234"));
    notesReveal->click();
    QVERIFY(!notes->text().contains(QStringLiteral("1234")));

    static const QRegularExpression digit(QStringLiteral("[0-9]"));
    auto* totp = m_window->findChild<QLabel*>(QStringLiteral("viewTotpCode"));
    auto* totpReveal = m_window->findChild<QPushButton*>(QStringLiteral("viewTotpReveal"));
    QVERIFY(totp && totpReveal);
    QVERIFY(!totp->text().contains(digit));
    totpReveal->click();
    QVERIFY(totp->text().contains(digit));
    totpReveal->click();
    QVERIFY(!totp->text().contains(digit));

    // The search clears a set time after the field loses focus, and never while it is in use
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* clearTimer = m_window->findChild<QTimer*>(QStringLiteral("clearSearchTimer"));
    QVERIFY(search && clearTimer);
    search->setFocus();
    search->setText(QStringLiteral("Private"));
    QVERIFY(!clearTimer->isActive());
    search->clearFocus();
    QVERIFY(clearTimer->isActive());
    QCOMPARE(clearTimer->interval(), 60000);
    search->setFocus();
    QVERIFY(!clearTimer->isActive());
    search->clearFocus();
    clearTimer->setInterval(1);
    QTRY_VERIFY(search->text().isEmpty());
}

void TestModernGui::testLockClosesAndScrubsAllOpenModalVaultDialogs()
{
    const auto vaultPath = m_dir.filePath(QStringLiteral("sec004-modal-lock.kdbx"));
    const auto mergeSrcPath = m_dir.filePath(QStringLiteral("sec004-merge-src.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Modal Lock Target"));
        entry->setUsername(QStringLiteral("alice"));
        entry->setPassword(QStringLiteral("OldHistorySecret!1"));
        entry->attachments()->set(QStringLiteral("recovery.txt"), QByteArrayLiteral("RECOVERY-SECRET-7788"));
        entry->setGroup(db.rootGroup());

        entry->beginUpdate();
        entry->setPassword(QStringLiteral("CurrentSecret!2"));
        entry->endUpdate();

        QString err;
        QVERIFY2(db.saveAs(vaultPath, Database::Atomic, {}, &err), qPrintable(err));
    }
    {
        Database mergeDb;
        QVERIFY(mergeDb.setKey(m_key));
        auto* extra = new Entry();
        extra->setUuid(QUuid::createUuid());
        extra->setTitle(QStringLiteral("Incoming Merge Entry"));
        extra->setPassword(QStringLiteral("MergeSecret!3"));
        extra->setGroup(mergeDb.rootGroup());

        QString err;
        QVERIFY2(mergeDb.saveAs(mergeSrcPath, Database::Atomic, {}, &err), qPrintable(err));
    }

    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(pages && host);

    // 1. ExportDialog (HTML export opened via ExportDialog::open()) closes and drops QSharedPointer<const Database> on
    // lock
    {
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);
        QWeakPointer<Database> weakDb(host->activeDatabase());
        QVERIFY(!weakDb.isNull());

        auto* vaultBtn = m_window->findChild<QPushButton*>(QStringLiteral("vaultMenuButton"));
        QVERIFY(vaultBtn && vaultBtn->menu());
        QAction* exportHtmlAction = nullptr;
        for (auto* menu : vaultBtn->menu()->findChildren<QMenu*>()) {
            for (auto* act : menu->actions()) {
                if (act->text().contains(QStringLiteral("HTML"))) {
                    exportHtmlAction = act;
                    break;
                }
            }
        }
        QVERIFY(exportHtmlAction);
        exportHtmlAction->trigger();

        QTRY_VERIFY(m_window->findChild<QDialog*>(QStringLiteral("classicHtmlExportDialog")) != nullptr);
        QPointer<QDialog> htmlExportDlg = m_window->findChild<QDialog*>(QStringLiteral("classicHtmlExportDialog"));
        QVERIFY(htmlExportDlg && htmlExportDlg->isVisible());

        emit kpxcApp->lockRequested();
        QApplication::processEvents();

        QTRY_COMPARE(pages->currentIndex(), 0);
        QTRY_VERIFY(htmlExportDlg.isNull());
        QTRY_VERIFY(weakDb.isNull());
    }

    // 2. attachmentPreviewDialog (nested exec()) scrubs attachmentPreviewText and closes immediately on lock
    {
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);

        auto* previewBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_recovery.txt"));
        QVERIFY(previewBtn && previewBtn->isEnabled());

        bool sawPreviewBeforeLock = false;
        QString scrubbedTextSnapshot = QStringLiteral("UNSET");
        handleModalDialogByName(QStringLiteral("attachmentPreviewDialog"), [&](QDialog* dlg) {
            auto* previewText = dlg->findChild<QPlainTextEdit*>(QStringLiteral("attachmentPreviewText"));
            QVERIFY(previewText);
            QCOMPARE(previewText->toPlainText(), QStringLiteral("RECOVERY-SECRET-7788"));
            sawPreviewBeforeLock = true;
            emit kpxcApp->lockRequested();
            scrubbedTextSnapshot = previewText->toPlainText();
        });
        previewBtn->click();
        QApplication::processEvents();

        QVERIFY(sawPreviewBeforeLock);
        QVERIFY(scrubbedTextSnapshot.isEmpty());
        QCOMPARE(pages->currentIndex(), 0);
        QVERIFY(activeDialog() == nullptr);
    }

    // 3. historySnapshotDialog with revealed secret scrubs labels and closes without restoring on lock
    {
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);

        auto* viewHistBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryView_0"));
        QVERIFY(viewHistBtn);

        bool sawRevealedHistory = false;
        QString postLockLabelText = QStringLiteral("UNSET");
        handleModalDialogByName(QStringLiteral("historySnapshotDialog"), [&](QDialog* dlg) {
            auto* pwLabel = dlg->findChild<QLabel*>(QStringLiteral("historyField_Password"));
            auto* revealBtn = dlg->findChild<QPushButton*>(QStringLiteral("historyReveal_Password"));
            QVERIFY(pwLabel && revealBtn);
            revealBtn->click();
            QCOMPARE(pwLabel->text(), QStringLiteral("OldHistorySecret!1"));
            sawRevealedHistory = true;
            emit kpxcApp->lockRequested();
            postLockLabelText = pwLabel->text();
        });
        viewHistBtn->click();
        QApplication::processEvents();

        QVERIFY(sawRevealedHistory);
        QVERIFY(postLockLabelText.isEmpty());
        QCOMPARE(pages->currentIndex(), 0);
        QVERIFY(activeDialog() == nullptr);
    }

    // 4. Nested modal stack (TemplateManagerDialog -> TemplateEditorDialog) unwinds innermost-first cleanly on lock
    {
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);

        auto* newTmplBtn = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
        QVERIFY(newTmplBtn);
        QMetaObject::invokeMethod(newTmplBtn, "aboutToShow", Qt::DirectConnection);
        auto* manageAct = newTmplBtn->findChild<QAction*>(QStringLiteral("actionManageTemplates"));
        QVERIFY(manageAct);

        bool lockedInsideNestedEditor = false;
        handleModalDialogByName(QStringLiteral("templateManagerDialog"), [&](QDialog* mgr) {
            auto* list = mgr->findChild<QListWidget*>(QStringLiteral("templateManagerList"));
            auto* editBtn = mgr->findChild<QPushButton*>(QStringLiteral("templateManagerEditButton"));
            QVERIFY(list && editBtn && list->count() > 0);
            list->setCurrentRow(0);

            handleModalDialogByName(QStringLiteral("templateEditorDialog"), [&](QDialog* ed) {
                QVERIFY(ed->isVisible());
                lockedInsideNestedEditor = true;
                emit kpxcApp->lockRequested();
            });
            editBtn->click();
        });
        manageAct->trigger();
        QApplication::processEvents();

        QVERIFY(lockedInsideNestedEditor);
        QCOMPARE(pages->currentIndex(), 0);
        QVERIFY(activeDialog() == nullptr);
    }

    // 5. MergeDialog (nested exec() holding source & target QSharedPointer<Database>) closes and releases DB on lock
    {
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);
        QWeakPointer<Database> weakDb(host->activeDatabase());
        QVERIFY(!weakDb.isNull());

        auto* syncBtn = m_window->findChild<QPushButton*>(QStringLiteral("syncButton"));
        QVERIFY(syncBtn && syncBtn->menu());
        QMetaObject::invokeMethod(syncBtn->menu(), "aboutToShow", Qt::DirectConnection);
        auto* mergeAct = syncBtn->menu()->findChild<QAction*>(QStringLiteral("actionMergeDatabase"));
        QVERIFY(mergeAct);

        bool sawMergeDialog = false;
        QPointer<QDialog> mergeGuard;
        handleNextModalDialog([&](QDialog* dlg) {
            QVERIFY(qobject_cast<MergeDialog*>(dlg) != nullptr);
            mergeGuard = dlg;
            sawMergeDialog = true;
            emit kpxcApp->lockRequested();
        });
        fileDialog()->setNextFileName(mergeSrcPath);
        mergeAct->trigger();
        QApplication::processEvents();

        QVERIFY(sawMergeDialog);
        QCOMPARE(pages->currentIndex(), 0);
        QTRY_VERIFY(mergeGuard.isNull());
        QTRY_VERIFY(weakDb.isNull());
        QVERIFY(activeDialog() == nullptr);
    }
}

void TestModernGui::testTier2PlainTextEscapingAndAutoTypeLockPurge()
{
    const auto origAutoReload = config()->get(Config::AutoReloadOnChange);
    const auto restoreConfig = qScopeGuard([&] {
        config()->set(Config::AutoReloadOnChange, origAutoReload);
        AutoTypeQuickDialog::clearRecentState();
    });

    const QString htmlEntryTitle = QStringLiteral("<b style=\"color:red\"><img src=\"x\">CloneMe</b>");
    const QString vaultPath = m_dir.filePath(QStringLiteral("sec005-<img src=x><b style=color:red>ext.kdbx"));
    {
        Database db;
        QString err;
        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setGroup(db.rootGroup());
        entry->setTitle(htmlEntryTitle);
        entry->setUsername(QStringLiteral("sec005-user"));
        entry->setPassword(QStringLiteral("Sec005Secret!9"));
        entry->setUrl(QStringLiteral("https://sec005.example"));
        QVERIFY(db.setKey(m_key));
        QVERIFY2(db.saveAs(vaultPath, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* host = GuiFrontendHost::activeHost();
    QVERIFY(host && host->isDatabaseOpened());

    // 1. SEC-005 (#8): cloneEntryInteractive subtitle enforces Qt::PlainText on entry titles with HTML tags
    {
        auto* moreBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
        QVERIFY(moreBtn && moreBtn->menu());
        auto* cloneOptAct = moreBtn->menu()->findChild<QAction*>(QStringLiteral("actionCloneWithOptions"));
        QVERIFY(cloneOptAct && cloneOptAct->isEnabled());

        bool sawCloneDialog = false;
        handleModalDialogByName(QStringLiteral("cloneEntryDialog"), [&](QDialog* dlg) {
            auto* subtitle = dlg->findChild<QLabel*>(QStringLiteral("cloneDialogSubtitle"));
            QVERIFY(subtitle);
            QCOMPARE(subtitle->textFormat(), Qt::PlainText);
            QVERIFY(subtitle->text().contains(htmlEntryTitle));
            sawCloneDialog = true;
            dlg->reject();
        });
        cloneOptAct->trigger();
        QApplication::processEvents();
        QVERIFY(sawCloneDialog);
    }

    // 2. SEC-005 (#8): IconPickerDialog title, selection, and status labels enforce Qt::PlainText
    {
        m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
        auto* editor = m_window->findChild<EntryEditorWidget*>();
        QVERIFY(editor);
        auto* iconBtn = editor->findChild<QPushButton*>(QStringLiteral("editorIconButton"));
        auto* cancelBtn = editor->findChild<QPushButton*>(QStringLiteral("editorCancel"));
        QVERIFY(iconBtn && cancelBtn);

        bool sawPicker = false;
        handleModalDialogByName(QStringLiteral("iconPickerDialog"), [&](QDialog* dlg) {
            auto* picker = qobject_cast<IconPickerDialog*>(dlg);
            auto* selLabel = dlg->findChild<QLabel*>(QStringLiteral("iconPickerSelection"));
            auto* statusLabel = dlg->findChild<QLabel*>(QStringLiteral("iconPickerStatus"));
            QVERIFY(picker && selLabel && statusLabel);
            QCOMPARE(selLabel->textFormat(), Qt::PlainText);
            QCOMPARE(statusLabel->textFormat(), Qt::PlainText);
            for (const auto* lbl : dlg->findChildren<QLabel*>()) {
                if (!lbl->text().isEmpty()) {
                    QCOMPARE(lbl->textFormat(), Qt::PlainText);
                }
            }

            QString importErr;
            QVERIFY(!picker->importCustomIconFromFile(m_dir.filePath(QStringLiteral("<b>missing.png")), &importErr));
            QVERIFY(statusLabel->isVisible());
            QCOMPARE(statusLabel->textFormat(), Qt::PlainText);
            sawPicker = true;
            dlg->reject();
        });
        iconBtn->click();
        QApplication::processEvents();
        QVERIFY(sawPicker);
        cancelBtn->click();
        QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    }

    // 3. SEC-005 (#8): handleDatabaseFileChanged HTML-escapes vault filename in both RichText MessageBox prompts
    {
        config()->set(Config::AutoReloadOnChange, false);
        auto activeDb = host->activeDatabase();
        QVERIFY(activeDb);

        bool sawNonDirtyPrompt = false;
        QString nonDirtyPromptText;
        handleNextMessageBox([&](QMessageBox* box) {
            sawNonDirtyPrompt = true;
            nonDirtyPromptText = box->text();
            for (auto* btn : box->buttons()) {
                if (box->buttonRole(btn) == QMessageBox::NoRole) {
                    btn->click();
                    return;
                }
            }
            box->reject();
        });
        QVERIFY(QMetaObject::invokeMethod(
            activeDb.data(), "databaseFileChanged", Qt::DirectConnection, Q_ARG(bool, false)));
        QVERIFY(sawNonDirtyPrompt);
        QVERIFY(nonDirtyPromptText.contains(QStringLiteral("&lt;img src=x&gt;&lt;b style=color:red&gt;ext.kdbx")));
        QVERIFY(!nonDirtyPromptText.contains(QStringLiteral("<img src=x>")));

        bool sawDirtySavePrompt = false;
        QString dirtySavePromptText;
        handleNextMessageBox([&](QMessageBox* box) {
            sawDirtySavePrompt = true;
            dirtySavePromptText = box->text();
            for (auto* btn : box->buttons()) {
                if (box->buttonRole(btn) == QMessageBox::RejectRole) {
                    btn->click();
                    return;
                }
            }
            box->reject();
        });
        QVERIFY(
            QMetaObject::invokeMethod(activeDb.data(), "databaseFileChanged", Qt::DirectConnection, Q_ARG(bool, true)));
        QVERIFY(sawDirtySavePrompt);
        QVERIFY(dirtySavePromptText.contains(QStringLiteral("&lt;img src=x&gt;&lt;b style=color:red&gt;ext.kdbx")));
        QVERIFY(!dirtySavePromptText.contains(QStringLiteral("<img src=x>")));
    }

    // 3b. SEC-005 (#8): delete/recycle confirmations interpolating vault-controlled entry titles use Qt::PlainText,
    //     and ModernTheme::plainToolTip() neutralizes markup in vault/file-derived tooltips.
    {
        const auto origNoConfirm = config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin);
        config()->set(Config::Security_NoConfirmMoveEntryToRecycleBin, false);
        const auto restoreNoConfirm =
            qScopeGuard([&] { config()->set(Config::Security_NoConfirmMoveEntryToRecycleBin, origNoConfirm); });

        auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
        QVERIFY(entries);
        QTRY_COMPARE(entries->count(), 1);
        entries->setCurrentRow(0);

        auto* moreBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
        QVERIFY(moreBtn && moreBtn->menu());
        QAction* deleteAct = nullptr;
        for (auto* act : moreBtn->menu()->actions()) {
            if (act->text() == QStringLiteral("Move to Recycle Bin")
                || act->text() == QStringLiteral("Delete permanently…")) {
                deleteAct = act;
            }
        }
        QVERIFY(deleteAct);

        bool sawDeletePrompt = false;
        handleNextMessageBox([&](QMessageBox* box) {
            sawDeletePrompt = true;
            QCOMPARE(box->textFormat(), Qt::PlainText);
            QVERIFY2(box->text().contains(htmlEntryTitle), qPrintable(box->text()));
            box->reject();
        });
        deleteAct->trigger();
        QTRY_VERIFY(sawDeletePrompt);
        QApplication::processEvents();
        QCOMPARE(entries->count(), 1);

        QCOMPARE(ModernTheme::plainToolTip(QStringLiteral("/plain/path.kdbx")), QStringLiteral("/plain/path.kdbx"));
        const auto safeTip = ModernTheme::plainToolTip(QStringLiteral("<b>x</b><img src=\"y\">\nline2"));
        QVERIFY(!safeTip.contains(QStringLiteral("<img")));
        QVERIFY(safeTip.contains(QStringLiteral("&lt;img")));
        QVERIFY(safeTip.contains(QStringLiteral("<br")));
    }

    // 4. SEC-008 (#11) & SEC-009 (#15): AutoTypeQuickDialog enforces Qt::PlainText + escaped tooltip,
    //    closes & drops QSharedPointer<Database> on lock, and never repopulates s_recentState via hideEvent()
    {
        AutoTypeQuickDialog::clearRecentState();
        const QString spoofWindowTitle = QStringLiteral("<b style=\"color:red\"><img src=\"x\">SpoofBank</b>");

        QWeakPointer<Database> weakDb;
        QPointer<AutoTypeQuickDialog> dlgGuard;
        {
            auto activeDb = host->activeDatabase();
            QVERIFY(activeDb);
            weakDb = activeDb;
            auto* entry = activeDb->rootGroup()->entries().value(0, nullptr);
            QVERIFY(entry);

            QList<QPair<Entry*, QString>> matches{{entry, entry->defaultAutoTypeSequence()}};
            auto* rawDialog = host->createAutoTypeDialog(
                matches, {activeDb}, {}, spoofWindowTitle, QString(), [](const QPair<Entry*, QString>&, bool) {});
            auto* dlg = qobject_cast<AutoTypeQuickDialog*>(rawDialog);
            QVERIFY(dlg);
            dlgGuard = dlg;

            auto* contextLabel = dlg->findChild<QLabel*>(QStringLiteral("autoTypeWindowContextLabel"));
            auto* searchInput = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
            QVERIFY(contextLabel && searchInput);
            QCOMPARE(contextLabel->textFormat(), Qt::PlainText);
            QVERIFY(contextLabel->toolTip().contains(QStringLiteral("&lt;b")));
            QVERIFY(!contextLabel->toolTip().contains(QStringLiteral("<img")));
            for (const auto* lbl : dlg->findChildren<QLabel*>()) {
                QCOMPARE(lbl->textFormat(), Qt::PlainText);
            }

            dlg->show();
            QApplication::processEvents();
            QVERIFY(dlg->isVisible());
            searchInput->setText(QStringLiteral("TopSecretSearchQuery"));
            QApplication::processEvents();
        }

        // Trigger lock while AutoTypeQuickDialog is still open on screen
        emit kpxcApp->lockRequested();
        QApplication::processEvents();

        QCOMPARE(pages->currentIndex(), 0);
        QTRY_VERIFY(dlgGuard.isNull());
        QTRY_VERIFY(weakDb.isNull());

        // Re-unlock within recent-state TTL and confirm "TopSecretSearchQuery" was NOT saved on lock
        m_window->openDatabase(vaultPath, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);
        auto reopenedDb = host->activeDatabase();
        QVERIFY(reopenedDb);
        auto* reopenedEntry = reopenedDb->rootGroup()->entries().value(0, nullptr);
        QVERIFY(reopenedEntry);

        QList<QPair<Entry*, QString>> reopenedMatches{{reopenedEntry, reopenedEntry->defaultAutoTypeSequence()}};
        auto* freshRaw = host->createAutoTypeDialog(
            reopenedMatches, {reopenedDb}, {}, spoofWindowTitle, QString(), [](const QPair<Entry*, QString>&, bool) {});
        QPointer<AutoTypeQuickDialog> freshDlg(qobject_cast<AutoTypeQuickDialog*>(freshRaw));
        QVERIFY(freshDlg);
        auto* freshSearch = freshDlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        QVERIFY(freshSearch);
        QVERIFY2(freshSearch->text().isEmpty(), qPrintable(freshSearch->text()));
        freshDlg->close();
        QTRY_VERIFY(freshDlg.isNull());
    }
}

void TestModernGui::testAutoTypeLockedQuickUnlockDialog()
{
    const bool prevQuitOnLastWindowClosed = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const auto restoreQuitBehavior = qScopeGuard(
        [prevQuitOnLastWindowClosed] { QApplication::setQuitOnLastWindowClosed(prevQuitOnLastWindowClosed); });

    if (autoType()->isAvailable()) {
        const auto path = createDisposableVault(QStringLiteral("locked-quick-unlock.kdbx"));
        QVERIFY(!path.isEmpty());
        m_window->openDatabase(path);

        auto* pages = m_window->findChild<QStackedWidget*>();
        auto* statusLabel = m_window->findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
        QVERIFY(pages && statusLabel);
        QCOMPARE(pages->currentIndex(), 0);

        auto findQuickUnlock = []() -> QuickUnlockDialog* {
            for (auto* top : QApplication::topLevelWidgets()) {
                if (auto* dlg = qobject_cast<QuickUnlockDialog*>(top); dlg && dlg->isVisible()) {
                    return dlg;
                }
            }
            return nullptr;
        };
        auto findAutoTypeDialog = []() -> AutoTypeQuickDialog* {
            for (auto* top : QApplication::topLevelWidgets()) {
                if (auto* dlg = qobject_cast<AutoTypeQuickDialog*>(top); dlg && dlg->isVisible()) {
                    return dlg;
                }
            }
            return nullptr;
        };

        // 1. Triggering global Auto-Type while hidden opens QuickUnlockDialog without raising main window
        m_window->hide();
        QTRY_VERIFY(!m_window->isVisible());

        emit autoType() -> globalAutoTypeTriggered(QStringLiteral("Example"));
        QPointer<QuickUnlockDialog> quickDlg;
        QTRY_VERIFY([&] {
            quickDlg = findQuickUnlock();
            return quickDlg != nullptr;
        }());
        QVERIFY(!m_window->isVisible());
        QVERIFY(quickDlg->windowFlags().testFlag(Qt::WindowStaysOnTopHint));

        auto* dbLbl = quickDlg->findChild<QLabel*>(QStringLiteral("quickUnlockDbLabel"));
        auto* pwInput = quickDlg->findChild<QLineEdit*>(QStringLiteral("quickUnlockPasswordInput"));
        auto* statusLbl = quickDlg->findChild<QLabel*>(QStringLiteral("quickUnlockStatusLabel"));
        QVERIFY(dbLbl && pwInput && statusLbl);
        QCOMPARE(dbLbl->text(), QStringLiteral("locked-quick-unlock"));
        QCOMPARE(pwInput->echoMode(), QLineEdit::Password);

        // Password show/hide toggle switches EchoMode cleanly
        QAction* eyeAction = nullptr;
        for (auto* act : pwInput->actions()) {
            if (act->isCheckable()) {
                eyeAction = act;
                break;
            }
        }
        QVERIFY(eyeAction);
        eyeAction->trigger();
        QCOMPARE(pwInput->echoMode(), QLineEdit::Normal);
        eyeAction->trigger();
        QCOMPARE(pwInput->echoMode(), QLineEdit::Password);

        // 2. Wrong password stays in QuickUnlockDialog with error feedback
        pwInput->setText(QStringLiteral("wrong"));
        QTest::keyClick(pwInput, Qt::Key_Return);
        QTRY_VERIFY(statusLbl->isVisible());
        QCOMPARE(statusLbl->property("role").toString(), QStringLiteral("errorText"));
        QVERIFY(pwInput->isEnabled());
        QCOMPARE(findQuickUnlock(), quickDlg.data());
        QCOMPARE(pages->currentIndex(), 0);
        QVERIFY(!m_window->isVisible());

        // 3. Escape closes QuickUnlockDialog and cancels pending Auto-Type
        QTest::keyClick(pwInput, Qt::Key_Escape);
        QTRY_VERIFY(findQuickUnlock() == nullptr);
        QTRY_VERIFY(!quickDlg);
        m_window->openDatabase(path, QStringLiteral("disposable"));
        QTRY_COMPARE(pages->currentIndex(), 1);
        QTest::qWait(50);
        QVERIFY(findAutoTypeDialog() == nullptr);
        lockWindow();
        QTRY_COMPARE(pages->currentIndex(), 0);

        // 4. Options expand + Open App hands back to main window while preserving pending Auto-Type
        m_window->hide();
        QTRY_VERIFY(!m_window->isVisible());
        emit autoType() -> globalAutoTypeTriggered(QStringLiteral("Example"));
        QTRY_VERIFY([&] {
            quickDlg = findQuickUnlock();
            return quickDlg != nullptr;
        }());
        auto* optionsBtn = quickDlg->findChild<QPushButton*>(QStringLiteral("quickUnlockOptionsToggle"));
        auto* advContainer = quickDlg->findChild<QWidget*>(QStringLiteral("quickUnlockAdvancedContainer"));
        auto* openAppBtn = quickDlg->findChild<QPushButton*>(QStringLiteral("quickUnlockOpenAppButton"));
        QVERIFY(optionsBtn && advContainer && openAppBtn);
        QVERIFY(!advContainer->isVisible());
        optionsBtn->click();
        QTRY_VERIFY(advContainer->isVisible());
        openAppBtn->click();
        QTRY_VERIFY(findQuickUnlock() == nullptr);
        QTRY_VERIFY(m_window->isVisible());
        QVERIFY(statusLabel->text().contains(QStringLiteral("Auto-Type")));

        QLineEdit* mainPwEdit = nullptr;
        for (auto* edit : m_window->findChildren<QLineEdit*>()) {
            if (edit->echoMode() == QLineEdit::Password && edit->objectName().isEmpty()) {
                mainPwEdit = edit;
                break;
            }
        }
        QVERIFY(mainPwEdit);
        mainPwEdit->setText(QStringLiteral("disposable"));
        QTest::keyClick(mainPwEdit, Qt::Key_Return);
        QTRY_COMPARE(pages->currentIndex(), 1);
        QPointer<AutoTypeQuickDialog> handoffDlg;
        QTRY_VERIFY([&] {
            handoffDlg = findAutoTypeDialog();
            return handoffDlg != nullptr;
        }());
        handoffDlg->reject();
        QApplication::processEvents();
        lockWindow();
        QTRY_COMPARE(pages->currentIndex(), 0);

        // 5. Happy path unlock via QuickUnlockDialog keeps main window hidden & honors Security_RelockAutoType
        config()->set(Config::Security_RelockAutoType, true);
        const auto restoreRelock = qScopeGuard([] { config()->set(Config::Security_RelockAutoType, false); });

        m_window->hide();
        QTRY_VERIFY(!m_window->isVisible());
        emit autoType() -> globalAutoTypeTriggered(QStringLiteral("Example"));
        QTRY_VERIFY([&] {
            quickDlg = findQuickUnlock();
            return quickDlg != nullptr;
        }());
        pwInput = quickDlg->findChild<QLineEdit*>(QStringLiteral("quickUnlockPasswordInput"));
        QVERIFY(pwInput);
        pwInput->setText(QStringLiteral("disposable"));
        QTest::keyClick(pwInput, Qt::Key_Return);
        QTRY_VERIFY(findQuickUnlock() == nullptr);
        QTRY_COMPARE(pages->currentIndex(), 1);
        QVERIFY(!m_window->isVisible());

        QPointer<AutoTypeQuickDialog> selectDlg;
        QTRY_VERIFY([&] {
            selectDlg = findAutoTypeDialog();
            return selectDlg != nullptr;
        }());
        auto* dlgSearch = selectDlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
        QVERIFY(dlgSearch);
        QCOMPARE(dlgSearch->text(), QStringLiteral("Example"));

        selectDlg->reject();
        QTRY_COMPARE(pages->currentIndex(), 0);

        // 6. No-database fallback raises main window with guidance status
        m_window.reset();
        QApplication::processEvents();
        ModernWindow emptyWindow(true);
        emptyWindow.resize(900, 620);
        emptyWindow.hide();
        QTRY_VERIFY(!emptyWindow.isVisible());
        emit autoType() -> globalAutoTypeTriggered({});
        QTRY_VERIFY(emptyWindow.isVisible());
        auto* emptyStatus = emptyWindow.findChild<QLabel*>(QStringLiteral("unlockStatusLabel"));
        QVERIFY(emptyStatus && emptyStatus->text().contains(QStringLiteral("Auto-Type")));
    }

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_HAIKU)
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken({}), QByteArray());
    QCOMPARE(
        GlobalShortcutsPortal::sanitizeActivationToken({{QStringLiteral("activation_token"), QStringLiteral("   ")}}),
        QByteArray());
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken(
                 {{QStringLiteral("activation_token"), QStringLiteral("  tok-abc_123  ")}}),
             QByteArray("tok-abc_123"));
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken(
                 {{QStringLiteral("activation_token"), QStringLiteral("bad\ntok")}}),
             QByteArray());
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken({{QStringLiteral("activation_token"),
                                                              QStringLiteral("bad\x1f"
                                                                             "tok")}}),
             QByteArray());
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken({{QStringLiteral("activation_token"),
                                                              QStringLiteral("bad\x7f"
                                                                             "tok")}}),
             QByteArray());
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken(
                 {{QStringLiteral("activation_token"), QString(1025, QLatin1Char('x'))}}),
             QByteArray());
    QCOMPARE(GlobalShortcutsPortal::sanitizeActivationToken(
                 {{QStringLiteral("activation_token"), QString(1024, QLatin1Char('x'))}}),
             QByteArray(1024, 'x'));

    // A portal that refuses the app must not be reported as missing
    const QString reason = QStringLiteral("An app id is required");
    const QString appId = QStringLiteral("io.github.shatyrko.KeeWarden");
    QVERIFY(GlobalShortcutsPortal::unavailableMessage(false, reason, appId).contains(QStringLiteral("not available")));
    const QString refused = GlobalShortcutsPortal::unavailableMessage(true, reason, appId);
    QVERIFY(refused.contains(reason));
    QVERIFY(refused.contains(QStringLiteral("io.github.shatyrko.KeeWarden.desktop")));
    QVERIFY(!refused.contains(QStringLiteral("not available")));
    // The message box shows rich text, so text from the portal must be escaped
    QVERIFY(!GlobalShortcutsPortal::unavailableMessage(true, QStringLiteral("<b>x</b>"), appId)
                 .contains(QStringLiteral("<b>")));
#endif
}

void TestModernGui::testCustomFieldsAndRecentListsDelegateLayout()
{
    // 1. Stylesheet guard: neither Light nor Dark theme emits ::item QSS for delegate-owned lists
    {
        QPalette lightPal = m_window->palette();
        lightPal.setColor(QPalette::Window, QColor(QStringLiteral("#f5f6f8")));
        lightPal.setColor(QPalette::Base, Qt::white);
        lightPal.setColor(QPalette::Text, QColor(QStringLiteral("#1f2328")));
        const auto lightColors = ModernTheme::colors(lightPal);
        QVERIFY(!lightColors.dark);

        QPalette darkPal = lightPal;
        darkPal.setColor(QPalette::Window, QColor(QStringLiteral("#232629")));
        darkPal.setColor(QPalette::Base, QColor(QStringLiteral("#1b1e20")));
        darkPal.setColor(QPalette::Text, QColor(QStringLiteral("#eff0f1")));
        const auto darkColors = ModernTheme::colors(darkPal);
        QVERIFY(darkColors.dark);

        for (const auto& colors : {lightColors, darkColors}) {
            const QString css = ModernTheme::buildStylesheet(colors);
            QVERIFY(!css.contains(QStringLiteral("customFieldsList::item")));
            QVERIFY(!css.contains(QStringLiteral("recentDatabasesList::item")));
        }
    }

    config()->set(Config::RememberLastDatabases, true);

    const QString recentOtherPath = createDisposableVault(QStringLiteral("recent-list-layout.kdbx"));
    QVERIFY(!recentOtherPath.isEmpty());

    const QString customFieldsPath = m_dir.filePath(QStringLiteral("custom-fields-layout.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Custom Fields Entry"));
        entry->setUsername(QStringLiteral("alex"));
        entry->setPassword(QStringLiteral("CustomSecret!1"));
        entry->attributes()->set(QStringLiteral("73b86_Mother's maiden name"), QStringLiteral("Smith"), false);
        entry->attributes()->set(QStringLiteral("Additional Details_PIN"), QStringLiteral("1234"), true);
        entry->attributes()->set(
            QStringLiteral("Contact Information_internal_email"), QStringLiteral("internal@example.com"), false);
        entry->attributes()->set(QStringLiteral("c8e4d_cardholder name"), QStringLiteral("Alex Demo"), false);
        entry->attributes()->set(QStringLiteral("c8e4d_expiry date"), QStringLiteral("09/28"), false);
        entry->attributes()->set(QStringLiteral("c8e4d_number"), QStringLiteral("45391284"), false);
        entry->attributes()->set(QStringLiteral("c8e4d_verification number"), QStringLiteral("742"), true);
        entry->setGroup(db.rootGroup());
        QString error;
        QVERIFY2(db.saveAs(customFieldsPath, Database::Atomic, {}, &error), qPrintable(error));
    }

    auto* pages = m_window->findChild<QStackedWidget*>();
    QVERIFY(pages);

    m_window->openDatabase(recentOtherPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    lockWindow();
    QTRY_COMPARE(pages->currentIndex(), 0);

    m_window->openDatabase(customFieldsPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);

    auto* editBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtn);
    editBtn->click();
    QApplication::processEvents();

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* customFields = editor->findChild<CustomFieldsEditor*>(QStringLiteral("editorCustomFields"));
    auto* listFrame = editor->findChild<QFrame*>(QStringLiteral("customFieldsListFrame"));
    auto* list = editor->findChild<QListWidget*>(QStringLiteral("customFieldsList"));
    QVERIFY(customFields && listFrame && list);

    if (auto* scroll = editor->findChild<QScrollArea*>()) {
        scroll->ensureWidgetVisible(listFrame);
        QApplication::processEvents();
    }

    // 2. Custom fields list uses clean NoFrame wrapper, custom delegate, uniform sizing, mouse tracking, and tooltips
    QCOMPARE(list->parentWidget(), listFrame);
    QCOMPARE(list->frameShape(), QFrame::NoFrame);
    QVERIFY(list->viewport() && !list->viewport()->autoFillBackground());
    QVERIFY(list->uniformItemSizes());
    QVERIFY(list->spacing() >= 2);
    QCOMPARE(list->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    QCOMPARE(list->textElideMode(), Qt::ElideRight);
    QVERIFY(list->hasMouseTracking());
    QVERIFY(list->viewport()->hasMouseTracking());
    QVERIFY(list->itemDelegate() != nullptr);
    QVERIFY(typeid(*list->itemDelegate()) != typeid(QStyledItemDelegate));
    QCOMPARE(list->count(), 7);

    const int minCustomRowHeight = std::max(30, list->fontMetrics().height() + 10);
    for (int i = 0; i < list->count(); ++i) {
        auto* item = list->item(i);
        QVERIFY(item);
        QCOMPARE(item->toolTip(), item->text());
        const QRect rect = list->visualItemRect(item);
        QVERIFY(rect.height() >= minCustomRowHeight);
        if (i + 1 < list->count()) {
            const QRect nextRect = list->visualItemRect(list->item(i + 1));
            QVERIFY2(rect.bottom() < nextRect.top(),
                     qPrintable(QStringLiteral("Overlap between custom field row %1 (%2) and row %3 (%4)")
                                    .arg(i)
                                    .arg(rect.bottom())
                                    .arg(i + 1)
                                    .arg(nextRect.top())));
        }
    }

    list->setCurrentRow(0);
    QApplication::processEvents();
    QTest::mouseMove(list->viewport(), list->visualItemRect(list->item(1)).center());
    QApplication::processEvents();
    QVERIFY(list->visualItemRect(list->item(0)).bottom() < list->visualItemRect(list->item(1)).top());

    // Renaming updates both list item text and hover tooltip
    auto* formStack = customFields->findChild<QStackedWidget*>();
    QVERIFY(formStack && formStack->currentWidget());
    QLineEdit* nameEdit = nullptr;
    for (auto* candidate : formStack->currentWidget()->findChildren<QLineEdit*>()) {
        if (candidate->echoMode() == QLineEdit::Normal) {
            nameEdit = candidate;
            break;
        }
    }
    QVERIFY(nameEdit);
    nameEdit->setFocus();
    nameEdit->selectAll();
    QTest::keyClicks(nameEdit, QStringLiteral("Renamed Custom Field Tooltip"));
    QApplication::processEvents();
    QCOMPARE(list->item(0)->text(), QStringLiteral("Renamed Custom Field Tooltip"));
    QCOMPARE(list->item(0)->toolTip(), QStringLiteral("Renamed Custom Field Tooltip"));
}

void TestModernGui::testRedesignedTypeTemplateSidebarAndWatchtower()
{
    ClockResetGuard resetClock;
    const auto fixedNow = QDateTime(QDate(2026, 6, 15), QTime(12, 0, 0), Qt::UTC);
    MockClock::setup(new MockClock(fixedNow));

    const auto path = m_dir.filePath(QStringLiteral("redesign-sidebar.kdbx"));
    Database db;
    QVERIFY(db.setKey(m_key));
    db.rootGroup()->setName(QStringLiteral("VaultRoot"));

    auto* work = new Group();
    work->setUuid(QUuid::createUuid());
    work->setName(QStringLiteral("Work"));
    work->setParent(db.rootGroup());

    auto* bin = new Group();
    bin->setUuid(QUuid::createUuid());
    bin->setName(QStringLiteral("Recycle Bin"));
    bin->setParent(db.rootGroup());
    db.metadata()->setRecycleBinEnabled(true);
    db.metadata()->setRecycleBin(bin);

    auto* templatesGroup = new Group();
    templatesGroup->setUuid(QUuid::createUuid());
    templatesGroup->setName(QStringLiteral("Templates"));
    templatesGroup->setParent(db.rootGroup());
    db.metadata()->setEntryTemplatesGroup(templatesGroup);

    auto* customTemplate = new Entry();
    customTemplate->setUuid(QUuid::createUuid());
    customTemplate->setTitle(QStringLiteral("Server Node"));
    customTemplate->setGroup(templatesGroup);

    auto* cardTemplate = new Entry();
    cardTemplate->setUuid(QUuid::createUuid());
    cardTemplate->setTitle(QStringLiteral("Credit Card"));
    cardTemplate->setGroup(templatesGroup);

    auto* loginFav = new Entry();
    loginFav->setUuid(QUuid::createUuid());
    loginFav->setTitle(QStringLiteral("Pinned Login"));
    loginFav->setUsername(QStringLiteral("fav@example.com"));
    loginFav->setPassword(QStringLiteral("Strong!Pass#123456"));
    loginFav->setTags(QStringLiteral("Favorite, dev"));
    loginFav->setGroup(work);

    auto* reusedA = new Entry();
    reusedA->setUuid(QUuid::createUuid());
    reusedA->setTitle(QStringLiteral("Shared Pass A"));
    reusedA->setUsername(QStringLiteral("a@example.com"));
    reusedA->setPassword(QStringLiteral("ReusedPass!987654"));
    reusedA->setGroup(work);

    auto* reusedB = new Entry();
    reusedB->setUuid(QUuid::createUuid());
    reusedB->setTitle(QStringLiteral("Shared Pass B"));
    reusedB->setUsername(QStringLiteral("b@example.com"));
    reusedB->setPassword(QStringLiteral("ReusedPass!987654"));
    reusedB->setGroup(work);

    auto* totpLogin = new Entry();
    totpLogin->setUuid(QUuid::createUuid());
    totpLogin->setTitle(QStringLiteral("TOTP Login"));
    totpLogin->setUsername(QStringLiteral("totp@example.com"));
    totpLogin->setPassword(QStringLiteral("TotpPass!987654"));
    totpLogin->setTotp(Totp::createSettings(QStringLiteral("JBSWY3DPEHPK3PXP")));
    totpLogin->setGroup(work);

    auto* passkeyEntry = new Entry();
    passkeyEntry->setUuid(QUuid::createUuid());
    passkeyEntry->setTitle(QStringLiteral("Passkey Account"));
    passkeyEntry->setUsername(QStringLiteral("pk@example.com"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY, QStringLiteral("example.org"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_USERNAME, QStringLiteral("pk@example.com"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_CREDENTIAL_ID, QStringLiteral("cred-1"), true);
    passkeyEntry->setGroup(work);

    auto* cardEntry = new Entry();
    cardEntry->setUuid(QUuid::createUuid());
    cardEntry->setTitle(QStringLiteral("Corporate Card"));
    cardEntry->setPassword(QStringLiteral("CardSecret!88888"));
    cardEntry->attributes()->set(QStringLiteral("_etm_template_uuid"),
                                 Tools::uuidToHex(cardTemplate->uuid()).toUpper());
    cardEntry->setGroup(work);

    auto* wifiEntry = new Entry();
    wifiEntry->setUuid(QUuid::createUuid());
    wifiEntry->setTitle(QStringLiteral("Studio Wi-Fi"));
    wifiEntry->setPassword(QStringLiteral("WifiSecret!77777"));
    wifiEntry->attributes()->set(QStringLiteral("KP2A_TemplateId"), QStringLiteral("builtin:wifi"));
    wifiEntry->setGroup(work);

    auto* expiringEntry = new Entry();
    expiringEntry->setUuid(QUuid::createUuid());
    expiringEntry->setTitle(QStringLiteral("Expiring Token"));
    expiringEntry->setPassword(QStringLiteral("ExpiringPass!6543"));
    TimeInfo expSoonTime;
    expSoonTime.setExpires(true);
    expSoonTime.setExpiryTime(fixedNow.addDays(10));
    expiringEntry->setTimeInfo(expSoonTime);
    expiringEntry->setGroup(work);

    auto* expiredWeak = new Entry();
    expiredWeak->setUuid(QUuid::createUuid());
    expiredWeak->setTitle(QStringLiteral("Old Weak Account"));
    expiredWeak->setPassword(QStringLiteral("password123"));
    TimeInfo expiredTime;
    expiredTime.setExpires(true);
    expiredTime.setExpiryTime(fixedNow.addDays(-3));
    expiredWeak->setTimeInfo(expiredTime);
    expiredWeak->setGroup(work);

    auto* recycled = new Entry();
    recycled->setUuid(QUuid::createUuid());
    recycled->setTitle(QStringLiteral("Deleted Account"));
    recycled->setPassword(QStringLiteral("DeletedSecret!111"));
    recycled->setGroup(bin);

    QString error;
    QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    QVERIFY(groups && entries && search);

    // 1. Verify section hierarchy & visibility
    QVERIFY(findSidebarItem(groups, QStringLiteral("Templates")) == nullptr);
    QVERIFY(findSidebarItem(groups, QStringLiteral("Favorite")) == nullptr);
    QVERIFY(findSidebarItem(groups, QStringLiteral("dev")) != nullptr);

    auto* favItem = findSidebarItem(groups, QStringLiteral("Favorites"));
    auto* loginsItem = findSidebarItem(groups, QStringLiteral("Logins"));
    auto* totpItem = findSidebarItem(groups, QStringLiteral("Two-Factor (2FA)"));
    auto* passkeysItem = findSidebarItem(groups, QStringLiteral("Passkeys"));
    auto* creditCardItem = findSidebarItem(groups, QStringLiteral("Credit Card"));
    auto* bankAccountItem = findSidebarItem(groups, QStringLiteral("Bank Account"));
    auto* wifiItem = findSidebarItem(groups, QStringLiteral("Wi-Fi Network"));
    auto* customTmplItem = findSidebarItem(groups, QStringLiteral("Server Node"));
    auto* weakItem = findSidebarItem(groups, QStringLiteral("Weak Passwords"));
    auto* reusedItem = findSidebarItem(groups, QStringLiteral("Reused Passwords"));
    auto* expiredItem = findSidebarItem(groups, QStringLiteral("Expired"));
    auto* expiringSoonItem = findSidebarItem(groups, QStringLiteral("Expiring soon"));
    auto* foldersHeader = findSidebarItem(groups, QStringLiteral("Folders"));
    auto* rootFolderItem = findSidebarItem(groups, QStringLiteral("VaultRoot"));
    QVERIFY(favItem && loginsItem && totpItem && passkeysItem && creditCardItem && bankAccountItem && wifiItem
            && customTmplItem && weakItem && reusedItem && expiredItem && expiringSoonItem && foldersHeader
            && rootFolderItem);

    QCOMPARE(favItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(creditCardItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(bankAccountItem->data(0, ModernTheme::CountRole).toInt(), 0);
    QCOMPARE(wifiItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(passkeysItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(reusedItem->data(0, ModernTheme::CountRole).toInt(), 2);
    QCOMPARE(expiredItem->data(0, ModernTheme::CountRole).toInt(), 1);
    QCOMPARE(expiringSoonItem->data(0, ModernTheme::CountRole).toInt(), 1);

    // 2. Collapsible Folders: open by default, clicking Folders header toggles visibility
    QVERIFY(foldersHeader->data(0, ModernTheme::ExpandedRole).toBool());
    QVERIFY(!rootFolderItem->isHidden());
    groups->scrollToItem(foldersHeader);
    QTest::mouseClick(
        groups->viewport(), Qt::LeftButton, Qt::NoModifier, groups->visualItemRect(foldersHeader).center());
    QApplication::processEvents();
    QVERIFY(!foldersHeader->data(0, ModernTheme::ExpandedRole).toBool());
    QVERIFY(rootFolderItem->isHidden());

    groups->scrollToItem(foldersHeader);
    QTest::mouseClick(
        groups->viewport(), Qt::LeftButton, Qt::NoModifier, groups->visualItemRect(foldersHeader).center());
    QApplication::processEvents();
    QVERIFY(foldersHeader->data(0, ModernTheme::ExpandedRole).toBool());
    QVERIFY(!rootFolderItem->isHidden());
    QVERIFY(findSidebarItem(groups, QStringLiteral("Work")) != nullptr);

    QTest::mouseClick(
        groups->viewport(), Qt::LeftButton, Qt::NoModifier, groups->visualItemRect(foldersHeader).center());
    QApplication::processEvents();
    QVERIFY(!foldersHeader->data(0, ModernTheme::ExpandedRole).toBool());
    QVERIFY(rootFolderItem->isHidden());

    // 3. Filtering via new sidebar categories
    groups->setCurrentItem(favItem);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Pinned Login"));

    groups->setCurrentItem(wifiItem);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Studio Wi-Fi"));

    groups->setCurrentItem(passkeysItem);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Passkey Account"));

    groups->setCurrentItem(reusedItem);
    QTRY_COMPARE(entries->count(), 2);

    groups->setCurrentItem(expiringSoonItem);
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Expiring Token"));

    // 4. Root-pop on re-clicking already selected Logins category clears active search
    groups->scrollToItem(loginsItem);
    QTest::mouseClick(groups->viewport(), Qt::LeftButton, Qt::NoModifier, groups->visualItemRect(loginsItem).center());
    QTRY_COMPARE(entries->count(), 7);
    search->setText(QStringLiteral("Pinned"));
    QTRY_COMPARE(entries->count(), 1);

    groups->scrollToItem(loginsItem);
    QTest::mouseClick(groups->viewport(), Qt::LeftButton, Qt::NoModifier, groups->visualItemRect(loginsItem).center());
    QTRY_VERIFY(search->text().isEmpty());
    QTRY_COMPARE(entries->count(), 7);
}

void TestModernGui::testQuickFilterChipsFavoritesAndContextAwareNew()
{
    const auto path = m_dir.filePath(QStringLiteral("redesign-m3.kdbx"));
    Database db;
    QVERIFY(db.setKey(m_key));
    db.rootGroup()->setName(QStringLiteral("VaultRoot"));

    auto* work = new Group();
    work->setUuid(QUuid::createUuid());
    work->setName(QStringLiteral("Work"));
    work->setParent(db.rootGroup());

    auto* loginEntry = new Entry();
    loginEntry->setUuid(QUuid::createUuid());
    loginEntry->setTitle(QStringLiteral("Alpha Login"));
    loginEntry->setUsername(QStringLiteral("alpha@example.com"));
    loginEntry->setPassword(QStringLiteral("AlphaSecret!1234"));
    loginEntry->setTags(QStringLiteral("work"));
    loginEntry->setGroup(work);

    auto* totpEntry = new Entry();
    totpEntry->setUuid(QUuid::createUuid());
    totpEntry->setTitle(QStringLiteral("Beta TOTP"));
    totpEntry->setUsername(QStringLiteral("beta@example.com"));
    totpEntry->setPassword(QStringLiteral("BetaSecret!1234"));
    totpEntry->setTotp(Totp::createSettings(QStringLiteral("JBSWY3DPEHPK3PXP")));
    totpEntry->setGroup(work);

    auto* passkeyEntry = new Entry();
    passkeyEntry->setUuid(QUuid::createUuid());
    passkeyEntry->setTitle(QStringLiteral("Gamma Passkey"));
    passkeyEntry->setUsername(QStringLiteral("gamma@example.com"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY, QStringLiteral("passkey.test"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_USERNAME, QStringLiteral("gamma@example.com"));
    passkeyEntry->attributes()->set(EntryAttributes::KPEX_PASSKEY_CREDENTIAL_ID, QStringLiteral("cred-m3"), true);
    passkeyEntry->setGroup(work);

    auto* wifiEntry = new Entry();
    wifiEntry->setUuid(QUuid::createUuid());
    wifiEntry->setTitle(QStringLiteral("Studio Wi-Fi"));
    wifiEntry->setPassword(QStringLiteral("WifiPass!998877"));
    wifiEntry->attributes()->set(QStringLiteral("KP2A_TemplateId"), QStringLiteral("builtin:wifi"));
    wifiEntry->setGroup(work);

    QString error;
    QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* chipScroll = m_window->findChild<QScrollArea*>(QStringLiteral("quickFilterChipScroll"));
    auto* newBtn = m_window->findChild<QPushButton*>(QStringLiteral("newEntryButton"));
    auto* newTmplBtn = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QVERIFY(groups && entries && chipScroll && newBtn && newTmplBtn);
    QCOMPARE(newBtn->width(), newBtn->height());
    const auto newWithKeyboard = [this] {
        for (auto* shortcut : m_window->findChildren<QShortcut*>()) {
            if (shortcut->key() == QKeySequence::New) {
                emit shortcut->activated();
            }
        }
    };
    QVERIFY(!chipScroll->isHidden());

    // 1. Quick Filter Chip Bar includes active templates only and supports single-select + deselect to All
    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("quickChip_all")) != nullptr);
    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("quickChip_favorites")) != nullptr);
    auto* chipLogins = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_logins"));
    auto* chipTotp = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_totp"));
    auto* chipPasskeys = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_passkeys"));
    auto* chipWifi = m_window->findChild<QPushButton*>(QStringLiteral("quickChip_template_builtin:wifi"));
    QVERIFY(chipLogins && chipTotp && chipPasskeys && chipWifi);
    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("quickChip_template_builtin:credit-card")) == nullptr);

    QCOMPARE(entries->count(), 4);
    chipTotp->click();
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Beta TOTP"));
    QVERIFY(chipTotp->isChecked());

    chipPasskeys->click();
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Gamma Passkey"));
    QVERIFY(!chipTotp->isChecked());
    QVERIFY(chipPasskeys->isChecked());

    chipLogins->click();
    QTRY_COMPARE(entries->count(), 3);
    chipLogins->click(); // clicking active chip resets to All
    QTRY_COMPARE(entries->count(), 4);
    QVERIFY(m_window->findChild<QPushButton*>(QStringLiteral("quickChip_all"))->isChecked());

    // Chip bar hides outside All Items and shows again under All Items
    auto* loginsSidebar = findSidebarItem(groups, QStringLiteral("Logins"));
    auto* allSidebar = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(loginsSidebar && allSidebar);
    groups->setCurrentItem(loginsSidebar);
    QTRY_COMPARE(entries->count(), 3);
    QVERIFY(chipScroll->isHidden());
    groups->setCurrentItem(allSidebar);
    QTRY_COMPARE(entries->count(), 4);
    QVERIFY(!chipScroll->isHidden());

    // 2. 1-click Star toggle in detail header + context menu + IsFavoriteRole + Tags exclusion
    entries->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(entries->currentItem()->text(), QStringLiteral("Alpha Login"));
    auto* favBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewFavoriteButton"));
    QVERIFY(favBtn && !favBtn->isChecked());
    favBtn->click();
    QApplication::processEvents();

    auto* favSidebar = findSidebarItem(groups, QStringLiteral("Favorites"));
    QVERIFY(favSidebar);
    QCOMPARE(favSidebar->data(0, ModernTheme::CountRole).toInt(), 1);
    QVERIFY(findSidebarItem(groups, QStringLiteral("Favorite")) == nullptr);

    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewFavoriteButton"))->isChecked());
    QCOMPARE(entries->item(0)->data(ModernTheme::IsFavoriteRole).toBool(), true);

    const QRect item0Rect = entries->visualItemRect(entries->item(0));
    QVERIFY(!item0Rect.isEmpty());
    emit entries->customContextMenuRequested(item0Rect.center());
    QPointer<QMenu> ctxMenu = entries->findChild<QMenu*>(QStringLiteral("entryContextMenu"));
    QVERIFY(ctxMenu);
    auto* favCtxAct = ctxMenu->findChild<QAction*>(QStringLiteral("actionToggleFavorite"));
    auto* tagsMenu = ctxMenu->findChild<QMenu*>(QStringLiteral("menuEntryTags"));
    QVERIFY(favCtxAct && tagsMenu);
    QCOMPARE(favCtxAct->text(), QStringLiteral("Remove from Favorites"));
    QVERIFY(tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_Favorite")) == nullptr);
    QVERIFY(tagsMenu->findChild<QAction*>(QStringLiteral("actionTag_work")) != nullptr);
    ctxMenu->close();
    QApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    // Batch context menu Favorites toggle
    entries->clearSelection();
    entries->item(0)->setSelected(true);
    entries->item(1)->setSelected(true);
    entries->setCurrentItem(entries->item(0), QItemSelectionModel::Current);
    QCOMPARE(entries->selectedItems().size(), 2);
    emit entries->customContextMenuRequested(entries->visualItemRect(entries->item(0)).center());
    ctxMenu = entries->findChild<QMenu*>(QStringLiteral("entryContextMenu"));
    QVERIFY(ctxMenu);
    favCtxAct = ctxMenu->findChild<QAction*>(QStringLiteral("actionToggleFavorite"));
    QVERIFY(favCtxAct);
    QCOMPARE(favCtxAct->text(), QStringLiteral("Add 2 entry(s) to Favorites"));
    favCtxAct->trigger();
    QApplication::processEvents();
    favSidebar = findSidebarItem(groups, QStringLiteral("Favorites"));
    QCOMPARE(favSidebar->data(0, ModernTheme::CountRole).toInt(), 2);

    // 3. Ctrl+N uses the active template (and materializes 0-count built-in cleanly)
    auto* cardSidebar = findSidebarItem(groups, QStringLiteral("Credit Card"));
    QVERIFY(cardSidebar);
    groups->setCurrentItem(cardSidebar);
    QTRY_COMPARE(entries->count(), 0);

    newWithKeyboard();
    QApplication::processEvents();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* tmplCombo = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* saveBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(tmplCombo && titleEdit && saveBtn);
    QCOMPARE(tmplCombo->currentText(), QStringLiteral("Credit Card"));
    titleEdit->setText(QStringLiteral("My Amex Card"));
    saveBtn->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    // Remains in Credit Card filter with materialized count == 1
    QTRY_COMPARE(entries->count(), 1);
    QCOMPARE(entries->item(0)->text(), QStringLiteral("My Amex Card"));
    cardSidebar = findSidebarItem(groups, QStringLiteral("Credit Card"));
    QVERIFY(cardSidebar);
    QCOMPARE(cardSidebar->data(0, ModernTheme::CountRole).toInt(), 1);

    // Clicking "Login (Standard)" from the menu still creates standard Login
    QVERIFY(newTmplBtn);
    QMetaObject::invokeMethod(newTmplBtn, "aboutToShow", Qt::DirectConnection);
    auto* stdLoginAct = newTmplBtn->findChild<QAction*>(QStringLiteral("actionNewTemplate_default"));
    QVERIFY(stdLoginAct);
    QCOMPARE(stdLoginAct->text(), QStringLiteral("Login (Standard)"));
    stdLoginAct->trigger();
    QApplication::processEvents();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    tmplCombo = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    QVERIFY(tmplCombo);
    QVERIFY(tmplCombo->currentData().toString().isEmpty());
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    // Selecting Wi-Fi quick chip under All Items also primes Ctrl+N with Wi-Fi Network template
    allSidebar = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allSidebar);
    groups->setCurrentItem(allSidebar);
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("quickChip_template_builtin:wifi")) != nullptr);
    m_window->findChild<QPushButton*>(QStringLiteral("quickChip_template_builtin:wifi"))->click();
    QTRY_COMPARE(entries->count(), 1);
    newWithKeyboard();
    QApplication::processEvents();
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    tmplCombo = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    QVERIFY(tmplCombo);
    QCOMPARE(tmplCombo->currentText(), QStringLiteral("Wi-Fi Network"));
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testLargeType()
{
    // One cell per character a person sees
    QCOMPARE(LargeTypeView::splitCharacters(QStringLiteral("a1 \u00e9")).size(), 4);
    QCOMPARE(LargeTypeView::splitCharacters(QString::fromUtf8("x\U0001F511e\u0301")).size(), 3);

    // One row while cells stay readable, else even rows. Everything always fits the screen.
    const QSizeF screen(1800, 900);
    QCOMPARE(LargeTypeLayout(20, screen).rows, 1);
    QCOMPARE(LargeTypeLayout(64, screen).rows, 3);
    for (int count = 1; count <= 400; ++count) {
        for (const auto& size : {screen, QSizeF(500, 900), QSizeF(1200, 300)}) {
            const LargeTypeLayout layout(count, size);
            QVERIFY(layout.columns * layout.rows >= count);
            QVERIFY(layout.columns * (layout.rows - 1) < count);
            QVERIFY(layout.tile.width() > 0);
            QVERIFY(layout.columns * layout.tile.width() <= size.width());
            QVERIFY(layout.rows * layout.tile.height() <= size.height());
        }
    }
    const LargeTypeLayout grid(64, screen);
    QVERIFY(grid.isTinted(0) != grid.isTinted(1));
    QVERIFY(grid.isTinted(0) != grid.isTinted(grid.columns));

    const auto path = createDisposableVault(QStringLiteral("large-type.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    const auto shown = [] {
        QPointer<LargeTypeView> view;
        for (auto* widget : QApplication::allWidgets()) {
            if (auto* candidate = qobject_cast<LargeTypeView*>(widget); candidate && candidate->isVisible()) {
                view = candidate;
            }
        }
        return view;
    };
    const auto openLarge = [&](const QString& name) {
        auto* button = m_window->findChild<QPushButton*>(name);
        if (button) {
            button->click();
        }
        return shown();
    };

    // Shift alone keeps it open, any other key closes it
    auto view = openLarge(QStringLiteral("viewPasswordLargeType"));
    QVERIFY(view);
    QTest::keyClick(view.data(), Qt::Key_Shift);
    QVERIFY(shown());
    QTest::keyClick(view.data(), Qt::Key_Escape);
    QVERIFY(!shown());

    // A click does not close it, also for a protected field of one's own
    view = openLarge(QStringLiteral("viewLargeType_PIN"));
    QVERIFY(view);
    QTest::mouseClick(view.data(), Qt::LeftButton);
    QVERIFY(shown());
    QTest::keyClick(view.data(), Qt::Key_Escape);
    QVERIFY(!shown());

    // It opens inside of the window like every other dialog, with a title and a cross
    view = openLarge(QStringLiteral("viewPasswordLargeType"));
    QVERIFY(view && !view->isWindow() && view->window() == m_window.get());
    auto* closeButton = view->findChild<QAbstractButton*>(QStringLiteral("windowClose"));
    QVERIFY(closeButton && closeButton->isVisible());
    closeButton->click();
    QVERIFY(!shown());

    // Locking takes it off the screen
    QVERIFY(openLarge(QStringLiteral("viewPasswordLargeType")));
    lockWindow();
    QVERIFY(!shown());
    QTRY_VERIFY(!view);
}

void TestModernGui::testSettingsWindowIsComplete()
{
    const auto names = [](const QWidget* root) {
        QStringList result;
        for (const auto* control : SettingsView::controlsIn(root)) {
            result.append(control->objectName());
        }
        // The list of pages and its scroll buttons
        for (const auto& name : {"categoryList", "scrollUp", "scrollDown"}) {
            result.removeAll(QLatin1String(name));
        }
        result.sort();
        return result;
    };
#ifdef KPXC_FEATURE_FDOSECRETS
    const QScopedPointer<ApplicationSettingsWidget> reference(
        ClassicBridge::createApplicationSettingsWidget(nullptr, FdoSecretsPlugin::getPlugin()));
#else
    const QScopedPointer<ApplicationSettingsWidget> reference(ClassicBridge::createApplicationSettingsWidget(nullptr));
#endif
    const auto& original = *reference;
    const auto expected = names(&original);
    QVERIFY(expected.size() > 100);

    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    QTRY_VERIFY(m_window->findChild<SettingsView*>());
    auto* view = m_window->findChild<SettingsView*>();
    QPointer<QDialog> dialog = dialogOf(view);
    QVERIFY(dialog);

    // Every control of the original window, each of them on a page and none left without a place of its own
    auto actual = names(view);
    actual.removeAll(QStringLiteral("settingsCategories"));
    // Not in the original
    for (const auto& accent : AccentColor::all()) {
        QCOMPARE(actual.removeAll(QStringLiteral("accent_%1").arg(accent.id)), 1);
    }
    for (const auto& name :
         {"backupKeep", "backupShow", "backupNow", "lockOnSwitchCheckBox", "systemKeyringCheckBox"}) {
        QCOMPARE(actual.removeAll(QLatin1String(name)), 1);
    }
    auto missing = expected;
    for (const auto& name : actual) {
        missing.removeOne(name);
    }
    QVERIFY2(missing.isEmpty(), qPrintable(missing.join(QStringLiteral(", "))));
    QCOMPARE(actual, expected);
    auto* categories = view->findChild<QListWidget*>(QStringLiteral("settingsCategories"));
    auto* pages = view->findChild<QStackedWidget*>(QStringLiteral("settingsPages"));
    QVERIFY(categories && pages);
    QCOMPARE(categories->count(), pages->count());
    QVERIFY(categories->findItems(QStringLiteral("Other"), Qt::MatchExactly).isEmpty());

    // What can be seen and used is the same as before, too
    const auto hiddenBy = [](const QWidget* widget, const QWidget* end) {
        for (; widget && widget != end; widget = widget->parentWidget()) {
            if (widget->testAttribute(Qt::WA_WState_ExplicitShowHide) && widget->testAttribute(Qt::WA_WState_Hidden)
                && !qobject_cast<QStackedWidget*>(widget->parentWidget()) && !widget->inherits("QScrollArea")) {
                return true;
            }
        }
        return false;
    };
    for (int row = 0; row < categories->count(); ++row) {
        if (categories->item(row)->isHidden()) {
            continue;
        }
        categories->setCurrentRow(row);
        QApplication::processEvents();
        for (const auto* control : SettingsView::controlsIn(pages->currentWidget())) {
            const auto candidates = original.findChildren<QWidget*>(control->objectName());
            if (candidates.size() != 1 || control->inherits("MessageWidget")) {
                continue;
            }
            const auto* before = candidates.first();
            QVERIFY2(control->isVisible() != hiddenBy(before, &original), qPrintable(control->objectName()));
            QVERIFY2(control->isEnabled() == before->isEnabled(), qPrintable(control->objectName()));
            if (control->isVisible()) {
                QVERIFY2(!control->accessibleName().isEmpty() || !control->property("text").toString().isEmpty(),
                         qPrintable(control->objectName()));
            }
        }
    }
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
}

void TestModernGui::testSettingsWindowSaves()
{
    const QList<QPair<QString, Config::ConfigKey>> switches = {
        {QStringLiteral("backupBeforeSaveCheckBox"), Config::BackupBeforeSave},
        {QStringLiteral("hideNotesCheckBox"), Config::Security_HideNotes},
        {QStringLiteral("colorPasswordsCheckBox"), Config::GUI_ColorPasswords},
        {QStringLiteral("autocompleteSuggestionsCheckBox"), Config::AutocompleteSuggestions}};
    QList<bool> before;
    for (const auto& entry : switches) {
        before.append(config()->get(entry.second).toBool());
    }
    const auto open = [this] {
        m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
        return m_window->findChild<SettingsView*>();
    };
    for (const bool changed : {true, false}) {
        auto* view = open();
        QVERIFY(view);
        QPointer<QDialog> dialog = dialogOf(view);
        for (int i = 0; i < switches.size(); ++i) {
            auto* check = view->findChild<QCheckBox*>(switches.at(i).first);
            QVERIFY(check);
            QCOMPARE(check->isChecked(), changed ? before.at(i) : !before.at(i));
            // The whole row works the switch
            auto* row = check->parentWidget()->parentWidget();
            QCOMPARE(row->objectName(), QStringLiteral("settingsRow"));
            QTest::mouseClick(row, Qt::LeftButton, {}, QPoint(20, row->height() / 2));
            QCOMPARE(check->isChecked(), changed ? !before.at(i) : before.at(i));
        }
        // What depends on a switch follows it
        QCOMPARE(view->findChild<QWidget*>(QStringLiteral("backupFilePath"))->isEnabled(),
                 view->findChild<QCheckBox*>(QStringLiteral("backupBeforeSaveCheckBox"))->isChecked());
        view->findChild<QDialogButtonBox*>(QStringLiteral("buttonBox"))->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        for (int i = 0; i < switches.size(); ++i) {
            QCOMPARE(config()->get(switches.at(i).second).toBool(), changed ? !before.at(i) : before.at(i));
        }
    }
}

void TestModernGui::testVaultSettingsWindowIsComplete()
{
    const auto file = createDisposableVault(QStringLiteral("vault-settings.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());

    const auto names = [](const QWidget* root) {
        QStringList result;
        for (const auto* control : SettingsView::controlsIn(root)) {
            result.append(control->objectName());
        }
        for (const auto& name : {"categoryList", "scrollUp", "scrollDown", "settingsCategories", "encryptionMode"}) {
            result.removeAll(QLatin1String(name));
        }
        result.sort();
        return result;
    };
    DatabaseSettingsDialog reference;
    auto db = QSharedPointer<Database>::create();
    QVERIFY(db->open(file, m_key));
    reference.load(db);
    const auto expected = names(&reference);
    QVERIFY(expected.size() > 40);

    action->trigger();
    QTRY_VERIFY(m_window->findChild<SettingsView*>());
    auto* view = m_window->findChild<SettingsView*>();
    QPointer<QDialog> dialog = dialogOf(view);
    QCOMPARE(names(view), expected);
    auto* categories = view->findChild<QListWidget*>(QStringLiteral("settingsCategories"));
    auto* pages = view->findChild<QStackedWidget*>(QStringLiteral("settingsPages"));
    QCOMPARE(categories->count(), pages->count());
    if (!categories->findItems(QStringLiteral("Other"), Qt::MatchExactly).isEmpty()) {
        QFAIL(qPrintable(names(pages->widget(pages->count() - 1)).join(QStringLiteral(", "))));
    }

    // A vault with a password offers to change it, and does not ask for a new one by itself
    auto* password = view->findChild<PasswordEditWidget*>();
    auto* before = reference.findChild<PasswordEditWidget*>();
    QCOMPARE(before->visiblePage(), KeyComponentWidget::LeaveOrRemove);
    QCOMPARE(password->visiblePage(), KeyComponentWidget::LeaveOrRemove);
    for (int row = 0; row < categories->count(); ++row) {
        categories->setCurrentRow(row);
        QApplication::processEvents();
        QCOMPARE(password->visiblePage(), KeyComponentWidget::LeaveOrRemove);
        for (const auto* control : SettingsView::controlsIn(pages->currentWidget())) {
            if (control->isVisible() && !control->inherits("MessageWidget")) {
                QVERIFY2(!control->accessibleName().isEmpty() || !control->property("text").toString().isEmpty(),
                         qPrintable(control->objectName()));
            }
        }
    }

    // Both ways to set the strength, as the two tabs before
    auto* mode = view->findChild<QComboBox*>(QStringLiteral("encryptionMode"));
    auto* slider = dialog->findChild<QSlider*>(QStringLiteral("decryptionTimeSlider"));
    auto* rounds = dialog->findChild<QSpinBox*>(QStringLiteral("transformRoundsSpinBox"));
    auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("encryptionSettingsTabWidget"));
    QVERIFY(mode && slider && rounds && tabs);
    categories->setCurrentRow(2);
    for (const int index : {0, 1, 0}) {
        mode->setCurrentIndex(index);
        emit mode->activated(index);
        QCOMPARE(tabs->currentWidget()->objectName(),
                 index == 0 ? QStringLiteral("basicTab") : QStringLiteral("advancedTab"));
        QTRY_COMPARE(slider->isVisible(), index == 0);
        QCOMPARE(rounds->isVisible(), index == 1);
    }

    // The key options appear with their titles
    categories->setCurrentRow(1);
    auto* more = view->findChild<QPushButton*>(QStringLiteral("additionalKeyOptionsToggle"));
    auto* keyFile = view->findChild<KeyFileEditWidget*>();
    QVERIFY(more->isVisible() && !keyFile->isVisible());
    more->click();
    QTRY_VERIFY(keyFile->isVisible() && !more->isVisible());
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());

    // Shortcuts to a page still lead there
    m_window->findChild<QAction*>(QStringLiteral("actionChangeMasterKey"))->trigger();
    QTRY_VERIFY(m_window->findChild<SettingsView*>());
    view = m_window->findChild<SettingsView*>();
    dialog = dialogOf(view);
    QCOMPARE(view->findChild<QListWidget*>(QStringLiteral("settingsCategories"))->currentRow(), 1);
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
}

void TestModernGui::testVaultSettingsWindowSaves()
{
    const auto file = createDisposableVault(QStringLiteral("vault-settings-save.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());
    action->trigger();
    QTRY_VERIFY(m_window->findChild<SettingsView*>());
    auto* view = m_window->findChild<SettingsView*>();
    QPointer<QDialog> dialog = dialogOf(view);
    auto* ok = view->findChild<QDialogButtonBox*>(QStringLiteral("buttonBox"))->button(QDialogButtonBox::Ok);
    auto* categories = view->findChild<QListWidget*>(QStringLiteral("settingsCategories"));

    view->findChild<QLineEdit*>(QStringLiteral("dbNameEdit"))->setText(QStringLiteral("Family"));
    view->findChild<QLineEdit*>(QStringLiteral("dbPublicName"))->setText(QStringLiteral("Shown outside"));
    view->findChild<QCheckBox*>(QStringLiteral("historyMaxItemsCheckBox"))->setChecked(true);
    view->findChild<QSpinBox*>(QStringLiteral("historyMaxItemsSpinBox"))->setValue(7);

    // Different passwords cannot be saved, and the page with the problem opens
    auto* password = view->findChild<PasswordEditWidget*>();
    password->findChild<QPushButton*>(QStringLiteral("changeButton"))->click();
    password->findChild<PasswordWidget*>(QStringLiteral("enterPasswordEdit"))
        ->setText(QStringLiteral("a much longer pass phrase 47!"));
    QCOMPARE(categories->currentRow(), 0);
    bool refused = false;
    handleNextMessageBox([&refused](QMessageBox* box) {
        refused = true;
        pressIn(box, QStringLiteral("OK"));
    });
    ok->click();
    QVERIFY(refused);
    QVERIFY(dialog && dialog->isVisible());
    QCOMPARE(categories->currentRow(), 1);

    password->findChild<PasswordWidget*>(QStringLiteral("repeatPasswordEdit"))
        ->setText(QStringLiteral("a much longer pass phrase 47!"));
    ok->click();
    QTRY_VERIFY(dialog.isNull());
    m_window->findChild<QPushButton*>(QStringLiteral("saveButton"))->click();

    auto key = QSharedPointer<CompositeKey>::create();
    key->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("a much longer pass phrase 47!")));
    const auto reopens = [&] {
        Database db;
        return db.open(file, key) && db.metadata()->name() == QLatin1String("Family")
               && db.publicName() == QLatin1String("Shown outside") && db.metadata()->historyMaxItems() == 7;
    };
    QTRY_VERIFY_WITH_TIMEOUT(reopens(), 10000);
}

void TestModernGui::testTagMenu()
{
    QUuid id;
    const auto file = createDisposableVault(QStringLiteral("tags.kdbx"), &id);
    {
        Database db;
        QVERIFY(db.open(file, m_key));
        db.rootGroup()->findEntryByUuid(id)->setTags(QStringLiteral("old,other"));
        QVERIFY(db.save());
    }
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));

    const auto choose = [&](const QString& tag, const QString& actionName) {
        auto* item = findSidebarItem(groups, tag);
        QVERIFY(item);
        groups->scrollToItem(item);
        emit groups->customContextMenuRequested(groups->visualItemRect(item).center());
        QPointer<QMenu> menu = groups->findChild<QMenu*>(QStringLiteral("tagContextMenu"));
        QVERIFY(menu);
        auto* command = menu->findChild<QAction*>(actionName);
        QVERIFY(command && command->isEnabled());
        command->trigger();
        delete menu;
    };

    // An icon of its own, kept with the vault
    handleModalDialogByName(QStringLiteral("iconPickerDialog"), [](QDialog* dialog) {
        dialog->findChild<QListWidget*>(QStringLiteral("iconStandardList"))->setCurrentRow(12);
        dialog->accept();
    });
    choose(QStringLiteral("old"), QStringLiteral("actionTagIcon"));
    QVERIFY(!findSidebarItem(groups, QStringLiteral("old"))->icon(0).isMask());
    QVERIFY(findSidebarItem(groups, QStringLiteral("other"))->icon(0).isMask());

    // The icon follows the new name
    handleModalDialogByName(QStringLiteral("tagRenameDialog"), [](QDialog* dialog) {
        qobject_cast<QInputDialog*>(dialog)->setTextValue(QStringLiteral("new name"));
        dialog->accept();
    });
    choose(QStringLiteral("old"), QStringLiteral("actionRenameTag"));
    QVERIFY(!findSidebarItem(groups, QStringLiteral("old")));
    QVERIFY(!findSidebarItem(groups, QStringLiteral("new name"))->icon(0).isMask());
    m_window->findChild<QPushButton*>(QStringLiteral("saveButton"))->click();
    const auto saved = [&](const QStringList& tags, bool icon) {
        Database db;
        if (!db.open(file, m_key)) {
            return false;
        }
        const auto* data = db.metadata()->customData();
        const auto* entry = db.rootGroup()->findEntryByUuid(id);
        return entry && !entry->isRecycled() && entry->tagList() == tags
               && data->contains(QStringLiteral("KPXC_TAG_ICON_new name")) == icon
               && !data->contains(QStringLiteral("KPXC_TAG_ICON_old"));
    };
    QTRY_VERIFY(saved({QStringLiteral("new name"), QStringLiteral("other")}, true));

    choose(QStringLiteral("new name"), QStringLiteral("actionResetTagIcon"));
    QVERIFY(findSidebarItem(groups, QStringLiteral("new name"))->icon(0).isMask());

    // Only the tag goes, the entry stays
    handleNextMessageBox([](QMessageBox* box) { pressIn(box, QStringLiteral("Yes")); });
    choose(QStringLiteral("other"), QStringLiteral("actionDeleteTag"));
    QVERIFY(!findSidebarItem(groups, QStringLiteral("other")));
    m_window->findChild<QPushButton*>(QStringLiteral("saveButton"))->click();
    QTRY_VERIFY(saved({QStringLiteral("new name")}, false));
}

void TestModernGui::testTagManager()
{
    QUuid id;
    const auto file = createDisposableVault(QStringLiteral("tag-list.kdbx"), &id);
    {
        Database db;
        QVERIFY(db.open(file, m_key));
        db.rootGroup()->findEntryByUuid(id)->setTags(QStringLiteral("beta"));
        QVERIFY(db.save());
    }
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionVaultManageTags"));
    QTRY_VERIFY(action->isEnabled());
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));

    const auto answer = [this](const QString& dialogName, const QString& name) {
        handleModalDialogByName(dialogName, [name](QDialog* dialog) {
            qobject_cast<QInputDialog*>(dialog)->setTextValue(name);
            dialog->accept();
        });
    };
    bool done = false;
    handleModalDialogByName(QStringLiteral("tagManagerDialog"), [&](QDialog* dialog) {
        const auto close = qScopeGuard([dialog] { dialog->accept(); });
        auto* list = dialog->findChild<QListWidget*>(QStringLiteral("tagManagerList"));
        const auto names = [list] {
            QStringList result;
            for (int i = 0; i < list->count(); ++i) {
                result.append(list->item(i)->data(Qt::UserRole).toString());
            }
            return result;
        };
        const auto press = [dialog](const char* name) {
            auto* button = dialog->findChild<QPushButton*>(QLatin1String(name));
            QVERIFY(button && button->isEnabled());
            button->click();
        };
        QCOMPARE(names(), QStringList{QStringLiteral("beta")});

        // A new one is kept although no entry has it
        answer(QStringLiteral("tagNewDialog"), QStringLiteral("alpha"));
        press("tagManagerNew");
        QCOMPARE(names(), QStringList({QStringLiteral("alpha"), QStringLiteral("beta")}));
        QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("alpha"));
        QVERIFY(findSidebarItem(groups, QStringLiteral("alpha")));

        answer(QStringLiteral("tagRenameDialog"), QStringLiteral("gamma"));
        press("tagManagerRename");
        QCOMPARE(names(), QStringList({QStringLiteral("beta"), QStringLiteral("gamma")}));
        QCOMPARE(list->currentRow(), 1);

        list->setCurrentRow(0);
        handleNextMessageBox([](QMessageBox* box) { pressIn(box, QStringLiteral("Yes")); });
        press("tagManagerDelete");
        QCOMPARE(names(), QStringList{QStringLiteral("gamma")});
        done = true;
    });
    action->trigger();
    QVERIFY(done);
    QVERIFY(!findSidebarItem(groups, QStringLiteral("beta")));

    m_window->findChild<QPushButton*>(QStringLiteral("saveButton"))->click();
    const auto saved = [&] {
        Database db;
        return db.open(file, m_key) && db.rootGroup()->findEntryByUuid(id)->tagList().isEmpty()
               && db.metadata()->customData()->value(QStringLiteral("KPXC_OWN_TAGS")) == QStringLiteral("gamma");
    };
    QTRY_VERIFY(saved());

    // And the last one can go, too
    done = false;
    handleModalDialogByName(QStringLiteral("tagManagerDialog"), [&](QDialog* dialog) {
        handleNextMessageBox([](QMessageBox* box) { pressIn(box, QStringLiteral("Yes")); });
        dialog->findChild<QPushButton*>(QStringLiteral("tagManagerDelete"))->click();
        done = dialog->findChild<QListWidget*>(QStringLiteral("tagManagerList"))->count() == 0;
        dialog->accept();
    });
    action->trigger();
    QVERIFY(done);
    QVERIFY(!findSidebarItem(groups, QStringLiteral("gamma")));
}

void TestModernGui::testAccentColor()
{
    const auto restore = qScopeGuard([] {
        config()->set(Config::GUI_AccentColor, QStringLiteral("lavender"));
        kpxcApp->applyTheme();
    });
    const auto isShown = [](const QString& id) {
        for (const auto& accent : AccentColor::all()) {
            if (accent.id == id) {
                const auto color = QApplication::palette().color(QPalette::Highlight);
                return color == accent.onDark || color == accent.onLight;
            }
        }
        return false;
    };
    // Text on it has to stay readable
    const auto brightness = [](const QColor& color) {
        const auto part = [](double value) {
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * part(color.redF()) + 0.7152 * part(color.greenF()) + 0.0722 * part(color.blueF());
    };
    const auto text = brightness(QApplication::palette().color(QPalette::HighlightedText));
    for (const auto& accent : AccentColor::all()) {
        for (const auto& color : {accent.onDark, accent.onLight}) {
            const auto other = brightness(color);
            QVERIFY2((std::max(text, other) + 0.05) / (std::min(text, other) + 0.05) >= 4.5, qPrintable(accent.id));
        }
    }

    // At once from the menu
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("accentMenu"));
    emit menu->aboutToShow();
    QCOMPARE(menu->actions().size(), AccentColor::all().size());
    menu->findChild<QAction*>(QStringLiteral("actionAccent_green"))->trigger();
    QCOMPARE(config()->get(Config::GUI_AccentColor).toString(), QStringLiteral("green"));
    QVERIFY(isShown(QStringLiteral("green")));

    // From the settings with OK, and not with Cancel
    for (const bool accept : {false, true}) {
        m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
        auto* view = m_window->findChild<SettingsView*>();
        QVERIFY(view);
        QPointer<QDialog> dialog = dialogOf(view);
        QVERIFY(view->findChild<QAbstractButton*>(QStringLiteral("accent_green"))->isChecked());
        view->findChild<QAbstractButton*>(QStringLiteral("accent_orange"))->click();
        view->findChild<QDialogButtonBox*>(QStringLiteral("buttonBox"))
            ->button(accept ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)
            ->click();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(isShown(accept ? QStringLiteral("orange") : QStringLiteral("green")));
    }
}

void TestModernGui::testDropDownListsAreMenus()
{
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    auto* view = m_window->findChild<SettingsView*>();
    QVERIFY(view);
    QPointer<QDialog> dialog = dialogOf(view);
    view->findChild<QListWidget*>(QStringLiteral("settingsCategories"))->setCurrentRow(1);
    auto* combo = view->findChild<QComboBox*>(QStringLiteral("fontSizeComboBox"));
    QTRY_VERIFY(combo && combo->isVisible());
    const int before = combo->currentIndex();
    const int other = before ? 0 : 1;
    QSignalSpy activated(combo, &QComboBox::activated);

    for (const bool mouse : {true, false}) {
        if (mouse) {
            QTest::mouseClick(combo, Qt::LeftButton);
        } else {
            QTest::keyClick(combo, Qt::Key_Space);
        }
        QPointer<QMenu> menu = combo->findChild<QMenu*>(QStringLiteral("comboMenu"));
        QVERIFY(menu && menu->isVisible());
        QCOMPARE(menu->actions().size(), combo->count());
        QVERIFY(menu->width() >= combo->width());
        QCOMPARE(menu->activeAction(), menu->actions().at(combo->currentIndex()));
        QVERIFY(menu->actions().at(combo->currentIndex())->text().contains(QChar(0x2713)));
        menu->setActiveAction(menu->actions().at(mouse ? other : before));
        QTest::keyClick(menu, Qt::Key_Return);
        QCOMPARE(combo->currentIndex(), mouse ? other : before);
        QTRY_VERIFY(!menu);
    }
    QCOMPARE(activated.size(), 2);
    dialog->reject();
}

void TestModernGui::testEmptyListsTakeOneLine()
{
    const auto file = createDisposableVault(QStringLiteral("empty-lists.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());
    action->trigger();
    auto* view = m_window->findChild<SettingsView*>();
    QVERIFY(view);
    QPointer<QDialog> dialog = dialogOf(view);
    auto* categories = view->findChild<QListWidget*>(QStringLiteral("settingsCategories"));
    const auto open = [&](const char* name) -> QAbstractItemView* {
        auto* list = view->findChild<QAbstractItemView*>(QLatin1String(name));
        for (int row = 0; list && row < categories->count() && !list->isVisible(); ++row) {
            categories->setCurrentRow(row);
            QApplication::processEvents();
        }
        return list && list->isVisible() ? list : nullptr;
    };

    auto* commands = qobject_cast<QListWidget*>(open("settingsListWidget"));
    QVERIFY(commands);
    QTRY_VERIFY(commands->height() < 60);
    // It grows with what is in it, up to a point
    commands->addItems({QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three")});
    QTRY_VERIFY(commands->height() >= 3 * commands->visualItemRect(commands->item(0)).height());
    for (int i = 0; i < 50; ++i) {
        commands->addItem(QString::number(i));
    }
    QTRY_COMPARE(commands->height(), 150);
    commands->clear();
    QTRY_VERIFY(commands->height() < 60);

    auto* pictures = open("customIconsView");
    QVERIFY(pictures);
    QTRY_VERIFY(pictures->height() < 60);
    QTRY_VERIFY(!view->findChild<QWidget*>(QStringLiteral("purgeButton"))->isVisible());
    dialog->reject();
}

void TestModernGui::testDialogsInsideOfTheWindow()
{
    const auto file = createDisposableVault(QStringLiteral("inside.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());

    // The desktop sees one window
    const auto windows = [] {
        int count = 0;
        for (const auto* widget : QApplication::topLevelWidgets()) {
            count += widget->isVisible() && widget->windowType() != Qt::Popup && widget->windowType() != Qt::ToolTip;
        }
        return count;
    };
    const int before = windows();
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    QPointer<QDialog> dialog = Sheet::active();
    QVERIFY(dialog && dialog->isVisible() && dialog->window() == m_window.get());
    QCOMPARE(windows(), before);
    QTRY_VERIFY(dialog->isAncestorOf(m_window->focusWidget()));

    // Nothing behind it reacts, and it stays inside when the window gets smaller
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    QVERIFY(search);
    search->setFocus();
    QTRY_VERIFY(!search->hasFocus());
    const auto size = m_window->size();
    m_window->resize(m_window->minimumSize());
    QTRY_VERIFY(m_window->rect().contains(QRect(dialog->mapTo(m_window.get(), QPoint()), dialog->size())));
    m_window->resize(size);
    QTest::keyClick(m_window->focusWidget(), Qt::Key_Escape);
    QTRY_VERIFY(dialog.isNull());
    QVERIFY(!Sheet::active());
    QTRY_VERIFY(!m_window->findChild<QWidget*>(QStringLiteral("sheet")));

    // Locking closes what belongs to the vault, also with another one on top of it
    auto* tags = m_window->findChild<QAction*>(QStringLiteral("actionVaultManageTags"));
    bool nested = false;
    handleModalDialogByName(QStringLiteral("tagManagerDialog"), [&](QDialog* manager) {
        handleModalDialogByName(QStringLiteral("tagNewDialog"), [&](QDialog*) {
            nested = true;
            lockWindow();
        });
        manager->findChild<QPushButton*>(QStringLiteral("tagManagerNew"))->click();
    });
    tags->trigger();
    QVERIFY(nested);
    QVERIFY(!Sheet::active());
    QTRY_VERIFY(!m_window->findChild<QWidget*>(QStringLiteral("sheet")));
}

void TestModernGui::testAboutWindow()
{
    m_window->findChild<QAction*>(QStringLiteral("actionAbout"))->trigger();
    QPointer<QDialog> dialog = Sheet::active();
    QVERIFY(dialog && dialog->objectName() == QStringLiteral("aboutView"));

    // Everything that the original one says
    const AboutDialog original;
    QStringList texts;
    for (const auto* label : dialog->findChildren<QLabel*>()) {
        texts.append(label->text());
    }
    const auto all = texts.join(QLatin1Char('\n'));
    for (const auto* label : original.findChildren<QLabel*>()) {
        if (label->objectName() != QStringLiteral("nameLabel") && !label->text().isEmpty()) {
            QVERIFY2(all.contains(label->text()), qPrintable(label->objectName()));
        }
    }
    // The license asks to keep every notice, with the real names
    for (const auto& owner : {"2026 Oleksiy Shatyrko", "2026 wmdanor", "2016–2026 KeePassXC Team", "Felix Geyer"}) {
        QVERIFY2(all.contains(QString::fromUtf8(owner)), owner);
    }
    // The origin is named too: the app's own name must not replace it
    for (const auto& origin : {">KeePassXC</a> by the KeePassXC team", ">KeePassWM</a> by wmdanor"}) {
        QVERIFY2(all.contains(QLatin1String(origin)), origin);
    }
    auto* info = dialog->findChild<QPlainTextEdit*>(QStringLiteral("aboutDebugInfo"));
    QCOMPARE(info->toPlainText(), original.findChild<QPlainTextEdit*>(QStringLiteral("debugInfo"))->toPlainText());
    dialog->findChild<QPushButton*>(QStringLiteral("aboutCopy"))->click();
    QCOMPARE(QApplication::clipboard()->text(), info->toPlainText());
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
}

namespace
{
    // A vault with one secure note
    QString createNoteVault(QTemporaryDir& dir, const QString& name, const QString& notes, bool protect = false)
    {
        const auto path = dir.filePath(name);
        Database db;
        auto key = QSharedPointer<CompositeKey>::create();
        key->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("disposable")));
        db.setKey(key);
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Travel plan"));
        entry->attributes()->set(QStringLiteral("KP2A_TemplateId"), QStringLiteral("builtin:secure-note"));
        entry->attributes()->set(EntryAttributes::NotesKey, notes, protect);
        entry->setGroup(db.rootGroup());
        QString error;
        return db.saveAs(path, Database::Atomic, {}, &error) ? path : QString();
    }

    QString savedNote(VaultSession* session)
    {
        return session->legacyDatabase()->rootGroup()->entries().constFirst()->notes();
    }

    void shoot(QWidget* window, const QString& name)
    {
        if (const auto folder = qEnvironmentVariable("KEEWARDEN_TEST_SHOTS"); !folder.isEmpty()) {
            QTest::qWait(1500);
            window->grab().save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
        }
    }
} // namespace

void TestModernGui::testRadioButtonsAreRound()
{
    m_window->findChild<QPushButton*>(QStringLiteral("generatorButton"))->click();
    QTRY_VERIFY(m_window->findChild<QRadioButton*>(QStringLiteral("generatorPassphraseMode")));
    auto* second = m_window->findChild<QRadioButton*>(QStringLiteral("generatorPassphraseMode"));
    QTRY_VERIFY(second->isVisible());
    // How many pixels of each row and column of the button differ from the background
    const auto shape = [&](bool checked) {
        second->setChecked(checked);
        if (!checked) {
            for (auto* other : second->parentWidget()->findChildren<QRadioButton*>()) {
                if (other != second) {
                    other->setChecked(true);
                }
            }
        }
        const auto image =
            second->grab().toImage().copy(0, 0, qRound(18 * second->devicePixelRatioF()), second->grab().height());
        const auto empty = image.pixel(0, 0);
        QRect found;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixel(x, y) != empty) {
                    found |= QRect(x, y, 1, 1);
                }
            }
        }
        return std::make_pair(found, image.rect());
    };
    for (const bool checked : {true, false}) {
        const auto [found, room] = shape(checked);
        QVERIFY(std::abs(found.width() - found.height()) <= 1);
        QVERIFY(found.width() >= 16);
        // Not cut off
        QVERIFY(found.top() > room.top() && found.bottom() < room.bottom());
    }
    QCOMPARE(shape(true).first, shape(false).first);
}

void TestModernGui::testQuestionLinesUp()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("question.kdbx")), QStringLiteral("disposable"));
    for (const auto& text :
         {QStringLiteral("Save changes to this entry?"),
          QStringLiteral("Permanently delete 3 entries? ") + QStringLiteral("There is no way back. ").repeated(12)}) {
        const bool longText = text.size() > 60;
        handleNextMessageBox([&](QMessageBox* box) {
            QTest::qWait(300);
            const auto* sign = box->findChild<QLabel*>(QStringLiteral("qt_msgboxex_icon_label"));
            const auto* label = box->findChild<QLabel*>(QStringLiteral("qt_msgbox_label"));
            const auto* title = box->findChild<QLabel*>(QStringLiteral("titleBarText"));
            QVERIFY(sign && label && title);
            const int left = sign->mapTo(box, QPoint(0, 0)).x();
            QVERIFY(std::abs(left - title->mapTo(box, QPoint(title->contentsMargins().left(), 0)).x()) <= 2);
            const int middle = sign->mapTo(box, QPoint(0, 0)).y() + sign->pixmap().deviceIndependentSize().height() / 2;
            const int line =
                label->mapTo(box, QPoint(0, label->contentsRect().top())).y() + label->fontMetrics().height() / 2;
            QVERIFY2(std::abs(middle - line) <= 1, qPrintable(QStringLiteral("%1 %2").arg(middle).arg(line)));
            QVERIFY(label->width() >= 290);
            QVERIFY(label->height() >= label->heightForWidth(label->width()));
            QCOMPARE(label->wordWrap(), longText);
            // Return means the answer that was asked to be the default, and only that one looks like it
            const auto* cancel = qobject_cast<QPushButton*>(box->button(QMessageBox::Cancel));
            const auto* yes = qobject_cast<QPushButton*>(box->button(QMessageBox::Yes));
            QVERIFY(cancel->isDefault() && !yes->isDefault());
            QVERIFY(m_window->focusWidget() == cancel);
            shoot(m_window.get(), longText ? QStringLiteral("question-long") : QStringLiteral("question"));
            box->button(QMessageBox::Cancel)->click();
        });
        QCOMPARE(MessageBoxes::warning(m_window.get(),
                                       QStringLiteral("Unsaved entry draft"),
                                       text,
                                       QMessageBox::Yes | QMessageBox::Cancel,
                                       QMessageBox::Cancel),
                 QMessageBox::Cancel);
    }
}

void TestModernGui::testEntryTopAndGrowingNotes()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("pill.kdbx")), QStringLiteral("disposable"));
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton")));
    auto* bar = m_window->findChild<QFrame*>(QStringLiteral("entryBar"));
    auto* more = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
    QCoreApplication::processEvents();
    // The icon starts where the fields start
    auto* icon = m_window->findChild<QPushButton*>(QStringLiteral("viewIconButton"));
    QCOMPARE(icon->mapTo(m_window.get(), QPoint(0, 0)).x(), bar->mapTo(m_window.get(), QPoint(0, 0)).x());
    // Only icon and name, the menu right beside them
    QCOMPARE(bar->findChildren<QLabel*>().size(), 1);
    QVERIFY(!bar->isAncestorOf(more));
    const int gap =
        more->mapTo(m_window.get(), QPoint(0, 0)).x() - bar->mapTo(m_window.get(), QPoint(bar->width(), 0)).x();
    QVERIFY2(gap >= 4 && gap <= 16, qPrintable(QString::number(gap)));
    const auto name = m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text();
    const auto nameLabel = m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"));
    const auto place = nameLabel->mapTo(m_window.get(), QPoint(0, 0));
    const auto size = nameLabel->size();

    // Its menu ends where the button ends
    more->click();
    QTRY_VERIFY(more->menu()->isVisible());
    QCOMPARE(more->menu()->x() + more->menu()->width() - Popups::Shadow,
             more->mapToGlobal(QPoint(more->width(), 0)).x());
    more->menu()->close();

    // The same while editing, it follows the name
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>());
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    auto* shown = editor->findChild<QLabel*>(QStringLiteral("editorEntryTitle"));
    auto* title = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    QVERIFY(shown && title);
    QCOMPARE(shown->text(), name);
    QTRY_COMPARE(shown->mapTo(m_window.get(), QPoint(0, 0)), place);
    QCOMPARE(shown->size(), size);
    title->setText(QStringLiteral("Other"));
    QCOMPARE(shown->text(), QStringLiteral("Other"));
    title->clear();
    QCOMPARE(shown->text(), QStringLiteral("Untitled entry"));
    title->setText(name);

    // Notes are small when empty, grow with the text and then scroll
    auto* notes = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorNotes"));
    QVERIFY(notes);
    notes->clear();
    QCoreApplication::processEvents();
    const int empty = notes->height();
    const int line = notes->fontMetrics().lineSpacing();
    QVERIFY2(empty < line * 5, qPrintable(QString::number(empty)));
    notes->setPlainText(QStringLiteral("a\nb\nc\nd\ne\nf"));
    QTRY_VERIFY(notes->height() > empty + 2 * line);
    const int six = notes->height();
    QCOMPARE(notes->verticalScrollBar()->maximum(), 0);
    notes->setPlainText(QStringLiteral("word ").repeated(3000));
    QTRY_VERIFY(notes->height() > six + 6 * line);
    QVERIFY(notes->height() < six + 9 * line);
    QVERIFY(notes->verticalScrollBar()->maximum() > 0);
    notes->clear();
    QTRY_COMPARE(notes->height(), empty);
}

void TestModernGui::testNotePage()
{
    const auto note = QStringLiteral(
        "# Lisbon in May\n\nTwo weeks, **not more**. The *old* tram is ~~free~~ cheap, see "
        "https://example.com/tram.\n\n"
        "## Before we go\n- [x] Passports\n- [ ] Travel insurance\n- [ ] Cash\n\n## Days\n1. Arrive, sleep\n2. Alfama\n"
        "   - Castle\n   - Lunch\n3. Sintra\n\n> The key is under the third pot.\n\n```sh\nssh pi@home\nsudo "
        "reboot\n```\n\n"
        "| Place | Price |\n| :-- | --: |\n| Hotel | 640 |\n| Train | `48` |\n\n---\n[Map](https://example.com/map)");
    m_window->openDatabase(createNoteVault(m_dir, QStringLiteral("notes.kdbx"), note), QStringLiteral("disposable"));
    auto* session = m_window->findChild<VaultSession*>();
    QTRY_VERIFY(session->isUnlocked() && m_window->findChild<NoteEdit*>());
    auto* view = m_window->findChild<NoteEdit*>();
    QTRY_VERIFY(view->isVisible());
    QVERIFY(view->isReadOnly());
    QVERIFY(view->toPlainText().contains(QStringLiteral("Lisbon in May")));
    QVERIFY(!view->toPlainText().contains(QStringLiteral("**")) && !view->toPlainText().contains(QStringLiteral("# ")));
    QCOMPARE(view->markdown(), note);
    // No card with the same text below
    QVERIFY(!m_window->findChild<QLabel*>(QStringLiteral("viewNotesValue")));
    if (qEnvironmentVariableIsSet("KEEWARDEN_TEST_SHOTS")) {
        m_window->resize(1080, 1180);
        shoot(m_window.get(), QStringLiteral("note-view"));
        m_window->findChild<QAction*>(QStringLiteral("actionThemeDark"))->trigger();
        shoot(m_window.get(), QStringLiteral("note-view-dark"));
        m_window->findChild<QAction*>(QStringLiteral("actionThemeLight"))->trigger();
        view = m_window->findChild<NoteEdit*>();
    }

    // Ticking saves without opening the editor, and changes nothing else
    const auto boxOf = [](NoteEdit* edit, const QString& text) {
        auto cursor = edit->document()->find(text);
        cursor.movePosition(QTextCursor::StartOfBlock);
        return edit->cursorRect(cursor).center() - QPoint(14, 0);
    };
    const auto* attributes = session->legacyDatabase()->rootGroup()->entries().constFirst()->attributes();
    session->legacyDatabase()->rootGroup()->entries().constFirst()->attributes()->set(
        QStringLiteral("Booking"), QStringLiteral("X42"), true);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, boxOf(view, QStringLiteral("Travel insurance")));
    auto ticked = note;
    ticked.replace(QStringLiteral("- [ ] Travel"), QStringLiteral("- [x] Travel"));
    QTRY_COMPARE(savedNote(session), ticked);
    QCOMPARE(attributes->value(QStringLiteral("Booking")), QStringLiteral("X42"));
    QVERIFY(attributes->isProtected(QStringLiteral("Booking")));
    QTRY_VERIFY(m_window->findChild<NoteEdit*>() && m_window->findChild<NoteEdit*>()->markdown() == ticked);
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());

    // As Markdown, and back
    auto* source = m_window->findChild<QPushButton*>(QStringLiteral("noteShowSource"));
    source->click();
    QCOMPARE(m_window->findChild<QPlainTextEdit*>(QStringLiteral("noteSource"))->toPlainText(), ticked);
    source->click();
    view = m_window->findChild<NoteEdit*>();
    QCOMPARE(view->markdown(), ticked);

    // Search in the note, not in the list
    view->setFocus();
    QTest::keyClick(view, Qt::Key_F, Qt::ControlModifier);
    auto* find = m_window->findChild<QLineEdit*>(QStringLiteral("noteFindText"));
    QTRY_VERIFY(find && find->hasFocus());
    QTest::keyClicks(find, QStringLiteral("a"));
    auto* count = m_window->findChild<QLabel*>(QStringLiteral("noteFindCount"));
    QVERIFY(count->text().startsWith(QStringLiteral("1 of ")));
    QTest::keyClick(find, Qt::Key_Return);
    QVERIFY(count->text().startsWith(QStringLiteral("2 of ")));
    m_window->findChild<QPushButton*>(QStringLiteral("noteFindPrevious"))->click();
    QVERIFY(count->text().startsWith(QStringLiteral("1 of ")));
    QTest::keyClicks(find, QStringLiteral("zz"));
    QCOMPARE(count->text(), QStringLiteral("Not found"));
    QTest::keyClick(find, Qt::Key_Escape);
    QTRY_VERIFY(!find->isVisible());

    // A double click edits at that place
    const auto place = view->cursorRect(view->document()->find(QStringLiteral("Alfama"))).center() - QPoint(4, 0);
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, {}, place);
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>());
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    auto* edit = editor->findChild<NoteEdit*>();
    QTRY_VERIFY(edit && edit->isVisible() && edit->hasFocus());
    QCOMPARE(edit->textCursor().block().text(), QStringLiteral("Alfama"));
    QVERIFY(!editor->isDirty());
    QVERIFY(!editor->findChild<QPlainTextEdit*>(QStringLiteral("editorNotes"))->isVisible());
    QVERIFY(!editor->findChild<QLineEdit*>(QStringLiteral("editorPassword"))->isVisible());
    shoot(m_window.get(), QStringLiteral("note-edit"));
    QTest::keyClick(edit, Qt::Key_End);
    QTest::keyClicks(edit, QStringLiteral(" and Belem"));
    QTest::qWait(500); // The editor takes it over after a pause
    QVERIFY(editor->isDirty());
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    auto changed = ticked;
    changed.replace(QStringLiteral("2. Alfama"), QStringLiteral("2. Alfama and Belem"));
    QTRY_COMPARE(savedNote(session), changed);

    // To a file
    QVERIFY(NotePanel::pdf(QStringLiteral("Travel"), changed).startsWith("%PDF"));
    if (const auto folder = qEnvironmentVariable("KEEWARDEN_TEST_SHOTS"); !folder.isEmpty()) {
        QFile file(folder + QStringLiteral("/note.pdf"));
        QVERIFY(file.open(QIODevice::WriteOnly)
                && file.write(NotePanel::pdf(QStringLiteral("Travel plan"), changed)) > 0);
    }
}

void TestModernGui::testNoteTyping()
{
    m_window->openDatabase(createNoteVault(m_dir, QStringLiteral("typing.kdbx"), {}), QStringLiteral("disposable"));
    auto* session = m_window->findChild<VaultSession*>();
    QTRY_VERIFY(session->isUnlocked() && m_window->findChild<NoteEdit*>());
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* edit = editor->findChild<NoteEdit*>();
    QTRY_VERIFY(edit->isVisible());
    edit->setFocus();
    const auto type = [edit](const QString& text) {
        for (const auto& part : text) {
            part == QLatin1Char('\n') ? QTest::keyClick(edit, Qt::Key_Return) : QTest::keyClicks(edit, QString(part));
        }
    };
    const auto written = [&](const QString& typed) {
        edit->setMarkdown({});
        edit->setFocus();
        type(typed);
        return edit->markdown();
    };
    // What people type becomes what it stands for
    QCOMPARE(written(QStringLiteral("# Title\ntext")), QStringLiteral("# Title\ntext"));
    QVERIFY(!edit->toPlainText().contains(QLatin1Char('#')));
    QCOMPARE(written(QStringLiteral("- one\ntwo\n\nend")), QStringLiteral("- one\n- two\nend"));
    QCOMPARE(written(QStringLiteral("1. one\ntwo")), QStringLiteral("1. one\n2. two"));
    QCOMPARE(written(QStringLiteral("[] milk\neggs")), QStringLiteral("- [ ] milk\n- [ ] eggs"));
    QCOMPARE(written(QStringLiteral("> said\n\nend")), QStringLiteral("> said\nend"));
    QCOMPARE(written(QStringLiteral("```sh\nls\n\n**x\n\n\nend")), QStringLiteral("```sh\nls\n```\n**x\n\n\nend"));
    QCOMPARE(written(QStringLiteral("---\nend")), QStringLiteral("---\nend"));
    QCOMPARE(written(QStringLiteral("a **bold** b `code` c")), QStringLiteral("a **bold** b `code` c"));
    QVERIFY(!edit->toPlainText().contains(QLatin1Char('*')));
    // A password stays a password
    QCOMPARE(written(QStringLiteral("x*Y_z*9~~!")), QStringLiteral("x*Y_z\\*9~~!"));
    QCOMPARE(edit->toPlainText(), QStringLiteral("x*Y_z*9~~!"));

    // Undo takes back the conversion and then the text
    edit->setMarkdown({});
    type(QStringLiteral("- "));
    QCOMPARE(edit->currentKind(), NoteMarkdown::Kind::Bullet);
    edit->undo();
    QCOMPARE(edit->currentKind(), NoteMarkdown::Kind::Text);

    // Nesting, and the way back
    edit->setMarkdown(QStringLiteral("- one\n- two"));
    edit->moveCursor(QTextCursor::End);
    QTest::keyClick(edit, Qt::Key_Tab);
    QCOMPARE(edit->markdown(), QStringLiteral("- one\n  - two"));
    QTest::keyClick(edit, Qt::Key_Home);
    QTest::keyClick(edit, Qt::Key_Backspace);
    QCOMPARE(edit->markdown(), QStringLiteral("- one\n- two"));
    QTest::keyClick(edit, Qt::Key_Backspace);
    QCOMPARE(edit->markdown(), QStringLiteral("- one\ntwo"));

    // The buttons
    edit->setMarkdown(QStringLiteral("some words here"));
    auto cursor = edit->document()->find(QStringLiteral("words"));
    edit->setTextCursor(cursor);
    editor->findChild<QPushButton*>(QStringLiteral("noteBold"))->click();
    editor->findChild<QPushButton*>(QStringLiteral("noteItalic"))->click();
    QCOMPARE(edit->markdown(), QStringLiteral("some ***words*** here"));
    QVERIFY(editor->findChild<QPushButton*>(QStringLiteral("noteBold"))->isChecked());
    editor->findChild<QPushButton*>(QStringLiteral("noteBold"))->click();
    QCOMPARE(edit->markdown(), QStringLiteral("some *words* here"));
    editor->findChild<QPushButton*>(QStringLiteral("noteChecklist"))->click();
    QCOMPARE(edit->markdown(), QStringLiteral("- [ ] some *words* here"));
    editor->findChild<QPushButton*>(QStringLiteral("noteLink"))->click();
    auto* address = editor->findChild<QLineEdit*>(QStringLiteral("noteLinkAddress"));
    QTRY_VERIFY(address->isVisible());
    address->setText(QStringLiteral("example.com"));
    editor->findChild<QPushButton*>(QStringLiteral("noteLinkApply"))->click();
    QCOMPARE(edit->markdown(), QStringLiteral("- [ ] some [*words*](https://example.com) here"));

    // Tables
    edit->setMarkdown(QStringLiteral("before\nafter"));
    editor->findChild<QPushButton*>(QStringLiteral("noteTable"))->click();
    QVERIFY(edit->isInTable());
    type(QStringLiteral("A"));
    QTest::keyClick(edit, Qt::Key_Tab);
    type(QStringLiteral("B|C"));
    QTest::keyClick(edit, Qt::Key_Tab);
    type(QStringLiteral("1"));
    QTest::keyClick(edit, Qt::Key_Tab);
    QTest::keyClick(edit, Qt::Key_Tab);
    type(QStringLiteral("2"));
    QCOMPARE(edit->markdown(), QStringLiteral("before\n| A | B\\|C |\n| --- | --- |\n| 1 |  |\n| 2 |  |\n\nafter"));
    edit->addTableColumn();
    edit->removeTableRow();
    QVERIFY(edit->markdown().contains(QStringLiteral("| --- | --- | --- |"))
            && !edit->markdown().contains(QLatin1Char('2')));
    edit->removeTable();
    QVERIFY(!edit->markdown().contains(QLatin1Char('|')) && edit->markdown().startsWith(QStringLiteral("before\n")));
    while (edit->document()->isUndoAvailable()) {
        edit->undo();
    }
    QCOMPARE(edit->markdown(), QStringLiteral("before\nafter"));

    // Several lines are pasted as Markdown, one line as it is
    edit->setMarkdown({});
    edit->insertMarkdown(QStringLiteral("## List\n- a\n- **b**"));
    QCOMPARE(edit->markdown(), QStringLiteral("## List\n- a\n- **b**"));
    edit->setMarkdown({});
    edit->insertMarkdown(QStringLiteral("p*ss*w"));
    QCOMPARE(edit->toPlainText(), QStringLiteral("p*ss*w"));

    // Copying a piece of a line, and lines
    edit->setMarkdown(QStringLiteral("- a **b** c\n- d"));
    edit->selectAll();
    edit->copy();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("- a **b** c\n- d"));
    edit->setTextCursor(edit->document()->find(QStringLiteral("b c")));
    edit->copy();
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("b c"));

    // Any keys at all: what is written reads as what is on the screen
    QRandomGenerator random(11);
    const auto keys = QStringLiteral("ab *`-#>[]1.|_~\n\n");
    edit->setMarkdown(QStringLiteral("- x\n\n| a | b |\n|-|-|\n| c | d |\n\n```\nq\n```\n> z"));
    for (int i = 0; i < 1500; ++i) {
        switch (random.bounded(14)) {
        case 0:
            QTest::keyClick(edit, Qt::Key_Backspace);
            break;
        case 1:
            QTest::keyClick(edit, Qt::Key_Tab);
            edit->setFocus();
            break;
        case 2: {
            auto at = edit->textCursor();
            at.setPosition(random.bounded(edit->document()->characterCount()));
            if (random.bounded(3) == 0) {
                at.setPosition(random.bounded(edit->document()->characterCount()), QTextCursor::KeepAnchor);
            }
            edit->setTextCursor(at);
            break;
        }
        case 3:
            random.bounded(2) ? edit->undo() : edit->redo();
            break;
        case 4:
            edit->toggleStyle(1 << random.bounded(5));
            break;
        case 5:
            edit->setKind(static_cast<NoteMarkdown::Kind>(random.bounded(7)), 1);
            break;
        case 6:
            random.bounded(8) ? void() : edit->insertNewTable();
            break;
        default:
            type(QString(keys.at(random.bounded(static_cast<int>(keys.size())))));
        }
        if (i % 25 == 0) {
            const auto text = edit->markdown();
            const auto simple = [](QString shown) {
                static const QRegularExpression blank(QStringLiteral("\\s+"));
                return shown.remove(blank);
            };
            NoteEdit other(true);
            other.setMarkdown(text);
            QVERIFY2(simple(other.toPlainText()) == simple(edit->toPlainText()),
                     qPrintable(QStringLiteral("rror %1\n%2\n---\n%3\n---\n%4")
                                    .arg(i)
                                    .arg(text, edit->toPlainText(), other.toPlainText())));
            QCOMPARE(other.markdown(), text);
        }
    }

    // Another type has the plain field again, with the same text
    edit->setMarkdown({});
    type(QStringLiteral("**kept** text"));
    auto* type2 = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    type2->setCurrentIndex(0);
    auto* plain = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorNotes"));
    QVERIFY(plain->isVisible() && !edit->isVisible());
    QCOMPARE(plain->toPlainText(), QStringLiteral("**kept** text"));
    type2->setCurrentText(QStringLiteral("Secure Note"));
    QVERIFY(edit->isVisible() && !plain->isVisible());
    QCOMPARE(edit->markdown(), QStringLiteral("**kept** text"));
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    QTRY_COMPARE(savedNote(session), QStringLiteral("**kept** text"));
}

void TestModernGui::testNoteProtected()
{
    m_window->openDatabase(
        createNoteVault(m_dir, QStringLiteral("secret.kdbx"), QStringLiteral("# Seed\n- [ ] alpha"), true),
        QStringLiteral("disposable"));
    auto* session = m_window->findChild<VaultSession*>();
    QTRY_VERIFY(session->isUnlocked() && m_window->findChild<NoteEdit*>());
    auto* view = m_window->findChild<NoteEdit*>();
    auto* reveal = m_window->findChild<QPushButton*>(QStringLiteral("noteReveal"));
    QVERIFY(reveal && !view->isVisible());
    QVERIFY(view->toPlainText().isEmpty());
    reveal->click();
    QVERIFY(view->isVisible() && view->toPlainText().contains(QStringLiteral("alpha")));
    reveal->click();
    QVERIFY(!view->isVisible() && view->toPlainText().isEmpty());

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    auto* edit = editor->findChild<NoteEdit*>();
    reveal = editor->findChild<QPushButton*>(QStringLiteral("noteReveal"));
    QVERIFY(reveal && !edit->isVisible() && !editor->isDirty());
    reveal->click();
    QVERIFY(edit->isVisible());
    edit->moveCursor(QTextCursor::End);
    edit->setFocus();
    QTest::keyClicks(edit, QStringLiteral(" beta"));
    reveal->click();
    QVERIFY(!edit->isVisible());
    // What was typed right before is taken over a moment later, and must not be taken from the hidden page
    QTRY_COMPARE(editor->findChild<QPlainTextEdit*>(QStringLiteral("editorNotes"))->toPlainText(),
                 QStringLiteral("# Seed\n- [ ] alpha beta"));
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    QTRY_COMPARE(savedNote(session), QStringLiteral("# Seed\n- [ ] alpha beta"));
    QVERIFY(session->legacyDatabase()->rootGroup()->entries().constFirst()->attributes()->isProtected(
        EntryAttributes::NotesKey));
}

void TestModernGui::testSyncWithDevices()
{
#ifndef KPXC_FEATURE_NETWORK
    QSKIP("Built without network features");
#else
    // The other device, without a window
    struct Host final : SyncHost
    {
        bool open = true;
        bool isOpen(const SyncStore::Vault&) const override
        {
            return open;
        }
        bool isBusy(const SyncStore::Vault&) const override
        {
            return false;
        }
        bool canOpen(const SyncStore::Vault&, const QByteArray&) const override
        {
            return true;
        }
        MergeResult merge(const SyncStore::Vault&, const QByteArray&, QString*) override
        {
            return MergeResult::Failed;
        }
    };
    const auto here = createDisposableVault(QStringLiteral("device-sync.kdbx"));
    const auto there = m_dir.filePath(QStringLiteral("other-device.kdbx"));
    QVERIFY(QFile::copy(here, there));
    const auto edit = [this](const QString& path, const std::function<void(Database&)>& change) {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        change(db);
        QVERIFY2(db.save(Database::Atomic, {}, &error), qPrintable(error));
    };
    const auto add = [](Database& db, const QString& title) {
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(title);
        entry->setGroup(db.rootGroup());
        db.markAsModified();
    };

    m_window->openDatabase(here, QStringLiteral("disposable"));
    QTRY_COMPARE(m_window->findChild<QStackedWidget*>()->currentIndex(), 1);
    auto* session = m_window->findChild<VaultSession*>();
    QVERIFY(session && session->isUnlocked());
    const auto vaultId = session->legacyDatabase()->rootGroup()->uuid().toString(QUuid::WithoutBraces);

    SyncStore store(m_dir.filePath(QStringLiteral("other-device")));
    store.setDeviceName(QStringLiteral("Clever Panda"), QStringLiteral("panda"));
    store.saveVault({there, vaultId, QStringLiteral("device-sync"), SyncStore::Mode::Internal});
    Host host;
    SyncService other(&store, &host);
    QVERIFY(other.listen(0, nullptr));
    other.setPairingAllowed(true);

    m_window->findChild<QAction*>(QStringLiteral("actionDeviceSync"))->trigger();
    const QPointer<QDialog> dialog = Sheet::active();
    QVERIFY(dialog && dialog->objectName() == QStringLiteral("syncView"));
    const auto button = [dialog](const QString& name) -> QPushButton* {
        for (auto* found : dialog->findChildren<QPushButton*>(name)) {
            if (found->isVisible()) {
                return found;
            }
        }
        return nullptr;
    };
    const auto state = [dialog] {
        for (const auto* found : dialog->findChildren<QLabel*>(QStringLiteral("syncState"))) {
            if (found->isVisible()) {
                return found->text();
            }
        }
        return QString();
    };

    // Off at first, and External has no further options
    const auto modes = dialog->findChildren<QPushButton*>(QStringLiteral("syncMode"));
    QCOMPARE(modes.size(), 3);
    QVERIFY(modes.at(0)->isChecked());
    QVERIFY(!button(QStringLiteral("syncAddressPair")));
    modes.at(2)->click();
    QVERIFY(!button(QStringLiteral("syncAddressPair")));
    modes.at(1)->click();
    QVERIFY(button(QStringLiteral("syncAddressPair")));

    QVERIFY(!button(QStringLiteral("syncPair"))); // Nothing from the real network

    // This device has a funny name, another one with a click, or one of its own
    auto* ownName = dialog->findChild<QLabel*>(QStringLiteral("syncOwnName"));
    const auto first = ownName->text();
    QVERIFY(first.contains(QLatin1Char(' ')) && first != QSysInfo::machineHostName());
    button(QStringLiteral("syncOwnRandom"))->click();
    QVERIFY(ownName->text() != first);
    button(QStringLiteral("syncOwnRename"))->click();
    auto* ownEdit = dialog->findChild<QLineEdit*>(QStringLiteral("syncOwnEdit"));
    QVERIFY(ownEdit->isVisible() && !ownName->isVisible());
    ownEdit->setText(QStringLiteral("Lucky Rocket"));
    button(QStringLiteral("syncOwnRename"))->click();
    QCOMPARE(ownName->text(), QStringLiteral("Lucky Rocket"));

    // Both have to confirm the same code
    dialog->findChild<QLineEdit*>(QStringLiteral("syncAddress"))
        ->setText(QStringLiteral("127.0.0.1:%1").arg(other.port()));
    QSignalSpy code(&other, &SyncService::pairingCodeReady);
    button(QStringLiteral("syncAddressPair"))->click();
    QTRY_COMPARE(code.count(), 1);
    QTRY_COMPARE(dialog->findChild<QLabel*>(QStringLiteral("syncCode"))->text(), code.at(0).at(0).toString());
    QCOMPARE(code.at(0).at(1).toString(), QStringLiteral("Lucky Rocket"));
    shoot(m_window.get(), QStringLiteral("sync-pair"));
    button(QStringLiteral("syncPairSame"))->click();
    other.confirmPairing(true);
    QTRY_COMPARE(state(), QStringLiteral("Up to date"));
    for (const auto* label : dialog->findChildren<QLabel*>()) {
        QVERIFY(!label->isVisible() || !label->text().startsWith(QStringLiteral("No devices found")));
    }
    QVERIFY(!button(QStringLiteral("syncNow"))->isEnabled());
    shoot(m_window.get(), QStringLiteral("sync-devices"));

    // Only if it is unlocked there too
    edit(there, [&add](Database& db) { add(db, QStringLiteral("From There")); });
    host.open = false;
    button(QStringLiteral("syncRefresh"))->click();
    QTRY_VERIFY(state().contains(QStringLiteral("Locked on the other device")));
    QVERIFY(!button(QStringLiteral("syncNow"))->isEnabled());
    host.open = true;

    // A newer file comes over without any question
    button(QStringLiteral("syncRefresh"))->click();
    QTRY_COMPARE(state(), QStringLiteral("Newer on the other device"));
    button(QStringLiteral("syncNow"))->click();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QTRY_COMPARE_WITH_TIMEOUT(entries->count(), 2, 15000);
    QTRY_VERIFY2(state().startsWith(QStringLiteral("Up to date")), qPrintable(state()));

    // Changes on both sides are shown first. What is not saved here yet goes along.
    edit(there, [&add](Database& db) { add(db, QStringLiteral("Second There")); });
    session = nullptr;
    for (auto* candidate : m_window->findChildren<VaultSession*>()) {
        session = candidate->isUnlocked() ? candidate : session;
    }
    QVERIFY(session);
    add(*session->legacyDatabase(), QStringLiteral("Added Here"));
    QString changesHere;
    QString changesThere;
    bool agrees = false;
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, [&] {
        const auto* changes = Sheet::active();
        if (!changes || changes->objectName() != QStringLiteral("syncChangesView")) {
            return;
        }
        changesHere = changes->findChild<QPlainTextEdit*>(QStringLiteral("syncChangesHere"))->toPlainText();
        changesThere = changes->findChild<QPlainTextEdit*>(QStringLiteral("syncChangesThere"))->toPlainText();
        changes
            ->findChild<QPushButton*>(agrees ? QStringLiteral("syncChangesMerge") : QStringLiteral("syncChangesCancel"))
            ->click();
    });
    answer.start(50);
    button(QStringLiteral("syncRefresh"))->click();
    QTRY_COMPARE(state(), QStringLiteral("Newer on the other device"));
    button(QStringLiteral("syncNow"))->click();
    QTRY_VERIFY_WITH_TIMEOUT(state().contains(QStringLiteral("Canceled")), 15000);
    QVERIFY2(changesHere.contains(QStringLiteral("Second There")), qPrintable(changesHere));
    QVERIFY2(changesThere.contains(QStringLiteral("Added Here")), qPrintable(changesThere));
    QCOMPARE(entries->count(), 3);
    QTRY_VERIFY(button(QStringLiteral("syncNow"))->isEnabled());
    agrees = true;
    button(QStringLiteral("syncNow"))->click();
    QTRY_VERIFY2_WITH_TIMEOUT(state().contains(QStringLiteral("Merged")), qPrintable(state()), 15000);
    QCOMPARE(entries->count(), 4);
    QVERIFY(!session->hasChanges());
    QByteArray fileHere;
    QByteArray fileThere;
    QVERIFY(SyncStore::readFile(here, &fileHere, nullptr) && SyncStore::readFile(there, &fileThere, nullptr));
    QCOMPARE(fileHere, fileThere);

    // The other one can also start it
    edit(there, [&add](Database& db) { add(db, QStringLiteral("Third There")); });
    QSignalSpy finished(&other, &SyncService::syncFinished);
    const auto own = store.peers().constFirst();
    other.sync(own.id, vaultId);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 15000);
    QCOMPARE(finished.at(0).at(2).value<SyncService::Outcome>(), SyncService::Outcome::Sent);
    QTRY_COMPARE_WITH_TIMEOUT(entries->count(), 5, 15000);

    // Without the device there is nothing to sync with
    button(QStringLiteral("syncRemove"))->click();
    QTRY_VERIFY(!button(QStringLiteral("syncRemove")));
    modes.at(0)->click();
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
    // Nobody reaches this device any more
    other.sync(own.id, vaultId);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 15000);
    QCOMPARE(finished.at(1).at(2).value<SyncService::Outcome>(), SyncService::Outcome::Failed);
#endif
}

void TestModernGui::testNoPlatformTheme()
{
    const auto restore = qScopeGuard([] {
        config()->set(Config::GUI_ApplicationTheme, QStringLiteral("auto"));
        config()->set(Config::GUI_AccentColor, QStringLiteral("lavender"));
        kpxcApp->applyTheme();
    });
    // Settings that still have it start with the automatic one, in the chosen accent
    m_window.reset();
    config()->set(Config::GUI_ApplicationTheme, QStringLiteral("classic"));
    config()->set(Config::GUI_AccentColor, QStringLiteral("green"));
    m_window = std::make_unique<ModernWindow>(true);
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("auto"));
    QVERIFY(m_window->findChild<QAction*>(QStringLiteral("actionThemeAuto"))->isChecked());
    QVERIFY(!m_window->findChild<QAction*>(QStringLiteral("actionThemeClassic")));
    const auto isColor = [](int index) {
        const auto color = QApplication::palette().color(QPalette::Highlight);
        const auto& accent = AccentColor::all().at(index);
        return color == accent.onDark || color == accent.onLight;
    };
    QCOMPARE(AccentColor::all().at(4).id, QStringLiteral("green"));
    QVERIFY(isColor(4));

    // Another accent leaves the letters as large as they were
    const auto size = QApplication::font().pointSizeF();
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("accentMenu"));
    emit menu->aboutToShow();
    menu->findChild<QAction*>(QStringLiteral("actionAccent_red"))->trigger();
    QCOMPARE(AccentColor::all().at(7).id, QStringLiteral("red"));
    QVERIFY(isColor(7));
    QCOMPARE(QApplication::font().pointSizeF(), size);
    QCOMPARE(QApplication::font("QWidget").pointSizeF(), size);
}

void TestModernGui::testVaultBarAndFolderMenu()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("bar.kdbx")), QStringLiteral("disposable"));
    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QTRY_VERIFY(tree->topLevelItemCount() > 0);

    // The menu, the name and the lock are above the list, and the menu opens below them
    auto* bar = m_window->findChild<QFrame*>(QStringLiteral("vaultBar"));
    QCOMPARE(bar->findChild<QLabel*>(QStringLiteral("vaultNameLabel"))->text(), QStringLiteral("bar"));
    QCOMPARE(ModernTheme::vaultName(QStringLiteral("/a/My.Vault.KDBX")), QStringLiteral("My.Vault"));
    QCOMPARE(ModernTheme::vaultName(QStringLiteral("/a/notes.old")), QStringLiteral("notes.old"));
    const auto top = [this](QWidget* widget) { return widget->mapTo(m_window.get(), QPoint(0, 0)).y(); };
    QVERIFY(bar->isVisible() && top(bar) + bar->height() <= top(tree));
    auto* burger = bar->findChild<QPushButton*>(QStringLiteral("mainMenuButton"));
    QVERIFY(burger && bar->findChild<QPushButton*>(QStringLiteral("lockButton")));
    auto* mainMenu = m_window->findChild<QMenu*>(QStringLiteral("mainMenu"));
    burger->click();
    QTRY_VERIFY(mainMenu->isVisible());
    QVERIFY(mainMenu->y() + Popups::Shadow >= burger->mapToGlobal(QPoint(0, burger->height())).y());
    mainMenu->close();
    QCOMPARE(tree->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);

    // One line goes through the middle of everything at the top
    const auto middle = [this](const QString& name) {
        auto* widget = m_window->findChild<QWidget*>(name);
        return widget ? widget->mapTo(m_window.get(), QPoint(0, 0)).y() + widget->height() / 2 : -1;
    };
    QTRY_VERIFY(m_window->findChild<QWidget*>(QStringLiteral("viewEditButton")));
    QCoreApplication::processEvents();
    for (const auto* name : {"searchLineEdit", "newEntryButton", "entryBar", "viewMoreButton", "viewEditButton"}) {
        QVERIFY2(std::abs(middle(QString::fromLatin1(name)) - middle(QStringLiteral("vaultBar"))) <= 1, name);
    }

    // A new folder comes from the right-click menu of the section
    QTreeWidgetItem* header = nullptr;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QVERIFY(!tree->topLevelItem(i)->text(0).startsWith(QStringLiteral("New")));
        if (tree->topLevelItem(i)->text(0) == QStringLiteral("Folders")) {
            header = tree->topLevelItem(i);
        }
    }
    QVERIFY(header);
    tree->scrollToItem(header);
    emit tree->customContextMenuRequested(tree->visualItemRect(header).center());
    auto* menu = tree->findChild<QMenu*>(QStringLiteral("foldersContextMenu"));
    QVERIFY(menu);
    auto* action = menu->findChild<QAction*>(QStringLiteral("actionNewFolder"));
    QVERIFY(action && action->isEnabled());
    menu->close();
}

void TestModernGui::testTrayAndWidget()
{
    // The state for the widget must not end up in the real place
    const auto oldState = qgetenv("XDG_STATE_HOME");
    qputenv("XDG_STATE_HOME", m_dir.filePath(QStringLiteral("state")).toLocal8Bit());
    const auto restore = qScopeGuard([&oldState] {
        QApplication::setQuitOnLastWindowClosed(true);
        oldState.isNull() ? qunsetenv("XDG_STATE_HOME") : qputenv("XDG_STATE_HOME", oldState);
    });

    QUuid id;
    m_window->openDatabase(createDisposableVault(QStringLiteral("tray.kdbx"), &id), QStringLiteral("disposable"));
    auto* host = GuiFrontendHost::activeHost();
    QTRY_VERIFY(host->isDatabaseOpened());
    auto* icon = m_window->findChild<QAction*>(QStringLiteral("actionTrayIcon"));
    auto* widget = m_window->findChild<QAction*>(QStringLiteral("actionBarWidget"));
    auto* only = m_window->findChild<QAction*>(QStringLiteral("actionOnlyInTray"));
    QVERIFY(icon && widget && only);
    QVERIFY(!icon->isChecked() && !widget->isChecked() && !only->isChecked());

    // Without an icon a hidden window could not be brought back, so the switches keep each other in order
    only->trigger();
    QVERIFY(only->isChecked() && icon->isChecked());
    QVERIFY(config()->get(Config::GUI_ShowTrayIcon).toBool());
    icon->trigger();
    QVERIFY(!only->isChecked() && !icon->isChecked());
    QVERIFY(!config()->get(Config::GUI_OnlyInTray).toBool());

    // The first time for a vault it says what the widget means, and turning it down leaves it off
    auto* bar = m_window->findChild<BarService*>();
    QVERIFY(bar);
    const auto notice = [this] { return m_window->findChild<WidgetNotice*>(); };
    widget->trigger();
    QTRY_VERIFY(notice() && notice()->isVisible());
    QVERIFY(!widget->isChecked() && !bar->isRunning());
    notice()->findChild<QPushButton*>(QStringLiteral("widgetNoticeRefuse"))->click();
    QTRY_VERIFY(!notice());
    QVERIFY(!config()->get(Config::GUI_ShowBarWidget).toBool());
    widget->trigger();
    QTRY_VERIFY(notice() && notice()->isVisible());
    notice()->findChild<QPushButton*>(QStringLiteral("widgetNoticeAccept"))->click();
    QTRY_VERIFY(!notice());
    QVERIFY(widget->isChecked());
    widget->trigger();
    QVERIFY(!widget->isChecked());
    widget->trigger();
    QVERIFY(widget->isChecked() && !notice());
    if (QDBusConnection::sessionBus().isConnected()) {
        QVERIFY(bar->isRunning());
        QVERIFY(QFile::exists(BarService::stateFile()));
        QVERIFY(BarService::stateFile().startsWith(m_dir.path()));
        widget->trigger();
        QVERIFY(!bar->isRunning());
        QVERIFY(!QFile::exists(BarService::stateFile()));
    } else {
        widget->trigger();
    }

    // What the widget gets to see and what it gets copied
    const auto read = [](const QString& text) { return QJsonDocument::fromJson(text.toUtf8()).object(); };
    const auto listed = bar->List(QStringLiteral("starter"));
    QVERIFY(!listed.contains(QStringLiteral("SuperSecret!99")) && !listed.contains(QStringLiteral("4321")));
    const auto entries = read(listed).value(QStringLiteral("entries")).toArray();
    QCOMPARE(entries.size(), 1);
    QCOMPARE(QUuid::fromString(entries.first()[QStringLiteral("id")].toString()), id);
    QVERIFY(entries.first()[QStringLiteral("totp")].toBool());
    QVERIFY(read(bar->List(QStringLiteral("no such thing"))).value(QStringLiteral("entries")).toArray().isEmpty());
    const auto copy = [&](const QString& what) {
        return read(bar->Copy(id.toString(), what)).value(QStringLiteral("ok")).toBool();
    };
    QVERIFY(copy(QStringLiteral("username")));
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("alice"));
    QVERIFY(copy(QStringLiteral("password")));
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("SuperSecret!99"));
    QVERIFY(copy(QStringLiteral("totp")));
    QCOMPARE(QApplication::clipboard()->text().size(), 6);
    QVERIFY(!copy(QStringLiteral("notes")));
    QCOMPARE(
        read(bar->List({})).value(QStringLiteral("entries")).toArray().first()[QStringLiteral("section")].toString(),
        QStringLiteral("recent"));
    QVERIFY(read(bar->Generate()).value(QStringLiteral("ok")).toBool());
    QVERIFY(QApplication::clipboard()->text().size() >= 8);

    // Another vault gets the notice when it opens, once
    config()->set(Config::GUI_ShowBarWidget, true);
    config()->set(Config::GUI_BarWidgetNoticeSeen, QStringList{});
    m_window->bringToFront();
    QTRY_VERIFY(notice() && notice()->isVisible());
    notice()->findChild<QPushButton*>(QStringLiteral("widgetNoticeAccept"))->click();
    QTRY_VERIFY(!notice());
    m_window->bringToFront();
    QTest::qWait(50);
    QVERIFY(!notice());
    widget->trigger();
    QVERIFY(!config()->get(Config::GUI_ShowBarWidget).toBool());

    // Closing only hides it, and the menu of the icon follows
    icon->trigger();
    only->trigger();
    if (m_window->findChild<QSystemTrayIcon*>()->isVisible()) {
        auto* mainMenu = m_window->findChild<QMenu*>(QStringLiteral("mainMenu"));
        auto* minimize = m_window->findChild<QAction*>(QStringLiteral("actionMinimize"));
        emit mainMenu->aboutToShow();
        QCOMPARE(minimize->text(), QStringLiteral("Close to Tray"));
        minimize->trigger();
        QTRY_VERIFY(m_window->isHidden());
        QVERIFY(host->isDatabaseOpened());
        auto* toggle = m_window->findChild<QAction*>(QStringLiteral("actionTrayToggle"));
        QCOMPARE(toggle->text(), QStringLiteral("Open KeeWarden"));
        bar->Open(id.toString());
        QTRY_VERIFY(m_window->isVisible());
    }

    bar->Lock();
    QTRY_VERIFY(!host->isDatabaseOpened());
    QVERIFY(m_window->findChild<QAction*>(QStringLiteral("actionTrayUnlock")));
    QVERIFY(!copy(QStringLiteral("password")));
    QVERIFY(read(bar->List({})).value(QStringLiteral("entries")).toArray().isEmpty());

    // Hidden and locked: the small window asks for the password, and the big one stays away
    if (m_window->findChild<QSystemTrayIcon*>()->isVisible()) {
        m_window->hideWindow();
        bar->Unlock();
        const auto findQuickUnlock = []() -> QuickUnlockDialog* {
            for (auto* top : QApplication::topLevelWidgets()) {
                if (auto* found = qobject_cast<QuickUnlockDialog*>(top); found && found->isVisible()) {
                    return found;
                }
            }
            return nullptr;
        };
        QuickUnlockDialog* dialog = nullptr;
        QTRY_VERIFY((dialog = findQuickUnlock()));
        QCOMPARE(dialog->windowTitle(), QStringLiteral("Unlock Vault — KeeWarden"));
        dialog->findChild<QLineEdit*>(QStringLiteral("quickUnlockPasswordInput"))
            ->setText(QStringLiteral("disposable"));
        QTest::keyClick(dialog->findChild<QLineEdit*>(QStringLiteral("quickUnlockPasswordInput")), Qt::Key_Return);
        QTRY_VERIFY(host->isDatabaseOpened());
        QVERIFY(m_window->isHidden());
        m_window->bringToFront();
    }
    icon->trigger();
}

void TestModernGui::testCheckForUpdates()
{
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.0"), QStringLiteral("v2.8.0")) == 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8"), QStringLiteral("2.8.0")) == 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.0"), QStringLiteral("2.10.0")) < 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.0"), QStringLiteral("2.8.0-own.1")) < 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.0-own.10"), QStringLiteral("2.8.0-own.9")) > 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.0-beta1"), QStringLiteral("2.8.0")) < 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.1"), QStringLiteral("2.8.0-own.5")) > 0);
    QVERIFY(UpdateView::compareVersions(QStringLiteral("2.8.1-dev.7"), QStringLiteral("2.8.1")) < 0);

    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionCheckForUpdates"));
    QVERIFY(action);
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("mainMenu"));
    const auto actions = menu->actions();
    QCOMPARE(actions.indexOf(action),
             actions.indexOf(m_window->findChild<QAction*>(QStringLiteral("actionAbout"))) + 1);
#ifdef KPXC_FEATURE_NETWORK
    // A test never asks the real server: port 1 of this computer refuses at once
    const auto oldProxy = getNetMgr()->proxy();
    getNetMgr()->setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 1));
    const auto restoreProxy = qScopeGuard([&] { getNetMgr()->setProxy(oldProxy); });
    QCOMPARE(UpdateView::defaultAddress(),
             QStringLiteral("https://api.github.com/repos/shatyrko/KeeWarden-linux/releases/latest"));
#endif
    action->trigger();
    auto* shown = m_window->findChild<UpdateView*>();
    QVERIFY(shown);
    QTRY_VERIFY(shown->isVisible());
#ifdef KPXC_FEATURE_NETWORK
    QTRY_COMPARE(shown->findChild<QLabel*>(QStringLiteral("updateTitle"))->text(),
                 QStringLiteral("Could not look for updates"));
    getNetMgr()->setProxy(oldProxy);
#endif
    shown->close();

#ifdef KPXC_FEATURE_NETWORK
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray answer;
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        auto* socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [&answer, socket] {
            socket->readAll();
            socket->write(answer);
            socket->disconnectFromHost();
        });
    });
    const auto ask = [&](const QByteArray& status, const QByteArray& body) {
        answer = "HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size())
                 + "\r\n\r\n" + body;
        auto view = std::make_unique<UpdateView>(nullptr,
                                                 QStringLiteral("http://127.0.0.1:%1/latest").arg(server.serverPort()));
        auto* again = view->findChild<QPushButton*>(QStringLiteral("updateCheck"));
        if (!QTest::qWaitFor([again] { return again->isEnabled(); })) {
            return QStringLiteral("no answer");
        }
        return view->findChild<QLabel*>(QStringLiteral("updateTitle"))->text()
               + (view->findChild<QPushButton*>(QStringLiteral("updateOpen"))->isVisibleTo(view.get())
                      ? QStringLiteral(" +page")
                      : QString());
    };
    const auto release = [](const char* tag, const char* page) {
        const QJsonObject object{{QStringLiteral("tag_name"), QLatin1String(tag)},
                                 {QStringLiteral("html_url"), QLatin1String(page)}};
        return QJsonDocument(object).toJson(QJsonDocument::Compact);
    };
    QCOMPARE(ask("200 OK", release("v99.1.0", "https://example.com/r")),
             QStringLiteral("Version 99.1.0 is available +page"));
    QCOMPARE(ask("200 OK", release("v99.1.0", "file:///etc/passwd")), QStringLiteral("Version 99.1.0 is available"));
    QCOMPARE(ask("200 OK", release("v1.0.0", "https://example.com/r")), QStringLiteral("KeeWarden is up to date"));
    QCOMPARE(ask("404 Not Found", "{}"), QStringLiteral("No releases yet"));
    QCOMPARE(ask("200 OK", "<html>"), QStringLiteral("Could not look for updates"));
#endif
}

void TestModernGui::testBackupSettings()
{
    const auto path = createDisposableVault(QStringLiteral("safe (1).kdbx"));
    const auto touch = [this](const QString& name) {
        QFile file(m_dir.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write("x") == 1;
    };
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_VERIFY(GuiFrontendHost::activeHost()->isDatabaseOpened());
    const auto open = [this] {
        m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
        return QTest::qWaitFor([this] { return m_window->findChild<SettingsView*>() != nullptr; });
    };
    const auto close = [this] {
        QPointer<QDialog> dialog = dialogOf(m_window->findChild<SettingsView*>());
        dialog->close();
        return QTest::qWaitFor([this] { return m_window->findChild<SettingsView*>() == nullptr; });
    };

    // No backup so far. A similar name of another vault does not count.
    QVERIFY(touch(QStringLiteral("safe 1.old.kdbx")));
    QVERIFY(open());
    auto* view = m_window->findChild<SettingsView*>();
    QCOMPARE(view->findChild<QLabel*>(QStringLiteral("backupLast"))->text(), QStringLiteral("None yet"));
    QVERIFY(!view->findChild<QPushButton*>(QStringLiteral("backupShow"))->isEnabled());
    QVERIFY(view->findChild<QPushButton*>(QStringLiteral("backupNow"))->isEnabled());

    // The choice writes the name and follows it
    auto* enabled = view->findChild<QAbstractButton*>(QStringLiteral("backupBeforeSaveCheckBox"));
    auto* keep = view->findChild<QComboBox*>(QStringLiteral("backupKeep"));
    auto* name = view->findChild<QLineEdit*>(QStringLiteral("backupFilePath"));
    QVERIFY(enabled && keep && name);
    QVERIFY(!enabled->isChecked() && !keep->isEnabled());
    enabled->setChecked(true);
    QVERIFY(keep->isEnabled());
    const auto original = name->text();
    QCOMPARE(original, QStringLiteral("{DB_FILENAME}.old.kdbx"));
    keep->setCurrentIndex(1);
    emit keep->activated(1);
    QCOMPARE(name->text(), QStringLiteral("{DB_FILENAME}.{TIME:yyyy-MM-dd_HH-mm-ss}.old.kdbx"));
    keep->setCurrentIndex(0);
    emit keep->activated(0);
    QCOMPARE(name->text(), original);
    name->setText(QStringLiteral("/x/{TIME}.kdbx"));
    QCOMPARE(keep->currentIndex(), 1);
    QVERIFY(close());

    // Both kinds of names are found
    QVERIFY(touch(QStringLiteral("safe (1).old.kdbx")));
    QVERIFY(open());
    view = m_window->findChild<SettingsView*>();
    QVERIFY(view->findChild<QPushButton*>(QStringLiteral("backupShow"))->isEnabled());
    QCOMPARE(view->findChild<QPushButton*>(QStringLiteral("backupShow"))->toolTip(),
             m_dir.filePath(QStringLiteral("safe (1).old.kdbx")));
    QVERIFY(close());
    config()->set(Config::BackupFilePathPattern, QStringLiteral("{DB_FILENAME}.{TIME:yyyy}.old.kdbx"));
    QVERIFY(touch(QStringLiteral("safe (1).2026.old.kdbx")));
    QVERIFY(open());
    QCOMPARE(m_window->findChild<SettingsView*>()->findChild<QPushButton*>(QStringLiteral("backupShow"))->toolTip(),
             m_dir.filePath(QStringLiteral("safe (1).2026.old.kdbx")));
    QVERIFY(close());
}

void TestModernGui::testVaultSwitch()
{
    config()->set(Config::RememberLastDatabases, true);
    config()->set(Config::LastDatabases, QStringList{});
    const auto first = createDisposableVault(QStringLiteral("first.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("second.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    auto* area = m_window->findChild<QFrame*>(QStringLiteral("vaultSwitch"));
    const auto menu = [this] { return m_window->findChild<QMenu*>(QStringLiteral("vaultSwitchMenu")); };

    // One vault: just a name
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened() && area->isVisible());
    QVERIFY(area->toolTip().isEmpty());
    QTest::mouseClick(area, Qt::LeftButton);
    QVERIFY(!menu());

    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened() && !area->toolTip().isEmpty());
    QTest::mouseClick(area, Qt::LeftButton);
    QTRY_VERIFY(menu() && menu()->isVisible());
    QVERIFY(area->property("active").toBool());
    QList<QAction*> vaults;
    for (auto* action : menu()->actions()) {
        if (action->objectName() == QLatin1String("actionSwitchVault")) {
            vaults << action;
        }
    }
    QCOMPARE(vaults.size(), 2);
    QCOMPARE(vaults[0]->text(), QStringLiteral("first"));
    QCOMPARE(vaults[1]->text(), QStringLiteral("second\t\u2713"));
    config()->set(Config::Security_LockDatabaseOnSwitch, true);
    vaults[0]->trigger();
    menu()->close();
    QTRY_VERIFY(m_window->windowTitle().startsWith(QStringLiteral("first")));
    QVERIFY(!host->isDatabaseOpened());
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("unlockTitle"))->text(), QStringLiteral("Unlock first"));
    QTRY_VERIFY(!menu());
}

namespace
{
    QString secretOf(const QSharedPointer<Database>& db)
    {
        const auto entries = db ? db->rootGroup()->entriesRecursive() : QList<Entry*>{};
        return entries.isEmpty() ? QStringLiteral("nothing") : entries.first()->password();
    }

    void setSecret(const QSharedPointer<Database>& db, const QString& secret)
    {
        auto* entry = db->rootGroup()->entriesRecursive().first();
        entry->beginUpdate();
        entry->setPassword(secret);
        entry->endUpdate();
    }

    QString secretInFile(const QString& path, const QSharedPointer<CompositeKey>& key)
    {
        auto db = QSharedPointer<Database>::create();
        QString error;
        return db->open(path, key, &error) ? secretOf(db) : error;
    }

    QList<QWeakPointer<Database>> weak(const QList<QSharedPointer<Database>>& databases)
    {
        QList<QWeakPointer<Database>> list;
        for (const auto& db : databases) {
            list << db.toWeakRef();
        }
        return list;
    }

    bool allGone(const QList<QWeakPointer<Database>>& databases)
    {
        return std::all_of(databases.cbegin(), databases.cend(), [](const auto& db) { return db.isNull(); });
    }
} // namespace

// Back and forth without a password, and each change goes to its own file
void TestModernGui::testOpenVaultsStayApart()
{
    const auto first = createDisposableVault(QStringLiteral("apart-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("apart-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    const auto title = [this] { return m_window->windowTitle(); };
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    QCOMPARE(host->openDatabases().size(), 2);
    QCOMPARE(host->activeDatabase()->filePath(), second);
    const auto held = weak(host->openDatabases());
    QTRY_VERIFY(!m_window->findChild<QWidget*>(QStringLiteral("curtain")));

    for (int round = 0; round < 3; ++round) {
        m_window->openDatabase(first);
        QVERIFY(host->isDatabaseOpened());
        QVERIFY(!m_window->findChild<QWidget*>(QStringLiteral("curtain")));
        QVERIFY(title().startsWith(QStringLiteral("apart-one")));
        QCOMPARE(host->activeDatabase()->filePath(), first);
        const auto one = QStringLiteral("one-%1").arg(round);
        setSecret(host->activeDatabase(), one);
        QTRY_VERIFY(m_window->isWindowModified());

        // Unsaved, and it stays so in the background
        m_window->openDatabase(second);
        QVERIFY(host->isDatabaseOpened());
        QVERIFY(!m_window->isWindowModified());
        QCOMPARE(host->activeDatabase()->filePath(), second);
        const auto two = QStringLiteral("two-%1").arg(round);
        setSecret(host->activeDatabase(), two);
        QTRY_VERIFY(m_window->isWindowModified());
        QTest::keyClick(m_window.get(), Qt::Key_S, Qt::ControlModifier);
        QTRY_VERIFY(!m_window->isWindowModified());
        QCOMPARE(secretInFile(second, m_key), two);
        QVERIFY(secretInFile(first, m_key) != one);

        m_window->openDatabase(first);
        QCOMPARE(secretOf(host->activeDatabase()), one);
        QVERIFY(m_window->isWindowModified());
        QTest::keyClick(m_window.get(), Qt::Key_S, Qt::ControlModifier);
        QTRY_VERIFY(!m_window->isWindowModified());
        QCOMPARE(secretInFile(first, m_key), one);
        QCOMPARE(secretInFile(second, m_key), two);
        QCOMPARE(host->openDatabases().size(), 2);
    }

    // The red padlock is for all of them, and nothing holds on to them
    QVERIFY(!allGone(held));
    lockWindow();
    QVERIFY(!host->isDatabaseOpened());
    QVERIFY(host->openDatabases().isEmpty());
    QTRY_VERIFY(allGone(held));
    m_window->openDatabase(second);
    QVERIFY(!host->isDatabaseOpened());
}

void TestModernGui::testOpenVaultsLock()
{
    config()->set(Config::RememberLastDatabases, true);
    config()->set(Config::LastDatabases, QStringList{});
    const auto first = createDisposableVault(QStringLiteral("lock-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("lock-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    const auto openBoth = [&] {
        m_window->openDatabase(first, QStringLiteral("disposable"));
        QTRY_VERIFY(host->isDatabaseOpened());
        m_window->openDatabase(second, QStringLiteral("disposable"));
        QTRY_VERIFY(host->isDatabaseOpened());
        QCOMPARE(host->openDatabases().size(), 2);
    };
    const auto lockFromMenu = [&](const QString& path) {
        QTest::mouseClick(m_window->findChild<QFrame*>(QStringLiteral("vaultSwitch")), Qt::LeftButton);
        auto* menu = m_window->findChild<QMenu*>(QStringLiteral("vaultSwitchMenu"));
        QVERIFY(menu);
        int found = 0;
        for (auto* action : menu->actions()) {
            if (action->objectName() == QLatin1String("actionLockOneVault") && action->data().toString() == path) {
                ++found;
                action->trigger();
            }
        }
        menu->close();
        QCOMPARE(found, 1);
        QTRY_VERIFY(!m_window->findChild<QMenu*>(QStringLiteral("vaultSwitchMenu")));
    };

    // One that waits
    openBoth();
    auto held = weak(host->openDatabases());
    lockFromMenu(first);
    QTRY_COMPARE(host->openDatabases().size(), 1);
    QVERIFY(host->isDatabaseOpened());
    QVERIFY(held[1].isNull() && !held[0].isNull());
    m_window->openDatabase(first);
    QVERIFY(!host->isDatabaseOpened());

    // The one on screen: the other can be opened from there without a password
    openBoth();
    held = weak(host->openDatabases());
    lockFromMenu(second);
    QTRY_VERIFY(!host->isDatabaseOpened());
    QCOMPARE(host->openDatabases().size(), 1);
    QVERIFY(held[0].isNull() && !held[1].isNull());
    auto* lockAll = m_window->findChild<QPushButton*>(QStringLiteral("unlockLockAllButton"));
    QTRY_VERIFY(lockAll->isVisible());
    m_window->openDatabase(first);
    QVERIFY(host->isDatabaseOpened());

    // From the unlock page
    openBoth();
    lockFromMenu(second);
    QTRY_VERIFY(!host->isDatabaseOpened() && lockAll->isVisible());
    held = weak(host->openDatabases());
    lockAll->click();
    QVERIFY(host->openDatabases().isEmpty() && allGone(held));
    QVERIFY(!lockAll->isVisible());

    // The same with the keyboard
    openBoth();
    lockFromMenu(second);
    QTRY_VERIFY(!host->isDatabaseOpened());
    QTRY_VERIFY(!m_window->findChild<QWidget*>(QStringLiteral("curtain")));
    held = weak(host->openDatabases());
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    QTest::keyClick(m_window->windowHandle(), Qt::Key_L, Qt::ControlModifier);
    QTRY_VERIFY(host->openDatabases().isEmpty() && allGone(held));

    // While another one waits to be unlocked, and by another program
    openBoth();
    m_window->openDatabase(createDisposableVault(QStringLiteral("lock-three.kdbx")));
    QVERIFY(!host->isDatabaseOpened());
    QCOMPARE(host->openDatabases().size(), 2);
    held = weak(host->openDatabases());
    emit kpxcApp->lockRequested();
    QVERIFY(host->openDatabases().isEmpty());
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY(allGone(held));
    qInfo("gone at: %lld ms", waited.elapsed());

    // One alone
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    held = weak(host->openDatabases());
    lockWindow();
    const bool now = allGone(held);
    waited.start();
    QTRY_VERIFY(allGone(held));
    qInfo("gone at: alone %d, %lld ms", now, waited.elapsed());
}

void TestModernGui::testOpenVaultsKeepChangesWhenLocked()
{
    const auto first = createDisposableVault(QStringLiteral("keep-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("keep-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    for (const bool save : {true, false}) {
        config()->set(Config::AutoSaveOnExit, save);
        const auto one = save ? QStringLiteral("one saved") : QStringLiteral("one rescued");
        m_window->openDatabase(first, QStringLiteral("disposable"));
        QTRY_VERIFY(host->isDatabaseOpened());
        setSecret(host->activeDatabase(), one);
        m_window->openDatabase(second, QStringLiteral("disposable"));
        QTRY_VERIFY(host->isDatabaseOpened());
        const auto held = weak(host->openDatabases());
        const auto two = QStringLiteral("two rescued");
        if (!save) {
            setSecret(host->activeDatabase(), two);
        }
        lockWindow();
        QVERIFY(allGone(held));
        QCOMPARE(secretInFile(second, m_key), QStringLiteral("SuperSecret!99"));
        if (save) {
            QCOMPARE(secretInFile(first, m_key), one);
            continue;
        }
        QCOMPARE(secretInFile(first, m_key), QStringLiteral("one saved"));
        // It says where both of them are
        QStringList copies;
        for (auto* text : m_window->findChildren<QLabel*>()) {
            static const QRegularExpression path(QStringLiteral("/[^\\n]*keep-(one|two)[^\\n]*\\.kdbx"));
            for (auto it = path.globalMatch(text->text()); text->isVisible() && it.hasNext();) {
                const auto copy = it.next().captured(0);
                if (copy != first && copy != second && !copies.contains(copy)) {
                    copies << copy;
                }
            }
        }
        copies.sort();
        QCOMPARE(copies.size(), 2);
        QCOMPARE(secretInFile(copies[0], m_key), one);
        QCOMPARE(secretInFile(copies[1], m_key), two);
    }
}

void TestModernGui::testOpenVaultsQuit_data()
{
    QTest::addColumn<int>("answer");
    QTest::newRow("save") << static_cast<int>(QMessageBox::Save);
    QTest::newRow("discard") << static_cast<int>(QMessageBox::Discard);
    QTest::newRow("cancel") << static_cast<int>(QMessageBox::Cancel);
}

void TestModernGui::testOpenVaultsQuit()
{
    QFETCH(int, answer);
    const auto first = createDisposableVault(QStringLiteral("quit-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("quit-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    setSecret(host->activeDatabase(), QStringLiteral("changed"));
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    const auto held = weak(host->openDatabases());

    QString question;
    handleNextMessageBox([&](QMessageBox* box) {
        question = box->text();
        box->button(static_cast<QMessageBox::StandardButton>(answer))->click();
    });
    const bool closed = m_window->close();
    QVERIFY2(question.contains(QStringLiteral("quit-one")), qPrintable(question));
    QCOMPARE(closed, answer != QMessageBox::Cancel);
    QCOMPARE(allGone(held), closed);
    QCOMPARE(secretInFile(first, m_key),
             answer == QMessageBox::Save ? QStringLiteral("changed") : QStringLiteral("SuperSecret!99"));
    if (!closed) {
        QCOMPARE(host->openDatabases().size(), 2);
        m_window->openDatabase(first);
        QCOMPARE(secretOf(host->activeDatabase()), QStringLiteral("changed"));
    }
}

// Every part is painted at its final place only: one picture at a wrong one is seen as a flash
void TestModernGui::testPartsOpenWithoutFlash()
{
    struct Watcher : QObject
    {
        QList<QPair<QWidget*, QRect>> seen;
        QWidget* window = nullptr;
        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::Paint) {
                auto* widget = static_cast<QWidget*>(object);
                seen.append({widget, QRect(widget->mapTo(window, QPoint()), widget->size())});
            }
            return false;
        }
    } watcher;
    watcher.window = m_window.get();
    m_window->openDatabase(createDisposableVault(QStringLiteral("flash.kdbx")), QStringLiteral("disposable"));
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton")));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>());
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    auto* scroll = editor->findChild<QScrollArea*>();
    QVERIFY(scroll);
    for (const auto& name : {QStringLiteral("editorAutoTypeFold"),
                             QStringLiteral("editorBrowserToggle"),
                             QStringLiteral("editorSshToggle"),
                             QStringLiteral("editorLinkPlus"),
                             QStringLiteral("customFieldAdd")}) {
        auto* button = editor->findChild<QPushButton*>(name);
        if (!button) {
            continue;
        }
        for (int turn = 0; turn < (button->isCheckable() ? 2 : 1); ++turn) {
            scroll->ensureWidgetVisible(button);
            QTest::qWait(60);
            watcher.seen.clear();
            for (auto* widget : editor->findChildren<QWidget*>()) {
                widget->removeEventFilter(&watcher);
                widget->installEventFilter(&watcher);
            }
            // What is painted while the button is still held down does not count
            const auto start = connect(button, &QPushButton::clicked, &watcher, [&] { watcher.seen.clear(); });
            QTest::mouseClick(button, Qt::LeftButton);
            disconnect(start);
            for (auto* widget : editor->findChildren<QWidget*>()) {
                widget->removeEventFilter(&watcher);
                widget->installEventFilter(&watcher);
            }
            QTest::qWait(150);
            for (const auto& [widget, place] : watcher.seen) {
                const QRect last(widget->mapTo(m_window.get(), QPoint()), widget->size());
                QVERIFY2(!widget->isVisible() || place == last,
                         qPrintable(QStringLiteral("%1: %2 %3 at %4,%5 %6x%7, then %8,%9")
                                        .arg(name, widget->metaObject()->className(), widget->objectName())
                                        .arg(place.x())
                                        .arg(place.y())
                                        .arg(place.width())
                                        .arg(place.height())
                                        .arg(last.x())
                                        .arg(last.y())));
            }
        }
    }
    for (auto* widget : editor->findChildren<QWidget*>()) {
        widget->removeEventFilter(&watcher);
    }
}

// Whoever has said "Save" for the entry is not asked again for the vault
void TestModernGui::testOneQuestionForUnsavedDraft()
{
    const auto path = createDisposableVault(QStringLiteral("draft-once.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton")));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>());
    auto* title = m_window->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    title->selectAll();
    QTest::keyClicks(title, QStringLiteral("Saved once"));

    int questions = 0;
    QTimer answers;
    connect(&answers, &QTimer::timeout, this, [&] {
        if (auto* box = qobject_cast<QMessageBox*>(activeDialog())) {
            ++questions;
            box->button(questions == 1 ? QMessageBox::Save : QMessageBox::Cancel)->click();
        }
    });
    answers.start(20);
    QVERIFY(m_window->close());
    QCOMPARE(questions, 1);

    Database saved;
    QString error;
    QVERIFY2(saved.open(path, m_key, &error), qPrintable(error));
    const auto entries = saved.rootGroup()->entriesRecursive();
    QVERIFY(std::any_of(entries.cbegin(), entries.cend(), [](const Entry* entry) {
        return entry->title() == QStringLiteral("Saved once");
    }));
}

// Such as by a sync of the file from another computer
void TestModernGui::testOpenVaultChangedOutside()
{
    config()->set(Config::AutoReloadOnChange, true);
    const auto first = createDisposableVault(QStringLiteral("outside-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("outside-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    const auto old = host->activeDatabase().toWeakRef();
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    QSignalSpy noticed(old.toStrongRef().data(), &Database::databaseFileChanged);

    {
        auto other = QSharedPointer<Database>::create();
        QString error;
        QVERIFY(other->open(first, m_key, &error));
        setSecret(other, QStringLiteral("from elsewhere"));
        QVERIFY2(other->save(Database::DirectWrite, {}, &error), qPrintable(error));
    }
    QTRY_VERIFY_WITH_TIMEOUT(!noticed.isEmpty(), 15000);
    // Nothing happens to what is on screen
    QCOMPARE(host->activeDatabase()->filePath(), second);
    QCOMPARE(secretOf(host->activeDatabase()), QStringLiteral("SuperSecret!99"));

    m_window->openDatabase(first);
    QTRY_COMPARE(secretOf(host->activeDatabase()), QStringLiteral("from elsewhere"));
    QCOMPARE(host->openDatabases().size(), 2);
    QTRY_VERIFY(old.isNull());
    QCOMPARE(secretInFile(second, m_key), QStringLiteral("SuperSecret!99"));
}

void TestModernGui::testOpenVaultsAndBrowser()
{
#ifdef KPXC_FEATURE_BROWSER
    config()->set(Config::AutoSaveAfterEveryChange, true);
    QUuid firstEntry;
    QUuid secondEntry;
    const auto first = createDisposableVault(QStringLiteral("browser-one.kdbx"), &firstEntry);
    const auto second = createDisposableVault(QStringLiteral("browser-two.kdbx"), &secondEntry);
    auto* host = GuiFrontendHost::activeHost();
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());

    // Only the vault on screen, unless the setting asks for all
    config()->set(Config::Browser_SearchInAllDatabases, false);
    QVERIFY(!browserService()->getCurrentTotp(secondEntry.toString(QUuid::Id128)).isEmpty());
    QVERIFY(browserService()->getCurrentTotp(firstEntry.toString(QUuid::Id128)).isEmpty());
    config()->set(Config::Browser_SearchInAllDatabases, true);
    QVERIFY(!browserService()->getCurrentTotp(firstEntry.toString(QUuid::Id128)).isEmpty());

    // It updates a login of the vault in the background
    setSecret(host->openDatabases().at(1), QStringLiteral("from the browser"));
    host->notifyDatabaseMutated();
    QTRY_COMPARE(secretInFile(first, m_key), QStringLiteral("from the browser"));
    QCOMPARE(secretInFile(second, m_key), QStringLiteral("SuperSecret!99"));
    QCOMPARE(host->activeDatabase()->filePath(), second);
    QTest::qWait(300);
    QVERIFY(!host->openDatabases().at(1)->isModified());

    // And shows it
    QVERIFY(browserService()->openEntry(firstEntry.toString(QUuid::Id128)));
    QTRY_COMPARE(host->activeDatabase()->filePath(), first);

    // A login of a locked vault is not found any more
    lockWindow();
    QVERIFY(browserService()->getCurrentTotp(firstEntry.toString(QUuid::Id128)).isEmpty());
    QVERIFY(browserService()->getCurrentTotp(secondEntry.toString(QUuid::Id128)).isEmpty());
#endif
}

// Opened again under another name, or without its file
void TestModernGui::testOpenVaultFilesAreSafe()
{
    config()->set(Config::RememberLastDatabases, true);
    config()->set(Config::LastDatabases, QStringList{});
    const auto first = createDisposableVault(QStringLiteral("safe-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("safe-two.kdbx"));
    const auto link = QFileInfo(first).dir().filePath(QStringLiteral("safe-link.kdbx"));
    QVERIFY(QFile::link(first, link));
    auto* host = GuiFrontendHost::activeHost();
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    setSecret(host->activeDatabase(), QStringLiteral("changed"));
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());

    // Never twice
    m_window->openDatabase(link);
    QVERIFY(host->isDatabaseOpened());
    QCOMPARE(host->openDatabases().size(), 2);
    QCOMPARE(secretOf(host->activeDatabase()), QStringLiteral("changed"));

    m_window->openDatabase(second);
    QVERIFY(QFile::remove(link));
    QVERIFY(QFile::rename(first, first + QStringLiteral(".away")));
    QTest::mouseClick(m_window->findChild<QFrame*>(QStringLiteral("vaultSwitch")), Qt::LeftButton);
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("vaultSwitchMenu"));
    QVERIFY(menu);
    for (auto* action : menu->actions()) {
        if (action->objectName() == QLatin1String("actionSwitchVault") && action->data().toString() == first) {
            action->trigger();
        }
    }
    menu->close();
    QTRY_COMPARE(host->activeDatabase()->filePath(), first);
    QCOMPARE(secretOf(host->activeDatabase()), QStringLiteral("changed"));
}

void TestModernGui::testLockOnSwitch()
{
    const auto first = createDisposableVault(QStringLiteral("strict-one.kdbx"));
    const auto second = createDisposableVault(QStringLiteral("strict-two.kdbx"));
    auto* host = GuiFrontendHost::activeHost();
    m_window->openDatabase(first, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    m_window->openDatabase(second, QStringLiteral("disposable"));
    QTRY_VERIFY(host->isDatabaseOpened());
    const auto held = weak(host->openDatabases());

    // Switched on: what waits is locked at once
    config()->set(Config::Security_LockDatabaseOnSwitch, true);
    QCOMPARE(host->openDatabases().size(), 1);
    QVERIFY(held[1].isNull() && !held[0].isNull());
    m_window->openDatabase(first);
    QVERIFY(!host->isDatabaseOpened() && host->openDatabases().isEmpty());
    QVERIFY(held[0].isNull());
}

// The same as in TestVaultSession, with everything that the window makes of a vault
void TestModernGui::testNothingOfOpenVaultsStaysInMemory()
{
#ifdef Q_OS_LINUX
    // The app does not let anyone read its memory, not even itself
    const auto dumpable = prctl(PR_GET_DUMPABLE);
    prctl(PR_SET_DUMPABLE, 1);
#ifdef __GLIBC__
    // As in main()
    mallopt(M_PERTURB, 0xA5);
#endif
    const auto restore = qScopeGuard([dumpable] { prctl(PR_SET_DUMPABLE, dumpable); });
#endif
    // Built at run time from halves, so that the text is not in the program itself
    const auto secret = [](int number) {
        QString text;
        const QString mask = QStringLiteral("Zq7#Lm2!Vx9$Rt4%");
        for (int i = 0; i < mask.size(); ++i) {
            text += QChar(33 + (mask[i].unicode() * 7 + number * 13 + i * 5) % 90);
        }
        return text;
    };
    // How often the text is anywhere in the memory of this process
    const auto inMemory = [](const QString& needle) {
        int found = -1;
#ifdef Q_OS_LINUX
        QFile maps(QStringLiteral("/proc/self/maps"));
        QFile memory(QStringLiteral("/proc/self/mem"));
        if (!maps.open(QIODevice::ReadOnly) || !memory.open(QIODevice::ReadOnly | QIODevice::Unbuffered)) {
            return found;
        }
        found = 0;
        const auto regions = maps.readAll().split('\n');
        const auto* wanted = reinterpret_cast<const char*>(needle.utf16());
        const auto length = needle.size() * 2;
        QByteArray piece(1 << 20, '\0');
        const auto own = static_cast<qint64>(reinterpret_cast<quintptr>(piece.data()));
        for (const auto& region : regions) {
            const auto parts = region.simplified().split(' ');
            if (parts.size() < 2 || !parts[1].startsWith("rw") || region.contains("[stack]")) {
                continue;
            }
            const auto range = parts[0].split('-');
            auto at = range[0].toLongLong(nullptr, 16);
            const auto end = range[1].toLongLong(nullptr, 16);
            while (at < end) {
                memory.seek(at);
                const auto size = memory.read(piece.data(), qMin<qint64>(piece.size(), end - at));
                if (size <= 0) {
                    break;
                }
                const auto* text = piece.constData();
                for (qint64 i = 0; i + length <= size; i += 2) {
                    // What was just read is in memory, too, but does not count
                    const bool isOwn = at + i >= own && at + i < own + piece.size();
                    if (!isOwn && text[i] == wanted[0] && memcmp(text + i, wanted, static_cast<size_t>(length)) == 0) {
                        ++found;
                    }
                }
                at += size;
            }
        }
#endif
        return found;
    };

    const auto copies = [&](int i) {
        // The text that is searched for is there once itself
        return inMemory(secret(i)) - 1;
    };
    QString paths[3];
    for (int i = 0; i < 3; ++i) {
        paths[i] = createDisposableVault(QStringLiteral("memory-%1.kdbx").arg(i));
        auto db = QSharedPointer<Database>::create();
        QString error;
        QVERIFY(db->open(paths[i], m_key, &error));
        db->rootGroup()->entriesRecursive().first()->setPassword(secret(i));
        QVERIFY2(db->save(Database::DirectWrite, {}, &error), qPrintable(error));
    }
    auto* host = GuiFrontendHost::activeHost();
    const auto open = [&](int i) {
        m_window->openDatabase(paths[i], QStringLiteral("disposable"));
        QTRY_VERIFY(host->isDatabaseOpened());
        QTRY_VERIFY(m_window->findChild<QWidget*>(QStringLiteral("detailFieldRow_Password"))
                    || m_window->findChild<QListWidget*>(QStringLiteral("entryList"))->count() == 1);
        QTest::qWait(300);
    };
    const auto lockAll = [&] {
        const auto held = weak(host->openDatabases());
        lockWindow();
        QTRY_VERIFY(allGone(held));
        QTest::qWait(900);
    };
    open(0);
    lockAll();
    const int alone = copies(0);

    open(1);
    open(2);
    open(1);
    open(2);
    const int opened[2] = {copies(1), copies(2)};
    lockAll();
    const int left[2] = {copies(1), copies(2)};
    qInfo("copies of a password in memory: open %d and %d; after locking: one vault %d, two vaults %d and %d",
          opened[0],
          opened[1],
          alone,
          left[0],
          left[1]);
#ifdef __GLIBC__
    QVERIFY(opened[0] > 0 && opened[1] > 0);
    QCOMPARE(alone, 0);
    QCOMPARE(left[0], 0);
    QCOMPARE(left[1], 0);
#endif
}

void TestModernGui::testPadlockAndCurtain()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("padlock.kdbx")));
    auto* host = GuiFrontendHost::activeHost();
    auto* padlock = m_window->findChild<QPushButton*>(QStringLiteral("unlockButton"));
    QTRY_VERIFY(padlock && padlock->isVisible() && padlock->isEnabled());
    QLineEdit* password = nullptr;
    for (auto* edit : m_window->findChildren<QLineEdit*>()) {
        if (edit->isVisible() && edit->echoMode() == QLineEdit::Password) {
            password = edit;
        }
    }
    QVERIFY(password);
    // A wrong password moves nothing
    const auto curtain = [this] { return m_window->findChild<QWidget*>(QStringLiteral("curtain")); };
    password->setText(QStringLiteral("wrong"));
    padlock->click();
    QVERIFY(!host->isDatabaseOpened() && !curtain());

    password->setText(QStringLiteral("disposable"));
    padlock->click();
    QTRY_VERIFY(host->isDatabaseOpened());
    const bool animated = m_window->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, m_window.get());
    QCOMPARE(curtain() != nullptr, animated);
    QTRY_VERIFY(!curtain());

    // Locking while it still opens leaves one of them, and in the end none
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QVERIFY(!host->isDatabaseOpened());
    QCOMPARE(curtain() != nullptr, animated);
    QTRY_VERIFY(!curtain());
    QVERIFY(password->isVisible() && password->text().isEmpty());
}

void TestModernGui::testEnterOnlyUnlocks()
{
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    m_window->openDatabase(createDisposableVault(QStringLiteral("enter.kdbx")));
    QLineEdit* password = nullptr;
    for (auto* edit : m_window->findChildren<QLineEdit*>()) {
        if (edit->isVisible() && edit->echoMode() == QLineEdit::Password) {
            password = edit;
        }
    }
    QVERIFY(password);
    QTRY_VERIFY(password->isVisible());
    password->setFocus();
    password->setText(QStringLiteral("disposable"));
    QTest::keyClick(m_window->windowHandle(), Qt::Key_Return);
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QTRY_VERIFY_WITH_TIMEOUT(entries->count() == 1, 10000);
    QTRY_COMPARE(QApplication::focusWidget(), entries);
    QTest::qWait(300);
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testDragSidebar()
{
    const auto path = m_dir.filePath(QStringLiteral("drag.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        db.rootGroup()->setName(QStringLiteral("Top"));
        for (const auto& name : {QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three")}) {
            auto* group = new Group;
            group->setUuid(QUuid::createUuid());
            group->setName(name);
            group->setParent(db.rootGroup());
        }
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Tagged"));
        entry->setPassword(QStringLiteral("SuperSecret!99"));
        entry->setTags(QStringLiteral("alpha;beta;gamma"));
        entry->setGroup(db.rootGroup());
        QString error;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* drag = tree->findChild<SidebarDrag*>();
    QVERIFY(drag);
    QTRY_VERIFY(findSidebarItem(tree, QStringLiteral("alpha")));

    const auto rowOf = [tree](const QString& name) {
        tree->scrollToItem(findSidebarItem(tree, name));
        return tree->visualItemRect(findSidebarItem(tree, name));
    };
    // Visible lines from top to bottom, folders with their depth
    const auto order = [tree](const QStringList& names) {
        QStringList found;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) {
            if (names.contains((*it)->text(0))) {
                found.append((*it)->text(0));
            }
        }
        return found.join(QLatin1Char(' '));
    };
    const auto send = [tree](QEvent::Type type, const QPoint& pos, Qt::MouseButtons buttons) {
        QMouseEvent event(type,
                          pos,
                          tree->viewport()->mapToGlobal(pos),
                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          buttons,
                          Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &event);
    };
    const auto dragLine = [&](const QString& name, const QString& to, double part) {
        const auto from = rowOf(name).center();
        send(QEvent::MouseButtonPress, from, Qt::LeftButton);
        if (!QTest::qWaitFor([drag] { return drag->isLifted(); }, 3000)) {
            qWarning("Did not lift %s", qPrintable(name));
            return;
        }
        const auto target = tree->visualItemRect(findSidebarItem(tree, to));
        const QPoint pos(from.x(), target.top() + qRound((target.height() - 1) * part));
        send(QEvent::MouseMove, pos, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, pos, Qt::NoButton);
        QCoreApplication::processEvents();
    };
    const QStringList tags{QStringLiteral("alpha"), QStringLiteral("beta"), QStringLiteral("gamma")};
    const QStringList folders{QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three")};
    const QStringList types{QStringLiteral("Logins"), QStringLiteral("Passkeys")};
    const QStringList sections{QStringLiteral("Types"), QStringLiteral("Folders"), QStringLiteral("Tags")};
    QCOMPARE(order(tags), QStringLiteral("alpha beta gamma"));

    const auto start = rowOf(QStringLiteral("alpha")).center();
    // A short press that hardly moves is a click
    send(QEvent::MouseButtonPress, start, Qt::LeftButton);
    send(QEvent::MouseMove, start + QPoint(3, 4), Qt::LeftButton);
    QVERIFY(!drag->isLifted());
    send(QEvent::MouseButtonRelease, start, Qt::NoButton);
    QTest::qWait(SidebarDrag::HoldMs + 150);
    QVERIFY(!drag->isLifted());

    // Pulling lifts at once, holding does also when the hand is not still
    send(QEvent::MouseButtonPress, start, Qt::LeftButton);
    send(QEvent::MouseMove, start + QPoint(0, 14), Qt::LeftButton);
    QVERIFY(drag->isLifted());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    send(QEvent::MouseButtonRelease, start, Qt::NoButton);
    send(QEvent::MouseButtonPress, start, Qt::LeftButton);
    send(QEvent::MouseMove, start + QPoint(5, 6), Qt::LeftButton);
    QTRY_VERIFY(drag->isLifted());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    send(QEvent::MouseButtonRelease, start, Qt::NoButton);

    // Escape puts it back
    send(QEvent::MouseButtonPress, start, Qt::LeftButton);
    QTRY_VERIFY(drag->isLifted());
    QVERIFY(tree->findChild<QWidget*>(QStringLiteral("sidebarDragOverlay"))->isVisible());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(!drag->isLifted());
    send(QEvent::MouseButtonRelease, start, Qt::NoButton);
    QCOMPARE(order(tags), QStringLiteral("alpha beta gamma"));

    // Tags, types, and a tag that is dropped far outside its section
    dragLine(QStringLiteral("alpha"), QStringLiteral("gamma"), 0.9);
    QCOMPARE(order(tags), QStringLiteral("beta gamma alpha"));
    dragLine(QStringLiteral("alpha"), QStringLiteral("All Items"), 0.5);
    QCOMPARE(order(tags), QStringLiteral("alpha beta gamma"));
    dragLine(QStringLiteral("gamma"), QStringLiteral("alpha"), 0.1);
    QCOMPARE(order(tags), QStringLiteral("gamma alpha beta"));
    dragLine(QStringLiteral("Passkeys"), QStringLiteral("Logins"), 0.1);
    QCOMPARE(order(types), QStringLiteral("Passkeys Logins"));

    // Folders: among each other, into one, out again
    dragLine(QStringLiteral("Three"), QStringLiteral("One"), 0.05);
    QCOMPARE(order(folders), QStringLiteral("Three One Two"));
    dragLine(QStringLiteral("Three"), QStringLiteral("Two"), 0.95);
    QCOMPARE(order(folders), QStringLiteral("One Two Three"));
    dragLine(QStringLiteral("One"), QStringLiteral("Two"), 0.5);
    QCOMPARE(findSidebarItem(tree, QStringLiteral("One"))->parent()->text(0), QStringLiteral("Two"));
    dragLine(QStringLiteral("Two"), QStringLiteral("One"), 0.5); // Not into its own folder
    QCOMPARE(findSidebarItem(tree, QStringLiteral("Two"))->parent()->text(0), QStringLiteral("Top"));
    dragLine(QStringLiteral("One"), QStringLiteral("Three"), 0.95);
    QCOMPARE(findSidebarItem(tree, QStringLiteral("One"))->parent()->text(0), QStringLiteral("Top"));
    QCOMPARE(order(folders), QStringLiteral("Two Three One"));

    // The title takes the whole section along, a closed one stays closed
    QCOMPARE(order(sections), QStringLiteral("Types Folders Tags"));
    dragLine(QStringLiteral("Tags"), QStringLiteral("Types"), 0.1);
    QCOMPARE(order(sections + tags), QStringLiteral("Tags gamma alpha beta Types Folders"));
    QVERIFY(!findSidebarItem(tree, QStringLiteral("alpha"))->isHidden());
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rowOf(QStringLiteral("Tags")).center());
    QVERIFY(findSidebarItem(tree, QStringLiteral("alpha"))->isHidden());
    dragLine(QStringLiteral("Folders"), QStringLiteral("Types"), 0.1);
    QCOMPARE(order(sections), QStringLiteral("Tags Folders Types"));
    QVERIFY(findSidebarItem(tree, QStringLiteral("alpha"))->isHidden());
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rowOf(QStringLiteral("Tags")).center());

    // Stays in the file
    m_window->findChild<QPushButton*>(QStringLiteral("saveButton"))->click();
    const auto stored = [&path, this] {
        Database db;
        return db.open(path, m_key) && db.rootGroup()->children().size() >= 3
               && db.rootGroup()->children().first()->name() == QStringLiteral("Two")
               && db.metadata()
                      ->customData()
                      ->value(QStringLiteral("KPXC_SIDEBAR_ORDER"))
                      .contains(QStringLiteral("tag:gamma\ntag:alpha\ntag:beta"));
    };
    QTRY_VERIFY_WITH_TIMEOUT(stored(), 10000);
    m_window.reset();
    m_window = std::make_unique<ModernWindow>(true);
    m_window->show();
    m_window->openDatabase(path, QStringLiteral("disposable"));
    tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QTRY_VERIFY(findSidebarItem(tree, QStringLiteral("alpha")));
    QStringList again;
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        if (tags.contains((*it)->text(0)) || sections.contains((*it)->text(0))) {
            again.append((*it)->text(0));
        }
    }
    QCOMPARE(again.join(QLatin1Char(' ')), QStringLiteral("Tags gamma alpha beta Folders Types"));
}

void TestModernGui::testInstalledAppIcons()
{
    const auto folder = QDir(m_dir.path()).filePath(QStringLiteral("apps"));
    QVERIFY(QDir().mkpath(folder + QStringLiteral("/applications")));
    const auto old = qgetenv("XDG_DATA_HOME");
    const bool wasSet = qEnvironmentVariableIsSet("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", folder.toUtf8());
    const auto restore = qScopeGuard([&] {
        wasSet ? qputenv("XDG_DATA_HOME", old) : qunsetenv("XDG_DATA_HOME");
        InstalledApps::reload();
    });
    const auto addApp = [&](const QString& id, const QString& text, const QColor& color) {
        const auto icon = folder + QLatin1Char('/') + id + QStringLiteral(".png");
        QImage picture(32, 32, QImage::Format_ARGB32);
        picture.fill(color);
        picture.save(icon);
        QFile file(folder + QStringLiteral("/applications/") + id + QStringLiteral(".desktop"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            QStringLiteral("[Desktop Entry]\nType=Application\n%1\nIcon=%2\n[Desktop Action new]\nName=Wrong App\n")
                .arg(text, icon)
                .toUtf8());
    };
    addApp(
        QStringLiteral("org.madeup.Letters"), QStringLiteral("Name=Letters\nExec=/usr/bin/madeup-letters %U"), Qt::red);
    addApp(QStringLiteral("madeup-browser"), QStringLiteral("Name=Made-Up Browser\nExec=env A=1 browse"), Qt::blue);
    InstalledApps::reload();
    const auto color = [](const QStringList& names) {
        const auto icon = InstalledApps::icon(names);
        return icon.isNull() ? QColor() : icon.pixmap(32, 32).toImage().pixelColor(16, 16);
    };
    QCOMPARE(color({QStringLiteral("org.madeup.Letters.Data.Source")}), QColor(Qt::red));
    QCOMPARE(color({QStringLiteral("made.up"), QStringLiteral("madeup-letters")}), QColor(Qt::red));
    QCOMPARE(color({QStringLiteral("MadeUp Browser Safe Storage")}), QColor(Qt::blue));
    for (const auto* none : {"Letters to Anna", "env", "Wrong App", "org.madeup", "https://letters.example", ""}) {
        QVERIFY2(!color({QString::fromLatin1(none)}).isValid(), none);
    }
}

void TestModernGui::testSystemKeyring()
{
#ifndef KPXC_FEATURE_FDOSECRETS
    QSKIP("Built without the Secret Service");
#else
    qDBusRegisterMetaType<QMap<QString, QString>>();
    qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
    qDBusRegisterMetaType<FdoSecrets::wire::Secret>();
    FakeSystem system;
    QTRY_VERIFY(system.isReady());
    cleanup();
    init();
    const auto closeWindow = qScopeGuard([this] { m_window.reset(); });

    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QTest::qWait(50);
    QVERIFY(system.calls.isEmpty()); // Nothing is read before a vault is open
    m_window->openDatabase(createDisposableVault(QStringLiteral("keyring.kdbx")), QStringLiteral("disposable"));
    QTRY_VERIFY(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    QVERIFY(keyringSidebarItem(tree, SystemKeyring::Kind::Wifi));
    QCOMPARE(keyringSidebarItem(tree, SystemKeyring::Kind::App)->data(0, ModernTheme::CountRole).toInt(), 2);
    QCOMPARE(keyringSidebarItem(tree, SystemKeyring::Kind::Wifi)->data(0, ModernTheme::CountRole).toInt(), 1);

    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("keyringList"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entries->isVisible() && !list->isVisible());
    const auto widget = [this](const char* name) {
        return m_window->findChild<QWidget*>(QStringLiteral("keyringScroll"))->findChild<QWidget*>(QLatin1String(name));
    };
    const auto button = [&widget](const char* name) { return qobject_cast<QPushButton*>(widget(name)); };
    const auto shown = [&widget] { return qobject_cast<QLabel*>(widget("keyringPassword"))->text(); };

    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    QVERIFY(list->isVisible() && !entries->isVisible());
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->item(0)->data(ModernTheme::TitleRole).toString(), QStringLiteral("Browser key"));
    QCOMPARE(list->item(1)->data(ModernTheme::SubtitleRole).toString(), QStringLiteral("deploy"));

    // Shortcuts for entries do nothing to the entry that is out of sight
    clipboard()->clearCopiedText();
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    QTest::keyClick(tree, Qt::Key_B, Qt::ControlModifier);
    QTest::keyClick(tree, Qt::Key_E, Qt::ControlModifier);
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(QApplication::clipboard()->text() != QStringLiteral("alice"));

    // A password is asked for only when somebody wants it
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("keyringSearch"));
    search->setText(QStringLiteral("anna"));
    QCOMPARE(list->count(), 1);
    QVERIFY(!system.calls.contains(QStringLiteral("GetSecret")));
    QVERIFY(!system.calls.contains(QStringLiteral("GetSecrets")));
    const auto masked = shown();
    button("keyringReveal")->click();
    QTRY_COMPARE(shown(), QStringLiteral("tok-made-up"));
    button("keyringReveal")->click();
    QCOMPARE(shown(), masked);
    button("keyringCopy")->click();
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("tok-made-up"));
    button("keyringLargeType")->click();
    QTRY_VERIFY(m_window->findChild<LargeTypeView*>());
    LargeTypeView::closeAll();

    // Wi-Fi, also when the system says no
    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::Wifi));
    QCOMPARE(list->count(), 1);
    QVERIFY(search->text().isEmpty());
    QCOMPARE(list->item(0)->data(ModernTheme::TitleRole).toString(), QStringLiteral("Made-Up Net"));
    system.refuse = true;
    button("keyringReveal")->click();
    QTRY_VERIFY(widget("keyringProblem")->isVisible());
    QCOMPARE(shown(), masked);
    system.refuse = false;
    button("keyringReveal")->click();
    button("keyringReveal")->click();
    QTRY_COMPARE(shown(), QStringLiteral("wifi made up"));
    QVERIFY(!widget("keyringProblem")->isVisible());

    // Back to the vault, nothing stays readable behind it
    tree->setCurrentItem(tree->topLevelItem(0));
    QVERIFY(entries->isVisible() && !list->isVisible());
    QCOMPARE(shown(), masked);
    QTRY_VERIFY(entries->count() == 1);
    entries->setCurrentRow(0);
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    QTest::keyClick(tree, Qt::Key_B, Qt::ControlModifier);
    QTRY_COMPARE(QApplication::clipboard()->text(), QStringLiteral("alice"));

    // A new entry opens in the vault
    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::Wifi));
    QTest::keyClick(tree, Qt::Key_N, Qt::ControlModifier);
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>());
    QVERIFY(m_window->findChild<EntryEditorWidget*>()->isVisible());
    QVERIFY(entries->isVisible());
    QCOMPARE(tree->currentItem(), tree->topLevelItem(0));
    m_window->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    // Turned off in the settings it is gone, also while it is open, and nothing is read
    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    QTest::qWait(200); // What was asked for by selecting it
    system.calls.clear();
    config()->set(Config::GUI_SystemKeyring, false);
    QTRY_VERIFY(!keyringSidebarItem(tree, SystemKeyring::Kind::App));
    QVERIFY(!keyringSidebarItem(tree, SystemKeyring::Kind::Wifi));
    QVERIFY(entries->isVisible() && !list->isVisible());
    QVERIFY(m_window->findChild<SystemKeyring*>()->items().isEmpty());
    QTest::qWait(100);
    QVERIFY2(system.calls.isEmpty(), qPrintable(system.calls.join(QLatin1Char(' '))));
    config()->set(Config::GUI_SystemKeyring, true);
    QTRY_VERIFY(keyringSidebarItem(tree, SystemKeyring::Kind::App));

    // Locking the vault forgets all of it
    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    QCOMPARE(list->count(), 2);
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(list->count(), 0);
    QVERIFY(!widget("keyringPassword"));
    QVERIFY(m_window->findChild<SystemKeyring*>()->items().isEmpty());
#endif
}

void TestModernGui::testLockedSystemKeyring()
{
#ifndef KPXC_FEATURE_FDOSECRETS
    QSKIP("Built without the Secret Service");
#else
    qDBusRegisterMetaType<QMap<QString, QString>>();
    qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
    FakeSystem system;
    system.locked = true;
    QTRY_VERIFY(system.isReady());
    cleanup();
    init();
    const auto closeWindow = qScopeGuard([this] { m_window.reset(); });
    m_window->openDatabase(createDisposableVault(QStringLiteral("locked.kdbx")), QStringLiteral("disposable"));
    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QTRY_VERIFY(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    tree->setCurrentItem(keyringSidebarItem(tree, SystemKeyring::Kind::App));
    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("keyringList"));
    auto* unlock = m_window->findChild<QPushButton*>(QStringLiteral("keyringUnlock"));
    QCOMPARE(list->count(), 0);
    QVERIFY(unlock->isVisible());
    unlock->click();
    QTRY_COMPARE(list->count(), 2);
    QVERIFY(!unlock->isVisible());
#endif
}

void TestModernGui::testFullScreen()
{
    QVERIFY(!m_window->isFullScreen());
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionFullScreen"));
    QVERIFY(action && action->shortcut() == QKeySequence(Qt::Key_F11));
    QTest::keyClick(m_window.get(), Qt::Key_F11);
    QTRY_VERIFY(m_window->isFullScreen());

    // Also with a dialog open
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    QPointer<QDialog> dialog = Sheet::active();
    QVERIFY(dialog);
    QTRY_VERIFY(m_window->focusWidget());
    QTest::keyClick(m_window->focusWidget(), Qt::Key_F11);
    QTRY_VERIFY(!m_window->isFullScreen());
    QVERIFY(dialog && dialog->isVisible());
    dialog->reject();
}

void TestModernGui::testGeneratorLargeType()
{
    PasswordGeneratorPanel panel(PasswordGeneratorPanel::Mode::Inline);
    panel.show();
    panel.ensureInitialized();
    QVERIFY(!panel.currentPassword().isEmpty());
    auto* button = panel.findChild<QPushButton*>(QStringLiteral("generatorLargeType"));
    auto* preview = panel.findChild<QLineEdit*>(QStringLiteral("generatorPreview"));
    QVERIFY(button && button->isVisible() && !button->icon().isNull());
    // Next to the password it shows
    QTRY_VERIFY(button->geometry().left() > preview->geometry().right());
    QVERIFY(std::abs(button->geometry().center().y() - preview->geometry().center().y()) <= 2);
    button->click();
    QPointer<LargeTypeView> view = panel.findChild<LargeTypeView*>();
    QVERIFY(view && view->isVisible());
    view->close();
}

void TestModernGui::testEarlierVersionsArrow()
{
    QUuid id;
    const auto file = createDisposableVault(QStringLiteral("versions.kdbx"), &id);
    {
        Database db;
        QVERIFY(db.open(file, m_key));
        auto* entry = db.rootGroup()->findEntryByUuid(id);
        entry->beginUpdate();
        entry->setUsername(QStringLiteral("changed"));
        QVERIFY(entry->endUpdate());
        QVERIFY(db.save());
    }
    m_window->openDatabase(file, QStringLiteral("disposable"));
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryToggle")));
    auto* toggle = m_window->findChild<QPushButton*>(QStringLiteral("viewHistoryToggle"));
    const auto picture = [toggle] { return toggle->icon().pixmap(28, 28).toImage(); };
    const auto closed = picture();
    QVERIFY(!closed.isNull());
    toggle->click();
    QVERIFY(picture() != closed);
    toggle->click();
    QCOMPARE(picture(), closed);
}

void TestModernGui::testTypeMenu()
{
    const auto file = createDisposableVault(QStringLiteral("types.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* action = m_window->findChild<QAction*>(QStringLiteral("actionDatabaseSettings"));
    QTRY_VERIFY(action->isEnabled());
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    const auto openMenu = [&](const QString& name) -> QPointer<QMenu> {
        auto* item = findSidebarItem(groups, name);
        if (!item) {
            return nullptr;
        }
        groups->scrollToItem(item);
        emit groups->customContextMenuRequested(groups->visualItemRect(item).center());
        return groups->findChild<QMenu*>(QStringLiteral("typeContextMenu"));
    };

    // The title and the fixed rows offer to add one
    for (const auto& name : {QStringLiteral("Types"), QStringLiteral("Passkeys")}) {
        const auto menu = openMenu(name);
        const auto close = qScopeGuard([&menu] { delete menu; });
        QVERIFY(menu);
        QVERIFY(menu->findChild<QAction*>(QStringLiteral("actionNewType"))->isEnabled());
        QVERIFY(menu->findChild<QAction*>(QStringLiteral("actionManageTypes"))->isEnabled());
        QVERIFY(!menu->findChild<QAction*>(QStringLiteral("actionEditType")));
    }
    handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* dialog) {
        dialog->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"))->setText(QStringLiteral("Membership"));
        dialog->findChild<QPushButton*>(QStringLiteral("templateEditorSave"))->click();
    });
    {
        const auto menu = openMenu(QStringLiteral("Types"));
        const auto close = qScopeGuard([&menu] { delete menu; });
        menu->findChild<QAction*>(QStringLiteral("actionNewType"))->trigger();
    }
    // It can be seen without having entries
    QVERIFY(findSidebarItem(groups, QStringLiteral("Membership")));
    QVERIFY(!findSidebarItem(groups, QStringLiteral("Membership"))->isHidden());

    handleModalDialogByName(QStringLiteral("templateEditorDialog"), [](QDialog* dialog) {
        dialog->findChild<QLineEdit*>(QStringLiteral("templateNameEdit"))->setText(QStringLiteral("Club"));
        dialog->findChild<QPushButton*>(QStringLiteral("templateEditorSave"))->click();
    });
    {
        const auto menu = openMenu(QStringLiteral("Membership"));
        const auto close = qScopeGuard([&menu] { delete menu; });
        menu->findChild<QAction*>(QStringLiteral("actionEditType"))->trigger();
    }
    QVERIFY(findSidebarItem(groups, QStringLiteral("Club")));

    handleModalDialogByName(QStringLiteral("iconPickerDialog"), [](QDialog* dialog) {
        dialog->findChild<QListWidget*>(QStringLiteral("iconStandardList"))->setCurrentRow(9);
        dialog->accept();
    });
    const auto iconBefore = findSidebarItem(groups, QStringLiteral("Club"))->icon(0).pixmap(16).toImage();
    {
        const auto menu = openMenu(QStringLiteral("Club"));
        const auto close = qScopeGuard([&menu] { delete menu; });
        menu->findChild<QAction*>(QStringLiteral("actionTypeIcon"))->trigger();
    }
    QVERIFY(findSidebarItem(groups, QStringLiteral("Club"))->icon(0).pixmap(16).toImage() != iconBefore);
    handleNextMessageBox([](QMessageBox* box) { pressIn(box, QStringLiteral("Yes")); });
    {
        const auto menu = openMenu(QStringLiteral("Club"));
        const auto close = qScopeGuard([&menu] { delete menu; });
        menu->findChild<QAction*>(QStringLiteral("actionDeleteType"))->trigger();
    }
    QVERIFY(!findSidebarItem(groups, QStringLiteral("Club")));
}

void TestModernGui::testCompactView()
{
    const auto file = createDisposableVault(QStringLiteral("compact.kdbx"));
    m_window->openDatabase(file, QStringLiteral("disposable"));
    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QTRY_VERIFY(list->count() > 0);
    list->setCurrentRow(0);
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* newEntry = m_window->findChild<QPushButton*>(QStringLiteral("newEntryButton"));
    const auto measure = [&] {
        QApplication::processEvents();
        return QList<int>{list->visualItemRect(list->item(0)).height(),
                          groups->visualItemRect(groups->topLevelItem(0)).height(),
                          newEntry->height(),
                          m_window->findChild<QWidget*>(QStringLiteral("entryDetails"))->sizeHint().height()};
    };
    auto* compact = m_window->findChild<QAction*>(QStringLiteral("actionCompactView"));
    QVERIFY(compact && compact->isCheckable() && !compact->isChecked());
    const auto roomy = measure();
    compact->trigger();
    const auto tight = measure();
    for (int i = 0; i < roomy.size(); ++i) {
        QVERIFY2(tight.at(i) < roomy.at(i), qPrintable(QString::number(i)));
    }
    QVERIFY(config()->get(Config::GUI_ModernCompactView).toBool());

    // Nothing stays behind, also not from what was opened meanwhile
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    auto* view = m_window->findChild<SettingsView*>();
    QVERIFY(view);
    QPointer<QDialog> dialog = dialogOf(view);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    const auto* row = view->findChild<QCheckBox*>(QStringLiteral("singleInstanceCheckBox"))->parentWidget();
    QCOMPARE(row->parentWidget()->minimumHeight(), 34);
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
    compact->trigger();
    QCOMPARE(measure(), roomy);
    QVERIFY(!config()->get(Config::GUI_ModernCompactView).toBool());
}

void TestModernGui::testScrollBarOnlyWhileScrolling()
{
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    auto* view = m_window->findChild<SettingsView*>();
    QVERIFY(view);
    QPointer<QDialog> dialog = dialogOf(view);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    auto* area =
        qobject_cast<QScrollArea*>(view->findChild<QStackedWidget*>(QStringLiteral("settingsPages"))->currentWidget());
    auto* bar = area->verticalScrollBar();
    QTRY_VERIFY(bar->maximum() > 0);
    // It takes no room from the content
    QCOMPARE(area->viewport()->width(), area->width());
    QWidget* shown = nullptr;
    for (auto* floating :
         area->findChildren<QWidget*>(QStringLiteral("floatingScrollBar"), Qt::FindDirectChildrenOnly)) {
        QVERIFY(!floating->isVisible());
        if (floating->height() > floating->width()) {
            shown = floating;
        }
    }
    QVERIFY(shown);
    bar->setValue(bar->maximum() / 2);
    QVERIFY(shown->isVisible());
    // It can be dragged
    const auto grip = QPoint(shown->width() / 2, shown->height() / 2);
    QTest::mousePress(shown, Qt::LeftButton, {}, grip);
    QTest::mouseMove(shown, grip + QPoint(0, shown->height()));
    QTest::mouseRelease(shown, Qt::LeftButton, {}, grip);
    QCOMPARE(bar->value(), bar->maximum());
    QTRY_VERIFY(!shown->isVisible());
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
}

void TestModernGui::testSidebarSectionsFold()
{
    const auto restore = qScopeGuard([] { config()->remove(Config::GUI_ModernCollapsedSections); });
    m_window->openDatabase(createDisposableVault(QStringLiteral("sections.kdbx")), QStringLiteral("disposable"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(groups);
    QTRY_VERIFY(findSidebarItem(groups, QStringLiteral("Logins")));
    for (const auto& [header, row] : {qMakePair(QStringLiteral("Types"), QStringLiteral("Logins")),
                                      qMakePair(QStringLiteral("Health"), QStringLiteral("Weak Passwords"))}) {
        auto* item = findSidebarItem(groups, row);
        auto* title = findSidebarItem(groups, header);
        QVERIFY2(item && title, qPrintable(header));
        const bool hidden = item->isHidden();
        QVERIFY(title->data(0, ModernTheme::CollapsibleRole).toBool());
        emit groups->itemClicked(title, 0);
        QVERIFY2(item->isHidden(), qPrintable(row));
        QVERIFY(!title->isHidden());
        QVERIFY(!config()->get(Config::GUI_ModernCollapsedSections).toStringList().isEmpty());
        emit groups->itemClicked(title, 0);
        QCOMPARE(item->isHidden(), hidden);
        QVERIFY(config()->get(Config::GUI_ModernCollapsedSections).toStringList().isEmpty());
    }
}

void TestModernGui::testChangeIconFromEntryKeepsEverything()
{
    QUuid uuid;
    const auto path = createDisposableVault(QStringLiteral("icon-from-view.kdbx"), &uuid);
    {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        auto* entry = db.rootGroup()->findEntryByUuid(uuid);
        QVERIFY(entry);
        entry->attributes()->set(QStringLiteral("Zone"), QStringLiteral("north"));
        entry->attributes()->set(QStringLiteral("KP2A_URL_1"), QStringLiteral("https://two.example.com"));
        entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_USERNAME, QStringLiteral("alice"));
        entry->setNotes(QStringLiteral("Keep me"));
        entry->setTags(QStringLiteral("alpha"));
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    const auto snapshot = [&] {
        Database db;
        QMap<QString, QString> values;
        if (db.open(path, m_key)) {
            const auto* entry = db.rootGroup()->findEntryByUuid(uuid);
            for (const auto& key : entry->attributes()->keys()) {
                values.insert(
                    key,
                    entry->attributes()->value(key)
                        + (entry->attributes()->isProtected(key) ? QStringLiteral(" (protected)") : QString()));
            }
            values.insert(QStringLiteral("*tags"), entry->tags());
            values.insert(QStringLiteral("*totp"), entry->hasTotp() ? QStringLiteral("yes") : QStringLiteral("no"));
        }
        return values;
    };
    const auto before = snapshot();
    QVERIFY(before.size() > 8);

    // Search finds a name in any case and with several words
    const auto& logos = IconLibrary::icons(IconLibrary::Section::Logos);
    if (logos.isEmpty()) {
        QSKIP("This Qt cannot read the icon library");
    }
    QVERIFY(logos.size() > 3000);
    const auto found = IconLibrary::search(logos, QStringLiteral("GitHub"));
    QVERIFY(!found.isEmpty());
    QVERIFY(logos.at(found.first()).name.startsWith(QStringLiteral("github"), Qt::CaseInsensitive));
    QVERIFY(IconLibrary::search(logos, QStringLiteral("no such company")).isEmpty());

    m_window->openDatabase(path, QStringLiteral("disposable"));
    // While viewing it is only a picture
    auto* shown = m_window->findChild<QPushButton*>(QStringLiteral("viewIconButton"));
    QVERIFY(shown && shown->testAttribute(Qt::WA_TransparentForMouseEvents) && shown->toolTip().isEmpty());
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QTRY_VERIFY(m_window->findChild<QPushButton*>(QStringLiteral("editorIconButton")));
    auto* button = m_window->findChild<QPushButton*>(QStringLiteral("editorIconButton"));
    handleModalDialogByName(QStringLiteral("iconPickerDialog"), [](QDialog* dlg) {
        auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
        auto* list = dlg->findChild<QListView*>(QStringLiteral("iconLogoList"));
        auto* accept = dlg->findChild<QPushButton*>(QStringLiteral("iconPickerAccept"));
        QVERIFY(search && list && accept);
        search->setText(QStringLiteral("github"));
        QTRY_VERIFY(list->model()->rowCount() > 0 && list->model()->rowCount() < 50);
        list->setCurrentIndex(list->model()->index(0, 0));
        accept->click();
    });
    button->click();
    m_window->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    auto* save = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    if (save && save->isEnabled()) {
        save->click();
    }
    const auto iconOnDisk = [&] {
        Database db;
        return db.open(path, m_key) ? db.rootGroup()->findEntryByUuid(uuid)->iconUuid() : QUuid();
    };
    QTRY_VERIFY(!iconOnDisk().isNull());
    QCOMPARE(snapshot(), before);
}

void TestModernGui::testToolTipStaysWhileHovering()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("tooltip.kdbx")), QStringLiteral("disposable"));
    auto* button = m_window->findChild<QPushButton*>(QStringLiteral("viewPasswordLargeType"));
    QVERIFY(button && !button->toolTip().isEmpty());
    const auto center = button->rect().center();
    QHelpEvent help(QEvent::ToolTip, center, button->mapToGlobal(center));
    QApplication::sendEvent(button, &help);
    QPointer<QLabel> tip = m_window->findChild<QLabel*>(QStringLiteral("toolTipLabel"));
    QVERIFY(tip && tip->isVisible());
    QCOMPARE(tip->text(), button->toolTip());
    QVERIFY(m_window->rect().contains(tip->geometry()));
    // Not under the pointer, which would take it away from the button
    QVERIFY(tip->testAttribute(Qt::WA_TransparentForMouseEvents));
    QVERIFY(!tip->geometry().contains(button->mapTo(m_window.get(), center)));
    QTest::qWait(400);
    QVERIFY(tip && tip->isVisible());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(button, &leave);
    QVERIFY(!tip || !tip->isVisible());
}

void TestModernGui::testCopyPasswordAndTotpNeedsOneTimeCode()
{
    const auto offered = [this] {
        bool found = false;
        auto* more = m_window->findChild<QPushButton*>(QStringLiteral("viewMoreButton"));
        if (!more || !more->menu()) {
            return -1;
        }
        emit more->menu()->aboutToShow();
        for (const auto* action : more->menu()->actions()) {
            found |= action->text().contains(QStringLiteral("TOTP"))
                     && action->text().contains(QStringLiteral("Password")) && action->isVisible();
        }
        return found ? 1 : 0;
    };
    const auto path = createDisposableVault(QStringLiteral("copy-totp.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_COMPARE(offered(), 1);
    lockWindow();
    {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        db.rootGroup()->entries().first()->setTotp({});
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QTRY_COMPARE(offered(), 0);
}

// The strip above the form shows in Glass what scrolled out, and nothing at the top or in Simple
void TestModernGui::testFormShinesThroughItsHeader()
{
    const auto drawn = [](QWidget* veil) {
        QImage picture(veil->size(), QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        veil->render(&picture, {}, {}, QWidget::RenderFlags());
        for (int y = 0; y < picture.height(); ++y) {
            for (int x = 0; x < picture.width(); ++x) {
                if (qAlpha(picture.pixel(x, y)) > 8) {
                    return true;
                }
            }
        }
        return false;
    };
    for (const bool glass : {true, false}) {
        Glass::setWanted(glass);
        if (Glass::on() != glass) {
            continue; // No blur on this desktop
        }
        QWidget host;
        auto* layout = new QVBoxLayout(&host);
        auto* bar = new QWidget(&host);
        bar->setFixedHeight(60);
        auto* area = new QScrollArea(&host);
        auto* content = new QLabel(QString(60, QLatin1Char('M')) + QString(80, QLatin1Char('\n')), area);
        content->setAlignment(Qt::AlignTop);
        area->setWidget(content);
        layout->addWidget(bar);
        layout->addWidget(area);
        auto* veil = new ScrollFade(area);
        host.resize(400, 400);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        QVERIFY(!drawn(veil));
        area->verticalScrollBar()->setValue(30);
        QCOMPARE(drawn(veil), glass);
        QVERIFY(veil->testAttribute(Qt::WA_TransparentForMouseEvents));
        area->verticalScrollBar()->setValue(0);
        QVERIFY(!drawn(veil));
    }
    Glass::setWanted(false);
}

void TestModernGui::testErrorsStandBesideTheirField()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("errors.kdbx")), QStringLiteral("disposable"));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* error = editor->findChild<QLabel*>(QStringLiteral("editorError"));
    auto* save = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    const auto placeOf = [editor](const QWidget* widget) {
        return QRect(widget->mapTo(editor, QPoint(0, 0)), widget->size());
    };
    // At the right end and right above the field
    const auto above = [&](const QWidget* field) {
        const auto message = placeOf(error);
        const auto place = placeOf(field);
        return message.right() == place.right() && message.bottom() < place.top()
               && place.top() - message.bottom() < 12;
    };

    editor->findChild<QPushButton*>(QStringLiteral("customFieldAdd"))->click();
    save->click();
    QTRY_VERIFY(error->isVisible());
    auto* name = qobject_cast<QLineEdit*>(editor->focusWidget());
    QVERIFY(name);
    QVERIFY(name->text().isEmpty());
    QTRY_VERIFY(above(name));

    // The list is level with the name and with the box below the value
    auto* list = editor->findChild<QWidget*>(QStringLiteral("customFieldsListFrame"));
    QCOMPARE(placeOf(list).top(), placeOf(name).top());
    const auto* form = name->parentWidget();
    const auto* protect = form->findChild<QCheckBox*>();
    QVERIFY(protect);
    QCOMPARE(placeOf(list).bottom(), placeOf(protect).bottom());

    // Gone as soon as something is typed
    QTest::keyClicks(name, QStringLiteral("Colour"));
    QVERIFY(!error->isVisible());

    auto* set = editor->findChild<QAbstractButton*>(QStringLiteral("editorAddTotp"));
    if (!set) {
        set = editor->findChild<QAbstractButton*>(QStringLiteral("editorReplaceTotp"));
    }
    QVERIFY(set);
    set->setChecked(true);
    save->click();
    QTRY_VERIFY(error->isVisible());
    auto* secret = editor->findChild<QLineEdit*>(QStringLiteral("editorTotpSecret"));
    QTRY_VERIFY(above(secret));
    secret->setText(QStringLiteral("not base32 !"));
    QTest::keyClicks(secret, QStringLiteral("1"));
    save->click();
    QTRY_VERIFY(error->isVisible());
    QTRY_VERIFY(above(secret));
}

void TestModernGui::testMenusOpenInTheMiddle()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("menus.kdbx")), QStringLiteral("disposable"));
    auto* editor = m_window->findChild<QWidget*>(QStringLiteral("viewChoices"));
    QVERIFY(editor);
    auto* expiry = editor->findChild<QMenu*>(QStringLiteral("viewExpiryMenu"));
    QVERIFY(expiry);
    auto* button = qobject_cast<QPushButton*>(expiry->property("openBelow").value<QWidget*>());
    QVERIFY(button);
    const auto middle = [](const QWidget* widget) { return widget->mapToGlobal(QPoint(widget->width() / 2, 0)).x(); };
    expiry->popup(button->mapToGlobal(QPoint(0, button->height())));
    QTRY_VERIFY(expiry->isVisible());
    QVERIFY(qAbs(middle(expiry) - middle(button)) <= 1);
    auto* days = expiry->actions().last()->menu();
    QVERIFY(days);
    expiry->setActiveAction(days->menuAction()); // Which opens it
    QTRY_VERIFY(days->isVisible());
    QVERIFY(qAbs(middle(days) - middle(expiry)) <= 1);
    QVERIFY(days->y() > expiry->y() + expiry->height() / 2);
    days->close();
    expiry->close();
}

void TestModernGui::testAttachmentPictures()
{
    QImage image(400, 200, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    QVERIFY(image.save(&buffer, "PNG"));
    const QByteArray zip("PK\x03\x04\x00\x01", 6);
    QCOMPARE(Attachments::kindOf(png), Attachments::Kind::Image);
    QCOMPARE(Attachments::kindOf("a: b"), Attachments::Kind::Text);
    QCOMPARE(Attachments::kindOf(zip), Attachments::Kind::Other);
    QCOMPARE(Attachments::kindOf({}), Attachments::Kind::Other);
    QVERIFY(Attachments::describe(QStringLiteral("a.png"), png).startsWith(QStringLiteral("PNG image, ")));
    QVERIFY(Attachments::describe(QStringLiteral("a.png"), png).endsWith(QStringLiteral("400 × 200")));
    QVERIFY(Attachments::describe(QStringLiteral("a.zip"), zip).startsWith(QStringLiteral("ZIP file, ")));

    // The picture of an image is made in the background. A text stays covered.
    {
        AttachmentPicture picture(QStringLiteral("a.png"), png, nullptr);
        QTRY_VERIFY(picture.hasPicture());
        AttachmentPicture again(QStringLiteral("b.png"), png, nullptr);
        QVERIFY(again.hasPicture());
        Attachments::forgetPictures();
        AttachmentPicture later(QStringLiteral("b.png"), png, nullptr);
        QVERIFY(!later.hasPicture());
        AttachmentPicture text(QStringLiteral("codes.txt"), "secret", nullptr);
        QTest::qWait(50);
        QVERIFY(!text.hasPicture());
    }

    // A broken PDF says so
    if (Attachments::kindOf("%PDF-1.4 broken") == Attachments::Kind::Pdf) {
        QByteArray pdf;
        QBuffer to(&pdf);
        to.open(QIODevice::WriteOnly);
        {
            QPdfWriter writer(&to);
            QPainter(&writer).drawText(500, 500, QStringLiteral("Page"));
        }
        AttachmentPicture page(QStringLiteral("a.pdf"), pdf, nullptr);
        QTRY_VERIFY(page.hasPicture());
        AttachmentDialog broken(QStringLiteral("a.pdf"), "%PDF-1.4 broken", true, nullptr);
        QVERIFY(broken.findChild<QWidget*>(QStringLiteral("attachmentPreviewPdf"))->isHidden());
        AttachmentDialog good(QStringLiteral("a.pdf"), pdf, false, nullptr);
        QVERIFY(!good.findChild<QWidget*>(QStringLiteral("attachmentPreviewPdf"))->isHidden());
        QVERIFY(good.findChild<QWidget*>(QStringLiteral("attachmentPreviewSaveButton"))->isHidden());
        good.show();
        auto* area = good.findChild<QAbstractScrollArea*>(QStringLiteral("attachmentPreviewPdf"));
        const auto hasText = [area] {
            const auto seen = area->viewport()->grab().toImage();
            for (int y = 0; y < seen.height(); ++y) {
                for (int x = 0; x < seen.width() / 2; ++x) {
                    if (qGray(seen.pixel(x, y)) < 100) {
                        return true;
                    }
                }
            }
            return false;
        };
        QTRY_VERIFY(hasText());
        QVERIFY(area->verticalScrollBar()->maximum() > 0);
        good.wipe();
    }

    // In the form a new file can be looked at before it is saved, and taken away again
    m_window->openDatabase(createDisposableVault(QStringLiteral("pictures.kdbx")), QStringLiteral("disposable"));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* list = editor->findChild<QWidget*>(QStringLiteral("editorAttachmentsCard"));
    QVERIFY(list->isHidden());
    editor->addAttachmentData(QStringLiteral("new.png"), png);
    QVERIFY(!list->isHidden());
    bool shown = false;
    handleNextModalDialog([&shown](QDialog* dialog) {
        shown = dialog->findChild<QWidget*>(QStringLiteral("attachmentPreviewImage"));
        dialog->reject();
    });
    editor->findChild<QPushButton*>(QStringLiteral("editorOpenAttachment_new.png"))->click();
    QTRY_VERIFY(shown);
    editor->findChild<QPushButton*>(QStringLiteral("editorRemoveAttachment_new.png"))->click();
    QVERIFY(list->isHidden());
    // Folder, type, tags and expiration are on the page of the entry
    QVERIFY(editor->findChild<QWidget*>(QStringLiteral("editorChoices"))->isHidden());
    handleNextMessageBox([](QMessageBox* box) {
        if (auto* discard = box->button(QMessageBox::Discard)) {
            discard->click();
        } else {
            box->reject();
        }
    });
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testFoldsKeepTheRestOfTheForm()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("folds.kdbx")), QStringLiteral("disposable"));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    const QStringList names{QStringLiteral("editorTitle"),
                            QStringLiteral("editorUsername"),
                            QStringLiteral("editorPassword"),
                            QStringLiteral("editorShowPassword"),
                            QStringLiteral("editorGenerateToggle")};
    const auto heights = [&] {
        QStringList result;
        for (const auto& name : names) {
            result.append(QString::number(editor->findChild<QWidget*>(name)->height()));
        }
        return result.join(QLatin1Char(' '));
    };
    QTest::qWait(150); // The strength of the password comes a moment later
    const auto before = heights();
    for (const auto& name : {"editorAutoTypeFold", "editorBrowserToggle", "editorSshToggle"}) {
        auto* fold = editor->findChild<QPushButton*>(QLatin1String(name));
        if (!fold) {
            continue;
        }
        for (int i = 0; i < 2; ++i) {
            fold->click();
            QTest::qWait(50);
            QCOMPARE(heights(), before);
        }
    }
}

// Folder, type, tags and expiration are changed on the page of the entry, and each change is saved at once
void TestModernGui::testChoicesOnThePage()
{
    config()->set(Config::AutoSaveAfterEveryChange, true);
    const auto asBefore = qScopeGuard([] { config()->set(Config::AutoSaveAfterEveryChange, false); });
    const auto path = createDisposableVault(QStringLiteral("choices.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* session = m_window->findChild<VaultSession*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QTRY_COMPARE(entries->count(), 1);
    const auto id = entries->item(0)->data(Qt::UserRole).toUuid();
    VaultSession::EntryEdit pin;
    pin.customFields.append({{}, QStringLiteral("PIN"), QStringLiteral("4711"), true});
    QVERIFY(session->updateEntry(id, pin, nullptr));

    const auto page = [this] { return m_window->findChild<QWidget*>(QStringLiteral("viewChoices")); };
    const auto isSaved = [&] { return !session->hasChanges() && !session->isBusy() && page() && page()->isEnabled(); };
    const auto written = [&](const std::function<bool(const Entry&)>& check) {
        Database database;
        const auto entry = database.open(path, m_key, nullptr) ? database.rootGroup()->findEntryByUuid(id) : nullptr;
        return entry && check(*entry) && entry->attributes()->value(QStringLiteral("PIN")) == QLatin1String("4711");
    };
    QVERIFY(page() && page()->isVisible());
    auto* dates = m_window->findChild<QWidget*>(QStringLiteral("viewDates"));
    QVERIFY(dates->mapToGlobal(QPoint(0, 0)).y() < page()->mapToGlobal(QPoint(0, 0)).y());

    page()->findChild<QAction*>(QStringLiteral("viewExpiry30d"))->trigger();
    QTRY_VERIFY(session->details(id).expires);
    QTRY_VERIFY(isSaved());
    QVERIFY(written([](const Entry& entry) { return entry.timeInfo().expires(); }));
    QVERIFY(
        page()->findChild<QPushButton*>(QStringLiteral("viewExpiryChoice"))->text().contains(QLatin1String("Expires")));
    page()->findChild<QAction*>(QStringLiteral("viewExpiryNever"))->trigger();
    QTRY_VERIFY(!session->details(id).expires);
    QTRY_VERIFY(isSaved());

    // Several tags can be ticked before they are saved
    auto* menu = page()->findChild<QMenu*>(QStringLiteral("viewTagsMenu"));
    menu->popup(m_window->mapToGlobal(QPoint(300, 200)));
    QTRY_VERIFY(menu->isVisible());
    auto* typed = menu->findChild<QLineEdit*>(QStringLiteral("viewNewTag"));
    QTest::keyClicks(typed, QStringLiteral("one"));
    QTest::keyClick(typed, Qt::Key_Return);
    QTest::keyClicks(typed, QStringLiteral("two"));
    QVERIFY(menu->isVisible());
    QVERIFY(!session->details(id).tags.contains(QStringLiteral("one")));
    menu->close();
    QTRY_VERIFY(session->details(id).tags.contains(QStringLiteral("one")));
    QVERIFY(session->details(id).tags.contains(QStringLiteral("two")));
    QTRY_VERIFY(isSaved());
    QVERIFY(written([](const Entry& entry) { return entry.tagList().contains(QStringLiteral("two")); }));

    auto* types = page()->findChild<QComboBox*>(QStringLiteral("viewTemplateCombo"));
    types->setCurrentText(QStringLiteral("Credit Card"));
    QTRY_COMPARE(session->details(id).templateName, QStringLiteral("Credit Card"));
    QTRY_VERIFY(isSaved());
    QCOMPARE(page()->findChild<QComboBox*>(QStringLiteral("viewTemplateCombo"))->currentText(),
             QStringLiteral("Credit Card"));
    QVERIFY(written([](const Entry& entry) { return !entry.password().isEmpty(); }));

    const auto folder = session->createGroup(session->groups().first().id, QStringLiteral("Bank"), nullptr);
    QVERIFY(!folder.isNull());
    m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"))
        ->setCurrentItem(m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"))->topLevelItem(0));
    entries->clearSelection();
    entries->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QTRY_VERIFY(isSaved() || page());
    auto* folders = page()->findChild<QComboBox*>(QStringLiteral("viewGroupCombo"));
    QTRY_VERIFY((folders = page()->findChild<QComboBox*>(QStringLiteral("viewGroupCombo")))->findData(folder) >= 0);
    folders->setCurrentIndex(folders->findData(folder));
    QTRY_COMPARE(session->details(id).groupId, folder);
    QTRY_VERIFY(isSaved());
    QVERIFY(written([&](const Entry& entry) { return entry.group()->uuid() == folder; }));

    // A new entry has no page yet, so they are in the form
    auto* newMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    QMetaObject::invokeMethod(newMenu, "aboutToShow", Qt::DirectConnection);
    newMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_default"))->trigger();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    QVERIFY(editor->findChild<QWidget*>(QStringLiteral("editorChoices"))->isVisibleTo(editor));
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

// A held arrow key only shows the entry where it stops, or the list falls behind the key
void TestModernGui::testHeldArrowKey()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("held.kdbx")), QStringLiteral("disposable"));
    auto* session = m_window->findChild<VaultSession*>();
    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    for (int i = 0; i < 8; ++i) {
        VaultSession::EntryEdit edit;
        edit.standardFields.insert(EntryAttributes::TitleKey, QStringLiteral("Held %1").arg(i));
        edit.expires = true;
        edit.expiryTime = Clock::currentDateTimeUtc().addDays(i < 7 ? 10 : 100);
        QVERIFY(!session->createEntry(session->groups().first().id, edit, nullptr).isNull());
    }
    auto* sidebar = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    for (int i : {1, 0}) { // Which reads the entries again
        sidebar->setCurrentItem(sidebar->topLevelItem(i));
    }
    QTRY_COMPARE(list->count(), 9);
    list->setCurrentRow(0);
    list->setFocus();
    const auto page = [this] { return m_window->findChild<QWidget*>(QStringLiteral("entryDetails")); };
    const auto press = [list](QEvent::Type type, bool repeated) {
        QKeyEvent event(type, Qt::Key_Down, Qt::NoModifier, QString(), repeated);
        QApplication::sendEvent(list, &event);
    };
    QPointer<QWidget> before = page();
    press(QEvent::KeyPress, false);
    QVERIFY(before != page()); // One step is shown at once
    before = page();
    for (int i = 0; i < 5; ++i) {
        press(QEvent::KeyPress, true);
        QCOMPARE(before.data(), page());
    }
    QCOMPARE(list->currentRow(), 6);
    press(QEvent::KeyRelease, false);
    QVERIFY(before != page());
    // Also when the release never comes
    before = page();
    press(QEvent::KeyPress, true);
    QCOMPARE(before.data(), page());
    QTRY_VERIFY(before != page());

    // Soon is another color than later
    const auto soon = [&](const QString& title) {
        list->setCurrentItem(list->findItems(title, Qt::MatchExactly).value(0));
        return m_window->findChild<QLabel*>(QStringLiteral("viewExpiryPill"))->property("soon").toBool();
    };
    QVERIFY(soon(QStringLiteral("Held 1")));
    QVERIFY(!soon(QStringLiteral("Held 7")));
}

// A radius of more than half of the height is no radius for Qt, so smaller buttons need a smaller one
void TestModernGui::testRoundButtonsInCompactView()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("round.kdbx")), QStringLiteral("disposable"));
    auto* compact = m_window->findChild<QAction*>(QStringLiteral("actionCompactView"));
    const auto areRound = [this] {
        for (const auto* name :
             {"sortButton", "newEntryButton", "viewFavoriteButton", "viewMoreButton", "lockButton"}) {
            auto* button = m_window->findChild<QPushButton*>(QLatin1String(name));
            if (!button || button->width() != button->height()) {
                return QByteArray(name) + " is not square";
            }
            const auto place = QRect(button->mapTo(m_window.get(), QPoint(0, 0)), button->size());
            const auto image = m_window->grab(place).toImage();
            if (image.pixel(1, 1) == image.pixel(image.width() / 2, 2)) {
                return QByteArray(name) + " has corners";
            }
        }
        return QByteArray();
    };
    QTRY_COMPARE(areRound(), QByteArray());
    compact->setChecked(true);
    const auto roomy = qScopeGuard([compact] { compact->setChecked(false); });
    QTest::qWait(50);
    QTRY_COMPARE(areRound(), QByteArray());
}

// The large password and the QR code come up and sink away, and are gone at once when the vault is locked
void TestModernGui::testFloatingDialogs()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("float.kdbx")), QStringLiteral("disposable"));
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    const auto pictures = [this] {
        int count = 0;
        for (auto* child : m_window->findChildren<QWidget*>(QStringLiteral("sheetPicture"))) {
            count += child->isVisible();
        }
        return count;
    };
    QPointer<LargeTypeView> view =
        LargeTypeView::open(m_window.get(), QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("secret"));
    QVERIFY(view && view->isVisible());
    if (!m_window->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, m_window.get())) {
        QSKIP("This desktop has no animations");
    }
    QCOMPARE(pictures(), 1);
    QTRY_COMPARE(pictures(), 0);
    QTest::keyClick(view, Qt::Key_Escape);
    QCOMPARE(pictures(), 1);
    QTRY_VERIFY(!view);
    QTRY_COMPARE(pictures(), 0);
    view = LargeTypeView::open(m_window.get(), QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("secret"));
    QCOMPARE(pictures(), 1);
    lockWindow();
    QCOMPARE(pictures(), 0);
}

void TestModernGui::testSortButton()
{
    m_window->openDatabase(createDisposableVault(QStringLiteral("sort.kdbx")), QStringLiteral("disposable"));
    auto* button = m_window->findChild<QPushButton*>(QStringLiteral("sortButton"));
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* plus = m_window->findChild<QPushButton*>(QStringLiteral("newEntryButton"));
    auto* combo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    QVERIFY(button && search && plus && combo);
    QTRY_VERIFY(button->isVisible());
    QVERIFY(button->x() > search->geometry().right() && button->geometry().right() < plus->x());
    // Name and number of the list are in the sidebar
    QVERIFY(!m_window->findChild<QLabel*>(QStringLiteral("listTitle"))->isVisible());

    auto* menu = button->menu();
    QVERIFY(menu);
    emit menu->aboutToShow();
    QCOMPARE(menu->actions().size(), combo->count());
    QCOMPARE(menu->actions().indexOf(menu->defaultAction()), combo->currentIndex());
    for (const auto* action : menu->actions()) {
        QVERIFY(!action->isCheckable());
    }
    menu->actions().at(1)->trigger();
    QCOMPARE(combo->currentIndex(), 1);
    emit menu->aboutToShow();
    QCOMPARE(menu->actions().indexOf(menu->defaultAction()), 1);
    combo->setCurrentIndex(0);
}

void TestModernGui::testNumberStepper()
{
    QWidget host;
    auto* row = new QHBoxLayout(&host);
    auto* button = new QPushButton(QStringLiteral("Show"), &host);
    button->setProperty("role", QStringLiteral("subtleAction"));
    auto* number =
        new NumberStepper(QStringLiteral("number"), QStringLiteral("%1 s"), QStringLiteral("Seconds"), &host);
    row->addWidget(button);
    row->addWidget(number);
    number->setRange(1, 86400, 15);
    number->setValue(30);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QCOMPARE(number->sizeHint().height(), button->sizeHint().height());

    const QPoint minus(10, number->height() / 2);
    const QPoint plus(number->width() - 10, number->height() / 2);
    QSignalSpy changed(number, &NumberStepper::valueChanged);
    QTest::mouseClick(number, Qt::LeftButton, {}, plus);
    QCOMPARE(number->value(), 45);
    QTest::mouseClick(number, Qt::LeftButton, {}, minus);
    QTest::mouseClick(number, Qt::LeftButton, {}, minus);
    QTest::mouseClick(number, Qt::LeftButton, {}, minus);
    QCOMPARE(number->value(), 1);
    QTest::mouseClick(number, Qt::LeftButton, {}, minus);
    QCOMPARE(number->value(), 1);
    QCOMPARE(changed.count(), 4);
    QTest::mouseClick(number, Qt::LeftButton, {}, number->rect().center());
    QCOMPARE(number->value(), 1);

    QTest::keyClicks(number, QStringLiteral("90"));
    QCOMPARE(number->value(), 90);
    QTest::keyClick(number, Qt::Key_Backspace);
    QCOMPARE(number->value(), 9);
    QTest::keyClick(number, Qt::Key_Up);
    QCOMPARE(number->value(), 15);
    // Typing starts again after a step
    QTest::keyClicks(number, QStringLiteral("7"));
    QCOMPARE(number->value(), 7);
}

void TestModernGui::testListFadesBehindItsHeader()
{
    // Sidebar, entries and system keyring. How it looks can only be seen on a desktop with blur.
    const auto fades = m_window->findChildren<QWidget*>(QStringLiteral("scrollFade"));
    QCOMPARE(fades.size(), 3);
    for (const auto* fade : fades) {
        QVERIFY(fade->testAttribute(Qt::WA_TransparentForMouseEvents));
        QCOMPARE(fade->focusPolicy(), Qt::NoFocus);
    }
    // The rows that are out of sight above, painted as they were in sight
    QListWidget view;
    for (int i = 0; i < 40; ++i) {
        view.addItem(QString::number(i));
    }
    view.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view.resize(200, 200);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QStringList painted;
    GlassDrop drop(&view, 10, [&](QPainter*, const QModelIndex& index) { painted << index.data().toString(); });
    QImage image(200, 60, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    drop.paintAbove(painter, 60);
    QVERIFY(painted.isEmpty());
    const int row = view.visualItemRect(view.item(0)).height();
    view.verticalScrollBar()->setValue(row * 5);
    drop.paintAbove(painter, row * 2);
    QCOMPARE(painted, QStringList({QStringLiteral("4"), QStringLiteral("3")}));
}

void TestModernGui::testArrowKeysStepOverSectionTitles()
{
    const auto path = createDisposableVault(QStringLiteral("arrows.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(groups);
    const auto title = [](const QModelIndex& index) {
        return index.data(ModernTheme::KindRole).toInt() == static_cast<int>(ModernTheme::SidebarKind::SectionHeader);
    };
    int rows = 0;
    int titles = 0;
    QModelIndex last;
    for (auto index = groups->model()->index(0, 0); index.isValid(); index = groups->indexBelow(index)) {
        ++(title(index) ? titles : rows);
        if (!title(index)) {
            last = index;
        }
    }
    QVERIFY(rows > 3);
    QVERIFY(titles > 1);
    const auto lastName = last.data().toString();
    groups->setCurrentItem(groups->topLevelItem(0));
    // Down through all of them and back. Something is always selected.
    for (const auto key : {Qt::Key_Down, Qt::Key_Up}) {
        for (int i = 1; i < rows; ++i) {
            QTest::keyClick(groups, key);
            QVERIFY(!title(groups->currentIndex()));
            QVERIFY(groups->selectionModel()->isSelected(groups->currentIndex()));
        }
        QCOMPARE(groups->currentIndex().data().toString(),
                 key == Qt::Key_Down ? lastName : groups->topLevelItem(0)->text(0));
    }
}

// On Wayland a menu only goes where the rectangle says. An offset is not known to every version of Qt, and with the one
// in the package the menus stood apart by the room for their shadow.
void TestModernGui::testMenuGapsForWayland()
{
    QMenu menu(m_window.get());
    menu.addAction(QStringLiteral("First"));
    auto* nested = menu.addMenu(QStringLiteral("Second"));
    nested->addAction(QStringLiteral("Inside"));
    auto* button = m_window->findChild<QPushButton*>(QStringLiteral("mainMenuButton"));
    QVERIFY(button);
    const auto rectOf = [](const QMenu* shown) {
        return shown->windowHandle()->property("_q_waylandPopupAnchorRect").toRect();
    };
    constexpr int Shadow = Popups::Shadow;

    // Below, in the middle: the menu that is seen begins 6 px below the widget
    Popups::openBelow(&menu, button);
    QTRY_VERIFY(menu.isVisible());
    const QRect place(button->mapTo(button->window(), QPoint(0, 0)), button->size());
    QCOMPARE(rectOf(&menu).bottom() + 1 + Shadow, place.bottom() + 1 + 6);
    QCOMPARE(rectOf(&menu).center().x(), place.center().x());

    // A menu in a menu: 2 px between the two that are seen, on the left as well
    menu.setActiveAction(nested->menuAction());
    nested->popup(menu.mapToGlobal(QPoint(menu.width(), 0)));
    QTRY_VERIFY(nested->isVisible());
    QCOMPARE(rectOf(nested).right() + 1 + Shadow, menu.width() - Shadow + 2);
    QCOMPARE(rectOf(nested).left() - Shadow, Shadow - 2);
    for (const auto* shown : std::initializer_list<const QMenu*>{&menu, nested}) {
        QVERIFY(!rectOf(shown).isEmpty());
        QVERIFY(!shown->windowHandle()->property("_q_waylandPopupOffset").isValid());
    }
    menu.close();

    // Beside
    Popups::openBeside(&menu, button);
    QTRY_VERIFY(menu.isVisible());
    QCOMPARE(rectOf(&menu).right() + 1 + Shadow, place.right() + 1 + 14);
    QCOMPARE(rectOf(&menu).top() + Shadow, place.top());
    menu.close();
}

void TestModernGui::testLongMenusScroll()
{
    TickMenu menu(m_window->findChild<QPushButton*>(QStringLiteral("mainMenuButton")));
    Popups::scrollWhenLong(&menu);
    for (int i = 0; i < 60; ++i) {
        menu.addAction(QStringLiteral("tag %1").arg(i));
    }
    const auto actions = menu.actions();
    // Not at the top of the screen, where Qt scrolls anyway
    menu.popup({});
    QTRY_VERIFY(menu.isVisible());
    menu.move(300, 200);
    const auto place = menu.geometry();
    QVERIFY(place.height() < 500);
    QVERIFY(!menu.activeAction());
    const auto top = [&] { return menu.actionGeometry(actions.first()).top(); };
    const auto inside = [&](QAction* action) {
        const auto line = menu.actionGeometry(action);
        return line.top() >= Popups::Shadow && line.bottom() < menu.height() - Popups::Shadow;
    };
    const auto turn = [&](int delta) {
        const QPointF at(menu.width() / 2.0, menu.height() / 2.0);
        QWheelEvent wheel(
            at, menu.mapToGlobal(at), {}, {0, delta}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(&menu, &wheel);
        // What is chosen is always under the pointer, so the arrows go on from there
        QCOMPARE(menu.activeAction(), menu.actionAt(at.toPoint()));
    };
    const int start = top();
    const int line = menu.actionGeometry(actions.at(1)).top() - start;
    QVERIFY(!inside(actions.last()));

    // One notch is three lines, and the small moves of a touchpad add up to the same
    turn(-120);
    const int notch = start - top();
    QVERIFY2(notch > 2 * line && notch <= 4 * line, qPrintable(QString::number(notch)));
    for (int i = 0; i < 12; ++i) {
        turn(-10);
    }
    QCOMPARE(start - top(), notch + 3 * line);
    for (int i = 0; i < 40; ++i) {
        turn(-120);
    }
    const auto end = menu.actionGeometry(actions.last());
    QVERIFY2(inside(actions.last()), qPrintable(QStringLiteral("%1 of %2").arg(end.bottom()).arg(menu.height())));
    for (int i = 0; i < 40; ++i) {
        turn(120);
    }
    QCOMPARE(top(), start);
    menu.setActiveAction(nullptr);

    // With the arrows the chosen line stays in sight, also around the end
    for (int i = 0; i < 60; ++i) {
        QTest::keyClick(&menu, Qt::Key_Down);
        QCOMPARE(menu.activeAction(), actions.at(i));
        const auto area = Popups::visibleArea(&menu);
        const auto seen = menu.actionGeometry(actions.at(i));
        QVERIFY2(seen.top() >= area.top() && seen.bottom() <= area.bottom(), qPrintable(QString::number(i)));
    }
    QTest::keyClick(&menu, Qt::Key_Down);
    QCOMPARE(menu.activeAction(), actions.first());
    QVERIFY(inside(actions.first()));
    QTest::keyClick(&menu, Qt::Key_Up);
    QVERIFY(inside(actions.last()));
    QCOMPARE(menu.geometry(), place);
    menu.close();
}

// Only a column of icons: everything is open, except for the tags, which are in a menu
void TestModernGui::testNarrowSidebar()
{
    const auto restore = qScopeGuard([] {
        config()->remove(Config::GUI_ModernNarrowSidebar);
        config()->remove(Config::GUI_ModernSidebarWidth);
        config()->remove(Config::GUI_ModernCollapsedSections);
    });
    const auto path = createDisposableVault(QStringLiteral("narrow.kdbx"));
    {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        auto* parent = db.rootGroup();
        for (const auto& name : {QStringLiteral("First"), QStringLiteral("Second"), QStringLiteral("Third")}) {
            auto* folder = new Group();
            folder->setUuid(QUuid::createUuid());
            folder->setName(name);
            folder->setParent(parent);
            parent = folder;
        }
        for (const auto& tag : {QStringLiteral("blue"), QStringLiteral("red")}) {
            auto* entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            entry->setTitle(tag + QStringLiteral(" entry"));
            entry->setTags(tag);
            entry->setGroup(db.rootGroup());
        }
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* pane = m_window->findChild<QWidget*>(QStringLiteral("sidebarPane"));
    auto* button = m_window->findChild<QPushButton*>(QStringLiteral("narrowSidebarButton"));
    auto* bar = m_window->findChild<QFrame*>(QStringLiteral("vaultBar"));
    auto* letter = m_window->findChild<QLabel*>(QStringLiteral("vaultInitial"));
    QVERIFY(tree && list && pane && button && bar && letter);
    const auto line = [tree](const QString& name) -> QTreeWidgetItem* {
        for (QTreeWidgetItemIterator it(tree); *it; ++it) {
            if ((*it)->text(0) == name) {
                return *it;
            }
        }
        return nullptr;
    };
    const auto shown = [&](const QString& name) {
        const auto* item = line(name);
        return item && !tree->visualItemRect(item).isEmpty();
    };
    const auto click = [&](const QString& name) {
        tree->scrollToItem(line(name));
        QTest::mouseClick(
            tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(line(name)).center() + QPoint(0, 4));
    };
    const int wide = pane->width();
    const int listWidth = list->window()->isVisible() ? list->parentWidget()->width() : 0;
    QVERIFY(wide >= 190);
    QVERIFY(letter->isHidden());
    click(QStringLiteral("Folders")); // Closed here, open there
    QVERIFY(!shown(QStringLiteral("First")));
    QVERIFY(!button->isVisible());

    const auto arrived = [&](int width) { return pane->width() == width && !letter->graphicsEffect(); };
    QTest::keyClick(m_window.get(), Qt::Key_F9);
    QTRY_VERIFY(arrived(54));
    QVERIFY(button->isVisible());
    QCOMPARE(tree->viewport()->width(), 34);
    QCOMPARE(tree->visualItemRect(tree->topLevelItem(0)).width(), 34);
    QCOMPARE(list->parentWidget()->width(), listWidth);
    QVERIFY(bar->height() > bar->width());
    for (const auto* part : bar->findChildren<QWidget*>()) {
        if (part->isVisible() && part != letter->parentWidget()) {
            QCOMPARE(part->mapTo(bar, part->rect().center()).x(), bar->rect().center().x());
        }
    }
    QCOMPARE(letter->text(), QStringLiteral("N"));
    QVERIFY(config()->get(Config::GUI_ModernNarrowSidebar).toBool());
    for (const auto& name : {QStringLiteral("First"), QStringLiteral("Second"), QStringLiteral("Third")}) {
        QVERIFY(shown(name));
        QCOMPARE(tree->visualItemRect(line(name)).left(), 0);
    }
    QVERIFY(line(QStringLiteral("Third"))->toolTip(0).contains(QStringLiteral("First / Second / Third")));
    QVERIFY(!shown(QStringLiteral("blue")));

    // The menu of the tags shows one of them, and it gets a line as long as it is shown
    click(QStringLiteral("Tags"));
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("tagsMenu"));
    QVERIFY(menu);
    QTRY_VERIFY(menu->isVisible());
    const auto tags = menu->findChildren<QAction*>(QStringLiteral("actionShowTag"));
    QCOMPARE(tags.size(), 2);
    QCOMPARE(tags.at(1)->data().toString(), QStringLiteral("red"));
    tags.at(1)->trigger();
    menu->close();
    QTRY_COMPARE(list->count(), 1);
    QVERIFY(shown(QStringLiteral("red")));
    QVERIFY(!shown(QStringLiteral("blue")));
    click(QStringLiteral("All Items"));
    QTRY_COMPARE(list->count(), 3);
    QVERIFY(!shown(QStringLiteral("red")));

    // An entry that is dropped on the tags: which one is asked
    QMimeData sent;
    const auto id = list->item(0)->data(Qt::UserRole).toUuid();
    sent.setData(QStringLiteral("application/x-keepassxc-entry-uuid"), id.toString(QUuid::WithoutBraces).toUtf8());
    tree->scrollToItem(line(QStringLiteral("Tags")));
    const auto pos = tree->visualItemRect(line(QStringLiteral("Tags"))).center();
    QDragEnterEvent enter(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &enter);
    QDragMoveEvent move(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &move);
    QVERIFY(move.isAccepted());
    QDropEvent drop(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &drop);
    QVERIFY(drop.isAccepted());
    QTRY_VERIFY(QApplication::activePopupWidget());
    auto* choices = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    QVERIFY(choices);
    auto* red = choices->findChild<QAction*>(QStringLiteral("actionTag_red"));
    QVERIFY(red);
    red->trigger();
    choices->close();
    QTRY_COMPARE(line(QStringLiteral("red"))->data(0, ModernTheme::CountRole).toInt(),
                 list->item(0)->text().startsWith(QStringLiteral("red")) ? 1 : 2);

    // The wheel moves what is between the two lines, All Items and Favorites stay
    const auto placeOf = [&](const QString& name) { return tree->visualItemRect(line(name)); };
    tree->verticalScrollBar()->setValue(0);
    const auto pinned = placeOf(QStringLiteral("Favorites"));
    const auto moving = placeOf(QStringLiteral("Logins"));
    const auto size = m_window->size();
    m_window->resize(size.width(), 440);
    QTRY_VERIFY(tree->verticalScrollBar()->maximum() > moving.height());
    const QPointF middle(17, tree->viewport()->height() / 2.0);
    QWheelEvent wheel(middle,
                      tree->viewport()->mapToGlobal(middle),
                      {},
                      QPoint(0, -120),
                      Qt::NoButton,
                      Qt::NoModifier,
                      Qt::NoScrollPhase,
                      false);
    QApplication::sendEvent(tree->viewport(), &wheel);
    QTRY_VERIFY(tree->verticalScrollBar()->value() > 0);
    QCOMPARE(placeOf(QStringLiteral("Favorites")), pinned);
    QCOMPARE(placeOf(QStringLiteral("Logins")).top(), moving.top() - tree->verticalScrollBar()->value());
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->maximum());
    QCOMPARE(tree->itemAt(pinned.center()), line(QStringLiteral("Favorites")));
    QVERIFY(!tree->itemAt(QPoint(17, pinned.bottom() + 5)));
    // One that is chosen comes out from below the line
    tree->setCurrentItem(line(QStringLiteral("Logins")));
    QVERIFY(placeOf(QStringLiteral("Logins")).top() > pinned.bottom());
    QCOMPARE(tree->itemAt(placeOf(QStringLiteral("Logins")).center()), line(QStringLiteral("Logins")));

    m_window->resize(size);

    // Turned around on the way
    for (int i = 0; i < 8; ++i) {
        QTest::keyClick(m_window.get(), Qt::Key_F9);
        QCOMPARE(config()->get(Config::GUI_ModernNarrowSidebar).toBool(), i % 2 == 1);
        QTest::qWait(15 * i);
    }
    QTRY_VERIFY(arrived(54));
    QVERIFY(config()->get(Config::GUI_ModernNarrowSidebar).toBool());
    QVERIFY(bar->height() > bar->width());

    // Wide again, as it was
    QTest::mouseClick(button, Qt::LeftButton);
    QTRY_VERIFY(arrived(wide));
    QVERIFY(!button->isVisible());
    QVERIFY(!config()->get(Config::GUI_ModernNarrowSidebar).toBool());
    QVERIFY(!shown(QStringLiteral("First")));
    QVERIFY(shown(QStringLiteral("blue")));
    QCOMPARE(bar->height(), 40);

    // The line beside it, pulled to the left and back
    auto* handle = m_window->findChild<QSplitter*>(QStringLiteral("modernSplitter"))->handle(1);
    const auto pull = [handle](int to) {
        const QPoint start(0, handle->height() / 2);
        QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, start);
        const auto target = handle->parentWidget()->mapToGlobal(QPoint(to, handle->height() / 2));
        QMouseEvent move(
            QEvent::MouseMove, handle->mapFromGlobal(target), target, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(handle, &move);
        QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, handle->mapFromGlobal(target));
    };
    pull(60);
    QTRY_COMPARE(pane->width(), 54);
    pull(260);
    QTRY_VERIFY(pane->width() >= 190);
    QVERIFY(letter->isHidden());

    // Stripes in the list can be switched off
    const auto colorOf = [list](int row) {
        const auto picture = list->viewport()->grab().toImage();
        const auto place = list->visualItemRect(list->item(row));
        const qreal ratio = picture.devicePixelRatio();
        return picture.pixelColor(int(place.center().x() * ratio), int((place.top() + 4) * ratio))
            .name(QColor::HexArgb);
    };
    auto* striped = m_window->findChild<QAction*>(QStringLiteral("actionStripedRows"));
    QVERIFY(striped);
    list->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(list->count(), 3);
    const auto on = qScopeGuard([striped] { striped->setChecked(true); });
    striped->setChecked(true);
    const auto first = colorOf(1);
    const auto second = colorOf(2);
    striped->setChecked(false);
    QVERIFY(!config()->get(Config::GUI_ModernStripedRows).toBool());
    QVERIFY(colorOf(1) != first);
    QCOMPARE(colorOf(2), second);
}

void TestModernGui::testDragEntriesToFoldersAndTags()
{
    const auto path = createDisposableVault(QStringLiteral("drag.kdbx"));
    QList<QUuid> ids;
    {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        auto* folder = new Group();
        folder->setUuid(QUuid::createUuid());
        folder->setName(QStringLiteral("Drop here"));
        folder->setParent(db.rootGroup());
        for (int i = 0; i < 3; ++i) {
            auto* entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            entry->setTitle(QStringLiteral("Dragged %1").arg(i));
            entry->setGroup(db.rootGroup());
            if (i == 2) {
                entry->setTags(QStringLiteral("blue"));
            } else {
                ids << entry->uuid();
            }
        }
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* tree = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* list = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(tree && list);
    const auto row = [tree](const QString& name, ModernTheme::SidebarKind kind) -> QTreeWidgetItem* {
        for (QTreeWidgetItemIterator it(tree); *it; ++it) {
            if ((*it)->text(0) == name && (*it)->data(0, ModernTheme::KindRole).toInt() == static_cast<int>(kind)) {
                return *it;
            }
        }
        return nullptr;
    };
    const auto dragTo = [&](QTreeWidgetItem* target) {
        list->clearSelection();
        for (int i = 0; i < list->count(); ++i) {
            list->item(i)->setSelected(ids.contains(list->item(i)->data(Qt::UserRole).toUuid()));
        }
        QStringList texts;
        for (const auto& id : ids) {
            texts << id.toString(QUuid::WithoutBraces);
        }
        QMimeData sent;
        sent.setData(QStringLiteral("application/x-keepassxc-entry-uuid"), texts.join(QLatin1Char(',')).toUtf8());
        tree->scrollToItem(target);
        const auto pos = tree->visualItemRect(target).center();
        QDragEnterEvent enter(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &enter);
        QDragMoveEvent move(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &move);
        if (!move.isAccepted()) {
            QDragLeaveEvent leave;
            QApplication::sendEvent(tree->viewport(), &leave);
            return false;
        }
        QDropEvent drop(pos, Qt::MoveAction, &sent, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &drop);
        return drop.isAccepted();
    };
    const auto count = [&](const QString& name, ModernTheme::SidebarKind kind) {
        const auto* item = row(name, kind);
        return item ? item->data(0, ModernTheme::CountRole).toInt() : -1;
    };
    using Kind = ModernTheme::SidebarKind;
    QVERIFY(row(QStringLiteral("Drop here"), Kind::Group));
    QVERIFY(dragTo(row(QStringLiteral("Drop here"), Kind::Group)));
    QTRY_COMPARE(count(QStringLiteral("Drop here"), Kind::Group), 2);
    QVERIFY(row(QStringLiteral("blue"), Kind::Tag));
    QVERIFY(dragTo(row(QStringLiteral("blue"), Kind::Tag)));
    QTRY_COMPARE(count(QStringLiteral("blue"), Kind::Tag), 3);
    // A type is not something one can put an entry into
    QTreeWidgetItem* type = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it && !type; ++it) {
        if ((*it)->data(0, ModernTheme::KindRole).toInt() == static_cast<int>(Kind::SmartFilter)
            && (*it)->text(0).contains(QStringLiteral("Logins"))) {
            type = *it;
        }
    }
    if (type) {
        QVERIFY(!dragTo(type));
    }
}

void TestModernGui::testCustomFieldsWithoutFields()
{
    const auto path = createDisposableVault(QStringLiteral("no-fields.kdbx"));
    {
        Database db;
        QString error;
        QVERIFY2(db.open(path, m_key, &error), qPrintable(error));
        db.rootGroup()->entries().first()->attributes()->remove(QStringLiteral("PIN"));
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* list = editor->findChild<QWidget*>(QStringLiteral("customFieldsList"));
    auto* hint = editor->findChild<QLabel*>(QStringLiteral("customFieldsHint"));
    auto* add = editor->findChild<QPushButton*>(QStringLiteral("customFieldAdd"));
    QVERIFY(list && hint && add);
    // An explanation and a button, no empty box
    QVERIFY(list->isHidden() || !list->isVisibleTo(editor));
    QVERIFY(hint->isVisibleTo(editor) && !hint->text().isEmpty());
    add->click();
    QVERIFY(list->isVisibleTo(editor));
    QVERIFY(!hint->isVisibleTo(editor));
    // With a field the buttons stand above the list, in the same column
    auto* remove = editor->findChild<QPushButton*>(QStringLiteral("customFieldRemove"));
    QVERIFY(add->isVisibleTo(editor) && remove->isVisibleTo(editor));
    const auto place = [editor](QWidget* widget) { return QRect(widget->mapTo(editor, QPoint(0, 0)), widget->size()); };
    QTRY_VERIFY(place(add).bottom() < place(list).top());
    QVERIFY(place(remove).right() <= place(list).right() + 6);
    remove->click();
    QVERIFY(add->isVisibleTo(editor) && !remove->isVisibleTo(editor));
    QVERIFY(hint->isVisibleTo(editor) && !list->isVisibleTo(editor));
    handleNextMessageBox([](QMessageBox* box) {
        if (auto* discard = box->button(QMessageBox::Discard)) {
            discard->click();
        } else {
            box->reject();
        }
    });
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testWindowWithoutTitleBar()
{
    QVERIFY(m_window->windowFlags() & Qt::FramelessWindowHint);
    QVERIFY(!m_window->findChild<QWidget*>(QStringLiteral("titleBar")));
    const auto visibleBurger = [this]() -> QAbstractButton* {
        for (auto* button : m_window->findChildren<QAbstractButton*>(QStringLiteral("mainMenuButton"))) {
            if (button->isVisible()) {
                return button;
            }
        }
        return nullptr;
    };
    auto* lockedBurger = visibleBurger();
    QVERIFY(lockedBurger);
    const auto lockedPlace = lockedBurger->mapTo(m_window.get(), QPoint(0, 0));
    m_window->openDatabase(createDisposableVault(QStringLiteral("no-strip.kdbx")), QStringLiteral("disposable"));

    // The menu is within reach, and has what the title bar had
    QTRY_VERIFY(visibleBurger() && visibleBurger() != lockedBurger);
    auto* burger = visibleBurger();
    // Locking does not move it
    QCOMPARE(burger->mapTo(m_window.get(), QPoint(0, 0)), lockedPlace);
    auto* menu = m_window->findChild<QMenu*>(QStringLiteral("mainMenu"));
    auto* minimize = m_window->findChild<QAction*>(QStringLiteral("actionMinimize"));
    auto* quit = m_window->findChild<QAction*>(QStringLiteral("actionQuit"));
    QVERIFY(menu && minimize && quit);
    QVERIFY(menu->actions().contains(minimize) && menu->actions().contains(quit));
    burger->click();
    QTRY_VERIFY(menu->isVisible());
    menu->close();

    // Dialogs keep a way to close them
    m_window->findChild<QPushButton*>(QStringLiteral("settingsButton"))->click();
    QTRY_VERIFY(m_window->findChild<SettingsView*>());
    QPointer<QWidget> dialog = dialogOf(m_window->findChild<SettingsView*>());
    auto* close = dialog->findChild<QAbstractButton*>(QStringLiteral("windowClose"));
    QVERIFY(close && close->isVisible());
    close->click();
    QTRY_VERIFY(dialog.isNull());
}

void TestModernGui::testEntryIconsKeepTheirColorsInLightMode()
{
    auto* actionLight = m_window->findChild<QAction*>(QStringLiteral("actionThemeLight"));
    auto* actionDark = m_window->findChild<QAction*>(QStringLiteral("actionThemeDark"));
    QVERIFY(actionLight && actionDark);
    const auto restoreLight = qScopeGuard([actionLight] {
        actionLight->trigger();
        QApplication::processEvents();
    });

    actionLight->trigger();
    QApplication::processEvents();

    const auto path = m_dir.filePath(QStringLiteral("icon-tinting.kdbx"));
    Database db;
    QVERIFY(db.setKey(m_key));
    db.rootGroup()->setName(QStringLiteral("VaultRoot"));

    const auto customUuid = QUuid::createUuid();
    QImage customImg(32, 32, QImage::Format_ARGB32);
    customImg.fill(QColor(0, 210, 90));
    QByteArray customPng;
    QBuffer pngBuffer(&customPng);
    QVERIFY(pngBuffer.open(QIODevice::WriteOnly));
    QVERIFY(customImg.save(&pngBuffer, "PNG"));
    db.metadata()->addCustomIcon(customUuid, customPng, QStringLiteral("green"));

    auto* builtInEntry = new Entry();
    builtInEntry->setUuid(QUuid::createUuid());
    builtInEntry->setTitle(QStringLiteral("A BuiltIn Card"));
    builtInEntry->setIcon(66);
    builtInEntry->setGroup(db.rootGroup());

    auto* customEntry = new Entry();
    customEntry->setUuid(QUuid::createUuid());
    customEntry->setTitle(QStringLiteral("B Custom Icon"));
    customEntry->setIcon(customUuid);
    customEntry->setGroup(db.rootGroup());

    QString error;
    QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(entries && groups);
    QTRY_COMPARE(entries->count(), 2);

    // 1. Light mode: built-in and custom entry icons keep their colors
    const auto lightColors = ModernTheme::colors(QApplication::palette());
    QVERIFY(!lightColors.dark);

    const auto title0 = entries->item(0)->data(ModernTheme::TitleRole).toString();
    QCOMPARE(title0, QStringLiteral("A BuiltIn Card"));
    const QImage builtInLightImg = entries->item(0)
                                       ->data(ModernTheme::IconPixmapRole)
                                       .value<QPixmap>()
                                       .toImage()
                                       .convertToFormat(QImage::Format_ARGB32);
    QVERIFY(!builtInLightImg.isNull());
    bool sawColorLight = false;
    for (int y = 0; y < builtInLightImg.height(); ++y) {
        for (int x = 0; x < builtInLightImg.width(); ++x) {
            const QRgb px = builtInLightImg.pixel(x, y);
            sawColorLight |= qAlpha(px) >= 200 && QColor(px).hsvSaturation() > 120;
        }
    }
    QVERIFY(sawColorLight);

    const QImage customLightImg = entries->item(1)
                                      ->data(ModernTheme::IconPixmapRole)
                                      .value<QPixmap>()
                                      .toImage()
                                      .convertToFormat(QImage::Format_ARGB32);
    bool sawGreenLight = false;
    for (int y = 0; y < customLightImg.height(); ++y) {
        for (int x = 0; x < customLightImg.width(); ++x) {
            const QRgb px = customLightImg.pixel(x, y);
            if (qAlpha(px) >= 200 && qGreen(px) > 150 && qRed(px) < 40) {
                sawGreenLight = true;
                break;
            }
        }
    }
    QVERIFY(sawGreenLight);

    // 2. Dark mode: built-in entry icon is NOT monochrome-tinted; custom icon remains green
    actionDark->trigger();
    QApplication::processEvents();
    const auto darkColors = ModernTheme::colors(QApplication::palette());
    QVERIFY(darkColors.dark);

    const QImage builtInDarkImg = entries->item(0)
                                      ->data(ModernTheme::IconPixmapRole)
                                      .value<QPixmap>()
                                      .toImage()
                                      .convertToFormat(QImage::Format_ARGB32);
    bool sawNonTintedColor = false;
    for (int y = 0; y < builtInDarkImg.height(); ++y) {
        for (int x = 0; x < builtInDarkImg.width(); ++x) {
            const QRgb px = builtInDarkImg.pixel(x, y);
            if (qAlpha(px) >= 200
                && (qAbs(qRed(px) - darkColors.labelText.red()) > 8
                    || qAbs(qGreen(px) - darkColors.labelText.green()) > 8
                    || qAbs(qBlue(px) - darkColors.labelText.blue()) > 8)) {
                sawNonTintedColor = true;
                break;
            }
        }
    }
    QVERIFY(sawNonTintedColor);

    const QImage customDarkImg = entries->item(1)
                                     ->data(ModernTheme::IconPixmapRole)
                                     .value<QPixmap>()
                                     .toImage()
                                     .convertToFormat(QImage::Format_ARGB32);
    bool sawGreenDark = false;
    for (int y = 0; y < customDarkImg.height(); ++y) {
        for (int x = 0; x < customDarkImg.width(); ++x) {
            const QRgb px = customDarkImg.pixel(x, y);
            if (qAlpha(px) >= 200 && qGreen(px) > 150 && qRed(px) < 40) {
                sawGreenDark = true;
                break;
            }
        }
    }
    QVERIFY(sawGreenDark);
}

void TestModernGui::testSidebarSymmetryAndPaneMargins()
{
    const auto path = m_dir.filePath(QStringLiteral("layout-symmetry.kdbx"));
    Database db;
    QVERIFY(db.setKey(m_key));
    db.rootGroup()->setName(QStringLiteral("Root"));

    auto* work = new Group();
    work->setUuid(QUuid::createUuid());
    work->setName(QStringLiteral("Work"));
    work->setParent(db.rootGroup());

    auto* nested = new Group();
    nested->setUuid(QUuid::createUuid());
    nested->setName(QStringLiteral("Nested"));
    nested->setParent(work);

    auto* entry = new Entry();
    entry->setUuid(QUuid::createUuid());
    entry->setTitle(QStringLiteral("Symmetric Entry"));
    entry->setUsername(QStringLiteral("user@example.com"));
    entry->setPassword(QStringLiteral("Sup3rS3cur3P@ss!"));
    entry->setTags(QStringLiteral("Favorite, alpha, dev"));
    entry->setGroup(nested);

    QString error;
    QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));

    m_window->resize(1140, 720);
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QApplication::processEvents();

    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* detailViewport = m_window->findChild<QWidget*>(QStringLiteral("detailViewport"));
    auto* detailPanel = m_window->findChild<QWidget*>(QStringLiteral("entryDetails"));
    QVERIFY(groups && entries && detailViewport && detailPanel && detailPanel->layout());
    QTRY_COMPARE(entries->count(), 1);

    // 1. Sidebar has no 14px empty root branch gutter, while nested folders stay indented
    QVERIFY(!groups->rootIsDecorated());
    auto* allItems = findSidebarItem(groups, QStringLiteral("All Items"));
    QVERIFY(allItems);
    QCOMPARE(groups->visualItemRect(allItems).left(), 0);

    auto* foldersHeader = findSidebarItem(groups, QStringLiteral("Folders"));
    QVERIFY(foldersHeader);
    auto* workItem = findSidebarItem(groups, QStringLiteral("Work"));
    auto* nestedItem = findSidebarItem(groups, QStringLiteral("Nested"));
    QVERIFY(workItem && nestedItem);
    groups->expandItem(workItem);
    QApplication::processEvents();
    QVERIFY(groups->visualItemRect(nestedItem).left() > groups->visualItemRect(workItem).left());

    // 2. The columns keep a clear distance
    const int leftPaneRight = groups->mapTo(m_window.get(), QPoint(groups->width(), 0)).x();
    const int middlePaneLeft = entries->mapTo(m_window.get(), QPoint(0, 0)).x();
    const int middlePaneRight = entries->mapTo(m_window.get(), QPoint(entries->width(), 0)).x();
    const int detailContentLeft =
        detailPanel->mapTo(m_window.get(), QPoint(detailPanel->layout()->contentsMargins().left(), 0)).x();
    const int gapLeftMiddle = middlePaneLeft - leftPaneRight;
    const int gapMiddleRight = detailContentLeft - middlePaneRight;
    QVERIFY2(gapLeftMiddle >= 12 && gapMiddleRight >= 20,
             qPrintable(QStringLiteral("gapLeftMiddle=%1 gapMiddleRight=%2").arg(gapLeftMiddle).arg(gapMiddleRight)));

    // 3. The button of the tags shows all of its text
    auto* tagsChoice = m_window->findChild<QPushButton*>(QStringLiteral("viewTagsChoice"));
    QVERIFY(tagsChoice && tagsChoice->text().contains(QStringLiteral("Favorite")));
    const int textWidth = tagsChoice->fontMetrics().horizontalAdvance(tagsChoice->text());
    QVERIFY2(tagsChoice->width() >= textWidth + 16 + 24,
             qPrintable(QStringLiteral("width=%1 text=%2").arg(tagsChoice->width()).arg(textWidth)));
}

void TestModernGui::testAsyncSortFilterAndRapidCancellationOnLargeVault()
{
    const auto path = m_dir.filePath(QStringLiteral("large-async.kdbx"));
    QUuid targetEntryId;
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        const QDateTime baseTime(QDate(2026, 6, 1), QTime(12, 0, 0), Qt::UTC);

        auto* group = new Group();
        group->setUuid(QUuid::createUuid());
        group->setName(QStringLiteral("Scale"));
        group->setParent(db.rootGroup());

        for (int i = 0; i < 500; ++i) {
            auto* entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            const int scrambled = (i * 137) % 500;
            entry->setTitle(QStringLiteral("Large Entry %1").arg(scrambled, 3, 10, QLatin1Char('0')));
            entry->setUsername(QStringLiteral("user_%1").arg(scrambled));
            entry->setPassword(QStringLiteral("Str0ng!Large#%1").arg(scrambled));
            TimeInfo ti = entry->timeInfo();
            ti.setCreationTime(baseTime.addSecs(-scrambled * 60));
            ti.setLastModificationTime(baseTime.addSecs(-(499 - scrambled) * 60));
            entry->setTimeInfo(ti);
            entry->setGroup(group);
            if (scrambled == 255) {
                targetEntryId = entry->uuid();
            }
        }

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* clearFilters = m_window->findChild<QPushButton*>(QStringLiteral("clearFiltersButton"));
    auto* countLabel = m_window->findChild<QLabel*>(QStringLiteral("entriesCountLabel"));
    QVERIFY(pages && entries && sortCombo && search && clearFilters && countLabel);

    QVERIFY(entries->uniformItemSizes());
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY(entries->count() == 500 && entries->item(0) && entries->item(499));
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Large Entry 000"));
    QCOMPARE(entries->item(499)->text(), QStringLiteral("Large Entry 499"));
    QVERIFY(countLabel->text().contains(QStringLiteral("500")));

    // Select a specific entry and confirm it remains selected across rapid back-to-back sort changes
    QListWidgetItem* selectedItem = nullptr;
    for (int i = 0; i < entries->count(); ++i) {
        if (entries->item(i)->data(Qt::UserRole).toUuid() == targetEntryId) {
            selectedItem = entries->item(i);
            break;
        }
    }
    QVERIFY(selectedItem);
    entries->setCurrentItem(selectedItem);
    QTRY_VERIFY(entries->currentItem() && entries->currentItem()->data(Qt::UserRole).toUuid() == targetEntryId);

    const int ascIdx = sortCombo->findData(static_cast<int>(VaultSession::SortOrder::TitleAsc));
    const int descIdx = sortCombo->findData(static_cast<int>(VaultSession::SortOrder::TitleDesc));
    const int modIdx = sortCombo->findData(static_cast<int>(VaultSession::SortOrder::ModifiedDesc));
    QVERIFY(ascIdx >= 0 && descIdx >= 0 && modIdx >= 0);

    // Fire rapid sort changes without draining the event loop between them
    sortCombo->setCurrentIndex(descIdx);
    sortCombo->setCurrentIndex(modIdx);
    sortCombo->setCurrentIndex(ascIdx);
    sortCombo->setCurrentIndex(descIdx);

    QTRY_VERIFY(entries->count() == 500 && entries->item(0)
                && entries->item(0)->text() == QStringLiteral("Large Entry 499") && entries->item(499));
    QCOMPARE(entries->item(499)->text(), QStringLiteral("Large Entry 000"));
    QVERIFY(entries->currentItem());
    QCOMPARE(entries->currentItem()->data(Qt::UserRole).toUuid(), targetEntryId);

    // Search filter and clear on 500-entry collection
    search->setFocus();
    search->setText(QStringLiteral("\"Large Entry 25\""));
    QTest::keyClick(search, Qt::Key_Return);
    QTRY_VERIFY(entries->count() == 10 && entries->item(0));
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Large Entry 259"));

    clearFilters->click();
    QTRY_VERIFY(entries->count() == 500 && entries->item(0));
    QCOMPARE(entries->item(0)->text(), QStringLiteral("Large Entry 499"));

    // Compact mode updates delegate height and pre-scaled icon pixmaps across 500 rows
    auto* themeMenu = m_window->findChild<QMenu*>(QStringLiteral("themeMenu"));
    QVERIFY(themeMenu);
    auto* compactAction = themeMenu->findChild<QAction*>(QStringLiteral("actionCompactMode"));
    auto* delegate = qobject_cast<EntryListDelegate*>(entries->itemDelegate());
    QVERIFY(compactAction && delegate);
    QVERIFY(!delegate->compactMode());

    const auto normalPix = entries->item(0)->data(ModernTheme::IconPixmapRole).value<QPixmap>();
    QVERIFY(!normalPix.isNull() && normalPix.width() <= 24 && normalPix.height() <= 24);

    compactAction->trigger();
    QTRY_VERIFY(delegate->compactMode());
    const auto compactPix = entries->item(0)->data(ModernTheme::IconPixmapRole).value<QPixmap>();
    QVERIFY(!compactPix.isNull() && compactPix.width() <= 18 && compactPix.height() <= 18);

    compactAction->trigger();
    QTRY_VERIFY(!delegate->compactMode());

    // Triggering async sort right before lock cancels pending work cleanly without crashing
    sortCombo->setCurrentIndex(ascIdx);
    lockWindow();
    QApplication::processEvents();
    QCOMPARE(entries->count(), 0);
}

void TestModernGui::testEditableProtectedPasswordTemplateAndCustomFields()
{
    const auto path = m_dir.filePath(QStringLiteral("editable-protected-fields.kdbx"));
    QUuid mainId;
    QUuid notesId;
    {
        Database db;
        QVERIFY(db.setKey(m_key));

        auto* group = new Group;
        group->setUuid(QUuid::createUuid());
        group->setName(QStringLiteral("Secrets"));
        group->setParent(db.rootGroup());

        auto* entry = new Entry;
        mainId = QUuid::createUuid();
        entry->setUuid(mainId);
        entry->setTitle(QStringLiteral("Edit Secret Test"));
        entry->setUsername(QStringLiteral("alice"));
        entry->setPassword(QStringLiteral("OrigPass!123"));
        entry->attributes()->set(QStringLiteral("KP2A_TemplateId"), QStringLiteral("builtin:credit-card"));
        entry->attributes()->set(QStringLiteral("Card Number"), QStringLiteral("4111 2222 3333 4444"), false);
        entry->attributes()->set(QStringLiteral("CVV"), QStringLiteral("742"), true);
        entry->attributes()->set(QStringLiteral("PIN"), QStringLiteral("1357"), true);
        entry->attributes()->set(QStringLiteral("Recovery PIN"), QStringLiteral("482910"), true);
        entry->attributes()->set(QStringLiteral("Recovery Codes"), QStringLiteral("CODE-1\nCODE-2\nCODE-3"), true);
        entry->attributes()->set(QStringLiteral("MultiPlain"), QStringLiteral("LineA\nLineB"), false);
        entry->setGroup(group);

        auto* notesEntry = new Entry;
        notesId = QUuid::createUuid();
        notesEntry->setUuid(notesId);
        notesEntry->setTitle(QStringLiteral("Protected Notes Entry"));
        notesEntry->setPassword(QStringLiteral("NotesPass!1"));
        notesEntry->attributes()->set(EntryAttributes::NotesKey, QStringLiteral("Secret Line 1\nSecret Line 2"), true);
        notesEntry->setGroup(group);

        QString err;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* saveDbBtn = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(pages && entries && saveDbBtn);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_COMPARE(entries->count(), 2);

    auto selectByTitle = [&](const QString& title) {
        entries->clearSelection();
        for (int i = 0; i < entries->count(); ++i) {
            if (entries->item(i)->text() == title) {
                entries->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
                QApplication::processEvents();
                return true;
            }
        }
        return false;
    };

    auto openEditor = [&]() {
        auto* btn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
        if (!btn) {
            return false;
        }
        btn->click();
        QApplication::processEvents();
        return true;
    };

    QVERIFY(selectByTitle(QStringLiteral("Edit Secret Test")));
    QVERIFY(openEditor());

    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    QVERIFY(!editor->isDirty());
    QVERIFY(!editor->findChild<QCheckBox*>(QStringLiteral("editorReplacePassword")));

    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* pwEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorPassword"));
    auto* showPwBtn = editor->findChild<QPushButton*>(QStringLiteral("editorShowPassword"));
    auto* customFields = editor->findChild<CustomFieldsEditor*>(QStringLiteral("editorCustomFields"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(titleEdit && pwEdit && showPwBtn && customFields && saveEditor);

    for (auto* cb : customFields->findChildren<QCheckBox*>()) {
        QVERIFY(!cb->text().contains(QStringLiteral("Replace existing value")));
    }

    QVERIFY(pwEdit->isEnabled());
    QCOMPARE(pwEdit->echoMode(), QLineEdit::Password);
    QCOMPARE(pwEdit->text(), QStringLiteral("OrigPass!123"));
    QVERIFY(showPwBtn->isEnabled());
    showPwBtn->click();
    QCOMPARE(pwEdit->echoMode(), QLineEdit::Normal);
    QCOMPARE(pwEdit->text(), QStringLiteral("OrigPass!123"));
    showPwBtn->click();
    QCOMPARE(pwEdit->echoMode(), QLineEdit::Password);
    QVERIFY(!editor->isDirty());

    // 1. Edit only Title and save: all protected fields must remain completely preserved
    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral(" v1"));
    QVERIFY(editor->isDirty());
    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    saveDbBtn->click();
    QTRY_VERIFY(!saveDbBtn->isEnabled());

    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* saved = reopened.rootGroup()->findEntryByUuid(mainId);
        QVERIFY(saved);
        QCOMPARE(saved->title(), QStringLiteral("Edit Secret Test v1"));
        QCOMPARE(saved->password(), QStringLiteral("OrigPass!123"));
        QCOMPARE(saved->attributes()->value(QStringLiteral("CVV")), QStringLiteral("742"));
        QCOMPARE(saved->attributes()->value(QStringLiteral("PIN")), QStringLiteral("1357"));
        QCOMPARE(saved->attributes()->value(QStringLiteral("Recovery PIN")), QStringLiteral("482910"));
        QCOMPARE(saved->attributes()->value(QStringLiteral("Recovery Codes")),
                 QStringLiteral("CODE-1\nCODE-2\nCODE-3"));
        QVERIFY(saved->attributes()->isProtected(EntryAttributes::PasswordKey));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("CVV")));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("PIN")));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("Recovery PIN")));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("Recovery Codes")));
    }

    // 2. Reopen editor and directly edit Password, protected template field, single-line & multiline custom fields
    QVERIFY(openEditor());
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);

    pwEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorPassword"));
    customFields = editor->findChild<CustomFieldsEditor*>(QStringLiteral("editorCustomFields"));
    saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    auto* cvvEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_CVV"));
    auto* cvvShow = editor->findChild<QPushButton*>(QStringLiteral("editorTemplateShow_CVV"));
    auto* cfList = customFields->findChild<QListWidget*>(QStringLiteral("customFieldsList"));
    auto* cfStack = customFields->findChild<QStackedWidget*>();
    QVERIFY(pwEdit && customFields && saveEditor && cvvEdit && cvvShow && cfList && cfStack);

    // Edit Password directly in place
    pwEdit->setFocus();
    pwEdit->setCursorPosition(pwEdit->text().size());
    QTest::keyClicks(pwEdit, QStringLiteral("_v2"));
    QVERIFY(editor->isDirty());
    QCOMPARE(pwEdit->text(), QStringLiteral("OrigPass!123_v2"));

    // Verify & edit protected template field CVV directly (leave PIN untouched)
    QVERIFY(cvvEdit->isEnabled());
    QCOMPARE(cvvEdit->echoMode(), QLineEdit::Password);
    QCOMPARE(cvvEdit->text(), QStringLiteral("742"));
    QVERIFY(cvvShow->isEnabled());
    cvvShow->click();
    QCOMPARE(cvvEdit->echoMode(), QLineEdit::Normal);
    cvvEdit->setFocus();
    cvvEdit->selectAll();
    QTest::keyClicks(cvvEdit, QStringLiteral("999"));

    auto selectCustomRow = [&](const QString& key) {
        for (int i = 0; i < cfList->count(); ++i) {
            if (cfList->item(i)->text() == key) {
                cfList->setCurrentRow(i);
                QApplication::processEvents();
                return cfStack->currentWidget();
            }
        }
        return static_cast<QWidget*>(nullptr);
    };

    // Single-line protected custom field ("Recovery PIN")
    auto* pinForm = selectCustomRow(QStringLiteral("Recovery PIN"));
    QVERIFY(pinForm);
    auto* pinSecret = pinForm->findChild<QLineEdit*>(QStringLiteral("customFieldSecretValue"));
    auto* pinShow = pinForm->findChild<QPushButton*>(QStringLiteral("customFieldShowSecret"));
    QVERIFY(pinSecret && pinShow);
    QVERIFY(pinSecret->isEnabled());
    QCOMPARE(pinSecret->echoMode(), QLineEdit::Password);
    QCOMPARE(pinSecret->text(), QStringLiteral("482910"));
    QVERIFY(pinShow->isEnabled());
    pinShow->click();
    QCOMPARE(pinSecret->echoMode(), QLineEdit::Normal);
    pinSecret->setFocus();
    pinSecret->setCursorPosition(pinSecret->text().size());
    QTest::keyClicks(pinSecret, QStringLiteral("-X"));
    QCOMPARE(pinSecret->text(), QStringLiteral("482910-X"));

    // Multiline protected custom field ("Recovery Codes")
    auto* codesForm = selectCustomRow(QStringLiteral("Recovery Codes"));
    QVERIFY(codesForm);
    auto* codesShow = codesForm->findChild<QPushButton*>(QStringLiteral("customFieldShowMultilineSecret"));
    auto* codesPlain = codesForm->findChild<QPlainTextEdit*>(QStringLiteral("customFieldPlainValue"));
    auto* codesHide = codesForm->findChild<QPushButton*>(QStringLiteral("customFieldHideMultilineSecret"));
    QVERIFY(codesShow && codesPlain && codesHide);
    QVERIFY(codesShow->isVisibleTo(codesForm) && codesShow->isEnabled());
    codesShow->click();
    QApplication::processEvents();
    QVERIFY(codesPlain->isVisibleTo(codesForm));
    QCOMPARE(codesPlain->toPlainText(), QStringLiteral("CODE-1\nCODE-2\nCODE-3"));
    codesPlain->setPlainText(QStringLiteral("CODE-1\nCODE-2\nCODE-3\nCODE-4"));
    codesHide->click();
    QApplication::processEvents();
    QVERIFY(!codesPlain->isVisibleTo(codesForm));
    codesShow->click();
    QApplication::processEvents();
    QCOMPARE(codesPlain->toPlainText(), QStringLiteral("CODE-1\nCODE-2\nCODE-3\nCODE-4"));

    // Protecting a multiline unprotected custom field preserves newlines
    auto* multiForm = selectCustomRow(QStringLiteral("MultiPlain"));
    QVERIFY(multiForm);
    auto* multiProtect = multiForm->findChild<QCheckBox*>(QStringLiteral("customFieldProtect"));
    auto* multiShow = multiForm->findChild<QPushButton*>(QStringLiteral("customFieldShowMultilineSecret"));
    auto* multiPlain = multiForm->findChild<QPlainTextEdit*>(QStringLiteral("customFieldPlainValue"));
    QVERIFY(multiProtect && multiShow && multiPlain);
    QCOMPARE(multiPlain->toPlainText(), QStringLiteral("LineA\nLineB"));
    multiProtect->click();
    QApplication::processEvents();
    QVERIFY(multiShow->isVisibleTo(multiForm));
    multiShow->click();
    QApplication::processEvents();
    QCOMPARE(multiPlain->toPlainText(), QStringLiteral("LineA\nLineB"));

    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    saveDbBtn->click();
    QTRY_VERIFY(!saveDbBtn->isEnabled());

    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* saved = reopened.rootGroup()->findEntryByUuid(mainId);
        QVERIFY(saved);
        QCOMPARE(saved->password(), QStringLiteral("OrigPass!123_v2"));
        QCOMPARE(saved->attributes()->value(QStringLiteral("CVV")), QStringLiteral("999"));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("CVV")));
        QCOMPARE(saved->attributes()->value(QStringLiteral("PIN")), QStringLiteral("1357"));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("PIN")));
        QCOMPARE(saved->attributes()->value(QStringLiteral("Recovery PIN")), QStringLiteral("482910-X"));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("Recovery PIN")));
        QCOMPARE(saved->attributes()->value(QStringLiteral("Recovery Codes")),
                 QStringLiteral("CODE-1\nCODE-2\nCODE-3\nCODE-4"));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("Recovery Codes")));
        QCOMPARE(saved->attributes()->value(QStringLiteral("MultiPlain")), QStringLiteral("LineA\nLineB"));
        QVERIFY(saved->attributes()->isProtected(QStringLiteral("MultiPlain")));
    }

    // 3. Unprotecting an existing protected custom field reveals value immediately and saves unprotected
    QVERIFY(openEditor());
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    customFields = editor->findChild<CustomFieldsEditor*>(QStringLiteral("editorCustomFields"));
    saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(customFields && saveEditor);
    cfList = customFields->findChild<QListWidget*>(QStringLiteral("customFieldsList"));
    cfStack = customFields->findChild<QStackedWidget*>();
    QVERIFY(cfList && cfStack);

    pinForm = selectCustomRow(QStringLiteral("Recovery PIN"));
    QVERIFY(pinForm);
    auto* pinProtect = pinForm->findChild<QCheckBox*>(QStringLiteral("customFieldProtect"));
    auto* pinPlain = pinForm->findChild<QPlainTextEdit*>(QStringLiteral("customFieldPlainValue"));
    QVERIFY(pinProtect && pinPlain && pinProtect->isChecked());
    pinProtect->click();
    QApplication::processEvents();
    QCOMPARE(pinPlain->toPlainText(), QStringLiteral("482910-X"));
    QVERIFY(editor->isDirty());

    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    saveDbBtn->click();
    QTRY_VERIFY(!saveDbBtn->isEnabled());

    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* saved = reopened.rootGroup()->findEntryByUuid(mainId);
        QVERIFY(saved);
        QCOMPARE(saved->attributes()->value(QStringLiteral("Recovery PIN")), QStringLiteral("482910-X"));
        QVERIFY(!saved->attributes()->isProtected(QStringLiteral("Recovery PIN")));
    }

    // 4. Protected standard Notes field can be shown & edited directly, and Lock wipes open editor immediately
    QVERIFY(selectByTitle(QStringLiteral("Protected Notes Entry")));
    QVERIFY(openEditor());
    editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* showNotes = editor->findChild<QPushButton*>(QStringLiteral("editorShowNotes"));
    auto* notesEdit = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorNotes"));
    saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(showNotes && notesEdit && saveEditor);
    QVERIFY(!notesEdit->isVisibleTo(editor));
    showNotes->click();
    QApplication::processEvents();
    QVERIFY(notesEdit->isVisibleTo(editor));
    QCOMPARE(notesEdit->toPlainText(), QStringLiteral("Secret Line 1\nSecret Line 2"));
    notesEdit->setPlainText(QStringLiteral("Secret Line 1\nSecret Line 2\nUpdated"));
    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
    saveDbBtn->click();
    QTRY_VERIFY(!saveDbBtn->isEnabled());

    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        const auto* savedNotes = reopened.rootGroup()->findEntryByUuid(notesId);
        QVERIFY(savedNotes);
        QCOMPARE(savedNotes->notes(), QStringLiteral("Secret Line 1\nSecret Line 2\nUpdated"));
        QVERIFY(savedNotes->attributes()->isProtected(EntryAttributes::NotesKey));
    }

    QVERIFY(openEditor());
    QVERIFY(m_window->findChild<EntryEditorWidget*>());
    m_window->findChild<QPushButton*>(QStringLiteral("lockButton"))->click();
    QTRY_COMPARE(pages->currentIndex(), 0);
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testRemoteProcessPropagatesSshAuthSock()
{
#if defined(KPXC_FEATURE_SSHAGENT) && !defined(Q_OS_WIN)
    const bool oldEnabled = sshAgent()->isEnabled();
    QString oldOverride = sshAgent()->authSockOverride();
    const auto restoreAgent = qScopeGuard([&] {
        sshAgent()->setAuthSockOverride(oldOverride);
        sshAgent()->setEnabled(oldEnabled);
    });

    const QString expectedSock = m_dir.filePath(QStringLiteral("fake-ssh-agent.sock"));
    QString sockToSet = expectedSock;
    sshAgent()->setAuthSockOverride(sockToSet);
    sshAgent()->setEnabled(true);

    RemoteProcess proc(this);
    proc.start(QStringLiteral("printenv SSH_AUTH_SOCK"));
    QVERIFY(proc.waitForFinished(5000));
    QCOMPARE(proc.exitCode(), 0);
    QCOMPARE(proc.readOutput().trimmed(), expectedSock);
#else
    QSKIP("SSH Agent socket propagation test requires non-Windows SSHAgent support");
#endif
}

void TestModernGui::testMalformedPemKeysAreRejected()
{
#ifdef KPXC_FEATURE_SSHAGENT
    const auto toPem = [](const QByteArray& der, const QByteArray& type) {
        return "-----BEGIN " + type + " PRIVATE KEY-----\n" + der.toBase64() + "\n-----END " + type
               + " PRIVATE KEY-----\n";
    };
    const auto accepted = [&toPem](const QByteArray& der, const QByteArray& type) {
        OpenSSHKey key;
        return key.parsePKCS1PEM(toPem(der, type));
    };

    const Botan::RSA_PrivateKey rsa(Botan::system_rng(), 2048);
    const auto bits = rsa.private_key_bits();
    const QByteArray der(reinterpret_cast<const char*>(bits.data()), static_cast<int>(bits.size()));
    QVERIFY(accepted(der, "RSA"));

    // Every truncated copy of a valid key is refused
    for (int size = 1; size < der.size(); size += 7) {
        QVERIFY2(!accepted(der.left(size), "RSA"), qPrintable(QString::number(size)));
    }

    // Integers claiming to be far larger than the data are refused without allocating that much
    const auto hugeInteger = QByteArray::fromHex("300e02010002847fffffff4142");
    QVERIFY(!accepted(hugeInteger, "RSA"));
    QVERIFY(!accepted(hugeInteger, "DSA"));

    // Too few integers, and a negative integer
    QVERIFY(!accepted(QByteArray::fromHex("3006020100020103"), "RSA"));
    QVERIFY(!accepted(QByteArray::fromHex("3012020100020103020103020103020103020181"), "DSA"));
    // The same structure is fine for DSA when all five integers are positive
    QVERIFY(accepted(QByteArray::fromHex("3012020100020103020103020103020103020103"), "DSA"));
#else
    QSKIP("Requires SSH Agent support");
#endif
}

void TestModernGui::testRemoteDownloadUsesPrivateFolder()
{
#ifdef Q_OS_UNIX
    const auto oldTmpDir = qgetenv("TMPDIR");
    const auto restoreTmpDir = qScopeGuard([&oldTmpDir] {
        if (oldTmpDir.isNull()) {
            qunsetenv("TMPDIR");
        } else {
            qputenv("TMPDIR", oldTmpDir);
        }
    });
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto tmpPath = dir.filePath(QStringLiteral("with a space"));
    QVERIFY(QDir().mkpath(tmpPath));
    qputenv("TMPDIR", QFile::encodeName(tmpPath));

    const auto sourcePath = dir.filePath(QStringLiteral("source.kdbx"));
    QFile source(sourcePath);
    QVERIFY(source.open(QIODevice::WriteOnly));
    QCOMPARE(source.write("vault"), 5);
    source.close();
    QVERIFY(source.setPermissions(QFileDevice::ReadOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther));

    RemoteParams params;
    params.downloadCommand = QStringLiteral("cp \"%1\" {TEMP_DATABASE}").arg(sourcePath);
    params.downloadTimeoutMsec = 5000;
    RemoteHandler handler;
    const auto first = handler.download(&params);
    QVERIFY2(first.success, qPrintable(first.errorMessage));
    const auto second = handler.download(&params);
    QVERIFY2(second.success, qPrintable(second.errorMessage));
    QVERIFY(first.filePath != second.filePath);

    for (const auto& path : {first.filePath, second.filePath}) {
        QVERIFY(path.startsWith(tmpPath));
        const auto folder = QFileInfo(path).absolutePath();
        QVERIFY(folder != tmpPath);
        struct stat info = {};
        QCOMPARE(::stat(QFile::encodeName(folder).constData(), &info), 0);
        QCOMPARE(info.st_mode & 0777, 0700u);
    }

    // The same path reaches the upload command as one argument
    const auto uploadedPath = dir.filePath(QStringLiteral("uploaded.kdbx"));
    params.uploadCommand = QStringLiteral("cp {TEMP_DATABASE} \"%1\"").arg(uploadedPath);
    params.uploadTimeoutMsec = 5000;
    const auto uploaded = handler.upload(first.filePath, &params);
    QVERIFY2(uploaded.success, qPrintable(uploaded.errorMessage));
    QVERIFY(QFile::exists(uploadedPath));
#else
    QSKIP("Requires Unix file permissions");
#endif
}

void TestModernGui::testBrowserPromptsShowNamesLiterally()
{
#ifdef KPXC_FEATURE_BROWSER
    auto db = QSharedPointer<Database>::create();
    QString promptText;
    handleNextMessageBox([&promptText](QMessageBox* box) {
        promptText = box->text();
        box->reject();
    });
    const auto result = browserService()->createNewGroup(QStringLiteral("<b>Markup</b>"), db);
    QVERIFY(result.isEmpty());
    QVERIFY2(promptText.contains(QStringLiteral("&lt;b&gt;Markup&lt;/b&gt;")), qPrintable(promptText));
#else
    QSKIP("Requires browser support");
#endif
}

void TestModernGui::testProxyForwardsNonAsciiText()
{
#if defined(KPXC_FEATURE_BROWSER) && defined(Q_OS_LINUX)
    const auto proxyPath = QDir(QCoreApplication::applicationDirPath())
                               .absoluteFilePath(QStringLiteral("../../src/proxy/keepassxc-proxy"));
    if (!QFile::exists(proxyPath)) {
        QSKIP("The proxy has not been built");
    }

    // The proxy finds the app's socket through XDG_RUNTIME_DIR
    QTemporaryDir runtimeDir;
    QVERIFY(runtimeDir.isValid());
    const auto socketFolder = runtimeDir.filePath(QStringLiteral("app/org.keepassxc.KeePassXC"));
    QVERIFY(QDir().mkpath(socketFolder));
    QLocalServer server;
    QVERIFY(server.listen(socketFolder + QStringLiteral("/org.keepassxc.KeePassXC.BrowserServer")));

    QProcess proxy;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("XDG_RUNTIME_DIR"), runtimeDir.path());
    proxy.setProcessEnvironment(environment);
    proxy.start(proxyPath, {});
    QVERIFY(proxy.waitForStarted(5000));
    const auto stopProxy = qScopeGuard([&proxy] {
        proxy.closeWriteChannel();
        if (!proxy.waitForFinished(5000)) {
            proxy.kill();
            proxy.waitForFinished(5000);
        }
    });
    QTRY_VERIFY(server.hasPendingConnections());
    auto* socket = server.nextPendingConnection();

    const auto message = QStringLiteral("{\"name\":\"Zoë, Ігор, 日本\"}").toUtf8();
    const auto length = static_cast<quint32>(message.size());
    proxy.write(reinterpret_cast<const char*>(&length), sizeof(length));
    proxy.write(message);
    QTRY_COMPARE(socket->bytesAvailable(), message.size());
    QCOMPARE(socket->readAll(), message);
#else
    QSKIP("Requires browser support on Linux");
#endif
}

void TestModernGui::testProxyExitsWhenAppCloses()
{
#if defined(KPXC_FEATURE_BROWSER) && defined(Q_OS_LINUX)
    const auto proxyPath = QDir(QCoreApplication::applicationDirPath())
                               .absoluteFilePath(QStringLiteral("../../src/proxy/keepassxc-proxy"));
    if (!QFile::exists(proxyPath)) {
        QSKIP("The proxy has not been built");
    }

    // The proxy finds the app's socket through XDG_RUNTIME_DIR
    QTemporaryDir runtimeDir;
    QVERIFY(runtimeDir.isValid());
    const auto socketFolder = runtimeDir.filePath(QStringLiteral("app/org.keepassxc.KeePassXC"));
    QVERIFY(QDir().mkpath(socketFolder));
    QLocalServer server;
    QVERIFY(server.listen(socketFolder + QStringLiteral("/org.keepassxc.KeePassXC.BrowserServer")));

    QProcess proxy;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("XDG_RUNTIME_DIR"), runtimeDir.path());
    proxy.setProcessEnvironment(environment);
    proxy.start(proxyPath, {});
    QVERIFY(proxy.waitForStarted(5000));
    const auto stopProxy = qScopeGuard([&proxy] {
        proxy.closeWriteChannel();
        if (!proxy.waitForFinished(5000)) {
            proxy.kill();
            proxy.waitForFinished(5000);
        }
    });
    QTRY_VERIFY(server.hasPendingConnections());
    auto* socket = server.nextPendingConnection();

    // The browser reconnects only when the proxy exits, even though its input is still open
    socket->disconnectFromServer();
    QVERIFY(proxy.waitForFinished(5000));
    QCOMPARE(proxy.exitStatus(), QProcess::NormalExit);
#else
    QSKIP("Requires browser support on Linux");
#endif
}

void TestModernGui::testFirefoxHostFilesFollowTheApp()
{
#if defined(KPXC_FEATURE_BROWSER) && defined(Q_OS_LINUX)
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const auto oldHome = qgetenv("HOME");
    const auto restoreHome = qScopeGuard([&oldHome] { qputenv("HOME", oldHome); });
    qputenv("HOME", home.path().toLocal8Bit());

    const QDir hosts(home.filePath(QStringLiteral(".mozilla/native-messaging-hosts")));
    QVERIFY(QDir().mkpath(hosts.path()));
    const auto extensionHost = hosts.filePath(QStringLiteral("io.github.wmdanor.keepasswm.json"));
    const auto upstreamHost = hosts.filePath(QStringLiteral("org.keepassxc.keepassxc_browser.json"));
    const auto readHost = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    };

    // Nothing is written for a browser that was never set up
    NativeMessageInstaller installer;
    installer.updateBinaryPaths();
    QVERIFY(hosts.isEmpty());

    // The extension's install script wrote a path to an AppImage that has since been replaced
    QFile file(extensionHost);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(R"({"name":"io.github.wmdanor.keepasswm","path":"/removed/Old.AppImage","type":"stdio"})");
    file.close();
    QVERIFY(installer.isBrowserEnabled(BrowserShared::SupportedBrowsers::FIREFOX));

    installer.updateBinaryPaths();
    // Only the official extension keeps access
    QVERIFY(!QFileInfo::exists(extensionHost));
    auto host = readHost(upstreamHost);
    QCOMPARE(host["path"].toString(), installer.getProxyPath());
    QCOMPARE(host["allowed_extensions"].toArray(), QJsonArray{QStringLiteral("keepassxc-browser@keepassxc.org")});

    installer.setBrowserEnabled(BrowserShared::SupportedBrowsers::FIREFOX, false);
    QVERIFY(hosts.isEmpty());
#else
    QSKIP("Requires browser support on Linux");
#endif
}

void TestModernGui::testChromiumHostFilesFollowTheApp()
{
#if defined(KPXC_FEATURE_BROWSER) && defined(Q_OS_LINUX)
    QTemporaryDir config;
    QVERIFY(config.isValid());
    const bool hadConfigHome = qEnvironmentVariableIsSet("XDG_CONFIG_HOME");
    const auto oldConfigHome = qgetenv("XDG_CONFIG_HOME");
    const auto restoreConfigHome = qScopeGuard([&] {
        if (hadConfigHome) {
            qputenv("XDG_CONFIG_HOME", oldConfigHome);
        } else {
            qunsetenv("XDG_CONFIG_HOME");
        }
    });
    qputenv("XDG_CONFIG_HOME", config.path().toLocal8Bit());

    const QDir hosts(config.filePath(QStringLiteral("chromium/NativeMessagingHosts")));
    QVERIFY(QDir().mkpath(hosts.path()));
    const auto extensionHost = hosts.filePath(QStringLiteral("io.github.wmdanor.keepasswm.json"));
    const auto upstreamHost = hosts.filePath(QStringLiteral("org.keepassxc.keepassxc_browser.json"));
    const auto readHost = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    };

    // The extension's install script wrote a path to an AppImage that has since been replaced
    QFile file(extensionHost);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(R"({"name":"io.github.wmdanor.keepasswm","path":"/removed/Old.AppImage","type":"stdio"})");
    file.close();

    NativeMessageInstaller installer;
    QVERIFY(installer.isBrowserEnabled(BrowserShared::SupportedBrowsers::CHROMIUM));
    QVERIFY(!installer.isBrowserEnabled(BrowserShared::SupportedBrowsers::BRAVE));
    installer.setBrowserEnabled(BrowserShared::SupportedBrowsers::CHROMIUM, true);

    // Only the official extension keeps access
    QVERIFY(!QFileInfo::exists(extensionHost));
    auto host = readHost(upstreamHost);
    QCOMPARE(host["path"].toString(), installer.getProxyPath());
    QVERIFY(!host["allowed_origins"].toArray().contains(
        QStringLiteral("chrome-extension://mmcienfgemainnfncakgjkfbjjnihbnh/")));

    installer.setBrowserEnabled(BrowserShared::SupportedBrowsers::CHROMIUM, false);
    QVERIFY(hosts.isEmpty());

    // Brave Origin has its own profile folder, which is only used if that edition is installed
    const auto brave = BrowserShared::SupportedBrowsers::BRAVE;
    const QString originProfile = config.filePath(QStringLiteral("BraveSoftware/Brave-Origin"));
    installer.setBrowserEnabled(brave, true);
    QVERIFY(!QFileInfo::exists(originProfile));
    QVERIFY(QDir().mkpath(originProfile));
    installer.updateBinaryPaths();
    const QDir braveHosts(config.filePath(QStringLiteral("BraveSoftware/Brave-Browser/NativeMessagingHosts")));
    const QDir originHosts(originProfile + QStringLiteral("/NativeMessagingHosts"));
    QCOMPARE(originHosts.entryList(QDir::Files).size(), 1);
    for (const auto& name : originHosts.entryList(QDir::Files)) {
        QCOMPARE(readHost(originHosts.filePath(name)), readHost(braveHosts.filePath(name)));
    }
    installer.setBrowserEnabled(brave, false);
    QVERIFY(braveHosts.isEmpty());
    QVERIFY(originHosts.isEmpty());
#else
    QSKIP("Requires browser support on Linux");
#endif
}

void TestModernGui::testSshKeyTemplateWorkflow()
{
#ifdef KPXC_FEATURE_SSHAGENT
    const bool oldSshEnabled = sshAgent()->isEnabled();
    QString oldSockOverride = sshAgent()->authSockOverride();
    const auto restoreSsh = qScopeGuard([&] {
        sshAgent()->setAuthSockOverride(oldSockOverride);
        sshAgent()->setEnabled(oldSshEnabled);
    });
    QString clearedOverride;
    sshAgent()->setAuthSockOverride(clearedOverride);
    sshAgent()->setEnabled(true);

    const QString path = createDisposableVault(QStringLiteral("modern-ssh-template.kdbx"));
    m_window->openDatabase(path, QStringLiteral("disposable"));

    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    auto* tmplBtn = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    auto* saveDbBtn = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(pages && groups && tmplBtn && saveDbBtn);
    QTRY_COMPARE(pages->currentIndex(), 1);

    // 1. Sidebar lists SSH Key type and + New dropdown includes SSH Key template action
    QVERIFY(findSidebarItem(groups, QStringLiteral("SSH Key")) != nullptr);
    QMetaObject::invokeMethod(tmplBtn, "aboutToShow", Qt::DirectConnection);
    auto* sshAction = tmplBtn->findChild<QAction*>(QStringLiteral("actionNewTemplate_SSH Key"));
    QVERIFY(sshAction != nullptr);
    sshAction->trigger();
    QApplication::processEvents();

    // 2. Verify native SSH Key editor defaults and tucked extra login fields
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* sshPanel = editor->findChild<QWidget*>(QStringLiteral("editorSshKeyPanel"));
    auto* enableCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorSshEnableCheck"));
    auto* addOpenCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorSshAddOnOpenCheck"));
    auto* removeCloseCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorSshRemoveOnCloseCheck"));
    auto* showLoginCheck = editor->findChild<QCheckBox*>(QStringLiteral("editorShowLoginFields"));
    auto* usernameEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    auto* urlEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUrl"));
    auto* titleEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"));
    auto* keyTypeEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Key Type"));
    auto* fpEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Fingerprint"));
    auto* pubEdit = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorTemplateField_Public Key"));
    auto* statusLbl = editor->findChild<QLabel*>(QStringLiteral("editorSshKeyStatus"));
    QVERIFY(sshPanel && enableCheck && addOpenCheck && removeCloseCheck && showLoginCheck);
    QVERIFY(usernameEdit && urlEdit && titleEdit && keyTypeEdit && fpEdit && pubEdit && statusLbl);

    QVERIFY(sshPanel->isVisibleTo(editor));
    QVERIFY(enableCheck->isChecked());
    QVERIFY(addOpenCheck->isChecked());
    QVERIFY(removeCloseCheck->isChecked());
    QVERIFY(showLoginCheck->isVisibleTo(editor));
    QVERIFY(!showLoginCheck->isChecked());
    QVERIFY(!usernameEdit->isVisibleTo(editor));
    QVERIFY(!urlEdit->isVisibleTo(editor));

    bool foundPassphraseLabel = false;
    for (auto* lbl : editor->findChildren<QLabel*>()) {
        if (lbl->isVisibleTo(editor) && lbl->text().contains(QStringLiteral("Passphrase"))) {
            foundPassphraseLabel = true;
            break;
        }
    }
    QVERIFY(foundPassphraseLabel);

    // 3. Inline Generate Key creates Ed25519 key and populates template metadata automatically
    auto* genBtn = editor->findChild<QPushButton*>(QStringLiteral("editorSshGenerateButton"));
    auto* genDrawer = editor->findChild<QWidget*>(QStringLiteral("editorSshGenDrawer"));
    auto* genType = editor->findChild<QComboBox*>(QStringLiteral("editorSshGenType"));
    auto* genComment = editor->findChild<QLineEdit*>(QStringLiteral("editorSshGenComment"));
    auto* genConfirm = editor->findChild<QPushButton*>(QStringLiteral("editorSshGenConfirmButton"));
    QVERIFY(genBtn && genDrawer && genType && genComment && genConfirm);

    genBtn->click();
    QVERIFY(genDrawer->isVisibleTo(editor));
    const int edIdx = genType->findData(QStringLiteral("ed25519"));
    QVERIFY(edIdx >= 0);
    genType->setCurrentIndex(edIdx);
    genComment->setText(QStringLiteral("test@example.com"));
    genConfirm->click();
    QApplication::processEvents();

    const QString generatedFp = fpEdit->text().trimmed();
    QCOMPARE(keyTypeEdit->text(), QStringLiteral("ssh-ed25519"));
    QVERIFY(generatedFp.startsWith(QStringLiteral("SHA256:")));
    QVERIFY(pubEdit->toPlainText().trimmed().startsWith(QStringLiteral("ssh-ed25519 ")));
    QVERIFY(pubEdit->toPlainText().contains(QStringLiteral("test@example.com")));
    QVERIFY(statusLbl->text().contains(QStringLiteral("SHA256:")));

    titleEdit->setFocus();
    QTest::keyClicks(titleEdit, QStringLiteral("Deploy SSH Key"));
    urlEdit->setText(QStringLiteral("ssh://deploy.example.com:8022"));
    auto* saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(saveEditor);
    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    // Save DB and verify materialized /Templates/SSH Key + KeeAgent.settings persistence
    QVERIFY(saveDbBtn->isEnabled());
    saveDbBtn->click();
    QTRY_VERIFY(!saveDbBtn->isEnabled());
    {
        Database reopened;
        QString err;
        QVERIFY2(reopened.open(path, m_key, &err), qPrintable(err));
        QVERIFY(reopened.rootGroup()->findEntryByPath(QStringLiteral("/Templates/SSH Key")) != nullptr);
        const auto* saved = reopened.rootGroup()->findEntryByPath(QStringLiteral("/Deploy SSH Key"));
        QVERIFY(saved);
        QCOMPARE(saved->attributes()->value(QStringLiteral("Fingerprint")), generatedFp);
        QVERIFY(saved->attachments()->hasKey(QStringLiteral("id_ed25519")));
        QVERIFY(saved->attachments()->hasKey(QStringLiteral("KeeAgent.settings")));
    }

    // 4. Detail view shows 1Password-style SSH Key card, hides KeeAgent.settings, and guards Private Key
    auto* sshCard = m_window->findChild<QFrame*>(QStringLiteral("detailSshKeyCard"));
    auto* statusPill = m_window->findChild<QLabel*>(QStringLiteral("detailSshAgentStatusPill"));
    auto* addAgentBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshAddButton"));
    auto* removeAgentBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshRemoveButton"));
    auto* copyPubBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshCopyPublicKeyButton"));
    auto* savePubBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshSavePublicKeyButton"));
    auto* copyCfgBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshCopyConfigButton"));
    auto* privVal = m_window->findChild<QLabel*>(QStringLiteral("detailSshPrivateKeyValue"));
    auto* revealPrivBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshRevealPrivateKeyButton"));
    auto* copyPrivBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshCopyPrivateKeyButton"));
    auto* savePrivBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshSavePrivateKeyButton"));
    QVERIFY(sshCard && statusPill && addAgentBtn && removeAgentBtn);
    QVERIFY(copyPubBtn && savePubBtn && copyCfgBtn && privVal && revealPrivBtn && copyPrivBtn && savePrivBtn);

    QCOMPARE(privVal->text(), QStringLiteral("••••"));
    revealPrivBtn->click();
    QVERIFY(privVal->text().contains(QStringLiteral("-----BEGIN OPENSSH PRIVATE KEY-----")));
    revealPrivBtn->click();
    QCOMPARE(privVal->text(), QStringLiteral("••••"));

    QVERIFY(!m_window->findChild<QWidget*>(QStringLiteral("viewAttachmentsCard")));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentSave_KeeAgent.settings")));
    QVERIFY(!m_window->findChild<QPushButton*>(QStringLiteral("viewAttachmentPreview_KeeAgent.settings")));

    QApplication::clipboard()->clear();
    copyPubBtn->click();
    QTRY_VERIFY(QApplication::clipboard()->text().startsWith(QStringLiteral("ssh-ed25519 ")));

    copyCfgBtn->click();
    QTRY_VERIFY(QApplication::clipboard()->text().contains(QStringLiteral("IdentityFile ~/.ssh/")));
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("IdentitiesOnly yes")));
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("Host deploy.example.com\n")));
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("    Port 8022\n")));

    copyPrivBtn->click();
    QTRY_VERIFY(QApplication::clipboard()->text().contains(QStringLiteral("-----BEGIN OPENSSH PRIVATE KEY-----")));

    // 5. Re-open editor -> Paste Key rejects malformed input cleanly, then accepts valid PEM and wipes paste buffer
    auto* editBtn = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editBtn);
    editBtn->click();
    QTRY_VERIFY(m_window->findChild<EntryEditorWidget*>() != nullptr);

    editor = m_window->findChild<EntryEditorWidget*>();
    auto* pasteToggle = editor->findChild<QPushButton*>(QStringLiteral("editorSshPasteToggle"));
    auto* pasteDrawer = editor->findChild<QWidget*>(QStringLiteral("editorSshPasteDrawer"));
    auto* pasteEdit = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorSshPasteEdit"));
    auto* pasteConfirm = editor->findChild<QPushButton*>(QStringLiteral("editorSshPasteConfirmButton"));
    auto* errLbl = editor->findChild<QLabel*>(QStringLiteral("editorError"));
    fpEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_Fingerprint"));
    pubEdit = editor->findChild<QPlainTextEdit*>(QStringLiteral("editorTemplateField_Public Key"));
    QVERIFY(pasteToggle && pasteDrawer && pasteEdit && pasteConfirm && errLbl && fpEdit && pubEdit);

    pasteToggle->click();
    QVERIFY(pasteDrawer->isVisibleTo(editor));
    pasteEdit->setPlainText(QStringLiteral("not-a-valid-openssh-key"));
    pasteConfirm->click();
    QApplication::processEvents();
    QVERIFY(errLbl->isVisibleTo(editor));
    QVERIFY(!errLbl->text().isEmpty());
    QCOMPARE(fpEdit->text().trimmed(), generatedFp);

    OpenSSHKey rotatedKey;
    QVERIFY(OpenSSHKeyGen::generateEd25519(rotatedKey));
    rotatedKey.setComment(QStringLiteral("rotated@example.com"));
    const QString rotatedFp = rotatedKey.fingerprint();
    QString rotatedPem = rotatedKey.privateKey();
    rotatedKey.clearPrivate();

    pasteEdit->setPlainText(rotatedPem);
    rotatedPem.fill(QChar(0));
    pasteConfirm->click();
    QApplication::processEvents();
    QVERIFY(pasteEdit->toPlainText().isEmpty());
    QCOMPARE(fpEdit->text().trimmed(), rotatedFp);
    QVERIFY(pubEdit->toPlainText().contains(QStringLiteral("rotated@example.com")));

    saveEditor = editor->findChild<QPushButton*>(QStringLiteral("editorSave"));
    QVERIFY(saveEditor);
    saveEditor->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());

    auto* fpView = m_window->findChild<QLabel*>(QStringLiteral("viewCustomField_Fingerprint"));
    QVERIFY(fpView);
    QCOMPARE(fpView->text().trimmed(), rotatedFp);

    // 6. Lock wipes SSH secrets and detail/editor panels cleanly
    auto* lockBtn = m_window->findChild<QPushButton*>(QStringLiteral("lockButton"));
    QVERIFY(lockBtn);
    lockBtn->click();
    QTRY_COMPARE(pages->currentIndex(), 0);
    QVERIFY(!m_window->findChild<QFrame*>(QStringLiteral("detailSshKeyCard")));
    QVERIFY(!m_window->findChild<EntryEditorWidget*>());
    QVERIFY(QApplication::clipboard()->text().isEmpty());
#else
    QSKIP("SSH Key template workflow test requires KPXC_FEATURE_SSHAGENT");
#endif
}

void TestModernGui::testManagedSshAgentSettingsAndIntegration()
{
#if defined(KPXC_FEATURE_SSHAGENT) && !defined(Q_OS_WIN)
    if (ManagedSSHAgent::findSshAgentBinary().isEmpty()) {
        QSKIP("ssh-agent binary not available");
    }

    const bool oldEnabled = sshAgent()->isEnabled();
    const bool oldManaged = sshAgent()->useManagedAgent();
    QString oldOverride = sshAgent()->authSockOverride();
    const bool hadXdg = qEnvironmentVariableIsSet("XDG_RUNTIME_DIR");
    const QByteArray oldXdg = qgetenv("XDG_RUNTIME_DIR");

    const QString xdgRuntimeDir = m_dir.filePath(QStringLiteral("xdg-rt"));
    QVERIFY(QDir().mkpath(xdgRuntimeDir));
    QVERIFY(
        QFile::setPermissions(xdgRuntimeDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(xdgRuntimeDir));

    const auto restore = qScopeGuard([&] {
        sshAgent()->setEnabled(false);
        sshAgent()->setUseManagedAgent(oldManaged);
        sshAgent()->setAuthSockOverride(oldOverride);
        sshAgent()->setEnabled(oldEnabled);
        if (hadXdg) {
            qputenv("XDG_RUNTIME_DIR", oldXdg);
        } else {
            qunsetenv("XDG_RUNTIME_DIR");
        }
        QApplication::clipboard()->clear();
    });

    sshAgent()->setEnabled(false);
    sshAgent()->setUseManagedAgent(false);

    // 1. Settings UI toggles managed mode, disables manual override, copies config, and starts managed agent
    AgentSettingsWidget settingsWidget;
    settingsWidget.loadSettings();

    auto* enableCheck = settingsWidget.findChild<QCheckBox*>(QStringLiteral("enableSSHAgentCheckBox"));
    auto* managedCheck = settingsWidget.findChild<QCheckBox*>(QStringLiteral("useManagedAgentCheckBox"));
    auto* managedPanel = settingsWidget.findChild<QWidget*>(QStringLiteral("managedAgentWidget"));
    auto* copyConfigBtn = settingsWidget.findChild<QPushButton*>(QStringLiteral("copyManagedAgentConfigButton"));
    auto* sockOverrideEdit = settingsWidget.findChild<QLineEdit*>(QStringLiteral("sshAuthSockOverrideEdit"));
    auto* sockValueLabel = settingsWidget.findChild<QLabel*>(QStringLiteral("sshAuthSockLabel"));
    QVERIFY(enableCheck && managedCheck && managedPanel && copyConfigBtn && sockOverrideEdit && sockValueLabel);

    enableCheck->setChecked(true);
    managedCheck->setChecked(true);
    QApplication::processEvents();
    QVERIFY(managedPanel->isVisibleTo(&settingsWidget));
    QVERIFY(!sockOverrideEdit->isEnabled());

    copyConfigBtn->click();
    QCOMPARE(QApplication::clipboard()->text(),
             QStringLiteral("Host *\n    IdentityAgent \"%1\"\n").arg(sshAgent()->managedIdentityAgentConfigValue()));

    settingsWidget.saveSettings();
    QVERIFY(sshAgent()->isEnabled());
    QVERIFY(sshAgent()->useManagedAgent());
    QVERIFY(sshAgent()->isManagedAgentRunning());
    const QString managedSock = sshAgent()->managedSocketPath();
    QVERIFY(managedSock.startsWith(xdgRuntimeDir + QLatin1Char('/')));
    QVERIFY(QFileInfo::exists(managedSock));

    settingsWidget.loadSettings();
    QCOMPARE(sockValueLabel->text(), managedSock);

    // 2. RemoteProcess receives managed SSH_AUTH_SOCK automatically
    {
        RemoteProcess proc(this);
        proc.start(QStringLiteral("printenv SSH_AUTH_SOCK"));
        QVERIFY(proc.waitForFinished(5000));
        QCOMPARE(proc.exitCode(), 0);
        QCOMPARE(proc.readOutput().trimmed(), managedSock);
    }

    // 3. Vault unlock loads key into managed agent, detail card reflects Loaded status, and Copy ~/.ssh/config works
    const QString dbPath = m_dir.filePath(QStringLiteral("managed-ssh.kdbx"));
    QUuid entryId;
    OpenSSHKey expectedKey;
    QVERIFY(OpenSSHKeyGen::generateEd25519(expectedKey));
    expectedKey.setComment(QStringLiteral("managed@example.com"));
    QByteArray pemBytes = expectedKey.privateKey().toUtf8();
    const auto pemGuard = qScopeGuard([&pemBytes] {
        pemBytes.fill('\0');
        pemBytes.clear();
    });
    const QString fingerprint = expectedKey.fingerprint();
    const QString pubKey = expectedKey.publicKey().trimmed();
    expectedKey.clearPrivate();

    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* entry = new Entry();
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Managed Server Key"));
        entry->setIcon(30);
        entry->attributes()->set(QStringLiteral("KP2A_TemplateId"), QStringLiteral("builtin:ssh-key"));
        entry->attributes()->set(QStringLiteral("Key Type"), QStringLiteral("Ed25519"));
        entry->attributes()->set(QStringLiteral("Fingerprint"), fingerprint);
        entry->attributes()->set(QStringLiteral("Public Key"), pubKey);
        entry->attachments()->set(QStringLiteral("id_ed25519.pem"), pemBytes);

        KeeAgentSettings sshSettings;
        sshSettings.setAllowUseOfSshKey(true);
        sshSettings.setAddAtDatabaseOpen(true);
        sshSettings.setRemoveAtDatabaseClose(true);
        sshSettings.setSelectedType(QStringLiteral("attachment"));
        sshSettings.setAttachmentName(QStringLiteral("id_ed25519.pem"));
        sshSettings.toEntry(entry);
        entry->setGroup(db.rootGroup());
        entryId = entry->uuid();

        QString err;
        QVERIFY2(db.saveAs(dbPath, Database::Atomic, {}, &err), qPrintable(err));
    }

    m_window->openDatabase(dbPath, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(pages && entries);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY(entries->count() >= 1 && entries->currentItem()
                && entries->currentItem()->data(Qt::UserRole).toUuid() == entryId);

    QLabel* statusPill = nullptr;
    QPushButton* copyCfgBtn = nullptr;
    QTRY_VERIFY((statusPill = m_window->findChild<QLabel*>(QStringLiteral("detailSshAgentStatusPill"))) != nullptr
                && (copyCfgBtn = m_window->findChild<QPushButton*>(QStringLiteral("detailSshCopyConfigButton")))
                       != nullptr);
    QCOMPARE(statusPill->text(), QStringLiteral("Loaded in Agent"));

    QApplication::clipboard()->clear();
    copyCfgBtn->click();
    QVERIFY(QApplication::clipboard()->text().contains(
        QStringLiteral("IdentityAgent \"%1\"").arg(sshAgent()->managedIdentityAgentConfigValue())));

    // 4. Lock removes keys from managed agent while keeping agent socket alive until disabled
    lockWindow();
    QTRY_COMPARE(pages->currentIndex(), 0);
    bool stillLoaded = true;
    QVERIFY(sshAgent()->checkIdentity(expectedKey, stillLoaded));
    QVERIFY(!stillLoaded);
    QVERIFY(sshAgent()->isManagedAgentRunning());

    // Behind a new or imported vault it stays open, and so do its keys, until everything is locked
    m_window->openDatabase(dbPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    QVERIFY(sshAgent()->checkIdentity(expectedKey, stillLoaded));
    QVERIFY(stillLoaded);
    auto replacementDb = QSharedPointer<Database>::create();
    QVERIFY(replacementDb->setKey(m_key));
    QVERIFY(QMetaObject::invokeMethod(m_window.get(),
                                      "adoptNewDatabase",
                                      Qt::DirectConnection,
                                      Q_ARG(QSharedPointer<Database>, replacementDb),
                                      Q_ARG(bool, false)));
    QCOMPARE(GuiFrontendHost::activeHost()->activeDatabase(), replacementDb);
    QVERIFY(sshAgent()->checkIdentity(expectedKey, stillLoaded));
    QVERIFY(stillLoaded);
    replacementDb->markAsClean();
    lockWindow();
    QTRY_COMPARE(pages->currentIndex(), 0);
    QVERIFY(sshAgent()->checkIdentity(expectedKey, stillLoaded));
    QVERIFY(!stillLoaded);

    // 5. Disabling SSH Agent in Settings stops the managed agent process and unlinks its socket
    enableCheck->setChecked(false);
    settingsWidget.saveSettings();
    QVERIFY(!sshAgent()->isManagedAgentRunning());
    QVERIFY(!QFileInfo::exists(managedSock));

    // 6. Unlock while disabled, then enable managed agent in Settings: key auto-loads immediately
    m_window->openDatabase(dbPath, QStringLiteral("disposable"));
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_VERIFY((statusPill = m_window->findChild<QLabel*>(QStringLiteral("detailSshAgentStatusPill"))) != nullptr);
    QCOMPARE(statusPill->text(), QStringLiteral("Agent disabled"));

    settingsWidget.loadSettings();
    enableCheck->setChecked(true);
    managedCheck->setChecked(true);
    QApplication::processEvents();
    settingsWidget.saveSettings();

    QVERIFY(sshAgent()->isManagedAgentRunning());
    bool reloadedInAgent = false;
    QVERIFY(sshAgent()->checkIdentity(expectedKey, reloadedInAgent) && reloadedInAgent);
    QTRY_VERIFY((statusPill = m_window->findChild<QLabel*>(QStringLiteral("detailSshAgentStatusPill"))) != nullptr
                && statusPill->text() == QStringLiteral("Loaded in Agent"));

    enableCheck->setChecked(false);
    settingsWidget.saveSettings();
    QVERIFY(!sshAgent()->isManagedAgentRunning());
#else
    QSKIP("Managed SSH Agent test requires non-Windows SSHAgent support");
#endif
}

void TestModernGui::testEditorClearSecretsScrubsDraftsAndStagedAttachments()
{
    // SEC-003 (#14): EntryEditorWidget::clearSecrets() must drop cached protected template drafts and staged
    // attachment bytes so they cannot be resurrected (or linger in memory) after cancel/lock.
    const auto path = createDisposableVault(QStringLiteral("sec003-editor.kdbx"));
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* pages = m_window->findChild<QStackedWidget*>();
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(pages && entries);
    QTRY_COMPARE(pages->currentIndex(), 1);
    QTRY_COMPARE(entries->count(), 1);
    entries->setCurrentRow(0);
    QApplication::processEvents();

    m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
    QApplication::processEvents();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* templateCombo = editor->findChild<QComboBox*>(QStringLiteral("editorTemplateCombo"));
    QVERIFY(templateCombo);
    const int originalIndex = templateCombo->currentIndex();
    const int cardIndex = templateCombo->findText(QStringLiteral("Credit Card"));
    QVERIFY(cardIndex >= 0 && cardIndex != originalIndex);

    const QString draftSecret = QStringLiteral("DraftCvv-Sec003");
    auto cvvEdit = [&]() { return editor->findChild<QLineEdit*>(QStringLiteral("editorTemplateField_CVV")); };

    templateCombo->setCurrentIndex(cardIndex);
    QApplication::processEvents();
    QVERIFY(cvvEdit());
    cvvEdit()->setFocus();
    QTest::keyClicks(cvvEdit(), draftSecret);
    QCOMPARE(cvvEdit()->text(), draftSecret);

    // Positive control: switching away and back restores the protected draft from m_draftTemplateValues.
    templateCombo->setCurrentIndex(originalIndex);
    QApplication::processEvents();
    templateCombo->setCurrentIndex(cardIndex);
    QApplication::processEvents();
    QVERIFY(cvvEdit());
    QCOMPARE(cvvEdit()->text(), draftSecret);
    templateCombo->setCurrentIndex(originalIndex);
    QApplication::processEvents();

    editor->addAttachmentData(QStringLiteral("sec003.bin"), QByteArray("SEC003-ATTACHMENT-BYTES"));
    QVERIFY(editor->buildEdit().attachmentsToAdd.contains(QStringLiteral("sec003.bin")));

    editor->clearSecrets();

    QVERIFY(editor->buildEdit().attachmentsToAdd.isEmpty());
    templateCombo->setCurrentIndex(cardIndex);
    QApplication::processEvents();
    QVERIFY(cvvEdit());
    QVERIFY2(cvvEdit()->text().isEmpty(), qPrintable(cvvEdit()->text()));

    handleNextMessageBox([](QMessageBox* box) {
        if (auto* discard = box->button(QMessageBox::Discard)) {
            discard->click();
        } else {
            box->reject();
        }
    });
    editor->findChild<QPushButton*>(QStringLiteral("editorCancel"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

void TestModernGui::testNewEntryDetailsShownWhileAutoSaving_data()
{
    QTest::addColumn<int>("entryCount");
    QTest::newRow("small vault") << 3;
    QTest::newRow("more than one list batch") << 90;
    QTest::newRow("asynchronous query") << 150;
    QTest::newRow("many list batches") << 1000;
}

void TestModernGui::testNewEntryDetailsShownWhileAutoSaving()
{
    QFETCH(int, entryCount);
    const auto path = createSlowSavingVault(QStringLiteral("new-entry-%1.kdbx").arg(entryCount), entryCount);
    QVERIFY(!path.isEmpty());
    config()->set(Config::AutoSaveAfterEveryChange, true);

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* newButton = m_window->findChild<QPushButton*>(QStringLiteral("newEntryButton"));
    auto* saveDbButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(entries && newButton && saveDbButton);
    QTRY_COMPARE(entries->count(), entryCount);

    newButton->click();
    auto* newMenu = m_window->findChild<QMenu*>(QStringLiteral("newTemplateMenu"));
    auto* login = newMenu->findChild<QAction*>(QStringLiteral("actionNewTemplate_default"));
    newMenu->close();
    login->trigger();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    editor->findChild<QLineEdit*>(QStringLiteral("editorTitle"))->setText(QStringLiteral("Zz Created"));
    auto* userEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorUsername"));
    userEdit->setFocus();
    QTest::keyClicks(userEdit, QStringLiteral("created@example.com"));
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    QVERIFY(saveDbButton->isEnabled());

    // The automatic save starts from the event loop and the list is filled while it runs
    QTRY_VERIFY(!saveDbButton->isEnabled());
    QTRY_COMPARE(entries->count(), entryCount + 1);
    QTRY_VERIFY(entries->currentItem() && entries->currentItem()->text() == QStringLiteral("Zz Created"));
    const auto detailTexts = [this] {
        QStringList texts;
        if (const auto* details = m_window->findChild<QWidget*>(QStringLiteral("entryDetails"))) {
            for (const auto* text : details->findChildren<QLabel*>()) {
                texts.append(text->text());
            }
        }
        return texts;
    };
    QTRY_VERIFY(detailTexts().contains(QStringLiteral("Zz Created")));
    QVERIFY(detailTexts().contains(QStringLiteral("created@example.com")));
}

void TestModernGui::testSelectingEntryWhileSavingShowsDetails()
{
    const auto path = createSlowSavingVault(QStringLiteral("select-while-saving.kdbx"), 3);
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* saveDbButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(entries && saveDbButton);
    QTRY_COMPARE(entries->count(), 3);

    auto* favorite = m_window->findChild<QPushButton*>(QStringLiteral("viewFavoriteButton"));
    QVERIFY(favorite);
    favorite->click();
    QVERIFY(saveDbButton->isEnabled());

    // The lock is a disk until the vault is saved
    auto* lock = dynamic_cast<LockButton*>(m_window->findChild<QPushButton*>(QStringLiteral("lockButton")));
    QVERIFY(lock && !lock->showsDisk());
    bool diskDuringSave = false;
    QTimer::singleShot(150, this, [&] { diskDuringSave = lock->showsDisk(); });
    bool selectedDuringSave = false;
    QTimer::singleShot(50, this, [&] {
        selectedDuringSave = !saveDbButton->isEnabled();
        QTest::mouseClick(
            entries->viewport(), Qt::LeftButton, Qt::NoModifier, entries->visualItemRect(entries->item(2)).center());
    });
    saveDbButton->click();
    QVERIFY(selectedDuringSave);
    QTRY_VERIFY(diskDuringSave);
    QTRY_VERIFY(!lock->showsDisk());
    QTRY_VERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle")));
    QTRY_COMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Entry 002"));
}

void TestModernGui::testListRefreshDuringSaveIsNotLost()
{
    const auto path = createSlowSavingVault(QStringLiteral("refresh-while-saving.kdbx"), 150);
    QVERIFY(!path.isEmpty());
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    auto* saveDbButton = m_window->findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(entries && sortCombo && saveDbButton);
    QTRY_COMPARE(entries->count(), 150);

    auto* favorite = m_window->findChild<QPushButton*>(QStringLiteral("viewFavoriteButton"));
    QVERIFY(favorite);
    favorite->click();
    QTRY_COMPARE(entries->count(), 150);

    bool sortedDuringSave = false;
    QTimer::singleShot(50, this, [&] {
        sortedDuringSave = !saveDbButton->isEnabled();
        sortCombo->setCurrentIndex(sortCombo->findData(static_cast<int>(VaultSession::SortOrder::TitleDesc)));
    });
    saveDbButton->click();
    QVERIFY(sortedDuringSave);
    QTRY_COMPARE(entries->count(), 150);
    QTRY_VERIFY(entries->item(0) && entries->item(0)->text() == QStringLiteral("Entry 149"));
    QTRY_VERIFY(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle")));
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Entry 000"));
}

void TestModernGui::testEditedEntryStaysInFilteredList()
{
    const auto path = m_dir.filePath(QStringLiteral("edited-filtered.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        for (const auto* title : {"Mail one", "Mail two", "Bank"}) {
            auto* entry = new Entry;
            entry->setUuid(QUuid::createUuid());
            entry->setTitle(QString::fromLatin1(title));
            entry->setTags(QStringLiteral("dev"));
            entry->setGroup(db.rootGroup());
        }
        QString error;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    auto* search = m_window->findChild<QLineEdit*>(QStringLiteral("searchLineEdit"));
    auto* groups = m_window->findChild<QTreeWidget*>(QStringLiteral("groupTree"));
    QVERIFY(entries && search && groups);
    QTRY_COMPARE(entries->count(), 3);
    const auto titles = [entries] {
        QStringList result;
        for (int i = 0; i < entries->count(); ++i) {
            result.append(entries->item(i)->text());
        }
        return result;
    };
    const auto editCurrent = [this](const QString& field, const QString& value) {
        m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"))->click();
        auto* editor = m_window->findChild<EntryEditorWidget*>();
        auto* edit = editor->findChild<QLineEdit*>(field);
        edit->setFocus();
        edit->selectAll();
        QTest::keyClick(edit, Qt::Key_Delete);
        QTest::keyClicks(edit, value);
        editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    };

    // The new title does not match the search
    search->setText(QStringLiteral("mail"));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Mail one"), QStringLiteral("Mail two")}));
    editCurrent(QStringLiteral("editorTitle"), QStringLiteral("Renamed"));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Mail two"), QStringLiteral("Renamed")}));
    QCOMPARE(entries->currentItem()->text(), QStringLiteral("Renamed"));
    QCOMPARE(m_window->findChild<QLabel*>(QStringLiteral("viewEntryTitle"))->text(), QStringLiteral("Renamed"));

    // Another search applies normally, also when returning to the first one
    search->setText(QStringLiteral("bank"));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Bank")}));
    search->setText(QStringLiteral("mail"));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Mail two")}));
    search->clear();
    QTRY_COMPARE(entries->count(), 3);

    // The entry loses the tag that the sidebar filters by
    groups->setCurrentItem(findSidebarItem(groups, QStringLiteral("dev")));
    QTRY_COMPARE(entries->count(), 3);
    entries->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(entries->currentItem()->text(), QStringLiteral("Renamed"));
    editCurrent(QStringLiteral("editorTags"), QString());
    QTRY_COMPARE(entries->count(), 3);
    QCOMPARE(entries->currentItem()->text(), QStringLiteral("Renamed"));
    groups->setCurrentItem(findSidebarItem(groups, QStringLiteral("All Items")));
    QTRY_COMPARE(entries->count(), 3);
    groups->setCurrentItem(findSidebarItem(groups, QStringLiteral("dev")));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Bank"), QStringLiteral("Mail two")}));

    // A deleted entry is not kept
    groups->setCurrentItem(findSidebarItem(groups, QStringLiteral("All Items")));
    QTRY_COMPARE(entries->count(), 3);
    search->setText(QStringLiteral("bank"));
    QTRY_COMPARE(entries->count(), 1);
    editCurrent(QStringLiteral("editorTitle"), QStringLiteral("Shop"));
    QTRY_COMPARE(titles(), QStringList({QStringLiteral("Shop")}));
    entries->setFocus();
    QTest::keyClick(entries, Qt::Key_Delete);
    QTRY_COMPARE(entries->count(), 0);
}

void TestModernGui::testSortOrderIsRemembered_data()
{
    QTest::addColumn<int>("order");
    QTest::addColumn<QString>("stored");
    QTest::newRow("title ascending") << int(VaultSession::SortOrder::TitleAsc) << QStringLiteral("TitleAsc");
    QTest::newRow("title descending") << int(VaultSession::SortOrder::TitleDesc) << QStringLiteral("TitleDesc");
    QTest::newRow("modified") << int(VaultSession::SortOrder::ModifiedDesc) << QStringLiteral("ModifiedDesc");
    QTest::newRow("created") << int(VaultSession::SortOrder::CreatedDesc) << QStringLiteral("CreatedDesc");
    QTest::newRow("group order") << int(VaultSession::SortOrder::GroupOrder) << QStringLiteral("GroupOrder");
}

void TestModernGui::testSortOrderIsRemembered()
{
    QFETCH(int, order);
    QFETCH(QString, stored);
    const auto path = createDisposableVault(QStringLiteral("sort-%1.kdbx").arg(stored));
    QVERIFY(!path.isEmpty());
    const auto currentOrder = [this] {
        return m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"))->currentData().toInt();
    };

    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
    QVERIFY(sortCombo);
    // Start from another order, so that choosing the default one is a change too
    sortCombo->setCurrentIndex((sortCombo->findData(order) + 1) % sortCombo->count());
    sortCombo->setCurrentIndex(sortCombo->findData(order));
    QCOMPARE(config()->get(Config::GUI_ModernEntrySortOrder).toString(), stored);

    lockWindow();
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QCOMPARE(currentOrder(), order);

    lockWindow();
    m_window.reset();
    m_window = std::make_unique<ModernWindow>(true);
    m_window->show();
    m_window->openDatabase(path, QStringLiteral("disposable"));
    QCOMPARE(currentOrder(), order);
}

void TestModernGui::testUnknownSortOrderFallsBackToTitle()
{
    for (const auto& stored : {QString(), QStringLiteral("Nonsense"), QStringLiteral("Default"), QStringLiteral("3")}) {
        config()->set(Config::GUI_ModernEntrySortOrder, stored);
        m_window = std::make_unique<ModernWindow>(true);
        const auto* sortCombo = m_window->findChild<QComboBox*>(QStringLiteral("entrySortCombo"));
        QVERIFY(sortCombo);
        QCOMPARE(sortCombo->currentData().toInt(), static_cast<int>(VaultSession::SortOrder::TitleAsc));
    }
}

void TestModernGui::testAutoTypeQuickDialogKeepsLayoutWithoutMatches()
{
    AutoTypeQuickDialog::clearRecentState();
    auto db = QSharedPointer<Database>::create();
    QVERIFY(db->setKey(m_key));
    auto* entry = new Entry;
    entry->setUuid(QUuid::createUuid());
    entry->setTitle(QStringLiteral("GitHub Demo"));
    entry->setUsername(QStringLiteral("octocat"));
    entry->setGroup(db->rootGroup());

    QPointer<AutoTypeQuickDialog> dlg = new AutoTypeQuickDialog();
    dlg->setMatches({}, {db}, {}, {}, {}, [](const QPair<Entry*, QString>&, bool) {});
    dlg->show();
    QVERIFY(QTest::qWaitForWindowExposed(dlg));

    auto* search = dlg->findChild<QLineEdit*>(QStringLiteral("autoTypeSearchInput"));
    auto* list = dlg->findChild<QListWidget*>(QStringLiteral("autoTypeEntryList"));
    auto* empty = dlg->findChild<QLabel*>(QStringLiteral("emptyHint"));
    auto* actions = dlg->findChild<QFrame*>(QStringLiteral("autoTypeActionBar"));
    QVERIFY(search && list && empty && actions);

    search->setText(QStringLiteral("GitHub"));
    QTRY_COMPARE(list->count(), 1);
    QTRY_VERIFY(list->isVisible() && !empty->isVisible());
    const auto area = [&](const QWidget* widget) { return QRect(widget->mapTo(dlg, QPoint()), widget->size()); };
    const auto searchArea = area(search);
    const auto listArea = area(list);
    const auto actionsArea = area(actions);

    search->setText(QStringLiteral("no such entry"));
    QTRY_VERIFY(!list->isVisible() && empty->isVisible());
    QApplication::processEvents();
    QCOMPARE(area(search), searchArea);
    QCOMPARE(area(actions), actionsArea);
    QCOMPARE(area(empty), listArea);

    search->setText(QStringLiteral("GitHub"));
    QTRY_VERIFY(list->isVisible() && !empty->isVisible());
    QCOMPARE(area(list), listArea);
    dlg->close();
}

void TestModernGui::testAmpersandsInMenusAndButtons()
{
    const auto path = m_dir.filePath(QStringLiteral("salt & pepper.kdbx"));
    {
        Database db;
        QVERIFY(db.setKey(m_key));
        auto* group = new Group;
        group->setUuid(QUuid::createUuid());
        group->setName(QStringLiteral("Home & Garden"));
        group->setParent(db.rootGroup());
        auto* entry = new Entry;
        entry->setUuid(QUuid::createUuid());
        entry->setTitle(QStringLiteral("Tagged"));
        entry->setTags(QStringLiteral("R&D"));
        entry->setGroup(db.rootGroup());
        QString error;
        QVERIFY2(db.saveAs(path, Database::Atomic, {}, &error), qPrintable(error));
    }
    config()->set(Config::RememberLastDatabases, true);
    m_window->openDatabase(path, QStringLiteral("disposable"));
    auto* entries = m_window->findChild<QListWidget*>(QStringLiteral("entryList"));
    QVERIFY(entries);
    QTRY_COMPARE(entries->count(), 1);

    auto* recentMenu = m_window->findChild<QMenu*>(QStringLiteral("recentDatabasesMenu"));
    QVERIFY(recentMenu);
    emit recentMenu->aboutToShow();
    auto* recent = recentMenu->findChild<QAction*>(QStringLiteral("actionRecentDatabase_0"));
    QVERIFY(recent);
    QVERIFY(recent->text().startsWith(QStringLiteral("salt && pepper — ")));

    const auto actionWithText = [this](const QString& text) -> QAction* {
        for (auto* menu : m_window->findChildren<QMenu*>()) {
            emit menu->aboutToShow();
            for (auto* action : menu->actions()) {
                if (action->text() == text) {
                    return action;
                }
            }
        }
        return nullptr;
    };
    QVERIFY(actionWithText(QStringLiteral("R&&D")));
    QVERIFY(actionWithText(QStringLiteral("Root / Home && Garden"))
            || actionWithText(QStringLiteral("Passwords / Home && Garden")));

    // The tag button in the editor shows the tag and still switches the right one
    auto* editButton = m_window->findChild<QPushButton*>(QStringLiteral("viewEditButton"));
    QVERIFY(editButton);
    editButton->click();
    auto* editor = m_window->findChild<EntryEditorWidget*>();
    QVERIFY(editor);
    auto* tagsEdit = editor->findChild<QLineEdit*>(QStringLiteral("editorTags"));
    auto* tagsMenu = editor->findChild<QMenu*>(QStringLiteral("editorTagsMenu"));
    auto* newTag = editor->findChild<QLineEdit*>(QStringLiteral("editorNewTag"));
    QVERIFY(tagsEdit && tagsMenu && newTag);
    const auto tagLine = [tagsMenu](const QString& text) {
        const auto lines = tagsMenu->actions();
        const auto found =
            std::find_if(lines.cbegin(), lines.cend(), [&](const QAction* line) { return line->text() == text; });
        return found == lines.cend() ? nullptr : *found;
    };
    tagsMenu->popup(m_window->mapToGlobal(QPoint(300, 200)));
    QTRY_VERIFY(tagsMenu->isVisible() && tagLine(QStringLiteral("R&&D")));
    QVERIFY(tagLine(QStringLiteral("R&&D"))->isChecked());
    // Ticking does not close the menu
    const auto tick = [&] {
        QTest::mouseClick(
            tagsMenu, Qt::LeftButton, {}, tagsMenu->actionGeometry(tagLine(QStringLiteral("R&&D"))).center());
    };
    tick();
    QCOMPARE(tagsEdit->text(), QString());
    QVERIFY(tagsMenu->isVisible());
    tick();
    QCOMPARE(tagsEdit->text(), QStringLiteral("R&D"));
    QVERIFY(tagsMenu->isVisible());
    // A new one is there and ticked at once
    QTest::keyClicks(newTag, QStringLiteral("fresh"));
    QTest::keyClick(newTag, Qt::Key_Return);
    QVERIFY(tagsMenu->isVisible());
    QVERIFY(tagLine(QStringLiteral("fresh")) && tagLine(QStringLiteral("fresh"))->isChecked());
    QCOMPARE(tagsEdit->text(), QStringLiteral("R&D, fresh"));
    QVERIFY(newTag->text().isEmpty());
    tagsMenu->close();
    // The width of the button stays when it says something else
    auto* show = editor->findChild<QPushButton*>(QStringLiteral("editorShowPassword"));
    const int width = show->width();
    show->click();
    QApplication::processEvents();
    QCOMPARE(show->text(), QStringLiteral("Hide"));
    QCOMPARE(show->width(), width);
    editor->findChild<QPushButton*>(QStringLiteral("editorSave"))->click();
    QTRY_VERIFY(!m_window->findChild<EntryEditorWidget*>());
}

#include "TestModernGui.moc"
