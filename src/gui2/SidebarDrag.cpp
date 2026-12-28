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

#include "SidebarDrag.h"

#include "ModernTheme.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTreeWidget>

#include <algorithm>
#include <utility>

namespace
{
    constexpr int ScrollEdge = 28;
    constexpr int ScrollStep = 7;
    constexpr int PullDistance = 12;
} // namespace

// Lies over the list while a line is in the air
class SidebarDrag::Overlay final : public QWidget
{
public:
    Overlay(QTreeWidget* tree, QPixmap picture, const QRect& place)
        : QWidget(tree)
        , m_picture(std::move(picture))
        , m_place(place)
    {
        setObjectName(QStringLiteral("sidebarDragOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(tree->viewport()->geometry());
        show();
        raise();
    }

    void moveTo(int top, const Target& target)
    {
        m_place.moveTop(top);
        m_target = target;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        if (!m_target.frame.isNull()) {
            auto fill = c.accent;
            fill.setAlphaF(0.18);
            painter.setPen(QPen(c.accent, 1.5));
            painter.setBrush(fill);
            painter.drawRoundedRect(QRectF(m_target.frame).adjusted(1, 1, -1, -1), 6, 6);
        } else if (m_target.line >= 0) {
            const qreal y = std::clamp<qreal>(m_target.line, 3, height() - 3);
            const qreal left = m_target.lineLeft + 4;
            painter.setPen(QPen(c.accent, 2, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(left + 6, y), QPointF(width() - 6, y));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QPointF(left + 3, y), 2.5, 2.5);
        }

        const QRectF place = QRectF(m_place).adjusted(1, 1, -1, -1);
        painter.setPen(Qt::NoPen);
        for (int i = 4; i > 0; --i) {
            painter.setBrush(QColor(0, 0, 0, c.dark ? 26 : 10));
            painter.drawRoundedRect(place.adjusted(-i / 2.0, 1, i / 2.0, i), 8, 8);
        }
        painter.setPen(QPen(c.accent, 1));
        painter.setBrush(c.cardBg);
        painter.drawRoundedRect(place, 7, 7);
        painter.setOpacity(0.95);
        painter.drawPixmap(m_place.topLeft(), m_picture);
    }

private:
    QPixmap m_picture;
    QRect m_place;
    Target m_target;
};

SidebarDrag::SidebarDrag(QTreeWidget* tree)
    : QObject(tree)
    , m_tree(tree)
{
    m_hold.setSingleShot(true);
    m_hold.setInterval(HoldMs);
    connect(&m_hold, &QTimer::timeout, this, &SidebarDrag::lift);
    m_scroll.setInterval(16);
    connect(&m_scroll, &QTimer::timeout, this, [this] {
        auto* bar = m_tree->verticalScrollBar();
        const int height = m_tree->viewport()->height();
        const int step = m_pos.y() < ScrollEdge ? -ScrollStep : m_pos.y() > height - ScrollEdge ? ScrollStep : 0;
        if (step) {
            bar->setValue(bar->value() + step);
            dragTo(m_pos);
        }
    });
    tree->viewport()->installEventFilter(this);
}

SidebarDrag::~SidebarDrag() = default;

void SidebarDrag::setEnabled(bool enabled)
{
    m_enabled = enabled;
    if (!enabled) {
        cancel();
    }
}

bool SidebarDrag::isLifted() const
{
    return m_overlay;
}

void SidebarDrag::cancel()
{
    m_hold.stop();
    m_scroll.stop();
    if (m_overlay) {
        qApp->removeEventFilter(this);
        m_overlay->hide();
        m_overlay->deleteLater();
        m_overlay = nullptr;
        m_item->setData(0, ModernTheme::LiftedRole, false);
        m_tree->viewport()->unsetCursor();
    }
    m_item = nullptr;
    m_target = {};
}

bool SidebarDrag::isHeader(const QTreeWidgetItem* item) const
{
    return item->data(0, ModernTheme::KindRole).toInt() == static_cast<int>(ModernTheme::SidebarKind::SectionHeader);
}

bool SidebarDrag::isFolder(const QTreeWidgetItem* item) const
{
    return item->data(0, ModernTheme::KindRole).toInt() == static_cast<int>(ModernTheme::SidebarKind::Group);
}

bool SidebarDrag::canMove(const QTreeWidgetItem* item) const
{
    if (!item) {
        return false;
    }
    if (isFolder(item)) {
        // The folder of the vault itself has no place to go
        return item->parent() && !item->data(0, ModernTheme::RecycledRole).toBool();
    }
    return !item->data(0, ModernTheme::OrderKeyRole).toString().isEmpty();
}

bool SidebarDrag::eventFilter(QObject* object, QEvent* event)
{
    if (m_overlay && object != m_tree->viewport()) {
        // The whole application, while something is lifted
        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
                cancel();
            }
            event->accept();
            return true;
        }
        if (event->type() == QEvent::ApplicationDeactivate || event->type() == QEvent::WindowDeactivate) {
            cancel();
        }
        return false;
    }
    if (object != m_tree->viewport()) {
        return false;
    }

    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (m_overlay) {
            cancel();
            return true;
        }
        cancel();
        auto* item = m_tree->itemAt(mouse->pos());
        if (m_enabled && mouse->button() == Qt::LeftButton && canMove(item)) {
            m_item = item;
            m_pressPos = m_pos = mouse->pos();
            m_hold.start();
        }
        return false;
    }
    case QEvent::MouseMove: {
        const auto pos = static_cast<QMouseEvent*>(event)->pos();
        if (m_overlay) {
            dragTo(pos);
            return true;
        }
        if (m_hold.isActive()) {
            m_pos = pos;
            if ((pos - m_pressPos).manhattanLength() >= PullDistance) {
                // Three-finger drags press the button only once they move, so pulling has to do as well as holding
                m_hold.stop();
                lift();
                return true;
            }
        }
        return false;
    }
    case QEvent::MouseButtonRelease:
        if (m_overlay) {
            dragTo(static_cast<QMouseEvent*>(event)->pos());
            drop();
            return true; // Not a click
        }
        cancel();
        return false;
    case QEvent::Hide:
    case QEvent::Resize:
        cancel();
        return false;
    case QEvent::Wheel:
        return m_overlay;
    default:
        return false;
    }
}

void SidebarDrag::lift()
{
    // Pressing a line can have opened a question
    if (!m_item || QApplication::activePopupWidget() || QApplication::activeModalWidget()) {
        cancel();
        return;
    }
    const auto place = m_tree->visualItemRect(m_item);
    auto picture = QPixmap(place.size() * m_tree->devicePixelRatioF());
    picture.setDevicePixelRatio(m_tree->devicePixelRatioF());
    picture.fill(Qt::transparent);
    {
        QPainter painter(&picture);
        QStyleOptionViewItem option;
        option.initFrom(m_tree);
        option.font = m_tree->font();
        option.rect = QRect(QPoint(0, 0), place.size());
        option.state = QStyle::State_Enabled;
        const auto index = m_tree->indexFromItem(m_item);
        m_tree->itemDelegateForIndex(index)->paint(&painter, option, index);
    }
    m_overlay = new Overlay(m_tree, picture, place);
    m_item->setData(0, ModernTheme::LiftedRole, true);
    m_tree->viewport()->setCursor(Qt::ClosedHandCursor);
    qApp->installEventFilter(this);
    m_scroll.start();
    dragTo(m_pos);
}

void SidebarDrag::dragTo(const QPoint& pos)
{
    m_pos = pos;
    m_target = targetAt(pos);
    const int height = m_tree->visualItemRect(m_item).height();
    // A little below the pointer, so that the folder it goes into stays in sight
    m_overlay->moveTo(std::clamp(pos.y() + 4, 0, std::max(0, m_overlay->height() - height)), m_target);
}

void SidebarDrag::drop()
{
    const auto target = m_target;
    const auto key = m_item->data(0, ModernTheme::OrderKeyRole).toString();
    const auto folder = isFolder(m_item) ? m_item->data(0, Qt::UserRole).toUuid() : QUuid();
    cancel();
    if (!target.valid) {
        return;
    }
    if (!folder.isNull()) {
        emit folderMoved(folder, target.parent, target.before);
    } else {
        emit lineMoved(key, target.beforeKey);
    }
}

SidebarDrag::Target SidebarDrag::targetAt(const QPoint& pos) const
{
    return isHeader(m_item) ? sectionTarget(pos) : isFolder(m_item) ? folderTarget(pos) : lineTarget(pos);
}

// Including the open folders in it
int SidebarDrag::bottomOf(QTreeWidgetItem* item) const
{
    while (item->isExpanded() && item->childCount()) {
        item = item->child(item->childCount() - 1);
    }
    return m_tree->visualItemRect(item).bottom() + 1;
}

SidebarDrag::Target SidebarDrag::lineTarget(const QPoint& pos) const
{
    const auto section = m_item->data(0, ModernTheme::SectionItemRole).toString();
    Target target;
    target.valid = true;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto* item = m_tree->topLevelItem(i);
        if (item->isHidden() || isHeader(item) || item->data(0, ModernTheme::OrderKeyRole).toString().isEmpty()
            || item->data(0, ModernTheme::SectionItemRole).toString() != section) {
            continue;
        }
        const auto rect = m_tree->visualItemRect(item);
        if (pos.y() < rect.center().y()) {
            target.beforeKey = item->data(0, ModernTheme::OrderKeyRole).toString();
            target.line = rect.top();
            return target;
        }
        target.line = rect.bottom() + 1;
    }
    return target;
}

SidebarDrag::Target SidebarDrag::sectionTarget(const QPoint& pos) const
{
    Target target;
    target.valid = true;
    QTreeWidgetItem* header = nullptr;
    int bottom = 0;
    const auto isAbove = [&] { return header && pos.y() < (m_tree->visualItemRect(header).top() + bottom) / 2; };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto* item = m_tree->topLevelItem(i);
        if (isHeader(item)) {
            if (isAbove()) {
                break;
            }
            header = item;
            bottom = bottomOf(item);
        } else if (header && !item->isHidden()
                   && item->data(0, ModernTheme::SectionItemRole) == header->data(0, ModernTheme::SectionRole)) {
            bottom = bottomOf(item);
        }
    }
    if (isAbove()) {
        target.beforeKey = header->data(0, ModernTheme::OrderKeyRole).toString();
        target.line = m_tree->visualItemRect(header).top();
    } else {
        target.line = bottom;
    }
    return target;
}

SidebarDrag::Target SidebarDrag::folderTarget(const QPoint& pos) const
{
    Target target;
    auto* over = m_tree->itemAt(QPoint(m_tree->viewport()->width() / 2, pos.y()));
    if (!over || !isFolder(over) || over->data(0, ModernTheme::RecycledRole).toBool()) {
        return target;
    }
    for (auto* parent = over; parent; parent = parent->parent()) {
        if (parent == m_item) {
            return target; // Not into itself
        }
    }
    const auto id = [](const QTreeWidgetItem* item) { return item->data(0, Qt::UserRole).toUuid(); };
    const auto rect = m_tree->visualItemRect(over);
    const int quarter = rect.height() / 4;
    target.valid = true;
    if (over->parent() && pos.y() < rect.top() + quarter) {
        target.parent = id(over->parent());
        target.before = id(over);
        target.line = rect.top();
        target.lineLeft = rect.left();
    } else if (over->parent() && pos.y() > rect.bottom() - quarter && !(over->isExpanded() && over->childCount())) {
        target.parent = id(over->parent());
        auto* next = over->parent()->child(over->parent()->indexOfChild(over) + 1);
        if (next == m_item) {
            next = over->parent()->child(over->parent()->indexOfChild(over) + 2);
        }
        target.before = next ? id(next) : QUuid();
        target.line = rect.bottom() + 1;
        target.lineLeft = rect.left();
    } else {
        target.parent = id(over);
        target.frame = rect;
    }
    return target;
}
