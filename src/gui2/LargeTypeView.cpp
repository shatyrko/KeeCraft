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

#include "LargeTypeView.h"

#include "Glass.h"
#include "ModernTheme.h"
#include "Sheet.h"

#include <QApplication>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScreen>
#include <QTextBoundaryFinder>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace
{
    constexpr qreal LargestTile = 120;
    constexpr qreal SmallestTileInOneRow = 52;
    constexpr qreal SmallestTileInRows = 72;
    constexpr qreal TileRatio = 4.0 / 3.0;
    constexpr int Margin = 24;
    constexpr int HeaderHeight = 48; // The title and a little room below it
    constexpr int LegendHeight = 52;
    constexpr int SmallestWidth = 600;
} // namespace

LargeTypeLayout::LargeTypeLayout(int characterCount, QSizeF available)
{
    const int count = std::max(1, characterCount);
    const auto columnsFor = [count](int rowCount) { return (count + rowCount - 1) / rowCount; };
    const auto widthFor = [&](int rowCount) { return available.width() / columnsFor(rowCount); };

    if (widthFor(1) < SmallestTileInOneRow) {
        rows = 2;
        while (rows < count && widthFor(rows) < SmallestTileInRows) {
            ++rows;
        }
    }
    // A very long secret needs smaller cells to stay on the screen
    while (rows > 1) {
        const qreal byHeight = available.height() / rows / TileRatio;
        if (byHeight >= widthFor(rows)) {
            break;
        }
        const qreal fewerRows = std::min(widthFor(rows - 1), available.height() / (rows - 1) / TileRatio);
        if (fewerRows < byHeight) {
            break;
        }
        --rows;
    }
    columns = columnsFor(rows);
    rows = (count + columns - 1) / columns;
    const qreal width =
        std::floor(std::min({LargestTile, available.width() / columns, available.height() / rows / TileRatio}));
    tile = QSizeF(width, std::floor(width * TileRatio));
}

LargeTypeView*
LargeTypeView::open(QWidget* window, const QString& title, const QString& fieldName, const QString& secret)
{
    closeAll();
    if (secret.isEmpty()) {
        return nullptr;
    }
    auto* view = new LargeTypeView(window, title, fieldName, secret);
    Sheet::show(view);
    view->setFocus();
    return view;
}

void LargeTypeView::closeAll()
{
    // To close one makes and deletes other widgets
    QList<QPointer<LargeTypeView>> views;
    for (auto* widget : QApplication::allWidgets()) {
        if (auto* view = qobject_cast<LargeTypeView*>(widget)) {
            views.append(view);
        }
    }
    for (const auto& view : views) {
        if (view) {
            view->close();
        }
    }
}

QStringList LargeTypeView::splitCharacters(const QString& text)
{
    QStringList result;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    for (qsizetype start = 0, end = finder.toNextBoundary(); end > start; start = end, end = finder.toNextBoundary()) {
        result.append(text.mid(start, end - start));
    }
    return result;
}

LargeTypeView::LargeTypeView(QWidget* window, const QString& title, const QString& fieldName, const QString& secret)
    : QDialog(window)
    , m_characters(splitCharacters(secret))
{
    setObjectName(QStringLiteral("largeTypeView"));
    setProperty("modernDialog", true);
    setAttribute(Qt::WA_DeleteOnClose);
    setFocusPolicy(Qt::StrongFocus);
    Sheet::setFloating(this);
    setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(palette())));
    new QVBoxLayout(this); // It holds the title, the rest is painted
    const auto note = (m_characters.size() == 1 ? tr("%1, 1 character").arg(fieldName)
                                                : tr("%1, %2 characters").arg(fieldName).arg(m_characters.size()));
    setWindowTitle(QStringLiteral("%1: %2").arg(fontMetrics().elidedText(title, Qt::ElideRight, 280), note));
}

LargeTypeView::~LargeTypeView()
{
    for (auto& character : m_characters) {
        character.fill(QChar(0));
    }
}

// As wide as the secret needs, up to most of the window
QSize LargeTypeView::sizeHint() const
{
    const auto room = isWindow() ? screen()->availableGeometry().size() * 0.9 : window()->size() - QSize(40, 40);
    const LargeTypeLayout layout(m_characters.size(), room - QSize(2 * Margin, HeaderHeight + LegendHeight));
    return {std::min(std::max(qCeil(layout.tile.width() * layout.columns) + 2 * Margin, SmallestWidth), room.width()),
            qCeil(layout.tile.height() * layout.rows) + HeaderHeight + LegendHeight};
}

void LargeTypeView::paintEvent(QPaintEvent*)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const QColor digits = c.linkText;
    const QColor symbols(c.dark ? QStringLiteral("#f5a35c") : QStringLiteral("#c2570c"));

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QSizeF available(width() - 2 * Margin, height() - HeaderHeight - LegendHeight);
    const LargeTypeLayout layout(m_characters.size(), available);
    const QSizeF grid(layout.tile.width() * layout.columns, layout.tile.height() * layout.rows);
    const QRectF gridRect(std::floor((width() - grid.width()) / 2), HeaderHeight, grid.width(), grid.height());

    auto noteFont = font();
    noteFont.setPointSizeF(10);

    QPainterPath frame;
    frame.addRoundedRect(gridRect, 10, 10);
    painter.save();
    painter.setClipPath(frame);
    const bool glass = !isWindow() && Glass::on();
    const QColor light = c.dark ? QColor(255, 255, 255, 26) : QColor(0, 0, 0, 18);
    painter.fillRect(gridRect, glass ? (c.dark ? QColor(0, 0, 0, 70) : QColor(255, 255, 255, 110)) : c.windowBg);

    auto characterFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    characterFont.setPixelSize(std::max(8, qRound(layout.tile.width() * 0.68)));
    characterFont.setWeight(QFont::Medium);
    auto positionFont = font();
    positionFont.setPixelSize(std::max(9, qRound(layout.tile.width() * 0.15)));

    for (int i = 0; i < m_characters.size(); ++i) {
        const QRectF tile(gridRect.left() + (i % layout.columns) * layout.tile.width(),
                          gridRect.top() + (i / layout.columns) * layout.tile.height(),
                          layout.tile.width(),
                          layout.tile.height());
        if (layout.isTinted(i)) {
            painter.fillRect(tile,
                             glass                     ? light
                             : c.hoverBg == c.windowBg ? c.divider
                                                       : (c.dark ? c.pillBg : QColor("#e6e6ed")));
        }
        const auto& text = m_characters.at(i);
        const auto first = text.at(0);
        const bool space = first.isSpace();
        painter.setFont(characterFont);
        painter.setPen(space                                       ? c.infoText
                       : first.isDigit()                           ? digits
                       : (first.isLetter() || first.isSurrogate()) ? c.primaryText
                                                                   : symbols);
        painter.drawText(tile.adjusted(0, 0, 0, -tile.height() * 0.2),
                         Qt::AlignCenter | Qt::TextSingleLine,
                         space ? QString(QChar(0x2423)) : text);
        painter.setFont(positionFont);
        painter.setPen(c.infoText);
        painter.drawText(
            tile.adjusted(0, tile.height() * 0.76, 0, 0), Qt::AlignHCenter | Qt::AlignTop, QString::number(i + 1));
    }
    painter.restore();

    QRectF legend(Margin, gridRect.bottom(), width() - 2 * Margin, LegendHeight);
    painter.setFont(noteFont);
    painter.setPen(c.labelText);
    painter.drawText(legend, Qt::AlignRight | Qt::AlignVCenter, tr("Press Esc to close"));
    const QList<QPair<QString, QColor>> kinds = {
        {tr("Letters"), c.primaryText}, {tr("Digits"), digits}, {tr("Symbols"), symbols}};
    for (const auto& kind : kinds) {
        painter.setPen(kind.second);
        painter.drawText(legend, Qt::AlignLeft | Qt::AlignVCenter, kind.first);
        legend.setLeft(legend.left() + QFontMetricsF(noteFont).horizontalAdvance(kind.first) + 18);
    }
}

void LargeTypeView::keyPressEvent(QKeyEvent* event)
{
    // Holding a modifier alone is no answer, for example while taking a screenshot
    switch (event->key()) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_Meta:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
        return;
    default:
        close();
    }
}

bool LargeTypeView::event(QEvent* event)
{
    // Nobody is looking at it any more
    if (event->type() == QEvent::WindowDeactivate && isVisible()) {
        QTimer::singleShot(0, this, &QWidget::close);
    }
    return QDialog::event(event);
}
