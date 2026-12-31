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

#include "ModernWindow.h"
#include "Glass.h"
#include "GrowingTextEdit.h"

#include "AttachmentView.h"
#include "AutoTypeQuickDialog.h"
#include "BarService.h"
#include "ClassicBridge.h"
#include "Curtain.h"
#include "EntryBar.h"
#include "EntryControls.h"
#include "EntryEditorWidget.h"
#include "EntryIconButton.h"
#include "FittingLabel.h"
#include "FlowLayout.h"
#include "IconPickerDialog.h"
#include "LargeTypeView.h"
#include "LockButton.h"
#include "MessageBoxes.h"
#include "ModernFrontend.h"
#include "ModernTheme.h"
#include "NotePanel.h"
#include "Padlock.h"
#include "PasswordGeneratorPanel.h"
#include "Popups.h"
#include "QuickUnlockDialog.h"
#include "RemoteSyncState.h"
#include "ScrollBars.h"
#include "ScrollFade.h"
#include "Sheet.h"
#include "SidebarDrag.h"
#include "SidebarSlide.h"
#include "SystemKeyring.h"
#include "SystemKeyringView.h"
#include "TagManagerDialog.h"
#include "TemplateEditorDialog.h"
#include "ToolTips.h"
#include "UpdateView.h"
#ifdef KPXC_FEATURE_NETWORK
#include "SyncView.h"
#endif
#include "WidgetNotice.h"
#include "WindowFrame.h"
#include "WrappingLabel.h"
#include "autotype/AutoType.h"
#include "gui/AccentColors.h"
#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#endif
#include "core/AsyncTask.h"
#include "core/Clock.h"
#include "core/Config.h"
#include "core/CustomData.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/InactivityTimer.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "gui/Application.h"
#include "gui/Clipboard.h"
#include "gui/FileDialog.h"
#include "gui/GuiFrontend.h"
#include "gui/Icons.h"
#include "gui/MessageBox.h"
#include "gui/MessageWidget.h"
#include "gui/SquareSvgWidget.h"
#include "gui/osutils/OSUtils.h"
#include "gui/osutils/ScreenLockListener.h"
#include "keeshare/KeeShare.h"
#include "keeshare/group/EditGroupWidgetKeeShare.h"
#include "keys/ChallengeResponseKey.h"
#include "qrcode/QrCode.h"
#ifdef KPXC_FEATURE_FDOSECRETS
#include "fdosecrets/FdoSecretsPlugin.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#endif
#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/KeeAgentSettings.h"
#include "sshagent/OpenSSHKey.h"
#include "sshagent/SSHAgent.h"
#endif

#include <QAbstractSpinBox>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMetaEnum>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStringDecoder>
#include <QStyle>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTextBoundaryFinder>
#include <QTextEdit>
#include <QTextLayout>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidgetAction>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace
{
    const auto MaskedPlaceholder = QStringLiteral("••••");
    constexpr int SessionBusyRetryMs = 50;

    // Wayland only takes a copy from the window in use, and there may be none when it comes from the bar. wl-copy can
    // do it all the same. The text goes through a pipe, so it is in no list of processes.
    void copyWithoutFocus(const QString& text)
    {
        clipboard()->setText(text);
        if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")) || QGuiApplication::focusWindow()) {
            return;
        }
        QProcess copy;
        copy.setStandardOutputFile(QProcess::nullDevice());
        copy.setStandardErrorFile(QProcess::nullDevice());
        copy.start(QStringLiteral("wl-copy"), {QStringLiteral("--sensitive")});
        if (copy.waitForStarted(1000)) {
            copy.write(text.toUtf8());
            copy.closeWriteChannel();
            copy.waitForFinished(1000);
        }
    }

    constexpr int AutoSaveListPollMs = 10;
    constexpr int AutoSaveListWaitMs = 500;
    constexpr int SortIconRole = Qt::UserRole + 1;
    constexpr const char* EntryUuidMimeType = "application/x-keepassxc-entry-uuid";

    void repolishWidget(QWidget* widget)
    {
        if (!widget || !widget->style()) {
            return;
        }
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    }

    QString firstLineSummary(const QString& text)
    {
        const QString trimmed = text.trimmed();
        const int nl = trimmed.indexOf(QLatin1Char('\n'));
        if (nl < 0) {
            return trimmed;
        }
        return trimmed.left(nl).trimmed();
    }

#ifdef KPXC_FEATURE_SSHAGENT
    // Look up an unprotected standard or template attribute value on EntryDetails::fields
    QString detailFieldText(const VaultSession::EntryDetails& details, const QString& key)
    {
        for (const auto& field : details.fields) {
            if (field.key == key && field.hasValue && !field.protectedValue) {
                return field.value;
            }
        }
        return {};
    }

    // Strip control characters and newlines so untrusted entry text cannot inject OpenSSH config directives
    QString sanitizeSshConfigToken(const QString& raw, bool allowSpaces = false)
    {
        QString cleaned;
        cleaned.reserve(raw.size());
        for (const QChar ch : raw) {
            const ushort code = ch.unicode();
            if (code < 0x20 || code == 0x7f || ch == QLatin1Char('"')) {
                continue;
            }
            if (!allowSpaces && ch.isSpace()) {
                continue;
            }
            cleaned.append(ch);
        }
        return cleaned.trimmed();
    }

    // Derive a safe base filename for exported .pub files and IdentityFile examples
    QString suggestedSshKeyStem(const VaultSession::EntryDetails& details, const QString& attachmentName)
    {
        QString base = QFileInfo(attachmentName).fileName();
        if (base.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive)
            || base.endsWith(QLatin1String(".pem"), Qt::CaseInsensitive)) {
            base.chop(4);
        }
        if (base.isEmpty()) {
            base = detailFieldText(details, EntryAttributes::TitleKey).trimmed().toLower();
            base.replace(QLatin1Char(' '), QLatin1Char('_'));
        }
        base = Tools::cleanFilename(base);
        base.replace(QLatin1Char(' '), QLatin1Char('_'));
        if (base.isEmpty() || base == QLatin1String(".") || base == QLatin1String("..")) {
            return QStringLiteral("id_ssh");
        }
        return base;
    }

    // Build an OpenSSH ~/.ssh/config block referencing the public key stub and active agent socket
    QString buildSshConfigSnippet(const VaultSession::EntryDetails& details,
                                  const QString& stem,
                                  const QString& customSocketPath)
    {
        const QString rawUrl = detailFieldText(details, EntryAttributes::URLKey).trimmed();
        const QUrl url = rawUrl.isEmpty() ? QUrl() : QUrl::fromUserInput(rawUrl);
        const QString urlHost = sanitizeSshConfigToken(url.host());
        // The port of a website address says nothing about SSH, so only use it for ssh://, sftp:// or a bare host:port
        const bool isSshAddress = !rawUrl.contains(QLatin1String("://")) || url.scheme() == QLatin1String("ssh")
                                  || url.scheme() == QLatin1String("sftp");
        const QString safeStem = sanitizeSshConfigToken(stem);
        const QString alias =
            urlHost.isEmpty() ? (safeStem.isEmpty() ? QStringLiteral("ssh-host") : safeStem) : urlHost;

        QString user = sanitizeSshConfigToken(detailFieldText(details, EntryAttributes::UserNameKey));
        if (user.isEmpty()
            && (urlHost.compare(QLatin1String("github.com"), Qt::CaseInsensitive) == 0
                || urlHost.compare(QLatin1String("gitlab.com"), Qt::CaseInsensitive) == 0
                || urlHost.compare(QLatin1String("bitbucket.org"), Qt::CaseInsensitive) == 0)) {
            user = QStringLiteral("git");
        }

        QStringList lines;
        lines << QStringLiteral("Host %1").arg(alias);
        if (!urlHost.isEmpty() && urlHost != alias) {
            lines << QStringLiteral("    HostName %1").arg(urlHost);
        }
        if (isSshAddress && url.port() > 0) {
            lines << QStringLiteral("    Port %1").arg(url.port());
        }
        if (!user.isEmpty()) {
            lines << QStringLiteral("    User %1").arg(user);
        }
        lines << QStringLiteral("    IdentityFile ~/.ssh/%1.pub")
                     .arg(safeStem.isEmpty() ? QStringLiteral("id_ssh") : safeStem);
        lines << QStringLiteral("    IdentitiesOnly yes");
        const QString safeSocket = sanitizeSshConfigToken(customSocketPath, true);
        if (!safeSocket.isEmpty()) {
            lines << QStringLiteral("    IdentityAgent \"%1\"").arg(safeSocket);
        }
        return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
    }
#endif

    QLabel* label(const QString& text, QWidget* parent, const QString& role = {})
    {
        auto* widget = new QLabel(text, parent);
        widget->setTextFormat(Qt::PlainText);
        widget->setWordWrap(true);
        if (!role.isEmpty()) {
            widget->setProperty("role", role);
        }
        return widget;
    }

    WrappingLabel* wrapLabel(const QString& text, QWidget* parent, const QString& role = {})
    {
        auto* widget = new WrappingLabel(text, parent);
        if (!role.isEmpty()) {
            widget->setProperty("role", role);
        }
        return widget;
    }

    // A flat button that shows only an icon. The text appears as a tooltip and for screen readers.
    // An edit removes every custom field that it does not name
    void keepCustomFields(VaultSession::EntryEdit& edit, const VaultSession::EntryDetails& details)
    {
        for (const auto& field : details.fields) {
            if (field.custom && field.existsOnEntry) {
                VaultSession::CustomFieldEdit keep;
                keep.originalKey = field.key;
                keep.key = field.key;
                keep.protect = field.protectedValue;
                edit.customFields.append(keep);
            }
        }
    }

    template <typename Button = QPushButton>
    Button* iconButton(const QString& text, QWidget* parent, const QString& iconName = {})
    {
        auto* button = new Button(parent);
        button->setProperty("role", QStringLiteral("iconAction"));
        button->setFixedSize(30, 30);
        button->setIconSize(QSize(17, 17));
        button->setFocusPolicy(Qt::TabFocus);
        button->setToolTip(ModernTheme::plainToolTip(text));
        button->setAccessibleName(text);
        if (!iconName.isEmpty()) {
            button->setIcon(icons()->icon(iconName));
        }
        return button;
    }

    // The same typeface on every system, taken from the application itself
    void applyInterfaceFont()
    {
        static const auto families = QFontDatabase::applicationFontFamilies(
            QFontDatabase::addApplicationFont(QStringLiteral(":/modern/icons/AdwaitaSans.ttf")));
        if (families.isEmpty()) {
            return;
        }
        auto font = QApplication::font();
        font.setFamilies(families + QStringList{font.family()});
        QApplication::setFont(font);
        Application::setBaseFontSize(10);
    }

    // The time left for a one-time password, drawn as a closing ring
    // How long the one-time password is valid: a circle beside the buttons of the row, as large as their icons
    class CountdownRing final : public QProgressBar
    {
    public:
        explicit CountdownRing(QWidget* parent)
            : QProgressBar(parent)
        {
            setTextVisible(false);
            setFixedSize(30, 30); // Like the buttons
        }

        // The name of the row and the code stand on one line
        void setTexts(QLabel* name, QLabel* code)
        {
            m_name = name;
            m_code = code;
            for (auto* text : {name, code}) {
                text->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            }
        }

        void showEvent(QShowEvent* event) override
        {
            QProgressBar::showEvent(event);
            if (!m_name || !m_code) {
                return;
            }
            m_name->ensurePolished();
            m_code->ensurePolished();
            // From the top of the row to the line
            const int nameAscent = m_name->fontMetrics().ascent();
            const int codeAscent = m_code->fontMetrics().ascent();
            const int line = std::max(6 + nameAscent, codeAscent);
            m_name->setContentsMargins(0, line - nameAscent, 12, 0);
            m_code->setContentsMargins(0, line - codeAscent, 0, 0);
        }

        void paintEvent(QPaintEvent*) override
        {
            constexpr qreal Size = 16;
            const auto c = ModernTheme::colors(QApplication::palette());
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            const auto circle = QRectF((width() - Size) / 2, (height() - Size) / 2, Size, Size).adjusted(1, 1, -1, -1);
            const auto color = value() <= 5 ? c.dangerText : c.accentIcon();
            painter.setPen(QPen(c.cardBorder, 2));
            painter.drawEllipse(circle);
            painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
            painter.drawArc(circle, 90 * 16, qRound(360.0 * 16 * value() / std::max(1, maximum())));
        }

    private:
        QPointer<QLabel> m_name;
        QPointer<QLabel> m_code;
    };

    QFrame* makeDivider(QWidget* parent)
    {
        auto* line = new QFrame(parent);
        line->setObjectName(QStringLiteral("fieldDivider"));
        line->setFrameShape(QFrame::HLine);
        line->setFixedHeight(1);
        return line;
    }

    QString formatTotpForDisplay(const QString& code, bool steam)
    {
        if (!steam && code.size() >= 4 && code.size() % 2 == 0) {
            return code.left(code.size() / 2) + QLatin1Char(' ') + code.mid(code.size() / 2);
        }
        return code;
    }

    QString entryDisplayTitle(const VaultSession::EntryDetails& details)
    {
        for (const auto& field : details.fields) {
            if (field.key == EntryAttributes::TitleKey) {
                if (field.protectedValue) {
                    return field.hasValue ? ModernWindow::tr("Protected") : ModernWindow::tr("Untitled entry");
                }
                return field.value.isEmpty() ? ModernWindow::tr("Untitled entry") : field.value;
            }
        }
        return ModernWindow::tr("Untitled entry");
    }

    QString fieldTypeBadgeText(VaultSession::FieldType type)
    {
        switch (type) {
        case VaultSession::FieldType::Inline:
            return ModernWindow::tr("Inline");
        case VaultSession::FieldType::ProtectedInline:
            return ModernWindow::tr("Protected");
        case VaultSession::FieldType::Multiline:
            return ModernWindow::tr("Multiline");
        case VaultSession::FieldType::ProtectedMultiline:
            return ModernWindow::tr("Protected multiline");
        case VaultSession::FieldType::Url:
            return ModernWindow::tr("URL");
        case VaultSession::FieldType::Date:
            return ModernWindow::tr("Date");
        case VaultSession::FieldType::Divider:
            return ModernWindow::tr("Section divider");
        }
        return ModernWindow::tr("Inline");
    }

    bool fieldHasValue(const VaultSession::EntryDetails& details, const QString& key)
    {
        for (const auto& field : details.fields) {
            if (field.key == key) {
                return field.hasValue;
            }
        }
        return false;
    }

    QTreeWidgetItem* findSidebarTarget(QTreeWidget* tree,
                                       VaultSession::SmartFilter smart,
                                       const QUuid& groupId,
                                       const QString& tag,
                                       const QString& templateId = {})
    {
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            QList<QTreeWidgetItem*> stack{tree->topLevelItem(i)};
            while (!stack.isEmpty()) {
                auto* current = stack.takeLast();
                const auto kind =
                    static_cast<ModernTheme::SidebarKind>(current->data(0, ModernTheme::KindRole).toInt());
                if (kind != ModernTheme::SidebarKind::SectionHeader) {
                    const auto itemSmart =
                        static_cast<VaultSession::SmartFilter>(current->data(0, ModernTheme::SmartFilterRole).toInt());
                    if (smart == VaultSession::SmartFilter::None) {
                        if (kind == ModernTheme::SidebarKind::Group && !groupId.isNull()
                            && current->data(0, Qt::UserRole).toUuid() == groupId) {
                            return current;
                        }
                    } else if (smart == VaultSession::SmartFilter::Tag) {
                        if (kind == ModernTheme::SidebarKind::Tag
                            && current->data(0, ModernTheme::TagNameRole).toString() == tag) {
                            return current;
                        }
                    } else if (smart == VaultSession::SmartFilter::Template) {
                        if (kind == ModernTheme::SidebarKind::Template && !templateId.isEmpty()
                            && current->data(0, ModernTheme::TemplateIdRole).toString() == templateId) {
                            return current;
                        }
                    } else if (itemSmart == smart) {
                        return current;
                    }
                }
                for (int child = 0; child < current->childCount(); ++child) {
                    stack.append(current->child(child));
                }
            }
        }
        return nullptr;
    }

    QListWidgetItem* findEntryItem(QListWidget* list, const QUuid& id)
    {
        if (id.isNull()) {
            return nullptr;
        }
        for (int row = 0; row < list->count(); ++row) {
            auto* item = list->item(row);
            if (item->data(Qt::UserRole).toUuid() == id) {
                return item;
            }
        }
        return nullptr;
    }

    QString entryListSubtitle(const VaultSession::EntryItem& entry)
    {
        if (!entry.username.isEmpty()) {
            return entry.username;
        }
        if (!entry.url.isEmpty()) {
            const QUrl parsed = QUrl::fromUserInput(entry.url);
            return !parsed.host().isEmpty() ? parsed.host() : entry.url;
        }
        if (!entry.templateName.isEmpty()) {
            return entry.templateName;
        }
        return entry.groupName;
    }

    QPixmap tintPixmapMonochrome(const QPixmap& src, const QColor& color)
    {
        if (src.isNull()) {
            return {};
        }
        QPixmap tinted(src.size());
        tinted.setDevicePixelRatio(src.devicePixelRatio());
        tinted.fill(Qt::transparent);
        QPainter painter(&tinted);
        painter.drawPixmap(0, 0, src);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(tinted.rect(), color);
        return tinted;
    }

    QString templateLineIcon(const QString& templateId)
    {
        static const QHash<QString, QString> names = {
            {QStringLiteral("builtin:credit-card"), QStringLiteral("ui-card")},
            {QStringLiteral("builtin:bank-account"), QStringLiteral("ui-bank")},
            {QStringLiteral("builtin:secure-note"), QStringLiteral("ui-note")},
            {QStringLiteral("builtin:wifi"), QStringLiteral("ui-wifi")},
            {QStringLiteral("builtin:identity"), QStringLiteral("ui-identity")},
            {QStringLiteral("builtin:ssh-key"), QStringLiteral("ui-terminal")},
        };
        return names.value(templateId);
    }

    // A standard type keeps the icon of the sidebar when only its fields were changed
    QString lineIconId(const VaultSession::TemplateInfo& type)
    {
        const auto standard = VaultSession::standardTemplate(type.standardId);
        return standard && type.iconUuid.isNull() && type.iconNumber == standard->iconNumber ? type.standardId
                                                                                             : QString();
    }

    // One color per row, so a row is found by its color. The delegate brightens them on dark themes.
    // Names a line of the sidebar in the stored order. Folders have none, their order is part of the vault.
    QString sidebarOrderKey(const QTreeWidgetItem* item)
    {
        switch (static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt())) {
        case ModernTheme::SidebarKind::SectionHeader:
            return QStringLiteral("section:") + item->data(0, ModernTheme::SectionRole).toString();
        case ModernTheme::SidebarKind::Template:
            return QStringLiteral("type:") + item->data(0, ModernTheme::TemplateIdRole).toString();
        case ModernTheme::SidebarKind::Tag:
            return QStringLiteral("tag:") + item->data(0, ModernTheme::TagNameRole).toString();
        case ModernTheme::SidebarKind::SystemKeyring:
            return item->data(0, ModernTheme::KeyringKindRole).toInt() == static_cast<int>(SystemKeyring::Kind::Wifi)
                       ? QStringLiteral("keyring:wifi")
                       : QStringLiteral("keyring:apps");
        case ModernTheme::SidebarKind::SmartFilter:
            switch (static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt())) {
            case VaultSession::SmartFilter::AllItems:
                return QStringLiteral("filter:all");
            case VaultSession::SmartFilter::Favorites:
                return QStringLiteral("filter:favorites");
            case VaultSession::SmartFilter::Logins:
                return QStringLiteral("filter:logins");
            case VaultSession::SmartFilter::WithTotp:
                return QStringLiteral("filter:totp");
            case VaultSession::SmartFilter::Passkeys:
                return QStringLiteral("filter:passkeys");
            case VaultSession::SmartFilter::Weak:
                return QStringLiteral("filter:weak");
            case VaultSession::SmartFilter::Reused:
                return QStringLiteral("filter:reused");
            case VaultSession::SmartFilter::Expired:
                return QStringLiteral("filter:expired");
            case VaultSession::SmartFilter::ExpiringSoon:
                return QStringLiteral("filter:expiring");
            default:
                return {}; // The Recycle Bin stays at the end
            }
        case ModernTheme::SidebarKind::Group:
            break;
        }
        return {};
    }

    QColor sidebarColor(VaultSession::SmartFilter smart)
    {
        switch (smart) {
        case VaultSession::SmartFilter::AllItems:
            return QColor(QStringLiteral("#3b7ddd"));
        case VaultSession::SmartFilter::Favorites:
        case VaultSession::SmartFilter::ExpiringSoon:
            return QColor(QStringLiteral("#d99a1c"));
        case VaultSession::SmartFilter::Logins:
            return QColor(QStringLiteral("#8b5cd6"));
        case VaultSession::SmartFilter::WithTotp:
            return QColor(QStringLiteral("#2f9e5b"));
        case VaultSession::SmartFilter::Passkeys:
            return QColor(QStringLiteral("#d9722b"));
        case VaultSession::SmartFilter::Weak:
        case VaultSession::SmartFilter::Reused:
        case VaultSession::SmartFilter::Expired:
            return QColor(QStringLiteral("#d64f4f"));
        default:
            return {};
        }
    }

    QColor templateColor(const QString& templateId)
    {
        static const QHash<QString, QColor> colors = {
            {QStringLiteral("builtin:credit-card"), QColor(QStringLiteral("#cc4f8f"))},
            {QStringLiteral("builtin:bank-account"), QColor(QStringLiteral("#4b6fd6"))},
            {QStringLiteral("builtin:secure-note"), QColor(QStringLiteral("#c08a1e"))},
            {QStringLiteral("builtin:wifi"), QColor(QStringLiteral("#1f8fc4"))},
            {QStringLiteral("builtin:identity"), QColor(QStringLiteral("#2f9e8f"))},
            {QStringLiteral("builtin:ssh-key"), QColor(QStringLiteral("#6b7785"))},
        };
        return colors.value(templateId);
    }

    // As in the sidebar: a little lighter on dark ground
    QIcon coloredIcon(const QString& name, const QColor& color)
    {
        if (!color.isValid()) {
            return icons()->icon(name);
        }
        return icons()->icon(
            name, true, ModernTheme::colors(QApplication::palette()).dark ? color.lighter(125) : color);
    }

    bool isFolderIcon(int iconNumber)
    {
        return iconNumber == Group::DefaultIconNumber || iconNumber == 49;
    }

    QIcon makeSidebarIcon(const QUuid& iconUuid, const QPixmap& normalPixmap, bool hasOverlayBadge)
    {
        QIcon icon(normalPixmap);
        if (iconUuid.isNull() && !hasOverlayBadge && !normalPixmap.isNull()) {
            const auto colors = ModernTheme::colors(QApplication::palette());
            if (!colors.dark) {
                const auto selectedPixmap = tintPixmapMonochrome(normalPixmap, colors.accentText);
                if (!selectedPixmap.isNull()) {
                    icon.addPixmap(selectedPixmap, QIcon::Selected);
                }
            }
        }
        return icon;
    }

    class EntryDragListWidget final : public QListWidget
    {
    public:
        explicit EntryDragListWidget(QWidget* parent = nullptr)
            : QListWidget(parent)
        {
            setDragEnabled(true);
            setDragDropMode(QAbstractItemView::DragOnly);
            setDefaultDropAction(Qt::MoveAction);
        }

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            QListWidget::paintEvent(event);
            if (!Glass::on()) {
                return;
            }
            if (!m_drop) {
                m_drop = new GlassDrop(this, 10, [this](QPainter* painter, const QModelIndex& index) {
                    QStyleOptionViewItem option;
                    initViewItemOption(&option);
                    option.rect = visualRect(index);
                    option.state.setFlag(QStyle::State_Selected, selectionModel()->isSelected(index));
                    option.state.setFlag(QStyle::State_MouseOver, false);
                    itemDelegateForIndex(index)->paint(painter, option, index);
                });
                viewport()->update();
                return;
            }
            m_drop->paint();
        }

        QStringList mimeTypes() const override
        {
            return {QLatin1String(EntryUuidMimeType)};
        }

        QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override
        {
            if (items.isEmpty()) {
                return nullptr;
            }
            QStringList ids;
            for (const auto* item : items) {
                if (const auto id = item->data(Qt::UserRole).toUuid(); !id.isNull()) {
                    ids << id.toString(QUuid::WithoutBraces);
                }
            }
            if (ids.isEmpty()) {
                return nullptr;
            }
            auto* data = new QMimeData;
            data->setData(QLatin1String(EntryUuidMimeType), ids.join(QLatin1Char(',')).toUtf8());
            return data;
        }

        // A small card with the icon and the name goes along. It lies beside the pointer, so the target can be seen.
        void startDrag(Qt::DropActions) override
        {
            const auto items = selectedItems();
            auto* data = mimeData(items);
            if (!data) {
                return;
            }
            auto* drag = new QDrag(this);
            drag->setMimeData(data);
            const auto picture = card(items);
            drag->setPixmap(picture);
            drag->setHotSpot(QPoint(-14, -10));
            drag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
        }

    private:
        QPixmap card(const QList<QListWidgetItem*>& items) const
        {
            const auto c = ModernTheme::colors(QApplication::palette());
            const auto* first = items.first();
            const auto name = first->data(ModernTheme::TitleRole).toString();
            const auto text = items.size() == 1 ? fontMetrics().elidedText(name, Qt::ElideRight, 200)
                                                : ModernWindow::tr("%n entries", "", static_cast<int>(items.size()));
            constexpr int Height = 34;
            constexpr int Icon = 20;
            const QSize size(12 + Icon + 8 + fontMetrics().horizontalAdvance(text) + 14, Height);
            const qreal ratio = devicePixelRatioF();
            QPixmap picture((QSizeF(size) * ratio).toSize());
            picture.setDevicePixelRatio(ratio);
            picture.fill(Qt::transparent);
            QPainter painter(&picture);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            painter.setPen(QPen(c.accent, 1));
            painter.setBrush(c.cardBg);
            painter.drawRoundedRect(QRectF(QPointF(0, 0), size).adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
            const auto icon = first->data(ModernTheme::IconPixmapRole).value<QPixmap>();
            if (!icon.isNull()) {
                painter.drawPixmap(QRect(12, (Height - Icon) / 2, Icon, Icon), icon);
            }
            painter.setFont(font());
            painter.setPen(c.primaryText);
            painter.drawText(QRect(12 + Icon + 8, 0, size.width(), Height), Qt::AlignVCenter | Qt::AlignLeft, text);
            return picture;
        }

        GlassDrop* m_drop = nullptr;
    };

    enum class SidebarDropTarget
    {
        Group,
        RecycleBin,
        Favorites,
        Tag
    };

    // The button at the lower end of the narrow sidebar, with a line above it as between the sections
    class NarrowFooter final : public QWidget
    {
    public:
        explicit NarrowFooter(QWidget* parent)
            : QWidget(parent)
        {
            setFixedWidth(34); // Over the column of the icons
            auto* column = new QVBoxLayout(this);
            column->setContentsMargins(0, 12, 0, 0);
            column->setSpacing(0);
            column->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
        }

    protected:
        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            ModernTheme::paintNarrowLine(&painter, rect());
        }
    };

    class GroupDropTreeWidget final : public QTreeWidget
    {
    public:
        using DropCallback =
            std::function<void(const QList<QUuid>&, SidebarDropTarget, const QUuid& folder, const QString& tag)>;

        explicit GroupDropTreeWidget(QWidget* parent = nullptr)
            : QTreeWidget(parent)
        {
            setAcceptDrops(true);
            setDragDropMode(QAbstractItemView::DropOnly);
            setDropIndicatorShown(true);
            setAnimated(false); // Qt only slides folders, and leaves out rows meanwhile
            m_edgeTimer.setInterval(16);
            connect(&m_edgeTimer, &QTimer::timeout, this, [this] {
                auto* bar = verticalScrollBar();
                bar->setValue(bar->value() + (m_dragPos.y() < viewport()->height() / 2 ? -5 : 5));
                setTarget(itemAt(m_dragPos));
            });
            m_foldTimer.setTimerType(Qt::PreciseTimer);
            m_foldTimer.setInterval(4);
            connect(&m_foldTimer, &QTimer::timeout, this, [this] { moveFold(); });
            const auto onFolder = [this](const QModelIndex& index, bool open) {
                if (m_byUser && !m_taking) {
                    fold(index, open, true, [this, index](bool wanted) {
                        const QSignalBlocker blocker(this);
                        setExpanded(index, wanted);
                    });
                }
            };
            connect(this, &QTreeView::expanded, this, [onFolder](const QModelIndex& index) { onFolder(index, true); });
            connect(
                this, &QTreeView::collapsed, this, [onFolder](const QModelIndex& index) { onFolder(index, false); });
        }

        void setDropCallback(DropCallback callback)
        {
            m_onDrop = std::move(callback);
        }

        // Slides the rows below this one open or shut. Everything is in its new place at once, and only two pictures
        // of the tree, open and shut, are moved against each other. "done": apply was already called for this state.
        void fold(const QModelIndex& row, bool open, bool done, const std::function<void(bool)>& apply)
        {
            const QPersistentModelIndex header(row);
            const bool again = m_foldTimer.isActive() && m_folding == header;
            const qreal from = again ? m_openness : open ? 0 : 1;
            stopFold();
            if (!isVisible() || !style()->styleHint(QStyle::SH_Widget_Animate, nullptr, this)
                || !viewport()->rect().contains(visualRect(header).center())) {
                if (!done) {
                    apply(open);
                }
                return;
            }
            m_taking = true;
            setProperty(ModernTheme::FoldingProperty, QVariant::fromValue(header));
            if (done) {
                const int now = verticalScrollBar()->value();
                apply(!open);
                doItemsLayout();
                verticalScrollBar()->setValue(m_paintedScroll);
                (open ? m_shut : m_open) = shot(header);
                apply(open);
                doItemsLayout();
                verticalScrollBar()->setValue(now);
            } else {
                (open ? m_shut : m_open) = shot(header);
                apply(open);
                doItemsLayout();
            }
            (open ? m_open : m_shut) = shot(header);
            m_taking = false;
            m_distance = std::min(m_open.end - m_shut.end, viewport()->height() + m_open.scroll - m_open.top);
            if (m_distance <= 0 || m_open.top != m_shut.top) {
                stopFold();
                return;
            }
            m_folding = header;
            m_from = m_openness = from;
            m_to = open ? 1 : 0;
            m_foldClock.start();
            m_foldTimer.start();
            viewport()->update();
        }

        // In the narrow sidebar the lines above the first section stay in place, and the others scroll below them. This
        // is the line between them, null if there is none.
        QRect pinnedLine() const
        {
            if (!isNarrow()) {
                return {};
            }
            int bottom = -1;
            for (int i = 0; i < topLevelItemCount(); ++i) {
                const auto index = model()->index(i, 0);
                if (!isPinned(index)) {
                    break;
                }
                bottom = std::max(bottom, visualRect(index).bottom());
            }
            return bottom < 0 ? QRect() : QRect(0, bottom + 1, viewport()->width(), ModernTheme::NarrowTitleHeight);
        }

        QModelIndex indexAt(const QPoint& point) const override
        {
            const auto line = pinnedLine();
            if (line.isNull() || point.y() < 0 || point.y() > line.bottom()) {
                return QTreeWidget::indexAt(point);
            }
            for (int i = 0; i < topLevelItemCount(); ++i) {
                const auto index = model()->index(i, 0);
                if (!isPinned(index)) {
                    break;
                }
                if (visualRect(index).contains(point)) {
                    return index;
                }
            }
            return {};
        }

        QRect visualRect(const QModelIndex& index) const override
        {
            const auto rect = QTreeWidget::visualRect(index);
            return isPinned(index) && !rect.isEmpty() ? rect.translated(0, verticalOffset()) : rect;
        }

        void scrollTo(const QModelIndex& index, ScrollHint hint = EnsureVisible) override
        {
            if (isPinned(index)) {
                return;
            }
            QTreeWidget::scrollTo(index, hint);
            const int hidden = index.isValid() ? pinnedLine().bottom() + 1 - visualRect(index).top() : 0;
            if (hidden > 0 && isNarrow()) {
                verticalScrollBar()->setValue(verticalScrollBar()->value() - hidden);
            }
        }

    protected:
        void mousePressEvent(QMouseEvent* event) override
        {
            const QScopedValueRollback<bool> byUser(m_byUser, true);
            QTreeWidget::mousePressEvent(event);
        }

        void mouseReleaseEvent(QMouseEvent* event) override
        {
            const QScopedValueRollback<bool> byUser(m_byUser, true);
            QTreeWidget::mouseReleaseEvent(event);
        }

        void mouseDoubleClickEvent(QMouseEvent* event) override
        {
            const QScopedValueRollback<bool> byUser(m_byUser, true);
            QTreeWidget::mouseDoubleClickEvent(event);
        }

        void keyPressEvent(QKeyEvent* event) override
        {
            const QScopedValueRollback<bool> byUser(m_byUser, true);
            QTreeWidget::keyPressEvent(event);
        }

        // The keys step over the titles of the sections, which cannot be chosen
        QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override
        {
            const auto isTitle = [](const QModelIndex& index) {
                return index.isValid()
                       && index.data(ModernTheme::KindRole).toInt()
                              == static_cast<int>(ModernTheme::SidebarKind::SectionHeader);
            };
            const auto wanted = QTreeWidget::moveCursor(action, modifiers);
            // Folders do not open or shut there, so left and right have nothing to do
            if (isNarrow() && (action == MoveLeft || action == MoveRight)) {
                return currentIndex();
            }
            const bool up = action == MoveUp || action == MovePageUp || action == MovePrevious || action == MoveEnd;
            auto index = wanted;
            while (isTitle(index)) {
                index = up ? indexAbove(index) : indexBelow(index);
            }
            return index.isValid() || !wanted.isValid() ? index : currentIndex();
        }

        void scrollContentsBy(int dx, int dy) override
        {
            if (!m_taking) {
                stopFold();
            }
            QTreeWidget::scrollContentsBy(dx, dy);
            if (isNarrow()) {
                viewport()->update(); // Not all of it moves
            }
        }

        void resizeEvent(QResizeEvent* event) override
        {
            stopFold();
            QTreeWidget::resizeEvent(event);
            header()->resizeSection(0, viewport()->width()); // By itself it does not get narrower than 100
        }

        void paintEvent(QPaintEvent* event) override
        {
            if (!m_taking) {
                if (m_foldTimer.isActive() && m_folding.isValid()) {
                    paintFold();
                    return;
                }
                m_paintedScroll = verticalScrollBar()->value();
            }
            const auto line = pinnedLine();
            const QRect scrolling(0, line.bottom() + 1, viewport()->width(), viewport()->height() - line.bottom() - 1);
            if (line.isNull()) {
                QTreeWidget::paintEvent(event);
            } else {
                QPainter painter(viewport());
                painter.setClipRect(scrolling);
                drawTree(&painter, event->region());
                painter.setClipping(false);
                paintPinned(painter);
                ModernTheme::paintNarrowLine(&painter, line);
            }
            const auto target = qScopeGuard([this] { paintTarget(); });
            if (!Glass::on()) {
                return;
            }
            if (!m_drop) {
                m_drop = new GlassDrop(this, 10, [this](QPainter* painter, const QModelIndex& index) {
                    QStyleOptionViewItem option;
                    initViewItemOption(&option);
                    option.rect = visualRect(index);
                    option.state.setFlag(QStyle::State_Selected, selectionModel()->isSelected(index));
                    option.state.setFlag(QStyle::State_MouseOver, false);
                    itemDelegateForIndex(index)->paint(painter, option, index);
                    const auto rect = visualRect(index);
                    drawBranches(painter, QRect(0, rect.top(), rect.left(), rect.height()), index);
                });
                viewport()->update();
                return;
            }
            m_drop->paint(!line.isNull() && m_drop->rests() && !isPinned(currentIndex()) ? scrolling : QRect());
        }

        void drawBranches(QPainter* painter, const QRect& rect, const QModelIndex& index) const override
        {
            if (isNarrow() || !index.model()->hasChildren(index)
                || property(ModernTheme::FoldingProperty).toPersistentModelIndex() == index) {
                return;
            }
            ModernTheme::paintFoldArrow(painter,
                                        folderArrow(rect),
                                        isExpanded(index) ? 90 : 0,
                                        ModernTheme::colors(QApplication::palette()).infoText);
        }

        QStringList mimeTypes() const override
        {
            return {QLatin1String(EntryUuidMimeType)};
        }

        Qt::DropActions supportedDropActions() const override
        {
            return Qt::MoveAction | Qt::CopyAction;
        }

        void dragEnterEvent(QDragEnterEvent* event) override
        {
            if (event->mimeData() && event->mimeData()->hasFormat(QLatin1String(EntryUuidMimeType))) {
                event->acceptProposedAction();
            } else {
                event->ignore();
            }
        }

        void dragMoveEvent(QDragMoveEvent* event) override
        {
            if (!event->mimeData() || !event->mimeData()->hasFormat(QLatin1String(EntryUuidMimeType))) {
                event->ignore();
                return;
            }
            auto* target = itemAt(event->position().toPoint());
            m_dragPos = event->position().toPoint();
            constexpr int Edge = 28;
            const int top = pinnedLine().bottom() + 1;
            if ((m_dragPos.y() >= top && m_dragPos.y() < top + Edge) || m_dragPos.y() > viewport()->height() - Edge) {
                m_edgeTimer.start();
            } else {
                m_edgeTimer.stop();
            }
            setTarget(target);
            if (canDropOnItem(target)) {
                event->acceptProposedAction();
            } else {
                event->ignore();
            }
        }

        void dragLeaveEvent(QDragLeaveEvent* event) override
        {
            m_edgeTimer.stop();
            setTarget(nullptr);
            event->accept();
        }

        void dropEvent(QDropEvent* event) override
        {
            if (!event->mimeData() || !event->mimeData()->hasFormat(QLatin1String(EntryUuidMimeType))) {
                event->ignore();
                return;
            }
            m_edgeTimer.stop();
            setTarget(nullptr);
            auto* target = itemAt(event->position().toPoint());
            if (!canDropOnItem(target)) {
                event->ignore();
                return;
            }
            QList<QUuid> entryIds;
            const auto sent = QString::fromUtf8(event->mimeData()->data(QLatin1String(EntryUuidMimeType)));
            for (const auto& text : sent.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                if (const auto id = QUuid::fromString(text); !id.isNull()) {
                    entryIds << id;
                }
            }
            if (entryIds.isEmpty()) {
                event->ignore();
                return;
            }
            const auto smart =
                static_cast<VaultSession::SmartFilter>(target->data(0, ModernTheme::SmartFilterRole).toInt());
            SidebarDropTarget dropTarget = SidebarDropTarget::Group;
            QUuid targetGroupId;
            QString tag;
            if (kindOf(target) == ModernTheme::SidebarKind::Tag) {
                dropTarget = SidebarDropTarget::Tag;
                tag = target->data(0, ModernTheme::TagNameRole).toString();
            } else if (smart == VaultSession::SmartFilter::RecycleBin) {
                dropTarget = SidebarDropTarget::RecycleBin;
            } else if (smart == VaultSession::SmartFilter::Favorites) {
                dropTarget = SidebarDropTarget::Favorites;
            } else if (isTagsTitle(target)) {
                dropTarget = SidebarDropTarget::Tag; // Which one is asked
            } else {
                targetGroupId = target->data(0, Qt::UserRole).toUuid();
            }
            event->acceptProposedAction();
            if (m_onDrop) {
                QPointer<QTreeWidget> guard(this);
                auto cb = m_onDrop;
                QTimer::singleShot(0, this, [guard, cb, entryIds, dropTarget, targetGroupId, tag]() {
                    if (guard) {
                        cb(entryIds, dropTarget, targetGroupId, tag);
                    }
                });
            }
        }

    private:
        struct Shot
        {
            QPixmap picture;
            int scroll = 0;
            int top = 0; // Below the row that folds, counted from the first row of the tree
            int end = 0; // Of the last row
        };

        Shot shot(const QModelIndex& header)
        {
            if (auto* drop = GlassDrop::of(this)) {
                drop->settle();
            }
            Shot result;
            result.scroll = verticalScrollBar()->value();
            result.top = visualRect(header).bottom() + 1 + result.scroll;
            auto* last = lastVisible(invisibleRootItem());
            result.end = last ? visualItemRect(last).bottom() + 1 + result.scroll : 0;
            const qreal ratio = devicePixelRatioF();
            result.picture = QPixmap((QSizeF(viewport()->size()) * ratio).toSize());
            result.picture.setDevicePixelRatio(ratio);
            result.picture.fill(Qt::transparent);
            viewport()->render(&result.picture, {}, {}, QWidget::DrawChildren);
            return result;
        }

        static QTreeWidgetItem* lastVisible(QTreeWidgetItem* parent)
        {
            for (int i = parent->childCount() - 1; i >= 0; --i) {
                auto* item = parent->child(i);
                if (!item->isHidden()) {
                    auto* inside = item->isExpanded() ? lastVisible(item) : nullptr;
                    return inside ? inside : item;
                }
            }
            return nullptr;
        }

        void moveFold()
        {
            constexpr qreal Duration = 200;
            const qreal done = std::min(1.0, m_foldClock.nsecsElapsed() / 1e6 / Duration);
            m_openness = m_from + (m_to - m_from) * (1 - std::pow(1 - done, 3));
            if (done >= 1 || !m_folding.isValid()) {
                stopFold();
            }
            viewport()->update();
        }

        void stopFold()
        {
            m_foldTimer.stop();
            m_folding = QPersistentModelIndex();
            setProperty(ModernTheme::FoldingProperty, {});
            m_open = m_shut = {};
            viewport()->update();
        }

        void paintFold()
        {
            QPainter painter(viewport());
            const int width = viewport()->width();
            const int height = viewport()->height();
            const qreal ratio = devicePixelRatioF();
            const auto whole = [ratio](qreal y) { return std::round(y * ratio) / ratio; }; // Sharp text on the way
            const qreal scroll = m_shut.scroll + (m_open.scroll - m_shut.scroll) * m_openness;
            const qreal start = whole(m_open.top - scroll);
            const qreal gap = whole(m_distance * m_openness);
            const qreal shut = whole(m_shut.scroll - scroll);
            // Up to the row that folds, the rows that come out from below it, and all the rest
            painter.setClipRect(QRectF(0, 0, width, start));
            painter.drawPixmap(QPointF(0, shut), m_shut.picture);
            painter.setClipRect(QRectF(0, start, width, gap));
            painter.setOpacity(m_openness);
            painter.drawPixmap(QPointF(0, whole(m_open.scroll - scroll) + gap - m_distance), m_open.picture);
            painter.setOpacity(1);
            painter.setClipRect(QRectF(0, start + gap, width, std::max(0.0, height - start - gap)));
            painter.drawPixmap(QPointF(0, shut + gap), m_shut.picture);
            painter.setClipping(false);

            const auto row = visualRect(m_folding);
            const bool section = !m_folding.data(ModernTheme::SectionRole).toString().isEmpty();
            const auto c = ModernTheme::colors(QApplication::palette());
            const bool hovered = section && row.contains(viewport()->mapFromGlobal(QCursor::pos()));
            const auto center = section ? static_cast<SidebarDelegate*>(itemDelegate())->sectionArrow(row, m_folding)
                                        : folderArrow(QRect(0, row.top(), row.left(), row.height()));
            ModernTheme::paintFoldArrow(&painter,
                                        center + QPointF(0, verticalScrollBar()->value() - scroll),
                                        90 * m_openness,
                                        hovered ? c.primaryText : c.infoText);
        }

        QPointF folderArrow(const QRect& rect) const
        {
            return {rect.right() - indentation() / 2.0 + 3, rect.center().y() + 0.5};
        }

        QTimer m_foldTimer;
        QElapsedTimer m_foldClock;
        QPersistentModelIndex m_folding;
        Shot m_open;
        Shot m_shut;
        int m_distance = 0;
        int m_paintedScroll = 0;
        qreal m_from = 0;
        qreal m_to = 0;
        qreal m_openness = 0;
        bool m_byUser = false;
        bool m_taking = false;

        bool isNarrow() const
        {
            return property(ModernTheme::NarrowProperty).toBool();
        }

        // All Items and Favorites, up to the first section
        bool isPinned(const QModelIndex& index) const
        {
            if (!isNarrow() || !index.isValid() || index.parent().isValid()) {
                return false;
            }
            for (int i = 0; i <= index.row(); ++i) {
                if (!topLevelItem(i)->data(0, ModernTheme::SectionRole).toString().isEmpty()) {
                    return false;
                }
            }
            return true;
        }

        void paintPinned(QPainter& painter) const
        {
            const auto pointed =
                viewport()->underMouse() ? indexAt(viewport()->mapFromGlobal(QCursor::pos())) : QModelIndex();
            for (int i = 0; i < topLevelItemCount(); ++i) {
                const auto index = model()->index(i, 0);
                if (!isPinned(index)) {
                    break;
                }
                QStyleOptionViewItem option;
                initViewItemOption(&option);
                option.rect = visualRect(index);
                option.state.setFlag(QStyle::State_Selected, selectionModel()->isSelected(index));
                option.state.setFlag(QStyle::State_MouseOver, index == pointed);
                itemDelegateForIndex(index)->paint(&painter, option, index);
            }
        }

        // In the narrow sidebar one icon stands for all tags
        bool isTagsTitle(const QTreeWidgetItem* item) const
        {
            return isNarrow() && item->data(0, ModernTheme::SectionRole).toString() == QLatin1String("tags");
        }

        static ModernTheme::SidebarKind kindOf(const QTreeWidgetItem* item)
        {
            return static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt());
        }

        // A frame around the line that would take the entry
        void setTarget(QTreeWidgetItem* item)
        {
            const QPersistentModelIndex target(canDropOnItem(item) ? indexFromItem(item) : QModelIndex());
            if (target != m_target) {
                m_target = target;
                viewport()->update();
            }
        }

        void paintTarget()
        {
            if (!m_target.isValid()) {
                return;
            }
            const auto c = ModernTheme::colors(QApplication::palette());
            auto fill = c.accent;
            fill.setAlphaF(0.18f);
            auto row = visualRect(m_target);
            if (isTagsTitle(itemFromIndex(m_target))) {
                row = ModernTheme::narrowTitleIcon(row);
            }
            QPainter painter(viewport());
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(c.accent, 1.5));
            painter.setBrush(fill);
            painter.drawRoundedRect(
                QRectF(0, row.top(), viewport()->width(), row.height()).adjusted(1, 2, -1, -2), 8, 8);
        }

        bool canDropOnItem(const QTreeWidgetItem* item) const
        {
            if (!item) {
                return false;
            }
            const auto kind = kindOf(item);
            if (kind == ModernTheme::SidebarKind::Tag || isTagsTitle(item)) {
                return true;
            }
            if (kind == ModernTheme::SidebarKind::Group) {
                return !item->data(0, ModernTheme::RecycledRole).toBool()
                       && !item->data(0, Qt::UserRole).toUuid().isNull();
            }
            if (kind == ModernTheme::SidebarKind::SmartFilter) {
                const auto smart =
                    static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt());
                return smart == VaultSession::SmartFilter::RecycleBin || smart == VaultSession::SmartFilter::Favorites;
            }
            return false;
        }

        DropCallback m_onDrop;
        QPersistentModelIndex m_target;
        QTimer m_edgeTimer;
        QPoint m_dragPos;
        GlassDrop* m_drop = nullptr;
    };

    constexpr int SidebarMinimum = 190;
    constexpr int SidebarNarrow = 54; // The icons with the same room at both sides

    QString firstLetter(const QString& name)
    {
        const auto text = name.trimmed();
        const int length = static_cast<int>(QTextBoundaryFinder(QTextBoundaryFinder::Grapheme, text).toNextBoundary());
        return length > 0 ? text.left(length).toUpper() : QString();
    }

    // The foldable parts of the sidebar
    const QString TypesSection = QStringLiteral("types");
    const QString FoldersSection = QStringLiteral("folders");
    const QString TagsSection = QStringLiteral("tags");
    const QString HealthSection = QStringLiteral("health");
    const QString SystemKeyringSection = QStringLiteral("system-keyring");

    const QColor TagColor(0x0e, 0x9a, 0xa7);
    const QString OwnTagsKey = QStringLiteral("KPXC_OWN_TAGS");
    const QString SidebarOrderKey = QStringLiteral("KPXC_SIDEBAR_ORDER");
    const QString TagIconPrefix = QStringLiteral("KPXC_TAG_ICON_");
} // namespace

ModernWindow::ModernWindow(bool allowScreenCapture)
    : m_allowScreenCapture(allowScreenCapture)
{
    m_session = createSession();
    registerModernFrontend();
    MessageBox::setExecutor(&MessageBoxes::exec);
    if (kpxcApp) {
        kpxcApp->setActiveGuiInterface(QStringLiteral("modern"));
    }
    if (config()->get(Config::GUI_ApplicationTheme).toString() == QLatin1String("classic")) {
        // That one is for the classic interface only
        config()->set(Config::GUI_ApplicationTheme, QStringLiteral("auto"));
        if (kpxcApp) {
            kpxcApp->applyTheme();
        }
    }
    setWindowTitle(tr("KeeWarden"));
    setWindowIcon(icons()->applicationIcon());
    resize(1140, 720);
    applyInterfaceFont();

    Glass::setWanted(config()->get(Config::GUI_ModernLook).toString() == QLatin1String("glass"));
    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("modernBody"));
    auto* layout = new QVBoxLayout(m_body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Controls that are reached through the main menu
    m_menuControls = new QWidget(m_body);
    m_menuControls->setObjectName(QStringLiteral("menuControls"));
    m_menuControls->hide();

    WindowFrame::install(this);
    // Has to be known before the window opens, and the look can be changed later
    setAttribute(Qt::WA_TranslucentBackground, Glass::available());
    m_body->installEventFilter(this);
    WindowFrame::installDragArea(this, 60);

    m_fileLabel = new FittingLabel(tr("KeeWarden"), m_body);
    m_fileLabel->setObjectName(QStringLiteral("vaultNameLabel"));
    m_fileLabel->setTextFormat(Qt::PlainText);
    m_fileLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_vaultMenuButton = new QPushButton(tr("Vault"), m_menuControls);
    m_vaultMenuButton->setObjectName(QStringLiteral("vaultMenuButton"));
    m_vaultMenuButton->setProperty("role", QStringLiteral("subtleAction"));
    m_vaultMenuButton->setProperty("hasMenu", true);
    ModernTheme::setCompactView(config()->get(Config::GUI_ModernCompactView).toBool());
    ModernTheme::setStripedRows(config()->get(Config::GUI_ModernStripedRows).toBool());
    ModernTheme::installMenuPolish();
    ToolTips::install();
    ScrollBars::install();
    Popups::install();
    WindowFrame::installOnDialogs();
    buildVaultMenu();
    m_vaultMenuButton->setMenu(m_vaultMenu);

    m_syncButton = new QPushButton(tr("Sync"), m_body);
    m_syncButton->setObjectName(QStringLiteral("syncButton"));
    m_syncButton->setProperty("role", QStringLiteral("subtleAction"));
    m_syncButton->setProperty("hasMenu", true);
    m_syncButton->setProperty("syncState", QStringLiteral("none"));
    buildSyncMenu();
    m_syncButton->setMenu(m_syncMenu);

    m_generatorButton = new QPushButton(tr("Generator"), m_menuControls);
    m_generatorButton->setObjectName(QStringLiteral("generatorButton"));
    m_generatorButton->setProperty("role", QStringLiteral("subtleAction"));

    m_themeMenuButton = new QPushButton(tr("Theme"), m_menuControls);
    m_themeMenuButton->setObjectName(QStringLiteral("themeButton"));
    m_themeMenuButton->setProperty("role", QStringLiteral("subtleAction"));
    m_themeMenuButton->setProperty("hasMenu", true);
    buildThemeMenu();
    m_themeMenuButton->setMenu(m_themeMenu);

    m_settingsButton = new QPushButton(tr("Settings"), m_menuControls);
    m_settingsButton->setObjectName(QStringLiteral("settingsButton"));
    m_settingsButton->setProperty("role", QStringLiteral("subtleAction"));

    m_saveButton = iconButton(tr("Save changes (Ctrl+S)"), m_body);
    m_saveButton->setObjectName(QStringLiteral("saveButton"));

    m_lockButton = iconButton<LockButton>(tr("Lock vault (Ctrl+L)"), m_body);
    m_lockButton->setObjectName(QStringLiteral("lockButton"));
    m_lockButton->setFocusPolicy(Qt::NoFocus); // The space key must never lock by accident. Ctrl+L does it.

    buildMainMenu();
#ifdef KPXC_FEATURE_NETWORK
    createVaultSync();
#endif

    m_syncBanner = new QFrame(m_body);
    m_syncBanner->setObjectName(QStringLiteral("syncStatusBanner"));
    m_syncBanner->setProperty("bannerState", QStringLiteral("syncing"));
    m_syncBanner->setAutoFillBackground(false);
    auto* bannerShadow = new QGraphicsDropShadowEffect(m_syncBanner);
    bannerShadow->setBlurRadius(18);
    bannerShadow->setOffset(0, 4);
    bannerShadow->setColor(QColor(0, 0, 0, 85));
    m_syncBanner->setGraphicsEffect(bannerShadow);
    auto* bannerLayout = new QHBoxLayout(m_syncBanner);
    bannerLayout->setContentsMargins(14, 8, 12, 8);
    bannerLayout->setSpacing(10);

    m_syncBannerTitle = new QLabel(m_syncBanner);
    m_syncBannerTitle->setObjectName(QStringLiteral("syncBannerTitle"));
    m_syncBannerTitle->setTextFormat(Qt::PlainText);

    m_syncBannerDetail = new QLabel(m_syncBanner);
    m_syncBannerDetail->setObjectName(QStringLiteral("syncBannerDetail"));
    m_syncBannerDetail->setTextFormat(Qt::PlainText);
    m_syncBannerDetail->setWordWrap(true);

    m_syncBannerProgress = new QProgressBar(m_syncBanner);
    m_syncBannerProgress->setObjectName(QStringLiteral("syncBannerProgress"));
    m_syncBannerProgress->setRange(0, 0);
    m_syncBannerProgress->setTextVisible(false);
    m_syncBannerProgress->setFixedSize(120, 6);

    m_syncBannerDetailsButton = new QPushButton(tr("Details…"), m_syncBanner);
    m_syncBannerDetailsButton->setObjectName(QStringLiteral("syncBannerDetailsButton"));

    m_syncBannerRetryButton = new QPushButton(tr("Retry"), m_syncBanner);
    m_syncBannerRetryButton->setObjectName(QStringLiteral("syncBannerRetryButton"));

    m_syncBannerDismissButton = new QPushButton(tr("Dismiss"), m_syncBanner);
    m_syncBannerDismissButton->setObjectName(QStringLiteral("syncBannerDismissButton"));

    bannerLayout->addWidget(m_syncBannerTitle);
    bannerLayout->addWidget(m_syncBannerDetail, 1);
    bannerLayout->addWidget(m_syncBannerProgress);
    bannerLayout->addWidget(m_syncBannerDetailsButton);
    bannerLayout->addWidget(m_syncBannerRetryButton);
    bannerLayout->addWidget(m_syncBannerDismissButton);
    m_syncBanner->setVisible(false);
    m_syncBanner->installEventFilter(this);

    m_pages = new QStackedWidget(m_body);
    m_pages->addWidget(createUnlockPage());
    m_pages->addWidget(createVaultPage());
    layout->addWidget(m_pages, 1);
    setCentralWidget(m_body);

    m_totpTimer.setInterval(250);
    connect(&m_totpTimer, &QTimer::timeout, this, &ModernWindow::updateLiveTotp);

    m_syncAgeTimer.setInterval(30000);
    connect(&m_syncAgeTimer, &QTimer::timeout, this, &ModernWindow::updateSyncUi);

    m_syncBannerTimer.setSingleShot(true);
    connect(&m_syncBannerTimer, &QTimer::timeout, this, &ModernWindow::hideSyncBanner);

    connect(m_syncBannerDetailsButton, &QPushButton::clicked, this, &ModernWindow::showSyncErrorDetails);
    connect(m_syncBannerRetryButton, &QPushButton::clicked, this, [this] {
        if (!m_lastSyncErrorProfile.isEmpty()) {
            const QString profile = m_lastSyncErrorProfile;
            syncWithRemote(profile);
        }
    });
    connect(m_syncBannerDismissButton, &QPushButton::clicked, this, [this] {
        if (m_syncBanner && m_syncBanner->property("bannerState").toString() == QLatin1String("error")) {
            m_lastSyncError.clear();
        }
        hideSyncBanner();
        updateSyncUi();
    });

    connect(m_generatorButton, &QPushButton::clicked, this, &ModernWindow::openGeneratorDialog);
    connect(m_settingsButton, &QPushButton::clicked, this, &ModernWindow::openApplicationSettings);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma), this),
            &QShortcut::activated,
            this,
            &ModernWindow::openApplicationSettings);
    connect(new QShortcut(QKeySequence::Open, this), &QShortcut::activated, this, &ModernWindow::chooseDatabase);
    connect(m_lockButton, &QPushButton::clicked, this, &ModernWindow::lock);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_L), this), &QShortcut::activated, this, &ModernWindow::lock);
    connect(m_saveButton, &QPushButton::clicked, this, &ModernWindow::save);
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, &ModernWindow::save);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), this),
            &QShortcut::activated,
            this,
            &ModernWindow::triggerQuickSync);
    connect(config(), &Config::changed, this, [this](Config::ConfigKey key) {
        if (key == Config::GUI_SystemKeyring && m_session->isUnlocked()) {
            m_systemKeyring->reload();
        }
        if (key == Config::Security_LockDatabaseOnSwitch
            && config()->get(Config::Security_LockDatabaseOnSwitch).toBool()) {
            lockOpenVaults(true);
        }
    });
    connect(kpxcApp, &Application::openFile, this, [this](const QString& path) { openDatabase(path); });
    connect(kpxcApp, &Application::lockRequested, this, &ModernWindow::lock);
    connect(kpxcApp, &Application::anotherInstanceStarted, this, &ModernWindow::bringToFront);
    connect(kpxcApp, &Application::applicationActivated, this, &ModernWindow::bringToFront);
    connect(kpxcApp, &Application::quitSignalReceived, this, &ModernWindow::quitApplication);

    GuiFrontendHost::Callbacks hostCallbacks;
    hostCallbacks.window = [this]() -> QWidget* { return this; };
    hostCallbacks.isMinimized = [this]() { return QMainWindow::isMinimized(); };
    hostCallbacks.isHidden = [this]() { return QMainWindow::isHidden(); };
    hostCallbacks.isMinimizedToSystemTray = [this]() { return m_minimizedToSystemTray; };
    hostCallbacks.bringToFront = [this]() { bringToFront(); };
    hostCallbacks.minimizeOrHide = [this]() { minimizeOrHide(); };
    hostCallbacks.showMinimized = [this]() { showMinimized(); };
    hostCallbacks.hideWindow = [this]() { hideWindow(); };
    hostCallbacks.lowerWindow = [this]() { lower(); };
    hostCallbacks.closeModalWindow = []() {
        if (qApp->modalWindow()) {
            qApp->modalWindow()->close();
        }
    };
    hostCallbacks.isDatabaseOpened = [this]() { return m_session->isUnlocked(); };
    hostCallbacks.activeDatabase = [this]() { return m_session->legacyDatabase(); };
    hostCallbacks.openDatabases = [this]() { return unlockedDatabases(); };
    hostCallbacks.lockDatabase = [this]() { lock(); };
    hostCallbacks.notifyDatabaseMutated = [this]() { scheduleExternalMutationRefresh(); };
    hostCallbacks.createAutoTypeDialog =
        [this](const QList<QPair<Entry*, QString>>& matches,
               const QList<QSharedPointer<Database>>& dbs,
               const QPair<Entry*, QString>& lastMatch,
               const QString& windowTitle,
               const QString& search,
               std::function<void(const QPair<Entry*, QString>&, bool)> onMatchActivated) -> QDialog* {
        auto* dialog = new AutoTypeQuickDialog();
        connect(this, &ModernWindow::vaultLocking, dialog, &AutoTypeQuickDialog::abortOnLock);
        dialog->setMatches(matches, dbs, lastMatch, windowTitle, search, std::move(onMatchActivated));
        return dialog;
    };

    m_frontendHost = new GuiFrontendHost(std::move(hostCallbacks), this);
    GuiFrontendHost::setActiveHost(m_frontendHost);

    m_externalMutationTimer.setSingleShot(true);
    m_externalMutationTimer.setInterval(100);
    connect(&m_externalMutationTimer, &QTimer::timeout, this, &ModernWindow::handleExternalDatabaseMutation);

    m_searchDebounceTimer.setSingleShot(true);
    m_searchDebounceTimer.setInterval(60);
    connect(&m_searchDebounceTimer, &QTimer::timeout, this, [this] { updateEntries({}, false); });

    m_clearSearchTimer.setObjectName(QStringLiteral("clearSearchTimer"));
    m_clearSearchTimer.setParent(this);
    m_clearSearchTimer.setSingleShot(true);
    connect(&m_clearSearchTimer, &QTimer::timeout, this, [this] { m_search->clear(); });

    m_entryBatchTimer.setSingleShot(true);
    m_entryBatchTimer.setInterval(0);
    connect(&m_entryBatchTimer, &QTimer::timeout, this, &ModernWindow::populateNextEntryBatch);

    m_detailRetryTimer.setSingleShot(true);
    m_detailRetryTimer.setInterval(SessionBusyRetryMs);
    connect(&m_detailRetryTimer, &QTimer::timeout, this, &ModernWindow::updateDetail);
    m_heldKeyTimer.setSingleShot(true);
    m_heldKeyTimer.setInterval(150);
    connect(&m_heldKeyTimer, &QTimer::timeout, this, &ModernWindow::showAfterHeldKey);

    m_entriesBusyTimer.setSingleShot(true);
    m_entriesBusyTimer.setInterval(120);
    connect(&m_entriesBusyTimer, &QTimer::timeout, this, [this] {
        if (m_entriesCountLabel && m_session->isUnlocked()) {
            m_entriesCountLabel->setText(tr("Updating…"));
        }
    });

    static bool s_keeShareInitialized = false;
    if (!s_keeShareInitialized) {
        KeeShare::init(qApp);
        s_keeShareInitialized = true;
    }
    connect(KeeShare::instance(),
            &KeeShare::sharingMessage,
            this,
            [this](const QString& message, MessageWidget::MessageType) { statusBar()->showMessage(message, 6000); });
    connect(KeeShare::instance(), &KeeShare::activeChanged, this, [this] {
        if (m_session->isUnlocked() && !m_session->isBusy() && !m_editor) {
            refreshGroups(m_currentGroupId);
        }
    });

#ifdef KPXC_FEATURE_BROWSER
    browserService()->connectFrontendHost(m_frontendHost);
    connect(browserService(), &BrowserService::requestUnlock, this, &ModernWindow::performBrowserUnlock);
    connect(browserService(), &BrowserService::requestOpenEntry, this, &ModernWindow::performBrowserOpenEntry);
#endif

#ifdef KPXC_FEATURE_SSHAGENT
    connect(sshAgent(), &SSHAgent::error, this, [this](const QString& message) {
        statusBar()->showMessage(message, 6000);
    });
    connect(sshAgent(), &SSHAgent::enabledChanged, this, [this](bool enabled) {
        if (m_clearSshAgentAction) {
            m_clearSshAgentAction->setVisible(enabled);
            m_clearSshAgentAction->setEnabled(enabled);
        }
        if (enabled && m_session->isUnlocked()) {
            if (auto db = m_session->legacyDatabase()) {
                sshAgent()->databaseUnlocked(db);
            }
        }
        if (m_session->isUnlocked() && !m_editor && !m_detailShowingMulti && !m_currentEntryId.isNull()) {
            updateDetail();
        }
    });
#ifndef Q_OS_WIN
    if (sshAgent()->isEnabled() && sshAgent()->useManagedAgent()) {
        sshAgent()->ensureManagedAgentRunning();
    }
#endif
#endif

    connect(autoType(), &AutoType::globalAutoTypeTriggered, this, &ModernWindow::performGlobalAutoType);
    connect(autoType(), &AutoType::autotypeFinished, this, [this] {
        if (std::exchange(m_relockAfterAutoType, false) && config()->get(Config::Security_RelockAutoType).toBool()
            && m_session->isUnlocked() && !m_session->isBusy()) {
            lock();
        }
    });
    registerGlobalAutoTypeShortcut();

    connect(qApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow* window) {
        if (!osUtils->setPreventScreenCapture(window, !m_allowScreenCapture) && !m_allowScreenCapture) {
            statusBar()->showMessage(tr("Failed to block screen capture."));
        }
    });

    auto* screenLock = new ScreenLockListener(this);
    connect(screenLock, &ScreenLockListener::screenLocked, this, [this] {
        if (config()->get(Config::Security_LockDatabaseScreenLock).toBool()) {
            lock();
        }
    });
    m_inactivityTimer = new InactivityTimer(this);
    connect(m_inactivityTimer, &InactivityTimer::inactivityDetected, this, &ModernWindow::lock);
    if (config()->get(Config::Security_LockDatabaseIdle).toBool()) {
        m_inactivityTimer->activate(config()->get(Config::Security_LockDatabaseIdleSeconds).toInt() * 1000);
    }

    connect(YubiKey::instance(),
            &YubiKey::detectComplete,
            this,
            &ModernWindow::onHardwareKeysDetected,
            Qt::QueuedConnection);
    connect(
        YubiKey::instance(),
        &YubiKey::userInteractionRequest,
        this,
        [this] {
            if (m_status && m_pages && m_pages->currentIndex() == 0) {
                m_showingTouchPrompt = true;
                setUnlockStatus(tr("Touch your hardware key to continue…"), false);
            }
            if (m_quickUnlockDialog && m_quickUnlockDialog->isVisible()) {
                m_showingTouchPrompt = true;
                m_quickUnlockDialog->setStatus(tr("Touch your hardware key to continue…"), false);
            }
        },
        Qt::QueuedConnection);
    connect(
        YubiKey::instance(),
        &YubiKey::challengeCompleted,
        this,
        [this] {
            if (m_showingTouchPrompt) {
                m_showingTouchPrompt = false;
                const QString msg = m_unlocking ? tr("Unlocking database…") : QString();
                if (m_status) {
                    setUnlockStatus(msg, false);
                }
                if (m_quickUnlockDialog && m_quickUnlockDialog->isVisible()) {
                    m_quickUnlockDialog->setStatus(msg, false);
                }
            }
        },
        Qt::QueuedConnection);

#ifdef KPXC_FEATURE_FDOSECRETS
    initFdoSecretsBridge();
#endif

    buildToast();
    applyThemeStyles();
    updateThemeMenu();
    refreshRecentDatabases();
    updateSession(false);
    connect(osUtils, &OSUtilsBase::statusbarThemeChanged, this, &ModernWindow::updateTrayIcon);
    m_barService = new BarService({[this](const QString& query) { return listForBar(query); },
                                   [this](const QUuid& id, const QString& what) { return copyFromBar(id, what); },
                                   [this] { return generateFromBar(); },
                                   [this](const QUuid& id) { openEntryFromBar(id); },
                                   [this] { unlockFromBar(); },
                                   [this] {
                                       if (!unlockedDatabases().isEmpty()) {
                                           lock();
                                       }
                                   }},
                                  this);
    updateTrayIcon();
    const auto savedGeometry = config()->get(Config::GUI_MainWindowGeometry).toByteArray();
    if (!savedGeometry.isEmpty()) {
        restoreGeometry(savedGeometry);
        // Only for as long as it is wanted, not at the next start
        setWindowState(windowState() & ~Qt::WindowFullScreen);
    }
}

ModernWindow::~ModernWindow()
{
    closeQuickUnlockDialog();
#ifdef KPXC_FEATURE_BROWSER
    if (m_frontendHost) {
        browserService()->connectFrontendHost(nullptr);
    }
#endif
#ifdef KPXC_FEATURE_FDOSECRETS
    if (m_fdoSecretsPlugin) {
        delete m_fdoSecretsPlugin.data();
        m_fdoSecretsPlugin.clear();
    }
#endif
}

void ModernWindow::buildVaultMenu()
{
    m_vaultMenu = new QMenu(m_vaultMenuButton);
    m_vaultMenu->setObjectName(QStringLiteral("vaultMenu"));

    m_openAction = m_vaultMenu->addAction(tr("Open database…"), this, &ModernWindow::chooseDatabase);
    m_openAction->setObjectName(QStringLiteral("actionOpenDatabase"));
    m_recentMenu = m_vaultMenu->addMenu(icons()->icon(QStringLiteral("document-open-recent")), tr("Recent Databases"));
    m_recentMenu->setObjectName(QStringLiteral("recentDatabasesMenu"));
    connect(m_recentMenu, &QMenu::aboutToShow, this, &ModernWindow::rebuildRecentDatabasesMenu);
    m_newDatabaseAction = m_vaultMenu->addAction(tr("New database…"), this, &ModernWindow::createNewDatabase);
    m_newDatabaseAction->setObjectName(QStringLiteral("actionNewDatabase"));
    m_importAction = m_vaultMenu->addAction(tr("Import…"), this, &ModernWindow::importDatabase);
    m_importAction->setObjectName(QStringLiteral("actionImportDatabase"));
#ifdef KPXC_FEATURE_BROWSER
    m_importPasskeyAction = m_vaultMenu->addAction(tr("Import Passkey…"), this, [this] { importPasskeyInteractive(); });
    m_importPasskeyAction->setObjectName(QStringLiteral("actionImportPasskey"));
#endif

    m_vaultMenu->addSeparator();
    m_saveAsAction = m_vaultMenu->addAction(tr("Save database as…"), this, &ModernWindow::saveAs);
    m_saveAsAction->setObjectName(QStringLiteral("actionSaveDatabaseAs"));
    m_saveBackupAction = m_vaultMenu->addAction(tr("Save Database Backup…"), this, &ModernWindow::saveBackup);
    m_saveBackupAction->setObjectName(QStringLiteral("actionSaveBackup"));
    m_dbSettingsAction = m_vaultMenu->addAction(tr("Database Settings…"), this, [this] { openDatabaseSettings(0, 0); });
    m_dbSettingsAction->setObjectName(QStringLiteral("actionDatabaseSettings"));
    m_changeKeyAction = m_vaultMenu->addAction(tr("Change Master Key…"), this, [this] { openDatabaseSettings(1, 0); });
    m_changeKeyAction->setObjectName(QStringLiteral("actionChangeMasterKey"));
    m_reportsAction = m_vaultMenu->addAction(tr("Database Reports…"), this, &ModernWindow::openDatabaseReports);
    m_reportsAction->setObjectName(QStringLiteral("actionDatabaseReports"));
    m_manageTemplatesAction = m_vaultMenu->addAction(tr("Types…"), this, &ModernWindow::openTemplateManager);
    m_manageTemplatesAction->setObjectName(QStringLiteral("actionVaultManageTemplates"));
    m_manageTagsAction = m_vaultMenu->addAction(tr("Tags…"), this, &ModernWindow::openTagManager);
    m_manageTagsAction->setObjectName(QStringLiteral("actionVaultManageTags"));
    m_quickAutoTypeAction = m_vaultMenu->addAction(tr("Quick Auto-Type…"), this, [this] { performGlobalAutoType({}); });
    m_quickAutoTypeAction->setObjectName(QStringLiteral("actionQuickAutoType"));
    m_quickAutoTypeAction->setVisible(autoType()->isAvailable());

    m_exportMenu = m_vaultMenu->addMenu(tr("Export"));
    auto* exportCsvAction = m_exportMenu->addAction(tr("CSV file…"), this, &ModernWindow::exportCsv);
    exportCsvAction->setObjectName(QStringLiteral("actionExportCsv"));
    auto* exportHtmlAction = m_exportMenu->addAction(tr("HTML file…"), this, &ModernWindow::exportHtml);
    exportHtmlAction->setObjectName(QStringLiteral("actionExportHtml"));
    auto* exportXmlAction = m_exportMenu->addAction(tr("XML file…"), this, &ModernWindow::exportXml);
    exportXmlAction->setObjectName(QStringLiteral("actionExportXml"));

#ifdef KPXC_FEATURE_SSHAGENT
    m_vaultMenu->addSeparator();
    m_clearSshAgentAction = m_vaultMenu->addAction(
        icons()->icon(QStringLiteral("utilities-terminal")), tr("Clear SSH Agent"), this, &ModernWindow::clearSshAgent);
    m_clearSshAgentAction->setObjectName(QStringLiteral("actionClearSSHAgent"));
    m_clearSshAgentAction->setVisible(sshAgent()->isEnabled());
    m_clearSshAgentAction->setEnabled(sshAgent()->isEnabled());
#endif

    m_vaultMenu->addSeparator();
    m_aboutAction = m_vaultMenu->addAction(tr("About KeeWarden…"), this, &ModernWindow::openAboutDialog);
    m_aboutAction->setObjectName(QStringLiteral("actionAbout"));
    m_updateAction = m_vaultMenu->addAction(tr("Check for Updates…"), this, &ModernWindow::openUpdateDialog);
    m_updateAction->setObjectName(QStringLiteral("actionCheckForUpdates"));
    m_vaultMenu->addSeparator();
    m_quitAction = m_vaultMenu->addAction(
        icons()->icon(QStringLiteral("application-exit")), tr("Quit completely"), this, &ModernWindow::quitApplication);
    m_quitAction->setObjectName(QStringLiteral("actionQuit"));
    m_quitAction->setShortcut(QKeySequence::Quit);
    m_quitAction->setShortcutContext(Qt::WindowShortcut);
    // The shortcut would only make the menu wider than what it hangs from
    m_quitAction->setShortcutVisibleInContextMenu(false);
    addAction(m_quitAction);
}

void ModernWindow::buildMainMenu()
{
    m_vaultMenu->removeAction(m_aboutAction);
    m_vaultMenu->removeAction(m_updateAction);
    m_vaultMenu->removeAction(m_quitAction);

    m_mainMenu = new QMenu(m_body);
    m_mainMenu->setObjectName(QStringLiteral("mainMenu"));
    m_generatorAction = m_mainMenu->addAction(tr("Password generator"), m_generatorButton, &QPushButton::click);
    m_mainMenu->addSeparator();
    m_vaultMenu->setTitle(tr("Vault"));
    m_mainMenu->addMenu(m_vaultMenu);
    m_syncMenu->setTitle(tr("Sync"));
    m_mainMenu->addMenu(m_syncMenu);
#ifdef KPXC_FEATURE_NETWORK
    m_deviceSyncAction = m_mainMenu->addAction(tr("Sync with Devices…"), this, &ModernWindow::openSyncDialog);
    m_deviceSyncAction->setObjectName(QStringLiteral("actionDeviceSync"));
#endif
    m_mainMenu->addSeparator();
    m_themeMenu->setTitle(tr("Appearance"));
    m_mainMenu->addMenu(m_themeMenu);
    m_settingsAction = m_mainMenu->addAction(tr("Settings…"), m_settingsButton, &QPushButton::click);
    m_mainMenu->addSeparator();
    m_mainMenu->addAction(m_aboutAction);
    m_mainMenu->addAction(m_updateAction);
    m_mainMenu->addSeparator();
    auto* minimize = m_mainMenu->addAction(
        tr("Minimize"), this, [this] { isOnlyInTray() ? static_cast<void>(close()) : showMinimized(); });
    minimize->setObjectName(QStringLiteral("actionMinimize"));
    minimize->setIcon(icons()->icon(QStringLiteral("ui-minimize")));
    m_mainMenu->addAction(m_quitAction);
    connect(m_mainMenu, &QMenu::aboutToShow, this, [this, minimize] {
        minimize->setText(isOnlyInTray() ? tr("Close to Tray") : tr("Minimize"));
        m_syncMenu->menuAction()->setEnabled(m_syncButton->isEnabled());
    });
}

QPushButton* ModernWindow::createMainMenuButton(QWidget* parent)
{
    auto* button = iconButton(tr("Menu"), parent, QStringLiteral("ui-burger"));
    button->setObjectName(QStringLiteral("mainMenuButton"));
    connect(button, &QPushButton::clicked, this, [this, button] {
        if (m_vaultBar && button->parentWidget() == m_vaultBar && m_sidebarNarrow) {
            Popups::openBeside(m_mainMenu, button);
        } else if (m_vaultBar && button->parentWidget() == m_vaultBar) {
            Popups::openBelow(m_mainMenu, m_vaultBar);
        } else {
            m_mainMenu->setProperty("openBelow", {});
            m_mainMenu->setProperty("openBeside", {});
            m_mainMenu->popup(button->mapToGlobal(QPoint(0, button->height() + 8)));
        }
        button->setDown(true);
        connect(
            m_mainMenu, &QMenu::aboutToHide, button, [button] { button->setDown(false); }, Qt::SingleShotConnection);
    });
    return button;
}

void ModernWindow::buildToast()
{
    // Messages float over the window, so they take no space while there is nothing to say
    m_toast = new QFrame(m_body);
    m_toast->setObjectName(QStringLiteral("toast"));
    auto* layout = new QHBoxLayout(m_toast);
    layout->setContentsMargins(14, 8, 10, 8);
    layout->setSpacing(12);
    m_toastText = new QLabel(m_toast);
    m_toastText->setObjectName(QStringLiteral("toastText"));
    m_toastText->setTextFormat(Qt::PlainText);
    layout->addWidget(m_toastText);
    m_toast->hide();

    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        m_toastText->clear();
        updateToast();
    });
    statusBar()->hide();
    connect(statusBar(), &QStatusBar::messageChanged, this, [this](const QString& message) {
        if (message.isEmpty()) {
            return;
        }
        m_toastText->setText(message);
        m_toastTimer.start(std::clamp(static_cast<int>(message.size()) * 80, 3000, 10000));
        updateToast();
    });
}

void ModernWindow::updateToast()
{
    if (!m_toast) {
        return;
    }
    m_toastText->setVisible(!m_toastText->text().isEmpty());
    m_toast->setVisible(!m_toastText->text().isEmpty());
    m_toastText->setWordWrap(false);
    m_toast->ensurePolished();
    m_toast->layout()->activate();
    auto size = m_toast->sizeHint();
    const int available = std::max(200, m_body->width() - 32);
    if (size.width() > available) {
        m_toastText->setWordWrap(true);
        size = QSize(available, m_toast->layout()->heightForWidth(available));
    }
    m_toast->resize(size);
    m_toast->move((m_body->width() - size.width()) / 2, m_body->height() - size.height() - 20);
    m_toast->raise();
}

void ModernWindow::buildSyncMenu()
{
    m_syncMenu = new QMenu(m_syncButton);
    m_syncMenu->setObjectName(QStringLiteral("syncMenu"));
    connect(m_syncMenu, &QMenu::aboutToShow, this, &ModernWindow::rebuildSyncMenu);
}

void ModernWindow::rebuildSyncMenu()
{
    m_syncMenu->clear();
    if (!m_session->isUnlocked() || !m_session->canEdit()) {
        return;
    }

    m_remoteSyncProfiles = ClassicBridge::remoteSyncProfileNames(m_session->legacyDatabase());
    if (!m_lastAppliedStylesheet.isEmpty() && m_syncMenu->styleSheet() != m_lastAppliedStylesheet) {
        m_syncMenu->setStyleSheet(m_lastAppliedStylesheet);
    }

    const qint64 nowSec = Clock::currentDateTimeUtc().toSecsSinceEpoch();

    QString primaryProfile;
    if (!m_syncRecord.lastProfile.isEmpty() && m_remoteSyncProfiles.contains(m_syncRecord.lastProfile)) {
        primaryProfile = m_syncRecord.lastProfile;
    } else if (!m_remoteSyncProfiles.isEmpty()) {
        qint64 newestTs = 0;
        for (const auto& name : asConst(m_remoteSyncProfiles)) {
            const qint64 ts = m_syncRecord.profiles.value(name).lastSyncEpochSec;
            if (ts > newestTs) {
                newestTs = ts;
                primaryProfile = name;
            }
        }
        if (primaryProfile.isEmpty()) {
            primaryProfile = m_remoteSyncProfiles.first();
        }
    }

    if (!m_remoteSyncProfiles.isEmpty() || !m_lastSyncError.isEmpty()) {
        const QString displayProfile =
            (!m_lastSyncError.isEmpty() && !m_lastSyncErrorProfile.isEmpty())
                ? m_lastSyncErrorProfile
                : (m_syncing && !m_activeSyncProfile.isEmpty() ? m_activeSyncProfile : primaryProfile);
        const auto displayRec = m_syncRecord.profiles.value(displayProfile);

        QString stateProp = QStringLiteral("never");
        QString stateTitle = tr("Not synced yet");
        QString lastSyncLine = tr("Last synced: Never (from this device)");
        QString detailLine = tr("Choose a profile below to sync.");
        bool detailIsError = false;

        if (m_syncing) {
            stateProp = QStringLiteral("syncing");
            stateTitle = tr("Sync in progress…");
            if (displayRec.lastSyncEpochSec > 0) {
                lastSyncLine = tr("Last synced: %1 (%2)")
                                   .arg(RemoteSyncState::formatRelativeTime(displayRec.lastSyncEpochSec, nowSec),
                                        RemoteSyncState::formatAbsoluteTime(displayRec.lastSyncEpochSec, nowSec));
            }
            detailLine = m_activeSyncStage.isEmpty() ? tr("Running remote sync…") : m_activeSyncStage;
        } else if (!m_lastSyncError.isEmpty()) {
            stateProp = QStringLiteral("error");
            stateTitle = tr("Sync failed");
            if (displayRec.lastSyncEpochSec > 0) {
                lastSyncLine = tr("Last synced: %1 (%2)")
                                   .arg(RemoteSyncState::formatRelativeTime(displayRec.lastSyncEpochSec, nowSec),
                                        RemoteSyncState::formatAbsoluteTime(displayRec.lastSyncEpochSec, nowSec));
            } else {
                lastSyncLine = tr("Last synced: Never succeeded (from this device)");
            }
            detailLine = firstLineSummary(m_lastSyncError);
            detailIsError = true;
        } else if (displayRec.lastSyncEpochSec > 0) {
            const QString rel = RemoteSyncState::formatRelativeTime(displayRec.lastSyncEpochSec, nowSec);
            const QString abs = RemoteSyncState::formatAbsoluteTime(displayRec.lastSyncEpochSec, nowSec);
            lastSyncLine = tr("Last synced: %1 (%2)").arg(rel, abs);
            const bool isPending = m_session->hasChanges() || m_currentDbFileSha256.isEmpty()
                                   || displayRec.syncedFileSha256.isEmpty()
                                   || m_currentDbFileSha256 != displayRec.syncedFileSha256;
            if (isPending) {
                stateProp = QStringLiteral("pending");
                stateTitle = tr("Local changes pending");
                detailLine = m_session->hasChanges() ? tr("Unsaved local changes — save & sync to upload.")
                                                     : tr("Saved local changes not yet uploaded.");
            } else {
                stateProp = QStringLiteral("synced");
                stateTitle = tr("Synced");
                const QString outcome = RemoteSyncState::formatOutcomeText(displayRec.lastOutcome);
                detailLine = outcome.isEmpty() ? tr("Local vault matches last sync.") : outcome;
            }
        }

        auto* card = new QFrame(m_syncMenu);
        card->setObjectName(QStringLiteral("syncStatusCard"));
        card->setMinimumWidth(295);
        card->setMaximumWidth(340);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 10, 12, 10);
        cardLayout->setSpacing(5);

        auto* topRow = new QHBoxLayout();
        topRow->setContentsMargins(0, 0, 0, 0);
        topRow->setSpacing(8);

        auto* stateLabel = new QLabel(stateTitle, card);
        stateLabel->setObjectName(QStringLiteral("syncCardStateLabel"));
        stateLabel->setTextFormat(Qt::PlainText);
        stateLabel->setProperty("syncState", stateProp);
        topRow->addWidget(stateLabel);
        topRow->addStretch(1);

        auto* profileBadge = new QLabel(displayProfile, card);
        profileBadge->setObjectName(QStringLiteral("syncCardProfileBadge"));
        profileBadge->setTextFormat(Qt::PlainText);
        profileBadge->setVisible(!displayProfile.isEmpty());
        topRow->addWidget(profileBadge);
        cardLayout->addLayout(topRow);

        auto* lastSyncLabel = new QLabel(lastSyncLine, card);
        lastSyncLabel->setObjectName(QStringLiteral("syncCardLastSync"));
        lastSyncLabel->setTextFormat(Qt::PlainText);
        lastSyncLabel->setWordWrap(true);
        cardLayout->addWidget(lastSyncLabel);

        auto* detailLabel = new QLabel(detailLine, card);
        detailLabel->setObjectName(QStringLiteral("syncCardDetail"));
        detailLabel->setTextFormat(Qt::PlainText);
        detailLabel->setWordWrap(true);
        if (detailIsError) {
            detailLabel->setProperty("syncState", QStringLiteral("error"));
        }
        cardLayout->addWidget(detailLabel);

        auto* noteLabel = new QLabel(tr("Remote updates are checked when you sync."), card);
        noteLabel->setObjectName(QStringLiteral("syncCardRemoteNote"));
        noteLabel->setTextFormat(Qt::PlainText);
        noteLabel->setWordWrap(true);
        cardLayout->addWidget(noteLabel);

        auto* cardAction = new QWidgetAction(m_syncMenu);
        cardAction->setDefaultWidget(card);
        m_syncMenu->addAction(cardAction);
        m_syncMenu->addSeparator();
    }

    if (!m_remoteSyncProfiles.isEmpty()) {
        auto* header = m_syncMenu->addAction(tr("Remote Sync"));
        ModernTheme::makeHeading(header);
        for (const auto& profile : asConst(m_remoteSyncProfiles)) {
            const auto pRec = m_syncRecord.profiles.value(profile);
            QString actionText;
            if (!m_lastSyncError.isEmpty() && m_lastSyncErrorProfile == profile) {
                actionText = tr("%1  ·  Failed (Retry)").arg(profile);
            } else if (pRec.lastSyncEpochSec <= 0) {
                actionText = tr("%1  ·  Never synced").arg(profile);
            } else {
                const QString rel = RemoteSyncState::formatRelativeTime(pRec.lastSyncEpochSec, nowSec);
                const bool pending = m_session->hasChanges() || m_currentDbFileSha256.isEmpty()
                                     || pRec.syncedFileSha256.isEmpty()
                                     || m_currentDbFileSha256 != pRec.syncedFileSha256;
                actionText = pending ? tr("%1  ·  Local pending (%2)").arg(profile, rel)
                                     : tr("%1  ·  Synced %2").arg(profile, rel);
            }
            auto* action = m_syncMenu->addAction(icons()->icon(QStringLiteral("remote-sync")),
                                                 ModernTheme::plainActionText(actionText));
            action->setObjectName(QStringLiteral("actionRemoteSync_%1").arg(profile));
            connect(action, &QAction::triggered, this, [this, profile] { syncWithRemote(profile); });
        }
        m_syncMenu->addSeparator();
    }

    auto* setupAction =
        m_syncMenu->addAction(icons()->icon(QStringLiteral("configure")), tr("Setup Remote Sync…"), this, [this] {
            openDatabaseSettings(2, 0);
        });
    setupAction->setObjectName(QStringLiteral("actionSetupRemoteSync"));

    auto* mergeAction = m_syncMenu->addAction(icons()->icon(QStringLiteral("database-merge")),
                                              tr("Merge from database…"),
                                              this,
                                              &ModernWindow::mergeFromDatabase);
    mergeAction->setObjectName(QStringLiteral("actionMergeDatabase"));
}

void ModernWindow::buildNewTemplateMenu()
{
    m_newTemplateMenu = new QMenu(m_body);
    m_newTemplateMenu->setObjectName(QStringLiteral("newTemplateMenu"));
    connect(m_newTemplateMenu, &QMenu::aboutToShow, this, &ModernWindow::rebuildNewTemplateMenu);
    connect(m_newTemplateMenu, &QMenu::aboutToHide, m_newEntryButton, [this] { m_newEntryButton->setDown(false); });
}

EntryEditorWidget::ChoiceIcons ModernWindow::choiceIcons()
{
    EntryEditorWidget::ChoiceIcons result;
    result.folder = [this, groups = m_session->groups()](const QUuid& id) {
        const auto group =
            std::find_if(groups.cbegin(), groups.cend(), [&](const VaultSession::GroupItem& g) { return g.id == id; });
        if (group == groups.cend() || (group->iconUuid.isNull() && isFolderIcon(group->iconNumber))) {
            return icons()->icon(QStringLiteral("ui-folder"));
        }
        return QIcon(resolveIcon(group->iconNumber, group->iconUuid, false, IconSize::Default));
    };
    result.type = [this, types = m_session->templates()](const QString& id) {
        const auto type =
            std::find_if(types.cbegin(), types.cend(), [&](const VaultSession::TemplateInfo& t) { return t.id == id; });
        if (type == types.cend()) {
            return coloredIcon(QStringLiteral("ui-key"), sidebarColor(VaultSession::SmartFilter::Logins));
        }
        const auto line = templateLineIcon(lineIconId(*type));
        return line.isEmpty() ? QIcon(resolveIcon(type->iconNumber, type->iconUuid, false, IconSize::Default))
                              : coloredIcon(line, templateColor(type->standardId));
    };
    result.tag = [this](const QString& tag) { return tagMenuIcon(tag); };
    return result;
}

QIcon ModernWindow::tagMenuIcon(const QString& tag)
{
    const auto icon = tagIcon(tag);
    return icon ? QIcon(resolveIcon(icon->number, icon->uuid, false, IconSize::Default))
                : coloredIcon(QStringLiteral("tag"), TagColor);
}

void ModernWindow::rebuildNewTemplateMenu()
{
    m_newTemplateMenu->clear();
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy()) {
        return;
    }

    auto* defaultAction =
        m_newTemplateMenu->addAction(icons()->icon(QStringLiteral("entry-new")), tr("Login (Standard)"), this, [this] {
            startNewEntryWithTemplate(QString());
        });
    defaultAction->setObjectName(QStringLiteral("actionNewTemplate_default"));

    const auto available = m_session->templates();
    QList<VaultSession::TemplateInfo> customTemplates;
    QList<VaultSession::TemplateInfo> builtIn;
    for (const auto& tmpl : available) {
        if (!tmpl.standardId.isEmpty()) {
            builtIn.append(tmpl);
        } else {
            customTemplates.append(tmpl);
        }
    }

    if (!customTemplates.isEmpty()) {
        m_newTemplateMenu->addSeparator();
        auto* header = m_newTemplateMenu->addAction(tr("Your Types"));
        ModernTheme::makeHeading(header);
        for (const auto& tmpl : customTemplates) {
            const auto icon = resolveIcon(tmpl.iconNumber, tmpl.iconUuid, false, IconSize::Default);
            auto* action = m_newTemplateMenu->addAction(QIcon(icon), ModernTheme::plainActionText(tmpl.name));
            action->setObjectName(QStringLiteral("actionNewTemplate_%1").arg(tmpl.name));
            connect(action, &QAction::triggered, this, [this, id = tmpl.id] { startNewEntryWithTemplate(id); });
        }
    }

    if (!builtIn.isEmpty()) {
        m_newTemplateMenu->addSeparator();
        auto* header = m_newTemplateMenu->addAction(tr("Standard Types"));
        ModernTheme::makeHeading(header);
        for (const auto& tmpl : builtIn) {
            const auto icon = resolveIcon(tmpl.iconNumber, tmpl.iconUuid, false, IconSize::Default);
            auto* action = m_newTemplateMenu->addAction(QIcon(icon), ModernTheme::plainActionText(tmpl.name));
            action->setObjectName(QStringLiteral("actionNewTemplate_%1").arg(tmpl.name));
            connect(action, &QAction::triggered, this, [this, id = tmpl.id] { startNewEntryWithTemplate(id); });
        }
    }

    m_newTemplateMenu->addSeparator();
    auto* newTemplateAction = m_newTemplateMenu->addAction(icons()->icon(QStringLiteral("entry-new")), tr("New Type…"));
    newTemplateAction->setObjectName(QStringLiteral("actionNewTemplateDefinition"));
    connect(newTemplateAction, &QAction::triggered, this, [this] { createTemplateInteractive(); });

    auto* manageTemplatesAction =
        m_newTemplateMenu->addAction(icons()->icon(QStringLiteral("entry-edit")), tr("Manage Types…"));
    manageTemplatesAction->setObjectName(QStringLiteral("actionManageTemplates"));
    connect(manageTemplatesAction, &QAction::triggered, this, &ModernWindow::openTemplateManager);
}

void ModernWindow::buildThemeMenu()
{
    m_themeMenu = new QMenu(m_themeMenuButton);
    m_themeMenu->setObjectName(QStringLiteral("themeMenu"));

    const auto setIconName = [](QAction* action, const QString& name) {
        action->setProperty("iconName", name);
        action->setIcon(icons()->icon(name));
    };

    auto* lookHeader = m_themeMenu->addAction(tr("Look"));
    ModernTheme::makeHeading(lookHeader);

    m_lookActions = new QActionGroup(m_themeMenu);
    m_lookActions->setExclusive(true);
    const auto addLook = [&](const QString& title, const QString& id, const QString& iconName) {
        auto* action = m_themeMenu->addAction(title);
        action->setObjectName(QStringLiteral("actionLook_%1").arg(id));
        action->setCheckable(true);
        action->setData(id);
        setIconName(action, iconName);
        m_lookActions->addAction(action);
        connect(action, &QAction::triggered, this, [this, id] { switchLook(id); });
    };
    addLook(tr("Simple"), QStringLiteral("simple"), QStringLiteral("ui-look-simple"));
    addLook(tr("Glass"), QStringLiteral("glass"), QStringLiteral("ui-look-glass"));

    m_themeMenu->addSeparator();

    auto* themeHeader = m_themeMenu->addAction(tr("Color Theme"));
    ModernTheme::makeHeading(themeHeader);

    m_themeActions = new QActionGroup(m_themeMenu);
    m_themeActions->setExclusive(true);
    const auto addThemeChoice = [&](const QString& title, const QString& id, const QString& objectName) {
        auto* action = m_themeMenu->addAction(title);
        action->setObjectName(objectName);
        action->setCheckable(true);
        action->setData(id);
        setIconName(action, QStringLiteral("ui-theme-%1").arg(id));
        if (config()->isManaged(Config::GUI_ApplicationTheme)) {
            action->setEnabled(false);
        }
        m_themeActions->addAction(action);
        connect(action, &QAction::triggered, this, [this, id] { switchTheme(id); });
    };
    addThemeChoice(tr("Automatic"), QStringLiteral("auto"), QStringLiteral("actionThemeAuto"));
    addThemeChoice(tr("Light"), QStringLiteral("light"), QStringLiteral("actionThemeLight"));
    addThemeChoice(tr("Dark"), QStringLiteral("dark"), QStringLiteral("actionThemeDark"));

    m_accentMenu = m_themeMenu->addMenu(tr("Accent Color"));
    m_accentMenu->setObjectName(QStringLiteral("accentMenu"));
    connect(m_accentMenu, &QMenu::aboutToShow, this, [this] {
        m_accentMenu->clear();
        for (const auto& accent : AccentColor::all()) {
            const bool current = accent.id == AccentColor::current().id;
            auto* action = m_accentMenu->addAction(accent.swatch(),
                                                   accent.name + (current ? QStringLiteral("\t\u2713") : QString()));
            action->setObjectName(QStringLiteral("actionAccent_%1").arg(accent.id));
            action->setEnabled(!config()->isManaged(Config::GUI_AccentColor));
            connect(action, &QAction::triggered, this, [this, id = accent.id] { switchAccent(id); });
        }
    });

    m_themeMenu->addSeparator();

    auto* viewHeader = m_themeMenu->addAction(tr("View"));
    ModernTheme::makeHeading(viewHeader);

    m_alwaysOnTopAction = m_themeMenu->addAction(tr("Always on Top"));
    m_alwaysOnTopAction->setObjectName(QStringLiteral("actionAlwaysOnTop"));
    m_alwaysOnTopAction->setCheckable(true);
    setIconName(m_alwaysOnTopAction, QStringLiteral("ui-pin"));
    connect(m_alwaysOnTopAction, &QAction::toggled, this, &ModernWindow::setAlwaysOnTop);

    m_fullScreenAction = m_themeMenu->addAction(tr("Full Screen"));
    m_fullScreenAction->setObjectName(QStringLiteral("actionFullScreen"));
    m_fullScreenAction->setShortcut(QKeySequence(Qt::Key_F11));
    m_fullScreenAction->setShortcutContext(Qt::WindowShortcut);
    setIconName(m_fullScreenAction, QStringLiteral("ui-fullscreen"));
    connect(m_fullScreenAction, &QAction::triggered, this, [this] {
        setWindowState(windowState() ^ Qt::WindowFullScreen);
    });
    addAction(m_fullScreenAction);

    m_narrowAction = m_themeMenu->addAction(tr("Narrow Sidebar"));
    m_narrowAction->setObjectName(QStringLiteral("actionNarrowSidebar"));
    m_narrowAction->setCheckable(true);
    m_narrowAction->setShortcut(QKeySequence(Qt::Key_F9));
    m_narrowAction->setShortcutContext(Qt::WindowShortcut);
    setIconName(m_narrowAction, QStringLiteral("ui-sidebar-close"));
    connect(m_narrowAction, &QAction::toggled, this, [this](bool narrow) { setSidebarNarrow(narrow); });
    addAction(m_narrowAction);

    m_allowScreenCaptureAction = m_themeMenu->addAction(tr("Allow Screen Capture"));
    m_allowScreenCaptureAction->setObjectName(QStringLiteral("actionAllowScreenCapture"));
    m_allowScreenCaptureAction->setCheckable(true);
    setIconName(m_allowScreenCaptureAction, QStringLiteral("ui-capture"));
    m_allowScreenCaptureAction->setChecked(m_allowScreenCapture);
    m_allowScreenCaptureAction->setVisible(osUtils->canPreventScreenCapture());
    connect(m_allowScreenCaptureAction, &QAction::toggled, this, &ModernWindow::setAllowScreenCapture);

    m_compactViewAction = m_themeMenu->addAction(tr("Compact"));
    m_compactViewAction->setObjectName(QStringLiteral("actionCompactView"));
    m_compactViewAction->setCheckable(true);
    m_compactViewAction->setChecked(ModernTheme::compactView());
    setIconName(m_compactViewAction, QStringLiteral("ui-compact"));
    connect(m_compactViewAction, &QAction::toggled, this, &ModernWindow::setCompactView);

    m_stripedRowsAction = m_themeMenu->addAction(tr("Striped Rows"));
    m_stripedRowsAction->setObjectName(QStringLiteral("actionStripedRows"));
    m_stripedRowsAction->setCheckable(true);
    setIconName(m_stripedRowsAction, QStringLiteral("ui-stripes"));
    connect(m_stripedRowsAction, &QAction::toggled, this, &ModernWindow::setStripedRows);

    m_compactModeAction = m_themeMenu->addAction(tr("One-Line Entries"));
    m_compactModeAction->setObjectName(QStringLiteral("actionCompactMode"));
    m_compactModeAction->setCheckable(true);
    setIconName(m_compactModeAction, QStringLiteral("ui-one-line"));
    connect(m_compactModeAction, &QAction::toggled, this, &ModernWindow::setCompactMode);

    m_scaleFactorAction = m_themeMenu->addAction(QString());
    m_scaleFactorAction->setObjectName(QStringLiteral("actionScaleFactor"));
    connect(m_scaleFactorAction, &QAction::triggered, this, &ModernWindow::chooseScaleFactor);
    setIconName(m_scaleFactorAction, QStringLiteral("ui-scale"));
    updateScaleFactorAction();

    m_themeMenu->addSeparator();

    auto* barHeader = m_themeMenu->addAction(tr("Tray and Widget"));
    ModernTheme::makeHeading(barHeader);
    const auto addBarOption =
        [&](const QString& title, const QString& name, const QString& icon, Config::ConfigKey key) {
            auto* action = m_themeMenu->addAction(title);
            action->setObjectName(name);
            action->setCheckable(true);
            action->setEnabled(!config()->isManaged(key));
            setIconName(action, icon);
            connect(action, &QAction::toggled, this, [this, key](bool on) { setBarOption(key, on); });
            return action;
        };
    m_trayIconAction = addBarOption(
        tr("Tray Icon"), QStringLiteral("actionTrayIcon"), QStringLiteral("ui-tray"), Config::GUI_ShowTrayIcon);
    m_barWidgetAction = addBarOption(
        tr("Widget"), QStringLiteral("actionBarWidget"), QStringLiteral("ui-widget"), Config::GUI_ShowBarWidget);
    m_barWidgetAction->setVisible(BarService::isSupported());
    m_onlyInTrayAction = addBarOption(
        tr("Only in Tray"), QStringLiteral("actionOnlyInTray"), QStringLiteral("ui-tray-only"), Config::GUI_OnlyInTray);
    m_onlyInTrayAction->setToolTip(tr("A closed window keeps running without a place in the taskbar"));

    // The icon takes the usual place of the check mark, so that one moves to the right edge
    connect(m_themeMenu, &QMenu::aboutToShow, this, [this] {
        m_accentMenu->setIcon(AccentColor::current().swatch());
        m_fullScreenAction->setText(isFullScreen() ? tr("Leave Full Screen") : tr("Full Screen"));
        for (auto* action : m_themeMenu->actions()) {
            if (action->isCheckable()) {
                const auto name = action->text().section(QLatin1Char('\t'), 0, 0);
                action->setText(action->isChecked() ? name + QStringLiteral("\t\u2713") : name);
            }
        }
    });
}

void ModernWindow::applyThemeStyles()
{
    const auto stylesheet = ModernTheme::buildStylesheet(ModernTheme::colors(palette()));
    if (m_body) {
        // The bent rim of the glass stays free
        m_body->layout()->setContentsMargins(Glass::on() ? QMargins(4, 10, 10, 10) : QMargins());
        Glass::attach(this, 0);
    }
    if (stylesheet != m_lastAppliedStylesheet) {
        m_lastAppliedStylesheet = stylesheet;
        if (m_body) {
            m_body->setStyleSheet(stylesheet);
        }
        if (m_newEntryButton) {
            m_newEntryButton->setIcon(ModernTheme::plusIcon(ModernTheme::onAccent(ModernTheme::colors(palette()))));
        }
        m_resolvedIconCache.clear();
        updateActionIcons();
    }
    if (m_generatorDialog && m_generatorDialog->styleSheet() != stylesheet) {
        m_generatorDialog->setStyleSheet(stylesheet);
    }
    if (m_totpQrDialog && m_totpQrDialog->styleSheet() != stylesheet) {
        m_totpQrDialog->setStyleSheet(stylesheet);
    }
    if (m_syncMenu && m_syncMenu->styleSheet() != stylesheet) {
        m_syncMenu->setStyleSheet(stylesheet);
    }
    if (m_trayMenu && m_trayMenu->styleSheet() != stylesheet) {
        m_trayMenu->setStyleSheet(stylesheet);
    }
    if (m_searchHelpPopup && m_searchHelpPopup->styleSheet() != stylesheet) {
        m_searchHelpPopup->setStyleSheet(stylesheet);
    }
    if (m_syncBanner) {
        if (auto* shadow = qobject_cast<QGraphicsDropShadowEffect*>(m_syncBanner->graphicsEffect())) {
            const bool dark = ModernTheme::colors(palette()).dark;
            shadow->setColor(QColor(0, 0, 0, dark ? 130 : 55));
        }
        if (m_syncBanner->isVisible()) {
            repositionSyncBanner();
        }
    }
}

void ModernWindow::applySettingsChanges()
{
    if (m_inactivityTimer) {
        if (config()->get(Config::Security_LockDatabaseIdle).toBool()) {
            m_inactivityTimer->activate(config()->get(Config::Security_LockDatabaseIdleSeconds).toInt() * 1000);
        } else {
            m_inactivityTimer->deactivate();
        }
    }
    registerGlobalAutoTypeShortcut();
    kpxcApp->applyFontSize();
    setCompactMode(config()->get(Config::GUI_CompactMode).toBool());
    setCompactView(config()->get(Config::GUI_ModernCompactView).toBool());
    updateThemeMenu();
    applyThemeStyles();
    m_systemKeyringView->rebuild();
    updateSaveAction();
    refreshRecentDatabases();
    updateTrayIcon();
    if (m_session->isUnlocked() && !m_editor) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        refreshGroups();
        updateEntries(m_currentEntryId);
    }
}

void ModernWindow::registerGlobalAutoTypeShortcut()
{
    if (!autoType()->isAvailable()) {
        return;
    }
    const auto key = static_cast<Qt::Key>(config()->get(Config::GlobalAutoTypeKey).toInt());
    const auto modifiers = static_cast<Qt::KeyboardModifiers>(config()->get(Config::GlobalAutoTypeModifiers).toInt());
    if (key > 0 && modifiers > 0) {
        autoType()->registerGlobalShortcut(key, modifiers);
    } else {
        autoType()->unregisterGlobalShortcut();
    }
}

void ModernWindow::performGlobalAutoType(const QString& search)
{
    if (!autoType()->isAvailable() || m_session->isBusy() || m_unlocking) {
        return;
    }
    if (const auto databases = unlockedDatabases(); !databases.isEmpty()) {
        autoType()->performGlobalAutoType(databases, search);
        return;
    }
    if (!m_path.isEmpty()) {
        m_pendingGlobalAutoType = true;
        m_pendingGlobalAutoTypeSearch = search;
        setUnlockStatus(tr("Unlock database to perform Auto-Type…"), false);
        showQuickUnlockDialog(tr("Unlock database to perform Auto-Type"));
    } else {
        bringToFront();
        setUnlockStatus(tr("Open a database to perform Auto-Type…"), false);
    }
}

void ModernWindow::showQuickUnlockDialog(const QString& subtitle)
{
    if (m_quickUnlockDialog) {
        m_quickUnlockDialog->show();
        m_quickUnlockDialog->raise();
        m_quickUnlockDialog->activateWindow();
        m_quickUnlockDialog->focusPasswordInput(true);
        return;
    }

    YubiKey::KeyMap keys;
    std::optional<YubiKeySlot> selectedSlot = m_rememberedYubiKeySlot;
    if (m_hardwareKeyCombo) {
        for (int i = 0; i < m_hardwareKeyCombo->count(); ++i) {
            const auto data = m_hardwareKeyCombo->itemData(i);
            if (data.canConvert<YubiKeySlot>()) {
                keys.insert(data.value<YubiKeySlot>(), m_hardwareKeyCombo->itemText(i));
            }
        }
        if (m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>()) {
            selectedSlot = m_hardwareKeyCombo->currentData().value<YubiKeySlot>();
        }
    }
    const bool useHardwareKey = m_useHardwareKey && m_useHardwareKey->isChecked();

    auto* dlg = new QuickUnlockDialog(m_allowScreenCapture);
    m_quickUnlockDialog = dlg;
    dlg->configure(m_path, subtitle, m_keyFile ? m_keyFile->text() : QString(), keys, selectedSlot, useHardwareKey);

    connect(dlg,
            &QuickUnlockDialog::unlockRequested,
            this,
            [this](const QString& password, const QString& keyFile, const QSharedPointer<ChallengeResponseKey>& crKey) {
                unlockWithCredentials(password, keyFile, crKey, true);
            });
    connect(dlg, &QuickUnlockDialog::refreshHardwareKeysRequested, this, &ModernWindow::pollHardwareKeys);
    connect(dlg, &QuickUnlockDialog::openMainWindowRequested, this, [this] {
        bringToFront();
        closeQuickUnlockDialog();
        if (m_pendingGlobalAutoType) {
            setUnlockStatus(tr("Unlock database to perform Auto-Type…"), false);
        }
        if (m_password) {
            m_password->setFocus();
            m_password->selectAll();
        }
    });
    connect(dlg, &QDialog::rejected, this, [this] {
        if (!m_session->isUnlocked()) {
            cancelPendingGlobalAutoType();
        }
    });

#ifdef Q_OS_MACOS
    autoType()->raiseWindow();
    Tools::wait(50);
#endif
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    dlg->focusPasswordInput(false);

    if (keys.isEmpty() && !m_pollingHardwareKeys) {
        pollHardwareKeys();
    }
}

void ModernWindow::closeQuickUnlockDialog()
{
    if (!m_quickUnlockDialog) {
        return;
    }
    auto* dlg = m_quickUnlockDialog.data();
    m_quickUnlockDialog.clear();
    dlg->disconnect(this);
    dlg->clearSensitiveInputs();
    if (!dlg->close()) {
        dlg->deleteLater();
    }
}

void ModernWindow::cancelPendingGlobalAutoType()
{
    const bool hadPending = std::exchange(m_pendingGlobalAutoType, false);
    m_pendingGlobalAutoTypeSearch.clear();
    m_relockAfterAutoType = false;
    if (hadPending && m_status && !m_session->isUnlocked() && !m_unlocking && !m_pendingBrowserUnlock) {
        setUnlockStatus({}, false);
    }
}

void ModernWindow::performEntryAutoType(const QUuid& id, const QString& sequence)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || m_editor || id.isNull() || !autoType()->isAvailable()) {
        return;
    }
    auto* entry = m_session->legacyEntry(id);
    if (!entry || !entry->autoTypeEnabled() || !entry->groupAutoTypeEnabled()) {
        return;
    }

    const bool shouldAsk = config()->get(Config::Security_AutoTypeAsk).toBool();
    const bool skipMainWindowConfirmation = config()->get(Config::Security_AutoTypeSkipMainWindowConfirmation).toBool();
    if (shouldAsk && !skipMainWindowConfirmation) {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        if (MessageBox::question(
                this, tr("Confirm Auto-Type"), tr("Perform Auto-Type into the previously active window?"))
            != MessageBox::Yes) {
            return;
        }
    }

    if (sequence.isEmpty()) {
        autoType()->performAutoType(entry);
    } else {
        autoType()->performAutoTypeWithSequence(entry, sequence);
    }
}

void ModernWindow::populateAutoTypeMenu(QMenu* menu, const QUuid& id, const VaultSession::EntryDetails& details)
{
    if (!menu) {
        return;
    }
    const bool entryEnabled = details.autoTypeEnabled && details.groupAutoTypeEnabled;
    const auto autoTypeIcon = icons()->icon(QStringLiteral("auto-type"));

    const auto seqText = details.effectiveAutoTypeSequence.isEmpty()
                             ? tr("Default sequence")
                             : tr("Default (%1)").arg(details.effectiveAutoTypeSequence);
    auto* defaultAction = menu->addAction(autoTypeIcon, ModernTheme::plainActionText(seqText));
    defaultAction->setObjectName(QStringLiteral("actionAutoTypeDefault"));
    defaultAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_V));
    defaultAction->setShortcutContext(Qt::WidgetShortcut);
    defaultAction->setEnabled(entryEnabled);
    connect(defaultAction, &QAction::triggered, this, [this, id] { performEntryAutoType(id); });

    menu->addSeparator();

    const bool hasUser = fieldHasValue(details, EntryAttributes::UserNameKey);
    auto* userAction = menu->addAction(autoTypeIcon, tr("Username"));
    userAction->setObjectName(QStringLiteral("actionAutoTypeUsername"));
    userAction->setEnabled(entryEnabled && hasUser);
    connect(
        userAction, &QAction::triggered, this, [this, id] { performEntryAutoType(id, QStringLiteral("{USERNAME}")); });

    auto* userEnterAction = menu->addAction(autoTypeIcon, tr("Username + Enter"));
    userEnterAction->setObjectName(QStringLiteral("actionAutoTypeUsernameEnter"));
    userEnterAction->setEnabled(entryEnabled && hasUser);
    connect(userEnterAction, &QAction::triggered, this, [this, id] {
        performEntryAutoType(id, QStringLiteral("{USERNAME}{ENTER}"));
    });

    const bool hasPass = fieldHasValue(details, EntryAttributes::PasswordKey);
    auto* passAction = menu->addAction(autoTypeIcon, tr("Password"));
    passAction->setObjectName(QStringLiteral("actionAutoTypePassword"));
    passAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V));
    passAction->setShortcutContext(Qt::WidgetShortcut);
    passAction->setEnabled(entryEnabled && hasPass);
    connect(
        passAction, &QAction::triggered, this, [this, id] { performEntryAutoType(id, QStringLiteral("{PASSWORD}")); });

    auto* passEnterAction = menu->addAction(autoTypeIcon, tr("Password + Enter"));
    passEnterAction->setObjectName(QStringLiteral("actionAutoTypePasswordEnter"));
    passEnterAction->setEnabled(entryEnabled && hasPass);
    connect(passEnterAction, &QAction::triggered, this, [this, id] {
        performEntryAutoType(id, QStringLiteral("{PASSWORD}{ENTER}"));
    });

    if (details.totp.valid) {
        auto* totpAction = menu->addAction(autoTypeIcon, tr("One-time password (TOTP)"));
        totpAction->setObjectName(QStringLiteral("actionAutoTypeTotp"));
        totpAction->setEnabled(entryEnabled);
        connect(
            totpAction, &QAction::triggered, this, [this, id] { performEntryAutoType(id, QStringLiteral("{TOTP}")); });
    }

    const bool hasUrl = fieldHasValue(details, EntryAttributes::URLKey);
    auto* urlAction = menu->addAction(autoTypeIcon, tr("URL"));
    urlAction->setObjectName(QStringLiteral("actionAutoTypeUrl"));
    urlAction->setEnabled(entryEnabled && hasUrl);
    connect(urlAction, &QAction::triggered, this, [this, id] { performEntryAutoType(id, QStringLiteral("{URL}")); });

    auto* urlEnterAction = menu->addAction(autoTypeIcon, tr("URL + Enter"));
    urlEnterAction->setObjectName(QStringLiteral("actionAutoTypeUrlEnter"));
    urlEnterAction->setEnabled(entryEnabled && hasUrl);
    connect(urlEnterAction, &QAction::triggered, this, [this, id] {
        performEntryAutoType(id, QStringLiteral("{URL}{ENTER}"));
    });
}

void ModernWindow::connectDatabaseSignals(const QSharedPointer<Database>& db)
{
    syncKeeShareDatabase(db);
#ifdef KPXC_FEATURE_FDOSECRETS
    syncFdoSecretsBridge();
#endif
    if (m_connectedDatabase == db.data()) {
        return;
    }
    if (m_connectedDatabase) {
        disconnect(m_connectedDatabase, nullptr, this, nullptr);
    }
    m_connectedDatabase = db.data();
    if (m_connectedDatabase) {
        connect(m_connectedDatabase, &Database::modified, this, &ModernWindow::updateSaveAction);
        connect(m_connectedDatabase, &Database::databaseSaved, this, [this] {
            if (!m_syncing) {
                refreshCurrentDbFileHash();
                updateSyncUi();
            }
        });
        connect(m_connectedDatabase, &Database::databaseFileChanged, this, &ModernWindow::handleDatabaseFileChanged);
    }
}

void ModernWindow::syncKeeShareDatabase(const QSharedPointer<Database>& db)
{
    if (m_keeShareDatabase == db) {
        return;
    }
    const auto oldDb = m_keeShareDatabase;
    m_keeShareDatabase = db;
    KeeShare::instance()->connectDatabase(m_keeShareDatabase, oldDb);
}

void ModernWindow::scheduleExternalMutationRefresh()
{
    if (!m_suppressExternalRefresh && m_session->isUnlocked()) {
        m_externalMutationTimer.start();
    }
}

void ModernWindow::handleExternalDatabaseMutation()
{
    if (!m_session->isUnlocked() || m_session->isBusy() || m_editor || m_confirming || m_syncing) {
        return;
    }
    m_customIconCache.clear();
    m_resolvedIconCache.clear();
    m_session->invalidateSnapshot();
    refreshGroups(m_currentGroupId);
    updateEntries(m_currentEntryId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool() && m_session->hasChanges()
        && !m_session->filePath().isEmpty()) {
        QScopedValueRollback<bool> suppress(m_suppressExternalRefresh, true);
        save();
    }
}

#ifdef KPXC_FEATURE_BROWSER
void ModernWindow::performBrowserUnlock()
{
    if (m_session->isUnlocked()) {
        return;
    }
    if (m_unlocking) {
        m_pendingBrowserUnlock = true;
        return;
    }
    if (m_session->isBusy() || m_path.isEmpty()) {
        if (m_frontendHost) {
            m_frontendHost->emitDatabaseUnlockFinished(false);
        }
        return;
    }
    m_pendingBrowserUnlock = true;
    bringToFront();
    setUnlockStatus(tr("Unlock database for browser extension…"), false);
    if (m_password) {
        m_password->setFocus();
        m_password->selectAll();
    }
}

void ModernWindow::cancelPendingBrowserUnlock()
{
    if (!std::exchange(m_pendingBrowserUnlock, false)) {
        return;
    }
    if (m_status && !m_session->isUnlocked() && !m_unlocking) {
        setUnlockStatus({}, false);
    }
    if (m_frontendHost) {
        m_frontendHost->emitDatabaseUnlockFinished(false);
    }
}

void ModernWindow::performBrowserOpenEntry(const QUuid& entryUuid)
{
    bringToFront();
    if (!m_session->isUnlocked() || !m_session->legacyEntry(entryUuid)) {
        for (const auto& vault : std::as_const(m_openVaults)) {
            if (vault.session->legacyEntry(entryUuid)) {
                openDatabase(QString(vault.path));
                break;
            }
        }
    }
    if (!m_session->isUnlocked() || m_session->isBusy() || entryUuid.isNull() || m_editor) {
        return;
    }

    if (m_search && !m_search->text().isEmpty()) {
        const QSignalBlocker block(m_search);
        m_search->clear();
    }

    selectSidebarItem(VaultSession::SmartFilter::AllItems);
    updateEntries(entryUuid, true, false);
}
#endif

void ModernWindow::handleDatabaseFileChanged(bool triggeredBySave)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || m_reloading || m_syncing || m_confirming) {
        return;
    }
    if (m_editor) {
        m_pendingReload = true;
        m_pendingReloadTriggeredBySave = m_pendingReloadTriggeredBySave || triggeredBySave;
        return;
    }
    auto db = m_session->legacyDatabase();
    if (!db || db->filePath().isEmpty()) {
        return;
    }

    bool shouldSaveAfter = false;
    bool overwroteDisk = false;
    {
        QScopedValueRollback<bool> reloading(m_reloading, true);

        const auto escapedFileName = QFileInfo(m_path).fileName().toHtmlEscaped();
        if (!triggeredBySave && !m_reloadWithoutAsking && !config()->get(Config::AutoReloadOnChange).toBool()) {
            QScopedValueRollback<bool> confirming(m_confirming, true);
            const auto choice =
                MessageBox::question(this,
                                     tr("File has changed"),
                                     QStringLiteral("%1.\n%2").arg(
                                         tr("The database file \"%1\" was modified externally").arg(escapedFileName),
                                         tr("Do you want to load the changes?")),
                                     MessageBox::Yes | MessageBox::No,
                                     MessageBox::Yes);
            if (!m_session->isUnlocked()) {
                return;
            }
            if (choice == MessageBox::No) {
                db->markAsModified();
                updateSaveAction();
                return;
            }
        }

        bool mergeLocalChanges = false;
        bool skipReload = false;
        if (triggeredBySave || m_session->hasChanges() || db->hasNonDataChanges()) {
            QScopedValueRollback<bool> confirming(m_confirming, true);
            auto message = tr("The database file \"%1\" was modified externally.<br>"
                              "How would you like to proceed?<br><br>"
                              "Merge all changes<br>"
                              "Ignore the changes on disk until save<br>"
                              "Discard unsaved changes")
                               .arg(escapedFileName);
            auto buttons = MessageBox::Merge | MessageBox::Discard | MessageBox::Ignore | MessageBox::Cancel;
            if (triggeredBySave) {
                message = tr("The database file \"%1\" was modified externally.<br>"
                             "How would you like to proceed?<br><br>"
                             "Merge all changes then save<br>"
                             "Overwrite the changes on disk<br>"
                             "Discard unsaved changes")
                              .arg(escapedFileName);
                buttons = MessageBox::Merge | MessageBox::Discard | MessageBox::Overwrite | MessageBox::Cancel;
            }

            const auto choice = MessageBox::question(this, tr("Reload database"), message, buttons, MessageBox::Merge);
            if (!m_session->isUnlocked()) {
                return;
            }
            if (choice == MessageBox::Cancel) {
                db->markAsModified();
                updateSaveAction();
                statusBar()->showMessage(tr("Reload canceled."), 4000);
                return;
            }
            if (choice == MessageBox::Ignore || choice == MessageBox::Overwrite) {
                db->setIgnoreFileChangesUntilSaved(true);
                skipReload = true;
                shouldSaveAfter = triggeredBySave;
                overwroteDisk = (choice == MessageBox::Overwrite);
            } else {
                mergeLocalChanges = (choice == MessageBox::Merge);
            }
        }

        if (!skipReload) {
            QString error;
            const auto status = m_session->reload(mergeLocalChanges, &error);
            if (status == VaultSession::ReloadStatus::Unchanged) {
                return;
            }
            if (status == VaultSession::ReloadStatus::Error) {
                updateSaveAction();
                statusBar()->showMessage(tr("Could not reload database: %1").arg(error), 6000);
                return;
            }
            const bool closedDialogs = closeStaleDatabaseDialogs();

            const auto prevGroup = m_currentGroupId;
            const auto prevEntry = m_currentEntryId;
            ++m_healthScanGeneration;
            m_healthScanActive = false;
            ++m_fileHashGeneration;
            cancelPendingEntryUpdates();
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            connectDatabaseSignals(m_session->legacyDatabase());
#ifdef KPXC_FEATURE_SSHAGENT
            if (auto newDb = m_session->legacyDatabase()) {
                sshAgent()->databaseUnlocked(newDb);
            }
#endif
            if (m_frontendHost) {
                m_frontendHost->emitActiveDatabaseChanged();
            }
            refreshGroups(prevGroup);
            updateEntries(prevEntry);
            updateSaveAction();
            refreshRemoteSyncContext();
            statusBar()->showMessage(closedDialogs
                                         ? tr("Database reloaded from disk. Open database dialogs were closed.")
                                         : tr("Database reloaded from disk."),
                                     closedDialogs ? 8000 : 4000);
            shouldSaveAfter = triggeredBySave;
        }
    }

    if (shouldSaveAfter) {
        if (save() && !m_session->hasChanges() && overwroteDisk) {
            statusBar()->showMessage(tr("Database file overwritten."), 4000);
        }
    }
}

bool ModernWindow::isTrayIconEnabled() const
{
    return m_trayIcon && m_trayIcon->isVisible();
}

bool ModernWindow::isReachableHidden() const
{
    return isTrayIconEnabled() || (m_barService && m_barService->isRunning());
}

bool ModernWindow::isOnlyInTray() const
{
    return config()->get(Config::GUI_OnlyInTray).toBool() && isReachableHidden();
}

void ModernWindow::updateTrayIcon()
{
    if (config()->get(Config::GUI_ShowTrayIcon).toBool()) {
        if (!m_trayIcon) {
            m_trayIcon = new QSystemTrayIcon(this);
            m_trayMenu = new QMenu(this);
            m_trayMenu->setObjectName(QStringLiteral("trayMenu"));
            m_trayMenu->setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
            connect(m_trayMenu, &QMenu::aboutToShow, this, &ModernWindow::rebuildTrayMenu);
            m_trayMenuContent.clear();
            rebuildTrayMenu();
            m_trayIcon->setContextMenu(m_trayMenu);
            connect(m_trayIcon, &QSystemTrayIcon::activated, this, &ModernWindow::trayIconTriggered);
        }

        const bool unlocked = m_session->isUnlocked();
        m_trayIcon->setIcon(icons()->trayIcon(unlocked));
        m_trayIcon->setToolTip(
            windowTitle().replace(QStringLiteral("[*]"), isWindowModified() ? QStringLiteral("*") : QString()));
        rebuildTrayMenu();
        m_trayIcon->show();

        if (isTrayIconEnabled() && QSystemTrayIcon::isSystemTrayAvailable()) {
            m_trayIconAttempts = 0;
        } else if (m_trayIconAttempts < 5) {
            ++m_trayIconAttempts;
            QTimer::singleShot(5000, this, &ModernWindow::updateTrayIcon);
        }
    } else {
        m_trayIconAttempts = 0;
        if (m_trayIcon) {
            m_trayIcon->hide();
            delete m_trayIcon;
        }
        delete m_trayMenu;
    }
    updateBarService();

    if (isReachableHidden()) {
        if (QApplication::quitOnLastWindowClosed()) {
            m_managedQuitOnLastWindowClosed = true;
            QApplication::setQuitOnLastWindowClosed(false);
        }
    } else if (m_managedQuitOnLastWindowClosed) {
        m_managedQuitOnLastWindowClosed = false;
        QApplication::setQuitOnLastWindowClosed(true);
    }
}

void ModernWindow::rebuildTrayMenu()
{
    if (!m_trayMenu) {
        return;
    }
    const bool unlocked = m_session->isUnlocked();
    if (unlocked && m_session->isBusy()) {
        return;
    }
    constexpr int MaxFavorites = 8;
    QList<VaultSession::EntryItem> favorites;
    if (unlocked) {
        VaultSession::EntryFilter filter;
        filter.smart = VaultSession::SmartFilter::Favorites;
        filter.sort = VaultSession::SortOrder::TitleAsc;
        favorites = m_session->entries(filter).mid(0, MaxFavorites);
    }

    // The desktop shows the menu, so it only gets a new one when something in it is different
    const bool shown = isVisible() && !isMinimized();
    QStringList content{
        QString::number(shown), QString::number(unlocked), QString::number(m_openVaults.size()), m_path};
    for (const auto& entry : std::as_const(favorites)) {
        content << entry.id.toString() << entry.title << entry.username << QString::number(entry.hasTotp);
    }
    const auto joined = content.join(QLatin1Char('\n'));
    if (joined == m_trayMenuContent) {
        return;
    }
    m_trayMenuContent = joined;

    const auto submenus = m_trayMenu->findChildren<QMenu*>(Qt::FindDirectChildrenOnly);
    m_trayMenu->clear();
    for (auto* submenu : submenus) {
        submenu->deleteLater();
    }

    auto* toggle =
        m_trayMenu->addAction(shown ? tr("Hide KeeWarden") : tr("Open KeeWarden"), this, &ModernWindow::toggleWindow);
    toggle->setObjectName(QStringLiteral("actionTrayToggle"));

    if (!favorites.isEmpty()) {
        m_trayMenu->addSeparator();
        for (const auto& entry : std::as_const(favorites)) {
            auto title = entry.title.isEmpty() ? tr("(No title)") : entry.title;
            auto* menu = m_trayMenu->addMenu(title.replace(QLatin1Char('&'), QStringLiteral("&&")));
            menu->setObjectName(QStringLiteral("trayFavorite"));
            const auto addCopy = [&](const QString& text, const QString& what) {
                auto* action = menu->addAction(text, this, [this, id = entry.id, what] { copyFromBar(id, what); });
                action->setObjectName(QStringLiteral("actionTrayCopy_%1").arg(what));
            };
            if (!entry.username.isEmpty()) {
                addCopy(tr("Copy Username"), QStringLiteral("username"));
            }
            addCopy(tr("Copy Password"), QStringLiteral("password"));
            if (entry.hasTotp) {
                addCopy(tr("Copy One-Time Code"), QStringLiteral("totp"));
            }
            menu->addSeparator();
            menu->addAction(tr("Show in KeeWarden"), this, [this, id = entry.id] { openEntryFromBar(id); });
        }
    }

    m_trayMenu->addSeparator();
    m_trayMenu->addAction(tr("Copy a New Password"), this, &ModernWindow::generateFromBar)
        ->setObjectName(QStringLiteral("actionTrayGenerate"));
    if (!unlocked && !m_openVaults.isEmpty()) {
        m_trayMenu->addAction(tr("Lock All Vaults"), this, &ModernWindow::lock)
            ->setObjectName(QStringLiteral("actionTrayLockAll"));
    }
    auto* lockAction =
        unlocked ? m_trayMenu->addAction(
                       m_openVaults.isEmpty() ? tr("Lock Vault") : tr("Lock All Vaults"), this, &ModernWindow::lock)
                 : m_trayMenu->addAction(tr("Unlock…"), this, &ModernWindow::unlockFromBar);
    lockAction->setObjectName(unlocked ? QStringLiteral("actionTrayLock") : QStringLiteral("actionTrayUnlock"));
    m_trayMenu->addSeparator();
#ifdef Q_OS_MACOS
    m_trayMenu->addAction(tr("Quit KeeWarden"), this, &ModernWindow::quitApplication);
#else
    m_trayMenu->addAction(m_quitAction);
#endif
}

void ModernWindow::updateBarService()
{
    m_barService->setState(m_session->isUnlocked(), m_path.isEmpty() ? QString() : ModernTheme::vaultName(m_path));
    if (config()->get(Config::GUI_ShowBarWidget).toBool()) {
        if (!m_barService->start()) {
            qWarning("The widget for the bar cannot be reached over the session bus.");
        }
    } else if (m_barService->isRunning()) {
        m_barService->stop();
    }
}

void ModernWindow::setBarOption(int option, bool enabled)
{
    const auto key = static_cast<Config::ConfigKey>(option);
    if (key == Config::GUI_ShowBarWidget && enabled && showWidgetNotice(true)) {
        // It is switched on by the answer
        updateThemeMenu();
        return;
    }
    config()->set(key, enabled);
    const bool reachable =
        config()->get(Config::GUI_ShowTrayIcon).toBool() || config()->get(Config::GUI_ShowBarWidget).toBool();
    if (!reachable) {
        // A hidden app without an icon could not be brought back
        config()->set(key == Config::GUI_OnlyInTray ? Config::GUI_ShowTrayIcon : Config::GUI_OnlyInTray,
                      key == Config::GUI_OnlyInTray && enabled);
    }
    config()->sync();
    if (key == Config::GUI_ShowBarWidget && !enabled) {
        m_barService->stop();
    }
    updateTrayIcon();
    updateThemeMenu();

    if (!enabled) {
        return;
    }
    if (key == Config::GUI_ShowBarWidget && !BarService::isWidgetInstalled()) {
        statusBar()->showMessage(tr("The widget itself is not installed in the Noctalia bar yet."), 6000);
    } else if (key == Config::GUI_OnlyInTray) {
        statusBar()->showMessage(tr("Now choose “Close to Tray” in the menu, or close the window as usual."), 6000);
    }
}

bool ModernWindow::showWidgetNotice(bool turningOn)
{
    if (m_widgetNotice) {
        return true;
    }
    const bool on = config()->get(Config::GUI_ShowBarWidget).toBool();
    const auto seen = config()->get(Config::GUI_BarWidgetNoticeSeen).toStringList();
    if (m_path.isEmpty() || seen.contains(m_path) || (!on && !turningOn) || isHidden() || !BarService::isSupported()) {
        return false;
    }
    const auto path = m_path;
    m_widgetNotice =
        new WidgetNotice(ModernTheme::vaultName(path), turningOn ? tr("Cancel") : tr("Turn Widget Off"), this);
    m_widgetNotice->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_widgetNotice, &QDialog::finished, this, [this, path](int result) {
        m_widgetNotice.clear();
        if (result == QDialog::Accepted) {
            auto known = config()->get(Config::GUI_BarWidgetNoticeSeen).toStringList();
            known.append(path);
            config()->set(Config::GUI_BarWidgetNoticeSeen, known);
            setBarOption(Config::GUI_ShowBarWidget, true);
        } else if (result == WidgetNotice::Refused) {
            setBarOption(Config::GUI_ShowBarWidget, false);
        }
    });
    Sheet::show(m_widgetNotice);
    return true;
}

void ModernWindow::unlockFromBar()
{
    if (m_session->isUnlocked() || m_unlocking) {
        return;
    }
    if (m_path.isEmpty() || (isVisible() && !isMinimized())) {
        bringToFront();
        return;
    }
    showQuickUnlockDialog({});
    m_quickUnlockDialog->setHeading(tr("Unlock Vault"));
}

void ModernWindow::openEntryFromBar(const QUuid& id)
{
    bringToFront();
    if (id.isNull() || !m_session->isUnlocked() || m_editor) {
        return;
    }
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    selectSidebarItem(VaultSession::SmartFilter::AllItems, {}, {}, {});
    updateEntries(id);
}

QString ModernWindow::copyFromBar(const QUuid& id, const QString& what)
{
    const auto answer = [](bool ok, const QString& text) {
        const bool clears = ok && config()->get(Config::Security_ClearClipboard).toBool();
        const QJsonObject object{
            {QStringLiteral("ok"), ok},
            {QStringLiteral("text"), text},
            {QStringLiteral("seconds"), clears ? config()->get(Config::Security_ClearClipboardTimeout).toInt() : 0}};
        return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
    };
    if (!m_session->isUnlocked()) {
        return answer(false, tr("The vault is locked."));
    }
    if (m_session->isBusy()) {
        return answer(false, tr("The vault is being saved. Try again in a moment."));
    }

    QString secret;
    QString done;
    if (what == QLatin1String("username")) {
        secret = m_session->fieldValue(id, EntryAttributes::UserNameKey);
        done = tr("Username copied");
    } else if (what == QLatin1String("password")) {
        secret = m_session->fieldValue(id, EntryAttributes::PasswordKey);
        done = tr("Password copied");
        if (secret.isEmpty()) {
            // A card, a note and the like: the number of the card, or else the first thing in it
            auto fields = m_session->details(id).fields;
            std::stable_partition(fields.begin(), fields.end(), [](const VaultSession::Field& field) {
                return field.key == QLatin1String("Card Number");
            });
            const QStringList others{EntryAttributes::TitleKey, EntryAttributes::UserNameKey, EntryAttributes::URLKey};
            for (const auto& field : fields) {
                const auto value = others.contains(field.key) ? QString() : m_session->fieldValue(id, field.key);
                if (!value.isEmpty()) {
                    secret = value;
                    done = tr("%1 copied").arg(field.label);
                    break;
                }
            }
        }
    } else if (what == QLatin1String("totp")) {
        const auto code = m_session->totpCode(id);
        secret = code.valid ? code.code : QString();
        done = tr("One-time code copied");
    }
    if (secret.isEmpty()) {
        return answer(false, tr("There is nothing to copy."));
    }
    copyWithoutFocus(secret);
    constexpr int MaxRecent = 5;
    m_recentFromBar.removeAll(id);
    m_recentFromBar.prepend(id);
    m_recentFromBar.resize(qMin(m_recentFromBar.size(), MaxRecent));
    return answer(true, done);
}

QString ModernWindow::generateFromBar()
{
    const auto password = VaultSession::generatePassword(VaultSession::defaultPasswordOptions());
    if (!password.isEmpty()) {
        copyWithoutFocus(password);
    }
    const QJsonObject object{
        {QStringLiteral("ok"), !password.isEmpty()},
        {QStringLiteral("text"), password.isEmpty() ? tr("No password could be made.") : tr("New password copied")},
        {QStringLiteral("seconds"),
         config()->get(Config::Security_ClearClipboard).toBool()
             ? config()->get(Config::Security_ClearClipboardTimeout).toInt()
             : 0}};
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QString ModernWindow::listForBar(const QString& query) const
{
    QJsonObject result{{QStringLiteral("unlocked"), m_session->isUnlocked()},
                       {QStringLiteral("busy"), m_session->isBusy() || m_unlocking},
                       {QStringLiteral("vault"), m_path.isEmpty() ? QString() : ModernTheme::vaultName(m_path)}};
    QJsonArray list;
    if (m_session->isUnlocked() && !m_session->isBusy()) {
        constexpr int MaxEntries = 40;
        VaultSession::EntryFilter filter;
        filter.smart = VaultSession::SmartFilter::AllItems;
        filter.query = query.trimmed();
        filter.sort = VaultSession::SortOrder::TitleAsc;
        auto entries = m_session->entries(filter);
        // Without a search: the favorites, what was copied last, then the rest
        const auto rank = [this, &filter](const VaultSession::EntryItem& entry) {
            if (!filter.query.isEmpty() || entry.isFavorite) {
                return 0;
            }
            const auto recent = m_recentFromBar.indexOf(entry.id);
            return static_cast<int>(recent < 0 ? m_recentFromBar.size() + 1 : recent + 1);
        };
        std::stable_sort(
            entries.begin(), entries.end(), [&rank](const auto& a, const auto& b) { return rank(a) < rank(b); });
        for (const auto& entry : std::as_const(entries)) {
            if (list.size() >= MaxEntries) {
                break;
            }
            const int place = rank(entry);
            auto section = QStringLiteral("all");
            if (!filter.query.isEmpty()) {
                section = QStringLiteral("found");
            } else if (place == 0) {
                section = QStringLiteral("favorites");
            } else if (place <= m_recentFromBar.size()) {
                section = QStringLiteral("recent");
            }
            list.append(
                QJsonObject{{QStringLiteral("id"), entry.id.toString(QUuid::WithoutBraces)},
                            {QStringLiteral("title"), entry.title},
                            {QStringLiteral("username"), entry.username},
                            {QStringLiteral("detail"), entry.username.isEmpty() ? entry.subtitle : entry.username},
                            {QStringLiteral("type"), entry.templateId.section(QLatin1Char(':'), 1)},
                            {QStringLiteral("totp"), entry.hasTotp},
                            {QStringLiteral("section"), section}});
        }
        result.insert(QStringLiteral("more"), qMax<qsizetype>(0, entries.size() - list.size()));
    }
    result.insert(QStringLiteral("entries"), list);
    return QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
}

void ModernWindow::toggleWindow()
{
    if (isVisible() && !isMinimized()) {
        hideWindow();
    } else {
        bringToFront();
    }
}

void ModernWindow::quitApplication()
{
    m_explicitQuit = true;
    close();
}

void ModernWindow::trayIconTriggered(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
#ifndef Q_OS_MACOS
    case QSystemTrayIcon::Trigger:
#endif
    case QSystemTrayIcon::MiddleClick:
        toggleWindow();
        break;
    default:
        break;
    }
}

void ModernWindow::minimizeOrHide()
{
    if (isHidden() && isReachableHidden()) {
        // Unlocked from the bar, for example
        return;
    }
    if (config()->get(Config::GUI_MinimizeToTray).toBool() || isOnlyInTray()) {
        hideWindow();
    } else {
        showMinimized();
    }
}

void ModernWindow::hideWindow()
{
    if (isReachableHidden()) {
        if (QGuiApplication::platformName() != QLatin1String("xcb")
            && QGuiApplication::platformName() != QLatin1String("cocoa")) {
            setWindowState(windowState() | Qt::WindowMinimized);
        }
        m_minimizedToSystemTray = true;
        hide();
    } else {
        showMinimized();
    }

#ifdef KPXC_FEATURE_BROWSER
    if (!m_session->isUnlocked()) {
        cancelPendingBrowserUnlock();
    }
#endif

    if (config()->get(Config::Security_LockDatabaseMinimize).toBool() && !unlockedDatabases().isEmpty()) {
        lock();
    }
    rebuildTrayMenu();
}

#ifdef KPXC_FEATURE_SSHAGENT
void ModernWindow::clearSshAgent()
{
    if (!sshAgent()->isEnabled()) {
        return;
    }
    if (sshAgent()->clearAllAgentIdentities()) {
        statusBar()->showMessage(tr("Cleared all keys from SSH Agent."), 4000);
    } else {
        statusBar()->showMessage(sshAgent()->errorString(), 6000);
    }
}

void ModernWindow::addEntryToSshAgent(const QUuid& id)
{
    if (!sshAgent()->isEnabled() || !m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto* rawEntry = m_session->legacyEntry(id);
    const auto db = m_session->legacyDatabase();
    if (!rawEntry || !db) {
        return;
    }
    KeeAgentSettings settings;
    if (!settings.fromEntry(rawEntry) || !settings.keyConfigured()) {
        statusBar()->showMessage(tr("This entry has no SSH key configured."), 4000);
        return;
    }
    OpenSSHKey key;
    const auto keyGuard = qScopeGuard([&key] { key.clearPrivate(); });
    if (settings.toOpenSSHKey(rawEntry, key, true)) {
        if (sshAgent()->addIdentity(key, settings, db->uuid())) {
            statusBar()->showMessage(tr("Added SSH key to agent."), 3000);
            if (!m_editor && m_currentEntryId == id) {
                updateDetail();
            }
        } else {
            statusBar()->showMessage(sshAgent()->errorString(), 6000);
        }
    } else {
        statusBar()->showMessage(settings.errorString(), 6000);
    }
}

void ModernWindow::removeEntryFromSshAgent(const QUuid& id)
{
    if (!sshAgent()->isEnabled() || !m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto* rawEntry = m_session->legacyEntry(id);
    if (!rawEntry || !rawEntry->database()) {
        return;
    }
    KeeAgentSettings settings;
    if (!settings.fromEntry(rawEntry) || !settings.keyConfigured()) {
        statusBar()->showMessage(tr("This entry has no SSH key configured."), 4000);
        return;
    }
    OpenSSHKey key;
    const auto keyGuard = qScopeGuard([&key] { key.clearPrivate(); });
    if (settings.toOpenSSHKey(rawEntry, key, false)) {
        if (sshAgent()->removeIdentity(key)) {
            statusBar()->showMessage(tr("Removed SSH key from agent."), 3000);
            if (!m_editor && m_currentEntryId == id) {
                updateDetail();
            }
        } else {
            statusBar()->showMessage(sshAgent()->errorString(), 6000);
        }
    } else {
        statusBar()->showMessage(settings.errorString(), 6000);
    }
}
#endif

void ModernWindow::updateThemeMenu()
{
    if (m_themeActions) {
        const QSignalBlocker blocker(m_themeActions);
        const auto current = config()->get(Config::GUI_ApplicationTheme).toString();
        for (auto* action : m_themeActions->actions()) {
            const QSignalBlocker actionBlocker(action);
            action->setChecked(action->data().toString() == current);
        }
    }
    if (m_lookActions) {
        for (auto* action : m_lookActions->actions()) {
            const bool glass = action->data().toString() == QLatin1String("glass");
            const bool possible = !glass || Glass::available();
            if (glass) {
                action->setText(possible ? tr("Glass") : tr("Glass (not on this desktop)"));
            }
            action->setEnabled(possible && !config()->isManaged(Config::GUI_ModernLook));
            action->setChecked(glass == Glass::on());
        }
    }
    if (m_alwaysOnTopAction) {
        const QSignalBlocker blocker(m_alwaysOnTopAction);
        m_alwaysOnTopAction->setChecked(config()->get(Config::GUI_AlwaysOnTop).toBool());
    }
    const std::pair<QAction*, Config::ConfigKey> barOptions[] = {{m_trayIconAction, Config::GUI_ShowTrayIcon},
                                                                 {m_barWidgetAction, Config::GUI_ShowBarWidget},
                                                                 {m_onlyInTrayAction, Config::GUI_OnlyInTray}};
    for (const auto& [action, key] : barOptions) {
        if (action) {
            const QSignalBlocker blocker(action);
            action->setChecked(config()->get(key).toBool());
        }
    }
    if (m_allowScreenCaptureAction) {
        const QSignalBlocker blocker(m_allowScreenCaptureAction);
        m_allowScreenCaptureAction->setChecked(m_allowScreenCapture);
        m_allowScreenCaptureAction->setVisible(osUtils->canPreventScreenCapture());
    }
    if (m_compactModeAction) {
        const QSignalBlocker blocker(m_compactModeAction);
        m_compactModeAction->setChecked(config()->get(Config::GUI_CompactMode).toBool());
    }
    if (m_stripedRowsAction) {
        const QSignalBlocker blocker(m_stripedRowsAction);
        m_stripedRowsAction->setChecked(config()->get(Config::GUI_ModernStripedRows).toBool());
        m_stripedRowsAction->setVisible(!Glass::on()); // There are none on glass
    }
}

void ModernWindow::updateActionIcons()
{
    if (m_vaultMenuButton) {
        m_vaultMenuButton->setIcon(icons()->icon(QStringLiteral("database-settings")));
    }
    if (m_generatorButton) {
        m_generatorButton->setIcon(icons()->icon(QStringLiteral("password-generator")));
    }
    if (m_themeMenuButton) {
        m_themeMenuButton->setIcon(icons()->icon(QStringLiteral("ui-appearance")));
    }
    if (m_settingsButton) {
        m_settingsButton->setIcon(icons()->icon(QStringLiteral("configure")));
    }
    if (m_saveButton) {
        m_saveButton->setIcon(icons()->icon(QStringLiteral("document-save")));
    }
    if (m_lockButton) {
        m_lockButton->setIcon(ModernTheme::tintedIcon(icons()->icon(QStringLiteral("database-lock")),
                                                      m_lockButton->iconSize(),
                                                      ModernTheme::colors(QApplication::palette()).dangerText));
    }
    if (m_searchAction) {
        m_searchAction->setIcon(icons()->icon(QStringLiteral("system-search")));
    }
    if (m_openAction) {
        m_openAction->setIcon(icons()->icon(QStringLiteral("document-open")));
    }
    if (m_newDatabaseAction) {
        m_newDatabaseAction->setIcon(icons()->icon(QStringLiteral("document-new")));
    }
    if (m_importAction) {
        m_importAction->setIcon(icons()->icon(QStringLiteral("document-import")));
    }
#ifdef KPXC_FEATURE_BROWSER
    if (m_importPasskeyAction) {
        m_importPasskeyAction->setIcon(icons()->icon(QStringLiteral("document-import")));
    }
#endif
    if (m_saveAsAction) {
        m_saveAsAction->setIcon(icons()->icon(QStringLiteral("document-save")));
    }
    if (m_saveBackupAction) {
        m_saveBackupAction->setIcon(icons()->icon(QStringLiteral("document-save")));
    }
    if (m_dbSettingsAction) {
        m_dbSettingsAction->setIcon(icons()->icon(QStringLiteral("database-settings")));
    }
    if (m_changeKeyAction) {
        m_changeKeyAction->setIcon(icons()->icon(QStringLiteral("database-change-key")));
    }
    if (m_reportsAction) {
        m_reportsAction->setIcon(icons()->icon(QStringLiteral("reports")));
    }
    if (m_manageTemplatesAction) {
        m_manageTemplatesAction->setIcon(icons()->icon(QStringLiteral("entry-edit")));
    }
    if (m_manageTagsAction) {
        m_manageTagsAction->setIcon(icons()->icon(QStringLiteral("tag")));
    }
    if (m_quickAutoTypeAction) {
        m_quickAutoTypeAction->setIcon(icons()->icon(QStringLiteral("auto-type")));
    }
    if (m_exportMenu) {
        m_exportMenu->setIcon(icons()->icon(QStringLiteral("document-export")));
    }
    if (m_aboutAction) {
        m_aboutAction->setIcon(icons()->icon(QStringLiteral("help-about")));
        m_updateAction->setIcon(icons()->icon(QStringLiteral("ui-update")));
#ifdef KPXC_FEATURE_NETWORK
        m_deviceSyncAction->setIcon(icons()->icon(QStringLiteral("ui-share")));
#endif
    }
    if (m_mainMenu) {
        m_generatorAction->setIcon(icons()->icon(QStringLiteral("password-generator")));
        m_settingsAction->setIcon(icons()->icon(QStringLiteral("configure")));
        m_vaultMenu->setIcon(icons()->icon(QStringLiteral("ui-vault")));
        m_syncMenu->setIcon(icons()->icon(QStringLiteral("remote-sync")));
        m_themeMenu->setIcon(icons()->icon(QStringLiteral("ui-appearance")));
        for (auto* action : m_themeMenu->actions()) {
            if (const auto name = action->property("iconName").toString(); !name.isEmpty()) {
                action->setIcon(icons()->icon(name));
            }
        }
    }
}

QPixmap ModernWindow::resolveIcon(int iconNumber, const QUuid& iconUuid, bool expired, IconSize size)
{
    if (!m_session->isUnlocked()) {
        return {};
    }
    const auto colors = ModernTheme::colors(QApplication::palette());
    const auto cacheKey = QStringLiteral("%1|%2|%3|%4|%5")
                              .arg(iconNumber)
                              .arg(iconUuid.toString(QUuid::WithoutBraces))
                              .arg(expired ? 1 : 0)
                              .arg(static_cast<int>(size))
                              .arg(colors.dark ? 1 : 0);
    const auto cached = m_resolvedIconCache.constFind(cacheKey);
    if (cached != m_resolvedIconCache.cend()) {
        return *cached;
    }

    QPixmap resolved;
    if (!iconUuid.isNull()) {
        if (!m_customIconCache.contains(iconUuid)) {
            QPixmap pixmap;
            const auto data = m_session->customIconData(iconUuid);
            if (!data.isEmpty()) {
                pixmap.loadFromData(data);
            }
            m_customIconCache.insert(iconUuid, pixmap);
        }
        if (auto custom = m_customIconCache.value(iconUuid); !custom.isNull()) {
            const int px = databaseIcons()->iconSize(size);
            custom = ModernTheme::fitIcon(custom, px, qApp->devicePixelRatio());
            resolved = expired ? databaseIcons()->applyBadge(custom, DatabaseIcons::Badges::Expired) : custom;
        }
    }
    if (resolved.isNull()) {
        const auto builtin = ModernTheme::fitIcon(
            databaseIcons()->icon(iconNumber, size), databaseIcons()->iconSize(size), qApp->devicePixelRatio());
        resolved = expired ? databaseIcons()->applyBadge(builtin, DatabaseIcons::Badges::Expired) : builtin;
    }
    m_resolvedIconCache.insert(cacheKey, resolved);
    return resolved;
}

QPixmap ModernWindow::resolveEntryListIcon(int iconNumber, const QUuid& iconUuid, bool expired)
{
    if (!m_session->isUnlocked()) {
        return {};
    }
    const auto colors = ModernTheme::colors(QApplication::palette());
    const int targetPx = (m_entryListDelegate && m_entryListDelegate->compactMode()) ? 18 : 24;
    const auto cacheKey = QStringLiteral("list|%1|%2|%3|%4|%5")
                              .arg(iconNumber)
                              .arg(iconUuid.toString(QUuid::WithoutBraces))
                              .arg(expired ? 1 : 0)
                              .arg(targetPx)
                              .arg(colors.dark ? 1 : 0);
    const auto cached = m_resolvedIconCache.constFind(cacheKey);
    if (cached != m_resolvedIconCache.cend()) {
        return *cached;
    }

    const auto base = resolveIcon(iconNumber, iconUuid, expired, IconSize::Medium);
    if (base.isNull()) {
        return {};
    }
    const auto scaled = ModernTheme::fitIcon(base, targetPx, qApp->devicePixelRatio());
    m_resolvedIconCache.insert(cacheKey, scaled);
    return scaled;
}

QWidget* ModernWindow::createUnlockPage()
{
    auto* scroll = new QScrollArea(m_pages);
    scroll->setObjectName(QStringLiteral("unlockScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* page = new QWidget(scroll);
    page->setObjectName(QStringLiteral("unlockViewport"));
    page->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(10, 12, 16, 8);
    layout->addStretch(1);

    auto* card = new QFrame(page);
    card->setObjectName(QStringLiteral("fieldCard"));
    card->setMaximumWidth(460);
    card->setMinimumWidth(400);
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 24, 24, 24);
    cardLayout->setSpacing(12);

    m_unlockTitle = new FittingLabel(tr("Unlock database"), card);
    m_unlockTitle->setObjectName(QStringLiteral("unlockTitle"));
    m_unlockTitle->setTextFormat(Qt::PlainText);
    m_unlockTitle->setProperty("role", QStringLiteral("entryTitle"));
    m_unlockTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    cardLayout->addWidget(m_unlockTitle);

    const auto addFieldGroup = [card, cardLayout](const QString& titleText, QWidget* fieldWidget) {
        auto* box = new QVBoxLayout;
        box->setSpacing(4);
        box->addWidget(label(titleText, card, QStringLiteral("fieldLabel")));
        box->addWidget(fieldWidget);
        cardLayout->addLayout(box);
    };
    const auto addFieldLayout = [card, cardLayout](const QString& titleText, QLayout* fieldLayout) {
        auto* box = new QVBoxLayout;
        box->setSpacing(4);
        box->addWidget(label(titleText, card, QStringLiteral("fieldLabel")));
        box->addLayout(fieldLayout);
        cardLayout->addLayout(box);
    };

    m_status = wrapLabel({}, card, QStringLiteral("infoText"));
    m_status->setObjectName(QStringLiteral("unlockStatusLabel"));
    m_status->setVisible(false);

    m_password = new QLineEdit(card);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setFixedHeight(34);
    m_password->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_keyFile = new QLineEdit(card);
    m_keyFile->setFixedHeight(34);
    m_keyFile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_keyFileBrowseButton = new QPushButton(tr("Browse…"), card);
    m_keyFileBrowseButton->setProperty("role", QStringLiteral("subtleAction"));
    m_keyFileBrowseButton->setFixedHeight(34);
    m_keyFileBrowseButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto* keyRow = new QHBoxLayout;
    keyRow->setSpacing(6);
    keyRow->addWidget(m_keyFile, 1);
    keyRow->addWidget(m_keyFileBrowseButton);

    m_useHardwareKey = new QCheckBox(tr("Use hardware key (YubiKey)"), card);
    m_useHardwareKey->setObjectName(QStringLiteral("unlockUseHardwareKey"));
    m_useHardwareKey->setMinimumHeight(24);
    m_useHardwareKey->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_useHardwareKey->setEnabled(false);

    auto* hwRow = new QHBoxLayout;
    hwRow->setSpacing(6);
    m_hardwareKeyCombo = new QComboBox(card);
    m_hardwareKeyCombo->setObjectName(QStringLiteral("unlockHardwareKeyCombo"));
    m_hardwareKeyCombo->addItem(tr("No hardware keys detected"));
    m_hardwareKeyCombo->setFixedHeight(34);
    m_hardwareKeyCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_hardwareKeyCombo->setEnabled(false);
    m_refreshHardwareKeys = iconButton(tr("Look for hardware keys again"), card, QStringLiteral("refresh"));
    m_refreshHardwareKeys->setObjectName(QStringLiteral("unlockRefreshHardwareKeys"));
    hwRow->addWidget(m_useHardwareKey, 1);
    hwRow->addWidget(m_refreshHardwareKeys);
    // Nothing to choose from until a key is found
    m_hardwareKeyCombo->hide();
    connect(m_hardwareKeyCombo, &QComboBox::currentIndexChanged, this, [this] {
        m_hardwareKeyCombo->setVisible(m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>());
    });

    auto* hwBox = new QVBoxLayout;
    hwBox->setSpacing(6);
    hwBox->addLayout(hwRow);
    hwBox->addWidget(m_hardwareKeyCombo);

    m_unlockButton = new Padlock(card);
    m_unlockButton->setAccessibleName(tr("Unlock"));
    m_unlockButton->setToolTip(tr("Unlock (Enter)"));

    // Only while another vault is still open
    m_lockAllButton = new QPushButton(tr("Lock all"), card);
    m_lockAllButton->setObjectName(QStringLiteral("unlockLockAllButton"));
    m_lockAllButton->setProperty("role", QStringLiteral("linkAction"));
    m_lockAllButton->setToolTip(tr("Lock the vaults that are still open (Ctrl+L)"));
    m_lockAllButton->hide();
    connect(m_lockAllButton, &QPushButton::clicked, this, &ModernWindow::lock);

    addFieldGroup(tr("Password"), m_password);
    cardLayout->addWidget(m_status);
    addFieldLayout(tr("Key file"), keyRow);
    cardLayout->addLayout(hwBox);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(m_unlockButton, 0, Qt::AlignHCenter);
    cardLayout->addWidget(m_lockAllButton, 0, Qt::AlignHCenter);

    // Not an alignment: the height of wrapped text would then be worked out for the width of the whole page
    auto* cardRow = new QHBoxLayout;
    cardRow->addStretch(1);
    cardRow->addWidget(card);
    cardRow->addStretch(1);
    layout->addLayout(cardRow);
    layout->addStretch(1);
    // The menu is where the open vault has it. The same space below keeps the card in the middle if there is room.
    auto* menuRow = new QHBoxLayout;
    menuRow->setContentsMargins(6, 5, 0, 0);
    menuRow->addWidget(createMainMenuButton(page), 0, Qt::AlignLeft);
    layout->insertLayout(0, menuRow);
    layout->addSpacerItem(new QSpacerItem(0, 35, QSizePolicy::Minimum, QSizePolicy::Maximum));
    scroll->setWidget(page);

    connect(m_password, &QLineEdit::returnPressed, m_unlockButton, &QPushButton::click);
    connect(m_password, &QLineEdit::textChanged, this, &ModernWindow::updatePadlock);
    connect(m_keyFile, &QLineEdit::textChanged, this, &ModernWindow::updatePadlock);
    connect(m_useHardwareKey, &QCheckBox::toggled, this, &ModernWindow::updatePadlock);
    connect(m_unlockButton, &QPushButton::clicked, this, [this] { unlock(m_password->text()); });
    connect(m_keyFileBrowseButton, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Select key file"));
        if (!path.isEmpty()) {
            m_keyFile->setText(path);
        }
    });
    connect(m_useHardwareKey, &QCheckBox::toggled, this, [this](bool checked) {
        const bool hasValidKey = m_hardwareKeyCombo && m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>();
        if (m_hardwareKeyCombo) {
            m_hardwareKeyCombo->setEnabled(checked && hasValidKey && !m_path.isEmpty() && !m_session->isUnlocked()
                                           && !m_unlocking);
        }
    });
    connect(m_refreshHardwareKeys, &QPushButton::clicked, this, &ModernWindow::pollHardwareKeys);
    auto* escapeUnlockShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), scroll);
    escapeUnlockShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escapeUnlockShortcut, &QShortcut::activated, this, [this] {
        if (!m_session->isUnlocked()) {
#ifdef KPXC_FEATURE_BROWSER
            if (m_pendingBrowserUnlock) {
                cancelPendingBrowserUnlock();
            }
#endif
            if (m_pendingGlobalAutoType) {
                cancelPendingGlobalAutoType();
            }
        }
    });
    return scroll;
}

QWidget* ModernWindow::createVaultPage()
{
    m_splitter = new QSplitter(m_pages);
    m_splitter->setObjectName(QStringLiteral("modernSplitter"));
    m_splitter->setHandleWidth(1);
    auto* navigation = new QWidget(m_splitter);
    navigation->setObjectName(QStringLiteral("sidebarPane"));
    navigation->setAttribute(Qt::WA_StyledBackground);
    navigation->setMinimumWidth(SidebarMinimum);
    m_sidebar = navigation;
    auto* navLayout = new QVBoxLayout(navigation);
    navLayout->setContentsMargins(10, 12, 10, 8);
    navLayout->setSpacing(8);

    // The open vault: its menu, its name and the lock
    m_vaultBar = new QFrame(navigation);
    m_vaultBar->setObjectName(QStringLiteral("vaultBar"));
    auto* barLayout = new QHBoxLayout(m_vaultBar);
    barLayout->setContentsMargins(5, 0, 5, 0);
    m_vaultBar->setFixedHeight(EntryBar::Height);
    m_vaultBar->setMinimumWidth(1); // Its layout asks for more while it changes
    barLayout->setSpacing(2);
    barLayout->addWidget(createMainMenuButton(m_vaultBar));
    m_vaultSwitch = new QFrame(m_vaultBar);
    m_vaultSwitch->setObjectName(QStringLiteral("vaultSwitch"));
    m_vaultSwitch->installEventFilter(this);
    auto* switchLayout = new QHBoxLayout(m_vaultSwitch);
    switchLayout->setContentsMargins(4, 0, 4, 0);
    switchLayout->setSpacing(2);
    m_vaultText = new QWidget(m_vaultSwitch);
    auto* barText = new QVBoxLayout(m_vaultText);
    barText->setContentsMargins(0, 0, 0, 0);
    barText->setSpacing(1);
    barText->addWidget(m_fileLabel);
    barText->addWidget(m_syncButton);
    switchLayout->addWidget(m_vaultText, 1);
    m_vaultInitial = new QLabel(m_vaultSwitch);
    m_vaultInitial->setObjectName(QStringLiteral("vaultInitial"));
    m_vaultInitial->setTextFormat(Qt::PlainText);
    m_vaultInitial->setAlignment(Qt::AlignCenter);
    m_vaultInitial->setFixedSize(26, 26);
    switchLayout->addWidget(m_vaultInitial);
    barLayout->addWidget(m_vaultSwitch, 1);
    barLayout->addWidget(m_saveButton);
    barLayout->addWidget(m_lockButton);
    navLayout->addWidget(m_vaultBar);

    // The same command as "New Folder…" in the menu of the folders
    m_newGroupButton = new QPushButton(tr("+ Folder"), m_menuControls);
    m_newGroupButton->setObjectName(QStringLiteral("newGroupButton"));

    auto* dropGroups = new GroupDropTreeWidget(navigation);
    m_groups = dropGroups;
    m_groups->setObjectName(QStringLiteral("groupTree"));
    m_groups->setHeaderHidden(true);
    // The narrow sidebar has less room than a list usually takes
    m_groups->setMinimumWidth(1);
    m_groups->header()->setMinimumSectionSize(10);
    m_groups->header()->setStretchLastSection(false);
    m_groups->setTextElideMode(Qt::ElideRight);
    m_groups->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_groups->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_groups->setContextMenuPolicy(Qt::CustomContextMenu);
    m_groups->setRootIsDecorated(false);
    m_groups->setIndentation(16);
    m_groups->setFrameShape(QFrame::NoFrame);
    m_groups->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_groups->setMouseTracking(true);
    m_groups->setItemDelegate(new SidebarDelegate(m_groups));
    m_groups->viewport()->installEventFilter(this);
    dropGroups->setDropCallback(
        [this](const QList<QUuid>& entryIds, SidebarDropTarget target, const QUuid& targetGroupId, const QString& tag) {
            if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
                return;
            }
            switch (target) {
            case SidebarDropTarget::RecycleBin:
                // The dragged ones are the selected ones
                if (entryIds.size() == 1) {
                    deleteOrRecycleEntry(entryIds.first());
                } else {
                    deleteOrRecycleSelectedEntries();
                }
                break;
            case SidebarDropTarget::Tag:
                if (tag.isEmpty()) {
                    showTagsBeside(entryIds);
                } else {
                    applyTagToEntries(entryIds, tag, true);
                }
                break;
            case SidebarDropTarget::Favorites:
                setEntriesFavorite(entryIds, true);
                break;
            case SidebarDropTarget::Group:
                if (entryIds.size() == 1) {
                    moveEntryToGroup(entryIds.first(), targetGroupId);
                } else {
                    moveEntriesToGroup(entryIds, targetGroupId);
                }
                break;
            }
        });
    auto* treeLayout = new QVBoxLayout;
    treeLayout->setSpacing(0);
    treeLayout->addWidget(m_groups, 1);
    navLayout->addLayout(treeLayout, 1);
    new ScrollFade(m_groups);

    // The way back from the narrow sidebar, in the column of the icons
    m_narrowFooter = new NarrowFooter(navigation);
    m_narrowButton = iconButton({}, m_narrowFooter);
    m_narrowButton->setObjectName(QStringLiteral("narrowSidebarButton"));
    m_narrowButton->setProperty(ModernTheme::NarrowProperty, true); // Its tooltip is at the right
    m_narrowButton->setIcon(icons()->icon(QStringLiteral("ui-sidebar-open")));
    m_narrowButton->setToolTip(tr("%1 (F9)").arg(tr("Wide sidebar")));
    m_narrowButton->setAccessibleName(tr("Wide sidebar"));
    connect(m_narrowButton, &QPushButton::clicked, this, [this] { setSidebarNarrow(false); });
    m_narrowFooter->layout()->addWidget(m_narrowButton);
    m_narrowFooter->hide();
    treeLayout->addWidget(m_narrowFooter, 0, Qt::AlignLeft);

    m_sidebarDrag = new SidebarDrag(m_groups);
    connect(m_sidebarDrag, &SidebarDrag::lineMoved, this, &ModernWindow::moveSidebarLine, Qt::QueuedConnection);
    connect(m_sidebarDrag, &SidebarDrag::folderMoved, this, &ModernWindow::moveFolder, Qt::QueuedConnection);

    m_listStack = new QStackedWidget(m_splitter);
    m_listStack->setMinimumWidth(240);
    auto* listPane = new QWidget(m_listStack);
    m_listStack->addWidget(listPane);
    auto* listLayout = new QVBoxLayout(listPane);
    listLayout->setContentsMargins(10, 12, 0, 0); // The scroll bar of the list lies in the margin at the right
    listLayout->setSpacing(10);

    m_newEntryButton = new QPushButton(listPane);
    m_newEntryButton->setAccessibleName(tr("New entry"));
    m_newEntryButton->setIconSize(QSize(16, 16));
    m_newEntryButton->setFixedSize(32, 32);
    m_newEntryButton->setObjectName(QStringLiteral("newEntryButton"));
    m_newEntryButton->setToolTip(tr("New entry (Ctrl+N makes one right away)"));
    m_newEntryButton->setProperty("role", QStringLiteral("primaryAction"));
    buildNewTemplateMenu();

    m_search = new QLineEdit(listPane);
    m_search->setObjectName(QStringLiteral("searchLineEdit"));
    m_search->setPlaceholderText(tr("Search entries"));
    m_search->setAccessibleName(tr("Search entries"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    m_searchAction = m_search->addAction(QIcon(), QLineEdit::LeadingPosition);

    m_searchHelpButton = new QToolButton(m_menuControls);
    m_searchHelpButton->setObjectName(QStringLiteral("searchHelpButton"));
    m_searchHelpButton->setText(QStringLiteral("?"));
    m_searchHelpButton->setToolTip(tr("Search syntax help (F1)"));
    m_searchHelpButton->setAccessibleName(tr("Search syntax help"));
    m_searchHelpButton->setAutoRaise(false);
    auto* helpAction = m_search->addAction(icons()->icon(QStringLiteral("system-help")), QLineEdit::TrailingPosition);
    helpAction->setToolTip(tr("Search syntax help (F1)"));
    connect(helpAction, &QAction::triggered, this, &ModernWindow::toggleSearchHelp);

    auto* searchRow = new QHBoxLayout;
    searchRow->setContentsMargins(2, 0, 12, 0);
    searchRow->setSpacing(8);
    searchRow->addStrut(EntryBar::Height);
    searchRow->addWidget(m_search, 1);
    auto* sortButton = iconButton(tr("Sort"), listPane, QStringLiteral("sort-alphabetical-ascending"));
    sortButton->setObjectName(QStringLiteral("sortButton"));
    sortButton->setProperty("role", QStringLiteral("subtleAction")); // Round and grey, like the star of an entry
    sortButton->setFixedSize(32, 32);
    auto* sortMenu = new ChoiceMenu(sortButton);
    sortMenu->setObjectName(QStringLiteral("sortMenu"));
    connect(sortMenu, &QMenu::aboutToShow, this, [this, sortMenu] {
        sortMenu->clear();
        for (int i = 0; i < m_sortCombo->count(); ++i) {
            auto* action = sortMenu->addChoice(icons()->icon(m_sortCombo->itemData(i, SortIconRole).toString()),
                                               m_sortCombo->itemText(i),
                                               0,
                                               i == m_sortCombo->currentIndex());
            connect(action, &QAction::triggered, m_sortCombo, [this, i] { m_sortCombo->setCurrentIndex(i); });
        }
    });
    sortButton->setMenu(sortMenu);
    Popups::centerBelow(sortMenu, sortButton);
    searchRow->addWidget(sortButton);
    searchRow->addWidget(m_newEntryButton);
    listLayout->addLayout(searchRow);

    // The sidebar says which list it is and how many there are. These two are for screen readers.
    m_listTitle = new QLabel(m_menuControls);
    m_listTitle->setObjectName(QStringLiteral("listTitle"));
    m_listTitle->setTextFormat(Qt::PlainText);
    m_entriesCountLabel = label({}, m_menuControls, QStringLiteral("infoText"));
    m_entriesCountLabel->setObjectName(QStringLiteral("entriesCountLabel"));

    // The sidebar already offers every one of these filters
    m_quickFilterScroll = new QScrollArea(m_menuControls);
    m_quickFilterScroll->setObjectName(QStringLiteral("quickFilterChipScroll"));
    m_quickFilterScroll->setFrameShape(QFrame::NoFrame);
    m_quickFilterScroll->setWidgetResizable(true);
    m_quickFilterScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_quickFilterScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_quickFilterScroll->setFixedHeight(32);

    m_quickFilterContainer = new QWidget(m_quickFilterScroll);
    m_quickFilterContainer->setObjectName(QStringLiteral("quickFilterChipContainer"));
    m_quickFilterLayout = new QHBoxLayout(m_quickFilterContainer);
    m_quickFilterLayout->setContentsMargins(0, 2, 0, 2);
    m_quickFilterLayout->setSpacing(6);
    m_quickFilterLayout->addStretch(1);
    m_quickFilterScroll->setWidget(m_quickFilterContainer);
    if (m_quickFilterScroll->viewport()) {
        m_quickFilterScroll->viewport()->installEventFilter(this);
    }

    m_clearFiltersButton = new QPushButton(tr("Reset"), m_menuControls);
    m_clearFiltersButton->setObjectName(QStringLiteral("clearFiltersButton"));
    m_clearFiltersButton->setProperty("role", QStringLiteral("filterChip"));
    m_clearFiltersButton->setVisible(false);

    m_sortCombo = new QComboBox(m_menuControls);
    m_sortCombo->setObjectName(QStringLiteral("entrySortCombo"));
    m_sortCombo->setAccessibleName(tr("Sort entries"));
    m_sortCombo->addItem(tr("Title (A–Z)"), static_cast<int>(VaultSession::SortOrder::TitleAsc));
    m_sortCombo->addItem(tr("Title (Z–A)"), static_cast<int>(VaultSession::SortOrder::TitleDesc));
    m_sortCombo->addItem(tr("Modified"), static_cast<int>(VaultSession::SortOrder::ModifiedDesc));
    m_sortCombo->addItem(tr("Created"), static_cast<int>(VaultSession::SortOrder::CreatedDesc));
    m_sortCombo->addItem(tr("Folder order"), static_cast<int>(VaultSession::SortOrder::GroupOrder));

    const QStringList sortIcons{QStringLiteral("sort-name-ascending"),
                                QStringLiteral("sort-name-descending"),
                                QStringLiteral("document-edit"),
                                QStringLiteral("sort-created"),
                                QStringLiteral("ui-folder")};
    for (int i = 0; i < m_sortCombo->count(); ++i) {
        m_sortCombo->setItemData(i, sortIcons.value(i), SortIconRole);
    }
    restoreSortOrder();
    const auto collapsed = config()->get(Config::GUI_ModernCollapsedSections).toStringList();
    m_collapsedSections = QSet<QString>(collapsed.cbegin(), collapsed.cend());

    m_entries = new EntryDragListWidget(listPane);
    m_entries->setObjectName(QStringLiteral("entryList"));
    m_entries->setProperty("scrollBarBeside", true);
    m_entries->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_entries->setUniformItemSizes(true);
    m_entries->setFrameShape(QFrame::NoFrame);
    m_entries->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_entries->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_entries->setContextMenuPolicy(Qt::CustomContextMenu);
    m_entries->setMouseTracking(true);
    m_entries->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_entryListDelegate = new EntryListDelegate(m_entries);
    m_entries->setItemDelegate(m_entryListDelegate);
    listLayout->addWidget(m_entries, 1);
    new ScrollFade(m_entries);

    m_detailStack = new QStackedWidget(m_splitter);
    m_detail = new QScrollArea(m_detailStack);
    m_detail->setObjectName(QStringLiteral("detailScroll"));
    m_detail->setWidgetResizable(true);
    m_detail->setFrameShape(QFrame::NoFrame);
    m_detail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    if (m_detail->viewport()) {
        m_detail->viewport()->setObjectName(QStringLiteral("detailViewport"));
    }
    m_editorContainer = new QWidget(m_detailStack);
    auto* editorLayout = new QVBoxLayout(m_editorContainer);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    m_detailStack->setMinimumWidth(340);
    m_detailStack->addWidget(m_detail);
    m_detailStack->addWidget(m_editorContainer);

    m_systemKeyring = new SystemKeyring(this);
    m_systemKeyringView = new SystemKeyringView(m_systemKeyring, this);
    m_listStack->addWidget(m_systemKeyringView->listPane());
    m_detailStack->addWidget(m_systemKeyringView->detailPane());
    connect(m_systemKeyringView, &SystemKeyringView::copyRequested, this, &ModernWindow::copySecretToClipboard);
    connect(m_systemKeyring, &SystemKeyring::changed, this, [this] {
        m_systemKeyringView->refresh();
        if (m_session->isUnlocked()) {
            refreshGroups();
        }
    });

    m_splitter->addWidget(navigation);
    m_splitter->addWidget(m_listStack);
    m_splitter->addWidget(m_detailStack);
    m_splitter->setSizes({220, 310, 610});
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setStretchFactor(2, 1);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->handle(1)->installEventFilter(this);
    m_splitter->handle(2)->installEventFilter(this);
    m_listStack->installEventFilter(this);
    // The glass has its edges there
    connect(m_splitter, &QSplitter::splitterMoved, m_body, qOverload<>(&QWidget::update));
    const auto savedSplitter = config()->get(Config::GUI_ModernSplitterState).toByteArray();
    if (!savedSplitter.isEmpty()) {
        m_splitter->restoreState(savedSplitter);
    }
    m_sidebarSlide = new SidebarSlide(
        {m_sidebar,
         m_groups,
         m_vaultBar,
         m_vaultText,
         m_vaultInitial,
         m_narrowFooter,
         m_narrowButton,
         [dropGroups = static_cast<GroupDropTreeWidget*>(m_groups)] { return dropGroups->pinnedLine(); }},
        [this](int width) { setSidebarWidth(width); },
        [this] {
            m_groups->setProperty(ModernTheme::NarrowProperty, {}); // All of it again, the slide changed sizes
            arrangeSidebar();
            setSidebarWidth(sidebarWidth());
            arrangeSidebar();
        },
        this);
    m_sidebarNarrow = config()->get(Config::GUI_ModernNarrowSidebar).toBool();
    arrangeSidebar();

    connect(m_groups, &QTreeWidget::currentItemChanged, this, &ModernWindow::onGroupChanged);
    m_groups->installEventFilter(this);
    connect(m_groups, &QTreeWidget::itemClicked, this, &ModernWindow::onSidebarItemClicked);
    connect(m_groups, &QWidget::customContextMenuRequested, this, &ModernWindow::showGroupContextMenu);
    connect(m_newGroupButton, &QPushButton::clicked, this, [this] { createGroupInteractive(); });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty()) {
            m_searchDebounceTimer.stop();
            updateEntries({}, false);
        } else if (!config()->get(Config::GUI_SearchWaitForEnter).toBool()) {
            m_searchDebounceTimer.start();
        }
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        m_searchDebounceTimer.stop();
        updateEntries({}, false);
    });
    connect(m_clearFiltersButton, &QPushButton::clicked, this, [this] {
        const QSignalBlocker blockSearch(m_search);
        m_searchDebounceTimer.stop();
        m_search->clear();
        setQuickFilter(QuickFilterKind::All);
    });
    connect(m_sortCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        const auto* name =
            QMetaEnum::fromType<VaultSession::SortOrder>().valueToKey(m_sortCombo->currentData().toInt());
        config()->set(Config::GUI_ModernEntrySortOrder, QString::fromLatin1(name));
        updateEntries({}, false, true);
    });
    connect(m_searchHelpButton, &QToolButton::clicked, this, &ModernWindow::toggleSearchHelp);
    connect(m_entries, &QListWidget::currentItemChanged, this, &ModernWindow::onEntryChanged);
    m_entries->installEventFilter(this);
    connect(m_entries, &QListWidget::itemSelectionChanged, this, &ModernWindow::onEntrySelectionChanged);
    connect(m_entries, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (!item || m_editor || !m_session->isUnlocked() || m_session->isBusy()) {
            return;
        }
        const auto id = item->data(Qt::UserRole).toUuid();
        if (id.isNull()) {
            return;
        }
        if (config()->get(Config::Security_EnableCopyOnDoubleClick).toBool()) {
            auto secret = m_session->fieldValue(id, EntryAttributes::PasswordKey);
            QString status = tr("Password copied to clipboard.");
            if (secret.isEmpty()) {
                secret = m_session->fieldValue(id, EntryAttributes::UserNameKey);
                status = tr("Username copied to clipboard.");
            }
            if (!secret.isEmpty()) {
                copySecretToClipboard(secret, status);
            }
            return;
        }
        startEditEntry(id);
    });
    connect(m_entries, &QWidget::customContextMenuRequested, this, &ModernWindow::showEntryContextMenu);
    connect(m_newEntryButton, &QPushButton::clicked, this, [this] {
        rebuildNewTemplateMenu();
        Popups::openBelow(m_newTemplateMenu, m_newEntryButton);
        m_newEntryButton->setDown(true);
    });

    auto* find = new QShortcut(QKeySequence::Find, listPane);
    connect(find, &QShortcut::activated, this, [this] {
        if (!m_editor) {
            m_search->setFocus();
            m_search->selectAll();
        }
    });
    auto* findF3 = new QShortcut(QKeySequence(Qt::Key_F3), m_splitter);
    connect(findF3, &QShortcut::activated, this, [this] {
        if (m_session->isUnlocked() && !m_editor) {
            m_search->setFocus();
            m_search->selectAll();
        }
    });
    auto* helpF1 = new QShortcut(QKeySequence(Qt::Key_F1), m_splitter);
    connect(helpF1, &QShortcut::activated, this, [this] {
        if (m_session->isUnlocked() && !m_editor) {
            toggleSearchHelp();
        }
    });

    auto* newShortcut = new QShortcut(QKeySequence::New, this);
    connect(newShortcut, &QShortcut::activated, this, &ModernWindow::startNewEntry);

    auto* editShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_E), this);
    connect(editShortcut, &QShortcut::activated, this, [this] {
        if (!m_editor && !m_currentEntryId.isNull()) {
            startEditEntry(m_currentEntryId);
        }
    });

    auto* duplicateShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_D), this);
    connect(duplicateShortcut, &QShortcut::activated, this, [this] {
        if (!m_editor && !m_currentEntryId.isNull()) {
            duplicateEntry(m_currentEntryId);
        }
    });

    auto* copyUserShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_B), m_splitter);
    connect(copyUserShortcut, &QShortcut::activated, this, [this] {
        if (canTriggerEntryShortcut()) {
            const auto user = m_session->fieldValue(m_currentEntryId, EntryAttributes::UserNameKey);
            if (!user.isEmpty()) {
                copySecretToClipboard(user, tr("Username copied to clipboard."));
            }
        }
    });

    auto* copyPasswordShortcut = new QShortcut(QKeySequence::Copy, m_entries);
    copyPasswordShortcut->setContext(Qt::WidgetShortcut);
    connect(copyPasswordShortcut, &QShortcut::activated, this, [this] {
        if (m_session->isUnlocked() && !m_session->isBusy() && !m_editor && !m_currentEntryId.isNull()) {
            const auto pw = m_session->fieldValue(m_currentEntryId, EntryAttributes::PasswordKey);
            if (!pw.isEmpty()) {
                copySecretToClipboard(pw, tr("Password copied to clipboard."));
            }
        }
    });

    auto* copyTotpShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_T), m_splitter);
    connect(copyTotpShortcut, &QShortcut::activated, this, [this] {
        if (canTriggerEntryShortcut()) {
            const auto code = m_session->totpCode(m_currentEntryId);
            if (code.valid) {
                copySecretToClipboard(code.code, tr("One-time password copied to clipboard."));
            }
        }
    });

    auto* copyPasswordTotpShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), m_splitter);
    connect(copyPasswordTotpShortcut, &QShortcut::activated, this, [this] {
        if (canTriggerEntryShortcut()) {
            copyEntryPasswordTotp(m_currentEntryId);
        }
    });

    auto* openUrlShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_U), m_splitter);
    connect(openUrlShortcut, &QShortcut::activated, this, [this] {
        if (canTriggerEntryShortcut()) {
            openEntryUrl(m_currentEntryId);
        }
    });

    auto* copyUrlShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_U), m_splitter);
    connect(copyUrlShortcut, &QShortcut::activated, this, [this] {
        if (canTriggerEntryShortcut()) {
            const auto url = m_session->fieldValue(m_currentEntryId, EntryAttributes::URLKey);
            if (!url.isEmpty()) {
                copySecretToClipboard(url, tr("URL copied to clipboard."));
            }
        }
    });

    const auto bindEntryEditKey = [this](Qt::Key key) {
        auto* shortcut = new QShortcut(QKeySequence(key), m_entries);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, this, [this] {
            if (!m_editor && !m_currentEntryId.isNull()) {
                startEditEntry(m_currentEntryId);
            }
        });
    };
    bindEntryEditKey(Qt::Key_Return);
    bindEntryEditKey(Qt::Key_Enter);
    bindEntryEditKey(Qt::Key_F2);

    auto* deleteShortcut = new QShortcut(QKeySequence(Qt::Key_Delete), m_entries);
    deleteShortcut->setContext(Qt::WidgetShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, [this] {
        if (!m_editor && !selectedEntryIds().isEmpty()) {
            deleteOrRecycleSelectedEntries();
        }
    });

    const auto bindAutoTypeShortcuts = [this](QWidget* scopeWidget) {
        auto* defaultShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_V), scopeWidget);
        defaultShortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(defaultShortcut, &QShortcut::activated, this, [this] {
            if (!m_editor && !m_currentEntryId.isNull()) {
                performEntryAutoType(m_currentEntryId);
            }
        });

        auto* passwordShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V), scopeWidget);
        passwordShortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(passwordShortcut, &QShortcut::activated, this, [this] {
            if (!m_editor && !m_currentEntryId.isNull()) {
                performEntryAutoType(m_currentEntryId, QStringLiteral("{PASSWORD}"));
            }
        });
    };
    bindAutoTypeShortcuts(m_entries);
    bindAutoTypeShortcuts(m_detail);

    // They act on the selected entry, which is out of sight while the system keyring is open
    m_entryShortcuts = m_splitter->findChildren<QShortcut*>(Qt::FindDirectChildrenOnly);
    m_entryShortcuts << editShortcut << duplicateShortcut;

    return m_splitter;
}

void ModernWindow::chooseDatabase()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("Open database"), {}, tr("KeePass databases (*.kdbx)"));
    if (!path.isEmpty()) {
        openDatabase(path);
    }
}

void ModernWindow::createNewDatabase()
{
    if (m_session->isBusy() || m_confirming || !confirmDiscardDraft() || (!staysOpen() && !confirmChanges())) {
        return;
    }
    const auto db = ClassicBridge::runNewDatabaseWizard(this);
    if (db) {
        adoptNewDatabase(db, true);
    }
}

void ModernWindow::importDatabase()
{
    if (m_session->isBusy() || m_confirming || !confirmDiscardDraft() || (!staysOpen() && !confirmChanges())) {
        return;
    }
    const auto db = ClassicBridge::runImportWizard(this);
    if (db) {
        adoptNewDatabase(db, true);
    }
}

// The dialog only checks the name that was typed, so ask again if the added suffix leads to an existing file.
QString ModernWindow::askDatabaseSavePath(const QString& title, const QString& startPath)
{
    auto path = QFileDialog::getSaveFileName(this, title, startPath, tr("KeePass databases (*.kdbx)"));
    const bool complete = path.isEmpty() || path.endsWith(QLatin1String(".kdbx"), Qt::CaseInsensitive);
    if (!complete) {
        path += QLatin1String(".kdbx");
    }
    if (refuseFileOfOpenVault(path)) {
        return {};
    }
    if (complete) {
        return path;
    }
    if (QFileInfo::exists(path)
        && MessageBoxes::question(this,
                                  title,
                                  tr("%1 already exists. Do you want to replace it?").arg(QFileInfo(path).fileName()),
                                  QMessageBox::Yes | QMessageBox::Cancel,
                                  QMessageBox::Cancel)
               != QMessageBox::Yes) {
        return {};
    }
    return path;
}

void ModernWindow::adoptNewDatabase(const QSharedPointer<Database>& database, bool promptSavePath)
{
    if (!database || m_session->isBusy() || m_confirming || isSyncBlockingDatabaseChange()) {
        return;
    }
    if (!leaveCurrentVault()) {
        return;
    }
    updateSession(false);

    QString targetPath;
    if (promptSavePath) {
        targetPath = askDatabaseSavePath(tr("Save database"), {});
    }

    m_path = targetPath;
    m_keyFile->clear();
    QString error;
    if (!m_session->adoptDatabase(database, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    if (!targetPath.isEmpty()) {
        if (!m_session->saveAs(targetPath, &error)) {
            statusBar()->showMessage(tr("Could not save database. %1").arg(error), 5000);
        } else {
            m_path = QFileInfo(targetPath).absoluteFilePath();
            recordRecentDatabase(m_path);
            updateSaveAction();
        }
    }
}

void ModernWindow::recordRecentDatabase(const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!config()->get(Config::RememberLastDatabases).toBool()) {
        config()->remove(Config::LastDatabases);
        refreshRecentDatabases();
        return;
    }
    auto lastDatabases = config()->get(Config::LastDatabases).toStringList();
    lastDatabases.prepend(QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()));
    lastDatabases.removeDuplicates();
    while (lastDatabases.count() > config()->get(Config::NumberOfRememberedLastDatabases).toInt()) {
        lastDatabases.removeLast();
    }
    config()->set(Config::LastDatabases, lastDatabases);
    refreshRecentDatabases();
}

QStringList ModernWindow::knownVaults() const
{
    QStringList vaults;
    if (config()->get(Config::RememberLastDatabases).toBool()) {
        const auto candidates = config()->get(Config::LastDatabases).toStringList();
        for (const auto& candidate : candidates) {
            if (!candidate.isEmpty() && QFileInfo::exists(candidate) && !vaults.contains(candidate)) {
                vaults.append(candidate);
            }
        }
    }
    // What is open can be reached, even without the list or its file
    for (const auto& vault : m_openVaults) {
        if (!vaults.contains(vault.path)) {
            vaults.append(vault.path);
        }
    }
    return vaults;
}

// The name of the vault opens a list as soon as there is another vault to go to
void ModernWindow::setVaultName(const QString& name)
{
    m_fileLabel->setText(name);
    m_vaultInitial->setText(firstLetter(name));
}

void ModernWindow::updateVaultSwitch()
{
    const auto vaults = knownVaults();
    const bool others =
        std::any_of(vaults.cbegin(), vaults.cend(), [this](const auto& path) { return path != m_path; });
    m_canSwitchVault = others;
    const auto switchText = others ? tr("Switch to another vault") : QString();
    m_vaultSwitch->setToolTip(
        !m_sidebarNarrow ? switchText
        : others         ? ModernTheme::plainToolTip(tr("%1: switch to another vault").arg(m_fileLabel->text()))
                         : ModernTheme::plainToolTip(m_fileLabel->text()));
    const auto lockText = m_openVaults.isEmpty() ? tr("Lock vault (Ctrl+L)") : tr("Lock all vaults (Ctrl+L)");
    m_lockButton->setToolTip(lockText);
    m_lockButton->setAccessibleName(lockText);
    m_vaultSwitch->setCursor(others ? Qt::PointingHandCursor : Qt::ArrowCursor);
    m_vaultSwitch->setAttribute(Qt::WA_Hover, others);
    m_vaultSwitch->setProperty("active", others && (m_vaultSwitch->underMouse() || m_vaultSwitchMenu));
    m_vaultBar->setProperty("active", m_vaultSwitch->property("active"));
    m_vaultBar->style()->polish(m_vaultBar);
    m_vaultBar->update();
}

// An open padlock for what needs no password now
QIcon ModernWindow::vaultIcon(const QString& path)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const bool open = (path == m_path && m_session->isUnlocked()) || openVault(path);
    return ModernTheme::tintedIcon(icons()->icon(open ? QStringLiteral("lock-open") : QStringLiteral("database-lock")),
                                   QSize(18, 18),
                                   open ? c.strengthExcellent : c.infoText);
}

void ModernWindow::showVaultSwitchMenu()
{
    if (!m_canSwitchVault || m_vaultSwitchMenu) {
        return;
    }
    auto* menu = new QMenu(m_body);
    menu->setObjectName(QStringLiteral("vaultSwitchMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    auto vaults = knownVaults();
    if (!vaults.contains(m_path)) {
        vaults.prepend(m_path);
    }
    // The order stays the same from one time to the next
    std::sort(vaults.begin(), vaults.end(), [](const auto& a, const auto& b) {
        return ModernTheme::vaultName(a).localeAwareCompare(ModernTheme::vaultName(b)) < 0;
    });
    for (const auto& path : std::as_const(vaults)) {
        const auto name = ModernTheme::vaultName(path);
        const auto same = std::count_if(vaults.cbegin(), vaults.cend(), [&name](const auto& other) {
            return ModernTheme::vaultName(other) == name;
        });
        auto text = same > 1 ? tr("%1 (%2)").arg(name, QFileInfo(path).dir().dirName()) : name;
        text = ModernTheme::plainActionText(text);
        auto* action = menu->addAction(vaultIcon(path), path == m_path ? text + QStringLiteral("\t\u2713") : text);
        action->setObjectName(QStringLiteral("actionSwitchVault"));
        action->setData(path);
        // The question about unsaved changes comes after the menu is gone
        connect(action, &QAction::triggered, this, [this, path] { openDatabase(path); }, Qt::QueuedConnection);
    }
    menu->addSeparator();
    if (!m_openVaults.isEmpty()) {
        for (const auto& path : std::as_const(vaults)) {
            if (path != m_path && !openVault(path)) {
                continue;
            }
            auto* action =
                menu->addAction(icons()->icon(QStringLiteral("database-lock")),
                                tr("Lock “%1”").arg(ModernTheme::plainActionText(ModernTheme::vaultName(path))));
            action->setObjectName(QStringLiteral("actionLockOneVault"));
            action->setData(path);
            connect(action, &QAction::triggered, this, [this, path] { lockOneVault(path); }, Qt::QueuedConnection);
        }
        menu->addSeparator();
    }
    menu->addAction(
        icons()->icon(QStringLiteral("document-open")), tr("Open Another…"), m_openAction, &QAction::trigger);
    m_vaultSwitchMenu = menu;
    connect(menu, &QObject::destroyed, this, &ModernWindow::updateVaultSwitch, Qt::QueuedConnection);
    updateVaultSwitch();
    if (m_sidebarNarrow) {
        Popups::openBeside(menu, m_vaultSwitch);
    } else {
        Popups::openBelow(menu, m_vaultBar);
    }
}

void ModernWindow::rebuildRecentDatabasesMenu()
{
    if (!m_recentMenu) {
        return;
    }
    m_recentMenu->clear();
    const auto existing = knownVaults();
    if (existing.isEmpty()) {
        auto* emptyAction = m_recentMenu->addAction(tr("No recent databases"));
        emptyAction->setEnabled(false);
        return;
    }

    for (int i = 0; i < existing.size(); ++i) {
        const auto& dbPath = existing.at(i);
        auto* action = m_recentMenu->addAction(
            ModernTheme::plainActionText(QStringLiteral("%1 — %2").arg(ModernTheme::vaultName(dbPath), dbPath)));
        action->setObjectName(QStringLiteral("actionRecentDatabase_%1").arg(i));
        action->setToolTip(ModernTheme::plainToolTip(dbPath));
        action->setIcon(vaultIcon(dbPath));
        connect(action, &QAction::triggered, this, [this, dbPath] { openDatabase(dbPath); });
    }
    m_recentMenu->addSeparator();
    auto* clearAction = m_recentMenu->addAction(tr("Clear Recent"), this, &ModernWindow::clearRecentDatabases);
    clearAction->setObjectName(QStringLiteral("actionClearRecentDatabases"));
}

void ModernWindow::refreshRecentDatabases()
{
    if (!m_lockAllButton) {
        return;
    }
    m_lockAllButton->setVisible(!m_openVaults.isEmpty());
    updateVaultSwitch();
}

void ModernWindow::clearRecentDatabases()
{
    config()->remove(Config::LastDatabases);
    refreshRecentDatabases();
    if (m_recentMenu) {
        rebuildRecentDatabasesMenu();
    }
}

void ModernWindow::pollHardwareKeys()
{
    if (m_pollingHardwareKeys) {
        return;
    }
    m_pollingHardwareKeys = true;
    if (m_refreshHardwareKeys) {
        m_refreshHardwareKeys->setEnabled(false);
    }
    if (m_hardwareKeyCombo && !m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>()) {
        const QSignalBlocker comboBlock(m_hardwareKeyCombo);
        m_hardwareKeyCombo->clear();
        m_hardwareKeyCombo->addItem(tr("Checking for hardware keys…"));
    }
    QTimer::singleShot(0, this, [] { YubiKey::instance()->findValidKeysAsync(); });
}

void ModernWindow::onHardwareKeysDetected(bool found)
{
    m_pollingHardwareKeys = false;
    if (m_refreshHardwareKeys) {
        m_refreshHardwareKeys->setEnabled(!m_unlocking);
    }
    if (!m_useHardwareKey || !m_hardwareKeyCombo) {
        if (m_quickUnlockDialog) {
            m_quickUnlockDialog->setHardwareKeys(found ? YubiKey::instance()->foundKeys() : YubiKey::KeyMap{},
                                                 m_rememberedYubiKeySlot);
        }
        return;
    }

    const QSignalBlocker comboBlock(m_hardwareKeyCombo);
    const QSignalBlocker checkBlock(m_useHardwareKey);
    m_hardwareKeyCombo->clear();

    if (!found) {
        m_hardwareKeyCombo->addItem(tr("No hardware keys detected"));
        m_hardwareKeyCombo->setEnabled(false);
        m_useHardwareKey->setChecked(false);
        m_useHardwareKey->setEnabled(false);
        if (m_quickUnlockDialog) {
            m_quickUnlockDialog->setHardwareKeys({}, m_rememberedYubiKeySlot);
        }
        return;
    }

    const auto keys = YubiKey::instance()->foundKeys();
    int selectedIndex = 0;
    bool matchedRemembered = false;
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        m_hardwareKeyCombo->addItem(it.value(), QVariant::fromValue(it.key()));
        if (m_rememberedYubiKeySlot && *m_rememberedYubiKeySlot == it.key()) {
            selectedIndex = m_hardwareKeyCombo->count() - 1;
            matchedRemembered = true;
        }
    }

    const bool hasKeys = m_hardwareKeyCombo->count() > 0;
    const bool allowSelect = hasKeys && !m_path.isEmpty() && !m_session->isUnlocked() && !m_unlocking;
    if (!hasKeys) {
        m_hardwareKeyCombo->addItem(tr("No hardware keys detected"));
        m_useHardwareKey->setChecked(false);
        m_useHardwareKey->setEnabled(false);
        m_hardwareKeyCombo->setEnabled(false);
        if (m_quickUnlockDialog) {
            m_quickUnlockDialog->setHardwareKeys({}, m_rememberedYubiKeySlot);
        }
        return;
    }

    m_hardwareKeyCombo->setCurrentIndex(selectedIndex);
    m_useHardwareKey->setEnabled(allowSelect);
    m_useHardwareKey->setChecked(allowSelect && matchedRemembered);
    m_hardwareKeyCombo->setEnabled(allowSelect && matchedRemembered);
    if (m_quickUnlockDialog) {
        m_quickUnlockDialog->setHardwareKeys(keys, m_rememberedYubiKeySlot);
    }
}

void ModernWindow::setUnlockStatus(const QString& text, bool isError)
{
    if (!m_status) {
        return;
    }
    const auto trimmed = text.trimmed();
    m_status->setText(trimmed);
    m_status->setToolTip({});
    m_status->setProperty("role", isError ? QStringLiteral("errorText") : QStringLiteral("infoText"));
    m_status->style()->unpolish(m_status);
    m_status->style()->polish(m_status);
    m_status->setVisible(!trimmed.isEmpty());
    m_status->updateGeometry();
    if (auto* parent = m_status->parentWidget(); parent && parent->layout()) {
        parent->layout()->invalidate();
        parent->layout()->activate();
    }
}

void ModernWindow::setUnlockBusy(bool busy)
{
    const bool selected = !m_path.isEmpty();
    const bool unlocked = m_session->isUnlocked();
    const bool hasValidHardwareKey = m_hardwareKeyCombo && m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>();
    const bool interactive = !busy && selected && !unlocked;

    if (m_password) {
        m_password->setEnabled(interactive);
    }
    if (m_keyFile) {
        m_keyFile->setEnabled(interactive);
    }
    if (m_keyFileBrowseButton) {
        m_keyFileBrowseButton->setEnabled(interactive);
    }
    if (m_useHardwareKey) {
        m_useHardwareKey->setEnabled(interactive && hasValidHardwareKey);
    }
    if (m_hardwareKeyCombo) {
        m_hardwareKeyCombo->setEnabled(interactive && hasValidHardwareKey && m_useHardwareKey
                                       && m_useHardwareKey->isChecked());
    }
    if (m_refreshHardwareKeys) {
        m_refreshHardwareKeys->setEnabled(!busy && !m_pollingHardwareKeys && !unlocked);
    }
    if (m_unlockButton) {
        m_unlockButton->setEnabled(interactive);
        m_unlockButton->setBusy(busy);
    }
}

// Green as soon as there is something to unlock with
void ModernWindow::updatePadlock()
{
    m_unlockButton->setReady(!m_password->text().isEmpty() || !m_keyFile->text().isEmpty()
                             || m_useHardwareKey->isChecked());
}

void ModernWindow::saveLastDatabase()
{
    if (config()->get(Config::OpenPreviousDatabasesOnStartup).toBool()) {
        if (!m_path.isEmpty()) {
            const auto nativePath = QDir::toNativeSeparators(QFileInfo(m_path).absoluteFilePath());
            config()->set(Config::LastActiveDatabase, nativePath);
            auto openDatabases = config()->get(Config::LastOpenedDatabases).toStringList();
            if (!openDatabases.contains(nativePath)) {
                openDatabases.append(nativePath);
                config()->set(Config::LastOpenedDatabases, openDatabases);
            }
        } else {
            config()->remove(Config::LastActiveDatabase);
        }
    } else {
        config()->remove(Config::LastActiveDatabase);
        config()->remove(Config::LastOpenedDatabases);
    }
}

void ModernWindow::restoreLastDatabase()
{
    if (!config()->get(Config::OpenPreviousDatabasesOnStartup).toBool()) {
        return;
    }
    auto lastActive = config()->get(Config::LastActiveDatabase).toString();
    if (lastActive.isEmpty() || !QFile::exists(lastActive)) {
        const auto openDatabases = config()->get(Config::LastOpenedDatabases).toStringList();
        for (const auto& candidate : openDatabases) {
            if (!candidate.isEmpty() && QFile::exists(candidate)) {
                lastActive = candidate;
                break;
            }
        }
    }
    if ((lastActive.isEmpty() || !QFile::exists(lastActive)) && config()->get(Config::RememberLastDatabases).toBool()) {
        const auto recent = config()->get(Config::LastDatabases).toStringList();
        for (const auto& candidate : recent) {
            if (!candidate.isEmpty() && QFile::exists(candidate)) {
                lastActive = candidate;
                break;
            }
        }
    }
    if (!lastActive.isEmpty() && QFile::exists(lastActive)) {
        openDatabase(lastActive);
    }
}

void ModernWindow::openDatabase(const QString& path, const QString& password, const QString& keyFile)
{
    if (m_session->isBusy() || m_unlocking || m_confirming) {
        return;
    }
    const auto absolutePath = QFileInfo(path).absoluteFilePath();
    if (m_session->isUnlocked() && m_path == absolutePath) {
        return;
    }
    if (m_lockingAll || isSyncBlockingDatabaseChange()) {
        return;
    }
    if (const auto* vault = openVault(absolutePath); vault && vault->session->isBusy()) {
        statusBar()->showMessage(tr("“%1” is being saved. Try again in a moment.").arg(ModernTheme::vaultName(path)),
                                 4000);
        return;
    }
    if (!leaveCurrentVault()) {
        return;
    }
    m_path = absolutePath;
    recordRecentDatabase(m_path);
#ifdef KPXC_FEATURE_FDOSECRETS
    syncFdoSecretsBridge();
#endif

    QString effectiveKeyFile = keyFile;
    m_rememberedYubiKeySlot.reset();
    if (config()->get(Config::RememberLastKeyFiles).toBool()) {
        const auto dbKey = QDir::toNativeSeparators(m_path);
        if (effectiveKeyFile.isEmpty()) {
            const auto lastKeyFiles = config()->get(Config::LastKeyFiles).toHash();
            const auto remembered = lastKeyFiles.contains(dbKey) ? lastKeyFiles.value(dbKey).toString()
                                                                 : lastKeyFiles.value(m_path).toString();
            if (!remembered.isEmpty() && QFile::exists(remembered)) {
                effectiveKeyFile = remembered;
            }
        }
        const auto lastCr = config()->get(Config::LastChallengeResponse).toHash();
        const auto rawSlot = lastCr.contains(dbKey) ? lastCr.value(dbKey).toString() : lastCr.value(m_path).toString();
        const auto parts = rawSlot.split(QLatin1Char(':'));
        if (parts.size() > 1) {
            bool okSerial = false;
            bool okSlot = false;
            const uint serial = parts.at(0).toUInt(&okSerial);
            const int slot = parts.at(1).toInt(&okSlot);
            if (okSerial && okSlot) {
                m_rememberedYubiKeySlot = YubiKeySlot(serial, slot);
            }
        }
    }

    m_keyFile->setText(effectiveKeyFile);
    if (returnToOpenVault(absolutePath)) {
        return;
    }
    updateSession(false);
    m_password->setFocus();
    if (!password.isNull() || !keyFile.isEmpty()) {
        unlock(password);
    } else {
        QTimer::singleShot(0, this, &ModernWindow::pollHardwareKeys);
    }
}

void ModernWindow::unlock(const QString& password)
{
    QSharedPointer<ChallengeResponseKey> crKey;
    if (m_useHardwareKey && m_useHardwareKey->isChecked() && m_hardwareKeyCombo
        && m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>()) {
        crKey = QSharedPointer<ChallengeResponseKey>::create(m_hardwareKeyCombo->currentData().value<YubiKeySlot>());
    }
    const auto keyFile = m_keyFile ? m_keyFile->text() : QString();
    unlockWithCredentials(password, keyFile, crKey, false);
}

bool ModernWindow::unlockWithCredentials(const QString& password,
                                         const QString& keyFile,
                                         const QSharedPointer<ChallengeResponseKey>& crKey,
                                         bool fromQuickDialog)
{
    if (m_session->isBusy() || m_unlocking) {
        return false;
    }
    const auto dbPath = m_path;
    QString error;

    m_unlocking = true;
    setUnlockBusy(true);
    // The padlock shows that it works. A line of text would only make the page jump.
    if (!m_status->isHidden()) {
        setUnlockStatus(tr("Unlocking database…"), false);
    }
    if (fromQuickDialog && m_quickUnlockDialog) {
        m_quickUnlockDialog->setBusy(true, tr("Unlocking database…"));
    }
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    const bool opened = m_session->unlock(dbPath, password, keyFile, &error, crKey);
    m_showingTouchPrompt = false;
    m_unlocking = false;
    setUnlockBusy(false);

    if (!opened) {
        // The engine says it in three lines and in terms of the file. The usual reason is a typo.
        const auto wrongKey = [&error](const char* reader) {
            return error.contains(
                QCoreApplication::translate(reader,
                                            "Invalid credentials were provided, please try again.\n"
                                            "If this reoccurs, then your database file may be corrupt."));
        };
        const bool typo = wrongKey("Kdbx4Reader") || wrongKey("Kdbx3Reader") || wrongKey("KeePass1Reader");
        const auto details = error;
        if (typo) {
            error = tr("Wrong password or key file. Please try again.");
        }
        setUnlockStatus(error, true);
        m_unlockButton->refuse();
        m_status->setToolTip(typo ? details : QString());
        if (fromQuickDialog && m_quickUnlockDialog) {
            m_quickUnlockDialog->setError(error);
        } else if (m_password) {
            m_password->setFocus();
            m_password->selectAll();
        }
        return false;
    }

    if (m_password) {
        m_password->clear();
    }
    if (fromQuickDialog && m_keyFile) {
        m_keyFile->setText(keyFile);
    }
    if (fromQuickDialog && m_quickUnlockDialog) {
        m_quickUnlockDialog->setBusy(false);
    }
    closeQuickUnlockDialog();
    setUnlockStatus({}, false);
    if (!dbPath.isEmpty() && config()->get(Config::RememberLastKeyFiles).toBool()) {
        const auto dbKey = QDir::toNativeSeparators(QFileInfo(dbPath).absoluteFilePath());
        auto lastKeyFiles = config()->get(Config::LastKeyFiles).toHash();
        lastKeyFiles.remove(dbKey);
        lastKeyFiles.remove(dbPath);
        if (!keyFile.isEmpty()) {
            lastKeyFiles.insert(dbKey, QDir::toNativeSeparators(keyFile));
        }
        config()->set(Config::LastKeyFiles, lastKeyFiles);

        auto lastChallengeResponse = config()->get(Config::LastChallengeResponse).toHash();
        lastChallengeResponse.remove(dbKey);
        lastChallengeResponse.remove(dbPath);
        if (crKey) {
            const auto slot = crKey->slotData();
            lastChallengeResponse.insert(dbKey, QStringLiteral("%1:%2").arg(slot.first).arg(slot.second));
        }
        config()->set(Config::LastChallengeResponse, lastChallengeResponse);
    }

    const bool wasBrowserUnlock = std::exchange(m_pendingBrowserUnlock, false);
    if (wasBrowserUnlock && m_frontendHost) {
        m_frontendHost->emitDatabaseUnlockFinished(true);
    }

    const bool wasGlobalAutoType = m_pendingGlobalAutoType;
    if (m_pendingGlobalAutoType) {
        const auto search = m_pendingGlobalAutoTypeSearch;
        m_pendingGlobalAutoType = false;
        m_pendingGlobalAutoTypeSearch.clear();
        m_relockAfterAutoType = config()->get(Config::Security_RelockAutoType).toBool();
        QTimer::singleShot(0, this, [this, search] {
            if (m_session->isUnlocked()) {
                if (auto db = m_session->legacyDatabase()) {
                    autoType()->performGlobalAutoType({db}, search);
                } else {
                    m_relockAfterAutoType = false;
                }
            } else {
                m_relockAfterAutoType = false;
            }
        });
    }

    if (!wasBrowserUnlock && !wasGlobalAutoType && config()->get(Config::MinimizeAfterUnlock).toBool()) {
        minimizeOrHide();
    }
    return true;
}

VaultSession* ModernWindow::createSession()
{
    auto* session = new VaultSession(this);
    connect(session, &VaultSession::unlockedChanged, this, [this, session](bool unlocked) {
        if (session == m_session) {
            updateSession(unlocked);
        } else if (!unlocked) {
            openVaultLocked(session);
        }
    });
    connect(session, &VaultSession::recoveryCopyFinished, this, [this](const QString& path, const QString& error) {
        const auto note =
            path.isEmpty()
                ? tr("The database locked with unsaved changes, and a recovery copy could not be written: %1")
                      .arg(error)
                : tr("The database locked with unsaved changes. They are in an encrypted copy that opens the same way "
                     "as the original: %1")
                      .arg(QDir::toNativeSeparators(path));
        if (m_session->isUnlocked()) {
            // Another vault is on screen
            statusBar()->showMessage(note, 20000);
            return;
        }
        // One for each vault that was locked
        m_recoveryNotes << note;
        setUnlockStatus(m_recoveryNotes.join(QLatin1Char('\n')), true);
    });
    return session;
}

// The vault that is shown comes first
QList<QSharedPointer<Database>> ModernWindow::unlockedDatabases() const
{
    QList<QSharedPointer<Database>> databases;
    if (auto db = m_session->legacyDatabase()) {
        databases.append(db);
    }
    for (const auto& vault : m_openVaults) {
        if (auto db = vault.session->legacyDatabase()) {
            databases.append(db);
        }
    }
    return databases;
}

// The file of an unlocked vault is not a place to write another one to
bool ModernWindow::refuseFileOfOpenVault(const QString& path)
{
    if (!openVault(path)) {
        return false;
    }
    statusBar()->showMessage(tr("“%1” is open. Lock it before you replace its file.").arg(ModernTheme::vaultName(path)),
                             6000);
    return true;
}

ModernWindow::OpenVault* ModernWindow::openVault(const QString& path)
{
    const auto real = [](const QString& file) {
        const QFileInfo info(file);
        return info.exists() ? info.canonicalFilePath() : info.absoluteFilePath();
    };
    const auto wanted = path.isEmpty() ? QString() : real(path);
    const auto found = std::find_if(m_openVaults.begin(), m_openVaults.end(), [&](const auto& vault) {
        return !wanted.isEmpty() && real(vault.path) == wanted;
    });
    return found != m_openVaults.end() ? &*found : nullptr;
}

bool ModernWindow::staysOpen() const
{
    return m_session->isUnlocked() && !m_session->filePath().isEmpty()
           && !config()->get(Config::Security_LockDatabaseOnSwitch).toBool();
}

// Before another vault is shown. False when the user would rather stay.
bool ModernWindow::leaveCurrentVault()
{
    if (!confirmDiscardDraft()) {
        return false;
    }
    const bool keepOpen = staysOpen();
    if (keepOpen && m_session->hasChanges() && config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        // The save that was about to happen. When it fails, the vault keeps its changes and still asks later.
        save();
    }
    if (m_session->isBusy() || (!keepOpen && !confirmChanges())) {
        return false;
    }
    // Saving lets other things happen, such as a lock
    closeCurrentDatabase(keepOpen && m_session->isUnlocked());
    return true;
}

// The session goes on as it is, only without the window. From here on it saves and watches its file by itself.
void ModernWindow::setCurrentVaultAside()
{
    const auto db = m_session->legacyDatabase();
    if (m_connectedDatabase) {
        disconnect(m_connectedDatabase, nullptr, this, nullptr);
        m_connectedDatabase = nullptr;
    }
    // KeeShare goes on with it
    m_keeShareDatabase.reset();

    auto* session = m_session;
    OpenVault vault;
    vault.path = m_path;
    vault.session = session;
    vault.watcher = new QObject(session);
    connect(db.data(), &Database::modified, vault.watcher, [this, session] {
        QTimer::singleShot(0, session, [this, session] { saveOpenVault(session); });
    });
    connect(db.data(), &Database::databaseFileChanged, vault.watcher, [this, session] {
        for (auto& open : m_openVaults) {
            if (open.session == session) {
                open.fileChanged = true;
            }
        }
    });
    m_openVaults.append(vault);
    m_session = createSession();
}

bool ModernWindow::returnToOpenVault(const QString& path)
{
    const auto* found = openVault(path);
    if (!found) {
        return false;
    }
    const auto vault = *found;
    m_openVaults.removeIf([&vault](const auto& open) { return open.session == vault.session; });
    delete vault.watcher;
    m_session->deleteLater();
    m_session = vault.session;
    m_path = vault.path;
    m_keeShareDatabase = m_session->legacyDatabase();
    m_session->invalidateSnapshot();
    // It was open all the time: its SSH keys are there, and nothing has been unlocked
    m_wasUnlocked = true;
    // Straight there, without the doors
    m_vaultPicture = {};
    m_pages->setCurrentIndex(1);
    updateSession(true);
    if (m_frontendHost) {
        m_frontendHost->emitActiveDatabaseChanged();
    }
    if (vault.fileChanged) {
        QTimer::singleShot(0, m_session, [this, session = m_session] {
            if (session == m_session) {
                handleDatabaseFileChanged(false);
            }
        });
    }
    return true;
}

// A change that did not come from this window, such as a login that the browser has saved
void ModernWindow::saveOpenVault(VaultSession* session)
{
    const auto known = std::find_if(
        m_openVaults.cbegin(), m_openVaults.cend(), [session](const auto& vault) { return vault.session == session; });
    if (known != m_openVaults.cend() && session->isBusy()) {
        QTimer::singleShot(200, session, [this, session] { saveOpenVault(session); });
        return;
    }
    if (known == m_openVaults.cend() || !session->hasChanges()
        || !config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        return;
    }
    const auto name = ModernTheme::vaultName(known->path);
    QString error;
    if (!session->save(&error)) {
        statusBar()->showMessage(tr("Could not save “%1”. %2").arg(name, error), 8000);
    }
}

void ModernWindow::lockOneVault(const QString& path)
{
    if (openVault(path)) {
        lockOpenVaults(true, path);
    } else if (path == m_path) {
        lockCurrentVault();
    }
}

void ModernWindow::lockOpenVaults(bool keepUnsaved, const QString& onlyPath)
{
    // Saving lets other things happen, but no vault may come back to the window meanwhile
    QScopedValueRollback<bool> locking(m_lockingAll, true);
    const auto vaults = m_openVaults;
    for (const auto& vault : vaults) {
        const QPointer<VaultSession> session = vault.session;
        const auto db = session ? session->legacyDatabase().toWeakRef() : QWeakPointer<Database>();
        if (!db || (!onlyPath.isEmpty() && vault.path != onlyPath)) {
            continue;
        }
#ifdef KPXC_FEATURE_SSHAGENT
        sshAgent()->databaseLocked(db.toStrongRef());
#endif
        if (keepUnsaved && session->hasChanges() && !session->isBusy()
            && (config()->get(Config::AutoSaveOnExit).toBool()
                || config()->get(Config::AutoSaveAfterEveryChange).toBool())) {
            // When this fails, the changes go to a recovery copy
            session->save(nullptr);
        }
        if (auto shared = db.toStrongRef()) {
            KeeShare::instance()->connectDatabase({}, shared);
        }
        if (session) {
            session->lock(keepUnsaved);
        }
    }
}

void ModernWindow::openVaultLocked(VaultSession* session)
{
    m_openVaults.removeIf([session](const auto& vault) { return vault.session == session; });
    session->deleteLater();
    if (!m_session->isUnlocked()) {
        refreshRecentDatabases();
    }
    updateVaultSwitch();
    rebuildTrayMenu();
}

// Before the app quits
bool ModernWindow::confirmOpenVaults()
{
    const auto vaults = m_openVaults;
    for (const auto& vault : vaults) {
        const QPointer<VaultSession> session = vault.session;
        if (!session || !session->isUnlocked()) {
            continue;
        }
        if (session->isBusy()) {
            return false;
        }
        if (!session->hasChanges()) {
            continue;
        }
        const auto name = ModernTheme::vaultName(vault.path);
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice = MessageBoxes::question(this,
                                                   tr("Unsaved changes"),
                                                   tr("Save changes to “%1”?").arg(name),
                                                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                                   QMessageBox::Save);
        if (choice == QMessageBox::Discard || !session || !session->isUnlocked()) {
            continue;
        }
        QString error;
        if (choice != QMessageBox::Save) {
            return false;
        }
        if (!session->save(&error) && session && session->hasChanges()) {
            statusBar()->showMessage(tr("Could not save “%1”. %2").arg(name, error), 8000);
            return false;
        }
    }
    return true;
}

// Everything that is open, whichever vault is shown
void ModernWindow::lock()
{
    lockCurrentVault();
    lockOpenVaults(true);
}

void ModernWindow::lockCurrentVault()
{
    LargeTypeView::closeAll();
    Sheet::endFloating();
    if (m_session->isUnlocked() && Curtain::isWanted(m_body)) {
        m_vaultPicture = Curtain::picture(m_body);
    }
    // Keep what was typed: the draft becomes part of the database, which is saved or copied below.
    const bool hadDraft = m_editor && m_editor->isDirty();
    const bool draftLost = hadDraft && !commitEdit();
    m_externalMutationTimer.stop();
    m_searchDebounceTimer.stop();
    m_syncAgeTimer.stop();
    m_rootPopCandidate = nullptr;
    m_activeTemplateId.clear();
    m_quickFilter = QuickFilterKind::All;
    m_quickFilterTemplateId.clear();
    m_lastSyncError.clear();
    m_lastSyncErrorProfile.clear();
    hideSyncBanner();
    m_autoSavePending = false;
    ++m_healthScanGeneration;
    m_healthScanActive = false;
    ++m_fileHashGeneration;
    cancelPendingEntryUpdates();
    m_pendingReload = false;
    m_pendingReloadTriggeredBySave = false;
    m_pendingGlobalAutoType = false;
    m_relockAfterAutoType = false;
    m_pendingGlobalAutoTypeSearch.clear();
    closeQuickUnlockDialog();
    AutoTypeQuickDialog::clearRecentState();
    if (std::exchange(m_pendingBrowserUnlock, false) && m_frontendHost) {
        m_frontendHost->emitDatabaseUnlockFinished(false);
    }
    dismissVaultDialogsOnLock();
    cancelEdit(true);
    m_totpTimer.stop();
    m_totpEntryId = QUuid();
    m_totpCodeLabel = nullptr;
    m_totpProgress = nullptr;
    m_customIconCache.clear();
    m_resolvedIconCache.clear();
    delete m_detail->takeWidget();

    m_password->clear();
    clipboard()->clearCopiedText();
    if (m_session->isBusy()) {
        updateSession(false);
    } else if (m_session->hasChanges() && !m_session->filePath().isEmpty()
               && (config()->get(Config::AutoSaveOnExit).toBool()
                   || config()->get(Config::AutoSaveAfterEveryChange).toBool())) {
        save();
    }
#ifdef KPXC_FEATURE_SSHAGENT
    if (auto db = m_session->legacyDatabase()) {
        sshAgent()->databaseLocked(db);
    }
#endif
    if (m_searchHelpPopup) {
        m_searchHelpPopup->hide();
    }
    syncKeeShareDatabase({});
    m_session->lock(true);
    if (draftLost) {
        setUnlockStatus(tr("The database locked while an entry was being edited. That entry could not be saved."),
                        true);
    }
}

// Ends the current session before another database takes its place. Applies the same cleanup as lock().
void ModernWindow::closeCurrentDatabase(bool keepOpen)
{
    if (m_session->isUnlocked() && Curtain::isWanted(m_body)) {
        m_vaultPicture = Curtain::picture(m_body);
    }
    m_password->clear();
    clipboard()->clearCopiedText();
    m_externalMutationTimer.stop();
    m_searchDebounceTimer.stop();
    m_autoSavePending = false;
    ++m_healthScanGeneration;
    m_healthScanActive = false;
    ++m_fileHashGeneration;
    cancelPendingEntryUpdates();
    m_pendingReload = false;
    m_pendingReloadTriggeredBySave = false;
    m_pendingGlobalAutoType = false;
    m_relockAfterAutoType = false;
    m_pendingGlobalAutoTypeSearch.clear();
    closeQuickUnlockDialog();
    AutoTypeQuickDialog::clearRecentState();
    if (std::exchange(m_pendingBrowserUnlock, false) && m_frontendHost) {
        m_frontendHost->emitDatabaseUnlockFinished(false);
    }
    if (m_session->isUnlocked()) {
        dismissVaultDialogsOnLock();
    }
    if (m_searchHelpPopup) {
        m_searchHelpPopup->hide();
    }
    if (keepOpen) {
        cancelEdit(true);
        setCurrentVaultAside();
        return;
    }
#ifdef KPXC_FEATURE_SSHAGENT
    if (auto db = m_session->legacyDatabase()) {
        sshAgent()->databaseLocked(db);
    }
#endif
    syncKeeShareDatabase({});
    m_session->lock();
}

// A reload replaces the Database object, so changes made in these dialogs would be lost without notice.
bool ModernWindow::closeStaleDatabaseDialogs()
{
    bool closedAny = false;
    for (const auto& dialog : {m_dbSettingsDialog, m_reportsDialog, m_htmlExportDialog}) {
        if (dialog) {
            closedAny = true;
            dialog->reject();
        }
        if (dialog) {
            dialog->close();
            dialog->deleteLater();
        }
    }
    m_dbSettingsDialog.clear();
    m_reportsDialog.clear();
    m_htmlExportDialog.clear();
    return closedAny;
}

bool ModernWindow::isSyncBlockingDatabaseChange()
{
    if (m_syncing) {
        statusBar()->showMessage(tr("Wait for the current sync or merge to finish."), 5000);
    }
    return m_syncing;
}

void ModernWindow::updateClearSearchTimer()
{
    const int minutes = config()->get(Config::Security_ClearSearchTimeout).toInt();
    if (config()->get(Config::Security_ClearSearch).toBool() && minutes > 0) {
        m_clearSearchTimer.start(minutes * 60000);
    } else {
        m_clearSearchTimer.stop();
    }
}

void ModernWindow::dismissVaultDialogsOnLock()
{
    for (auto* menu : findChildren<QMenu*>()) {
        if (menu && menu->isVisible()) {
            menu->close();
        }
    }

    if (m_widgetNotice) {
        m_widgetNotice->reject();
    }
    if (m_generatorDialog) {
        if (auto* panel = m_generatorDialog->findChild<PasswordGeneratorPanel*>()) {
            panel->clearSecrets();
        }
        m_generatorDialog->reject();
    }

    Attachments::forgetPictures();
    emit vaultLocking();

    const auto isAppLevelDialog = [this](const QWidget* widget) {
        for (const QWidget* cur = widget; cur && cur != this; cur = cur->parentWidget()) {
            if (cur == m_appSettingsDialog || cur == m_aboutDialog) {
                return true;
            }
        }
        return false;
    };

    const auto rawDialogs = findChildren<QDialog*>();
    QList<QPointer<QDialog>> dialogGuards;
    dialogGuards.reserve(rawDialogs.size());
    for (auto* dlg : rawDialogs) {
        if (dlg && !isAppLevelDialog(dlg)) {
            dialogGuards.append(QPointer<QDialog>(dlg));
        }
    }

    // Unwind innermost nested modal dialogs first before closing outer dialogs.
    for (int i = dialogGuards.size() - 1; i >= 0; --i) {
        QDialog* dlg = dialogGuards.at(i).data();
        if (!dlg) {
            continue;
        }
        for (auto* edit : dlg->findChildren<QPlainTextEdit*>()) {
            edit->clear();
        }
        for (auto* line : dlg->findChildren<QLineEdit*>()) {
            if (line->echoMode() != QLineEdit::Normal) {
                line->clear();
            }
        }
        const bool deleteOnClose = dlg->testAttribute(Qt::WA_DeleteOnClose);
        QPointer<QDialog> stillAlive(dlg);
        dlg->reject();
        if (deleteOnClose && stillAlive) {
            stillAlive->close();
        }
    }

    const QWidget* activeModal = QApplication::activeModalWidget();
    if (!activeModal) {
        activeModal = Sheet::active();
    }
    const auto safeDeleteTracked = [activeModal](QPointer<QDialog>& tracked) {
        if (!tracked) {
            return;
        }
        bool modalInside = false;
        for (const QWidget* cur = activeModal; cur; cur = cur->parentWidget()) {
            if (cur == tracked.data()) {
                modalInside = true;
                break;
            }
        }
        if (modalInside) {
            tracked->close();
            tracked->deleteLater();
        } else {
            delete tracked.data();
        }
    };

    safeDeleteTracked(m_dbSettingsDialog);
    safeDeleteTracked(m_reportsDialog);
    safeDeleteTracked(m_totpQrDialog);
    safeDeleteTracked(m_htmlExportDialog);
    Sheet::endFloating();
}

bool ModernWindow::save()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy()) {
        return false;
    }
    if (m_session->filePath().isEmpty()) {
        return saveAs();
    }
    if (!m_session->hasChanges()) {
        return false;
    }
    QString error;
    m_saveButton->setEnabled(false);
    m_lockButton->startSaving();
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    const auto saved = m_session->save(&error);
    m_lockButton->finishSaving(saved);
    m_saveFailed = !saved;
    if (saved) {
        refreshCurrentDbFileHash();
    }
    updateSaveAction();
    if (saved) {
        // The disk in the lock button says it
        statusBar()->clearMessage();
    } else {
        statusBar()->showMessage(tr("Could not save database. %1").arg(error));
    }
    return saved;
}

bool ModernWindow::saveAs()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy()) {
        return false;
    }
    const auto path = askDatabaseSavePath(tr("Save database as"), m_path);
    if (path.isEmpty()) {
        return false;
    }

    QString error;
    m_lockButton->startSaving();
    const auto saved = m_session->saveAs(path, &error);
    m_lockButton->finishSaving(saved);
    if (saved) {
        m_path = QFileInfo(path).absoluteFilePath();
        recordRecentDatabase(m_path);
#ifdef KPXC_FEATURE_FDOSECRETS
        syncFdoSecretsBridge();
#endif
        const auto labelText = ModernTheme::vaultName(m_path);
        setWindowTitle(tr("%1[*] — KeeWarden").arg(labelText));
        setVaultName(labelText);
        setProperty("vaultPath", m_path);
        updateVaultSwitch();
        updateSaveAction();
        refreshRemoteSyncContext();
    } else {
        statusBar()->showMessage(tr("Could not save database. %1").arg(error), 5000);
    }
    return saved;
}

void ModernWindow::scheduleAutoSave()
{
    if (!config()->get(Config::AutoSaveAfterEveryChange).toBool() || m_autoSavePending) {
        return;
    }
    m_autoSavePending = true;
    m_autoSaveListDeadline.setRemainingTime(AutoSaveListWaitMs);
    QTimer::singleShot(0, this, &ModernWindow::runAutoSave);
}

void ModernWindow::runAutoSave()
{
    // Entries cannot be read during a save. Let the list show the change first, but never hold the save back for long.
    if (m_entriesUpdating && !m_autoSaveListDeadline.hasExpired()) {
        QTimer::singleShot(AutoSaveListPollMs, this, &ModernWindow::runAutoSave);
        return;
    }
    m_autoSavePending = false;
    if (!m_session->isUnlocked() || m_session->isBusy() || m_confirming || !m_session->hasChanges()
        || m_session->filePath().isEmpty()) {
        return;
    }
    if (!config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        return;
    }
    save();
}

bool ModernWindow::confirmChanges()
{
    if (!m_session->hasChanges()) {
        return true;
    }
    QScopedValueRollback<bool> confirming(m_confirming, true);
    const auto choice = MessageBoxes::question(this,
                                               tr("Unsaved changes"),
                                               tr("Save the changes to “%1”?").arg(ModernTheme::vaultName(m_path)),
                                               QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                               QMessageBox::Save);
    return !m_session->hasChanges() || choice == QMessageBox::Discard || (choice == QMessageBox::Save && save());
}

bool ModernWindow::confirmDiscardDraft()
{
    if (!m_editor) {
        return true;
    }
    if (!m_editor->isDirty()) {
        cancelEdit(true);
        return true;
    }
    QScopedValueRollback<bool> confirming(m_confirming, true);
    const auto choice = MessageBoxes::question(this,
                                               tr("Unsaved entry draft"),
                                               tr("Save changes to this entry?"),
                                               QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                               QMessageBox::Save);
    if (choice == QMessageBox::Save) {
        const bool taken = commitEdit();
        // Saved means saved: no second question about the vault. If that fails, the vault still asks.
        if (taken && m_session->hasChanges() && !m_session->isBusy() && !m_session->filePath().isEmpty()) {
            save();
        }
        return taken;
    }
    if (choice == QMessageBox::Discard) {
        cancelEdit(true);
        return true;
    }
    return false;
}

void ModernWindow::syncWithRemote(const QString& profileName)
{
    const QString targetProfile = profileName;
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_syncing) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    ClassicBridge::RemoteSyncResult result;
    const auto shareDb = m_session->legacyDatabase();
    const auto isSessionValid = [this, shareDb] {
        return m_session->isUnlocked() && m_session->legacyDatabase() == shareDb;
    };
    {
        QScopedValueRollback<bool> syncGuard(m_syncing, true);
        m_lastSyncError.clear();
        m_lastSyncErrorProfile.clear();
        m_activeSyncProfile = targetProfile;
        m_activeSyncStage = tr("Syncing…");
        const auto clearActive = qScopeGuard([this] {
            m_activeSyncProfile.clear();
            m_activeSyncStage.clear();
        });

        m_syncButton->setEnabled(false);
        m_saveButton->setEnabled(false);
        m_newGroupButton->setEnabled(false);
        m_newEntryButton->setEnabled(false);
        updateSyncUi();
        showSyncBanner(
            QStringLiteral("syncing"), tr("Syncing '%1'…").arg(targetProfile), tr("Preparing…"), true, false);
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

        const bool sharingPaused = KeeShare::instance()->setSharingEnabled(shareDb, false);
        const auto restoreSharing = qScopeGuard([shareDb, sharingPaused] {
            if (sharingPaused && shareDb) {
                KeeShare::instance()->setSharingEnabled(shareDb, true);
            }
        });

        result = ClassicBridge::syncWithRemote(
            this,
            shareDb,
            targetProfile,
            [this](QString* err) -> bool {
                if (m_session->filePath().isEmpty()) {
                    if (!saveAs()) {
                        if (err) {
                            *err = tr("Database save canceled.");
                        }
                        return false;
                    }
                    return true;
                }
                return m_session->save(err);
            },
            [this](const QString& progress) {
                m_activeSyncStage = progress;
                if (m_syncButton) {
                    m_syncButton->setText(progress);
                }
                if (m_syncBannerDetail) {
                    m_syncBannerDetail->setText(progress);
                    repositionSyncBanner();
                }
                QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            },
            isSessionValid);
    }

    if (!isSessionValid()) {
        hideSyncBanner();
        updateSyncUi();
        return;
    }

    if (m_session->isUnlocked()) {
        const bool editable = m_session->canEdit() && !m_session->isBusy();
        m_syncButton->setEnabled(editable);
        m_newGroupButton->setEnabled(editable);
        m_newEntryButton->setEnabled(editable);
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        m_session->invalidateSnapshot();
        refreshGroups();
        updateEntries(m_currentEntryId);
        refreshCurrentDbFileHash(false);
    }

    if (result.success) {
        m_remoteSyncProfiles = ClassicBridge::remoteSyncProfileNames(m_session->legacyDatabase());
        const qint64 nowSec = Clock::currentDateTimeUtc().toSecsSinceEpoch();
        m_syncRecord.lastProfile = targetProfile;
        RemoteSyncState::ProfileRecord profRec;
        profRec.lastSyncEpochSec = nowSec;
        profRec.syncedFileSha256 = m_currentDbFileSha256;
        profRec.lastOutcome = RemoteSyncState::outcomeCode(
            result.localChanged,
            result.downloaded ? result.remoteChanged : (result.remoteChanged || result.uploaded),
            result.uploaded);
        m_syncRecord.profiles.insert(targetProfile, profRec);
        RemoteSyncState::saveForDatabase(m_session->filePath(), m_syncRecord);

        if (!m_remoteSyncProfiles.isEmpty() && !m_syncAgeTimer.isActive()) {
            m_syncAgeTimer.start();
        }

        const QString outcomeText = RemoteSyncState::formatOutcomeText(profRec.lastOutcome);
        const QString absTime = RemoteSyncState::formatAbsoluteTime(nowSec, nowSec);
        const QString detail = outcomeText.isEmpty() ? absTime : QStringLiteral("%1 · %2").arg(outcomeText, absTime);
        showSyncBanner(
            QStringLiteral("success"), tr("Synced '%1'").arg(targetProfile), detail, false, false, {}, 15000);
    } else if (result.canceled) {
        m_lastSyncErrorProfile = targetProfile;
        showSyncBanner(QStringLiteral("canceled"),
                       tr("Sync '%1' canceled").arg(targetProfile),
                       firstLineSummary(result.errorMessage),
                       false,
                       true,
                       {},
                       12000);
    } else {
        m_lastSyncError = result.errorMessage;
        m_lastSyncErrorProfile = targetProfile;
        showSyncBanner(QStringLiteral("error"),
                       tr("Sync '%1' failed").arg(targetProfile),
                       firstLineSummary(result.errorMessage),
                       false,
                       true,
                       result.errorMessage,
                       20000);
    }

    if (m_session->isUnlocked()) {
        updateSaveAction();
    } else {
        updateSyncUi();
    }
}

void ModernWindow::triggerQuickSync()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_syncing) {
        return;
    }
    m_remoteSyncProfiles = ClassicBridge::remoteSyncProfileNames(m_session->legacyDatabase());
    if (m_remoteSyncProfiles.size() == 1) {
        syncWithRemote(m_remoteSyncProfiles.first());
    } else if (m_syncButton && m_syncButton->isEnabled()) {
        m_syncButton->showMenu();
    }
}

void ModernWindow::mergeFromDatabase()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_syncing) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    bool changed = false;
    QString message;
    bool merged = false;
    {
        QScopedValueRollback<bool> syncGuard(m_syncing, true);
        m_syncButton->setEnabled(false);
        m_saveButton->setEnabled(false);
        m_newGroupButton->setEnabled(false);
        m_newEntryButton->setEnabled(false);

        const auto shareDb = m_session->legacyDatabase();
        const bool sharingPaused = KeeShare::instance()->setSharingEnabled(shareDb, false);
        const auto restoreSharing = qScopeGuard([shareDb, sharingPaused] {
            if (sharingPaused && shareDb) {
                KeeShare::instance()->setSharingEnabled(shareDb, true);
            }
        });

        merged = ClassicBridge::mergeDatabaseFromFile(this, shareDb, {}, &changed, &message);
    }

    if (m_session->isUnlocked()) {
        const bool editable = m_session->canEdit() && !m_session->isBusy();
        m_syncButton->setEnabled(editable);
        m_newGroupButton->setEnabled(editable);
        m_newEntryButton->setEnabled(editable);
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        m_session->invalidateSnapshot();
        refreshGroups();
        updateEntries(m_currentEntryId);
        refreshCurrentDbFileHash();
        updateSaveAction();
        if (merged && changed && config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
            save();
        }
    }

    if (merged && !message.isEmpty()) {
        statusBar()->showMessage(message, 5000);
    } else if (!merged && !message.isEmpty()) {
        statusBar()->showMessage(message, 6000);
        MessageBox::warning(this, tr("Merge Failed"), message.toHtmlEscaped());
    }
}

void ModernWindow::refreshRemoteSyncContext()
{
    if (!m_session->isUnlocked()) {
        m_remoteSyncProfiles.clear();
        m_syncRecord = {};
        m_currentDbFileSha256.clear();
        m_syncAgeTimer.stop();
        updateSyncUi();
        return;
    }

    m_remoteSyncProfiles = ClassicBridge::remoteSyncProfileNames(m_session->legacyDatabase());
    m_syncRecord = RemoteSyncState::loadForDatabase(m_session->filePath());
    refreshCurrentDbFileHash();
    if (!m_remoteSyncProfiles.isEmpty()) {
        if (!m_syncAgeTimer.isActive()) {
            m_syncAgeTimer.start();
        }
    } else {
        m_syncAgeTimer.stop();
    }
    updateSyncUi();
}

void ModernWindow::refreshCurrentDbFileHash(bool allowAsync)
{
    const quint64 generation = ++m_fileHashGeneration;
    if (!m_session->isUnlocked() || m_session->filePath().isEmpty()) {
        m_currentDbFileSha256.clear();
        return;
    }

    const QString path = m_session->filePath();
    if (!allowAsync || QFileInfo(path).size() < 512 * 1024) {
        m_currentDbFileSha256 = RemoteSyncState::computeFileSha256(path);
        return;
    }

    AsyncTask::runThenCallback([path]() { return RemoteSyncState::computeFileSha256(path); },
                               this,
                               [this, generation, path](const QString& sha256) {
                                   if (generation != m_fileHashGeneration || !m_session->isUnlocked()
                                       || m_session->filePath() != path) {
                                       return;
                                   }
                                   m_currentDbFileSha256 = sha256;
                                   updateSyncUi();
                               });
}

void ModernWindow::updateSyncUi()
{
    if (!m_syncButton) {
        return;
    }

    QString primaryProfile;
    if (!m_syncRecord.lastProfile.isEmpty() && m_remoteSyncProfiles.contains(m_syncRecord.lastProfile)) {
        primaryProfile = m_syncRecord.lastProfile;
    } else if (!m_remoteSyncProfiles.isEmpty()) {
        qint64 newestTs = 0;
        for (const auto& name : asConst(m_remoteSyncProfiles)) {
            const qint64 ts = m_syncRecord.profiles.value(name).lastSyncEpochSec;
            if (ts > newestTs) {
                newestTs = ts;
                primaryProfile = name;
            }
        }
        if (primaryProfile.isEmpty()) {
            primaryProfile = m_remoteSyncProfiles.first();
        }
    }

    const qint64 nowSec = Clock::currentDateTimeUtc().toSecsSinceEpoch();
    const auto primaryRec = m_syncRecord.profiles.value(primaryProfile);

    QString stateStr = QStringLiteral("none");
    QString buttonText = tr("Sync");
    QString tooltip;

    if (m_syncing) {
        stateStr = QStringLiteral("syncing");
        buttonText = m_activeSyncStage.isEmpty() ? tr("Syncing…") : m_activeSyncStage;
        const QString prof = m_activeSyncProfile.isEmpty() ? primaryProfile : m_activeSyncProfile;
        tooltip = prof.isEmpty() ? buttonText : tr("Syncing '%1' (%2)").arg(prof, buttonText);
    } else if (!m_session->isUnlocked()) {
        tooltip = tr("Unlock a database to use Remote Sync (Ctrl+Shift+S)");
    } else if (m_remoteSyncProfiles.isEmpty() && m_lastSyncError.isEmpty()) {
        tooltip = tr("Set up Remote Sync or merge from another database (Ctrl+Shift+S)");
    } else if (!m_lastSyncError.isEmpty()) {
        stateStr = QStringLiteral("error");
        buttonText = tr("Sync failed");
        const QString prof = m_lastSyncErrorProfile.isEmpty() ? primaryProfile : m_lastSyncErrorProfile;
        const auto errRec = prof.isEmpty() ? primaryRec : m_syncRecord.profiles.value(prof);
        QStringList lines;
        lines << (prof.isEmpty() ? tr("Last sync failed") : tr("Remote Sync '%1' failed").arg(prof));
        lines << firstLineSummary(m_lastSyncError);
        if (errRec.lastSyncEpochSec > 0) {
            lines << tr("Last successful sync: %1 (%2)")
                         .arg(RemoteSyncState::formatRelativeTime(errRec.lastSyncEpochSec, nowSec),
                              RemoteSyncState::formatAbsoluteTime(errRec.lastSyncEpochSec, nowSec));
        }
        lines << tr("Shortcut: Ctrl+Shift+S");
        tooltip = lines.join(QLatin1Char('\n'));
    } else if (primaryRec.lastSyncEpochSec <= 0) {
        stateStr = QStringLiteral("never");
        buttonText = tr("Not synced");
        tooltip = QStringLiteral("%1\n%2\n%3\n%4")
                      .arg(tr("Remote Sync profile: %1").arg(primaryProfile),
                           tr("Not synced yet from this device"),
                           tr("Remote updates are checked when you sync."),
                           tr("Shortcut: Ctrl+Shift+S"));
    } else {
        const QString rel = RemoteSyncState::formatRelativeTime(primaryRec.lastSyncEpochSec, nowSec);
        const QString abs = RemoteSyncState::formatAbsoluteTime(primaryRec.lastSyncEpochSec, nowSec);
        const bool isPending = m_session->hasChanges() || m_currentDbFileSha256.isEmpty()
                               || primaryRec.syncedFileSha256.isEmpty()
                               || m_currentDbFileSha256 != primaryRec.syncedFileSha256;
        if (isPending) {
            stateStr = QStringLiteral("pending");
            buttonText = tr("Local pending · %1").arg(rel);
            const QString pendingDetail = m_session->hasChanges() ? tr("Local status: Unsaved changes pending")
                                                                  : tr("Local status: Saved changes not yet synced");
            tooltip = QStringLiteral("%1\n%2\n%3\n%4\n%5")
                          .arg(tr("Remote Sync profile: %1").arg(primaryProfile),
                               pendingDetail,
                               tr("Last synced: %1 (%2)").arg(rel, abs),
                               tr("Remote updates are checked when you sync."),
                               tr("Shortcut: Ctrl+Shift+S"));
        } else {
            stateStr = QStringLiteral("synced");
            buttonText = tr("Synced · %1").arg(rel);
            const QString outcome = RemoteSyncState::formatOutcomeText(primaryRec.lastOutcome);
            QStringList lines;
            lines << tr("Remote Sync profile: %1").arg(primaryProfile);
            lines << tr("Local status: Synced%1")
                         .arg(outcome.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(outcome));
            lines << tr("Last synced: %1 (%2)").arg(rel, abs);
            lines << tr("Remote updates are checked when you sync.");
            lines << tr("Shortcut: Ctrl+Shift+S");
            tooltip = lines.join(QLatin1Char('\n'));
        }
    }

    if (m_syncButton->text() != buttonText) {
        m_syncButton->setText(buttonText);
    }
    const auto safeTooltip = ModernTheme::plainToolTip(tooltip);
    if (m_syncButton->toolTip() != safeTooltip) {
        m_syncButton->setToolTip(safeTooltip);
    }
    if (m_syncButton->property("syncState").toString() != stateStr) {
        m_syncButton->setProperty("syncState", stateStr);
        repolishWidget(m_syncButton);
    }
    m_syncButton->setVisible(stateStr != QLatin1String("none"));
    if (m_syncBanner && m_syncBanner->isVisible()) {
        repositionSyncBanner();
    }
}

void ModernWindow::showSyncBanner(const QString& state,
                                  const QString& title,
                                  const QString& detail,
                                  bool showProgress,
                                  bool showRetry,
                                  const QString& fullError,
                                  int autoHideMs)
{
    if (!m_syncBanner) {
        return;
    }
    m_syncBannerTimer.stop();
    m_bannerFullError = fullError;
    if (m_syncBanner->property("bannerState").toString() != state) {
        m_syncBanner->setProperty("bannerState", state);
        repolishWidget(m_syncBanner);
    }
    m_syncBannerTitle->setText(title);
    m_syncBannerDetail->setText(detail);
    m_syncBannerProgress->setVisible(showProgress);
    m_syncBannerRetryButton->setVisible(showRetry && !m_lastSyncErrorProfile.isEmpty());
    const bool hasExtraDetails =
        !fullError.isEmpty() && (fullError.contains(QLatin1Char('\n')) || fullError.length() > 110);
    m_syncBannerDetailsButton->setVisible(hasExtraDetails);
    m_syncBannerDismissButton->setVisible(!showProgress);
    m_syncBannerAutoHideMs = autoHideMs;
    m_syncBanner->setProperty("autoHideActive", autoHideMs > 0);
    m_syncBanner->setVisible(true);
    repositionSyncBanner();
    if (autoHideMs > 0) {
        m_syncBannerTimer.start(autoHideMs);
    } else {
        m_syncBannerTimer.stop();
    }
}

void ModernWindow::hideSyncBanner()
{
    m_syncBannerTimer.stop();
    m_syncBannerAutoHideMs = 0;
    m_bannerFullError.clear();
    if (m_syncBanner) {
        m_syncBanner->setProperty("autoHideActive", false);
        m_syncBanner->setVisible(false);
    }
}

void ModernWindow::repositionSyncBanner()
{
    if (!m_syncBanner || !m_body || !m_syncBanner->isVisible()) {
        return;
    }

    constexpr int Margin = 16;
    const int availW = std::max(240, m_body->width() - Margin * 2);
    const int maxW = std::min(availW, 540);

    m_syncBanner->ensurePolished();
    m_syncBanner->setMaximumWidth(maxW);
    if (auto* bl = m_syncBanner->layout()) {
        bl->activate();
    }

    const QSize hint = m_syncBanner->sizeHint();
    const int targetW = std::min(maxW, std::max(280, hint.width()));
    const int targetH = m_syncBanner->hasHeightForWidth()
                            ? std::max(hint.height(), m_syncBanner->heightForWidth(targetW))
                            : hint.height();
    m_syncBanner->resize(targetW, targetH);

    const int x = std::max(Margin, m_body->width() - targetW - Margin);
    const int y = std::max(Margin, m_body->height() - targetH - 14);
    m_syncBanner->move(x, y);
    m_syncBanner->raise();
}

void ModernWindow::showSyncErrorDetails()
{
    if (m_bannerFullError.isEmpty()) {
        return;
    }
    const QString profile = m_lastSyncErrorProfile.isEmpty() ? m_activeSyncProfile : m_lastSyncErrorProfile;
    const QString msg =
        profile.isEmpty() ? m_bannerFullError : tr("Remote sync '%1' failed:\n%2").arg(profile, m_bannerFullError);
    MessageBox::warning(this, tr("Remote Sync Failed"), msg.toHtmlEscaped());
}

void ModernWindow::openGeneratorDialog()
{
    if (m_generatorDialog) {
        Sheet::show(m_generatorDialog);
        return;
    }

    auto* dialog = new QDialog(this);
    m_generatorDialog = dialog;
    dialog->setObjectName(QStringLiteral("modernDialog"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Password generator"));
    dialog->resize(480, 320);
    dialog->setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(16, 16, 16, 16);
    auto* panel = new PasswordGeneratorPanel(PasswordGeneratorPanel::Mode::Standalone, dialog);
    layout->addWidget(panel);

    connect(panel, &PasswordGeneratorPanel::closeRequested, dialog, &QDialog::accept);
    connect(dialog, &QDialog::finished, panel, &PasswordGeneratorPanel::clearSecrets);
    Sheet::show(dialog);
}

void ModernWindow::openApplicationSettings()
{
    if (m_appSettingsDialog) {
        Sheet::show(m_appSettingsDialog);
        return;
    }

    m_appSettingsDialog = ClassicBridge::createApplicationSettingsDialog(
        this,
        [this] { applySettingsChanges(); },
        [this](const QString& message) { restartApp(message); }
#ifdef KPXC_FEATURE_FDOSECRETS
        ,
        m_fdoSecretsPlugin.data()
#endif
    );
    if (m_appSettingsDialog) {
        Sheet::show(m_appSettingsDialog);
    }
}

void ModernWindow::openDatabaseSettings(int initialPage, int securityTab)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || m_confirming || !confirmDiscardDraft()) {
        return;
    }
    if (m_dbSettingsDialog) {
        Sheet::show(m_dbSettingsDialog);
        return;
    }

    m_dbSettingsDialog = ClassicBridge::createDatabaseSettingsDialog(
        this, m_session->legacyDatabase(), initialPage, securityTab, [this](bool accepted) {
            if (!accepted || !m_session->isUnlocked()) {
                return;
            }
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            m_session->invalidateSnapshot();
            updateSaveAction();
            if (config()->get(Config::AutoSaveAfterEveryChange).toBool() && m_session->hasChanges()) {
                save();
            }
            refreshGroups();
            updateEntries(m_currentEntryId);
            refreshRemoteSyncContext();
        });
    if (m_dbSettingsDialog) {
        Sheet::show(m_dbSettingsDialog);
    }
}

void ModernWindow::openDatabaseReports()
{
    if (!m_session->isUnlocked() || m_session->isBusy() || m_confirming || !confirmDiscardDraft()) {
        return;
    }
    if (m_reportsDialog) {
        Sheet::show(m_reportsDialog);
        return;
    }

    m_reportsDialog = ClassicBridge::createReportsDialog(this, m_session->legacyDatabase(), [this] {
        if (!m_session->isUnlocked() || m_session->isBusy()) {
            return;
        }
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        m_session->invalidateSnapshot();
        updateSaveAction();
        if (config()->get(Config::AutoSaveAfterEveryChange).toBool() && m_session->hasChanges()) {
            save();
        }
        refreshGroups();
        updateEntries(m_currentEntryId);
    });
    if (m_reportsDialog) {
        Sheet::show(m_reportsDialog);
    }
}

void ModernWindow::exportCsv()
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    QString error;
    if (ClassicBridge::exportDatabaseCsv(this, m_session->legacyDatabase(), &error)) {
        statusBar()->showMessage(tr("Exported database to CSV."), 3000);
    } else if (!error.isEmpty()) {
        statusBar()->showMessage(error, 5000);
    }
}

void ModernWindow::exportHtml()
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    if (m_htmlExportDialog) {
        Sheet::show(m_htmlExportDialog);
        return;
    }
    m_htmlExportDialog =
        ClassicBridge::exportDatabaseHtml(this, m_session->legacyDatabase(), [this](const QString& error) {
            statusBar()->showMessage(tr("Export failed: %1").arg(error), 5000);
        });
}

void ModernWindow::exportXml()
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    QString error;
    if (ClassicBridge::exportDatabaseXml(this, m_session->legacyDatabase(), &error)) {
        statusBar()->showMessage(tr("Exported database to XML."), 3000);
    } else if (!error.isEmpty()) {
        statusBar()->showMessage(error, 5000);
    }
}

void ModernWindow::openAboutDialog()
{
    if (m_aboutDialog) {
        Sheet::show(m_aboutDialog);
        return;
    }
    m_aboutDialog = ClassicBridge::createAboutDialog(this);
    if (m_aboutDialog) {
        Sheet::show(m_aboutDialog);
    }
}

void ModernWindow::openUpdateDialog()
{
    if (!m_updateDialog) {
        m_updateDialog = new UpdateView(this);
        m_updateDialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    Sheet::show(m_updateDialog);
}

#ifdef KPXC_FEATURE_NETWORK
void ModernWindow::createVaultSync()
{
    const auto isShown = [this](const QString& path) {
        return m_session->isUnlocked() && QFileInfo(m_session->filePath()).canonicalFilePath() == path;
    };
    VaultSync::Window window;
    window.session = [this, isShown](const QString& path) -> VaultSession* {
        const auto real = QFileInfo(path).canonicalFilePath();
        if (isShown(real)) {
            return m_session;
        }
        for (const auto& vault : std::as_const(m_openVaults)) {
            if (QFileInfo(vault.path).canonicalFilePath() == real) {
                return vault.session;
            }
        }
        return nullptr;
    };
    window.isEditing = [this, isShown](const QString& path) {
        // While one vault is merged, nothing may replace the file of any
        return m_syncing || (isShown(QFileInfo(path).canonicalFilePath()) && (m_editor || m_confirming || m_reloading));
    };
    window.save = [this, isShown, session = window.session](const QString& path) {
        // A failure shows as unsaved changes
        if (isShown(QFileInfo(path).canonicalFilePath())) {
            save();
        } else if (auto* other = session(path)) {
            other->save(nullptr);
        }
    };
    window.merging = [this, isShown](const QString& path, bool merging) {
        m_syncing = merging;
        updateSyncUi();
        if (merging || !isShown(QFileInfo(path).canonicalFilePath())) {
            return;
        }
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        m_session->invalidateSnapshot();
        refreshGroups(m_currentGroupId);
        updateEntries(m_currentEntryId);
        refreshCurrentDbFileHash();
        updateSaveAction();
    };
    window.confirmChanges = [this](const Merger::ChangeList& here, const Merger::ChangeList& there) {
        const QPointer<SyncChangesView> dialog = new SyncChangesView(here, there, this);
        const bool accepted = Sheet::exec(dialog) == QDialog::Accepted;
        if (dialog) {
            dialog->deleteLater();
        }
        return accepted;
    };
    window.reload = [this, isShown](const QString& path) {
        if (isShown(QFileInfo(path).canonicalFilePath())) {
            // The person asked for it, here or on the other device
            QScopedValueRollback<bool> guard(m_reloadWithoutAsking, true);
            handleDatabaseFileChanged(false);
        }
    };
    m_vaultSync = new VaultSync(std::move(window), this);
}

void ModernWindow::openSyncDialog()
{
    if (!m_syncDialog) {
        m_syncDialog = new SyncView(m_vaultSync, m_session->isUnlocked() ? m_session->filePath() : QString(), this);
        m_syncDialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    Sheet::show(m_syncDialog);
}
#endif

void ModernWindow::switchTheme(const QString& theme)
{
    config()->set(Config::GUI_ApplicationTheme, theme);
    config()->sync();
    kpxcApp->applyTheme();
    applySettingsChanges();
}

void ModernWindow::switchAccent(const QString& accent)
{
    config()->set(Config::GUI_AccentColor, accent);
    config()->sync();
    if (kpxcApp) {
        kpxcApp->applyTheme();
        applySettingsChanges();
    }
}

void ModernWindow::switchLook(const QString& id)
{
    config()->set(Config::GUI_ModernLook, id);
    Glass::setWanted(id == QLatin1String("glass"));
    applyThemeStyles();
    updateThemeMenu();
    // Dialogs that are kept for the next time draw their colors anew when the palette changes
    for (auto* dialog : findChildren<QDialog*>()) {
        QEvent changed(QEvent::PaletteChange);
        QApplication::sendEvent(dialog, &changed);
    }
}

void ModernWindow::restartApp(const QString& message)
{
    const auto ans = MessageBox::question(
        this, tr("Restart Application?"), message, MessageBox::Yes | MessageBox::No, MessageBox::Yes);
    if (ans == MessageBox::Yes) {
        m_restartRequested = true;
        close();
    } else {
        m_restartRequested = false;
    }
}

void ModernWindow::updateSaveAction()
{
    const bool needsSave = m_session->hasChanges() || (m_session->isUnlocked() && m_session->filePath().isEmpty());
    m_saveButton->setEnabled(needsSave && m_session->canEdit() && !m_session->isBusy());
    if (!m_session->hasChanges()) {
        m_saveFailed = false;
    }
    // The lock turns into a disk while the vault saves itself. This one is for what waits for a click.
    const bool savesItself =
        config()->get(Config::AutoSaveAfterEveryChange).toBool() && !m_saveFailed && !m_session->filePath().isEmpty();
    m_saveButton->setVisible(m_saveButton->isEnabled() && !savesItself);
    setWindowModified(m_session->hasChanges());
    updateSyncUi();
}

void ModernWindow::refreshGroups(const QUuid& selectGroupId)
{
    m_rootPopCandidate = nullptr;
    if (!selectGroupId.isNull()) {
        m_systemKeyringOpen = false;
        showDetailPane();
        m_activeSmartFilter = VaultSession::SmartFilter::None;
        m_currentGroupId = selectGroupId;
        m_activeTag.clear();
        m_activeTemplateId.clear();
        m_collapsedSections.remove(FoldersSection);
    }

    m_sidebarDrag->cancel();
    const QSignalBlocker blocker(m_groups);
    m_groups->setUpdatesEnabled(false);
    const auto restoreGroupUpdates = qScopeGuard([this] { m_groups->setUpdatesEnabled(true); });
    m_groups->clear();

    // Everything added after a header belongs to it, until the next header or the end of the section
    QString currentSection;
    const auto addSection = [&](const QString& title, const QString& id) {
        currentSection = id;
        auto* header = new QTreeWidgetItem(QStringList{title});
        header->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::SectionHeader));
        header->setData(0, ModernTheme::CollapsibleRole, true);
        header->setData(0, ModernTheme::ExpandedRole, !m_collapsedSections.contains(id));
        header->setData(0, ModernTheme::SectionRole, id);
        header->setData(0, Qt::AccessibleTextRole, title);
        header->setFlags(Qt::ItemIsEnabled);
        m_groups->addTopLevelItem(header);
        return header;
    };
    const auto addItem = [&](QTreeWidgetItem* item, bool hidden = false) {
        item->setData(0, ModernTheme::SectionItemRole, currentSection);
        item->setData(0, ModernTheme::AlwaysHiddenRole, hidden);
        m_groups->addTopLevelItem(item);
        item->setHidden(isLineHidden(item));
    };

    const auto addSmartItem = [&](const QString& title, VaultSession::SmartFilter smart, const QIcon& icon, int count) {
        auto* item = new QTreeWidgetItem(QStringList{title});
        item->setIcon(0, icon);
        item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::SmartFilter));
        item->setData(0, ModernTheme::SmartFilterRole, static_cast<int>(smart));
        item->setData(0, ModernTheme::IconColorRole, sidebarColor(smart));
        item->setData(0, ModernTheme::CountRole, count);
        addItem(item);
        return item;
    };

    bool weakCountComplete = true;
    const auto stats = m_session->summaryFast(&weakCountComplete);
    const auto allGroups = m_session->groups();
    bool hasRecycledGroups = false;
    for (const auto& group : allGroups) {
        if (group.isRecycled) {
            hasRecycledGroups = true;
            break;
        }
    }

    // 1. Top items
    addSmartItem(tr("All Items"),
                 VaultSession::SmartFilter::AllItems,
                 icons()->icon(QStringLiteral("database-search")),
                 stats.totalEntries);
    addSmartItem(tr("Favorites"),
                 VaultSession::SmartFilter::Favorites,
                 icons()->icon(QStringLiteral("ui-star")),
                 stats.favoriteEntries);

    // 2. Item Types & Templates
    addSection(tr("Types"), TypesSection);
    addSmartItem(
        tr("Logins"), VaultSession::SmartFilter::Logins, icons()->icon(QStringLiteral("ui-key")), stats.loginEntries);
    addSmartItem(tr("Two-Factor (2FA)"),
                 VaultSession::SmartFilter::WithTotp,
                 icons()->icon(QStringLiteral("totp")),
                 stats.totpEntries);
    addSmartItem(tr("Passkeys"),
                 VaultSession::SmartFilter::Passkeys,
                 icons()->icon(QStringLiteral("passkey")),
                 stats.passkeyEntries);

    const auto availableTemplates = m_session->templates();
    for (const auto& tmpl : availableTemplates) {
        auto* item = new QTreeWidgetItem(QStringList{tmpl.name});
        const auto lineIcon = templateLineIcon(lineIconId(tmpl));
        item->setIcon(0,
                      !lineIcon.isEmpty()
                          ? icons()->icon(lineIcon)
                          : makeSidebarIcon(tmpl.iconUuid,
                                            resolveIcon(tmpl.iconNumber, tmpl.iconUuid, false, IconSize::Default),
                                            false));
        item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::Template));
        item->setData(0, ModernTheme::SmartFilterRole, static_cast<int>(VaultSession::SmartFilter::Template));
        item->setData(0, ModernTheme::TemplateIdRole, tmpl.id);
        item->setData(0, ModernTheme::IconColorRole, templateColor(lineIconId(tmpl)));
        const int templateCount = stats.templateCounts.value(tmpl.id, 0);
        item->setData(0, ModernTheme::CountRole, templateCount);
        // Standard types without entries are offered when creating an entry
        addItem(item, tmpl.builtIn && templateCount == 0 && m_activeTemplateId != tmpl.id);
    }

    // 3. Collapsible Folders (system Templates group and Recycle Bin hidden)
    auto* foldersHeader = addSection(tr("Folders"), FoldersSection);
    const auto legacyDb = m_session->legacyDatabase();
    QHash<QUuid, QTreeWidgetItem*> items;
    QSet<QUuid> skippedSystemGroups;
    QList<VaultSession::GroupItem> recycledGroups;
    int visibleUserFolders = 0;

    for (const auto& group : allGroups) {
        if (group.isRecycleBin) {
            continue;
        }
        if (group.isRecycled) {
            recycledGroups.append(group);
            continue;
        }
        if (group.isTemplatesGroup || skippedSystemGroups.contains(group.parent)) {
            skippedSystemGroups.insert(group.id);
            continue;
        }

        auto* item = new QTreeWidgetItem(QStringList{group.name});
        auto iconPixmap = resolveIcon(group.iconNumber, group.iconUuid, false, IconSize::Default);
        bool hasOverlayBadge = false;
        if (const auto* rawGroup = legacyDb ? legacyDb->rootGroup()->findGroupByUuid(group.id) : nullptr) {
            if (KeeShare::isShared(rawGroup)) {
                iconPixmap = KeeShare::indicatorBadge(rawGroup, iconPixmap);
                hasOverlayBadge = true;
                const auto shareLabel = KeeShare::sharingLabel(rawGroup);
                if (!shareLabel.isEmpty()) {
                    item->setToolTip(0, ModernTheme::plainToolTip(shareLabel));
                }
            }
        }
        const bool plainFolder = group.iconUuid.isNull() && !hasOverlayBadge && isFolderIcon(group.iconNumber);
        item->setIcon(0,
                      plainFolder ? icons()->icon(QStringLiteral("ui-folder"))
                                  : makeSidebarIcon(group.iconUuid, iconPixmap, hasOverlayBadge));
        item->setData(0, Qt::UserRole, group.id);
        item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::Group));
        item->setData(0, ModernTheme::SmartFilterRole, static_cast<int>(VaultSession::SmartFilter::None));
        item->setData(0, ModernTheme::CountRole, group.entryCount);
        item->setData(0, ModernTheme::RecycledRole, false);

        if (auto* parent = items.value(group.parent)) {
            parent->addChild(item);
        } else {
            addItem(item);
        }
        if (plainFolder) {
            item->setData(0, ModernTheme::LetterRole, firstLetter(group.name));
        }
        if (!group.isRoot) {
            ++visibleUserFolders;
        }
        items.insert(group.id, item);
    }
    foldersHeader->setData(0, ModernTheme::CountRole, visibleUserFolders);

    // The passwords of the system are not part of the vault
    QTreeWidgetItem* keyringItem = nullptr;
    const int appCount = m_systemKeyring->count(SystemKeyring::Kind::App);
    const int wifiCount = m_systemKeyring->count(SystemKeyring::Kind::Wifi);
    const bool showApps = appCount > 0 || m_systemKeyring->hasLocked();
    if (showApps || wifiCount > 0) {
        addSection(tr("System Keyring"), SystemKeyringSection);
        const auto addKeyringItem =
            [&](const QString& title, SystemKeyring::Kind kind, const QString& icon, const QColor& color, int count) {
                auto* item = new QTreeWidgetItem(QStringList{title});
                item->setIcon(0, icons()->icon(icon));
                item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::SystemKeyring));
                item->setData(0, ModernTheme::SmartFilterRole, -1);
                item->setData(0, ModernTheme::KeyringKindRole, static_cast<int>(kind));
                item->setData(0, ModernTheme::IconColorRole, color);
                item->setData(0, ModernTheme::CountRole, count);
                addItem(item);
                if (m_systemKeyringOpen && m_systemKeyringView->kind() == kind) {
                    keyringItem = item;
                }
            };
        if (showApps) {
            addKeyringItem(tr("App Passwords"),
                           SystemKeyring::Kind::App,
                           QStringLiteral("ui-apps"),
                           SystemKeyringView::color(SystemKeyring::Kind::App),
                           appCount);
        }
        if (wifiCount > 0) {
            addKeyringItem(tr("Wi-Fi Passwords"),
                           SystemKeyring::Kind::Wifi,
                           QStringLiteral("ui-wifi"),
                           SystemKeyringView::color(SystemKeyring::Kind::Wifi),
                           wifiCount);
        }
    }

    // 4. Tags (Favorite already excluded in VaultSession::tagItems)
    const auto tagList = allTags();
    if (!tagList.isEmpty()) {
        auto* title = addSection(tr("Tags"), TagsSection);
        title->setIcon(0, icons()->icon(QStringLiteral("ui-tags")));
        title->setData(0, ModernTheme::IconColorRole, TagColor);
        for (const auto& tag : tagList) {
            auto* item = new QTreeWidgetItem(QStringList{tag.name});
            const auto icon = tagIcon(tag.name);
            item->setIcon(0,
                          icon ? makeSidebarIcon(
                                     icon->uuid, resolveIcon(icon->number, icon->uuid, false, IconSize::Default), false)
                               : icons()->icon(QStringLiteral("tag")));
            item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::Tag));
            item->setData(0, ModernTheme::SmartFilterRole, static_cast<int>(VaultSession::SmartFilter::Tag));
            item->setData(0, ModernTheme::TagNameRole, tag.name);
            item->setData(0, ModernTheme::IconColorRole, TagColor);
            item->setData(0, ModernTheme::CountRole, tag.count);
            addItem(item);
        }
    }

    // 5. Watchtower & Trash
    addSection(tr("Health"), HealthSection);
    auto* weakItem = addSmartItem(tr("Weak Passwords"),
                                  VaultSession::SmartFilter::Weak,
                                  icons()->icon(QStringLiteral("health")),
                                  stats.weakEntries);
    weakItem->setData(0, ModernTheme::WarnCountRole, true);

    auto* reusedItem = addSmartItem(tr("Reused Passwords"),
                                    VaultSession::SmartFilter::Reused,
                                    icons()->icon(QStringLiteral("entry-clone")),
                                    stats.reusedEntries);
    reusedItem->setData(0, ModernTheme::DangerCountRole, true);

    auto* expiredItem = addSmartItem(tr("Expired"),
                                     VaultSession::SmartFilter::Expired,
                                     icons()->icon(QStringLiteral("entry-expire")),
                                     stats.expiredEntries);
    expiredItem->setData(0, ModernTheme::DangerCountRole, true);

    auto* expiringSoonItem = addSmartItem(tr("Expiring soon"),
                                          VaultSession::SmartFilter::ExpiringSoon,
                                          icons()->icon(QStringLiteral("ui-warning")),
                                          stats.expiringSoonEntries);
    expiringSoonItem->setData(0, ModernTheme::WarnCountRole, true);

    for (auto* item : {reusedItem, expiredItem, expiringSoonItem}) {
        const auto smart = static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt());
        const bool hidden = item->data(0, ModernTheme::CountRole).toInt() == 0 && smart != m_activeSmartFilter;
        item->setData(0, ModernTheme::AlwaysHiddenRole, hidden);
        item->setHidden(isLineHidden(item));
    }

    // Always in sight, entries are dropped here
    currentSection.clear();
    QTreeWidgetItem* recycleBinItem = nullptr;
    if (m_session->recycleBinEnabled() || stats.recycledEntries > 0 || hasRecycledGroups) {
        recycleBinItem = addSmartItem(tr("Recycle Bin"),
                                      VaultSession::SmartFilter::RecycleBin,
                                      icons()->icon(QStringLiteral("trash")),
                                      stats.recycledEntries);
    }

    for (const auto& group : recycledGroups) {
        auto* item = new QTreeWidgetItem(QStringList{group.name});
        auto iconPixmap = resolveIcon(group.iconNumber, group.iconUuid, false, IconSize::Default);
        item->setIcon(0, makeSidebarIcon(group.iconUuid, iconPixmap, false));
        item->setData(0, Qt::UserRole, group.id);
        item->setData(0, ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::Group));
        item->setData(0, ModernTheme::SmartFilterRole, static_cast<int>(VaultSession::SmartFilter::None));
        item->setData(0, ModernTheme::CountRole, group.entryCount);
        item->setData(0, ModernTheme::RecycledRole, true);
        if (auto* parent = items.value(group.parent)) {
            parent->addChild(item);
        } else if (recycleBinItem) {
            recycleBinItem->addChild(item);
        } else {
            m_groups->addTopLevelItem(item);
        }
        items.insert(group.id, item);
    }

    orderSidebar();
    m_sidebarDrag->setEnabled(m_session->canEdit() && !m_sidebarNarrow);
    m_groups->expandToDepth(1);
    if (m_sidebarNarrow) {
        m_groups->expandAll();
        if (recycleBinItem) {
            m_groups->collapseItem(recycleBinItem);
        }
        describeNarrowLines();
    }

    if (m_systemKeyringOpen && !keyringItem) {
        m_systemKeyringOpen = false;
        showDetailPane();
    }

    auto* target =
        keyringItem
            ? keyringItem
            : findSidebarTarget(m_groups, m_activeSmartFilter, m_currentGroupId, m_activeTag, m_activeTemplateId);
    if (!target) {
        m_activeSmartFilter = VaultSession::SmartFilter::AllItems;
        m_currentGroupId = QUuid();
        m_activeTag.clear();
        m_activeTemplateId.clear();
        target = findSidebarTarget(m_groups, m_activeSmartFilter, {}, {});
    }
    showSidebarLines(); // The tag that is shown can have changed
    if (target) {
        for (auto* p = target->parent(); p; p = p->parent()) {
            m_groups->expandItem(p);
        }
        m_groups->setCurrentItem(target);
    }
    updateSearchPlaceholder();
    rebuildQuickFilterChips();
    if (!weakCountComplete) {
        scheduleAsyncWeakPasswordScan();
    }
}

// Puts the lines and the sections in the order that was chosen by dragging. New ones come after the known ones.
void ModernWindow::orderSidebar()
{
    const auto db = m_session->legacyDatabase();
    const auto order =
        db ? db->metadata()->customData()->value(SidebarOrderKey).split(QLatin1Char('\n'), Qt::SkipEmptyParts)
           : QStringList();
    for (int i = 0; i < m_groups->topLevelItemCount(); ++i) {
        auto* item = m_groups->topLevelItem(i);
        item->setData(0, ModernTheme::OrderKeyRole, sidebarOrderKey(item));
    }
    if (order.isEmpty()) {
        return;
    }
    QHash<QString, int> ranks;
    for (int i = 0; i < order.size(); ++i) {
        ranks.insert(order.at(i), i);
    }
    const auto byRank = [&ranks](const QTreeWidgetItem* a, const QTreeWidgetItem* b) {
        const auto rank = [&ranks](const QTreeWidgetItem* item) {
            return ranks.value(item->data(0, ModernTheme::OrderKeyRole).toString(), std::numeric_limits<int>::max());
        };
        return rank(a) < rank(b);
    };

    // All Items and Favorites, then the sections with their title first, then the Recycle Bin
    QList<QTreeWidgetItem*> top;
    QList<QList<QTreeWidgetItem*>> sections;
    QList<QTreeWidgetItem*> bottom;
    while (m_groups->topLevelItemCount()) {
        auto* item = m_groups->takeTopLevelItem(0);
        if (!item->data(0, ModernTheme::SectionRole).toString().isEmpty()) {
            sections.append({item});
        } else if (!item->data(0, ModernTheme::SectionItemRole).toString().isEmpty() && !sections.isEmpty()) {
            sections.last().append(item);
        } else {
            (sections.isEmpty() ? top : bottom).append(item);
        }
    }
    std::stable_sort(top.begin(), top.end(), byRank);
    for (auto& section : sections) {
        std::stable_sort(section.begin() + 1, section.end(), byRank);
    }
    std::stable_sort(sections.begin(), sections.end(), [&byRank](const auto& a, const auto& b) {
        return byRank(a.first(), b.first());
    });
    m_groups->addTopLevelItems(top);
    for (const auto& section : std::as_const(sections)) {
        m_groups->addTopLevelItems(section);
    }
    m_groups->addTopLevelItems(bottom);

    showSidebarLines(); // Taking a line out makes it visible again
}

// The narrow sidebar has no titles to open a section with, so everything is open there. Only the tags would be too many
// that look the same: one icon opens a menu with all of them, and below it is the one that is shown.
bool ModernWindow::isLineHidden(const QTreeWidgetItem* line) const
{
    if (line->data(0, ModernTheme::AlwaysHiddenRole).toBool()) {
        return true;
    }
    const auto section = line->data(0, ModernTheme::SectionItemRole).toString();
    if (!m_sidebarNarrow) {
        return m_collapsedSections.contains(section);
    }
    return section == TagsSection
           && (m_systemKeyringOpen || m_activeSmartFilter != VaultSession::SmartFilter::Tag
               || line->data(0, ModernTheme::TagNameRole).toString() != m_activeTag);
}

void ModernWindow::showSidebarLines()
{
    for (int i = 0; i < m_groups->topLevelItemCount(); ++i) {
        auto* line = m_groups->topLevelItem(i);
        const bool hidden = isLineHidden(line);
        if (line->isHidden() != hidden) {
            line->setHidden(hidden);
        }
    }
}

// What the names and numbers say in the wide sidebar
void ModernWindow::describeNarrowLines()
{
    for (QTreeWidgetItemIterator it(m_groups); *it; ++it) {
        auto* line = *it;
        const bool title = !line->data(0, ModernTheme::SectionRole).toString().isEmpty();
        if (title && line->data(0, ModernTheme::SectionRole).toString() != TagsSection) {
            continue;
        }
        auto text = line->text(0);
        for (const auto* parent = line->parent(); parent && parent->parent(); parent = parent->parent()) {
            text = parent->text(0) + QStringLiteral(" / ") + text;
        }
        const int count = line->data(0, ModernTheme::CountRole).toInt();
        if (count > 0 && !title) {
            text = tr("%1 (%2)").arg(text).arg(count);
        }
        const auto more = line->toolTip(0);
        line->setToolTip(
            0, ModernTheme::plainToolTip(text) + (more.isEmpty() ? QString() : QStringLiteral("<br>") + more));
    }
}

void ModernWindow::setSidebarNarrow(bool narrow, bool animated)
{
    if (narrow == m_sidebarNarrow || !m_sidebar) {
        return;
    }
    if (!animated) {
        m_sidebarSlide->stop();
    }
    animated = animated && m_sidebar->isVisible() && style()->styleHint(QStyle::SH_Widget_Animate, nullptr, this);
    const bool again = m_sidebarSlide->isActive(); // Both ends are known
    if (!again) {
        if (narrow && m_sidebar->width() >= SidebarMinimum) {
            config()->set(Config::GUI_ModernSidebarWidth, m_sidebar->width());
        }
        m_sidebarListWidth = m_splitter->sizes().value(1);
        if (animated) {
            m_sidebarSlide->keep(!narrow);
        }
    }
    m_sidebarNarrow = narrow;
    config()->set(Config::GUI_ModernNarrowSidebar, narrow);
    arrangeSidebar();
    if (m_session->isUnlocked()) {
        refreshGroups();
    }
    if (!again) {
        setSidebarWidth(sidebarWidth());
        arrangeSidebar();
    }
    if (animated) {
        if (!again) {
            m_sidebar->layout()->activate();
            m_sidebarSlide->keep(narrow);
        }
        m_sidebarSlide->run(narrow);
    }
}

int ModernWindow::sidebarWidth() const
{
    return m_sidebarNarrow ? SidebarNarrow
                           : std::max(SidebarMinimum, config()->get(Config::GUI_ModernSidebarWidth).toInt());
}

// The list keeps its width, the entry gets what becomes free
void ModernWindow::setSidebarWidth(int width)
{
    m_sidebar->setFixedWidth(width);
    int all = 0;
    for (const int size : m_splitter->sizes()) {
        all += size;
    }
    m_splitter->setSizes({width, m_sidebarListWidth, std::max(0, all - width - m_sidebarListWidth)});
    m_body->update(); // The glass has its edges there
}

// How the sidebar looks, wide or narrow. The icons are at the same place in both.
void ModernWindow::arrangeSidebar()
{
    const bool narrow = m_sidebarNarrow;
    if (!m_sidebarSlide->isActive()) {
        m_sidebar->setMinimumWidth(narrow ? SidebarNarrow : SidebarMinimum);
        m_sidebar->setMaximumWidth(narrow ? SidebarNarrow : QWIDGETSIZE_MAX);
    }
    if (m_groups->property(ModernTheme::NarrowProperty) == QVariant(narrow)) {
        return;
    }

    auto* bar = static_cast<QBoxLayout*>(m_vaultBar->layout());
    bar->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    bar->setSpacing(narrow ? 4 : 2);
    bar->setContentsMargins(narrow ? QMargins(1, 4, 1, 4) : QMargins(5, 0, 5, 0));
    m_vaultText->setVisible(!narrow);
    m_vaultInitial->setVisible(narrow);
    m_vaultSwitch->layout()->setContentsMargins(narrow ? QMargins(2, 2, 2, 2) : QMargins(4, 0, 4, 0));
    m_vaultSwitch->setMaximumWidth(narrow ? 30 : QWIDGETSIZE_MAX);
    for (auto* part : m_vaultBar->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        bar->setAlignment(part, narrow ? Qt::AlignHCenter : Qt::Alignment());
        part->setProperty(ModernTheme::NarrowProperty, narrow);
    }
    m_vaultBar->setMinimumHeight(narrow ? 0 : EntryBar::Height);
    m_vaultBar->setMaximumHeight(narrow ? QWIDGETSIZE_MAX : EntryBar::Height);
    m_vaultBar->setMaximumWidth(narrow ? SidebarNarrow - 20 : QWIDGETSIZE_MAX);
    m_vaultBar->setProperty("narrow", narrow);
    repolishWidget(m_vaultBar);
    updateVaultSwitch();

    m_groups->setProperty(ModernTheme::NarrowProperty, narrow);
    m_groups->setIndentation(narrow ? 0 : 16);
    m_groups->setItemsExpandable(!narrow);
    m_groups->setExpandsOnDoubleClick(!narrow);

    m_narrowFooter->setVisible(narrow);
    const QSignalBlocker blocker(m_narrowAction);
    m_narrowAction->setChecked(narrow);
}

// All tags, to look at one. With entries: the ones that were dropped there, to tag them.
void ModernWindow::showTagsBeside(const QList<QUuid>& entryIds)
{
    QTreeWidgetItem* title = nullptr;
    for (int i = 0; i < m_groups->topLevelItemCount() && !title; ++i) {
        if (m_groups->topLevelItem(i)->data(0, ModernTheme::SectionRole).toString() == TagsSection) {
            title = m_groups->topLevelItem(i);
        }
    }
    if (!title) {
        return;
    }
    auto* menu = new QMenu(m_groups);
    menu->setObjectName(QStringLiteral("tagsMenu"));
    Popups::scrollWhenLong(menu);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (!entryIds.isEmpty()) {
        populateTagsMenu(menu, entryIds);
    } else {
        for (const auto& tag : allTags()) {
            const bool shown = !m_systemKeyringOpen && m_activeSmartFilter == VaultSession::SmartFilter::Tag
                               && m_activeTag == tag.name;
            auto* action = menu->addAction(tagMenuIcon(tag.name),
                                           ModernTheme::plainActionText(tag.name) + QLatin1Char('\t')
                                               + (shown ? QStringLiteral("\u2713") : QString::number(tag.count)));
            action->setObjectName(QStringLiteral("actionShowTag"));
            action->setData(tag.name);
            // The question about unsaved changes comes after the menu is gone
            connect(
                action,
                &QAction::triggered,
                this,
                [this, name = tag.name] {
                    if (auto* line = findSidebarTarget(m_groups, VaultSession::SmartFilter::Tag, {}, name)) {
                        m_groups->setCurrentItem(line);
                    }
                },
                Qt::QueuedConnection);
        }
        menu->addSeparator();
        auto* manage = menu->addAction(
            icons()->icon(QStringLiteral("configure")), tr("Manage Tags…"), this, &ModernWindow::openTagManager);
        manage->setEnabled(m_session->canEdit());
    }
    Popups::openBeside(menu, m_groups->viewport(), ModernTheme::narrowTitleIcon(m_groups->visualItemRect(title)));
}

void ModernWindow::moveSidebarLine(const QString& key, const QString& beforeKey)
{
    const auto db = m_session->legacyDatabase();
    if (!db || !m_session->canEdit() || m_session->isBusy() || key == beforeKey) {
        return;
    }
    const auto shown = [this] {
        QStringList keys;
        for (int i = 0; i < m_groups->topLevelItemCount(); ++i) {
            const auto name = m_groups->topLevelItem(i)->data(0, ModernTheme::OrderKeyRole).toString();
            if (!name.isEmpty()) {
                keys.append(name);
            }
        }
        return keys;
    };
    const auto before = shown();
    auto order = before;
    if (!order.removeOne(key)) {
        return;
    }
    const int index = beforeKey.isEmpty() ? -1 : static_cast<int>(order.indexOf(beforeKey));
    order.insert(index < 0 ? order.size() : index, key);
    if (order == before) {
        return;
    }

    // What is not there right now keeps its place, the system keyring for example. Tags without entries are gone.
    auto* data = db->metadata()->customData();
    const auto known = data->value(SidebarOrderKey).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (int i = 0; i < known.size(); ++i) {
        if (!order.contains(known.at(i)) && !known.at(i).startsWith(QLatin1String("tag:"))) {
            order.insert(i ? order.indexOf(known.at(i - 1)) + 1 : 0, known.at(i));
        }
    }
    data->set(SidebarOrderKey, order.join(QLatin1Char('\n')));
    db->markAsModified();
    sidebarMoved();
}

// In front of another folder in the same parent, or as the last one
void ModernWindow::moveFolder(const QUuid& folderId, const QUuid& parentId, const QUuid& beforeId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    if (!m_session->moveGroup(folderId, parentId, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    auto* folder = m_session->legacyGroup(folderId);
    auto* parent = m_session->legacyGroup(parentId);
    if (!folder || !parent) {
        return;
    }
    auto others = parent->children();
    others.removeAll(folder);
    auto* before = beforeId.isNull() ? nullptr : m_session->legacyGroup(beforeId);
    const auto index = before ? others.indexOf(before) : -1;
    folder->setParent(parent, static_cast<int>(index < 0 ? others.size() : index), false);
    m_session->invalidateSnapshot();
    sidebarMoved();
}

void ModernWindow::sidebarMoved()
{
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::setSectionExpanded(const QString& section, bool expanded)
{
    if (expanded) {
        m_collapsedSections.remove(section);
    } else {
        m_collapsedSections.insert(section);
    }
    auto collapsed = QStringList(m_collapsedSections.cbegin(), m_collapsedSections.cend());
    collapsed.sort();
    config()->set(Config::GUI_ModernCollapsedSections, collapsed);
    if (!m_groups) {
        return;
    }
    const QSignalBlocker blocker(m_groups);
    m_groups->setUpdatesEnabled(false);
    const auto restoreUpdates = qScopeGuard([this] { m_groups->setUpdatesEnabled(true); });
    for (int i = 0; i < m_groups->topLevelItemCount(); ++i) {
        auto* item = m_groups->topLevelItem(i);
        if (item->data(0, ModernTheme::SectionRole).toString() == section) {
            item->setData(0, ModernTheme::ExpandedRole, expanded);
        }
        if (item->data(0, ModernTheme::SectionItemRole).toString() == section) {
            item->setHidden(isLineHidden(item));
            if (expanded && !item->isHidden() && item->childCount() > 0) {
                m_groups->expandItem(item);
            }
        }
    }
    m_groups->doItemsLayout();
    m_groups->viewport()->update();
}

void ModernWindow::scheduleAsyncWeakPasswordScan()
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    auto tasks = m_session->uncachedPasswordTasks();
    if (tasks.isEmpty()) {
        return;
    }

    const quint64 generation = ++m_healthScanGeneration;
    m_healthScanActive = true;
    AsyncTask::runThenCallback(
        [tasks = std::move(tasks)]() mutable { return VaultSession::evaluatePasswordBatch(std::move(tasks)); },
        this,
        [this, generation](const QVector<VaultSession::PasswordHealthResult>& results) {
            if (generation != m_healthScanGeneration) {
                return;
            }
            m_healthScanActive = false;
            if (!m_session->isUnlocked() || m_session->isBusy()) {
                return;
            }
            m_session->applyPasswordHealthResults(results);
            const auto stats = m_session->summaryFast();
            for (int i = 0; i < m_groups->topLevelItemCount(); ++i) {
                auto* item = m_groups->topLevelItem(i);
                if (!item) {
                    continue;
                }
                const auto kind = static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt());
                const auto smart =
                    static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt());
                if (kind == ModernTheme::SidebarKind::SmartFilter && smart == VaultSession::SmartFilter::Weak) {
                    item->setData(0, ModernTheme::CountRole, stats.weakEntries);
                    m_groups->viewport()->update();
                    break;
                }
            }
            const bool showingWeakQuery =
                m_search && m_search->text().contains(QLatin1String("is:weak"), Qt::CaseInsensitive);
            if ((m_activeSmartFilter == VaultSession::SmartFilter::Weak || showingWeakQuery) && !m_editor) {
                updateEntries(m_currentEntryId, false);
            }
        });
}

void ModernWindow::selectSidebarItem(VaultSession::SmartFilter smart,
                                     const QUuid& groupId,
                                     const QString& tag,
                                     const QString& templateId)
{
    m_systemKeyringOpen = false;
    showDetailPane();
    m_activeSmartFilter = smart;
    m_currentGroupId = (smart == VaultSession::SmartFilter::None) ? groupId : QUuid();
    m_activeTag = (smart == VaultSession::SmartFilter::Tag) ? tag : QString();
    m_activeTemplateId = (smart == VaultSession::SmartFilter::Template) ? templateId : QString();
    if (auto* target =
            findSidebarTarget(m_groups, m_activeSmartFilter, m_currentGroupId, m_activeTag, m_activeTemplateId)) {
        if (static_cast<ModernTheme::SidebarKind>(target->data(0, ModernTheme::KindRole).toInt())
                == ModernTheme::SidebarKind::Group
            && !target->data(0, ModernTheme::RecycledRole).toBool() && m_collapsedSections.contains(FoldersSection)) {
            setSectionExpanded(FoldersSection, true);
        }
        const QSignalBlocker block(m_groups);
        m_groups->setCurrentItem(target);
    }
    showSidebarLines();
    m_quickFilter = QuickFilterKind::All;
    m_quickFilterTemplateId.clear();
    rebuildQuickFilterChips();
    updateSearchPlaceholder();
}

void ModernWindow::onSidebarItemClicked(QTreeWidgetItem* item, int /*column*/)
{
    auto* rootPopItem = std::exchange(m_rootPopCandidate, nullptr);
    if (!item || !m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }

    const auto kind = static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt());
    if (kind == ModernTheme::SidebarKind::SectionHeader && m_sidebarNarrow) {
        if (item->data(0, ModernTheme::SectionRole).toString() == TagsSection) {
            showTagsBeside();
        }
        return;
    }
    if (kind == ModernTheme::SidebarKind::SectionHeader) {
        if (item->data(0, ModernTheme::CollapsibleRole).toBool()) {
            const auto section = item->data(0, ModernTheme::SectionRole).toString();
            static_cast<GroupDropTreeWidget*>(m_groups)->fold(m_groups->indexFromItem(item),
                                                              m_collapsedSections.contains(section),
                                                              false,
                                                              [&](bool open) { setSectionExpanded(section, open); });
        }
        return;
    }
    if (item == rootPopItem && !m_editor && kind != ModernTheme::SidebarKind::SystemKeyring) {
        if (m_search) {
            const QSignalBlocker blockSearch(m_search);
            m_searchDebounceTimer.stop();
            m_search->clear();
        }
        m_quickFilter = QuickFilterKind::All;
        m_quickFilterTemplateId.clear();
        rebuildQuickFilterChips();
        updateEntries({}, false);
        if (m_entries) {
            m_entries->scrollToTop();
        }
    }
}

// Puts the list and the details of what is selected in the sidebar in place: of the vault or of the system keyring
void ModernWindow::showDetailPane()
{
    m_listStack->setCurrentIndex(0);
    if (m_systemKeyringOpen) {
        m_listStack->setCurrentWidget(m_systemKeyringView->listPane());
        m_detailStack->setCurrentWidget(m_systemKeyringView->detailPane());
    } else {
        m_systemKeyringView->hideSecrets();
        m_detailStack->setCurrentWidget(m_editor ? m_editorContainer : m_detail);
    }
    for (auto* shortcut : std::as_const(m_entryShortcuts)) {
        shortcut->setEnabled(!m_systemKeyringOpen);
    }
}

void ModernWindow::leaveSystemKeyring()
{
    if (m_systemKeyringOpen) {
        selectSidebarItem(m_activeSmartFilter, m_currentGroupId, m_activeTag, m_activeTemplateId);
    }
}

void ModernWindow::onGroupChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous)
{
    if (current) {
        const auto kind = static_cast<ModernTheme::SidebarKind>(current->data(0, ModernTheme::KindRole).toInt());
        if (kind == ModernTheme::SidebarKind::SectionHeader) {
            if (previous) {
                const QSignalBlocker blocker(m_groups);
                m_groups->setCurrentItem(previous);
            }
            return;
        }
        if (m_keyHeld) {
            m_heldKeyTimer.start();
            return;
        }
        if (kind == ModernTheme::SidebarKind::SystemKeyring) {
            const auto keyringKind =
                static_cast<SystemKeyring::Kind>(current->data(0, ModernTheme::KeyringKindRole).toInt());
            if (m_editor && !confirmDiscardDraft()) {
                const QSignalBlocker blocker(m_groups);
                m_groups->setCurrentItem(findSidebarTarget(
                    m_groups, m_activeSmartFilter, m_currentGroupId, m_activeTag, m_activeTemplateId));
                return;
            }
            m_systemKeyringOpen = true;
            m_systemKeyringView->setKind(keyringKind);
            showDetailPane();
            // The question about the draft can have built the sidebar again
            refreshGroups();
            m_systemKeyring->reload();
            return;
        }
    }
    const bool leavesKeyring = std::exchange(m_systemKeyringOpen, false);

    const auto nextSmart =
        current ? static_cast<VaultSession::SmartFilter>(current->data(0, ModernTheme::SmartFilterRole).toInt())
                : VaultSession::SmartFilter::AllItems;
    const auto nextGroupId = current ? current->data(0, Qt::UserRole).toUuid() : QUuid();
    const auto nextTag = current ? current->data(0, ModernTheme::TagNameRole).toString() : QString();
    const auto nextTemplateId = current ? current->data(0, ModernTheme::TemplateIdRole).toString() : QString();

    const auto prevSmart = m_activeSmartFilter;
    const auto prevGroupId = m_currentGroupId;
    const auto prevTag = m_activeTag;
    const auto prevTemplateId = m_activeTemplateId;

    if (leavesKeyring) {
        showDetailPane();
    }
    if (m_editor) {
        if (!confirmDiscardDraft()) {
            const QSignalBlocker blocker(m_groups);
            if (auto* prevItem = findSidebarTarget(m_groups, prevSmart, prevGroupId, prevTag, prevTemplateId)) {
                m_groups->setCurrentItem(prevItem);
            }
            return;
        }
        if (auto* nextItem = findSidebarTarget(m_groups, nextSmart, nextGroupId, nextTag, nextTemplateId)) {
            const QSignalBlocker blocker(m_groups);
            m_groups->setCurrentItem(nextItem);
        }
    }

    const auto* selected = m_groups->currentItem();
    m_activeSmartFilter =
        selected ? static_cast<VaultSession::SmartFilter>(selected->data(0, ModernTheme::SmartFilterRole).toInt())
                 : nextSmart;
    m_currentGroupId = (m_activeSmartFilter == VaultSession::SmartFilter::None && selected)
                           ? selected->data(0, Qt::UserRole).toUuid()
                           : QUuid();
    m_activeTag = (m_activeSmartFilter == VaultSession::SmartFilter::Tag && selected)
                      ? selected->data(0, ModernTheme::TagNameRole).toString()
                      : QString();
    m_activeTemplateId = (m_activeSmartFilter == VaultSession::SmartFilter::Template && selected)
                             ? selected->data(0, ModernTheme::TemplateIdRole).toString()
                             : QString();
    if (m_activeSmartFilter == VaultSession::SmartFilter::None && !m_currentGroupId.isNull()
        && m_collapsedSections.contains(FoldersSection) && selected
        && !selected->data(0, ModernTheme::RecycledRole).toBool()) {
        setSectionExpanded(FoldersSection, true);
    }
    if (m_sidebarNarrow) {
        showSidebarLines();
        m_groups->scrollTo(m_groups->currentIndex());
    }
    m_quickFilter = QuickFilterKind::All;
    m_quickFilterTemplateId.clear();
    rebuildQuickFilterChips();
    updateSearchPlaceholder();
    updateEntries({}, false);
}

void ModernWindow::setEntriesFavorite(const QList<QUuid>& entryIds, bool favorite)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || entryIds.isEmpty()) {
        return;
    }
    QString error;
    if (!m_session->setFavorites(entryIds, favorite, &error)) {
        if (!error.isEmpty()) {
            statusBar()->showMessage(error, 5000);
        }
        return;
    }
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
    if (entryIds.size() == 1) {
        statusBar()->showMessage(favorite ? tr("Added to Favorites.") : tr("Removed from Favorites."), 3000);
    } else {
        statusBar()->showMessage(favorite ? tr("Added %n item(s) to Favorites.", "", entryIds.size())
                                          : tr("Removed %n item(s) from Favorites.", "", entryIds.size()),
                                 3000);
    }
}

void ModernWindow::onEntryChanged(QListWidgetItem* current, QListWidgetItem* previous)
{
    const auto nextEntryId = current ? current->data(Qt::UserRole).toUuid() : QUuid();
    const auto prevEntryId = previous ? previous->data(Qt::UserRole).toUuid() : QUuid();
    if (m_editor) {
        if (!confirmDiscardDraft()) {
            const QSignalBlocker blocker(m_entries);
            if (auto* prevItem = findEntryItem(m_entries, prevEntryId)) {
                m_entries->setCurrentItem(prevItem);
            }
            return;
        }
        if (auto* nextItem = findEntryItem(m_entries, nextEntryId)) {
            const QSignalBlocker blocker(m_entries);
            m_entries->setCurrentItem(nextItem);
        }
    }
    const auto* selected = m_entries->currentItem();
    m_currentEntryId = selected ? selected->data(Qt::UserRole).toUuid() : QUuid();
    if (m_entryBatchTimer.isActive()) {
        m_pendingEntrySelectedFound = true;
        m_pendingEntryForceDetail = false;
        m_pendingEntryPrevId = m_currentEntryId;
    }
    if (m_keyHeld) {
        m_heldKeyTimer.start();
        return;
    }
    updateDetail();
}

QList<QUuid> ModernWindow::selectedEntryIds() const
{
    QList<QUuid> ids;
    if (!m_entries) {
        return ids;
    }
    for (int i = 0; i < m_entries->count(); ++i) {
        const auto* item = m_entries->item(i);
        if (item && item->isSelected()) {
            const auto id = item->data(Qt::UserRole).toUuid();
            if (!id.isNull()) {
                ids.append(id);
            }
        }
    }
    return ids;
}

void ModernWindow::onEntrySelectionChanged()
{
    if (m_editor || !m_session->isUnlocked()) {
        return;
    }
    const auto sel = selectedEntryIds();
    if (sel.size() > 1) {
        if (m_entries && m_entries->currentItem()) {
            m_currentEntryId = m_entries->currentItem()->data(Qt::UserRole).toUuid();
        }
        updateDetail();
    } else if (m_detailShowingMulti || (sel.isEmpty() && !m_currentEntryId.isNull())) {
        m_currentEntryId = sel.size() == 1 ? sel.first() : QUuid();
        updateDetail();
    } else if (sel.size() == 1 && sel.first() != m_currentEntryId) {
        // Usually it becomes the current one right after this, and is shown then
        QTimer::singleShot(0, this, [this, id = sel.first()] {
            if (!m_editor && !m_keyHeld && m_session->isUnlocked() && m_currentEntryId != id
                && selectedEntryIds() == QList<QUuid>{id}) {
                m_currentEntryId = id;
                updateDetail();
            }
        });
    }
}

void ModernWindow::updateSearchPlaceholder()
{
    if (!m_search) {
        return;
    }
    if (const auto* item = m_groups ? m_groups->currentItem() : nullptr) {
        m_listTitle->setText(item->text(0));
    }
    switch (m_activeSmartFilter) {
    case VaultSession::SmartFilter::AllItems:
        m_search->setPlaceholderText(tr("Search all items…"));
        break;
    case VaultSession::SmartFilter::Favorites:
        m_search->setPlaceholderText(tr("Search Favorites…"));
        break;
    case VaultSession::SmartFilter::Logins:
        m_search->setPlaceholderText(tr("Search logins…"));
        break;
    case VaultSession::SmartFilter::WithTotp:
        m_search->setPlaceholderText(tr("Search 2FA items…"));
        break;
    case VaultSession::SmartFilter::Passkeys:
        m_search->setPlaceholderText(tr("Search passkeys…"));
        break;
    case VaultSession::SmartFilter::Template:
        if (const auto* item = m_groups ? m_groups->currentItem() : nullptr) {
            m_search->setPlaceholderText(tr("Search %1…").arg(item->text(0)));
        } else {
            m_search->setPlaceholderText(tr("Search this type…"));
        }
        break;
    case VaultSession::SmartFilter::Weak:
        m_search->setPlaceholderText(tr("Search weak passwords…"));
        break;
    case VaultSession::SmartFilter::Reused:
        m_search->setPlaceholderText(tr("Search reused passwords…"));
        break;
    case VaultSession::SmartFilter::Expired:
        m_search->setPlaceholderText(tr("Search expired items…"));
        break;
    case VaultSession::SmartFilter::ExpiringSoon:
        m_search->setPlaceholderText(tr("Search expiring items…"));
        break;
    case VaultSession::SmartFilter::RecycleBin:
        m_search->setPlaceholderText(tr("Search Recycle Bin…"));
        break;
    case VaultSession::SmartFilter::Tag:
        m_search->setPlaceholderText(tr("Search #%1…").arg(m_activeTag));
        break;
    case VaultSession::SmartFilter::None:
        if (const auto* item = m_groups ? m_groups->currentItem() : nullptr) {
            m_search->setPlaceholderText(tr("Search %1…").arg(item->text(0)));
        } else {
            m_search->setPlaceholderText(tr("Search folder…"));
        }
        break;
    }
}

void ModernWindow::toggleSearchHelp()
{
    if (m_searchHelpPopup && m_searchHelpPopup->isVisible()) {
        m_searchHelpPopup->hide();
        return;
    }
    if (!m_searchHelpPopup) {
        m_searchHelpPopup = new QFrame(this, Qt::Popup);
        m_searchHelpPopup->setObjectName(QStringLiteral("searchHelpPopup"));
        m_searchHelpPopup->setAttribute(Qt::WA_TranslucentBackground); // The corners are round
        m_searchHelpPopup->setFixedWidth(690 + 2 * Popups::Shadow);

        auto* layout = new QVBoxLayout(m_searchHelpPopup);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(8);
        layout->addWidget(label(tr("Search Syntax"), m_searchHelpPopup, QStringLiteral("paneTitle")));
        layout->addWidget(wrapLabel(tr("Space-separated terms match with AND. Qualifiers narrow fields:"),
                                    m_searchHelpPopup,
                                    QStringLiteral("infoText")));

        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(5);
        const QList<QPair<QString, QString>> rows = {
            {QStringLiteral("title:  username:  url:  notes:"), tr("Match specific standard entry fields")},
            {QStringLiteral("tag:  group:  attr:  attach:"), tr("Match tags, folder hierarchy, attributes, or files")},
            {QStringLiteral("is:favorite  is:totp  is:passkey"), tr("Filter favorites, 2FA, or passkey items")},
            {QStringLiteral("is:weak  is:reused  is:expired  is:expiring"),
             tr("Filter Watchtower security & expiry items")},
            {QStringLiteral("\"exact phrase\"  =exact  !exclude"), tr("Exact phrases, full matches, or negated terms")},
            {QStringLiteral("+case  *regex  ?single  a | b"), tr("Case-sensitive, wildcards/regex, or logical OR")},
        };
        const auto mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        for (int i = 0; i < rows.size(); ++i) {
            auto* syntax = label(rows.at(i).first, m_searchHelpPopup, QStringLiteral("fieldLabel"));
            syntax->setFont(mono);
            syntax->setWordWrap(false);
            auto* desc = wrapLabel(rows.at(i).second, m_searchHelpPopup, QStringLiteral("infoText"));
            grid->addWidget(syntax, i, 0, Qt::AlignTop);
            grid->addWidget(desc, i, 1, Qt::AlignTop);
        }
        grid->setColumnStretch(1, 1);
        layout->addLayout(grid);
    }

    if (!m_lastAppliedStylesheet.isEmpty()) {
        m_searchHelpPopup->setStyleSheet(m_lastAppliedStylesheet);
    }
    m_searchHelpPopup->ensurePolished();
    m_searchHelpPopup->layout()->activate();
    m_searchHelpPopup->setFixedHeight(m_searchHelpPopup->layout()->totalHeightForWidth(m_searchHelpPopup->width()));
    if (m_search) {
        auto pos = m_search->mapToGlobal(QPoint(-Popups::Shadow, m_search->height() + 4 - Popups::Shadow));
        const auto winRect = frameGeometry();
        if (pos.x() + m_searchHelpPopup->width() > winRect.right() - 8) {
            pos.setX(std::max(winRect.left() + 8, winRect.right() - m_searchHelpPopup->width() - 8));
        }
        if (pos.y() + m_searchHelpPopup->height() > winRect.bottom() - 8) {
            pos.setY(
                std::max(winRect.top() + 8, m_search->mapToGlobal(QPoint(0, -m_searchHelpPopup->height() - 4)).y()));
        }
        m_searchHelpPopup->move(pos);
    }
    m_searchHelpPopup->show();
}

// The lock tells it. Only without the lock on screen a message does.
void ModernWindow::showCopied(const QString& message)
{
    if (m_lockButton->isVisible()) {
        m_lockButton->showCopied();
    } else if (!message.isEmpty()) {
        statusBar()->showMessage(message, 2500);
    }
}

void ModernWindow::copySecretToClipboard(const QString& text, const QString& statusMessage)
{
    clipboard()->setText(text);
    showCopied(statusMessage);
    if (config()->get(Config::HideWindowOnCopy).toBool()) {
        if (config()->get(Config::MinimizeOnCopy).toBool()) {
            minimizeOrHide();
        } else if (config()->get(Config::DropToBackgroundOnCopy).toBool()) {
            lower();
        }
    }
}

bool ModernWindow::isTextInputFocused() const
{
    auto* fw = QApplication::focusWidget();
    return qobject_cast<QLineEdit*>(fw) || qobject_cast<QTextEdit*>(fw) || qobject_cast<QPlainTextEdit*>(fw)
           || qobject_cast<QAbstractSpinBox*>(fw);
}

bool ModernWindow::canTriggerEntryShortcut() const
{
    return m_session->isUnlocked() && !m_session->isBusy() && !m_editor && !m_currentEntryId.isNull()
           && !isTextInputFocused();
}

void ModernWindow::updateSession(bool unlocked)
{
    if (!unlocked) {
        m_syncAgeTimer.stop();
        AutoTypeQuickDialog::clearRecentState();
        if (m_searchHelpPopup) {
            m_searchHelpPopup->hide();
        }
    }
    m_lastSyncError.clear();
    m_lastSyncErrorProfile.clear();
    hideSyncBanner();
    m_systemKeyringOpen = false;
    m_systemKeyring->clear();
    m_systemKeyringView->clear();
    cancelEdit(true);
    showDetailPane();
    const auto selected = !m_path.isEmpty();
    const auto dbTitle = selected ? ModernTheme::vaultName(m_path) : tr("New vault");
    setWindowTitle(unlocked ? tr("%1[*] — KeeWarden").arg(dbTitle)
                            : (selected ? tr("%1[*] — KeeWarden").arg(dbTitle) : tr("KeeWarden")));
    setVaultName((unlocked || selected) ? dbTitle : tr("KeeWarden"));
    m_lockButton->setEnabled(unlocked);
    const bool canEdit = unlocked && m_session->canEdit() && !m_session->isBusy();
    m_syncButton->setEnabled(canEdit && !m_syncing);
    m_newGroupButton->setEnabled(canEdit);
    m_newEntryButton->setEnabled(canEdit);
    if (m_saveAsAction) {
        m_saveAsAction->setEnabled(unlocked && m_session->canEdit() && !m_session->isBusy());
    }
    if (m_saveBackupAction) {
        m_saveBackupAction->setEnabled(unlocked && !m_session->isBusy());
    }
#ifdef KPXC_FEATURE_BROWSER
    if (m_importPasskeyAction) {
        m_importPasskeyAction->setEnabled(unlocked && m_session->canEdit() && !m_session->isBusy());
    }
#endif
    if (m_dbSettingsAction) {
        m_dbSettingsAction->setEnabled(unlocked && m_session->canEdit());
    }
    if (m_changeKeyAction) {
        m_changeKeyAction->setEnabled(unlocked && m_session->canEdit());
    }
    if (m_reportsAction) {
        m_reportsAction->setEnabled(unlocked);
    }
    if (m_manageTemplatesAction) {
        m_manageTemplatesAction->setEnabled(unlocked && m_session->canEdit() && !m_session->isBusy());
    }
    if (m_manageTagsAction) {
        m_manageTagsAction->setEnabled(unlocked && m_session->canEdit() && !m_session->isBusy());
    }
    if (m_quickAutoTypeAction) {
        m_quickAutoTypeAction->setEnabled(unlocked && autoType()->isAvailable() && !m_session->isBusy());
    }
    if (m_exportMenu) {
        m_exportMenu->setEnabled(unlocked);
    }
    updateSaveAction();
    refreshRemoteSyncContext();
    if (m_pages->currentIndex() != (unlocked ? 1 : 0)) {
        unlocked ? Curtain::open(m_body) : Curtain::close(m_body, m_vaultPicture);
    }
    m_vaultPicture = {};
    m_pages->setCurrentIndex(unlocked ? 1 : 0);
    updateVaultSwitch();
    setProperty("vaultPath", m_path);
    if (unlocked) {
        QTimer::singleShot(0, this, [this] { showWidgetNotice(); });
    }
    m_unlockTitle->setText(selected ? tr("Unlock %1").arg(ModernTheme::vaultName(m_path)) : tr("Unlock database"));
    m_recoveryNotes.clear();
    setUnlockStatus(selected ? QString() : tr("Choose a database to continue."), false);

    const bool hasValidHardwareKey = m_hardwareKeyCombo && m_hardwareKeyCombo->currentData().canConvert<YubiKeySlot>();
    if (m_useHardwareKey) {
        const QSignalBlocker checkBlock(m_useHardwareKey);
        if (!selected || unlocked || !hasValidHardwareKey) {
            m_useHardwareKey->setChecked(false);
        } else if (m_rememberedYubiKeySlot) {
            bool matched = false;
            for (int i = 0; i < m_hardwareKeyCombo->count(); ++i) {
                if (m_hardwareKeyCombo->itemData(i).canConvert<YubiKeySlot>()
                    && m_hardwareKeyCombo->itemData(i).value<YubiKeySlot>() == *m_rememberedYubiKeySlot) {
                    const QSignalBlocker comboBlock(m_hardwareKeyCombo);
                    m_hardwareKeyCombo->setCurrentIndex(i);
                    matched = true;
                    break;
                }
            }
            m_useHardwareKey->setChecked(matched);
        } else {
            m_useHardwareKey->setChecked(false);
        }
    }
    setUnlockBusy(m_unlocking);
    if (!unlocked) {
        refreshRecentDatabases();
    }

    {
        cancelPendingEntryUpdates();
        ++m_fileHashGeneration;
        m_healthScanActive = false;
        const QSignalBlocker groupBlock(m_groups);
        const QSignalBlocker searchBlock(m_search);
        const QSignalBlocker sortBlock(m_sortCombo);
        const QSignalBlocker entryBlock(m_entries);
        m_sidebarDrag->cancel();
        m_groups->clear();
        m_searchDebounceTimer.stop();
        m_search->clear();
        restoreSortOrder();
        m_entries->clear();
    }
    m_rootPopCandidate = nullptr;
    m_activeSmartFilter = VaultSession::SmartFilter::AllItems;
    m_currentGroupId = QUuid();
    m_activeTag.clear();
    m_activeTemplateId.clear();
    m_quickFilter = QuickFilterKind::All;
    m_quickFilterTemplateId.clear();
    m_currentEntryId = QUuid();
    m_customIconCache.clear();
    m_resolvedIconCache.clear();
    m_clearFiltersButton->setVisible(false);
    m_entriesCountLabel->clear();
    applyThemeStyles();
    updateDetail();

    if (unlocked) {
        if (!m_session->canEdit()) {
            statusBar()->showMessage(tr("This database uses a newer KDBX version. Editing is disabled."));
        }
#ifdef KPXC_FEATURE_SSHAGENT
        if (!m_wasUnlocked) {
            if (auto db = m_session->legacyDatabase()) {
                sshAgent()->databaseUnlocked(db);
            }
        }
#endif
        refreshGroups();
        updateEntries();
        m_systemKeyring->reload();
        // Otherwise it goes to the first button
        m_entries->setFocus();
    } else {
        rebuildQuickFilterChips();
        if (selected) {
            m_password->setFocus();
        }
    }

    connectDatabaseSignals(unlocked ? m_session->legacyDatabase() : QSharedPointer<Database>{});

    if (m_trayIcon) {
        m_trayIcon->setIcon(icons()->trayIcon(unlocked));
        m_trayIcon->setToolTip(
            windowTitle().replace(QStringLiteral("[*]"), isWindowModified() ? QStringLiteral("*") : QString()));
    }
    rebuildTrayMenu();
    if (m_barService && m_barService->isRunning()) {
        updateBarService();
    }

    if (m_frontendHost) {
        if (unlocked && !m_wasUnlocked) {
            m_frontendHost->emitDatabaseUnlocked();
        } else if (!unlocked && m_wasUnlocked) {
            m_frontendHost->emitDatabaseLocked();
            AutoTypeQuickDialog::clearRecentState();
        }
    }
    m_wasUnlocked = unlocked;
}

void ModernWindow::rebuildQuickFilterChips()
{
    if (!m_quickFilterScroll || !m_quickFilterContainer || !m_quickFilterLayout) {
        return;
    }

    while (auto* item = m_quickFilterLayout->takeAt(0)) {
        if (auto* w = item->widget()) {
            w->hide();
            w->setParent(nullptr);
            w->deleteLater();
        }
        delete item;
    }

    const bool showChips = m_session->isUnlocked() && m_activeSmartFilter == VaultSession::SmartFilter::AllItems;
    m_quickFilterScroll->setVisible(showChips);
    if (!showChips) {
        m_quickFilter = QuickFilterKind::All;
        m_quickFilterTemplateId.clear();
        m_quickFilterLayout->addStretch(1);
        return;
    }

    const auto stats = m_session->summaryFast();
    const auto templates = m_session->templates();
    bool templateStillActive = false;

    const auto addChip =
        [this](const QString& text, const QString& objectName, QuickFilterKind kind, const QString& templateId = {}) {
            auto* chip = new QPushButton(ModernTheme::plainActionText(text), m_quickFilterContainer);
            chip->setObjectName(objectName);
            chip->setCheckable(true);
            chip->setProperty("role", QStringLiteral("filterChip"));
            chip->setProperty("quickFilterKind", static_cast<int>(kind));
            chip->setProperty("quickFilterTemplateId", templateId);
            chip->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            const bool active =
                (m_quickFilter == kind) && (kind != QuickFilterKind::Template || m_quickFilterTemplateId == templateId);
            chip->setChecked(active);
            connect(chip, &QPushButton::clicked, this, [this, kind, templateId](bool checked) {
                if (kind != QuickFilterKind::All && !checked) {
                    setQuickFilter(QuickFilterKind::All);
                } else {
                    setQuickFilter(kind, templateId);
                }
            });
            m_quickFilterLayout->addWidget(chip);
        };

    addChip(tr("All"), QStringLiteral("quickChip_all"), QuickFilterKind::All);
    addChip(tr("Favorites"), QStringLiteral("quickChip_favorites"), QuickFilterKind::Favorites);
    addChip(tr("Logins"), QStringLiteral("quickChip_logins"), QuickFilterKind::Logins);
    addChip(tr("2FA"), QStringLiteral("quickChip_totp"), QuickFilterKind::Totp);
    addChip(tr("Passkeys"), QStringLiteral("quickChip_passkeys"), QuickFilterKind::Passkeys);

    for (const auto& tmpl : templates) {
        if (stats.templateCounts.value(tmpl.id, 0) > 0) {
            if (m_quickFilter == QuickFilterKind::Template && m_quickFilterTemplateId == tmpl.id) {
                templateStillActive = true;
            }
            addChip(
                tmpl.name, QStringLiteral("quickChip_template_%1").arg(tmpl.id), QuickFilterKind::Template, tmpl.id);
        }
    }

    if (m_quickFilter == QuickFilterKind::Template && !templateStillActive) {
        m_quickFilter = QuickFilterKind::All;
        m_quickFilterTemplateId.clear();
        if (auto* allBtn = m_quickFilterContainer->findChild<QPushButton*>(QStringLiteral("quickChip_all"))) {
            const QSignalBlocker b(allBtn);
            allBtn->setChecked(true);
        }
    }
    m_quickFilterLayout->addStretch(1);
}

void ModernWindow::setQuickFilter(QuickFilterKind kind, const QString& templateId)
{
    m_quickFilter = kind;
    m_quickFilterTemplateId = (kind == QuickFilterKind::Template) ? templateId : QString();
    if (m_quickFilterContainer) {
        const auto chips = m_quickFilterContainer->findChildren<QPushButton*>();
        for (auto* chip : chips) {
            const auto chipKind = static_cast<QuickFilterKind>(chip->property("quickFilterKind").toInt());
            const auto chipTmpl = chip->property("quickFilterTemplateId").toString();
            const bool active = (chipKind == m_quickFilter)
                                && (m_quickFilter != QuickFilterKind::Template || chipTmpl == m_quickFilterTemplateId);
            const QSignalBlocker blocker(chip);
            chip->setChecked(active);
        }
    }
    updateEntries({}, false);
}

void ModernWindow::cancelPendingEntryUpdates()
{
    ++m_entriesQueryGeneration;
    m_entriesUpdating = false;
    m_entryBatchTimer.stop();
    m_entriesBusyTimer.stop();
    m_pendingEntryMatches.clear();
    m_pendingEntryNextIndex = 0;
    m_pendingEntryTargetId = QUuid();
    m_pendingEntryPrevId = QUuid();
    m_pendingEntryForceDetail = false;
    m_pendingEntryTargetExists = false;
    m_pendingEntrySelectedFound = false;
    m_pendingEntryMatchCount = 0;
}

void ModernWindow::restoreSortOrder()
{
    // Stored by name, so that changing the list later does not change the meaning of saved values
    const auto name = config()->get(Config::GUI_ModernEntrySortOrder).toString().toLatin1();
    bool known = false;
    const int order = QMetaEnum::fromType<VaultSession::SortOrder>().keyToValue(name.constData(), &known);
    const int index = known ? m_sortCombo->findData(order) : -1;
    m_sortCombo->setCurrentIndex(std::max(0, index));
}

void ModernWindow::updateEntries(const QUuid& selectEntryId, bool forceDetailRefresh, bool preferAsync)
{
    const bool hasQuickFilter =
        (m_activeSmartFilter == VaultSession::SmartFilter::AllItems && m_quickFilter != QuickFilterKind::All);
    const bool hasActiveFilters = !m_search->text().trimmed().isEmpty() || hasQuickFilter;
    m_clearFiltersButton->setVisible(hasActiveFilters);

    cancelPendingEntryUpdates();
    m_entriesUpdating = m_session->isUnlocked();
    const quint64 generation = m_entriesQueryGeneration;
    const auto prevEntryId = m_currentEntryId;
    const auto targetId = !selectEntryId.isNull() ? selectEntryId : m_currentEntryId;

    if (!m_session->isUnlocked()) {
        {
            QSignalBlocker blocker(m_entries);
            m_entries->clear();
        }
        m_currentEntryId = QUuid();
        m_entriesCountLabel->clear();
        updateDetail();
        return;
    }

    if (m_session->isBusy()) {
        // The session returns no entries during a save, which runs a nested event loop. Keep the list until it is done.
        QTimer::singleShot(
            SessionBusyRetryMs, this, [this, generation, selectEntryId, forceDetailRefresh, preferAsync] {
                if (generation == m_entriesQueryGeneration) {
                    updateEntries(selectEntryId, forceDetailRefresh, preferAsync);
                }
            });
        return;
    }

    VaultSession::EntryFilter filter;
    filter.smart = m_activeSmartFilter;
    filter.groupId = m_currentGroupId;
    filter.tag = m_activeTag;
    filter.templateId = m_activeTemplateId;
    if (m_activeSmartFilter == VaultSession::SmartFilter::AllItems) {
        switch (m_quickFilter) {
        case QuickFilterKind::All:
            break;
        case QuickFilterKind::Favorites:
            filter.smart = VaultSession::SmartFilter::Favorites;
            break;
        case QuickFilterKind::Logins:
            filter.smart = VaultSession::SmartFilter::Logins;
            break;
        case QuickFilterKind::Totp:
            filter.smart = VaultSession::SmartFilter::WithTotp;
            break;
        case QuickFilterKind::Passkeys:
            filter.smart = VaultSession::SmartFilter::Passkeys;
            break;
        case QuickFilterKind::Template:
            filter.smart = VaultSession::SmartFilter::Template;
            filter.templateId = m_quickFilterTemplateId;
            break;
        }
    }
    filter.query = m_search->text();
    if (!m_keptEntryId.isNull()) {
        if (!m_keptEntryView) {
            m_keptEntryView = filter;
        }
        const auto& view = *m_keptEntryView;
        if (view.smart == filter.smart && view.groupId == filter.groupId && view.tag == filter.tag
            && view.templateId == filter.templateId && view.query == filter.query) {
            filter.alwaysIncludeId = m_keptEntryId;
        } else {
            m_keptEntryId = QUuid();
        }
    }
    filter.sort = static_cast<VaultSession::SortOrder>(m_sortCombo->currentData().toInt());

    const auto snap = m_session->snapshot();
    if (snap && !snap->weakCountComplete && !m_healthScanActive
        && (filter.smart == VaultSession::SmartFilter::Weak
            || filter.query.contains(QLatin1String("is:weak"), Qt::CaseInsensitive))) {
        scheduleAsyncWeakPasswordScan();
    }

    std::optional<QSet<QUuid>> textMatches;
    if (!VaultSession::extractTextSearchQuery(filter.query).isEmpty()) {
        textMatches = m_session->searchCandidateIds(filter);
    }

    const QDateTime nowUtc = Clock::currentDateTimeUtc();
    const bool runAsync = snap && (preferAsync || snap->records.size() >= 100);
    if (runAsync) {
        m_entriesBusyTimer.start();
        AsyncTask::runThenCallback(
            [snap, filter, textMatches = std::move(textMatches), nowUtc]() {
                return VaultSession::querySnapshot(snap, filter, textMatches, nowUtc);
            },
            this,
            [this, generation, targetId, prevEntryId, forceDetailRefresh](QList<VaultSession::EntryItem> matches) {
                beginPopulateEntries(generation, std::move(matches), targetId, prevEntryId, forceDetailRefresh);
            });
    } else {
        auto matches = VaultSession::querySnapshot(snap, filter, textMatches, nowUtc);
        beginPopulateEntries(generation, std::move(matches), targetId, prevEntryId, forceDetailRefresh);
    }
}

void ModernWindow::beginPopulateEntries(quint64 generation,
                                        QList<VaultSession::EntryItem> matches,
                                        const QUuid& targetId,
                                        const QUuid& prevEntryId,
                                        bool forceDetailRefresh)
{
    if (generation != m_entriesQueryGeneration || !m_session->isUnlocked()) {
        return;
    }
    if (m_session->isBusy()) {
        // A save started while the query was running
        QTimer::singleShot(
            SessionBusyRetryMs, this, [this, generation, matches, targetId, prevEntryId, forceDetailRefresh] {
                beginPopulateEntries(generation, matches, targetId, prevEntryId, forceDetailRefresh);
            });
        return;
    }
    m_entriesBusyTimer.stop();

    m_pendingEntryMatches = std::move(matches);
    m_pendingEntryNextIndex = 0;
    m_pendingEntryTargetId = targetId;
    m_pendingEntryPrevId = prevEntryId;
    m_pendingEntryForceDetail = forceDetailRefresh;
    m_pendingEntryMatchCount = m_pendingEntryMatches.size();
    m_pendingEntrySelectedFound = false;
    m_pendingEntryTargetExists = false;

    if (!targetId.isNull()) {
        for (const auto& entry : asConst(m_pendingEntryMatches)) {
            if (entry.id == targetId) {
                m_pendingEntryTargetExists = true;
                break;
            }
        }
    }

    {
        QSignalBlocker blocker(m_entries);
        m_entries->setUpdatesEnabled(false);
        const auto restoreEntriesUpdates = qScopeGuard([this] { m_entries->setUpdatesEnabled(true); });
        m_entries->clear();
    }

    m_entriesCountLabel->setText(!m_session->isUnlocked()        ? QString()
                                 : m_pendingEntryMatchCount == 1 ? tr("1 entry")
                                                                 : tr("%1 entries").arg(m_pendingEntryMatchCount));

    if (m_pendingEntryMatches.isEmpty()) {
        m_entriesUpdating = false;
        m_currentEntryId = QUuid();
        if (forceDetailRefresh || !prevEntryId.isNull() || m_detailShowingMulti) {
            updateDetail();
        }
        return;
    }

    populateNextEntryBatch();
}

void ModernWindow::populateNextEntryBatch()
{
    if (!m_session->isUnlocked() || m_pendingEntryNextIndex >= m_pendingEntryMatches.size()) {
        return;
    }
    if (m_session->isBusy()) {
        m_entryBatchTimer.start(SessionBusyRetryMs);
        return;
    }

    const int batchSize = (m_pendingEntryNextIndex == 0) ? 80 : 120;
    const int end = std::min(m_pendingEntryNextIndex + batchSize, static_cast<int>(m_pendingEntryMatches.size()));

    {
        QSignalBlocker blocker(m_entries);
        m_entries->setUpdatesEnabled(false);
        const auto restoreEntriesUpdates = qScopeGuard([this] { m_entries->setUpdatesEnabled(true); });

        for (int i = m_pendingEntryNextIndex; i < end; ++i) {
            const auto& entry = m_pendingEntryMatches.at(i);
            const auto displayTitle = entry.title.isEmpty() ? tr("Untitled entry") : entry.title;
            auto* item = new QListWidgetItem(displayTitle);
            item->setData(Qt::UserRole, entry.id);
            item->setData(ModernTheme::TitleRole, displayTitle);
            item->setData(ModernTheme::SubtitleRole,
                          !entry.subtitle.isEmpty() ? entry.subtitle : entryListSubtitle(entry));
            item->setData(ModernTheme::HasTotpRole, entry.hasTotp);
            item->setData(ModernTheme::ExpiredRole, entry.expired);
            item->setData(ModernTheme::IsFavoriteRole, entry.isFavorite);
            item->setData(ModernTheme::IconPixmapRole,
                          resolveEntryListIcon(entry.iconNumber, entry.iconUuid, entry.expired));
            m_entries->addItem(item);
            if (!m_pendingEntrySelectedFound && !m_pendingEntryTargetId.isNull()
                && entry.id == m_pendingEntryTargetId) {
                m_entries->setCurrentItem(item);
                m_currentEntryId = entry.id;
                m_pendingEntrySelectedFound = true;
            }
        }
        m_pendingEntryNextIndex = end;

        if (!m_pendingEntrySelectedFound && !m_pendingEntryTargetExists && m_entries->count() > 0) {
            m_entries->setCurrentRow(0);
            const auto* current = m_entries->currentItem();
            m_currentEntryId = current ? current->data(Qt::UserRole).toUuid() : QUuid();
            m_pendingEntrySelectedFound = true;
        }
    }

    if (m_pendingEntryNextIndex < m_pendingEntryMatches.size()) {
        if (m_pendingEntrySelectedFound
            && (m_pendingEntryForceDetail || m_currentEntryId != m_pendingEntryPrevId || m_detailShowingMulti)) {
            updateDetail();
            m_pendingEntryPrevId = m_currentEntryId;
            m_pendingEntryForceDetail = false;
        }
        m_entryBatchTimer.start(0);
    } else {
        if (!m_pendingEntrySelectedFound && m_entries->count() > 0) {
            QSignalBlocker blocker(m_entries);
            m_entries->setCurrentRow(0);
            const auto* current = m_entries->currentItem();
            m_currentEntryId = current ? current->data(Qt::UserRole).toUuid() : QUuid();
        }
        const bool needDetail =
            m_pendingEntryForceDetail || m_currentEntryId != m_pendingEntryPrevId || m_detailShowingMulti;
        m_pendingEntryMatches.clear();
        m_pendingEntryNextIndex = 0;
        m_entriesUpdating = false;
        if (needDetail) {
            updateDetail();
        }
    }
}

void ModernWindow::updateDetail()
{
    m_detailRetryTimer.stop();
    m_heldKeyTimer.stop();
    m_totpTimer.stop();
    m_totpEntryId = QUuid();
    m_totpCodeLabel = nullptr;
    m_totpProgress = nullptr;
    delete m_detail->takeWidget();

    if (m_session->isUnlocked() && m_session->isBusy()) {
        // Entries cannot be read during a save, which runs a nested event loop. Fill the pane when it is done.
        m_detailRetryTimer.start();
        return;
    }

    auto* panel = new QWidget();
    panel->setObjectName(QStringLiteral("entryDetails"));
    panel->setMinimumWidth(0);
    // One readable column: it follows the pane and stops growing on wide windows
    auto* columns = new QHBoxLayout(panel);
    columns->setContentsMargins(28, EntryBar::TopMargin, 28, 24);
    columns->setSpacing(0);
    auto* column = new QWidget(panel);
    column->setMaximumWidth(720);
    columns->addWidget(column, 1);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(18);

    const auto selectedIds = selectedEntryIds();
    m_detailShowingMulti = (selectedIds.size() > 1);
    auto* item = m_entries->currentItem();
    if (selectedIds.size() > 1) {
        const bool editable = m_session->canEdit() && !m_session->isBusy();
        bool allRecycled = true;
        bool anyRecycled = false;
        QUuid commonGroupId;
        bool firstGroup = true;
        QStringList previewTitles;

        for (int i = 0; i < selectedIds.size(); ++i) {
            const auto& entryId = selectedIds.at(i);
            const auto* raw = m_session->legacyEntry(entryId);
            const bool rec = raw && raw->isRecycled();
            allRecycled &= rec;
            anyRecycled |= rec;
            const auto gId = raw && raw->group() ? raw->group()->uuid() : QUuid();
            if (firstGroup) {
                commonGroupId = gId;
                firstGroup = false;
            } else if (commonGroupId != gId) {
                commonGroupId = QUuid();
            }
            if (i < 4) {
                const auto title = raw ? raw->title().trimmed() : QString();
                previewTitles.append(title.isEmpty() ? tr("Untitled entry") : title);
            }
        }

        auto* batchCard = new QFrame(panel);
        batchCard->setObjectName(QStringLiteral("batchSelectionCard"));
        auto* batchLayout = new QVBoxLayout(batchCard);
        batchLayout->setContentsMargins(18, 16, 18, 16);
        batchLayout->setSpacing(12);

        auto* topRow = new QHBoxLayout;
        topRow->setSpacing(8);
        topRow->addWidget(
            wrapLabel(tr("%n entries selected", "", selectedIds.size()), batchCard, QStringLiteral("paneTitle")), 1);

        auto* clearBtn = new QPushButton(tr("Clear selection"), batchCard);
        clearBtn->setObjectName(QStringLiteral("batchClearSelectionButton"));
        clearBtn->setProperty("role", QStringLiteral("subtleAction"));
        topRow->addWidget(clearBtn, 0, Qt::AlignTop);
        connect(clearBtn, &QPushButton::clicked, this, [this] {
            if (m_entries) {
                const QSignalBlocker b(m_entries);
                m_entries->clearSelection();
                m_entries->setCurrentItem(nullptr);
            }
            m_currentEntryId = QUuid();
            updateDetail();
        });
        batchLayout->addLayout(topRow);

        auto* previewList = new QVBoxLayout;
        previewList->setSpacing(4);
        for (const auto& t : previewTitles) {
            previewList->addWidget(wrapLabel(QStringLiteral("• %1").arg(t), batchCard, QStringLiteral("fieldValue")));
        }
        if (selectedIds.size() > 4) {
            previewList->addWidget(
                wrapLabel(tr("… and %n more", "", selectedIds.size() - 4), batchCard, QStringLiteral("infoText")));
        }
        batchLayout->addLayout(previewList);

        auto* actionRow = new QHBoxLayout;
        actionRow->setSpacing(8);

        auto* moveBtn = new QPushButton(tr("Move to Folder"), batchCard);
        moveBtn->setObjectName(QStringLiteral("batchMoveButton"));
        moveBtn->setProperty("role", QStringLiteral("subtleAction"));
        moveBtn->setProperty("hasMenu", true);
        moveBtn->setEnabled(editable && !anyRecycled);
        auto* moveMenu = new QMenu(moveBtn);
        if (editable && !anyRecycled) {
            connect(moveMenu, &QMenu::aboutToShow, this, [this, moveMenu, selectedIds, commonGroupId] {
                if (moveMenu->isEmpty()) {
                    populateMoveEntriesMenu(moveMenu, selectedIds, commonGroupId);
                }
            });
        }
        moveBtn->setMenu(moveMenu);
        actionRow->addWidget(moveBtn);

        if (allRecycled) {
            auto* restoreBtn = new QPushButton(tr("Restore"), batchCard);
            restoreBtn->setObjectName(QStringLiteral("batchRestoreButton"));
            restoreBtn->setProperty("role", QStringLiteral("subtleAction"));
            restoreBtn->setEnabled(editable);
            actionRow->addWidget(restoreBtn);
            connect(restoreBtn, &QPushButton::clicked, this, [this, selectedIds] { restoreEntries(selectedIds); });
        }

        const bool permanent = allRecycled || !m_session->recycleBinEnabled();
        auto* deleteBtn = new QPushButton(permanent ? tr("Delete permanently…") : tr("Move to Recycle Bin"), batchCard);
        deleteBtn->setObjectName(QStringLiteral("batchDeleteButton"));
        deleteBtn->setProperty("role", QStringLiteral("dangerAction"));
        deleteBtn->setEnabled(editable);
        actionRow->addWidget(deleteBtn);
        connect(deleteBtn, &QPushButton::clicked, this, [this] { deleteOrRecycleSelectedEntries(); });

        actionRow->addStretch();
        batchLayout->addLayout(actionRow);
        layout->addWidget(batchCard);
    } else if (item && !m_currentEntryId.isNull()) {
        const auto id = item->data(Qt::UserRole).toUuid();
        auto details = m_session->details(id);
        if (config()->get(Config::Security_HideNotes).toBool()) {
            for (auto& field : details.fields) {
                field.protectedValue |= !field.custom && field.key == EntryAttributes::NotesKey;
            }
        }
        const auto editable = m_session->canEdit() && !m_session->isBusy();

        auto* header = new QHBoxLayout;
        header->setSpacing(4);

        auto* entryIcon = new EntryIconButton(false, panel);
        entryIcon->setObjectName(QStringLiteral("viewIconButton"));
        entryIcon->setIcon(resolveIcon(details.iconNumber, details.iconUuid, details.expired, IconSize::Large));
        auto* bar = new EntryBar(panel);
        bar->setIcon(entryIcon);

        bar->setTitle(entryDisplayTitle(details))->setObjectName(QStringLiteral("viewEntryTitle"));
        header->addWidget(bar, 1000);
        header->addSpacing(4);
        auto* moreButton = iconButton(tr("More"), panel, QStringLiteral("ui-menu"));
        moreButton->setProperty("role", QStringLiteral("subtleAction")); // A round one beside the name
        header->addWidget(moreButton, 0, Qt::AlignVCenter);
        header->addStretch(1);

        if (details.isTemplateDefinition) {
            auto* useButton = new QPushButton(tr("Use this type"), panel);
            useButton->setObjectName(QStringLiteral("viewUseTemplateButton"));
            useButton->setProperty("role", QStringLiteral("primaryAction"));
            useButton->setEnabled(editable);
            header->addWidget(useButton, 0, Qt::AlignVCenter);
            connect(useButton, &QPushButton::clicked, this, [this, id] {
                startNewEntryWithTemplate(Tools::uuidToHex(id).toUpper());
            });
        } else if (details.recycled) {
            auto* restoreButton = new QPushButton(tr("Restore"), panel);
            restoreButton->setObjectName(QStringLiteral("viewRestoreButton"));
            restoreButton->setProperty("role", QStringLiteral("subtleAction"));
            restoreButton->setEnabled(editable);
            header->addWidget(restoreButton, 0, Qt::AlignVCenter);
            connect(restoreButton, &QPushButton::clicked, this, [this, id] { restoreEntry(id); });
        }

        if (!details.isTemplateDefinition && !details.recycled && autoType()->isAvailable()) {
            auto* autoTypeButton = iconButton(tr("Auto-Type"), panel);
            autoTypeButton->setObjectName(QStringLiteral("detailAutoTypeButton"));
            autoTypeButton->setIcon(icons()->icon(QStringLiteral("auto-type")));
            const bool canAutoType = details.autoTypeEnabled && details.groupAutoTypeEnabled;
            autoTypeButton->setEnabled(canAutoType);
            autoTypeButton->setToolTip(canAutoType ? tr("Auto-Type")
                                                   : tr("Auto-Type is disabled for this entry or folder"));
            auto* autoTypeMenu = new QMenu(autoTypeButton);
            autoTypeMenu->setObjectName(QStringLiteral("detailAutoTypeMenu"));
            populateAutoTypeMenu(autoTypeMenu, id, details);
            autoTypeButton->setMenu(autoTypeMenu);
            header->addWidget(autoTypeButton, 0, Qt::AlignVCenter);
        }

        if (!details.isTemplateDefinition && !details.recycled) {
            auto* favButton =
                iconButton(details.isFavorite ? tr("Remove from Favorites") : tr("Add to Favorites"), panel);
            favButton->setObjectName(QStringLiteral("viewFavoriteButton"));
            favButton->setProperty("favorite", details.isFavorite);
            favButton->setProperty("role", QStringLiteral("subtleAction")); // A round one beside "Edit"
            favButton->setCheckable(true);
            favButton->setChecked(details.isFavorite);
            favButton->setIcon(details.isFavorite ? QIcon(QStringLiteral(":/modern/icons/star-filled.svg"))
                                                  : icons()->icon(QStringLiteral("ui-star")));
            favButton->setEnabled(editable);
            header->addWidget(favButton, 0, Qt::AlignVCenter);
            header->addSpacing(4);
            connect(favButton, &QPushButton::clicked, this, [this, id, fav = details.isFavorite] {
                setEntriesFavorite({id}, !fav);
            });
        }

        auto* editButton = new QPushButton(details.isTemplateDefinition ? tr("Edit type") : tr("Edit"), panel);
        editButton->setObjectName(QStringLiteral("viewEditButton"));
        editButton->setFixedHeight(30);
        editButton->setProperty("role", QStringLiteral("subtleAction"));
        editButton->setEnabled(editable);
        connect(editButton, &QPushButton::clicked, this, [this, id] { startEditEntry(id, false); });

        moreButton->setObjectName(QStringLiteral("viewMoreButton"));
        moreButton->setEnabled(editable);
        auto* moreMenu = new QMenu(moreButton);
        if (details.totp.valid) {
            auto* copyPasswordTotpAction =
                moreMenu->addAction(icons()->icon(QStringLiteral("totp-copy")), tr("Copy Password + TOTP"));
            copyPasswordTotpAction->setObjectName(QStringLiteral("actionCopyPasswordTotp"));
            connect(copyPasswordTotpAction, &QAction::triggered, this, [this, id] { copyEntryPasswordTotp(id); });
            moreMenu->addSeparator();
        }

        auto* duplicateAction = moreMenu->addAction(icons()->icon(QStringLiteral("entry-clone")), tr("Duplicate"));
        duplicateAction->setEnabled(editable && !details.recycled);
        connect(duplicateAction, &QAction::triggered, this, [this, id] { duplicateEntry(id); });

        auto* cloneOptionsAction =
            moreMenu->addAction(icons()->icon(QStringLiteral("entry-clone")), tr("Clone with options…"));
        cloneOptionsAction->setObjectName(QStringLiteral("actionCloneWithOptions"));
        cloneOptionsAction->setEnabled(editable && !details.recycled);
        connect(cloneOptionsAction, &QAction::triggered, this, [this, id] { cloneEntryInteractive(id); });

        auto* moveMenu = moreMenu->addMenu(icons()->icon(QStringLiteral("ui-folder")), tr("Move to Folder"));
        moveMenu->setEnabled(editable && !details.recycled);
        if (editable && !details.recycled) {
            const auto entryGroupId = details.groupId;
            connect(moveMenu, &QMenu::aboutToShow, this, [this, moveMenu, id, entryGroupId] {
                if (moveMenu->isEmpty()) {
                    populateMoveEntryMenu(moveMenu, id, entryGroupId);
                }
            });
        }

        auto* tagsMenu = moreMenu->addMenu(icons()->icon(QStringLiteral("tag")), tr("Tags"));
        tagsMenu->setObjectName(QStringLiteral("menuEntryTags"));
        tagsMenu->setEnabled(editable && !details.recycled);
        if (editable && !details.recycled) {
            populateTagsMenu(tagsMenu, {id});
        }
        auto* attachAction = moreMenu->addAction(icons()->icon(QStringLiteral("document-open")), tr("Attach file…"));
        attachAction->setObjectName(QStringLiteral("actionAttachFile"));
        attachAction->setEnabled(editable && !details.recycled);
        connect(attachAction, &QAction::triggered, this, [this, id] { attachFileToEntry(id); });
        if (details.recycled) {
            auto* restoreAction = moreMenu->addAction(icons()->icon(QStringLiteral("entry-restore")), tr("Restore"));
            connect(restoreAction, &QAction::triggered, this, [this, id] { restoreEntry(id); });
        }
#ifdef KPXC_FEATURE_BROWSER
        auto* importPasskeyAction =
            moreMenu->addAction(icons()->icon(QStringLiteral("document-import")), tr("Import Passkey…"));
        importPasskeyAction->setObjectName(QStringLiteral("actionEntryImportPasskey"));
        importPasskeyAction->setEnabled(editable && !details.recycled);
        connect(importPasskeyAction, &QAction::triggered, this, [this, id] { importPasskeyInteractive(id); });
        if (details.passkey.present) {
            auto* removePasskeyAction =
                moreMenu->addAction(icons()->icon(QStringLiteral("entry-delete")), tr("Remove Passkey…"));
            removePasskeyAction->setObjectName(QStringLiteral("actionEntryRemovePasskey"));
            removePasskeyAction->setEnabled(editable && !details.recycled);
            connect(removePasskeyAction, &QAction::triggered, this, [this, id] { removePasskeyInteractive(id); });
        }
#endif
        if (!details.isTemplateDefinition && !details.recycled) {
            moreMenu->addSeparator();
            auto* saveAsTemplateAction =
                moreMenu->addAction(icons()->icon(QStringLiteral("entry-new")), tr("Save as Type…"));
            saveAsTemplateAction->setObjectName(QStringLiteral("actionSaveAsTemplate"));
            saveAsTemplateAction->setEnabled(editable);
            connect(
                saveAsTemplateAction, &QAction::triggered, this, [this, id] { saveEntryAsTemplateInteractive(id); });
        }
        moreMenu->addSeparator();
        const bool permanent = details.recycled || !m_session->recycleBinEnabled();
        auto* deleteAction =
            moreMenu->addAction(icons()->icon(permanent ? QStringLiteral("trash") : QStringLiteral("entry-delete")),
                                permanent ? tr("Delete permanently…") : tr("Move to Recycle Bin"));
        connect(deleteAction, &QAction::triggered, this, [this, id] { deleteOrRecycleEntry(id); });
        moreButton->setMenu(moreMenu);
        Popups::endWithButton(moreMenu);
        header->addSpacing(4);
        header->addWidget(editButton, 0, Qt::AlignVCenter);
        layout->addLayout(header);

        if (details.isTemplateDefinition || details.passkey.present || details.expired
            || (details.expires && details.expiryTime.isValid()) || details.recycled || !details.tags.isEmpty()) {
            auto* badges = new QHBoxLayout;
            badges->setSpacing(6);
            if (details.isTemplateDefinition) {
                auto* pill = label(tr("Type"), panel);
                pill->setObjectName(QStringLiteral("badgePill"));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            }
            if (details.passkey.present) {
                auto* pill = label(tr("Passkey"), panel);
                pill->setObjectName(QStringLiteral("badgePill"));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            }
            if (details.expired) {
                auto* pill = label(tr("Expired"), panel);
                pill->setObjectName(QStringLiteral("expiredPill"));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            } else if (details.expires && details.expiryTime.isValid()) {
                auto* pill = label(
                    tr("Expires %1").arg(QLocale::system().toString(details.expiryTime, QLocale::ShortFormat)), panel);
                pill->setObjectName(QStringLiteral("viewExpiryPill"));
                constexpr int SoonDays = 30;
                pill->setProperty("soon", details.expiryTime < Clock::currentDateTimeUtc().addDays(SoonDays));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            }
            if (details.recycled) {
                auto* pill = label(tr("In Recycle Bin"), panel);
                pill->setObjectName(QStringLiteral("badgePill"));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            }
            for (const auto& tag : details.tags) {
                if (tag == QLatin1String("Favorite")) {
                    continue; // The star says it
                }
                auto* pill = label(tag, panel);
                pill->setObjectName(QStringLiteral("tagPill"));
                pill->setWordWrap(false);
                badges->addWidget(pill);
            }
            badges->addStretch();
            layout->addLayout(badges);
        }

        // A quiet label on the left, the value next to it, icon-only actions on the right
        const auto addFieldRow = [](QWidget* card, QVBoxLayout* cardLayout, bool divider, const QString& name) {
            if (divider) {
                cardLayout->addWidget(makeDivider(card));
            }
            auto* row = new QHBoxLayout;
            row->setContentsMargins(0, 6, 0, 6);
            row->setSpacing(2);
            auto* nameLabel = wrapLabel(name, card, QStringLiteral("fieldLabel"));
            nameLabel->setFixedWidth(146);
            nameLabel->setContentsMargins(0, 6, 12, 6);
            row->addWidget(nameLabel, 0, Qt::AlignTop);
            cardLayout->addLayout(row);
            return row;
        };

        const auto addCardField = [&](QWidget* card,
                                      QVBoxLayout* cardLayout,
                                      bool addDividerBefore,
                                      const VaultSession::Field& field) {
            auto* row = addFieldRow(card, cardLayout, addDividerBefore, field.label);
            const auto valueRole = (field.key == EntryAttributes::URLKey && !field.protectedValue && field.hasValue)
                                       ? QStringLiteral("urlValue")
                                       : QStringLiteral("fieldValue");
            auto* value = wrapLabel(field.protectedValue ? (field.hasValue ? MaskedPlaceholder : QString())
                                                         : (field.hasValue ? field.value : tr("Empty")),
                                    card,
                                    field.hasValue ? valueRole : QStringLiteral("infoText"));
            value->setTextInteractionFlags(field.protectedValue ? Qt::NoTextInteraction : Qt::TextSelectableByMouse);
            if (field.key == EntryAttributes::PasswordKey) {
                value->setObjectName(QStringLiteral("viewPasswordValue"));
            } else if (!field.custom && field.key == EntryAttributes::NotesKey) {
                value->setObjectName(QStringLiteral("viewNotesValue"));
            } else if (field.custom) {
                value->setObjectName(QStringLiteral("viewCustomField_%1").arg(field.key));
            }
            if (field.hasValue && !field.protectedValue
                && (field.key == QLatin1String("Key Type") || field.key == QLatin1String("Fingerprint")
                    || field.key == QLatin1String("Public Key"))) {
                value->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            }
            value->setContentsMargins(0, 6, 8, 6);
            if (field.key == EntryAttributes::PasswordKey && field.hasValue) {
                auto* valueBox = new QVBoxLayout;
                valueBox->setSpacing(0);
                valueBox->addWidget(value);
                auto* strength = label(PasswordGeneratorPanel::strengthText(details.passwordStrength), card);
                strength->setObjectName(QStringLiteral("viewPasswordStrength"));
                strength->setProperty("strengthQuality",
                                      ModernTheme::strengthQualityName(details.passwordStrength.quality));
                strength->setWordWrap(false);
                valueBox->addWidget(strength);
                valueBox->addSpacing(4);
                row->addLayout(valueBox, 1);
            } else {
                row->addWidget(value, 1);
            }

            if (field.protectedValue && field.hasValue) {
                if (field.custom || field.key != EntryAttributes::NotesKey) {
                    auto* large =
                        iconButton(tr("Show %1 in large type").arg(field.label), card, QStringLiteral("ui-expand"));
                    large->setObjectName(field.key == EntryAttributes::PasswordKey
                                             ? QStringLiteral("viewPasswordLargeType")
                                             : QStringLiteral("viewLargeType_%1").arg(field.key));
                    row->addWidget(large, 0, Qt::AlignTop);
                    connect(large,
                            &QPushButton::clicked,
                            this,
                            [this, id, key = field.key, name = field.label, title = entryDisplayTitle(details)] {
                                if (m_session->isUnlocked() && !m_session->isBusy()) {
                                    LargeTypeView::open(this, title, name, m_session->fieldValue(id, key));
                                }
                            });
                }
                auto* reveal = iconButton(tr("Reveal %1").arg(field.label), card, QStringLiteral("password-show-on"));
                reveal->setCheckable(true);
                if (field.key == EntryAttributes::PasswordKey) {
                    reveal->setObjectName(QStringLiteral("viewPasswordReveal"));
                } else if (!field.custom && field.key == EntryAttributes::NotesKey) {
                    reveal->setObjectName(QStringLiteral("viewNotesReveal"));
                } else if (field.custom) {
                    reveal->setObjectName(QStringLiteral("viewCustomReveal_%1").arg(field.key));
                }
                row->addWidget(reveal, 0, Qt::AlignTop);
                const auto normalFont = value->font();
                const QPointer<QWidget> panelPtr(panel);
                connect(reveal,
                        &QPushButton::toggled,
                        this,
                        [this, id, key = field.key, value, reveal, normalFont, panelPtr](bool show) {
                            if (show && m_session->isUnlocked() && !m_session->isBusy()) {
                                value->setTextInteractionFlags(Qt::TextSelectableByMouse);
                                value->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                                value->setText(m_session->fieldValue(id, key));
                                reveal->setIcon(icons()->icon(QStringLiteral("password-show-off")));
                            } else {
                                value->setTextInteractionFlags(Qt::NoTextInteraction);
                                value->setFont(normalFont);
                                value->setText(MaskedPlaceholder);
                                reveal->setIcon(icons()->icon(QStringLiteral("password-show-on")));
                            }
                            value->updateGeometry();
                            if (panelPtr && panelPtr->layout()) {
                                panelPtr->layout()->invalidate();
                                panelPtr->layout()->activate();
                                panelPtr->adjustSize();
                            }
                        });
            }

            if (field.key == EntryAttributes::URLKey && field.hasValue && !field.protectedValue
                && !VaultSession::parseLink(field.value).app) {
                auto* openUrl = iconButton(tr("Open %1").arg(field.label), card, QStringLiteral("web"));
                openUrl->setObjectName(QStringLiteral("viewOpenUrlButton"));
                row->addWidget(openUrl, 0, Qt::AlignTop);
                connect(openUrl, &QPushButton::clicked, this, [this, id] { openEntryUrl(id); });
            }

            auto* copy = iconButton(tr("Copy %1").arg(field.label), card, QStringLiteral("clipboard-text"));
            copy->setEnabled(field.hasValue);
            if (field.key == EntryAttributes::PasswordKey) {
                copy->setObjectName(QStringLiteral("viewPasswordCopy"));
            } else if (field.key == EntryAttributes::UserNameKey) {
                copy->setObjectName(QStringLiteral("viewUsernameCopy"));
            } else if (field.key == EntryAttributes::URLKey) {
                copy->setObjectName(QStringLiteral("viewUrlCopy"));
            }
            row->addWidget(copy, 0, Qt::AlignTop);
            connect(copy, &QPushButton::clicked, this, [this, id, key = field.key, labelText = field.label] {
                if (m_session->isUnlocked() && !m_session->isBusy()) {
                    copySecretToClipboard(m_session->fieldValue(id, key), tr("%1 copied to clipboard.").arg(labelText));
                }
            });
        };

        const auto addTotpRow = [&](QWidget* card, QVBoxLayout* cardLayout, bool addDividerBefore) {
            auto* totpRow = addFieldRow(card, cardLayout, addDividerBefore, tr("One-time password"));
            if (details.totp.valid) {
                m_totpCodeLabel = label({}, card, QStringLiteral("totpCode"));
                m_totpCodeLabel->setObjectName(QStringLiteral("viewTotpCode"));
                m_totpCodeLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                m_totpCodeLabel->setWordWrap(false);

                auto* qrTotp = iconButton(tr("Show TOTP QR code"), card, QStringLiteral("qrcode"));
                qrTotp->setObjectName(QStringLiteral("viewTotpQrButton"));

                auto* copyTotp = iconButton(tr("Copy One-time password"), card, QStringLiteral("totp-copy"));
                copyTotp->setObjectName(QStringLiteral("viewTotpCopy"));

                auto* ring = new CountdownRing(card);
                m_totpProgress = ring;
                m_totpProgress->setObjectName(QStringLiteral("totpProgressBar"));
                m_totpProgress->setRange(0, static_cast<int>(details.totp.step));

                totpRow->addWidget(m_totpCodeLabel, 0, Qt::AlignTop);
                ring->setTexts(qobject_cast<QLabel*>(totpRow->itemAt(0)->widget()), m_totpCodeLabel);
                totpRow->addStretch(1);
                totpRow->addWidget(m_totpProgress);
                if (config()->get(Config::Security_HideTotpPreviewPanel).toBool()) {
                    m_totpCodeLabel->setProperty("concealed", true);
                    auto* reveal = iconButton(tr("Reveal one-time password"), card, QStringLiteral("password-show-on"));
                    reveal->setObjectName(QStringLiteral("viewTotpReveal"));
                    reveal->setCheckable(true);
                    totpRow->addWidget(reveal);
                    connect(reveal, &QPushButton::toggled, this, [this, reveal](bool show) {
                        reveal->setIcon(icons()->icon(show ? QStringLiteral("password-show-off")
                                                           : QStringLiteral("password-show-on")));
                        if (m_totpCodeLabel) {
                            m_totpCodeLabel->setProperty("concealed", !show);
                            updateLiveTotp();
                        }
                    });
                }
                totpRow->addWidget(qrTotp);
                totpRow->addWidget(copyTotp);
                connect(qrTotp, &QPushButton::clicked, this, [this, id] { showTotpQrDialog(id); });
                connect(copyTotp, &QPushButton::clicked, this, [this, id] {
                    if (m_session->isUnlocked() && !m_session->isBusy()) {
                        const auto current = m_session->totpCode(id);
                        if (current.valid) {
                            copySecretToClipboard(current.code, tr("One-time password copied to clipboard."));
                        }
                    }
                });

                m_totpEntryId = id;
                updateLiveTotp();
                m_totpTimer.start();
            } else {
                auto* invalid =
                    wrapLabel(tr("Invalid one-time password configuration"), card, QStringLiteral("infoText"));
                invalid->setContentsMargins(0, 6, 0, 6);
                totpRow->addWidget(invalid, 1);
            }
        };

        // A secure note is a page of text, not a card of fields
        const bool isNote = !details.isTemplateDefinition && NotePanel::isNoteType(details.templateName);
        if (isNote) {
            // All the room there is, unlike the column of fields
            column->setMaximumWidth(QWIDGETSIZE_MAX);
            addNotePage(layout, id, details, editable);
        }

        std::optional<VaultSession::Field> notesField;
        for (const auto& field : details.fields) {
            if (!isNote && !field.custom && field.key == EntryAttributes::NotesKey && field.hasValue) {
                notesField = field;
                break;
            }
        }

#ifdef KPXC_FEATURE_SSHAGENT
        bool sshCardRendered = false;
#endif
        QWidget* ownFields = nullptr; // They come after the attachments
        if (details.isTemplateDefinition) {
            auto* tmplDefCard = new QFrame(panel);
            tmplDefCard->setObjectName(QStringLiteral("fieldCard"));
            auto* tmplDefLayout = new QVBoxLayout(tmplDefCard);
            tmplDefLayout->setContentsMargins(0, 0, 0, 0);
            tmplDefLayout->setSpacing(0);

            auto* tmplHeader = new QHBoxLayout;
            tmplHeader->setContentsMargins(0, 6, 0, 6);
            tmplHeader->addWidget(label(tr("Type fields"), tmplDefCard, QStringLiteral("sectionHeader")), 1);
            auto* editFieldsBtn = new QPushButton(tr("Edit fields"), tmplDefCard);
            editFieldsBtn->setObjectName(QStringLiteral("viewEditTemplateFieldsButton"));
            editFieldsBtn->setProperty("role", QStringLiteral("subtleAction"));
            editFieldsBtn->setEnabled(editable && !details.recycled);
            connect(editFieldsBtn, &QPushButton::clicked, this, [this, id] {
                editTemplateInteractive(Tools::uuidToHex(id).toUpper());
            });
            tmplHeader->addWidget(editFieldsBtn);
            tmplDefLayout->addLayout(tmplHeader);

            if (details.templateSchemaFields.isEmpty()) {
                tmplDefLayout->addWidget(makeDivider(tmplDefCard));
                auto* emptyBox = new QHBoxLayout;
                emptyBox->setContentsMargins(0, 6, 0, 6);
                emptyBox->addWidget(wrapLabel(tr("This type has no fields."), tmplDefCard, QStringLiteral("infoText")));
                tmplDefLayout->addLayout(emptyBox);
            } else {
                for (const auto& sf : details.templateSchemaFields) {
                    tmplDefLayout->addWidget(makeDivider(tmplDefCard));
                    auto* row = new QHBoxLayout;
                    row->setContentsMargins(0, 6, 0, 6);
                    row->setSpacing(8);
                    row->addWidget(wrapLabel(sf.label, tmplDefCard, QStringLiteral("fieldValue")), 1);
                    auto* badge = label(fieldTypeBadgeText(sf.type), tmplDefCard);
                    badge->setObjectName(QStringLiteral("badgePill"));
                    badge->setWordWrap(false);
                    row->addWidget(badge);
                    tmplDefLayout->addLayout(row);
                }
            }
            layout->addWidget(tmplDefCard);

            if (notesField.has_value()) {
                auto* notesCard = new QFrame(panel);
                notesCard->setObjectName(QStringLiteral("fieldCard"));
                auto* notesLayout = new QVBoxLayout(notesCard);
                notesLayout->setContentsMargins(0, 0, 0, 0);
                notesLayout->setSpacing(0);
                addCardField(notesCard, notesLayout, false, *notesField);
                layout->addWidget(notesCard);
            }
        } else if (details.hasTemplateSchema) {
            QHash<QString, VaultSession::Field> templateFieldByKey;
            bool hasNonTemplateStandardCreds = false;
            QList<VaultSession::Field> extraCustomFields;

            for (const auto& field : details.fields) {
                if (field.fromTemplate) {
                    templateFieldByKey.insert(field.key, field);
                } else if (!field.custom && field.key != EntryAttributes::TitleKey
                           && field.key != EntryAttributes::NotesKey && field.hasValue) {
                    hasNonTemplateStandardCreds = true;
                } else if (field.custom) {
                    extraCustomFields.append(field);
                }
            }

            QSet<QString> renderedKeys;
            auto* tmplCard = new QFrame(panel);
            tmplCard->setObjectName(QStringLiteral("fieldCard"));
            auto* tmplLayout = new QVBoxLayout(tmplCard);
            tmplLayout->setContentsMargins(0, 0, 0, 0);
            tmplLayout->setSpacing(0);

            auto* tmplHeader = new QHBoxLayout;
            tmplHeader->setContentsMargins(0, 6, 0, 6);
            const auto tmplHeading = details.templateName.isEmpty() ? tr("Fields") : details.templateName;
            tmplHeader->addWidget(label(tmplHeading, tmplCard, QStringLiteral("sectionHeader")), 1);
            auto* editFields = iconButton(tr("Edit fields"), tmplCard);
            editFields->setObjectName(QStringLiteral("viewEditFieldsButton"));
            editFields->setIcon(icons()->icon(QStringLiteral("entry-edit")));
            editFields->setEnabled(editable);
            tmplHeader->addWidget(editFields);
            tmplLayout->addLayout(tmplHeader);
            connect(editFields, &QPushButton::clicked, this, [this, id] { startEditEntry(id, true); });

            bool tmplHasRows = false;
            QString pendingSectionLabel;
            for (const auto& sf : details.templateSchemaFields) {
                if (sf.type == VaultSession::FieldType::Divider) {
                    pendingSectionLabel = sf.label;
                    continue;
                }
                const auto it = templateFieldByKey.constFind(sf.key);
                if (it == templateFieldByKey.constEnd() || !it->hasValue
                    || (isNote && sf.key == EntryAttributes::NotesKey)) {
                    continue;
                }
                if (!pendingSectionLabel.isEmpty()) {
                    tmplLayout->addWidget(makeDivider(tmplCard));
                    auto* secRow = new QHBoxLayout;
                    secRow->setContentsMargins(0, 14, 0, 4);
                    secRow->addWidget(label(pendingSectionLabel, tmplCard, QStringLiteral("sectionHeader")));
                    tmplLayout->addLayout(secRow);
                    pendingSectionLabel.clear();
                    tmplHasRows = true;
                }
                addCardField(tmplCard, tmplLayout, true, *it);
                renderedKeys.insert(sf.key);
                tmplHasRows = true;
            }

            bool totpRendered = false;
            if (details.totp.configured && !hasNonTemplateStandardCreds) {
                addTotpRow(tmplCard, tmplLayout, true);
                totpRendered = true;
                tmplHasRows = true;
            }

            if (!tmplHasRows && !isNote) {
                tmplLayout->addWidget(makeDivider(tmplCard));
                auto* emptyRow = new QHBoxLayout;
                emptyRow->setContentsMargins(0, 6, 0, 6);
                emptyRow->addWidget(wrapLabel(tr("No fields filled in yet."), tmplCard, QStringLiteral("infoText")));
                tmplLayout->addLayout(emptyRow);
            }
            if (tmplHasRows || !isNote) {
                layout->addWidget(tmplCard);
            } else {
                tmplCard->deleteLater();
            }
#ifdef KPXC_FEATURE_SSHAGENT
            if (details.templateName.compare(QLatin1String("SSH Key"), Qt::CaseInsensitive) == 0) {
                buildDetailSshKeyCard(panel, layout, id, details);
                sshCardRendered = true;
            }
#endif

            // Populated non-template Credentials card
            auto* credCard = new QFrame(panel);
            credCard->setObjectName(QStringLiteral("fieldCard"));
            auto* credLayout = new QVBoxLayout(credCard);
            credLayout->setContentsMargins(0, 0, 0, 0);
            credLayout->setSpacing(0);
            bool credHasRows = false;
            for (const auto& field : details.fields) {
                if (field.custom || field.key == EntryAttributes::TitleKey || field.key == EntryAttributes::NotesKey
                    || !field.hasValue || renderedKeys.contains(field.key)) {
                    continue;
                }
                addCardField(credCard, credLayout, credHasRows, field);
                renderedKeys.insert(field.key);
                credHasRows = true;
            }
            if (details.totp.configured && !totpRendered) {
                addTotpRow(credCard, credLayout, credHasRows);
                credHasRows = true;
            }
            if (credHasRows) {
                layout->addWidget(credCard);
            } else {
                credCard->deleteLater();
            }

            // Notes card (only when populated and not already rendered in template card)
            if (notesField.has_value() && !renderedKeys.contains(EntryAttributes::NotesKey)) {
                auto* notesCard = new QFrame(panel);
                notesCard->setObjectName(QStringLiteral("fieldCard"));
                auto* notesLayout = new QVBoxLayout(notesCard);
                notesLayout->setContentsMargins(0, 0, 0, 0);
                notesLayout->setSpacing(0);
                addCardField(notesCard, notesLayout, false, *notesField);
                layout->addWidget(notesCard);
            }

            // Extra custom fields not belonging to template schema
            if (!extraCustomFields.isEmpty()) {
                auto* customCard = new QFrame(panel);
                customCard->setObjectName(QStringLiteral("fieldCard"));
                auto* customLayout = new QVBoxLayout(customCard);
                customLayout->setContentsMargins(0, 0, 0, 0);
                customLayout->setSpacing(0);

                auto* customHeader = new QHBoxLayout;
                customHeader->setContentsMargins(0, 6, 0, 6);
                customHeader->addWidget(label(tr("Additional fields"), customCard, QStringLiteral("sectionHeader")), 1);
                customLayout->addLayout(customHeader);

                for (const auto& field : extraCustomFields) {
                    addCardField(customCard, customLayout, true, field);
                }
                layout->addWidget(customCard);
                ownFields = customCard;
            }
        } else {
            // Credentials card (only populated Username, Password, URL + configured TOTP)
            auto* credCard = new QFrame(panel);
            credCard->setObjectName(QStringLiteral("fieldCard"));
            auto* credLayout = new QVBoxLayout(credCard);
            credLayout->setContentsMargins(0, 0, 0, 0);
            credLayout->setSpacing(0);
            bool credHasRows = false;

            for (const auto& field : details.fields) {
                if (field.custom || field.key == EntryAttributes::TitleKey || field.key == EntryAttributes::NotesKey
                    || !field.hasValue) {
                    continue;
                }
                addCardField(credCard, credLayout, credHasRows, field);
                credHasRows = true;
            }
            if (details.totp.configured) {
                addTotpRow(credCard, credLayout, credHasRows);
                credHasRows = true;
            }
            if (credHasRows) {
                layout->addWidget(credCard);
            } else {
                credCard->deleteLater();
            }

            // Notes card
            if (notesField.has_value()) {
                auto* notesCard = new QFrame(panel);
                notesCard->setObjectName(QStringLiteral("fieldCard"));
                auto* notesLayout = new QVBoxLayout(notesCard);
                notesLayout->setContentsMargins(0, 0, 0, 0);
                notesLayout->setSpacing(0);
                addCardField(notesCard, notesLayout, false, *notesField);
                layout->addWidget(notesCard);
            }

            // Custom fields card
            auto* customCard = new QFrame(panel);
            customCard->setObjectName(QStringLiteral("fieldCard"));
            auto* customLayout = new QVBoxLayout(customCard);
            customLayout->setContentsMargins(0, 0, 0, 0);
            customLayout->setSpacing(0);

            auto* customHeader = new QHBoxLayout;
            customHeader->setContentsMargins(0, 6, 0, 6);
            customHeader->addWidget(
                label(credHasRows ? tr("Custom fields") : tr("Fields"), customCard, QStringLiteral("sectionHeader")),
                1);
            auto* editFields = iconButton(tr("Edit fields"), customCard);
            editFields->setObjectName(QStringLiteral("viewEditFieldsButton"));
            editFields->setIcon(icons()->icon(QStringLiteral("entry-edit")));
            editFields->setEnabled(editable);
            customHeader->addWidget(editFields);
            customLayout->addLayout(customHeader);
            connect(editFields, &QPushButton::clicked, this, [this, id] { startEditEntry(id, true); });

            bool hasCustom = false;
            for (const auto& field : details.fields) {
                if (!field.custom) {
                    continue;
                }
                hasCustom = true;
                addCardField(customCard, customLayout, true, field);
            }
            if (!hasCustom) {
                customLayout->addWidget(makeDivider(customCard));
                auto* emptyCustom = new QHBoxLayout;
                emptyCustom->setContentsMargins(0, 6, 0, 6);
                emptyCustom->addWidget(
                    wrapLabel((!credHasRows && !notesField.has_value())
                                  ? tr("No fields populated yet. Click Edit to add credentials or fields.")
                                  : tr("No custom fields."),
                              customCard,
                              QStringLiteral("infoText")));
                customLayout->addLayout(emptyCustom);
            }
            if (hasCustom || (!credHasRows && !notesField.has_value())) {
                layout->addWidget(customCard);
                if (credHasRows) {
                    ownFields = customCard;
                }
            } else {
                customCard->deleteLater();
            }
        }

        if (!details.links.isEmpty()) {
            auto* linksCard = new QFrame(panel);
            linksCard->setObjectName(QStringLiteral("fieldCard"));
            auto* linksLayout = new QVBoxLayout(linksCard);
            linksLayout->setContentsMargins(0, 0, 0, 0);
            linksLayout->setSpacing(0);

            auto* linksHeader = new QHBoxLayout;
            linksHeader->setContentsMargins(0, 6, 0, 6);
            linksHeader->addWidget(label(tr("Websites and apps"), linksCard, QStringLiteral("sectionHeader")), 1);
            linksLayout->addLayout(linksHeader);

            for (const auto& link : details.links) {
                const auto kind = !link.app       ? tr("Website")
                                  : link.verified ? tr("Android app, verified for passkeys")
                                                  : tr("Android app");
                auto* row = addFieldRow(linksCard, linksLayout, true, kind);
                auto* value = wrapLabel(link.value, linksCard, QStringLiteral("fieldValue"));
                value->setObjectName(QStringLiteral("viewLinkValue"));
                value->setContentsMargins(0, 6, 8, 6);
                value->setTextInteractionFlags(Qt::TextSelectableByMouse);
                row->addWidget(value, 1);

                auto* copyBtn = iconButton(tr("Copy %1").arg(link.value), linksCard, QStringLiteral("clipboard-text"));
                row->addWidget(copyBtn, 0, Qt::AlignTop);
                connect(copyBtn, &QPushButton::clicked, this, [this, text = link.value] {
                    copySecretToClipboard(text, tr("Copied to clipboard."));
                });
            }
            layout->addWidget(linksCard);
        }

        // Passkey card (read-only metadata; never displays private key material)
        if (details.passkey.present) {
            auto* passkeyFrame = new QFrame(panel);
            passkeyFrame->setObjectName(QStringLiteral("fieldCard"));
            auto* passkeyFrameLayout = new QVBoxLayout(passkeyFrame);
            passkeyFrameLayout->setContentsMargins(0, 0, 0, 0);
            passkeyFrameLayout->setSpacing(0);

            auto* passkeyCard = new QWidget(passkeyFrame);
            passkeyCard->setObjectName(QStringLiteral("detailPasskeyCard"));
            auto* pkLayout = new QVBoxLayout(passkeyCard);
            pkLayout->setContentsMargins(0, 0, 0, 0);
            pkLayout->setSpacing(0);

            auto* pkHeader = new QHBoxLayout;
            pkHeader->setContentsMargins(0, 6, 0, 6);
            pkHeader->addWidget(label(tr("Passkey"), passkeyCard, QStringLiteral("sectionHeader")), 1);
#ifdef KPXC_FEATURE_BROWSER
            auto* removePasskeyBtn = new QPushButton(tr("Remove"), passkeyCard);
            removePasskeyBtn->setObjectName(QStringLiteral("viewPasskeyRemoveButton"));
            removePasskeyBtn->setProperty("role", QStringLiteral("subtleAction"));
            removePasskeyBtn->setEnabled(editable && !details.recycled);
            pkHeader->addWidget(removePasskeyBtn);
            connect(removePasskeyBtn, &QPushButton::clicked, this, [this, id] { removePasskeyInteractive(id); });
#endif
            pkLayout->addLayout(pkHeader);

            const auto addPasskeyRow =
                [&](const QString& titleText, const QString& val, const QString& objName, bool mono) {
                    if (val.isEmpty()) {
                        return;
                    }
                    auto* row = addFieldRow(passkeyCard, pkLayout, true, titleText);
                    auto* valueLabel = wrapLabel(val, passkeyCard, QStringLiteral("fieldValue"));
                    valueLabel->setObjectName(objName);
                    valueLabel->setContentsMargins(0, 6, 8, 6);
                    valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
                    if (mono) {
                        valueLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                    }
                    row->addWidget(valueLabel, 1);

                    auto* copyBtn =
                        iconButton(tr("Copy %1").arg(titleText), passkeyCard, QStringLiteral("clipboard-text"));
                    copyBtn->setObjectName(QStringLiteral("copy_%1").arg(objName));
                    row->addWidget(copyBtn, 0, Qt::AlignTop);
                    connect(copyBtn, &QPushButton::clicked, this, [this, titleText, val] {
                        copySecretToClipboard(val, tr("%1 copied to clipboard.").arg(titleText));
                    });
                };

            addPasskeyRow(
                tr("Relying Party"), details.passkey.relyingParty, QStringLiteral("viewPasskeyRelyingParty"), false);
            addPasskeyRow(
                tr("Passkey Username"), details.passkey.username, QStringLiteral("viewPasskeyUsername"), false);
            addPasskeyRow(
                tr("Credential ID"), details.passkey.credentialId, QStringLiteral("viewPasskeyCredentialId"), true);

            passkeyFrameLayout->addWidget(passkeyCard);
            layout->addWidget(passkeyFrame);
        }

        // Attachments card (hide internal KeeAgent XML and managed SSH key attachment shown in SSH card)
        QString managedSshAttachment;
#ifdef KPXC_FEATURE_SSHAGENT
        if (const auto* rawAttEntry = m_session->legacyEntry(id)) {
            KeeAgentSettings sshAtt;
            if (sshAtt.fromEntry(rawAttEntry) && sshAtt.selectedType() == QLatin1String("attachment")) {
                managedSshAttachment = sshAtt.attachmentName();
            }
        }
#endif
        QList<VaultSession::AttachmentInfo> visibleAttachments;
        visibleAttachments.reserve(details.attachments.size());
        for (const auto& att : details.attachments) {
            if (att.key == QLatin1String("KeeAgent.settings")) {
                continue;
            }
            if (!managedSshAttachment.isEmpty() && att.key == managedSshAttachment) {
                continue;
            }
            visibleAttachments.append(att);
        }
        if (!visibleAttachments.isEmpty()) {
            auto* attFrame = new QFrame(panel);
            attFrame->setObjectName(QStringLiteral("fieldCard"));
            auto* attFrameLayout = new QVBoxLayout(attFrame);
            attFrameLayout->setContentsMargins(0, 0, 0, 0);
            attFrameLayout->setSpacing(0);

            auto* attCard = new QWidget(attFrame);
            attCard->setObjectName(QStringLiteral("viewAttachmentsCard"));
            auto* attLayout = new QVBoxLayout(attCard);
            attLayout->setContentsMargins(0, 0, 0, 0);
            attLayout->setSpacing(0);

            auto* attHeader = new QHBoxLayout;
            attHeader->setContentsMargins(0, 6, 0, 6);
            attHeader->addWidget(label(tr("Attachments"), attCard, QStringLiteral("sectionHeader")), 1);
            auto* attachBtn = iconButton(tr("Attach file…"), attCard, QStringLiteral("ui-plus"));
            attachBtn->setObjectName(QStringLiteral("viewAttachFileButton"));
            attachBtn->setEnabled(editable && !details.recycled);
            attHeader->addWidget(attachBtn);
            attLayout->addLayout(attHeader);
            connect(attachBtn, &QPushButton::clicked, this, [this, id] { attachFileToEntry(id); });

            for (const auto& att : visibleAttachments) {
                attLayout->addWidget(makeDivider(attCard));
                const auto data = m_session->attachmentData(id, att.key);
                auto* row = new AttachmentRow(att.key, data, {}, attCard);
                const auto show = [this, id, key = att.key] { previewAttachment(id, key); };
                connect(row->picture(), &QAbstractButton::clicked, this, show);
                auto* previewBtn = row->addButton(tr("Open %1").arg(att.key),
                                                  QStringLiteral("password-show-on"),
                                                  QStringLiteral("viewAttachmentPreview_%1").arg(att.key));
                previewBtn->setEnabled(Attachments::kindOf(data) != Attachments::Kind::Other);
                connect(previewBtn, &QPushButton::clicked, this, show);
                auto* saveAttBtn = row->addButton(tr("Save %1…").arg(att.key),
                                                  QStringLiteral("document-import"),
                                                  QStringLiteral("viewAttachmentSave_%1").arg(att.key));
                connect(saveAttBtn, &QPushButton::clicked, this, [this, id, key = att.key] {
                    saveAttachmentToFile(id, key);
                });
                attLayout->addWidget(row);
            }

            attFrameLayout->addWidget(attCard);
            layout->insertWidget(ownFields ? layout->indexOf(ownFields) : -1, attFrame);
        }

#ifdef KPXC_FEATURE_SSHAGENT
        if (!sshCardRendered) {
            buildDetailSshKeyCard(panel, layout, id, details);
        }
#endif

        QStringList dates;
        if (details.creationTime.isValid() && details.lastModificationTime.isValid()) {
            const auto locale = QLocale::system();
            dates = {tr("Modified %1").arg(locale.toString(details.lastModificationTime, QLocale::ShortFormat)),
                     tr("Created %1").arg(locale.toString(details.creationTime, QLocale::ShortFormat))};
        }
        // Last of all: the earlier versions and when it was changed and made, in one line
        const bool hasHistory = !details.history.isEmpty();
        if (hasHistory || !dates.isEmpty()) {
            auto* histFrame = new QFrame(panel);
            histFrame->setObjectName(QStringLiteral("fieldCard"));
            auto* histFrameLayout = new QVBoxLayout(histFrame);
            histFrameLayout->setContentsMargins(0, 0, 0, 0);
            histFrameLayout->setSpacing(0);

            auto* histCard = new QWidget(histFrame);
            histCard->setObjectName(hasHistory ? QStringLiteral("viewHistoryCard") : QStringLiteral("viewDatesCard"));
            auto* histLayout = new QVBoxLayout(histCard);
            histLayout->setContentsMargins(0, 0, 0, 0);
            histLayout->setSpacing(0);

            auto* histHeader = new QHBoxLayout;
            histHeader->setContentsMargins(0, 0, 0, 0);
            histHeader->setSpacing(18);
            auto* datesLabel = wrapLabel(dates.join(QStringLiteral("    ")), histCard, QStringLiteral("infoText"));
            datesLabel->setObjectName(QStringLiteral("viewDates"));
            datesLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
            if (!hasHistory) {
                histHeader->addWidget(datesLabel, 1);
                histLayout->addLayout(histHeader);
                histFrameLayout->addWidget(histCard);
                layout->addWidget(histFrame);
            } else {
                auto* toggle = new QPushButton(tr("Earlier versions (%1)").arg(details.history.size()), histCard);
                toggle->setObjectName(QStringLiteral("viewHistoryToggle"));
                toggle->setProperty("role", QStringLiteral("linkAction"));
                toggle->setCursor(Qt::PointingHandCursor);
                toggle->setStyleSheet(QStringLiteral("font-size: 9pt;")); // As the dates beside it
                // The arrow goes after the text
                toggle->setLayoutDirection(isRightToLeft() ? Qt::LeftToRight : Qt::RightToLeft);
                toggle->setIconSize(QSize(14, 14));
                const auto showArrow = [this, toggle] {
                    toggle->setIcon(ModernTheme::chevron(m_historyExpanded));
                    toggle->setToolTip(m_historyExpanded ? tr("Hide the earlier versions")
                                                         : tr("Show the earlier versions"));
                };
                showArrow();
                histHeader->addWidget(toggle);
                histHeader->addWidget(datesLabel, 1);
                auto* clearBtn = new QPushButton(tr("Clear"), histCard);
                clearBtn->setObjectName(QStringLiteral("viewHistoryClearAll"));
                clearBtn->setProperty("role", QStringLiteral("subtleAction"));
                clearBtn->setEnabled(editable && !details.recycled);
                histHeader->addWidget(clearBtn);
                histLayout->addLayout(histHeader);
                auto* histRows = new QWidget(histCard);
                auto* histRowsLayout = new QVBoxLayout(histRows);
                histRowsLayout->setContentsMargins(0, 10, 0, 0); // "Clear" is higher than the line it is in
                histRowsLayout->setSpacing(0);
                histLayout->addWidget(histRows);
                histRows->setVisible(m_historyExpanded);
                clearBtn->setVisible(m_historyExpanded);
                connect(toggle, &QPushButton::clicked, this, [this, histRows, clearBtn, histCard, showArrow] {
                    m_historyExpanded = !m_historyExpanded;
                    histRows->setVisible(m_historyExpanded);
                    clearBtn->setVisible(m_historyExpanded);
                    showArrow();
                    if (m_historyExpanded) {
                        // They open at the lower end, where they would not be seen
                        settleLayouts();
                        m_detail->ensureWidgetVisible(histCard, 0, 12);
                    }
                });
                connect(clearBtn, &QPushButton::clicked, this, [this, id] { clearEntryHistory(id); });

                const auto locale = QLocale::system();
                for (const auto& rev : details.history) {
                    histRowsLayout->addWidget(makeDivider(histRows));
                    auto* row = new QHBoxLayout;
                    row->setContentsMargins(0, 6, 0, 6);
                    row->setSpacing(6);

                    auto* infoCol = new QVBoxLayout;
                    infoCol->setSpacing(2);
                    const auto stamp = rev.lastModificationTime.isValid()
                                           ? locale.toString(rev.lastModificationTime, QLocale::ShortFormat)
                                           : tr("Unknown time");
                    const auto headline = rev.title.isEmpty() ? stamp : QStringLiteral("%1, %2").arg(stamp, rev.title);
                    infoCol->addWidget(wrapLabel(headline, histCard, QStringLiteral("fieldValue")));

                    QStringList revisionMeta;
                    if (!rev.changedFields.isEmpty()) {
                        revisionMeta.append(rev.changedFields.join(QStringLiteral(", ")));
                    }
                    revisionMeta.append(locale.formattedDataSize(rev.size));
                    infoCol->addWidget(
                        wrapLabel(revisionMeta.join(QStringLiteral(", ")), histCard, QStringLiteral("infoText")));
                    row->addLayout(infoCol, 1);

                    auto* viewBtn = iconButton(tr("View this version"), histCard, QStringLiteral("password-show-on"));
                    viewBtn->setObjectName(QStringLiteral("viewHistoryView_%1").arg(rev.index));
                    row->addWidget(viewBtn, 0, Qt::AlignVCenter);
                    connect(viewBtn, &QPushButton::clicked, this, [this, id, idx = rev.index] {
                        viewHistorySnapshot(id, idx);
                    });

                    auto* restoreBtn =
                        iconButton(tr("Restore this version"), histCard, QStringLiteral("entry-restore"));
                    restoreBtn->setObjectName(QStringLiteral("viewHistoryRestore_%1").arg(rev.index));
                    restoreBtn->setEnabled(editable && !details.recycled);
                    row->addWidget(restoreBtn, 0, Qt::AlignVCenter);
                    connect(restoreBtn, &QPushButton::clicked, this, [this, id, idx = rev.index] {
                        restoreHistoryRevision(id, idx);
                    });

                    auto* deleteBtn = iconButton(tr("Delete this version"), histCard, QStringLiteral("entry-delete"));
                    deleteBtn->setObjectName(QStringLiteral("viewHistoryDelete_%1").arg(rev.index));
                    deleteBtn->setEnabled(editable && !details.recycled);
                    row->addWidget(deleteBtn, 0, Qt::AlignVCenter);
                    connect(deleteBtn, &QPushButton::clicked, this, [this, id, idx = rev.index] {
                        deleteHistoryRevision(id, idx);
                    });

                    histRowsLayout->addLayout(row);
                }

                histFrameLayout->addWidget(histCard);
                layout->addWidget(histFrame);
            }
        }
        if (!details.isTemplateDefinition) {
            layout->addWidget(entryChoices(id, details, editable, panel));
        }
    } else {
        auto* emptyCard = new QFrame(panel);
        emptyCard->setObjectName(QStringLiteral("fieldCard"));
        auto* emptyLayout = new QVBoxLayout(emptyCard);
        emptyLayout->setContentsMargins(0, 0, 0, 0);
        emptyLayout->setSpacing(10);

        const bool hasFilters =
            !m_search->text().trimmed().isEmpty()
            || (m_activeSmartFilter == VaultSession::SmartFilter::AllItems && m_quickFilter != QuickFilterKind::All);
        emptyLayout->addWidget(wrapLabel(
            hasFilters ? tr("No matching entries") : tr("Select an entry"), emptyCard, QStringLiteral("paneTitle")));
        emptyLayout->addWidget(wrapLabel(hasFilters
                                             ? tr("Clear the search box to see more items.")
                                             : tr("Choose an entry from the middle column, or create a new one."),
                                         emptyCard,
                                         QStringLiteral("infoText")));
        if (m_session->isUnlocked() && m_session->canEdit() && !m_session->isBusy() && !hasFilters) {
            auto* newButton = new QPushButton(tr("New entry"), emptyCard);
            newButton->setObjectName(QStringLiteral("emptyNewEntryButton"));
            emptyLayout->addWidget(newButton, 0, Qt::AlignLeft);
            connect(newButton, &QPushButton::clicked, this, &ModernWindow::startNewEntry);
        }
        layout->addWidget(emptyCard);
    }
    layout->addStretch(1); // Nothing above takes more room than it needs
    m_detail->setUpdatesEnabled(false);
    const auto restoreDetailUpdates = qScopeGuard([this] { m_detail->setUpdatesEnabled(true); });
    m_detail->setWidget(panel);
}

#ifdef KPXC_FEATURE_SSHAGENT
void ModernWindow::buildDetailSshKeyCard(QWidget* panel,
                                         QVBoxLayout* layout,
                                         const QUuid& id,
                                         const VaultSession::EntryDetails& details)
{
    const auto* rawEntry = m_session->legacyEntry(id);
    if (!rawEntry || !rawEntry->database()) {
        return;
    }
    const bool isSshKeyTemplate = (details.templateName.compare(QLatin1String("SSH Key"), Qt::CaseInsensitive) == 0)
                                  || (rawEntry->attributes()
                                          ->value(QStringLiteral("KP2A_TemplateId"))
                                          .compare(QLatin1String("builtin:ssh-key"), Qt::CaseInsensitive)
                                      == 0);

    // Show card on SSH Key template entries (even before a key is attached) or entries with KeeAgent config
    KeeAgentSettings sshSettings;
    const bool hasSshSettings = sshSettings.fromEntry(rawEntry);
    if (!isSshKeyTemplate && (!hasSshSettings || (!sshSettings.keyConfigured() && !sshSettings.allowUseOfSshKey()))) {
        return;
    }

    OpenSSHKey openSshKey;
    const auto openKeyGuard = qScopeGuard([&openSshKey] { openSshKey.clearPrivate(); });
    const bool keyParsed =
        hasSshSettings && sshSettings.keyConfigured() && sshSettings.toOpenSSHKey(rawEntry, openSshKey, false);

    // Check live agent status for header pill without touching or decrypting the private key
    const bool agentEnabled = sshAgent()->isEnabled();
    const bool canOperateKey = agentEnabled && sshSettings.keyConfigured();
    bool isLoaded = false;
    if (agentEnabled && keyParsed && sshAgent()->isAgentRunning()) {
        sshAgent()->checkIdentity(openSshKey, isLoaded);
    }

    auto* sshCard = new QFrame(panel);
    sshCard->setObjectName(QStringLiteral("detailSshKeyCard"));
    auto* sshLayout = new QVBoxLayout(sshCard);
    sshLayout->setContentsMargins(0, 0, 0, 0);
    sshLayout->setSpacing(0);

    auto* sshHeader = new QHBoxLayout;
    sshHeader->setContentsMargins(0, 6, 0, 6);
    sshHeader->setSpacing(8);
    sshHeader->addWidget(label(isSshKeyTemplate ? tr("SSH agent and private key") : tr("SSH key"),
                               sshCard,
                               QStringLiteral("sectionHeader")),
                         1);

    auto* statusPill =
        label(!agentEnabled ? tr("Agent disabled") : (isLoaded ? tr("Loaded in Agent") : tr("Not in Agent")), sshCard);
    statusPill->setObjectName(QStringLiteral("detailSshAgentStatusPill"));
    statusPill->setProperty("agentState",
                            !agentEnabled ? QStringLiteral("disabled")
                                          : (isLoaded ? QStringLiteral("loaded") : QStringLiteral("idle")));
    statusPill->setWordWrap(false);
    sshHeader->addWidget(statusPill);
    sshLayout->addLayout(sshHeader);
    sshLayout->addWidget(makeDivider(sshCard));

    auto* body = new QVBoxLayout;
    body->setContentsMargins(0, 6, 0, 6);
    body->setSpacing(8);

    const QString attName =
        (sshSettings.selectedType() == QLatin1String("attachment")) ? sshSettings.attachmentName() : QString();
    bool hasAttachment = false;
    for (const auto& att : details.attachments) {
        if (!attName.isEmpty() && att.key == attName) {
            hasAttachment = true;
            break;
        }
    }
    buildSshPrivateKeySection(panel, sshCard, body, id, attName, hasAttachment, sshSettings.fileName());

    // Avoid duplicating Fingerprint when the SSH Key template already displays it above
    bool hasTemplateFingerprint = false;
    QString fallbackPublicKey;
    for (const auto& field : details.fields) {
        if (field.key == QLatin1String("Fingerprint") && field.hasValue && !field.value.trimmed().isEmpty()) {
            hasTemplateFingerprint = true;
        } else if (field.key == QLatin1String("Public Key") && field.hasValue && !field.value.trimmed().isEmpty()) {
            fallbackPublicKey = field.value.trimmed();
        }
    }

    if (keyParsed && !openSshKey.fingerprint().isEmpty() && (!isSshKeyTemplate || !hasTemplateFingerprint)) {
        body->addWidget(label(tr("Fingerprint"), sshCard, QStringLiteral("fieldLabel")));
        const auto typeName = openSshKey.type();
        const auto fpLine = typeName.isEmpty() ? openSshKey.fingerprint()
                                               : QStringLiteral("%1 · %2").arg(typeName, openSshKey.fingerprint());
        auto* fpLabel = wrapLabel(fpLine, sshCard, QStringLiteral("fieldValue"));
        fpLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        fpLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        body->addWidget(fpLabel);
    }
    if (keyParsed && !openSshKey.comment().isEmpty()) {
        body->addWidget(wrapLabel(tr("Comment · %1").arg(openSshKey.comment()), sshCard, QStringLiteral("infoText")));
    }

    // Wrapping action bar stays clean across narrow and wide detail panes without horizontal scrolling
    auto* actionsHost = new QWidget(sshCard);
    auto* actionsLayout = new FlowLayout(6, 6, actionsHost);
    actionsLayout->setContentsMargins(0, 2, 0, 2);

    auto* addBtn = new QPushButton(tr("Add to Agent"), actionsHost);
    addBtn->setObjectName(QStringLiteral("detailSshAddButton"));
    addBtn->setProperty("role", QStringLiteral("subtleAction"));
    addBtn->setEnabled(canOperateKey);
    actionsLayout->addWidget(addBtn);
    connect(addBtn, &QPushButton::clicked, this, [this, id] { addEntryToSshAgent(id); });

    auto* removeBtn = new QPushButton(tr("Remove from Agent"), actionsHost);
    removeBtn->setObjectName(QStringLiteral("detailSshRemoveButton"));
    removeBtn->setProperty("role", QStringLiteral("subtleAction"));
    removeBtn->setEnabled(canOperateKey);
    actionsLayout->addWidget(removeBtn);
    connect(removeBtn, &QPushButton::clicked, this, [this, id] { removeEntryFromSshAgent(id); });

    // Expose one-click public key export and ~/.ssh/config snippet helpers whenever public material exists
    const QString publicKey = (keyParsed && !openSshKey.publicKey().trimmed().isEmpty())
                                  ? openSshKey.publicKey().trimmed()
                                  : fallbackPublicKey;
    if (!publicKey.isEmpty()) {
        const QString stem = suggestedSshKeyStem(details, attName);
#ifndef Q_OS_WIN
        const QString customSocket = sshAgent()->useManagedAgent() ? sshAgent()->managedIdentityAgentConfigValue()
                                                                   : sshAgent()->authSockOverride().trimmed();
#else
        const QString customSocket = sshAgent()->authSockOverride().trimmed();
#endif
        const QString configSnippet = buildSshConfigSnippet(details, stem, customSocket);

        auto* copyPubBtn = new QPushButton(tr("Copy Public Key"), actionsHost);
        copyPubBtn->setObjectName(QStringLiteral("detailSshCopyPublicKeyButton"));
        copyPubBtn->setProperty("role", QStringLiteral("subtleAction"));
        actionsLayout->addWidget(copyPubBtn);
        connect(copyPubBtn, &QPushButton::clicked, this, [this, publicKey] {
            clipboard()->setText(publicKey);
            showCopied(tr("Copied public key to clipboard."));
        });

        auto* savePubBtn = new QPushButton(tr("Save .pub…"), actionsHost);
        savePubBtn->setObjectName(QStringLiteral("detailSshSavePublicKeyButton"));
        savePubBtn->setProperty("role", QStringLiteral("subtleAction"));
        actionsLayout->addWidget(savePubBtn);
        connect(savePubBtn, &QPushButton::clicked, this, [this, publicKey, stem] {
            saveSshPublicKeyToFile(publicKey, stem);
        });

        auto* copyCfgBtn = new QPushButton(tr("Copy ~/.ssh/config"), actionsHost);
        copyCfgBtn->setObjectName(QStringLiteral("detailSshCopyConfigButton"));
        copyCfgBtn->setProperty("role", QStringLiteral("subtleAction"));
        actionsLayout->addWidget(copyCfgBtn);
        connect(copyCfgBtn, &QPushButton::clicked, this, [this, configSnippet] {
            clipboard()->setText(configSnippet);
            showCopied(tr("Copied ~/.ssh/config snippet to clipboard."));
        });
    }
    body->addWidget(actionsHost);

    // Summarize active KeeAgent unlock/lock/confirmation/lifetime policies as wrapping pills
    const bool hasLifetime =
        sshSettings.useLifetimeConstraintWhenAdding() && sshSettings.lifetimeConstraintDuration() > 0;
    if (sshSettings.addAtDatabaseOpen() || sshSettings.removeAtDatabaseClose()
        || sshSettings.useConfirmConstraintWhenAdding() || hasLifetime) {
        auto* pillsHost = new QWidget(sshCard);
        auto* pillsLayout = new FlowLayout(6, 6, pillsHost);
        pillsLayout->setContentsMargins(0, 0, 0, 0);
        auto addPill = [pillsHost, pillsLayout](const QString& text) {
            auto* p = label(text, pillsHost);
            p->setObjectName(QStringLiteral("badgePill"));
            p->setWordWrap(false);
            pillsLayout->addWidget(p);
        };
        if (sshSettings.addAtDatabaseOpen()) {
            addPill(tr("Add at unlock"));
        }
        if (sshSettings.removeAtDatabaseClose()) {
            addPill(tr("Remove at lock"));
        }
        if (sshSettings.useConfirmConstraintWhenAdding()) {
            addPill(tr("Confirm on use"));
        }
        if (hasLifetime) {
            addPill(tr("Lifetime %1s").arg(sshSettings.lifetimeConstraintDuration()));
        }
        body->addWidget(pillsHost);
    }

    // Provide direct link to Application Settings when global SSH Agent integration is off or managed agent failed
#ifndef Q_OS_WIN
    const bool managedUnavailable = agentEnabled && sshAgent()->useManagedAgent()
                                    && !sshAgent()->isManagedAgentRunning() && !sshAgent()->errorString().isEmpty();
#else
    const bool managedUnavailable = false;
#endif
    if (!agentEnabled || managedUnavailable) {
        const QString statusMsg = !agentEnabled ? tr("SSH Agent integration is disabled in Application Settings.")
                                                : sshAgent()->errorString();
        auto* disabledRow = new QHBoxLayout;
        disabledRow->setSpacing(8);
        disabledRow->addWidget(wrapLabel(statusMsg, sshCard, QStringLiteral("infoText")), 1);
        auto* openSettingsBtn = new QPushButton(tr("SSH Agent Settings…"), sshCard);
        openSettingsBtn->setObjectName(QStringLiteral("detailSshOpenSettingsButton"));
        openSettingsBtn->setProperty("role", QStringLiteral("subtleAction"));
        disabledRow->addWidget(openSettingsBtn);
        connect(openSettingsBtn, &QPushButton::clicked, this, &ModernWindow::openApplicationSettings);
        body->addLayout(disabledRow);
    }

    sshLayout->addLayout(body);
    layout->addWidget(sshCard);
}

namespace
{
    // Fetch a private-key attachment, decode UTF-8 if textual, invoke callback, and zero-fill temporary buffers.
    template <typename Callback>
    void withDecodedPrivateKeyAttachment(const VaultSession& session,
                                         const QUuid& id,
                                         const QString& attName,
                                         Callback&& callback)
    {
        QByteArray raw = session.attachmentData(id, attName);
        const auto rawGuard = qScopeGuard([&raw] { VaultSession::scrubSecret(raw); });
        QStringDecoder decoder(QStringDecoder::Utf8);
        QString pem = decoder.decode(raw);
        const auto pemGuard = qScopeGuard([&pem] { VaultSession::scrubSecret(pem); });
        const bool isValidText = !decoder.hasError() && !raw.contains('\0') && !pem.trimmed().isEmpty();
        callback(pem, isValidText, raw.size());
    }
} // namespace

void ModernWindow::buildSshPrivateKeySection(QWidget* panel,
                                             QWidget* sshCard,
                                             QVBoxLayout* body,
                                             const QUuid& id,
                                             const QString& attName,
                                             bool hasAttachment,
                                             const QString& externalFileName)
{
    if (!attName.isEmpty()) {
        // Render masked private-key attachment row with Reveal, Copy, and Save actions
        auto* privHdr = new QHBoxLayout;
        privHdr->setSpacing(6);
        privHdr->addWidget(label(tr("Private Key"), sshCard, QStringLiteral("fieldLabel")));
        privHdr->addWidget(label(tr("Attachment · %1").arg(attName), sshCard, QStringLiteral("infoText")), 1);
        body->addLayout(privHdr);

        auto* privRow = new QHBoxLayout;
        privRow->setSpacing(6);
        auto* privValue = wrapLabel(hasAttachment ? MaskedPlaceholder : tr("Missing attachment (%1)").arg(attName),
                                    sshCard,
                                    hasAttachment ? QStringLiteral("fieldValue") : QStringLiteral("infoText"));
        privValue->setObjectName(QStringLiteral("detailSshPrivateKeyValue"));
        privValue->setTextInteractionFlags(Qt::NoTextInteraction);
        privRow->addWidget(privValue, 1);

        auto* revealBtn = new QPushButton(tr("Reveal"), sshCard);
        revealBtn->setObjectName(QStringLiteral("detailSshRevealPrivateKeyButton"));
        revealBtn->setProperty("role", QStringLiteral("subtleAction"));
        revealBtn->setCheckable(true);
        revealBtn->setEnabled(hasAttachment);
        privRow->addWidget(revealBtn, 0, Qt::AlignTop);

        auto* copyPrivBtn = new QPushButton(tr("Copy"), sshCard);
        copyPrivBtn->setObjectName(QStringLiteral("detailSshCopyPrivateKeyButton"));
        copyPrivBtn->setProperty("role", QStringLiteral("subtleAction"));
        copyPrivBtn->setEnabled(hasAttachment);
        privRow->addWidget(copyPrivBtn, 0, Qt::AlignTop);

        auto* savePrivBtn = new QPushButton(tr("Save…"), sshCard);
        savePrivBtn->setObjectName(QStringLiteral("detailSshSavePrivateKeyButton"));
        savePrivBtn->setProperty("role", QStringLiteral("subtleAction"));
        savePrivBtn->setEnabled(hasAttachment);
        privRow->addWidget(savePrivBtn, 0, Qt::AlignTop);
        body->addLayout(privRow);
        connect(savePrivBtn, &QPushButton::clicked, this, [this, id, attName] { saveAttachmentToFile(id, attName); });

        // Fetch private key attachment on demand for inline reveal and wipe temporary buffers immediately
        const auto normalFont = privValue->font();
        const QPointer<QWidget> panelPtr(panel);
        connect(revealBtn,
                &QPushButton::toggled,
                this,
                [this, id, attName, privValue, revealBtn, normalFont, panelPtr](bool show) {
                    if (!panelPtr) {
                        return;
                    }
                    if (show && m_session->isUnlocked() && !m_session->isBusy()) {
                        withDecodedPrivateKeyAttachment(
                            *m_session,
                            id,
                            attName,
                            [privValue, revealBtn](const QString& pem, bool isValidText, qsizetype rawSize) {
                                privValue->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                                privValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
                                privValue->setText(isValidText ? pem.trimmed()
                                                               : tr("Binary private key (%1 bytes)").arg(rawSize));
                                revealBtn->setText(tr("Hide"));
                            });
                    } else {
                        privValue->setTextInteractionFlags(Qt::NoTextInteraction);
                        privValue->setFont(normalFont);
                        privValue->setText(MaskedPlaceholder);
                        revealBtn->setText(tr("Reveal"));
                    }
                });

        // Copy UTF-8 private key to auto-clearing clipboard without retaining decrypted plaintext
        connect(copyPrivBtn, &QPushButton::clicked, this, [this, id, attName] {
            if (!m_session->isUnlocked() || m_session->isBusy()) {
                return;
            }
            withDecodedPrivateKeyAttachment(
                *m_session, id, attName, [this](const QString& pem, bool isValidText, qsizetype) {
                    if (isValidText) {
                        clipboard()->setText(pem);
                        showCopied(tr("Copied private key to clipboard."));
                    } else {
                        statusBar()->showMessage(tr("Private key attachment could not be copied as text."), 4000);
                    }
                });
        });

        // Re-mask any revealed private key immediately when vault locking begins
        connect(this, &ModernWindow::vaultLocking, sshCard, [privValue, revealBtn, normalFont] {
            const QSignalBlocker blockReveal(revealBtn);
            revealBtn->setChecked(false);
            revealBtn->setText(tr("Reveal"));
            privValue->setTextInteractionFlags(Qt::NoTextInteraction);
            privValue->setFont(normalFont);
            privValue->setText(MaskedPlaceholder);
        });
    } else if (!externalFileName.isEmpty()) {
        // Fallback summary when KeeAgent points to an external key file on disk
        body->addWidget(label(tr("Key Source"), sshCard, QStringLiteral("fieldLabel")));
        body->addWidget(
            wrapLabel(tr("External file · %1").arg(externalFileName), sshCard, QStringLiteral("fieldValue")));
    } else {
        // Empty-state guidance for SSH Key entries that have no private key attached yet
        body->addWidget(
            wrapLabel(tr("No private key attached yet. Edit this entry to generate, import, or paste an SSH key."),
                      sshCard,
                      QStringLiteral("infoText")));
    }
}

void ModernWindow::saveSshPublicKeyToFile(const QString& publicKey, const QString& suggestedBaseName)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || publicKey.trimmed().isEmpty()) {
        return;
    }
    QString stem = Tools::cleanFilename(suggestedBaseName);
    if (stem.endsWith(QLatin1String(".pub"), Qt::CaseInsensitive)) {
        stem.chop(4);
    }
    if (stem.isEmpty() || stem == QLatin1String(".") || stem == QLatin1String("..")) {
        stem = QStringLiteral("id_ssh");
    }

    QString dir = FileDialog::getLastDir(QStringLiteral("ssh_public_key"));
    if (dir.isEmpty()) {
        const QString sshDir = QDir::home().filePath(QStringLiteral(".ssh"));
        dir = QFileInfo(sshDir).isDir() ? sshDir : QDir::homePath();
    }
    const QString defaultPath = QDir(dir).filePath(stem + QStringLiteral(".pub"));
    const auto destPath = fileDialog()->getSaveFileName(
        this, tr("Save SSH Public Key"), defaultPath, tr("SSH Public Key (*.pub);;All files (*)"));
    if (destPath.isEmpty() || !m_session->isUnlocked()) {
        return;
    }
    FileDialog::saveLastDir(QStringLiteral("ssh_public_key"), destPath, true);

    const QByteArray payload = (publicKey.trimmed() + QLatin1Char('\n')).toUtf8();
    QSaveFile out(destPath);
    out.setDirectWriteFallback(!config()->get(Config::UseAtomicSaves).toBool());
    if (!out.open(QIODevice::WriteOnly)) {
        statusBar()->showMessage(tr("Could not write file: %1").arg(out.errorString()), 5000);
        return;
    }
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (out.write(payload) != payload.size() || !out.commit()) {
        const QString err = out.errorString();
        out.cancelWriting();
        statusBar()->showMessage(tr("Could not write file: %1").arg(err), 5000);
        return;
    }
    QFile::setPermissions(destPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    statusBar()->showMessage(tr("Saved \"%1\".").arg(QFileInfo(destPath).fileName()), 3000);
}
#endif

void ModernWindow::updateLiveTotp()
{
    if (!m_totpCodeLabel || m_totpEntryId.isNull() || !m_session->isUnlocked() || m_session->isBusy()) {
        m_totpTimer.stop();
        return;
    }

    const auto code = m_session->totpCode(m_totpEntryId);
    if (!code.valid) {
        m_totpCodeLabel->setText(tr("Invalid configuration"));
        m_totpProgress->setValue(0);
        m_totpTimer.stop();
        return;
    }

    m_totpCodeLabel->setText(m_totpCodeLabel->property("concealed").toBool()
                                 ? MaskedPlaceholder
                                 : formatTotpForDisplay(code.code, code.steam));
    m_totpProgress->setMaximum(static_cast<int>(code.stepSeconds));
    m_totpProgress->setValue(static_cast<int>(code.remainingSeconds));
}

void ModernWindow::startNewEntry()
{
    if (m_activeSmartFilter == VaultSession::SmartFilter::Template && !m_activeTemplateId.isEmpty()) {
        startNewEntryWithTemplate(m_activeTemplateId);
        return;
    }
    if (m_activeSmartFilter == VaultSession::SmartFilter::AllItems && m_quickFilter == QuickFilterKind::Template
        && !m_quickFilterTemplateId.isEmpty()) {
        startNewEntryWithTemplate(m_quickFilterTemplateId);
        return;
    }
    startNewEntryWithTemplate(QString());
}

void ModernWindow::startNewEntryWithTemplate(const QString& templateId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy()) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    leaveSystemKeyring();

    const auto targetGroupId = m_session->defaultCreateGroup(m_currentGroupId);
    if (targetGroupId.isNull()) {
        return;
    }

    m_totpTimer.stop();
    m_editingEntryId = QUuid();
    m_editingTargetGroupId = targetGroupId;

    const auto autoSave = config()->get(Config::AutoSaveAfterEveryChange).toBool();
    auto* editor = new EntryEditorWidget(targetGroupId,
                                         m_session->groups(),
                                         m_session->defaultUserName(),
                                         m_session->tags() + ownTags(),
                                         m_session->templates(),
                                         templateId,
                                         autoSave,
                                         m_editorContainer);
    m_editor = editor;
    m_editorContainer->layout()->addWidget(editor);
    editor->setChoiceIcons(choiceIcons());
    editor->setSelectedIcon(
        editor->selectedIconNumber(),
        editor->selectedIconUuid(),
        resolveIcon(editor->selectedIconNumber(), editor->selectedIconUuid(), false, IconSize::Large),
        false);
    connect(editor, &EntryEditorWidget::saveRequested, this, &ModernWindow::commitEdit);
    connect(editor, &EntryEditorWidget::cancelRequested, this, [this] { cancelEdit(false); });
    connect(editor, &EntryEditorWidget::iconPickRequested, this, &ModernWindow::openEditorIconPicker);
    connect(editor, &EntryEditorWidget::attachmentOpened, this, [this](const QString& name, const QByteArray& data) {
        showAttachment(name, data, {});
    });

    m_search->setEnabled(false);
    m_quickFilterScroll->setEnabled(false);
    m_clearFiltersButton->setEnabled(false);
    m_sortCombo->setEnabled(false);
    m_detailStack->setCurrentWidget(m_editorContainer);
    editor->focusTitle();
}

void ModernWindow::addNotePage(QVBoxLayout* layout,
                               const QUuid& id,
                               const VaultSession::EntryDetails& details,
                               bool editable)
{
    auto* note = new NotePanel(false, layout->parentWidget());
    const auto* entry = m_session->legacyEntry(id);
    const auto field =
        std::find_if(details.fields.cbegin(), details.fields.cend(), [](const VaultSession::Field& field) {
            return !field.custom && field.key == EntryAttributes::NotesKey;
        });
    if (field != details.fields.cend() && field->hasValue) {
        if (field->protectedValue) {
            note->setConcealed([this, id] {
                return m_session->isUnlocked() && !m_session->isBusy()
                           ? m_session->fieldValue(id, EntryAttributes::NotesKey)
                           : QString();
            });
        } else {
            note->setMarkdown(field->value);
            // The value of a reference must not be saved in its place
            note->setTicksAllowed(editable && !details.recycled && entry && entry->notes() == field->value);
        }
    } else {
        note->setMarkdown({});
    }
    layout->addWidget(note);
    // Queued: they may replace the page that they come from
    connect(
        note, &NotePanel::ticked, this, [this, id](const QString& text) { saveNote(id, text); }, Qt::QueuedConnection);
    connect(
        note,
        &NotePanel::editRequested,
        this,
        [this, id](int position) {
            startEditEntry(id);
            if (m_editor && m_editingEntryId == id) {
                m_editor->focusNote(position);
            }
        },
        Qt::QueuedConnection);
    connect(note, &NotePanel::copyRequested, this, [this, id] {
        if (m_session->isUnlocked() && !m_session->isBusy()) {
            copySecretToClipboard(m_session->fieldValue(id, EntryAttributes::NotesKey),
                                  tr("Note copied to clipboard."));
        }
    });
    connect(
        note, &NotePanel::exportRequested, this, [this, id](bool pdf) { exportNote(id, pdf); }, Qt::QueuedConnection);
}

void ModernWindow::saveNote(const QUuid& id, const QString& markdown)
{
    VaultSession::EntryEdit edit;
    edit.standardFields.insert(EntryAttributes::NotesKey, markdown);
    saveInPlace(id, edit);
}

void ModernWindow::saveInPlace(const QUuid& id, const VaultSession::EntryEdit& edit)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_editor || !m_session->legacyEntry(id)) {
        return;
    }
    if (m_session->isBusy()) {
        // The save of the last change
        QTimer::singleShot(SessionBusyRetryMs, this, [this, id, edit] { saveInPlace(id, edit); });
        return;
    }
    auto whole = edit;
    keepCustomFields(whole, m_session->details(id));
    QString error;
    if (!m_session->updateEntry(id, whole, &error)) {
        statusBar()->showMessage(error, 5000);
        updateDetail();
        return;
    }
    const int scrolled = m_detail->verticalScrollBar()->value();
    if (edit.tags || edit.templateId || edit.groupId || edit.expires) {
        refreshGroups(); // Other numbers in the sidebar
    }
    updateEntries(m_currentEntryId);
    updateSaveAction();
    QTimer::singleShot(0, this, [this, scrolled] { m_detail->verticalScrollBar()->setValue(scrolled); });
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

QWidget*
ModernWindow::entryChoices(const QUuid& id, const VaultSession::EntryDetails& details, bool editable, QWidget* parent)
{
    auto* choices =
        new EntryChoices(QStringLiteral("view"),
                         {details.groupId,
                          !details.recycled,
                          details.templateId.isNull() ? QString() : Tools::uuidToHex(details.templateId).toUpper(),
                          details.templateName,
                          details.tags,
                          details.expires ? details.expiryTime : QDateTime()},
                         m_session->groups(),
                         m_session->tags() + ownTags(),
                         m_session->templates(),
                         parent);
    choices->setIcons(choiceIcons());
    choices->setEnabled(editable && !details.recycled);
    // Later, as the page is built anew with the button that was clicked
    const auto save = [this, id](const auto& set) {
        VaultSession::EntryEdit edit;
        set(edit);
        saveInPlace(id, edit);
    };
    connect(
        choices,
        &EntryChoices::folderChanged,
        this,
        [save](const QUuid& folder) { save([&](auto& edit) { edit.groupId = folder; }); },
        Qt::QueuedConnection);
    connect(
        choices,
        &EntryChoices::typeChanged,
        this,
        [save](const QString& type) { save([&](auto& edit) { edit.templateId = type; }); },
        Qt::QueuedConnection);
    connect(
        choices,
        &EntryChoices::tagsChosen,
        this,
        [save](const QStringList& tags) { save([&](auto& edit) { edit.tags = tags; }); },
        Qt::QueuedConnection);
    connect(
        choices,
        &EntryChoices::expiryChanged,
        this,
        [save](const QDateTime& expiry) {
            save([&](auto& edit) {
                edit.expires = expiry.isValid();
                if (expiry.isValid()) {
                    edit.expiryTime = expiry.toUTC();
                }
            });
        },
        Qt::QueuedConnection);
    return choices;
}

void ModernWindow::exportNote(const QUuid& id, bool pdf)
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    const auto title = entryDisplayTitle(m_session->details(id));
    auto name = title;
    static const QRegularExpression unsafe(QStringLiteral("[/\\:\x00-\x1f]"));
    name.replace(unsafe, QStringLiteral("-"));
    while (name.startsWith(QLatin1Char('.'))) {
        name.remove(0, 1);
    }
    name = name.trimmed().left(100);
    const auto suffix = pdf ? QStringLiteral(".pdf") : QStringLiteral(".md");
    const auto path = fileDialog()->getSaveFileName(
        this,
        tr("Export note, not encrypted"),
        QDir(FileDialog::getLastDir(QStringLiteral("note"))).filePath((name.isEmpty() ? tr("Note") : name) + suffix),
        pdf ? tr("PDF files (*.pdf)") : tr("Markdown files (*.md)"));
    if (path.isEmpty() || !m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    FileDialog::saveLastDir(QStringLiteral("note"), path, true);
    const auto text = m_session->fieldValue(id, EntryAttributes::NotesKey);
    const auto data = pdf ? NotePanel::pdf(title, text) : (text + QLatin1Char('\n')).toUtf8();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || file.write(data) != data.size() || !file.commit()) {
        statusBar()->showMessage(tr("Could not write file: %1").arg(file.errorString()), 5000);
        return;
    }
    statusBar()->showMessage(
        tr("Saved “%1”. Anyone who can open this file can read the note.").arg(QFileInfo(path).fileName()), 6000);
}

void ModernWindow::startEditEntry(const QUuid& id, bool focusCustomFields)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || id.isNull()) {
        return;
    }
    if (m_editor && !m_editor->isNewEntry() && m_editingEntryId == id) {
        if (focusCustomFields) {
            m_editor->focusCustomFields();
        }
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    const auto details = m_session->details(id);
    if (details.groupId.isNull()) {
        return;
    }
    if (details.isTemplateDefinition && !details.recycled) {
        editTemplateInteractive(Tools::uuidToHex(id).toUpper());
        return;
    }

    leaveSystemKeyring();
    m_totpTimer.stop();
    m_editingEntryId = id;
    m_editingTargetGroupId = details.groupId;

    const auto autoSave = config()->get(Config::AutoSaveAfterEveryChange).toBool();
    QHash<QString, QString> initialSecrets;
    for (const auto& field : details.fields) {
        if (field.protectedValue && field.hasValue) {
            initialSecrets.insert(field.key, m_session->fieldValue(id, field.key));
        }
    }
    auto* editor = new EntryEditorWidget(details,
                                         m_session->groups(),
                                         m_session->tags() + ownTags(),
                                         m_session->templates(),
                                         autoSave,
                                         m_editorContainer,
                                         initialSecrets);
    for (auto it = initialSecrets.begin(); it != initialSecrets.end(); ++it) {
        VaultSession::scrubSecret(it.value());
    }
    initialSecrets.clear();
    m_editor = editor;
    m_editorContainer->layout()->addWidget(editor);
    editor->setAttachmentSource([this, id](const QString& key) { return m_session->attachmentData(id, key); });
    editor->setChoiceIcons(choiceIcons());
    editor->setSelectedIcon(details.iconNumber,
                            details.iconUuid,
                            resolveIcon(details.iconNumber, details.iconUuid, false, IconSize::Large),
                            false);
#ifdef KPXC_FEATURE_SSHAGENT
    if (const auto* rawEntry = m_session->legacyEntry(id)) {
        KeeAgentSettings ssh;
        ssh.fromEntry(rawEntry);
        EntryEditorWidget::SshAgentDraft draft;
        draft.presentOnEntry = ssh.allowUseOfSshKey() || ssh.keyConfigured();
        draft.allowUse = ssh.allowUseOfSshKey();
        draft.addAtOpen = ssh.addAtDatabaseOpen();
        draft.removeAtClose = ssh.removeAtDatabaseClose();
        draft.confirmUse = ssh.useConfirmConstraintWhenAdding();
        draft.useLifetime = ssh.useLifetimeConstraintWhenAdding();
        draft.lifetimeSeconds = ssh.lifetimeConstraintDuration() > 0 ? ssh.lifetimeConstraintDuration() : 600;
        draft.selectedType = ssh.selectedType().isEmpty() ? QStringLiteral("attachment") : ssh.selectedType();
        draft.attachmentName = ssh.attachmentName();
        draft.fileName = ssh.fileName();
        OpenSSHKey metaKey;
        if (ssh.keyConfigured() && ssh.toOpenSSHKey(rawEntry, metaKey, false)) {
            draft.keyType = metaKey.type();
            draft.keyFingerprint = metaKey.fingerprint();
            draft.keyEncrypted = metaKey.encrypted();
        }
        editor->setSshAgentDraft(draft);
    }
#endif
    connect(editor, &EntryEditorWidget::saveRequested, this, &ModernWindow::commitEdit);
    connect(editor, &EntryEditorWidget::cancelRequested, this, [this] { cancelEdit(false); });
    connect(editor, &EntryEditorWidget::iconPickRequested, this, &ModernWindow::openEditorIconPicker);
    connect(editor, &EntryEditorWidget::attachmentOpened, this, [this](const QString& name, const QByteArray& data) {
        showAttachment(name, data, {});
    });

    m_search->setEnabled(false);
    m_quickFilterScroll->setEnabled(false);
    m_clearFiltersButton->setEnabled(false);
    m_sortCombo->setEnabled(false);
    m_detailStack->setCurrentWidget(m_editorContainer);
    if (focusCustomFields) {
        editor->focusCustomFields();
    } else {
        editor->focusTitle();
    }
}

bool ModernWindow::commitEdit()
{
    if (!m_editor || !m_session->canEdit() || m_session->isBusy()) {
        return false;
    }

    const auto edit = m_editor->buildEdit();
    if (edit.defaultAutoTypeSequence.has_value() && !edit.defaultAutoTypeSequence->isEmpty()) {
        Entry tempEntry;
        const Entry* validationEntry = m_editor->isNewEntry() ? nullptr : m_session->legacyEntry(m_editingEntryId);
        if (!validationEntry) {
            for (auto it = edit.standardFields.cbegin(); it != edit.standardFields.cend(); ++it) {
                tempEntry.attributes()->set(it.key(), it.value(), false);
            }
            for (const auto& cf : edit.customFields) {
                if (cf.value) {
                    tempEntry.attributes()->set(cf.key, *cf.value, cf.protect);
                }
            }
            validationEntry = &tempEntry;
        }
        QString syntaxError;
        if (!AutoType::verifyAutoTypeSyntax(*edit.defaultAutoTypeSequence, validationEntry, syntaxError)) {
            m_editor->showAutoTypeError(tr("Invalid Auto-Type sequence: %1").arg(syntaxError));
            return false;
        }
    }

#ifdef KPXC_FEATURE_SSHAGENT
    const auto sshDraft = m_editor->sshAgentDraft();
    KeeAgentSettings oldSsh;
    OpenSSHKey oldSshKey;
    const auto oldKeyGuard = qScopeGuard([&oldSshKey] { oldSshKey.clearPrivate(); });
    bool hadOldSshKey = false;
    bool oldSshLoaded = false;
    if (!m_editor->isNewEntry() && !m_editingEntryId.isNull()) {
        if (const auto* preEntry = m_session->legacyEntry(m_editingEntryId)) {
            if (oldSsh.fromEntry(preEntry) && oldSsh.allowUseOfSshKey() && oldSsh.keyConfigured()) {
                hadOldSshKey = oldSsh.toOpenSSHKey(preEntry, oldSshKey, false);
                if (hadOldSshKey && sshAgent()->isEnabled() && sshAgent()->isAgentRunning()) {
                    sshAgent()->checkIdentity(oldSshKey, oldSshLoaded);
                }
            }
        }
    }
    const bool sshContentChanged = sshDraft.modified || !edit.attachmentsToAdd.isEmpty()
                                   || !edit.attachmentsToRemove.isEmpty()
                                   || edit.standardFields.contains(EntryAttributes::PasswordKey);
#endif

    QString error;
    if (m_editor->isNewEntry()) {
        const auto targetGroup =
            m_editor->selectedGroupId().isNull() ? m_editingTargetGroupId : m_editor->selectedGroupId();
        const auto createdId = m_session->createEntry(targetGroup, edit, &error);
        if (createdId.isNull()) {
            m_editor->showProblem(error, m_session->editProblem());
            return false;
        }
#ifdef KPXC_FEATURE_SSHAGENT
        applySshDraftAndSyncAgent(createdId, sshContentChanged, oldSsh, oldSshKey, hadOldSshKey, oldSshLoaded);
#endif
        cancelEdit(true);
        const bool staysInFolder =
            m_activeSmartFilter == VaultSession::SmartFilter::None && m_currentGroupId == targetGroup;
        const bool hasTemplate = edit.templateId.has_value() && !edit.templateId->isEmpty();
        QString resolvedCreatedTemplateId;
        if (hasTemplate) {
            const auto createdDetails = m_session->details(createdId);
            if (!createdDetails.templateName.isEmpty()) {
                for (const auto& tmpl : m_session->templates()) {
                    if (tmpl.name.compare(createdDetails.templateName, Qt::CaseInsensitive) == 0) {
                        resolvedCreatedTemplateId = tmpl.id;
                        break;
                    }
                }
            }
            if (resolvedCreatedTemplateId.isEmpty()) {
                resolvedCreatedTemplateId = *edit.templateId;
            }
        }
        const bool staysInTemplate =
            m_activeSmartFilter == VaultSession::SmartFilter::Template && !m_activeTemplateId.isEmpty() && hasTemplate
            && (*edit.templateId == m_activeTemplateId || resolvedCreatedTemplateId == m_activeTemplateId);
        const bool staysInLogins = m_activeSmartFilter == VaultSession::SmartFilter::Logins && !hasTemplate;
        if (staysInTemplate && !resolvedCreatedTemplateId.isEmpty()) {
            m_activeTemplateId = resolvedCreatedTemplateId;
        }
        if (m_activeSmartFilter != VaultSession::SmartFilter::AllItems && !staysInFolder && !staysInTemplate
            && !staysInLogins) {
            m_activeSmartFilter = VaultSession::SmartFilter::AllItems;
            m_currentGroupId = QUuid();
            m_activeTag.clear();
            m_activeTemplateId.clear();
        }
        if (m_activeSmartFilter == VaultSession::SmartFilter::AllItems && m_quickFilter != QuickFilterKind::All) {
            if (m_quickFilter == QuickFilterKind::Template && hasTemplate
                && (*edit.templateId == m_quickFilterTemplateId
                    || resolvedCreatedTemplateId == m_quickFilterTemplateId)) {
                if (!resolvedCreatedTemplateId.isEmpty()) {
                    m_quickFilterTemplateId = resolvedCreatedTemplateId;
                }
            } else if (m_quickFilter != QuickFilterKind::Logins || hasTemplate) {
                m_quickFilter = QuickFilterKind::All;
                m_quickFilterTemplateId.clear();
            }
        }
        if (!m_search->text().isEmpty()) {
            const QSignalBlocker blockSearch(m_search);
            m_searchDebounceTimer.stop();
            m_search->clear();
        }
        refreshGroups();
        updateEntries(createdId);
        updateSaveAction();
        if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
            scheduleAutoSave();
        }
        return true;
    }

    const auto editedId = m_editingEntryId;
    if (!m_session->updateEntry(editedId, edit, &error)) {
        m_editor->showProblem(error, m_session->editProblem());
        return false;
    }
#ifdef KPXC_FEATURE_SSHAGENT
    applySshDraftAndSyncAgent(editedId, sshContentChanged, oldSsh, oldSshKey, hadOldSshKey, oldSshLoaded);
#endif
    cancelEdit(true);
    m_keptEntryId = editedId;
    m_keptEntryView.reset();
    refreshGroups();
    updateEntries(editedId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
    return true;
}

#ifdef KPXC_FEATURE_SSHAGENT
void ModernWindow::applySshDraftAndSyncAgent(const QUuid& targetEntryId,
                                             bool sshContentChanged,
                                             const KeeAgentSettings& oldSsh,
                                             OpenSSHKey& oldSshKey,
                                             bool hadOldSshKey,
                                             bool oldSshLoaded)
{
    if (!m_editor || targetEntryId.isNull()) {
        return;
    }
    auto* rawEntry = m_session->legacyEntry(targetEntryId);
    if (!rawEntry) {
        return;
    }

    // Persist draft KeeAgent settings into the entry's KeeAgent.settings XML attachment
    const auto sshDraft = m_editor->sshAgentDraft();
    KeeAgentSettings ssh;
    ssh.fromEntry(rawEntry);
    if (sshDraft.modified) {
        if (!sshDraft.allowUse) {
            ssh.reset();
        } else {
            ssh.setAllowUseOfSshKey(true);
            ssh.setAddAtDatabaseOpen(sshDraft.addAtOpen);
            ssh.setRemoveAtDatabaseClose(sshDraft.removeAtClose);
            ssh.setUseConfirmConstraintWhenAdding(sshDraft.confirmUse);
            ssh.setUseLifetimeConstraintWhenAdding(sshDraft.useLifetime);
            ssh.setLifetimeConstraintDuration(sshDraft.lifetimeSeconds > 0 ? sshDraft.lifetimeSeconds : 600);
            ssh.setSelectedType(sshDraft.selectedType.isEmpty() ? QStringLiteral("attachment") : sshDraft.selectedType);
            ssh.setAttachmentName(sshDraft.attachmentName);
            ssh.setFileName(sshDraft.fileName);
        }
        ssh.toEntry(rawEntry);
        if (auto db = m_session->legacyDatabase()) {
            db->markAsModified();
        }
        m_session->invalidateSnapshot();
    }

    if (!sshContentChanged || !sshAgent()->isEnabled()) {
        return;
    }
#ifndef Q_OS_WIN
    if (sshAgent()->useManagedAgent() && !sshAgent()->ensureManagedAgentRunning()) {
        if (!sshAgent()->errorString().isEmpty()) {
            statusBar()->showMessage(sshAgent()->errorString(), 6000);
        }
        return;
    }
#endif
    if (!sshAgent()->isAgentRunning()) {
        return;
    }

    // Load newly attached/enabled keys or remove replaced/disabled keys from the running agent
    const auto db = m_session->legacyDatabase();
    const bool shouldLoad = ssh.allowUseOfSshKey() && ssh.addAtDatabaseOpen() && ssh.keyConfigured();
    if (!shouldLoad) {
        if (hadOldSshKey && oldSshLoaded) {
            sshAgent()->removeIdentity(oldSshKey);
        }
        return;
    }

    OpenSSHKey newKey;
    const auto newKeyGuard = qScopeGuard([&newKey] { newKey.clearPrivate(); });
    if (!ssh.toOpenSSHKey(rawEntry, newKey, true)) {
        statusBar()->showMessage(ssh.errorString(), 6000);
        return;
    }
    if (hadOldSshKey && oldSshLoaded && !(oldSshKey == newKey)) {
        sshAgent()->removeIdentity(oldSshKey);
    }

    bool newLoaded = false;
    sshAgent()->checkIdentity(newKey, newLoaded);
    const bool constraintsChanged =
        (oldSsh.useConfirmConstraintWhenAdding() != ssh.useConfirmConstraintWhenAdding())
        || (oldSsh.useLifetimeConstraintWhenAdding() != ssh.useLifetimeConstraintWhenAdding())
        || (oldSsh.lifetimeConstraintDuration() != ssh.lifetimeConstraintDuration());
    if (newLoaded && constraintsChanged) {
        sshAgent()->removeIdentity(newKey);
        newLoaded = false;
    }
    if (!newLoaded) {
        if (db && sshAgent()->addIdentity(newKey, ssh, db->uuid())) {
            statusBar()->showMessage(tr("SSH key loaded into agent."), 3000);
        } else if (!sshAgent()->errorString().isEmpty()) {
            statusBar()->showMessage(sshAgent()->errorString(), 6000);
        }
    } else {
        sshAgent()->setAutoRemoveOnLock(newKey, ssh.removeAtDatabaseClose());
    }
}
#endif

void ModernWindow::cancelEdit(bool force)
{
    const auto restoreListControls = [this] {
        m_search->setEnabled(true);
        m_quickFilterScroll->setEnabled(true);
        m_clearFiltersButton->setEnabled(true);
        m_sortCombo->setEnabled(true);
    };
    if (!m_editor) {
        showDetailPane();
        restoreListControls();
        return;
    }
    if (!force) {
        if (confirmDiscardDraft() && !m_editor && m_session->isUnlocked()) {
            updateDetail();
        }
        return;
    }
    auto* editor = m_editor.data();
    m_editor = nullptr;
    editor->clearSecrets();
    // Or some button that comes next would get it. A question about the changes gives it back a moment later.
    const auto focusList = [this] {
        if (!m_session->isUnlocked() || m_editor || Sheet::active() || isTextInputFocused()) {
            return;
        }
        if (m_entries->currentItem()) {
            m_entries->setFocus();
        } else if (auto* focused = focusWidget()) {
            focused->clearFocus(); // The list is still being filled, and with the focus it would select the first row
        }
    };
    focusList();
    QTimer::singleShot(0, this, focusList);
    editor->hide();
    m_editorContainer->layout()->removeWidget(editor);
    editor->setParent(nullptr);
    editor->deleteLater();
    m_editingEntryId = QUuid();
    m_editingTargetGroupId = QUuid();
    restoreListControls();
    showDetailPane();

    const bool pendingReload = std::exchange(m_pendingReload, false);
    const bool triggeredBySave = std::exchange(m_pendingReloadTriggeredBySave, false);
    if (pendingReload && m_session->isUnlocked() && !m_reloading) {
        QTimer::singleShot(0, this, [this, triggeredBySave] { handleDatabaseFileChanged(triggeredBySave); });
    }
}

void ModernWindow::duplicateEntry(const QUuid& id)
{
    if (!m_session->canEdit() || m_session->isBusy() || id.isNull()) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    QString error;
    const auto clonedId = m_session->duplicateEntry(id, &error);
    if (clonedId.isNull()) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries(clonedId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

#ifdef KPXC_FEATURE_BROWSER
void ModernWindow::importPasskeyInteractive(const QUuid& entryId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    auto* targetEntry = entryId.isNull() ? nullptr : m_session->legacyEntry(entryId);
    ClassicBridge::importPasskey(this, m_session->legacyDatabase(), targetEntry);
    m_session->invalidateSnapshot();
    refreshGroups();
    updateEntries(entryId);
    updateDetail();
    updateSaveAction();
    if (auto db = m_session->legacyDatabase();
        db && db->isModified() && config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::removePasskeyInteractive(const QUuid& entryId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || entryId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }

    const auto answer = MessageBox::question(this,
                                             tr("Remove Passkey"),
                                             tr("Remove the passkey stored in this entry?"),
                                             MessageBox::Yes | MessageBox::No,
                                             MessageBox::No);
    if (answer != MessageBox::Yes) {
        return;
    }

    QString error;
    if (!m_session->removePasskey(entryId, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    updateEntries(entryId);
    updateDetail();
    updateSaveAction();
    statusBar()->showMessage(tr("Passkey removed."), 3000);
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}
#endif

void ModernWindow::restoreEntry(const QUuid& id)
{
    if (!m_session->canEdit() || m_session->isBusy() || id.isNull()) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    QString error;
    if (!m_session->restoreEntry(id, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::restoreEntries(const QList<QUuid>& entryIds)
{
    if (!m_session->canEdit() || m_session->isBusy() || entryIds.isEmpty()) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }
    QString error;
    const int restored = m_session->restoreEntries(entryIds, &error);
    if (restored <= 0) {
        if (!error.isEmpty()) {
            statusBar()->showMessage(error, 5000);
        }
        return;
    }
    refreshGroups();
    updateEntries();
    updateSaveAction();
    statusBar()->showMessage(tr("Restored %n entry(s).", "", restored), 3000);
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::deleteOrRecycleEntry(const QUuid& id)
{
    if (!m_session->canEdit() || m_session->isBusy() || id.isNull()) {
        return;
    }
    if (!confirmDiscardDraft()) {
        return;
    }

    const auto details = m_session->details(id);
    if (details.groupId.isNull()) {
        return;
    }

    const auto title = entryDisplayTitle(details);
    const bool permanent = details.recycled || !m_session->recycleBinEnabled();
    QString error;

    if (!permanent) {
        if (!config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin).toBool()) {
            QScopedValueRollback<bool> confirming(m_confirming, true);
            const auto choice = MessageBoxes::question(this,
                                                       tr("Move to Recycle Bin"),
                                                       tr("Move \"%1\" to the Recycle Bin?").arg(title),
                                                       QMessageBox::Yes | QMessageBox::Cancel,
                                                       QMessageBox::Yes);
            if (choice != QMessageBox::Yes || !m_session->isUnlocked()) {
                return;
            }
        }
        if (!m_session->recycleEntry(id, &error)) {
            statusBar()->showMessage(error, 5000);
            return;
        }
        refreshGroups();
        updateEntries();
        updateSaveAction();
        if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
            scheduleAutoSave();
        }
        return;
    }

    const auto refs = m_session->referenceCount(id);
    auto handling = VaultSession::ReferenceHandling::Keep;
    {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        if (refs > 0) {
            QMessageBox box(
                QMessageBox::Warning,
                tr("Delete permanently"),
                tr("Permanently delete \"%1\"?\n\n%n other entry(s) reference this entry.", "", refs).arg(title),
                QMessageBox::Cancel,
                this);
            box.setTextFormat(Qt::PlainText);
            auto* overwriteButton = box.addButton(tr("Overwrite references && delete"), QMessageBox::AcceptRole);
            auto* keepButton = box.addButton(tr("Delete anyway"), QMessageBox::DestructiveRole);
            box.setDefaultButton(QMessageBox::Cancel);
            MessageBoxes::exec(&box);
            if (box.clickedButton() == overwriteButton) {
                handling = VaultSession::ReferenceHandling::Overwrite;
            } else if (box.clickedButton() == keepButton) {
                handling = VaultSession::ReferenceHandling::Keep;
            } else {
                return;
            }
        } else {
            const auto choice =
                MessageBoxes::question(this,
                                       tr("Delete permanently"),
                                       tr("Permanently delete \"%1\"? This cannot be undone.").arg(title),
                                       QMessageBox::Yes | QMessageBox::Cancel,
                                       QMessageBox::Cancel);
            if (choice != QMessageBox::Yes) {
                return;
            }
        }
    }

    if (!m_session->deleteEntryPermanently(id, handling, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::deleteOrRecycleSelectedEntries()
{
    const auto selectedIds = selectedEntryIds();
    if (selectedIds.isEmpty()) {
        return;
    }
    if (selectedIds.size() == 1) {
        deleteOrRecycleEntry(selectedIds.first());
        return;
    }
    if (!m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    QList<QUuid> activeIds;
    QList<QUuid> recycledIds;
    for (const auto& id : selectedIds) {
        if (const auto* raw = m_session->legacyEntry(id)) {
            if (raw->isRecycled()) {
                recycledIds.append(id);
            } else {
                activeIds.append(id);
            }
        }
    }

    const bool recycleSupported = m_session->recycleBinEnabled();
    const bool allPermanent = !recycleSupported || activeIds.isEmpty();
    QList<QUuid> permanentIds = !recycleSupported ? selectedIds : recycledIds;
    QList<QUuid> recycleIds = recycleSupported ? activeIds : QList<QUuid>{};

    QString error;
    if (!allPermanent && permanentIds.isEmpty()) {
        if (!config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin).toBool()) {
            QScopedValueRollback<bool> confirming(m_confirming, true);
            const auto choice =
                MessageBoxes::question(this,
                                       tr("Move to Recycle Bin"),
                                       tr("Move %n selected entry(s) to the Recycle Bin?", "", recycleIds.size()),
                                       QMessageBox::Yes | QMessageBox::Cancel,
                                       QMessageBox::Yes);
            if (choice != QMessageBox::Yes) {
                return;
            }
        }
        const int moved = m_session->recycleEntries(recycleIds, &error);
        if (moved <= 0) {
            if (!error.isEmpty()) {
                statusBar()->showMessage(error, 5000);
            }
            return;
        }
        statusBar()->showMessage(tr("Moved %n entry(s) to Recycle Bin.", "", moved), 3000);
    } else {
        auto handling = VaultSession::ReferenceHandling::Keep;
        const bool hasRefs = m_session->anyEntryHasReferences(permanentIds);
        {
            QScopedValueRollback<bool> confirming(m_confirming, true);
            if (hasRefs) {
                QMessageBox box(QMessageBox::Warning,
                                tr("Delete permanently"),
                                tr("Permanently delete %n selected entry(s)?\n\nOne or more entries are referenced by "
                                   "other entries.",
                                   "",
                                   selectedIds.size()),
                                QMessageBox::Cancel,
                                this);
                auto* overwriteButton = box.addButton(tr("Overwrite references && delete"), QMessageBox::AcceptRole);
                auto* keepButton = box.addButton(tr("Delete anyway"), QMessageBox::DestructiveRole);
                box.setDefaultButton(QMessageBox::Cancel);
                MessageBoxes::exec(&box);
                if (box.clickedButton() == overwriteButton) {
                    handling = VaultSession::ReferenceHandling::Overwrite;
                } else if (box.clickedButton() == keepButton) {
                    handling = VaultSession::ReferenceHandling::Keep;
                } else {
                    return;
                }
            } else {
                const auto choice = MessageBoxes::question(
                    this,
                    tr("Delete permanently"),
                    tr("Permanently delete %n selected entry(s)? This cannot be undone.", "", selectedIds.size()),
                    QMessageBox::Yes | QMessageBox::Cancel,
                    QMessageBox::Cancel);
                if (choice != QMessageBox::Yes) {
                    return;
                }
            }
        }
        int affected = 0;
        if (!permanentIds.isEmpty()) {
            affected += m_session->deleteEntriesPermanently(permanentIds, handling, &error);
        }
        if (!recycleIds.isEmpty()) {
            affected += m_session->recycleEntries(recycleIds, &error);
        }
        if (affected <= 0) {
            if (!error.isEmpty()) {
                statusBar()->showMessage(error, 5000);
            }
            return;
        }
        statusBar()->showMessage(tr("Updated %n entry(s).", "", affected), 3000);
    }

    refreshGroups();
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::openEntryUrl(const QUuid& id)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }

    QString error;
    const auto url = m_session->launchUrl(id, &error);
    if (!url.isValid()) {
        statusBar()->showMessage(error, 5000);
        return;
    }

#ifdef KEEPASSXC_DIST_APPIMAGE
    QProcess::execute(QStringLiteral("xdg-open"), {url.toString(QUrl::FullyEncoded)});
#else
    QDesktopServices::openUrl(url);
#endif

    if (config()->get(Config::MinimizeOnOpenUrl).toBool()) {
        minimizeOrHide();
    }
}

void ModernWindow::moveEntryToGroup(const QUuid& entryId, const QUuid& targetGroupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || entryId.isNull()
        || targetGroupId.isNull() || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    if (!m_session->moveEntry(entryId, targetGroupId, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries(entryId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::moveEntriesToGroup(const QList<QUuid>& entryIds, const QUuid& targetGroupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || entryIds.isEmpty()
        || targetGroupId.isNull() || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    const int moved = m_session->moveEntries(entryIds, targetGroupId, &error);
    if (moved <= 0) {
        if (!error.isEmpty()) {
            statusBar()->showMessage(error, 5000);
        }
        return;
    }
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateSaveAction();
    statusBar()->showMessage(tr("Moved %n entry(s).", "", moved), 3000);
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::populateMoveEntryMenu(QMenu* menu, const QUuid& entryId, const QUuid& currentGroupId)
{
    populateMoveEntriesMenu(menu, {entryId}, currentGroupId);
}

void ModernWindow::populateMoveEntriesMenu(QMenu* menu, const QList<QUuid>& entryIds, const QUuid& commonGroupId)
{
    if (!menu || entryIds.isEmpty()) {
        return;
    }
    Popups::scrollWhenLong(menu);
    QHash<QUuid, QString> pathById;
    for (const auto& group : m_session->groups()) {
        if (group.isRecycleBin || group.isRecycled) {
            continue;
        }
        const auto parentPath = pathById.value(group.parent);
        const auto fullPath = parentPath.isEmpty() ? group.name : QStringLiteral("%1 / %2").arg(parentPath, group.name);
        pathById.insert(group.id, fullPath);

        const auto icon = resolveIcon(group.iconNumber, group.iconUuid, false, IconSize::Default);
        auto* action = menu->addAction(QIcon(icon), ModernTheme::plainActionText(fullPath));
        action->setEnabled(group.id != commonGroupId);
        connect(action, &QAction::triggered, this, [this, entryIds, groupId = group.id] {
            if (entryIds.size() == 1) {
                moveEntryToGroup(entryIds.first(), groupId);
            } else {
                moveEntriesToGroup(entryIds, groupId);
            }
        });
    }
}

void ModernWindow::showEntryContextMenu(const QPoint& pos)
{
    auto* item = m_entries->itemAt(pos);
    if (!item || !m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }

    const auto clickedId = item->data(Qt::UserRole).toUuid();
    auto selectedIds = selectedEntryIds();
    if (selectedIds.size() > 1 && selectedIds.contains(clickedId)) {
        const auto editable = m_session->canEdit();
        bool allRecycled = true;
        bool anyRecycled = false;
        bool allFavorite = !selectedIds.isEmpty();
        for (const auto& entryId : selectedIds) {
            const auto* raw = m_session->legacyEntry(entryId);
            const bool rec = raw && raw->isRecycled();
            allRecycled &= rec;
            anyRecycled |= rec;
            bool hasFav = false;
            if (raw) {
                for (const auto& tag : raw->tagList()) {
                    if (tag.compare(VaultSession::favoriteTagName(), Qt::CaseInsensitive) == 0) {
                        hasFav = true;
                        break;
                    }
                }
            }
            allFavorite &= hasFav;
        }

        auto* menu = new QMenu(m_entries);
        menu->setObjectName(QStringLiteral("entryContextMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);

        auto* headerAction = menu->addAction(tr("%n entries selected", "", selectedIds.size()));
        ModernTheme::makeHeading(headerAction);
        menu->addSeparator();

        const bool isDark = ModernTheme::colors(QApplication::palette()).dark;
        auto* favAction =
            menu->addAction(QIcon(allFavorite ? (isDark ? QStringLiteral(":/modern/icons/star-outline-dark.svg")
                                                        : QStringLiteral(":/modern/icons/star-outline-light.svg"))
                                              : QStringLiteral(":/modern/icons/star-filled.svg")),
                            allFavorite ? tr("Remove %n entry(s) from Favorites", "", selectedIds.size())
                                        : tr("Add %n entry(s) to Favorites", "", selectedIds.size()));
        favAction->setObjectName(QStringLiteral("actionToggleFavorite"));
        favAction->setEnabled(editable && !anyRecycled);
        connect(favAction, &QAction::triggered, this, [this, selectedIds, nextFav = !allFavorite] {
            setEntriesFavorite(selectedIds, nextFav);
        });

        auto* moveMenu = menu->addMenu(icons()->icon(QStringLiteral("ui-folder")),
                                       tr("Move %n entry(s) to Folder", "", selectedIds.size()));
        moveMenu->setObjectName(QStringLiteral("batchMoveGroupMenu"));
        moveMenu->setEnabled(editable && !anyRecycled);
        if (editable && !anyRecycled) {
            connect(moveMenu, &QMenu::aboutToShow, this, [this, moveMenu, selectedIds] {
                if (moveMenu->isEmpty()) {
                    populateMoveEntriesMenu(moveMenu, selectedIds);
                }
            });
        }

        auto* tagsMenu = menu->addMenu(icons()->icon(QStringLiteral("tag")), tr("Tags"));
        tagsMenu->setObjectName(QStringLiteral("menuEntryTags"));
        tagsMenu->setEnabled(editable && !anyRecycled);
        if (editable && !anyRecycled) {
            populateTagsMenu(tagsMenu, selectedIds);
        }

        if (allRecycled) {
            auto* restoreAction = menu->addAction(icons()->icon(QStringLiteral("entry-restore")),
                                                  tr("Restore %n entry(s)", "", selectedIds.size()));
            restoreAction->setEnabled(editable);
            connect(restoreAction, &QAction::triggered, this, [this, selectedIds] { restoreEntries(selectedIds); });
        }

        const bool permanent = allRecycled || !m_session->recycleBinEnabled();
        auto* deleteAction =
            menu->addAction(icons()->icon(permanent ? QStringLiteral("trash") : QStringLiteral("entry-delete")),
                            permanent ? tr("Delete %n entry(s) permanently…", "", selectedIds.size())
                                      : tr("Move %n entry(s) to Recycle Bin", "", selectedIds.size()));
        deleteAction->setEnabled(editable);
        connect(deleteAction, &QAction::triggered, this, [this] { deleteOrRecycleSelectedEntries(); });

        menu->popup(m_entries->viewport()->mapToGlobal(pos));
        return;
    }

    if (item != m_entries->currentItem()) {
        m_entries->setCurrentItem(item);
        if (m_entries->currentItem() != item) {
            return;
        }
    }

    const auto id = clickedId;
    const auto details = m_session->details(id);
    const auto editable = m_session->canEdit();

    auto* menu = new QMenu(m_entries);
    menu->setObjectName(QStringLiteral("entryContextMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);

    auto* copyUser = menu->addAction(icons()->icon(QStringLiteral("username-copy")), tr("Copy username"));
    copyUser->setEnabled(fieldHasValue(details, EntryAttributes::UserNameKey));
    connect(copyUser, &QAction::triggered, this, [this, id] {
        copySecretToClipboard(m_session->fieldValue(id, EntryAttributes::UserNameKey),
                              tr("Username copied to clipboard."));
    });

    auto* copyPassword = menu->addAction(icons()->icon(QStringLiteral("password-copy")), tr("Copy password"));
    copyPassword->setEnabled(fieldHasValue(details, EntryAttributes::PasswordKey));
    connect(copyPassword, &QAction::triggered, this, [this, id] {
        copySecretToClipboard(m_session->fieldValue(id, EntryAttributes::PasswordKey),
                              tr("Password copied to clipboard."));
    });

    if (details.totp.valid) {
        auto* copyTotp = menu->addAction(icons()->icon(QStringLiteral("totp-copy")), tr("Copy one-time password"));
        connect(copyTotp, &QAction::triggered, this, [this, id] {
            const auto code = m_session->totpCode(id);
            if (code.valid) {
                copySecretToClipboard(code.code, tr("One-time password copied to clipboard."));
            }
        });
    }

    if (details.totp.valid) {
        auto* copyPasswordTotpAction =
            menu->addAction(icons()->icon(QStringLiteral("totp-copy")), tr("Copy Password + TOTP"));
        copyPasswordTotpAction->setObjectName(QStringLiteral("actionCopyPasswordTotp"));
        connect(copyPasswordTotpAction, &QAction::triggered, this, [this, id] { copyEntryPasswordTotp(id); });
    }

    if (fieldHasValue(details, EntryAttributes::URLKey)) {
        auto* openUrl = menu->addAction(icons()->icon(QStringLiteral("web")), tr("Open URL"));
        connect(openUrl, &QAction::triggered, this, [this, id] { openEntryUrl(id); });
    }

    if (autoType()->isAvailable() && !details.isTemplateDefinition && !details.recycled) {
        auto* autoTypeMenu = menu->addMenu(icons()->icon(QStringLiteral("auto-type")), tr("Auto-Type"));
        autoTypeMenu->setObjectName(QStringLiteral("menuEntryAutoType"));
        const bool canAutoType = details.autoTypeEnabled && details.groupAutoTypeEnabled;
        autoTypeMenu->setEnabled(canAutoType);
        populateAutoTypeMenu(autoTypeMenu, id, details);
    }

    menu->addSeparator();
    if (!details.isTemplateDefinition && !details.recycled) {
        const bool isDark = ModernTheme::colors(QApplication::palette()).dark;
        auto* favAction = menu->addAction(QIcon(details.isFavorite
                                                    ? (isDark ? QStringLiteral(":/modern/icons/star-outline-dark.svg")
                                                              : QStringLiteral(":/modern/icons/star-outline-light.svg"))
                                                    : QStringLiteral(":/modern/icons/star-filled.svg")),
                                          details.isFavorite ? tr("Remove from Favorites") : tr("Add to Favorites"));
        favAction->setObjectName(QStringLiteral("actionToggleFavorite"));
        favAction->setEnabled(editable);
        connect(favAction, &QAction::triggered, this, [this, id, nextFav = !details.isFavorite] {
            setEntriesFavorite({id}, nextFav);
        });
    }

    auto* editAction = menu->addAction(icons()->icon(QStringLiteral("entry-edit")), tr("Edit"));
    editAction->setEnabled(editable);
    connect(editAction, &QAction::triggered, this, [this, id] { startEditEntry(id, false); });

    auto* duplicateAction = menu->addAction(icons()->icon(QStringLiteral("entry-clone")), tr("Duplicate"));
    duplicateAction->setEnabled(editable && !details.recycled);
    connect(duplicateAction, &QAction::triggered, this, [this, id] { duplicateEntry(id); });

    auto* cloneOptionsAction = menu->addAction(icons()->icon(QStringLiteral("entry-clone")), tr("Clone with options…"));
    cloneOptionsAction->setObjectName(QStringLiteral("actionCloneWithOptions"));
    cloneOptionsAction->setEnabled(editable && !details.recycled);
    connect(cloneOptionsAction, &QAction::triggered, this, [this, id] { cloneEntryInteractive(id); });

    auto* moveMenu = menu->addMenu(icons()->icon(QStringLiteral("ui-folder")), tr("Move to Folder"));
    moveMenu->setEnabled(editable && !details.recycled);
    if (editable && !details.recycled) {
        populateMoveEntryMenu(moveMenu, id, details.groupId);
    }

    if (editable && !details.recycled && canReorderInCurrentView()) {
        auto* grp = m_session->legacyGroup(m_currentGroupId);
        auto* ent = m_session->legacyEntry(id);
        const int idx = (grp && ent) ? grp->entries().indexOf(ent) : -1;
        if (idx >= 0) {
            auto* moveUpAction = menu->addAction(icons()->icon(QStringLiteral("move-up")), tr("Move Up"));
            moveUpAction->setObjectName(QStringLiteral("actionMoveEntryUp"));
            moveUpAction->setEnabled(idx > 0);
            connect(moveUpAction, &QAction::triggered, this, [this, id] { moveEntryOrder(id, true); });

            auto* moveDownAction = menu->addAction(icons()->icon(QStringLiteral("move-down")), tr("Move Down"));
            moveDownAction->setObjectName(QStringLiteral("actionMoveEntryDown"));
            moveDownAction->setEnabled(idx + 1 < grp->entries().size());
            connect(moveDownAction, &QAction::triggered, this, [this, id] { moveEntryOrder(id, false); });
        }
    }

    auto* tagsMenu = menu->addMenu(icons()->icon(QStringLiteral("tag")), tr("Tags"));
    tagsMenu->setObjectName(QStringLiteral("menuEntryTags"));
    tagsMenu->setEnabled(editable && !details.recycled);
    if (editable && !details.recycled) {
        populateTagsMenu(tagsMenu, {id});
    }

#ifdef KPXC_FEATURE_BROWSER
    auto* importPasskeyAction =
        menu->addAction(icons()->icon(QStringLiteral("document-import")), tr("Import Passkey…"));
    importPasskeyAction->setObjectName(QStringLiteral("actionEntryImportPasskey"));
    importPasskeyAction->setEnabled(editable && !details.recycled);
    connect(importPasskeyAction, &QAction::triggered, this, [this, id] { importPasskeyInteractive(id); });
    if (details.passkey.present) {
        auto* removePasskeyAction =
            menu->addAction(icons()->icon(QStringLiteral("entry-delete")), tr("Remove Passkey…"));
        removePasskeyAction->setObjectName(QStringLiteral("actionEntryRemovePasskey"));
        removePasskeyAction->setEnabled(editable && !details.recycled);
        connect(removePasskeyAction, &QAction::triggered, this, [this, id] { removePasskeyInteractive(id); });
    }
#endif

    if (!details.isTemplateDefinition && !details.recycled) {
        auto* saveTemplateAction = menu->addAction(icons()->icon(QStringLiteral("entry-new")), tr("Save as Type…"));
        saveTemplateAction->setObjectName(QStringLiteral("actionSaveAsTemplate"));
        saveTemplateAction->setEnabled(editable);
        connect(saveTemplateAction, &QAction::triggered, this, [this, id] { saveEntryAsTemplateInteractive(id); });
    }

    if (details.recycled) {
        auto* restoreAction = menu->addAction(icons()->icon(QStringLiteral("entry-restore")), tr("Restore"));
        restoreAction->setEnabled(editable);
        connect(restoreAction, &QAction::triggered, this, [this, id] { restoreEntry(id); });
    }

    const bool permanent = details.recycled || !m_session->recycleBinEnabled();
    auto* deleteAction =
        menu->addAction(icons()->icon(permanent ? QStringLiteral("trash") : QStringLiteral("entry-delete")),
                        permanent ? tr("Delete permanently…") : tr("Move to Recycle Bin"));
    deleteAction->setEnabled(editable);
    connect(deleteAction, &QAction::triggered, this, [this, id] { deleteOrRecycleEntry(id); });

    menu->popup(m_entries->viewport()->mapToGlobal(pos));
}

void ModernWindow::openEditorIconPicker()
{
    if (!m_editor || !m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    IconPickerDialog dlg(
        m_session, m_editor->selectedIconNumber(), m_editor->selectedIconUuid(), m_editor->currentUrl(), this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    const auto accepted = (Sheet::exec(&dlg) == QDialog::Accepted);
    if (!m_session->isUnlocked()) {
        return;
    }
    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }
    if (accepted && m_editor) {
        const int number = dlg.selectedIconNumber();
        const auto uuid = dlg.selectedIconUuid();
        m_editor->setSelectedIcon(number, uuid, resolveIcon(number, uuid, false, IconSize::Large), true);
    }
}

void ModernWindow::showTotpQrDialog(const QUuid& id)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto uri = m_session->totpUri(id);
    if (uri.isEmpty()) {
        return;
    }
    const QrCode qrc(uri);
    if (!qrc.isValid()) {
        statusBar()->showMessage(tr("There was an error creating the QR code."), 4000);
        return;
    }

    QBuffer svgBuffer;
    svgBuffer.open(QIODevice::WriteOnly);
    qrc.writeSvg(&svgBuffer, logicalDpiX());

    delete m_totpQrDialog;
    const auto details = m_session->details(id);

    auto* dlg = new QDialog(this);
    dlg->setObjectName(QStringLiteral("totpQrDialog"));
    dlg->setProperty("modernDialog", true);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("TOTP QR Code"));
    dlg->setMinimumWidth(360);
    dlg->setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
    m_totpQrDialog = dlg;
    Sheet::setFloating(dlg);

    auto* root = new QVBoxLayout(dlg);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    const auto titleField =
        std::find_if(details.fields.cbegin(), details.fields.cend(), [](const VaultSession::Field& f) {
            return !f.custom && f.key == EntryAttributes::TitleKey && f.hasValue;
        });
    const auto titleText = titleField != details.fields.cend() ? titleField->value : tr("One-time password");
    root->addWidget(label(titleText, dlg, QStringLiteral("entryTitle")));

    if (details.totp.valid
        && (details.totp.steam || details.totp.digits != 6 || details.totp.step != 30 || details.totp.algorithm != 0)) {
        root->addWidget(
            wrapLabel(tr("NOTE: These TOTP settings are custom and may not work with other authenticators."),
                      dlg,
                      QStringLiteral("infoText")));
    }

    auto* qrFrame = new QFrame(dlg);
    qrFrame->setObjectName(QStringLiteral("qrFrame"));
    auto* qrLayout = new QVBoxLayout(qrFrame);
    qrLayout->setContentsMargins(16, 16, 16, 16);
    auto* svg = new SquareSvgWidget(qrFrame);
    svg->setObjectName(QStringLiteral("totpQrSvg"));
    const int minSize = std::max(220, static_cast<int>(logicalDpiX() * 2.4));
    svg->setMinimumSize(minSize, minSize);
    svg->load(svgBuffer.data());
    qrLayout->addWidget(svg, 0, Qt::AlignCenter);
    root->addWidget(qrFrame, 0, Qt::AlignCenter);

    auto* uriCard = new QFrame(dlg);
    uriCard->setObjectName(QStringLiteral("fieldCard"));
    auto* uriLayout = new QVBoxLayout(uriCard);
    uriLayout->setContentsMargins(12, 10, 12, 10);
    uriLayout->setSpacing(6);
    uriLayout->addWidget(label(tr("otpauth:// URI"), uriCard, QStringLiteral("fieldLabel")));

    const auto maskedUri = QStringLiteral("••••••••••••");
    auto* uriLabel = wrapLabel(maskedUri, uriCard, QStringLiteral("fieldMono"));
    uriLabel->setObjectName(QStringLiteral("totpQrUriLabel"));
    uriLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    uriLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    uriLayout->addWidget(uriLabel);

    auto* uriActions = new QHBoxLayout;
    uriActions->setSpacing(8);
    auto* revealBtn = new QPushButton(tr("Reveal"), uriCard);
    revealBtn->setObjectName(QStringLiteral("totpQrRevealButton"));
    revealBtn->setProperty("role", QStringLiteral("subtleAction"));
    revealBtn->setCheckable(true);

    auto* copyBtn = new QPushButton(tr("Copy URI"), uriCard);
    copyBtn->setObjectName(QStringLiteral("totpQrCopyUriButton"));
    copyBtn->setProperty("role", QStringLiteral("subtleAction"));

    uriActions->addWidget(revealBtn);
    uriActions->addWidget(copyBtn);
    uriActions->addStretch();
    uriLayout->addLayout(uriActions);
    root->addWidget(uriCard);

    auto* footer = new QHBoxLayout;
    footer->addStretch();
    auto* closeBtn = new QPushButton(tr("Close"), dlg);
    closeBtn->setObjectName(QStringLiteral("totpQrCloseButton"));
    closeBtn->setProperty("role", QStringLiteral("primaryAction"));
    closeBtn->setDefault(true);
    footer->addWidget(closeBtn);
    root->addLayout(footer);

    connect(revealBtn, &QPushButton::toggled, dlg, [uriLabel, revealBtn, uri, maskedUri](bool show) {
        uriLabel->setText(show ? uri : maskedUri);
        revealBtn->setText(show ? tr("Hide") : tr("Reveal"));
    });
    connect(copyBtn, &QPushButton::clicked, dlg, [uri] { clipboard()->setText(uri); });
    connect(closeBtn, &QPushButton::clicked, dlg, &QDialog::accept);
    connect(this, &ModernWindow::vaultLocking, dlg, [dlg, uriLabel] {
        if (uriLabel) {
            uriLabel->clear();
        }
        dlg->reject();
        dlg->close();
    });

    Sheet::show(dlg);
}

void ModernWindow::createGroupInteractive(const QUuid& parentGroupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    const auto preferredParent =
        !parentGroupId.isNull() ? parentGroupId
                                : (m_activeSmartFilter == VaultSession::SmartFilter::None ? m_currentGroupId : QUuid());
    const auto targetParentId = m_session->defaultCreateGroup(preferredParent);
    if (targetParentId.isNull()) {
        return;
    }

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("groupEditDialog"));
    dlg.setWindowTitle(tr("New Folder"));
    dlg.setMinimumWidth(380);
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));

    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    layout->addWidget(label(tr("New Folder"), &dlg, QStringLiteral("entryTitle")));

    auto* form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto* nameEdit = new QLineEdit(&dlg);
    nameEdit->setObjectName(QStringLiteral("groupNameEdit"));
    nameEdit->setPlaceholderText(tr("Folder name"));
    form->addRow(label(tr("Name"), &dlg, QStringLiteral("fieldLabel")), nameEdit);

    int selectedIconNumber = Group::DefaultIconNumber;
    QUuid selectedIconUuid;
    auto* iconRow = new QHBoxLayout;
    iconRow->setSpacing(8);
    auto* iconPreview = new QLabel(&dlg);
    iconPreview->setObjectName(QStringLiteral("groupIconPreview"));
    iconPreview->setFixedSize(28, 28);
    iconPreview->setAlignment(Qt::AlignCenter);
    auto* iconPickButton = new QPushButton(tr("Choose Icon…"), &dlg);
    iconPickButton->setObjectName(QStringLiteral("groupIconPickerButton"));
    iconPickButton->setProperty("role", QStringLiteral("subtleAction"));
    const auto updateIconPreview = [&]() {
        iconPreview->setPixmap(ModernTheme::fitIcon(
            resolveIcon(selectedIconNumber, selectedIconUuid, false, IconSize::Large), 24, devicePixelRatioF()));
    };
    updateIconPreview();
    connect(iconPickButton, &QPushButton::clicked, &dlg, [&] {
        IconPickerDialog picker(m_session, selectedIconNumber, selectedIconUuid, {}, &dlg);
        connect(this, &ModernWindow::vaultLocking, &picker, &QDialog::reject);
        if (Sheet::exec(&picker) == QDialog::Accepted && m_session->isUnlocked()) {
            selectedIconNumber = picker.selectedIconNumber();
            selectedIconUuid = picker.selectedIconUuid();
            updateIconPreview();
        }
        if (m_session->isUnlocked() && picker.customIconsModified()) {
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            updateSaveAction();
        }
    });
    iconRow->addWidget(iconPreview);
    iconRow->addWidget(iconPickButton);
    iconRow->addStretch();
    form->addRow(label(tr("Icon"), &dlg, QStringLiteral("fieldLabel")), iconRow);

    auto* notesEdit = new GrowingTextEdit(&dlg);
    notesEdit->setObjectName(QStringLiteral("groupNotesEdit"));
    form->addRow(label(tr("Notes"), &dlg, QStringLiteral("fieldLabel")), notesEdit);
    layout->addLayout(form);

    auto* errorLabel = label({}, &dlg, QStringLiteral("infoText"));
    errorLabel->setObjectName(QStringLiteral("groupDialogError"));
    errorLabel->setVisible(false);
    layout->addWidget(errorLabel);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancelBtn = new QPushButton(tr("Cancel"), &dlg);
    cancelBtn->setObjectName(QStringLiteral("groupCancelButton"));
    cancelBtn->setProperty("role", QStringLiteral("subtleAction"));
    auto* okBtn = new QPushButton(tr("Create"), &dlg);
    okBtn->setObjectName(QStringLiteral("groupSaveButton"));
    okBtn->setProperty("role", QStringLiteral("primaryAction"));
    okBtn->setDefault(true);
    buttons->addWidget(cancelBtn);
    buttons->addWidget(okBtn);
    layout->addLayout(buttons);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, &dlg, [&] {
        if (nameEdit->text().trimmed().isEmpty()) {
            errorLabel->setText(tr("Folder name cannot be empty."));
            errorLabel->setVisible(true);
            nameEdit->setFocus();
            return;
        }
        dlg.accept();
    });

    nameEdit->setFocus();
    if (Sheet::exec(&dlg) != QDialog::Accepted || !m_session->isUnlocked()) {
        return;
    }

    VaultSession::GroupEdit edit;
    edit.name = nameEdit->text();
    edit.notes = notesEdit->toPlainText();
    if (!selectedIconUuid.isNull()) {
        edit.iconUuid = selectedIconUuid;
    } else {
        edit.iconNumber = selectedIconNumber;
    }

    QString error;
    const auto createdId = m_session->createGroup(targetParentId, edit, &error);
    if (createdId.isNull()) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(createdId);
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::editGroupInteractive(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }

    const auto group = m_session->groupDetails(groupId);
    if (group.id.isNull() || group.isRecycleBin) {
        return;
    }

    QScopedPointer<Group> keeShareTempGroup;
    auto* rawGroup = m_session->legacyGroup(groupId);
    if (rawGroup) {
        keeShareTempGroup.reset(rawGroup->clone(Entry::CloneNoFlags, Group::CloneNoFlags));
    }

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("groupEditDialog"));
    dlg.setWindowTitle(tr("Edit Folder"));
    dlg.setMinimumWidth(460);
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));

    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    layout->addWidget(label(tr("Edit Folder"), &dlg, QStringLiteral("entryTitle")));

    auto* tabs = new QTabWidget(&dlg);
    tabs->setObjectName(QStringLiteral("groupEditTabs"));
    layout->addWidget(tabs, 1);

    const auto populateTriStateCombo = [](QComboBox* combo, bool parentResolved) {
        const QString inheritChoice = parentResolved ? tr("Enable") : tr("Disable");
        combo->addItem(tr("Inherit from parent folder (%1)").arg(inheritChoice));
        combo->addItem(tr("Enable"));
        combo->addItem(tr("Disable"));
    };

    // Tab 1: General (Name, Icon, Notes, Expiry, Search, Auto-Type overrides)
    auto* generalTab = new QWidget(tabs);
    auto* generalForm = new QFormLayout(generalTab);
    generalForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    generalForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    generalForm->setSpacing(8);

    auto* nameEdit = new QLineEdit(group.name, generalTab);
    nameEdit->setObjectName(QStringLiteral("groupNameEdit"));
    generalForm->addRow(label(tr("Name"), generalTab, QStringLiteral("fieldLabel")), nameEdit);

    bool iconModified = false;
    int selectedIconNumber = group.iconNumber;
    QUuid selectedIconUuid = group.iconUuid;
    auto* iconRow = new QHBoxLayout;
    iconRow->setSpacing(8);
    auto* iconPreview = new QLabel(generalTab);
    iconPreview->setObjectName(QStringLiteral("groupIconPreview"));
    iconPreview->setFixedSize(28, 28);
    iconPreview->setAlignment(Qt::AlignCenter);
    auto* iconPickButton = new QPushButton(tr("Choose Icon…"), generalTab);
    iconPickButton->setObjectName(QStringLiteral("groupIconPickerButton"));
    iconPickButton->setProperty("role", QStringLiteral("subtleAction"));
    const auto updateIconPreview = [&]() {
        iconPreview->setPixmap(ModernTheme::fitIcon(
            resolveIcon(selectedIconNumber, selectedIconUuid, false, IconSize::Large), 24, devicePixelRatioF()));
    };
    updateIconPreview();
    connect(iconPickButton, &QPushButton::clicked, &dlg, [&] {
        IconPickerDialog picker(m_session, selectedIconNumber, selectedIconUuid, {}, &dlg);
        connect(this, &ModernWindow::vaultLocking, &picker, &QDialog::reject);
        if (Sheet::exec(&picker) == QDialog::Accepted && m_session->isUnlocked()) {
            selectedIconNumber = picker.selectedIconNumber();
            selectedIconUuid = picker.selectedIconUuid();
            iconModified = true;
            updateIconPreview();
        }
        if (m_session->isUnlocked() && picker.customIconsModified()) {
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            updateSaveAction();
        }
    });
    iconRow->addWidget(iconPreview);
    iconRow->addWidget(iconPickButton);
    iconRow->addStretch();
    generalForm->addRow(label(tr("Icon"), generalTab, QStringLiteral("fieldLabel")), iconRow);

    auto* notesEdit = new GrowingTextEdit(generalTab);
    notesEdit->setPlainText(group.notes);
    notesEdit->setObjectName(QStringLiteral("groupNotesEdit"));
    generalForm->addRow(label(tr("Notes"), generalTab, QStringLiteral("fieldLabel")), notesEdit);

    auto* expireRow = new QHBoxLayout;
    expireRow->setSpacing(8);
    auto* expireCheck = new QCheckBox(tr("Expires"), generalTab);
    expireCheck->setObjectName(QStringLiteral("groupExpireCheck"));
    expireCheck->setChecked(group.expires);
    auto* expiryEdit = new QDateTimeEdit(
        group.expiryTime.isValid() ? group.expiryTime : QDateTime::currentDateTime().addYears(1), generalTab);
    expiryEdit->setObjectName(QStringLiteral("groupExpiryEdit"));
    expiryEdit->setCalendarPopup(true);
    expiryEdit->setEnabled(group.expires);
    connect(expireCheck, &QCheckBox::toggled, expiryEdit, &QWidget::setEnabled);
    expireRow->addWidget(expireCheck);
    expireRow->addWidget(expiryEdit, 1);
    generalForm->addRow(label(tr("Expiry"), generalTab, QStringLiteral("fieldLabel")), expireRow);

    auto* searchCombo = new QComboBox(generalTab);
    searchCombo->setObjectName(QStringLiteral("groupSearchCombo"));
    populateTriStateCombo(searchCombo, group.parentSearchingResolved);
    searchCombo->setCurrentIndex(qBound(0, group.searchingEnabled, 2));
    generalForm->addRow(label(tr("Searching"), generalTab, QStringLiteral("fieldLabel")), searchCombo);

    auto* autoTypeCombo = new QComboBox(generalTab);
    autoTypeCombo->setObjectName(QStringLiteral("groupAutoTypeCombo"));
    populateTriStateCombo(autoTypeCombo, group.parentAutoTypeResolved);
    autoTypeCombo->setCurrentIndex(qBound(0, group.autoTypeEnabled, 2));
    generalForm->addRow(label(tr("Auto-Type"), generalTab, QStringLiteral("fieldLabel")), autoTypeCombo);

    auto* autoTypeSeqCustomCheck = new QCheckBox(tr("Override default Auto-Type sequence"), generalTab);
    autoTypeSeqCustomCheck->setObjectName(QStringLiteral("groupAutoTypeSeqCustomCheck"));
    const bool hasCustomSeq = !group.defaultAutoTypeSequence.isEmpty();
    autoTypeSeqCustomCheck->setChecked(hasCustomSeq);

    auto* autoTypeSeqEdit =
        new QLineEdit(hasCustomSeq ? group.defaultAutoTypeSequence : group.effectiveAutoTypeSequence, generalTab);
    autoTypeSeqEdit->setObjectName(QStringLiteral("groupAutoTypeSeqEdit"));
    autoTypeSeqEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    autoTypeSeqEdit->setEnabled(hasCustomSeq);
    connect(autoTypeSeqCustomCheck, &QCheckBox::toggled, generalTab, [&](bool checked) {
        autoTypeSeqEdit->setEnabled(checked);
        if (!checked) {
            autoTypeSeqEdit->setText(group.parentEffectiveAutoTypeSequence);
        }
    });
    generalForm->addRow(autoTypeSeqCustomCheck);
    generalForm->addRow(autoTypeSeqEdit);

    tabs->addTab(generalTab, icons()->icon(QStringLiteral("document-edit")), tr("General"));

#ifdef KPXC_FEATURE_BROWSER
    // Tab 2: Browser Integration overrides
    auto* browserTab = new QWidget(tabs);
    auto* browserForm = new QFormLayout(browserTab);
    browserForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    browserForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    browserForm->setSpacing(8);

    auto* browserHideCombo = new QComboBox(browserTab);
    browserHideCombo->setObjectName(QStringLiteral("groupBrowserHideCombo"));
    populateTriStateCombo(browserHideCombo, group.parentBrowserHideResolved);
    browserHideCombo->setCurrentIndex(qBound(0, group.browserHideEntries, 2));
    browserForm->addRow(label(tr("Hide entries in browser"), browserTab, QStringLiteral("fieldLabel")),
                        browserHideCombo);

    auto* browserSkipCombo = new QComboBox(browserTab);
    browserSkipCombo->setObjectName(QStringLiteral("groupBrowserSkipAutoSubmitCombo"));
    populateTriStateCombo(browserSkipCombo, group.parentBrowserSkipAutoSubmitResolved);
    browserSkipCombo->setCurrentIndex(qBound(0, group.browserSkipAutoSubmit, 2));
    browserForm->addRow(label(tr("Skip auto-submit for entries"), browserTab, QStringLiteral("fieldLabel")),
                        browserSkipCombo);

    auto* browserOnlyHttpCombo = new QComboBox(browserTab);
    browserOnlyHttpCombo->setObjectName(QStringLiteral("groupBrowserOnlyHttpAuthCombo"));
    populateTriStateCombo(browserOnlyHttpCombo, group.parentBrowserOnlyHttpAuthResolved);
    browserOnlyHttpCombo->setCurrentIndex(qBound(0, group.browserOnlyHttpAuth, 2));
    browserForm->addRow(label(tr("Only return entries for HTTP Auth"), browserTab, QStringLiteral("fieldLabel")),
                        browserOnlyHttpCombo);

    auto* browserNotHttpCombo = new QComboBox(browserTab);
    browserNotHttpCombo->setObjectName(QStringLiteral("groupBrowserNotHttpAuthCombo"));
    populateTriStateCombo(browserNotHttpCombo, group.parentBrowserNotHttpAuthResolved);
    browserNotHttpCombo->setCurrentIndex(qBound(0, group.browserNotHttpAuth, 2));
    browserForm->addRow(label(tr("Exclude entries from HTTP Auth"), browserTab, QStringLiteral("fieldLabel")),
                        browserNotHttpCombo);

    auto* browserOmitWwwCombo = new QComboBox(browserTab);
    browserOmitWwwCombo->setObjectName(QStringLiteral("groupBrowserOmitWwwCombo"));
    populateTriStateCombo(browserOmitWwwCombo, group.parentBrowserOmitWwwResolved);
    browserOmitWwwCombo->setCurrentIndex(qBound(0, group.browserOmitWww, 2));
    browserForm->addRow(label(tr("Omit www. subdomain"), browserTab, QStringLiteral("fieldLabel")),
                        browserOmitWwwCombo);

    auto* browserRestrictKeyCombo = new QComboBox(browserTab);
    browserRestrictKeyCombo->setObjectName(QStringLiteral("groupBrowserRestrictKeyCombo"));
    const QString inheritedKeyText =
        group.parentBrowserRestrictKey.isEmpty() ? tr("Disable") : group.parentBrowserRestrictKey;
    browserRestrictKeyCombo->addItem(tr("Inherit from parent folder (%1)").arg(inheritedKeyText));
    browserRestrictKeyCombo->addItem(tr("Disable"));
    browserRestrictKeyCombo->insertSeparator(2);
    for (const auto& keyName : m_session->browserKeys()) {
        browserRestrictKeyCombo->addItem(keyName);
    }
    if (!group.browserRestrictKey.has_value()) {
        browserRestrictKeyCombo->setCurrentIndex(0);
    } else if (group.browserRestrictKey->isEmpty()) {
        browserRestrictKeyCombo->setCurrentIndex(1);
    } else {
        const int idx = browserRestrictKeyCombo->findText(*group.browserRestrictKey);
        browserRestrictKeyCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    browserForm->addRow(label(tr("Restrict access to browser key"), browserTab, QStringLiteral("fieldLabel")),
                        browserRestrictKeyCombo);

    tabs->addTab(browserTab, icons()->icon(QStringLiteral("internet-web-browser")), tr("Browser"));
#endif

    // Tab 3: KeeShare setup widget
    if (keeShareTempGroup) {
        auto* keeShareWidget = new EditGroupWidgetKeeShare(tabs);
        keeShareWidget->setObjectName(QStringLiteral("groupEditKeeShareWidget"));
        keeShareWidget->setGroup(keeShareTempGroup.data(), m_session->legacyDatabase());
        tabs->addTab(
            keeShareWidget, icons()->icon(QStringLiteral("preferences-system-network-sharing")), tr("KeeShare"));
    }

    auto* errorLabel = label({}, &dlg, QStringLiteral("infoText"));
    errorLabel->setObjectName(QStringLiteral("groupDialogError"));
    errorLabel->setVisible(false);
    layout->addWidget(errorLabel);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancelBtn = new QPushButton(tr("Cancel"), &dlg);
    cancelBtn->setObjectName(QStringLiteral("groupCancelButton"));
    cancelBtn->setProperty("role", QStringLiteral("subtleAction"));
    auto* okBtn = new QPushButton(tr("Save"), &dlg);
    okBtn->setObjectName(QStringLiteral("groupSaveButton"));
    okBtn->setProperty("role", QStringLiteral("primaryAction"));
    okBtn->setDefault(true);
    buttons->addWidget(cancelBtn);
    buttons->addWidget(okBtn);
    layout->addLayout(buttons);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, &dlg, [&] {
        if (nameEdit->text().trimmed().isEmpty()) {
            tabs->setCurrentIndex(0);
            errorLabel->setText(tr("Folder name cannot be empty."));
            errorLabel->setVisible(true);
            nameEdit->setFocus();
            return;
        }
        if (autoTypeSeqCustomCheck->isChecked() && !autoTypeSeqEdit->text().isEmpty()) {
            Entry tempEntry;
            const Entry* validationEntry =
                (rawGroup && !rawGroup->entries().isEmpty()) ? rawGroup->entries().first() : &tempEntry;
            QString syntaxError;
            if (!AutoType::verifyAutoTypeSyntax(autoTypeSeqEdit->text(), validationEntry, syntaxError)) {
                tabs->setCurrentIndex(0);
                errorLabel->setText(tr("Invalid Auto-Type sequence: %1").arg(syntaxError));
                errorLabel->setVisible(true);
                autoTypeSeqEdit->setFocus();
                return;
            }
        }
        dlg.accept();
    });

    nameEdit->setFocus();
    nameEdit->selectAll();
    if (Sheet::exec(&dlg) != QDialog::Accepted || !m_session->isUnlocked()) {
        return;
    }

    VaultSession::GroupEdit edit;
    edit.name = nameEdit->text();
    edit.notes = notesEdit->toPlainText();
    if (iconModified) {
        if (!selectedIconUuid.isNull()) {
            edit.iconUuid = selectedIconUuid;
        } else {
            edit.iconNumber = selectedIconNumber;
        }
    }
    edit.expires = expireCheck->isChecked();
    edit.expiryTime = expiryEdit->dateTime();
    edit.searchingEnabled = searchCombo->currentIndex();
    edit.autoTypeEnabled = autoTypeCombo->currentIndex();
    edit.defaultAutoTypeSequence = autoTypeSeqCustomCheck->isChecked() ? autoTypeSeqEdit->text() : QString();

#ifdef KPXC_FEATURE_BROWSER
    edit.browserHideEntries = browserHideCombo->currentIndex();
    edit.browserSkipAutoSubmit = browserSkipCombo->currentIndex();
    edit.browserOnlyHttpAuth = browserOnlyHttpCombo->currentIndex();
    edit.browserNotHttpAuth = browserNotHttpCombo->currentIndex();
    edit.browserOmitWww = browserOmitWwwCombo->currentIndex();
    edit.updateBrowserRestrictKey = true;
    const int restrictIdx = browserRestrictKeyCombo->currentIndex();
    if (restrictIdx <= 0) {
        edit.browserRestrictKey = std::nullopt;
    } else if (restrictIdx == 1) {
        edit.browserRestrictKey = QString();
    } else {
        edit.browserRestrictKey = browserRestrictKeyCombo->currentText();
    }
#endif

    QString error;
    if (!m_session->updateGroup(groupId, edit, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }

    if (keeShareTempGroup && rawGroup) {
        bool keeShareChanged = false;
        auto* targetCustom = rawGroup->customData();
        const auto* sourceCustom = keeShareTempGroup->customData();
        for (const auto& key : targetCustom->keys()) {
            if (key.startsWith(QStringLiteral("KeeShare")) && !sourceCustom->contains(key)) {
                targetCustom->remove(key);
                keeShareChanged = true;
            }
        }
        for (const auto& key : sourceCustom->keys()) {
            if (key.startsWith(QStringLiteral("KeeShare"))
                && (!targetCustom->contains(key) || targetCustom->value(key) != sourceCustom->value(key))) {
                targetCustom->set(key, sourceCustom->value(key));
                keeShareChanged = true;
            }
        }
        if (keeShareChanged) {
            if (auto db = m_session->legacyDatabase()) {
                db->markAsModified();
            }
        }
    }

    refreshGroups();
    updateEntries(m_currentEntryId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::cloneGroupInteractive(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    const auto clonedId = m_session->cloneGroup(groupId, &error);
    if (clonedId.isNull()) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(clonedId);
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::sortSubgroupsInteractive(const QUuid& groupId, bool reverse)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    if (!m_session->sortSubgroups(groupId, reverse, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(groupId);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

#ifdef KPXC_FEATURE_NETWORK
void ModernWindow::downloadGroupFavicons(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    const auto* rawGroup = m_session->legacyGroup(groupId);
    if (!rawGroup || rawGroup->entries().isEmpty()) {
        return;
    }
    const bool started = ClassicBridge::downloadFaviconsForEntries(
        this,
        m_session->legacyDatabase(),
        rawGroup->entries(),
        [this] {
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            m_session->invalidateSnapshot();
            refreshGroups();
            updateEntries();
            updateDetail();
            updateSaveAction();
            if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
                scheduleAutoSave();
            }
        },
        false);
    if (!started) {
        statusBar()->showMessage(tr("No entry in this folder has a website address."), 4000);
    }
}
#endif

void ModernWindow::moveGroupInteractive(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }

    const auto group = m_session->groupDetails(groupId);
    if (!group.canDelete || group.isRecycled) {
        return;
    }

    QSet<QUuid> excluded{groupId};
    const auto allGroups = m_session->groups();
    for (const auto& candidate : allGroups) {
        if (excluded.contains(candidate.parent)) {
            excluded.insert(candidate.id);
        }
    }

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("groupMoveDialog"));
    dlg.setWindowTitle(tr("Move Folder"));
    dlg.setMinimumWidth(360);
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));

    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    layout->addWidget(label(tr("Move \"%1\"").arg(group.name), &dlg, QStringLiteral("entryTitle")));

    auto* form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto* targetCombo = new QComboBox(&dlg);
    targetCombo->setObjectName(QStringLiteral("groupMoveCombo"));
    QHash<QUuid, QString> pathById;
    for (const auto& candidate : allGroups) {
        if (candidate.isRecycleBin || candidate.isRecycled) {
            continue;
        }
        const auto parentPath = pathById.value(candidate.parent);
        const auto fullPath =
            parentPath.isEmpty() ? candidate.name : QStringLiteral("%1 / %2").arg(parentPath, candidate.name);
        pathById.insert(candidate.id, fullPath);
        if (!excluded.contains(candidate.id)) {
            targetCombo->addItem(fullPath, candidate.id);
        }
    }
    if (const int idx = targetCombo->findData(group.parent); idx >= 0) {
        targetCombo->setCurrentIndex(idx);
    }
    form->addRow(label(tr("Destination parent"), &dlg, QStringLiteral("fieldLabel")), targetCombo);
    layout->addLayout(form);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancelBtn = new QPushButton(tr("Cancel"), &dlg);
    cancelBtn->setObjectName(QStringLiteral("groupMoveCancel"));
    cancelBtn->setProperty("role", QStringLiteral("subtleAction"));
    auto* moveBtn = new QPushButton(tr("Move"), &dlg);
    moveBtn->setObjectName(QStringLiteral("groupMoveConfirm"));
    moveBtn->setProperty("role", QStringLiteral("primaryAction"));
    moveBtn->setEnabled(targetCombo->count() > 0);
    moveBtn->setDefault(true);
    buttons->addWidget(cancelBtn);
    buttons->addWidget(moveBtn);
    layout->addLayout(buttons);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(moveBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    if (Sheet::exec(&dlg) != QDialog::Accepted || !m_session->isUnlocked() || targetCombo->count() == 0) {
        return;
    }

    QString error;
    if (!m_session->moveGroup(groupId, targetCombo->currentData().toUuid(), &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(groupId);
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::restoreGroup(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    QString error;
    if (!m_session->restoreGroup(groupId, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(groupId);
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::deleteOrRecycleGroup(const QUuid& groupId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_confirming || groupId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    const auto group = m_session->groupDetails(groupId);
    if (!group.canDelete) {
        return;
    }

    const bool permanent = group.isRecycled || !m_session->recycleBinEnabled();
    QString error;
    if (!permanent) {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice =
            MessageBoxes::question(this,
                                   tr("Move Folder to Recycle Bin"),
                                   tr("Move \"%1\" and all its contents to the Recycle Bin?").arg(group.name),
                                   QMessageBox::Yes | QMessageBox::Cancel,
                                   QMessageBox::Cancel);
        if (choice != QMessageBox::Yes || !m_session->isUnlocked()) {
            return;
        }
        if (m_activeSmartFilter == VaultSession::SmartFilter::None && m_currentGroupId == groupId) {
            m_currentGroupId = group.parent;
        }
        if (!m_session->recycleGroup(groupId, &error)) {
            statusBar()->showMessage(error, 5000);
            return;
        }
    } else {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice = MessageBoxes::question(
            this,
            tr("Delete Folder Permanently"),
            tr("Permanently delete \"%1\" and all its entries? This cannot be undone.").arg(group.name),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel,
            QMessageBox::Warning);
        if (choice != QMessageBox::Yes || !m_session->isUnlocked()) {
            return;
        }
        if (m_activeSmartFilter == VaultSession::SmartFilter::None && m_currentGroupId == groupId) {
            m_currentGroupId = group.parent;
        }
        if (!m_session->deleteGroupPermanently(groupId, &error)) {
            statusBar()->showMessage(error, 5000);
            return;
        }
    }

    refreshGroups();
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::emptyRecycleBin()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_confirming
        || !confirmDiscardDraft()) {
        return;
    }
    {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice =
            MessageBoxes::warning(this,
                                  tr("Empty Recycle Bin"),
                                  tr("Permanently delete everything in the Recycle Bin? This cannot be undone."),
                                  QMessageBox::Yes | QMessageBox::Cancel,
                                  QMessageBox::Cancel);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }
    QString error;
    if (!m_session->emptyRecycleBin(&error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::showGroupContextMenu(const QPoint& pos)
{
    auto* item = m_groups->itemAt(pos);
    if (!item || !m_session->isUnlocked() || m_session->isBusy()) {
        return;
    }
    const auto kind = static_cast<ModernTheme::SidebarKind>(item->data(0, ModernTheme::KindRole).toInt());
    const auto editable = m_session->canEdit();
    const auto globalPos = m_groups->viewport()->mapToGlobal(pos);

    if (kind == ModernTheme::SidebarKind::Tag) {
        showTagContextMenu(item->data(0, ModernTheme::TagNameRole).toString(), globalPos);
        return;
    }
    if (item->data(0, ModernTheme::SectionRole).toString() == TagsSection) {
        showTagContextMenu({}, globalPos);
        return;
    }
    if (item->data(0, ModernTheme::SectionRole).toString() == FoldersSection) {
        auto* menu = new QMenu(m_groups);
        menu->setObjectName(QStringLiteral("foldersContextMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto* newAction = menu->addAction(icons()->icon(QStringLiteral("group-new")), tr("New Folder…"));
        newAction->setObjectName(QStringLiteral("actionNewFolder"));
        newAction->setEnabled(editable);
        connect(newAction, &QAction::triggered, this, [this] { createGroupInteractive(); });
        menu->popup(globalPos);
        return;
    }
    if (item->data(0, ModernTheme::SectionRole).toString() == TypesSection
        || item->data(0, ModernTheme::SectionItemRole).toString() == TypesSection) {
        showTypeContextMenu(item->data(0, ModernTheme::TemplateIdRole).toString(), globalPos);
        return;
    }
    if (kind == ModernTheme::SidebarKind::SectionHeader) {
        return;
    }

    if (kind == ModernTheme::SidebarKind::SmartFilter) {
        const auto smart = static_cast<VaultSession::SmartFilter>(item->data(0, ModernTheme::SmartFilterRole).toInt());
        if (smart != VaultSession::SmartFilter::RecycleBin) {
            return;
        }
        bool hasBinItems = m_session->summary().recycledEntries > 0;
        if (!hasBinItems) {
            for (const auto& group : m_session->groups()) {
                if (group.isRecycled) {
                    hasBinItems = true;
                    break;
                }
            }
        }
        auto* menu = new QMenu(m_groups);
        menu->setObjectName(QStringLiteral("groupContextMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto* emptyAction = menu->addAction(icons()->icon(QStringLiteral("trash")), tr("Empty Recycle Bin…"));
        emptyAction->setObjectName(QStringLiteral("actionEmptyRecycleBin"));
        emptyAction->setEnabled(editable && m_session->recycleBinEnabled() && hasBinItems);
        connect(emptyAction, &QAction::triggered, this, &ModernWindow::emptyRecycleBin);
        menu->popup(m_groups->viewport()->mapToGlobal(pos));
        return;
    }

    if (kind != ModernTheme::SidebarKind::Group) {
        return;
    }
    const auto groupId = item->data(0, Qt::UserRole).toUuid();
    const auto group = m_session->groupDetails(groupId);
    if (group.id.isNull()) {
        return;
    }

    auto* menu = new QMenu(m_groups);
    menu->setObjectName(QStringLiteral("groupContextMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (group.isRecycled) {
        auto* restoreAction = menu->addAction(icons()->icon(QStringLiteral("entry-restore")), tr("Restore Folder"));
        restoreAction->setObjectName(QStringLiteral("actionRestoreGroup"));
        restoreAction->setEnabled(editable);
        connect(restoreAction, &QAction::triggered, this, [this, groupId] { restoreGroup(groupId); });

        auto* deleteAction = menu->addAction(icons()->icon(QStringLiteral("trash")), tr("Delete Permanently…"));
        deleteAction->setObjectName(QStringLiteral("actionDeleteGroup"));
        deleteAction->setEnabled(editable);
        connect(deleteAction, &QAction::triggered, this, [this, groupId] { deleteOrRecycleGroup(groupId); });
    } else {
        if (group.isTemplatesGroup) {
            auto* newTemplateAction = menu->addAction(icons()->icon(QStringLiteral("entry-new")), tr("New Type…"));
            newTemplateAction->setObjectName(QStringLiteral("actionGroupNewTemplate"));
            newTemplateAction->setEnabled(editable);
            connect(newTemplateAction, &QAction::triggered, this, [this] { createTemplateInteractive(); });

            auto* manageTemplatesAction =
                menu->addAction(icons()->icon(QStringLiteral("entry-edit")), tr("Manage Types…"));
            manageTemplatesAction->setObjectName(QStringLiteral("actionGroupManageTemplates"));
            manageTemplatesAction->setEnabled(editable);
            connect(manageTemplatesAction, &QAction::triggered, this, &ModernWindow::openTemplateManager);

            menu->addSeparator();
        }

        auto* newSubAction = menu->addAction(icons()->icon(QStringLiteral("ui-folder")), tr("New Folder Inside…"));
        newSubAction->setObjectName(QStringLiteral("actionNewSubgroup"));
        newSubAction->setEnabled(editable);
        connect(newSubAction, &QAction::triggered, this, [this, groupId] { createGroupInteractive(groupId); });

        auto* editAction = menu->addAction(icons()->icon(QStringLiteral("entry-edit")), tr("Edit Folder…"));
        editAction->setObjectName(QStringLiteral("actionEditGroup"));
        editAction->setEnabled(editable);
        connect(editAction, &QAction::triggered, this, [this, groupId] { editGroupInteractive(groupId); });

        const auto* rawGroup = m_session->legacyGroup(groupId);
        if (group.canDelete) {
            auto* cloneAction = menu->addAction(icons()->icon(QStringLiteral("entry-clone")), tr("Clone Folder"));
            cloneAction->setObjectName(QStringLiteral("actionCloneGroup"));
            cloneAction->setEnabled(editable);
            connect(cloneAction, &QAction::triggered, this, [this, groupId] { cloneGroupInteractive(groupId); });

            auto* moveAction = menu->addAction(icons()->icon(QStringLiteral("ui-folder")), tr("Move Folder…"));
            moveAction->setObjectName(QStringLiteral("actionMoveGroup"));
            moveAction->setEnabled(editable);
            connect(moveAction, &QAction::triggered, this, [this, groupId] { moveGroupInteractive(groupId); });
        }

        const bool hasSubgroups = rawGroup && !rawGroup->children().isEmpty();
        menu->addSeparator();
        auto* sortAscAction = menu->addAction(tr("Sort Subfolders (A–Z)"));
        sortAscAction->setObjectName(QStringLiteral("actionSortSubgroupsAsc"));
        sortAscAction->setEnabled(editable && hasSubgroups);
        connect(
            sortAscAction, &QAction::triggered, this, [this, groupId] { sortSubgroupsInteractive(groupId, false); });

        auto* sortDescAction = menu->addAction(tr("Sort Subfolders (Z–A)"));
        sortDescAction->setObjectName(QStringLiteral("actionSortSubgroupsDesc"));
        sortDescAction->setEnabled(editable && hasSubgroups);
        connect(
            sortDescAction, &QAction::triggered, this, [this, groupId] { sortSubgroupsInteractive(groupId, true); });

#ifdef KPXC_FEATURE_NETWORK
        if (rawGroup && !rawGroup->entries().isEmpty()) {
            auto* faviconsAction =
                menu->addAction(icons()->icon(QStringLiteral("favicon-download")), tr("Download Website Icons…"));
            faviconsAction->setObjectName(QStringLiteral("actionGroupDownloadFavicons"));
            faviconsAction->setEnabled(editable);
            connect(faviconsAction, &QAction::triggered, this, [this, groupId] { downloadGroupFavicons(groupId); });
        }
#endif

        if (group.canDelete) {
            menu->addSeparator();
            const bool permanent = !m_session->recycleBinEnabled();
            auto* deleteAction =
                menu->addAction(icons()->icon(permanent ? QStringLiteral("trash") : QStringLiteral("entry-delete")),
                                permanent ? tr("Delete Permanently…") : tr("Move to Recycle Bin"));
            deleteAction->setObjectName(QStringLiteral("actionDeleteGroup"));
            deleteAction->setEnabled(editable);
            connect(deleteAction, &QAction::triggered, this, [this, groupId] { deleteOrRecycleGroup(groupId); });
        }
    }
    menu->popup(m_groups->viewport()->mapToGlobal(pos));
}

void ModernWindow::createTemplateInteractive(QWidget* dialogParent)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    VaultSession::TemplateDefinitionEdit initial;
    initial.iconNumber = 0;
    TemplateEditorDialog dlg(m_session,
                             initial,
                             tr("New Type"),
                             tr("A type decides which fields its entries have"),
                             tr("Create Type"),
                             dialogParent ? dialogParent : this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    const int rc = Sheet::exec(&dlg);
    if (!m_session->isUnlocked()) {
        return;
    }
    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }
    if (rc != QDialog::Accepted) {
        return;
    }

    QString error;
    const auto createdId = m_session->createTemplate(dlg.templateEdit(), &error);
    if (createdId.isNull()) {
        MessageBox::warning(this, tr("Unable to Create Type"), error.toHtmlEscaped());
        return;
    }

    rebuildNewTemplateMenu();
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateDetail();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
    statusBar()->showMessage(tr("Created type \"%1\".").arg(dlg.templateEdit().name), 4000);
}

void ModernWindow::editTemplateInteractive(const QString& templateId, QWidget* dialogParent)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    const auto initial = m_session->templateDetails(templateId);
    if (!initial) {
        return;
    }

    std::optional<VaultSession::TemplateInfo> matched;
    for (const auto& tmpl : m_session->templates()) {
        if (tmpl.id == templateId || (!tmpl.entryUuid.isNull() && tmpl.entryUuid == QUuid(templateId))) {
            matched = tmpl;
            break;
        }
    }
    if (!matched) {
        return;
    }

    const QString heading =
        !matched->standardId.isEmpty() ? tr("Customize %1").arg(matched->name) : tr("Edit %1").arg(matched->name);
    const QString subtitle = !matched->standardId.isEmpty() ? tr("Changes this standard type in this vault")
                                                            : tr("Changes the fields of all entries of this type");
    TemplateEditorDialog dlg(
        m_session, *initial, heading, subtitle, tr("Save Type"), dialogParent ? dialogParent : this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    const int rc = Sheet::exec(&dlg);
    if (!m_session->isUnlocked()) {
        return;
    }
    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }
    if (rc != QDialog::Accepted) {
        return;
    }

    storeType(*matched, dlg.templateEdit());
}

void ModernWindow::storeType(const VaultSession::TemplateInfo& type, const VaultSession::TemplateDefinitionEdit& edit)
{
    QString error;
    QUuid targetUuid = type.entryUuid;
    if (type.builtIn || targetUuid.isNull()) {
        targetUuid = m_session->materializeBuiltInTemplate(type.id, &error);
        if (targetUuid.isNull()) {
            MessageBox::warning(this, tr("Unable to Customize Type"), error.toHtmlEscaped());
            return;
        }
    }

    if (!m_session->updateTemplate(targetUuid, edit, &error)) {
        MessageBox::warning(this, tr("Unable to Update Type"), error.toHtmlEscaped());
        return;
    }
    refreshAfterSidebarEdit();
    statusBar()->showMessage(tr("Updated type \"%1\".").arg(edit.name), 4000);
}

void ModernWindow::refreshAfterSidebarEdit()
{
    rebuildNewTemplateMenu();
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateDetail();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::showTypeContextMenu(const QString& typeId, const QPoint& globalPos)
{
    const bool editable = m_session->canEdit();
    auto* menu = new QMenu(m_groups);
    menu->setObjectName(QStringLiteral("typeContextMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto add = [&](const QString& icon, const QString& text, const QString& name) {
        auto* action = menu->addAction(icons()->icon(icon), text);
        action->setObjectName(name);
        action->setEnabled(editable);
        return action;
    };

    const auto types = m_session->templates();
    const auto found =
        std::find_if(types.cbegin(), types.cend(), [&typeId](const auto& type) { return type.id == typeId; });
    if (!typeId.isEmpty() && found != types.cend()) {
        const auto type = *found;
        auto* newEntry =
            add(QStringLiteral("entry-new"), tr("New Entry of This Type"), QStringLiteral("actionTypeNewEntry"));
        connect(newEntry, &QAction::triggered, this, [this, typeId] { startNewEntryWithTemplate(typeId); });
        menu->addSeparator();
        auto* edit = add(QStringLiteral("entry-edit"), tr("Edit Type…"), QStringLiteral("actionEditType"));
        connect(edit, &QAction::triggered, this, [this, typeId] { editTemplateInteractive(typeId); });
        auto* icon = add(QStringLiteral("ui-image"), tr("Change Icon…"), QStringLiteral("actionTypeIcon"));
        connect(icon, &QAction::triggered, this, [this, type] { changeTypeIcon(type); });
        if (!type.builtIn && !type.entryUuid.isNull()) {
            if (type.standardId.isEmpty()) {
                auto* remove = add(QStringLiteral("trash"), tr("Delete Type…"), QStringLiteral("actionDeleteType"));
                connect(remove, &QAction::triggered, this, [this, type] { deleteType(type); });
            } else {
                auto* reset = add(QStringLiteral("view-history"), tr("Reset Type…"), QStringLiteral("actionResetType"));
                connect(reset, &QAction::triggered, this, [this, type] {
                    if (confirmDiscardDraft() && TemplateManagerDialog::resetType(m_session, type, this)) {
                        refreshAfterSidebarEdit();
                    }
                });
            }
        }
        menu->addSeparator();
    }
    auto* create = add(QStringLiteral("ui-template"), tr("New Type…"), QStringLiteral("actionNewType"));
    connect(create, &QAction::triggered, this, [this] { createTemplateInteractive(); });
    auto* manage = add(QStringLiteral("configure"), tr("Manage Types…"), QStringLiteral("actionManageTypes"));
    connect(manage, &QAction::triggered, this, &ModernWindow::openTemplateManager);
    menu->popup(globalPos);
}

void ModernWindow::changeTypeIcon(const VaultSession::TemplateInfo& type)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }
    auto edit = m_session->templateDetails(type.id);
    if (!edit) {
        return;
    }
    if (const auto icon = pickIcon({type.iconNumber, type.iconUuid})) {
        edit->iconNumber = icon->number;
        edit->iconUuid = icon->uuid;
        storeType(type, *edit);
    }
}

void ModernWindow::deleteType(const VaultSession::TemplateInfo& type)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()
        || MessageBox::question(this,
                                tr("Delete Type"),
                                tr("Delete the type \"%1\"?\nEntries of this type keep all their values.")
                                    .arg(type.name.toHtmlEscaped()),
                                MessageBox::Yes | MessageBox::No,
                                MessageBox::No)
               != MessageBox::Yes) {
        return;
    }
    QString error;
    const bool done =
        m_session->recycleBinEnabled()
            ? m_session->recycleEntry(type.entryUuid, &error)
            : m_session->deleteEntryPermanently(type.entryUuid, VaultSession::ReferenceHandling::Keep, &error);
    if (!done) {
        MessageBox::warning(this, tr("Unable to Delete Type"), error.toHtmlEscaped());
        return;
    }
    refreshAfterSidebarEdit();
}

std::optional<ModernWindow::IconChoice> ModernWindow::pickIcon(const IconChoice& current)
{
    IconPickerDialog dlg(m_session, current.number, current.uuid, {}, this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    const bool accepted = Sheet::exec(&dlg) == QDialog::Accepted;
    if (!m_session->isUnlocked()) {
        return std::nullopt;
    }
    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }
    if (!accepted) {
        return std::nullopt;
    }
    return IconChoice{dlg.selectedIconNumber(), dlg.selectedIconUuid()};
}

// A tag is only a word on its entries, so its icon is kept in the custom data of the vault, where other programs leave
// it alone. It is the number of a standard icon or the ID of one that belongs to the vault.
std::optional<ModernWindow::IconChoice> ModernWindow::tagIcon(const QString& tag) const
{
    const auto db = m_session->legacyDatabase();
    const auto value = db ? db->metadata()->customData()->value(TagIconPrefix + tag) : QString();
    if (value.isEmpty()) {
        return std::nullopt;
    }
    const auto uuid = QUuid::fromString(value);
    if (!uuid.isNull()) {
        // The icon may have been removed from the vault
        return db->metadata()->hasCustomIcon(uuid) ? std::optional(IconChoice{0, uuid}) : std::nullopt;
    }
    bool ok = false;
    const int number = value.toInt(&ok);
    return ok && number >= 0 && number < databaseIcons()->count() ? std::optional(IconChoice{number, {}})
                                                                  : std::nullopt;
}

void ModernWindow::storeTagIcon(const QString& tag, const std::optional<IconChoice>& icon)
{
    const auto db = m_session->legacyDatabase();
    if (!db || !m_session->canEdit() || m_session->isBusy()) {
        return;
    }
    auto* data = db->metadata()->customData();
    if (icon) {
        data->set(TagIconPrefix + tag, icon->uuid.isNull() ? QString::number(icon->number) : icon->uuid.toString());
    } else if (data->contains(TagIconPrefix + tag)) {
        data->remove(TagIconPrefix + tag);
    } else {
        return;
    }
    db->markAsModified();
}

void ModernWindow::showTagContextMenu(const QString& tag, const QPoint& globalPos)
{
    auto* menu = new QMenu(m_groups);
    menu->setObjectName(QStringLiteral("tagContextMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto add = [&](const QString& icon, const QString& text, const QString& name) {
        auto* action = menu->addAction(icons()->icon(icon), text);
        action->setObjectName(name);
        action->setEnabled(m_session->canEdit());
        return action;
    };
    if (!tag.isEmpty()) {
        auto* rename = add(QStringLiteral("ui-rename"), tr("Rename Tag…"), QStringLiteral("actionRenameTag"));
        connect(rename, &QAction::triggered, this, [this, tag] { renameTag(tag); });
        auto* icon = add(QStringLiteral("ui-image"), tr("Change Icon…"), QStringLiteral("actionTagIcon"));
        connect(icon, &QAction::triggered, this, [this, tag] { changeTagIcon(tag); });
        if (tagIcon(tag)) {
            auto* reset = add(QStringLiteral("tag"), tr("Use the Standard Icon"), QStringLiteral("actionResetTagIcon"));
            connect(reset, &QAction::triggered, this, [this, tag] { resetTagIcon(tag); });
        }
        auto* remove = add(QStringLiteral("trash"), tr("Delete Tag…"), QStringLiteral("actionDeleteTag"));
        connect(remove, &QAction::triggered, this, [this, tag] { deleteTag(tag); });
        menu->addSeparator();
    }
    auto* create = add(QStringLiteral("entry-new"), tr("New Tag…"), QStringLiteral("actionNewTag"));
    connect(create, &QAction::triggered, this, [this] { createTag(); });
    auto* manage = add(QStringLiteral("configure"), tr("Manage Tags…"), QStringLiteral("actionManageTags"));
    connect(manage, &QAction::triggered, this, &ModernWindow::openTagManager);
    menu->popup(globalPos);
}

QList<QUuid> ModernWindow::entriesWithTag(const QString& tag) const
{
    QList<QUuid> ids;
    if (const auto db = m_session->legacyDatabase()) {
        for (const auto* entry : db->rootGroup()->entriesRecursive(false)) {
            if (!entry->isRecycled() && entry->tagList().contains(tag)) {
                ids.append(entry->uuid());
            }
        }
    }
    return ids;
}

QStringList ModernWindow::ownTags() const
{
    const auto db = m_session->legacyDatabase();
    return db ? db->metadata()->customData()->value(OwnTagsKey).split(QLatin1Char('\n'), Qt::SkipEmptyParts)
              : QStringList();
}

void ModernWindow::storeOwnTags(QStringList tags)
{
    const auto db = m_session->legacyDatabase();
    if (!db || !m_session->canEdit() || m_session->isBusy()) {
        return;
    }
    tags.removeDuplicates();
    if (tags == ownTags()) {
        return;
    }
    auto* data = db->metadata()->customData();
    if (tags.isEmpty()) {
        data->remove(OwnTagsKey);
    } else {
        data->set(OwnTagsKey, tags.join(QLatin1Char('\n')));
    }
    db->markAsModified();
}

QList<VaultSession::TagItem> ModernWindow::allTags() const
{
    auto tags = m_session->tagItems();
    for (const auto& own : ownTags()) {
        if (std::none_of(tags.cbegin(), tags.cend(), [&own](const auto& tag) { return tag.name == own; })) {
            tags.append({own, 0});
        }
    }
    std::sort(tags.begin(), tags.end(), [](const auto& a, const auto& b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    return tags;
}

QStringList ModernWindow::allTagNames() const
{
    QStringList names;
    for (const auto& tag : allTags()) {
        names.append(tag.name);
    }
    return names;
}

QString ModernWindow::askTagName(const QString& title, const QString& label, const QString& name)
{
    QInputDialog dlg(this);
    dlg.setObjectName(name.isEmpty() ? QStringLiteral("tagNewDialog") : QStringLiteral("tagRenameDialog"));
    dlg.setWindowTitle(title);
    dlg.setLabelText(label);
    dlg.setTextValue(name);
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    if (Sheet::exec(&dlg) != QDialog::Accepted || !m_session->isUnlocked()) {
        return {};
    }
    const auto answer = dlg.textValue().trimmed();
    static const QRegularExpression separators(QStringLiteral("[,;\t]"));
    if (answer.contains(separators) || answer.compare(VaultSession::favoriteTagName(), Qt::CaseInsensitive) == 0) {
        MessageBox::warning(this,
                            title,
                            tr("A tag cannot contain a comma or a semicolon, and \"%1\" is taken by the favorites.")
                                .arg(VaultSession::favoriteTagName()));
        return {};
    }
    return answer;
}

QString ModernWindow::createTag()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return {};
    }
    const auto name = askTagName(tr("New Tag"), tr("Tag name:"), {});
    if (name.isEmpty() || !m_session->isUnlocked()) {
        return {};
    }
    // An existing one is only shown
    if (!allTagNames().contains(name)) {
        storeOwnTags(ownTags() << name);
        refreshAfterSidebarEdit();
    }
    return name;
}

void ModernWindow::changeTagIcon(const QString& tag)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }
    if (const auto choice = pickIcon(tagIcon(tag).value_or(IconChoice{}))) {
        storeTagIcon(tag, choice);
        refreshAfterSidebarEdit();
    }
}

void ModernWindow::resetTagIcon(const QString& tag)
{
    if (confirmDiscardDraft()) {
        storeTagIcon(tag, std::nullopt);
        refreshAfterSidebarEdit();
    }
}

void ModernWindow::openTagManager()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }
    TagManagerDialog::Actions actions;
    actions.tags = [this] {
        QList<TagManagerDialog::Tag> tags;
        if (!m_session->isUnlocked()) {
            return tags;
        }
        for (const auto& tag : allTags()) {
            const auto icon = tagIcon(tag.name);
            tags.append(
                {tag.name,
                 tag.count,
                 icon ? resolveIcon(icon->number, icon->uuid, false, IconSize::Default)
                      : icons()->icon(QStringLiteral("tag"), true, TagColor).pixmap(QSize(20, 20), devicePixelRatioF()),
                 icon.has_value()});
        }
        return tags;
    };
    actions.create = [this] { return createTag(); };
    actions.rename = [this](const QString& tag) { return renameTag(tag); };
    actions.changeIcon = [this](const QString& tag) { changeTagIcon(tag); };
    actions.resetIcon = [this](const QString& tag) { resetTagIcon(tag); };
    actions.remove = [this](const QString& tag) { deleteTag(tag); };
    TagManagerDialog dlg(std::move(actions), this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    Sheet::exec(&dlg);
}

QString ModernWindow::renameTag(const QString& tag)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return {};
    }
    const auto name = askTagName(tr("Rename Tag"), tr("New name, for all entries with this tag:"), tag);
    if (name.isEmpty() || name == tag || !m_session->isUnlocked()) {
        return {};
    }
    const bool merges = !entriesWithTag(name).isEmpty();
    if (merges
        && MessageBox::question(this,
                                tr("Rename Tag"),
                                tr("There already is a tag \"%1\". Put the entries of both together?\nThis cannot be "
                                   "undone.")
                                    .arg(name.toHtmlEscaped()),
                                MessageBox::Yes | MessageBox::No,
                                MessageBox::No)
               != MessageBox::Yes) {
        return {};
    }

    const auto ids = entriesWithTag(tag);
    QString error;
    // One that is on no entry yet is only in the list
    if (!ids.isEmpty()
        && (!m_session->setTagForEntries(ids, name, true, &error)
            || !m_session->setTagForEntries(ids, tag, false, &error))) {
        MessageBox::warning(this, tr("Unable to Rename Tag"), error.toHtmlEscaped());
        return {};
    }
    if (const auto icon = tagIcon(tag); icon && !tagIcon(name)) {
        storeTagIcon(name, icon);
    }
    storeTagIcon(tag, std::nullopt);
    auto own = ownTags();
    if (const auto place = own.indexOf(tag); place >= 0) {
        own[place] = name;
        storeOwnTags(own);
    }
    if (m_activeTag == tag) {
        m_activeTag = name;
    }
    refreshAfterSidebarEdit();
    return name;
}

void ModernWindow::deleteTag(const QString& tag)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }
    const auto ids = entriesWithTag(tag);
    if (MessageBox::question(
            this,
            tr("Delete Tag"),
            (ids.isEmpty() ? tr("Delete the tag \"%1\"? No entry has it.")
                           : tr("Take the tag \"%1\" off %n entries?\nThe entries themselves stay.", "", ids.size()))
                .arg(tag.toHtmlEscaped()),
            MessageBox::Yes | MessageBox::No,
            MessageBox::No)
        != MessageBox::Yes) {
        return;
    }
    QString error;
    if (!ids.isEmpty() && !m_session->setTagForEntries(ids, tag, false, &error)) {
        MessageBox::warning(this, tr("Unable to Delete Tag"), error.toHtmlEscaped());
        return;
    }
    storeTagIcon(tag, std::nullopt);
    auto own = ownTags();
    own.removeAll(tag);
    storeOwnTags(own);
    refreshAfterSidebarEdit();
}

void ModernWindow::saveEntryAsTemplateInteractive(const QUuid& entryId)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || entryId.isNull()
        || !confirmDiscardDraft()) {
        return;
    }

    const auto initial = m_session->templateEditFromEntry(entryId);
    if (!initial) {
        return;
    }

    TemplateEditorDialog dlg(m_session,
                             *initial,
                             tr("Save as Type"),
                             tr("Copies the entry's structure while omitting passwords, secrets, and notes"),
                             tr("Create Type"),
                             this);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    const int rc = Sheet::exec(&dlg);
    if (!m_session->isUnlocked()) {
        return;
    }
    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }
    if (rc != QDialog::Accepted) {
        return;
    }

    QString error;
    const auto createdId = m_session->createTemplate(dlg.templateEdit(), &error);
    if (createdId.isNull()) {
        MessageBox::warning(this, tr("Unable to Save Type"), error.toHtmlEscaped());
        return;
    }

    rebuildNewTemplateMenu();
    refreshGroups();
    updateEntries(m_currentEntryId);
    updateDetail();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
    statusBar()->showMessage(tr("Saved type \"%1\".").arg(dlg.templateEdit().name), 4000);
}

void ModernWindow::openTemplateManager()
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || !confirmDiscardDraft()) {
        return;
    }

    TemplateManagerDialog dlg(m_session, this);
    bool changed = false;
    QString requestedTemplateId;
    connect(&dlg, &TemplateManagerDialog::templatesChanged, this, [&changed] { changed = true; });
    connect(&dlg, &TemplateManagerDialog::useTemplateRequested, this, [&requestedTemplateId](const QString& id) {
        requestedTemplateId = id;
    });
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);

    Sheet::exec(&dlg);
    if (!m_session->isUnlocked()) {
        return;
    }

    if (dlg.customIconsModified()) {
        m_customIconCache.clear();
        m_resolvedIconCache.clear();
        updateSaveAction();
    }

    if (changed) {
        rebuildNewTemplateMenu();
        refreshGroups();
        updateEntries(m_currentEntryId);
        updateDetail();
        updateSaveAction();
        if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
            scheduleAutoSave();
        }
    }

    if (!requestedTemplateId.isEmpty()) {
        startNewEntryWithTemplate(requestedTemplateId);
    }
}

void ModernWindow::attachFileToEntry(const QUuid& id)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || id.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    const auto path = QFileDialog::getOpenFileName(this, tr("Attach file"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        statusBar()->showMessage(tr("Failed to read file: %1").arg(file.errorString()), 5000);
        return;
    }
    QString error;
    if (!m_session->addAttachment(id, QFileInfo(path).fileName(), file.readAll(), &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    updateEntries(id);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

QString ModernWindow::suggestedAttachmentSavePath(const QString& key, const QString& baseDir)
{
    QString normalized = key;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    normalized.remove(QChar::Null);
    normalized.remove(QLatin1Char('\r'));
    normalized.remove(QLatin1Char('\n'));

    while (normalized.endsWith(QLatin1Char('/'))) {
        normalized.chop(1);
    }

    QString safeName = Tools::cleanFilename(QFileInfo(normalized).fileName());
    if (safeName.isEmpty() || safeName == QLatin1String(".") || safeName == QLatin1String("..")) {
        safeName = QStringLiteral("attachment");
    }

    const QString resolvedDir = baseDir.isEmpty() ? FileDialog::getLastDir(QStringLiteral("attachments")) : baseDir;
    if (resolvedDir.isEmpty()) {
        return safeName;
    }
    return QDir(resolvedDir).filePath(safeName);
}

void ModernWindow::saveAttachmentToFile(const QUuid& id, const QString& key)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull() || key.isEmpty()) {
        return;
    }
    const auto data = m_session->attachmentData(id, key);
    const auto destPath = fileDialog()->getSaveFileName(this, tr("Save attachment"), suggestedAttachmentSavePath(key));
    if (destPath.isEmpty() || !m_session->isUnlocked()) {
        return;
    }
    FileDialog::saveLastDir(QStringLiteral("attachments"), destPath, true);

    QSaveFile out(destPath);
    out.setDirectWriteFallback(!config()->get(Config::UseAtomicSaves).toBool());
    if (!out.open(QIODevice::WriteOnly)) {
        statusBar()->showMessage(tr("Could not write file: %1").arg(out.errorString()), 5000);
        return;
    }
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (out.write(data) != data.size()) {
        const QString err = out.errorString();
        out.cancelWriting();
        statusBar()->showMessage(tr("Could not write file: %1").arg(err), 5000);
        return;
    }
    if (!out.commit()) {
        statusBar()->showMessage(tr("Could not write file: %1").arg(out.errorString()), 5000);
        return;
    }
    QFile::setPermissions(destPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    statusBar()->showMessage(tr("Saved \"%1\".").arg(QFileInfo(destPath).fileName()), 3000);
}

void ModernWindow::previewAttachment(const QUuid& id, const QString& key)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull() || key.isEmpty()) {
        return;
    }
    showAttachment(key, m_session->attachmentData(id, key), [this, id, key] { saveAttachmentToFile(id, key); });
}

void ModernWindow::showAttachment(const QString& name, const QByteArray& data, const std::function<void()>& save)
{
    if (Attachments::kindOf(data) == Attachments::Kind::Other) {
        statusBar()->showMessage(tr("This kind of file cannot be shown here. It can be saved."), 4000);
        return;
    }
    AttachmentDialog dialog(name, data, bool(save), this);
    if (save) {
        connect(&dialog, &AttachmentDialog::saveRequested, this, save);
    }
    connect(this, &ModernWindow::vaultLocking, &dialog, &AttachmentDialog::wipe);
    Sheet::exec(&dialog);
}

void ModernWindow::viewHistorySnapshot(const QUuid& id, int historyIndex)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto snapshot = m_session->historyEntryDetails(id, historyIndex);
    if (snapshot.fields.isEmpty()) {
        return;
    }
    const auto current = m_session->details(id);
    const bool canRestoreHere = m_session->canEdit() && !current.recycled;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("historySnapshotDialog"));
    dlg.setWindowTitle(tr("History Revision"));
    dlg.resize(560, 500);
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));

    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    layout->addWidget(wrapLabel(entryDisplayTitle(snapshot), &dlg, QStringLiteral("entryTitle")));
    const auto stamp = snapshot.lastModificationTime.isValid()
                           ? QLocale::system().toString(snapshot.lastModificationTime, QLocale::ShortFormat)
                           : tr("Unknown time");
    layout->addWidget(wrapLabel(tr("Revision from %1").arg(stamp), &dlg, QStringLiteral("infoText")));

    auto* scroll = new QScrollArea(&dlg);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget(scroll);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 4, 0);
    contentLayout->setSpacing(10);

    auto* card = new QFrame(content);
    card->setObjectName(QStringLiteral("fieldCard"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);
    bool anyRows = false;
    for (const auto& field : snapshot.fields) {
        if (field.key == EntryAttributes::TitleKey || !field.hasValue) {
            continue;
        }
        if (anyRows) {
            cardLayout->addWidget(makeDivider(card));
        }
        anyRows = true;

        auto* rowBox = new QVBoxLayout;
        rowBox->setContentsMargins(0, 6, 0, 6);
        rowBox->setSpacing(4);
        rowBox->addWidget(label(field.label, card, QStringLiteral("fieldLabel")));

        auto* valRow = new QHBoxLayout;
        valRow->setSpacing(6);
        auto* valLabel =
            wrapLabel(field.protectedValue ? MaskedPlaceholder : field.value, card, QStringLiteral("fieldValue"));
        valLabel->setObjectName(QStringLiteral("historyField_%1").arg(field.key));
        valLabel->setTextInteractionFlags(field.protectedValue ? Qt::NoTextInteraction : Qt::TextSelectableByMouse);
        valRow->addWidget(valLabel, 1);

        if (field.protectedValue) {
            auto* revealBtn = new QPushButton(tr("Reveal"), card);
            revealBtn->setObjectName(QStringLiteral("historyReveal_%1").arg(field.key));
            revealBtn->setProperty("role", QStringLiteral("subtleAction"));
            revealBtn->setCheckable(true);
            valRow->addWidget(revealBtn, 0, Qt::AlignTop);
            const auto normalFont = valLabel->font();
            connect(revealBtn,
                    &QPushButton::toggled,
                    &dlg,
                    [this, id, historyIndex, key = field.key, valLabel, revealBtn, normalFont](bool show) {
                        if (show) {
                            valLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
                            valLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                            valLabel->setText(m_session->historyFieldValue(id, historyIndex, key));
                            revealBtn->setText(tr("Hide"));
                        } else {
                            valLabel->setTextInteractionFlags(Qt::NoTextInteraction);
                            valLabel->setFont(normalFont);
                            valLabel->setText(MaskedPlaceholder);
                            revealBtn->setText(tr("Reveal"));
                        }
                        valLabel->updateGeometry();
                    });
        }

        auto* copyBtn = new QPushButton(tr("Copy"), card);
        copyBtn->setProperty("role", QStringLiteral("subtleAction"));
        valRow->addWidget(copyBtn, 0, Qt::AlignTop);
        connect(copyBtn, &QPushButton::clicked, &dlg, [this, id, historyIndex, key = field.key] {
            clipboard()->setText(m_session->historyFieldValue(id, historyIndex, key));
        });

        rowBox->addLayout(valRow);
        cardLayout->addLayout(rowBox);
    }
    if (anyRows) {
        contentLayout->addWidget(card);
    } else {
        card->deleteLater();
    }

    if (!snapshot.attachments.isEmpty()) {
        auto* attCard = new QFrame(content);
        attCard->setObjectName(QStringLiteral("fieldCard"));
        auto* attLayout = new QVBoxLayout(attCard);
        attLayout->setContentsMargins(0, 6, 0, 6);
        attLayout->setSpacing(6);
        attLayout->addWidget(label(tr("Attachments"), attCard, QStringLiteral("sectionHeader")));
        const auto locale = QLocale::system();
        for (const auto& att : snapshot.attachments) {
            attLayout->addWidget(wrapLabel(
                tr("%1 (%2)").arg(att.key, locale.formattedDataSize(att.size)), attCard, QStringLiteral("infoText")));
        }
        contentLayout->addWidget(attCard);
    }
    contentLayout->addStretch();

    scroll->setWidget(content);
    layout->addWidget(scroll, 1);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* closeBtn = new QPushButton(tr("Close"), &dlg);
    closeBtn->setObjectName(QStringLiteral("historySnapshotClose"));
    closeBtn->setProperty("role", QStringLiteral("subtleAction"));
    auto* restoreBtn = new QPushButton(tr("Restore this revision"), &dlg);
    restoreBtn->setObjectName(QStringLiteral("historySnapshotRestoreButton"));
    restoreBtn->setProperty("role", QStringLiteral("primaryAction"));
    restoreBtn->setEnabled(canRestoreHere);
    buttons->addWidget(closeBtn);
    buttons->addWidget(restoreBtn);
    layout->addLayout(buttons);

    connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(restoreBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(this, &ModernWindow::vaultLocking, &dlg, [&dlg] {
        for (auto* lbl : dlg.findChildren<QLabel*>()) {
            lbl->clear();
        }
        dlg.reject();
    });
    if (Sheet::exec(&dlg) == QDialog::Accepted && canRestoreHere && m_session->isUnlocked()) {
        restoreHistoryRevision(id, historyIndex);
    }
}

void ModernWindow::restoreHistoryRevision(const QUuid& id, int historyIndex)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_confirming || id.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice = MessageBoxes::question(
            this,
            tr("Restore History Revision"),
            tr("Restore this entry to the selected revision? The current version will be saved in history."),
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Yes);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }
    QString error;
    if (!m_session->restoreHistoryItem(id, historyIndex, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups();
    updateEntries(id);
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::deleteHistoryRevision(const QUuid& id, int historyIndex)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_confirming || id.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice = MessageBoxes::question(this,
                                                   tr("Delete History Revision"),
                                                   tr("Delete the selected revision from entry history?"),
                                                   QMessageBox::Yes | QMessageBox::Cancel,
                                                   QMessageBox::Cancel);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }
    QString error;
    if (!m_session->deleteHistoryItem(id, historyIndex, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    updateDetail();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::clearEntryHistory(const QUuid& id)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_confirming || id.isNull()
        || !confirmDiscardDraft()) {
        return;
    }
    {
        QScopedValueRollback<bool> confirming(m_confirming, true);
        const auto choice = MessageBoxes::warning(this,
                                                  tr("Clear Entry History"),
                                                  tr("Permanently remove all history revisions for this entry?"),
                                                  QMessageBox::Yes | QMessageBox::Cancel,
                                                  QMessageBox::Cancel);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }
    QString error;
    if (!m_session->clearHistory(id, &error)) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    updateDetail();
    updateSaveAction();
    if (config()->get(Config::AutoSaveAfterEveryChange).toBool()) {
        scheduleAutoSave();
    }
}

void ModernWindow::bringToFront()
{
    m_minimizedToSystemTray = false;
    ensurePolished();
    setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
    show();
    raise();
    activateWindow();
    rebuildTrayMenu();
    if (m_session->isUnlocked()) {
        // Unlocked from the bar before, without a window to show it in
        QTimer::singleShot(0, this, [this] { showWidgetNotice(); });
    }
}

void ModernWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyThemeStyles();
        if (m_session->isUnlocked() && !m_editor) {
            m_customIconCache.clear();
            m_resolvedIconCache.clear();
            refreshGroups();
            updateEntries(m_currentEntryId);
        }
    } else if (event->type() == QEvent::WindowStateChange && isMinimized()) {
#ifdef KPXC_FEATURE_BROWSER
        if (!m_session->isUnlocked()) {
            cancelPendingBrowserUnlock();
        }
#endif
        if ((isTrayIconEnabled() && config()->get(Config::GUI_MinimizeToTray).toBool()) || isOnlyInTray()) {
            event->ignore();
            m_minimizedToSystemTray = true;
            hide();
        }
        if (config()->get(Config::Security_LockDatabaseMinimize).toBool() && !unlockedDatabases().isEmpty()) {
            lock();
        }
    }
}

// The left line is a groove: its dark side is the last thing of the sidebar, its lit side the first of the list. The
// other one is a plain line. Both are as thin as the screen can show.
void ModernWindow::paintDivider(QWidget* widget)
{
    const auto c = ModernTheme::colors(palette());
    QPainter painter(widget);
    const auto edge = painter.deviceTransform().mapRect(QRectF(widget->contentsRect()));
    const auto line = [&](int x, const QColor& color) {
        painter.save();
        painter.resetTransform();
        const auto back = painter.deviceTransform().inverted();
        painter.fillRect(back.mapRect(QRectF(x, edge.top(), 1, edge.height())), color);
        painter.restore();
    };
    if (widget == m_listStack) {
        line(qRound(edge.left()), c.dark ? QColor(255, 255, 255, 22) : QColor(255, 255, 255));
    } else if (widget == m_splitter->handle(1)) {
        painter.fillRect(widget->contentsRect(), c.windowBg);
        line(qRound(edge.right()) - 1, c.dark ? QColor(0, 0, 0, 150) : QColor(0, 0, 0, 40));
    } else {
        painter.fillRect(widget->contentsRect(), c.paneBg);
        line(qRound(edge.left()), c.divider);
    }
}

// While an arrow key is held the selection runs along the list. To show each entry on the way takes longer than the
// next step does, so only the one where it stops is shown.
void ModernWindow::showAfterHeldKey()
{
    m_keyHeld = false;
    m_heldKeyTimer.stop();
    if (!m_session->isUnlocked()) {
        return;
    }
    if (m_groups->hasFocus()) {
        onGroupChanged(m_groups->currentItem(), nullptr);
    } else {
        updateDetail();
    }
}

bool ModernWindow::eventFilter(QObject* obj, QEvent* event)
{
    if (event && (obj == m_entries || obj == m_groups)
        && (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)) {
        const bool repeated = static_cast<QKeyEvent*>(event)->isAutoRepeat();
        if (event->type() == QEvent::KeyPress) {
            m_keyHeld = repeated;
        } else if (!repeated) {
            m_keyHeld = false;
            if (m_heldKeyTimer.isActive()) {
                showAfterHeldKey();
            }
        }
    }
    // The line between sidebar and list: far to the left the sidebar gets narrow, back to the right wide again
    if (event && event->type() == QEvent::MouseMove && m_splitter && obj == m_splitter->handle(1)
        && static_cast<QMouseEvent*>(event)->buttons().testFlag(Qt::LeftButton)) {
        const int x = m_splitter->mapFromGlobal(static_cast<QMouseEvent*>(event)->globalPosition().toPoint()).x();
        const bool narrow = x < (SidebarNarrow + SidebarMinimum) / 2;
        if (narrow != m_sidebarNarrow) {
            setSidebarNarrow(narrow, false);
        }
        if (narrow) {
            return true;
        }
    }
    if (event && event->type() == QEvent::Paint && m_splitter) {
        if (Glass::on()) {
            if (obj == m_body) {
                Glass::paintBody(m_body, m_listStack, m_detailStack);
                return true;
            }
        } else if (obj == m_listStack || obj == m_splitter->handle(1) || obj == m_splitter->handle(2)) {
            paintDivider(static_cast<QWidget*>(obj));
            return obj != m_listStack;
        }
    }
    if (obj == m_body && event && event->type() == QEvent::Show) {
        Glass::attach(this, 0);
    }
    if (m_vaultSwitch && obj == m_vaultSwitch && event) {
        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::Leave:
            QTimer::singleShot(0, this, &ModernWindow::updateVaultSwitch);
            break;
        case QEvent::MouseButtonPress:
            if (static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton && m_canSwitchVault) {
                showVaultSwitchMenu();
                return true;
            }
            break;
        default:
            break;
        }
    }
    if (m_quickFilterScroll && obj == m_quickFilterScroll->viewport() && event && event->type() == QEvent::Wheel) {
        auto* wheel = static_cast<QWheelEvent*>(event);
        if (auto* hbar = m_quickFilterScroll->horizontalScrollBar()) {
            const int delta = wheel->angleDelta().x() != 0 ? wheel->angleDelta().x() : wheel->angleDelta().y();
            if (delta != 0) {
                hbar->setValue(hbar->value() - delta / 2);
                return true;
            }
        }
    }
    if (m_groups && obj == m_groups->viewport() && event && event->type() == QEvent::MouseButtonPress) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            auto* pressed = m_groups->itemAt(mouseEvent->pos());
            if (pressed && pressed == m_groups->currentItem()) {
                const auto kind =
                    static_cast<ModernTheme::SidebarKind>(pressed->data(0, ModernTheme::KindRole).toInt());
                if (kind != ModernTheme::SidebarKind::SectionHeader) {
                    m_rootPopCandidate = pressed;
                } else {
                    m_rootPopCandidate = nullptr;
                }
            } else {
                m_rootPopCandidate = nullptr;
            }
        } else {
            m_rootPopCandidate = nullptr;
        }
    }
    if (obj == m_search && event) {
        // Never clear the search while it has focus
        if (event->type() == QEvent::FocusOut) {
            updateClearSearchTimer();
        } else if (event->type() == QEvent::FocusIn) {
            m_clearSearchTimer.stop();
        }
    }
    if (obj == m_syncBanner && event && m_syncBannerAutoHideMs > 0) {
        if (event->type() == QEvent::Enter) {
            m_syncBannerTimer.stop();
            m_syncBanner->setProperty("autoHideActive", false);
        } else if (event->type() == QEvent::Leave && m_syncBanner->isVisible()) {
            m_syncBanner->setProperty("autoHideActive", true);
            m_syncBannerTimer.start(std::min(m_syncBannerAutoHideMs, 5000));
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void ModernWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    repositionSyncBanner();
    updateToast();
}

void ModernWindow::closeEvent(QCloseEvent* event)
{
    if ((config()->get(Config::GUI_MinimizeOnClose).toBool() || isOnlyInTray()) && !m_explicitQuit
        && !m_restartRequested && !isHidden() && !qApp->isSavingSession()) {
        event->ignore();
        hideWindow();
        return;
    }
    if (m_session->isBusy() || m_confirming || !confirmDiscardDraft() || !confirmChanges() || !confirmOpenVaults()) {
        m_explicitQuit = false;
        m_restartRequested = false;
        event->ignore();
        return;
    }

    const bool wasHidden = isHidden();
    const bool wasExplicitQuit = std::exchange(m_explicitQuit, false);
    m_pendingReload = false;
    m_pendingReloadTriggeredBySave = false;
    m_externalMutationTimer.stop();
    m_searchDebounceTimer.stop();
    m_autoSavePending = false;
    ++m_healthScanGeneration;
    m_healthScanActive = false;
    ++m_fileHashGeneration;
    cancelPendingEntryUpdates();
    m_pendingGlobalAutoType = false;
    m_relockAfterAutoType = false;
    m_pendingGlobalAutoTypeSearch.clear();
    closeQuickUnlockDialog();
    if (std::exchange(m_pendingBrowserUnlock, false) && m_frontendHost) {
        m_frontendHost->emitDatabaseUnlockFinished(false);
    }
#ifdef KPXC_FEATURE_FDOSECRETS
    if (!m_pendingFdoUnlockWidget.isNull() && m_fdoBridgeTabs) {
        auto pending = m_pendingFdoUnlockWidget;
        m_pendingFdoUnlockWidget.clear();
        m_fdoBridgeTabs->notifyBridgeUnlockFinished(false, pending);
    }
#endif
    if (m_searchHelpPopup) {
        m_searchHelpPopup->hide();
    }
    config()->set(Config::GUI_MainWindowGeometry, saveGeometry());
    if (m_splitter) {
        config()->set(Config::GUI_ModernSplitterState, m_splitter->saveState());
    }
    saveLastDatabase();
    dismissVaultDialogsOnLock();
    delete m_appSettingsDialog;
    delete m_aboutDialog;
    delete m_updateDialog;
    delete m_widgetNotice;
    cancelEdit(true);
    m_totpTimer.stop();
    clipboard()->clearCopiedText();
#ifdef KPXC_FEATURE_SSHAGENT
    if (auto db = m_session->legacyDatabase()) {
        sshAgent()->databaseLocked(db);
    }
    sshAgent()->removeAllIdentities();
#ifndef Q_OS_WIN
    sshAgent()->stopManagedAgent();
#endif
#endif
    syncKeeShareDatabase({});
    m_session->lock();
    lockOpenVaults(false);
#ifdef KPXC_FEATURE_FDOSECRETS
    syncFdoSecretsBridge();
#endif
    if (m_trayIcon) {
        m_trayIcon->hide();
        delete m_trayIcon;
    }
    delete m_trayMenu;
    if (m_managedQuitOnLastWindowClosed) {
        m_managedQuitOnLastWindowClosed = false;
        QApplication::setQuitOnLastWindowClosed(true);
    }
    QMainWindow::closeEvent(event);
    if (m_restartRequested) {
        config()->sync();
        if (kpxcApp) {
            kpxcApp->restart();
        }
    } else if (wasHidden && wasExplicitQuit && QApplication::quitOnLastWindowClosed()) {
        QApplication::quit();
    }
}

#ifdef KPXC_FEATURE_FDOSECRETS
void ModernWindow::initFdoSecretsBridge()
{
    DatabaseTabWidget::BridgeHandlers tabHandlers;
    tabHandlers.onUnlockRequested = [this](DatabaseWidget* dbWidget, const QString& filePath) {
        handleFdoBridgeUnlockRequested(dbWidget, filePath);
    };
    m_fdoBridgeTabs = DatabaseTabWidget::createHeadlessBridge(std::move(tabHandlers), this);
    m_fdoBridgeTabs->hide();

    m_fdoSecretsPlugin = new FdoSecretsPlugin(m_fdoBridgeTabs);
    connect(m_fdoSecretsPlugin, &FdoSecretsPlugin::error, this, [this](const QString& message) {
        statusBar()->showMessage(message, 6000);
    });
    connect(m_fdoSecretsPlugin, &FdoSecretsPlugin::requestSwitchToDatabases, this, &ModernWindow::bringToFront);
    connect(m_fdoSecretsPlugin,
            &FdoSecretsPlugin::requestShowNotification,
            this,
            [this](const QString& msg, const QString& title, int msTimeoutHint) {
                if (m_trayIcon && m_trayIcon->isVisible()) {
                    m_trayIcon->showMessage(title.isEmpty() ? QStringLiteral("KeeWarden") : title,
                                            msg,
                                            QSystemTrayIcon::Information,
                                            msTimeoutHint > 0 ? msTimeoutHint : 5000);
                } else {
                    statusBar()->showMessage(title.isEmpty() ? msg : QStringLiteral("%1: %2").arg(title, msg),
                                             msTimeoutHint > 0 ? msTimeoutHint : 5000);
                }
            });
    m_fdoSecretsPlugin->updateServiceState();
}

void ModernWindow::syncFdoSecretsBridge()
{
    if (!m_fdoBridgeTabs) {
        return;
    }

    const bool unlocked = m_session->isUnlocked();
    const auto db = unlocked ? m_session->legacyDatabase() : QSharedPointer<Database>{};
    const QString effectivePath = unlocked && db && !db->filePath().isEmpty() ? db->filePath() : m_path;

    if (effectivePath.isEmpty() && !unlocked) {
        if (m_fdoBridgeWidget) {
            if (m_pendingFdoUnlockWidget == m_fdoBridgeWidget) {
                m_fdoBridgeTabs->notifyBridgeUnlockFinished(false, m_pendingFdoUnlockWidget);
                m_pendingFdoUnlockWidget.clear();
            }
            m_fdoBridgeTabs->closeDatabaseTab(m_fdoBridgeWidget);
            m_fdoBridgeWidget.clear();
        }
        m_fdoBridgePath.clear();
        return;
    }

    const bool pathChanged =
        m_fdoBridgeWidget && !m_fdoBridgePath.isEmpty() && !effectivePath.isEmpty() && m_fdoBridgePath != effectivePath;
    if (pathChanged) {
        if (m_pendingFdoUnlockWidget == m_fdoBridgeWidget) {
            m_fdoBridgeTabs->notifyBridgeUnlockFinished(false, m_pendingFdoUnlockWidget);
            m_pendingFdoUnlockWidget.clear();
        }
        m_fdoBridgeTabs->closeDatabaseTab(m_fdoBridgeWidget);
        m_fdoBridgeWidget.clear();
    }

    if (!m_fdoBridgeWidget) {
        DatabaseWidget::BridgeHandlers handlers;
        handlers.onLock = [this]() -> bool {
            if (!m_session->isUnlocked()) {
                return true;
            }
            lock();
            return !m_session->isUnlocked();
        };
        handlers.onOpenSettings = [this]() {
            bringToFront();
            openDatabaseSettings(0, 0);
        };
        handlers.onSave = [this]() -> bool {
            if (!m_session->isUnlocked()) {
                return true;
            }
            QString error;
            if (!m_session->save(&error)) {
                statusBar()->showMessage(error, 5000);
                return false;
            }
            updateSaveAction();
            return true;
        };
        m_fdoBridgeWidget = DatabaseWidget::createHeadlessBridge(effectivePath, std::move(handlers), m_fdoBridgeTabs);
        m_fdoBridgeTabs->addDatabaseTab(m_fdoBridgeWidget, false);
    }
    m_fdoBridgePath = effectivePath;

    if (unlocked && db) {
        if (!m_pendingFdoUnlockWidget.isNull()) {
            auto pending = m_pendingFdoUnlockWidget;
            m_pendingFdoUnlockWidget.clear();
            m_fdoBridgeTabs->notifyBridgeUnlockFinished(true, pending);
        }
        m_fdoBridgeWidget->syncBridgeState(db, true, effectivePath);
    } else {
        m_fdoBridgeWidget->syncBridgeState({}, false, effectivePath);
    }
}

void ModernWindow::handleFdoBridgeUnlockRequested(DatabaseWidget* dbWidget, const QString& filePath)
{
    if (!m_fdoBridgeTabs) {
        return;
    }
    if (m_session->isUnlocked()) {
        syncFdoSecretsBridge();
        m_fdoBridgeTabs->notifyBridgeUnlockFinished(true, dbWidget);
        return;
    }
    m_pendingFdoUnlockWidget = dbWidget;
    if (!filePath.isEmpty() && m_path != filePath) {
        openDatabase(filePath);
    }
    bringToFront();
    if (m_password) {
        m_password->setFocus();
    }
}
#endif

bool ModernWindow::saveBackup()
{
    if (!m_session->isUnlocked() || m_session->isBusy()) {
        return false;
    }

    QString defaultPath = m_path;
    if (!QFileInfo::exists(defaultPath)) {
        const QString defaultFileName = config()->get(Config::DefaultDatabaseFileName).toString();
        defaultPath = QDir::toNativeSeparators(
            FileDialog::getLastDir(QStringLiteral("db")) + QLatin1Char('/')
            + (defaultFileName.isEmpty() ? tr("Passwords").append(QStringLiteral(".kdbx")) : defaultFileName));
    }

    auto path = fileDialog()->getSaveFileName(this,
                                              tr("Save Database Backup"),
                                              FileDialog::getLastDir(QStringLiteral("backup"), defaultPath),
                                              tr("KeePass 2 Database").append(QStringLiteral(" (*.kdbx)")));
    if (path.isEmpty()) {
        return false;
    }
    if (!path.endsWith(QLatin1String(".kdbx"), Qt::CaseInsensitive)) {
        path += QLatin1String(".kdbx");
        if (QFileInfo::exists(path)
            && MessageBoxes::question(
                   this,
                   tr("Save Database Backup"),
                   tr("%1 already exists. Do you want to replace it?").arg(QFileInfo(path).fileName()),
                   QMessageBox::Yes | QMessageBox::Cancel,
                   QMessageBox::Cancel)
                   != QMessageBox::Yes) {
            return false;
        }
    }

    if (refuseFileOfOpenVault(path)) {
        return false;
    }

    QString error;
    if (!m_session->saveBackup(path, &error)) {
        statusBar()->showMessage(tr("Failed to save backup database: %1").arg(error), 5000);
        return false;
    }
    FileDialog::saveLastDir(QStringLiteral("backup"), path, true);
    updateSaveAction();
    statusBar()->showMessage(tr("Backup saved to %1.").arg(QFileInfo(path).fileName()), 4000);
    return true;
}

void ModernWindow::setAlwaysOnTop(bool alwaysOnTop)
{
    if (config()->get(Config::GUI_AlwaysOnTop).toBool() != alwaysOnTop) {
        config()->set(Config::GUI_AlwaysOnTop, alwaysOnTop);
        config()->sync();
    }
    const bool wasVisible = isVisible();
    setWindowFlag(Qt::WindowStaysOnTopHint, alwaysOnTop);
    if (wasVisible) {
        show();
    }
    if (m_alwaysOnTopAction) {
        const QSignalBlocker blocker(m_alwaysOnTopAction);
        m_alwaysOnTopAction->setChecked(alwaysOnTop);
    }
}

void ModernWindow::setAllowScreenCapture(bool allow)
{
    m_allowScreenCapture = allow;
    for (auto* window : qApp->topLevelWindows()) {
        if (window && window->isVisible()) {
            osUtils->setPreventScreenCapture(window, !m_allowScreenCapture);
        }
    }
    if (m_allowScreenCaptureAction) {
        const QSignalBlocker blocker(m_allowScreenCaptureAction);
        m_allowScreenCaptureAction->setChecked(m_allowScreenCapture);
    }
}

void ModernWindow::updateScaleFactorAction()
{
    const int saved = config()->get(Config::GUI_ScalePercent).toInt();
    m_scaleFactorAction->setText(tr("Scale Factor: %1%…").arg(saved > 0 ? saved : 100));
}

void ModernWindow::chooseScaleFactor()
{
    const int saved = config()->get(Config::GUI_ScalePercent).toInt();
    const int current = saved > 0 ? saved : 100;

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("scaleFactorDialog"));
    dlg.setWindowTitle(tr("Scale Factor"));
    dlg.setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(12);

    auto* description = new QLabel(tr("Size of the whole app, from %1% to %2%. 100% is the normal size.")
                                       .arg(Config::MinScalePercent)
                                       .arg(Config::MaxScalePercent),
                                   &dlg);
    description->setTextFormat(Qt::PlainText);
    layout->addWidget(description);

    auto* percent = new QSpinBox(&dlg);
    percent->setObjectName(QStringLiteral("scaleFactorSpinBox"));
    percent->setRange(Config::MinScalePercent, Config::MaxScalePercent);
    percent->setSingleStep(5);
    percent->setSuffix(QStringLiteral("%"));
    percent->setValue(current);
    layout->addWidget(percent);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancelButton = new QPushButton(tr("Cancel"), &dlg);
    cancelButton->setProperty("role", QStringLiteral("subtleAction"));
    cancelButton->setAutoDefault(false);
    auto* applyButton = new QPushButton(tr("Apply"), &dlg);
    applyButton->setObjectName(QStringLiteral("scaleFactorApply"));
    applyButton->setProperty("role", QStringLiteral("primaryAction"));
    applyButton->setDefault(true);
    buttons->addWidget(cancelButton);
    buttons->addWidget(applyButton);
    layout->addLayout(buttons);
    connect(cancelButton, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(applyButton, &QPushButton::clicked, &dlg, &QDialog::accept);

    // Typing replaces the old number right away
    percent->setFocus();
    percent->selectAll();
    if (Sheet::exec(&dlg) != QDialog::Accepted || percent->value() == current) {
        return;
    }

    config()->set(Config::GUI_ScalePercent, percent->value());
    config()->sync();
    updateScaleFactorAction();
    restartApp(tr("The new size of %1% is used after a restart. Would you like to restart now?").arg(percent->value()));
}

void ModernWindow::setCompactView(bool compact)
{
    if (config()->get(Config::GUI_ModernCompactView).toBool() != compact) {
        config()->set(Config::GUI_ModernCompactView, compact);
        config()->sync();
    }
    {
        const QSignalBlocker blocker(m_compactViewAction);
        m_compactViewAction->setChecked(compact);
    }
    if (ModernTheme::compactView() == compact) {
        return;
    }
    ModernTheme::setCompactView(compact);
    applyThemeStyles();
    m_groups->doItemsLayout();
    // Lays out the entries again
    setCompactMode(config()->get(Config::GUI_CompactMode).toBool());
}

void ModernWindow::setStripedRows(bool striped)
{
    if (config()->get(Config::GUI_ModernStripedRows).toBool() != striped) {
        config()->set(Config::GUI_ModernStripedRows, striped);
        config()->sync();
    }
    ModernTheme::setStripedRows(striped);
    for (auto* list : findChildren<QListWidget*>()) {
        list->viewport()->update();
    }
}

void ModernWindow::setCompactMode(bool compact)
{
    if (config()->get(Config::GUI_CompactMode).toBool() != compact) {
        config()->set(Config::GUI_CompactMode, compact);
        config()->sync();
    }
    if (m_entryListDelegate) {
        m_entryListDelegate->setCompactMode(compact);
    }
    if (m_systemKeyringView) {
        m_systemKeyringView->setCompactMode(compact);
    }
    if (m_entries) {
        m_entries->setSpacing(ModernTheme::compactView() ? 0 : compact ? 1 : 2);
        if (m_session->isUnlocked() && m_entries->count() > 0) {
            if (const auto snap = m_session->snapshot()) {
                const QDateTime nowUtc = Clock::currentDateTimeUtc();
                const QSignalBlocker entryBlocker(m_entries);
                m_entries->setUpdatesEnabled(false);
                const auto restoreUpdates = qScopeGuard([this] { m_entries->setUpdatesEnabled(true); });
                for (int i = 0; i < m_entries->count(); ++i) {
                    auto* item = m_entries->item(i);
                    if (!item) {
                        continue;
                    }
                    const auto entryId = item->data(Qt::UserRole).toUuid();
                    const int recIdx = snap->recordIndexById.value(entryId, -1);
                    if (recIdx >= 0 && recIdx < snap->records.size()) {
                        const auto& rec = snap->records.at(recIdx);
                        const bool expired = rec.hasExpiry ? (rec.expiryTimeUtc < nowUtc) : rec.item.expired;
                        item->setData(ModernTheme::IconPixmapRole,
                                      resolveEntryListIcon(rec.item.iconNumber, rec.item.iconUuid, expired));
                    }
                }
            }
        }
        if (m_entryListDelegate && m_entries->count() > 0 && m_entries->model()) {
            emit m_entryListDelegate->sizeHintChanged(m_entries->model()->index(0, 0));
        }
        m_entries->doItemsLayout();
        m_entries->viewport()->update();
    }
    if (m_compactModeAction) {
        const QSignalBlocker blocker(m_compactModeAction);
        m_compactModeAction->setChecked(compact);
    }
}

void ModernWindow::copyEntryPasswordTotp(const QUuid& id)
{
    if (!m_session->isUnlocked() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto* entry = m_session->legacyEntry(id);
    if (!entry || !entry->hasValidTotp()) {
        return;
    }
    const auto combined = entry->resolveMultiplePlaceholders(entry->password()) + entry->totp();
    copySecretToClipboard(combined, tr("Password + TOTP copied to clipboard."));
}

void ModernWindow::cloneEntryInteractive(const QUuid& id)
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || id.isNull()) {
        return;
    }
    const auto* entry = m_session->legacyEntry(id);
    if (!entry || entry->isRecycled()) {
        return;
    }
    const QString entryTitle = entry->title().isEmpty() ? tr("Untitled Entry") : entry->title();

    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("cloneEntryDialog"));
    dlg.setWindowTitle(tr("Clone Entry"));
    dlg.setModal(true);
    dlg.setStyleSheet(m_lastAppliedStylesheet);

    auto* layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto* subtitle = new QLabel(tr("Choose options for cloning \"%1\":").arg(entryTitle), &dlg);
    subtitle->setObjectName(QStringLiteral("cloneDialogSubtitle"));
    subtitle->setTextFormat(Qt::PlainText);
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto* renameCheck = new QCheckBox(tr("Append \"- Clone\" to title"), &dlg);
    renameCheck->setObjectName(QStringLiteral("cloneRenameTitleCheck"));
    renameCheck->setChecked(true);
    layout->addWidget(renameCheck);

    auto* refCheck = new QCheckBox(tr("Reference username and password from original entry"), &dlg);
    refCheck->setObjectName(QStringLiteral("cloneRefCredentialsCheck"));
    refCheck->setChecked(false);
    layout->addWidget(refCheck);

    auto* historyCheck = new QCheckBox(tr("Include entry history"), &dlg);
    historyCheck->setObjectName(QStringLiteral("cloneIncludeHistoryCheck"));
    historyCheck->setChecked(false);
    layout->addWidget(historyCheck);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(this, &ModernWindow::vaultLocking, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (Sheet::exec(&dlg) != QDialog::Accepted || !m_session->isUnlocked()) {
        return;
    }

    VaultSession::CloneOptions options;
    options.renameTitle = renameCheck->isChecked();
    options.referenceCredentials = refCheck->isChecked();
    options.includeHistory = historyCheck->isChecked();

    QString error;
    const auto clonedId = m_session->cloneEntry(id, options, &error);
    if (clonedId.isNull()) {
        statusBar()->showMessage(error, 5000);
        return;
    }
    refreshGroups(m_currentGroupId);
    updateEntries(clonedId);
    updateSaveAction();
    statusBar()->showMessage(tr("Cloned entry."), 3000);
    scheduleAutoSave();
}

bool ModernWindow::canReorderInCurrentView() const
{
    if (!m_session->isUnlocked() || !m_session->canEdit() || m_session->isBusy() || m_editor
        || m_activeSmartFilter != VaultSession::SmartFilter::None || !m_activeTag.isEmpty()
        || !m_activeTemplateId.isEmpty() || m_currentGroupId.isNull() || !m_search
        || !m_search->text().trimmed().isEmpty() || m_quickFilter != QuickFilterKind::All) {
        return false;
    }
    const auto db = m_session->legacyDatabase();
    const auto* grp = m_session->legacyGroup(m_currentGroupId);
    return db && grp && grp != db->metadata()->recycleBin() && !grp->isRecycled();
}

void ModernWindow::moveEntryOrder(const QUuid& id, bool moveUp)
{
    if (!canReorderInCurrentView() || id.isNull()) {
        return;
    }
    QString error;
    if (!m_session->moveEntryOrder(id, moveUp, &error)) {
        if (!error.isEmpty()) {
            statusBar()->showMessage(error, 5000);
        }
        return;
    }
    if (m_sortCombo) {
        const int idx = m_sortCombo->findData(static_cast<int>(VaultSession::SortOrder::GroupOrder));
        if (idx >= 0) {
            // Not picked by the user, so it is not saved as the preferred order
            const QSignalBlocker blocker(m_sortCombo);
            m_sortCombo->setCurrentIndex(idx);
        }
    }
    updateEntries(id);
    updateSaveAction();
    scheduleAutoSave();
}

void ModernWindow::populateTagsMenu(QMenu* menu, const QList<QUuid>& entryIds)
{
    if (!menu || entryIds.isEmpty() || !m_session->isUnlocked()) {
        return;
    }

    Popups::scrollWhenLong(menu);
    const auto tags = allTagNames();
    for (const auto& tag : tags) {
        bool allHave = true;
        bool anyEligible = false;
        for (const auto& id : entryIds) {
            const auto* raw = m_session->legacyEntry(id);
            if (!raw || raw->isRecycled()) {
                continue;
            }
            anyEligible = true;
            if (!raw->tagList().contains(tag)) {
                allHave = false;
                break;
            }
        }
        auto* tagAction = menu->addAction(ModernTheme::plainActionText(tag));
        tagAction->setObjectName(QStringLiteral("actionTag_%1").arg(tag));
        tagAction->setCheckable(true);
        tagAction->setIcon(tagMenuIcon(tag));
        tagAction->setChecked(anyEligible && allHave);
        connect(tagAction, &QAction::toggled, this, [this, entryIds, tag](bool checked) {
            applyTagToEntries(entryIds, tag, checked);
        });
    }

    if (!tags.isEmpty()) {
        menu->addSeparator();
    }
    auto* newTagAction = menu->addAction(icons()->icon(QStringLiteral("tag")), tr("New Tag…"));
    newTagAction->setObjectName(QStringLiteral("actionEntryNewTag"));
    connect(newTagAction, &QAction::triggered, this, [this, entryIds] {
        const auto tag = askTagName(tr("New Tag"), tr("Tag name:"), {});
        if (!tag.isEmpty()) {
            applyTagToEntries(entryIds, tag, true);
        }
    });
}

void ModernWindow::applyTagToEntries(const QList<QUuid>& entryIds, const QString& tag, bool enabled)
{
    QString error;
    if (!m_session->setTagForEntries(entryIds, tag, enabled, &error)) {
        if (!error.isEmpty()) {
            statusBar()->showMessage(error, 5000);
        }
        return;
    }
    refreshGroups(m_currentGroupId);
    updateEntries(m_currentEntryId);
    updateDetail();
    updateSaveAction();
    statusBar()->showMessage(enabled ? tr("Added tag \"%1\".").arg(tag) : tr("Removed tag \"%1\".").arg(tag), 3000);
    scheduleAutoSave();
}
