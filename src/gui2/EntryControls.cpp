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

#include "EntryControls.h"

#include "ModernTheme.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTextCharFormat>
#include <QToolButton>

#include <algorithm>

void settleLayouts()
{
    for (int round = 0; round < 4; ++round) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    }
}

SteadyButton::SteadyButton(const QStringList& texts, QWidget* parent)
    : QPushButton(texts.value(0), parent)
    , m_texts(texts)
{
}

QSize SteadyButton::sizeHint() const
{
    auto hint = QPushButton::sizeHint();
    const auto metrics = fontMetrics();
    int widest = 0;
    for (const auto& text : m_texts) {
        widest = std::max(widest, metrics.horizontalAdvance(text));
    }
    hint.rwidth() += std::max(0, widest - metrics.horizontalAdvance(text()));
    return hint;
}

QSize SteadyButton::minimumSizeHint() const
{
    return sizeHint();
}

ChoiceButton::ChoiceButton(const QString& name, QMenu* menu, QWidget* parent)
    : QPushButton(parent)
{
    setObjectName(name);
    setProperty("role", QStringLiteral("subtleAction"));
    setProperty("hasMenu", true);
    setAutoDefault(false);
    setIconSize(QSize(16, 16));
    menu->setParent(this, menu->windowFlags());
    setMenu(menu);
}

void ChoiceButton::showChoice(const QIcon& icon, const QString& text, const QString& tip)
{
    setIcon(icon);
    // The space keeps the text away from the icon
    setText(QLatin1Char(' ') + ModernTheme::plainActionText(fontMetrics().elidedText(text, Qt::ElideRight, 190)));
    setToolTip(ModernTheme::plainToolTip(tip));
    setAccessibleName(tip);
    updateGeometry();
}

void TickMenu::mouseReleaseEvent(QMouseEvent* event)
{
    auto* action = actionAt(event->position().toPoint());
    if (action && action->isCheckable() && action->isEnabled()) {
        action->trigger();
        return;
    }
    QMenu::mouseReleaseEvent(event);
}

void TickMenu::keyPressEvent(QKeyEvent* event)
{
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (enter || event->key() == Qt::Key_Space) {
        if (auto* action = activeAction(); action && action->isCheckable()) {
            action->trigger();
        }
        event->accept();
        return;
    }
    QMenu::keyPressEvent(event);
}

DayPicker::DayPicker(QWidget* parent)
    : QCalendarWidget(parent)
{
    setObjectName(QStringLiteral("dayPicker"));
    setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
    const auto c = ModernTheme::colors(QApplication::palette());
    // Not red: nothing is wrong with a weekend
    QTextCharFormat weekend;
    weekend.setForeground(c.labelText);
    setWeekdayTextFormat(Qt::Saturday, weekend);
    setWeekdayTextFormat(Qt::Sunday, weekend);
    const auto arrow = [&](const QString& name, int degrees) {
        auto* button = findChild<QToolButton*>(name);
        if (!button) {
            return;
        }
        QPixmap pixmap(QSize(16, 16) * 3);
        pixmap.setDevicePixelRatio(3);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        ModernTheme::paintFoldArrow(&painter, QPointF(8, 8), degrees, c.primaryText);
        painter.end();
        button->setIcon(pixmap);
        button->setIconSize(QSize(16, 16));
    };
    arrow(QStringLiteral("qt_calendar_prevmonth"), 180);
    arrow(QStringLiteral("qt_calendar_nextmonth"), 0);

    // Everything lies directly on the menu
    auto clear = palette();
    for (const auto role : {QPalette::Base, QPalette::AlternateBase, QPalette::Window}) {
        clear.setColor(role, Qt::transparent);
    }
    setPalette(clear);
    QTextCharFormat header;
    header.setForeground(c.labelText);
    header.setBackground(QColor(Qt::transparent));
    setHeaderTextFormat(header);
    if (auto* bar = findChild<QWidget*>(QStringLiteral("qt_calendar_navigationbar"))) {
        bar->setAutoFillBackground(false);
    }
    if (auto* days = findChild<QAbstractItemView*>()) {
        days->setPalette(clear);
        days->viewport()->setPalette(clear);
        days->viewport()->setAutoFillBackground(false);
        days->viewport()->setAttribute(Qt::WA_OpaquePaintEvent, false);
    }
}

void DayPicker::paintCell(QPainter* painter, const QRect& rect, QDate date) const
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const bool chosen = date == selectedDate();
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (chosen) {
        const qreal size = std::min(rect.width(), rect.height()) - 1;
        QRectF circle(0, 0, size, size);
        circle.moveCenter(QRectF(rect).center());
        painter->setPen(Qt::NoPen);
        painter->setBrush(c.accent);
        painter->drawEllipse(circle);
    }
    const bool otherMonth = date.month() != monthShown();
    painter->setPen(chosen ? c.accentText : otherMonth ? c.infoText : c.primaryText);
    if (otherMonth && !chosen) {
        painter->setOpacity(0.6);
    }
    painter->drawText(rect, Qt::AlignCenter, locale().toString(date.day()));
    painter->restore();
}

FoldButton::FoldButton(const QString& title, QWidget* content, QWidget* parent)
    : QPushButton(title, parent)
{
    setFlat(true);
    setCheckable(true);
    setAutoDefault(false);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto bold = font();
    bold.setPointSizeF(10);
    bold.setWeight(QFont::DemiBold);
    setFont(bold);
    content->setVisible(false);
    connect(this, &QPushButton::toggled, content, [content](bool open) {
        content->setVisible(open);
        settleLayouts();
    });
}

void FoldButton::setSummary(const QString& summary)
{
    m_summary = summary;
    setAccessibleDescription(summary);
    update();
}

QSize FoldButton::sizeHint() const
{
    return {160, 28};
}

QSize FoldButton::minimumSizeHint() const
{
    return sizeHint();
}

void FoldButton::paintEvent(QPaintEvent*)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    QPainter painter(this);
    auto bold = font();
    bold.setPointSizeF(10);
    bold.setWeight(QFont::DemiBold);
    painter.setFont(bold);
    const bool lit = underMouse() || (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange));
    painter.setPen(lit ? c.linkText : c.primaryText);
    painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, text());
    const int end = QFontMetrics(bold).horizontalAdvance(text());
    ModernTheme::paintFoldArrow(
        &painter, QPointF(end + 14, height() / 2.0), isChecked() ? 90 : 0, lit ? c.linkText : c.labelText);

    auto small = font();
    small.setPointSizeF(9);
    small.setWeight(QFont::Normal);
    painter.setFont(small);
    painter.setPen(c.labelText);
    const auto room = rect().adjusted(end + 32, 0, 0, 0);
    painter.drawText(room,
                     Qt::AlignRight | Qt::AlignVCenter,
                     QFontMetrics(small).elidedText(m_summary, Qt::ElideRight, room.width()));
}
