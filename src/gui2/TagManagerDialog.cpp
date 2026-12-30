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

#include "TagManagerDialog.h"

#include "gui/Icons.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>

#include <algorithm>

namespace
{
    constexpr int NameRole = Qt::UserRole;
    constexpr int CountRole = Qt::UserRole + 1;
    constexpr int IconRole = Qt::UserRole + 2;
    constexpr int OwnIconRole = Qt::UserRole + 3;

    class TagDelegate final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            const auto c = ModernTheme::colors(QApplication::palette());
            const auto area = option.rect.adjusted(2, 1, -2, -1);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver)) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(option.state & QStyle::State_Selected ? c.sidebarSelectionBg : c.hoverBg);
                painter->drawRoundedRect(area, ModernTheme::RadiusControl, ModernTheme::RadiusControl);
            }
            const auto content = area.adjusted(10, 0, -12, 0);
            const QRect icon(content.left(), content.center().y() - 9, 20, 20);
            ModernTheme::drawTileIcon(painter, icon, index.data(IconRole).value<QPixmap>(), 20);

            const int count = index.data(CountRole).toInt();
            const auto entries = count == 0   ? TagManagerDialog::tr("Not used yet")
                                 : count == 1 ? TagManagerDialog::tr("1 entry")
                                              : TagManagerDialog::tr("%1 entries").arg(count);
            const int width = option.fontMetrics.horizontalAdvance(entries);
            painter->setFont(option.font);
            painter->setPen(c.infoText);
            painter->drawText(content, Qt::AlignRight | Qt::AlignVCenter, entries);
            painter->setPen(c.primaryText);
            const auto text = content.adjusted(32, 0, -width - 12, 0);
            painter->drawText(
                text,
                Qt::AlignLeft | Qt::AlignVCenter,
                option.fontMetrics.elidedText(index.data(NameRole).toString(), Qt::ElideRight, text.width()));
            painter->restore();
        }

        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
        {
            return {option.rect.width(), std::max(38, option.fontMetrics.height() + 18)};
        }
    };
} // namespace

TagManagerDialog::TagManagerDialog(Actions actions, QWidget* parent)
    : QDialog(parent)
    , m_actions(std::move(actions))
    , m_list(new QListWidget(this))
    , m_empty(new QLabel(tr("No tags yet. Make one here, or write it into an entry."), this))
    , m_new(new QPushButton(tr("New Tag…"), this))
    , m_rename(new QPushButton(tr("Rename…"), this))
    , m_icon(new QPushButton(tr("Change Icon…"), this))
    , m_reset(new QPushButton(tr("Standard Icon"), this))
    , m_remove(new QPushButton(tr("Delete…"), this))
{
    setObjectName(QStringLiteral("tagManagerDialog"));
    setProperty("modernDialog", true);
    setWindowTitle(tr("Manage Tags"));
    setMinimumSize(520, 420);
    resize(600, 520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* header = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    titles->setSpacing(2);
    auto* title = new QLabel(tr("Tags"), this);
    title->setTextFormat(Qt::PlainText);
    title->setProperty("role", QStringLiteral("entryTitle"));
    auto* hint = new QLabel(tr("Words to find entries by. Changes apply to all entries with the tag."), this);
    hint->setTextFormat(Qt::PlainText);
    hint->setProperty("role", QStringLiteral("infoText"));
    hint->setWordWrap(true);
    titles->addWidget(title);
    titles->addWidget(hint);
    header->addLayout(titles, 1);
    m_new->setProperty("role", QStringLiteral("primaryAction"));
    header->addWidget(m_new, 0, Qt::AlignTop);
    root->addLayout(header);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("fieldCard"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(6, 6, 6, 6);
    m_empty->setProperty("role", QStringLiteral("infoText"));
    m_empty->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(m_empty, 1);
    cardLayout->addWidget(m_list, 1);
    root->addWidget(card, 1);

    m_list->setObjectName(QStringLiteral("tagManagerList"));
    m_list->setAccessibleName(tr("Tags"));
    m_list->setItemDelegate(new TagDelegate(m_list));
    m_list->viewport()->setMouseTracking(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->installEventFilter(this);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    for (auto* button : {m_rename, m_icon, m_reset, m_remove}) {
        button->setProperty("role", QStringLiteral("subtleAction"));
        footer->addWidget(button);
    }
    m_remove->setProperty("role", QStringLiteral("dangerAction"));
    footer->addStretch(1);
    auto* close = new QPushButton(tr("Close"), this);
    close->setProperty("role", QStringLiteral("subtleAction"));
    close->setDefault(true);
    footer->addWidget(close);
    root->addLayout(footer);

    m_new->setObjectName(QStringLiteral("tagManagerNew"));
    m_rename->setObjectName(QStringLiteral("tagManagerRename"));
    m_icon->setObjectName(QStringLiteral("tagManagerIcon"));
    m_reset->setObjectName(QStringLiteral("tagManagerResetIcon"));
    m_remove->setObjectName(QStringLiteral("tagManagerDelete"));
    close->setObjectName(QStringLiteral("tagManagerClose"));

    connect(m_list, &QListWidget::currentRowChanged, this, &TagManagerDialog::updateButtons);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &TagManagerDialog::renameCurrent);
    connect(m_new, &QPushButton::clicked, this, [this] {
        if (const auto name = m_actions.create(); !name.isEmpty()) {
            refresh(name);
        }
    });
    connect(m_rename, &QPushButton::clicked, this, &TagManagerDialog::renameCurrent);
    connect(m_icon, &QPushButton::clicked, this, [this] {
        const auto tag = current();
        m_actions.changeIcon(tag);
        refresh(tag);
    });
    connect(m_reset, &QPushButton::clicked, this, [this] {
        const auto tag = current();
        m_actions.resetIcon(tag);
        refresh(tag);
    });
    connect(m_remove, &QPushButton::clicked, this, &TagManagerDialog::removeCurrent);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    applyStyle();
    refresh({});
    m_list->setFocus();
}

QString TagManagerDialog::current() const
{
    const auto* item = m_list->currentItem();
    return item ? item->data(NameRole).toString() : QString();
}

void TagManagerDialog::renameCurrent()
{
    const auto tag = current();
    if (tag.isEmpty()) {
        return;
    }
    const auto name = m_actions.rename(tag);
    refresh(name.isEmpty() ? tag : name);
}

void TagManagerDialog::removeCurrent()
{
    const auto tag = current();
    if (tag.isEmpty()) {
        return;
    }
    // The one that takes its place is selected next
    const int row = m_list->currentRow();
    m_actions.remove(tag);
    refresh(tag);
    if (current() != tag && m_list->count()) {
        m_list->setCurrentRow(std::min(row, m_list->count() - 1));
    }
}

void TagManagerDialog::refresh(const QString& select)
{
    m_list->clear();
    for (const auto& tag : m_actions.tags()) {
        auto* item = new QListWidgetItem(m_list);
        item->setData(NameRole, tag.name);
        item->setData(Qt::AccessibleTextRole, tag.name);
        item->setData(CountRole, tag.count);
        item->setData(IconRole, tag.icon);
        item->setData(OwnIconRole, tag.ownIcon);
        if (tag.name == select) {
            m_list->setCurrentItem(item);
        }
    }
    if (m_list->currentRow() < 0 && m_list->count()) {
        m_list->setCurrentRow(0);
    }
    m_list->setVisible(m_list->count());
    m_empty->setVisible(!m_list->count());
    updateButtons();
}

void TagManagerDialog::updateButtons()
{
    const auto* item = m_list->currentItem();
    for (auto* button : {m_rename, m_icon, m_remove}) {
        button->setEnabled(item);
    }
    m_reset->setVisible(item && item->data(OwnIconRole).toBool());
}

void TagManagerDialog::applyStyle()
{
    const auto c = ModernTheme::colors(QApplication::palette());
    setStyleSheet(ModernTheme::buildStylesheet(c)
                  + QStringLiteral("QListWidget#tagManagerList { background: transparent; border: none; }"));
    m_new->setIcon(icons()->icon(QStringLiteral("entry-new"), true, ModernTheme::onAccent(c)));
}

void TagManagerDialog::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyStyle();
        refresh(current());
    }
}

bool TagManagerDialog::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_F2) {
            renameCurrent();
            return true;
        }
        if (key == Qt::Key_Delete) {
            removeCurrent();
            return true;
        }
    }
    return QDialog::eventFilter(object, event);
}
