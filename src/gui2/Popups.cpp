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

#include "Popups.h"

#include "core/Config.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QComboBox>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScreen>
#include <QStyle>
#include <QWheelEvent>
#include <QWindow>

#include <private/qwidget_p.h>

#include <algorithm>

namespace
{
    using Popups::Shadow;
    constexpr int Gap = 4;
    constexpr int NestedGap = 2;
    constexpr int BelowGap = 6;
    constexpr int BesideGap = 14;
    constexpr int LongestList = 420;
    constexpr const char* BelowKey = "openBelow";
    constexpr const char* EndKey = "endWithButton";
    constexpr const char* BesideKey = "openBeside";
    constexpr const char* BesidePartKey = "openBesidePart";

    // The gap goes into the rectangle: Qt before 6.12 does not know a property for an offset, and says nothing about
    // it. The other side moves as well, for a menu that has no room and opens there.
    QRect withGap(QRect rect, Qt::Edges edge, QPoint gap)
    {
        if (edge.testFlag(Qt::RightEdge)) {
            rect.adjust(-gap.x(), 0, gap.x(), 0);
            rect.setLeft(std::min(rect.left(), rect.right()));
        } else if (edge.testFlag(Qt::LeftEdge)) {
            rect.adjust(gap.x(), 0, -gap.x(), 0);
            rect.setRight(std::max(rect.left(), rect.right()));
        } else {
            rect.translate(gap.x(), 0);
        }
        if (edge.testFlag(Qt::BottomEdge)) {
            rect.adjust(0, -gap.y(), 0, gap.y());
            rect.setTop(std::min(rect.top(), rect.bottom()));
        } else if (edge.testFlag(Qt::TopEdge)) {
            rect.adjust(0, gap.y(), 0, -gap.y());
            rect.setBottom(std::max(rect.top(), rect.bottom()));
        } else {
            rect.translate(0, gap.y());
        }
        return rect;
    }

    // Wayland places popups itself, by a rectangle in the parent window. Qt passes on what these properties say.
    void anchor(QMenu* menu, const QWidget* parent, const QRect& rect, Qt::Edges edge, Qt::Edges direction, QPoint gap)
    {
        static const qreal scale = [] {
            const int percent = config()->get(Config::GUI_ScalePercent).toInt();
            bool ok = false;
            const auto fromOutside = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble(&ok);
            return percent > 0 ? percent / 100.0 : ok && fromOutside > 0 ? fromOutside : 1.0;
        }();
        auto* handle = menu->windowHandle();
        if (!handle) {
            return;
        }
        const QRect inWindow = withGap(QRect(parent->mapTo(parent->window(), rect.topLeft()), rect.size()), edge, gap);
        const QRectF native(QPointF(inWindow.topLeft()) * scale, QSizeF(inWindow.size()) * scale);
        handle->setProperty("_q_waylandPopupAnchorRect", native.toRect());
        handle->setProperty("_q_waylandPopupAnchor", QVariant::fromValue(edge));
        handle->setProperty("_q_waylandPopupGravity", QVariant::fromValue(direction));
    }

    void placeNestedMenu(QMenu* menu)
    {
        for (auto* object : menu->menuAction()->associatedObjects()) {
            const auto* parent = qobject_cast<QMenu*>(object);
            if (!parent || !parent->isVisible() || parent->activeAction() != menu->menuAction()) {
                continue;
            }
            const auto item = parent->actionGeometry(menu->menuAction());
            // The first entry is level with the one that opened the menu
            const int inset = menu->actions().isEmpty() ? 0 : menu->actionGeometry(menu->actions().first()).top();
            anchor(menu,
                   parent,
                   QRect(Shadow, item.top() - inset, parent->width() - 2 * Shadow, item.height()),
                   Qt::TopEdge | Qt::RightEdge,
                   Qt::BottomEdge | Qt::RightEdge,
                   {NestedGap - Shadow, 0});
            // Everywhere else the menu says itself where it goes
            const bool right = menu->x() > parent->x();
            menu->move(right ? parent->x() + parent->width() + NestedGap - 2 * Shadow
                             : parent->x() - menu->width() - NestedGap + 2 * Shadow,
                       menu->y());
            return;
        }
        // Qt counts from the edge of the window, which is further out than the menu that is seen
        const auto* button = qobject_cast<QPushButton*>(menu->parentWidget());
        const bool dropDown = button && button->menu() == menu;
        const bool above = dropDown && menu->y() < button->mapToGlobal(QPoint(0, 0)).y();
        const int gap = dropDown ? Gap : 0;
        menu->move(menu->pos() + QPoint(-Shadow, above ? Shadow - gap : gap - Shadow));
    }

    // When there is more to see, Qt first makes the menu higher at its top and only then scrolls. One with a limited
    // height never gets higher, and so never scrolls. At the top of the screen there is no room for that, so for the
    // moment of scrolling the menu believes to be there. It doesn't move.
    class AtTopOfScreen final
    {
    public:
        explicit AtTopOfScreen(QMenu* menu)
            : m_menu(menu)
            , m_place(menu->geometry())
        {
            place().moveTop(menu->screen()->geometry().top());
        }

        ~AtTopOfScreen()
        {
            if (m_menu) {
                place() = m_place;
            }
        }

        Q_DISABLE_COPY_MOVE(AtTopOfScreen)

    private:
        QRect& place()
        {
            return QWidgetPrivate::get(m_menu)->data.crect;
        }

        const QPointer<QMenu> m_menu;
        const QRect m_place;
    };

    bool isLong(const QMenu* menu)
    {
        return menu->isVisible() && menu->sizeHint().height() > menu->height();
    }

    // It also only knows that it can be scrolled after an entry was chosen in it
    void letScroll(QMenu* menu)
    {
        if (menu->sizeHint().height() <= menu->height()) {
            return;
        }
        auto* active = menu->activeAction();
        const auto actions = menu->actions();
        const auto first =
            std::find_if(actions.begin(), actions.end(), [](const QAction* action) { return !action->menu(); });
        const AtTopOfScreen here(menu);
        if (active || first != actions.end()) {
            menu->setActiveAction(active ? active : *first);
        }
        if (!active) {
            menu->setActiveAction(nullptr);
        }
    }

    void openList(QComboBox* combo)
    {
        auto* menu = new QMenu(combo);
        menu->setObjectName(QStringLiteral("comboMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(QApplication::palette())));
        QAction* current = nullptr;
        for (int i = 0; i < combo->count(); ++i) {
            const auto index = combo->model()->index(i, combo->modelColumn(), combo->rootModelIndex());
            if (index.data(Qt::AccessibleDescriptionRole).toString() == QLatin1String("separator")) {
                menu->addSeparator();
                continue;
            }
            auto text = ModernTheme::plainActionText(combo->itemText(i));
            if (i == combo->currentIndex()) {
                text += QStringLiteral("\t\u2713");
            }
            auto* action = menu->addAction(combo->itemIcon(i), text);
            action->setEnabled(index.flags().testFlag(Qt::ItemIsEnabled));
            if (i == combo->currentIndex()) {
                current = action;
            }
            QObject::connect(action, &QAction::triggered, combo, [combo, i] {
                combo->setCurrentIndex(i);
                emit combo->activated(i);
                emit combo->textActivated(combo->itemText(i));
            });
        }
        if (menu->isEmpty()) {
            delete menu;
            return;
        }
        menu->setMinimumWidth(combo->width() + 2 * Shadow);
        Popups::scrollWhenLong(menu);
        menu->setActiveAction(current);
        menu->popup(combo->mapToGlobal(QPoint(-Shadow, combo->height() + Gap - Shadow)));
    }

    class Installer final : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter(QObject* object, QEvent* event) override
        {
            switch (event->type()) {
            case QEvent::Show:
                if (auto* menu = qobject_cast<QMenu*>(object)) {
                    if (const auto* combo = qobject_cast<QComboBox*>(menu->parentWidget());
                        combo && menu->objectName() == QLatin1String("comboMenu")) {
                        anchor(menu,
                               combo,
                               combo->rect(),
                               Qt::BottomEdge | Qt::LeftEdge,
                               Qt::BottomEdge | Qt::RightEdge,
                               {-Shadow, Gap - Shadow});
                    } else if (const auto* beside = menu->property(BesideKey).value<QWidget*>()) {
                        const auto part = menu->property(BesidePartKey).toRect();
                        anchor(menu,
                               beside,
                               part,
                               Qt::TopEdge | Qt::RightEdge,
                               Qt::BottomEdge | Qt::RightEdge,
                               {BesideGap - Shadow, -Shadow});
                        menu->move(beside->mapToGlobal(QPoint(part.right() + 1, part.top()))
                                   + QPoint(BesideGap - Shadow, -Shadow));
                    } else if (const auto* below = menu->property(BelowKey).value<QWidget*>()) {
                        // Around a menu is room for its shadow, which nobody sees
                        const bool nested = qobject_cast<const QMenu*>(below);
                        const auto rect =
                            nested ? below->rect().adjusted(Shadow, Shadow, -Shadow, -Shadow) : below->rect();
                        anchor(menu, below, rect, Qt::BottomEdge, Qt::BottomEdge, {0, BelowGap - Shadow});
                        menu->move(below->mapToGlobal(
                            QPoint((below->width() - menu->width()) / 2, rect.bottom() + 1 + BelowGap - Shadow)));
                    } else if (const auto* button = menu->parentWidget(); button && menu->property(EndKey).toBool()) {
                        anchor(menu,
                               button,
                               button->rect(),
                               Qt::BottomEdge | Qt::RightEdge,
                               Qt::BottomEdge | Qt::LeftEdge,
                               {Shadow, Gap - Shadow});
                        const auto corner = button->mapToGlobal(QPoint(button->width(), button->height()));
                        menu->move(corner + QPoint(Shadow - menu->width(), Gap - Shadow));
                    } else {
                        placeNestedMenu(menu);
                    }
                    letScroll(menu);
                    m_wheel = 0;
                }
                return false;
            case QEvent::Wheel:
                if (auto* menu = qobject_cast<QMenu*>(object); menu && !m_passing && isLong(menu)) {
                    scroll(menu, static_cast<QWheelEvent*>(event));
                    return true;
                }
                return false;
            case QEvent::MouseButtonPress:
            case QEvent::MouseButtonDblClick:
                if (static_cast<QMouseEvent*>(event)->button() != Qt::LeftButton) {
                    return false;
                }
                break;
            case QEvent::Timer: // The pointer rests on the arrow at the end
                return passToLong(object, event);
            case QEvent::KeyPress: {
                const auto* key = static_cast<QKeyEvent*>(event);
                switch (key->key()) {
                case Qt::Key_Up:
                case Qt::Key_Down:
                case Qt::Key_PageUp:
                case Qt::Key_PageDown:
                case Qt::Key_Home:
                case Qt::Key_End:
                    if (passToLong(object, event)) {
                        return true;
                    }
                    break;
                default:
                    break;
                }
                const bool arrow = key->key() == Qt::Key_Down || key->key() == Qt::Key_Up;
                if (key->key() != Qt::Key_Space && key->key() != Qt::Key_F4
                    && !(arrow && key->modifiers().testFlag(Qt::AltModifier))) {
                    return false;
                }
                break;
            }
            default:
                return false;
            }
            auto* combo = qobject_cast<QComboBox*>(object);
            if (!combo || combo->isEditable() || !combo->isEnabled()) {
                return false;
            }
            combo->setFocus(event->type() == QEvent::KeyPress ? Qt::OtherFocusReason : Qt::MouseFocusReason);
            openList(combo);
            return true;
        }

    private:
        bool passToLong(QObject* object, QEvent* event)
        {
            auto* menu = qobject_cast<QMenu*>(object);
            if (!menu || m_passing || !isLong(menu)) {
                return false;
            }
            const QScopedValueRollback passing(m_passing, true);
            const AtTopOfScreen here(menu);
            QApplication::sendEvent(menu, event);
            // Half of a line can still be behind the arrow, as nobody there counts the room for the shadow
            if (auto* active = menu->activeAction(); active && event->type() == QEvent::KeyPress) {
                const auto line = menu->actionGeometry(active);
                const auto area = Popups::visibleArea(menu);
                if (line.top() < area.top()) {
                    moveByLine(menu, 1);
                } else if (line.bottom() > area.bottom()) {
                    moveByLine(menu, -1);
                }
            }
            return true;
        }

        static void moveByLine(QMenu* menu, int direction)
        {
            constexpr int Step = QWheelEvent::DefaultDeltasPerStep;
            const QPointF middle(menu->rect().center());
            QWheelEvent wheel(middle,
                              menu->mapToGlobal(middle),
                              {},
                              {0, direction > 0 ? Step : -Step},
                              Qt::NoButton,
                              Qt::NoModifier,
                              Qt::NoScrollPhase,
                              false);
            QApplication::sendEvent(menu, &wheel);
        }

        // A menu moves by one entry with every event, and a touchpad sends many of them for a small move
        void scroll(QMenu* menu, const QWheelEvent* event)
        {
            constexpr int Line = QWheelEvent::DefaultDeltasPerStep / 3;
            const int delta = event->angleDelta().y();
            // Events that are sent meanwhile change these in the event, with Qt 6.10
            const auto position = event->position();
            const auto globalPosition = event->globalPosition();
            m_wheel = (m_wheel > 0) == (delta > 0) ? m_wheel + delta : delta;
            const QScopedValueRollback passing(m_passing, true);
            {
                const AtTopOfScreen here(menu);
                for (; std::abs(m_wheel) >= Line; m_wheel -= m_wheel > 0 ? Line : -Line) {
                    moveByLine(menu, m_wheel);
                }
            }
            // Another entry is under the pointer now
            QMouseEvent move(
                QEvent::MouseMove, position, globalPosition, Qt::NoButton, event->buttons(), event->modifiers());
            QApplication::sendEvent(menu, &move);
        }

        int m_wheel = 0;
        bool m_passing = false;
    };
} // namespace

namespace Popups
{
    void install()
    {
        static QPointer<Installer> installer;
        if (!installer) {
            installer = new Installer(qApp);
            qApp->installEventFilter(installer);
        }
    }

    void endWithButton(QMenu* menu)
    {
        menu->setProperty(EndKey, true);
    }

    void scrollWhenLong(QMenu* menu)
    {
        menu->setMaximumHeight(LongestList + 2 * Shadow);
    }

    QRect visibleArea(const QMenu* menu)
    {
        auto area = menu->rect().adjusted(Shadow, Shadow, -Shadow, -Shadow);
        const auto actions = menu->actions();
        if (actions.isEmpty()) {
            return area;
        }
        const int arrow = menu->style()->pixelMetric(QStyle::PM_MenuScrollerHeight, nullptr, menu);
        if (menu->actionGeometry(actions.first()).top() < area.top()) {
            area.setTop(area.top() + arrow);
        }
        if (menu->actionGeometry(actions.last()).bottom() > area.bottom()) {
            area.setBottom(area.bottom() - arrow);
        }
        return area;
    }

    void centerBelow(QMenu* menu, QWidget* widget)
    {
        menu->setProperty(BelowKey, QVariant::fromValue(widget));
    }

    void openBeside(QMenu* menu, QWidget* widget, const QRect& part)
    {
        const auto place = part.isNull() ? widget->rect() : part;
        menu->setProperty(BelowKey, {});
        menu->setProperty(BesideKey, QVariant::fromValue(widget));
        menu->setProperty(BesidePartKey, place);
        menu->setMinimumWidth(0);
        menu->popup(widget->mapToGlobal(QPoint(place.right() + 1, place.top())) + QPoint(BesideGap - Shadow, -Shadow));
    }

    void openBelow(QMenu* menu, QWidget* widget)
    {
        menu->setProperty(BesideKey, {});
        menu->setProperty(BelowKey, QVariant::fromValue(widget));
        menu->ensurePolished();
        menu->setMinimumWidth(widget->width() + 2 * Shadow);
        const int width = std::max(widget->width() + 2 * Shadow, menu->sizeHint().width());
        menu->popup(widget->mapToGlobal(QPoint((widget->width() - width) / 2, widget->height() + BelowGap - Shadow)));
    }
} // namespace Popups
