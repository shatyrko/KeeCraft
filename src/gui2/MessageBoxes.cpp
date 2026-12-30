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

#include "MessageBoxes.h"

#include "ModernTheme.h"
#include "Sheet.h"
#include "gui/Icons.h"

#include <QApplication>
#include <QLabel>
#include <QLayout>
#include <QPushButton>

namespace
{
    void applyLook(QMessageBox* box)
    {
        const auto c = ModernTheme::colors(QApplication::palette());
        box->setProperty("modernDialog", true);
        box->setStyleSheet(ModernTheme::buildStylesheet(c));

        QString name = QStringLiteral("system-help");
        QColor color = c.accent;
        switch (box->icon()) {
        case QMessageBox::Warning:
            name = QStringLiteral("ui-caution");
            color = QColor(c.dark ? QStringLiteral("#f2c94c") : QStringLiteral("#a87400"));
            break;
        case QMessageBox::Critical:
            name = QStringLiteral("ui-caution");
            color = c.dangerText;
            break;
        case QMessageBox::Information:
            name = QStringLiteral("help-about");
            break;
        case QMessageBox::NoIcon:
            name.clear();
            break;
        default:
            break;
        }
        if (!name.isEmpty()) {
            box->setIconPixmap(icons()->icon(name, true, color).pixmap(QSize(28, 28), box->devicePixelRatioF()));
            if (auto* text = box->findChild<QLabel*>(QStringLiteral("qt_msgbox_label"))) {
                text->setAlignment(Qt::AlignLeft | Qt::AlignVCenter); // In line with the sign
                text->setMinimumHeight(38);
            }
        }
        for (auto* button : box->buttons()) {
            button->setIcon({});
            if (box->buttonRole(button) == QMessageBox::DestructiveRole) {
                button->setProperty("role", QStringLiteral("dangerAction"));
            }
        }
        if (auto* layout = box->layout()) {
            layout->setContentsMargins(20, 10, 20, 16);
        }
    }
} // namespace

namespace MessageBoxes
{
    int exec(QMessageBox* box)
    {
        applyLook(box);
        // One that has to be in front of other apps stays a window
        return box->windowFlags().testFlag(Qt::WindowStaysOnTopHint) ? box->exec() : Sheet::exec(box);
    }

    QMessageBox::StandardButton question(QWidget* parent,
                                         const QString& title,
                                         const QString& text,
                                         QMessageBox::StandardButtons buttons,
                                         QMessageBox::StandardButton defaultButton,
                                         QMessageBox::Icon icon)
    {
        QMessageBox box(icon, title, text, buttons, parent);
        // Names of entries and folders are part of the text and must not be read as HTML
        box.setTextFormat(Qt::PlainText);
        box.setDefaultButton(defaultButton);
        return static_cast<QMessageBox::StandardButton>(exec(&box));
    }

    QMessageBox::StandardButton warning(QWidget* parent,
                                        const QString& title,
                                        const QString& text,
                                        QMessageBox::StandardButtons buttons,
                                        QMessageBox::StandardButton defaultButton)
    {
        return question(parent, title, text, buttons, defaultButton, QMessageBox::Warning);
    }
} // namespace MessageBoxes
