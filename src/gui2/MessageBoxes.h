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

#ifndef KEEWARDEN_MESSAGEBOXES_H
#define KEEWARDEN_MESSAGEBOXES_H

#include <QMessageBox>

// Small questions and messages in the look of the other dialogs, inside of the main window
namespace MessageBoxes
{
    // Instead of exec() of the box
    int exec(QMessageBox* box);
    QMessageBox::StandardButton question(QWidget* parent,
                                         const QString& title,
                                         const QString& text,
                                         QMessageBox::StandardButtons buttons,
                                         QMessageBox::StandardButton defaultButton,
                                         QMessageBox::Icon icon = QMessageBox::Question);
    QMessageBox::StandardButton warning(QWidget* parent,
                                        const QString& title,
                                        const QString& text,
                                        QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                                        QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);
} // namespace MessageBoxes

#endif // KEEWARDEN_MESSAGEBOXES_H
