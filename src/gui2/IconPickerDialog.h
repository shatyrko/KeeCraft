/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *  Copyright (C) 2026 wmdanor (KeePassWM)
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

#ifndef KEEPASSXC_ICONPICKERDIALOG_H
#define KEEPASSXC_ICONPICKERDIALOG_H

#include "config-keepassx.h"

#include <QDialog>
#include <QUuid>

class IconDownloader;
class IconLibraryModel;
class QButtonGroup;
class QImage;
class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class VaultSession;

// All icons in one list with a search: the ones of this vault, the standard ones, color symbols and logos
class IconPickerDialog : public QDialog
{
    Q_OBJECT

public:
    IconPickerDialog(VaultSession* session,
                     int initialIconNumber,
                     const QUuid& initialIconUuid,
                     const QString& initialUrl = {},
                     QWidget* parent = nullptr);
    ~IconPickerDialog() override;

    bool isCustomIcon() const;
    int selectedIconNumber() const;
    QUuid selectedIconUuid() const;
    bool customIconsModified() const;

    bool importCustomIconFromFile(const QString& filePath, QString* error = nullptr);
    bool importCustomIconImage(const QImage& image, const QString& name = {}, QString* error = nullptr);

    // Adds a chosen symbol or logo to the vault first
    void accept() override;

private:
    struct Section
    {
        QPushButton* tab = nullptr;
        QLabel* title = nullptr;
        QListView* grid = nullptr;
    };

    Section addSection(const QString& title, const QString& tabName, QListView* grid);
    Section addLibrarySection(const QString& title, const QString& tabName, const QString& gridName, int section);
    void populateStandardIcons();
    void populateCustomIcons(const QUuid& selectUuid = {});
    void scrollTo(const Section& section);
    void filter(const QString& query);
    void updateSections();
    void clearOtherSelections(const QListView* chosen);
    void setStatus(const QString& text);
    void updatePreview();
    void uploadFromFile();
    void downloadFavicon();

    VaultSession* m_session = nullptr;
    int m_iconNumber = 0;
    QUuid m_iconUuid;
    QString m_libraryPath;
    QString m_libraryName;
    bool m_customIconsModified = false;

    QLabel* m_previewLabel = nullptr;
    QLabel* m_selectionLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_nothingFound = nullptr;
    QLineEdit* m_search = nullptr;
    QScrollArea* m_scroll = nullptr;
    QVBoxLayout* m_sectionsLayout = nullptr;
    QButtonGroup* m_tabs = nullptr;
    QListWidget* m_standardList = nullptr;
    QListWidget* m_customList = nullptr;
    Section m_customSection;
    Section m_standardSection;
    QList<Section> m_librarySections;
    QPushButton* m_uploadButton = nullptr;
#ifdef KPXC_FEATURE_NETWORK
    QLineEdit* m_faviconUrlEdit = nullptr;
    QPushButton* m_downloadFaviconButton = nullptr;
    IconDownloader* m_downloader = nullptr;
#endif
};

#endif // KEEPASSXC_ICONPICKERDIALOG_H
