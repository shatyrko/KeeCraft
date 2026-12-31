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

#include "SidebarSlide.h"

#include "Glass.h"
#include "ModernTheme.h"

#include <QEasingCurve>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QPainter>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <algorithm>

namespace
{
    constexpr int Duration = 240;

    int between(int wide, int narrow, qreal narrowness)
    {
        return qRound(wide + (narrow - wide) * narrowness);
    }

    QRect between(const QRect& wide, const QRect& narrow, qreal narrowness)
    {
        return {between(wide.x(), narrow.x(), narrowness),
                between(wide.y(), narrow.y(), narrowness),
                between(wide.width(), narrow.width(), narrowness),
                between(wide.height(), narrow.height(), narrowness)};
    }

    // The lines are made anew in between, so they are known by what they stand for
    QString keyOf(const QTreeWidgetItem* line)
    {
        QStringList key;
        for (const int role : {int(Qt::UserRole),
                               int(ModernTheme::KindRole),
                               int(ModernTheme::SectionRole),
                               int(ModernTheme::SmartFilterRole),
                               int(ModernTheme::TemplateIdRole),
                               int(ModernTheme::TagNameRole),
                               int(ModernTheme::KeyringKindRole)}) {
            key << line->data(0, role).toString();
        }
        return key.join(QLatin1Char('\n'));
    }

    void setOpacity(QWidget* widget, qreal opacity)
    {
        auto* effect = qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect());
        if (!effect) {
            effect = new QGraphicsOpacityEffect(widget);
            widget->setGraphicsEffect(effect);
        }
        effect->setOpacity(std::clamp(opacity, 0.0, 1.0));
    }
} // namespace

SidebarSlide::SidebarSlide(const Parts& parts,
                           std::function<void(int)> setWidth,
                           std::function<void()> done,
                           QObject* parent)
    : QObject(parent)
    , m_parts(parts)
    , m_setWidth(std::move(setWidth))
    , m_done(std::move(done))
{
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(4);
    connect(&m_timer, &QTimer::timeout, this, &SidebarSlide::tick);
}

bool SidebarSlide::isActive() const
{
    return m_timer.isActive();
}

void SidebarSlide::keep(bool narrow)
{
    auto& look = narrow ? m_narrow : m_wide;
    look = {};
    look.width = m_parts.pane->width();
    look.barHeight = m_parts.bar->height();
    look.footerHeight = narrow ? m_parts.footer->height() : 0;
    for (auto* part : m_parts.bar->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        look.parts.insert(part, part->geometry());
    }
    look.label = (narrow ? m_parts.letter : m_parts.name)->geometry();

    auto* view = m_parts.lines->viewport();
    if (auto* drop = GlassDrop::of(m_parts.lines)) {
        drop->settle();
    }
    const qreal ratio = view->devicePixelRatioF();
    look.picture = QPixmap((QSizeF(view->size()) * ratio).toSize());
    look.picture.setDevicePixelRatio(ratio);
    look.picture.fill(Qt::transparent);
    view->render(&look.picture, {}, {}, QWidget::DrawChildren);
    look.picture.setDevicePixelRatio(1); // From here on only pixels count
    const auto pinnedLine = m_parts.pinnedLine();
    bool above = true;
    for (QTreeWidgetItemIterator it(m_parts.lines); *it; ++it) {
        const auto key = keyOf(*it);
        const auto add = [&look, &key](const QRect& place) {
            look.lines.append({key, place});
            if (!look.places.contains(key)) {
                look.places.insert(key, place);
            }
        };
        auto place = m_parts.lines->visualItemRect(*it);
        const bool title = !(*it)->data(0, ModernTheme::SectionRole).toString().isEmpty();
        if (title && above && !pinnedLine.isNull()) {
            add(pinnedLine); // It takes the place of the first title
        }
        above = above && !title;
        if (!above && !place.isEmpty() && place.top() <= pinnedLine.bottom()) {
            place.setTop(pinnedLine.bottom() + 1); // The rest of it is below the others
        }
        if (!place.isEmpty()) {
            add(place);
        }
    }
}

void SidebarSlide::run(bool narrow)
{
    m_from = isActive() ? m_now : narrow ? 0 : 1;
    m_to = narrow ? 1 : 0;
    takeOver();
    show(m_from);
    m_clock.invalidate();
    m_timer.start();
}

// From here on the layouts of the bar do nothing
void SidebarSlide::takeOver()
{
    auto* bar = m_parts.bar;
    bar->layout()->setEnabled(false);
    bar->setMaximumWidth(QWIDGETSIZE_MAX);
    m_parts.name->parentWidget()->layout()->setEnabled(false);
    m_parts.name->parentWidget()->setMaximumWidth(QWIDGETSIZE_MAX);
    m_parts.name->show();
    m_parts.letter->show();
    m_parts.footer->show();
    m_parts.lines->viewport()->removeEventFilter(this);
    m_parts.lines->viewport()->installEventFilter(this);
}

void SidebarSlide::stop()
{
    if (!isActive()) {
        return;
    }
    m_timer.stop();
    m_parts.lines->viewport()->removeEventFilter(this);
    for (auto* widget : {m_parts.name, m_parts.letter, m_parts.footerButton}) {
        widget->setGraphicsEffect(nullptr);
    }
    m_parts.footer->setMinimumHeight(0);
    m_parts.footer->setMaximumHeight(QWIDGETSIZE_MAX);
    m_parts.name->parentWidget()->layout()->setEnabled(true);
    m_parts.bar->layout()->setEnabled(true);
    m_wide = {};
    m_narrow = {};
    m_done();
    // The parts were moved by hand, so the layouts do not know that there is something to do
    for (auto* layout : {m_parts.name->parentWidget()->layout(), m_parts.bar->layout()}) {
        layout->invalidate();
        layout->activate();
    }
}

void SidebarSlide::tick()
{
    if (!m_clock.isValid()) {
        m_clock.start(); // The first picture is there, whatever it took
        return;
    }
    const qreal way = std::min(1.0, qreal(m_clock.elapsed()) / Duration);
    if (way >= 1) {
        stop();
        return;
    }
    static const QEasingCurve curve(QEasingCurve::OutCubic);
    show(m_from + (m_to - m_from) * curve.valueForProgress(way));
}

void SidebarSlide::show(qreal narrowness)
{
    m_now = narrowness;
    m_setWidth(between(m_wide.width, m_narrow.width, narrowness));
    // First the sides come together, then it grows down. Otherwise it would be a big ball in the middle.
    const qreal later = std::clamp((narrowness - 0.4) / 0.6, 0.0, 1.0);
    const qreal height = later * later * (3 - 2 * later);
    m_parts.bar->setFixedHeight(between(m_wide.barHeight, m_narrow.barHeight, height));
    m_parts.footer->setFixedHeight(between(m_wide.footerHeight, m_narrow.footerHeight, narrowness));
    for (auto it = m_wide.parts.cbegin(); it != m_wide.parts.cend(); ++it) {
        const auto wide = it.value();
        const auto narrow = m_narrow.parts.value(it.key(), wide);
        auto place = between(wide, narrow, narrowness);
        place.moveTop(between(wide.y(), narrow.y(), height));
        it.key()->setGeometry(place);
    }
    // The name and the letter stay where they are, only the other parts move
    auto* middle = m_parts.name->parentWidget();
    middle->setGeometry(m_parts.bar->rect());
    middle->lower();
    m_parts.name->setGeometry(m_wide.label.translated(m_wide.parts.value(middle).topLeft()));
    m_parts.letter->setGeometry(m_narrow.label.translated(m_narrow.parts.value(middle).topLeft()));
    setOpacity(m_parts.name, 1 - 3 * narrowness);
    setOpacity(m_parts.letter, 3 * narrowness - 2);
    setOpacity(m_parts.footerButton, narrowness);
    m_parts.lines->viewport()->update();
}

bool SidebarSlide::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Paint && object == m_parts.lines->viewport() && isActive()) {
        paintLines();
        return true;
    }
    return QObject::eventFilter(object, event);
}

void SidebarSlide::paintLines()
{
    auto* view = m_parts.lines->viewport();
    const qreal ratio = view->devicePixelRatioF();
    QImage image((QSizeF(view->size()) * ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    // What is the same in both pictures stays exactly as it is
    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    const auto draw = [&](const Look& look, const Look& other, qreal share, qreal away) {
        if (share <= 0) {
            return;
        }
        painter.setOpacity(share);
        qreal shift = 0; // Lines that are only in one of the two go with the one above them
        for (const auto& line : look.lines) {
            const auto there = other.places.constFind(line.key);
            if (there != other.places.cend()) {
                shift = there->y() - line.place.y();
            }
            const int top = qRound(line.place.y() * ratio);
            const int bottom = qRound((line.place.y() + line.place.height()) * ratio);
            // The folders in folders move in, up to the edge
            const qreal inward =
                &look == &m_wide ? -line.place.x() * away : (there != other.places.cend() ? there->x() * away : 0);
            painter.drawPixmap(QPoint(qRound(inward * ratio), top + qRound(shift * away * ratio)),
                               look.picture,
                               QRect(0, top, look.picture.width(), bottom - top));
        }
    };
    draw(m_wide, m_narrow, 1 - m_now, m_now);
    draw(m_narrow, m_wide, m_now, 1 - m_now);
    painter.end();
    image.setDevicePixelRatio(ratio);
    QPainter(view).drawImage(0, 0, image);
}
