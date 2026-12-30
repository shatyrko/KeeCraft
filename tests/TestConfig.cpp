/*
 *  Copyright (C) 2020 KeePassXC Team <team@keepassxc.org>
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

#include "TestConfig.h"

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include "config-keepassx-tests.h"
#include "util/TemporaryFile.h"

QTEST_GUILESS_MAIN(TestConfig)

const QString oldTrueConfigPath = QString(KEEPASSX_TEST_DATA_DIR).append("/OutdatedConfig.ini");

void TestConfig::initTestCase()
{
    QLocale::setDefault(QLocale::c());
}

// upgrade config file with deprecated settings (all of which are set to non-default values)
void TestConfig::testUpgrade()
{
    TemporaryFile tempFile;

    QVERIFY(tempFile.copyFromFile(oldTrueConfigPath));
    Config::createConfigFromFile(tempFile.fileName());

    // value of new setting should be opposite the value of deprecated setting
    QVERIFY(!config()->get(Config::Security_PasswordsHidden).toBool());
    QVERIFY(config()->get(Config::Security_PasswordEmptyPlaceholder).toBool());

    tempFile.remove();
}

void TestConfig::testURLDoubleClickMigration()
{
    // Test migration from OpenURLOnDoubleClick to URLDoubleClickAction
    TemporaryFile tempFile;
    tempFile.open();

    // Create a config with old setting = true (open browser)
    QSettings oldConfig(tempFile.fileName(), QSettings::IniFormat);
    oldConfig.setValue("OpenURLOnDoubleClick", true);
    oldConfig.sync();
    tempFile.close();

    Config::createConfigFromFile(tempFile.fileName());

    // Should migrate to URLDoubleClickAction = 0 (open browser)
    QCOMPARE(config()->get(Config::URLDoubleClickAction).toInt(), 0);

    tempFile.remove();

    // Test migration from OpenURLOnDoubleClick = false (edit entry)
    TemporaryFile tempFile2;
    tempFile2.open();

    QSettings oldConfig2(tempFile2.fileName(), QSettings::IniFormat);
    oldConfig2.setValue("OpenURLOnDoubleClick", false);
    oldConfig2.sync();
    tempFile2.close();

    Config::createConfigFromFile(tempFile2.fileName());

    // Should migrate to URLDoubleClickAction = 2 (edit entry)
    QCOMPARE(config()->get(Config::URLDoubleClickAction).toInt(), 2);

    tempFile2.remove();
}

void TestConfig::testGuiInterfaceConfig()
{
    TemporaryFile tempFile;
    tempFile.open();
    tempFile.close();

    Config::createConfigFromFile(tempFile.fileName());
    QCOMPARE(config()->getDefault(Config::GUI_Interface).toString(), QStringLiteral("modern"));
    QCOMPARE(config()->get(Config::GUI_Interface).toString(), QStringLiteral("modern"));

    config()->set(Config::GUI_Interface, QStringLiteral("classic"));
    config()->sync();

    Config::createConfigFromFile(tempFile.fileName());
    QCOMPARE(config()->get(Config::GUI_Interface).toString(), QStringLiteral("classic"));

    tempFile.remove();
}

void TestConfig::testSshAgentManagedConfig()
{
    TemporaryFile tempFile;
    tempFile.open();
    tempFile.close();

    Config::createConfigFromFile(tempFile.fileName());
    QCOMPARE(config()->getDefault(Config::SSHAgent_UseManagedAgent).toBool(), false);
    QCOMPARE(config()->get(Config::SSHAgent_UseManagedAgent).toBool(), false);

    config()->set(Config::SSHAgent_UseManagedAgent, true);
    config()->sync();

    Config::createConfigFromFile(tempFile.fileName());
    QCOMPARE(config()->get(Config::SSHAgent_UseManagedAgent).toBool(), true);

    config()->set(Config::SSHAgent_UseManagedAgent, false);
    config()->sync();

    Config::createConfigFromFile(tempFile.fileName());
    QCOMPARE(config()->get(Config::SSHAgent_UseManagedAgent).toBool(), false);

    tempFile.remove();
}

void TestConfig::testSavedScalePercent()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QCOMPARE(Config::savedScalePercent(dir.filePath("missing.ini")), 0);

    const QList<QPair<QString, int>> cases{
        {"125", 125}, {"137", 137}, {"0", 0}, {"-20", 0}, {"5", 50}, {"9000", 300}, {"abc", 0}};
    for (const auto& [text, expected] : cases) {
        // QSettings caches files, so every case has its own
        const auto path = dir.filePath(text + ".ini");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QString("[GUI]\nScalePercent=%1\n").arg(text).toUtf8());
        file.close();
        QCOMPARE(Config::savedScalePercent(path), expected);
    }
}
