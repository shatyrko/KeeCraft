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

#ifndef KEEPASSXC_GUI2_BARSERVICE_H
#define KEEPASSXC_GUI2_BARSERVICE_H

#include <QList>
#include <QObject>
#include <QString>
#include <QUuid>

#include <functional>

// The connection to the widget in the desktop's bar (share/noctalia/keewarden). The widget asks over the session bus
// for names to list and for something to be copied; the app does the copying, so no password ever goes to the widget.
// It is on the bus only while the widget is switched on.
class BarService final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.keewarden.Bar")

public:
    struct Hooks
    {
        std::function<QString(const QString& query)> list;
        std::function<QString(const QUuid& entry, const QString& what)> copy;
        std::function<QString()> generate;
        std::function<void(const QUuid& entry)> open;
        std::function<void()> unlock;
        std::function<void()> lock;
    };

    explicit BarService(const Hooks& hooks, QObject* parent);
    ~BarService() override;

    static bool isSupported();
    // Where the widget reads whether it is wanted, and how to reach or start the app
    static QString stateFile();
    // The widget's own files for the Noctalia shell are installed
    static bool isWidgetInstalled();

    bool isRunning() const;
    bool start();
    // The widget disappears from the bar
    void stop();
    void setState(bool unlocked, const QString& vault);

public slots:
    Q_SCRIPTABLE QString List(const QString& query);
    Q_SCRIPTABLE QString Copy(const QString& entry, const QString& what);
    Q_SCRIPTABLE QString Generate();
    Q_SCRIPTABLE void Open(const QString& entry);
    Q_SCRIPTABLE void Unlock();
    Q_SCRIPTABLE void Lock();

private:
    void writeState(bool running);

    Hooks m_hooks;
    QString m_service;
    QString m_vault;
    bool m_unlocked = false;
    bool m_running = false;
};

#endif // KEEPASSXC_GUI2_BARSERVICE_H
