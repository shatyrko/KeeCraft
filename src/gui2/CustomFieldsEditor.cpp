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
#include "Glass.h"
#include "GrowingTextEdit.h"

#include "gui/Icons.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QCheckBox>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <QTimer>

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

    class CustomFieldListDelegate final : public QStyledItemDelegate
    {
    public:
        explicit CustomFieldListDelegate(QObject* parent = nullptr)
            : QStyledItemDelegate(parent)
        {
        }

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);

            const auto c = ModernTheme::colors(QApplication::palette());
            const bool selected = option.state.testFlag(QStyle::State_Selected);
            const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
            const QRect pillRect = option.rect.adjusted(2, 1, -2, -1);

            if (selected) {
                // Like the chosen entry in the list
                painter->setPen(Qt::NoPen);
                painter->setBrush(c.selectionBg);
                painter->drawRoundedRect(pillRect, ModernTheme::RadiusControl, ModernTheme::RadiusControl);
            } else if (hovered && Glass::on()) {
                Glass::hover(painter, pillRect, ModernTheme::RadiusControl);
            } else if (hovered) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(c.hoverBg);
                painter->drawRoundedRect(pillRect, ModernTheme::RadiusControl, ModernTheme::RadiusControl);
            }

            const QRect textRect = pillRect.adjusted(8, 0, -8, 0);
            auto textFont = option.font;
            if (selected) {
                textFont.setWeight(QFont::DemiBold);
            }
            painter->setFont(textFont);
            painter->setPen(c.primaryText);
            const auto elided = QFontMetrics(textFont).elidedText(
                index.data(Qt::DisplayRole).toString(), Qt::ElideRight, std::max(0, textRect.width()));
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elided);

            painter->restore();
        }

        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& /*index*/) const override
        {
            return QSize(option.rect.width(), std::max(30, option.fontMetrics.height() + 12));
        }
    };

    class FieldForm : public QWidget
    {
    public:
        FieldForm(const VaultSession::Field* field, const QString& initialSecretValue, QWidget* parent)
            : QWidget(parent)
            , m_originalKey(field ? std::optional<QString>(field->key) : std::nullopt)
        {
            auto* form = new QFormLayout(this);
            form->setContentsMargins(6, 0, 0, 0);
            form->setRowWrapPolicy(QFormLayout::WrapAllRows);
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            form->setVerticalSpacing(8);

            m_name = new QLineEdit(field ? field->key : QString(), this);
            m_name->setObjectName(QStringLiteral("customFieldName"));
            m_name->setReadOnly(field && !field->canRename);
            form->addRow(makeLabel(CustomFieldsEditor::tr("Name"), this, QStringLiteral("fieldLabel")), m_name);
            if (m_name->isReadOnly()) {
                form->addRow(makeLabel(
                    CustomFieldsEditor::tr("The type defines this field name."), this, QStringLiteral("infoText")));
            }

            const bool isProtected = field && field->protectedValue;
            m_protect = new QCheckBox(CustomFieldsEditor::tr("&Hide the value like a password"), this);
            m_protect->setObjectName(QStringLiteral("customFieldProtect"));
            m_protect->setChecked(isProtected);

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

            form->addRow(makeLabel(CustomFieldsEditor::tr("Value"), this, QStringLiteral("fieldLabel")), m_values);
            form->addRow(m_protect);
            form->setFormAlignment(Qt::AlignTop);
            setTabOrder(m_showMultilineSecret, m_protect);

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

            connect(m_protect, &QCheckBox::toggled, this, [this](bool protect) {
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

        QCheckBox* protectCheckBox() const
        {
            return m_protect;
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
        // The hidden value is as high as the one that is shown
        void showEvent(QShowEvent* event) override
        {
            QWidget::showEvent(event);
            const int around = m_plain->height() - m_plain->viewport()->height();
            const int height = m_plain->fontMetrics().lineSpacing() + 3 + std::max(around, 10);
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
        QCheckBox* m_protect = nullptr;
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

    FieldForm* fieldForm(const QListWidgetItem* item)
    {
        return static_cast<FieldForm*>(item->data(Qt::UserRole).value<QWidget*>());
    }
    // Painted like the fields beside it. A border from the style sheet is uneven in the corners at a scale like 115 %.
    class ListFrame final : public QFrame
    {
    public:
        using QFrame::QFrame;

    protected:
        void paintEvent(QPaintEvent*) override
        {
            if (Glass::on()) {
                Glass::field(this);
                return;
            }
            const auto c = ModernTheme::colors(QApplication::palette());
            Glass::pane(this, 6, 0, c.cardBg, c.cardBorder);
        }
    };
} // namespace

CustomFieldsEditor::CustomFieldsEditor(const QList<VaultSession::Field>& fields,
                                       QWidget* parent,
                                       const QHash<QString, QString>& initialSecrets)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_hint = makeLabel(tr("For anything else that belongs to this entry, for example a PIN, a security question or a "
                          "customer number."),
                       this,
                       QStringLiteral("infoText"));
    m_hint->setObjectName(QStringLiteral("customFieldsHint"));
    layout->addWidget(m_hint);
    auto* controls = new QHBoxLayout;
    // Above the list. Without any field they stand below the explanation, see updateSelection()
    m_buttons = new QWidget(this);
    m_buttons->setObjectName(QStringLiteral("customFieldButtons"));
    auto* buttons = new QHBoxLayout(m_buttons);
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(6);
    auto* add = new QPushButton(tr("Add field"), m_buttons);
    add->setObjectName(QStringLiteral("customFieldAdd"));
    add->setProperty("role", QStringLiteral("subtleAction"));
    m_remove = new QPushButton(tr("Remove"), m_buttons);
    m_remove->setProperty("role", QStringLiteral("subtleAction"));
    m_remove->setObjectName(QStringLiteral("customFieldRemove"));
    m_up = new QPushButton(tr("Move up"), this);
    m_up->setProperty("role", QStringLiteral("subtleAction"));
    m_down = new QPushButton(tr("Move down"), this);
    m_down->setProperty("role", QStringLiteral("subtleAction"));
    buttons->addWidget(add);
    buttons->addWidget(m_remove);
    buttons->addStretch();
    layout->addWidget(m_buttons);
    controls->addWidget(m_up);
    controls->addWidget(m_down);
    controls->addStretch();
    m_body = new QWidget(this);
    auto* body = new QHBoxLayout(m_body);
    body->setContentsMargins(0, 0, 0, 0);
    // The list lies between the upper edge of the name and the lower edge of the last line, see alignList()
    m_side = new QWidget(m_body);
    m_side->setMinimumWidth(180);
    m_side->setMaximumWidth(230);
    auto* listFrame = new ListFrame(m_side);
    m_listFrame = listFrame;
    listFrame->setObjectName(QStringLiteral("customFieldsListFrame"));
    auto* listFrameLayout = new QVBoxLayout(listFrame);
    listFrameLayout->setContentsMargins(4, 4, 4, 4);
    listFrameLayout->setSpacing(0);

    m_fields = new QListWidget(listFrame);
    m_fields->setObjectName(QStringLiteral("customFieldsList"));
    m_fields->setFrameShape(QFrame::NoFrame);
    m_fields->viewport()->setAutoFillBackground(false);
    m_fields->setItemDelegate(new CustomFieldListDelegate(m_fields));
    m_fields->setUniformItemSizes(true);
    m_fields->setSpacing(2);
    m_fields->setMouseTracking(true);
    m_fields->viewport()->setMouseTracking(true);
    m_fields->setTextElideMode(Qt::ElideRight);
    m_fields->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_fields->setAccessibleName(tr("Custom fields"));
    listFrameLayout->addWidget(m_fields);
    setFocusProxy(m_fields);
    body->addWidget(m_side, 2);
    m_side->installEventFilter(this);
    m_forms = new QStackedWidget(m_body);
    m_forms->addWidget(new QWidget(m_forms)); // Shown for a moment while nothing is selected
    m_formSide = new QVBoxLayout;
    m_formSide->setContentsMargins(0, 0, 0, 0);
    m_formSide->addWidget(m_forms);
    body->addLayout(m_formSide, 3);
    layout->addWidget(m_body, 1);
    layout->addLayout(controls);

    for (const auto& field : fields) {
        if (field.custom) {
            appendField(&field, field.protectedValue ? initialSecrets.value(field.key) : QString());
        }
    }

    connect(add, &QPushButton::clicked, this, [this] { appendField(); });
    connect(m_remove, &QPushButton::clicked, this, &CustomFieldsEditor::removeField);
    connect(m_up, &QPushButton::clicked, this, [this] { moveField(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { moveField(1); });
    connect(m_fields, &QListWidget::currentItemChanged, this, &CustomFieldsEditor::updateSelection);
    m_fields->setCurrentRow(0);
    updateSelection();
}

CustomFieldsEditor::~CustomFieldsEditor()
{
    clearSecrets();
}

void CustomFieldsEditor::appendField(const VaultSession::Field* field, const QString& initialSecretValue)
{
    const auto untitled = tr("Unnamed field");
    auto* form = new FieldForm(field, initialSecretValue, m_forms);
    m_forms->addWidget(form);
    form->installEventFilter(this);
    const QString displayText = field && !field->label.isEmpty() ? field->label : untitled;
    auto* item = new QListWidgetItem(displayText, m_fields);
    item->setToolTip(ModernTheme::plainToolTip(displayText));
    item->setData(Qt::UserRole, QVariant::fromValue(static_cast<QWidget*>(form)));
    connect(form->nameEditor(), &QLineEdit::textEdited, form, [this, item, untitled](const QString& name) {
        const QString nextLabel = name.trimmed().isEmpty() ? untitled : name;
        item->setText(nextLabel);
        item->setToolTip(ModernTheme::plainToolTip(nextLabel));
        markDirty();
    });
    connect(form->protectCheckBox(), &QCheckBox::toggled, this, [this] { markDirty(); });
    connect(form->plainEditor(), &QPlainTextEdit::textChanged, this, [this] { markDirty(); });
    connect(form->secretEditor(), &QLineEdit::textChanged, this, [this] { markDirty(); });
    if (!field) {
        m_fields->setCurrentItem(item);
        updateSelection();
        form->nameEditor()->setFocus();
        markDirty();
    }
}

void CustomFieldsEditor::removeField()
{
    const auto row = m_fields->currentRow();
    if (row < 0) {
        return;
    }
    auto* item = m_fields->takeItem(row);
    delete fieldForm(item);
    delete item;
    markDirty();
    updateSelection();
}

void CustomFieldsEditor::moveField(int offset)
{
    const auto row = m_fields->currentRow();
    const auto destination = row + offset;
    if (row < 0 || destination < 0 || destination >= m_fields->count()) {
        return;
    }
    auto* item = m_fields->takeItem(row);
    m_fields->insertItem(destination, item);
    m_fields->setCurrentItem(item);
    m_orderChanged = true;
    markDirty();
    updateSelection();
}

void CustomFieldsEditor::updateSelection()
{
    const auto* item = m_fields->currentItem();
    const auto row = m_fields->currentRow();
    const bool any = m_fields->count() > 0;
    m_hint->setVisible(!any);
    m_body->setVisible(any);
    m_remove->setVisible(any);
    auto* place = any ? m_side : static_cast<QWidget*>(this);
    if (m_buttons->parentWidget() != place) {
        if (any) {
            layout()->removeWidget(m_buttons);
            m_buttons->setParent(m_side);
        } else {
            static_cast<QVBoxLayout*>(layout())->insertWidget(1, m_buttons);
        }
        m_buttons->show();
        setTabOrder(m_buttons->findChildren<QPushButton*>().last(), m_fields);
    }
    m_up->setVisible(m_fields->count() > 1);
    m_down->setVisible(m_fields->count() > 1);
    m_remove->setEnabled(item);
    m_up->setEnabled(row > 0);
    m_down->setEnabled(item && row + 1 < m_fields->count());
    auto* shown = item ? static_cast<QWidget*>(fieldForm(item)) : m_forms->widget(0);
    // Only as high as the one that is shown, not as the highest of all
    for (int i = 0; i < m_forms->count(); ++i) {
        auto* page = m_forms->widget(i);
        page->setSizePolicy(QSizePolicy::Preferred, page == shown ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    }
    m_forms->setCurrentWidget(shown);
    m_forms->updateGeometry();
    if (isVisible()) {
        settleLayouts();
    }
}

bool CustomFieldsEditor::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Resize || event->type() == QEvent::Show || event->type() == QEvent::LayoutRequest) {
        QTimer::singleShot(0, this, &CustomFieldsEditor::alignList);
        alignList();
    }
    return QWidget::eventFilter(object, event);
}

void CustomFieldsEditor::alignList()
{
    const auto* item = m_fields->currentItem();
    const auto* form = item ? fieldForm(item) : nullptr;
    if (!form) {
        return;
    }
    // The buttons stand in line with the name of the first field, and need more room than that
    const int buttons = m_buttons->sizeHint().height();
    m_buttons->setGeometry(0, 0, m_side->width(), buttons);
    const int lift = std::max(0, buttons + 6 - form->nameEditor()->y());
    if (m_formSide->contentsMargins().top() != lift) {
        m_formSide->setContentsMargins(0, lift, 0, 0);
    }
    const auto* last = form->protectCheckBox();
    const int top = lift + form->nameEditor()->y();
    const int bottom = lift + last->y() + last->height();
    if (bottom > top) {
        m_listFrame->setGeometry(0, top, m_side->width(), bottom - top);
    }
}

QWidget* CustomFieldsEditor::showProblem(const VaultSession::CustomFieldEdit& refused)
{
    QListWidgetItem* found = nullptr;
    for (int row = 0; row < m_fields->count(); ++row) {
        const auto edit = fieldForm(m_fields->item(row))->edit();
        if (edit.key != refused.key || edit.originalKey != refused.originalKey) {
            continue;
        }
        found = m_fields->item(row);
        if (refused.key.trimmed().isEmpty()) {
            break; // The first one without a name, but the second one with the same name
        }
    }
    if (!found) {
        return nullptr;
    }
    m_fields->setCurrentItem(found);
    return fieldForm(found)->nameEditor();
}

void CustomFieldsEditor::markDirty()
{
    m_dirty = true;
    emit modified();
}

QList<VaultSession::CustomFieldEdit> CustomFieldsEditor::edits() const
{
    QList<VaultSession::CustomFieldEdit> result;
    for (int row = 0; row < m_fields->count(); ++row) {
        result.append(fieldForm(m_fields->item(row))->edit());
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
    for (int row = 0; row < m_fields->count(); ++row) {
        fieldForm(m_fields->item(row))->clearSecrets();
    }
}
