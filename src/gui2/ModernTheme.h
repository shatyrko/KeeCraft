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

#ifndef KEEPASSXC_MODERNTHEME_H
#define KEEPASSXC_MODERNTHEME_H

#include "core/VaultSession.h"

#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QPixmap>
#include <QStyledItemDelegate>

struct ModernColors
{
    bool dark = false;
    QColor windowBg;
    QColor paneBg;
    QColor cardBg;
    QColor cardBorder;
    QColor divider;
    QColor pillBg;
    QColor hoverBg;
    QColor primaryText;
    QColor labelText;
    QColor infoText;
    QColor linkText;
    QColor accent;
    QColor accentText;
    QColor selectionBg;
    QColor sidebarSelectionBg;
    QColor strengthBad;
    QColor strengthWeak;
    QColor strengthGood;
    QColor strengthExcellent;
    QColor dangerText;
    QColor dangerBg;

    // The accent as a thin line icon, readable on both themes
    QColor accentIcon() const
    {
        return dark ? accent : accent.darker(125);
    }
};

namespace ModernTheme
{
    enum SidebarRole
    {
        KindRole = Qt::UserRole + 10,
        CountRole,
        SmartFilterRole,
        TagNameRole,
        RecycledRole,
        TemplateIdRole,
        CollapsibleRole,
        ExpandedRole,
        SectionRole,
        SectionItemRole,
        AlwaysHiddenRole,
        DangerCountRole,
        WarnCountRole,
        IconColorRole,
        KeyringKindRole,
        OrderKeyRole,
        LiftedRole,
        LetterRole // In the narrow sidebar, for a folder that looks like all the others
    };

    enum class SidebarKind
    {
        SectionHeader,
        SmartFilter,
        Template,
        Group,
        Tag,
        SystemKeyring
    };

    enum EntryListRole
    {
        TitleRole = Qt::UserRole + 10,
        SubtitleRole,
        HasTotpRole,
        ExpiredRole,
        IconPixmapRole,
        IsFavoriteRole
    };

    inline constexpr int RadiusContainer = 10;
    inline constexpr int RadiusSubContainer = 8;
    inline constexpr int RadiusControl = 6;
    inline constexpr int RadiusItem = 5;
    inline constexpr int RadiusTrack = 3;

    ModernColors colors(const QPalette& palette);
    QString strengthQualityName(VaultSession::PasswordStrength::Quality quality);
    QColor strengthColor(const ModernColors& c, VaultSession::PasswordStrength::Quality quality);
    QString strengthPillStylesheet(const ModernColors& c, VaultSession::PasswordStrength::Quality quality);
    QString strengthProgressBarStylesheet(const ModernColors& c, VaultSession::PasswordStrength::Quality quality);
    // Signs on a button in the accent color
    QColor onAccent(const ModernColors& c);
    // The ground of a dialog and of the cards on it. See-through in the glass look.
    QString dialogBackground(const ModernColors& c);
    QString cardBackground(const ModernColors& c);
    // In the glass look: without the backgrounds and borders of buttons and fields, which Glass paints. Otherwise as
    // is.
    QString withoutPlates(const QString& css);
    QString buildStylesheet(const ModernColors& c);
    // Rounds the corners of all styled menus, sets drop-down menus apart from their button and makes the icon of the
    // highlighted item match its text. Call once, it covers menus created later too.
    void installMenuPolish();
    // The compact view: the same content closer together. It covers all windows of this app, open ones included.
    bool compactView();
    void setCompactView(bool compact);
    // Every other row of the lists is a little darker, in the simple look
    void setStripedRows(bool striped);
    // Between the parts of the narrow sidebar. "row" is as wide as the sidebar inside.
    inline constexpr int NarrowTitleHeight = 11;
    void paintNarrowLine(QPainter* painter, const QRect& row);
    // Fits an icon into a square of size x size on screens with any scale. QPixmap::scaled() counts physical pixels, so
    // on its own it makes icons too small there.
    QPixmap fitIcon(const QPixmap& whole, int size, qreal devicePixelRatio);
    // Draws an icon in the middle of the tile behind it
    void drawTileIcon(QPainter* painter, const QRect& tile, const QPixmap& icon, int size);
    // Draws an icon sharply on screens with any scale. Single-color icons get the given color.
    void paintIcon(QPainter* painter, const QRect& rect, const QIcon& icon, const QColor& color);
    // The same icon in one color, disabled ones stay pale
    QIcon tintedIcon(const QIcon& icon, const QSize& size, const QColor& color);
    // For something that opens below it, or closes
    QIcon chevron(bool up);
    // The arrow on accent-colored buttons
    // A plus with thick, round lines
    QIcon plusIcon(const QColor& color);
    // QToolTip auto-detects rich text. Wrap vault/file-derived strings with this so markup is shown literally.
    QString plainToolTip(const QString& text);
    // Menus and buttons use "&" to mark a shortcut key and hide it. Pass vault/file-derived names through this so
    // they are shown as they are. Labels, window titles and item views show "&" already.
    QString plainActionText(QString text);
    // A small title above a group of a menu. Other lines that cannot be chosen now keep their size.
    void makeHeading(QAction* action);
    // The file name without .kdbx
    QString vaultName(const QString& path);
} // namespace ModernTheme

namespace ModernTheme
{
    // Of a row that is folding right now the tree draws the arrow itself, turned a little more in every picture
    constexpr const char* FoldingProperty = "foldingRow";
    // Set on the sidebar while it is only a column of icons
    constexpr const char* NarrowProperty = "narrowSidebar";
    // Where the title of the tags has its icon then
    QRect narrowTitleIcon(const QRect& row);
    void paintFoldArrow(QPainter* painter, QPointF center, qreal degrees, const QColor& color);
} // namespace ModernTheme

class SidebarDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit SidebarDelegate(QObject* parent = nullptr);
    // The middle of the arrow behind the title of a section
    QPointF sectionArrow(const QRect& row, const QModelIndex& index) const;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

class EntryListDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit EntryListDelegate(QObject* parent = nullptr);
    void setCompactMode(bool compact);
    bool compactMode() const;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    bool m_compact = false;
};

#endif // KEEPASSXC_MODERNTHEME_H
