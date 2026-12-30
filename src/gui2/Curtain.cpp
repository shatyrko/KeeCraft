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

#include "Curtain.h"

#include "Glass.h"
#include "ModernTheme.h"

#include <QApplication>
#include <QEasingCurve>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QTimer>

#include <cmath>

namespace
{
    constexpr int DurationMs = 620;
    // The part of the time in which the padlock moves while the doors stand still
    constexpr qreal PadlockShare = 0.3;

    qreal part(qreal value, qreal from, qreal to)
    {
        return qBound(0.0, (value - from) / (to - from), 1.0);
    }

    // "open" goes from a closed shackle to one that is lifted and turned away
    void drawPadlock(QPainter& painter, const QPointF& center, qreal open, const ModernColors& c)
    {
        const auto circle = c.dark ? c.cardBg.lighter(125) : c.cardBg;
        painter.setPen(QPen(c.cardBorder, 1));
        painter.setBrush(circle);
        painter.drawEllipse(center, 44, 44);

        const auto closedColor = c.dangerText;
        const auto openColor = c.strengthExcellent;
        const auto mix = [open](int a, int b) { return qRound(a + (b - a) * open); };
        const QColor color(mix(closedColor.red(), openColor.red()),
                           mix(closedColor.green(), openColor.green()),
                           mix(closedColor.blue(), openColor.blue()));
        const QPen pen(color, 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(center.x() - 15, center.y() - 3, 30, 21), 4, 4);

        painter.save();
        // The right leg stays in the body, the left one comes out
        const QPointF hinge(center.x() + 9, center.y() - 3);
        painter.translate(hinge);
        painter.rotate(24 * open);
        painter.translate(-hinge);
        QPainterPath shackle;
        shackle.moveTo(center.x() - 9, center.y() - 3);
        shackle.lineTo(center.x() - 9, center.y() - 9);
        shackle.arcTo(QRectF(center.x() - 9, center.y() - 18, 18, 18), 180, -180);
        shackle.lineTo(hinge);
        painter.drawPath(shackle);
        painter.restore();
    }
} // namespace

bool Curtain::isWanted(const QWidget* content)
{
    // Its doors are pictures, which cannot be seen through
    return !Glass::on() && content->isVisible() && !content->window()->isMinimized() && !content->size().isEmpty()
           && content->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, content);
}

// The pages have no background of their own, and grab() would put a gray one behind them
QPixmap Curtain::picture(QWidget* content)
{
    const qreal ratio = content->devicePixelRatioF();
    QPixmap result((QSizeF(content->size()) * ratio).toSize());
    result.setDevicePixelRatio(ratio);
    result.fill(ModernTheme::colors(QApplication::palette()).paneBg);
    content->render(&result, {}, {}, QWidget::DrawChildren);
    return result;
}

void Curtain::open(QWidget* content)
{
    if (!isWanted(content)) {
        return;
    }
    const auto doors = picture(content);
    auto* curtain = new Curtain(content, true);
    curtain->m_doors = doors;
    curtain->run();
}

void Curtain::close(QWidget* content, const QPixmap& vault)
{
    if (vault.isNull() || !isWanted(content)) {
        return;
    }
    auto* curtain = new Curtain(content, false);
    curtain->m_vault = vault;
    curtain->run();
}

Curtain::Curtain(QWidget* content, bool opening)
    : QWidget(content->parentWidget())
    , m_content(content)
    , m_opening(opening)
{
    setObjectName(QStringLiteral("curtain"));
    // Whoever is quick can already type and click
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    // A second one takes over at once, for example after locking right after unlocking
    for (auto* other : content->parentWidget()->findChildren<Curtain*>(Qt::FindDirectChildrenOnly)) {
        if (other != this) {
            other->hide();
            other->deleteLater();
        }
    }
    setGeometry(content->geometry());
    content->installEventFilter(this);

    m_animation.setDuration(DurationMs);
    m_animation.setStartValue(0.0);
    m_animation.setEndValue(1.0);
    connect(&m_animation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&m_animation, &QVariantAnimation::finished, this, [this] {
        hide();
        deleteLater();
    });
}

void Curtain::run()
{
    show();
    raise();
    // The new page is filled first, so that no picture gets lost to the work and the doors show it as it will be
    QTimer::singleShot(0, this, [this] {
        if (!m_content) {
            deleteLater();
            return;
        }
        if (!m_opening) {
            m_doors = picture(m_content);
        }
        m_animation.start();
    });
}

void Curtain::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto c = ModernTheme::colors(QApplication::palette());
    const qreal time = m_animation.state() == QAbstractAnimation::Running ? m_animation.currentValue().toReal() : 0.0;

    // How far the doors are apart, how far the padlock is open, how much of it can be seen
    qreal gap;
    qreal lock;
    qreal seen;
    if (m_opening) {
        lock = QEasingCurve(QEasingCurve::OutBack).valueForProgress(part(time, 0.05, PadlockShare));
        gap = QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(part(time, PadlockShare, 1.0));
        seen = part(time, 0.0, 0.1) * (1 - part(time, PadlockShare, PadlockShare + 0.3));
    } else {
        gap = 1 - QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(part(time, 0.0, 1 - PadlockShare));
        lock = 1 - QEasingCurve(QEasingCurve::OutCubic).valueForProgress(part(time, 1 - PadlockShare, 0.85));
        seen = part(time, 0.45, 1 - PadlockShare) * (1 - part(time, 0.92, 1.0));
        painter.drawPixmap(QPointF(0, 0), m_vault);
    }
    if (m_doors.isNull()) {
        return;
    }

    // Whole pixels of the screen, or the seam shows as a line
    const qreal ratio = m_doors.devicePixelRatio();
    const int half = m_doors.width() / 2;
    const int away = qRound(gap * (m_doors.width() - half));
    const QRectF left(0, 0, half, m_doors.height());
    const QRectF right(half, 0, m_doors.width() - half, m_doors.height());
    const auto target = [ratio](const QRectF& rect, int shift) {
        return QRectF((rect.x() + shift) / ratio, 0, rect.width() / ratio, rect.height() / ratio);
    };
    const auto leftTarget = target(left, -away);
    const auto rightTarget = target(right, away);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.drawPixmap(leftTarget, m_doors, left);
    painter.drawPixmap(rightTarget, m_doors, right);
    if (away > 0) {
        painter.fillRect(QRectF(leftTarget.right() - 1, 0, 1, height()), c.cardBorder);
        painter.fillRect(QRectF(rightTarget.left(), 0, 1, height()), c.cardBorder);
        constexpr int Shade = 18;
        const auto shade = [&painter, this](qreal from, qreal to) {
            QLinearGradient gradient(from, 0, to, 0);
            gradient.setColorAt(0, QColor(0, 0, 0, 70));
            gradient.setColorAt(1, Qt::transparent);
            painter.fillRect(QRectF(qMin(from, to), 0, std::abs(to - from), height()), gradient);
        };
        shade(leftTarget.right(), leftTarget.right() + Shade);
        shade(rightTarget.left(), rightTarget.left() - Shade);
    }
    if (seen > 0) {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(seen);
        drawPadlock(painter, QPointF(half / ratio, height() / 2.0), lock, c);
    }
}

bool Curtain::eventFilter(QObject* object, QEvent* event)
{
    if (object == m_content && (event->type() == QEvent::Resize || event->type() == QEvent::Hide)) {
        // The pictures no longer fit
        hide();
        deleteLater();
    }
    return QWidget::eventFilter(object, event);
}
