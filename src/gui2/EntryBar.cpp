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

#include "EntryBar.h"

#include "EntryIconButton.h"
#include "ModernTheme.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>

#include <algorithm>

namespace
{
    // As wide as its text, or narrower with dots at the end
    class EndingLabel final : public QLabel
    {
    public:
        EndingLabel(const QString& role, QWidget* parent)
            : QLabel(parent)
        {
            setTextFormat(Qt::PlainText);
            setProperty("role", role);
            setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        }

        QSize minimumSizeHint() const override
        {
            return {std::min(60, sizeHint().width()), sizeHint().height()};
        }

        QSize sizeHint() const override
        {
            ensurePolished();
            return {fontMetrics().horizontalAdvance(text().simplified()) + 4, fontMetrics().height()};
        }

    protected:
        void changeEvent(QEvent* event) override
        {
            QLabel::changeEvent(event);
            if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
                updateGeometry(); // The style comes later than the text
            }
        }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            painter.setPen(palette().color(foregroundRole()));
            painter.drawText(rect(),
                             Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                             fontMetrics().elidedText(text().simplified(), Qt::ElideRight, width()));
        }

        bool event(QEvent* event) override
        {
            if (event->type() == QEvent::ToolTip) {
                const auto full = text().simplified();
                const bool cut = fontMetrics().horizontalAdvance(full) > width();
                setToolTip(cut ? ModernTheme::plainToolTip(full) : QString());
            }
            return QLabel::event(event);
        }
    };
} // namespace

EntryBar::EntryBar(QWidget* parent)
    : QFrame(parent)
    , m_layout(new QHBoxLayout(this))
{
    setObjectName(QStringLiteral("entryBar"));
    setFixedHeight(Height);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_layout->setContentsMargins(5, 0, 5, 0);
    m_layout->setSpacing(2);
}

void EntryBar::setIcon(QWidget* icon)
{
    if (auto* button = qobject_cast<EntryIconButton*>(icon)) {
        button->setFixedSize(34, 34);
        button->setIconSize(QSize(28, 28));
    }
    m_layout->addSpacing(2);
    m_layout->addWidget(icon, 0, Qt::AlignVCenter);
    m_layout->addSpacing(5);
}

QLabel* EntryBar::setTitle(const QString& title)
{
    if (!m_title) {
        m_title = new EndingLabel(QStringLiteral("paneTitle"), this);
        m_layout->addWidget(m_title, 1, Qt::AlignVCenter);
        m_layout->addSpacing(10);
    }
    m_title->setText(title);
    return m_title;
}

QString EntryBar::title() const
{
    return m_title ? m_title->text() : QString();
}
