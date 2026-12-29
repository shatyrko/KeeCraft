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

#include "BarService.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
#define KEEPASS_BAR
#include <QDBusConnection>
#endif

namespace
{
    const QString ServiceName = QStringLiteral("org.keewarden.Bar");
    const QString ObjectPath = QStringLiteral("/Bar");
} // namespace

BarService::BarService(const Hooks& hooks, QObject* parent)
    : QObject(parent)
    , m_hooks(hooks)
{
}

BarService::~BarService()
{
    if (m_running) {
#ifdef KEEPASS_BAR
        QDBusConnection::sessionBus().unregisterObject(ObjectPath);
        QDBusConnection::sessionBus().unregisterService(m_service);
#endif
        // Still wanted: the widget stays and offers to start the app
        writeState(false);
    }
}

bool BarService::isSupported()
{
#ifdef KEEPASS_BAR
    return true;
#else
    return false;
#endif
}

QString BarService::stateFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)
           + QStringLiteral("/keewarden-bar.json");
}

bool BarService::isWidgetInstalled()
{
    return QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                             + QStringLiteral("/noctalia/plugins/keewarden/plugin.toml"));
}

bool BarService::isRunning() const
{
    return m_running;
}

bool BarService::start()
{
    if (m_running) {
        return true;
    }
#ifdef KEEPASS_BAR
    auto bus = QDBusConnection::sessionBus();
    // A second copy of the app takes a name of its own, and the widget follows the one that was started last
    m_service = ServiceName;
    if (!bus.registerService(m_service)) {
        m_service = QStringLiteral("%1.p%2").arg(ServiceName).arg(QCoreApplication::applicationPid());
        if (!bus.registerService(m_service)) {
            return false;
        }
    }
    if (!bus.registerObject(ObjectPath, this, QDBusConnection::ExportScriptableSlots)) {
        bus.unregisterService(m_service);
        return false;
    }
    m_running = true;
    writeState(true);
#endif
    return m_running;
}

void BarService::stop()
{
    if (m_running) {
#ifdef KEEPASS_BAR
        QDBusConnection::sessionBus().unregisterObject(ObjectPath);
        QDBusConnection::sessionBus().unregisterService(m_service);
#endif
        m_running = false;
    }
    QFile::remove(stateFile());
}

void BarService::setState(bool unlocked, const QString& vault)
{
    if (m_unlocked == unlocked && m_vault == vault) {
        return;
    }
    m_unlocked = unlocked;
    m_vault = vault;
    if (m_running) {
        writeState(true);
    }
}

void BarService::writeState(bool running)
{
    auto command = QCoreApplication::arguments();
    if (!command.isEmpty()) {
        command.first() = QCoreApplication::applicationFilePath();
        command.removeAll(QStringLiteral("--minimized"));
        command.removeAll(QStringLiteral("--pw-stdin"));
    }
    const QJsonObject state{{QStringLiteral("running"), running},
                            {QStringLiteral("unlocked"), running && m_unlocked},
                            {QStringLiteral("vault"), m_vault},
                            {QStringLiteral("service"), m_service},
                            {QStringLiteral("command"), QJsonArray::fromStringList(command)}};
    QDir().mkpath(QFileInfo(stateFile()).absolutePath());
    QSaveFile file(stateFile());
    if (file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        file.write(QJsonDocument(state).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

QString BarService::List(const QString& query)
{
    return m_hooks.list(query);
}

QString BarService::Copy(const QString& entry, const QString& what)
{
    return m_hooks.copy(QUuid::fromString(entry), what);
}

QString BarService::Generate()
{
    return m_hooks.generate();
}

// These open windows and ask questions, so the caller gets its answer first

void BarService::Open(const QString& entry)
{
    QTimer::singleShot(0, this, [this, id = QUuid::fromString(entry)] { m_hooks.open(id); });
}

void BarService::Unlock()
{
    QTimer::singleShot(0, this, [this] { m_hooks.unlock(); });
}

void BarService::Lock()
{
    QTimer::singleShot(0, this, [this] { m_hooks.lock(); });
}
