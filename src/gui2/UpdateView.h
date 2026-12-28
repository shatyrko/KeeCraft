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

#ifndef KEEPASSXC_GUI2_UPDATEVIEW_H
#define KEEPASSXC_GUI2_UPDATEVIEW_H

#include <QDialog>
#include <QPointer>

class QLabel;
class QNetworkReply;
class QPushButton;

// Asks the project's GitHub page for the newest release and says whether it is newer than this one. It only tells:
// downloading and installing stay with the person or the package manager.
class UpdateView final : public QDialog
{
    Q_OBJECT

public:
    // The address is the one of the project, unless a test brings its own
    explicit UpdateView(QWidget* parent, const QString& address = defaultAddress());
    ~UpdateView() override;

    static QString defaultAddress();
    // Below zero when the first one is older. "2.8.0-own.5" is newer than "2.8.0", "2.8.0-beta1" is older.
    static int compareVersions(const QString& first, const QString& second);

protected:
    void changeEvent(QEvent* event) override;

private:
    void check();
    void showAnswer();
    void setState(const QString& icon, const QString& title, const QString& text);
    void applyStyle();

    QString m_address;
    QString m_page;
    QString m_iconName;
    QLabel* m_icon = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_text = nullptr;
    QPushButton* m_open = nullptr;
    QPushButton* m_check = nullptr;
    QPointer<QNetworkReply> m_reply;
};

#endif // KEEPASSXC_GUI2_UPDATEVIEW_H
