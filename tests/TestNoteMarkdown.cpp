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

#include "gui2/NoteMarkdown.h"

#include <QRandomGenerator>
#include <QTest>

using namespace NoteMarkdown;

class TestNoteMarkdown : public QObject
{
    Q_OBJECT

private slots:
    void testLines();
    void testStyles_data();
    void testStyles();
    void testPlainTextStaysPlain_data();
    void testPlainTextStaysPlain();
    void testUnchangedStays();
    void testOnlyTheChangedLineIsWritten();
    void testNumbers();
    void testTextThatLooksLikeMarkdown();
    void testAnyText();
    void testLinks();
};

namespace
{
    // As if every line had been typed anew
    QString rewritten(const QString& markdown)
    {
        auto lines = parse(markdown);
        for (auto& line : lines) {
            line.source = QString();
        }
        return write(lines);
    }

    bool isSame(const QList<Line>& a, const QList<Line>& b)
    {
        return std::equal(a.cbegin(), a.cend(), b.cbegin(), b.cend(), [](const Line& one, const Line& other) {
            return one.isSame(other);
        });
    }
} // namespace

void TestNoteMarkdown::testLines()
{
    const auto lines =
        parse(QStringLiteral("# Title\n\ntext\n- one\n  - two\n3. three\n- [x] done\n- [ ] open\n>> said\n"
                             "---\n```sh\nls\n\n```\n| A | B |\n| :-- | --: |\n| 1 | 2\\|3 |\nend"));
    QList<Kind> kinds;
    for (const auto& line : lines) {
        kinds.append(line.kind);
    }
    QCOMPARE(kinds,
             (QList<Kind>{Kind::Heading,
                          Kind::Text,
                          Kind::Text,
                          Kind::Bullet,
                          Kind::Bullet,
                          Kind::Numbered,
                          Kind::Check,
                          Kind::Check,
                          Kind::Quote,
                          Kind::Rule,
                          Kind::Code,
                          Kind::Code,
                          Kind::Table,
                          Kind::Text}));
    QCOMPARE(lines.at(0).level, 1);
    QCOMPARE(lines.at(4).level, 1);
    QVERIFY(lines.at(6).checked && !lines.at(7).checked);
    QCOMPARE(lines.at(8).level, 2);
    QCOMPARE(lines.at(10).language, QStringLiteral("sh"));
    const auto& table = lines.at(12);
    QCOMPARE(table.columns, (QList<Qt::Alignment>{Qt::AlignLeft, Qt::AlignRight}));
    QCOMPARE(table.rows.at(1).at(1), (Runs{{QStringLiteral("2|3"), 0, {}}}));
    // Not closed: just text
    QCOMPARE(parse(QStringLiteral("```\ntext")).first().kind, Kind::Text);
    // A year is no list
    QCOMPARE(parse(QStringLiteral("2024. A good one")).first().kind, Kind::Text);
}

void TestNoteMarkdown::testStyles_data()
{
    QTest::addColumn<QString>("markdown");
    QTest::addColumn<int>("style");
    QTest::newRow("bold") << "a **b** c" << int(Bold);
    QTest::newRow("bold, underscores") << "a __b__ c" << int(Bold);
    QTest::newRow("italic") << "a *b* c" << int(Italic);
    QTest::newRow("both") << "a ***b*** c" << (Bold | Italic);
    QTest::newRow("strike") << "a ~~b~~ c" << int(Strike);
    QTest::newRow("underline") << "a <u>b</u> c" << int(Underline);
    QTest::newRow("code") << "a `b` c" << int(Code);
    QTest::newRow("nested") << "a ~~<u>**b**</u>~~ c" << (Bold | Underline | Strike);
}

void TestNoteMarkdown::testStyles()
{
    QFETCH(QString, markdown);
    QFETCH(int, style);
    const auto runs = parseText(markdown);
    QCOMPARE(runs,
             (Runs{{QStringLiteral("a "), 0, {}}, {QStringLiteral("b"), style, {}}, {QStringLiteral(" c"), 0, {}}}));
    QVERIFY(isSame(parse(rewritten(markdown)), parse(markdown)));
}

void TestNoteMarkdown::testPlainTextStaysPlain_data()
{
    QTest::addColumn<QString>("text");
    for (const auto* text : {"2 * 3 * 4",
                             "snake_case_name",
                             "5 < 6",
                             "C:\\Users\\me",
                             "~/notes",
                             "a ** b",
                             "#tag",
                             "-5",
                             "1.5",
                             "[x]",
                             "a [b] (c)",
                             "p~4",
                             "`open",
                             "**",
                             "***",
                             "x|y",
                             "https://a.b/c_d_e"}) {
        QTest::newRow(text) << QString::fromLatin1(text);
    }
}

void TestNoteMarkdown::testPlainTextStaysPlain()
{
    QFETCH(QString, text);
    if (text != QLatin1String("***")) { // A line of its own is a rule
        QCOMPARE(parse(text).first().runs, (Runs{{text, 0, {}}}));
        QCOMPARE(rewritten(text), text);
    }
}

void TestNoteMarkdown::testUnchangedStays()
{
    // Nothing of it is how it would be written here
    const auto note =
        QStringLiteral("* one\n    * two\n1) first\n1) second\n__b__ and _i_\n~~~\ncode\n~~~\n|a|b|\n|-|-|\n|1|2|\n"
                       "***\n\n\ntrailing  \n");
    auto expected = note;
    expected.replace(QLatin1String("~~~"), QLatin1String("```"));
    QCOMPARE(write(parse(note)), expected);
}

void TestNoteMarkdown::testOnlyTheChangedLineIsWritten()
{
    auto lines = parse(QStringLiteral("* one\n* two\n__three__\nold"));
    lines[3].runs = {{QStringLiteral("new"), Bold, {}}};
    lines[3].source = QString();
    QCOMPARE(write(lines), QStringLiteral("* one\n* two\n__three__\n**new**"));
    lines = parse(QStringLiteral("- [ ] milk\n- [ ] eggs"));
    lines[1].checked = true;
    lines[1].source = QString();
    QCOMPARE(write(lines), QStringLiteral("- [ ] milk\n- [x] eggs"));
}

void TestNoteMarkdown::testNumbers()
{
    auto lines = parse(QStringLiteral("5. five\n6. six\n7. seven"));
    Line added = lines.at(1);
    added.source = QString();
    lines.insert(1, added);
    QCOMPARE(write(lines), QStringLiteral("5. five\n6. six\n7. six\n8. seven"));
    QCOMPARE(write(parse(QStringLiteral("1. a\n1. b\n1. c"))), QStringLiteral("1. a\n1. b\n1. c"));
    QCOMPARE(rewritten(QStringLiteral("1. a\n   - b\n2. c")), QStringLiteral("1. a\n   - b\n2. c"));
}

void TestNoteMarkdown::testTextThatLooksLikeMarkdown()
{
    for (const auto* text : {"# no title",
                             "- no item",
                             "+ no item",
                             "1. no item",
                             "> no quote",
                             "---",
                             "```",
                             "**a**",
                             "*a*",
                             "`a`",
                             "[a](b)",
                             "<u>a</u>",
                             "~~a~~",
                             "\\*a",
                             "  - deep",
                             "| a |",
                             "a\\",
                             "\\\\"}) {
        Line line;
        line.runs = {{QString::fromLatin1(text), 0, {}}};
        const auto again = parse(write({line}));
        QCOMPARE(again.size(), 1);
        QCOMPARE(again.first().kind, Kind::Text);
        QCOMPARE(again.first().text().replace(QChar::Nbsp, QLatin1Char(' ')), line.text());
    }
}

void TestNoteMarkdown::testAnyText()
{
    // Whatever is in a note: nothing gets lost, and writing it a second time changes nothing
    QRandomGenerator random(7);
    const auto alphabet = QStringLiteral("ab  **__~~``[]()<u></u>\\|#->+1.!:\n\n\n");
    for (int round = 0; round < 4000; ++round) {
        QString text;
        for (int i = random.bounded(40); i >= 0; --i) {
            text += alphabet.at(random.bounded(static_cast<int>(alphabet.size())));
        }
        const auto lines = parse(text);
        const auto kept = write(lines);
        QVERIFY2(isSame(parse(kept), lines), qPrintable(text));
        const auto anew = rewritten(text);
        const auto again = parse(anew);
        QString before;
        QString after;
        for (const auto& line : lines) {
            before += line.text();
        }
        for (const auto& line : again) {
            after += line.text();
        }
        before.remove(QChar::Nbsp).remove(QLatin1Char(' ')); // Spaces may be added to keep text from being a table
        after.remove(QChar::Nbsp).remove(QLatin1Char(' '));
        QVERIFY2(before == after,
                 qPrintable(text + QStringLiteral("\n=>\n") + anew + QStringLiteral("\n[") + before
                            + QStringLiteral("]\n[") + after));
        QVERIFY2(rewritten(anew) == anew, qPrintable(text + QStringLiteral("\n=>\n") + anew));
    }
}

void TestNoteMarkdown::testLinks()
{
    QCOMPARE(parseText(QStringLiteral("[a](https://b.c/d_(e))")),
             (Runs{{QStringLiteral("a"), 0, QStringLiteral("https://b.c/d_(e)")}}));
    QVERIFY(isSafeLink(QStringLiteral("https://a.b")) && isSafeLink(QStringLiteral("mailto:a@b.c")));
    for (const auto* link : {"file:///etc/passwd", "javascript:x", "smb://a", "a.b", "", "/bin/sh"}) {
        QVERIFY(!isSafeLink(QString::fromLatin1(link)));
    }
    QVERIFY(html(parse(QStringLiteral("<b>x</b> [a](javascript:x)"))).contains(QStringLiteral("&lt;b&gt;x")));
    QVERIFY(!html(parse(QStringLiteral("[a](javascript:x)"))).contains(QStringLiteral("javascript")));
}

QTEST_GUILESS_MAIN(TestNoteMarkdown)
#include "TestNoteMarkdown.moc"
