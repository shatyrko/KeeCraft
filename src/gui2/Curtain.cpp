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
#include "Padlock.h"

#include <QApplication>
#include <QEasingCurve>
#include <QEvent>
#include <QPainter>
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
} // namespace

bool Curtain::isWanted(const QWidget* body)
{
    return body->isVisible() && !body->window()->isMinimized() && !body->size().isEmpty()
           && body->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, body);
}

// As it is on the screen, but without the padlock. What can be seen through stays that way.
QPixmap Curtain::picture(QWidget* body)
{
    const qreal ratio = body->devicePixelRatioF();
    QPixmap result((QSizeF(body->size()) * ratio).toSize());
    result.setDevicePixelRatio(ratio);
    result.fill(Glass::on() ? QColor(Qt::transparent) : ModernTheme::colors(QApplication::palette()).paneBg);
    Padlock::setHiddenInPictures(true);
    body->render(&result, {}, {}, QWidget::DrawChildren | QWidget::DrawWindowBackground);
    Padlock::setHiddenInPictures(false);
    return result;
}

void Curtain::open(QWidget* body)
{
    if (!isWanted(body)) {
        return;
    }
    const auto doors = picture(body);
    auto* curtain = new Curtain(body, true);
    curtain->m_doors = doors;
    curtain->findPadlock();
    curtain->run();
}

void Curtain::close(QWidget* body, const QPixmap& vault)
{
    if (vault.isNull() || !isWanted(body)) {
        return;
    }
    auto* curtain = new Curtain(body, false);
    curtain->m_vault = vault;
    curtain->run();
}

// The doors have it where the page does
void Curtain::findPadlock()
{
    m_padlock = QRectF(rect()).center();
    const auto* padlock = m_body->findChild<Padlock*>();
    if (padlock && padlock->isVisibleTo(m_body)) {
        const auto at = padlock->mapTo(m_body, QRectF(padlock->rect()).center());
        if (QRectF(rect()).contains(at)) {
            m_padlock = at;
            m_lifted = m_opening ? padlock->lifted() : 0.0;
        }
    }
}

Curtain::Curtain(QWidget* body, bool opening)
    : QWidget(body)
    , m_body(body)
    , m_opening(opening)
{
    setObjectName(QStringLiteral("curtain"));
    // Whoever is quick can already type and click
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    // A second one takes over at once, for example after locking right after unlocking
    for (auto* other : body->findChildren<Curtain*>(Qt::FindDirectChildrenOnly)) {
        if (other != this) {
            other->hide();
            other->deleteLater();
        }
    }
    setGeometry(body->rect());
    body->installEventFilter(this);

    m_animation.setDuration(DurationMs);
    m_animation.setStartValue(0.0);
    m_animation.setEndValue(1.0);
    connect(&m_animation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&m_animation, &QVariantAnimation::finished, this, [this] {
        if (auto* padlock = m_opening ? nullptr : m_body->findChild<Padlock*>()) {
            padlock->settle();
        }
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
        if (!m_body) {
            deleteLater();
            return;
        }
        // What is still waiting to be arranged would be in the wrong place on the picture
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        m_away = true;
        (m_opening ? m_vault : m_doors) = picture(m_body);
        m_away = false;
        if (!m_opening) {
            findPadlock();
        }
        // From now on nothing below has to be painted
        setAttribute(Qt::WA_OpaquePaintEvent);
        m_animation.start();
    });
}

void Curtain::paintEvent(QPaintEvent*)
{
    if (m_away) {
        return;
    }
    QPainter painter(this);
    const auto c = ModernTheme::colors(QApplication::palette());
    const bool glass = Glass::on();
    const qreal time = m_animation.state() == QAbstractAnimation::Running ? m_animation.currentValue().toReal() : 0.0;

    // How far the doors are apart, how far the padlock is open, how much of it can be seen
    qreal gap;
    qreal lock;
    qreal seen;
    qreal locked = 0;
    if (m_opening) {
        lock = QEasingCurve(QEasingCurve::OutBack).valueForProgress(part(time, 0.05, PadlockShare));
        lock = m_lifted + (1 - m_lifted) * lock;
        gap = QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(part(time, PadlockShare, 1.0));
        // It takes over from the one of the page at once
        seen = 1 - part(time, PadlockShare + 0.05, PadlockShare + 0.3);
    } else {
        gap = 1 - QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(part(time, 0.0, 1 - PadlockShare));
        lock = 1 - QEasingCurve(QEasingCurve::OutCubic).valueForProgress(part(time, 1 - PadlockShare, 0.85));
        locked = part(time, 0.80, 0.90);
        seen = part(time, 0.45, 1 - PadlockShare);
    }

    // The window may be see-through, so the pictures replace what was there
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    if (!m_vault.isNull()) {
        painter.drawPixmap(QPointF(0, 0), m_vault);
    }
    if (m_doors.isNull()) {
        return;
    }

    // Whole pixels of the screen, or the seam shows as a line
    const qreal ratio = m_doors.devicePixelRatio();
    const int half = qRound(m_padlock.x() * ratio);
    const int away = qRound(gap * std::max(half, m_doors.width() - half));
    const QRectF left(0, 0, half, m_doors.height());
    const QRectF right(half, 0, m_doors.width() - half, m_doors.height());
    const auto target = [ratio](const QRectF& rect, int shift) {
        return QRectF((rect.x() + shift) / ratio, 0, rect.width() / ratio, rect.height() / ratio);
    };
    const auto leftTarget = target(left, -away);
    const auto rightTarget = target(right, away);
    painter.drawPixmap(leftTarget, m_doors, left);
    painter.drawPixmap(rightTarget, m_doors, right);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (away > 0) {
        constexpr int Shade = 18;
        const auto shade = [&painter, this](qreal from, qreal to) {
            QLinearGradient gradient(from, 0, to, 0);
            gradient.setColorAt(0, QColor(0, 0, 0, 70));
            gradient.setColorAt(1, Qt::transparent);
            painter.fillRect(QRectF(qMin(from, to), 0, std::abs(to - from), height()), gradient);
        };
        shade(leftTarget.right(), leftTarget.right() + Shade);
        shade(rightTarget.left(), rightTarget.left() - Shade);
        const auto edge = glass ? QColor(255, 255, 255, 90) : c.cardBorder;
        painter.fillRect(QRectF(leftTarget.right() - 1, 0, 1, height()), edge);
        painter.fillRect(QRectF(rightTarget.left(), 0, 1, height()), edge);
    }
    if (seen > 0) {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(seen);
        Padlock::paintForDoors(painter, m_padlock, lock, locked);
    }
}

bool Curtain::eventFilter(QObject* object, QEvent* event)
{
    if (object == m_body && (event->type() == QEvent::Resize || event->type() == QEvent::Hide)) {
        // The pictures no longer fit
        hide();
        deleteLater();
    }
    return QWidget::eventFilter(object, event);
}
