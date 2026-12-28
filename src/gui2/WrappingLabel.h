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

#ifndef KEEPASSXC_WRAPPINGLABEL_H
#define KEEPASSXC_WRAPPINGLABEL_H

#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QResizeEvent>
#include <QStyle>
#include <QStyleOption>
#include <QTextLayout>

#include <algorithm>
#include <cmath>

inline int layoutWrappedLines(const QString& text,
                              const QFont& font,
                              int innerWidth,
                              QPainter* painter = nullptr,
                              const QPoint& origin = {})
{
    const QFontMetrics fm(font);
    if (text.isEmpty()) {
        return fm.lineSpacing() + 2;
    }
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    int totalHeight = 0;
    const int wrapWidth = std::max(1, innerWidth);
    const auto paragraphs = text.split(QLatin1Char('\n'));
    for (const auto& para : paragraphs) {
        if (para.isEmpty()) {
            totalHeight += fm.lineSpacing();
            continue;
        }
        QTextLayout textLayout(para, font);
        textLayout.setTextOption(option);
        textLayout.beginLayout();
        while (true) {
            QTextLine line = textLayout.createLine();
            if (!line.isValid()) {
                break;
            }
            line.setLineWidth(wrapWidth);
            line.setPosition(QPointF(0, totalHeight));
            totalHeight += static_cast<int>(std::ceil(line.height()));
        }
        textLayout.endLayout();
        if (painter) {
            textLayout.draw(painter, origin);
        }
    }
    return std::max(fm.lineSpacing(), totalHeight) + 2;
}

class WrappingLabel final : public QLabel
{
public:
    explicit WrappingLabel(const QString& text, QWidget* parent = nullptr)
        : QLabel(text, parent)
    {
        setTextFormat(Qt::PlainText);
        setWordWrap(true);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    bool hasHeightForWidth() const override
    {
        return true;
    }

    int heightForWidth(int width) const override
    {
        const auto margins = contentsMargins();
        const QRect cr = contentsRect();
        const int horizInset = rect().isValid() && !rect().isEmpty() ? std::max(0, rect().width() - cr.width())
                                                                     : (margins.left() + margins.right());
        const int vertInset = rect().isValid() && !rect().isEmpty() ? std::max(0, rect().height() - cr.height())
                                                                    : (margins.top() + margins.bottom());
        const int innerW = std::max(1, width - horizInset);
        return layoutWrappedLines(text(), font(), innerW) + vertInset;
    }

    QSize sizeHint() const override
    {
        const int targetW = width() > 0 ? width() : 320;
        return QSize(targetW, heightForWidth(targetW));
    }

    QSize minimumSizeHint() const override
    {
        const int targetW = width() > 0 ? width() : 320;
        return QSize(0, heightForWidth(targetW));
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QLabel::resizeEvent(event);
        if (event->oldSize().width() != event->size().width()) {
            updateGeometry();
        }
    }

    void changeEvent(QEvent* event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange
            || event->type() == QEvent::Polish || event->type() == QEvent::ContentsRectChange) {
            updateGeometry();
        }
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        QStyleOption opt;
        opt.initFrom(this);
        style()->drawPrimitive(QStyle::PE_Widget, &opt, &painter, this);
        painter.setFont(font());
        painter.setPen(opt.palette.color(isEnabled() ? QPalette::Active : QPalette::Disabled, foregroundRole()));
        const QRect cr = contentsRect();
        layoutWrappedLines(text(), font(), std::max(1, cr.width()), &painter, cr.topLeft());
    }
};

#endif // KEEPASSXC_WRAPPINGLABEL_H
