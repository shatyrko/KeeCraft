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

#include "UpdateView.h"

#include "ModernTheme.h"
#include "config-keepassx.h"
#include "gui/Icons.h"
#ifdef KPXC_FEATURE_NETWORK
#include "networking/NetworkManager.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#endif

#include <QApplication>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
    // The repository with the releases, as "owner/name" on GitHub. Without one nothing is asked for.
    const QString Repository = QStringLiteral("shatyrko/KeeWarden-linux");

    constexpr int TimeoutMs = 15000;

    struct Version
    {
        QList<int> numbers;
        int kind = 0; // -1 before the release, 0 the release, 1 our own build on top of it
        int build = 0;
    };

    Version parse(const QString& text)
    {
        static const QRegularExpression pattern(
            QStringLiteral("^[vV]?(\\d+(?:\\.\\d+)*)(?:-([A-Za-z]*)\\.?(\\d*).*)?$"));
        Version version;
        const auto match = pattern.match(text.trimmed());
        for (const auto& part : match.captured(1).split(QLatin1Char('.'), Qt::SkipEmptyParts)) {
            version.numbers.append(part.toInt());
        }
        while (!version.numbers.isEmpty() && version.numbers.last() == 0) {
            version.numbers.removeLast();
        }
        if (match.hasCaptured(2)) {
            version.kind = match.captured(2) == QLatin1String("own") ? 1 : -1;
            version.build = match.captured(3).toInt();
        }
        return version;
    }
} // namespace

QString UpdateView::defaultAddress()
{
    return Repository.isEmpty() ? QString()
                                : QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(Repository);
}

int UpdateView::compareVersions(const QString& first, const QString& second)
{
    const auto a = parse(first);
    const auto b = parse(second);
    for (int i = 0; i < qMax(a.numbers.size(), b.numbers.size()); ++i) {
        if (const int difference = a.numbers.value(i) - b.numbers.value(i)) {
            return difference;
        }
    }
    return a.kind != b.kind ? a.kind - b.kind : a.build - b.build;
}

UpdateView::UpdateView(QWidget* parent, const QString& address)
    : QDialog(parent)
    , m_address(address)
{
    setObjectName(QStringLiteral("updateView"));
    setWindowTitle(tr("Check for Updates"));
    resize(400, 280);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 8, 28, 20);
    root->setSpacing(6);
    root->addStretch();
    m_icon = new QLabel(this); // security-audit-ok: a picture
    m_icon->setAlignment(Qt::AlignCenter);
    root->addWidget(m_icon);
    root->addSpacing(8);
    const auto addText = [&](const QString& name, const QString& role) {
        auto* label = new QLabel(this);
        label->setObjectName(name);
        label->setProperty("role", role);
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        root->addWidget(label);
        return label;
    };
    m_title = addText(QStringLiteral("updateTitle"), QStringLiteral("entryTitle"));
    m_text = addText(QStringLiteral("updateText"), QStringLiteral("infoText"));
    root->addStretch();
    root->addSpacing(12);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch();
    m_check = new QPushButton(tr("Check Again"), this);
    m_check->setObjectName(QStringLiteral("updateCheck"));
    m_check->setAutoDefault(false);
    connect(m_check, &QPushButton::clicked, this, &UpdateView::check);
    buttons->addWidget(m_check);
    m_open = new QPushButton(tr("Open Download Page"), this);
    m_open->setObjectName(QStringLiteral("updateOpen"));
    m_open->setProperty("role", QStringLiteral("primaryAction"));
    m_open->hide();
    connect(m_open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl(m_page)); });
    buttons->addWidget(m_open);
    buttons->addStretch();
    root->addLayout(buttons);

    applyStyle();
    check();
}

UpdateView::~UpdateView()
{
#ifdef KPXC_FEATURE_NETWORK
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
#endif
}

void UpdateView::check()
{
    m_open->hide();
    m_page.clear();
    const auto current = tr("You have version %1.").arg(QStringLiteral(KEEPASSXC_VERSION));
#ifdef KPXC_FEATURE_NETWORK
    if (!m_address.isEmpty()) {
        setState(QStringLiteral("ui-update"), tr("Looking for updates…"), current);
        m_check->setEnabled(false);
        QNetworkRequest request{QUrl(m_address)};
        // Nothing about this computer or the vault goes along
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KeeWarden"));
        request.setRawHeader("Accept", "application/vnd.github+json");
        request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        request.setTransferTimeout(TimeoutMs);
        m_reply = getNetMgr()->get(request);
        connect(m_reply, &QNetworkReply::finished, this, &UpdateView::showAnswer);
        return;
    }
#endif
    m_check->hide();
    setState(QStringLiteral("ui-update"),
             current,
             tr("This build does not know yet where new versions are published, so it cannot look for them."));
}

void UpdateView::showAnswer()
{
#ifdef KPXC_FEATURE_NETWORK
    const auto reply = m_reply;
    m_reply.clear();
    m_check->setEnabled(true);
    if (!reply) {
        return;
    }
    reply->deleteLater();
    const auto current = QStringLiteral(KEEPASSXC_VERSION);
    const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 404) {
        setState(QStringLiteral("ui-update"),
                 tr("No releases yet"),
                 tr("Nothing has been published so far. You have version %1.").arg(current));
        return;
    }
    const auto release = QJsonDocument::fromJson(reply->readAll()).object();
    const auto latest = release.value(QLatin1String("tag_name")).toString();
    if (reply->error() != QNetworkReply::NoError || latest.isEmpty()) {
        setState(QStringLiteral("ui-warning"),
                 tr("Could not look for updates"),
                 status ? tr("The server gave no usable answer. Try again later.")
                        : tr("The server cannot be reached. Check the internet connection and try again."));
        return;
    }
    const auto name = latest.startsWith(QLatin1Char('v'), Qt::CaseInsensitive) ? latest.mid(1) : latest;
    if (compareVersions(current, latest) >= 0) {
        setState(QStringLiteral("dialog-ok"), tr("KeeWarden is up to date"), tr("You have version %1.").arg(current));
        return;
    }
    const QUrl page(release.value(QLatin1String("html_url")).toString());
    if (page.scheme() == QLatin1String("https")) {
        m_page = page.toString();
        m_open->show();
    }
    setState(
        QStringLiteral("ui-update"), tr("Version %1 is available").arg(name), tr("You have version %1.").arg(current));
#endif
}

void UpdateView::setState(const QString& icon, const QString& title, const QString& text)
{
    m_iconName = icon;
    m_title->setText(title);
    m_text->setText(text);
    applyStyle();
}

void UpdateView::applyStyle()
{
    const auto c = ModernTheme::colors(QApplication::palette());
    const auto css = ModernTheme::buildStylesheet(c)
                     + QStringLiteral("QDialog#updateView { background: %1; }").arg(ModernTheme::dialogBackground(c));
    if (css != styleSheet()) {
        setStyleSheet(css);
    }
    if (!m_iconName.isEmpty()) {
        m_icon->setPixmap(icons()->icon(m_iconName, true, c.accent).pixmap(QSize(44, 44), devicePixelRatioF()));
    }
}

void UpdateView::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange) {
        applyStyle();
    }
}
