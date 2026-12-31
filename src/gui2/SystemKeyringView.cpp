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

#include "SystemKeyringView.h"
#include "EntryBar.h"
#include "EntryIconButton.h"

#include "FittingLabel.h"
#include "Glass.h"
#include "InstalledApps.h"
#include "LargeTypeView.h"
#include "ModernTheme.h"
#include "ScrollFade.h"
#include "WrappingLabel.h"
#include "gui/Icons.h"

#include <QAction>
#include <QApplication>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
    const auto Masked = QStringLiteral("••••");
    constexpr int ListIconSize = 20;
    constexpr int DetailIconSize = 26;

    WrappingLabel* wrapLabel(const QString& text, QWidget* parent, const char* role)
    {
        auto* label = new WrappingLabel(text, parent);
        label->setProperty("role", QLatin1String(role));
        return label;
    }

    QPushButton* iconButton(const QString& text, QWidget* parent, const char* name, const QString& icon)
    {
        auto* button = new QPushButton(parent);
        button->setObjectName(QLatin1String(name));
        button->setProperty("role", QStringLiteral("iconAction"));
        button->setFixedSize(30, 30);
        button->setIconSize(QSize(17, 17));
        button->setFocusPolicy(Qt::TabFocus);
        button->setToolTip(text);
        button->setAccessibleName(text);
        button->setIcon(icons()->icon(icon));
        return button;
    }

    // In the color of the section
    QPixmap kindIcon(SystemKeyring::Kind kind, int size)
    {
        const auto ratio = qApp->devicePixelRatio();
        QPixmap pixmap(QSize(size, size) * ratio);
        pixmap.setDevicePixelRatio(ratio);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        ModernTheme::paintIcon(
            &painter,
            QRect(0, 0, size, size),
            icons()->icon(kind == SystemKeyring::Kind::Wifi ? QStringLiteral("ui-wifi") : QStringLiteral("ui-apps")),
            SystemKeyringView::color(kind));
        return pixmap;
    }

    // That of the app if it is known, otherwise that of the section
    QPixmap itemIcon(const SystemKeyring::Item& item, int size)
    {
        if (item.kind == SystemKeyring::Kind::App) {
            if (const auto icon = InstalledApps::icon(item.appNames); !icon.isNull()) {
                return icon.pixmap(QSize(64, 64), qApp->devicePixelRatio());
            }
        }
        return kindIcon(item.kind, size);
    }

    // With the drop of glass on the selected row, like the list of entries
    class KeyringList final : public QListWidget
    {
    public:
        using QListWidget::QListWidget;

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

    private:
        GlassDrop* m_drop = nullptr;
    };

    QHBoxLayout* addRow(QWidget* panel, QVBoxLayout* rows, const QString& name)
    {
        if (rows->count()) {
            auto* line = new QFrame(panel);
            line->setObjectName(QStringLiteral("fieldDivider"));
            line->setFrameShape(QFrame::HLine);
            line->setFixedHeight(1);
            rows->addWidget(line);
        }
        auto* row = new QHBoxLayout;
        row->setContentsMargins(0, 6, 0, 6);
        row->setSpacing(2);
        auto* label = wrapLabel(name, panel, "fieldLabel");
        label->setFixedWidth(146);
        label->setContentsMargins(0, 6, 12, 6);
        row->addWidget(label, 0, Qt::AlignTop);
        rows->addLayout(row);
        return row;
    }

    WrappingLabel* addValue(QWidget* panel, QHBoxLayout* row, const QString& text)
    {
        auto* value = wrapLabel(text, panel, "fieldValue");
        value->setContentsMargins(0, 6, 8, 6);
        row->addWidget(value, 1);
        return value;
    }
} // namespace

SystemKeyringView::SystemKeyringView(SystemKeyring* keyring, QWidget* window)
    : QObject(window)
    , m_keyring(keyring)
    , m_window(window)
    , m_listPane(new QWidget(window))
    , m_search(new QLineEdit(m_listPane))
    , m_title(new FittingLabel({}, m_listPane))
    , m_count(new QLabel(m_listPane)) // security-audit-ok: only a number is shown
    , m_unlock(new QPushButton(tr("Unlock…"), m_listPane))
    , m_list(new KeyringList(m_listPane))
    , m_delegate(new EntryListDelegate(m_list))
    , m_detail(new QScrollArea(window))
{
    // The same measures as the list of entries, so that nothing moves when changing between them
    auto* layout = new QVBoxLayout(m_listPane);
    layout->setContentsMargins(10, 12, 0, 0);
    layout->setSpacing(10);

    m_search->setObjectName(QStringLiteral("keyringSearch"));
    m_search->setAccessibleName(tr("Search the system keyring"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(icons()->icon(QStringLiteral("system-search")), QLineEdit::LeadingPosition);
    auto* searchRow = new QHBoxLayout;
    searchRow->setContentsMargins(2, 0, 12, 0);
    searchRow->addStrut(EntryBar::Height);
    searchRow->addWidget(m_search);
    layout->addLayout(searchRow);

    auto* header = new QHBoxLayout;
    header->setContentsMargins(10, 0, 18, 0);
    auto* titles = new QVBoxLayout;
    titles->setSpacing(1);
    m_title->setObjectName(QStringLiteral("keyringTitle"));
    m_title->setProperty("role", QStringLiteral("paneTitle"));
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_count->setObjectName(QStringLiteral("keyringCount"));
    m_count->setProperty("role", QStringLiteral("infoText"));
    titles->addWidget(m_title);
    titles->addWidget(m_count);
    header->addLayout(titles, 1);
    m_unlock->setObjectName(QStringLiteral("keyringUnlock"));
    m_unlock->setProperty("role", QStringLiteral("subtleAction"));
    m_unlock->setToolTip(tr("Part of the system keyring is locked. The system asks for its password."));
    header->addWidget(m_unlock);
    layout->addLayout(header);

    m_list->setObjectName(QStringLiteral("keyringList"));
    m_list->setProperty("scrollBarBeside", true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setUniformItemSizes(true);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setMouseTracking(true);
    m_list->setItemDelegate(m_delegate);
    layout->addWidget(m_list, 1);
    new ScrollFade(m_list);

    m_detail->setObjectName(QStringLiteral("keyringScroll"));
    m_detail->setWidgetResizable(true);
    m_detail->setFrameShape(QFrame::NoFrame);
    m_detail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_detail->viewport()->setObjectName(QStringLiteral("keyringViewport"));

    connect(m_search, &QLineEdit::textChanged, this, &SystemKeyringView::updateList);
    connect(m_unlock, &QPushButton::clicked, m_keyring, &SystemKeyring::unlock);
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* current) {
        m_currentId = current ? current->data(Qt::UserRole).toString() : QString();
        updateDetail();
    });
    for (const auto& key : {QKeySequence(QKeySequence::Find), QKeySequence(Qt::Key_F3)}) {
        connect(new QShortcut(key, m_listPane), &QShortcut::activated, this, [this] {
            m_search->setFocus();
            m_search->selectAll();
        });
    }
}

QColor SystemKeyringView::color(SystemKeyring::Kind kind)
{
    return kind == SystemKeyring::Kind::Wifi ? QColor(0x1f, 0x8f, 0xc4) : QColor(0x8b, 0x5c, 0xd6);
}

QWidget* SystemKeyringView::listPane() const
{
    return m_listPane;
}

QWidget* SystemKeyringView::detailPane() const
{
    return m_detail;
}

SystemKeyring::Kind SystemKeyringView::kind() const
{
    return m_kind;
}

void SystemKeyringView::setKind(SystemKeyring::Kind kind)
{
    if (m_kind != kind) {
        m_currentId.clear();
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    m_kind = kind;
    if (kind == SystemKeyring::Kind::App) {
        InstalledApps::reload(); // One can be new
    }
    rebuild();
}

void SystemKeyringView::refresh()
{
    updateList();
}

void SystemKeyringView::rebuild()
{
    updateList();
    updateDetail();
}

void SystemKeyringView::setCompactMode(bool compact)
{
    m_delegate->setCompactMode(compact);
    m_list->doItemsLayout();
}

void SystemKeyringView::hideSecrets()
{
    if (auto* reveal = m_detail->findChild<QPushButton*>(QStringLiteral("keyringReveal"))) {
        reveal->setChecked(false);
    }
}

void SystemKeyringView::clear()
{
    m_currentId.clear();
    const QSignalBlocker blockSearch(m_search);
    const QSignalBlocker blockList(m_list);
    m_search->clear();
    m_list->clear();
    delete m_detail->takeWidget();
}

const SystemKeyring::Item* SystemKeyringView::currentItem() const
{
    for (const auto& item : m_keyring->items()) {
        if (item.id == m_currentId) {
            return &item;
        }
    }
    return nullptr;
}

void SystemKeyringView::updateList()
{
    const bool wifi = m_kind == SystemKeyring::Kind::Wifi;
    m_title->setText(wifi ? tr("Wi-Fi Passwords") : tr("App Passwords"));
    m_search->setPlaceholderText(wifi ? tr("Search networks…") : tr("Search app passwords…"));
    m_unlock->setVisible(!wifi && m_keyring->hasLocked());

    const auto words = m_search->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const auto matches = [&words](const SystemKeyring::Item& item) {
        return std::all_of(words.cbegin(), words.cend(), [&item](const QString& word) {
            return item.title.contains(word, Qt::CaseInsensitive) || item.subtitle.contains(word, Qt::CaseInsensitive)
                   || std::any_of(item.fields.cbegin(), item.fields.cend(), [&word](const auto& field) {
                          return field.second.contains(word, Qt::CaseInsensitive);
                      });
        });
    };

    const auto previousId = m_currentId;
    {
        const QSignalBlocker blocker(m_list);
        m_list->clear();
        for (const auto& item : m_keyring->items()) {
            if (item.kind != m_kind || !matches(item)) {
                continue;
            }
            auto* row = new QListWidgetItem(m_list);
            row->setData(Qt::UserRole, item.id);
            row->setData(Qt::AccessibleTextRole, item.title);
            row->setData(ModernTheme::TitleRole, item.title);
            row->setData(ModernTheme::SubtitleRole, item.subtitle);
            row->setData(ModernTheme::IconPixmapRole, itemIcon(item, ListIconSize));
            if (item.id == previousId) {
                m_list->setCurrentItem(row);
            }
        }
        if (!m_list->currentItem() && m_list->count()) {
            m_list->setCurrentRow(0);
        }
        m_list->setSpacing(ModernTheme::compactView() ? 0 : 2);
        const auto* current = m_list->currentItem();
        m_currentId = current ? current->data(Qt::UserRole).toString() : QString();
    }
    const int count = m_list->count();
    if (wifi) {
        m_count->setText(count == 1 ? tr("1 network") : tr("%1 networks").arg(count));
    } else {
        m_count->setText(count == 1 ? tr("1 password") : tr("%1 passwords").arg(count));
    }
    // A password that is being looked at stays when only the search changed
    if (m_currentId != previousId || !m_detail->widget()) {
        updateDetail();
    }
}

void SystemKeyringView::updateDetail()
{
    auto* panel = new QWidget;
    panel->setObjectName(QStringLiteral("keyringDetails"));
    auto* columns = new QHBoxLayout(panel);
    columns->setContentsMargins(28, EntryBar::TopMargin, 28, 24);
    auto* column = new QWidget(panel);
    column->setMaximumWidth(720);
    columns->addWidget(column, 1);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(18);

    const auto* item = currentItem();
    if (!item) {
        const bool locked = m_kind == SystemKeyring::Kind::App && m_keyring->hasLocked();
        layout->addWidget(wrapLabel(!m_search->text().isEmpty() ? tr("Nothing found.")
                                    : locked ? tr("The system keyring is locked. Unlock it to see its passwords.")
                                             : tr("Nothing here."),
                                    column,
                                    "infoText"));
        layout->addStretch();
        m_detail->setWidget(panel);
        return;
    }

    auto* header = new QHBoxLayout;
    auto* bar = new EntryBar(column);
    auto* icon = new EntryIconButton(false, bar);
    icon->setIcon(itemIcon(*item, DetailIconSize));
    bar->setIcon(icon);
    bar->setTitle(item->title)->setObjectName(QStringLiteral("keyringItemTitle"));
    header->addWidget(bar, 1000);
    header->addStretch(1);
    layout->addLayout(header);

    auto* rows = new QVBoxLayout;
    rows->setSpacing(0);
    addSecretRow(column, rows, *item);
    for (const auto& [name, text] : item->fields) {
        auto* value = addValue(column, addRow(column, rows, name), text);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    }
    layout->addLayout(rows);

    const auto locale = QLocale::system();
    QStringList dates;
    for (const auto& [text, date] : {std::pair(tr("Last used %1"), item->lastUsed),
                                     std::pair(tr("Modified %1"), item->modified),
                                     std::pair(tr("Created %1"), item->created)}) {
        if (date.isValid()) {
            dates.append(text.arg(locale.toString(date, QLocale::ShortFormat)));
        }
    }
    if (!dates.isEmpty()) {
        layout->addWidget(wrapLabel(dates.join(QStringLiteral("    ")), column, "infoText"));
    }
    layout->addWidget(wrapLabel(
        tr("This computer keeps it, it is not in your vault. You can only view it here."), column, "infoText"));
    layout->addStretch();
    m_detail->setWidget(panel);
}

void SystemKeyringView::addSecretRow(QWidget* panel, QVBoxLayout* rows, const SystemKeyring::Item& item)
{
    auto* row = addRow(panel, rows, tr("Password"));
    if (item.kind == SystemKeyring::Kind::Wifi && item.secretGroup.isEmpty()) {
        addValue(panel, row, tr("None"));
        return;
    }
    auto* value = wrapLabel(Masked, panel, "fieldValue");
    value->setObjectName(QStringLiteral("keyringPassword"));
    value->setContentsMargins(0, 6, 8, 6);
    auto* problem = wrapLabel({}, panel, "errorText");
    problem->setObjectName(QStringLiteral("keyringProblem"));
    problem->hide();
    auto* values = new QVBoxLayout;
    values->setSpacing(0);
    values->addWidget(value);
    values->addWidget(problem);
    row->addLayout(values, 1);

    auto* large = iconButton(tr("Show Password in large type"), panel, "keyringLargeType", QStringLiteral("ui-expand"));
    auto* reveal = iconButton(tr("Reveal Password"), panel, "keyringReveal", QStringLiteral("password-show-on"));
    reveal->setCheckable(true);
    auto* copy = iconButton(tr("Copy Password"), panel, "keyringCopy", QStringLiteral("clipboard-text"));
    for (auto* button : {large, reveal, copy}) {
        row->addWidget(button, 0, Qt::AlignTop);
    }

    // Fetched every time, so it stays in memory only while it is visible
    const auto fetch = [this, item, panel, problem](const std::function<void(const QString&)>& use) {
        problem->hide();
        m_keyring->fetchSecret(item, panel, [problem, use](const SystemKeyring::Secret& secret) {
            if (secret.error.isEmpty()) {
                use(secret.text);
            } else {
                problem->setText(secret.error);
                problem->show();
            }
        });
    };
    connect(large, &QPushButton::clicked, panel, [this, fetch, title = item.title] {
        fetch([this, title](const QString& text) { LargeTypeView::open(m_window, title, tr("Password"), text); });
    });
    connect(copy, &QPushButton::clicked, panel, [this, fetch] {
        fetch([this](const QString& text) { emit copyRequested(text, tr("Password copied to clipboard.")); });
    });
    connect(reveal, &QPushButton::toggled, panel, [fetch, value, reveal, normalFont = value->font()](bool show) {
        reveal->setIcon(icons()->icon(show ? QStringLiteral("password-show-off") : QStringLiteral("password-show-on")));
        if (!show) {
            value->setTextInteractionFlags(Qt::NoTextInteraction);
            value->setFont(normalFont);
            value->setText(Masked);
            return;
        }
        fetch([value, reveal](const QString& text) {
            if (reveal->isChecked()) {
                value->setTextInteractionFlags(Qt::TextSelectableByMouse);
                value->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                value->setText(text);
            }
        });
    });
}
