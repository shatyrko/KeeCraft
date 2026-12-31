/*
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

#ifndef KEEWARDEN_ATTACHMENTVIEW_H
#define KEEWARDEN_ATTACHMENTVIEW_H

#include <QAbstractButton>
#include <QByteArray>
#include <QDialog>
#include <QImage>
#include <QWidget>

class QHBoxLayout;
class QPushButton;

namespace Attachments
{
    enum class Kind
    {
        Image,
        Pdf,
        Text,
        Other
    };

    // What the app can show of it. The name does not matter, only what is in the file.
    Kind kindOf(const QByteArray& data);
    // Such as "PNG image, 1.2 MB, 1200 × 800"
    QString describe(const QString& name, const QByteArray& data);
    // The small pictures that are kept, so that they are not made again each time. Called when the vault is locked.
    void forgetPictures();
} // namespace Attachments

// A small picture of the file: the image, the first page of a PDF, or a sheet with the kind of the file
class AttachmentPicture final : public QAbstractButton
{
public:
    AttachmentPicture(const QString& name, const QByteArray& data, QWidget* parent);
    bool hasPicture() const;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void make(const QByteArray& data);

    QString m_kind;
    QImage m_picture;
    bool m_page = false;
};

// One file: its picture, its name and size, and buttons at the right end
class AttachmentRow final : public QWidget
{
public:
    // "note" goes after the size
    AttachmentRow(const QString& name, const QByteArray& data, const QString& note, QWidget* parent);
    AttachmentPicture* picture() const;
    QPushButton* addButton(const QString& text, const QString& icon, const QString& objectName);

private:
    AttachmentPicture* m_picture;
    QHBoxLayout* m_layout;
};

// Shows an image, a PDF or a text inside of the app. Nothing is written to the disk for that.
class AttachmentDialog final : public QDialog
{
    Q_OBJECT

public:
    // "canSave" is false for a file that is not in the vault yet
    AttachmentDialog(const QString& name, const QByteArray& data, bool canSave, QWidget* parent);
    // Takes everything away that was shown, and closes
    void wipe();

signals:
    void saveRequested();
    void wiped();
};

#endif // KEEWARDEN_ATTACHMENTVIEW_H
