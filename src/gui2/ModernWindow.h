/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *  Copyright (C) 2026 wmdanor (KeePassWM)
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

#ifndef KEEPASSXC_MODERNWINDOW_H
#define KEEPASSXC_MODERNWINDOW_H

#include <QDeadlineTimer>
#include <QHash>
#include <QMainWindow>
#include <QPixmap>
#include <QPointer>
#include <QSharedPointer>
#include <QSystemTrayIcon>
#include <QTimer>

#include "EntryEditorWidget.h"
#include "RemoteSyncState.h"
#include "config-keepassx.h"
#include "core/VaultSession.h"
#include "gui/DatabaseIcons.h"
#include "keys/drivers/YubiKey.h"

#include <functional>
#include <optional>

class BarService;
class ChallengeResponseKey;
class Database;
#ifdef KPXC_FEATURE_FDOSECRETS
class DatabaseTabWidget;
class DatabaseWidget;
class FdoSecretsPlugin;
#endif
class EntryListDelegate;
class GuiFrontendHost;
class InactivityTimer;
#ifdef KPXC_FEATURE_SSHAGENT
class KeeAgentSettings;
class OpenSSHKey;
#endif
class LockButton;
class QAction;
class QActionGroup;
class QCheckBox;
class QComboBox;
class QDialog;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class Padlock;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QSplitter;
class QShortcut;
class QStackedWidget;
class SidebarDrag;
class SidebarSlide;
class VaultSync;
class SystemKeyring;
class SystemKeyringView;
class QToolButton;
class QVBoxLayout;
class QTreeWidget;
class QTreeWidgetItem;
class QuickUnlockDialog;

class ModernWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ModernWindow(bool allowScreenCapture);
    ~ModernWindow() override;
    void openDatabase(const QString& path, const QString& password = {}, const QString& keyFile = {});
    void restoreLastDatabase();
    void bringToFront();
    void minimizeOrHide();
    void hideWindow();
    static QString suggestedAttachmentSavePath(const QString& key, const QString& baseDir = {});

signals:
    void vaultLocking();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* createUnlockPage();
    QWidget* createVaultPage();
    void buildVaultMenu();
    void rebuildRecentDatabasesMenu();
    void refreshRecentDatabases();
    void updatePadlock();
    void clearRecentDatabases();
    void pollHardwareKeys();
    void onHardwareKeysDetected(bool found);
    QString askDatabaseSavePath(const QString& title, const QString& startPath);
    void setUnlockStatus(const QString& text, bool isError = false);
    void setUnlockBusy(bool busy);
    void buildMainMenu();
    QPushButton* createMainMenuButton(QWidget* parent);
    void buildToast();
    void updateToast();
    void buildSyncMenu();
    void rebuildSyncMenu();
    void buildNewTemplateMenu();
    void rebuildNewTemplateMenu();
    void buildThemeMenu();
    void applyThemeStyles();
    void applySettingsChanges();
    void registerGlobalAutoTypeShortcut();
    void performGlobalAutoType(const QString& search);
    void showQuickUnlockDialog(const QString& subtitle);
    void closeQuickUnlockDialog();
    void cancelPendingGlobalAutoType();
    void performEntryAutoType(const QUuid& id, const QString& sequence = {});
    void populateAutoTypeMenu(QMenu* menu, const QUuid& id, const VaultSession::EntryDetails& details);
    void connectDatabaseSignals(const QSharedPointer<Database>& db);
    void syncKeeShareDatabase(const QSharedPointer<Database>& db);
    void scheduleExternalMutationRefresh();
    void handleExternalDatabaseMutation();
    void handleDatabaseFileChanged(bool triggeredBySave);
    bool isTrayIconEnabled() const;
    Q_INVOKABLE void updateTrayIcon();
    void rebuildTrayMenu();
    // The icon in the tray and the widget in the bar bring a hidden window back
    bool isReachableHidden() const;
    // The window is only there while it is used, otherwise neither in the taskbar nor in the window switcher
    bool isOnlyInTray() const;
    void setBarOption(int option, bool enabled);
    // Once per vault, before the widget is on for it. True when it is shown now.
    bool showWidgetNotice(bool turningOn = false);
    QStringList knownVaults() const;
    void updateVaultSwitch();
    void showVaultSwitchMenu();
    void updateBarService();
    void unlockFromBar();
    void openEntryFromBar(const QUuid& id);
    QString copyFromBar(const QUuid& id, const QString& what);
    QString generateFromBar();
    QString listForBar(const QString& query) const;
    void toggleWindow();
    void quitApplication();
    void trayIconTriggered(QSystemTrayIcon::ActivationReason reason);
#ifdef KPXC_FEATURE_BROWSER
    void performBrowserUnlock();
    void cancelPendingBrowserUnlock();
    void performBrowserOpenEntry(const QUuid& entryUuid);
#endif
#ifdef KPXC_FEATURE_SSHAGENT
    void clearSshAgent();
    void addEntryToSshAgent(const QUuid& id);
    void removeEntryFromSshAgent(const QUuid& id);
    void buildDetailSshKeyCard(QWidget* panel,
                               QVBoxLayout* layout,
                               const QUuid& id,
                               const VaultSession::EntryDetails& details);
    void buildSshPrivateKeySection(QWidget* panel,
                                   QWidget* sshCard,
                                   QVBoxLayout* body,
                                   const QUuid& id,
                                   const QString& attName,
                                   bool hasAttachment,
                                   const QString& externalFileName);
    void saveSshPublicKeyToFile(const QString& publicKey, const QString& suggestedBaseName);
    void applySshDraftAndSyncAgent(const QUuid& targetEntryId,
                                   bool sshContentChanged,
                                   const KeeAgentSettings& oldSsh,
                                   OpenSSHKey& oldSshKey,
                                   bool hadOldSshKey,
                                   bool oldSshLoaded);
#endif
    void updateActionIcons();
    void updateThemeMenu();
    QPixmap resolveIcon(int iconNumber, const QUuid& iconUuid, bool expired, IconSize size = IconSize::Default);
    void chooseDatabase();
    void createNewDatabase();
    void importDatabase();
    Q_INVOKABLE void adoptNewDatabase(const QSharedPointer<Database>& database, bool promptSavePath);
    void recordRecentDatabase(const QString& path);
    void saveLastDatabase();
    void unlock(const QString& password);
    bool unlockWithCredentials(const QString& password,
                               const QString& keyFile,
                               const QSharedPointer<ChallengeResponseKey>& crKey,
                               bool fromQuickDialog = false);
    void lock();
    void lockCurrentVault();
    void dismissVaultDialogsOnLock();
    void closeCurrentDatabase(bool keepOpen = false);
    bool closeStaleDatabaseDialogs();
    bool isSyncBlockingDatabaseChange();
    void updateClearSearchTimer();
    bool save();
    bool saveAs();
    bool saveBackup();
    void scheduleAutoSave();
    void runAutoSave();
    bool confirmChanges();
    bool confirmDiscardDraft();
    void syncWithRemote(const QString& profileName);
    void triggerQuickSync();
    void mergeFromDatabase();
    void refreshRemoteSyncContext();
    void refreshCurrentDbFileHash(bool allowAsync = true);
    Q_INVOKABLE void updateSyncUi();
    void showSyncBanner(const QString& state,
                        const QString& title,
                        const QString& detail,
                        bool showProgress,
                        bool showRetry,
                        const QString& fullError = {},
                        int autoHideMs = 0);
    void hideSyncBanner();
    void repositionSyncBanner();
    void showSyncErrorDetails();
    void openGeneratorDialog();
    void openApplicationSettings();
    void openDatabaseSettings(int initialPage = 0, int securityTab = 0);
    void openDatabaseReports();
    void exportCsv();
    void exportHtml();
    void exportXml();
    void openAboutDialog();
    void openUpdateDialog();
    void setAlwaysOnTop(bool alwaysOnTop);
    void setAllowScreenCapture(bool allow);
    void setCompactMode(bool compact);
    void setStripedRows(bool striped);
    void setCompactView(bool compact);
    void chooseScaleFactor();
    void updateScaleFactorAction();
    void showCopied(const QString& message);
    EntryEditorWidget::ChoiceIcons choiceIcons();
    QIcon tagMenuIcon(const QString& tag);
    void switchTheme(const QString& theme);
    void switchAccent(const QString& accent);
    void switchLook(const QString& id);
    void paintDivider(QWidget* widget);
    void restartApp(const QString& message);

    void refreshGroups(const QUuid& selectGroupId = {});
    void scheduleAsyncWeakPasswordScan();
    void selectSidebarItem(VaultSession::SmartFilter smart,
                           const QUuid& groupId = {},
                           const QString& tag = {},
                           const QString& templateId = {});
    void setSectionExpanded(const QString& section, bool expanded);
    void onSidebarItemClicked(QTreeWidgetItem* item, int column);
    void onGroupChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void setEntriesFavorite(const QList<QUuid>& entryIds, bool favorite);
    void onEntryChanged(QListWidgetItem* current, QListWidgetItem* previous);
    void onEntrySelectionChanged();
    QList<QUuid> selectedEntryIds() const;
    void updateSearchPlaceholder();
    void toggleSearchHelp();
    void copySecretToClipboard(const QString& text, const QString& statusMessage = {});
    void copyEntryPasswordTotp(const QUuid& id);
    bool isTextInputFocused() const;
    bool canTriggerEntryShortcut() const;
    enum class QuickFilterKind
    {
        All,
        Favorites,
        Logins,
        Totp,
        Passkeys,
        Template
    };

    void rebuildQuickFilterChips();
    void setQuickFilter(QuickFilterKind kind, const QString& templateId = {});
    void restoreSortOrder();
    void updateEntries(const QUuid& selectEntryId = {}, bool forceDetailRefresh = true, bool preferAsync = false);
    QPixmap resolveEntryListIcon(int iconNumber, const QUuid& iconUuid, bool expired);
    void cancelPendingEntryUpdates();
    void beginPopulateEntries(quint64 generation,
                              QList<VaultSession::EntryItem> matches,
                              const QUuid& targetId,
                              const QUuid& prevEntryId,
                              bool forceDetailRefresh);
    void populateNextEntryBatch();
    void updateDetail();
    void showDetailPane();
    void leaveSystemKeyring();
    void orderSidebar();
    bool isLineHidden(const QTreeWidgetItem* line) const;
    void showSidebarLines();
    void describeNarrowLines();
    void setSidebarNarrow(bool narrow, bool animated = true);
    void arrangeSidebar();
    void setSidebarWidth(int width);
    int sidebarWidth() const;
    void showTagsBeside(const QList<QUuid>& entryIds = {});
    void setVaultName(const QString& name);
    void moveSidebarLine(const QString& key, const QString& beforeKey);
    void moveFolder(const QUuid& folderId, const QUuid& parentId, const QUuid& beforeId);
    void sidebarMoved();
    void updateLiveTotp();
    void updateSaveAction();
    void updateSession(bool unlocked);

    void startNewEntry();
    void startNewEntryWithTemplate(const QString& templateId);
    void startEditEntry(const QUuid& id, bool focusCustomFields = false);
    void addNotePage(QVBoxLayout* layout, const QUuid& id, const VaultSession::EntryDetails& details, bool editable);
    void showAfterHeldKey();
    void saveNote(const QUuid& id, const QString& markdown);
    // A change made on the page of the entry, without the form. Custom fields stay as they are.
    void saveInPlace(const QUuid& id, const VaultSession::EntryEdit& edit);
    QWidget* entryChoices(const QUuid& id, const VaultSession::EntryDetails& details, bool editable, QWidget* parent);
    void exportNote(const QUuid& id, bool pdf);
    void openEditorIconPicker();
    bool commitEdit();
    void cancelEdit(bool force = false);
    void duplicateEntry(const QUuid& id);
    void cloneEntryInteractive(const QUuid& id);
    bool canReorderInCurrentView() const;
    void moveEntryOrder(const QUuid& id, bool moveUp);
    void populateTagsMenu(QMenu* menu, const QList<QUuid>& entryIds);
    void applyTagToEntries(const QList<QUuid>& entryIds, const QString& tag, bool enabled);
#ifdef KPXC_FEATURE_BROWSER
    void importPasskeyInteractive(const QUuid& entryId = {});
    void removePasskeyInteractive(const QUuid& entryId);
#endif
    void restoreEntry(const QUuid& id);
    void restoreEntries(const QList<QUuid>& entryIds);
    void deleteOrRecycleEntry(const QUuid& id);
    void deleteOrRecycleSelectedEntries();
    void openEntryUrl(const QUuid& id);
    void showTotpQrDialog(const QUuid& id);
    void moveEntryToGroup(const QUuid& entryId, const QUuid& targetGroupId);
    void moveEntriesToGroup(const QList<QUuid>& entryIds, const QUuid& targetGroupId);
    void populateMoveEntryMenu(QMenu* menu, const QUuid& entryId, const QUuid& currentGroupId);
    void populateMoveEntriesMenu(QMenu* menu, const QList<QUuid>& entryIds, const QUuid& commonGroupId = {});
    void showEntryContextMenu(const QPoint& pos);

    void attachFileToEntry(const QUuid& id);
    void saveAttachmentToFile(const QUuid& id, const QString& key);
    void previewAttachment(const QUuid& id, const QString& key);
    // Without "save" it has no button for that
    void showAttachment(const QString& name, const QByteArray& data, const std::function<void()>& save);
    void viewHistorySnapshot(const QUuid& id, int historyIndex);
    void restoreHistoryRevision(const QUuid& id, int historyIndex);
    void deleteHistoryRevision(const QUuid& id, int historyIndex);
    void clearEntryHistory(const QUuid& id);

    void createGroupInteractive(const QUuid& parentGroupId = {});
    void editGroupInteractive(const QUuid& groupId);
    void moveGroupInteractive(const QUuid& groupId);
    void cloneGroupInteractive(const QUuid& groupId);
    void sortSubgroupsInteractive(const QUuid& groupId, bool reverse);
#ifdef KPXC_FEATURE_NETWORK
    void downloadGroupFavicons(const QUuid& groupId);
#endif
    void restoreGroup(const QUuid& groupId);
    void deleteOrRecycleGroup(const QUuid& groupId);
    void emptyRecycleBin();
    void showGroupContextMenu(const QPoint& pos);
#ifdef KPXC_FEATURE_FDOSECRETS
    void initFdoSecretsBridge();
    void syncFdoSecretsBridge();
    void handleFdoBridgeUnlockRequested(DatabaseWidget* dbWidget, const QString& filePath);
#endif

    // Unlocked, but not shown right now
    struct OpenVault
    {
        QString path;
        VaultSession* session = nullptr;
        QObject* watcher = nullptr; // Its connections last as long as the vault waits
        bool fileChanged = false;
    };
    VaultSession* createSession();
    QList<QSharedPointer<Database>> unlockedDatabases() const;
    OpenVault* openVault(const QString& path);
    bool staysOpen() const;
    bool leaveCurrentVault();
    void setCurrentVaultAside();
    bool returnToOpenVault(const QString& path);
    void saveOpenVault(VaultSession* session);
    bool refuseFileOfOpenVault(const QString& path);
    void lockOneVault(const QString& path);
    void lockOpenVaults(bool keepUnsaved, const QString& onlyPath = {});
    void openVaultLocked(VaultSession* session);
    bool confirmOpenVaults();
    QIcon vaultIcon(const QString& path);

    VaultSession* m_session = nullptr; // Of the vault that is shown, or is to be unlocked
    QList<OpenVault> m_openVaults;
    bool m_lockingAll = false;
    QStringList m_recoveryNotes;
    QString m_path;
    VaultSession::SmartFilter m_activeSmartFilter = VaultSession::SmartFilter::AllItems;
    QUuid m_currentGroupId;
    QString m_activeTag;
    QString m_activeTemplateId;
    QSet<QString> m_collapsedSections;
    QTreeWidgetItem* m_rootPopCandidate = nullptr;
    QUuid m_currentEntryId;
    QUuid m_editingEntryId;
    QUuid m_editingTargetGroupId;
    QUuid m_totpEntryId;
    bool m_confirming = false;
    bool m_syncing = false;
    bool m_reloading = false;
    bool m_pendingReload = false;
    bool m_pendingReloadTriggeredBySave = false;
    bool m_restartRequested = false;
    bool m_pollingHardwareKeys = false;
    bool m_showingTouchPrompt = false;
    bool m_unlocking = false;
    bool m_wasUnlocked = false;
    bool m_pendingGlobalAutoType = false;
    bool m_relockAfterAutoType = false;
    QString m_pendingGlobalAutoTypeSearch;
    bool m_pendingBrowserUnlock = false;
    bool m_suppressExternalRefresh = false;
    bool m_minimizedToSystemTray = false;
    bool m_explicitQuit = false;
    bool m_managedQuitOnLastWindowClosed = false;
    bool m_allowScreenCapture = false;
    int m_trayIconAttempts = 0;
    std::optional<YubiKeySlot> m_rememberedYubiKeySlot;
    QHash<QUuid, QPixmap> m_customIconCache;
    QHash<QString, QPixmap> m_resolvedIconCache;
    QString m_lastAppliedStylesheet;
    quint64 m_healthScanGeneration = 0;
    quint64 m_entriesQueryGeneration = 0;
    quint64 m_fileHashGeneration = 0;
    bool m_healthScanActive = false;
    QTimer m_searchDebounceTimer;
    QTimer m_clearSearchTimer;
    QTimer m_entryBatchTimer;
    QTimer m_entriesBusyTimer;
    QTimer m_detailRetryTimer;
    QTimer m_heldKeyTimer;
    bool m_keyHeld = false; // An arrow key in one of the lists
    QList<VaultSession::EntryItem> m_pendingEntryMatches;
    int m_pendingEntryNextIndex = 0;
    QUuid m_pendingEntryTargetId;
    QUuid m_pendingEntryPrevId;
    bool m_pendingEntryForceDetail = false;
    bool m_pendingEntryTargetExists = false;
    bool m_pendingEntrySelectedFound = false;
    int m_pendingEntryMatchCount = 0;
    bool m_entriesUpdating = false;
    // The last edited entry stays listed until the search or filter it was edited in (m_keptEntryView) changes
    QUuid m_keptEntryId;
    std::optional<VaultSession::EntryFilter> m_keptEntryView;
    bool m_autoSavePending = false;
    QDeadlineTimer m_autoSaveListDeadline;
    bool m_detailShowingMulti = false;
    GuiFrontendHost* m_frontendHost = nullptr;
    QPointer<Database> m_connectedDatabase;
    QSharedPointer<Database> m_keeShareDatabase;
#ifdef KPXC_FEATURE_FDOSECRETS
    QPointer<DatabaseTabWidget> m_fdoBridgeTabs;
    QPointer<DatabaseWidget> m_fdoBridgeWidget;
    QPointer<DatabaseWidget> m_pendingFdoUnlockWidget;
    QPointer<FdoSecretsPlugin> m_fdoSecretsPlugin;
    QString m_fdoBridgePath;
#endif
    InactivityTimer* m_inactivityTimer = nullptr;
    QPointer<QSystemTrayIcon> m_trayIcon;
    QPointer<QMenu> m_trayMenu;
    QString m_trayMenuContent;
    BarService* m_barService = nullptr;
    QList<QUuid> m_recentFromBar;
    QPointer<QAction> m_quitAction;
    QPointer<QAction> m_clearSshAgentAction;
#ifdef KPXC_FEATURE_BROWSER
    QPointer<QAction> m_importPasskeyAction;
#endif
    QPointer<EntryEditorWidget> m_editor;
    QPointer<QDialog> m_generatorDialog;
    QPointer<QDialog> m_appSettingsDialog;
    QPointer<QDialog> m_dbSettingsDialog;
    QPointer<QDialog> m_reportsDialog;
    QPointer<QDialog> m_aboutDialog;
    QPointer<QDialog> m_updateDialog;
#ifdef KPXC_FEATURE_NETWORK
    void createVaultSync();
    void openSyncDialog();
    VaultSync* m_vaultSync = nullptr;
    QPointer<QDialog> m_syncDialog;
    QAction* m_deviceSyncAction = nullptr;
#endif
    bool m_reloadWithoutAsking = false;
    QPointer<QDialog> m_totpQrDialog;
    QPointer<QDialog> m_htmlExportDialog;
    QPointer<QuickUnlockDialog> m_quickUnlockDialog;
    QTimer m_totpTimer;
    QTimer m_externalMutationTimer;

    QWidget* m_body = nullptr;
    QWidget* m_menuControls = nullptr;
    QMenu* m_mainMenu = nullptr;
    QAction* m_generatorAction = nullptr;
    QAction* m_settingsAction = nullptr;
    QFrame* m_toast = nullptr;
    QLabel* m_toastText = nullptr;
    QTimer m_toastTimer;
    QLabel* m_listTitle = nullptr;
    bool m_historyExpanded = false;
    QStackedWidget* m_pages = nullptr;
    QLabel* m_fileLabel = nullptr;
    QFrame* m_vaultSwitch = nullptr;
    QFrame* m_vaultBar = nullptr;
    QWidget* m_vaultText = nullptr;
    QLabel* m_vaultInitial = nullptr;
    QWidget* m_sidebar = nullptr;
    QPushButton* m_narrowButton = nullptr;
    QAction* m_narrowAction = nullptr;
    QWidget* m_narrowFooter = nullptr;
    SidebarSlide* m_sidebarSlide = nullptr;
    int m_sidebarListWidth = 0;
    bool m_sidebarNarrow = false; // Only a column of icons
    bool m_canSwitchVault = false;
    QPointer<QMenu> m_vaultSwitchMenu;
    QPixmap m_vaultPicture; // Only while it is being locked
    QPointer<QDialog> m_widgetNotice;
    QLabel* m_status = nullptr;
    QLineEdit* m_password = nullptr;
    QLineEdit* m_keyFile = nullptr;
    QPushButton* m_keyFileBrowseButton = nullptr;
    QCheckBox* m_useHardwareKey = nullptr;
    QComboBox* m_hardwareKeyCombo = nullptr;
    QPushButton* m_refreshHardwareKeys = nullptr;
    QPushButton* m_lockAllButton = nullptr;
    QPushButton* m_vaultMenuButton = nullptr;
    QMenu* m_vaultMenu = nullptr;
    QMenu* m_recentMenu = nullptr;
    QMenu* m_exportMenu = nullptr;
    QStringList m_remoteSyncProfiles;
    RemoteSyncState::DatabaseRecord m_syncRecord;
    QString m_currentDbFileSha256;
    QString m_activeSyncProfile;
    QString m_activeSyncStage;
    QString m_lastSyncError;
    QString m_lastSyncErrorProfile;
    QString m_bannerFullError;
    QTimer m_syncAgeTimer;
    QTimer m_syncBannerTimer;
    int m_syncBannerAutoHideMs = 0;

    QPushButton* m_syncButton = nullptr;
    QMenu* m_syncMenu = nullptr;
    QFrame* m_syncBanner = nullptr;

    QAction* m_manageTemplatesAction = nullptr;
    QAction* m_manageTagsAction = nullptr;
    QMenu* m_accentMenu = nullptr;

    struct IconChoice
    {
        int number = 0;
        QUuid uuid;
    };
    std::optional<IconChoice> pickIcon(const IconChoice& current);
    void showTypeContextMenu(const QString& typeId, const QPoint& globalPos);
    void storeType(const VaultSession::TemplateInfo& type, const VaultSession::TemplateDefinitionEdit& edit);
    void changeTypeIcon(const VaultSession::TemplateInfo& type);
    void deleteType(const VaultSession::TemplateInfo& type);
    void showTagContextMenu(const QString& tag, const QPoint& globalPos);
    std::optional<IconChoice> tagIcon(const QString& tag) const;
    void storeTagIcon(const QString& tag, const std::optional<IconChoice>& icon);
    QList<QUuid> entriesWithTag(const QString& tag) const;
    // Also those that were made in the list of tags and are on no entry yet
    QList<VaultSession::TagItem> allTags() const;
    QStringList allTagNames() const;
    QStringList ownTags() const;
    void storeOwnTags(QStringList tags);
    QString askTagName(const QString& title, const QString& label, const QString& name);
    QString createTag();
    void changeTagIcon(const QString& tag);
    void resetTagIcon(const QString& tag);
    void openTagManager();
    // The new name, or nothing
    QString renameTag(const QString& tag);
    void deleteTag(const QString& tag);
    void refreshAfterSidebarEdit();
    void createTemplateInteractive(QWidget* dialogParent = nullptr);
    void editTemplateInteractive(const QString& templateId, QWidget* dialogParent = nullptr);
    void saveEntryAsTemplateInteractive(const QUuid& entryId);
    void openTemplateManager();
    QLabel* m_syncBannerTitle = nullptr;
    QLabel* m_syncBannerDetail = nullptr;
    QProgressBar* m_syncBannerProgress = nullptr;
    QPushButton* m_syncBannerRetryButton = nullptr;
    QPushButton* m_syncBannerDetailsButton = nullptr;
    QPushButton* m_syncBannerDismissButton = nullptr;
    QPushButton* m_themeMenuButton = nullptr;
    QMenu* m_themeMenu = nullptr;
    QActionGroup* m_lookActions = nullptr;
    QActionGroup* m_themeActions = nullptr;
    QAction* m_alwaysOnTopAction = nullptr;
    QAction* m_trayIconAction = nullptr;
    QAction* m_barWidgetAction = nullptr;
    QAction* m_onlyInTrayAction = nullptr;
    QAction* m_fullScreenAction = nullptr;
    QAction* m_allowScreenCaptureAction = nullptr;
    QAction* m_compactModeAction = nullptr;
    QAction* m_compactViewAction = nullptr;
    QAction* m_stripedRowsAction = nullptr;
    QAction* m_scaleFactorAction = nullptr;
    QAction* m_openAction = nullptr;
    QAction* m_newDatabaseAction = nullptr;
    QAction* m_importAction = nullptr;
    QAction* m_saveAsAction = nullptr;
    QAction* m_saveBackupAction = nullptr;
    QAction* m_dbSettingsAction = nullptr;
    QAction* m_changeKeyAction = nullptr;
    QAction* m_reportsAction = nullptr;
    QAction* m_quickAutoTypeAction = nullptr;
    QAction* m_checkUpdatesAction = nullptr;
    QAction* m_aboutAction = nullptr;
    QAction* m_updateAction = nullptr;
    QPushButton* m_generatorButton = nullptr;
    QPushButton* m_settingsButton = nullptr;
    Padlock* m_unlockButton = nullptr;
    QLabel* m_unlockTitle = nullptr;
    LockButton* m_lockButton = nullptr;
    bool m_saveFailed = false;
    QPushButton* m_saveButton = nullptr;
    QPushButton* m_newGroupButton = nullptr;
    QPushButton* m_newEntryButton = nullptr;
    QMenu* m_newTemplateMenu = nullptr;
    QSplitter* m_splitter = nullptr;
    QTreeWidget* m_groups = nullptr;
    QLineEdit* m_search = nullptr;
    QAction* m_searchAction = nullptr;
    QToolButton* m_searchHelpButton = nullptr;
    QFrame* m_searchHelpPopup = nullptr;
    QuickFilterKind m_quickFilter = QuickFilterKind::All;
    QString m_quickFilterTemplateId;
    QScrollArea* m_quickFilterScroll = nullptr;
    QWidget* m_quickFilterContainer = nullptr;
    QHBoxLayout* m_quickFilterLayout = nullptr;
    QPushButton* m_clearFiltersButton = nullptr;
    QComboBox* m_sortCombo = nullptr;
    QLabel* m_entriesCountLabel = nullptr;
    QListWidget* m_entries = nullptr;
    EntryListDelegate* m_entryListDelegate = nullptr;
    QStackedWidget* m_listStack = nullptr;
    QStackedWidget* m_detailStack = nullptr;
    SidebarDrag* m_sidebarDrag = nullptr;
    SystemKeyring* m_systemKeyring = nullptr;
    SystemKeyringView* m_systemKeyringView = nullptr;
    bool m_systemKeyringOpen = false;
    QList<QShortcut*> m_entryShortcuts;
    QScrollArea* m_detail = nullptr;
    QWidget* m_editorContainer = nullptr;

    QLabel* m_totpCodeLabel = nullptr;
    QProgressBar* m_totpProgress = nullptr;
};

#endif // KEEPASSXC_MODERNWINDOW_H
