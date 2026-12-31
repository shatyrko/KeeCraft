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

#ifndef KEEPASSXC_CUSTOMFIELDSEDITOR_H
#define KEEPASSXC_CUSTOMFIELDSEDITOR_H

#include "core/VaultSession.h"

#include <QHash>
#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

class CustomFieldsEditor : public QWidget
{
    Q_OBJECT

public:
    explicit CustomFieldsEditor(const QList<VaultSession::Field>& fields,
                                QWidget* parent = nullptr,
                                const QHash<QString, QString>& initialSecrets = {});
    ~CustomFieldsEditor() override;
    QList<VaultSession::CustomFieldEdit> edits() const;
    bool orderChanged() const;
    bool isDirty() const;
    void clearSecrets();
    // Shows the refused field and returns where its name is typed, or null
    QWidget* showProblem(const VaultSession::CustomFieldEdit& refused);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

signals:
    void modified();

private:
    void appendField(const VaultSession::Field* field = nullptr, const QString& initialSecretValue = {});
    void removeField();
    void moveField(int offset);
    void updateSelection();
    void markDirty();
    void alignList();

    QLabel* m_hint;
    QWidget* m_body;
    QWidget* m_side;
    QWidget* m_buttons;
    QVBoxLayout* m_formSide;
    QWidget* m_listFrame;
    QListWidget* m_fields;
    QStackedWidget* m_forms;
    QPushButton* m_remove;
    QPushButton* m_up;
    QPushButton* m_down;
    bool m_orderChanged = false;
    bool m_dirty = false;
};

#endif // KEEPASSXC_CUSTOMFIELDSEDITOR_H
