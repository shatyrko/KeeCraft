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

#include "Glass.h"
#include "ModernTheme.h"
#include "PasswordGeneratorPanel.h"
#include "Popups.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QFormLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QTextCharFormat>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>

void settleLayouts()
{
    // A form keeps the old height of a row that has grown, and presses it together when the page gets longer
    const auto windows = QApplication::topLevelWidgets();
    for (const auto* window : windows) {
        if (window->isVisible()) {
            const auto forms = window->findChildren<QFormLayout*>();
            for (auto* form : forms) {
                form->invalidate();
            }
        }
    }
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
    Popups::centerBelow(menu, this);
}

void ChoiceButton::showChoice(const QIcon& icon, const QString& text, const QString& tip)
{
    setIcon(icon);
    setText(ModernTheme::plainActionText(fontMetrics().elidedText(text, Qt::ElideRight, 190)));
    setToolTip(ModernTheme::plainToolTip(tip));
    setAccessibleName(tip);
    updateGeometry();
}

// Round ends need more room, or they seem to cut into the icon
int ChoiceButton::edge() const
{
    return Glass::on() ? 14 : 10;
}

QSize ChoiceButton::sizeHint() const
{
    const int text = fontMetrics().size(Qt::TextShowMnemonic, this->text()).width();
    return {edge() + (icon().isNull() ? 0 : iconSize().width() + 7) + text + 28, QPushButton::sizeHint().height()};
}

QSize ChoiceButton::minimumSizeHint() const
{
    return sizeHint();
}

void ChoiceButton::paintEvent(QPaintEvent*)
{
    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();
    option.icon = {};
    painter.drawControl(QStyle::CE_PushButton, option);

    const auto c = ModernTheme::colors(QApplication::palette());
    const QRect picture(edge(), (height() - iconSize().height()) / 2, iconSize().width(), iconSize().height());
    icon().paint(&painter, picture, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
    painter.setPen(isEnabled() ? c.primaryText : c.infoText);
    painter.drawText(rect().adjusted(icon().isNull() ? edge() : picture.right() + 8, 0, -20, 0),
                     Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic,
                     text());
}

namespace
{
    constexpr int SideWidth = 24; // Of the minus and the plus
}

NumberStepper::NumberStepper(const QString& name, const QString& text, const QString& tip, QWidget* parent)
    : QPushButton(parent)
    , m_text(text)
    , m_tip(tip)
{
    setObjectName(name);
    setProperty("role", QStringLiteral("subtleAction"));
    setToolTip(ModernTheme::plainToolTip(tip));
    setAutoDefault(false);
    setMouseTracking(true);
    connect(&m_repeat, &QTimer::timeout, this, [this] {
        m_repeat.setInterval(70);
        go(m_pressed);
    });
}

void NumberStepper::setRange(int lowest, int highest, int step)
{
    m_lowest = lowest;
    m_highest = highest;
    m_step = step;
    setValue(m_value);
}

void NumberStepper::setValue(int value)
{
    value = std::clamp(value, m_lowest, m_highest);
    setAccessibleName(QStringLiteral("%1: %2").arg(m_tip, m_text.arg(value)));
    if (value != m_value) {
        m_value = value;
        updateGeometry();
        emit valueChanged(value);
    }
    update();
}

int NumberStepper::value() const
{
    return m_value;
}

void NumberStepper::go(int direction)
{
    m_typed.clear();
    if (direction > 0) {
        setValue((m_value / m_step + 1) * m_step);
    } else if (direction < 0) {
        setValue((m_value - 1) / m_step * m_step);
    }
}

void NumberStepper::finishTyping()
{
    if (!m_typed.isEmpty()) {
        m_typed.clear();
        update();
    }
}

int NumberStepper::sideAt(const QPoint& pos) const
{
    return !rect().contains(pos) ? 0 : pos.x() < SideWidth ? -1 : pos.x() >= width() - SideWidth ? 1 : 0;
}

QSize NumberStepper::sizeHint() const
{
    const auto metrics = fontMetrics();
    // The same width for every number of two digits
    const int text =
        std::max(metrics.horizontalAdvance(m_text.arg(m_value)), metrics.horizontalAdvance(m_text.arg(88)));
    // An empty button is lower than one with a text
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text = m_text.arg(m_value);
    const int height =
        style()->sizeFromContents(QStyle::CT_PushButton, &option, {text, metrics.height()}, this).height();
    return {text + 2 * SideWidth + 2, height};
}

QSize NumberStepper::minimumSizeHint() const
{
    return sizeHint();
}

void NumberStepper::paintEvent(QPaintEvent*)
{
    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();
    // Only the part below the pointer reacts
    option.state.setFlag(QStyle::State_MouseOver, false);
    option.state.setFlag(QStyle::State_Sunken, false);
    option.state.setFlag(QStyle::State_Raised, true);
    painter.drawControl(QStyle::CE_PushButton, option);

    const auto c = ModernTheme::colors(QApplication::palette());
    painter.setRenderHint(QPainter::Antialiasing);
    for (const int side : {-1, 1}) {
        const QPointF center(side < 0 ? SideWidth / 2.0 : width() - SideWidth / 2.0, height() / 2.0);
        const bool possible = isEnabled() && (side < 0 ? m_value > m_lowest : m_value < m_highest);
        if (possible && (m_hover == side || m_pressed == side)) {
            auto shade = c.primaryText;
            shade.setAlphaF(m_pressed == side ? 0.22f : 0.12f);
            painter.setPen(Qt::NoPen);
            painter.setBrush(shade);
            painter.drawEllipse(center, 9, 9);
        }
        auto sign = possible ? c.primaryText : c.infoText;
        sign.setAlphaF(possible ? 1.0f : 0.5f);
        painter.setPen(QPen(sign, 1.4, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(center - QPointF(3.5, 0), center + QPointF(3.5, 0));
        if (side > 0) {
            painter.drawLine(center - QPointF(0, 3.5), center + QPointF(0, 3.5));
        }
    }
    painter.setPen(!isEnabled() ? c.infoText : m_typed.isEmpty() ? c.primaryText : c.accent);
    painter.drawText(rect(), Qt::AlignCenter, m_text.arg(m_value));
}

void NumberStepper::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    m_pressed = sideAt(event->position().toPoint());
    go(m_pressed);
    if (m_pressed) {
        m_repeat.start(400);
    }
    update();
}

void NumberStepper::mouseReleaseEvent(QMouseEvent*)
{
    m_repeat.stop();
    m_pressed = 0;
    update();
}

void NumberStepper::mouseMoveEvent(QMouseEvent* event)
{
    const int side = sideAt(event->position().toPoint());
    if (side != m_hover) {
        m_hover = side;
        update();
    }
}

void NumberStepper::leaveEvent(QEvent* event)
{
    m_hover = 0;
    QPushButton::leaveEvent(event);
}

// Only when it is the chosen one, or it would change while the page is scrolled
void NumberStepper::wheelEvent(QWheelEvent* event)
{
    if (!hasFocus() || !event->angleDelta().y()) {
        event->ignore();
        return;
    }
    go(event->angleDelta().y() > 0 ? 1 : -1);
    event->accept();
}

void NumberStepper::keyPressEvent(QKeyEvent* event)
{
    const auto text = event->text();
    if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Plus) {
        go(1);
    } else if (event->key() == Qt::Key_Down || event->key() == Qt::Key_Minus) {
        go(-1);
    } else if (text.size() == 1 && text.at(0) >= QLatin1Char('0') && text.at(0) <= QLatin1Char('9')) {
        auto typed = m_typed + text;
        // Too much: a new number starts
        if (typed.toLongLong() > m_highest) {
            typed = text;
        }
        if (typed.toInt() > 0) {
            setValue(typed.toInt());
            m_typed = typed;
        }
        update();
    } else if (event->key() == Qt::Key_Backspace) {
        auto typed = m_typed.isEmpty() ? QString::number(m_value) : m_typed;
        typed.chop(1);
        setValue(typed.toInt());
        m_typed = typed;
        update();
    } else if (event->key() == Qt::Key_Space) {
        event->accept();
    } else {
        finishTyping();
        QPushButton::keyPressEvent(event);
    }
}

void NumberStepper::focusOutEvent(QFocusEvent* event)
{
    finishTyping();
    QPushButton::focusOutEvent(event);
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

// The icon has the place of the tick, so that comes at the end of the line
void TickMenu::paintEvent(QPaintEvent* event)
{
    QMenu::paintEvent(event);
    QPainter painter(this);
    painter.setClipRect(Popups::visibleArea(this));
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(
        QPen(ModernTheme::colors(QApplication::palette()).accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const auto* action : actions()) {
        if (action->isCheckable() && action->isChecked()) {
            const auto line = actionGeometry(const_cast<QAction*>(action));
            const QPointF at(line.right() - 19, line.center().y() + 1);
            painter.drawPolyline(QPolygonF({at, at + QPointF(3.2, 3.2), at + QPointF(9.5, -4)}));
        }
    }
}

namespace
{
    constexpr int ChoiceIndent = 16;
    constexpr int ChoiceIcon = 16;
    constexpr auto DepthKey = "choiceDepth";
    constexpr auto PictureKey = "choiceIcon";
} // namespace

QAction* ChoiceMenu::addChoice(const QIcon& icon, const QString& name, int depth, bool chosen)
{
    // A menu has one column of icons. To let them follow the depth, the text makes room and they are painted here.
    auto look = font();
    look.setWeight(chosen ? QFont::Bold : look.weight());
    const qreal space = std::max(1.0, QFontMetricsF(look).horizontalAdvance(QLatin1Char(' ')));
    const int spaces = int(std::ceil((depth * ChoiceIndent + (icon.isNull() ? 0 : ChoiceIcon + 8)) / space));
    auto* action = addAction(QString(spaces, QLatin1Char(' ')) + ModernTheme::plainActionText(name));
    action->setProperty(PictureKey, icon);
    action->setProperty(DepthKey, depth);
    if (chosen) {
        action->setFont(look);
        setDefaultAction(action);
    }
    return action;
}

void ChoiceMenu::paintEvent(QPaintEvent* event)
{
    QMenu::paintEvent(event);
    QPainter painter(this);
    painter.setClipRect(Popups::visibleArea(this));
    for (auto* action : actions()) {
        const auto line = actionGeometry(action);
        if (action == defaultAction()) {
            auto shade = ModernTheme::colors(QApplication::palette()).accent;
            shade.setAlphaF(0.2f);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(shade);
            painter.drawRoundedRect(line, 6, 6);
        }
        const QRect place(line.left() + 10 + action->property(DepthKey).toInt() * ChoiceIndent,
                          line.center().y() - ChoiceIcon / 2 + 1,
                          ChoiceIcon,
                          ChoiceIcon);
        action->property(PictureKey).value<QIcon>().paint(&painter, place);
    }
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

StrengthBar::StrengthBar(QWidget* parent)
    : QProgressBar(parent)
{
    setObjectName(QStringLiteral("strengthProgressBar"));
    setRange(0, 100);
    setTextVisible(false);
    setFixedHeight(8);
}

void StrengthBar::setStrength(const VaultSession::PasswordStrength& strength)
{
    m_quality = strength.quality;
    setValue(PasswordGeneratorPanel::strengthPercent(strength));
    update();
}

void StrengthBar::paintEvent(QPaintEvent*)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto color = ModernTheme::strengthColor(c, m_quality);
    const bool glass = Glass::on();
    const qreal thick = glass ? 5 : 3;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF track(0, (height() - thick) / 2, width(), thick);
    auto fill = track;
    fill.setWidth(track.width() * value() / 100.0);

    if (!glass) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(c.divider);
        painter.drawRoundedRect(track, thick / 2, thick / 2);
        painter.setBrush(color);
        painter.drawRoundedRect(fill, std::min(thick, fill.width()) / 2, thick / 2);
        return;
    }
    // Pressed into the pane: dark inside, light caught by the lower edge
    QLinearGradient edge(track.topLeft(), track.bottomLeft());
    edge.setColorAt(0, c.dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 40));
    edge.setColorAt(1, c.dark ? QColor(255, 255, 255, 70) : QColor(255, 255, 255, 200));
    painter.setPen(QPen(edge, 0.8));
    painter.setBrush(c.dark ? QColor(0, 0, 0, 90) : QColor(0, 0, 0, 22));
    painter.drawRoundedRect(track.adjusted(0.4, 0.4, -0.4, -0.4), thick / 2, thick / 2);
    if (fill.width() < thick) {
        return;
    }
    auto glow = color;
    glow.setAlpha(c.dark ? 55 : 40);
    painter.setPen(Qt::NoPen);
    painter.setBrush(glow);
    painter.drawRoundedRect(fill.adjusted(0, -1.5, 0, 1.5), thick / 2 + 1.5, thick / 2 + 1.5);
    QLinearGradient light(fill.topLeft(), fill.bottomLeft());
    light.setColorAt(0, color.lighter(135));
    light.setColorAt(0.5, color);
    light.setColorAt(1, color.darker(118));
    painter.setBrush(light);
    painter.drawRoundedRect(fill, thick / 2, thick / 2);
    painter.setBrush(QColor(255, 255, 255, 110));
    painter.drawRoundedRect(QRectF(fill.left() + 2, fill.top() + 0.8, fill.width() - 4, 1), 0.5, 0.5);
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
