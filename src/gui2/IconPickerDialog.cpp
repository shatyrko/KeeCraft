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

#include "IconPickerDialog.h"

#include "config-keepassx.h"
#include "core/VaultSession.h"
#include "gui/DatabaseIcons.h"
#include "gui/Icons.h"
#ifdef KPXC_FEATURE_NETWORK
#include "gui/IconDownloader.h"
#endif
#include "gui2/IconLibrary.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QButtonGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <utility>

namespace
{
    constexpr int CellSize = 44;
    constexpr int IconSide = 28;

    class IconCellDelegate final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            const auto c = ModernTheme::colors(QApplication::palette());
            const bool selected = option.state.testFlag(QStyle::State_Selected);
            const auto cell = option.rect.adjusted(1, 1, -1, -1);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
                auto fill = selected ? c.accent : c.hoverBg;
                if (selected) {
                    fill.setAlphaF(0.22);
                }
                painter->setPen(selected ? QPen(c.accent, 1.5) : QPen(Qt::NoPen));
                painter->setBrush(fill);
                painter->drawRoundedRect(QRectF(cell).adjusted(1, 1, -1, -1), 8, 8);
            }
            const auto value = index.data(Qt::DecorationRole);
            auto pixmap = value.value<QPixmap>();
            if (pixmap.isNull()) {
                pixmap = value.value<QIcon>().pixmap(QSize(IconSide, IconSide), painter->device()->devicePixelRatioF());
            }
            if (!pixmap.isNull()) {
                ModernTheme::drawTileIcon(painter, cell, pixmap, IconSide);
            }
            painter->restore();
        }

        QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
        {
            return {CellSize, CellSize};
        }
    };

    // Shows all of its rows, the page around it scrolls
    template <typename View> class IconGrid final : public View
    {
    public:
        explicit IconGrid(QWidget* parent)
            : View(parent)
        {
            this->setViewMode(QListView::IconMode);
            this->setResizeMode(QListView::Adjust);
            this->setMovement(QListView::Static);
            this->setUniformItemSizes(true);
            this->setIconSize(QSize(IconSide, IconSide));
            this->setGridSize(QSize(CellSize, CellSize));
            this->setSelectionMode(QAbstractItemView::SingleSelection);
            this->setEditTriggers(QAbstractItemView::NoEditTriggers);
            this->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            this->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            this->setFrameShape(QFrame::NoFrame);
            this->setMouseTracking(true);
            this->setItemDelegate(new IconCellDelegate(this));
        }

        void fitHeight()
        {
            int shown = 0;
            for (int row = 0; row < this->model()->rowCount(); ++row) {
                shown += this->isRowHidden(row) ? 0 : 1;
            }
            // One pixel less, as the view wraps before a cell would touch its edge
            const int columns = std::max(1, (this->viewport()->width() - 1) / CellSize);
            this->setFixedHeight(std::max(1, (shown + columns - 1) / columns) * CellSize + 2);
        }

    protected:
        void resizeEvent(QResizeEvent* event) override
        {
            View::resizeEvent(event);
            if (event->size().width() != event->oldSize().width()) {
                fitHeight();
            }
        }

        void wheelEvent(QWheelEvent* event) override
        {
            event->ignore();
        }
    };

    void fitGrid(QListView* view)
    {
        if (auto* icons = dynamic_cast<IconGrid<QListWidget>*>(view)) {
            icons->fitHeight();
        } else if (auto* library = dynamic_cast<IconGrid<QListView>*>(view)) {
            library->fitHeight();
        }
    }

    QString normalizeFaviconUrl(const QString& rawUrl)
    {
        const QUrl url(rawUrl.trimmed());
        if (url.isValid() && url.scheme().startsWith(QStringLiteral("http"), Qt::CaseInsensitive)) {
            return url.url(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment);
        }
        return {};
    }

    QLabel* textLabel(const QString& text, QWidget* parent, const QString& role)
    {
        auto* label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        label->setProperty("role", role);
        return label;
    }
} // namespace

IconPickerDialog::IconPickerDialog(VaultSession* session,
                                   int initialIconNumber,
                                   const QUuid& initialIconUuid,
                                   const QString& initialUrl,
                                   QWidget* parent)
    : QDialog(parent)
    , m_session(session)
    , m_iconNumber(std::clamp(initialIconNumber, 0, std::max(0, databaseIcons()->count() - 1)))
    , m_iconUuid(initialIconUuid)
{
    setObjectName(QStringLiteral("iconPickerDialog"));
    setProperty("modernDialog", true);
    setWindowTitle(tr("Choose icon"));
    setMinimumSize(520, 460);
    resize(620, 600);
    setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
    const bool canAdd = m_session && m_session->isUnlocked() && m_session->canEdit();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 6, 18, 16);
    root->setSpacing(12);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("searchLineEdit"));
    m_search->setPlaceholderText(tr("Search icons, for example a company"));
    m_search->setAccessibleName(tr("Search icons"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(icons()->icon(QStringLiteral("system-search")), QLineEdit::LeadingPosition);
    root->addWidget(m_search);

    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(6);
    m_tabs = new QButtonGroup(this);
    root->addLayout(tabRow);

    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("detailScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setObjectName(QStringLiteral("detailViewport"));
    auto* page = new QWidget(m_scroll);
    page->setObjectName(QStringLiteral("entryDetails"));
    m_sectionsLayout = new QVBoxLayout(page);
    m_sectionsLayout->setContentsMargins(0, 0, 6, 0);
    m_sectionsLayout->setSpacing(4);

    m_customList = new IconGrid<QListWidget>(page);
    m_customList->setObjectName(QStringLiteral("iconCustomList"));
    m_customSection = addSection(tr("In this vault"), QStringLiteral("iconTabCustom"), m_customList);
    m_standardList = new IconGrid<QListWidget>(page);
    m_standardList->setObjectName(QStringLiteral("iconStandardList"));
    m_standardSection = addSection(tr("Standard"), QStringLiteral("iconTabStandard"), m_standardList);
    for (const auto& library : {addLibrarySection(tr("Symbols"),
                                                  QStringLiteral("iconTabSymbols"),
                                                  QStringLiteral("iconSymbolList"),
                                                  static_cast<int>(IconLibrary::Section::Symbols)),
                                addLibrarySection(tr("Logos"),
                                                  QStringLiteral("iconTabLogos"),
                                                  QStringLiteral("iconLogoList"),
                                                  static_cast<int>(IconLibrary::Section::Logos))}) {
        if (library.grid) {
            m_librarySections.append(library);
        }
    }
    m_nothingFound = textLabel(tr("No icon has this name."), page, QStringLiteral("infoText"));
    m_nothingFound->setAlignment(Qt::AlignCenter);
    m_nothingFound->setMinimumHeight(120);
    m_nothingFound->hide();
    m_sectionsLayout->addWidget(m_nothingFound);
    m_sectionsLayout->addStretch(1);
    m_scroll->setWidget(page);
    for (auto* tab : m_tabs->buttons()) {
        tabRow->addWidget(tab);
    }
    tabRow->addStretch();
    root->addWidget(m_scroll, 1);

    auto* ownRow = new QHBoxLayout;
    ownRow->setSpacing(8);
    m_uploadButton = new QPushButton(tr("Upload image…"), this);
    m_uploadButton->setObjectName(QStringLiteral("iconUploadButton"));
    m_uploadButton->setProperty("role", QStringLiteral("subtleAction"));
    m_uploadButton->setAutoDefault(false);
    m_uploadButton->setEnabled(canAdd);
    ownRow->addWidget(m_uploadButton);

#ifdef KPXC_FEATURE_NETWORK
    m_faviconUrlEdit = new QLineEdit(normalizeFaviconUrl(initialUrl), this);
    m_faviconUrlEdit->setObjectName(QStringLiteral("iconFaviconUrl"));
    m_faviconUrlEdit->setPlaceholderText(tr("https://example.com"));
    m_faviconUrlEdit->setAccessibleName(tr("Website"));
    m_downloadFaviconButton = new QPushButton(tr("Get from website"), this);
    m_downloadFaviconButton->setObjectName(QStringLiteral("iconDownloadFaviconButton"));
    m_downloadFaviconButton->setProperty("role", QStringLiteral("subtleAction"));
    m_downloadFaviconButton->setAutoDefault(false);
    m_downloadFaviconButton->setEnabled(canAdd);
    ownRow->addSpacing(12);
    ownRow->addWidget(m_faviconUrlEdit, 1);
    ownRow->addWidget(m_downloadFaviconButton);

    m_downloader = new IconDownloader(this);
    connect(m_downloader, &IconDownloader::finished, this, [this](const QString& entryUrl, const QImage& image) {
        if (m_downloadFaviconButton) {
            m_downloadFaviconButton->setEnabled(m_session && m_session->isUnlocked() && m_session->canEdit());
        }
        if (image.isNull()) {
            setStatus(tr("This website offers no icon, or cannot be reached."));
            return;
        }
        QString err;
        const auto host = QUrl(entryUrl).host();
        if (!importCustomIconImage(image, host.isEmpty() ? tr("Favicon") : host, &err)) {
            setStatus(err);
        }
    });
    connect(m_downloadFaviconButton, &QPushButton::clicked, this, &IconPickerDialog::downloadFavicon);
    connect(this, &QDialog::finished, m_downloader, &IconDownloader::abortDownload);
#else
    Q_UNUSED(initialUrl);
    ownRow->addStretch();
#endif
    root->addLayout(ownRow);

    m_statusLabel = textLabel({}, this, QStringLiteral("infoText"));
    m_statusLabel->setObjectName(QStringLiteral("iconPickerStatus"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setVisible(false);
    root->addWidget(m_statusLabel);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    m_previewLabel = new QLabel(this);
    m_previewLabel->setTextFormat(Qt::PlainText);
    m_previewLabel->setObjectName(QStringLiteral("iconPickerPreview"));
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setFixedSize(36, 36);
    m_selectionLabel = textLabel({}, this, QStringLiteral("infoText"));
    m_selectionLabel->setObjectName(QStringLiteral("iconPickerSelection"));
    auto* cancelButton = new QPushButton(tr("Cancel"), this);
    cancelButton->setObjectName(QStringLiteral("iconPickerCancel"));
    cancelButton->setProperty("role", QStringLiteral("subtleAction"));
    cancelButton->setAutoDefault(false);
    auto* acceptButton = new QPushButton(tr("Use icon"), this);
    acceptButton->setObjectName(QStringLiteral("iconPickerAccept"));
    acceptButton->setProperty("role", QStringLiteral("primaryAction"));
    acceptButton->setDefault(true);
    buttons->addWidget(m_previewLabel);
    buttons->addWidget(m_selectionLabel, 1);
    buttons->addWidget(cancelButton);
    buttons->addWidget(acceptButton);
    root->addLayout(buttons);

    populateStandardIcons();
    populateCustomIcons(m_iconUuid);
    updateSections();
    updatePreview();
    m_search->setFocus();

    connect(m_search, &QLineEdit::textChanged, this, &IconPickerDialog::filter);
    connect(m_uploadButton, &QPushButton::clicked, this, &IconPickerDialog::uploadFromFile);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(acceptButton, &QPushButton::clicked, this, &IconPickerDialog::accept);

    const auto selectStandardItem = [this](QListWidgetItem* item) {
        if (!item) {
            return;
        }
        m_iconNumber = item->data(Qt::UserRole).toInt();
        m_iconUuid = QUuid();
        m_libraryPath.clear();
        clearOtherSelections(m_standardList);
        updatePreview();
    };
    connect(m_standardList,
            &QListWidget::currentItemChanged,
            this,
            [selectStandardItem](QListWidgetItem* current, QListWidgetItem*) { selectStandardItem(current); });
    connect(m_standardList, &QListWidget::itemClicked, this, selectStandardItem);
    connect(m_standardList, &QListWidget::itemDoubleClicked, this, [this, selectStandardItem](QListWidgetItem* item) {
        if (item) {
            selectStandardItem(item);
            accept();
        }
    });

    const auto selectCustomItem = [this](QListWidgetItem* item) {
        const auto uuid = item ? item->data(Qt::UserRole).toUuid() : QUuid();
        if (!uuid.isNull()) {
            m_iconUuid = uuid;
            m_libraryPath.clear();
            clearOtherSelections(m_customList);
            updatePreview();
        }
    };
    connect(m_customList,
            &QListWidget::currentItemChanged,
            this,
            [selectCustomItem](QListWidgetItem* current, QListWidgetItem*) { selectCustomItem(current); });
    connect(m_customList, &QListWidget::itemClicked, this, selectCustomItem);
    connect(m_customList, &QListWidget::itemDoubleClicked, this, [this, selectCustomItem](QListWidgetItem* item) {
        if (item && !item->data(Qt::UserRole).toUuid().isNull()) {
            selectCustomItem(item);
            accept();
        }
    });
}

IconPickerDialog::Section IconPickerDialog::addSection(const QString& title, const QString& tabName, QListView* grid)
{
    Section section;
    section.grid = grid;
    grid->setAccessibleName(title);
    section.title = textLabel(title, m_sectionsLayout->parentWidget(), QStringLiteral("sectionHeader"));
    section.title->setContentsMargins(4, 8, 0, 2);
    section.tab = new QPushButton(title, this);
    section.tab->setObjectName(tabName);
    section.tab->setProperty("role", QStringLiteral("filterChip"));
    section.tab->setAutoDefault(false);
    m_tabs->addButton(section.tab);
    m_sectionsLayout->addWidget(section.title);
    m_sectionsLayout->addWidget(grid);
    connect(section.tab, &QPushButton::clicked, this, [this, section] { scrollTo(section); });
    return section;
}

IconPickerDialog::Section
IconPickerDialog::addLibrarySection(const QString& title, const QString& tabName, const QString& gridName, int section)
{
    const auto kind = static_cast<IconLibrary::Section>(section);
    // Choosing one adds it to the vault
    if (IconLibrary::icons(kind).isEmpty() || !m_session || !m_session->isUnlocked() || !m_session->canEdit()) {
        return {};
    }
    auto* grid = new IconGrid<QListView>(m_sectionsLayout->parentWidget());
    grid->setObjectName(gridName);
    auto* model = new IconLibraryModel(kind, devicePixelRatioF(), grid);
    grid->setModel(model);
    const auto select = [this, grid, model](const QModelIndex& index) {
        if (!index.isValid()) {
            return;
        }
        const auto& icon = model->iconAt(index.row());
        m_libraryPath = icon.path;
        m_libraryName = icon.name;
        m_iconUuid = QUuid();
        clearOtherSelections(grid);
        updatePreview();
    };
    connect(grid->selectionModel(), &QItemSelectionModel::currentChanged, this, select);
    connect(grid, &QListView::clicked, this, select);
    connect(grid, &QListView::doubleClicked, this, [this, select](const QModelIndex& index) {
        select(index);
        accept();
    });
    return addSection(title, tabName, grid);
}

void IconPickerDialog::clearOtherSelections(const QListView* chosen)
{
    auto sections = m_librarySections;
    sections.append({m_customSection, m_standardSection});
    for (const auto& section : sections) {
        if (section.grid && section.grid != chosen) {
            const QSignalBlocker blocker(section.grid);
            const QSignalBlocker modelBlocker(section.grid->selectionModel());
            section.grid->selectionModel()->clear();
            section.grid->viewport()->update();
        }
    }
}

void IconPickerDialog::scrollTo(const Section& section)
{
    m_scroll->widget()->layout()->activate();
    m_scroll->verticalScrollBar()->setValue(section.title->y());
}

void IconPickerDialog::filter(const QString& query)
{
    const auto form = IconLibrary::searchForm(query);
    for (int row = 0; row < m_customList->count(); ++row) {
        auto* item = m_customList->item(row);
        item->setHidden(!IconLibrary::searchForm(item->data(Qt::AccessibleTextRole).toString()).contains(form));
    }
    for (const auto& section : std::as_const(m_librarySections)) {
        static_cast<IconLibraryModel*>(section.grid->model())->setQuery(query);
    }
    updateSections();
    m_scroll->verticalScrollBar()->setValue(0);
}

void IconPickerDialog::updateSections()
{
    // The standard icons have no names to search for
    const bool searching = !m_search->text().trimmed().isEmpty();
    bool found = false;
    const auto show = [&found](const Section& section, bool visible) {
        section.title->setVisible(visible);
        section.grid->setVisible(visible);
        section.tab->setEnabled(visible);
        if (visible) {
            fitGrid(section.grid);
            found = true;
        }
    };
    bool anyCustom = false;
    for (int row = 0; row < m_customList->count(); ++row) {
        anyCustom |= !m_customList->item(row)->isHidden();
    }
    show(m_customSection, anyCustom);
    m_customSection.tab->setVisible(m_customList->count() > 0);
    show(m_standardSection, !searching);
    for (const auto& section : std::as_const(m_librarySections)) {
        show(section, section.grid->model()->rowCount() > 0);
    }
    m_nothingFound->setVisible(!found);
}

void IconPickerDialog::setStatus(const QString& text)
{
    m_statusLabel->setText(text);
    m_statusLabel->setVisible(!text.isEmpty());
}

void IconPickerDialog::accept()
{
    if (!m_libraryPath.isEmpty()) {
        const auto path = std::exchange(m_libraryPath, {});
        if (!importCustomIconImage(QImage(path), m_libraryName)) {
            m_libraryPath = path;
            return;
        }
    }
    QDialog::accept();
}

IconPickerDialog::~IconPickerDialog()
{
#ifdef KPXC_FEATURE_NETWORK
    if (m_downloader) {
        m_downloader->abortDownload();
    }
#endif
}

bool IconPickerDialog::isCustomIcon() const
{
    return !m_iconUuid.isNull();
}

int IconPickerDialog::selectedIconNumber() const
{
    return m_iconNumber;
}

QUuid IconPickerDialog::selectedIconUuid() const
{
    return m_iconUuid;
}

bool IconPickerDialog::customIconsModified() const
{
    return m_customIconsModified;
}

bool IconPickerDialog::importCustomIconFromFile(const QString& filePath, QString* error)
{
    const QImage image(filePath);
    if (image.isNull()) {
        const auto msg = tr("Unable to read image file: %1").arg(QFileInfo(filePath).fileName());
        if (error) {
            *error = msg;
        }
        m_statusLabel->setText(msg);
        m_statusLabel->setVisible(true);
        return false;
    }
    return importCustomIconImage(image, QFileInfo(filePath).completeBaseName(), error);
}

bool IconPickerDialog::importCustomIconImage(const QImage& image, const QString& name, QString* error)
{
    if (!m_session || !m_session->isUnlocked() || !m_session->canEdit()) {
        const auto msg = tr("The vault is locked or read-only.");
        if (error) {
            *error = msg;
        }
        m_statusLabel->setText(msg);
        m_statusLabel->setVisible(true);
        return false;
    }
    if (image.isNull()) {
        const auto msg = tr("Invalid icon image.");
        if (error) {
            *error = msg;
        }
        m_statusLabel->setText(msg);
        m_statusLabel->setVisible(true);
        return false;
    }

    QImage scaled = image;
    if (scaled.width() > 128 || scaled.height() > 128) {
        scaled = scaled.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const auto bytes = Icons::saveToBytes(scaled);
    if (bytes.isEmpty()) {
        const auto msg = tr("Unable to encode icon image.");
        if (error) {
            *error = msg;
        }
        m_statusLabel->setText(msg);
        m_statusLabel->setVisible(true);
        return false;
    }

    const int beforeCount = m_session->customIcons().size();
    const auto addedId = m_session->addCustomIcon(bytes, name, error);
    if (addedId.isNull()) {
        if (error && !error->isEmpty()) {
            m_statusLabel->setText(*error);
            m_statusLabel->setVisible(true);
        }
        return false;
    }

    const int afterCount = m_session->customIcons().size();
    if (afterCount > beforeCount) {
        m_customIconsModified = true;
        m_statusLabel->setText(tr("Added custom icon."));
    } else {
        m_statusLabel->setText(tr("Selected existing custom icon."));
    }
    m_statusLabel->setVisible(true);

    m_iconUuid = addedId;
    m_libraryPath.clear();
    populateCustomIcons(addedId);
    clearOtherSelections(m_customList);
    updateSections();
    scrollTo(m_customSection);
    updatePreview();
    return true;
}

void IconPickerDialog::populateStandardIcons()
{
    const QSignalBlocker blocker(m_standardList);
    m_standardList->clear();
    const int count = databaseIcons()->count();
    for (int i = 0; i < count; ++i) {
        auto* item = new QListWidgetItem(QIcon(databaseIcons()->icon(i, IconSize::Large)), QString(), m_standardList);
        item->setData(Qt::UserRole, i);
        item->setToolTip(tr("Standard Icon #%1").arg(i));
    }
    if (m_iconUuid.isNull() && m_iconNumber >= 0 && m_iconNumber < m_standardList->count()) {
        m_standardList->setCurrentRow(m_iconNumber);
    }
}

void IconPickerDialog::populateCustomIcons(const QUuid& selectUuid)
{
    const QSignalBlocker blocker(m_customList);
    m_customList->clear();
    if (!m_session || !m_session->isUnlocked()) {
        return;
    }
    const auto custom = m_session->customIcons();
    int selectRow = -1;
    for (int i = 0; i < custom.size(); ++i) {
        QPixmap pixmap;
        pixmap.loadFromData(custom.at(i).data);
        auto* item = new QListWidgetItem(QIcon(pixmap), QString(), m_customList);
        item->setData(Qt::UserRole, custom.at(i).id);
        item->setData(Qt::AccessibleTextRole, custom.at(i).name);
        item->setToolTip(ModernTheme::plainToolTip(
            custom.at(i).name.isEmpty() ? custom.at(i).id.toString(QUuid::WithoutBraces) : custom.at(i).name));
        if (!selectUuid.isNull() && custom.at(i).id == selectUuid) {
            selectRow = i;
        }
    }
    if (selectRow >= 0) {
        m_customList->setCurrentRow(selectRow);
    } else if (!selectUuid.isNull()) {
        m_iconUuid = QUuid();
    }
}

void IconPickerDialog::updatePreview()
{
    QPixmap preview;
    if (!m_iconUuid.isNull() && m_session && m_session->isUnlocked()) {
        const auto data = m_session->customIconData(m_iconUuid);
        if (!data.isEmpty()) {
            preview.loadFromData(data);
        }
        m_selectionLabel->setText(tr("Custom icon"));
    }
    if (preview.isNull()) {
        const int idx = std::clamp(m_iconNumber, 0, std::max(0, databaseIcons()->count() - 1));
        preview = databaseIcons()->icon(idx, IconSize::Large);
        m_selectionLabel->setText(tr("Standard icon #%1").arg(idx));
    }
    m_previewLabel->setPixmap(ModernTheme::fitIcon(preview, 32, devicePixelRatioF()));
}

void IconPickerDialog::uploadFromFile()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("Select Icon Image"), {}, Icons::imageFormatsFilter());
    if (path.isEmpty()) {
        return;
    }
    QString err;
    importCustomIconFromFile(path, &err);
}

void IconPickerDialog::downloadFavicon()
{
#ifdef KPXC_FEATURE_NETWORK
    if (!m_downloader || !m_faviconUrlEdit) {
        return;
    }
    auto url = m_faviconUrlEdit->text().trimmed();
    if (url.isEmpty()) {
        m_statusLabel->setText(tr("Enter a website URL to fetch its favicon."));
        m_statusLabel->setVisible(true);
        return;
    }
    if (!url.contains(QStringLiteral("://"))) {
        url.prepend(QStringLiteral("https://"));
        m_faviconUrlEdit->setText(url);
    }
    m_statusLabel->setText(tr("Downloading favicon…"));
    m_statusLabel->setVisible(true);
    m_downloadFaviconButton->setEnabled(false);
    m_downloader->setUrl(url);
    m_downloader->download();
#endif
}
