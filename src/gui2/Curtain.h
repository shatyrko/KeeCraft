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

#ifndef KEEPASSXC_GUI2_CURTAIN_H
#define KEEPASSXC_GUI2_CURTAIN_H

#include <QPixmap>
#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>

// The page with the password as two doors in front of the vault: they part when it is unlocked and meet when it is
// locked, with the padlock of that page, which opens and closes. Only pictures move, the real page is already in place.
class Curtain final : public QWidget
{
    Q_OBJECT

public:
    // Both start while the old page is still shown. "vault" is how the vault looked before it was locked.
    static void open(QWidget* body);
    static void close(QWidget* body, const QPixmap& vault);
    static QPixmap picture(QWidget* body);
    static bool isWanted(const QWidget* body);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    Curtain(QWidget* body, bool opening);
    void run();
    void findPadlock();

    QPointer<QWidget> m_body;
    QPixmap m_doors;
    QPixmap m_vault;
    QVariantAnimation m_animation;
    QPointF m_padlock;
    qreal m_lifted = 0;
    bool m_opening;
    bool m_away = false; // While a picture is taken of what is behind it
};

#endif // KEEPASSXC_GUI2_CURTAIN_H
