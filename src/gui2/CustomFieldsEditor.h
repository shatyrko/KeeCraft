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

signals:
    void modified();

private:
    void appendField(const VaultSession::Field* field = nullptr, const QString& initialSecretValue = {});
    void removeField(QWidget* form);
    void moveField(QWidget* form, int offset);
    void updateRows();
    void markDirty();

    QLabel* m_hint;
    QWidget* m_body;
    QVBoxLayout* m_rows;
    QList<QWidget*> m_forms;
    bool m_orderChanged = false;
    bool m_dirty = false;
};

#endif // KEEPASSXC_CUSTOMFIELDSEDITOR_H
