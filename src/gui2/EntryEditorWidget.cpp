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

#include "EntryEditorWidget.h"
#include "EntryBar.h"

#include "EntryControls.h"
#include "EntryIconButton.h"
#include "GrowingTextEdit.h"
#include "LargeTypeView.h"
#include "NotePanel.h"

#include "AttachmentView.h"
#include "CustomFieldsEditor.h"
#include "FlowLayout.h"
#include "ModernTheme.h"
#include "PasswordGeneratorPanel.h"
#include "Popups.h"
#include "ScrollFade.h"
#include "autotype/AutoType.h"
#include "core/Clock.h"
#include "core/EntryAttributes.h"
#include "core/Tools.h"
#include "gui/DatabaseIcons.h"
#include "gui/Icons.h"
#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/OpenSSHKey.h"
#include "sshagent/OpenSSHKeyGen.h"
#endif

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidgetAction>

#include <algorithm>

namespace
{
    // What the lists of folders and types know about a line
    constexpr int ShortNameRole = Qt::UserRole + 1;
    constexpr int DepthRole = Qt::UserRole + 2;

    QLabel* makeLabel(const QString& text, QWidget* parent, const QString& role = {})
    {
        auto* widget = new QLabel(text, parent);
        widget->setTextFormat(Qt::PlainText);
        widget->setWordWrap(true);
        if (!role.isEmpty()) {
            widget->setProperty("role", role);
        }
        return widget;
    }

    QStringList parseTagsText(const QString& raw)
    {
        static const QRegularExpression splitter(QStringLiteral("[,;\\t]"));
        QStringList result;
        for (const auto& part : raw.split(splitter, Qt::SkipEmptyParts)) {
            const auto trimmed = part.trimmed();
            if (!trimmed.isEmpty() && !result.contains(trimmed)) {
                result.append(trimmed);
            }
        }
        return result;
    }

    bool templateIncludesKey(const VaultSession::TemplateInfo* tmpl, const QString& key)
    {
        if (!tmpl) {
            return false;
        }
        return std::any_of(
            tmpl->fields.cbegin(), tmpl->fields.cend(), [&key](const VaultSession::TemplateField& field) {
                return field.type != VaultSession::FieldType::Divider && field.key == key;
            });
    }

    const VaultSession::TemplateInfo* findTemplateById(const QList<VaultSession::TemplateInfo>& templates,
                                                       const QString& id)
    {
        if (id.isEmpty()) {
            return nullptr;
        }
        for (const auto& tmpl : templates) {
            if (tmpl.id == id) {
                return &tmpl;
            }
        }
        return nullptr;
    }

    QList<VaultSession::Field> defaultNewFields(const QString& defaultUserName)
    {
        return {
            {EntryAttributes::TitleKey, EntryAttributes::TitleKey, {}, false, false, false, false},
            {EntryAttributes::UserNameKey,
             EntryEditorWidget::tr("Username"),
             defaultUserName,
             false,
             !defaultUserName.isEmpty(),
             false,
             false},
            {EntryAttributes::PasswordKey, EntryAttributes::PasswordKey, {}, true, false, false, false},
            {EntryAttributes::URLKey, EntryAttributes::URLKey, {}, false, false, false, false},
            {EntryAttributes::NotesKey, EntryAttributes::NotesKey, {}, false, false, false, false},
        };
    }

    QString totpSummary(const VaultSession::TotpInfo& totp)
    {
        if (!totp.valid) {
            return EntryEditorWidget::tr("Configured (invalid)");
        }
        if (totp.steam) {
            return EntryEditorWidget::tr("Configured (Steam, %1s)").arg(totp.step);
        }
        return EntryEditorWidget::tr("Configured (%1 digits, %2s)").arg(totp.digits).arg(totp.step);
    }

    void wipeString(QString& value)
    {
        VaultSession::scrubSecret(value);
    }

    void wipeSecretMap(QHash<QString, QString>& map)
    {
        for (auto it = map.begin(); it != map.end(); ++it) {
            wipeString(it.value());
        }
        map.clear();
    }

    void wipeLineEdit(QLineEdit* edit)
    {
        if (!edit) {
            return;
        }
        const QSignalBlocker block(edit);
        const int len = edit->text().size();
        if (len > 0) {
            edit->setText(QString(len, QChar(0)));
        }
        edit->clear();
        edit->setEchoMode(QLineEdit::Password);
    }

    void wipePlainTextEdit(QPlainTextEdit* edit)
    {
        if (!edit) {
            return;
        }
        const QSignalBlocker block(edit);
        const int len = edit->toPlainText().size();
        if (len > 0) {
            edit->setPlainText(QString(len, QChar(0)));
        }
        edit->clear();
    }

    QString multilineMaskText(const QString& value)
    {
        const int lines = value.isEmpty() ? 0 : (value.count(QLatin1Char('\n')) + 1);
        return EntryEditorWidget::tr("•••••••• (%n line(s))", "", lines);
    }
} // namespace

EntryEditorWidget::EntryEditorWidget(const VaultSession::EntryDetails& details,
                                     const QList<VaultSession::GroupItem>& groups,
                                     const QStringList& vaultTags,
                                     const QList<VaultSession::TemplateInfo>& templates,
                                     bool autoSave,
                                     QWidget* parent,
                                     const QHash<QString, QString>& initialSecrets)
    : QWidget(parent)
    , m_isNew(false)
    , m_initialSecrets(initialSecrets)
    , m_initialStrength(details.passwordStrength)
    , m_initialTags(details.tags)
{
    const auto initialTemplateId =
        details.templateId.isNull() ? QString() : Tools::uuidToHex(details.templateId).toUpper();
    initUi(tr("Untitled entry"),
           details.fields,
           details.attachments,
           details.passwordStrength,
           details.totp,
           details.tags,
           vaultTags,
           groups,
           details.groupId,
           !details.recycled,
           templates,
           initialTemplateId,
           details.iconNumber,
           details.iconUuid,
           details.expires,
           details.expiryTime,
           details.autoTypeEnabled,
           details.defaultAutoTypeSequence,
           details.effectiveAutoTypeSequence,
           details.autoTypeAssociations,
           details.browserHideEntry,
           details.browserSkipAutoSubmit,
           details.browserOnlyHttpAuth,
           details.browserNotHttpAuth,
           details.links,
           autoSave);
    // A standard type that the entry was recognized by, without a link to it
    if (initialTemplateId.isEmpty() && !details.isTemplateDefinition && !details.templateName.isEmpty()) {
        const QSignalBlocker blocker(m_templateCombo);
        m_templateCombo->setCurrentIndex(std::max(0, m_templateCombo->findText(details.templateName)));
        updateLoginFieldsVisibility();
        updateChoices();
    }
}

EntryEditorWidget::EntryEditorWidget(const QUuid& targetGroupId,
                                     const QList<VaultSession::GroupItem>& groups,
                                     const QString& defaultUserName,
                                     const QStringList& vaultTags,
                                     const QList<VaultSession::TemplateInfo>& templates,
                                     const QString& initialTemplateId,
                                     bool autoSave,
                                     QWidget* parent)
    : QWidget(parent)
    , m_isNew(true)
    , m_defaultUserName(defaultUserName)
{
    const auto* initialTemplate = findTemplateById(templates, initialTemplateId);
    const QString effectiveUserName =
        (!initialTemplate || templateIncludesKey(initialTemplate, EntryAttributes::UserNameKey)) ? defaultUserName
                                                                                                 : QString();
    const int initialIconNumber = initialTemplate ? initialTemplate->iconNumber : 0;
    const QUuid initialIconUuid = initialTemplate ? initialTemplate->iconUuid : QUuid();
    initUi(tr("New entry"),
           defaultNewFields(effectiveUserName),
           {},
           {},
           {},
           {},
           vaultTags,
           groups,
           targetGroupId,
           true,
           templates,
           initialTemplateId,
           initialIconNumber,
           initialIconUuid,
           false,
           {},
           true,
           {},
           QStringLiteral("{USERNAME}{TAB}{PASSWORD}{ENTER}"),
           {},
           false,
           false,
           false,
           false,
           {},
           autoSave);
}

EntryEditorWidget::~EntryEditorWidget()
{
    clearSecrets();
}

void EntryEditorWidget::initUi(const QString& nameless,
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
                               bool autoSave)
{
    m_iconNumber = initialIconNumber;
    m_iconUuid = initialIconUuid;
    m_initialStrength = initialStrength;
    m_initialGroupId = initialGroupId;
    m_templates = templates;
    m_selectedTemplateId = initialTemplateId;
    m_existingAttachments = attachments;
    m_autoTypeAssociations = autoTypeAssociations;
    m_links = links;

    m_strengthTimer.setSingleShot(true);
    m_strengthTimer.setInterval(60);
    connect(&m_strengthTimer, &QTimer::timeout, this, &EntryEditorWidget::updatePasswordStrengthDisplay);

    if (!m_isNew) {
        m_initialTotpConfigured = totp.configured;
        m_hasLoginValues = totp.configured;
        for (const auto& field : fields) {
            if ((field.key == EntryAttributes::UserNameKey || field.key == EntryAttributes::PasswordKey
                 || field.key == EntryAttributes::URLKey)
                && field.hasValue) {
                m_hasLoginValues = true;
            }
            if (field.custom && field.existsOnEntry) {
                m_initialCustomFields.insert(field.key, field);
            }
            if (field.fromTemplate) {
                m_initialTemplateFields.insert(field.key, field);
            }
        }
    }

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);

    auto* headerPanel = new QWidget(this);
    m_header = headerPanel;
    auto* headerLayout = new QHBoxLayout(headerPanel);
    headerLayout->setContentsMargins(28 - EntryIconButton::Room, EntryBar::TopMargin, 18, 6);
    headerPanel->setMaximumWidth(766);
    headerLayout->setSpacing(10);

    m_iconButton = new EntryIconButton(true, headerPanel);
    m_iconButton->setObjectName(QStringLiteral("editorIconButton"));
    m_iconButton->setIcon(QIcon(databaseIcons()->icon(std::max(0, m_iconNumber), IconSize::Large)));
    m_bar = new EntryBar(headerPanel);
    m_bar->setIcon(m_iconButton);
    m_bar->setTitle(nameless)->setObjectName(QStringLiteral("editorEntryTitle"));
    headerLayout->addWidget(m_bar, 1000);
    headerLayout->addStretch(1);

    auto* cancelButton = new QPushButton(tr("Cancel"), headerPanel);
    cancelButton->setObjectName(QStringLiteral("editorCancel"));
    cancelButton->setProperty("role", QStringLiteral("subtleAction"));
    auto* saveButton = new QPushButton(autoSave ? tr("Save") : tr("Apply"), headerPanel);
    saveButton->setObjectName(QStringLiteral("editorSave"));
    saveButton->setProperty("role", QStringLiteral("primaryAction"));
    saveButton->setDefault(true);
    headerLayout->addWidget(cancelButton);
    headerLayout->addWidget(saveButton);
    // In the middle above the column, also in a wide window
    auto* headerRow = new QHBoxLayout;
    headerRow->addWidget(headerPanel, 1);
    root->addLayout(headerRow);

    m_errorLabel = makeLabel({}, this);
    m_errorLabel->setObjectName(QStringLiteral("editorError"));
    m_errorLabel->setContentsMargins(4, 0, 2, 0);
    m_errorLabel->setVisible(false);
    root->addWidget(m_errorLabel);

    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("detailScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    if (m_scroll->viewport()) {
        m_scroll->viewport()->setObjectName(QStringLiteral("detailViewport"));
    }
    auto* panel = new QWidget(m_scroll);
    panel->setObjectName(QStringLiteral("entryDetails"));
    // The same readable column as the entry view
    auto* columns = new QHBoxLayout(panel);
    columns->setContentsMargins(28, 4, 18, 24); // 10 of the right margin is the scroll bar
    auto* column = new QWidget(panel);
    column->setMaximumWidth(720);
    m_column = column;
    columns->addWidget(column, 1);
    auto* body = new QVBoxLayout(column);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(26);

    auto* fieldsCard = new QFrame(panel);
    fieldsCard->setObjectName(QStringLiteral("fieldCard"));
    auto* fieldsCardLayout = new QVBoxLayout(fieldsCard);
    fieldsCardLayout->setContentsMargins(0, 0, 0, 0);
    fieldsCardLayout->setSpacing(10);

    auto* topFormHost = new QWidget(fieldsCard);
    auto* topForm = new QFormLayout(topFormHost);
    topForm->setContentsMargins(0, 0, 0, 0);
    topForm->setFormAlignment(Qt::AlignTop);
    topForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    topForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    for (const auto& field : fields) {
        if (field.key == EntryAttributes::TitleKey) {
            addStandardRow(topForm, field);
            break;
        }
    }

    // The title of a note and then its text, before the rest
    fieldsCardLayout->addWidget(topFormHost);
    m_note = new NotePanel(true, fieldsCard);
    m_note->setObjectName(QStringLiteral("editorNotePage"));
    fieldsCardLayout->addWidget(m_note);
#ifdef KPXC_FEATURE_SSHAGENT
    m_sshKeyPanel = buildSshKeyPanel(fieldsCard);
    m_sshKeyPanel->setVisible(false);
    fieldsCardLayout->addWidget(m_sshKeyPanel);
#endif

    m_templateFieldsHost = new QWidget(fieldsCard);
    m_templateFieldsHost->setObjectName(QStringLiteral("editorTemplateFields"));
    m_templateFieldsLayout = new QFormLayout(m_templateFieldsHost);
    m_templateFieldsLayout->setContentsMargins(0, 0, 0, 0);
    m_templateFieldsLayout->setFormAlignment(Qt::AlignTop);
    m_templateFieldsLayout->setRowWrapPolicy(QFormLayout::WrapAllRows);
    m_templateFieldsLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    fieldsCardLayout->addWidget(m_templateFieldsHost);

    m_showLoginFields = new QCheckBox(tr("Show login fields (Username, Password, URL, TOTP)"), fieldsCard);
    m_showLoginFields->setObjectName(QStringLiteral("editorShowLoginFields"));
    fieldsCardLayout->addWidget(m_showLoginFields);

    m_loginContainer = new QWidget(fieldsCard);
    auto* form = new QFormLayout(m_loginContainer);
    form->setContentsMargins(0, 0, 0, 0);
    form->setFormAlignment(Qt::AlignTop);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    for (const auto& field : fields) {
        if (!field.custom && field.key != EntryAttributes::TitleKey && field.key != EntryAttributes::NotesKey) {
            addStandardRow(form, field);
        }
    }
    form->addRow(createLinks(m_loginContainer));

    // One-time password (TOTP) section
    auto* totpContainer = new QWidget(m_loginContainer);
    auto* totpLayout = new QVBoxLayout(totpContainer);
    totpLayout->setContentsMargins(0, 6, 0, 0);
    totpLayout->setSpacing(6);

    auto* totpControls = new QHBoxLayout;
    if (!m_isNew && totp.configured) {
        totpControls->addWidget(
            makeLabel(tr("One-time password: %1").arg(totpSummary(totp)), totpContainer, QStringLiteral("infoText")),
            1);
        m_replaceTotp = new QCheckBox(tr("Replace"), totpContainer);
        m_replaceTotp->setObjectName(QStringLiteral("editorReplaceTotp"));
        m_removeTotp = new QCheckBox(tr("Remove"), totpContainer);
        m_removeTotp->setObjectName(QStringLiteral("editorRemoveTotp"));
        totpControls->addWidget(m_replaceTotp);
        totpControls->addWidget(m_removeTotp);
    } else {
        m_addTotp = new QCheckBox(tr("Add one-time password"), totpContainer);
        m_addTotp->setObjectName(QStringLiteral("editorAddTotp"));
        totpControls->addWidget(m_addTotp);
        totpControls->addStretch();
    }
    totpLayout->addLayout(totpControls);

    m_totpDrawer = new QWidget(totpContainer);
    auto* totpForm = new QFormLayout(m_totpDrawer);
    totpForm->setContentsMargins(0, 4, 0, 0);
    totpForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    totpForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_totpSecret = new QLineEdit(m_totpDrawer);
    m_totpSecret->setObjectName(QStringLiteral("editorTotpSecret"));
    m_totpSecret->setEchoMode(QLineEdit::Password);
    m_totpSecret->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_totpSecret->setPlaceholderText(tr("Base32 secret or otpauth:// URI"));
    m_totpSecret->setAccessibleName(tr("TOTP secret"));
    m_showTotpSecret = new SteadyButton({tr("Show"), tr("Hide")}, m_totpDrawer);
    m_showTotpSecret->setObjectName(QStringLiteral("editorShowTotpSecret"));
    m_showTotpSecret->setProperty("role", QStringLiteral("subtleAction"));
    m_showTotpSecret->setCheckable(true);
    m_pasteTotpUri = new QPushButton(tr("Paste URI"), m_totpDrawer);
    m_pasteTotpUri->setObjectName(QStringLiteral("editorTotpPasteUri"));
    m_pasteTotpUri->setProperty("role", QStringLiteral("subtleAction"));
    totpForm->addRow(makeLabel(tr("Secret / URI"), m_totpDrawer, QStringLiteral("fieldLabel")), m_totpSecret);

    m_totpType = new QComboBox(m_totpDrawer);
    m_totpType->setObjectName(QStringLiteral("editorTotpType"));
    m_totpType->addItem(tr("Default (6 digits, 30s)"), 0);
    m_totpType->addItem(tr("Steam (5 chars)"), 1);
    m_totpType->addItem(tr("Custom"), 2);
    m_totpType->hide();
    auto* formatMenu = new ChoiceMenu(this);
    connect(formatMenu, &QMenu::aboutToShow, this, [this, formatMenu] { fillChoices(formatMenu, m_totpType); });
    m_totpChoice = new ChoiceButton(QStringLiteral("editorTotpChoice"), formatMenu, m_totpDrawer);

    m_totpDigits =
        new NumberStepper(QStringLiteral("editorTotpDigits"), tr("%1 digits"), tr("Length of the code"), m_totpDrawer);
    m_totpDigits->setRange(1, 10);
    m_totpDigits->setValue(totp.configured ? static_cast<int>(totp.digits) : 6);
    m_totpStep = new NumberStepper(
        QStringLiteral("editorTotpStep"), tr("%1 s"), tr("Seconds until there is a new code"), m_totpDrawer);
    m_totpStep->setRange(1, 86400, 15);
    m_totpStep->setValue(totp.configured ? static_cast<int>(totp.step) : 30);
    m_totpAlgorithm = new QComboBox(m_totpDrawer);
    m_totpAlgorithm->setObjectName(QStringLiteral("editorTotpAlgorithm"));
    m_totpAlgorithm->addItem(QStringLiteral("SHA-1"), 0);
    m_totpAlgorithm->addItem(QStringLiteral("SHA-256"), 1);
    m_totpAlgorithm->addItem(QStringLiteral("SHA-512"), 2);
    m_totpAlgorithm->hide();
    auto* algorithmMenu = new ChoiceMenu(this);
    connect(algorithmMenu, &QMenu::aboutToShow, this, [this, algorithmMenu] {
        fillChoices(algorithmMenu, m_totpAlgorithm);
    });
    m_totpAlgorithmChoice = new ChoiceButton(QStringLiteral("editorTotpAlgorithmChoice"), algorithmMenu, m_totpDrawer);
    auto* formatRow = new FlowLayout(6, 8);
    formatRow->setContentsMargins(0, 2, 0, 0);
    for (auto* button : std::initializer_list<QWidget*>{
             m_showTotpSecret, m_pasteTotpUri, m_totpChoice, m_totpDigits, m_totpStep, m_totpAlgorithmChoice}) {
        formatRow->addWidget(button);
    }
    totpForm->addRow(formatRow);

    m_totpUriHint =
        makeLabel(tr("Parameters will be imported from the otpauth:// URI."), m_totpDrawer, QStringLiteral("infoText"));
    m_totpUriHint->setVisible(false);
    totpForm->addRow(m_totpUriHint);

    m_totpSection = totpContainer;
    totpLayout->addWidget(m_totpDrawer);
    m_totpDrawer->setVisible(false);
    form->addRow(m_totpSection);
    fieldsCardLayout->addWidget(m_loginContainer);

    auto* bottomFormHost = new QWidget(fieldsCard);
    auto* bottomForm = new QFormLayout(bottomFormHost);
    bottomForm->setContentsMargins(0, 0, 0, 0);
    bottomForm->setFormAlignment(Qt::AlignTop);
    bottomForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    bottomForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    for (const auto& field : fields) {
        if (field.key == EntryAttributes::NotesKey) {
            addStandardRow(bottomForm, field);
            m_notesForm = bottomForm;
            m_notesFormRow = bottomForm->rowCount() - 1;
        }
    }
    // It does not scroll away with a long note
    auto* noteBar = new QWidget(this);
    noteBar->setMaximumWidth(766);
    auto* noteBarLayout = new QHBoxLayout(noteBar);
    noteBarLayout->setContentsMargins(28, 0, 28, 0);
    noteBarLayout->addWidget(m_note->toolbar());
    auto* noteRow = new QHBoxLayout;
    noteRow->addWidget(noteBar, 1);
    root->insertLayout(root->indexOf(m_scroll), noteRow);
    m_noteBar = noteBar;
    // Not with every key: a long note takes a moment to write
    m_noteTimer = new QTimer(this);
    m_noteTimer->setSingleShot(true);
    m_noteTimer->setInterval(300);
    connect(m_noteTimer, &QTimer::timeout, this, [this] { takeNote(); });
    connect(m_note, &NotePanel::changed, this, [this] {
        markDirty();
        m_noteChanged = true;
        m_noteTimer->start();
    });

    fieldsCardLayout->addWidget(bottomFormHost);

    // Where it is, what it is and how it is marked: buttons with menus instead of a field for each
    auto* choices = new QWidget(fieldsCard);
    choices->setObjectName(QStringLiteral("editorChoices"));
    auto* choicesLayout = new FlowLayout(8, 8, choices);
    choicesLayout->setContentsMargins(0, 6, 0, 4);
    // The two lists hold what can be chosen and what is, the menus of the buttons show it
    m_groupCombo = new QComboBox(choices);
    m_groupCombo->setObjectName(QStringLiteral("editorGroupCombo"));
    m_groupCombo->hide();
    QHash<QUuid, QString> pathById;
    QHash<QUuid, int> depthById;
    for (const auto& group : groups) {
        if (group.isRecycleBin || group.isRecycled) {
            continue;
        }
        const auto parentPath = pathById.value(group.parent);
        const auto fullPath = parentPath.isEmpty() ? group.name : QStringLiteral("%1 / %2").arg(parentPath, group.name);
        pathById.insert(group.id, fullPath);
        m_groupCombo->addItem(fullPath, group.id);
        const int last = m_groupCombo->count() - 1;
        m_groupCombo->setItemData(last, group.name, ShortNameRole);
        m_groupCombo->setItemData(last, depthById.value(group.parent, -1) + 1, DepthRole);
        depthById.insert(group.id, depthById.value(group.parent, -1) + 1);
    }
    if (!initialGroupId.isNull()) {
        const int groupIdx = m_groupCombo->findData(initialGroupId);
        if (groupIdx >= 0) {
            m_groupCombo->setCurrentIndex(groupIdx);
        } else if (!canChangeGroup) {
            m_groupCombo->addItem(tr("Recycle Bin"), initialGroupId);
            m_groupCombo->setCurrentIndex(m_groupCombo->count() - 1);
        }
    }
    m_groupCombo->setEnabled(canChangeGroup && m_groupCombo->count() > 0);
    auto* folderMenu = new ChoiceMenu(this);
    connect(folderMenu, &QMenu::aboutToShow, this, [this, folderMenu] { fillChoices(folderMenu, m_groupCombo); });
    m_folderChoice = new ChoiceButton(QStringLiteral("editorFolderChoice"), folderMenu, choices);
    m_folderChoice->setEnabled(m_groupCombo->isEnabled());
    choicesLayout->addWidget(m_folderChoice);

    m_templateCombo = new QComboBox(choices);
    m_templateCombo->setObjectName(QStringLiteral("editorTemplateCombo"));
    m_templateCombo->hide();
    m_templateCombo->addItem(tr("Login (Default)"), QString());
    for (const auto& tmpl : m_templates) {
        m_templateCombo->addItem(tmpl.name, tmpl.id);
    }
    if (!m_selectedTemplateId.isEmpty()) {
        const int idx = m_templateCombo->findData(m_selectedTemplateId);
        if (idx >= 0) {
            m_templateCombo->setCurrentIndex(idx);
        }
    }
    auto* typeMenu = new ChoiceMenu(this);
    connect(typeMenu, &QMenu::aboutToShow, this, [this, typeMenu] { fillChoices(typeMenu, m_templateCombo); });
    m_typeChoice = new ChoiceButton(QStringLiteral("editorTypeChoice"), typeMenu, choices);
    choicesLayout->addWidget(m_typeChoice);

    m_tagsEdit = new QLineEdit(entryTags.join(QStringLiteral(", ")), choices);
    m_tagsEdit->setObjectName(QStringLiteral("editorTags"));
    m_tagsEdit->hide();
    m_knownTags = vaultTags;
    m_tagsMenu = new TickMenu(this);
    m_tagsMenu->setObjectName(QStringLiteral("editorTagsMenu"));
    auto* newTagRow = new QWidget(m_tagsMenu);
    auto* newTagLayout = new QHBoxLayout(newTagRow);
    newTagLayout->setContentsMargins(4, 4, 4, 4);
    m_newTag = new QLineEdit(newTagRow);
    m_newTag->setObjectName(QStringLiteral("editorNewTag"));
    m_newTag->setPlaceholderText(tr("New tag"));
    m_newTag->setAccessibleName(tr("New tag"));
    m_newTag->setFixedWidth(128);
    newTagLayout->addWidget(m_newTag);
    auto* newTagAction = new QWidgetAction(m_tagsMenu);
    newTagAction->setDefaultWidget(newTagRow);
    m_tagsMenu->addAction(newTagAction);
    m_tagsChoice = new ChoiceButton(QStringLiteral("editorTagsChoice"), m_tagsMenu, choices);
    choicesLayout->addWidget(m_tagsChoice);
    connect(m_tagsMenu, &QMenu::aboutToShow, this, [this] {
        fillTagsMenu();
        QTimer::singleShot(0, m_newTag, [this] { m_newTag->setFocus(); });
    });
    connect(m_newTag, &QLineEdit::returnPressed, this, &EntryEditorWidget::addNewTag);
    connect(m_tagsMenu, &QMenu::aboutToHide, this, &EntryEditorWidget::addNewTag);

    m_expires = initialExpires && initialExpiryTime.isValid();
    m_expiry = m_expires ? initialExpiryTime.toLocalTime() : QDateTime();
    auto* expiryMenu = new QMenu(this);
    auto* never = expiryMenu->addAction(tr("Never"), this, [this] { setExpiry({}); });
    never->setObjectName(QStringLiteral("editorExpiryNever"));
    never->setCheckable(true);
    expiryMenu->addSeparator();
    const auto addPeriod = [&](const QString& text, const QString& name, int days, int years) {
        expiryMenu
            ->addAction(text,
                        this,
                        [this, days, years] {
                            setExpiry(Clock::currentDateTime().toLocalTime().addDays(days).addYears(years));
                        })
            ->setObjectName(name);
    };
    addPeriod(tr("In 30 days"), QStringLiteral("editorExpiry30d"), 30, 0);
    addPeriod(tr("In 90 days"), QStringLiteral("editorExpiry90d"), 90, 0);
    addPeriod(tr("In a year"), QStringLiteral("editorExpiry1y"), 0, 1);
    expiryMenu->addSeparator();
    expiryMenu->setObjectName(QStringLiteral("editorExpiryMenu"));
    auto* dayMenu = expiryMenu->addMenu(tr("On a date"));
    Popups::centerBelow(dayMenu, expiryMenu);
    auto* calendar = new DayPicker(dayMenu);
    auto* calendarAction = new QWidgetAction(dayMenu);
    calendarAction->setDefaultWidget(calendar);
    dayMenu->addAction(calendarAction);
    connect(calendar, &QCalendarWidget::clicked, this, [this, expiryMenu, dayMenu](const QDate& day) {
        setExpiry(QDateTime(day, m_expires ? m_expiry.time() : QTime(23, 59)));
        dayMenu->close();
        expiryMenu->close();
    });
    connect(expiryMenu, &QMenu::aboutToShow, this, [this, never, calendar] {
        never->setChecked(!m_expires);
        calendar->setSelectedDate(m_expires ? m_expiry.date() : Clock::currentDateTime().toLocalTime().date());
    });
    m_expiryChoice = new ChoiceButton(QStringLiteral("editorExpiryChoice"), expiryMenu, choices);
    choicesLayout->addWidget(m_expiryChoice);
    body->addWidget(fieldsCard);

    QList<VaultSession::Field> extraCustomFields;
    for (const auto& field : fields) {
        if (field.custom && !field.fromTemplate) {
            extraCustomFields.append(field);
        }
    }

    auto* customCard = new QFrame(panel);
    customCard->setObjectName(QStringLiteral("fieldCard"));
    auto* customCardLayout = new QVBoxLayout(customCard);
    customCardLayout->setContentsMargins(0, 0, 0, 0);
    customCardLayout->setSpacing(8);
    customCardLayout->addWidget(makeLabel(tr("Custom fields"), customCard, QStringLiteral("sectionHeader")));

    m_customFields = new CustomFieldsEditor(extraCustomFields, customCard, m_initialSecrets);
    m_customFields->setObjectName(QStringLiteral("editorCustomFields"));
    customCardLayout->addWidget(m_customFields);
    body->addWidget(customCard);

    auto* attachmentsCard = new QFrame(panel);
    attachmentsCard->setObjectName(QStringLiteral("fieldCard"));
    auto* attachmentsCardLayout = new QVBoxLayout(attachmentsCard);
    attachmentsCardLayout->setContentsMargins(0, 0, 0, 0);
    attachmentsCardLayout->setSpacing(8);
    auto* attachmentsHeader = new QHBoxLayout;
    attachmentsHeader->addWidget(makeLabel(tr("Attachments"), attachmentsCard, QStringLiteral("sectionHeader")), 1);
    attachmentsCardLayout->addLayout(attachmentsHeader);

    m_attachmentsListHost = new QWidget(attachmentsCard);
    m_attachmentsListHost->setObjectName(QStringLiteral("editorAttachmentsCard"));
    m_attachmentsListLayout = new QVBoxLayout(m_attachmentsListHost);
    m_attachmentsListLayout->setContentsMargins(0, 0, 0, 0);
    m_attachmentsListLayout->setSpacing(0);
    attachmentsCardLayout->addWidget(m_attachmentsListHost);
    m_addAttachmentButton = new QPushButton(attachmentsCard);
    m_addAttachmentButton->setFixedSize(30, 30);
    m_addAttachmentButton->setIconSize(QSize(17, 17));
    m_addAttachmentButton->setIcon(icons()->icon(QStringLiteral("ui-plus")));
    m_addAttachmentButton->setToolTip(tr("Attach file…"));
    m_addAttachmentButton->setAccessibleName(m_addAttachmentButton->toolTip());
    m_addAttachmentButton->setObjectName(QStringLiteral("editorAddAttachment"));
    m_addAttachmentButton->setProperty("role", QStringLiteral("iconAction"));
    attachmentsHeader->addWidget(m_addAttachmentButton);
    rebuildAttachmentsUi();
    body->addWidget(attachmentsCard);

    auto* autoTypeCard = new QFrame(panel);
    autoTypeCard->setObjectName(QStringLiteral("fieldCard"));
    auto* autoTypeCardLayout = new QVBoxLayout(autoTypeCard);
    autoTypeCardLayout->setContentsMargins(0, 0, 0, 0);
    autoTypeCardLayout->setSpacing(8);

    auto* autoTypeContent = new QWidget(autoTypeCard);
    autoTypeContent->setObjectName(QStringLiteral("editorAutoTypeContent"));
    m_autoTypeFold = new FoldButton(tr("Auto-Type"), autoTypeContent, autoTypeCard);
    m_autoTypeFold->setObjectName(QStringLiteral("editorAutoTypeFold"));
    autoTypeCardLayout->addWidget(m_autoTypeFold);
    autoTypeCardLayout->addWidget(autoTypeContent);
    auto* autoTypeLayout = new QVBoxLayout(autoTypeContent);
    autoTypeLayout->setContentsMargins(0, 0, 0, 0);
    autoTypeLayout->setSpacing(8);
    autoTypeLayout->addWidget(makeLabel(
        tr("Types the username and the password into another program for you. Put the cursor into its first field and "
           "press the Auto-Type shortcut. The entry is found by the title of the window."),
        autoTypeContent,
        QStringLiteral("infoText")));
    if (!autoType()->isAvailable()) {
        autoTypeLayout->addWidget(
            makeLabel(tr("It does not work on this desktop. What you set here is kept for your other computers."),
                      autoTypeContent,
                      QStringLiteral("infoText")));
    }

    m_autoTypeEnabled = new QCheckBox(tr("Use it for this entry"), autoTypeContent);
    m_autoTypeEnabled->setObjectName(QStringLiteral("editorAutoTypeEnabled"));
    m_autoTypeEnabled->setChecked(initialAutoTypeEnabled);
    autoTypeLayout->addWidget(m_autoTypeEnabled);

    auto* autoTypeFormHost = new QWidget(autoTypeContent);
    auto* autoTypeForm = new QFormLayout(autoTypeFormHost);
    autoTypeForm->setContentsMargins(0, 0, 0, 0);
    autoTypeForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    autoTypeForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_autoTypeSequence = new QLineEdit(initialAutoTypeSequence, autoTypeFormHost);
    m_autoTypeSequence->setObjectName(QStringLiteral("editorAutoTypeSequence"));
    m_autoTypeSequence->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_autoTypeSequence->setPlaceholderText(effectiveAutoTypeSequence.isEmpty() ? tr("As the folder says")
                                                                               : effectiveAutoTypeSequence);
    m_autoTypeSequence->setToolTip(tr("Empty: the usual keys, as shown. {TAB} and {ENTER} are keys."));
    m_autoTypeSequence->setEnabled(initialAutoTypeEnabled);
    autoTypeForm->addRow(makeLabel(tr("What is typed"), autoTypeFormHost, QStringLiteral("fieldLabel")),
                         m_autoTypeSequence);
    autoTypeLayout->addWidget(autoTypeFormHost);

    m_autoTypeAssocContainer = new QWidget(autoTypeContent);
    m_autoTypeAssocContainer->setObjectName(QStringLiteral("editorAutoTypeAssocContainer"));
    auto* assocLayout = new QVBoxLayout(m_autoTypeAssocContainer);
    assocLayout->setContentsMargins(0, 0, 0, 0);
    assocLayout->setSpacing(6);

    assocLayout->addWidget(makeLabel(tr("More window titles"), m_autoTypeAssocContainer, QStringLiteral("fieldLabel")));
    m_autoTypeAssocList = new QListWidget(m_autoTypeAssocContainer);
    m_autoTypeAssocList->setObjectName(QStringLiteral("editorAutoTypeAssocList"));
    m_autoTypeAssocList->setMaximumHeight(110);
    m_autoTypeAssocList->setEnabled(initialAutoTypeEnabled);
    assocLayout->addWidget(m_autoTypeAssocList);

    auto* assocInputRow = new QHBoxLayout;
    assocInputRow->setSpacing(6);
    m_autoTypeWindowCombo = new QComboBox(m_autoTypeAssocContainer);
    m_autoTypeWindowCombo->setObjectName(QStringLiteral("editorAutoTypeWindowCombo"));
    m_autoTypeWindowCombo->setEditable(true);
    if (m_autoTypeWindowCombo->lineEdit()) {
        m_autoTypeWindowCombo->lineEdit()->setPlaceholderText(tr("Window title, for example *GitHub*"));
    }
    if (autoType()->isAvailable() && autoType()->hasWindowAccess()) {
        m_autoTypeWindowCombo->addItems(autoType()->windowTitles());
        m_autoTypeWindowCombo->setCurrentIndex(-1);
    }
    // Without a list of the open windows it is a field for text
    m_autoTypeWindowCombo->setProperty("onlyText", m_autoTypeWindowCombo->count() == 0);
    m_autoTypeWindowCombo->setEnabled(initialAutoTypeEnabled);
    assocInputRow->addWidget(m_autoTypeWindowCombo, 2);

    m_autoTypeAssocSequenceEdit = new QLineEdit(m_autoTypeAssocContainer);
    m_autoTypeAssocSequenceEdit->setObjectName(QStringLiteral("editorAutoTypeAssocSequenceEdit"));
    m_autoTypeAssocSequenceEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_autoTypeAssocSequenceEdit->setPlaceholderText(tr("Other keys (optional)"));
    m_autoTypeAssocSequenceEdit->setEnabled(initialAutoTypeEnabled);
    assocInputRow->addWidget(m_autoTypeAssocSequenceEdit, 2);

    m_autoTypeAddAssoc = new QPushButton(tr("Add"), m_autoTypeAssocContainer);
    m_autoTypeAddAssoc->setObjectName(QStringLiteral("editorAutoTypeAddAssoc"));
    m_autoTypeAddAssoc->setProperty("role", QStringLiteral("subtleAction"));
    m_autoTypeAddAssoc->setEnabled(initialAutoTypeEnabled);
    assocInputRow->addWidget(m_autoTypeAddAssoc);

    m_autoTypeRemoveAssoc = new QPushButton(tr("Remove"), m_autoTypeAssocContainer);
    m_autoTypeRemoveAssoc->setObjectName(QStringLiteral("editorAutoTypeRemoveAssoc"));
    m_autoTypeRemoveAssoc->setProperty("role", QStringLiteral("subtleAction"));
    m_autoTypeRemoveAssoc->setEnabled(false);
    assocInputRow->addWidget(m_autoTypeRemoveAssoc);

    assocLayout->addLayout(assocInputRow);
    assocLayout->addWidget(makeLabel(tr("Only needed if the title of the window has neither the name nor the website "
                                        "of this entry. * stands for any text."),
                                     m_autoTypeAssocContainer,
                                     QStringLiteral("infoText")));
    autoTypeLayout->addWidget(m_autoTypeAssocContainer);
    rebuildAutoTypeAssociationsUi();
    body->addWidget(autoTypeCard);

    connect(m_autoTypeEnabled, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_autoTypeSequence) {
            m_autoTypeSequence->setEnabled(checked);
        }
        if (m_autoTypeAssocList) {
            m_autoTypeAssocList->setEnabled(checked);
            m_autoTypeWindowCombo->setEnabled(checked);
            m_autoTypeAssocSequenceEdit->setEnabled(checked);
            m_autoTypeAddAssoc->setEnabled(checked);
            m_autoTypeRemoveAssoc->setEnabled(checked && m_autoTypeAssocList->currentRow() >= 0);
        }
        m_autoTypeChanged = true;
        markDirty();
        updateSummaries();
    });
    connect(m_autoTypeSequence, &QLineEdit::textEdited, this, [this] {
        m_autoTypeChanged = true;
        markDirty();
        updateSummaries();
    });
    connect(m_autoTypeAssocList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_autoTypeRemoveAssoc) {
            m_autoTypeRemoveAssoc->setEnabled(m_autoTypeEnabled->isChecked() && row >= 0);
        }
    });
    connect(m_autoTypeAddAssoc, &QPushButton::clicked, this, [this] {
        const auto windowText = m_autoTypeWindowCombo->currentText().trimmed();
        const auto seqText = m_autoTypeAssocSequenceEdit->text().trimmed();
        if (windowText.isEmpty() && seqText.isEmpty()) {
            return;
        }
        m_autoTypeAssociations.append({windowText, seqText});
        if (m_autoTypeWindowCombo->lineEdit()) {
            m_autoTypeWindowCombo->lineEdit()->clear();
        }
        m_autoTypeAssocSequenceEdit->clear();
        m_autoTypeAssocsChanged = true;
        markDirty();
        rebuildAutoTypeAssociationsUi();
    });
    connect(m_autoTypeRemoveAssoc, &QPushButton::clicked, this, [this] {
        const int row = m_autoTypeAssocList ? m_autoTypeAssocList->currentRow() : -1;
        if (row < 0 || row >= m_autoTypeAssociations.size()) {
            return;
        }
        m_autoTypeAssociations.removeAt(row);
        m_autoTypeAssocsChanged = true;
        markDirty();
        rebuildAutoTypeAssociationsUi();
    });

#ifdef KPXC_FEATURE_BROWSER
    {
        auto* browserCard = new QFrame(panel);
        browserCard->setObjectName(QStringLiteral("editorBrowserCard"));
        browserCard->setProperty("card", true);
        auto* cardFrame = browserCard;
        // Match ModernTheme's #fieldCard appearance cleanly
        cardFrame->setObjectName(QStringLiteral("fieldCard"));
        auto* cardLayout = new QVBoxLayout(cardFrame);
        cardLayout->setContentsMargins(0, 0, 0, 0);
        cardLayout->setSpacing(8);

        m_browserContainer = new QWidget(cardFrame);
        m_browserContainer->setObjectName(QStringLiteral("editorBrowserContainer"));
        m_browserFold = new FoldButton(tr("Browser"), m_browserContainer, cardFrame);
        m_browserFold->setObjectName(QStringLiteral("editorBrowserToggle"));
        cardLayout->addWidget(m_browserFold);
        auto* browserLayout = new QVBoxLayout(m_browserContainer);
        browserLayout->setContentsMargins(0, 0, 0, 0);
        browserLayout->setSpacing(6);

        m_browserHideCheck = new QCheckBox(tr("Hide this entry from the browser extension"), m_browserContainer);
        m_browserHideCheck->setObjectName(QStringLiteral("editorBrowserHideCheck"));
        m_browserHideCheck->setChecked(browserHideEntry);
        browserLayout->addWidget(m_browserHideCheck);

        m_browserSkipAutoSubmitCheck =
            new QCheckBox(tr("Only fill in the fields, do not log in by itself"), m_browserContainer);
        m_browserSkipAutoSubmitCheck->setObjectName(QStringLiteral("editorBrowserSkipAutoSubmitCheck"));
        m_browserSkipAutoSubmitCheck->setChecked(browserSkipAutoSubmit);
        browserLayout->addWidget(m_browserSkipAutoSubmitCheck);

        m_browserOnlyHttpAuthCheck = new QCheckBox(
            tr("Use it only in the login window of the browser itself (HTTP Basic Auth)"), m_browserContainer);
        m_browserOnlyHttpAuthCheck->setObjectName(QStringLiteral("editorBrowserOnlyHttpAuthCheck"));
        m_browserOnlyHttpAuthCheck->setChecked(browserOnlyHttpAuth);
        browserLayout->addWidget(m_browserOnlyHttpAuthCheck);

        m_browserNotHttpAuthCheck =
            new QCheckBox(tr("Never use it in the login window of the browser itself"), m_browserContainer);
        m_browserNotHttpAuthCheck->setObjectName(QStringLiteral("editorBrowserNotHttpAuthCheck"));
        m_browserNotHttpAuthCheck->setChecked(browserNotHttpAuth);
        browserLayout->addWidget(m_browserNotHttpAuthCheck);

        cardLayout->addWidget(m_browserContainer);
        body->addWidget(cardFrame);

        const auto onBrowserFlagToggled = [this] {
            m_browserChanged = true;
            markDirty();
            updateSummaries();
        };
        connect(m_browserHideCheck, &QCheckBox::toggled, this, onBrowserFlagToggled);
        connect(m_browserSkipAutoSubmitCheck, &QCheckBox::toggled, this, onBrowserFlagToggled);
        connect(m_browserOnlyHttpAuthCheck, &QCheckBox::toggled, this, [this](bool checked) {
            if (checked && m_browserNotHttpAuthCheck->isChecked()) {
                const QSignalBlocker block(m_browserNotHttpAuthCheck);
                m_browserNotHttpAuthCheck->setChecked(false);
            }
            m_browserChanged = true;
            markDirty();
            updateSummaries();
        });
        connect(m_browserNotHttpAuthCheck, &QCheckBox::toggled, this, [this](bool checked) {
            if (checked && m_browserOnlyHttpAuthCheck->isChecked()) {
                const QSignalBlocker block(m_browserOnlyHttpAuthCheck);
                m_browserOnlyHttpAuthCheck->setChecked(false);
            }
            m_browserChanged = true;
            markDirty();
            updateSummaries();
        });
    }
#else
    Q_UNUSED(browserHideEntry)
    Q_UNUSED(browserSkipAutoSubmit)
    Q_UNUSED(browserOnlyHttpAuth)
    Q_UNUSED(browserNotHttpAuth)
#endif

#ifdef KPXC_FEATURE_SSHAGENT
    {
        auto* sshFrame = new QFrame(panel);
        sshFrame->setObjectName(QStringLiteral("fieldCard"));
        auto* sshCardLayout = new QVBoxLayout(sshFrame);
        sshCardLayout->setContentsMargins(0, 0, 0, 0);
        sshCardLayout->setSpacing(8);

        m_sshContainer = new QWidget(sshFrame);
        m_sshContainer->setObjectName(QStringLiteral("editorSshContainer"));
        m_sshFold = new FoldButton(tr("SSH agent"), m_sshContainer, sshFrame);
        m_sshFold->setObjectName(QStringLiteral("editorSshToggle"));
        sshCardLayout->addWidget(m_sshFold);
        auto* sshLayout = new QVBoxLayout(m_sshContainer);
        sshLayout->setContentsMargins(0, 0, 0, 0);
        sshLayout->setSpacing(6);
        sshLayout->addWidget(makeLabel(tr("Hands an SSH key of this entry to ssh and git while the vault is unlocked."),
                                       m_sshContainer,
                                       QStringLiteral("infoText")));

        m_sshEnableCheck = new QCheckBox(tr("Use an SSH key of this entry"), m_sshContainer);
        m_sshEnableCheck->setObjectName(QStringLiteral("editorSshEnableCheck"));
        sshLayout->addWidget(m_sshEnableCheck);

        m_sshAddOnOpenCheck = new QCheckBox(tr("Add the key to the agent when the vault is unlocked"), m_sshContainer);
        m_sshAddOnOpenCheck->setObjectName(QStringLiteral("editorSshAddOnOpenCheck"));
        sshLayout->addWidget(m_sshAddOnOpenCheck);

        m_sshRemoveOnCloseCheck =
            new QCheckBox(tr("Remove the key from the agent when the vault is locked"), m_sshContainer);
        m_sshRemoveOnCloseCheck->setObjectName(QStringLiteral("editorSshRemoveOnCloseCheck"));
        sshLayout->addWidget(m_sshRemoveOnCloseCheck);

        m_sshConfirmCheck = new QCheckBox(tr("Ask before the key is used"), m_sshContainer);
        m_sshConfirmCheck->setObjectName(QStringLiteral("editorSshConfirmCheck"));
        sshLayout->addWidget(m_sshConfirmCheck);

        auto* lifetimeRow = new QHBoxLayout;
        lifetimeRow->setSpacing(8);
        m_sshLifetimeCheck = new QCheckBox(tr("Remove the key from the agent after"), m_sshContainer);
        m_sshLifetimeCheck->setObjectName(QStringLiteral("editorSshLifetimeCheck"));
        lifetimeRow->addWidget(m_sshLifetimeCheck);
        m_sshLifetimeSpin = new QSpinBox(m_sshContainer);
        m_sshLifetimeSpin->setObjectName(QStringLiteral("editorSshLifetimeSpin"));
        m_sshLifetimeSpin->setRange(1, 86400);
        m_sshLifetimeSpin->setValue(600);
        m_sshLifetimeSpin->setSuffix(tr(" s"));
        lifetimeRow->addWidget(m_sshLifetimeSpin);
        lifetimeRow->addStretch(1);
        sshLayout->addLayout(lifetimeRow);

        auto* sourceForm = new QFormLayout;
        sourceForm->setContentsMargins(0, 4, 0, 0);
        sourceForm->setHorizontalSpacing(10);
        sourceForm->setVerticalSpacing(6);

        m_sshAttachmentRadio = new QRadioButton(tr("Attachment"), m_sshContainer);
        m_sshAttachmentRadio->setObjectName(QStringLiteral("editorSshAttachmentRadio"));
        m_sshAttachmentCombo = new QComboBox(m_sshContainer);
        m_sshAttachmentCombo->setObjectName(QStringLiteral("editorSshAttachmentCombo"));
        sourceForm->addRow(m_sshAttachmentRadio, m_sshAttachmentCombo);

        m_sshFileRadio = new QRadioButton(tr("External file"), m_sshContainer);
        m_sshFileRadio->setObjectName(QStringLiteral("editorSshFileRadio"));
        m_sshFileRowHost = new QWidget(m_sshContainer);
        auto* fileRow = new QHBoxLayout(m_sshFileRowHost);
        fileRow->setContentsMargins(0, 0, 0, 0);
        fileRow->setSpacing(6);
        m_sshFileEdit = new QLineEdit(m_sshFileRowHost);
        m_sshFileEdit->setObjectName(QStringLiteral("editorSshFileEdit"));
        m_sshFileEdit->setPlaceholderText(tr("~/.ssh/id_ed25519"));
        fileRow->addWidget(m_sshFileEdit, 1);
        m_sshBrowseButton = new QPushButton(tr("Browse…"), m_sshFileRowHost);
        m_sshBrowseButton->setObjectName(QStringLiteral("editorSshBrowseButton"));
        m_sshBrowseButton->setProperty("role", QStringLiteral("subtleAction"));
        fileRow->addWidget(m_sshBrowseButton);
        sourceForm->addRow(m_sshFileRadio, m_sshFileRowHost);

        sshLayout->addLayout(sourceForm);
        sshCardLayout->addWidget(m_sshContainer);
        body->addWidget(sshFrame);

        const auto onSshEdited = [this] {
            m_sshDraft.modified = true;
            markDirty();
            updateSummaries();
            syncSshControls();
            updateSshKeyUi();
        };
        connect(m_sshEnableCheck, &QCheckBox::toggled, this, onSshEdited);
        connect(m_sshAddOnOpenCheck, &QCheckBox::toggled, this, onSshEdited);
        connect(m_sshRemoveOnCloseCheck, &QCheckBox::toggled, this, onSshEdited);
        connect(m_sshConfirmCheck, &QCheckBox::toggled, this, onSshEdited);
        connect(m_sshLifetimeCheck, &QCheckBox::toggled, this, onSshEdited);
        connect(m_sshLifetimeSpin, &QSpinBox::valueChanged, this, onSshEdited);
        connect(m_sshAttachmentRadio, &QRadioButton::toggled, this, onSshEdited);
        connect(m_sshFileRadio, &QRadioButton::toggled, this, onSshEdited);
        connect(m_sshAttachmentCombo, &QComboBox::currentIndexChanged, this, onSshEdited);
        connect(m_sshFileEdit, &QLineEdit::textEdited, this, onSshEdited);
        connect(m_sshBrowseButton, &QPushButton::clicked, this, [this] {
            const auto path = QFileDialog::getOpenFileName(this, tr("Select SSH private key file"));
            if (!path.isEmpty()) {
                m_sshFileEdit->setText(path);
                m_sshFileRadio->setChecked(true);
                m_sshDraft.modified = true;
                markDirty();
                syncSshControls();
                updateSshKeyUi();
            }
        });

        syncSshAttachmentChoices();
        syncSshControls();
        updateSshKeyUi();
    }
#endif

    body->addWidget(choices);
    body->addStretch();

    m_scroll->setWidget(panel);
    root->addWidget(m_scroll, 1);
    new ScrollFade(m_scroll);

    connect(m_addAttachmentButton, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Attach file"));
        if (path.isEmpty()) {
            return;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            setError(tr("Failed to read file: %1").arg(file.errorString()), m_addAttachmentButton);
            return;
        }
        addAttachmentData(QFileInfo(path).fileName(), file.readAll());
    });

    connect(cancelButton, &QPushButton::clicked, this, &EntryEditorWidget::cancelRequested);
    connect(saveButton, &QPushButton::clicked, this, &EntryEditorWidget::saveRequested);

    auto* escapeShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escapeShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escapeShortcut, &QShortcut::activated, this, &EntryEditorWidget::cancelRequested);

    auto* saveShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
    saveShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(saveShortcut, &QShortcut::activated, this, &EntryEditorWidget::saveRequested);

    connect(m_groupCombo, &QComboBox::currentIndexChanged, this, [this] {
        updateChoices();
        if (m_groupCombo->currentData().toUuid() != m_initialGroupId) {
            markDirty();
        }
    });
    connect(m_templateCombo, &QComboBox::currentIndexChanged, this, [this] {
        updateChoices();
        for (const auto& row : m_templateRows) {
            if (row.type == VaultSession::FieldType::Divider) {
                continue;
            }
            const bool edited = m_editedTemplateKeys.contains(row.key);
            if (!edited && row.isProtected) {
                continue;
            }
            if (row.text) {
                m_draftTemplateValues.insert(row.key, row.text->toPlainText());
            } else if (row.line) {
                m_draftTemplateValues.insert(row.key, row.line->text());
            }
        }
        m_selectedTemplateId = m_templateCombo->currentData().toString();
        m_templateChanged = true;
        markDirty();
        const auto* active = findTemplateById(m_templates, m_selectedTemplateId);
        if (m_isNew && !m_iconChanged) {
            setSelectedIcon(active ? active->iconNumber : 0, active ? active->iconUuid : QUuid(), {}, false);
        }
        if (m_isNew && m_userName && !m_userName->isModified()) {
            if (active && !templateIncludesKey(active, EntryAttributes::UserNameKey)) {
                m_userName->clear();
            } else if (!active && m_userName->text().isEmpty() && !m_defaultUserName.isEmpty()) {
                m_userName->setText(m_defaultUserName);
            }
        }
        rebuildTemplateFields();
        updateLoginFieldsVisibility();
#ifdef KPXC_FEATURE_SSHAGENT
        updateSshKeyUi();
#endif
    });
    connect(m_showLoginFields, &QCheckBox::toggled, this, [this] { updateLoginFieldsVisibility(); });

    connect(m_showTotpSecret, &QPushButton::toggled, this, [this](bool show) {
        m_totpSecret->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
        m_showTotpSecret->setText(show ? tr("Hide") : tr("Show"));
    });
    if (m_addTotp) {
        connect(m_addTotp, &QCheckBox::toggled, this, [this] {
            markDirty();
            updateTotpState();
        });
    }
    if (m_replaceTotp) {
        connect(m_replaceTotp, &QCheckBox::toggled, this, [this](bool checked) {
            if (checked && m_removeTotp) {
                const QSignalBlocker block(m_removeTotp);
                m_removeTotp->setChecked(false);
            }
            markDirty();
            updateTotpState();
        });
    }
    if (m_removeTotp) {
        connect(m_removeTotp, &QCheckBox::toggled, this, [this](bool checked) {
            if (checked && m_replaceTotp) {
                const QSignalBlocker block(m_replaceTotp);
                m_replaceTotp->setChecked(false);
            }
            if (checked) {
                m_totpSecret->clear();
            }
            markDirty();
            updateTotpState();
        });
    }
    connect(m_iconButton, &QPushButton::clicked, this, &EntryEditorWidget::iconPickRequested);
    connect(m_pasteTotpUri, &QPushButton::clicked, this, [this] {
        if (const auto* cb = QApplication::clipboard()) {
            const auto text = cb->text().trimmed();
            if (!text.isEmpty()) {
                m_totpSecret->setText(text);
                markDirty();
                updateTotpState();
            }
        }
    });
    connect(m_totpSecret, &QLineEdit::textEdited, this, [this] {
        markDirty();
        updateTotpState();
    });
    connect(m_totpType, &QComboBox::currentIndexChanged, this, [this] {
        markDirty();
        updateTotpState();
    });
    connect(m_totpDigits, &NumberStepper::valueChanged, this, &EntryEditorWidget::markDirty);
    connect(m_totpStep, &NumberStepper::valueChanged, this, &EntryEditorWidget::markDirty);
    connect(m_totpAlgorithm, &QComboBox::currentIndexChanged, this, [this] {
        markDirty();
        updateTotpState();
    });

    connect(m_customFields, &CustomFieldsEditor::modified, this, &EntryEditorWidget::markDirty);

    rebuildTemplateFields();
    updateLoginFieldsVisibility();
    updatePasswordStrengthDisplay();
    updateTotpState();
    updateChoices();
    updateSummaries();
}

void EntryEditorWidget::fillChoices(ChoiceMenu* menu, QComboBox* list)
{
    menu->clear();
    for (int i = 0; i < list->count(); ++i) {
        const auto shortName = list->itemData(i, ShortNameRole).toString();
        auto* action = menu->addChoice(list == m_groupCombo      ? folderIcon(i)
                                       : list == m_templateCombo ? typeIcon(i)
                                                                 : QIcon(),
                                       shortName.isEmpty() ? list->itemText(i) : shortName,
                                       list->itemData(i, DepthRole).toInt(),
                                       i == list->currentIndex());
        connect(action, &QAction::triggered, list, [list, i] { list->setCurrentIndex(i); });
    }
}

void EntryEditorWidget::setChoiceIcons(const ChoiceIcons& choiceIcons)
{
    m_choiceIcons = choiceIcons;
    updateChoices();
}

QIcon EntryEditorWidget::folderIcon(int row) const
{
    return m_choiceIcons.folder ? m_choiceIcons.folder(m_groupCombo->itemData(row).toUuid())
                                : icons()->icon(QStringLiteral("ui-folder"));
}

QIcon EntryEditorWidget::typeIcon(int row) const
{
    return m_choiceIcons.type ? m_choiceIcons.type(m_templateCombo->itemData(row).toString())
                              : icons()->icon(QStringLiteral("ui-template"));
}

QIcon EntryEditorWidget::tagIcon(const QString& tag) const
{
    return m_choiceIcons.tag ? m_choiceIcons.tag(tag) : icons()->icon(QStringLiteral("tag"));
}

void EntryEditorWidget::updateChoices()
{
    const auto folder = m_groupCombo->currentData(ShortNameRole).toString();
    m_folderChoice->showChoice(folderIcon(m_groupCombo->currentIndex()),
                               folder.isEmpty() ? m_groupCombo->currentText() : folder,
                               m_folderChoice->isEnabled()
                                   ? tr("Folder: %1").arg(m_groupCombo->currentText())
                                   : tr("Restore entry from Recycle Bin to change its folder."));
    const auto type = m_templateCombo->currentText();
    m_typeChoice->showChoice(typeIcon(m_templateCombo->currentIndex()), type, tr("Type: %1").arg(type));
    const auto chosenTags = parseTagsText(m_tagsEdit->text());
    const auto tags = chosenTags.join(QStringLiteral(", "));
    m_tagsChoice->showChoice(tagIcon(chosenTags.value(0)),
                             tags.isEmpty() ? tr("No tags") : tags,
                             tags.isEmpty() ? tr("Tags") : tr("Tags: %1").arg(tags));
    const auto day = QLocale().toString(m_expiry.date(), QLocale::ShortFormat);
    m_expiryChoice->showChoice(icons()->icon(QStringLiteral("entry-expire")),
                               !m_expires                                          ? tr("Never expires")
                               : m_expiry < Clock::currentDateTime().toLocalTime() ? tr("Expired %1").arg(day)
                                                                                   : tr("Expires %1").arg(day),
                               m_expires ? QLocale().toString(m_expiry, QLocale::LongFormat) : tr("Expiration"));
}

void EntryEditorWidget::updateSummaries()
{
    if (!m_autoTypeFold) {
        return;
    }
    const bool usual = m_autoTypeSequence->text().trimmed().isEmpty() && m_autoTypeAssociations.isEmpty();
    m_autoTypeFold->setSummary(!m_autoTypeEnabled->isChecked() ? tr("Off") : usual ? QString() : tr("Changed"));
#ifdef KPXC_FEATURE_BROWSER
    if (m_browserNotHttpAuthCheck) {
        m_browserFold->setSummary(m_browserHideCheck->isChecked() ? tr("Hidden from the browser")
                                  : m_browserSkipAutoSubmitCheck->isChecked() || m_browserOnlyHttpAuthCheck->isChecked()
                                          || m_browserNotHttpAuthCheck->isChecked()
                                      ? tr("Changed")
                                      : QString());
    }
#endif
#ifdef KPXC_FEATURE_SSHAGENT
    if (m_sshFold) {
        m_sshFold->setSummary(m_sshEnableCheck->isChecked() ? tr("On") : QString());
    }
#endif
}

void EntryEditorWidget::setExpiry(const QDateTime& when)
{
    m_expires = when.isValid();
    m_expiry = when;
    m_expiryChanged = true;
    markDirty();
    updateChoices();
}

void EntryEditorWidget::fillTagsMenu()
{
    const auto lines = m_tagsMenu->actions();
    for (auto* line : lines.mid(1)) {
        m_tagsMenu->removeAction(line);
        line->deleteLater();
    }
    const auto chosen = parseTagsText(m_tagsEdit->text());
    auto tags = m_knownTags;
    for (const auto& tag : chosen) {
        if (!tags.contains(tag)) {
            tags.append(tag);
        }
    }
    tags.sort(Qt::CaseInsensitive);
    for (const auto& tag : tags) {
        auto* action = m_tagsMenu->addAction(ModernTheme::plainActionText(tag));
        action->setCheckable(true);
        action->setChecked(chosen.contains(tag));
        action->setIcon(tagIcon(tag));
        connect(action, &QAction::toggled, this, [this, tag](bool wanted) { setTag(tag, wanted); });
    }
}

void EntryEditorWidget::setTag(const QString& tag, bool wanted)
{
    auto tags = parseTagsText(m_tagsEdit->text());
    if (tags.contains(tag) == wanted) {
        return;
    }
    if (wanted) {
        tags.append(tag);
    } else {
        tags.removeAll(tag);
    }
    m_tagsEdit->setText(tags.join(QStringLiteral(", ")));
    m_tagsChanged = true;
    markDirty();
    updateChoices();
}

// Also when the menu is closed with something typed, which would be lost otherwise
void EntryEditorWidget::addNewTag()
{
    const auto tags = parseTagsText(m_newTag->text());
    m_newTag->clear();
    if (tags.isEmpty()) {
        return;
    }
    for (const auto& tag : tags) {
        if (!m_knownTags.contains(tag)) {
            m_knownTags.append(tag);
        }
        setTag(tag, true);
    }
    if (m_tagsMenu->isVisible()) {
        fillTagsMenu();
    }
}

void EntryEditorWidget::addStandardRow(QFormLayout* form, const VaultSession::Field& field)
{
    auto* parent = form->parentWidget();
    StandardRow row;
    row.key = field.key;
    row.protectedValue = field.protectedValue;
    row.hasValue = field.hasValue;

    if (field.key == EntryAttributes::PasswordKey) {
        auto* container = new QWidget(parent);
        auto* vbox = new QVBoxLayout(container);
        vbox->setContentsMargins(0, 0, 0, 0);
        vbox->setSpacing(6);

        // How strong it is stands beside the name, and only while there is a password
        auto* head = new QHBoxLayout;
        head->setSpacing(12);
        m_passwordLabel = makeLabel(field.label, container, QStringLiteral("fieldLabel"));
        m_passwordLabel->setWordWrap(false);
        head->addWidget(m_passwordLabel);
        m_strengthBar = new StrengthBar(container);
        head->addWidget(m_strengthBar, 1);
        m_strengthLabel = makeLabel({}, container, QStringLiteral("infoText"));
        m_strengthLabel->setWordWrap(false);
        head->addWidget(m_strengthLabel);
        head->addStretch();
        vbox->setContentsMargins(0, 4, 0, 0);
        vbox->addLayout(head);

        auto* controls = new QHBoxLayout;
        m_password = new QLineEdit(container);
        m_password->setObjectName(QStringLiteral("editorPassword"));
        m_password->setMinimumWidth(80);
        m_password->setEchoMode(QLineEdit::Password);
        m_password->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        m_password->setPlaceholderText(tr("Enter password"));
        m_password->setAccessibleName(field.label);
        if (!m_isNew && field.hasValue) {
            m_password->setText(m_initialSecrets.value(EntryAttributes::PasswordKey));
        }
        controls->addWidget(m_password, 1);

        m_showPassword = new SteadyButton({tr("Show"), tr("Hide")}, container);
        m_showPassword->setObjectName(QStringLiteral("editorShowPassword"));
        m_showPassword->setProperty("role", QStringLiteral("subtleAction"));
        m_showPassword->setCheckable(true);
        controls->addWidget(m_showPassword);

        m_generateToggle = new QPushButton(tr("Generate"), container);
        m_generateToggle->setObjectName(QStringLiteral("editorGenerateToggle"));
        m_generateToggle->setProperty("role", QStringLiteral("subtleAction"));
        m_generateToggle->setCheckable(true);
        controls->addWidget(m_generateToggle);

        m_passwordLargeType = new QPushButton(container);
        m_passwordLargeType->setObjectName(QStringLiteral("editorPasswordLargeType"));
        m_passwordLargeType->setProperty("role", QStringLiteral("iconAction"));
        m_passwordLargeType->setAutoDefault(false);
        m_passwordLargeType->setIcon(icons()->icon(QStringLiteral("ui-expand")));
        m_passwordLargeType->setFixedSize(30, 30);
        m_passwordLargeType->setIconSize(QSize(17, 17));
        m_passwordLargeType->setToolTip(tr("Show it in large type"));
        m_passwordLargeType->setAccessibleName(m_passwordLargeType->toolTip());
        controls->addWidget(m_passwordLargeType);
        connect(m_passwordLargeType, &QPushButton::clicked, this, [this] {
            LargeTypeView::open(
                window(), m_title ? m_title->text() : QString(), m_passwordLabel->text(), m_password->text());
        });
        vbox->addLayout(controls);

        m_generator = new PasswordGeneratorPanel(PasswordGeneratorPanel::Mode::Inline, container);
        m_generator->setObjectName(QStringLiteral("editorPasswordGenerator"));
        m_generator->setVisible(false);
        vbox->addWidget(m_generator);

        form->addRow(container);

        row.line = m_password;
        row.show = m_showPassword;
        m_standardRows.append(row);

        connect(m_showPassword, &QPushButton::toggled, this, [this](bool show) {
            m_password->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
            m_showPassword->setText(show ? tr("Hide") : tr("Show"));
        });
        connect(m_generateToggle, &QPushButton::toggled, this, [this](bool visible) {
            // The button has the accent color while the generator is open
            if (visible && m_generator) {
                m_generator->ensureInitialized();
            }
            if (m_generator) {
                m_generator->setVisible(visible);
            }
        });
        connect(m_password, &QLineEdit::textChanged, this, [this] {
            m_passwordChanged = true;
            m_editedStandardKeys.insert(EntryAttributes::PasswordKey);
            markDirty();
            m_strengthTimer.start();
#ifdef KPXC_FEATURE_SSHAGENT
            updateSshKeyUi();
#endif
        });
        connect(m_generator, &PasswordGeneratorPanel::passwordAccepted, this, [this](const QString& generated) {
            {
                const QSignalBlocker block(m_password);
                m_password->setText(generated);
            }
            m_passwordChanged = true;
            m_editedStandardKeys.insert(EntryAttributes::PasswordKey);
            markDirty();
            m_strengthTimer.stop();
            updatePasswordStrengthDisplay();
            m_generateToggle->setChecked(false);
        });
        return;
    }

    const QString initialValue = field.protectedValue
                                     ? ((!m_isNew && field.hasValue) ? m_initialSecrets.value(field.key) : QString())
                                     : field.value;
    const bool isNotes = (field.key == EntryAttributes::NotesKey);
    const bool isMultiline = isNotes || initialValue.contains(QLatin1Char('\n'));
    const QString fieldKey = field.key;

    if (isMultiline) {
        if (field.protectedValue && !m_isNew && field.hasValue && !initialValue.isEmpty()) {
            auto* container = new QWidget(parent);
            auto* vbox = new QVBoxLayout(container);
            vbox->setContentsMargins(0, 0, 0, 0);
            vbox->setSpacing(6);

            auto* controls = new QHBoxLayout;
            controls->setSpacing(8);
            auto* maskLabel = makeLabel(multilineMaskText(initialValue), container, QStringLiteral("infoText"));
            controls->addWidget(maskLabel, 1);

            row.show = new SteadyButton({tr("Show"), tr("Hide")}, container);
            row.show->setObjectName(isNotes ? QStringLiteral("editorShowNotes")
                                            : QStringLiteral("editorShowStandard_%1").arg(field.key));
            row.show->setProperty("role", QStringLiteral("subtleAction"));
            row.show->setCheckable(true);
            row.show->setAccessibleName(tr("Show %1").arg(field.label));
            controls->addWidget(row.show);
            vbox->addLayout(controls);

            row.text = new GrowingTextEdit(container);
            row.text->setPlainText(initialValue);
            if (isNotes) {
                row.text->setObjectName(QStringLiteral("editorNotes"));
            }
            row.text->setAccessibleName(field.label);
            row.text->setVisible(false);
            vbox->addWidget(row.text);
            form->addRow(makeLabel(field.label, parent, QStringLiteral("fieldLabel")), container);

            connect(row.show,
                    &QPushButton::toggled,
                    row.text,
                    [text = row.text, showBtn = row.show, maskLabel, isNotes](bool show) {
                        text->setVisible(show);
                        showBtn->setText(show ? tr("Hide") : tr("Show"));
                        maskLabel->setText(show ? (isNotes ? tr("Protected notes") : tr("Protected value"))
                                                : multilineMaskText(text->toPlainText()));
                        if (show) {
                            text->setFocus();
                        }
                    });
            connect(row.text, &QPlainTextEdit::textChanged, this, [this, fieldKey] {
                m_editedStandardKeys.insert(fieldKey);
                markDirty();
            });
        } else {
            row.text = new GrowingTextEdit(parent);
            row.text->setPlainText(initialValue);
            if (isNotes) {
                row.text->setObjectName(QStringLiteral("editorNotes"));
            }
            row.text->setAccessibleName(field.label);
            form->addRow(makeLabel(field.label, parent, QStringLiteral("fieldLabel")), row.text);
            connect(row.text, &QPlainTextEdit::textChanged, this, [this, fieldKey] {
                m_editedStandardKeys.insert(fieldKey);
                markDirty();
            });
        }
    } else {
        row.line = new QLineEdit(parent);
        row.line->setText(initialValue);
        row.line->setAccessibleName(field.label);
        if (field.key == EntryAttributes::TitleKey) {
            row.line->setObjectName(QStringLiteral("editorTitle"));
            m_title = row.line;
            // The top looks as if the entry was not being edited, and follows the name
            const auto showName = [this, hidden = field.protectedValue, nameless = m_bar->title()] {
                const auto name = m_title->text().trimmed();
                m_bar->setTitle(name.isEmpty() ? nameless : hidden ? tr("Protected") : name);
            };
            connect(m_title, &QLineEdit::textChanged, this, showName);
            showName();
        } else if (field.key == EntryAttributes::UserNameKey) {
            row.line->setObjectName(QStringLiteral("editorUsername"));
            m_userName = row.line;
        } else if (field.key == EntryAttributes::URLKey) {
            row.line->setObjectName(QStringLiteral("editorUrl"));
            row.line->setPlaceholderText(QStringLiteral("https://example.com"));
            m_url = row.line;
        }

        if (field.protectedValue) {
            row.line->setEchoMode(QLineEdit::Password);
            row.line->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            auto* controls = new QHBoxLayout;
            controls->setSpacing(6);
            controls->addWidget(row.line, 1);

            row.show = new SteadyButton({tr("Show"), tr("Hide")}, parent);
            row.show->setObjectName(QStringLiteral("editorShowStandard_%1").arg(field.key));
            row.show->setProperty("role", QStringLiteral("subtleAction"));
            row.show->setCheckable(true);
            row.show->setAccessibleName(tr("Show %1").arg(field.label));
            controls->addWidget(row.show);
            auto* rowLabel = makeLabel(field.label, parent, QStringLiteral("fieldLabel"));
            if (field.key == EntryAttributes::UserNameKey) {
                m_userNameLabel = rowLabel;
            } else if (field.key == EntryAttributes::URLKey) {
                m_urlLabel = rowLabel;
            }
            form->addRow(rowLabel, controls);

            connect(row.show, &QPushButton::toggled, row.line, [line = row.line, showBtn = row.show](bool show) {
                line->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
                showBtn->setText(show ? tr("Hide") : tr("Show"));
            });
        } else {
            auto* rowLabel = makeLabel(field.label, parent, QStringLiteral("fieldLabel"));
            if (field.key == EntryAttributes::UserNameKey) {
                m_userNameLabel = rowLabel;
            } else if (field.key == EntryAttributes::URLKey) {
                m_urlLabel = rowLabel;
            }
            if (m_url == row.line) {
                m_urlPlus = createLinkPlus(parent);
                auto* controls = new QHBoxLayout;
                controls->setSpacing(6);
                controls->addWidget(row.line, 1);
                controls->addWidget(m_urlPlus);
                form->addRow(rowLabel, controls);
            } else {
                form->addRow(rowLabel, row.line);
            }
        }

        connect(row.line, &QLineEdit::textChanged, this, [this, fieldKey] {
            m_editedStandardKeys.insert(fieldKey);
            markDirty();
        });
    }

    m_standardRows.append(row);
}

void EntryEditorWidget::rebuildTemplateFields()
{
    m_templateRows.clear();
    while (m_templateFieldsLayout->rowCount() > 0) {
        m_templateFieldsLayout->removeRow(0);
    }

    QList<VaultSession::TemplateField> schema;
    if (const auto* active = findTemplateById(m_templates, m_selectedTemplateId)) {
        schema = active->fields;
    } else if (!m_isNew && !m_templateChanged && !m_initialTemplateFields.isEmpty()) {
        auto existingList = m_initialTemplateFields.values();
        std::sort(
            existingList.begin(), existingList.end(), [](const VaultSession::Field& a, const VaultSession::Field& b) {
                if (a.templatePosition != b.templatePosition) {
                    return a.templatePosition < b.templatePosition;
                }
                return QString::compare(a.key, b.key, Qt::CaseInsensitive) < 0;
            });
        for (const auto& f : existingList) {
            schema.append({f.key, f.label, f.fieldType, f.protectedValue, f.custom, f.templatePosition, {}});
        }
    }

    for (const auto& sf : schema) {
        if (!sf.custom) {
            continue;
        }

        if (sf.type == VaultSession::FieldType::Divider) {
            auto* dividerWidget = new QWidget(m_templateFieldsHost);
            auto* divLayout = new QVBoxLayout(dividerWidget);
            divLayout->setContentsMargins(0, 6, 0, 2);
            divLayout->setSpacing(4);
            auto* line = new QFrame(dividerWidget);
            line->setObjectName(QStringLiteral("fieldDivider"));
            line->setFrameShape(QFrame::HLine);
            line->setFixedHeight(1);
            divLayout->addWidget(line);
            if (!sf.label.isEmpty()) {
                auto* lbl = makeLabel(sf.label.toUpper(), dividerWidget, QStringLiteral("sectionHeader"));
                lbl->setObjectName(QStringLiteral("editorTemplateDivider_%1").arg(sf.key));
                divLayout->addWidget(lbl);
            }
            m_templateFieldsLayout->addRow(dividerWidget);
            continue;
        }

        TemplateRow row;
        row.key = sf.key;
        row.type = sf.type;
        const auto existingIt = m_initialCustomFields.constFind(sf.key);
        const bool existed = (existingIt != m_initialCustomFields.constEnd());
        row.existsOnEntry = existed;
        row.originallyProtected = existed && existingIt->protectedValue;
        row.hasValue = existed && existingIt->hasValue;

        QString initialValue;
        if (m_draftTemplateValues.contains(sf.key)) {
            initialValue = m_draftTemplateValues.value(sf.key);
        } else if (existed && row.originallyProtected) {
            initialValue = row.hasValue ? m_initialSecrets.value(sf.key) : QString();
        } else if (existed && !row.originallyProtected) {
            initialValue = existingIt->value;
        } else if (m_isNew && !sf.defaultValue.isEmpty()) {
            initialValue = sf.defaultValue;
        }

        const bool isProtected = row.originallyProtected
                                 || (sf.type == VaultSession::FieldType::ProtectedInline
                                     || sf.type == VaultSession::FieldType::ProtectedMultiline);
        row.isProtected = isProtected;
        const QString fieldKey = sf.key;

        if (isProtected) {
            const bool isMultiline =
                (sf.type == VaultSession::FieldType::ProtectedMultiline) || initialValue.contains(QLatin1Char('\n'));
            if (isMultiline) {
                auto* container = new QWidget(m_templateFieldsHost);
                auto* vbox = new QVBoxLayout(container);
                vbox->setContentsMargins(0, 0, 0, 0);
                vbox->setSpacing(6);

                const bool startMasked = !initialValue.isEmpty();
                auto* controls = new QHBoxLayout;
                controls->setSpacing(8);
                auto* maskLabel =
                    makeLabel(startMasked ? multilineMaskText(initialValue) : tr("Protected multiline value"),
                              container,
                              QStringLiteral("infoText"));
                controls->addWidget(maskLabel, 1);

                row.show = new SteadyButton({tr("Show"), tr("Hide")}, container);
                row.show->setText(startMasked ? tr("Show") : tr("Hide"));
                row.show->setObjectName(QStringLiteral("editorTemplateShow_%1").arg(sf.key));
                row.show->setProperty("role", QStringLiteral("subtleAction"));
                row.show->setCheckable(true);
                row.show->setChecked(!startMasked);
                row.show->setAccessibleName(tr("Show %1").arg(sf.label));
                controls->addWidget(row.show);
                vbox->addLayout(controls);

                row.text = new GrowingTextEdit(container);
                row.text->setObjectName(QStringLiteral("editorTemplateField_%1").arg(sf.key));
                row.text->setPlainText(initialValue);
                row.text->setAccessibleName(sf.label);
                row.text->setVisible(!startMasked);
                vbox->addWidget(row.text);

                connect(row.show,
                        &QPushButton::toggled,
                        row.text,
                        [text = row.text, showBtn = row.show, maskLabel](bool show) {
                            text->setVisible(show);
                            showBtn->setText(show ? tr("Hide") : tr("Show"));
                            maskLabel->setText(show ? tr("Protected multiline value")
                                                    : multilineMaskText(text->toPlainText()));
                            if (show) {
                                text->setFocus();
                            }
                        });
                connect(row.text, &QPlainTextEdit::textChanged, this, [this, fieldKey] {
                    m_editedTemplateKeys.insert(fieldKey);
                    markDirty();
                });
                m_templateFieldsLayout->addRow(makeLabel(sf.label, m_templateFieldsHost, QStringLiteral("fieldLabel")),
                                               container);
            } else {
                auto* controls = new QHBoxLayout;
                controls->setSpacing(6);
                row.line = new QLineEdit(m_templateFieldsHost);
                row.line->setObjectName(QStringLiteral("editorTemplateField_%1").arg(sf.key));
                row.line->setMinimumWidth(80);
                row.line->setEchoMode(QLineEdit::Password);
                row.line->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                row.line->setPlaceholderText(tr("Enter value"));
                row.line->setAccessibleName(sf.label);
                if (!initialValue.isEmpty()) {
                    row.line->setText(initialValue);
                }
                controls->addWidget(row.line, 1);

                row.show = new SteadyButton({tr("Show"), tr("Hide")}, m_templateFieldsHost);
                row.show->setObjectName(QStringLiteral("editorTemplateShow_%1").arg(sf.key));
                row.show->setProperty("role", QStringLiteral("subtleAction"));
                row.show->setCheckable(true);
                row.show->setAccessibleName(tr("Show %1").arg(sf.label));
                controls->addWidget(row.show);

                connect(row.show, &QPushButton::toggled, row.line, [line = row.line, showBtn = row.show](bool show) {
                    line->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
                    showBtn->setText(show ? tr("Hide") : tr("Show"));
                });
                connect(row.line, &QLineEdit::textChanged, this, [this, fieldKey] {
                    m_editedTemplateKeys.insert(fieldKey);
                    markDirty();
                });
                m_templateFieldsLayout->addRow(makeLabel(sf.label, m_templateFieldsHost, QStringLiteral("fieldLabel")),
                                               controls);
            }
        } else if (sf.type == VaultSession::FieldType::Multiline || initialValue.contains(QLatin1Char('\n'))) {
            row.text = new GrowingTextEdit(m_templateFieldsHost);
            row.text->setObjectName(QStringLiteral("editorTemplateField_%1").arg(sf.key));
            row.text->setPlainText(initialValue);
            row.text->setAccessibleName(sf.label);
            if (sf.key == QLatin1String("Public Key")) {
                row.text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            }
            m_templateFieldsLayout->addRow(makeLabel(sf.label, m_templateFieldsHost, QStringLiteral("fieldLabel")),
                                           row.text);
            connect(row.text, &QPlainTextEdit::textChanged, this, [this, fieldKey] {
                m_editedTemplateKeys.insert(fieldKey);
                markDirty();
            });
        } else {
            row.line = new QLineEdit(m_templateFieldsHost);
            row.line->setObjectName(QStringLiteral("editorTemplateField_%1").arg(sf.key));
            row.line->setText(initialValue);
            row.line->setAccessibleName(sf.label);
            if (sf.key == QLatin1String("Key Type") || sf.key == QLatin1String("Fingerprint")) {
                row.line->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            }
            if (sf.type == VaultSession::FieldType::Url) {
                row.line->setPlaceholderText(QStringLiteral("https://example.com"));
            } else if (sf.type == VaultSession::FieldType::Date) {
                row.line->setPlaceholderText(QStringLiteral("MM/YY"));
            }
            m_templateFieldsLayout->addRow(makeLabel(sf.label, m_templateFieldsHost, QStringLiteral("fieldLabel")),
                                           row.line);
            connect(row.line, &QLineEdit::textChanged, this, [this, fieldKey] {
                m_editedTemplateKeys.insert(fieldKey);
                markDirty();
            });
        }

        m_templateRows.append(row);
    }

    m_templateFieldsHost->setVisible(m_templateFieldsLayout->rowCount() > 0);
}

QPlainTextEdit* EntryEditorWidget::notesText() const
{
    for (const auto& row : m_standardRows) {
        if (row.key == EntryAttributes::NotesKey) {
            return row.text;
        }
    }
    return nullptr;
}

void EntryEditorWidget::takeNote() const
{
    // The plain field stays what is saved
    if (auto* text = notesText(); text && m_noteChanged) {
        m_noteChanged = false;
        m_noteTimer->stop();
        text->setPlainText(m_note->markdown());
    }
}

void EntryEditorWidget::updateNotePage()
{
    takeNote();
    auto* text = notesText();
    const bool isNote = text && NotePanel::isNoteType(m_templateCombo->currentText());
    if (isNote && !m_showsNotePage) {
        const auto row = std::find_if(m_standardRows.cbegin(), m_standardRows.cend(), [](const StandardRow& row) {
            return row.key == EntryAttributes::NotesKey;
        });
        if (row->protectedValue && !text->toPlainText().isEmpty()) {
            m_note->setConcealed([text] { return text->toPlainText(); });
        } else {
            m_note->setMarkdown(text->toPlainText());
        }
    } else if (!isNote) {
        m_note->wipe();
    }
    m_showsNotePage = isNote;
    m_note->setVisible(isNote);
    m_noteBar->setVisible(isNote);
    // A note is a page and takes all the room, fields stay a readable column
    m_column->setMaximumWidth(isNote ? QWIDGETSIZE_MAX : 720);
    m_header->setMaximumWidth(isNote ? QWIDGETSIZE_MAX : 766);
    m_noteBar->setMaximumWidth(isNote ? QWIDGETSIZE_MAX : 766);
    if (m_notesForm) {
        m_notesForm->setRowVisible(m_notesFormRow, !isNote);
    }
}

void EntryEditorWidget::focusNote(int position)
{
    if (m_showsNotePage) {
        m_note->setCursorPosition(position);
    }
}

void EntryEditorWidget::updateLoginFieldsVisibility()
{
    updateNotePage();
    const auto* active = findTemplateById(m_templates, m_selectedTemplateId);
    const bool hasSelectedTemplate = !m_selectedTemplateId.isEmpty();
    const bool isSshKey = isSshKeyTemplateActive();
    const bool templateHasLogin =
        !m_showsNotePage
        && (!hasSelectedTemplate || !active || templateIncludesKey(active, EntryAttributes::UserNameKey)
            || templateIncludesKey(active, EntryAttributes::PasswordKey)
            || templateIncludesKey(active, EntryAttributes::URLKey));
    const bool hasUserName = m_userName && !m_userName->text().trimmed().isEmpty();
    const bool hasUrl = m_url && !m_url->text().trimmed().isEmpty();
    const bool hasTotpAction = (m_addTotp && m_addTotp->isChecked()) || (m_replaceTotp && m_replaceTotp->isChecked());
    const bool hasTotp = (!m_isNew && m_initialTotpConfigured) || hasTotpAction;
    const bool hasExtraLoginValues = hasUserName || hasUrl || hasTotp || !currentLinks().isEmpty();
    const bool hasEnteredLogin =
        m_hasLoginValues || hasExtraLoginValues || (m_password && !m_password->text().isEmpty()) || m_passwordChanged;

    if (m_passwordLabel && m_password) {
        m_passwordLabel->setText(isSshKey ? tr("Passphrase (optional)") : tr("Password"));
        m_password->setPlaceholderText(isSshKey ? tr("Optional — required only if private key is encrypted")
                                                : tr("Enter password"));
    }

    const auto setLoginExtrasVisible = [this](bool visible) {
        if (m_userNameLabel) {
            m_userNameLabel->setVisible(visible);
        }
        if (m_userName) {
            m_userName->setVisible(visible);
        }
        if (m_urlLabel) {
            m_urlLabel->setVisible(visible);
        }
        if (m_url) {
            m_url->setVisible(visible);
        }
        if (m_urlPlus) {
            m_urlPlus->setVisible(visible);
        }
        m_linksHost->setVisible(visible && !m_linkRows.isEmpty());
        if (m_totpSection) {
            m_totpSection->setVisible(visible);
        }
    };

    if (isSshKey) {
        // Keep Passphrase accessible on SSH Key entries while tucking Username/URL/TOTP behind the toggle unless
        // populated.
        m_showLoginFields->setText(tr("Show extra login fields (Username, URL, TOTP)"));
        m_loginContainer->setVisible(true);
        const bool showExtras = hasExtraLoginValues || m_showLoginFields->isChecked();
        m_showLoginFields->setVisible(!hasExtraLoginValues);
        setLoginExtrasVisible(showExtras);
        return;
    }

    m_showLoginFields->setText(m_showsNotePage ? tr("Show login fields")
                                               : tr("Show login fields (Username, Password, URL, TOTP)"));
    setLoginExtrasVisible(true);
    if (templateHasLogin || hasEnteredLogin) {
        m_showLoginFields->setVisible(false);
        m_loginContainer->setVisible(true);
    } else {
        m_showLoginFields->setVisible(true);
        m_loginContainer->setVisible(m_showLoginFields->isChecked());
    }
    if (isVisible()) {
        settleLayouts();
    }
}

bool EntryEditorWidget::isNewEntry() const
{
    return m_isNew;
}

bool EntryEditorWidget::isDirty() const
{
    return m_dirty || m_customFields->isDirty();
}

QUuid EntryEditorWidget::selectedGroupId() const
{
    return m_groupCombo ? m_groupCombo->currentData().toUuid() : m_initialGroupId;
}

int EntryEditorWidget::selectedIconNumber() const
{
    return m_iconNumber;
}

QUuid EntryEditorWidget::selectedIconUuid() const
{
    return m_iconUuid;
}

QString EntryEditorWidget::currentUrl() const
{
    return m_url ? m_url->text().trimmed() : QString();
}

void EntryEditorWidget::setSelectedIcon(int iconNumber,
                                        const QUuid& iconUuid,
                                        const QPixmap& preview,
                                        bool markModified)
{
    m_iconNumber = iconNumber;
    m_iconUuid = iconUuid;
    if (m_iconButton) {
        auto pix = preview;
        if (pix.isNull()) {
            pix = databaseIcons()->icon(std::max(0, iconNumber), IconSize::Large);
        }
        m_iconButton->setIcon(QIcon(pix));
    }
    if (markModified) {
        m_iconChanged = true;
        markDirty();
    }
}

void EntryEditorWidget::addAttachmentData(const QString& name, const QByteArray& data)
{
    const auto trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    m_stagedAttachmentsRemove.removeAll(trimmed);
    m_stagedAttachmentsAdd.insert(trimmed, data);
    markDirty();
    rebuildAttachmentsUi();
}

void EntryEditorWidget::setAttachmentSource(const std::function<QByteArray(const QString&)>& source)
{
    m_attachmentSource = source;
    rebuildAttachmentsUi();
}

void EntryEditorWidget::rebuildAttachmentsUi()
{
    if (!m_attachmentsListLayout || !m_attachmentsListHost) {
        return;
    }
    while (auto* item = m_attachmentsListLayout->takeAt(0)) {
        if (auto* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }

    QSet<QString> existingKeys;
    for (const auto& att : m_existingAttachments) {
        existingKeys.insert(att.key);
    }

    auto addRow = [&](const QString& key, const QByteArray& data, bool isExisting, bool isStaged) {
        auto* rowHost = new AttachmentRow(key, data, isStaged ? tr("new") : QString(), m_attachmentsListHost);
        const auto show = [this, key] {
            emit attachmentOpened(key,
                                  m_stagedAttachmentsAdd.contains(key) ? m_stagedAttachmentsAdd.value(key)
                                  : m_attachmentSource                 ? m_attachmentSource(key)
                                                                       : QByteArray());
        };
        connect(rowHost->picture(), &QAbstractButton::clicked, this, show);
        auto* openBtn = rowHost->addButton(tr("Open %1").arg(key),
                                           QStringLiteral("password-show-on"),
                                           QStringLiteral("editorOpenAttachment_%1").arg(key));
        openBtn->setEnabled(Attachments::kindOf(data) != Attachments::Kind::Other);
        connect(openBtn, &QPushButton::clicked, this, show);
        auto* removeBtn = rowHost->addButton(
            tr("Remove %1").arg(key), QStringLiteral("trash"), QStringLiteral("editorRemoveAttachment_%1").arg(key));
        connect(removeBtn, &QPushButton::clicked, this, [this, key, isExisting]() {
            if (m_stagedAttachmentsAdd.contains(key)) {
                VaultSession::scrubSecret(m_stagedAttachmentsAdd[key]);
                m_stagedAttachmentsAdd.remove(key);
            }
            if (isExisting && !m_stagedAttachmentsRemove.contains(key)) {
                m_stagedAttachmentsRemove.append(key);
            }
            markDirty();
            rebuildAttachmentsUi();
        });
        m_attachmentsListLayout->addWidget(rowHost);
    };

    bool anyShown = false;
    for (const auto& att : m_existingAttachments) {
        if (att.key == QLatin1String("KeeAgent.settings") || m_stagedAttachmentsRemove.contains(att.key)
            || m_stagedAttachmentsAdd.contains(att.key)) {
            continue;
        }
        anyShown = true;
        addRow(att.key, m_attachmentSource ? m_attachmentSource(att.key) : QByteArray(), true, false);
    }
    for (auto it = m_stagedAttachmentsAdd.cbegin(); it != m_stagedAttachmentsAdd.cend(); ++it) {
        if (it.key() == QLatin1String("KeeAgent.settings")) {
            continue;
        }
        anyShown = true;
        addRow(it.key(), it.value(), existingKeys.contains(it.key()), true);
    }
    m_attachmentsListHost->setVisible(anyShown);
    syncSshAttachmentChoices();
#ifdef KPXC_FEATURE_SSHAGENT
    updateSshKeyUi();
#endif
    if (isVisible()) {
        settleLayouts();
    }
}

VaultSession::EntryEdit EntryEditorWidget::buildEdit() const
{
    takeNote();
    VaultSession::EntryEdit edit;
    if ((m_isNew && !m_selectedTemplateId.isEmpty()) || m_templateChanged) {
        edit.templateId = m_selectedTemplateId;
    }
    if (!m_isNew && m_groupCombo && m_groupCombo->isEnabled()) {
        const auto chosenGroup = m_groupCombo->currentData().toUuid();
        if (!chosenGroup.isNull() && chosenGroup != m_initialGroupId) {
            edit.groupId = chosenGroup;
        }
    }

    for (const auto& row : m_standardRows) {
        if (row.key == EntryAttributes::PasswordKey) {
            if (m_isNew || m_passwordChanged) {
                edit.standardFields.insert(row.key, m_password->text());
            }
            continue;
        }

        const bool edited = m_editedStandardKeys.contains(row.key);
        if (row.text) {
            if (m_isNew || edited || row.text->document()->isModified()) {
                edit.standardFields.insert(row.key, row.text->toPlainText());
            }
        } else if (row.line) {
            if (m_isNew || edited || row.line->isModified()) {
                edit.standardFields.insert(row.key, row.line->text());
            }
        }
    }

    const auto parsedTags = parseTagsText(m_tagsEdit->text());
    if (m_isNew || m_tagsChanged || parsedTags != m_initialTags) {
        edit.tags = parsedTags;
    }

    if (m_removeTotp && m_removeTotp->isChecked()) {
        edit.totp.action = VaultSession::TotpEdit::Action::Remove;
    } else if ((m_addTotp && m_addTotp->isChecked()) || (m_replaceTotp && m_replaceTotp->isChecked())) {
        edit.totp.action = VaultSession::TotpEdit::Action::Set;
        edit.totp.secretOrUri = m_totpSecret->text();
        const auto kind = m_totpType->currentData().toInt();
        edit.totp.steam = (kind == 1);
        edit.totp.custom = (kind == 2);
        edit.totp.digits = static_cast<uint>(m_totpDigits->value());
        edit.totp.step = static_cast<uint>(m_totpStep->value());
        edit.totp.algorithm = m_totpAlgorithm->currentData().toInt();
    }

    QSet<QString> handledKeys;
    for (const auto& row : m_templateRows) {
        handledKeys.insert(row.key);
        const auto existingIt = m_initialCustomFields.constFind(row.key);
        const bool existed = (existingIt != m_initialCustomFields.constEnd());

        VaultSession::CustomFieldEdit cf;
        cf.key = row.key;
        if (existed) {
            cf.originalKey = row.key;
        }
        cf.protect = (row.type == VaultSession::FieldType::ProtectedInline
                      || row.type == VaultSession::FieldType::ProtectedMultiline)
                     || (existed && existingIt->protectedValue);

        const bool edited = m_editedTemplateKeys.contains(row.key);
        const QString value = row.text ? row.text->toPlainText() : (row.line ? row.line->text() : QString());
        if (!existed && value.isEmpty()) {
            continue;
        }
        if (!existed || edited) {
            cf.value = value;
        }

        edit.customFields.append(std::move(cf));
    }

    for (const auto& extra : m_customFields->edits()) {
        // An unchanged field is already covered by its template row. A new or edited one with the same name goes
        // through, so that saving reports the duplicate instead of dropping its value.
        const bool unchanged = extra.originalKey && *extra.originalKey == extra.key && !extra.value;
        if (!handledKeys.contains(extra.key) || !unchanged) {
            handledKeys.insert(extra.key);
            if (extra.originalKey) {
                handledKeys.insert(*extra.originalKey);
            }
            edit.customFields.append(extra);
        }
    }

    if (!m_isNew) {
        for (const auto& prevField : m_initialTemplateFields) {
            if (prevField.existsOnEntry && prevField.custom && !handledKeys.contains(prevField.key)) {
                edit.customFields.append({prevField.key, prevField.key, std::nullopt, prevField.protectedValue});
            }
        }
    }

    if (m_iconChanged) {
        if (!m_iconUuid.isNull()) {
            edit.iconUuid = m_iconUuid;
        } else {
            edit.iconNumber = m_iconNumber;
        }
    }
    if (m_expiryChanged || (m_isNew && m_expires)) {
        edit.expires = m_expires;
        if (m_expires) {
            edit.expiryTime = m_expiry.toUTC();
        }
    }
    if (m_autoTypeChanged
        || (m_isNew
            && ((m_autoTypeEnabled && !m_autoTypeEnabled->isChecked())
                || (m_autoTypeSequence && !m_autoTypeSequence->text().trimmed().isEmpty())))) {
        if (m_autoTypeEnabled) {
            edit.autoTypeEnabled = m_autoTypeEnabled->isChecked();
        }
        if (m_autoTypeSequence) {
            edit.defaultAutoTypeSequence = m_autoTypeSequence->text().trimmed();
        }
    }
    if (m_autoTypeAssocsChanged || (m_isNew && !m_autoTypeAssociations.isEmpty())) {
        edit.updateAutoTypeAssociations = true;
        edit.autoTypeAssociations = m_autoTypeAssociations;
    }
#ifdef KPXC_FEATURE_BROWSER
    if (m_browserChanged
        || (m_isNew
            && ((m_browserHideCheck && m_browserHideCheck->isChecked())
                || (m_browserSkipAutoSubmitCheck && m_browserSkipAutoSubmitCheck->isChecked())
                || (m_browserOnlyHttpAuthCheck && m_browserOnlyHttpAuthCheck->isChecked())
                || (m_browserNotHttpAuthCheck && m_browserNotHttpAuthCheck->isChecked())))) {
        edit.updateBrowserSettings = true;
        edit.browserHideEntry = m_browserHideCheck && m_browserHideCheck->isChecked();
        edit.browserSkipAutoSubmit = m_browserSkipAutoSubmitCheck && m_browserSkipAutoSubmitCheck->isChecked();
        edit.browserOnlyHttpAuth = m_browserOnlyHttpAuthCheck && m_browserOnlyHttpAuthCheck->isChecked();
        edit.browserNotHttpAuth = m_browserNotHttpAuthCheck && m_browserNotHttpAuthCheck->isChecked();
    }
#endif
    if (m_linksChanged) {
        edit.updateLinks = true;
        edit.links = currentLinks();
    }
    edit.attachmentsToAdd = m_stagedAttachmentsAdd;
    edit.attachmentsToRemove = m_stagedAttachmentsRemove;
    edit.rememberCustomFieldOrder = m_customFields->orderChanged();
    return edit;
}

void EntryEditorWidget::focusTitle()
{
    if (m_title) {
        m_title->setFocus();
    }
}

void EntryEditorWidget::focusCustomFields()
{
    m_scroll->ensureWidgetVisible(m_customFields);
    m_customFields->setFocus();
}

// Without a place it stands below the name of the entry. Otherwise it stands at the right above the field it is about,
// or beside the button.
void EntryEditorWidget::setError(const QString& message, QWidget* place)
{
    auto* root = static_cast<QVBoxLayout*>(layout());
    m_errorPlace = message.isEmpty() ? nullptr : place;
    m_errorLabel->setText(message);
    m_errorLabel->setToolTip(m_errorPlace ? ModernTheme::plainToolTip(message) : QString());
    if (m_errorPlace) {
        root->removeWidget(m_errorLabel);
        m_errorLabel->setParent(m_scroll->widget());
        m_errorLabel->setContentsMargins(0, 0, 0, 0);
        m_scroll->widget()->installEventFilter(this);
        settleLayouts();
        placeError();
        m_errorLabel->raise();
        m_scroll->ensureWidgetVisible(place, 0, 60);
        place->setFocus(Qt::OtherFocusReason);
    } else if (m_errorLabel->parentWidget() != this) {
        m_errorLabel->setParent(this);
        m_errorLabel->setContentsMargins(4, 0, 2, 0);
        root->insertWidget(1, m_errorLabel);
    }
    m_errorLabel->setVisible(!message.isEmpty());
}

void EntryEditorWidget::placeError()
{
    if (!m_errorPlace) {
        return;
    }
    const auto* page = m_scroll->widget();
    const QRect place(m_errorPlace->mapTo(page, QPoint(0, 0)), m_errorPlace->size());
    m_errorLabel->ensurePolished();
    const int wanted = m_errorLabel->fontMetrics().horizontalAdvance(m_errorLabel->text()) + 4;
    if (qobject_cast<QPushButton*>(m_errorPlace)) {
        // After the last button of the line
        int right = place.right();
        for (const auto* other : m_errorPlace->parentWidget()->findChildren<QPushButton*>(Qt::FindDirectChildrenOnly)) {
            if (other->isVisible()
                && std::abs(other->geometry().center().y() - m_errorPlace->geometry().center().y()) < 4) {
                right = std::max(right, other->mapTo(page, QPoint(other->width() - 1, 0)).x());
            }
        }
        if (page->width() - right < 160) {
            // At the right end: before it
            const int width = std::min(wanted, place.left() - 130);
            const int height = std::max(m_errorLabel->heightForWidth(width), m_errorLabel->fontMetrics().height());
            m_errorLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_errorLabel->setGeometry(place.left() - 8 - width, place.center().y() - height / 2, width, height);
            return;
        }
        const int left = right + 12;
        const int width = std::min(wanted, page->width() - left - 18);
        const int height = std::max(m_errorLabel->heightForWidth(width), m_errorLabel->fontMetrics().height());
        m_errorLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_errorLabel->setGeometry(left, place.center().y() - height / 2, width, height);
        return;
    }
    // The name of the field stays free, for a very long message it needs more than one line
    const int width = std::min(wanted, place.width() - 90);
    const int height = std::max(m_errorLabel->heightForWidth(width), m_errorLabel->fontMetrics().height());
    m_errorLabel->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    // On one line with the name of the field
    int bottom = place.top() - 3;
    for (const auto* name : m_errorPlace->parentWidget()->findChildren<QLabel*>(Qt::FindDirectChildrenOnly)) {
        const QRect line(name->mapTo(page, QPoint(0, 0)), name->size());
        const int gap = place.top() - line.bottom();
        if (name != m_errorLabel && name->isVisible() && gap > 0 && gap < 16 && line.left() < place.right()) {
            bottom = line.center().y() + (m_errorLabel->fontMetrics().height() + 1) / 2;
        }
    }
    m_errorLabel->setGeometry(place.right() + 1 - width, bottom - height, width, height);
}

bool EntryEditorWidget::eventFilter(QObject* object, QEvent* event)
{
    if (m_errorPlace && object == m_scroll->widget()
        && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize)) {
        QTimer::singleShot(0, this, [this] { placeError(); });
    }
    return QWidget::eventFilter(object, event);
}

void EntryEditorWidget::showProblem(const QString& message, const VaultSession::EditProblem& problem)
{
    using Part = VaultSession::EditProblem::Part;
    QWidget* place = nullptr;
    if (problem.part == Part::CustomField) {
        place = m_customFields->showProblem(problem.field);
    } else if (problem.part == Part::OneTimePassword && m_totpDrawer->isVisibleTo(this)) {
        place = m_totpSecret;
    }
    setError(message, place);
}

void EntryEditorWidget::showAutoTypeError(const QString& message)
{
    m_autoTypeFold->setChecked(true);
    setError(message, m_autoTypeSequence);
}

void EntryEditorWidget::clearSecrets()
{
    m_strengthTimer.stop();
    if (m_note) {
        m_noteTimer->stop();
        m_noteChanged = false;
        m_note->wipe();
    }
    wipeSecretMap(m_initialSecrets);
    wipeSecretMap(m_draftTemplateValues);
    wipeLineEdit(m_password);
    if (m_showPassword) {
        const QSignalBlocker block(m_showPassword);
        m_showPassword->setChecked(false);
    }
    wipeLineEdit(m_totpSecret);
    if (m_showTotpSecret) {
        const QSignalBlocker block(m_showTotpSecret);
        m_showTotpSecret->setChecked(false);
    }
    for (const auto& row : m_standardRows) {
        if (row.protectedValue) {
            wipeLineEdit(row.line);
            wipePlainTextEdit(row.text);
            if (row.show) {
                const QSignalBlocker block(row.show);
                row.show->setChecked(false);
            }
            if (row.text) {
                row.text->setVisible(false);
            }
        }
    }
    for (const auto& row : m_templateRows) {
        if (row.isProtected) {
            wipeLineEdit(row.line);
            wipePlainTextEdit(row.text);
            if (row.show) {
                const QSignalBlocker block(row.show);
                row.show->setChecked(false);
            }
            if (row.text) {
                row.text->setVisible(false);
            }
        }
    }
    if (m_generator) {
        m_generator->clearSecrets();
    }
    if (m_customFields) {
        m_customFields->clearSecrets();
    }
#ifdef KPXC_FEATURE_SSHAGENT
    wipePlainTextEdit(m_sshPasteEdit);
    if (m_sshPasteName) {
        m_sshPasteName->clear();
    }
    if (m_sshPasteDrawer) {
        m_sshPasteDrawer->setVisible(false);
    }
    if (m_sshGenDrawer) {
        m_sshGenDrawer->setVisible(false);
    }
#endif
    for (auto it = m_stagedAttachmentsAdd.begin(); it != m_stagedAttachmentsAdd.end(); ++it) {
        VaultSession::scrubSecret(it.value());
    }
    m_stagedAttachmentsAdd.clear();
}

void EntryEditorWidget::updatePasswordStrengthDisplay()
{
    if (!m_strengthBar || !m_strengthLabel) {
        return;
    }
    const bool useExisting = !m_isNew && !m_passwordChanged;
    const auto strength = useExisting ? m_initialStrength : VaultSession::evaluatePassword(m_password->text());
    const bool any = !m_password->text().isEmpty();
    m_strengthBar->setVisible(any);
    m_strengthLabel->setVisible(any);
    m_passwordLargeType->setEnabled(any);
    m_strengthBar->setStrength(strength);
    m_strengthLabel->setText(PasswordGeneratorPanel::strengthText(strength));
}

void EntryEditorWidget::updateTotpState()
{
    const bool active = (m_addTotp && m_addTotp->isChecked()) || (m_replaceTotp && m_replaceTotp->isChecked());
    m_totpDrawer->setVisible(active);
    if (!active) {
        return;
    }

    const auto trimmed = m_totpSecret->text().trimmed();
    const bool isUri = trimmed.startsWith(QStringLiteral("otpauth://"), Qt::CaseInsensitive);
    if (isUri) {
        QString parseError;
        const auto parsed = VaultSession::parseTotpInput(trimmed, &parseError);
        if (parsed.valid) {
            QString algorithm = QStringLiteral("SHA-1");
            if (parsed.algorithm == 1) {
                algorithm = QStringLiteral("SHA-256");
            } else if (parsed.algorithm == 2) {
                algorithm = QStringLiteral("SHA-512");
            }
            const auto summary =
                parsed.steam
                    ? tr("otpauth:// URI · Steam, %1s").arg(parsed.step)
                    : tr("otpauth:// URI · %1 digits, %2s, %3").arg(parsed.digits).arg(parsed.step).arg(algorithm);
            m_totpUriHint->setText(summary);
        } else {
            m_totpUriHint->setText(parseError.isEmpty() ? tr("The otpauth:// URI is invalid.") : parseError);
        }
    }
    m_totpUriHint->setVisible(isUri);
    m_totpType->setEnabled(!isUri);
    m_totpChoice->setVisible(!isUri); // An address says it itself
    m_totpChoice->showChoice({}, m_totpType->currentText(), tr("How the codes are made"));
    const bool isCustom = !isUri && m_totpType->currentData().toInt() == 2;
    m_totpDigits->setVisible(isCustom);
    m_totpStep->setVisible(isCustom);
    m_totpAlgorithmChoice->setVisible(isCustom);
    m_totpAlgorithmChoice->showChoice({}, m_totpAlgorithm->currentText(), tr("Algorithm of the codes"));
    if (isVisible()) {
        settleLayouts();
    }
}

void EntryEditorWidget::rebuildAutoTypeAssociationsUi()
{
    if (!m_autoTypeAssocList) {
        return;
    }
    m_autoTypeAssocList->clear();
    for (const auto& assoc : m_autoTypeAssociations) {
        const QString win = assoc.window.isEmpty() ? QStringLiteral("*") : assoc.window;
        const QString label =
            assoc.sequence.isEmpty() ? tr("%1  (Default sequence)").arg(win) : tr("%1  →  %2").arg(win, assoc.sequence);
        m_autoTypeAssocList->addItem(label);
    }
    const bool any = !m_autoTypeAssociations.isEmpty();
    m_autoTypeAssocList->setVisible(any);
    m_autoTypeAssocList->setFixedHeight(std::min(110, 12 + 28 * static_cast<int>(m_autoTypeAssociations.size())));
    if (m_autoTypeRemoveAssoc) {
        m_autoTypeRemoveAssoc->setVisible(any);
    }
    if (m_autoTypeRemoveAssoc) {
        m_autoTypeRemoveAssoc->setEnabled(m_autoTypeEnabled && m_autoTypeEnabled->isChecked()
                                          && m_autoTypeAssocList->currentRow() >= 0);
    }
    if (isVisible()) {
        settleLayouts();
    }
}

QPushButton* EntryEditorWidget::createLinkPlus(QWidget* parent)
{
    auto* plus = new QPushButton(parent);
    plus->setObjectName(QStringLiteral("editorLinkPlus"));
    plus->setProperty("role", QStringLiteral("iconAction"));
    plus->setAutoDefault(false);
    plus->setFixedSize(30, 30);
    plus->setIconSize(QSize(17, 17));
    plus->setIcon(icons()->icon(QStringLiteral("ui-plus")));
    plus->setToolTip(tr("Another website or app with the same login"));
    plus->setAccessibleName(plus->toolTip());
    // The fields stay equally wide when it moves on to the next one
    auto policy = plus->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    plus->setSizePolicy(policy);
    connect(plus, &QPushButton::clicked, this, [this] {
        addLinkRow({});
        settleLayouts();
        m_linkRows.last().edit->setFocus();
        m_scroll->ensureWidgetVisible(m_linkRows.last().edit);
    });
    return plus;
}

QWidget* EntryEditorWidget::createLinks(QWidget* parent)
{
    m_linksHost = new QWidget(parent);
    m_linksHost->setObjectName(QStringLiteral("editorLinksHost"));
    m_linksLayout = new QVBoxLayout(m_linksHost);
    m_linksLayout->setContentsMargins(0, 0, 0, 0);
    m_linksLayout->setSpacing(6);
    for (const auto& link : std::as_const(m_links)) {
        addLinkRow(link);
    }
    updateLinkRows();
    return m_linksHost;
}

void EntryEditorWidget::addLinkRow(const VaultSession::LinkItem& link)
{
    LinkRow row;
    row.link = link;
    row.widget = new QWidget(m_linksHost);
    auto* layout = new QHBoxLayout(row.widget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    row.edit = new QLineEdit(link.app ? QStringLiteral("androidapp://") + link.value : link.value, row.widget);
    row.edit->setObjectName(QStringLiteral("editorLinkValue"));
    row.edit->setPlaceholderText(tr("https://example.com or androidapp://com.example.app"));
    row.edit->setAccessibleName(tr("Website or app"));
    row.edit->setCursorPosition(0);
    row.original = row.edit->text();
    auto* remove = row.edit->addAction(icons()->icon(QStringLiteral("ui-close")), QLineEdit::TrailingPosition);
    remove->setObjectName(QStringLiteral("editorLinkRemove"));
    remove->setToolTip(tr("Remove"));
    layout->addWidget(row.edit, 1);
    row.plus = createLinkPlus(row.widget);
    layout->addWidget(row.plus);
    m_linksLayout->addWidget(row.widget);
    row.widget->show();
    m_linkRows.append(row);

    connect(row.edit, &QLineEdit::textEdited, this, [this] {
        m_linksChanged = true;
        markDirty();
    });
    connect(remove, &QAction::triggered, this, [this, widget = row.widget] {
        const auto found = std::find_if(
            m_linkRows.begin(), m_linkRows.end(), [widget](const LinkRow& other) { return other.widget == widget; });
        if (found == m_linkRows.end()) {
            return;
        }
        m_linkRows.erase(found);
        widget->hide();
        widget->deleteLater();
        m_linksChanged = true;
        markDirty();
        updateLinkRows();
        settleLayouts();
    });
    updateLinkRows();
}

// Only the last field has the plus
void EntryEditorWidget::updateLinkRows()
{
    for (int i = 0; i < m_linkRows.size(); ++i) {
        m_linkRows.at(i).plus->setVisible(i + 1 == m_linkRows.size());
    }
    if (m_urlPlus) {
        m_urlPlus->setVisible(m_linkRows.isEmpty());
    }
    m_linksHost->setVisible(!m_linkRows.isEmpty());
}

QList<VaultSession::LinkItem> EntryEditorWidget::currentLinks() const
{
    QList<VaultSession::LinkItem> links;
    for (const auto& row : m_linkRows) {
        // A changed one is a new one: what was known about the old one, such as a signature, is not true for it
        const auto link = row.edit->text() == row.original ? row.link : VaultSession::parseLink(row.edit->text());
        if (!link.value.isEmpty()) {
            links.append(link);
        }
    }
    return links;
}

#ifdef KPXC_FEATURE_SSHAGENT
void EntryEditorWidget::setSshAgentDraft(const SshAgentDraft& draft)
{
    m_sshDraft = draft;
    m_sshDraft.modified = false;
    if (!m_sshEnableCheck) {
        return;
    }
    const QSignalBlocker b1(m_sshEnableCheck);
    const QSignalBlocker b2(m_sshAddOnOpenCheck);
    const QSignalBlocker b3(m_sshRemoveOnCloseCheck);
    const QSignalBlocker b4(m_sshConfirmCheck);
    const QSignalBlocker b5(m_sshLifetimeCheck);
    const QSignalBlocker b6(m_sshLifetimeSpin);
    const QSignalBlocker b7(m_sshAttachmentRadio);
    const QSignalBlocker b8(m_sshFileRadio);
    const QSignalBlocker b9(m_sshAttachmentCombo);
    const QSignalBlocker b10(m_sshFileEdit);

    m_sshEnableCheck->setChecked(draft.allowUse);
    m_sshAddOnOpenCheck->setChecked(draft.addAtOpen);
    m_sshRemoveOnCloseCheck->setChecked(draft.removeAtClose);
    m_sshConfirmCheck->setChecked(draft.confirmUse);
    m_sshLifetimeCheck->setChecked(draft.useLifetime);
    m_sshLifetimeSpin->setValue(draft.lifetimeSeconds > 0 ? draft.lifetimeSeconds : 600);
    const bool useFile = (draft.selectedType == QLatin1String("file"));
    m_sshFileRadio->setChecked(useFile);
    m_sshAttachmentRadio->setChecked(!useFile);
    m_sshFileEdit->setText(draft.fileName);

    syncSshAttachmentChoices();
    if (!draft.attachmentName.isEmpty()) {
        const int idx = m_sshAttachmentCombo->findText(draft.attachmentName);
        if (idx >= 0) {
            m_sshAttachmentCombo->setCurrentIndex(idx);
        }
    }
    updateSummaries();
    syncSshControls();
    updateSshKeyUi();
}

EntryEditorWidget::SshAgentDraft EntryEditorWidget::sshAgentDraft() const
{
    auto draft = m_sshDraft;
    if (!m_sshEnableCheck) {
        return draft;
    }
    draft.allowUse = m_sshEnableCheck->isChecked();
    draft.addAtOpen = m_sshAddOnOpenCheck->isChecked();
    draft.removeAtClose = m_sshRemoveOnCloseCheck->isChecked();
    draft.confirmUse = m_sshConfirmCheck->isChecked();
    draft.useLifetime = m_sshLifetimeCheck->isChecked();
    draft.lifetimeSeconds = m_sshLifetimeSpin->value();
    draft.selectedType = m_sshFileRadio->isChecked() ? QStringLiteral("file") : QStringLiteral("attachment");
    draft.attachmentName = m_sshAttachmentCombo->currentText();
    draft.fileName = m_sshFileEdit->text().trimmed();
    return draft;
}
#endif

void EntryEditorWidget::syncSshControls()
{
#ifdef KPXC_FEATURE_SSHAGENT
    if (!m_sshEnableCheck) {
        return;
    }
    const bool enabled = m_sshEnableCheck->isChecked();
    m_sshAddOnOpenCheck->setEnabled(enabled);
    m_sshRemoveOnCloseCheck->setEnabled(enabled);
    m_sshConfirmCheck->setEnabled(enabled);
    m_sshLifetimeCheck->setEnabled(enabled);
    m_sshLifetimeSpin->setEnabled(enabled && m_sshLifetimeCheck->isChecked());
    m_sshAttachmentRadio->setEnabled(enabled);
    m_sshFileRadio->setEnabled(enabled);
    const bool useFile = m_sshFileRadio->isChecked();
    m_sshAttachmentCombo->setEnabled(enabled && !useFile && m_sshAttachmentCombo->count() > 0);
    m_sshFileEdit->setEnabled(enabled && useFile);
    m_sshBrowseButton->setEnabled(enabled && useFile);
#endif
}

void EntryEditorWidget::syncSshAttachmentChoices()
{
#ifdef KPXC_FEATURE_SSHAGENT
    if (!m_sshAttachmentCombo) {
        return;
    }
    const QSignalBlocker block(m_sshAttachmentCombo);
    const QString prevSelection =
        m_sshAttachmentCombo->currentText().isEmpty() ? m_sshDraft.attachmentName : m_sshAttachmentCombo->currentText();
    m_sshAttachmentCombo->clear();

    QStringList names;
    for (const auto& att : m_existingAttachments) {
        if (!m_stagedAttachmentsRemove.contains(att.key) && att.key != QLatin1String("KeeAgent.settings")
            && !names.contains(att.key)) {
            names.append(att.key);
        }
    }
    for (auto it = m_stagedAttachmentsAdd.cbegin(); it != m_stagedAttachmentsAdd.cend(); ++it) {
        if (it.key() != QLatin1String("KeeAgent.settings") && !names.contains(it.key())) {
            names.append(it.key());
        }
    }
    m_sshAttachmentCombo->addItems(names);
    if (!prevSelection.isEmpty()) {
        const int idx = m_sshAttachmentCombo->findText(prevSelection);
        if (idx >= 0) {
            m_sshAttachmentCombo->setCurrentIndex(idx);
        }
    }
    syncSshControls();
#endif
}

bool EntryEditorWidget::isSshKeyTemplateActive() const
{
    if (m_selectedTemplateId == QLatin1String("builtin:ssh-key")) {
        return true;
    }
    if (const auto* active = findTemplateById(m_templates, m_selectedTemplateId)) {
        return active->name.compare(QLatin1String("SSH Key"), Qt::CaseInsensitive) == 0;
    }
    return false;
}

void EntryEditorWidget::setTemplateFieldValue(const QString& key, const QString& value)
{
    m_draftTemplateValues.insert(key, value);
    m_editedTemplateKeys.insert(key);
    for (const auto& row : m_templateRows) {
        if (row.key != key) {
            continue;
        }
        if (row.text) {
            const QSignalBlocker block(row.text);
            row.text->setPlainText(value);
        } else if (row.line) {
            const QSignalBlocker block(row.line);
            row.line->setText(value);
        }
    }
    markDirty();
}

#ifdef KPXC_FEATURE_SSHAGENT
QWidget* EntryEditorWidget::buildSshKeyPanel(QWidget* parent)
{
    // Card-styled private key action bar + collapsible Generate / Paste drawers for SSH Key entries.
    auto* panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("editorSshKeyPanel"));
    panel->setProperty("role", QStringLiteral("generatorDrawer"));
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    // Header + live private-key status summary
    layout->addWidget(makeLabel(tr("Private key"), panel, QStringLiteral("sectionHeader")));
    m_sshKeyStatus = makeLabel(tr("No private key attached yet — generate a new key, import a file, or paste PEM."),
                               panel,
                               QStringLiteral("infoText"));
    m_sshKeyStatus->setObjectName(QStringLiteral("editorSshKeyStatus"));
    layout->addWidget(m_sshKeyStatus);

    // Responsive wrapping action buttons
    auto* actionsHost = new QWidget(panel);
    auto* actionsLayout = new FlowLayout(6, 6, actionsHost);
    actionsLayout->setContentsMargins(0, 0, 0, 0);

    m_sshGenToggle = new QPushButton(tr("Generate Key…"), actionsHost);
    m_sshGenToggle->setObjectName(QStringLiteral("editorSshGenerateButton"));
    m_sshGenToggle->setProperty("role", QStringLiteral("primaryAction"));
    m_sshGenToggle->setCheckable(true);
    actionsLayout->addWidget(m_sshGenToggle);

    m_sshImportBtn = new QPushButton(tr("Import File…"), actionsHost);
    m_sshImportBtn->setObjectName(QStringLiteral("editorSshImportButton"));
    m_sshImportBtn->setProperty("role", QStringLiteral("subtleAction"));
    actionsLayout->addWidget(m_sshImportBtn);

    m_sshPasteToggle = new QPushButton(tr("Paste Key"), actionsHost);
    m_sshPasteToggle->setObjectName(QStringLiteral("editorSshPasteToggle"));
    m_sshPasteToggle->setProperty("role", QStringLiteral("subtleAction"));
    m_sshPasteToggle->setCheckable(true);
    actionsLayout->addWidget(m_sshPasteToggle);

    m_sshClearKeyBtn = new QPushButton(tr("Remove Key"), actionsHost);
    m_sshClearKeyBtn->setObjectName(QStringLiteral("editorSshClearKeyButton"));
    m_sshClearKeyBtn->setProperty("role", QStringLiteral("subtleAction"));
    m_sshClearKeyBtn->setEnabled(false);
    actionsLayout->addWidget(m_sshClearKeyBtn);
    layout->addWidget(actionsHost);

    // Inline Generate Key drawer
    m_sshGenDrawer = new QWidget(panel);
    m_sshGenDrawer->setObjectName(QStringLiteral("editorSshGenDrawer"));
    m_sshGenDrawer->setVisible(false);
    auto* genForm = new QFormLayout(m_sshGenDrawer);
    genForm->setContentsMargins(0, 4, 0, 0);
    genForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    genForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_sshGenType = new QComboBox(m_sshGenDrawer);
    m_sshGenType->setObjectName(QStringLiteral("editorSshGenType"));
    m_sshGenType->addItem(tr("Ed25519 (Recommended)"), QStringLiteral("ed25519"));
    m_sshGenType->addItem(tr("RSA 4096-bit"), QStringLiteral("rsa-4096"));
    m_sshGenType->addItem(tr("RSA 3072-bit"), QStringLiteral("rsa-3072"));
    m_sshGenType->addItem(tr("ECDSA P-256"), QStringLiteral("ecdsa-256"));
    m_sshGenType->addItem(tr("ECDSA P-384"), QStringLiteral("ecdsa-384"));
    m_sshGenType->addItem(tr("ECDSA P-521"), QStringLiteral("ecdsa-521"));
    genForm->addRow(makeLabel(tr("Algorithm"), m_sshGenDrawer, QStringLiteral("fieldLabel")), m_sshGenType);

    m_sshGenComment = new QLineEdit(m_sshGenDrawer);
    m_sshGenComment->setObjectName(QStringLiteral("editorSshGenComment"));
    m_sshGenComment->setPlaceholderText(tr("Key comment (defaults to title)"));
    genForm->addRow(makeLabel(tr("Comment"), m_sshGenDrawer, QStringLiteral("fieldLabel")), m_sshGenComment);

    auto* genActions = new QHBoxLayout;
    genActions->setSpacing(6);
    auto* genConfirm = m_sshGenConfirm = new QPushButton(tr("Generate && Attach"), m_sshGenDrawer);
    genConfirm->setObjectName(QStringLiteral("editorSshGenConfirmButton"));
    genConfirm->setProperty("role", QStringLiteral("primaryAction"));
    auto* genCancel = new QPushButton(tr("Cancel"), m_sshGenDrawer);
    genCancel->setObjectName(QStringLiteral("editorSshGenCancelButton"));
    genCancel->setProperty("role", QStringLiteral("subtleAction"));
    genActions->addWidget(genConfirm);
    genActions->addWidget(genCancel);
    genActions->addStretch(1);
    genForm->addRow(genActions);
    layout->addWidget(m_sshGenDrawer);

    // Inline Paste PEM drawer
    m_sshPasteDrawer = new QWidget(panel);
    m_sshPasteDrawer->setObjectName(QStringLiteral("editorSshPasteDrawer"));
    m_sshPasteDrawer->setVisible(false);
    auto* pasteForm = new QFormLayout(m_sshPasteDrawer);
    pasteForm->setContentsMargins(0, 4, 0, 0);
    pasteForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    pasteForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_sshPasteName = new QLineEdit(m_sshPasteDrawer);
    m_sshPasteName->setObjectName(QStringLiteral("editorSshPasteName"));
    m_sshPasteName->setPlaceholderText(tr("Auto (e.g. id_ed25519)"));
    pasteForm->addRow(makeLabel(tr("Attachment filename"), m_sshPasteDrawer, QStringLiteral("fieldLabel")),
                      m_sshPasteName);

    m_sshPasteEdit = new GrowingTextEdit(m_sshPasteDrawer);
    m_sshPasteEdit->setObjectName(QStringLiteral("editorSshPasteEdit"));
    m_sshPasteEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_sshPasteEdit->setPlaceholderText(QStringLiteral("-----BEGIN OPENSSH PRIVATE KEY-----\n..."));
    pasteForm->addRow(makeLabel(tr("Private Key (PEM)"), m_sshPasteDrawer, QStringLiteral("fieldLabel")),
                      m_sshPasteEdit);

    auto* pasteActions = new QHBoxLayout;
    pasteActions->setSpacing(6);
    auto* pasteConfirm = m_sshPasteConfirm = new QPushButton(tr("Use Pasted Key"), m_sshPasteDrawer);
    pasteConfirm->setObjectName(QStringLiteral("editorSshPasteConfirmButton"));
    pasteConfirm->setProperty("role", QStringLiteral("primaryAction"));
    auto* pasteCancel = new QPushButton(tr("Cancel"), m_sshPasteDrawer);
    pasteCancel->setObjectName(QStringLiteral("editorSshPasteCancelButton"));
    pasteCancel->setProperty("role", QStringLiteral("subtleAction"));
    pasteActions->addWidget(pasteConfirm);
    pasteActions->addWidget(pasteCancel);
    pasteActions->addStretch(1);
    pasteForm->addRow(pasteActions);
    layout->addWidget(m_sshPasteDrawer);

    // Wire mutual drawer visibility and key lifecycle actions
    connect(m_sshGenToggle, &QPushButton::toggled, this, [this](bool visible) {
        m_sshGenDrawer->setVisible(visible);
        if (visible && m_sshPasteToggle && m_sshPasteToggle->isChecked()) {
            m_sshPasteToggle->setChecked(false);
        }
    });
    connect(m_sshPasteToggle, &QPushButton::toggled, this, [this](bool visible) {
        m_sshPasteDrawer->setVisible(visible);
        if (visible && m_sshGenToggle && m_sshGenToggle->isChecked()) {
            m_sshGenToggle->setChecked(false);
        }
        if (visible && m_sshPasteEdit) {
            m_sshPasteEdit->setFocus();
        } else if (!visible) {
            wipePlainTextEdit(m_sshPasteEdit);
            if (m_sshPasteName) {
                m_sshPasteName->clear();
            }
        }
    });
    connect(genCancel, &QPushButton::clicked, this, [this] { m_sshGenToggle->setChecked(false); });
    connect(pasteCancel, &QPushButton::clicked, this, [this] { m_sshPasteToggle->setChecked(false); });
    connect(genConfirm, &QPushButton::clicked, this, &EntryEditorWidget::generateAndAttachSshKey);
    connect(m_sshImportBtn, &QPushButton::clicked, this, &EntryEditorWidget::importSshKeyFile);
    connect(pasteConfirm, &QPushButton::clicked, this, &EntryEditorWidget::applyPastedSshKey);
    connect(m_sshClearKeyBtn, &QPushButton::clicked, this, &EntryEditorWidget::clearAttachedSshKey);
    return panel;
}

QString EntryEditorWidget::activeSshAttachmentName() const
{
    if (!m_sshAttachmentCombo) {
        return {};
    }
    const QString comboText = m_sshAttachmentCombo->currentText().trimmed();
    if (!comboText.isEmpty()) {
        return comboText;
    }
    const QString candidate = m_sshDraft.attachmentName.trimmed();
    if (candidate.isEmpty() || m_stagedAttachmentsRemove.contains(candidate)) {
        return {};
    }
    if (m_stagedAttachmentsAdd.contains(candidate)) {
        return candidate;
    }
    for (const auto& att : m_existingAttachments) {
        if (att.key == candidate) {
            return candidate;
        }
    }
    return {};
}

bool EntryEditorWidget::applyPrivateKeyData(const QByteArray& rawPem, const QString& preferredName, QString* errorOut)
{
    if (rawPem.isEmpty()) {
        if (errorOut) {
            *errorOut = tr("Private key data is empty.");
        }
        return false;
    }
    if (rawPem.size() > 1024 * 1024) {
        if (errorOut) {
            *errorOut = tr("Private key exceeds the 1 MiB size limit.");
        }
        return false;
    }

    OpenSSHKey key;
    if (!key.parsePKCS1PEM(rawPem)) {
        if (errorOut) {
            *errorOut = key.errorString().isEmpty() ? tr("Invalid OpenSSH / PEM private key.") : key.errorString();
        }
        return false;
    }

    // Attempt in-memory decryption if key is encrypted and a Passphrase was already provided.
    const QString passphrase = m_password ? m_password->text() : QString();
    if (key.encrypted() && !passphrase.isEmpty()) {
        if (!key.openKey(passphrase) && key.publicKey().isEmpty()) {
            if (errorOut) {
                *errorOut =
                    key.errorString().isEmpty() ? tr("Passphrase could not decrypt private key.") : key.errorString();
            }
            key.clearPrivate();
            return false;
        }
    }

    // Derive clean non-colliding attachment filename.
    const QString prevKeyName = activeSshAttachmentName();
    QString keyName = QFileInfo(preferredName.trimmed()).fileName();
    if (keyName.isEmpty()) {
        const QString kType = key.type();
        if (kType.startsWith(QLatin1String("ecdsa"))) {
            keyName = QStringLiteral("id_ecdsa");
        } else if (kType.startsWith(QLatin1String("ssh-")) && kType.size() > 4) {
            keyName = QStringLiteral("id_") + kType.mid(4);
        } else {
            keyName = QStringLiteral("id_ssh");
        }
    }
    if (keyName == QLatin1String("KeeAgent.settings")) {
        keyName = QStringLiteral("id_ssh");
    }

    const auto hasAttachmentNamed = [this](const QString& candidate) {
        if (m_stagedAttachmentsAdd.contains(candidate)) {
            return true;
        }
        for (const auto& att : m_existingAttachments) {
            if (att.key == candidate && !m_stagedAttachmentsRemove.contains(candidate)) {
                return true;
            }
        }
        return false;
    };
    if (preferredName.trimmed().isEmpty() && keyName != prevKeyName && hasAttachmentNamed(keyName)) {
        for (int i = 1; i < 100; ++i) {
            const QString candidate = QStringLiteral("%1.%2").arg(keyName).arg(i);
            if (!hasAttachmentNamed(candidate) || candidate == prevKeyName) {
                keyName = candidate;
                break;
            }
        }
    }

    // Remove superseded SSH key attachment cleanly when filename changes.
    if (!prevKeyName.isEmpty() && prevKeyName != keyName) {
        if (m_stagedAttachmentsAdd.contains(prevKeyName)) {
            VaultSession::scrubSecret(m_stagedAttachmentsAdd[prevKeyName]);
            m_stagedAttachmentsAdd.remove(prevKeyName);
        }
        for (const auto& att : m_existingAttachments) {
            if (att.key == prevKeyName && !m_stagedAttachmentsRemove.contains(prevKeyName)) {
                m_stagedAttachmentsRemove.append(prevKeyName);
                break;
            }
        }
    }

    m_sshDraft.attachmentName = keyName;
    m_sshDraft.selectedType = QStringLiteral("attachment");
    m_sshDraft.keyType = key.type();
    m_sshDraft.keyFingerprint = key.fingerprint();
    m_sshDraft.keyEncrypted = key.encrypted();
    m_sshDraft.modified = true;

    // Enable SSH Agent defaults on attachment even when adding to a fresh entry.
    const bool autoAgentSetup = !m_sshDraft.presentOnEntry || (m_sshEnableCheck && !m_sshEnableCheck->isChecked());
    if (m_sshEnableCheck) {
        const QSignalBlocker b1(m_sshEnableCheck);
        const QSignalBlocker b2(m_sshAddOnOpenCheck);
        const QSignalBlocker b3(m_sshRemoveOnCloseCheck);
        const QSignalBlocker b4(m_sshAttachmentRadio);
        const QSignalBlocker b5(m_sshFileRadio);
        m_sshEnableCheck->setChecked(true);
        if (autoAgentSetup) {
            m_sshAddOnOpenCheck->setChecked(true);
            m_sshRemoveOnCloseCheck->setChecked(true);
        }
        m_sshAttachmentRadio->setChecked(true);
        m_sshFileRadio->setChecked(false);
        m_sshDraft.presentOnEntry = true;
    }

    addAttachmentData(keyName, rawPem);
    if (m_sshAttachmentCombo) {
        const QSignalBlocker block(m_sshAttachmentCombo);
        const int idx = m_sshAttachmentCombo->findText(keyName);
        if (idx >= 0) {
            m_sshAttachmentCombo->setCurrentIndex(idx);
        }
    }

    // Mirror non-secret public metadata into SSH Key template fields for cross-platform display.
    if (!key.type().isEmpty()) {
        setTemplateFieldValue(QStringLiteral("Key Type"), key.type());
    }
    if (!key.fingerprint().isEmpty()) {
        setTemplateFieldValue(QStringLiteral("Fingerprint"), key.fingerprint());
    }
    if (!key.publicKey().isEmpty()) {
        setTemplateFieldValue(QStringLiteral("Public Key"), key.publicKey().trimmed());
    }

    setError({});
    key.clearPrivate();
    syncSshControls();
    updateSshKeyUi();
    return true;
}

void EntryEditorWidget::generateAndAttachSshKey()
{
    OpenSSHKey key;
    const QString kind = m_sshGenType ? m_sshGenType->currentData().toString() : QStringLiteral("ed25519");
    bool ok = false;
    if (kind == QLatin1String("rsa-4096")) {
        ok = OpenSSHKeyGen::generateRSA(key, 4096);
    } else if (kind == QLatin1String("rsa-3072")) {
        ok = OpenSSHKeyGen::generateRSA(key, 3072);
    } else if (kind == QLatin1String("ecdsa-256")) {
        ok = OpenSSHKeyGen::generateECDSA(key, 256);
    } else if (kind == QLatin1String("ecdsa-384")) {
        ok = OpenSSHKeyGen::generateECDSA(key, 384);
    } else if (kind == QLatin1String("ecdsa-521")) {
        ok = OpenSSHKeyGen::generateECDSA(key, 521);
    } else {
        ok = OpenSSHKeyGen::generateEd25519(key);
    }
    if (!ok) {
        key.clearPrivate();
        setError(tr("Failed to generate SSH key."), m_sshGenConfirm);
        return;
    }

    QString comment = m_sshGenComment ? m_sshGenComment->text().trimmed() : QString();
    if (comment.isEmpty() && m_title && !m_title->text().trimmed().isEmpty()) {
        comment = m_title->text().trimmed().toLower().replace(QLatin1Char(' '), QLatin1Char('-'));
    }
    if (!comment.isEmpty()) {
        key.setComment(comment);
    }

    QString privText = key.privateKey();
    key.clearPrivate();
    QByteArray pem = privText.toUtf8();
    wipeString(privText);

    QString err;
    const bool applied = applyPrivateKeyData(pem, QString(), &err);
    VaultSession::scrubSecret(pem);
    if (!applied) {
        setError(err, m_sshGenConfirm);
        return;
    }
    if (m_sshGenToggle) {
        m_sshGenToggle->setChecked(false);
    }
}

void EntryEditorWidget::importSshKeyFile()
{
    const QString sshDir = QDir::home().filePath(QStringLiteral(".ssh"));
    const QString startDir = QDir(sshDir).exists() ? sshDir : QDir::homePath();
    const QString path = QFileDialog::getOpenFileName(this, tr("Import SSH private key"), startDir);
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (file.size() > 1024 * 1024) {
        setError(tr("Private key file exceeds the 1 MiB size limit."), m_sshImportBtn);
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        setError(tr("Failed to read file: %1").arg(file.errorString()), m_sshImportBtn);
        return;
    }
    QByteArray raw = file.readAll();
    QString err;
    const bool applied = applyPrivateKeyData(raw, QFileInfo(path).fileName(), &err);
    VaultSession::scrubSecret(raw);
    if (!applied) {
        setError(err, m_sshImportBtn);
    }
}

void EntryEditorWidget::applyPastedSshKey()
{
    QString text = m_sshPasteEdit ? m_sshPasteEdit->toPlainText().trimmed() : QString();
    if (!text.isEmpty() && !text.endsWith(QLatin1Char('\n'))) {
        text.append(QLatin1Char('\n'));
    }
    QByteArray raw = text.toUtf8();
    wipeString(text);

    const QString preferredName = m_sshPasteName ? m_sshPasteName->text().trimmed() : QString();
    QString err;
    const bool applied = applyPrivateKeyData(raw, preferredName, &err);
    VaultSession::scrubSecret(raw);
    if (!applied) {
        setError(err, m_sshPasteConfirm);
        return;
    }
    if (m_sshPasteToggle) {
        m_sshPasteToggle->setChecked(false);
    }
}

void EntryEditorWidget::clearAttachedSshKey()
{
    const QString activeAtt = activeSshAttachmentName();
    if (!activeAtt.isEmpty()) {
        if (m_stagedAttachmentsAdd.contains(activeAtt)) {
            VaultSession::scrubSecret(m_stagedAttachmentsAdd[activeAtt]);
            m_stagedAttachmentsAdd.remove(activeAtt);
        }
        for (const auto& att : m_existingAttachments) {
            if (att.key == activeAtt && !m_stagedAttachmentsRemove.contains(activeAtt)) {
                m_stagedAttachmentsRemove.append(activeAtt);
                break;
            }
        }
    }
    m_sshDraft.attachmentName.clear();
    m_sshDraft.keyType.clear();
    m_sshDraft.keyFingerprint.clear();
    m_sshDraft.keyEncrypted = false;
    m_sshDraft.modified = true;

    if (m_sshEnableCheck) {
        const QSignalBlocker block(m_sshEnableCheck);
        m_sshEnableCheck->setChecked(false);
    }
    markDirty();
    rebuildAttachmentsUi();
    syncSshControls();
    updateSshKeyUi();
}

void EntryEditorWidget::updateSshKeyUi()
{
    const bool isSshKey = isSshKeyTemplateActive();
    if (m_sshKeyPanel) {
        m_sshKeyPanel->setVisible(isSshKey);
    }

    // Seed 1Password-style defaults cleanly on fresh SSH Key entries without marking draft dirty prematurely.
    if (m_isNew && m_sshEnableCheck && !m_sshDraft.modified) {
        const QSignalBlocker b1(m_sshEnableCheck);
        const QSignalBlocker b2(m_sshAddOnOpenCheck);
        const QSignalBlocker b3(m_sshRemoveOnCloseCheck);
        const QSignalBlocker b4(m_sshAttachmentRadio);
        const QSignalBlocker b5(m_sshFileRadio);
        m_sshEnableCheck->setChecked(isSshKey);
        m_sshAddOnOpenCheck->setChecked(isSshKey);
        m_sshRemoveOnCloseCheck->setChecked(isSshKey);
        m_sshAttachmentRadio->setChecked(true);
        m_sshFileRadio->setChecked(false);
        syncSshControls();
        if (m_sshFold && isSshKey) {
            m_sshFold->setChecked(true);
        }
    }

    // Hide duplicate Attachment / External file radio controls inside SSH AGENT when managed by SSH Key panel.
    const bool hideSourceRows = isSshKey && m_sshFileRadio && !m_sshFileRadio->isChecked();
    if (m_sshAttachmentRadio && m_sshAttachmentCombo && m_sshFileRadio && m_sshFileRowHost) {
        m_sshAttachmentRadio->setVisible(!hideSourceRows);
        m_sshAttachmentCombo->setVisible(!hideSourceRows);
        m_sshFileRadio->setVisible(!hideSourceRows);
        m_sshFileRowHost->setVisible(!hideSourceRows);
    }

    if (!isSshKey || !m_sshKeyStatus) {
        return;
    }

    const QString activeAtt = activeSshAttachmentName();
    const bool hasExternalFile =
        m_sshFileRadio && m_sshFileRadio->isChecked() && m_sshFileEdit && !m_sshFileEdit->text().trimmed().isEmpty();
    const bool hasKey = !activeAtt.isEmpty() || hasExternalFile;

    if (m_sshClearKeyBtn) {
        m_sshClearKeyBtn->setEnabled(!activeAtt.isEmpty());
    }
    if (m_sshGenToggle) {
        const QString nextRole = hasKey ? QStringLiteral("subtleAction") : QStringLiteral("primaryAction");
        if (m_sshGenToggle->property("role").toString() != nextRole) {
            m_sshGenToggle->setProperty("role", nextRole);
            if (auto* st = m_sshGenToggle->style()) {
                st->unpolish(m_sshGenToggle);
                st->polish(m_sshGenToggle);
            }
        }
    }

    if (hasExternalFile && activeAtt.isEmpty()) {
        m_sshKeyStatus->setText(tr("Using external key file · %1").arg(m_sshFileEdit->text().trimmed()));
        return;
    }
    if (activeAtt.isEmpty()) {
        m_sshKeyStatus->setText(tr("No private key attached yet — generate a new key, import a file, or paste PEM."));
        return;
    }

    QString status = tr("Private key attached · %1").arg(activeAtt);
    QStringList metaParts;
    if (!m_sshDraft.keyType.isEmpty()) {
        metaParts.append(m_sshDraft.keyType);
    }
    if (!m_sshDraft.keyFingerprint.isEmpty()) {
        const auto& fp = m_sshDraft.keyFingerprint;
        metaParts.append(fp.size() > 22 ? fp.left(18) + QStringLiteral("…") : fp);
    }
    if (!metaParts.isEmpty()) {
        status += QStringLiteral(" (%1)").arg(metaParts.join(QStringLiteral(" · ")));
    }
    if (m_sshDraft.keyEncrypted) {
        const bool hasPass = m_password && !m_password->text().isEmpty();
        status += hasPass ? tr(" · Encrypted (Passphrase set)") : tr(" · Encrypted (enter Passphrase below)");
    }
    m_sshKeyStatus->setText(status);
}
#endif

void EntryEditorWidget::markDirty()
{
    m_dirty = true;
    if (m_errorPlace) {
        setError({}); // Somebody is on it
    }
}
