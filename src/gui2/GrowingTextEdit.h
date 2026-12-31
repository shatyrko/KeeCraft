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

#ifndef KEEWARDEN_GROWINGTEXTEDIT_H
#define KEEWARDEN_GROWINGTEXTEDIT_H

#include <QPlainTextEdit>

// A few lines high when it is empty, grows with its text, and scrolls when that gets long
class GrowingTextEdit final : public QPlainTextEdit
{
public:
    static constexpr int FewestLines = 3;
    static constexpr int MostLines = 13;

    explicit GrowingTextEdit(QWidget* parent, int fewestLines = FewestLines);

protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void fit();

    const int m_fewestLines;
};

#endif // KEEWARDEN_GROWINGTEXTEDIT_H
