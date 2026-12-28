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

#include "WidgetNotice.h"

#include "ModernTheme.h"
#include "gui/Icons.h"

#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

WidgetNotice::WidgetNotice(const QString& vault, const QString& refusal, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("widgetNotice"));
    setWindowTitle(tr("Before You Use the Widget"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 6, 20, 18);
    root->setSpacing(14);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("widgetNoticeCard"));
    auto* row = new QHBoxLayout(card);
    row->setContentsMargins(14, 12, 14, 12);
    row->setSpacing(12);
    auto* icon = new QLabel(card); // security-audit-ok: a picture
    icon->setObjectName(QStringLiteral("widgetNoticeIcon"));
    row->addWidget(icon, 0, Qt::AlignTop);
    auto* text = new QLabel(
        tr("While the widget is on and “%1” is unlocked, any program that runs under your account can see the titles "
           "and usernames in it and have a password copied to the clipboard.\n\nThe widget itself never gets a "
           "password, "
           "and nothing works while the vault is locked.")
            .arg(vault),
        card);
    text->setObjectName(QStringLiteral("widgetNoticeText"));
    text->setTextFormat(Qt::PlainText);
    text->setWordWrap(true);
    text->setFixedWidth(350);
    row->addWidget(text, 1);
    root->addWidget(card);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch();
    auto* refuse = new QPushButton(refusal, this);
    refuse->setObjectName(QStringLiteral("widgetNoticeRefuse"));
    refuse->setAutoDefault(false);
    connect(refuse, &QPushButton::clicked, this, [this] { done(Refused); });
    buttons->addWidget(refuse);
    auto* accept = new QPushButton(tr("Got It"), this);
    accept->setObjectName(QStringLiteral("widgetNoticeAccept"));
    accept->setProperty("role", QStringLiteral("primaryAction"));
    accept->setDefault(true);
    connect(accept, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(accept);
    root->addLayout(buttons);

    applyStyle();
}

void WidgetNotice::applyStyle()
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const QColor yellow(c.dark ? QStringLiteral("#f2c94c") : QStringLiteral("#a87400"));
    auto fill = QColor(QStringLiteral("#f2c94c"));
    fill.setAlphaF(c.dark ? 0.12f : 0.18f);
    auto border = fill;
    border.setAlphaF(c.dark ? 0.35f : 0.7f);
    const auto css = ModernTheme::buildStylesheet(c)
                     + QStringLiteral(R"(
            QDialog#widgetNotice { background: %1; }
            QFrame#widgetNoticeCard { background: %2; border: 1px solid %3; border-radius: 10px; }
            QLabel#widgetNoticeText { color: %4; }
        )")
                           .arg(c.paneBg.name(),
                                QStringLiteral("rgba(%1, %2, %3, %4)")
                                    .arg(fill.red())
                                    .arg(fill.green())
                                    .arg(fill.blue())
                                    .arg(fill.alpha()),
                                QStringLiteral("rgba(%1, %2, %3, %4)")
                                    .arg(border.red())
                                    .arg(border.green())
                                    .arg(border.blue())
                                    .arg(border.alpha()),
                                c.primaryText.name());
    if (css != styleSheet()) {
        setStyleSheet(css);
    }
    findChild<QLabel*>(QStringLiteral("widgetNoticeIcon"))
        ->setPixmap(
            icons()->icon(QStringLiteral("ui-caution"), true, yellow).pixmap(QSize(22, 22), devicePixelRatioF()));
}

void WidgetNotice::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyStyle();
    }
}
