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

#include "CloseButton.h"
#include "ModernTheme.h"
#include "gui/Icons.h"

#include <QApplication>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QTextBoundaryFinder>
#include <QWindow>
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
    constexpr int HeaderHeight = 60;
    constexpr int LegendHeight = 52;
    constexpr int SmallestWidth = 600;
    constexpr int Radius = 12;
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
    view->show();
    view->activateWindow();
    view->setFocus();
    return view;
}

void LargeTypeView::closeAll()
{
    for (auto* widget : QApplication::topLevelWidgets()) {
        if (auto* view = qobject_cast<LargeTypeView*>(widget)) {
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
    : QWidget(window, Qt::Window | Qt::FramelessWindowHint)
    , m_title(title)
    , m_fieldName(fieldName)
    , m_characters(splitCharacters(secret))
{
    setObjectName(QStringLiteral("largeTypeView"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::ApplicationModal);
    setWindowTitle(tr("Large type"));
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_TranslucentBackground);

    // As wide as the secret needs, up to most of the screen
    const auto screen = (window ? window->screen() : QApplication::primaryScreen())->availableGeometry();
    const QSizeF available(screen.width() * 0.94 - 2 * Margin, screen.height() * 0.9 - HeaderHeight - LegendHeight);
    const LargeTypeLayout layout(m_characters.size(), available);
    const int gridWidth = qCeil(layout.tile.width() * layout.columns);
    setFixedSize(std::min(std::max(gridWidth + 2 * Margin, SmallestWidth), screen.width()),
                 qCeil(layout.tile.height() * layout.rows) + HeaderHeight + LegendHeight);
    if (window) {
        move(window->geometry().center() - rect().center());
    }

    m_close = new CloseButton(QStringLiteral("largeTypeClose"), this);
    m_close->setToolTip(tr("Close"));
    m_close->setAccessibleName(tr("Close"));
    const auto c = ModernTheme::colors(QApplication::palette());
    m_close->setStyleSheet(QStringLiteral("QPushButton { background: %1; border: none; border-radius: 15px; }")
                               .arg(c.pillBg.name(QColor::HexArgb))
                           + CloseButton::hoverStyle());
    connect(m_close, &QPushButton::clicked, this, &QWidget::close);
}

LargeTypeView::~LargeTypeView()
{
    for (auto& character : m_characters) {
        character.fill(QChar(0));
    }
}

void LargeTypeView::paintEvent(QPaintEvent*)
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const QColor digits = c.linkText;
    const QColor symbols(c.dark ? QStringLiteral("#f5a35c") : QStringLiteral("#c2570c"));

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(c.cardBorder, 1));
    painter.setBrush(c.paneBg);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Radius, Radius);

    const QSizeF available(width() - 2 * Margin, height() - HeaderHeight - LegendHeight);
    const LargeTypeLayout layout(m_characters.size(), available);
    const QSizeF grid(layout.tile.width() * layout.columns, layout.tile.height() * layout.rows);
    const QRectF gridRect(std::floor((width() - grid.width()) / 2), HeaderHeight, grid.width(), grid.height());
    const QRectF header(Margin, 0, m_close->x() - 16 - Margin, HeaderHeight);

    auto titleFont = font();
    titleFont.setPointSizeF(13);
    titleFont.setWeight(QFont::DemiBold);
    auto noteFont = font();
    noteFont.setPointSizeF(10);
    const auto note = (m_characters.size() == 1 ? tr("%1, 1 character").arg(m_fieldName)
                                                : tr("%1, %2 characters").arg(m_fieldName).arg(m_characters.size()));
    const auto noteWidth = QFontMetricsF(noteFont).horizontalAdvance(note);
    painter.setFont(titleFont);
    painter.setPen(c.primaryText);
    const auto title = QFontMetricsF(titleFont).elidedText(m_title, Qt::ElideRight, header.width() - noteWidth - 12);
    painter.drawText(header, Qt::AlignLeft | Qt::AlignVCenter, title);
    painter.setFont(noteFont);
    painter.setPen(c.labelText);
    painter.drawText(header.adjusted(QFontMetricsF(titleFont).horizontalAdvance(title) + 12, 0, 0, 0),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     note);

    QPainterPath frame;
    frame.addRoundedRect(gridRect, 10, 10);
    painter.save();
    painter.setClipPath(frame);
    painter.fillRect(gridRect, c.windowBg);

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
            painter.fillRect(tile, c.hoverBg == c.windowBg ? c.divider : (c.dark ? c.pillBg : QColor("#e6e6ed")));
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
    painter.drawText(legend, Qt::AlignRight | Qt::AlignVCenter, tr("Press Esc or click anywhere to close"));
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

void LargeTypeView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_close->move(width() - m_close->width() - 15, (HeaderHeight - m_close->height()) / 2);
}

void LargeTypeView::mouseReleaseEvent(QMouseEvent*)
{
    close();
}

void LargeTypeView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && !isActiveWindow() && isVisible()) {
        close();
    }
}
