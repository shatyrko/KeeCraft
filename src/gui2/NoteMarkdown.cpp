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

#include "NoteMarkdown.h"

#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <algorithm>
#include <optional>

using namespace NoteMarkdown;

namespace
{
    const QString Escapable = QStringLiteral("\\*_~`[]<");
    const QString EscapableFirst = QStringLiteral("#->+|");

    // A piece of a line while its emphasis is looked for: text, or marks that may turn out to be text
    struct Piece
    {
        Run run;
        QChar mark;
        int count = 0;
        bool opens = false;
        bool closes = false;
    };

    bool isSpace(QChar c)
    {
        return c.isNull() || c.isSpace();
    }

    bool isPunctuation(QChar c)
    {
        return c.isPunct() || c.isSymbol();
    }

    qsizetype countOf(const QString& text, qsizetype at)
    {
        auto end = at;
        while (end < text.size() && text.at(end) == text.at(at)) {
            ++end;
        }
        return end - at;
    }

    qsizetype closingTicks(const QString& text, qsizetype from, qsizetype count)
    {
        while ((from = text.indexOf(QLatin1Char('`'), from)) >= 0) {
            const auto found = countOf(text, from);
            if (found == count) {
                return from;
            }
            from += found;
        }
        return -1;
    }

    // For "[label](address)" starting at the bracket: the ends of both parts, or -1
    std::pair<qsizetype, qsizetype> linkEnds(const QString& text, qsizetype at)
    {
        int depth = 0;
        auto label = at;
        for (; label < text.size(); ++label) {
            const auto c = text.at(label);
            if (c == QLatin1Char('\\')) {
                ++label;
            } else if (c == QLatin1Char('[')) {
                ++depth;
            } else if (c == QLatin1Char(']') && --depth == 0) {
                break;
            }
        }
        if (label + 1 >= text.size() || text.at(label + 1) != QLatin1Char('(')) {
            return {-1, -1};
        }
        depth = 0;
        for (auto end = label + 1; end < text.size() && !text.at(end).isSpace(); ++end) {
            if (text.at(end) == QLatin1Char('(')) {
                ++depth;
            } else if (text.at(end) == QLatin1Char(')') && --depth == 0) {
                return {label, end};
            }
        }
        return {-1, -1};
    }

    // Pairs of marks, after the rules of CommonMark
    void resolveMarks(QList<Piece>& pieces)
    {
        for (qsizetype closer = 0; closer < pieces.size(); ++closer) {
            while (pieces.at(closer).closes && pieces.at(closer).count > 0) {
                const auto mark = pieces.at(closer).mark;
                auto opener = closer - 1;
                for (; opener >= 0; --opener) {
                    const auto& piece = pieces.at(opener);
                    if (piece.mark != mark || !piece.opens || piece.count == 0) {
                        continue;
                    }
                    const auto& end = pieces.at(closer);
                    const bool ambiguous = (piece.closes || end.opens) && (piece.count + end.count) % 3 == 0
                                           && (piece.count % 3 != 0 || end.count % 3 != 0);
                    if (mark == QLatin1Char('~') ? piece.count >= 2 : !ambiguous) {
                        break;
                    }
                }
                if (opener < 0) {
                    break;
                }
                const int used = std::min(pieces.at(opener).count, pieces.at(closer).count) >= 2 ? 2 : 1;
                if (mark == QLatin1Char('~') && used < 2) {
                    break;
                }
                const int style = mark == QLatin1Char('~') ? Strike : used == 2 ? Bold : Italic;
                for (auto i = opener + 1; i < closer; ++i) {
                    pieces[i].run.style |= style;
                    pieces[i].opens = pieces[i].closes = false; // Marks do not pair across the ends of others
                }
                pieces[opener].count -= used;
                pieces[closer].count -= used;
            }
        }
    }

    Runs parsePart(const QString& text, int style, const QString& link)
    {
        QList<Piece> pieces;
        const auto add = [&](const QString& what, int extra = 0) {
            if (!what.isEmpty()) {
                pieces.append({{what, style | extra, link}, {}, 0, false, false});
            }
        };
        const auto addRuns = [&pieces](const Runs& runs) {
            for (const auto& run : runs) {
                pieces.append({run, {}, 0, false, false});
            }
        };
        for (qsizetype i = 0; i < text.size();) {
            const auto c = text.at(i);
            if (c == QLatin1Char('\\') && i + 1 < text.size() && Escapable.contains(text.at(i + 1))) {
                add(text.mid(i + 1, 1));
                i += 2;
            } else if (c == QLatin1Char('`')) {
                const auto count = countOf(text, i);
                const auto end = closingTicks(text, i + count, count);
                if (end < 0) {
                    add(text.mid(i, count));
                    i += count;
                    continue;
                }
                auto code = text.mid(i + count, end - i - count);
                if (code.size() > 2 && code.startsWith(QLatin1Char(' ')) && code.endsWith(QLatin1Char(' '))
                    && !code.trimmed().isEmpty()) {
                    code = code.mid(1, code.size() - 2);
                }
                add(code, Code);
                i = end + count;
            } else if (c == QLatin1Char('!') && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('[')
                       && linkEnds(text, i + 1).second > 0) {
                const auto end = linkEnds(text, i + 1).second + 1;
                add(text.mid(i, end - i)); // Pictures are not loaded
                i = end;
            } else if (c == QLatin1Char('[') && link.isEmpty() && linkEnds(text, i).first > i + 1
                       && linkEnds(text, i).second > linkEnds(text, i).first + 2) {
                const auto [label, end] = linkEnds(text, i);
                addRuns(parsePart(text.mid(i + 1, label - i - 1), style, text.mid(label + 2, end - label - 2)));
                i = end + 1;
            } else if (c == QLatin1Char('<') && !(style & Underline) && text.mid(i, 3) == QLatin1String("<u>")
                       && text.indexOf(QLatin1String("</u>"), i + 3) > i + 3) {
                const auto end = text.indexOf(QLatin1String("</u>"), i + 3);
                addRuns(parsePart(text.mid(i + 3, end - i - 3), style | Underline, link));
                i = end + 4;
            } else if (c == QLatin1Char('*') || c == QLatin1Char('_') || c == QLatin1Char('~')) {
                const auto count = countOf(text, i);
                const auto before = i > 0 ? text.at(i - 1) : QChar();
                const auto after = i + count < text.size() ? text.at(i + count) : QChar();
                const bool left =
                    !isSpace(after) && (!isPunctuation(after) || isSpace(before) || isPunctuation(before));
                const bool right =
                    !isSpace(before) && (!isPunctuation(before) || isSpace(after) || isPunctuation(after));
                const bool inWord = c == QLatin1Char('_');
                Piece piece{{{}, style, link}, c, static_cast<int>(count), false, false};
                piece.opens = left && (!inWord || !right || isPunctuation(before));
                piece.closes = right && (!inWord || !left || isPunctuation(after));
                pieces.append(piece);
                i += count;
            } else {
                auto end = i + 1;
                while (end < text.size() && !QStringLiteral("\\`![<*_~").contains(text.at(end))) {
                    ++end;
                }
                add(text.mid(i, end - i));
                i = end;
            }
        }
        resolveMarks(pieces);
        Runs runs;
        for (auto& piece : pieces) {
            if (!piece.mark.isNull()) {
                piece.run.text = QString(piece.count, piece.mark);
            }
            if (piece.run.text.isEmpty()) {
                continue;
            }
            if (!runs.isEmpty() && runs.last().style == piece.run.style && runs.last().link == piece.run.link) {
                runs.last().text += piece.run.text;
            } else {
                runs.append(piece.run);
            }
        }
        return runs;
    }

    bool isRule(const QString& line)
    {
        static const QRegularExpression rule(QStringLiteral("^(?:-\\s*){3,}$|^(?:\\*\\s*){3,}$|^(?:_\\s*){3,}$"));
        return rule.match(line).hasMatch();
    }

    QStringList cellsOf(const QString& line)
    {
        auto text = line.trimmed();
        if (text.startsWith(QLatin1Char('|'))) {
            text.remove(0, 1);
        }
        QStringList cells{QString()};
        for (qsizetype i = 0; i < text.size(); ++i) {
            if (text.at(i) == QLatin1Char('\\') && i + 1 < text.size()) {
                // "\|" is a bar in the cell. Other escapes are for the text.
                if (text.at(i + 1) != QLatin1Char('|')) {
                    cells.last() += text.at(i);
                }
                cells.last() += text.at(++i);
            } else if (text.at(i) == QLatin1Char('|')) {
                cells.append(QString());
            } else {
                cells.last() += text.at(i);
            }
        }
        if (cells.last().trimmed().isEmpty()) {
            cells.removeLast();
        }
        for (auto& cell : cells) {
            cell = cell.trimmed();
        }
        return cells;
    }

    // The line below the header of a table
    std::optional<QList<Qt::Alignment>> columnsOf(const QString& line)
    {
        static const QRegularExpression column(QStringLiteral("^(:?)-+(:?)$"));
        if (!line.contains(QLatin1Char('|'))) {
            return {};
        }
        QList<Qt::Alignment> columns;
        for (const auto& cell : cellsOf(line)) {
            const auto match = column.match(cell);
            if (!match.hasMatch()) {
                return {};
            }
            const bool left = !match.captured(1).isEmpty();
            const bool right = !match.captured(2).isEmpty();
            columns.append(left && right ? Qt::AlignHCenter
                           : right       ? Qt::AlignRight
                           : left        ? Qt::AlignLeft
                                         : Qt::Alignment());
        }
        return columns.isEmpty() ? std::nullopt : std::optional(columns);
    }

    // The bare ones are the characters that need no backslash, counted from the start
    QString writeRuns(const Runs& runs, bool escape, bool italicFirst, const QSet<int>& bare = {})
    {
        int marks = 0;
        struct Open
        {
            int style;
            QString link;
        };
        QList<int> order{Underline, Strike, Bold, Italic};
        if (italicFirst) {
            order = {Underline, Strike, Italic, Bold};
        }
        const auto mark = [](const Open& open, bool closing) {
            switch (open.style) {
            case Bold:
                return QStringLiteral("**");
            case Italic:
                return QStringLiteral("*");
            case Strike:
                return QStringLiteral("~~");
            case Underline:
                return closing ? QStringLiteral("</u>") : QStringLiteral("<u>");
            default:
                return closing ? QStringLiteral("](") + open.link + QLatin1Char(')') : QStringLiteral("[");
            }
        };
        QString result;
        QList<Open> open;
        for (qsizetype i = 0; i <= runs.size(); ++i) {
            const auto run = i < runs.size() ? runs.at(i) : Run();
            const auto goesOn = [](const Open& item, const Run& in) {
                return item.style ? (in.style & item.style) != 0 : in.link == item.link;
            };
            qsizetype keep = 0;
            while (keep < open.size() && i < runs.size() && goesOn(open.at(keep), run)) {
                ++keep;
            }
            while (open.size() > keep) {
                result += mark(open.takeLast(), true);
            }
            if (i == runs.size()) {
                break;
            }
            QList<Open> wanted;
            const auto isOpen = [&open](const Open& item) {
                return std::any_of(open.cbegin(), open.cend(), [&item](const Open& other) {
                    return other.style == item.style && other.link == item.link;
                });
            };
            if (!run.link.isEmpty() && !isOpen({0, run.link})) {
                wanted.append(Open{0, run.link});
            }
            for (const int style : std::as_const(order)) {
                if ((run.style & style) && !isOpen({style, {}})) {
                    wanted.append(Open{style, QString()});
                }
            }
            // What lasts longest goes around the others
            const auto length = [&](const Open& item) {
                auto end = i;
                while (end < runs.size() && goesOn(item, runs.at(end))) {
                    ++end;
                }
                return end;
            };
            std::stable_sort(wanted.begin(), wanted.end(), [&length](const Open& a, const Open& b) {
                return length(a) > length(b);
            });
            for (const auto& item : std::as_const(wanted)) {
                result += mark(item, false);
                open.append(item);
            }
            if (run.style & Code) {
                qsizetype ticks = 0;
                for (qsizetype at = 0; (at = run.text.indexOf(QLatin1Char('`'), at)) >= 0;) {
                    const auto count = countOf(run.text, at);
                    ticks = std::max(ticks, count);
                    at += count;
                }
                const QString fence(ticks + 1, QLatin1Char('`'));
                const bool pad = run.text.startsWith(QLatin1Char('`')) || run.text.endsWith(QLatin1Char('`'))
                                 || (run.text.startsWith(QLatin1Char(' ')) && run.text.endsWith(QLatin1Char(' '))
                                     && !run.text.trimmed().isEmpty());
                const auto space = pad ? QStringLiteral(" ") : QString();
                result += fence + space + run.text + space + fence;
                continue;
            }
            for (const auto& c : run.text) {
                if (escape && Escapable.contains(c) && !bare.contains(marks++)) {
                    result += QLatin1Char('\\');
                }
                result += c;
            }
        }
        return result;
    }

    // The shortest spelling that reads as the same again
    QString spell(const Runs& runs)
    {
        for (const int lost : {0, int(Italic), Italic | Strike, Italic | Strike | Bold}) {
            auto wanted = runs;
            for (auto& run : wanted) {
                run.style &= ~lost;
            }
            wanted = tidy(wanted);
            for (const bool escape : {false, true}) {
                for (const bool italicFirst : {false, true}) {
                    const auto text = writeRuns(wanted, escape, italicFirst);
                    if (parseText(text) != wanted) {
                        continue;
                    }
                    if (!escape) {
                        return text;
                    }
                    // Other apps show the backslashes, so only the needed ones stay
                    QSet<int> bare;
                    for (int i = 0; i < std::min<int>(text.count(QLatin1Char('\\')), 60); ++i) {
                        bare.insert(i);
                        if (parseText(writeRuns(wanted, true, italicFirst, bare)) != wanted) {
                            bare.remove(i);
                        }
                    }
                    return writeRuns(wanted, true, italicFirst, bare);
                }
            }
        }
        QString plain;
        for (const auto& run : runs) {
            plain += run.text;
        }
        return writeRuns({{plain, 0, {}}}, true, false);
    }

    // A line of text that must not be taken for something else
    QString guarded(const QString& text)
    {
        const auto lines = parse(text);
        if (lines.size() == 1 && lines.first().kind == Kind::Text) {
            return text;
        }
        qsizetype blank = 0;
        while (blank < text.size() && text.at(blank).isSpace()) {
            ++blank;
        }
        if (blank > 0) {
            // Escapes count at the start only. This space looks the same.
            return QString(blank, QChar::Nbsp) + text.mid(blank);
        }
        qsizetype digits = 0;
        while (digits < text.size() && text.at(digits).isDigit()) {
            ++digits;
        }
        return text.left(digits) + QLatin1Char('\\') + text.mid(digits);
    }

    QString writeTable(const Line& table)
    {
        QStringList lines;
        const auto add = [&lines](const QStringList& cells) {
            lines.append(QStringLiteral("| ") + cells.join(QStringLiteral(" | ")) + QStringLiteral(" |"));
        };
        for (const auto& row : table.rows) {
            QStringList cells;
            for (const auto& cell : row) {
                cells.append(spell(cell).replace(QLatin1Char('|'), QLatin1String("\\|")));
            }
            add(cells);
            if (lines.size() == 1) {
                QStringList marks;
                for (const auto& column : table.columns) {
                    marks.append(column == Qt::AlignHCenter ? QStringLiteral(":-:")
                                 : column == Qt::AlignRight ? QStringLiteral("--:")
                                 : column == Qt::AlignLeft  ? QStringLiteral(":--")
                                                            : QStringLiteral("---"));
                }
                add(marks);
            }
        }
        return lines.join(QLatin1Char('\n'));
    }

    bool isList(Kind kind)
    {
        return kind == Kind::Bullet || kind == Kind::Numbered || kind == Kind::Check;
    }

    QString compose(const QList<Line>& lines, bool useSource)
    {
        static const QRegularExpression number(QStringLiteral("^(\\s*)(\\d+)(.*)$"));
        QStringList result;
        QList<int> indents; // Of the text of each open list level
        QList<int> numbers;
        QList<int> firsts;
        for (qsizetype i = 0; i < lines.size(); ++i) {
            const auto& line = lines.at(i);
            const bool known = useSource && !line.source.isNull();
            if (i > 0 && lines.at(i - 1).kind == Kind::Table
                && (line.kind == Kind::Table || line.text().contains(QLatin1Char('|')))) {
                result.append(QString()); // Or it would be one more row
            }
            if (!isList(line.kind)) {
                if (line.kind != Kind::Text || !line.text().trimmed().isEmpty()) {
                    indents.clear();
                    numbers.clear();
                }
            } else {
                const auto level = std::min<qsizetype>(line.level, indents.size());
                indents.resize(level);
                numbers.resize(std::min<qsizetype>(numbers.size(), level + 1));
                while (numbers.size() <= level) {
                    numbers.append(0);
                }
                firsts.resize(numbers.size());
                int indent = 0;
                for (const int width : std::as_const(indents)) {
                    indent += width;
                }
                auto marker = QStringLiteral("- ");
                if (line.kind == Kind::Numbered) {
                    const auto match = known ? number.match(line.source) : QRegularExpressionMatch();
                    const int typed = match.hasMatch() ? match.captured(2).toInt() : 0;
                    // The first number stays, and so does a list that has the same one everywhere
                    const bool stays =
                        typed > 0
                        && (numbers.at(level) == 0 || (typed == numbers.at(level) && typed == firsts.at(level)));
                    if (numbers.at(level) == 0) {
                        firsts[level] = typed;
                    }
                    numbers[level] = stays ? typed : numbers.at(level) + 1;
                    marker = QString::number(numbers.at(level)) + QStringLiteral(". ");
                    if (match.hasMatch()) {
                        indents.append(static_cast<int>(marker.size()));
                        result.append(match.captured(1) + QString::number(numbers.at(level)) + match.captured(3));
                        continue;
                    }
                } else {
                    numbers[level] = 0;
                    if (line.kind == Kind::Check) {
                        marker = line.checked ? QStringLiteral("- [x] ") : QStringLiteral("- [ ] ");
                    }
                }
                indents.append(line.kind == Kind::Numbered ? static_cast<int>(marker.size()) : 2);
                auto item = marker + spell(line.runs);
                if (isRule(item)) {
                    item[0] = QLatin1Char('+'); // "- ---" would be a rule
                }
                result.append(known ? line.source : QString(indent, QLatin1Char(' ')) + item);
                continue;
            }
            if (line.kind == Kind::Code) {
                QStringList code{line.text()};
                while (i + 1 < lines.size() && lines.at(i + 1).kind == Kind::Code
                       && lines.at(i + 1).block == line.block) {
                    code.append(lines.at(++i).text());
                }
                auto fence = QStringLiteral("```");
                while (std::any_of(
                    code.cbegin(), code.cend(), [&fence](const QString& text) { return text.contains(fence); })) {
                    fence += QLatin1Char('`');
                }
                result << fence + line.language << code << fence;
            } else if (known) {
                result.append(line.source);
            } else if (line.kind == Kind::Heading) {
                result.append(QString(line.level, QLatin1Char('#')) + QLatin1Char(' ') + spell(line.runs));
            } else if (line.kind == Kind::Quote) {
                auto text = spell(line.runs);
                if (text.startsWith(QLatin1Char('>'))) {
                    text.prepend(QLatin1Char('\\'));
                }
                result.append(QString(line.level, QLatin1Char('>')) + QLatin1Char(' ') + text);
            } else if (line.kind == Kind::Rule) {
                result.append(QStringLiteral("---"));
            } else if (line.kind == Kind::Table) {
                result.append(writeTable(line));
            } else {
                auto text = guarded(spell(line.runs));
                const auto columns = columnsOf(text);
                if (columns && !result.isEmpty() && cellsOf(result.last()).size() == columns->size()) {
                    text.prepend(QChar::Nbsp); // Or the line before would be a table
                }
                result.append(text);
            }
        }
        return result.join(QLatin1Char('\n'));
    }
} // namespace

QString Line::text() const
{
    QString result;
    for (const auto& run : runs) {
        result += run.text;
    }
    return result;
}

bool Line::isSame(const Line& other) const
{
    return kind == other.kind && level == other.level && checked == other.checked && runs == other.runs
           && language == other.language && columns == other.columns && rows == other.rows;
}

Runs NoteMarkdown::parseText(const QString& text)
{
    static const QRegularExpression number(QStringLiteral("^(\\d+)\\\\\\.(.*)$"));
    if (text.size() > 1 && text.at(0) == QLatin1Char('\\') && EscapableFirst.contains(text.at(1))) {
        return tidy(Runs{{text.mid(1, 1), 0, {}}} + parsePart(text.mid(2), 0, {}));
    }
    if (const auto match = number.match(text); match.hasMatch()) {
        return tidy(Runs{{match.captured(1) + QLatin1Char('.'), 0, {}}} + parsePart(match.captured(2), 0, {}));
    }
    return parsePart(text, 0, {});
}

QList<Line> NoteMarkdown::parse(const QString& markdown)
{
    static const QRegularExpression fence(QStringLiteral("^(`{3,}|~{3,})\\s*([^`~]*)$"));
    static const QRegularExpression heading(QStringLiteral("^(#{1,6}) (.*)$"));
    static const QRegularExpression quote(QStringLiteral("^((?:> ?)+)(.*)$"));
    static const QRegularExpression item(
        QStringLiteral("^(\\s*)(?:([-*+])|(\\d{1,2})[.)]) (?:\\[([ xX])\\](?: |$))?(.*)$"));
    auto text = markdown;
    text.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const auto source = text.split(QLatin1Char('\n'));
    QList<Line> result;
    QList<int> indents;
    int blocks = 0;
    for (qsizetype i = 0; i < source.size(); ++i) {
        const auto& raw = source.at(i);
        Line line;
        line.source = raw.isNull() ? QStringLiteral("") : raw;
        if (const auto match = fence.match(raw); match.hasMatch()) {
            const auto mark = match.captured(1);
            auto end = i + 1;
            const auto closes = [&mark](const QString& candidate) {
                const auto trimmed = candidate.trimmed();
                return trimmed.size() >= mark.size() && trimmed == QString(trimmed.size(), mark.at(0));
            };
            while (end < source.size() && !closes(source.at(end))) {
                ++end;
            }
            if (end < source.size()) {
                line.kind = Kind::Code;
                line.language = match.captured(2).trimmed();
                line.block = ++blocks;
                line.source = QString();
                for (auto at = i + 1; at < end || at == i + 1; ++at) {
                    const auto code = at < end ? source.at(at) : QString();
                    line.runs.clear();
                    if (!code.isEmpty()) {
                        line.runs.append(Run{code, 0, QString()});
                    }
                    result.append(line);
                }
                indents.clear();
                i = end;
                continue;
            }
        }
        if (raw.contains(QLatin1Char('|')) && i + 1 < source.size()) {
            const auto columns = columnsOf(source.at(i + 1));
            if (columns && cellsOf(raw).size() == columns->size()) {
                line.kind = Kind::Table;
                line.columns = *columns;
                QStringList rows{raw, source.at(i + 1)};
                while (i + rows.size() < source.size() && source.at(i + rows.size()).contains(QLatin1Char('|'))) {
                    rows.append(source.at(i + rows.size()));
                }
                for (qsizetype row = 0; row < rows.size(); ++row) {
                    if (row == 1) {
                        continue;
                    }
                    const auto cells = cellsOf(rows.at(row));
                    QList<Runs> parsed;
                    for (qsizetype column = 0; column < columns->size(); ++column) {
                        parsed.append(parseText(cells.value(column)));
                    }
                    line.rows.append(parsed);
                }
                line.source = rows.join(QLatin1Char('\n'));
                i += rows.size() - 1;
                indents.clear();
                result.append(line);
                continue;
            }
        }
        const auto listed = item.match(raw);
        if (listed.hasMatch() && !isRule(raw.trimmed())
            && (listed.captured(4).isEmpty() || listed.captured(3).isEmpty())) {
            int indent = 0;
            const auto blank = listed.captured(1);
            for (const auto& c : blank) {
                indent += c == QLatin1Char('\t') ? 4 : 1;
            }
            while (!indents.isEmpty() && indent <= indents.last()) {
                indents.removeLast();
            }
            line.level = static_cast<int>(indents.size());
            indents.append(indent);
            line.kind = !listed.captured(4).isEmpty()   ? Kind::Check
                        : !listed.captured(3).isEmpty() ? Kind::Numbered
                                                        : Kind::Bullet;
            line.checked = listed.captured(4).compare(QLatin1String("x"), Qt::CaseInsensitive) == 0;
            line.runs = parseText(listed.captured(5));
            result.append(line);
            continue;
        }
        if (!raw.trimmed().isEmpty()) {
            indents.clear();
        }
        const auto match = heading.match(raw);
        const auto quoted = quote.match(raw);
        if (isRule(raw)) {
            line.kind = Kind::Rule;
        } else if (match.hasMatch()) {
            line.kind = Kind::Heading;
            line.level = static_cast<int>(match.captured(1).size());
            line.runs = parseText(match.captured(2));
        } else if (quoted.hasMatch()) {
            line.kind = Kind::Quote;
            line.level = static_cast<int>(quoted.captured(1).count(QLatin1Char('>')));
            line.runs = parseText(quoted.captured(2));
        } else {
            line.runs = parseText(raw);
        }
        result.append(line);
    }
    return result;
}

QString NoteMarkdown::write(const QList<Line>& lines)
{
    const auto result = compose(lines, true);
    // A line may mean something else next to new neighbors. Then all of them are written anew.
    const auto again = parse(result);
    if (std::equal(again.cbegin(), again.cend(), lines.cbegin(), lines.cend(), [](const Line& a, const Line& b) {
            return a.isSame(b);
        })) {
        return result;
    }
    return compose(lines, false);
}

Runs NoteMarkdown::tidy(const Runs& runs)
{
    QString text;
    QList<Run> each; // One for each character
    for (const auto& run : runs) {
        text += run.text;
        for (qsizetype i = 0; i < run.text.size(); ++i) {
            each.append({{}, run.style, run.link});
        }
    }
    const auto isBare = [&](qsizetype i) { return text.at(i).isSpace() && !(each.at(i).style & Code); };
    for (const int style : {int(Bold), int(Italic), int(Strike)}) {
        for (qsizetype start = 0; start < each.size(); ++start) {
            if (!(each.at(start).style & style)) {
                continue;
            }
            auto end = start;
            while (end < each.size() && (each.at(end).style & style)) {
                ++end;
            }
            for (auto i = start; i < end && isBare(i); ++i) {
                each[i].style &= ~style;
            }
            for (auto i = end - 1; i >= start && isBare(i); --i) {
                each[i].style &= ~style;
            }
            start = end;
        }
    }
    Runs result;
    for (qsizetype i = 0; i < each.size(); ++i) {
        if (result.isEmpty() || result.last().style != each.at(i).style || result.last().link != each.at(i).link) {
            result.append(each.at(i));
        }
        result.last().text += text.at(i);
    }
    return result;
}

bool NoteMarkdown::isSafeLink(const QString& link)
{
    static const QStringList schemes{
        QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("mailto"), QStringLiteral("tel")};
    const QUrl url(link);
    return url.isValid() && schemes.contains(url.scheme().toLower());
}

QString NoteMarkdown::html(const QList<Line>& lines)
{
    const auto inlined = [](const Runs& runs) {
        QString result;
        for (const auto& run : runs) {
            auto text = run.text.toHtmlEscaped();
            const auto wrap = [&](int style, const char* tag) {
                if (run.style & style) {
                    text = QStringLiteral("<%1>%2</%1>").arg(QLatin1String(tag), text);
                }
            };
            wrap(Code, "tt");
            wrap(Bold, "b");
            wrap(Italic, "i");
            wrap(Strike, "s");
            wrap(Underline, "u");
            if (isSafeLink(run.link)) {
                text = QStringLiteral("<a href=\"%1\">%2</a>").arg(run.link.toHtmlEscaped(), text);
            }
            result += text;
        }
        return result;
    };
    QString result;
    QList<int> numbers;
    for (const auto& line : lines) {
        const auto text = inlined(line.runs);
        const auto listed = [&](const QString& marker) {
            result += QStringLiteral("<p style=\"margin-top:2px; margin-bottom:2px; margin-left:%1px; "
                                     "text-indent:-20px;\">%2&nbsp;&nbsp;%3</p>")
                          .arg(QString::number(22 * (line.level + 1)), marker, text);
        };
        if (!isList(line.kind)) {
            if (line.kind != Kind::Text || !line.text().trimmed().isEmpty()) {
                numbers.clear();
            }
        } else {
            numbers.resize(line.level + 1);
            numbers[line.level] = line.kind == Kind::Numbered ? numbers.at(line.level) + 1 : 0;
        }
        switch (line.kind) {
        case Kind::Heading:
            result += QStringLiteral("<h%1>%2</h%1>").arg(QString::number(line.level), text);
            break;
        case Kind::Bullet:
            listed(QStringLiteral("•"));
            break;
        case Kind::Numbered:
            listed(QString::number(numbers.at(line.level)) + QLatin1Char('.'));
            break;
        case Kind::Check:
            listed(line.checked ? QStringLiteral("☑") : QStringLiteral("☐"));
            break;
        case Kind::Quote:
            result += QStringLiteral("<p style=\"margin-top:2px; margin-bottom:2px; margin-left:%1px; color:#666666;\">"
                                     "%2</p>")
                          .arg(QString::number(18 * line.level), text.isEmpty() ? QStringLiteral("&nbsp;") : text);
            break;
        case Kind::Code:
            result += QStringLiteral("<pre style=\"margin:0px; background-color:#f1f1f1;\">%1</pre>")
                          .arg(line.text().isEmpty() ? QStringLiteral(" ") : line.text().toHtmlEscaped());
            break;
        case Kind::Rule:
            result += QStringLiteral("<hr/>");
            break;
        case Kind::Table: {
            result += QStringLiteral("<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" "
                                     "style=\"border-collapse:collapse;\" width=\"100%\">");
            for (qsizetype row = 0; row < line.rows.size(); ++row) {
                result += QStringLiteral("<tr>");
                for (qsizetype column = 0; column < line.columns.size(); ++column) {
                    const auto alignment = line.columns.at(column);
                    result += QStringLiteral("<%1 align=\"%2\">%3</%1>")
                                  .arg(row == 0 ? QStringLiteral("th") : QStringLiteral("td"),
                                       alignment == Qt::AlignHCenter ? QStringLiteral("center")
                                       : alignment == Qt::AlignRight ? QStringLiteral("right")
                                                                     : QStringLiteral("left"),
                                       inlined(line.rows.at(row).value(column)));
                }
                result += QStringLiteral("</tr>");
            }
            result += QStringLiteral("</table>");
            break;
        }
        default:
            result += QStringLiteral("<p style=\"margin-top:3px; margin-bottom:3px;\">%1</p>")
                          .arg(text.isEmpty() ? QStringLiteral("&nbsp;") : text);
        }
    }
    return result;
}
