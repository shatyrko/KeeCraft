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

#include "Padlock.h"

#include "ModernTheme.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>

#include <cmath>
#include <numbers>

namespace
{
    bool s_hidden = false;
    constexpr qreal Lift = 0.22;

    QColor mix(const QColor& a, const QColor& b, qreal share)
    {
        const auto one = [share](float x, float y) { return float(x + (y - x) * share); };
        return QColor::fromRgbF(one(a.redF(), b.redF()),
                                one(a.greenF(), b.greenF()),
                                one(a.blueF(), b.blueF()),
                                one(a.alphaF(), b.alphaF()));
    }

    // A round key of glass or plain color, light from above
    void paintDisc(QPainter& painter, const QPointF& center, const QColor& fill, qreal shine)
    {
        const QRectF disc(center.x() - Padlock::Radius, center.y() - Padlock::Radius, 88, 88);
        QLinearGradient body(disc.topLeft(), disc.bottomLeft());
        body.setColorAt(0, mix(fill, Qt::white, 0.10 + shine * 0.14));
        body.setColorAt(1, mix(fill, Qt::black, 0.10 - shine * 0.08));
        painter.setPen(Qt::NoPen);
        painter.setBrush(body);
        painter.drawEllipse(disc);
        QLinearGradient edge(disc.topLeft(), disc.bottomLeft());
        edge.setColorAt(0, QColor(255, 255, 255, 120));
        edge.setColorAt(0.5, QColor(255, 255, 255, 34));
        edge.setColorAt(1, QColor(255, 255, 255, 70));
        painter.setPen(QPen(edge, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(disc.adjusted(0.5, 0.5, -0.5, -0.5));
    }

    void paintLock(QPainter& painter, const QPointF& center, qreal open, const QColor& ink)
    {
        painter.save();
        painter.translate(center.x(), center.y() + 1);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawRoundedRect(QRectF(-16, -3, 32, 24), 5, 5);

        // The right leg stays in the body, the left one comes out
        const QPointF hinge(9.5, -3);
        painter.translate(hinge);
        painter.rotate(28 * open);
        painter.translate(-hinge);
        QPainterPath shackle;
        shackle.moveTo(-9.5, -3);
        shackle.lineTo(-9.5, -10);
        shackle.arcTo(QRectF(-9.5, -19.5, 19, 19), 180, -180);
        shackle.lineTo(hinge);
        painter.setPen(QPen(ink, 4.2, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(shackle);
        painter.restore();
    }

    QColor green()
    {
        return ModernTheme::colors(QApplication::palette()).dark ? QColor(38, 150, 84) : QColor(34, 158, 84);
    }

    QColor red()
    {
        return ModernTheme::colors(QApplication::palette()).dark ? QColor(196, 58, 62) : QColor(208, 58, 60);
    }
} // namespace

Padlock::Padlock(QWidget* parent)
    : QPushButton(parent)
{
    setObjectName(QStringLiteral("unlockButton"));
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setFixedSize(sizeHint());

    m_over.setStartValue(0.0);
    m_over.setEndValue(1.0);
    m_over.setDuration(140);
    m_shake.setStartValue(0.0);
    m_shake.setEndValue(1.0);
    m_shake.setDuration(420);
    m_settle.setStartValue(0.0);
    m_settle.setEndValue(1.0);
    m_settle.setDuration(500);
    m_breath.setStartValue(0.0);
    m_breath.setEndValue(1.0);
    m_breath.setDuration(1600);
    m_breath.setLoopCount(-1);
    m_patience.setSingleShot(true);
    m_patience.setInterval(500);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        if (animated()) {
            m_breath.start();
        }
    });
    for (auto* animation : {&m_over, &m_shake, &m_settle, &m_breath}) {
        connect(animation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    }
}

QSize Padlock::sizeHint() const
{
    // Room for the light around it and for shaking
    return {2 * Radius + 28, 2 * Radius + 16};
}

bool Padlock::animated() const
{
    return isVisible() && style()->styleHint(QStyle::SH_Widget_Animate, nullptr, this);
}

void Padlock::setReady(bool ready)
{
    // Whoever types again has another try
    m_refused = false;
    m_ready = ready;
    update();
}

void Padlock::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    if (busy) {
        m_refused = false;
        m_patience.start();
    } else {
        m_patience.stop();
        m_breath.stop();
    }
    update();
}

void Padlock::refuse()
{
    m_refused = true;
    if (animated()) {
        m_shake.start();
    }
    update();
}

void Padlock::settle()
{
    if (animated() && !m_ready) {
        m_settle.start();
    }
}

qreal Padlock::lifted() const
{
    return underMouse() ? Lift : 0.0;
}

void Padlock::setHiddenInPictures(bool hidden)
{
    s_hidden = hidden;
}

bool Padlock::hitButton(const QPoint& pos) const
{
    const auto way = QPointF(pos) - QRectF(rect()).center();
    return std::hypot(way.x(), way.y()) <= Radius + 2;
}

bool Padlock::event(QEvent* event)
{
    if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave) {
        m_over.setDirection(event->type() == QEvent::HoverEnter ? QAbstractAnimation::Forward
                                                                : QAbstractAnimation::Backward);
        if (m_over.state() != QAbstractAnimation::Running) {
            m_over.start();
        }
    }
    return QPushButton::event(event);
}

void Padlock::paintEvent(QPaintEvent*)
{
    if (s_hidden) {
        return;
    }
    const auto c = ModernTheme::colors(QApplication::palette());
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    auto center = QRectF(rect()).center();
    if (m_shake.state() == QAbstractAnimation::Running) {
        const qreal time = m_shake.currentValue().toReal();
        center.rx() += 8 * (1 - time) * std::sin(time * 6 * std::numbers::pi);
    }
    const bool usable = isEnabled() || m_busy;
    const bool atRest = m_over.state() != QAbstractAnimation::Running;
    // A click that opens the vault must not let the shackle fall back
    const qreal over = usable ? (atRest ? (underMouse() ? 1.0 : 0.0) : m_over.currentValue().toReal()) : 0.0;
    const bool pressed = isDown();

    const auto plain = c.dark ? QColor(70, 72, 82) : QColor(142, 146, 158);
    auto fill = m_refused ? red() : m_ready || m_busy ? green() : plain;
    // With the pointer on it one sees that it would open
    if (!m_refused && !m_ready && !m_busy) {
        fill = mix(fill, green(), over * 0.45);
    }
    if (m_settle.state() == QAbstractAnimation::Running) {
        fill = mix(red(), fill, m_settle.currentValue().toReal());
    }
    qreal light = over;
    if (m_breath.state() == QAbstractAnimation::Running) {
        const qreal wave = 0.5 - 0.5 * std::cos(m_breath.currentValue().toReal() * 2 * std::numbers::pi);
        light = over + (1.8 - over) * wave;
    }
    if (light > 0) {
        // Light around it
        painter.setPen(Qt::NoPen);
        for (int i = 6; i >= 1; --i) {
            auto glow = fill.lighter(135);
            glow.setAlphaF(float(0.09 * light));
            painter.setBrush(glow);
            painter.drawEllipse(center, Radius + i, Radius + i);
        }
    }
    if (pressed) {
        painter.translate(center);
        painter.scale(0.96, 0.96);
        painter.translate(-center);
    }
    if (!usable) {
        painter.setOpacity(0.45);
    }
    paintDisc(painter, center, fill, pressed ? 0.0 : over);
    paintLock(painter,
              center,
              m_refused ? 0.0 : over * Lift,
              QColor(255, 255, 255, m_ready || m_refused || m_busy ? 255 : 225));
    if (!m_busy && hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
        painter.setPen(QPen(c.accent, 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(center, Radius + 4, Radius + 4);
    }
}

void Padlock::paintForDoors(QPainter& painter, const QPointF& center, qreal open, qreal locked)
{
    paintDisc(painter, center, mix(green(), red(), locked), 0);
    paintLock(painter, center, open, Qt::white);
}
