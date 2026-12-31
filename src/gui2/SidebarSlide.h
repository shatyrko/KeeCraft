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

#ifndef KEEPASSXC_GUI2_SIDEBARSLIDE_H
#define KEEPASSXC_GUI2_SIDEBARSLIDE_H

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QTimer>

#include <functional>

class QFrame;
class QTreeWidget;

// The way of the sidebar between wide and narrow. Every line glides from its place in the one to its place in the
// other, and the bar with the vault gets upright. The lines are pictures of both states, the real ones are in place
// already.
class SidebarSlide final : public QObject
{
    Q_OBJECT

public:
    struct Parts
    {
        QWidget* pane;
        QTreeWidget* lines;
        QFrame* bar;
        QWidget* name; // Both are in the same part of the bar
        QWidget* letter;
        QWidget* footer; // Only there while narrow
        QWidget* footerButton;
        std::function<QRect()> pinnedLine; // Below the lines that do not scroll
    };

    SidebarSlide(const Parts& parts, std::function<void(int)> setWidth, std::function<void()> done, QObject* parent);

    bool isActive() const;
    // How it looks right now is one of the two ends
    void keep(bool narrow);
    // From where it is now. The other way round in the middle, too.
    void run(bool narrow);
    void stop();

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    struct Line
    {
        QString key;
        QRect place;
    };
    struct Look
    {
        int width = 0;
        int barHeight = 0;
        int footerHeight = 0;
        QHash<QWidget*, QRect> parts; // Of the bar
        QRect label; // The name or the letter
        QPixmap picture;
        QList<Line> lines;
        QHash<QString, QRect> places;
    };

    void takeOver();
    void tick();
    void show(qreal narrowness);
    void paintLines();

    Parts m_parts;
    std::function<void(int)> m_setWidth;
    std::function<void()> m_done;
    Look m_wide;
    Look m_narrow;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qreal m_from = 0;
    qreal m_to = 0;
    qreal m_now = 0; // 0 is wide, 1 is narrow
};

#endif // KEEPASSXC_GUI2_SIDEBARSLIDE_H
