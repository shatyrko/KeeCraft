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

#ifndef KEEPASSXC_ENTRYEDITORWIDGET_H
#define KEEPASSXC_ENTRYEDITORWIDGET_H

#include "config-keepassx.h"
#include "core/VaultSession.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include <functional>

class ChoiceButton;
class NumberStepper;
class ChoiceMenu;
class CustomFieldsEditor;
class FoldButton;
class StrengthBar;
class NotePanel;
class PasswordGeneratorPanel;
class QCheckBox;
class QComboBox;
class QFormLayout;
class EntryBar;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPixmap;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QScrollArea;
class QSpinBox;
class QVBoxLayout;

class EntryEditorWidget : public QWidget
{
    Q_OBJECT

public:
#ifdef KPXC_FEATURE_SSHAGENT
    struct SshAgentDraft
    {
        bool presentOnEntry = false;
        bool modified = false;
        bool allowUse = false;
        bool addAtOpen = false;
        bool removeAtClose = false;
        bool confirmUse = false;
        bool useLifetime = false;
        int lifetimeSeconds = 0;
        QString selectedType = QStringLiteral("attachment");
        QString attachmentName;
        QString fileName;
        QString keyType;
        QString keyFingerprint;
        bool keyEncrypted = false;
    };
#endif

    EntryEditorWidget(const VaultSession::EntryDetails& details,
                      const QList<VaultSession::GroupItem>& groups,
                      const QStringList& vaultTags,
                      const QList<VaultSession::TemplateInfo>& templates,
                      bool autoSave,
                      QWidget* parent = nullptr,
                      const QHash<QString, QString>& initialSecrets = {});
    EntryEditorWidget(const QUuid& targetGroupId,
                      const QList<VaultSession::GroupItem>& groups,
                      const QString& defaultUserName,
                      const QStringList& vaultTags,
                      const QList<VaultSession::TemplateInfo>& templates,
                      const QString& initialTemplateId,
                      bool autoSave,
                      QWidget* parent = nullptr);
    ~EntryEditorWidget() override;

    // The icons that folders, types and tags have in the sidebar
    struct ChoiceIcons
    {
        std::function<QIcon(const QUuid&)> folder;
        std::function<QIcon(const QString&)> type;
        std::function<QIcon(const QString&)> tag; // Without a name: the usual one
    };
    void setChoiceIcons(const ChoiceIcons& choiceIcons);

    bool isNewEntry() const;
    bool isDirty() const;
    QUuid selectedGroupId() const;
    int selectedIconNumber() const;
    QUuid selectedIconUuid() const;
    QString currentUrl() const;
    void setSelectedIcon(int iconNumber, const QUuid& iconUuid, const QPixmap& preview, bool markModified = true);
    void addAttachmentData(const QString& name, const QByteArray& data);
    // Where the files come from that the entry already has
    void setAttachmentSource(const std::function<QByteArray(const QString&)>& source);
#ifdef KPXC_FEATURE_SSHAGENT
    void setSshAgentDraft(const SshAgentDraft& draft);
    SshAgentDraft sshAgentDraft() const;
#endif
    VaultSession::EntryEdit buildEdit() const;

    void focusTitle();
    // In a secure note
    void focusNote(int position);
    void focusCustomFields();
    void setError(const QString& message, QWidget* place = nullptr);
    // Shows it beside what was refused
    void showProblem(const QString& message, const VaultSession::EditProblem& problem);
    void showAutoTypeError(const QString& message);
    void clearSecrets();

signals:
    void saveRequested();
    void cancelRequested();
    void iconPickRequested();
    void attachmentOpened(const QString& name, const QByteArray& data);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    struct StandardRow
    {
        QString key;
        QLineEdit* line = nullptr;
        QPlainTextEdit* text = nullptr;
        QPushButton* show = nullptr;
        bool protectedValue = false;
        bool hasValue = false;
    };

    struct TemplateRow
    {
        QString key;
        VaultSession::FieldType type = VaultSession::FieldType::Inline;
        QLineEdit* line = nullptr;
        QPlainTextEdit* text = nullptr;
        QPushButton* show = nullptr;
        bool originallyProtected = false;
        bool isProtected = false;
        bool hasValue = false;
        bool existsOnEntry = false;
    };

    void initUi(const QString& nameless,
                const QList<VaultSession::Field>& fields,
                const QList<VaultSession::AttachmentInfo>& attachments,
                const VaultSession::PasswordStrength& initialStrength,
                const VaultSession::TotpInfo& totp,
                const QStringList& entryTags,
                const QStringList& vaultTags,
                const QList<VaultSession::GroupItem>& groups,
                const QUuid& initialGroupId,
                bool canChangeGroup,
                const QList<VaultSession::TemplateInfo>& templates,
                const QString& initialTemplateId,
                int initialIconNumber,
                const QUuid& initialIconUuid,
                bool initialExpires,
                const QDateTime& initialExpiryTime,
                bool initialAutoTypeEnabled,
                const QString& initialAutoTypeSequence,
                const QString& effectiveAutoTypeSequence,
                const QList<VaultSession::AutoTypeAssociationItem>& autoTypeAssociations,
                bool browserHideEntry,
                bool browserSkipAutoSubmit,
                bool browserOnlyHttpAuth,
                bool browserNotHttpAuth,
                const QList<VaultSession::LinkItem>& links,
                bool autoSave);
    void addStandardRow(QFormLayout* form, const VaultSession::Field& field);
    void rebuildTemplateFields();
    void rebuildAttachmentsUi();
    void rebuildAutoTypeAssociationsUi();
    QWidget* createLinks(QWidget* parent);
    QPushButton* createLinkPlus(QWidget* parent);
    void addLinkRow(const VaultSession::LinkItem& link);
    void updateLinkRows();
    void placeError();
    QList<VaultSession::LinkItem> currentLinks() const;
    QIcon folderIcon(int row) const;
    QIcon typeIcon(int row) const;
    QIcon tagIcon(const QString& tag) const;
    void syncSshControls();
    void syncSshAttachmentChoices();
    bool isSshKeyTemplateActive() const;
    void setTemplateFieldValue(const QString& key, const QString& value);
#ifdef KPXC_FEATURE_SSHAGENT
    QWidget* buildSshKeyPanel(QWidget* parent);
    QString activeSshAttachmentName() const;
    bool applyPrivateKeyData(const QByteArray& rawPem, const QString& preferredName, QString* errorOut);
    void generateAndAttachSshKey();
    void importSshKeyFile();
    void applyPastedSshKey();
    void clearAttachedSshKey();
    void updateSshKeyUi();
#endif
    void updateLoginFieldsVisibility();
    void updateNotePage();
    void takeNote() const;
    QPlainTextEdit* notesText() const;
    void updatePasswordStrengthDisplay();
    void updateTotpState();
    struct LinkRow
    {
        VaultSession::LinkItem link;
        QString original;
        QWidget* widget = nullptr;
        QLineEdit* edit = nullptr;
        QPushButton* plus = nullptr;
    };

    void fillChoices(ChoiceMenu* menu, QComboBox* list);
    void updateChoices();
    void updateSummaries();
    void setExpiry(const QDateTime& when);
    void fillTagsMenu();
    void setTag(const QString& tag, bool wanted);
    void addNewTag();
    void markDirty();

    bool m_isNew = false;
    bool m_dirty = false;
    bool m_passwordChanged = false;
    bool m_tagsChanged = false;
    bool m_templateChanged = false;
    bool m_iconChanged = false;
    bool m_expiryChanged = false;
    bool m_autoTypeChanged = false;
    bool m_autoTypeAssocsChanged = false;
    bool m_browserChanged = false;
    bool m_linksChanged = false;
    bool m_hasLoginValues = false;
    bool m_initialTotpConfigured = false;
    int m_iconNumber = 0;
    QUuid m_iconUuid;
    QUuid m_initialGroupId;
    QString m_defaultUserName;
    QString m_selectedTemplateId;
    QList<VaultSession::TemplateInfo> m_templates;
    QList<VaultSession::AttachmentInfo> m_existingAttachments;
    QMap<QString, QByteArray> m_stagedAttachmentsAdd;
    QStringList m_stagedAttachmentsRemove;
    std::function<QByteArray(const QString&)> m_attachmentSource;
    QHash<QString, VaultSession::Field> m_initialCustomFields;
    QHash<QString, VaultSession::Field> m_initialTemplateFields;
    QHash<QString, QString> m_initialSecrets;
    QHash<QString, QString> m_draftTemplateValues;
    QSet<QString> m_editedStandardKeys;
    QSet<QString> m_editedTemplateKeys;
    VaultSession::PasswordStrength m_initialStrength;
    QStringList m_initialTags;
    QList<VaultSession::AutoTypeAssociationItem> m_autoTypeAssociations;
    QList<VaultSession::LinkItem> m_links;
#ifdef KPXC_FEATURE_SSHAGENT
    SshAgentDraft m_sshDraft;
#endif

    QScrollArea* m_scroll = nullptr;
    NotePanel* m_note = nullptr;
    QWidget* m_header = nullptr;
    EntryBar* m_bar = nullptr;
    QWidget* m_column = nullptr;
    QWidget* m_noteBar = nullptr;
    QTimer* m_noteTimer = nullptr;
    mutable bool m_noteChanged = false; // Not taken over into the plain field yet
    QFormLayout* m_notesForm = nullptr;
    int m_notesFormRow = 0;
    bool m_showsNotePage = false;
    QLabel* m_errorLabel = nullptr;
    QPointer<QWidget> m_errorPlace;
    QPushButton* m_sshGenConfirm = nullptr;
    QPushButton* m_sshPasteConfirm = nullptr;
    ChoiceButton* m_totpChoice = nullptr;
    ChoiceButton* m_totpAlgorithmChoice = nullptr;
    QPushButton* m_iconButton = nullptr;
    QComboBox* m_groupCombo = nullptr;
    QComboBox* m_templateCombo = nullptr;
    QWidget* m_templateFieldsHost = nullptr;
    QFormLayout* m_templateFieldsLayout = nullptr;
    QList<TemplateRow> m_templateRows;
    QCheckBox* m_showLoginFields = nullptr;
    QWidget* m_loginContainer = nullptr;
    QList<StandardRow> m_standardRows;
    QLineEdit* m_title = nullptr;
    QLabel* m_userNameLabel = nullptr;
    QLineEdit* m_userName = nullptr;
    QLabel* m_passwordLabel = nullptr;
    QLineEdit* m_password = nullptr;
    QLabel* m_urlLabel = nullptr;
    QLineEdit* m_url = nullptr;
    QPushButton* m_showPassword = nullptr;
    QPushButton* m_generateToggle = nullptr;
    StrengthBar* m_strengthBar = nullptr;
    QPushButton* m_passwordLargeType = nullptr;
    QLabel* m_strengthLabel = nullptr;
    PasswordGeneratorPanel* m_generator = nullptr;

    QWidget* m_totpSection = nullptr;
    QCheckBox* m_addTotp = nullptr;
    QCheckBox* m_replaceTotp = nullptr;
    QCheckBox* m_removeTotp = nullptr;
    QWidget* m_totpDrawer = nullptr;
    QLineEdit* m_totpSecret = nullptr;
    QPushButton* m_showTotpSecret = nullptr;
    QPushButton* m_pasteTotpUri = nullptr;
    QComboBox* m_totpType = nullptr;
    NumberStepper* m_totpDigits = nullptr;
    NumberStepper* m_totpStep = nullptr;
    QComboBox* m_totpAlgorithm = nullptr;
    QLabel* m_totpUriHint = nullptr;

    bool m_expires = false;
    QDateTime m_expiry;
    ChoiceIcons m_choiceIcons;
    ChoiceButton* m_folderChoice = nullptr;
    ChoiceButton* m_typeChoice = nullptr;
    ChoiceButton* m_tagsChoice = nullptr;
    ChoiceButton* m_expiryChoice = nullptr;
    QMenu* m_tagsMenu = nullptr;
    QLineEdit* m_newTag = nullptr;
    QStringList m_knownTags;
    QCheckBox* m_autoTypeEnabled = nullptr;
    QLineEdit* m_autoTypeSequence = nullptr;
    FoldButton* m_autoTypeFold = nullptr;
    QWidget* m_autoTypeAssocContainer = nullptr;
    QListWidget* m_autoTypeAssocList = nullptr;
    QComboBox* m_autoTypeWindowCombo = nullptr;
    QLineEdit* m_autoTypeAssocSequenceEdit = nullptr;
    QPushButton* m_autoTypeAddAssoc = nullptr;
    QPushButton* m_autoTypeRemoveAssoc = nullptr;

    QWidget* m_linksHost = nullptr;
    QVBoxLayout* m_linksLayout = nullptr;
    QPushButton* m_urlPlus = nullptr;
    QList<LinkRow> m_linkRows;

#ifdef KPXC_FEATURE_BROWSER
    FoldButton* m_browserFold = nullptr;
    QWidget* m_browserContainer = nullptr;
    QCheckBox* m_browserHideCheck = nullptr;
    QCheckBox* m_browserSkipAutoSubmitCheck = nullptr;
    QCheckBox* m_browserOnlyHttpAuthCheck = nullptr;
    QCheckBox* m_browserNotHttpAuthCheck = nullptr;
#endif

#ifdef KPXC_FEATURE_SSHAGENT
    QWidget* m_sshKeyPanel = nullptr;
    QLabel* m_sshKeyStatus = nullptr;
    QPushButton* m_sshGenToggle = nullptr;
    QPushButton* m_sshImportBtn = nullptr;
    QPushButton* m_sshPasteToggle = nullptr;
    QPushButton* m_sshClearKeyBtn = nullptr;
    QWidget* m_sshGenDrawer = nullptr;
    QComboBox* m_sshGenType = nullptr;
    QLineEdit* m_sshGenComment = nullptr;
    QWidget* m_sshPasteDrawer = nullptr;
    QLineEdit* m_sshPasteName = nullptr;
    QPlainTextEdit* m_sshPasteEdit = nullptr;

    FoldButton* m_sshFold = nullptr;
    QWidget* m_sshContainer = nullptr;
    QCheckBox* m_sshEnableCheck = nullptr;
    QCheckBox* m_sshAddOnOpenCheck = nullptr;
    QCheckBox* m_sshRemoveOnCloseCheck = nullptr;
    QCheckBox* m_sshConfirmCheck = nullptr;
    QCheckBox* m_sshLifetimeCheck = nullptr;
    QSpinBox* m_sshLifetimeSpin = nullptr;
    QRadioButton* m_sshAttachmentRadio = nullptr;
    QComboBox* m_sshAttachmentCombo = nullptr;
    QRadioButton* m_sshFileRadio = nullptr;
    QWidget* m_sshFileRowHost = nullptr;
    QLineEdit* m_sshFileEdit = nullptr;
    QPushButton* m_sshBrowseButton = nullptr;
#endif

    QLineEdit* m_tagsEdit = nullptr;
    CustomFieldsEditor* m_customFields = nullptr;
    QWidget* m_attachmentsListHost = nullptr;
    QVBoxLayout* m_attachmentsListLayout = nullptr;
    QPushButton* m_addAttachmentButton = nullptr;
    QTimer m_strengthTimer;
};

#endif // KEEPASSXC_ENTRYEDITORWIDGET_H
