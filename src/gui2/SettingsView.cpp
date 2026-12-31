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

#include "SettingsView.h"

#include "autotype/AutoType.h"
#include "core/Config.h"
#include "core/Tools.h"
#include "gui/AccentColors.h"
#include "gui/Application.h"
#include "gui/ApplicationSettingsWidget.h"
#include "gui/GuiFrontend.h"
#include "gui/Icons.h"
#include "gui/MessageWidget.h"
#include "gui/dbsettings/DatabaseSettingsDialog.h"
#include "gui/widgets/ShortcutWidget.h"
#include "gui2/ModernTheme.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableView>
#include <QTimer>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <optional>

namespace
{
    constexpr int ColumnWidth = 660;

    // Some pages and parts of them only have a class name of their own. It goes first, as the form inside a part may
    // have the same object name.
    QWidget* findPart(const QWidget* root, const QString& name)
    {
        const auto widgets = root->findChildren<QWidget*>();
        const auto found = std::find_if(widgets.cbegin(), widgets.cend(), [&name](const auto* widget) {
            return name == QLatin1String(widget->metaObject()->className());
        });
        return found != widgets.cend() ? *found : root->findChild<QWidget*>(name);
    }

    bool explicitlyHidden(const QWidget* widget)
    {
        return widget->testAttribute(Qt::WA_WState_ExplicitShowHide) && widget->testAttribute(Qt::WA_WState_Hidden);
    }

    QLabel* textLabel(const QString& text, QWidget* parent, const QString& role)
    {
        auto* label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        label->setProperty("role", role);
        return label;
    }

    // The settings code switches controls and the boxes around them on and off, or hides them. A control that moved
    // out of its box follows it from afar.
    class ControlState
    {
    public:
        ControlState() = default;

        explicit ControlState(QWidget* control)
            : m_control(control)
            , m_box(control->parentWidget())
        {
            m_hidden = explicitlyHidden(control);
            for (auto* box = control->parentWidget(); box; box = box->parentWidget()) {
                // Pages are hidden while another one is open, that says nothing about their content
                if (box->inherits("QScrollArea") || qobject_cast<QStackedWidget*>(box->parentWidget())) {
                    break;
                }
                m_boxes.append(box);
            }
        }

        void watch(QObject* watcher) const
        {
            m_control->installEventFilter(watcher);
            for (const auto& box : m_boxes) {
                box->installEventFilter(watcher);
            }
        }

        // The control was hidden by the move itself
        void restore() const
        {
            m_control->setVisible(!m_hidden);
        }

        bool visible() const
        {
            return m_control && !explicitlyHidden(m_control) && !boxHidden();
        }

        bool boxHidden() const
        {
            return std::any_of(
                m_boxes.cbegin(), m_boxes.cend(), [](const auto& box) { return box && explicitlyHidden(box); });
        }

        bool boxEnabled() const
        {
            return !m_box || m_box->isEnabled();
        }

        QWidget* control() const
        {
            return m_control;
        }

    private:
        QPointer<QWidget> m_control;
        QPointer<QWidget> m_box;
        QList<QPointer<QWidget>> m_boxes;
        bool m_hidden = false;
    };

    // The color of the vault fills its button, instead of the text
    class ColorButtonText final : public QObject
    {
    public:
        explicit ColorButtonText(QAbstractButton* button)
            : QObject(button)
            , m_button(button)
            , m_text(button->text())
        {
            button->installEventFilter(this);
            update();
        }

        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::DynamicPropertyChange) {
                update();
            }
            return QObject::eventFilter(object, event);
        }

    private:
        void update()
        {
            m_button->setText(m_button->property("color").toString().isEmpty() ? m_text : QString());
        }

        QAbstractButton* m_button;
        QString m_text;
    };

    // Scrolling through the page must not change the values under the pointer
    class WheelGuard final : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            auto* widget = static_cast<QWidget*>(object);
            if (event->type() == QEvent::Wheel && !widget->hasFocus()) {
                event->ignore();
                return true;
            }
            return false;
        }
    };

    // Makes a list as high as what is in it. An empty one is a line that says so.
    class ListFit final : public QObject
    {
    public:
        ListFit(QAbstractItemView* view, int highest, const QString& emptyText, std::function<void()> onChange)
            : QObject(view)
            , m_view(view)
            , m_highest(highest)
            , m_onChange(std::move(onChange))
            , m_text(new QLabel(emptyText, view->viewport())) // security-audit-ok: only fixed texts
        {
            if (const auto* table = qobject_cast<QTableView*>(view)) {
                m_header = table->horizontalHeader()->isHidden() ? nullptr : table->horizontalHeader();
            } else if (const auto* tree = qobject_cast<QTreeView*>(view)) {
                m_header = tree->isHeaderHidden() ? nullptr : tree->header();
                connect(tree, &QTreeView::expanded, &m_timer, qOverload<>(&QTimer::start));
                connect(tree, &QTreeView::collapsed, &m_timer, qOverload<>(&QTimer::start));
            }
            m_text->setProperty("role", QStringLiteral("infoText"));
            m_text->setAlignment(Qt::AlignCenter);
            m_text->setWordWrap(true);
            m_text->setAttribute(Qt::WA_TransparentForMouseEvents);
            m_timer.setSingleShot(true);
            m_timer.setInterval(0);
            connect(&m_timer, &QTimer::timeout, this, [this] { fit(); });
            view->installEventFilter(this);
            view->viewport()->installEventFilter(this);
            fit();
        }

    protected:
        bool eventFilter(QObject*, QEvent* event) override
        {
            switch (event->type()) {
            case QEvent::Paint:
                // Some pages get their data later
                if (m_view->model() == m_model) {
                    break;
                }
                [[fallthrough]];
            case QEvent::Show:
            case QEvent::Resize:
            case QEvent::StyleChange:
            case QEvent::FontChange:
                m_timer.start();
                break;
            default:
                break;
            }
            return false;
        }

    private:
        void fit()
        {
            auto* model = m_view->model();
            if (model != m_model) {
                m_model = model;
                if (model) {
                    connect(model, &QAbstractItemModel::rowsInserted, &m_timer, qOverload<>(&QTimer::start));
                    connect(model, &QAbstractItemModel::rowsRemoved, &m_timer, qOverload<>(&QTimer::start));
                    connect(model, &QAbstractItemModel::modelReset, &m_timer, qOverload<>(&QTimer::start));
                    connect(model, &QAbstractItemModel::layoutChanged, &m_timer, qOverload<>(&QTimer::start));
                }
            }
            const bool empty = !model || !model->rowCount(m_view->rootIndex());
            if (m_header) {
                m_header->setVisible(!empty);
            }
            m_text->setVisible(empty);
            m_text->setGeometry(m_view->viewport()->rect());
            const int around = std::max(0, m_view->height() - m_view->viewport()->height());
            const int height = empty ? EmptyHeight : std::clamp(contentHeight() + around + 2, EmptyHeight, m_highest);
            if (m_view->minimumHeight() != height || m_view->maximumHeight() != height) {
                m_view->setFixedHeight(height);
            }
            if (empty != m_empty) {
                m_empty = empty;
                m_onChange();
            }
        }

        int contentHeight() const
        {
            if (const auto* table = qobject_cast<QTableView*>(m_view)) {
                return table->verticalHeader()->length();
            }
            const auto* model = m_view->model();
            const auto root = m_view->rootIndex();
            if (const auto* tree = qobject_cast<QTreeView*>(m_view)) {
                int height = 0;
                for (auto index = model->index(0, 0, root); index.isValid() && height < m_highest;
                     index = tree->indexBelow(index)) {
                    height += tree->visualRect(index).height();
                }
                return height;
            }
            const auto first = m_view->visualRect(model->index(0, 0, root));
            const auto last = m_view->visualRect(model->index(model->rowCount(root) - 1, 0, root));
            const auto* list = qobject_cast<QListView*>(m_view);
            return last.bottom() - first.top() + 1 + 2 * (list ? list->spacing() : 0);
        }

        static constexpr int EmptyHeight = 44;

        QAbstractItemView* m_view;
        QPointer<QAbstractItemModel> m_model;
        int m_highest;
        std::function<void()> m_onChange;
        QLabel* m_text;
        QHeaderView* m_header = nullptr;
        QTimer m_timer;
        std::optional<bool> m_empty;
    };
} // namespace

// One setting: its name and explanation at the left, its controls at the right. A click anywhere works the switch.
class SettingsRow final : public QWidget
{
public:
    SettingsRow(const QString& title, const QString& hint, QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("settingsRow"));
        m_layout = new QHBoxLayout(this);
        m_layout->setContentsMargins(14, 9, 14, 9);
        m_layout->setSpacing(10);
        m_texts = new QWidget(this);
        auto* texts = new QVBoxLayout(m_texts);
        texts->setContentsMargins(0, 0, 0, 0);
        texts->setSpacing(2);
        m_title = textLabel(title, this, QStringLiteral("fieldValue"));
        texts->addWidget(m_title);
        if (!hint.isEmpty()) {
            m_hint = textLabel(hint, this, QStringLiteral("infoText"));
            texts->addWidget(m_hint);
        }
        m_layout->addWidget(m_texts, 1, Qt::AlignVCenter);
        setMinimumHeight(46);
    }

    void addControl(QWidget* control)
    {
        const ControlState state(control);
        if (auto* check = qobject_cast<QCheckBox*>(control)) {
            m_switch = check;
            check->setProperty("role", QStringLiteral("switch"));
            check->setText({});
        }
        if (!qobject_cast<QPushButton*>(control) && !qobject_cast<QRadioButton*>(control)
            && !qobject_cast<QLabel*>(control)) {
            control->setAccessibleName(m_title->text());
            if (m_hint) {
                control->setAccessibleDescription(m_hint->text());
            }
        }
        if (qobject_cast<QPlainTextEdit*>(control)) {
            control->setFixedSize(WideControl, 78);
        } else if (qobject_cast<QSlider*>(control)) {
            control->setFixedWidth(170);
        } else if (qobject_cast<QLineEdit*>(control)) {
            control->setMinimumWidth(wide ? WideControl : 230);
            control->setMaximumWidth(wide ? WideControl : 330);
            control->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        } else if (qobject_cast<QComboBox*>(control)) {
            control->setMaximumWidth(300);
        } else if (auto* label = qobject_cast<QLabel*>(control)) {
            label->setProperty("role", QStringLiteral("infoText"));
            label->setWordWrap(true);
            label->setMaximumWidth(330);
            label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        }
        if (qobject_cast<QComboBox*>(control) || qobject_cast<QAbstractSpinBox*>(control)) {
            control->setFocusPolicy(Qt::StrongFocus);
            control->installEventFilter(new WheelGuard(control));
        }
        // Controls that shared a box still do, so that they come and go together and radio buttons know each other
        auto& holder = m_holders[control->parentWidget()];
        if (!holder) {
            holder = new QWidget(this);
            auto* layout = new QHBoxLayout(holder);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(10);
            m_layout->addWidget(holder, 0, Qt::AlignVCenter);
        }
        holder->layout()->addWidget(control);
        static_cast<QHBoxLayout*>(holder->layout())->setAlignment(control, Qt::AlignVCenter);
        state.watch(this);
        state.restore();
        m_states.append(state);
    }

    void setFirst(bool first)
    {
        if (m_first != first) {
            m_first = first;
            update();
        }
    }

    // Whether anything is left to see here
    bool refresh()
    {
        bool visible = false;
        bool enabled = false;
        for (const auto& state : std::as_const(m_states)) {
            visible |= state.visible();
            enabled |= state.boxEnabled();
            state.control()->parentWidget()->setVisible(!state.boxHidden());
        }
        visible &= !when || when();
        setEnabled(enabled);
        setVisible(visible);
        const bool usable = std::any_of(m_states.cbegin(), m_states.cend(), [](const ControlState& state) {
            return state.control() && state.control()->isEnabled() && state.visible();
        });
        m_title->setEnabled(usable);
        if (m_hint) {
            m_hint->setEnabled(usable);
        }
        return visible;
    }

    std::function<void()> onChange;
    std::function<bool()> when;
    bool wide = false;

protected:
    bool eventFilter(QObject* object, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::EnabledChange:
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
            if (!m_refreshing && onChange) {
                m_refreshing = true;
                onChange();
                m_refreshing = false;
            }
            break;
        default:
            break;
        }
        return QWidget::eventFilter(object, event);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        event->setAccepted(m_switch != nullptr);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (m_switch && m_switch->isEnabled() && event->button() == Qt::LeftButton && rect().contains(event->pos())) {
            m_switch->click();
        }
    }

    void paintEvent(QPaintEvent*) override
    {
        if (!m_first) {
            QPainter painter(this);
            painter.fillRect(14, 0, width() - 14, 1, ModernTheme::colors(QApplication::palette()).divider);
        }
    }

private:
    static constexpr int WideControl = 400;

    QHBoxLayout* m_layout = nullptr;
    QWidget* m_texts = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_hint = nullptr;
    QCheckBox* m_switch = nullptr;
    QList<ControlState> m_states;
    QHash<QWidget*, QWidget*> m_holders; // By the box the controls came from
    bool m_first = true;
    bool m_refreshing = false;
};

// A group of rows, that disappears with its title when none of them applies on this computer
class SettingsCard final : public QFrame
{
public:
    SettingsCard(const QString& title, QVBoxLayout* page)
        : QFrame(page->parentWidget())
    {
        setObjectName(QStringLiteral("settingsCard"));
        if (!title.isEmpty()) {
            m_title = textLabel(title, page->parentWidget(), QStringLiteral("sectionHeader"));
            m_title->setContentsMargins(4, 10, 0, 0);
            page->addWidget(m_title);
        }
        m_layout = new QVBoxLayout(this);
        m_layout->setContentsMargins(1, 1, 1, 1);
        m_layout->setSpacing(0);
        page->addWidget(this);
    }

    void addRow(SettingsRow* row)
    {
        m_layout->addWidget(row);
        m_rows.append(row);
        row->onChange = [this] { refresh(); };
    }

    void refresh()
    {
        bool any = false;
        for (auto* row : std::as_const(m_rows)) {
            if (row->refresh()) {
                row->setFirst(!any);
                any = true;
            }
        }
        setVisible(any);
        if (m_title) {
            m_title->setVisible(any);
        }
    }

private:
    QLabel* m_title = nullptr;
    QVBoxLayout* m_layout = nullptr;
    QList<SettingsRow*> m_rows;
};

SettingsView::SettingsView(EditWidget* settings)
    : QWidget(settings)
    , m_settings(settings)
{
    setObjectName(QStringLiteral("settingsView"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_columns = new QSplitter(this);
    m_columns->setObjectName(QStringLiteral("settingsColumns"));
    m_columns->setHandleWidth(1);
    m_columns->setChildrenCollapsible(false);
    layout->addWidget(m_columns);

    auto* sidebar = new QWidget(m_columns);
    sidebar->setObjectName(QStringLiteral("sidebarPane"));
    sidebar->setAttribute(Qt::WA_StyledBackground);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(10, 4, 10, 10);
    m_categories = new QListWidget(sidebar);
    m_categories->setObjectName(QStringLiteral("settingsCategories"));
    m_categories->setFrameShape(QFrame::NoFrame);
    m_categories->setItemDelegate(new SidebarDelegate(m_categories));
    m_categories->setMouseTracking(true);
    m_categories->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_categories->setAccessibleName(tr("Categories"));
    sidebarLayout->addWidget(m_categories);

    auto* pane = new QWidget(m_columns);
    pane->setObjectName(QStringLiteral("settingsPane"));
    pane->setAttribute(Qt::WA_StyledBackground);
    auto* paneLayout = new QVBoxLayout(pane);
    paneLayout->setContentsMargins(0, 0, 0, 0);
    paneLayout->setSpacing(0);
    if (auto* message =
            settings->findChild<MessageWidget*>(QStringLiteral("messageWidget"), Qt::FindDirectChildrenOnly)) {
        const bool hidden = explicitlyHidden(message);
        paneLayout->addWidget(message);
        message->setHidden(hidden);
    }
    m_pages = new QStackedWidget(pane);
    m_pages->setObjectName(QStringLiteral("settingsPages"));
    paneLayout->addWidget(m_pages, 1);

    m_columns->addWidget(sidebar);
    m_columns->addWidget(pane);
    m_columns->setStretchFactor(0, 0);
    m_columns->setStretchFactor(1, 1);
    m_columns->setSizes({210, 720});
    sidebar->setMinimumWidth(180);

    const bool ofApplication = qobject_cast<ApplicationSettingsWidget*>(settings) != nullptr;
    if (ofApplication) {
        buildApplicationCategories();
    } else {
        buildVaultCategories();
    }
    addLeftovers();
    for (int i = 0; i < m_pages->count(); ++i) {
        // The room that is left over stays at the bottom
        if (auto* title = m_pages->widget(i)->findChild<QLabel*>(QStringLiteral("settingsHeading"))) {
            static_cast<QVBoxLayout*>(title->parentWidget()->layout())->addStretch(1);
        }
    }
    refreshCards();

    if (auto* buttons = settings->findChild<QDialogButtonBox*>(QStringLiteral("buttonBox"))) {
        auto* row = new QHBoxLayout;
        row->setContentsMargins(28, 10, 20, 14);
        row->addWidget(buttons);
        paneLayout->addLayout(row);
        buttons->show();
        if (auto* ok = buttons->button(QDialogButtonBox::Ok)) {
            ok->setDefault(true);
        }
    }
    for (const auto& name :
         {QStringLiteral("categoryList"), QStringLiteral("stackedWidget"), QStringLiteral("headerLabel")}) {
        if (auto* widget = settings->findChild<QWidget*>(name)) {
            widget->hide();
        }
    }
    auto* outer = static_cast<QVBoxLayout*>(settings->layout());
    for (int i = outer->count() - 1; i >= 0; --i) {
        if (outer->itemAt(i)->spacerItem()) {
            delete outer->takeAt(i);
        } else if (auto* rest = outer->itemAt(i)->layout()) {
            rest->setContentsMargins(0, 0, 0, 0);
        }
    }
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->insertWidget(0, this, 1);

    // The shortcut is only saved together with the others while it can be seen, which here is just one of the pages
    connect(settings, &EditWidget::accepted, this, [this, ofApplication] {
        if (!ofApplication) {
            // A page that could not be saved has been opened in the original
            followOriginalPage();
            return;
        }
        const auto* shortcut = m_settings->findChild<ShortcutWidget*>(QStringLiteral("autoTypeShortcutWidget"));
        if (!shortcut || explicitlyHidden(shortcut) || shortcut->isVisible() || !autoType()->isAvailable()
            || config()->hasAccessError()) {
            return;
        }
        config()->set(Config::GlobalAutoTypeKey, shortcut->key());
        config()->set(Config::GlobalAutoTypeModifiers, static_cast<int>(shortcut->modifiers()));
    });

    connect(m_categories, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);

    // At a fractional scale, a part that moves or goes away can leave a thin line behind
    m_repaint = new QTimer(this);
    m_repaint->setSingleShot(true);
    m_repaint->setInterval(30);
    connect(m_repaint, &QTimer::timeout, pane, qOverload<>(&QWidget::update));
    connect(m_pages, &QStackedWidget::currentChanged, m_repaint, qOverload<>(&QTimer::start));
    for (auto* card : m_pages->findChildren<QWidget*>(QStringLiteral("settingsCard"))) {
        card->installEventFilter(this);
    }
    m_categories->setCurrentRow(0);
    updateStyle();
}

void SettingsView::refreshCards()
{
    for (int i = 0; i < m_pages->count(); ++i) {
        for (auto* child : m_pages->widget(i)->findChildren<QWidget*>(QStringLiteral("settingsCard"))) {
            static_cast<SettingsCard*>(child)->refresh();
        }
    }
}

void SettingsView::followOriginalPage()
{
    const auto* stack = m_settings->findChild<QStackedWidget*>(QStringLiteral("stackedWidget"));
    const auto* tabs = m_settings->findChild<QTabWidget*>(QStringLiteral("securityTabWidget"));
    const auto holds = [](const QWidget* page, const QWidget* source) {
        return page && (page == source || page->isAncestorOf(source));
    };
    for (int i = 0; i < m_sources.size(); ++i) {
        const auto* source = m_sources.at(i).data();
        if (source && holds(stack->currentWidget(), source)
            && (!tabs || !tabs->isAncestorOf(source) || holds(tabs->currentWidget(), source))) {
            m_categories->setCurrentRow(i);
            return;
        }
    }
}

QSplitter* SettingsView::columns() const
{
    return m_columns;
}

QList<QWidget*> SettingsView::controlsIn(const QWidget* root)
{
    QList<QWidget*> result;
    for (auto* widget : root->findChildren<QWidget*>()) {
        const bool control = qobject_cast<QAbstractButton*>(widget) || qobject_cast<QComboBox*>(widget)
                             || qobject_cast<QAbstractSpinBox*>(widget) || qobject_cast<QLineEdit*>(widget)
                             || qobject_cast<QAbstractItemView*>(widget) || qobject_cast<QPlainTextEdit*>(widget)
                             || qobject_cast<QSlider*>(widget) || qobject_cast<MessageWidget*>(widget);
        if (!control || widget->objectName().isEmpty() || widget->objectName().startsWith(QLatin1String("qt_"))) {
            continue;
        }
        bool inner = false;
        for (auto* parent = widget->parentWidget(); parent && parent != root; parent = parent->parentWidget()) {
            inner |= qobject_cast<QComboBox*>(parent) || qobject_cast<QAbstractSpinBox*>(parent)
                     || qobject_cast<QLineEdit*>(parent) || qobject_cast<QAbstractItemView*>(parent)
                     || qobject_cast<MessageWidget*>(parent) || parent->inherits("QTabBar");
        }
        if (!inner) {
            result.append(widget);
        }
    }
    return result;
}

void SettingsView::addCategory(const QString& title, const QString& iconName, const QString& page)
{
    m_source = findPart(m_settings, page);
    m_sources.append(m_source);
    auto* scroll = new QScrollArea(m_pages);
    scroll->setObjectName(QStringLiteral("detailScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setObjectName(QStringLiteral("detailViewport"));
    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("entryDetails"));
    auto* center = new QHBoxLayout(content);
    center->setContentsMargins(28, 4, 18, 20);
    auto* column = new QWidget(content);
    column->setMaximumWidth(ColumnWidth);
    center->addWidget(column, 1);
    m_page = new QVBoxLayout(column);
    m_page->setContentsMargins(0, 0, 0, 0);
    m_page->setSpacing(8);
    m_page->setAlignment(Qt::AlignTop);
    auto* heading = textLabel(title, column, QStringLiteral("entryTitle"));
    heading->setObjectName(QStringLiteral("settingsHeading"));
    heading->setContentsMargins(0, 0, 0, 4);
    m_page->addWidget(heading);
    scroll->setWidget(content);
    m_pages->addWidget(scroll);

    auto* item = new QListWidgetItem(icons()->icon(iconName), title, m_categories);
    item->setData(ModernTheme::KindRole, static_cast<int>(ModernTheme::SidebarKind::SmartFilter));
    item->setData(Qt::UserRole, iconName);
    item->setHidden(!m_source);
}

QWidget* SettingsView::take(const QString& name)
{
    return m_source ? findPart(m_source, name) : nullptr;
}

void SettingsView::addSection(const QString& title, const QList<Row>& rows)
{
    if (!m_source) {
        return;
    }
    auto* card = new SettingsCard(title, m_page);
    for (const auto& entry : rows) {
        auto* row = new SettingsRow(entry.title, entry.hint, card);
        row->wide = entry.wide;
        row->when = entry.when;
        for (const auto& name : entry.controls) {
            if (auto* control = take(name)) {
                row->addControl(control);
            }
        }
        card->addRow(row);
    }
}

void SettingsView::addNotice(const QString& name)
{
    auto* widget = take(name);
    if (!widget) {
        return;
    }
    const ControlState state(widget);
    if (auto* label = qobject_cast<QLabel*>(widget)) {
        label->setProperty("role", QStringLiteral("infoText"));
        label->setWordWrap(true);
        label->setContentsMargins(4, 0, 0, 0);
    }
    m_page->addWidget(widget);
    state.restore();
}

std::function<bool()> SettingsView::hasItems(const QString& name)
{
    // Still in its original place, or already on the page
    const QPointer<QAbstractItemView> view = [&]() -> QAbstractItemView* {
        for (const QWidget* place : {m_page ? m_page->parentWidget() : nullptr, m_source}) {
            if (auto* found = place ? place->findChild<QAbstractItemView*>(name) : nullptr) {
                return found;
            }
        }
        return nullptr;
    }();
    return [view] { return view && view->model() && view->model()->rowCount(view->rootIndex()) > 0; };
}

void SettingsView::addBlock(const QString& title,
                            const QString& name,
                            int height,
                            const QString& emptyText,
                            const std::function<bool()>& when)
{
    auto* widget = take(name);
    if (!widget) {
        return;
    }
    if (auto* box = widget->findChild<QGroupBox*>(QStringLiteral("groupBox"))) {
        box->setTitle({}); // The card has one
    }
    auto* card = new SettingsCard(title, m_page);
    auto* row = new SettingsRow({}, {}, card);
    // The whole width, without the empty title at the left
    row->layout()->setContentsMargins(height ? QMargins(4, 4, 4, 4) : QMargins(14, 10, 14, 10));
    row->layout()->itemAt(0)->widget()->hide();
    row->addControl(widget);
    widget->setAccessibleName(title);
    static_cast<QHBoxLayout*>(widget->parentWidget()->layout())->setAlignment(widget, Qt::Alignment());
    static_cast<QHBoxLayout*>(row->layout())->setAlignment(widget->parentWidget(), Qt::Alignment());
    static_cast<QHBoxLayout*>(row->layout())->setStretch(1, 1000);
    row->when = when;
    card->addRow(row);
    if (auto* view = qobject_cast<QAbstractItemView*>(widget)) {
        new ListFit(view, height, emptyText, [this] { refreshCards(); });
    }
}

void SettingsView::setButtonText(const QString& name, const QString& text)
{
    if (auto* button = qobject_cast<QAbstractButton*>(take(name))) {
        button->setAccessibleName(button->text().remove(QLatin1Char('&')));
        button->setText(text);
    }
}

void SettingsView::buildVaultCategories()
{
    addCategory(tr("General"), QStringLiteral("configure"), QStringLiteral("DatabaseSettingsWidgetGeneral"));
    addSection({},
               {{tr("Name"), {}, {QStringLiteral("dbNameEdit")}},
                {tr("Description"), {}, {QStringLiteral("dbDescriptionEdit")}},
                {tr("Default username"), tr("New entries start with it."), {QStringLiteral("defaultUsernameEdit")}}});
    setButtonText(QStringLiteral("dbPublicColorButton"), tr("Choose…"));
    setButtonText(QStringLiteral("dbPublicIconButton"), tr("Choose…"));
    for (const auto& name : {QStringLiteral("dbPublicColorButton"), QStringLiteral("dbPublicIconButton")}) {
        if (auto* button = take(name)) {
            button->setMinimumWidth(80);
            button->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
            button->setProperty("iconSize", QSize(18, 18));
        }
    }
    if (auto* button = qobject_cast<QAbstractButton*>(take(QStringLiteral("dbPublicColorButton")))) {
        new ColorButtonText(button);
    }
    addSection(tr("On the unlock page"),
               {{tr("Name shown there"),
                 tr("This name, the color and the icon are not encrypted. Anyone who has the file can read them."),
                 {QStringLiteral("dbPublicName")}},
                {tr("Color"), {}, {QStringLiteral("dbPublicColorClearButton"), QStringLiteral("dbPublicColorButton")}},
                {tr("Icon"), {}, {QStringLiteral("dbPublicIconClearButton"), QStringLiteral("dbPublicIconButton")}}});
    addSection(tr("Deleted and changed entries"),
               {{tr("Use a recycle bin"),
                 tr("Deleted entries go there first."),
                 {QStringLiteral("recycleBinEnabledCheckBox")}},
                {tr("Limit the number of old versions"),
                 tr("Of each entry. The oldest ones are removed when you save."),
                 {QStringLiteral("historyMaxItemsSpinBox"), QStringLiteral("historyMaxItemsCheckBox")}},
                {tr("Limit the size of old versions"),
                 tr("Of each entry. The oldest ones are removed when you save."),
                 {QStringLiteral("historyMaxSizeSpinBox"), QStringLiteral("historyMaxSizeCheckBox")}}});
    addSection(tr("The file"),
               {{tr("Compress it"), tr("Recommended."), {QStringLiteral("compressionCheckbox")}},
                {tr("Wait before saving by itself"),
                 tr("Since the last change."),
                 {QStringLiteral("autosaveDelaySpinBox"), QStringLiteral("autosaveDelayCheckBox")}}});

    addCategory(tr("Password and Keys"),
                QStringLiteral("database-change-key"),
                QStringLiteral("DatabaseSettingsWidgetDatabaseKey"));
    addBlock(tr("Password"), QStringLiteral("PasswordEditWidget"));
    setButtonText(QStringLiteral("additionalKeyOptionsToggle"), tr("Add…"));
    addSection(tr("More protection"),
               {{tr("Key file or security key"),
                 tr("Needed in addition to the password to open the vault."),
                 {QStringLiteral("additionalKeyOptionsToggle")}}});
    addBlock(tr("Key file"), QStringLiteral("KeyFileEditWidget"));
    addBlock(tr("Security key"), QStringLiteral("YubiKeyEditWidget"));

    addCategory(tr("Encryption"), QStringLiteral("ui-shield"), QStringLiteral("DatabaseSettingsWidgetEncryption"));
    if (auto* tabs = qobject_cast<QTabWidget*>(take(QStringLiteral("encryptionSettingsTabWidget")))) {
        addSection({},
                   {{tr("File format"),
                     tr("Keep the recommended one, unless another program cannot open the vault."),
                     {QStringLiteral("compatibilitySelection")}}});
        addNotice(QStringLiteral("formatCannotBeChanged"));

        // The original has two tabs, and saves the values of the one that is open
        auto* mode = new QComboBox(tabs->parentWidget());
        mode->setObjectName(QStringLiteral("encryptionMode"));
        mode->addItem(tr("By the time it takes"));
        mode->addItem(tr("With exact values"));
        const auto* exactPage = take(QStringLiteral("advancedTab"));
        const auto exact = [tabs, exactPage] { return tabs->currentWidget() == exactPage; };
        const auto simple = [exact] { return !exact(); };
        const auto showMode = [this, mode, exact] {
            mode->setCurrentIndex(exact() ? 1 : 0);
            refreshCards();
        };
        mode->setCurrentIndex(exact() ? 1 : 0);
        connect(tabs, &QTabWidget::currentChanged, this, showMode);
        connect(mode, &QComboBox::activated, tabs, [tabs, exactPage](int index) {
            const int page = tabs->indexOf(exactPage);
            tabs->setCurrentIndex(index == 1 ? page : 1 - page);
        });
        addSection(tr("Protection against guessing the password"),
                   {{tr("Set the strength"),
                     tr("Every attempt to open the vault takes some work. The more, the harder it is to guess."),
                     {QStringLiteral("encryptionMode")}},
                    {tr("Time to open the vault"),
                     tr("Longer is safer, and it is what you wait each time."),
                     {QStringLiteral("minTimeLabel"),
                      QStringLiteral("decryptionTimeSlider"),
                      QStringLiteral("maxTimeLabel"),
                      QStringLiteral("decryptionTimeValueLabel")},
                     false,
                     simple},
                    {tr("Encryption"), {}, {QStringLiteral("algorithmComboBox")}, false, exact},
                    {tr("Key derivation"), {}, {QStringLiteral("kdfComboBox")}, false, exact},
                    {tr("Rounds"),
                     {},
                     {QStringLiteral("transformBenchmarkButton"), QStringLiteral("transformRoundsSpinBox")},
                     false,
                     exact},
                    {tr("Memory"), {}, {QStringLiteral("memorySpinBox")}, false, exact},
                    {tr("Threads"), {}, {QStringLiteral("parallelismSpinBox")}, false, exact}});
    }

    addCategory(tr("Remote Sync"), QStringLiteral("remote-sync"), QStringLiteral("DatabaseSettingsWidgetRemote"));
    addNotice(QStringLiteral("messageWidget"));
    addBlock(tr("Saved commands"),
             QStringLiteral("settingsListWidget"),
             150,
             tr("No commands yet. Fill in the fields below and save them."));
    setButtonText(QStringLiteral("saveSettingsButton"), tr("Save Command"));
    addSection(
        tr("Command"),
        {{tr("Name"), {}, {QStringLiteral("nameLineEdit")}, true},
         {tr("Selected command"), {}, {QStringLiteral("removeSettingsButton"), QStringLiteral("saveSettingsButton")}}});
    addSection(tr("Download"),
               {{tr("Command"), {}, {QStringLiteral("downloadCommand")}, true},
                {tr("Input"), tr("Typed into the command."), {QStringLiteral("inputForDownload")}, true},
                {tr("Give up after"),
                 {},
                 {QStringLiteral("testDownloadCommandButton"), QStringLiteral("downloadTimeoutSec")}}});
    addSection(tr("Upload"),
               {{tr("Command"), {}, {QStringLiteral("uploadCommand")}, true},
                {tr("Input"), tr("Typed into the command."), {QStringLiteral("inputForUpload")}, true},
                {tr("Give up after"), {}, {QStringLiteral("uploadTimeoutSec")}}});

    addCategory(tr("Browser"), QStringLiteral("ui-globe"), QStringLiteral("DatabaseSettingsWidgetBrowser"));
    addNotice(QStringLiteral("warningWidget"));
    setButtonText(QStringLiteral("removeSharedEncryptionKeys"), tr("Disconnect"));
    setButtonText(QStringLiteral("removeStoredPermissions"), tr("Forget"));
    setButtonText(QStringLiteral("refreshDatabaseID"), tr("Renew"));
    addSection({},
               {{tr("Disconnect all browsers"),
                 tr("Each of them has to be connected to this vault again."),
                 {QStringLiteral("removeSharedEncryptionKeys")}},
                {tr("Forget what websites may do"),
                 tr("The permissions that were saved in the entries."),
                 {QStringLiteral("removeStoredPermissions")}},
                {tr("Renew the ID of this vault"),
                 tr("Browsers recognize the vault by it. Useful after copying the file."),
                 {QStringLiteral("refreshDatabaseID")}}});
    addBlock(
        tr("Connected browsers"), QStringLiteral("customDataTable"), 170, tr("No browser is connected to this vault."));
    addSection({},
               {{tr("Selected browser"),
                 {},
                 {QStringLiteral("removeCustomDataButton")},
                 false,
                 hasItems(QStringLiteral("customDataTable"))}});

    addCategory(tr("KeeShare"), QStringLiteral("ui-share"), QStringLiteral("DatabaseSettingsWidgetKeeShare"));
    addBlock(tr("Shared folders"),
             QStringLiteral("sharedGroupsView"),
             260,
             tr("No folder is shared. Sharing is set up when editing a folder."));

    addCategory(tr("Secret Service"), QStringLiteral("ui-vault"), QStringLiteral("DatabaseSettingsWidgetFdoSecrets"));
    addNotice(QStringLiteral("warningWidget"));
    setButtonText(QStringLiteral("radioDonotExpose"), tr("Nothing"));
    setButtonText(QStringLiteral("radioExpose"), tr("One folder"));
    addSection({},
               {{tr("Other apps can see"),
                 tr("Through the Secret Service of the desktop."),
                 {QStringLiteral("radioDonotExpose"), QStringLiteral("radioExpose")}}});
    const QPointer<QAbstractButton> expose =
        m_page->parentWidget()->findChild<QAbstractButton*>(QStringLiteral("radioExpose"));
    addBlock(tr("Folder"), QStringLiteral("selectGroup"), 260, {}, [expose] { return expose && expose->isChecked(); });
    if (expose) {
        connect(expose, &QAbstractButton::toggled, this, &SettingsView::refreshCards);
    }

    addCategory(
        tr("Maintenance"), QStringLiteral("hammer-wrench"), QStringLiteral("DatabaseSettingsWidgetMaintenance"));
    addBlock(tr("Own icons in this vault"),
             QStringLiteral("customIconsView"),
             260,
             tr("No own icons yet. Add them when you choose the icon of an entry."));
    const auto hasIcons = hasItems(QStringLiteral("customIconsView"));
    setButtonText(QStringLiteral("deleteButton"), tr("Delete"));
    setButtonText(QStringLiteral("purgeButton"), tr("Clean Up"));
    addSection({},
               {{tr("Selected icons"), {}, {QStringLiteral("deleteButton")}, false, hasIcons},
                {tr("Icons that no entry or folder uses"), {}, {QStringLiteral("purgeButton")}, false, hasIcons}});
}

void SettingsView::addAccentChoice()
{
    if (!m_source) {
        return;
    }
    // The original has no such setting. The box is put there first, so that it is found like the others.
    auto* box = new QWidget(m_source);
    box->setObjectName(QStringLiteral("accentColors"));
    box->setAccessibleName(tr("Accent color"));
    box->setEnabled(!config()->isManaged(Config::GUI_AccentColor));
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    for (const auto& accent : AccentColor::all()) {
        auto* button = new AccentButton(accent, box);
        button->setChecked(accent.id == AccentColor::current().id);
        layout->addWidget(button);
        // Saved with the other settings, before these are applied
        connect(m_settings, &EditWidget::accepted, button, [button, id = accent.id] {
            if (button->isChecked() && id != AccentColor::current().id && !config()->hasAccessError()) {
                config()->set(Config::GUI_AccentColor, id);
                config()->sync();
                kpxcApp->applyTheme();
            }
        });
    }
}

// The original only has the switch and the name. What the name means, and whether there is a backup, is said here.
void SettingsView::addBackupControls()
{
    auto* name = m_source ? m_source->findChild<QLineEdit*>(QStringLiteral("backupFilePath")) : nullptr;
    auto* enabled =
        m_source ? m_source->findChild<QAbstractButton*>(QStringLiteral("backupBeforeSaveCheckBox")) : nullptr;
    if (!name || !enabled) {
        return;
    }
    static const QRegularExpression time(QStringLiteral("\\.?\\{TIME(?::[^{}]*)?\\}"));

    auto* keep = new QComboBox(m_source);
    keep->setObjectName(QStringLiteral("backupKeep"));
    keep->addItems({tr("Only the version before"), tr("Every version")});
    const auto update = [keep, name, enabled] {
        const QSignalBlocker blocker(keep);
        keep->setCurrentIndex(name->text().contains(time) ? 1 : 0);
        keep->setEnabled(enabled->isChecked() && !config()->isManaged(Config::BackupFilePathPattern));
    };
    update();
    connect(name, &QLineEdit::textChanged, keep, update);
    connect(enabled, &QAbstractButton::toggled, keep, update);
    connect(keep, &QComboBox::activated, name, [name](int index) {
        auto text = name->text();
        if (index == 0) {
            text.remove(time);
        } else if (!text.contains(time)) {
            // In front of the ending: "Vault.2026-12-28_14-05-09.old.kdbx"
            static const QRegularExpression ending(QStringLiteral("(?:\\.old)?(?:\\.kdbx)?$"));
            text.insert(ending.match(text).capturedStart(), QStringLiteral(".{TIME:yyyy-MM-dd_HH-mm-ss}"));
        }
        name->setText(text);
    });

    // The newest file that such a name can stand for. Reads the saved setting, as that is what made it.
    const auto* host = GuiFrontendHost::activeHost();
    const auto* window = host ? host->window() : nullptr;
    const auto vault = window ? window->property("vaultPath").toString() : QString();
    QFileInfo newest;
    if (!vault.isEmpty()) {
        const QFileInfo file(vault);
        auto pattern = config()->get(Config::BackupFilePathPattern).toString();
        if (pattern.isEmpty()) {
            pattern = config()->getDefault(Config::BackupFilePathPattern).toString();
        }
        // A stand-in for the time, which can be anything
        const QChar anyTime(0xE000);
        static const QRegularExpression token(QStringLiteral("\\{TIME(?::[^{}]*)?\\}"));
        pattern.replace(token, anyTime);
        const QFileInfo place(file.absoluteDir(), Tools::substituteBackupFilePath(pattern, file.absoluteFilePath()));
        const auto expression = QRegularExpression::escape(place.fileName())
                                    .replace(QLatin1Char('\\') + QString(anyTime), QStringLiteral(".+"));
        const QRegularExpression names(QRegularExpression::anchoredPattern(expression));
        for (const auto& candidate : place.absoluteDir().entryInfoList(QDir::Files, QDir::Time)) {
            if (names.match(candidate.fileName()).hasMatch()
                && candidate.canonicalFilePath() != file.canonicalFilePath()) {
                newest = candidate;
                break;
            }
        }
    }

    auto* last = new QLabel(m_source);
    last->setObjectName(QStringLiteral("backupLast"));
    last->setTextFormat(Qt::PlainText);
    last->setText(vault.isEmpty()               ? tr("No vault is open")
                  : newest.filePath().isEmpty() ? tr("None yet")
                                                : QLocale().toString(newest.lastModified(), QLocale::ShortFormat));
    auto* show = new QPushButton(tr("Show in Folder"), m_source);
    show->setObjectName(QStringLiteral("backupShow"));
    show->setAutoDefault(false);
    show->setEnabled(!newest.filePath().isEmpty());
    show->setToolTip(newest.filePath());
    connect(show, &QPushButton::clicked, this, [folder = newest.absolutePath()] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    });

    const QPointer<QAction> action = window ? window->findChild<QAction*>(QStringLiteral("actionSaveBackup")) : nullptr;
    auto* now = new QPushButton(tr("Back Up…"), m_source);
    now->setObjectName(QStringLiteral("backupNow"));
    now->setAutoDefault(false);
    now->setEnabled(action && action->isEnabled());
    connect(now, &QPushButton::clicked, this, [action] {
        if (action) {
            action->trigger();
        }
    });
}

void SettingsView::addLockOnSwitch()
{
    addSwitch(QStringLiteral("lockOnSwitchCheckBox"),
              tr("Lock a vault when you switch to another"),
              Config::Security_LockDatabaseOnSwitch);
}

// A setting that the page of the classic interface does not have
void SettingsView::addSwitch(const QString& objectName, const QString& title, Config::ConfigKey key)
{
    if (!m_source) {
        return;
    }
    auto* box = new QCheckBox(m_source);
    box->setObjectName(objectName);
    box->setAccessibleName(title);
    box->setChecked(config()->get(key).toBool());
    box->setEnabled(!config()->isManaged(key));
    connect(m_settings, &EditWidget::accepted, box, [box, key] {
        if (box->isEnabled() && !config()->hasAccessError()) {
            config()->set(key, box->isChecked());
        }
    });
}

void SettingsView::buildApplicationCategories()
{
    const auto restart = tr("Takes effect after a restart.");

    addCategory(tr("General"), QStringLiteral("configure"), QStringLiteral("tabGeneral"));
    addSection(tr("Start"),
               {{tr("Open at login"), {}, {QStringLiteral("launchAtStartup")}},
                {tr("Start minimized"), {}, {QStringLiteral("systrayMinimizeOnStartup")}},
                {tr("Run only one copy of the app"),
                 tr("Opening it again brings the running window to the front."),
                 {QStringLiteral("singleInstanceCheckBox")}},
                {tr("Remember recent vaults"),
                 tr("How many of them to keep in the list."),
                 {QStringLiteral("rememberLastDatabasesSpinbox"), QStringLiteral("rememberLastDatabasesCheckBox")}},
                {tr("Reopen the vaults of last time"), {}, {QStringLiteral("openPreviousDatabasesOnStartupCheckBox")}},
                {tr("Remember key files and security keys"),
                 tr("Which ones a vault was opened with, not what is in them."),
                 {QStringLiteral("rememberLastKeyFilesCheckBox")}},
                {tr("After unlocking, show entries that expire soon"),
                 tr("The ones that expire within this time."),
                 {QStringLiteral("showExpiredEntriesOnDatabaseUnlockOffsetSpinBox"),
                  QStringLiteral("showExpiredEntriesOnDatabaseUnlockCheckBox")}},
                {tr("Check for updates once a week"), {}, {QStringLiteral("checkForUpdatesOnStartupCheckBox")}},
                {tr("Include beta versions"), {}, {QStringLiteral("checkForUpdatesIncludeBetasCheckBox")}}});
    addSection(tr("Window and tray"),
               {{tr("Minimize after unlocking"), {}, {QStringLiteral("minimizeAfterUnlockCheckBox")}},
                {tr("Closing the window only minimizes it"),
                 tr("The app keeps running until you quit it from the menu."),
                 {QStringLiteral("minimizeOnCloseCheckBox")}},
                {tr("Show an icon in the system tray"), {}, {QStringLiteral("systrayShowCheckBox")}},
                {tr("Tray icon"), {}, {QStringLiteral("trayIconAppearance")}},
                {tr("Minimize to the tray"),
                 tr("Instead of the taskbar."),
                 {QStringLiteral("systrayMinimizeToTrayCheckBox")}}});
    addSection(tr("These settings"),
               {{tr("Copy to or from a file"),
                 tr("To use the same settings on another computer."),
                 {QStringLiteral("importSettingsButton"), QStringLiteral("exportSettingsButton")}},
                {tr("Start over"), {}, {QStringLiteral("resetSettingsButton")}}});

    addCategory(tr("Appearance"), QStringLiteral("ui-appearance"), QStringLiteral("tabGeneral"));
    addAccentChoice();
    addSection({},
               {{tr("Theme"), {}, {QStringLiteral("themeComboBox")}},
                {tr("Accent color"), {}, {QStringLiteral("accentColors")}},
                {tr("Language"), restart, {QStringLiteral("languageComboBox")}},
                {tr("Text size"), {}, {QStringLiteral("fontSizeComboBox")}}});
    addSwitch(QStringLiteral("systemKeyringCheckBox"), tr("Show the system keyring"), Config::GUI_SystemKeyring);
    addSection(
        tr("Sidebar"),
        {{tr("Show the system keyring"),
          tr("The passwords of your apps and of Wi-Fi networks that this computer keeps. When it is off, the app "
             "does not read them."),
          {QStringLiteral("systemKeyringCheckBox")}}});
    addSection(tr("Entries"),
               {{tr("Color the characters of passwords"),
                 tr("Digits and symbols stand out from letters."),
                 {QStringLiteral("colorPasswordsCheckBox")}},
                {tr("Fixed-width letters in notes"), {}, {QStringLiteral("monospaceNotesCheckBox")}}});
    addSection(tr("Classic interface"),
               {{tr("Interface"), restart, {QStringLiteral("interfaceComboBox")}},
                {tr("Show the menu bar"),
                 tr("When it is hidden, the Alt key brings it up."),
                 {QStringLiteral("menubarShowCheckBox")}},
                {tr("Show the toolbar"), {}, {QStringLiteral("toolbarShowCheckBox")}},
                {tr("Let the toolbar be moved"), {}, {QStringLiteral("toolbarMovableCheckBox")}},
                {tr("Toolbar buttons"), {}, {QStringLiteral("toolButtonStyleComboBox")}}});

    addCategory(tr("Saving"), QStringLiteral("document-save"), QStringLiteral("tabGeneral"));
    addSection(tr("Save by itself"),
               {{tr("After every change"), {}, {QStringLiteral("autoSaveAfterEveryChangeCheckBox")}},
                {tr("When the vault locks"), {}, {QStringLiteral("autoSaveOnExitCheckBox")}},
                {tr("When the vault locks, also without real changes"),
                 tr("For example after you only opened or closed folders."),
                 {QStringLiteral("autoSaveNonDataChangesCheckBox")}}});
    addSection(tr("The vault file"),
               {{tr("Reload when another program changes it"),
                 tr("For example when it is synced from another device."),
                 {QStringLiteral("autoReloadOnChangeCheckBox")}},
                {tr("Save in another way"),
                 tr("May help when saving to Dropbox, Google Drive or a network folder fails."),
                 {QStringLiteral("alternativeSaveComboBox"), QStringLiteral("useAlternativeSaveCheckBox")}}});

    addCategory(tr("Backups"), QStringLiteral("view-history"), QStringLiteral("tabGeneral"));
    addBackupControls();
    addSection(
        tr("Automatic backups"),
        {{tr("Keep a backup before saving"),
          tr("Each save first copies the vault file as it was. The copy opens with the password from then."),
          {QStringLiteral("backupBeforeSaveCheckBox")}},
         {tr("What to keep"),
          tr("Older copies are never deleted for you, so “Every version” fills the folder over time."),
          {QStringLiteral("backupKeep")}},
         {tr("Where and under which name"),
          tr("Without a folder it is next to the vault. {DB_FILENAME} stands for the name of the vault and {TIME} "
             "for the current time."),
          {QStringLiteral("backupFilePath"), QStringLiteral("backupFilePathPicker")}}});
    addSection(tr("This vault"),
               {{tr("Last automatic backup"), {}, {QStringLiteral("backupLast"), QStringLiteral("backupShow")}},
                {tr("Make a backup now"),
                 tr("A copy in a place of your choice, such as a USB stick."),
                 {QStringLiteral("backupNow")}}});

    addCategory(tr("Entries"), QStringLiteral("ui-key"), QStringLiteral("tabGeneral"));
    addSection(
        tr("New and edited entries"),
        {{tr("Suggest user names and other values you used before"),
          {},
          {QStringLiteral("autocompleteSuggestionsCheckBox")}},
         {tr("Create a password for each new entry"),
          {},
          {QStringLiteral("autoGeneratePasswordForNewEntriesCheckBox")}},
         {tr("Give new entries the icon of their folder"), {}, {QStringLiteral("useGroupIconOnEntryCreationCheckBox")}},
         {tr("Ask before moving entries to the recycle bin"),
          {},
          {QStringLiteral("ConfirmMoveEntryToRecycleBinCheckBox")}},
         {tr("Stop looking for a website icon after"), {}, {QStringLiteral("faviconTimeoutSpinBox")}}});
    addSection(tr("Copying and opening"),
               {{tr("Double-click copies a field"), {}, {QStringLiteral("EnableCopyOnDoubleClickCheckBox")}},
                {tr("Double-click on a web address"), {}, {QStringLiteral("urlDoubleClickComboBox")}},
                {tr("Minimize when a web address opens"), {}, {QStringLiteral("minimizeOnOpenUrlCheckBox")}},
                {tr("Step aside after copying"),
                 tr("So that you can paste right away."),
                 {QStringLiteral("hideWindowOnCopyCheckBox")}},
                {tr("How to step aside"),
                 {},
                 {QStringLiteral("minimizeOnCopyRadioButton"), QStringLiteral("dropToBackgroundOnCopyRadioButton")}}});

    addCategory(tr("Auto-Type"), QStringLiteral("auto-type"), QStringLiteral("tabAutotype"));
    if (m_source && !autoType()->isAvailable()) {
        m_categories->item(m_categories->count() - 1)->setHidden(true);
    }
    addSection(tr("Shortcut"),
               {{tr("Type into the current window"),
                 tr("Works in every app, while the vault is open."),
                 {QStringLiteral("autoTypeShortcutWidget"),
                  QStringLiteral("autoTypeShortcutConfigureLabel"),
                  QStringLiteral("autoTypeShortcutConfigureButton")}}});
    addSection(tr("Finding the entry"),
               {{tr("Compare its title with the window"), {}, {QStringLiteral("autoTypeEntryTitleMatchCheckBox")}},
                {tr("Compare its web address with the window"), {}, {QStringLiteral("autoTypeEntryURLMatchCheckBox")}},
                {tr("Leave out expired entries"), {}, {QStringLiteral("autoTypeHideExpiredEntryCheckBox")}},
                {tr("Offer the last typed entry again for"), {}, {QStringLiteral("autoTypeRetypeTimeSpinBox")}}});
    addSection(tr("Typing"),
               {{tr("Always ask before typing"), {}, {QStringLiteral("autoTypeAskCheckBox")}},
                {tr("Do not ask when started from the main window"),
                 {},
                 {QStringLiteral("autoTypeSkipMainWindowConfirmationCheckBox")}},
                {tr("Lock the vault again afterwards"),
                 tr("If it was locked before."),
                 {QStringLiteral("autoTypeRelockDatabaseCheckBox")}},
                {tr("Wait before typing"), {}, {QStringLiteral("autoTypeStartDelaySpinBox")}},
                {tr("Pause between keys"), {}, {QStringLiteral("autoTypeDelaySpinBox")}}});
    addSection(
        tr("Wayland"),
        {{tr("Prefer desktop portals"), tr("Experimental."), {QStringLiteral("autoTypePreferDesktopPortalsCheckBox")}},
         {tr("Stay connected after typing"),
          tr("The system does not ask for permission each time."),
          {QStringLiteral("autoTypeDesktopPortalPersistConnectionCheckBox")}},
         {tr("Use the same connection for the clipboard"),
          {},
          {QStringLiteral("autoTypeDesktopPortalUseClipboardCheckBox")}},
         {tr("Remember the permission"), {}, {QStringLiteral("autoTypeDesktopPortalPersistModeComboBox")}}});

    addCategory(tr("Security"), QStringLiteral("ui-shield"), QStringLiteral("ApplicationSettingsWidgetSecurity"));
    addLockOnSwitch();
    addSection(tr("Lock the vault"),
               {{tr("After inactivity"),
                 {},
                 {QStringLiteral("lockDatabaseIdleSpinBox"), QStringLiteral("lockDatabaseIdleCheckBox")}},
                {tr("When the computer is locked or its lid closes"),
                 {},
                 {QStringLiteral("lockDatabaseOnScreenLockCheckBox")}},
                {tr("When another user signs in"), {}, {QStringLiteral("lockDatabasesOnUserSwitchCheckBox")}},
                {tr("When the window is minimized"), {}, {QStringLiteral("lockDatabaseMinimizeCheckBox")}},
                {tr("When you switch to another vault"),
                 tr("Otherwise it stays unlocked, and you can go back without its password. Locking always locks all."),
                 {QStringLiteral("lockOnSwitchCheckBox")}},
                {tr("Quick unlock"),
                 tr("Unlock again with a fingerprint or another sign-in of this computer, where it offers one."),
                 {QStringLiteral("quickUnlockCheckBox")}}});
    addSection(
        tr("Clear"),
        {{tr("Copied passwords after"),
          tr("How long something you copied from KeeWarden can be pasted. Then the clipboard is emptied."),
          {QStringLiteral("clearClipboardSpinBox"), QStringLiteral("clearClipboardCheckBox")}},
         {tr("The search after"), {}, {QStringLiteral("clearSearchSpinBox"), QStringLiteral("clearSearchCheckBox")}}});
    addSection(tr("Hide until asked"),
               {{tr("Passwords in the entry"), {}, {QStringLiteral("passwordPreviewCleartextCheckBox")}},
                {tr("Passwords while editing"), {}, {QStringLiteral("passwordsHiddenCheckBox")}},
                {tr("One-time codes"), {}, {QStringLiteral("hideTotpCheckBox")}},
                {tr("Notes"), {}, {QStringLiteral("hideNotesCheckBox")}},
                {tr("Show dots for an empty password too"),
                 tr("Nobody can see then that it is missing."),
                 {QStringLiteral("passwordShowDotsCheckBox")}}});
    addSection(tr("Privacy"),
               {{tr("Get website icons through DuckDuckGo"),
                 tr("Finds more icons, and DuckDuckGo learns which websites you ask for."),
                 {QStringLiteral("fallbackToSearch")}}});

    addCategory(tr("Browser"), QStringLiteral("ui-globe"), QStringLiteral("BrowserSettingsWidget"));
    addNotice(QStringLiteral("messageWidget"));
    addSection({},
               {{tr("Work with browsers"),
                 tr("Fills in passwords and passkeys on websites, together with a browser extension."),
                 {QStringLiteral("enableBrowserSupport")}}});
    addNotice(QStringLiteral("extensionLabel"));
    addSection(tr("Browsers"),
               {{tr("Firefox"), {}, {QStringLiteral("firefoxSupport")}},
                {tr("Google Chrome"), {}, {QStringLiteral("chromeSupport")}},
                {tr("Chromium"), {}, {QStringLiteral("chromiumSupport")}},
                {tr("Brave"), {}, {QStringLiteral("braveSupport")}},
                {tr("Vivaldi"), {}, {QStringLiteral("vivaldiSupport")}},
                {tr("Microsoft Edge"), {}, {QStringLiteral("edgeSupport")}},
                {tr("Tor Browser"), {}, {QStringLiteral("torBrowserSupport")}}});
    addNotice(QStringLiteral("snapWarningLabel"));
    addSection(
        tr("Which entries a website gets"),
        {{tr("Only the best matches"), tr("Not all entries of the whole domain."), {QStringLiteral("bestMatchOnly")}},
         {tr("Only the same scheme"),
          tr("An entry for https:// is not offered on http://."),
          {QStringLiteral("matchUrlScheme")}},
         {tr("Look in all open vaults"), {}, {QStringLiteral("searchInAllDatabases")}},
         {tr("Offer expired entries"),
          tr("Their title gets the note [expired]."),
          {QStringLiteral("allowExpiredCredentials")}},
         {tr("Fields that start with “KPH: ”"),
          tr("The extension can fill in these custom fields too."),
          {QStringLiteral("supportKphFields")}}});
    addSection(tr("Asking"),
               {{tr("Ask to unlock a locked vault"), {}, {QStringLiteral("unlockDatabase")}},
                {tr("Notify when a website asks for a password"), {}, {QStringLiteral("showNotification")}},
                {tr("Never ask before giving a password to a website"), {}, {QStringLiteral("alwaysAllowAccess")}},
                {tr("Never ask before changing an entry"), {}, {QStringLiteral("alwaysAllowUpdate")}},
                {tr("Never ask for sign-in windows of the browser"),
                 tr("Also called HTTP Basic Auth."),
                 {QStringLiteral("httpAuthPermission")}},
                {tr("Never offer to convert old KeePassHTTP settings"), {}, {QStringLiteral("noMigrationPrompt")}}});
    addNotice(QStringLiteral("advancedMessageWidget"));
    addSection(tr("Advanced"),
               {{tr("Passkeys on http://localhost"),
                 tr("Only for testing your own websites."),
                 {QStringLiteral("allowLocalhostWithPasskeys")}},
                {tr("Let the extension list all entries"),
                 tr("With title, web address and ID, whatever website is open."),
                 {QStringLiteral("allowGetDatabaseEntriesRequest")}},
                {tr("Keep the connection to browsers up to date"),
                 tr("Renews the files that tell them where this app is, each time it starts."),
                 {QStringLiteral("updateBinaryPath")}},
                {tr("Use another helper program"),
                 tr("The one between the browser and this app, keepassxc-proxy."),
                 {QStringLiteral("useCustomProxy")}},
                {tr("Helper program"),
                 {},
                 {QStringLiteral("customProxyLocation"), QStringLiteral("customProxyLocationBrowseButton")}},
                {tr("Work with one more browser"),
                 tr("One that is not in the list above."),
                 {QStringLiteral("customBrowserSupport")}},
                {tr("Works like"), {}, {QStringLiteral("browserTypeComboBox")}},
                {tr("Its settings folder"),
                 {},
                 {QStringLiteral("customBrowserLocation"), QStringLiteral("customBrowserLocationBrowseButton")}},
                {tr("ID of your own extension"), {}, {QStringLiteral("customExtensionId")}}});

    addCategory(tr("SSH Agent"), QStringLiteral("ui-terminal"), QStringLiteral("AgentSettingsWidget"));
    addNotice(QStringLiteral("sshAuthSockMessageWidget"));
    addSection({},
               {{tr("Offer SSH keys from the vault"),
                 tr("Keys of open vaults are handed to the SSH agent and taken back when the vault locks."),
                 {QStringLiteral("enableSSHAgentCheckBox")}}});
    addSection(
        tr("Agent"),
        {{tr("Program"),
          {},
          {QStringLiteral("usePageantRadioButton"),
           QStringLiteral("useOpenSSHRadioButton"),
           QStringLiteral("useBothRadioButton")}},
         {tr("Use an agent of this app"),
          tr("It stops when the app does."),
          {QStringLiteral("useManagedAgentCheckBox")}},
         {tr("Line for ~/.ssh/config"),
          tr("Makes ssh, scp and git use this agent. Sync uses it by itself."),
          {QStringLiteral("managedAgentConfigEdit"), QStringLiteral("copyManagedAgentConfigButton")}},
         {tr("Agent address in use"), tr("SSH_AUTH_SOCK"), {QStringLiteral("sshAuthSockLabel")}},
         {tr("Use another address"), {}, {QStringLiteral("sshAuthSockOverrideEdit")}},
         {tr("Security key library in use"), tr("SSH_SK_PROVIDER"), {QStringLiteral("sshSecurityKeyProviderLabel")}},
         {tr("Use another library"), {}, {QStringLiteral("sshSecurityKeyProviderOverrideEdit")}}});

    addCategory(tr("KeeShare"), QStringLiteral("ui-share"), QStringLiteral("SettingsWidgetKeeShare"));
    addSection(tr("Shared folders"),
               {{tr("Take in changes from others"), {}, {QStringLiteral("enableImportCheckBox")}},
                {tr("Give out changes to others"), {}, {QStringLiteral("enableExportCheckBox")}},
                {tr("Tell only about problems"), {}, {QStringLiteral("quietSuccessCheckBox")}}});
    addSection(tr("Your signature"),
               {{tr("Name"), tr("Others see it with what you share."), {QStringLiteral("ownCertificateSignerEdit")}},
                {tr("Fingerprint"),
                 {},
                 {QStringLiteral("ownCertificateFingerprintEdit"), QStringLiteral("generateOwnCertificateButton")}}});

    addCategory(tr("Secret Service"), QStringLiteral("ui-vault"), QStringLiteral("SettingsWidgetFdoSecrets"));
    addNotice(QStringLiteral("warningMsg"));
    addSection({},
               {{tr("Keep the passwords of other apps"),
                 tr("Takes the place of the keyring of the desktop. After you turn it on, press OK. The options below "
                    "can be changed then."),
                 {QStringLiteral("enableFdoSecretService")}}});
    addSection(tr("When an app asks"),
               {{tr("Notify when an app reads a password"), {}, {QStringLiteral("showNotification")}},
                {tr("Confirm before an app reads a password"), {}, {QStringLiteral("confirmAccessItem")}},
                {tr("Confirm before an app deletes an entry"), {}, {QStringLiteral("confirmDeleteItem")}},
                {tr("Offer to unlock the vault before a search"),
                 tr("Some apps need this to find their password."),
                 {QStringLiteral("unlockBeforeSearch")}}});
    addBlock(tr("Folders that apps can see"), QStringLiteral("tableDatabases"), 170, tr("No vault is open."));
    addBlock(tr("Connected apps"), QStringLiteral("tableClients"), 170, tr("No app is connected."));
    if (m_source) {
        // This page watches the service of the desktop while it is open. It keeps being told so by staying here, with
        // nothing left to see.
        for (auto* rest : m_source->findChildren<QWidget*>()) {
            rest->setFocusPolicy(Qt::NoFocus);
        }
        m_page->addWidget(m_source);
        m_source->setFixedHeight(0);
        m_source->show();
    }
}

void SettingsView::addLeftovers()
{
    QList<QPair<QWidget*, QWidget*>> leftovers;
    for (const auto* scroll : m_settings->findChild<QStackedWidget*>(QStringLiteral("stackedWidget"))
                                  ->findChildren<QScrollArea*>(Qt::FindDirectChildrenOnly)) {
        for (auto* control : controlsIn(scroll->widget())) {
            leftovers.append(qMakePair(control, scroll->widget()));
        }
    }
    if (!leftovers.isEmpty()) {
        addCategory(tr("Other"), QStringLiteral("ui-menu"), QStringLiteral("stackedWidget"));
        auto* card = new SettingsCard({}, m_page);
        for (const auto& [control, page] : std::as_const(leftovers)) {
            if (qobject_cast<MessageWidget*>(control)) {
                m_page->addWidget(control);
                continue;
            }
            // Its own text, or that of the label that belongs to it
            QString title;
            if (const auto* button = qobject_cast<QAbstractButton*>(control)) {
                title = button->text();
            }
            for (const auto* label : page->findChildren<QLabel*>()) {
                if (label->buddy() == control) {
                    title = label->text();
                }
            }
            auto* row = new SettingsRow(title.remove(QLatin1Char('&')), control->toolTip(), card);
            row->addControl(control);
            card->addRow(row);
        }
    }
}

void SettingsView::updateStyle()
{
    const auto c = ModernTheme::colors(QApplication::palette());
    auto css = ModernTheme::buildStylesheet(c)
               + QStringLiteral(R"(
            QWidget#settingsPane { background: %1; }
            QListWidget#settingsCategories { background: transparent; border: none; outline: 0; }
            QFrame#settingsCard { background: %2; border: 1px solid %3; border-radius: 10px; }
            QWidget#settingsRow { background: transparent; }
            QWidget#settingsRow QLabel:disabled { color: %4; }
            QCheckBox[role="switch"] { spacing: 0; background: transparent; }
            QCheckBox[role="switch"]::indicator { width: 36px; height: 22px; } /* Painted by ModernTheme */
            QDialogButtonBox { button-layout: 3; }
            QTableView, QTreeView, QListView#customIconsView, QListWidget#settingsListWidget {
                background: transparent; border: none; color: %6; gridline-color: %7; outline: 0;
            }
            QListWidget#settingsListWidget::item { padding: 6px 10px; border-radius: 6px; }
            QListWidget#settingsListWidget::item:selected { background: %8; color: %6; }
            QFrame#settingsCard QGroupBox { background: transparent; border: none; margin: 0; padding: 0; }
            QFrame#settingsCard QStackedWidget, QFrame#settingsCard QStackedWidget > QWidget { background: transparent; }
            QFrame#settingsCard QPushButton, QFrame#settingsCard QToolButton#transformBenchmarkButton {
                background: %9; border: 1px solid transparent; border-radius: 6px; padding: 4px 10px;
            }
            QFrame#settingsCard QPushButton:hover, QFrame#settingsCard QToolButton#transformBenchmarkButton:hover {
                background: %10;
            }
            QFrame#settingsCard QPushButton:focus, QFrame#settingsCard QToolButton#transformBenchmarkButton:focus {
                border-color: %5;
            }
            QFrame#settingsCard QPushButton:disabled { background: transparent; }
            QHeaderView::section { background: transparent; color: %4; border: none; padding: 4px 18px 4px 8px; }
            QHeaderView { background: transparent; }
        )")
                     .arg(ModernTheme::dialogBackground(c),
                          ModernTheme::cardBackground(c),
                          c.divider.name(QColor::HexArgb),
                          c.infoText.name(),
                          c.linkText.name(),
                          c.primaryText.name(),
                          c.divider.name(QColor::HexArgb),
                          c.selectionBg.name(QColor::HexArgb),
                          c.dark ? QStringLiteral("#34343c") : QStringLiteral("#e3e3ea"),
                          c.dark ? QStringLiteral("#3f3f49") : QStringLiteral("#d8d8e1"));
    css = ModernTheme::withoutPlates(css);
    if (css != styleSheet()) {
        setStyleSheet(css);
        for (int i = 0; i < m_categories->count(); ++i) {
            auto* item = m_categories->item(i);
            item->setIcon(icons()->icon(item->data(Qt::UserRole).toString()));
        }
    }
}

bool SettingsView::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Resize || event->type() == QEvent::Move) {
        m_repaint->start();
    }
    return QWidget::eventFilter(object, event);
}

void SettingsView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_categories->setFocus();
}

void SettingsView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_categories) {
        updateStyle();
    }
}
