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

#include "NoteEdit.h"

#include "ModernTheme.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDesktopServices>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QScrollArea>
#include <QTextBlock>
#include <QTextTable>
#include <QUrl>
#include <cmath>

using namespace NoteMarkdown;

namespace
{
    enum Property
    {
        KindProperty = QTextFormat::UserProperty + 1,
        LevelProperty,
        CheckedProperty,
        LanguageProperty,
        GroupProperty,
        SourceProperty,
        ShownProperty, // What the source looks like, to notice a change
        FillerProperty, // An empty line that Qt needs around a table and the note does not have
        StyleProperty,
        LinkProperty
    };

    constexpr int ListIndent = 26;
    constexpr int QuoteIndent = 16;
    constexpr int CodeIndent = 12;
    constexpr int CheckSize = 16;

    Kind kindOf(const QTextBlock& block)
    {
        return static_cast<Kind>(block.blockFormat().intProperty(KindProperty));
    }

    bool isListKind(Kind kind)
    {
        return kind == Kind::Bullet || kind == Kind::Numbered || kind == Kind::Check;
    }

    int indentOf(Kind kind, int level)
    {
        return isListKind(kind)      ? ListIndent * (level + 1)
               : kind == Kind::Quote ? QuoteIndent * level
               : kind == Kind::Code  ? CodeIndent
                                     : 0;
    }

    QString shown(const Line& line)
    {
        auto copy = line;
        copy.source = QString();
        copy.block = 0;
        QString result;
        const auto add = [&result](const Runs& runs) {
            for (const auto& run : runs) {
                result += QString::number(run.style) + QLatin1Char(':') + run.link + QLatin1Char(':') + run.text
                          + QChar(QChar::Null);
            }
        };
        result = QString::number(int(line.kind)) + QLatin1Char(',') + QString::number(line.level)
                 + QLatin1Char(line.checked ? 'x' : ' ');
        add(line.runs);
        for (const auto& row : line.rows) {
            for (const auto& cell : row) {
                add(cell);
                result += QChar(1);
            }
            result += QChar(2);
        }
        return result;
    }

    int newGroup()
    {
        static int group = 1000000; // Apart from the numbers that parsing gives
        return ++group;
    }
} // namespace

NoteEdit::NoteEdit(bool editable, QWidget* parent)
    : QTextEdit(parent)
{
    setReadOnly(!editable);
    setAcceptRichText(false);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTabChangesFocus(false);
    setObjectName(QStringLiteral("noteText"));
    setAccessibleName(tr("Note"));
    if (!editable) {
        setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    }
    viewport()->setMouseTracking(true);
    document()->setDocumentMargin(2);
    connect(
        document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this] { fitHeight(); });
    connect(document(), &QTextDocument::contentsChanged, this, &NoteEdit::edited);
    connect(this, &QTextEdit::cursorPositionChanged, this, [this] {
        if (hasFocus()) {
            revealCursor();
        }
        emit stateChanged();
    });
    connect(this, &QTextEdit::currentCharFormatChanged, this, &NoteEdit::stateChanged);
    fitHeight();
}

void NoteEdit::revealCursor()
{
    // The page around it scrolls, not the note
    for (auto* widget = parentWidget(); widget; widget = widget->parentWidget()) {
        if (auto* scroll = qobject_cast<QScrollArea*>(widget)) {
            const auto place = viewport()->mapTo(scroll->widget(), cursorRect().center());
            scroll->ensureVisible(place.x(), place.y(), 0, 40);
            return;
        }
    }
}

void NoteEdit::setMinimumContentHeight(int height)
{
    m_minimumHeight = height;
    fitHeight();
}

void NoteEdit::fitHeight()
{
    const auto height = std::max(m_minimumHeight, static_cast<int>(std::ceil(document()->size().height())) + 4);
    if (height != minimumHeight() || height != maximumHeight()) {
        setFixedHeight(height);
    }
}

void NoteEdit::setMarkdown(const QString& markdown)
{
    m_source = markdown;
    const QSignalBlocker blocker(this);
    document()->setUndoRedoEnabled(false);
    clear();
    QTextCursor cursor(document());
    cursor.beginEditBlock();
    insertLines(cursor, parse(markdown));
    cursor.endEditBlock();
    document()->setUndoRedoEnabled(!isReadOnly());
    document()->setModified(false);
    moveCursor(QTextCursor::Start);
    fitHeight();
}

QString NoteEdit::markdown() const
{
    return document()->isModified() ? write(lines()) : m_source;
}

void NoteEdit::wipe()
{
    m_source.fill(QChar(0));
    m_source.clear();
    const QSignalBlocker blocker(this);
    document()->setUndoRedoEnabled(false);
    setPlainText(QString(document()->characterCount(), QChar(u'x')));
    clear();
}

// Formats

QTextBlockFormat NoteEdit::blockFormat(const Line& line) const
{
    QTextBlockFormat format;
    format.setProperty(KindProperty, static_cast<int>(line.kind));
    format.setProperty(LevelProperty, line.level);
    format.setProperty(CheckedProperty, line.checked);
    if (line.kind == Kind::Code) {
        format.setProperty(LanguageProperty, line.language);
        format.setProperty(GroupProperty, line.block);
    }
    if (!line.source.isNull()) {
        format.setProperty(SourceProperty, line.source);
        format.setProperty(ShownProperty, shown(line));
    }
    format.setLeftMargin(indentOf(line.kind, line.level));
    format.setTopMargin(line.kind == Kind::Heading ? 8 : 2);
    format.setBottomMargin(line.kind == Kind::Heading ? 4 : 2);
    if (line.kind == Kind::Code) {
        format.setRightMargin(CodeIndent);
        format.setTopMargin(0);
        format.setBottomMargin(0);
    }
    format.setLineHeight(118, QTextBlockFormat::ProportionalHeight);
    return format;
}

QTextCharFormat NoteEdit::charFormat(const Line& line, int style, const QString& link, bool header) const
{
    const auto colors = ModernTheme::colors(QApplication::palette());
    QTextCharFormat format;
    format.setProperty(StyleProperty, style);
    const auto size = font().pointSizeF() > 0 ? font().pointSizeF() : 10.0;
    const bool mono = line.kind == Kind::Code || (style & Code);
    if (mono) {
        format.setFontFamilies({QFontDatabase::systemFont(QFontDatabase::FixedFont).family()});
        format.setFontPointSize(size * 0.95);
    } else if (line.kind == Kind::Heading) {
        format.setFontPointSize(size * headingScale(line.level));
    }
    if ((style & Bold) || header || line.kind == Kind::Heading) {
        format.setFontWeight(line.kind == Kind::Heading || (style & Bold) ? QFont::Bold : QFont::DemiBold);
    }
    format.setFontItalic(style & Italic);
    format.setFontStrikeOut(style & Strike);
    format.setFontUnderline((style & Underline) || !link.isEmpty());
    if ((style & Code) && line.kind != Kind::Code) {
        format.setBackground(colors.pillBg);
    }
    if (line.kind == Kind::Quote || (line.kind == Kind::Check && line.checked)) {
        format.setForeground(colors.labelText);
    }
    if (!link.isEmpty()) {
        format.setProperty(LinkProperty, link);
        format.setForeground(colors.linkText);
        if (isSafeLink(link)) {
            format.setAnchor(true);
            format.setAnchorHref(link);
        }
    }
    return format;
}

qreal NoteEdit::headingScale(int level)
{
    return level == 1 ? 1.75 : level == 2 ? 1.35 : 1.12;
}

// From the note to the document

void NoteEdit::insertRuns(QTextCursor& cursor, const Line& line, bool header)
{
    static const QRegularExpression address(QStringLiteral("\\bhttps?://[^\\s<>\"]*[^\\s<>\".,;:!?)\\]']"));
    for (const auto& run : line.runs) {
        const auto format = charFormat(line, run.style, run.link, header);
        qsizetype done = 0;
        if (isReadOnly() && run.link.isEmpty() && !(run.style & Code) && line.kind != Kind::Code) {
            // An address without any marks opens too. It is no link in the note.
            for (auto matches = address.globalMatch(run.text); matches.hasNext();) {
                const auto match = matches.next();
                cursor.insertText(run.text.mid(done, match.capturedStart() - done), format);
                auto linked = charFormat(line, run.style, match.captured(), header);
                linked.clearProperty(LinkProperty);
                cursor.insertText(match.captured(), linked);
                done = match.capturedEnd();
            }
        }
        cursor.insertText(run.text.mid(done), format);
    }
}

void NoteEdit::insertTable(QTextCursor& cursor, const Line& line)
{
    const auto colors = ModernTheme::colors(QApplication::palette());
    QTextTableFormat format;
    format.setBorder(1);
    format.setBorderBrush(colors.cardBorder);
    format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    format.setBorderCollapse(true);
    format.setCellPadding(6);
    format.setCellSpacing(0);
    format.setTopMargin(4);
    format.setBottomMargin(4);
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    format.setHeaderRowCount(1);
    if (!line.source.isNull()) {
        format.setProperty(SourceProperty, line.source);
        format.setProperty(ShownProperty, shown(line));
    }
    auto* table = cursor.insertTable(static_cast<int>(line.rows.size()), static_cast<int>(line.columns.size()), format);
    for (int row = 0; row < table->rows(); ++row) {
        for (int column = 0; column < table->columns(); ++column) {
            Line cell;
            cell.runs = line.rows.at(row).value(column);
            auto inside = table->cellAt(row, column).firstCursorPosition();
            auto block = blockFormat(cell);
            if (line.columns.at(column)) {
                block.setAlignment(line.columns.at(column));
            }
            inside.setBlockFormat(block);
            inside.setBlockCharFormat(charFormat(cell, 0, {}, row == 0));
            insertRuns(inside, cell, row == 0);
        }
    }
    cursor = table->lastCursorPosition();
    cursor.movePosition(QTextCursor::NextCharacter);
}

void NoteEdit::insertLines(QTextCursor& cursor, const QList<Line>& lines)
{
    // Where the text goes on in the block that is already there
    bool here = true;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const auto& line = lines.at(i);
        if (line.kind == Kind::Table) {
            const bool starts = cursor.atBlockStart() && here;
            if (starts && cursor.block().length() == 1) {
                Line filler;
                auto format = blockFormat(filler);
                format.setProperty(FillerProperty, true);
                format.setTopMargin(0);
                format.setBottomMargin(0);
                format.setLineHeight(4, QTextBlockFormat::FixedHeight);
                cursor.setBlockFormat(format);
            }
            insertTable(cursor, line);
            const bool filler = cursor.block().length() == 1 && i + 1 == lines.size();
            auto format = blockFormat(Line());
            if (filler) {
                format.setProperty(FillerProperty, true);
            }
            cursor.setBlockFormat(format);
            cursor.setBlockCharFormat(charFormat(Line(), 0, {}));
            here = true;
            continue;
        }
        if (!here) {
            cursor.insertBlock(blockFormat(line), charFormat(line, 0, {}));
        } else if (cursor.block().length() == 1) {
            cursor.setBlockFormat(blockFormat(line));
            cursor.setBlockCharFormat(charFormat(line, 0, {}));
        }
        insertRuns(cursor, line);
        here = false;
    }
}

// From the document to the note

Line NoteEdit::lineOf(const QTextBlock& block, int from, int to) const
{
    const auto format = block.blockFormat();
    Line line;
    line.kind = kindOf(block);
    line.level = format.intProperty(LevelProperty);
    line.checked = format.boolProperty(CheckedProperty);
    if (line.kind == Kind::Code) {
        line.language = format.stringProperty(LanguageProperty);
        line.block = format.intProperty(GroupProperty);
    }
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        const int start = fragment.position() - block.position();
        const int first = std::max(from - start, 0);
        const int last = to < 0 ? fragment.length() : std::min(to - start, fragment.length());
        if (last <= first) {
            continue;
        }
        auto text = fragment.text().mid(first, last - first);
        text.replace(QChar::LineSeparator, QLatin1Char(' '));
        const auto look = fragment.charFormat();
        const bool code = line.kind == Kind::Code;
        line.runs.append(
            {text, code ? 0 : look.intProperty(StyleProperty), code ? QString() : look.stringProperty(LinkProperty)});
    }
    line.runs = tidy(line.runs);
    if (format.hasProperty(SourceProperty) && format.stringProperty(ShownProperty) == shown(line)) {
        line.source = format.stringProperty(SourceProperty);
    }
    return line;
}

Line NoteEdit::lineOf(QTextTable* table) const
{
    Line line;
    line.kind = Kind::Table;
    for (int column = 0; column < table->columns(); ++column) {
        const auto alignment = table->cellAt(0, column).firstCursorPosition().blockFormat();
        line.columns.append(alignment.hasProperty(QTextFormat::BlockAlignment)
                                ? alignment.alignment() & Qt::AlignHorizontal_Mask
                                : Qt::Alignment());
    }
    for (int row = 0; row < table->rows(); ++row) {
        QList<Runs> cells;
        for (int column = 0; column < table->columns(); ++column) {
            Runs runs;
            const auto cell = table->cellAt(row, column);
            for (auto it = cell.begin(); it != cell.end(); ++it) {
                if (!runs.isEmpty()) {
                    runs.append({QStringLiteral(" "), 0, {}});
                }
                runs += lineOf(it.currentBlock()).runs;
            }
            cells.append(tidy(runs));
        }
        line.rows.append(cells);
    }
    const auto format = table->format();
    if (format.hasProperty(SourceProperty) && format.stringProperty(ShownProperty) == shown(line)) {
        line.source = format.stringProperty(SourceProperty);
    }
    return line;
}

QList<Line> NoteEdit::lines(int from, int to) const
{
    QList<Line> result;
    const auto* root = document()->rootFrame();
    for (auto it = root->begin(); it != root->end(); ++it) {
        if (auto* table = qobject_cast<QTextTable*>(it.currentFrame())) {
            if (table->lastPosition() >= from && (to < 0 || table->firstPosition() < to)) {
                result.append(lineOf(table));
            }
            continue;
        }
        const auto block = it.currentBlock();
        if (!block.isValid() || block.position() + block.length() <= from || (to >= 0 && block.position() > to)
            || (block.blockFormat().boolProperty(FillerProperty) && block.length() == 1)) {
            continue;
        }
        result.append(
            lineOf(block, std::max(from - block.position(), 0), to < 0 ? -1 : std::max(to - block.position(), 0)));
    }
    return result;
}

// Changing lines

QList<QTextBlock> NoteEdit::selectedBlocks() const
{
    const auto cursor = textCursor();
    QList<QTextBlock> blocks;
    for (auto block = document()->findBlock(cursor.selectionStart());
         block.isValid() && block.position() <= cursor.selectionEnd();
         block = block.next()) {
        if (blocks.isEmpty() || block.position() < cursor.selectionEnd() || !cursor.hasSelection()) {
            blocks.append(block);
        }
    }
    return blocks;
}

void NoteEdit::restyle(const QTextBlock& block, const Line& line)
{
    struct Part
    {
        int position;
        int length;
        int style;
        QString link;
    };
    QList<Part> parts;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        const auto format = fragment.charFormat();
        parts.append({fragment.position(),
                      fragment.length(),
                      line.kind == Kind::Code ? 0 : format.intProperty(StyleProperty),
                      line.kind == Kind::Code ? QString() : format.stringProperty(LinkProperty)});
    }
    QTextCursor cursor(block);
    const auto* table = cursor.currentTable();
    const bool header = table && table->cellAt(cursor).row() == 0;
    cursor.setBlockCharFormat(charFormat(line, 0, {}, header));
    for (const auto& part : std::as_const(parts)) {
        cursor.setPosition(part.position);
        cursor.setPosition(part.position + part.length, QTextCursor::KeepAnchor);
        cursor.setCharFormat(charFormat(line, part.style, part.link, header));
    }
}

void NoteEdit::setLineKind(const QTextBlock& block, Kind kind, int level, bool checked, int group)
{
    Line line;
    line.kind = kind;
    line.level = level;
    line.checked = checked;
    line.block = group;
    QTextCursor(block).setBlockFormat(blockFormat(line));
    restyle(block, line);
    if (block == textCursor().block() && block.length() == 1) {
        setCurrentCharFormat(charFormat(line, 0, {}));
    }
}

void NoteEdit::setKind(Kind kind, int level)
{
    if (isReadOnly() || isInTable()) {
        return;
    }
    QList<QTextBlock> blocks;
    for (const auto& block : selectedBlocks()) {
        if (!QTextCursor(block).currentTable()) {
            blocks.append(block);
        }
    }
    const bool already = std::all_of(blocks.cbegin(), blocks.cend(), [&](const QTextBlock& block) {
        return kindOf(block) == kind
               && (kind != Kind::Heading || block.blockFormat().intProperty(LevelProperty) == level);
    });
    auto cursor = textCursor();
    cursor.beginEditBlock();
    const int group = newGroup();
    for (const auto& block : std::as_const(blocks)) {
        if (already) {
            setLineKind(block, Kind::Text, 0);
        } else {
            // A list keeps its depth when it becomes another kind of list
            const bool keeps = isListKind(kind) && isListKind(kindOf(block));
            setLineKind(block, kind, keeps ? block.blockFormat().intProperty(LevelProperty) : level, false, group);
        }
    }
    cursor.endEditBlock();
    emit stateChanged();
}

void NoteEdit::indent(int step)
{
    auto cursor = textCursor();
    cursor.beginEditBlock();
    for (const auto& block : selectedBlocks()) {
        const auto kind = kindOf(block);
        if (!isListKind(kind)) {
            continue;
        }
        const auto format = block.blockFormat();
        // Not deeper than below the item before
        const auto before = block.previous();
        const int deepest =
            before.isValid() && isListKind(kindOf(before)) ? before.blockFormat().intProperty(LevelProperty) + 1 : 0;
        const int level = std::clamp(format.intProperty(LevelProperty) + step, 0, std::min(deepest, 8));
        setLineKind(block, kind, level, format.boolProperty(CheckedProperty));
    }
    cursor.endEditBlock();
}

Kind NoteEdit::currentKind() const
{
    return kindOf(textCursor().block());
}

int NoteEdit::currentLevel() const
{
    return textCursor().block().blockFormat().intProperty(LevelProperty);
}

int NoteEdit::currentStyle() const
{
    return currentKind() == Kind::Code ? 0 : currentCharFormat().intProperty(StyleProperty);
}

bool NoteEdit::isInTable() const
{
    return textCursor().currentTable() != nullptr;
}

// Styles

void NoteEdit::typeWith(int style)
{
    const auto cursor = textCursor();
    const auto* table = cursor.currentTable();
    setCurrentCharFormat(charFormat(lineOf(cursor.block()), style, {}, table && table->cellAt(cursor).row() == 0));
}

void NoteEdit::toggleStyle(int style)
{
    if (isReadOnly() || currentKind() == Kind::Code) {
        return;
    }
    auto cursor = textCursor();
    if (!cursor.hasSelection()) {
        typeWith(currentStyle() ^ style);
        emit stateChanged();
        return;
    }
    struct Part
    {
        int from;
        int to;
        int style;
        QString link;
    };
    QList<Part> parts;
    bool everywhere = true;
    for (const auto& block : selectedBlocks()) {
        for (auto it = block.begin(); !it.atEnd() && kindOf(block) != Kind::Code; ++it) {
            const auto fragment = it.fragment();
            const int from = std::max(fragment.position(), cursor.selectionStart());
            const int to = std::min(fragment.position() + fragment.length(), cursor.selectionEnd());
            if (from >= to) {
                continue;
            }
            const auto format = fragment.charFormat();
            parts.append({from, to, format.intProperty(StyleProperty), format.stringProperty(LinkProperty)});
            everywhere = everywhere && (format.intProperty(StyleProperty) & style);
        }
    }
    cursor.beginEditBlock();
    for (const auto& part : std::as_const(parts)) {
        QTextCursor place(document());
        place.setPosition(part.from);
        const auto* table = place.currentTable();
        const auto line = lineOf(place.block());
        const bool header = table && table->cellAt(place).row() == 0;
        place.setPosition(part.to, QTextCursor::KeepAnchor);
        place.setCharFormat(charFormat(line, everywhere ? part.style & ~style : part.style | style, part.link, header));
    }
    cursor.endEditBlock();
    emit stateChanged();
}

void NoteEdit::leaveStyle()
{
    // What is typed after code or a link is not part of it any more
    const auto cursor = textCursor();
    const auto format = currentCharFormat();
    if (isReadOnly() || cursor.hasSelection()
        || (!(format.intProperty(StyleProperty) & Code) && format.stringProperty(LinkProperty).isEmpty())) {
        return;
    }
    QTextCursor next(cursor);
    if (!cursor.atBlockEnd() && next.movePosition(QTextCursor::NextCharacter)
        && next.charFormat().intProperty(StyleProperty) == format.intProperty(StyleProperty)
        && next.charFormat().stringProperty(LinkProperty) == format.stringProperty(LinkProperty)) {
        return;
    }
    typeWith(format.intProperty(StyleProperty) & ~Code);
}

// Links and tables

std::pair<QString, QString> NoteEdit::selectLink()
{
    auto cursor = textCursor();
    for (auto it = cursor.block().begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        const auto link = fragment.charFormat().stringProperty(LinkProperty);
        if (!link.isEmpty() && fragment.position() <= cursor.position()
            && fragment.position() + fragment.length() >= cursor.position()) {
            cursor.setPosition(fragment.position());
            cursor.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
            setTextCursor(cursor);
            return {link, fragment.text()};
        }
    }
    const auto text = cursor.selectedText();
    if (text.contains(QChar::ParagraphSeparator)) {
        cursor.clearSelection();
        setTextCursor(cursor);
        return {};
    }
    return {{}, text};
}

void NoteEdit::setLink(const QString& address, const QString& text)
{
    auto link = address.trimmed();
    link.replace(QLatin1Char(' '), QLatin1String("%20"));
    if (!link.isEmpty() && !link.contains(QLatin1Char(':'))) {
        link.prepend(link.contains(QLatin1Char('@')) ? QStringLiteral("mailto:") : QStringLiteral("https://"));
    }
    auto label = text.simplified();
    if (label.isEmpty()) {
        label = address.trimmed();
    }
    auto cursor = textCursor();
    const auto line = lineOf(cursor.block());
    if (label.isEmpty() || line.kind == Kind::Code) {
        return;
    }
    cursor.insertText(label, charFormat(line, currentStyle() & ~Code, link));
    setTextCursor(cursor);
    typeWith(currentStyle());
}

void NoteEdit::insertNewTable()
{
    if (isReadOnly() || isInTable()) {
        return;
    }
    Line table;
    table.kind = Kind::Table;
    table.columns = {{}, {}};
    table.rows = {{{}, {}}, {{}, {}}};
    auto cursor = textCursor();
    cursor.beginEditBlock();
    cursor.clearSelection();
    cursor.movePosition(QTextCursor::EndOfBlock);
    if (cursor.block().length() > 1 && cursor.block().next().isValid()) {
        // The line after the table has to be one of its own
        insertTable(cursor, table);
        cursor.setBlockFormat(blockFormat(Line()));
    } else {
        insertLines(cursor, {table});
    }
    cursor.endEditBlock();
    auto place = cursor;
    place.movePosition(QTextCursor::PreviousCharacter);
    if (auto* made = place.currentTable()) {
        setTextCursor(made->cellAt(0, 0).firstCursorPosition());
    }
    setFocus();
}

void NoteEdit::restyleTable(QTextTable* table)
{
    for (int row = 0; row < table->rows(); ++row) {
        for (int column = 0; column < table->columns(); ++column) {
            auto cell = table->cellAt(row, column).firstCursorPosition();
            auto format = blockFormat(Line());
            const auto header = table->cellAt(0, column).firstCursorPosition().blockFormat();
            if (header.hasProperty(QTextFormat::BlockAlignment)) {
                format.setAlignment(header.alignment());
            }
            cell.setBlockFormat(format);
            restyle(cell.block(), Line());
        }
    }
}

void NoteEdit::addTableRow()
{
    auto cursor = textCursor();
    if (auto* table = cursor.currentTable()) {
        cursor.beginEditBlock();
        const auto cell = table->cellAt(cursor);
        table->insertRows(cell.row() + 1, 1);
        restyleTable(table);
        cursor.endEditBlock();
        setTextCursor(table->cellAt(cell.row() + 1, 0).firstCursorPosition());
    }
}

void NoteEdit::addTableColumn()
{
    auto cursor = textCursor();
    if (auto* table = cursor.currentTable()) {
        cursor.beginEditBlock();
        const auto cell = table->cellAt(cursor);
        table->insertColumns(cell.column() + 1, 1);
        restyleTable(table);
        cursor.endEditBlock();
        setTextCursor(table->cellAt(cell.row(), cell.column() + 1).firstCursorPosition());
    }
}

void NoteEdit::removeTableRow()
{
    auto cursor = textCursor();
    if (auto* table = cursor.currentTable()) {
        cursor.beginEditBlock();
        table->removeRows(table->cellAt(cursor).row(), 1);
        if (table->rows() > 0) {
            restyleTable(table);
        }
        cursor.endEditBlock();
    }
}

void NoteEdit::removeTableColumn()
{
    auto cursor = textCursor();
    if (auto* table = cursor.currentTable()) {
        table->removeColumns(table->cellAt(cursor).column(), 1);
    }
}

void NoteEdit::removeTable()
{
    if (auto* table = textCursor().currentTable()) {
        table->removeRows(0, table->rows());
    }
}

void NoteEdit::moveCell(int step)
{
    auto cursor = textCursor();
    auto* table = cursor.currentTable();
    const auto cell = table->cellAt(cursor);
    const int next = cell.row() * table->columns() + cell.column() + step;
    if (next < 0) {
        return;
    }
    if (next >= table->rows() * table->columns()) {
        cursor.beginEditBlock();
        table->appendRows(1);
        restyleTable(table);
        cursor.endEditBlock();
    }
    setTextCursor(table->cellAt(next / table->columns(), next % table->columns()).lastCursorPosition());
}

// Keys

bool NoteEdit::leaveLine()
{
    const auto block = textCursor().block();
    const auto kind = kindOf(block);
    if (kind == Kind::Text || isInTable()) {
        return false;
    }
    if (isListKind(kind) && currentLevel() > 0) {
        indent(-1);
    } else {
        setLineKind(block, Kind::Text, 0);
    }
    emit stateChanged();
    return true;
}

bool NoteEdit::enter()
{
    auto cursor = textCursor();
    if (auto* table = cursor.currentTable()) {
        const auto cell = table->cellAt(cursor);
        if (cell.row() + 1 < table->rows()) {
            setTextCursor(table->cellAt(cell.row() + 1, cell.column()).lastCursorPosition());
        } else {
            setTextCursor(table->cellAt(cell.row(), table->columns() - 1).lastCursorPosition());
            moveCell(1);
        }
        return true;
    }
    const auto block = cursor.block();
    const auto kind = kindOf(block);
    const auto text = block.text();
    const bool atEnd = !cursor.hasSelection() && cursor.atBlockEnd();
    if (atEnd && kind == Kind::Text) {
        static const QRegularExpression fence(QStringLiteral("^```(\\w*)$"));
        const auto match = fence.match(text);
        const bool rule = text == QLatin1String("---") || text == QLatin1String("***");
        if (match.hasMatch() || rule) {
            cursor.beginEditBlock();
            cursor.movePosition(QTextCursor::StartOfBlock);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            if (rule) {
                setLineKind(cursor.block(), Kind::Rule, 0);
                cursor.insertBlock(blockFormat(Line()), charFormat(Line(), 0, {}));
            } else {
                Line line;
                line.kind = Kind::Code;
                line.language = match.captured(1);
                line.block = newGroup();
                cursor.setBlockFormat(blockFormat(line));
                cursor.setBlockCharFormat(charFormat(line, 0, {}));
            }
            cursor.endEditBlock();
            setTextCursor(cursor);
            typeWith(0);
            return true;
        }
    }
    // Return on an empty item, or at the end of the code, leads out of it
    if (atEnd && text.isEmpty()
        && (isListKind(kind) || kind == Kind::Quote
            || (kind == Kind::Code
                && (!block.next().isValid() || kindOf(block.next()) != Kind::Code
                    || block.next().blockFormat().intProperty(GroupProperty)
                           != block.blockFormat().intProperty(GroupProperty))))) {
        return leaveLine();
    }
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    const bool ends = cursor.atBlockEnd();
    auto next = lineOf(cursor.block());
    const int style = currentStyle();
    if ((kind == Kind::Heading && ends) || kind == Kind::Rule) {
        next.kind = Kind::Text;
        next.level = 0;
    }
    next.checked = false;
    next.source = QString();
    cursor.insertBlock(blockFormat(next), charFormat(next, 0, {}));
    if (next.kind != kind || kind == Kind::Check) {
        restyle(cursor.block(), next);
    }
    cursor.endEditBlock();
    setTextCursor(cursor);
    if (ends) {
        typeWith(next.kind == kind ? style & ~Code : 0);
    }
    return true;
}

void NoteEdit::applyMarkerShortcut()
{
    auto cursor = textCursor();
    const auto kind = kindOf(cursor.block());
    if (isInTable() || (kind != Kind::Text && kind != Kind::Bullet)) {
        return;
    }
    const auto marker = cursor.block().text().left(cursor.positionInBlock());
    static const QHash<QString, std::pair<Kind, int>> markers{
        {QStringLiteral("- "), {Kind::Bullet, 0}},
        {QStringLiteral("* "), {Kind::Bullet, 0}},
        {QStringLiteral("+ "), {Kind::Bullet, 0}},
        {QStringLiteral("1. "), {Kind::Numbered, 0}},
        {QStringLiteral("1) "), {Kind::Numbered, 0}},
        {QStringLiteral("[] "), {Kind::Check, 0}},
        {QStringLiteral("[ ] "), {Kind::Check, 0}},
        {QStringLiteral("[x] "), {Kind::Check, 1}},
        {QStringLiteral("# "), {Kind::Heading, 1}},
        {QStringLiteral("## "), {Kind::Heading, 2}},
        {QStringLiteral("### "), {Kind::Heading, 3}},
        {QStringLiteral("> "), {Kind::Quote, 1}},
    };
    const auto found = markers.constFind(marker);
    if (found == markers.constEnd() || (kind == Kind::Bullet && found->first != Kind::Check)) {
        return;
    }
    // A step of its own: undo brings back what was typed
    cursor.beginEditBlock();
    cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    const bool check = found->first == Kind::Check;
    setLineKind(cursor.block(), found->first, check ? currentLevel() : found->second, check && found->second == 1);
    cursor.endEditBlock();
    setTextCursor(cursor);
    if (cursor.block().length() == 1) {
        typeWith(0);
    }
    emit stateChanged();
}

void NoteEdit::applyStyleShortcut()
{
    // "**bold**" and "`code`". A single star stays, as passwords have them.
    static const QRegularExpression bold(QStringLiteral("(?:^|(?<=[\\s(]))\\*\\*(\\S|\\S[^*]*\\S)\\*\\*$"));
    static const QRegularExpression code(QStringLiteral("(?:^|(?<=[\\s(]))`([^`]+)`$"));
    auto cursor = textCursor();
    if (currentKind() == Kind::Code) {
        return;
    }
    const auto before = cursor.block().text().left(cursor.positionInBlock());
    for (const auto& [pattern, style] : {std::pair(bold, int(Bold)), std::pair(code, int(Code))}) {
        const auto match = pattern.match(before);
        if (!match.hasMatch()) {
            continue;
        }
        const auto line = lineOf(cursor.block());
        cursor.beginEditBlock();
        cursor.setPosition(cursor.block().position() + static_cast<int>(match.capturedStart()),
                           QTextCursor::KeepAnchor);
        cursor.insertText(match.captured(1), charFormat(line, style, {}));
        cursor.endEditBlock();
        setTextCursor(cursor);
        typeWith(0);
        return;
    }
}

bool NoteEdit::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        // These belong to the note while it has the focus, not to the window
        auto* key = static_cast<QKeyEvent*>(event);
        const auto ours = key->modifiers() & Qt::ControlModifier;
        const bool find = key->matches(QKeySequence::Find) || key->key() == Qt::Key_F3;
        if (find
            || (ours && !isReadOnly() && QStringLiteral("BIUKTHJMLX789'").contains(QChar(key->key()).toUpper())
                && !(key->modifiers() & Qt::AltModifier))) {
            event->accept();
            return true;
        }
    }
    return QTextEdit::event(event);
}

void NoteEdit::changeEvent(QEvent* event)
{
    QTextEdit::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) {
        // The colors and sizes are in the text
        if (isReadOnly() && !m_source.isNull() && !document()->isEmpty()) {
            const auto source = m_source;
            setMarkdown(source);
        }
        viewport()->update();
    }
}

void NoteEdit::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Find)) {
        emit findRequested();
        return;
    }
    if (event->key() == Qt::Key_F3) {
        emit findNextRequested(event->modifiers() & Qt::ShiftModifier);
        return;
    }
    if (isReadOnly()) {
        QTextEdit::keyPressEvent(event);
        return;
    }
    const auto modifiers = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
    if (modifiers == Qt::ControlModifier || modifiers == (Qt::ControlModifier | Qt::ShiftModifier)) {
        const bool shift = modifiers & Qt::ShiftModifier;
        bool done = true;
        switch (event->key()) {
        case Qt::Key_B:
            shift ? setKind(Kind::Text) : toggleStyle(Bold);
            break;
        case Qt::Key_I:
            toggleStyle(Italic);
            break;
        case Qt::Key_U:
            toggleStyle(Underline);
            break;
        case Qt::Key_K:
            emit linkRequested();
            break;
        case Qt::Key_X:
            shift ? toggleStyle(Strike) : void(done = false);
            break;
        case Qt::Key_T:
            shift ? setKind(Kind::Heading, 1) : void(done = false);
            break;
        case Qt::Key_H:
            shift ? setKind(Kind::Heading, 2) : void(done = false);
            break;
        case Qt::Key_J:
            shift ? setKind(Kind::Heading, 3) : void(done = false);
            break;
        case Qt::Key_M:
            shift ? setKind(Kind::Code) : void(done = false);
            break;
        case Qt::Key_L:
            shift ? setKind(Kind::Check) : void(done = false);
            break;
        case Qt::Key_7:
        case Qt::Key_Ampersand:
            shift ? setKind(Kind::Bullet) : void(done = false);
            break;
        case Qt::Key_9:
        case Qt::Key_ParenLeft:
            shift ? setKind(Kind::Numbered) : void(done = false);
            break;
        case Qt::Key_Apostrophe:
        case Qt::Key_QuoteDbl:
            setKind(Kind::Quote, 1);
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            event->ignore(); // Saves
            return;
        default:
            done = false;
        }
        if (done) {
            return;
        }
    }
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        enter();
        ensureCursorVisible();
        return;
    case Qt::Key_Tab:
    case Qt::Key_Backtab: {
        const int step = event->key() == Qt::Key_Tab ? 1 : -1;
        if (isInTable()) {
            moveCell(step);
        } else if (isListKind(currentKind())) {
            indent(step);
        } else if (currentKind() == Kind::Code && step > 0) {
            QTextEdit::keyPressEvent(event);
        } else {
            focusNextPrevChild(step > 0);
        }
        return;
    }
    case Qt::Key_Backspace:
        if (!textCursor().hasSelection() && textCursor().atBlockStart() && leaveLine()) {
            return;
        }
        break;
    default:
        break;
    }
    const auto typed = event->text();
    if (!typed.isEmpty() && typed.at(0).isPrint() && currentKind() == Kind::Rule) {
        setLineKind(textCursor().block(), Kind::Text, 0);
    }
    const bool moves = typed.isEmpty() || !typed.at(0).isPrint();
    QTextEdit::keyPressEvent(event);
    if (moves) {
        leaveStyle();
    } else if (typed == QLatin1String(" ")) {
        applyMarkerShortcut();
    } else if (typed == QLatin1String("*") || typed == QLatin1String("`")) {
        applyStyleShortcut();
    }
}

// Clipboard

QMimeData* NoteEdit::createMimeDataFromSelection() const
{
    // A piece of one line is exactly what it shows, several lines are Markdown
    const auto cursor = textCursor();
    auto text = cursor.selectedText();
    if (text.contains(QChar::ParagraphSeparator) && !cursor.currentTable()) {
        text = write(lines(cursor.selectionStart(), cursor.selectionEnd()));
    }
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n')).replace(QChar::LineSeparator, QLatin1Char('\n'));
    auto* data = new QMimeData;
    data->setText(text);
    return data;
}

bool NoteEdit::canInsertFromMimeData(const QMimeData* source) const
{
    return source->hasText();
}

void NoteEdit::insertFromMimeData(const QMimeData* source)
{
    if (!isReadOnly()) {
        insertMarkdown(source->text());
    }
}

void NoteEdit::insertMarkdown(const QString& text)
{
    auto cursor = textCursor();
    auto pasted = text;
    pasted.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    if (cursor.currentTable()) {
        pasted.replace(QLatin1Char('\n'), QLatin1Char(' '));
    }
    const auto line = lineOf(cursor.block());
    if (line.kind == Kind::Code) {
        const auto parts = pasted.split(QLatin1Char('\n'));
        for (qsizetype i = 0; i < parts.size(); ++i) {
            if (i > 0) {
                cursor.insertBlock();
            }
            cursor.insertText(parts.at(i), charFormat(line, 0, {}));
        }
    } else if (!pasted.contains(QLatin1Char('\n'))) {
        cursor.insertText(pasted, currentCharFormat()); // A password keeps its stars
    } else {
        insertLines(cursor, parse(pasted));
    }
    cursor.endEditBlock();
    setTextCursor(cursor);
    ensureCursorVisible();
}

// Mouse

void NoteEdit::setTicksAllowed(bool allowed)
{
    m_ticksAllowed = allowed;
}

QRectF NoteEdit::checkBoxRect(const QTextBlock& block) const
{
    const auto rect = document()->documentLayout()->blockBoundingRect(block);
    const auto line = block.layout()->lineAt(0);
    const auto middle = rect.top() + line.y() + line.height() / 2;
    const auto right =
        document()->documentMargin() + indentOf(Kind::Check, block.blockFormat().intProperty(LevelProperty)) - 6;
    return {right - CheckSize, middle - CheckSize / 2.0, CheckSize, CheckSize};
}

QTextBlock NoteEdit::checkBoxAt(const QPoint& position) const
{
    const auto block = cursorForPosition(position).block();
    if (kindOf(block) == Kind::Check && checkBoxRect(block).adjusted(-4, -4, 4, 4).contains(position)
        && (!isReadOnly() || m_ticksAllowed)) {
        return block;
    }
    return {};
}

void NoteEdit::toggleCheck(const QTextBlock& block)
{
    const auto format = block.blockFormat();
    QTextCursor cursor(block);
    cursor.beginEditBlock();
    setLineKind(block, Kind::Check, format.intProperty(LevelProperty), !format.boolProperty(CheckedProperty));
    cursor.endEditBlock();
}

void NoteEdit::mousePressEvent(QMouseEvent* event)
{
    m_pressed = event->position().toPoint();
    if (event->button() == Qt::LeftButton) {
        if (const auto block = checkBoxAt(m_pressed); block.isValid()) {
            toggleCheck(block);
            if (isReadOnly()) {
                emit ticked(markdown());
            }
            return;
        }
    }
    QTextEdit::mousePressEvent(event);
}

void NoteEdit::openLink(const QPoint& position)
{
    if (const auto link = anchorAt(position); isSafeLink(link)) {
        QDesktopServices::openUrl(QUrl(link));
    }
}

void NoteEdit::mouseReleaseEvent(QMouseEvent* event)
{
    QTextEdit::mouseReleaseEvent(event);
    const auto position = event->position().toPoint();
    // While editing, a click only puts the cursor there
    if (event->button() == Qt::LeftButton && !textCursor().hasSelection()
        && (position - m_pressed).manhattanLength() < 4
        && (isReadOnly() || (event->modifiers() & Qt::ControlModifier))) {
        openLink(position);
    }
    leaveStyle();
}

void NoteEdit::mouseMoveEvent(QMouseEvent* event)
{
    QTextEdit::mouseMoveEvent(event);
    const auto position = event->position().toPoint();
    const bool hand =
        checkBoxAt(position).isValid()
        || (!anchorAt(position).isEmpty() && (isReadOnly() || (event->modifiers() & Qt::ControlModifier)));
    viewport()->setCursor(hand ? Qt::PointingHandCursor : Qt::IBeamCursor);
}

void NoteEdit::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (isReadOnly() && event->button() == Qt::LeftButton) {
        const auto position = event->position().toPoint();
        if (!checkBoxAt(position).isValid() && anchorAt(position).isEmpty()) {
            emit editRequested(cursorForPosition(position).position());
        }
        return;
    }
    QTextEdit::mouseDoubleClickEvent(event);
}

void NoteEdit::wheelEvent(QWheelEvent* event)
{
    event->ignore(); // The page scrolls
}

// Bullets, numbers and the like are not part of the text

int NoteEdit::numberOf(const QTextBlock& block) const
{
    static const QRegularExpression typed(QStringLiteral("^\\s*(\\d+)"));
    const int level = block.blockFormat().intProperty(LevelProperty);
    int count = 0;
    auto first = block;
    for (auto before = block.previous(); before.isValid() && isListKind(kindOf(before)); before = before.previous()) {
        const int other = before.blockFormat().intProperty(LevelProperty);
        if (other < level || (other == level && kindOf(before) != Kind::Numbered)) {
            break;
        }
        if (other == level) {
            ++count;
            first = before;
        }
    }
    const auto match = typed.match(first.blockFormat().stringProperty(SourceProperty));
    return (match.hasMatch() ? match.captured(1).toInt() : 1) + count;
}

void NoteEdit::paintEvent(QPaintEvent* event)
{
    const auto colors = ModernTheme::colors(QApplication::palette());
    {
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        const auto* layout = document()->documentLayout();
        const auto margin = document()->documentMargin();
        const auto width = viewport()->width() - 2 * margin;
        const auto isSameCode = [](const QTextBlock& a, const QTextBlock& b) {
            return a.isValid() && b.isValid() && kindOf(a) == Kind::Code && kindOf(b) == Kind::Code
                   && a.blockFormat().intProperty(GroupProperty) == b.blockFormat().intProperty(GroupProperty);
        };
        for (auto block = document()->begin(); block.isValid(); block = block.next()) {
            const auto kind = kindOf(block);
            if (kind == Kind::Text || kind == Kind::Heading || block.layout()->lineCount() == 0) {
                continue;
            }
            auto rect = layout->blockBoundingRect(block);
            if (const auto next = block.next();
                isSameCode(block, next) || (kind == Kind::Quote && next.isValid() && kindOf(next) == Kind::Quote)) {
                rect.setBottom(layout->blockBoundingRect(next).top()); // No gap between the lines
            }
            if (rect.bottom() < event->rect().top() - 20 || rect.top() > event->rect().bottom() + 20) {
                continue;
            }
            const int level = block.blockFormat().intProperty(LevelProperty);
            const auto line = block.layout()->lineAt(0);
            const auto baseline = rect.top() + line.y() + line.ascent();
            const auto drawMarker = [&](const QString& marker) {
                painter.setPen(colors.labelText);
                painter.setFont(font());
                const auto right = margin + indentOf(kind, level) - 8;
                painter.drawText(QPointF(right - QFontMetricsF(font()).horizontalAdvance(marker), baseline), marker);
            };
            if (kind == Kind::Bullet) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(colors.labelText);
                const auto middle = baseline - QFontMetricsF(font()).xHeight() / 2;
                painter.drawEllipse(QPointF(margin + indentOf(kind, level) - 12, middle), 2.5, 2.5);
            } else if (kind == Kind::Numbered) {
                drawMarker(QString::number(numberOf(block)) + QLatin1Char('.'));
            } else if (kind == Kind::Check) {
                const auto box = checkBoxRect(block).adjusted(1, 1, -1, -1);
                if (block.blockFormat().boolProperty(CheckedProperty)) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(colors.accent);
                    painter.drawRoundedRect(box, 4, 4);
                    QPainterPath tick;
                    tick.moveTo(box.left() + 3.4, box.top() + 7.2);
                    tick.lineTo(box.left() + 6, box.top() + 9.8);
                    tick.lineTo(box.left() + 10.8, box.top() + 4.4);
                    painter.setBrush(Qt::NoBrush);
                    painter.setPen(QPen(colors.accentText, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    painter.drawPath(tick);
                } else {
                    painter.setBrush(Qt::NoBrush);
                    painter.setPen(QPen(colors.labelText, 1.3));
                    painter.drawRoundedRect(box, 4, 4);
                }
            } else if (kind == Kind::Quote) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(colors.cardBorder);
                for (int bar = 0; bar < level; ++bar) {
                    painter.drawRect(QRectF(margin + QuoteIndent * bar + 2, rect.top(), 3, rect.height()));
                }
            } else if (kind == Kind::Rule) {
                painter.fillRect(QRectF(margin, rect.center().y(), width, 1), colors.divider);
            } else if (kind == Kind::Code) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(colors.pillBg);
                const bool starts = !isSameCode(block.previous(), block);
                const bool ends = !isSameCode(block, block.next());
                const QRectF back(margin, rect.top(), width, rect.height());
                painter.save();
                painter.setClipRect(back);
                painter.drawRoundedRect(back.adjusted(0, starts ? 0 : -10, 0, ends ? 0 : 10), 6, 6);
                painter.restore();
            }
        }
    }
    QTextEdit::paintEvent(event);
}
