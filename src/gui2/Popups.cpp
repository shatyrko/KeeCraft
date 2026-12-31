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
#include <QWindow>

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
        const QRect inWindow(parent->mapTo(parent->window(), rect.topLeft()), rect.size());
        const QRectF native(QPointF(inWindow.topLeft()) * scale, QSizeF(inWindow.size()) * scale);
        handle->setProperty("_q_waylandPopupAnchorRect", native.toRect());
        handle->setProperty("_q_waylandPopupAnchor", QVariant::fromValue(edge));
        handle->setProperty("_q_waylandPopupGravity", QVariant::fromValue(direction));
        handle->setProperty("_q_waylandPopupOffset", (QPointF(gap) * scale).toPoint());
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
        menu->setMaximumHeight(LongestList + 2 * Shadow);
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
                }
                return false;
            case QEvent::MouseButtonPress:
            case QEvent::MouseButtonDblClick:
                if (static_cast<QMouseEvent*>(event)->button() != Qt::LeftButton) {
                    return false;
                }
                break;
            case QEvent::KeyPress: {
                const auto* key = static_cast<QKeyEvent*>(event);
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
