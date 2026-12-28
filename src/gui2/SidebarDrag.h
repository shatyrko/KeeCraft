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

#ifndef KEEPASSXC_SIDEBARDRAG_H
#define KEEPASSXC_SIDEBARDRAG_H

#include <QObject>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QUuid>

class QTreeWidget;
class QTreeWidgetItem;

// Press a line of the sidebar and hold or pull it until it lifts, then drag it to another place. Lines stay in their
// section, the title of a section takes the whole section along, and a folder can also go into another folder.
class SidebarDrag final : public QObject
{
    Q_OBJECT

public:
    explicit SidebarDrag(QTreeWidget* tree);
    ~SidebarDrag() override;

    static constexpr int HoldMs = 500;

    void setEnabled(bool enabled);
    bool isLifted() const;
    // Puts the line back. Call before the lines change.
    void cancel();

signals:
    // A line or a section goes in front of another one, or to the end of its section or of all sections
    void lineMoved(const QString& key, const QString& beforeKey);
    void folderMoved(const QUuid& folder, const QUuid& parent, const QUuid& before);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    class Overlay;

    struct Target
    {
        bool valid = false;
        QString beforeKey;
        QUuid parent;
        QUuid before;
        // What the overlay shows: a line at this height, or a frame around the folder that takes it
        int line = -1;
        int lineLeft = 0;
        QRect frame;
    };

    bool canMove(const QTreeWidgetItem* item) const;
    bool isFolder(const QTreeWidgetItem* item) const;
    bool isHeader(const QTreeWidgetItem* item) const;
    void lift();
    void dragTo(const QPoint& pos);
    void drop();
    Target targetAt(const QPoint& pos) const;
    Target lineTarget(const QPoint& pos) const;
    Target sectionTarget(const QPoint& pos) const;
    Target folderTarget(const QPoint& pos) const;
    int bottomOf(QTreeWidgetItem* item) const;

    QTreeWidget* m_tree;
    Overlay* m_overlay = nullptr;
    QTreeWidgetItem* m_item = nullptr; // Only while the button is down, cancel() comes before it can go away
    QTimer m_hold;
    QTimer m_scroll;
    QPoint m_pressPos;
    QPoint m_pos;
    Target m_target;
    bool m_enabled = true;
};

#endif // KEEPASSXC_SIDEBARDRAG_H
