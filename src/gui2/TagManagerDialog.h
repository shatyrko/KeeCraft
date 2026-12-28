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

#ifndef KEEPASSXC_GUI2_TAGMANAGERDIALOG_H
#define KEEPASSXC_GUI2_TAGMANAGERDIALOG_H

#include <QDialog>
#include <QList>
#include <QPixmap>
#include <QString>

#include <functional>

class QLabel;
class QListWidget;
class QPushButton;

// All tags of the vault in one list. The window that opens it does the work, so that it is the same as in the sidebar.
class TagManagerDialog final : public QDialog
{
    Q_OBJECT

public:
    struct Tag
    {
        QString name;
        int count = 0;
        QPixmap icon;
        bool ownIcon = false;
    };
    struct Actions
    {
        std::function<QList<Tag>()> tags;
        std::function<QString()> create; // The new name, empty when nothing happened
        std::function<QString(const QString&)> rename;
        std::function<void(const QString&)> changeIcon;
        std::function<void(const QString&)> resetIcon;
        std::function<void(const QString&)> remove;
    };

    TagManagerDialog(Actions actions, QWidget* parent);

protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    QString current() const;
    void refresh(const QString& select);
    void updateButtons();
    void applyStyle();
    void renameCurrent();
    void removeCurrent();

    Actions m_actions;
    QListWidget* m_list;
    QLabel* m_empty;
    QPushButton* m_new;
    QPushButton* m_rename;
    QPushButton* m_icon;
    QPushButton* m_reset;
    QPushButton* m_remove;
};

#endif // KEEPASSXC_GUI2_TAGMANAGERDIALOG_H
