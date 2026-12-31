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

#include "CustomFieldsEditor.h"

#include "EntryControls.h"
#include "GrowingTextEdit.h"
#include "Popups.h"

#include "gui/Icons.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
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
        return CustomFieldsEditor::tr("•••••••• (%n line(s))", "", lines);
    }

    // Name, value and what can be done with them, in one line
    class FieldForm : public QWidget
    {
    public:
        FieldForm(const VaultSession::Field* field, const QString& initialSecretValue, QWidget* parent)
            : QWidget(parent)
            , m_originalKey(field ? std::optional<QString>(field->key) : std::nullopt)
        {
            setObjectName(QStringLiteral("customFieldRow"));
            auto* row = new QHBoxLayout(this);
            row->setContentsMargins(0, 0, 0, 0);
            row->setSpacing(6);

            m_name = new QLineEdit(field ? field->key : QString(), this);
            m_name->setObjectName(QStringLiteral("customFieldName"));
            m_name->setPlaceholderText(CustomFieldsEditor::tr("Name"));
            m_name->setAccessibleName(CustomFieldsEditor::tr("Name"));
            m_name->setReadOnly(field && !field->canRename);
            if (m_name->isReadOnly()) {
                m_name->setToolTip(CustomFieldsEditor::tr("The type defines this field name."));
            }
            row->addWidget(m_name, 2, Qt::AlignTop);

            const bool isProtected = field && field->protectedValue;
            m_protect = new QPushButton(this);
            m_protect->setObjectName(QStringLiteral("customFieldProtect"));
            m_protect->setProperty("role", QStringLiteral("iconAction"));
            m_protect->setCheckable(true);
            m_protect->setAutoDefault(false);
            m_protect->setFixedSize(30, 30);
            m_protect->setIconSize(QSize(17, 17));
            m_protect->setChecked(isProtected);
            const auto showProtection = [this] {
                const bool hidden = m_protect->isChecked();
                m_protect->setIcon(icons()->icon(hidden ? QStringLiteral("lock") : QStringLiteral("lock-open")));
                const auto tip = hidden ? CustomFieldsEditor::tr("Hidden like a password. Click to show it openly.")
                                        : CustomFieldsEditor::tr("Hide the value like a password");
                m_protect->setToolTip(tip);
                m_protect->setAccessibleName(tip);
            };
            showProtection();
            connect(m_protect, &QPushButton::toggled, this, showProtection);

            m_values = new QStackedWidget(this);

            // Page 0: Multiline / plain editor (also used when a multiline protected value is revealed)
            m_plainPage = new QWidget(m_values);
            auto* plainLayout = new QVBoxLayout(m_plainPage);
            plainLayout->setContentsMargins(0, 0, 0, 0);
            plainLayout->setSpacing(6);

            m_multilineHeader = new QWidget(m_plainPage);
            auto* multiHeaderLayout = new QHBoxLayout(m_multilineHeader);
            multiHeaderLayout->setContentsMargins(0, 0, 0, 0);
            multiHeaderLayout->setSpacing(8);
            multiHeaderLayout->addWidget(makeLabel(CustomFieldsEditor::tr("Protected multiline value"),
                                                   m_multilineHeader,
                                                   QStringLiteral("infoText")),
                                         1);
            m_hideMultilineSecret = new QPushButton(CustomFieldsEditor::tr("Hide"), m_multilineHeader);
            m_hideMultilineSecret->setObjectName(QStringLiteral("customFieldHideMultilineSecret"));
            m_hideMultilineSecret->setProperty("role", QStringLiteral("subtleAction"));
            m_hideMultilineSecret->setAccessibleName(CustomFieldsEditor::tr("Hide protected value"));
            multiHeaderLayout->addWidget(m_hideMultilineSecret);
            m_multilineHeader->setVisible(false);
            plainLayout->addWidget(m_multilineHeader);

            m_plain = new GrowingTextEdit(m_plainPage, 1);
            m_plain->setObjectName(QStringLiteral("customFieldPlainValue"));
            m_plain->setAccessibleName(CustomFieldsEditor::tr("Value"));
            m_plain->setPlaceholderText(CustomFieldsEditor::tr("Value"));
            m_plain->setTabChangesFocus(true);
            plainLayout->addWidget(m_plain);
            plainLayout->addStretch();

            // Page 1: Single-line protected editor with inline Show/Hide toggle
            m_secretSinglePage = new QWidget(m_values);
            auto* secretLayout = new QVBoxLayout(m_secretSinglePage);
            secretLayout->setContentsMargins(0, 0, 0, 0);
            secretLayout->setSpacing(0);
            auto* secretRow = new QHBoxLayout;
            secretRow->setContentsMargins(0, 0, 0, 0);
            secretRow->setSpacing(6);

            m_secret = new QLineEdit(m_secretSinglePage);
            m_secret->setObjectName(QStringLiteral("customFieldSecretValue"));
            m_secret->setMinimumWidth(80);
            m_secret->setEchoMode(QLineEdit::Password);
            m_secret->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            m_secret->setPlaceholderText(CustomFieldsEditor::tr("Enter protected value"));
            m_secret->setAccessibleName(CustomFieldsEditor::tr("Protected value"));
            secretRow->addWidget(m_secret, 1);

            m_showSecret =
                new SteadyButton({CustomFieldsEditor::tr("Show"), CustomFieldsEditor::tr("Hide")}, m_secretSinglePage);
            m_showSecret->setObjectName(QStringLiteral("customFieldShowSecret"));
            m_showSecret->setProperty("role", QStringLiteral("subtleAction"));
            m_showSecret->setCheckable(true);
            m_showSecret->setAccessibleName(CustomFieldsEditor::tr("Show protected value"));
            secretRow->addWidget(m_showSecret);

            secretLayout->addLayout(secretRow);
            secretLayout->addStretch();

            // Page 2: Masked multiline protected summary with Show button
            m_secretMultilineHiddenPage = new QWidget(m_values);
            auto* multiHiddenLayout = new QVBoxLayout(m_secretMultilineHiddenPage);
            multiHiddenLayout->setContentsMargins(0, 0, 0, 0);
            multiHiddenLayout->setSpacing(0);
            auto* multiHiddenRow = new QHBoxLayout;
            multiHiddenRow->setContentsMargins(0, 0, 0, 0);
            multiHiddenRow->setSpacing(8);

            m_multilineMaskLabel = makeLabel({}, m_secretMultilineHiddenPage, QStringLiteral("infoText"));
            multiHiddenRow->addWidget(m_multilineMaskLabel, 1);

            m_showMultilineSecret = new SteadyButton({CustomFieldsEditor::tr("Show"), CustomFieldsEditor::tr("Hide")},
                                                     m_secretMultilineHiddenPage);
            m_showMultilineSecret->setObjectName(QStringLiteral("customFieldShowMultilineSecret"));
            m_showMultilineSecret->setProperty("role", QStringLiteral("subtleAction"));
            m_showMultilineSecret->setAccessibleName(CustomFieldsEditor::tr("Show protected value"));
            multiHiddenRow->addWidget(m_showMultilineSecret);

            multiHiddenLayout->addLayout(multiHiddenRow);
            multiHiddenLayout->addStretch();

            m_values->addWidget(m_plainPage);
            m_values->addWidget(m_secretSinglePage);
            m_values->addWidget(m_secretMultilineHiddenPage);

            const QString initialValue =
                !field ? QString() : (isProtected ? (field->hasValue ? initialSecretValue : QString()) : field->value);

            if (!isProtected) {
                m_plain->setPlainText(initialValue);
                m_multilineSecret = false;
                m_values->setCurrentWidget(m_plainPage);
            } else if (!initialValue.contains(QLatin1Char('\n'))) {
                m_secret->setText(initialValue);
                m_multilineSecret = false;
                m_values->setCurrentWidget(m_secretSinglePage);
            } else {
                m_plain->setPlainText(initialValue);
                m_multilineSecret = true;
                m_multilineMaskLabel->setText(multilineMaskText(initialValue));
                m_values->setCurrentWidget(m_secretMultilineHiddenPage);
            }

            row->addWidget(m_values, 3, Qt::AlignTop);
            row->addWidget(m_protect, 0, Qt::AlignTop);

            auto* menu = new QMenu(this);
            m_up = menu->addAction(icons()->icon(QStringLiteral("move-up")), CustomFieldsEditor::tr("Move up"));
            m_down = menu->addAction(icons()->icon(QStringLiteral("move-down")), CustomFieldsEditor::tr("Move down"));
            menu->addSeparator();
            m_remove = menu->addAction(icons()->icon(QStringLiteral("trash")), CustomFieldsEditor::tr("Remove"));
            m_remove->setObjectName(QStringLiteral("customFieldRemove"));
            auto* more = new QPushButton(this);
            more->setObjectName(QStringLiteral("customFieldMore"));
            more->setProperty("role", QStringLiteral("iconAction"));
            more->setAutoDefault(false);
            more->setFixedSize(30, 30);
            more->setIconSize(QSize(17, 17));
            more->setIcon(icons()->icon(QStringLiteral("ui-menu")));
            more->setToolTip(CustomFieldsEditor::tr("More"));
            more->setAccessibleName(CustomFieldsEditor::tr("More"));
            more->setMenu(menu);
            Popups::endWithButton(menu);
            row->addWidget(more, 0, Qt::AlignTop);
            // The keyboard goes from left to right
            QWidget* previous = m_name;
            for (QWidget* next : std::initializer_list<QWidget*>{
                     m_hideMultilineSecret, m_plain, m_secret, m_showSecret, m_showMultilineSecret, m_protect, more}) {
                setTabOrder(previous, next);
                previous = next;
            }

            // The hidden pages take no room
            const auto fitPages = [this] {
                for (int i = 0; i < m_values->count(); ++i) {
                    const bool shown = i == m_values->currentIndex();
                    m_values->widget(i)->setSizePolicy(QSizePolicy::Preferred,
                                                       shown ? QSizePolicy::Preferred : QSizePolicy::Ignored);
                }
                m_values->updateGeometry();
                if (isVisible()) {
                    settleLayouts();
                }
            };
            fitPages();
            connect(m_values, &QStackedWidget::currentChanged, this, fitPages);

            connect(m_showSecret, &QPushButton::toggled, this, [this](bool show) {
                m_secret->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
                m_showSecret->setText(show ? CustomFieldsEditor::tr("Hide") : CustomFieldsEditor::tr("Show"));
            });

            connect(m_showMultilineSecret, &QPushButton::clicked, this, [this] {
                m_multilineHeader->setVisible(true);
                m_values->setCurrentWidget(m_plainPage);
                m_plain->setFocus();
            });

            connect(m_hideMultilineSecret, &QPushButton::clicked, this, [this] {
                m_multilineMaskLabel->setText(multilineMaskText(m_plain->toPlainText()));
                m_multilineHeader->setVisible(false);
                m_values->setCurrentWidget(m_secretMultilineHiddenPage);
            });

            connect(m_protect, &QPushButton::toggled, this, [this](bool protect) {
                const QSignalBlocker blockPlain(m_plain);
                const QSignalBlocker blockSecret(m_secret);
                const QSignalBlocker blockShow(m_showSecret);

                if (protect) {
                    const QString current = m_plain->toPlainText();
                    if (current.contains(QLatin1Char('\n'))) {
                        m_multilineSecret = true;
                        m_multilineMaskLabel->setText(multilineMaskText(current));
                        m_multilineHeader->setVisible(false);
                        m_values->setCurrentWidget(m_secretMultilineHiddenPage);
                    } else {
                        m_multilineSecret = false;
                        m_secret->setText(current);
                        m_secret->setEchoMode(QLineEdit::Password);
                        m_showSecret->setChecked(false);
                        m_showSecret->setText(CustomFieldsEditor::tr("Show"));
                        m_plain->clear();
                        m_multilineHeader->setVisible(false);
                        m_values->setCurrentWidget(m_secretSinglePage);
                    }
                } else {
                    if (!m_multilineSecret) {
                        m_plain->setPlainText(m_secret->text());
                        wipeLineEdit(m_secret);
                        m_showSecret->setChecked(false);
                        m_showSecret->setText(CustomFieldsEditor::tr("Show"));
                    }
                    m_multilineSecret = false;
                    m_multilineHeader->setVisible(false);
                    m_values->setCurrentWidget(m_plainPage);
                }
            });

            connect(m_plain, &QPlainTextEdit::textChanged, this, [this] { m_valueEdited = true; });
            connect(m_secret, &QLineEdit::textChanged, this, [this] { m_valueEdited = true; });
        }

        ~FieldForm() override
        {
            clearSecrets();
        }

        QLineEdit* nameEditor() const
        {
            return m_name;
        }

        QPushButton* protectButton() const
        {
            return m_protect;
        }

        QAction* upAction() const
        {
            return m_up;
        }

        QAction* downAction() const
        {
            return m_down;
        }

        QAction* removeAction() const
        {
            return m_remove;
        }

        QPlainTextEdit* plainEditor() const
        {
            return m_plain;
        }

        QLineEdit* secretEditor() const
        {
            return m_secret;
        }

        void clearSecrets()
        {
            wipeLineEdit(m_secret);
            wipePlainTextEdit(m_plain);
            if (m_showSecret) {
                const QSignalBlocker block(m_showSecret);
                m_showSecret->setChecked(false);
                m_showSecret->setText(CustomFieldsEditor::tr("Show"));
            }
            m_multilineHeader->setVisible(false);
            if (m_protect && m_protect->isChecked()) {
                m_values->setCurrentWidget(m_secretSinglePage);
            }
            m_multilineSecret = false;
            m_valueEdited = false;
        }

    protected:
        // All fields of a line are as high as a value of one line
        void showEvent(QShowEvent* event) override
        {
            QWidget::showEvent(event);
            const QFontMetrics metrics(m_plain->font());
            const int around = m_plain->height() - m_plain->viewport()->height();
            const int height = metrics.lineSpacing() + 3 + std::max(around, 10);
            m_name->setFixedHeight(height);
            m_secret->setFixedHeight(height);
        }

    public:
        VaultSession::CustomFieldEdit edit() const
        {
            VaultSession::CustomFieldEdit draft;
            draft.originalKey = m_originalKey;
            const auto name = m_name->text();
            draft.key = m_originalKey && *m_originalKey == name ? name : name.trimmed();
            draft.protect = m_protect->isChecked();
            if (!m_originalKey || m_valueEdited) {
                draft.value = currentValue();
            }
            return draft;
        }

    private:
        QString currentValue() const
        {
            if (m_protect->isChecked()) {
                return m_multilineSecret ? m_plain->toPlainText() : m_secret->text();
            }
            return m_plain->toPlainText();
        }

        std::optional<QString> m_originalKey;
        bool m_multilineSecret = false;
        bool m_valueEdited = false;
        QLineEdit* m_name = nullptr;
        QPushButton* m_protect = nullptr;
        QAction* m_up = nullptr;
        QAction* m_down = nullptr;
        QAction* m_remove = nullptr;
        QStackedWidget* m_values = nullptr;
        QWidget* m_plainPage = nullptr;
        QWidget* m_multilineHeader = nullptr;
        QPushButton* m_hideMultilineSecret = nullptr;
        QPlainTextEdit* m_plain = nullptr;
        QWidget* m_secretSinglePage = nullptr;
        QLineEdit* m_secret = nullptr;
        QPushButton* m_showSecret = nullptr;
        QWidget* m_secretMultilineHiddenPage = nullptr;
        QLabel* m_multilineMaskLabel = nullptr;
        QPushButton* m_showMultilineSecret = nullptr;
    };
} // namespace

CustomFieldsEditor::CustomFieldsEditor(const QList<VaultSession::Field>& fields,
                                       QWidget* parent,
                                       const QHash<QString, QString>& initialSecrets)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    m_hint = makeLabel({}, this, QStringLiteral("infoText"));
    m_hint->setObjectName(QStringLiteral("customFieldsHint"));
    layout->addWidget(m_hint);
    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("customFieldsList"));
    m_rows = new QVBoxLayout(m_body);
    m_rows->setContentsMargins(0, 0, 0, 0);
    m_rows->setSpacing(6);
    layout->addWidget(m_body);
    auto* add = new QPushButton(tr("Add field"), this);
    add->setObjectName(QStringLiteral("customFieldAdd"));
    add->setProperty("role", QStringLiteral("subtleAction"));
    layout->addWidget(add, 0, Qt::AlignLeft);

    for (const auto& field : fields) {
        if (field.custom) {
            appendField(&field, field.protectedValue ? initialSecrets.value(field.key) : QString());
        }
    }
    connect(add, &QPushButton::clicked, this, [this] { appendField(); });
    updateRows();
}

CustomFieldsEditor::~CustomFieldsEditor()
{
    clearSecrets();
}

void CustomFieldsEditor::appendField(const VaultSession::Field* field, const QString& initialSecretValue)
{
    auto* form = new FieldForm(field, initialSecretValue, m_body);
    m_forms.append(form);
    m_rows->addWidget(form);
    connect(form->nameEditor(), &QLineEdit::textEdited, this, [this] { markDirty(); });
    connect(form->protectButton(), &QPushButton::toggled, this, [this] { markDirty(); });
    connect(form->plainEditor(), &QPlainTextEdit::textChanged, this, [this] { markDirty(); });
    connect(form->secretEditor(), &QLineEdit::textChanged, this, [this] { markDirty(); });
    connect(form->upAction(), &QAction::triggered, this, [this, form] { moveField(form, -1); });
    connect(form->downAction(), &QAction::triggered, this, [this, form] { moveField(form, 1); });
    connect(form->removeAction(), &QAction::triggered, this, [this, form] { removeField(form); });
    if (!field) {
        m_body->show();
        form->show(); // A layout would show it later, after the first picture
        updateRows();
        form->nameEditor()->setFocus();
        markDirty();
    }
}

void CustomFieldsEditor::removeField(QWidget* form)
{
    m_forms.removeOne(form);
    m_rows->removeWidget(form);
    form->hide();
    static_cast<FieldForm*>(form)->clearSecrets();
    form->deleteLater(); // Its own menu is still being used
    markDirty();
    updateRows();
}

void CustomFieldsEditor::moveField(QWidget* form, int offset)
{
    const auto row = m_forms.indexOf(form);
    const auto destination = row + offset;
    if (row < 0 || destination < 0 || destination >= m_forms.size()) {
        return;
    }
    m_forms.move(row, destination);
    m_rows->removeWidget(form);
    m_rows->insertWidget(static_cast<int>(destination), form);
    m_orderChanged = true;
    markDirty();
    updateRows();
}

void CustomFieldsEditor::updateRows()
{
    const bool any = !m_forms.isEmpty();
    m_hint->setText(any ? tr("They are saved together with the entry.")
                        : tr("For anything else that belongs to this entry, for example a PIN, a security question or "
                             "a customer number."));
    m_body->setVisible(any);
    for (int i = 0; i < m_forms.size(); ++i) {
        auto* form = static_cast<FieldForm*>(m_forms.at(i));
        form->upAction()->setEnabled(i > 0);
        form->downAction()->setEnabled(i + 1 < m_forms.size());
    }
    if (isVisible()) {
        settleLayouts();
    }
}

void CustomFieldsEditor::markDirty()
{
    m_dirty = true;
    emit modified();
}

QList<VaultSession::CustomFieldEdit> CustomFieldsEditor::edits() const
{
    QList<VaultSession::CustomFieldEdit> result;
    for (auto* form : m_forms) {
        result.append(static_cast<FieldForm*>(form)->edit());
    }
    return result;
}

bool CustomFieldsEditor::orderChanged() const
{
    return m_orderChanged;
}

bool CustomFieldsEditor::isDirty() const
{
    return m_dirty;
}

void CustomFieldsEditor::clearSecrets()
{
    for (auto* form : m_forms) {
        static_cast<FieldForm*>(form)->clearSecrets();
    }
}
