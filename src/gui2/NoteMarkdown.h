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

#ifndef KEEWARDEN_NOTEMARKDOWN_H
#define KEEWARDEN_NOTEMARKDOWN_H

#include <QList>
#include <QString>

// A secure note between its Markdown text and the lines on the screen. Every line of the text is a line of its own, so
// notes from before keep their look. Only what was changed is written anew, everything else stays as it was typed.
namespace NoteMarkdown
{
    enum Style
    {
        Bold = 1,
        Italic = 2,
        Strike = 4,
        Underline = 8, // Markdown has none, <u> is what it allows
        Code = 16
    };

    enum class Kind
    {
        Text,
        Heading, // The level is 1 to 6
        Bullet, // The level is how deep it is nested, from 0
        Numbered,
        Check,
        Quote, // The level is the number of marks
        Code, // One line of a block
        Rule,
        Table
    };

    struct Run
    {
        QString text;
        int style = 0;
        QString link;
        bool operator==(const Run& other) const = default;
    };
    using Runs = QList<Run>;

    struct Line
    {
        Kind kind = Kind::Text;
        int level = 0;
        bool checked = false;
        Runs runs;
        QString language; // Of a code block
        int block = 0; // Lines of the same code block have the same number
        QList<Qt::Alignment> columns; // Of a table, 0 if not given
        QList<QList<Runs>> rows; // The first one is the header
        QString source; // As it was typed, null if unknown

        QString text() const;
        // The same on the screen
        bool isSame(const Line& other) const;
    };

    QList<Line> parse(const QString& markdown);
    Runs parseText(const QString& text);
    // Uses the source of every line that has one, so clear it when the line changes
    QString write(const QList<Line>& lines);
    // Joins equal neighbors and takes spaces out of the ends of bold and the like, where Markdown cannot have them
    Runs tidy(const Runs& runs);
    // For printing
    QString html(const QList<Line>& lines);
    // Links that may be opened: a note can come from someone else
    bool isSafeLink(const QString& link);
} // namespace NoteMarkdown

#endif // KEEWARDEN_NOTEMARKDOWN_H
