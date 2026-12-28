/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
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

#ifndef KEEPASSXC_SYSTEMKEYRINGVIEW_H
#define KEEPASSXC_SYSTEMKEYRINGVIEW_H

#include "SystemKeyring.h"

#include <QColor>
#include <QObject>

class EntryListDelegate;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QWidget;

// The two panes of the "System Keyring" section: the list and the details of the selected password. View only.
class SystemKeyringView final : public QObject
{
    Q_OBJECT

public:
    SystemKeyringView(SystemKeyring* keyring, QWidget* window);

    static QColor color(SystemKeyring::Kind kind);

    QWidget* listPane() const;
    QWidget* detailPane() const;
    SystemKeyring::Kind kind() const;
    void setKind(SystemKeyring::Kind kind);
    // After the keyring changed
    void refresh();
    // After the look changed
    void rebuild();
    void setCompactMode(bool compact);
    void hideSecrets();
    void clear();

signals:
    void copyRequested(const QString& text, const QString& message);

private:
    void updateList();
    void updateDetail();
    void addSecretRow(QWidget* panel, class QVBoxLayout* rows, const SystemKeyring::Item& item);
    const SystemKeyring::Item* currentItem() const;

    SystemKeyring* m_keyring;
    QWidget* m_window;
    SystemKeyring::Kind m_kind = SystemKeyring::Kind::App;
    QString m_currentId;
    QWidget* m_listPane;
    QLineEdit* m_search;
    QLabel* m_title;
    QLabel* m_count;
    QPushButton* m_unlock;
    QListWidget* m_list;
    EntryListDelegate* m_delegate;
    QScrollArea* m_detail;
};

#endif // KEEPASSXC_SYSTEMKEYRINGVIEW_H
