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

#ifndef KEEWARDEN_LOCKBUTTON_H
#define KEEWARDEN_LOCKBUTTON_H

#include <QPushButton>
#include <QVariantAnimation>

class QPainter;

// The lock of the open vault. While the vault is being saved it is a green disk that fills up, and only then a red
// lock again: a vault can't be locked before it is saved.
class LockButton final : public QPushButton
{
public:
    explicit LockButton(QWidget* parent);

    void startSaving();
    // Without success the lock comes back at once, or the disk would look like a promise
    void finishSaving(bool saved);
    // A board with a tick for a moment: something is in the clipboard now
    void showCopied();
    bool showsDisk() const;
    bool showsCopied() const;
    // From the red of the lock to the green of the disk
    QColor tint() const;

protected:
    bool hitButton(const QPoint& pos) const override;
    void paintEvent(QPaintEvent* event) override;

private:
    void turn(bool toDisk);
    bool showsPicture() const;
    void paintDisk(QPainter& painter, const QRectF& area) const;
    void paintCopied(QPainter& painter, const QRectF& area) const;

    QVariantAnimation m_turn; // 0 is the lock, 1 the picture
    QVariantAnimation m_fill;
    bool m_saving = false;
    bool m_copied = false; // The picture is the board, not the disk
};

#endif // KEEWARDEN_LOCKBUTTON_H
