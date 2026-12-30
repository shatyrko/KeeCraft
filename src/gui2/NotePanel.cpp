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

#include "NotePanel.h"

#include "ModernTheme.h"
#include "NoteEdit.h"
#include "core/VaultSession.h"
#include "gui/Icons.h"

#include <QApplication>
#include <QBuffer>
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QTextBlock>
#include <QTextDocument>
#include <QTimer>

using NoteMarkdown::Kind;

#include <algorithm>

namespace
{
    constexpr const char* KindName = "kindName"; // Without the sign in front of it

    // Each style looks like itself. The keys next to it stay small, a menu would draw them the same way.
    class StyleMenu final : public QMenu
    {
    public:
        using QMenu::QMenu;

        // Room for the keys. The entries only get as wide as the least width.
        void makeRoom()
        {
            int keys = 0;
            const QFontMetrics metrics(QApplication::font("QMenu"));
            for (const auto* action : actions()) {
                keys = std::max(keys, metrics.horizontalAdvance(keysOf(action)));
            }
            setMinimumWidth(0);
            setMinimumWidth(sizeHint().width() + keys);
        }

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            QMenu::paintEvent(event);
            QPainter painter(this);
            painter.setFont(QApplication::font("QMenu"));
            painter.setPen(ModernTheme::colors(QApplication::palette()).infoText);
            for (auto* action : actions()) {
                painter.drawText(
                    actionGeometry(action).adjusted(0, 0, -12, 0), Qt::AlignRight | Qt::AlignVCenter, keysOf(action));
            }
        }

    private:
        static QString keysOf(const QAction* action)
        {
            return action->shortcut().toString(QKeySequence::NativeText);
        }
    };

    // How the last note was shown, for the next one
    bool showsSource = false;

    int kindId(Kind kind, int level = 0)
    {
        return static_cast<int>(kind) * 10 + (kind == Kind::Heading ? std::min(level, 3) : 0);
    }

    QPushButton* tool(const QString& text, const QString& icon, const QString& name, QWidget* parent)
    {
        auto* button = new QPushButton(parent);
        button->setObjectName(name);
        button->setProperty("role", QStringLiteral("iconAction"));
        button->setFixedSize(30, 30);
        button->setIconSize(QSize(17, 17));
        button->setIcon(icons()->icon(icon));
        button->setFocusPolicy(Qt::TabFocus);
        button->setToolTip(ModernTheme::plainToolTip(text));
        button->setAccessibleName(text);
        return button;
    }

    QWidget* bar(const QString& name, QWidget* parent)
    {
        auto* widget = new QWidget(parent);
        widget->setObjectName(name);
        auto* row = new QHBoxLayout(widget);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        widget->hide();
        return widget;
    }
} // namespace

NotePanel::NotePanel(bool editable, QWidget* parent)
    : QWidget(parent)
    , m_editable(editable)
    , m_toolbar(new QWidget(this))
    , m_note(new NoteEdit(editable, this))
    , m_source(new QPlainTextEdit(this))
{
    setObjectName(QStringLiteral("notePanel"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_toolbar->setObjectName(QStringLiteral("noteToolbar"));
    auto* row = new QHBoxLayout(m_toolbar);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(1);
    buildFindBar();
    buildLinkBar();
    editable ? buildEditTools(row) : buildViewTools(row);
    layout->addWidget(m_toolbar);
    layout->addWidget(m_findBar);
    layout->addWidget(m_linkBar);
    layout->addWidget(m_note);

    m_source->setObjectName(QStringLiteral("noteSource"));
    m_source->setAccessibleName(tr("Note as Markdown"));
    m_source->setReadOnly(!editable);
    m_source->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_source->setMinimumHeight(editable ? 320 : 220);
    layout->addWidget(m_source);

    m_note->setMinimumContentHeight(editable ? 300 : 160);
    m_note->setPlaceholderText(editable ? tr("Write here. “# ” makes a title, “- ” a list and “[] ” a checklist.")
                                        : tr("This note is empty. Double-click to write."));
    connect(m_note, &NoteEdit::edited, this, [this] {
        if (!m_loading) {
            emit changed();
        }
    });
    connect(m_source, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_loading) {
            emit changed();
        }
    });
    connect(m_note, &NoteEdit::ticked, this, &NotePanel::ticked);
    connect(m_note, &NoteEdit::editRequested, this, &NotePanel::editRequested);
    connect(m_note, &NoteEdit::findRequested, this, &NotePanel::openFind);
    connect(m_note, &NoteEdit::findNextRequested, this, [this](bool backwards) {
        m_findBar->isVisible() ? find(backwards) : openFind();
    });
    connect(m_note, &NoteEdit::linkRequested, this, &NotePanel::openLink);
    connect(m_note, &NoteEdit::stateChanged, this, &NotePanel::updateTools);
    if (!editable) {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed); // A short note stays together
    }
    showNote();
    updateTools();
}

bool NotePanel::isNoteType(const QString& typeName)
{
    return typeName.compare(QLatin1String("Secure Note"), Qt::CaseInsensitive) == 0
           || typeName.compare(VaultSession::tr("Secure Note"), Qt::CaseInsensitive) == 0;
}

QWidget* NotePanel::toolbar() const
{
    return m_toolbar;
}

void NotePanel::buildEditTools(QHBoxLayout* row)
{
    m_kind = new QPushButton(tr("Text"), m_toolbar);
    m_kind->setObjectName(QStringLiteral("noteKind"));
    m_kind->setProperty("role", QStringLiteral("subtleAction"));
    m_kind->setFocusPolicy(Qt::TabFocus);
    m_kind->setAccessibleName(tr("Style of the line"));
    auto* menu = new StyleMenu(m_kind);
    const auto addKind = [this, menu](const QString& name, Kind kind, int level, const QString& keys) {
        auto* action = menu->addAction(name);
        action->setShortcut(QKeySequence(keys));
        action->setShortcutContext(Qt::WidgetShortcut); // Only shown: the note itself handles the keys
        action->setShortcutVisibleInContextMenu(false);
        action->setCheckable(true);
        action->setData(kindId(kind, level));
        action->setProperty(KindName, name);
        // As it will look in the note
        if (kind == Kind::Bullet) {
            action->setText(QStringLiteral("\u2022  ") + name);
        } else if (kind == Kind::Numbered) {
            action->setText(QStringLiteral("1.  ") + name);
        } else if (kind == Kind::Check) {
            action->setText(QStringLiteral("\u2611  ") + name);
        }
        auto font = QApplication::font("QMenu");
        if (kind == Kind::Heading) {
            font.setBold(true);
            font.setPointSizeF(font.pointSizeF() * NoteEdit::headingScale(level));
        } else if (kind == Kind::Code) {
            font.setFamily(QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
        } else if (kind == Kind::Quote) {
            font.setItalic(true);
        }
        action->setFont(font);
        connect(action, &QAction::triggered, this, [this, kind, level] {
            m_note->setFocus();
            m_note->setKind(kind, level);
        });
    };
    addKind(tr("Title"), Kind::Heading, 1, QStringLiteral("Ctrl+Shift+T"));
    addKind(tr("Heading"), Kind::Heading, 2, QStringLiteral("Ctrl+Shift+H"));
    addKind(tr("Subheading"), Kind::Heading, 3, QStringLiteral("Ctrl+Shift+J"));
    addKind(tr("Text"), Kind::Text, 0, QStringLiteral("Ctrl+Shift+B"));
    addKind(tr("Code block"), Kind::Code, 0, QStringLiteral("Ctrl+Shift+M"));
    addKind(tr("Quote"), Kind::Quote, 1, QStringLiteral("Ctrl+'"));
    menu->addSeparator();
    addKind(tr("Bulleted list"), Kind::Bullet, 0, QStringLiteral("Ctrl+Shift+7"));
    addKind(tr("Numbered list"), Kind::Numbered, 0, QStringLiteral("Ctrl+Shift+9"));
    addKind(tr("Checklist"), Kind::Check, 0, QStringLiteral("Ctrl+Shift+L"));
    menu->addSeparator();
    // The buttons for these may have no room
    const auto addStyleAction = [this, menu](const QString& name, int style) {
        auto* action = menu->addAction(name, this, [this, style] {
            m_note->setFocus();
            m_note->toggleStyle(style);
        });
        auto font = QApplication::font("QMenu");
        font.setUnderline(style == NoteMarkdown::Underline);
        font.setStrikeOut(style == NoteMarkdown::Strike);
        if (style == NoteMarkdown::Code) {
            font.setFamily(QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
        }
        action->setFont(font);
    };
    addStyleAction(tr("Underline"), NoteMarkdown::Underline);
    addStyleAction(tr("Strikethrough"), NoteMarkdown::Strike);
    addStyleAction(tr("Code"), NoteMarkdown::Code);
    connect(menu, &QMenu::aboutToShow, menu, [menu] { menu->makeRoom(); });
    m_kind->setMenu(menu);
    row->addWidget(m_kind);
    row->addSpacing(6);
    m_formatTools.append(m_kind);

    const auto addStyle = [this, row](int style, const QString& text, const QString& icon, const QString& name) {
        auto* button = tool(text, icon, name, m_toolbar);
        button->setCheckable(true);
        connect(button, &QPushButton::clicked, this, [this, style] {
            m_note->setFocus();
            m_note->toggleStyle(style);
            updateTools();
        });
        row->addWidget(button);
        m_styles.insert(style, button);
        m_formatTools.append(button);
    };
    addStyle(NoteMarkdown::Bold, tr("Bold (Ctrl+B)"), QStringLiteral("ui-bold"), QStringLiteral("noteBold"));
    addStyle(NoteMarkdown::Italic, tr("Italic (Ctrl+I)"), QStringLiteral("ui-italic"), QStringLiteral("noteItalic"));
    addStyle(NoteMarkdown::Underline,
             tr("Underline (Ctrl+U)"),
             QStringLiteral("ui-underline"),
             QStringLiteral("noteUnderline"));
    addStyle(NoteMarkdown::Strike,
             tr("Strikethrough (Ctrl+Shift+X)"),
             QStringLiteral("ui-strikethrough"),
             QStringLiteral("noteStrike"));
    addStyle(NoteMarkdown::Code, tr("Code"), QStringLiteral("ui-code"), QStringLiteral("noteCode"));
    row->addSpacing(8);

    const auto addList = [this, row](Kind kind, const QString& text, const QString& icon, const QString& name) {
        auto* button = tool(text, icon, name, m_toolbar);
        button->setCheckable(true);
        connect(button, &QPushButton::clicked, this, [this, kind] {
            m_note->setFocus();
            m_note->setKind(kind);
            updateTools();
        });
        row->addWidget(button);
        m_kinds.insert(static_cast<int>(kind), button);
        m_formatTools.append(button);
    };
    addList(Kind::Check, tr("Checklist"), QStringLiteral("ui-checklist"), QStringLiteral("noteChecklist"));
    addList(Kind::Bullet, tr("Bulleted list"), QStringLiteral("ui-bullets"), QStringLiteral("noteBullets"));
    addList(Kind::Numbered, tr("Numbered list"), QStringLiteral("ui-numbers"), QStringLiteral("noteNumbers"));
    row->addSpacing(8);

    m_table = tool(tr("Table"), QStringLiteral("ui-table"), QStringLiteral("noteTable"), m_toolbar);
    connect(m_table, &QPushButton::clicked, this, [this] {
        if (!m_note->isInTable()) {
            m_note->insertNewTable();
            return;
        }
        QMenu tableMenu(m_table);
        tableMenu.addAction(tr("Add row"), m_note, &NoteEdit::addTableRow);
        tableMenu.addAction(tr("Add column"), m_note, &NoteEdit::addTableColumn);
        tableMenu.addSeparator();
        tableMenu.addAction(tr("Delete row"), m_note, &NoteEdit::removeTableRow);
        tableMenu.addAction(tr("Delete column"), m_note, &NoteEdit::removeTableColumn);
        tableMenu.addAction(tr("Delete table"), m_note, &NoteEdit::removeTable);
        tableMenu.exec(m_table->mapToGlobal(QPoint(0, m_table->height() + 4)));
        m_note->setFocus();
    });
    row->addWidget(m_table);
    m_formatTools.append(m_table);
    auto* link = tool(tr("Link (Ctrl+K)"), QStringLiteral("ui-link"), QStringLiteral("noteLink"), m_toolbar);
    connect(link, &QPushButton::clicked, this, &NotePanel::openLink);
    row->addWidget(link);
    m_formatTools.append(link);
    row->addStretch(1);
    m_sourceButton =
        tool(tr("Edit as Markdown"), QStringLiteral("ui-markdown"), QStringLiteral("noteShowSource"), m_toolbar);
    m_sourceButton->setCheckable(true);
    connect(m_sourceButton, &QPushButton::clicked, this, &NotePanel::showSource);
    row->addWidget(m_sourceButton);

    m_spareTools = {m_kinds.value(static_cast<int>(Kind::Numbered)),
                    m_kinds.value(static_cast<int>(Kind::Bullet)),
                    m_styles.value(NoteMarkdown::Strike),
                    m_styles.value(NoteMarkdown::Underline),
                    m_styles.value(NoteMarkdown::Code)};
    m_toolbar->setMinimumWidth(1);
    m_toolbar->installEventFilter(this);
}

bool NotePanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_page && event->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, &NotePanel::fitSource);
    }
    if (watched == m_toolbar && event->type() == QEvent::Resize) {
        fitTools();
    }
    return QWidget::eventFilter(watched, event);
}

void NotePanel::fitTools()
{
    // The menu has them too
    for (auto* button : std::as_const(m_spareTools)) {
        button->setVisible(true);
    }
    for (auto* button : std::as_const(m_spareTools)) {
        m_toolbar->layout()->invalidate();
        if (m_toolbar->layout()->sizeHint().width() <= m_toolbar->width()) {
            break;
        }
        button->setVisible(false);
    }
}

void NotePanel::buildViewTools(QHBoxLayout* row)
{
    row->addStretch(1);
    auto* findButton =
        tool(tr("Find in the note (Ctrl+F)"), QStringLiteral("ui-find"), QStringLiteral("noteFind"), m_toolbar);
    connect(findButton, &QPushButton::clicked, this, &NotePanel::openFind);
    row->addWidget(findButton);
    m_formatTools.append(findButton);
    m_sourceButton =
        tool(tr("Show as Markdown"), QStringLiteral("ui-markdown"), QStringLiteral("noteShowSource"), m_toolbar);
    m_sourceButton->setCheckable(true);
    connect(m_sourceButton, &QPushButton::clicked, this, &NotePanel::showSource);
    row->addWidget(m_sourceButton);
    auto* copy = tool(tr("Copy the note"), QStringLiteral("clipboard-text"), QStringLiteral("noteCopy"), m_toolbar);
    connect(copy, &QPushButton::clicked, this, &NotePanel::copyRequested);
    row->addWidget(copy);
    auto* share = tool(tr("Export"), QStringLiteral("ui-share"), QStringLiteral("noteExport"), m_toolbar);
    auto* menu = new QMenu(share);
    menu->addAction(tr("Export as Markdown…"), this, [this] { emit exportRequested(false); });
    menu->addAction(tr("Export as PDF…"), this, [this] { emit exportRequested(true); });
    share->setMenu(menu);
    row->addWidget(share);
}

void NotePanel::buildFindBar()
{
    m_findBar = bar(QStringLiteral("noteFindBar"), this);
    auto* row = static_cast<QHBoxLayout*>(m_findBar->layout());
    m_findText = new QLineEdit(m_findBar);
    m_findText->setObjectName(QStringLiteral("noteFindText"));
    m_findText->setPlaceholderText(tr("Find in the note"));
    m_findText->setAccessibleName(tr("Find in the note"));
    row->addWidget(m_findText, 1);
    m_findCount = new QLabel(m_findBar);
    m_findCount->setTextFormat(Qt::PlainText);
    m_findCount->setObjectName(QStringLiteral("noteFindCount"));
    m_findCount->setProperty("role", QStringLiteral("infoText"));
    row->addWidget(m_findCount);
    auto* previous = tool(tr("Previous (Shift+F3)"), {}, QStringLiteral("noteFindPrevious"), m_findBar);
    previous->setIcon(ModernTheme::chevron(true));
    auto* next = tool(tr("Next (F3)"), {}, QStringLiteral("noteFindNext"), m_findBar);
    next->setIcon(ModernTheme::chevron(false));
    auto* close = tool(tr("Close"), QStringLiteral("ui-close"), QStringLiteral("noteFindClose"), m_findBar);
    row->addWidget(previous);
    row->addWidget(next);
    row->addWidget(close);
    const auto closeBar = [this] {
        m_findText->clear();
        m_findBar->hide();
        m_note->setExtraSelections({});
        m_note->setFocus();
    };
    connect(m_findText, &QLineEdit::textChanged, this, [this] { find(false, true); });
    connect(m_findText, &QLineEdit::returnPressed, this, [this] { find(false); });
    connect(previous, &QPushButton::clicked, this, [this] { find(true); });
    connect(next, &QPushButton::clicked, this, [this] { find(false); });
    connect(close, &QPushButton::clicked, this, closeBar);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), m_findBar);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, closeBar);
}

void NotePanel::openFind()
{
    if (!m_note->isVisible()) {
        return;
    }
    m_findBar->show();
    const auto selected = m_note->textCursor().selectedText();
    if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator)) {
        m_findText->setText(selected);
    }
    m_findText->setFocus();
    m_findText->selectAll();
}

void NotePanel::find(bool backwards, bool fromHere)
{
    const auto text = m_findText->text();
    QList<QTextEdit::ExtraSelection> found;
    auto look = QTextCharFormat();
    const auto colors = ModernTheme::colors(QApplication::palette());
    look.setBackground(colors.selectionBg);
    if (!text.isEmpty()) {
        QTextCursor at(m_note->document());
        while (!(at = m_note->document()->find(text, at)).isNull() && found.size() < 1000) {
            found.append({at, look});
        }
    }
    int current = -1;
    if (!found.isEmpty()) {
        const auto here = m_note->textCursor();
        const int from = fromHere ? here.selectionStart() : backwards ? here.selectionStart() : here.selectionEnd();
        if (backwards) {
            current = static_cast<int>(found.size()) - 1;
            for (int i = 0; i < found.size() && found.at(i).cursor.selectionStart() < from; ++i) {
                current = i;
            }
            if (found.first().cursor.selectionStart() >= from) {
                current = static_cast<int>(found.size()) - 1;
            }
        } else {
            current = 0;
            for (int i = 0; i < found.size(); ++i) {
                if (found.at(i).cursor.selectionStart() >= from) {
                    current = i;
                    break;
                }
            }
        }
        found[current].format.setBackground(colors.accent);
        found[current].format.setForeground(colors.accentText);
        auto cursor = m_note->textCursor();
        cursor.setPosition(found.at(current).cursor.selectionStart());
        cursor.setPosition(found.at(current).cursor.selectionEnd(), QTextCursor::KeepAnchor);
        m_note->setTextCursor(cursor);
        m_note->revealCursor();
    }
    m_note->setExtraSelections(found);
    m_findCount->setText(text.isEmpty()    ? QString()
                         : found.isEmpty() ? tr("Not found")
                                           : tr("%1 of %2").arg(current + 1).arg(found.size()));
}

void NotePanel::buildLinkBar()
{
    m_linkBar = bar(QStringLiteral("noteLinkBar"), this);
    auto* row = static_cast<QHBoxLayout*>(m_linkBar->layout());
    m_linkAddress = new QLineEdit(m_linkBar);
    m_linkAddress->setObjectName(QStringLiteral("noteLinkAddress"));
    m_linkAddress->setPlaceholderText(QStringLiteral("https://example.com"));
    m_linkAddress->setAccessibleName(tr("Address of the link"));
    m_linkText = new QLineEdit(m_linkBar);
    m_linkText->setObjectName(QStringLiteral("noteLinkText"));
    m_linkText->setPlaceholderText(tr("Text"));
    m_linkText->setAccessibleName(tr("Text of the link"));
    auto* apply = new QPushButton(tr("Set link"), m_linkBar);
    apply->setObjectName(QStringLiteral("noteLinkApply"));
    apply->setProperty("role", QStringLiteral("subtleAction"));
    auto* close = tool(tr("Close"), QStringLiteral("ui-close"), QStringLiteral("noteLinkClose"), m_linkBar);
    row->addWidget(m_linkAddress, 3);
    row->addWidget(m_linkText, 2);
    row->addWidget(apply);
    row->addWidget(close);
    const auto closeBar = [this] {
        m_linkBar->hide();
        m_note->setFocus();
    };
    connect(apply, &QPushButton::clicked, this, &NotePanel::applyLink);
    connect(m_linkAddress, &QLineEdit::returnPressed, this, &NotePanel::applyLink);
    connect(m_linkText, &QLineEdit::returnPressed, this, &NotePanel::applyLink);
    connect(close, &QPushButton::clicked, this, closeBar);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), m_linkBar);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, closeBar);
}

void NotePanel::openLink()
{
    if (m_note->currentKind() == Kind::Code) {
        return;
    }
    const auto [address, text] = m_note->selectLink();
    m_linkAddress->setText(address);
    m_linkText->setText(text);
    m_linkBar->show();
    m_linkAddress->setFocus();
}

void NotePanel::applyLink()
{
    m_note->setLink(m_linkAddress->text(), m_linkText->text());
    m_linkBar->hide();
    m_note->setFocus();
}

void NotePanel::showSource(bool source)
{
    const auto text = markdown();
    showsSource = source;
    m_loading = true;
    // Only the one on the screen has the text
    source ? m_note->wipe() : m_source->clear();
    m_loading = false;
    m_findBar->hide();
    m_linkBar->hide();
    m_note->setExtraSelections({});
    showNote();
    setMarkdown(text);
    if (m_editable) {
        source ? m_source->setFocus() : m_note->setFocus();
    }
}

void NotePanel::showNote()
{
    m_note->setVisible(!m_concealed && !showsSource);
    m_source->setVisible(!m_concealed && showsSource);
    m_sourceButton->setChecked(showsSource);
    m_sourceButton->setEnabled(!m_concealed);
    for (auto* widget : std::as_const(m_formatTools)) {
        widget->setEnabled(!m_concealed && !showsSource);
    }
    if (m_reveal) {
        m_mask->setText(m_concealed ? QStringLiteral("••••••••••••") : tr("Protected note"));
        m_reveal->setText(m_concealed ? tr("Show note") : tr("Hide note"));
    }
}

// A note that is only shown as Markdown has a box down to the end of the pane
void NotePanel::fitSource()
{
    QScrollArea* scroll = nullptr;
    for (auto* parent = parentWidget(); parent && !scroll; parent = parent->parentWidget()) {
        scroll = qobject_cast<QScrollArea*>(parent);
    }
    if (m_editable || !scroll || !scroll->widget() || !m_source->isVisibleTo(this)) {
        return;
    }
    if (m_page != scroll->viewport()) {
        m_page = scroll->viewport();
        m_page->installEventFilter(this);
    }
    const int others =
        scroll->widget()->sizeHint().height()
        - m_source->sizeHint().expandedTo(m_source->minimumSize()).boundedTo(m_source->maximumSize()).height();
    const int height = std::max(220, m_page->height() - others);
    if (height != m_source->minimumHeight() || height != m_source->maximumHeight()) {
        m_source->setFixedHeight(height);
    }
}

bool NotePanel::event(QEvent* event)
{
    if (event->type() == QEvent::Show || event->type() == QEvent::LayoutRequest) {
        QTimer::singleShot(0, this, &NotePanel::fitSource);
    }
    return QWidget::event(event);
}

void NotePanel::setMarkdown(const QString& markdown)
{
    m_loading = true;
    showsSource ? m_source->setPlainText(markdown) : m_note->setMarkdown(markdown);
    m_loading = false;
    updateTools();
}

QString NotePanel::markdown() const
{
    if (m_concealed) {
        return m_secret(); // The text itself is not here while it is hidden
    }
    return m_source->isVisibleTo(this) ? m_source->toPlainText() : m_note->markdown();
}

void NotePanel::setConcealed(const std::function<QString()>& text)
{
    m_secret = text;
    m_concealed = true;
    if (!m_concealBar) {
        m_concealBar = bar(QStringLiteral("noteConcealBar"), this);
        m_mask = new QLabel(m_concealBar);
        m_mask->setTextFormat(Qt::PlainText);
        m_mask->setProperty("role", QStringLiteral("infoText"));
        m_reveal = new QPushButton(m_concealBar);
        m_reveal->setObjectName(QStringLiteral("noteReveal"));
        m_reveal->setProperty("role", QStringLiteral("subtleAction"));
        auto* row = static_cast<QHBoxLayout*>(m_concealBar->layout());
        row->addWidget(m_mask, 1);
        row->addWidget(m_reveal);
        static_cast<QVBoxLayout*>(layout())->insertWidget(layout()->indexOf(m_note), m_concealBar);
        m_concealBar->show();
        connect(m_reveal, &QPushButton::clicked, this, [this] {
            if (m_concealed) {
                const auto secret = m_secret();
                m_concealed = false;
                showNote();
                setMarkdown(secret);
            } else {
                const auto now = markdown();
                if (m_editable) {
                    m_secret = [now] { return now; };
                }
                m_concealed = true;
                wipe();
                showNote();
            }
        });
    }
    showNote();
}

void NotePanel::setTicksAllowed(bool allowed)
{
    m_note->setTicksAllowed(allowed);
}

void NotePanel::setCursorPosition(int position)
{
    if (!m_note->isVisibleTo(this)) {
        return;
    }
    auto cursor = m_note->textCursor();
    cursor.setPosition(std::clamp(position, 0, m_note->document()->characterCount() - 1));
    m_note->setFocus();
    m_note->setTextCursor(cursor);
}

void NotePanel::wipe()
{
    m_loading = true;
    m_note->wipe();
    m_source->setPlainText(QString(m_source->document()->characterCount(), QChar(u'x')));
    m_source->clear();
    m_loading = false;
}

void NotePanel::updateTools()
{
    if (!m_editable) {
        return;
    }
    const auto kind = m_note->currentKind();
    const int id = kindId(kind, m_note->currentLevel());
    const int style = m_note->currentStyle();
    for (auto it = m_styles.cbegin(); it != m_styles.cend(); ++it) {
        it.value()->setChecked(style & it.key());
    }
    for (auto it = m_kinds.cbegin(); it != m_kinds.cend(); ++it) {
        it.value()->setChecked(static_cast<int>(kind) == it.key());
        it.value()->setEnabled(!m_concealed && !showsSource && !m_note->isInTable());
    }
    m_table->setToolTip(m_note->isInTable() ? tr("Change the table") : tr("Insert a table"));
    m_kind->setEnabled(!m_concealed && !showsSource && !m_note->isInTable());
    auto name = tr("Text");
    for (auto* action : m_kind->menu()->actions()) {
        const bool current = action->data().isValid() && action->data().toInt() == id;
        action->setChecked(current);
        if (current) {
            name = action->property(KindName).toString();
        }
    }
    if (m_kind->text() != name) {
        m_kind->setText(name);
        fitTools();
    }
}

QByteArray NotePanel::pdf(const QString& title, const QString& markdown)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    QPdfWriter writer(&buffer);
    writer.setTitle(title);
    writer.setCreator(QStringLiteral("KeeWarden"));
    writer.setPageSize(QPageSize(QLocale::system().measurementSystem() == QLocale::ImperialUSSystem ? QPageSize::Letter
                                                                                                    : QPageSize::A4));
    writer.setPageMargins(QMarginsF(18, 18, 18, 18), QPageLayout::Millimeter);
    QTextDocument document;
    document.setDefaultFont(QFont(QStringLiteral("Adwaita Sans"), 11));
    document.setHtml(QStringLiteral("<h1>%1</h1>").arg(title.toHtmlEscaped())
                     + NoteMarkdown::html(NoteMarkdown::parse(markdown)));
    // Laid out like on a screen and then scaled to the paper. Otherwise the indents get lost.
    document.setUseDesignMetrics(true);
    document.setDocumentMargin(0);
    const auto page = writer.pageLayout().paintRect(QPageLayout::Inch).size();
    document.setPageSize({page.width() * qGuiApp->primaryScreen()->logicalDotsPerInchX(),
                          page.height() * qGuiApp->primaryScreen()->logicalDotsPerInchY()});
    document.print(&writer);
    return data;
}
