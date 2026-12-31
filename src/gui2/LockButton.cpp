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

#include "LockButton.h"

#include "Glass.h"
#include "ModernTheme.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace
{
    constexpr int TurnMs = 200;
    constexpr int FillMs = 750;

    QColor mix(const QColor& a, const QColor& b, qreal share)
    {
        const auto one = [share](float x, float y) { return float(x + (y - x) * share); };
        return QColor::fromRgbF(one(a.redF(), b.redF()), one(a.greenF(), b.greenF()), one(a.blueF(), b.blueF()));
    }

    // Shrinks to nothing or grows from it, around the middle
    void scaleTo(QPainter& painter, const QRectF& area, qreal share)
    {
        painter.setOpacity(painter.opacity() * share);
        painter.translate(area.center());
        painter.scale(0.5 + 0.5 * share, 0.5 + 0.5 * share);
        painter.translate(-area.center());
    }
} // namespace

LockButton::LockButton(QWidget* parent)
    : QPushButton(parent)
{
    m_turn.setStartValue(0.0);
    m_turn.setEndValue(1.0);
    m_turn.setDuration(TurnMs);
    m_turn.setEasingCurve(QEasingCurve::InOutQuad);
    m_fill.setStartValue(0.0);
    m_fill.setEndValue(1.0);
    m_fill.setDuration(FillMs);
    m_fill.setEasingCurve(QEasingCurve::InOutCubic);
    for (auto* animation : {&m_turn, &m_fill}) {
        connect(animation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    }
    connect(&m_fill, &QVariantAnimation::finished, this, [this] { turn(false); });
}

void LockButton::startSaving()
{
    if (!isVisible() || m_saving) {
        return;
    }
    m_saving = true;
    m_fill.stop();
    m_fill.setLoopCount(-1);
    m_fill.start();
    turn(true);
}

void LockButton::finishSaving(bool saved)
{
    if (!m_saving) {
        return;
    }
    m_saving = false;
    if (!saved || !isVisible()) {
        m_fill.stop();
        turn(false);
        return;
    }
    // The disk that is filling up gets full. If the vault was saved that fast, one can still see it.
    m_fill.setLoopCount(m_fill.currentLoop() + 1);
}

bool LockButton::showsDisk() const
{
    return m_turn.currentValue().toReal() > 0;
}

QColor LockButton::tint() const
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto green = c.dark ? QColor(98, 214, 142) : QColor(24, 134, 70);
    return mix(c.dangerText, green, m_turn.currentValue().toReal());
}

void LockButton::turn(bool toDisk)
{
    m_turn.setDirection(toDisk ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
    if (m_turn.state() != QAbstractAnimation::Running && showsDisk() != toDisk) {
        m_turn.start();
    }
}

bool LockButton::hitButton(const QPoint& pos) const
{
    return !showsDisk() && QPushButton::hitButton(pos);
}

void LockButton::paintEvent(QPaintEvent* event)
{
    if (!showsDisk()) {
        QPushButton::paintEvent(event);
        return;
    }
    const qreal disk = m_turn.currentValue().toReal();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (!Glass::on()) {
        const auto side = std::min(width(), height());
        auto ground = tint();
        ground.setAlphaF(ModernTheme::colors(QApplication::palette()).dark ? 0.24f : 0.15f);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ground);
        painter.drawEllipse(QRectF(rect()).center(), side / 2.0, side / 2.0);
    }
    QRectF area(0, 0, iconSize().width(), iconSize().height());
    area.moveCenter(QRectF(rect()).center());
    if (disk < 1) {
        painter.save();
        scaleTo(painter, area, 1 - disk);
        icon().paint(&painter, area.toAlignedRect());
        painter.restore();
    }
    scaleTo(painter, area, disk);
    paintDisk(painter, area);
}

void LockButton::paintDisk(QPainter& painter, const QRectF& area) const
{
    // Drawn on 24 units, like all of the icons
    painter.translate(area.topLeft());
    painter.scale(area.width() / 24, area.height() / 24);
    const auto ink = tint();
    QPainterPath body(QPointF(5, 3));
    body.lineTo(15.5, 3);
    body.lineTo(21, 8.5);
    body.lineTo(21, 19);
    body.quadTo(21, 21, 19, 21);
    body.lineTo(5, 21);
    body.quadTo(3, 21, 3, 19);
    body.lineTo(3, 5);
    body.quadTo(3, 3, 5, 3);
    // The label fills up from below
    const QRectF label(7, 13, 10, 8);
    auto full = label;
    full.setTop(label.bottom() - label.height() * m_fill.currentValue().toReal());
    painter.fillRect(full, ink);
    painter.setPen(QPen(ink, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(body);
    painter.drawPolyline(QPolygonF({{7, 21}, {7, 13}, {17, 13}, {17, 21}}));
    painter.drawPolyline(QPolygonF({{7, 3}, {7, 8}, {14.5, 8}}));
}
