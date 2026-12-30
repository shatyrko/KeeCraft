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

#ifndef KEEWARDEN_NOTEPANEL_H
#define KEEWARDEN_NOTEPANEL_H

#include <QPointer>
#include <QWidget>
#include <functional>

class NoteEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

// A secure note as a page: formatted or as Markdown, with what can be done to it in a row of buttons
class NotePanel final : public QWidget
{
    Q_OBJECT

public:
    explicit NotePanel(bool editable, QWidget* parent = nullptr);

    // Whether an entry of this type is a page of text and not a card of fields
    static bool isNoteType(const QString& typeName);
    static QByteArray pdf(const QString& title, const QString& markdown);

    // Sits above the note. It can be put somewhere else, where it does not scroll away.
    QWidget* toolbar() const;
    void setMarkdown(const QString& markdown);
    QString markdown() const;
    // Hidden until asked for. The text is only read then.
    void setConcealed(const std::function<QString()>& text);
    void setTicksAllowed(bool allowed);
    void setCursorPosition(int position);
    void wipe();

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();
    void ticked(const QString& markdown);
    void editRequested(int position);
    void copyRequested();
    void exportRequested(bool pdf);

private:
    void buildEditTools(class QHBoxLayout* row);
    void buildViewTools(class QHBoxLayout* row);
    void buildFindBar();
    void buildLinkBar();
    void showSource(bool source);
    void showNote();
    void fitSource();
    void updateTools();
    void fitTools();
    void openFind();
    void find(bool backwards, bool fromHere = false);
    void openLink();
    void applyLink();

    const bool m_editable;
    bool m_loading = false;
    bool m_concealed = false;
    std::function<QString()> m_secret;
    QWidget* m_toolbar;
    NoteEdit* m_note;
    QPlainTextEdit* m_source;
    QWidget* m_concealBar = nullptr;
    QLabel* m_mask = nullptr;
    QPushButton* m_reveal = nullptr;
    QPushButton* m_kind = nullptr;
    QPushButton* m_table = nullptr;
    QPushButton* m_sourceButton = nullptr;
    QHash<int, QPushButton*> m_styles;
    QHash<int, QPushButton*> m_kinds;
    QList<QWidget*> m_formatTools;
    QList<QWidget*> m_spareTools; // The first ones make room in a narrow window
    QWidget* m_findBar;
    QLineEdit* m_findText;
    QLabel* m_findCount;
    QWidget* m_linkBar;
    QPointer<QWidget> m_page; // What can be seen of the pane
    QLineEdit* m_linkAddress;
    QLineEdit* m_linkText;
};

#endif // KEEWARDEN_NOTEPANEL_H
