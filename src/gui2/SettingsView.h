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

#ifndef KEEPASSXC_SETTINGSVIEW_H
#define KEEPASSXC_SETTINGSVIEW_H

#include "core/Config.h"

#include <QPointer>
#include <QWidget>

#include <functional>

class EditWidget;
class QListWidget;
class QSplitter;
class QStackedWidget;
class QTimer;
class QVBoxLayout;

// The settings of the app or of a vault in categories of simple rows. It shows the very controls of
// ApplicationSettingsWidget or DatabaseSettingsDialog, which go on to load, check and save them. A control that has no
// place here ends up under "Other", so that none gets lost.
class SettingsView final : public QWidget
{
    Q_OBJECT

public:
    // Takes the place of the pages inside the widget, after its settings were loaded
    explicit SettingsView(EditWidget* settings);

    QSplitter* columns() const;
    // Opens the category of the page that is open in the original widget
    void followOriginalPage();
    // The controls a person can operate, without the inner parts of spin boxes and the like
    static QList<QWidget*> controlsIn(const QWidget* root);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    struct Row
    {
        QString title;
        QString hint;
        QStringList controls; // Object names, from left to right
        bool wide = false; // For long texts
        std::function<bool()> when = {}; // Shown only then
    };

    void addCategory(const QString& title, const QString& iconName, const QString& page);
    void addSection(const QString& title, const QList<Row>& rows);
    // A message or a text above the cards
    void addNotice(const QString& name);
    // Something wide, like a table, with its title above. It is as high as its content, up to this height.
    void addBlock(const QString& title,
                  const QString& name,
                  int height = 0,
                  const QString& emptyText = {},
                  const std::function<bool()>& when = {});
    // Something to select from is there
    std::function<bool()> hasItems(const QString& name);
    // A shorter text for a button whose row already says the rest
    void setButtonText(const QString& name, const QString& text);
    void refreshCards();
    void buildApplicationCategories();
    void buildVaultCategories();
    void addAccentChoice();
    void addBackupControls();
    void addLockOnSwitch();
    void addSwitch(const QString& objectName, const QString& title, Config::ConfigKey key);
    void addLeftovers();
    QWidget* take(const QString& name);
    void updateStyle();

    EditWidget* m_settings;
    QSplitter* m_columns = nullptr;
    QTimer* m_repaint = nullptr;
    QListWidget* m_categories = nullptr;
    QStackedWidget* m_pages = nullptr;
    QWidget* m_source = nullptr; // The original page that names are looked up in
    QVBoxLayout* m_page = nullptr;
    QList<QPointer<QWidget>> m_sources; // One for each category
};

#endif // KEEPASSXC_SETTINGSVIEW_H
