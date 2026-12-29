/*
 *  Copyright (C) 2012 Felix Geyer <debfx@fobos.de>
 *  Copyright (C) 2017 KeePassXC Team <team@keepassxc.org>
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

#include "AboutDialog.h"
#include "ui_AboutDialog.h"

#include "config-keepassx.h"
#include "core/Tools.h"
#include "crypto/Crypto.h"
#include "gui/Icons.h"

#include <QClipboard>

static const QString aboutMaintainers = R"(
<p><ul>
    <li>Jonathan White (<a href="https://github.com/droidmonkey">droidmonkey</a>)</li>
    <li>Janek Bevendorff (<a href="https://github.com/phoerious">phoerious</a>)</li>
    <li>Sami V&auml;nttinen (<a href="https://github.com/varjolintu">varjolintu</a>)</li>
    <li>Toni Spets (<a href="https://github.com/hifi">hifi</a>)</li>
    <li>Louis-Bertrand (<a href="https://github.com/louib">louib</a>)</li>
    <li><a href="https://github.com/TheZ3ro">TheZ3ro</a> (retired)</li>
</ul></p>
)";

static const QString aboutContributors = R"(
<style>ul { list-style: disk; margin-left: 12px; -qt-list-indent: 0; }</style>
<h3>Code of KeePassXC:</h3>
<ul>
    <li>droidmonkey</li>
    <li>phoerious</li>
    <li>varjolintu (Browser Integration)</li>
    <li>louib (CLI)</li>
    <li>hifi (SSH Agent)</li>
    <li>xvallspl (Tags)</li>
    <li>Aetf (FdoSecrets Storage Server)</li>
    <li>smlu (Visual Studio support)</li>
    <li>ckieschnick (KeeShare)</li>
    <li>seatedscribe (CSV Import)</li>
    <li>weslly (macOS improvements)</li>
    <li>brainplot (many improvements)</li>
    <li>kneitinger (many improvements)</li>
    <li>frostasm (many improvements)</li>
    <li>libklein (many improvements)</li>
    <li>w15eacre (many improvements)</li>
    <li>fonic (Entry Table View)</li>
    <li>kylemanna (YubiKey)</li>
    <li>c4rlo (Offline HIBP Checker)</li>
    <li>wolframroesler (HTML Export, Statistics, Password Health, HIBP integration)</li>
    <li>mdaniel (OpVault Importer)</li>
    <li>angelsl (KDBX 4)</li>
    <li>TheZ3ro (retired lead)</li>
    <li>debfx (KeePassX)</li>
    <li>BlueIce (KeePassX)</li>
</ul>
<h3>Translations of KeePassXC:</h3>
<ul>
    <li><strong>Arabic:</strong> kmutahar</li>
    <li><strong>Chinese (China):</strong> Biggulu, Brandon_c, hoilc, ligyxy, Small_Ku, umi_neko, vc5</li>
    <li><strong>Chinese (Taiwan):</strong> BestSteve, flachesis, MiauLightouch, Small_Ku, yan12125, ymhuang0808</li>
    <li><strong>Czech:</strong> DanielMilde, pavelb, tpavelek</li>
    <li><strong>English (United Kingdom):</strong> YCMHARHZ</li>
    <li><strong>English (United States):</strong> alexandercrice, DarkHolme, nguyenlekhtn</li>
    <li><strong>Finnish:</strong> artnay, hif1, MawKKe, varjolintu</li>
    <li><strong>Galician:</strong> enfeitizador</li>
    <li><strong>German:</strong> antsas, BasicBaer, Calyrx, codejunky, DavidHamburg, eth0, for1real, jensrutschmann,
        joe776, kflesch, marcbone, MarcEdinger, mcliquid, mfernau77, montilo, nursoda, omnisome4, origin_de, pcrcoding,
        rgloor, vlenzer, waster, Wyrrrd</li>
    <li><strong>Greek:</strong> magkopian, nplatis, tassos.b, xinomilo</li>
    <li><strong>Hungarian:</strong> bubu, meskobalazs, urbalazs</li>
    <li><strong>Indonesian:</strong> zk</li>
    <li><strong>Italian:</strong> amaxis, duncanmid, FranzMari, lucaim, NITAL, Peo, tosky, VosaxAlo</li>
    <li><strong>Japanese:</strong> masoo, p2635, Shinichirou_Yamada, vmemjp, yukinakato</li>
    <li><strong>Korean:</strong> cancantun, peremen</li>
    <li><strong>Lithuanian:</strong> Moo</li>
    <li><strong>Norwegian Bokmål:</strong> eothred, haarek, torgeirf</li>
    <li><strong>Polish:</strong> keypress, mrerexx, psobczak</li>
    <li><strong>Portuguese (Brazil):</strong> danielbibit, fabiom, flaviobn, newmanisaac, vitor895, weslly</li>
    <li><strong>Portuguese (Portugal):</strong> a.santos, American_Jesus, hds, lmagomes, smarquespt</li>
    <li><strong>Romanian:</strong> alexminza</li>
    <li><strong>Russian:</strong> _nomoretears_, agag11507, alexminza, anm, artemkonenko, denoos, KekcuHa, Mogost,
        netforhack, NetWormKido, RKuchma, ShareDVI, talvind, VictorR2007, vsvyatski, wkill95</li>
    <li><strong>Swedish:</strong> Anders_Bergqvist, henziger, jpyllman, peron, Thelin</li>
    <li><strong>Turkish:</strong> etc, N3pp</li>
    <li><strong>Ukrainian:</strong> brisk022, netforhack, ShareDVI, zoresvit</li>
</ul>
)";

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent)
    , m_ui(new Ui::AboutDialog())
{
    m_ui->setupUi(this);

    resize(minimumSize());
    setWindowFlags(Qt::Sheet);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    m_ui->nameLabel->setText(m_ui->nameLabel->text().replace("${VERSION}", KEEPASSXC_VERSION));
    QFont nameLabelFont = m_ui->nameLabel->font();
    nameLabelFont.setPointSize(nameLabelFont.pointSize() + 4);
    m_ui->nameLabel->setFont(nameLabelFont);

    m_ui->label_2->setText(tr("Works with KeePass databases. Not connected to Bitwarden or KeePass.")
                           + QStringLiteral("<br><br>")
                           + tr("KeeWarden is made by Oleksiy Shatyrko. It has its own interface and is built on "
                                "<a href=\"https://keepassxc.org/\">KeePassXC</a> by the KeePassXC team. Much of the "
                                "code behind the interface comes from "
                                "<a href=\"https://github.com/wmdanor/keepasswm-desktop\">KeePassWM</a> by wmdanor. "
                                "KeeWarden is not made or endorsed by them."));
    m_ui->label_2->setWordWrap(true);
    // Not translatable: the translation changes the name of the app, and these names must stay
    m_ui->label_3->setText(m_ui->label_3->text() + QLatin1Char(' ') + tr("It comes with absolutely no warranty.")
                           + QStringLiteral("<br><br>Copyright © 2026 Oleksiy Shatyrko (KeeWarden)"
                                            "<br>Copyright © 2016–2026 KeePassXC Team"
                                            "<br>Copyright © 2010–2012 Felix Geyer (KeePassX)"
                                            "<br>Copyright © 2026 wmdanor (KeePassWM)"));
    // The fork's bugs are not for the upstream issue tracker. Keep the translated text and change only the link.
    m_ui->label_5->setText(
        m_ui->label_5->text()
            .replace(QLatin1String("keepassxreboot/keepassxc"), QLatin1String("shatyrko/KeeWarden-linux"))
            .replace(QLatin1String(">https://github.com<"), QLatin1String(">GitHub<")));

    m_ui->iconLabel->setPixmap(icons()->applicationIcon().pixmap(48));

    QString debugInfo = Tools::debugInfo().append("\n").append(Crypto::debugInfo());
    m_ui->debugInfo->setPlainText(debugInfo);

    m_ui->maintainers->setText(aboutMaintainers);
    m_ui->contributors->setText(aboutContributors);

    setAttribute(Qt::WA_DeleteOnClose);
    connect(m_ui->buttonBox, SIGNAL(rejected()), SLOT(close()));
    connect(m_ui->copyToClipboard, SIGNAL(clicked()), SLOT(copyToClipboard()));

    m_ui->buttonBox->button(QDialogButtonBox::Close)->setDefault(true);
}

AboutDialog::~AboutDialog() = default;

void AboutDialog::copyToClipboard()
{
    QClipboard* clipboard = QApplication::clipboard();
    clipboard->setText(m_ui->debugInfo->toPlainText());
}
