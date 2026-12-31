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

#include "GrowingTextEdit.h"

#include <QAbstractTextDocumentLayout>
#include <QEvent>
#include <QScrollArea>
#include <QTextBlock>
#include <QTextLayout>
#include <QTimer>

#include <algorithm>
#include <cmath>

GrowingTextEdit::GrowingTextEdit(QWidget* parent, int fewestLines)
    : QPlainTextEdit(parent)
    , m_fewestLines(fewestLines)
{
    if (fewestLines == 1) {
        // As high as a field for one line
        document()->setDocumentMargin(1);
    }
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this] { fit(); });
    fit();
}

void GrowingTextEdit::changeEvent(QEvent* event)
{
    QPlainTextEdit::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        fit();
    }
}

void GrowingTextEdit::resizeEvent(QResizeEvent* event)
{
    QPlainTextEdit::resizeEvent(event);
    fit();
}

void GrowingTextEdit::showEvent(QShowEvent* event)
{
    QPlainTextEdit::showEvent(event);
    fit();
}

void GrowingTextEdit::fit()
{
    // Every line has its own height, a letter of another font can be taller
    int lines = 0;
    qreal text = 0;
    for (auto block = document()->firstBlock(); block.isValid() && lines <= MostLines; block = block.next()) {
        const auto* layout = block.layout();
        for (int i = 0; i < std::max(1, layout->lineCount()) && ++lines <= MostLines; ++i) {
            text += i < layout->lineCount() ? layout->lineAt(i).height() : fontMetrics().lineSpacing();
        }
    }
    text += std::max(0, m_fewestLines - lines) * fontMetrics().lineSpacing();
    const int around = height() - viewport()->height();
    // One more pixel, or Qt takes the last line for one that does not fit
    const int wanted = static_cast<int>(std::ceil(text + document()->documentMargin() * 2)) + 1 + around;
    setVerticalScrollBarPolicy(lines > MostLines ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    if (minimumHeight() == wanted && maximumHeight() == wanted) {
        return;
    }
    setFixedHeight(std::max(0, wanted));
    if (!hasFocus()) {
        return;
    }
    // The line that is being typed stays in sight when the box grows out of the page
    QTimer::singleShot(0, this, [this] {
        for (auto* above = parentWidget(); above; above = above->parentWidget()) {
            if (auto* area = qobject_cast<QScrollArea*>(above); area && area->widget()) {
                const auto line = cursorRect();
                const auto spot = viewport()->mapTo(area->widget(), line.bottomLeft());
                area->ensureVisible(spot.x(), spot.y(), 0, line.height() * 2);
                return;
            }
        }
    });
}
