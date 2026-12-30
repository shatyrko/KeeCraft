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

#ifndef KEEWARDEN_NOTEEDIT_H
#define KEEWARDEN_NOTEEDIT_H

#include "NoteMarkdown.h"

#include <QTextEdit>

class QTextTable;

// A note as formatted text, as tall as its content. It is edited in place, or only shown.
class NoteEdit final : public QTextEdit
{
    Q_OBJECT

public:
    // How much larger than the text
    static qreal headingScale(int level);
    explicit NoteEdit(bool editable, QWidget* parent = nullptr);

    void setMarkdown(const QString& markdown);
    QString markdown() const;
    void setMinimumContentHeight(int height);
    void wipe();
    void revealCursor();

    NoteMarkdown::Kind currentKind() const;
    int currentLevel() const;
    int currentStyle() const;
    bool isInTable() const;

    // Makes the selected lines that kind, or text again if they are already
    void setKind(NoteMarkdown::Kind kind, int level = 0);
    void toggleStyle(int style);
    void indent(int step);
    // The link at the cursor, or the selection to make one of. It gets selected.
    std::pair<QString, QString> selectLink();
    void setLink(const QString& address, const QString& text);
    void insertNewTable();
    void addTableRow();
    void addTableColumn();
    void removeTableRow();
    void removeTableColumn();
    void removeTable();
    void insertMarkdown(const QString& text);
    void setTicksAllowed(bool allowed);

signals:
    void edited();
    // A check box in a note that is only shown
    void ticked(const QString& markdown);
    // A double click in a note that is only shown
    void editRequested(int position);
    void findRequested();
    void findNextRequested(bool backwards);
    void linkRequested();
    void stateChanged();

protected:
    bool event(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    QMimeData* createMimeDataFromSelection() const override;
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void insertFromMimeData(const QMimeData* source) override;

private:
    using Line = NoteMarkdown::Line;
    using Kind = NoteMarkdown::Kind;

    QTextBlockFormat blockFormat(const Line& line) const;
    QTextCharFormat charFormat(const Line& line, int style, const QString& link, bool header = false) const;
    void insertLines(QTextCursor& cursor, const QList<Line>& lines);
    void insertRuns(QTextCursor& cursor, const Line& line, bool header = false);
    void insertTable(QTextCursor& cursor, const Line& line);
    Line lineOf(const QTextBlock& block, int from = 0, int to = -1) const;
    Line lineOf(QTextTable* table) const;
    QList<Line> lines(int from = 0, int to = -1) const;
    // The formats of a line follow from what it is
    void restyle(const QTextBlock& block, const Line& line);
    void restyleTable(QTextTable* table);
    QList<QTextBlock> selectedBlocks() const;
    void setLineKind(const QTextBlock& block, Kind kind, int level, bool checked = false, int group = 0);
    void typeWith(int style);
    void leaveStyle();
    bool enter();
    bool leaveLine();
    void moveCell(int step);
    void applyMarkerShortcut();
    void applyStyleShortcut();
    QTextBlock checkBoxAt(const QPoint& position) const;
    QRectF checkBoxRect(const QTextBlock& block) const;
    void toggleCheck(const QTextBlock& block);
    int numberOf(const QTextBlock& block) const;
    void fitHeight();
    void openLink(const QPoint& position);

    QString m_source;
    int m_minimumHeight = 0;
    bool m_ticksAllowed = false;
    QPoint m_pressed;
};

#endif // KEEWARDEN_NOTEEDIT_H
