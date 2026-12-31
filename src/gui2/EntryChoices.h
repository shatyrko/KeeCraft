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

#ifndef KEEWARDEN_ENTRYCHOICES_H
#define KEEWARDEN_ENTRYCHOICES_H

#include "core/VaultSession.h"

#include <QDateTime>
#include <QIcon>
#include <QStringList>
#include <QUuid>
#include <QWidget>

#include <functional>

class ChoiceButton;
class ChoiceMenu;
class QComboBox;
class QLineEdit;
class QMenu;

// Where an entry is, what it is and how it is marked: a button with a menu each for the folder, the type, the tags and
// the expiration
class EntryChoices final : public QWidget
{
    Q_OBJECT

public:
    struct State
    {
        QUuid folder;
        bool canChangeFolder = true;
        QString typeId;
        QString typeName; // For an entry without a link to its type
        QStringList tags;
        QDateTime expiry; // Invalid: never
    };

    // The icons that folders, types and tags have in the sidebar
    struct Icons
    {
        std::function<QIcon(const QUuid&)> folder;
        std::function<QIcon(const QString&)> type;
        std::function<QIcon(const QString&)> tag; // Without a name: the usual one
    };

    // "prefix" is what the names of the widgets start with
    EntryChoices(const QString& prefix,
                 const State& state,
                 const QList<VaultSession::GroupItem>& groups,
                 const QStringList& vaultTags,
                 const QList<VaultSession::TemplateInfo>& templates,
                 QWidget* parent);
    void setIcons(const Icons& icons);

    QComboBox* folders() const;
    QComboBox* types() const;
    QStringList tags() const;
    QDateTime expiry() const;
    bool expiryChosen() const;

signals:
    void folderChanged(const QUuid& folder);
    void typeChanged(const QString& typeId);
    // When the menu closes, as several can be ticked in it
    void tagsChosen(const QStringList& tags);
    void expiryChanged(const QDateTime& expiry);
    // Tags or expiration, at once
    void changed();

private:
    void fillChoices(ChoiceMenu* menu, QComboBox* list);
    QIcon folderIcon(int row) const;
    QIcon typeIcon(int row) const;
    QIcon tagIcon(const QString& tag) const;
    void showChoices();
    void setExpiry(const QDateTime& when);
    void fillTagsMenu();
    void setTag(const QString& tag, bool wanted);
    void addNewTag();

    QString m_prefix;
    Icons m_icons;
    QComboBox* m_folders = nullptr;
    QComboBox* m_types = nullptr;
    QLineEdit* m_tags = nullptr;
    QLineEdit* m_newTag = nullptr;
    QMenu* m_tagsMenu = nullptr;
    ChoiceButton* m_folderChoice = nullptr;
    ChoiceButton* m_typeChoice = nullptr;
    ChoiceButton* m_tagsChoice = nullptr;
    ChoiceButton* m_expiryChoice = nullptr;
    QStringList m_knownTags;
    QDateTime m_expiry;
    bool m_expiryChosen = false;
    bool m_tagsTouched = false;
};

#endif // KEEWARDEN_ENTRYCHOICES_H
