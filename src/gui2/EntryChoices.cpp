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

#include "EntryChoices.h"

#include "EntryControls.h"
#include "FlowLayout.h"
#include "ModernTheme.h"
#include "Popups.h"
#include "core/Clock.h"
#include "gui/Icons.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QRegularExpression>
#include <QTimer>
#include <QWidgetAction>

#include <algorithm>
#include <utility>

namespace
{
    constexpr int ShortNameRole = Qt::UserRole + 1;
    constexpr int DepthRole = Qt::UserRole + 2;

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
} // namespace

EntryChoices::EntryChoices(const QString& prefix,
                           const State& state,
                           const QList<VaultSession::GroupItem>& groups,
                           const QStringList& vaultTags,
                           const QList<VaultSession::TemplateInfo>& templates,
                           QWidget* parent)
    : QWidget(parent)
    , m_prefix(prefix)
{
    setObjectName(m_prefix + QStringLiteral("Choices"));
    auto* layout = new FlowLayout(8, 8, this);
    layout->setContentsMargins(0, 6, 0, 4);
    // The two lists hold what can be chosen and what is, the menus of the buttons show it
    m_folders = new QComboBox(this);
    m_folders->setObjectName(m_prefix + QStringLiteral("GroupCombo"));
    m_folders->hide();
    QHash<QUuid, QString> pathById;
    QHash<QUuid, int> depthById;
    for (const auto& group : groups) {
        if (group.isRecycleBin || group.isRecycled) {
            continue;
        }
        const auto parentPath = pathById.value(group.parent);
        const auto fullPath = parentPath.isEmpty() ? group.name : QStringLiteral("%1 / %2").arg(parentPath, group.name);
        pathById.insert(group.id, fullPath);
        m_folders->addItem(fullPath, group.id);
        const int last = m_folders->count() - 1;
        m_folders->setItemData(last, group.name, ShortNameRole);
        m_folders->setItemData(last, depthById.value(group.parent, -1) + 1, DepthRole);
        depthById.insert(group.id, depthById.value(group.parent, -1) + 1);
    }
    if (!state.folder.isNull()) {
        const int groupIdx = m_folders->findData(state.folder);
        if (groupIdx >= 0) {
            m_folders->setCurrentIndex(groupIdx);
        } else if (!state.canChangeFolder) {
            m_folders->addItem(tr("Recycle Bin"), state.folder);
            m_folders->setCurrentIndex(m_folders->count() - 1);
        }
    }
    m_folders->setEnabled(state.canChangeFolder && m_folders->count() > 0);
    auto* folderMenu = new ChoiceMenu(this);
    Popups::scrollWhenLong(folderMenu);
    connect(folderMenu, &QMenu::aboutToShow, this, [this, folderMenu] { fillChoices(folderMenu, m_folders); });
    m_folderChoice = new ChoiceButton(m_prefix + QStringLiteral("FolderChoice"), folderMenu, this);
    m_folderChoice->setEnabled(m_folders->isEnabled());
    layout->addWidget(m_folderChoice);

    m_types = new QComboBox(this);
    m_types->setObjectName(m_prefix + QStringLiteral("TemplateCombo"));
    m_types->hide();
    m_types->addItem(tr("Login (Default)"), QString());
    for (const auto& tmpl : templates) {
        m_types->addItem(tmpl.name, tmpl.id);
    }
    int type = state.typeId.isEmpty() ? -1 : m_types->findData(state.typeId);
    if (type < 0 && !state.typeName.isEmpty()) {
        type = m_types->findText(state.typeName); // A standard type that it was recognized by, without a link to it
    }
    m_types->setCurrentIndex(std::max(0, type));
    auto* typeMenu = new ChoiceMenu(this);
    Popups::scrollWhenLong(typeMenu);
    connect(typeMenu, &QMenu::aboutToShow, this, [this, typeMenu] { fillChoices(typeMenu, m_types); });
    m_typeChoice = new ChoiceButton(m_prefix + QStringLiteral("TypeChoice"), typeMenu, this);
    layout->addWidget(m_typeChoice);

    m_tags = new QLineEdit(state.tags.join(QStringLiteral(", ")), this);
    m_tags->setObjectName(m_prefix + QStringLiteral("Tags"));
    m_tags->hide();
    m_knownTags = vaultTags;
    m_tagsMenu = new TickMenu(this);
    Popups::scrollWhenLong(m_tagsMenu);
    m_tagsMenu->setObjectName(m_prefix + QStringLiteral("TagsMenu"));
    auto* newTagRow = new QWidget(m_tagsMenu);
    auto* newTagLayout = new QHBoxLayout(newTagRow);
    newTagLayout->setContentsMargins(4, 4, 4, 4);
    m_newTag = new QLineEdit(newTagRow);
    m_newTag->setObjectName(m_prefix + QStringLiteral("NewTag"));
    m_newTag->setPlaceholderText(tr("New tag"));
    m_newTag->setAccessibleName(tr("New tag"));
    m_newTag->setFixedWidth(128);
    newTagLayout->addWidget(m_newTag);
    auto* newTagAction = new QWidgetAction(m_tagsMenu);
    newTagAction->setDefaultWidget(newTagRow);
    m_tagsMenu->addAction(newTagAction);
    m_tagsChoice = new ChoiceButton(m_prefix + QStringLiteral("TagsChoice"), m_tagsMenu, this);
    layout->addWidget(m_tagsChoice);
    connect(m_tagsMenu, &QMenu::aboutToShow, this, [this] {
        fillTagsMenu();
        QTimer::singleShot(0, m_newTag, [this] { m_newTag->setFocus(); });
    });
    connect(m_newTag, &QLineEdit::returnPressed, this, &EntryChoices::addNewTag);
    connect(m_tagsMenu, &QMenu::aboutToHide, this, [this] {
        addNewTag();
        if (std::exchange(m_tagsTouched, false)) {
            emit tagsChosen(tags());
        }
    });

    m_expiry = state.expiry.isValid() ? state.expiry.toLocalTime() : QDateTime();
    auto* expiryMenu = new QMenu(this);
    auto* never = expiryMenu->addAction(tr("Never"), this, [this] { setExpiry({}); });
    never->setObjectName(m_prefix + QStringLiteral("ExpiryNever"));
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
    addPeriod(tr("In 30 days"), m_prefix + QStringLiteral("Expiry30d"), 30, 0);
    addPeriod(tr("In 90 days"), m_prefix + QStringLiteral("Expiry90d"), 90, 0);
    addPeriod(tr("In a year"), m_prefix + QStringLiteral("Expiry1y"), 0, 1);
    expiryMenu->addSeparator();
    expiryMenu->setObjectName(m_prefix + QStringLiteral("ExpiryMenu"));
    auto* dayMenu = expiryMenu->addMenu(tr("On a date"));
    Popups::centerBelow(dayMenu, expiryMenu);
    auto* calendar = new DayPicker(dayMenu);
    auto* calendarAction = new QWidgetAction(dayMenu);
    calendarAction->setDefaultWidget(calendar);
    dayMenu->addAction(calendarAction);
    connect(calendar, &QCalendarWidget::clicked, this, [this, expiryMenu, dayMenu](const QDate& day) {
        setExpiry(QDateTime(day, m_expiry.isValid() ? m_expiry.time() : QTime(23, 59)));
        dayMenu->close();
        expiryMenu->close();
    });
    connect(expiryMenu, &QMenu::aboutToShow, this, [this, never, calendar] {
        never->setChecked(!m_expiry.isValid());
        calendar->setSelectedDate(m_expiry.isValid() ? m_expiry.date() : Clock::currentDateTime().toLocalTime().date());
    });
    m_expiryChoice = new ChoiceButton(m_prefix + QStringLiteral("ExpiryChoice"), expiryMenu, this);
    layout->addWidget(m_expiryChoice);

    connect(m_folders, &QComboBox::currentIndexChanged, this, [this] {
        showChoices();
        emit folderChanged(m_folders->currentData().toUuid());
    });
    connect(m_types, &QComboBox::currentIndexChanged, this, [this] {
        showChoices();
        emit typeChanged(m_types->currentData().toString());
    });
    showChoices();
}

QComboBox* EntryChoices::folders() const
{
    return m_folders;
}

QComboBox* EntryChoices::types() const
{
    return m_types;
}

QStringList EntryChoices::tags() const
{
    return parseTagsText(m_tags->text());
}

QDateTime EntryChoices::expiry() const
{
    return m_expiry;
}

bool EntryChoices::expiryChosen() const
{
    return m_expiryChosen;
}

void EntryChoices::fillChoices(ChoiceMenu* menu, QComboBox* list)
{
    menu->clear();
    for (int i = 0; i < list->count(); ++i) {
        const auto shortName = list->itemData(i, ShortNameRole).toString();
        auto* action = menu->addChoice(list == m_folders ? folderIcon(i) : typeIcon(i),
                                       shortName.isEmpty() ? list->itemText(i) : shortName,
                                       list->itemData(i, DepthRole).toInt(),
                                       i == list->currentIndex());
        connect(action, &QAction::triggered, list, [list, i] { list->setCurrentIndex(i); });
    }
}

void EntryChoices::setIcons(const Icons& choiceIcons)
{
    m_icons = choiceIcons;
    showChoices();
}

QIcon EntryChoices::folderIcon(int row) const
{
    return m_icons.folder ? m_icons.folder(m_folders->itemData(row).toUuid())
                          : icons()->icon(QStringLiteral("ui-folder"));
}

QIcon EntryChoices::typeIcon(int row) const
{
    return m_icons.type ? m_icons.type(m_types->itemData(row).toString())
                        : icons()->icon(QStringLiteral("ui-template"));
}

QIcon EntryChoices::tagIcon(const QString& tag) const
{
    return m_icons.tag ? m_icons.tag(tag) : icons()->icon(QStringLiteral("tag"));
}

void EntryChoices::showChoices()
{
    const auto folder = m_folders->currentData(ShortNameRole).toString();
    m_folderChoice->showChoice(folderIcon(m_folders->currentIndex()),
                               folder.isEmpty() ? m_folders->currentText() : folder,
                               m_folderChoice->isEnabled()
                                   ? tr("Folder: %1").arg(m_folders->currentText())
                                   : tr("Restore entry from Recycle Bin to change its folder."));
    const auto type = m_types->currentText();
    m_typeChoice->showChoice(typeIcon(m_types->currentIndex()), type, tr("Type: %1").arg(type));
    const auto chosenTags = parseTagsText(m_tags->text());
    const auto tags = chosenTags.join(QStringLiteral(", "));
    m_tagsChoice->showChoice(tagIcon(chosenTags.value(0)),
                             tags.isEmpty() ? tr("No tags") : tags,
                             tags.isEmpty() ? tr("Tags") : tr("Tags: %1").arg(tags));
    const auto day = QLocale().toString(m_expiry.date(), QLocale::ShortFormat);
    m_expiryChoice->showChoice(icons()->icon(QStringLiteral("entry-expire")),
                               !m_expiry.isValid()                                 ? tr("Never expires")
                               : m_expiry < Clock::currentDateTime().toLocalTime() ? tr("Expired %1").arg(day)
                                                                                   : tr("Expires %1").arg(day),
                               m_expiry.isValid() ? QLocale().toString(m_expiry, QLocale::LongFormat)
                                                  : tr("Expiration"));
}

void EntryChoices::setExpiry(const QDateTime& when)
{
    m_expiry = when;
    m_expiryChosen = true;
    emit changed();
    showChoices();
    emit expiryChanged(when);
}

void EntryChoices::fillTagsMenu()
{
    const auto lines = m_tagsMenu->actions();
    for (auto* line : lines.mid(1)) {
        m_tagsMenu->removeAction(line);
        line->deleteLater();
    }
    const auto chosen = parseTagsText(m_tags->text());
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

void EntryChoices::setTag(const QString& tag, bool wanted)
{
    auto tags = parseTagsText(m_tags->text());
    if (tags.contains(tag) == wanted) {
        return;
    }
    if (wanted) {
        tags.append(tag);
    } else {
        tags.removeAll(tag);
    }
    m_tags->setText(tags.join(QStringLiteral(", ")));
    m_tagsTouched = true;
    emit changed();
    showChoices();
}

// Also when the menu is closed with something typed, which would be lost otherwise
void EntryChoices::addNewTag()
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
