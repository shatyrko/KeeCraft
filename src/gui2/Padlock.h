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

#ifndef KEEPASSXC_GUI2_PADLOCK_H
#define KEEPASSXC_GUI2_PADLOCK_H

#include <QPushButton>
#include <QTimer>
#include <QVariantAnimation>

// The big padlock of the page with the password. A click unlocks. It is gray until there is something to unlock with,
// then green, and it turns red and shakes when that was wrong. The doors take it over in place, see Curtain.
class Padlock final : public QPushButton
{
    Q_OBJECT

public:
    static constexpr int Radius = 44;

    explicit Padlock(QWidget* parent = nullptr);

    void setReady(bool ready);
    void setBusy(bool busy);
    void refuse();
    // Just locked: from red to gray
    void settle();
    // How far the pointer has already opened it
    qreal lifted() const;
    // While a picture is taken of the page, for which the doors draw the padlock
    static void setHiddenInPictures(bool hidden);

    // "open" goes from 0, a closed shackle, to 1. "locked" goes from green to red.
    static void paintForDoors(QPainter& painter, const QPointF& center, qreal open, qreal locked);

    QSize sizeHint() const override;

protected:
    bool hitButton(const QPoint& pos) const override;
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    bool animated() const;

    QVariantAnimation m_over; // How much the pointer lights it up
    QVariantAnimation m_shake;
    QVariantAnimation m_settle;
    QTimer m_patience; // Most vaults are open before anything has to show that it works
    QVariantAnimation m_breath; // The light around it comes and goes while a slow vault opens
    bool m_ready = false;
    bool m_busy = false;
    bool m_refused = false;
};

#endif // KEEPASSXC_GUI2_PADLOCK_H
