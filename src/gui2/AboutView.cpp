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

#include "AboutView.h"

#include "config-keepassx.h"
#include "gui/AboutDialog.h"
#include "gui/Icons.h"
#include "gui2/ModernTheme.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>

namespace
{
    QLabel* textLabel(const QString& text, QWidget* parent, const QString& role)
    {
        auto* label = new QLabel(text, parent); // security-audit-ok: only fixed texts of the app
        label->setProperty("role", role);
        label->setWordWrap(true);
        label->setOpenExternalLinks(true); // security-audit-ok: only fixed links
        label->setTextInteractionFlags(Qt::TextBrowserInteraction);
        return label;
    }

    QScrollArea* scrollPage(QWidget* content, QWidget* parent)
    {
        auto* scroll = new QScrollArea(parent);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setObjectName(QStringLiteral("aboutScroll"));
        scroll->viewport()->setObjectName(QStringLiteral("aboutPage"));
        content->setObjectName(QStringLiteral("aboutPage"));
        scroll->setWidget(content);
        return scroll;
    }
} // namespace

AboutView::AboutView(QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("aboutView"));
    setWindowTitle(tr("About KeeWarden"));
    resize(520, 600);

    // The names and the technical details stay in one place
    const AboutDialog original;
    const auto originalText = [&original](const char* name) {
        const auto* label = original.findChild<QLabel*>(QLatin1String(name));
        return label ? label->text() : QString();
    };

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 4, 24, 20);
    root->setSpacing(4);

    auto* icon = new QLabel(this);
    icon->setPixmap(icons()->applicationIcon().pixmap(QSize(120, 120), devicePixelRatioF()));
    icon->setAlignment(Qt::AlignCenter);
    root->addWidget(icon);
    root->addSpacing(6);
    auto* name = textLabel(QStringLiteral("KeeWarden"), this, QStringLiteral("entryTitle"));
    name->setAlignment(Qt::AlignCenter);
    root->addWidget(name);
    auto* version =
        textLabel(tr("Version %1").arg(QStringLiteral(KEEPASSXC_VERSION)), this, QStringLiteral("infoText"));
    version->setObjectName(QStringLiteral("aboutVersion"));
    version->setAlignment(Qt::AlignCenter);
    root->addWidget(version);
    root->addSpacing(12);

    auto* pages = new QStackedWidget(this);
    pages->setObjectName(QStringLiteral("aboutPages"));
    auto* tabs = new QHBoxLayout;
    tabs->setSpacing(4);
    tabs->addStretch();
    auto* group = new QButtonGroup(this);
    const auto addPage = [&](const QString& title, QWidget* page) {
        auto* tab = new QPushButton(title, this);
        tab->setObjectName(QStringLiteral("aboutTab"));
        tab->setCheckable(true);
        tab->setAutoDefault(false);
        tab->setChecked(pages->count() == 0);
        group->addButton(tab, pages->count());
        tabs->addWidget(tab);
        pages->addWidget(page);
    };

    auto* about = new QWidget(pages);
    auto* aboutLayout = new QVBoxLayout(about);
    aboutLayout->setContentsMargins(14, 12, 14, 12);
    aboutLayout->setSpacing(10);
    for (const char* part : {"label_2", "label_5", "label_3"}) {
        aboutLayout->addWidget(textLabel(originalText(part), about, QStringLiteral("fieldValue")));
    }
    aboutLayout->addSpacing(6);
    aboutLayout->addWidget(textLabel(originalText("label_8"), about, QStringLiteral("sectionHeader")));
    aboutLayout->addWidget(textLabel(QStringLiteral("<style>ul { margin-left: 14px; -qt-list-indent: 0; }</style>")
                                         + originalText("maintainers"),
                                     about,
                                     QStringLiteral("fieldValue")));
    aboutLayout->addWidget(textLabel(originalText("label_7"), about, QStringLiteral("infoText")));
    aboutLayout->addStretch();
    addPage(tr("About"), scrollPage(about, pages));

    auto* people = new QWidget(pages);
    auto* peopleLayout = new QVBoxLayout(people);
    peopleLayout->setContentsMargins(14, 12, 14, 12);
    peopleLayout->setSpacing(10);
    peopleLayout->addWidget(textLabel(originalText("seeContributions"), people, QStringLiteral("fieldValue")));
    peopleLayout->addWidget(textLabel(originalText("contributors"), people, QStringLiteral("fieldValue")));
    peopleLayout->addStretch();
    addPage(tr("Contributors"), scrollPage(people, pages));

    auto* details = new QWidget(pages);
    details->setObjectName(QStringLiteral("aboutPage"));
    auto* detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(14, 12, 14, 12);
    detailsLayout->setSpacing(10);
    detailsLayout->addWidget(textLabel(originalText("label"), details, QStringLiteral("infoText")));
    auto* info = new QPlainTextEdit(details);
    info->setObjectName(QStringLiteral("aboutDebugInfo"));
    info->setReadOnly(true);
    if (const auto* source = original.findChild<QPlainTextEdit*>(QStringLiteral("debugInfo"))) {
        info->setPlainText(source->toPlainText());
    }
    detailsLayout->addWidget(info, 1);
    auto* copy = new QPushButton(tr("Copy"), details);
    copy->setObjectName(QStringLiteral("aboutCopy"));
    copy->setAutoDefault(false);
    connect(copy, &QPushButton::clicked, this, [copy, info] {
        QApplication::clipboard()->setText(info->toPlainText());
        copy->setText(tr("Copied"));
        QTimer::singleShot(1500, copy, [copy] { copy->setText(tr("Copy")); });
    });
    detailsLayout->addWidget(copy, 0, Qt::AlignRight);
    addPage(tr("Technical Details"), details);
    tabs->addStretch();

    root->addLayout(tabs);
    root->addSpacing(8);
    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("aboutCard"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(1, 1, 1, 1);
    cardLayout->addWidget(pages);
    root->addWidget(card, 1);
    connect(group, &QButtonGroup::idClicked, pages, &QStackedWidget::setCurrentIndex);

    applyStyle();
}

void AboutView::applyStyle()
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto css = ModernTheme::buildStylesheet(c)
                     + QStringLiteral(R"(
            QDialog#aboutView { background: %1; }
            QFrame#aboutCard { background: %2; border: 1px solid %3; border-radius: 10px; }
            QScrollArea#aboutScroll, QWidget#aboutPage, QStackedWidget#aboutPages { background: transparent; border: none; }
            QPushButton#aboutTab { background: transparent; color: %4; padding: 5px 12px; border: 1px solid transparent; }
            QPushButton#aboutTab:hover { background: %5; }
            QPushButton#aboutTab:checked { background: %6; color: %7; }
            QPushButton#aboutTab:focus { border-color: %8; }
        )")
                           .arg(ModernTheme::dialogBackground(c),
                                ModernTheme::cardBackground(c),
                                c.divider.name(QColor::HexArgb),
                                c.labelText.name(),
                                c.hoverBg.name(QColor::HexArgb),
                                c.sidebarSelectionBg.name(QColor::HexArgb),
                                c.primaryText.name(),
                                c.accent.name());
    if (css == styleSheet()) {
        return;
    }
    setStyleSheet(css);
    for (auto* label : findChildren<QLabel*>()) {
        auto colors = label->palette();
        colors.setColor(QPalette::Link, c.linkText);
        label->setPalette(colors);
    }
}

void AboutView::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyStyle();
    }
}
