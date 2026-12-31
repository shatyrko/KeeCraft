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

#include "AttachmentView.h"

#include "FittingLabel.h"
#include "ModernTheme.h"
#include "core/VaultSession.h"
#include "gui/Icons.h"

#include <QApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStringDecoder>
#include <QWheelEvent>
#include <QtConcurrent/QtConcurrentRun>

#ifdef KPXC_PDF
#include <QPdfDocument>
#include <QPdfPageRenderer>
#include <QSet>
#include <QtMath>
#endif

namespace
{
    constexpr qsizetype MostShown = 32 * 1024 * 1024;
    constexpr qsizetype MostText = 256 * 1024;
    constexpr int MostKept = 60;
    const QSize PictureSize(72, 54);

    QHash<QByteArray, QImage>& keptPictures()
    {
        static QHash<QByteArray, QImage> pictures;
        return pictures;
    }

    // Goes up with each lock, so that a picture that was still being made is not kept after it
    int s_round = 0;

    QBuffer* opened(QBuffer& buffer)
    {
        buffer.open(QIODevice::ReadOnly);
        return &buffer;
    }

    bool isPdf(const QByteArray& data)
    {
        return data.startsWith("%PDF-");
    }

    QString textOf(const QByteArray& data)
    {
        if (data.isEmpty() || data.size() > MostText || data.contains('\0')) {
            return {};
        }
        QStringDecoder decoder(QStringDecoder::Utf8);
        const QString text = decoder.decode(data);
        return decoder.hasError() ? QString() : text;
    }

    // Not larger than needed: a photo of 40 megapixels is read small right away
    QImage readImage(QByteArray data, int shortSide)
    {
        QBuffer buffer(&data);
        QImageReader reader(opened(buffer));
        reader.setAutoTransform(true);
        const auto size = reader.size();
        if (shortSide > 0 && size.isValid() && std::min(size.width(), size.height()) > shortSide) {
            reader.setScaledSize(size.scaled(shortSide, shortSide, Qt::KeepAspectRatioByExpanding));
        }
        return reader.read();
    }

    QImage readPage(QByteArray data, int width)
    {
#ifdef KPXC_PDF
        QBuffer buffer(&data);
        QPdfDocument document;
        document.load(opened(buffer));
        if (document.status() != QPdfDocument::Status::Ready || document.pageCount() < 1) {
            return {};
        }
        const auto size = document.pagePointSize(0);
        if (size.width() <= 0 || size.height() <= 0) {
            return {};
        }
        const int height = std::min(4 * width, qRound(width * size.height() / size.width()));
        const auto drawn = document.render(0, QSize(width, height));
        if (drawn.isNull()) {
            return {};
        }
        QImage page(drawn.size(), QImage::Format_RGB32);
        page.fill(Qt::white);
        QPainter(&page).drawImage(0, 0, drawn);
        return page;
#else
        Q_UNUSED(data)
        Q_UNUSED(width)
        return {};
#endif
    }

    // The image fits into the window. A click shows it in full size, and back.
    class ImageArea final : public QScrollArea
    {
    public:
        ImageArea(const QImage& image, QWidget* parent)
            : QScrollArea(parent)
            , m_image(QPixmap::fromImage(image))
            , m_label(new QLabel)
        {
            setObjectName(QStringLiteral("attachmentPreviewImage"));
            setFrameShape(QFrame::NoFrame);
            setAlignment(Qt::AlignCenter);
            m_label->setTextFormat(Qt::PlainText);
            m_label->setScaledContents(true);
            m_label->setPixmap(m_image);
            setWidget(m_label);
            // Beside the image the dialog itself is seen
            m_label->setAutoFillBackground(false);
            viewport()->setAutoFillBackground(false);
            viewport()->setCursor(Qt::PointingHandCursor);
        }

        void wipe()
        {
            m_image = {};
            m_label->clear();
        }

    protected:
        void resizeEvent(QResizeEvent* event) override
        {
            QScrollArea::resizeEvent(event);
            show(m_zoom, {});
        }

        void mouseReleaseEvent(QMouseEvent* event) override
        {
            show(m_zoom > 0 ? 0 : 1, event->position().toPoint());
        }

        void wheelEvent(QWheelEvent* event) override
        {
            if (event->modifiers() & Qt::ControlModifier) {
                const auto now = m_zoom > 0 ? m_zoom : fitting();
                show(std::clamp(now * std::pow(1.0015, event->angleDelta().y()), 0.05, 8.0),
                     event->position().toPoint());
                event->accept();
                return;
            }
            QScrollArea::wheelEvent(event);
        }

    private:
        qreal fitting() const
        {
            const auto image = m_image.size();
            const auto room = maximumViewportSize();
            return image.isEmpty()
                       ? 1
                       : std::min({1.0, qreal(room.width()) / image.width(), qreal(room.height()) / image.height()});
        }

        // Zoom 0 is as large as fits. What is at "at" stays there.
        void show(qreal zoom, const QPoint& at)
        {
            if (m_image.isNull()) {
                return;
            }
            const auto place = m_label->mapFrom(viewport(), at);
            const QPointF part(qreal(place.x()) / std::max(1, m_label->width()),
                               qreal(place.y()) / std::max(1, m_label->height()));
            m_zoom = zoom;
            m_label->resize((QSizeF(m_image.size()) * (zoom > 0 ? zoom : fitting())).toSize().expandedTo({1, 1}));
            horizontalScrollBar()->setValue(qRound(part.x() * m_label->width()) - at.x());
            verticalScrollBar()->setValue(qRound(part.y() * m_label->height()) - at.y());
        }

        QPixmap m_image;
        QLabel* m_label;
        qreal m_zoom = 0;
    };

#ifdef KPXC_PDF
    // All pages below each other, as wide as the window. They are painted on whole pixels of the screen, which the view
    // that comes with Qt does not do, and nothing is painted between them.
    class PdfArea final : public QAbstractScrollArea
    {
    public:
        PdfArea(const QByteArray& data, QWidget* parent)
            : QAbstractScrollArea(parent)
            , m_data(data)
            , m_buffer(&m_data)
        {
            setObjectName(QStringLiteral("attachmentPreviewPdf"));
            setFrameShape(QFrame::NoFrame);
            viewport()->setAutoFillBackground(false);
            verticalScrollBar()->setSingleStep(20);
            horizontalScrollBar()->setSingleStep(20);
            m_document.load(opened(m_buffer));
            m_renderer.setRenderMode(QPdfPageRenderer::RenderMode::MultiThreaded);
            m_renderer.setDocument(&m_document);
            connect(
                &m_renderer, &QPdfPageRenderer::pageRendered, this, [this](int page, QSize size, const QImage& image) {
                    m_asked.remove(page);
                    if (!image.isNull() && m_document.status() == QPdfDocument::Status::Ready) {
                        QImage paper(size, QImage::Format_RGB32);
                        paper.fill(Qt::white);
                        QPainter(&paper).drawImage(0, 0, image);
                        m_drawn.insert(page, paper);
                    }
                    viewport()->update();
                });
        }

        int pages() const
        {
            return m_document.status() == QPdfDocument::Status::Ready ? m_document.pageCount() : 0;
        }

        // The pages that are ready to be seen
        int drawnPages() const
        {
            return int(m_drawn.size());
        }

        void wipe()
        {
            m_drawn.clear();
            m_document.close();
            m_buffer.close();
            VaultSession::scrubSecret(m_data);
            viewport()->update();
        }

    protected:
        void resizeEvent(QResizeEvent*) override
        {
            arrange();
        }

        void scrollContentsBy(int, int) override
        {
            viewport()->update();
        }

        void wheelEvent(QWheelEvent* event) override
        {
            if (!(event->modifiers() & Qt::ControlModifier) || m_places.isEmpty()) {
                QAbstractScrollArea::wheelEvent(event);
                return;
            }
            // What is under the pointer stays there
            const auto at = event->position();
            const auto before = m_zoom;
            m_zoom = std::clamp(m_zoom * std::pow(1.0015, event->angleDelta().y()), 0.25, 6.0);
            const auto grown = m_zoom / before;
            const QPointF place((horizontalScrollBar()->value() + at.x()) * grown - at.x(),
                                (verticalScrollBar()->value() + at.y()) * grown - at.y());
            arrange();
            horizontalScrollBar()->setValue(qRound(place.x()));
            verticalScrollBar()->setValue(qRound(place.y()));
            event->accept();
        }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(viewport());
            const auto device = painter.deviceTransform();
            const auto back = device.inverted();
            const QRectF seen(viewport()->rect());
            const QPointF scrolled(horizontalScrollBar()->value(), verticalScrollBar()->value());
            QSet<int> wanted;
            for (int page = 0; page < m_places.size(); ++page) {
                const auto place = m_places.at(page).translated(-scrolled);
                // One window more in both directions, so that it is there when somebody scrolls
                if (!place.intersects(seen.adjusted(0, -seen.height(), 0, seen.height()))) {
                    continue;
                }
                wanted.insert(page);
                const auto on = device.mapRect(place);
                const QRect whole(qRound(on.left()), qRound(on.top()), qRound(on.width()), qRound(on.height()));
                const auto target = back.mapRect(QRectF(whole));
                const auto drawn = m_drawn.constFind(page);
                if (place.intersects(seen)) {
                    if (drawn == m_drawn.cend()) {
                        painter.fillRect(target, Qt::white);
                    } else {
                        painter.setRenderHint(QPainter::SmoothPixmapTransform, drawn->size() != whole.size());
                        painter.drawImage(target, *drawn);
                    }
                }
                // Much larger than the screen it only takes memory
                const auto size = whole.width() > MostWide
                                      ? whole.size().scaled(MostWide, whole.height(), Qt::KeepAspectRatio)
                                      : whole.size();
                if ((drawn == m_drawn.cend() || drawn->size() != size) && !m_asked.contains(page)) {
                    m_asked.insert(page);
                    m_renderer.requestPage(page, size);
                }
            }
            m_drawn.removeIf([&](const auto& it) { return !wanted.contains(it.key()); });
        }

    private:
        static constexpr int MostWide = 5000;
        static constexpr int Gap = 10;

        void arrange()
        {
            m_places.clear();
            const qreal room = viewport()->width();
            qreal widest = 1;
            for (int page = 0; page < pages(); ++page) {
                widest = std::max(widest, m_document.pagePointSize(page).width());
            }
            const auto scale = room * m_zoom / widest;
            qreal top = 0;
            for (int page = 0; page < pages(); ++page) {
                const auto size = m_document.pagePointSize(page) * scale;
                const auto left = (std::max(room, room * m_zoom) - size.width()) / 2;
                m_places.append(QRectF(QPointF(left, top), size));
                top += size.height() + Gap;
            }
            const auto height = viewport()->height();
            verticalScrollBar()->setRange(0, std::max(0, qCeil(top - Gap) - height));
            verticalScrollBar()->setPageStep(height);
            horizontalScrollBar()->setRange(0, std::max(0, qRound(room * m_zoom - room)));
            horizontalScrollBar()->setPageStep(viewport()->width());
            viewport()->update();
        }

        QByteArray m_data;
        QBuffer m_buffer;
        QPdfDocument m_document;
        QPdfPageRenderer m_renderer;
        QList<QRectF> m_places;
        QHash<int, QImage> m_drawn;
        QSet<int> m_asked;
        qreal m_zoom = 1;
    };
#endif
} // namespace

namespace Attachments
{
    Kind kindOf(const QByteArray& data)
    {
        if (data.isEmpty() || data.size() > MostShown) {
            return Kind::Other;
        }
        if (isPdf(data)) {
#ifdef KPXC_PDF
            return Kind::Pdf;
#else
            return Kind::Other;
#endif
        }
        auto copy = data;
        QBuffer buffer(&copy);
        if (QImageReader(opened(buffer)).canRead()) {
            return Kind::Image;
        }
        return textOf(data).isEmpty() ? Kind::Other : Kind::Text;
    }

    QString describe(const QString& name, const QByteArray& data)
    {
        const auto ending = QFileInfo(name).suffix().left(8).toUpper();
        QStringList parts;
        QSize size;
        const auto kind = kindOf(data);
        if (kind == Kind::Image) {
            auto copy = data;
            QBuffer buffer(&copy);
            QImageReader reader(opened(buffer));
            parts.append(QObject::tr("%1 image").arg(QString::fromLatin1(reader.format()).toUpper()));
            size = reader.size();
            if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
                size.transpose();
            }
        } else if (isPdf(data)) {
            parts.append(QObject::tr("PDF document"));
        } else if (kind == Kind::Text) {
            parts.append(QObject::tr("Text"));
        } else {
            parts.append(ending.isEmpty() ? QObject::tr("File") : QObject::tr("%1 file").arg(ending));
        }
        parts.append(QLocale::system().formattedDataSize(data.size()));
        if (size.isValid()) {
            parts.append(QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
        }
        return parts.join(QStringLiteral(", "));
    }

    void forgetPictures()
    {
        keptPictures().clear();
        ++s_round;
    }
} // namespace Attachments

AttachmentPicture::AttachmentPicture(const QString& name, const QByteArray& data, QWidget* parent)
    : QAbstractButton(parent)
    , m_kind(QFileInfo(name).suffix().left(5).toUpper())
{
    setFixedSize(PictureSize);
    setFocusPolicy(Qt::NoFocus); // The button for the same is beside it
    const auto kind = Attachments::kindOf(data);
    if (kind == Attachments::Kind::Other) {
        setEnabled(false);
    } else {
        setCursor(Qt::PointingHandCursor);
        setToolTip(tr("Open"));
        setAccessibleName(tr("Open %1").arg(name));
    }
    m_page = kind == Attachments::Kind::Pdf;
    // A text stays hidden here, it can be a recovery code or a key
    if (kind == Attachments::Kind::Image || m_page) {
        make(data);
    }
}

bool AttachmentPicture::hasPicture() const
{
    return !m_picture.isNull();
}

QSize AttachmentPicture::sizeHint() const
{
    return PictureSize;
}

void AttachmentPicture::make(const QByteArray& data)
{
    const int side = qCeil(PictureSize.width() * devicePixelRatioF());
    const auto name = QCryptographicHash::hash(data, QCryptographicHash::Sha256) + QByteArray::number(side);
    m_picture = keptPictures().value(name);
    if (!m_picture.isNull()) {
        return;
    }
    auto* watcher = new QFutureWatcher<QImage>(this);
    connect(watcher, &QFutureWatcher<QImage>::finished, this, [this, watcher, name, round = s_round] {
        watcher->deleteLater();
        if (round != s_round) {
            return;
        }
        m_picture = watcher->result();
        if (!m_picture.isNull()) {
            if (keptPictures().size() >= MostKept) {
                keptPictures().clear();
            }
            keptPictures().insert(name, m_picture);
        }
        update();
    });
    watcher->setFuture(
        QtConcurrent::run([data, side, page = m_page] { return page ? readPage(data, side) : readImage(data, side); }));
}

void AttachmentPicture::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const auto c = ModernTheme::colors(QApplication::palette());
    const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath frame;
    frame.addRoundedRect(area, 7, 7);
    painter.fillPath(frame, c.pillBg);
    if (!m_picture.isNull()) {
        painter.save();
        painter.setClipPath(frame);
        // Filled, from the middle. Of a page the upper part, where its title is.
        const auto part = QSizeF(size()).scaled(m_picture.size(), Qt::KeepAspectRatio);
        const QPointF from((m_picture.width() - part.width()) / 2,
                           m_page ? 0 : (m_picture.height() - part.height()) / 2);
        painter.drawImage(QRectF(rect()), m_picture, QRectF(from, part));
        painter.restore();
    } else {
        // A sheet of paper with a folded corner
        const QRectF sheet(area.center().x() - 14, area.center().y() - 18, 28, 36);
        const qreal fold = 8;
        QPainterPath paper;
        paper.moveTo(sheet.topLeft());
        paper.lineTo(sheet.right() - fold, sheet.top());
        paper.lineTo(sheet.right(), sheet.top() + fold);
        paper.lineTo(sheet.bottomRight());
        paper.lineTo(sheet.bottomLeft());
        paper.closeSubpath();
        paper.moveTo(sheet.right() - fold, sheet.top());
        paper.lineTo(sheet.right() - fold, sheet.top() + fold);
        paper.lineTo(sheet.right(), sheet.top() + fold);
        painter.setPen(QPen(c.infoText, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(paper);
        auto small = font();
        small.setPixelSize(m_kind.size() > 3 ? 8 : 10);
        small.setBold(true);
        painter.setFont(small);
        painter.drawText(sheet.adjusted(-2, 10, 2, 0), Qt::AlignCenter, m_kind);
    }
    painter.setBrush(isEnabled() && underMouse() ? QColor(255, 255, 255, 30) : QColor(Qt::transparent));
    painter.setPen(isEnabled() && underMouse() ? c.accent : c.cardBorder);
    painter.drawPath(frame);
}

AttachmentRow::AttachmentRow(const QString& name, const QByteArray& data, const QString& note, QWidget* parent)
    : QWidget(parent)
    , m_picture(new AttachmentPicture(name, data, this))
    , m_layout(new QHBoxLayout(this))
{
    setObjectName(QStringLiteral("attachmentRow"));
    m_layout->setContentsMargins(0, 6, 0, 6);
    m_layout->setSpacing(6);
    m_layout->addWidget(m_picture);
    m_layout->addSpacing(6);
    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addStretch(1);
    auto* title = new FittingLabel(name, this);
    title->setObjectName(QStringLiteral("attachmentName"));
    title->setProperty("role", QStringLiteral("fieldValue"));
    texts->addWidget(title);
    auto details = Attachments::describe(name, data);
    if (!note.isEmpty()) {
        details += QStringLiteral(", ") + note;
    }
    auto* facts = new FittingLabel(details, this);
    facts->setObjectName(QStringLiteral("attachmentFacts"));
    facts->setProperty("role", QStringLiteral("infoText"));
    texts->addWidget(facts);
    texts->addStretch(1);
    m_layout->addLayout(texts, 1);
}

AttachmentPicture* AttachmentRow::picture() const
{
    return m_picture;
}

QPushButton* AttachmentRow::addButton(const QString& text, const QString& icon, const QString& objectName)
{
    auto* button = new QPushButton(this);
    button->setObjectName(objectName);
    button->setProperty("role", QStringLiteral("iconAction"));
    button->setFixedSize(30, 30);
    button->setIconSize(QSize(17, 17));
    button->setIcon(icons()->icon(icon));
    button->setFocusPolicy(Qt::TabFocus);
    button->setToolTip(ModernTheme::plainToolTip(text));
    button->setAccessibleName(text);
    m_layout->addWidget(button, 0, Qt::AlignVCenter);
    return button;
}

AttachmentDialog::AttachmentDialog(const QString& name, const QByteArray& data, bool canSave, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("attachmentPreviewDialog"));
    setWindowTitle(name);
    const auto room = parent ? parent->window()->size() : QSize(1000, 800);
    const auto kind = Attachments::kindOf(data);
    resize(std::clamp(room.width() * 8 / 10, 420, kind == Attachments::Kind::Text ? 720 : 1000),
           std::clamp(room.height() * 85 / 100, 320, 860));
    setStyleSheet(ModernTheme::buildStylesheet(ModernTheme::colors(QApplication::palette())));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 16);
    layout->setSpacing(12);
    if (kind == Attachments::Kind::Image) {
        auto* area = new ImageArea(readImage(data, 0), this);
        connect(this, &AttachmentDialog::wiped, area, [area] { area->wipe(); });
        layout->addWidget(area, 1);
#ifdef KPXC_PDF
    } else if (kind == Attachments::Kind::Pdf) {
        auto* area = new PdfArea(data, this);
        connect(this, &AttachmentDialog::wiped, area, [area] { area->wipe(); });
        if (area->pages() < 1) {
            area->hide();
            auto* problem = new QLabel(tr("This PDF cannot be shown. It may be damaged or have a password."), this);
            problem->setTextFormat(Qt::PlainText);
            problem->setProperty("role", QStringLiteral("infoText"));
            problem->setAlignment(Qt::AlignCenter);
            problem->setWordWrap(true);
            layout->addWidget(problem, 1);
        } else {
            layout->addWidget(area, 1);
        }
#endif
    } else {
        auto* area = new QPlainTextEdit(this);
        area->setObjectName(QStringLiteral("attachmentPreviewText"));
        area->setReadOnly(true);
        area->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        auto text = textOf(data);
        area->setPlainText(text);
        VaultSession::scrubSecret(text);
        connect(this, &AttachmentDialog::wiped, area, [area] { area->clear(); });
        layout->addWidget(area, 1);
    }

    auto* line = new QHBoxLayout;
    auto* facts = new FittingLabel(Attachments::describe(name, data), this);
    facts->setProperty("role", QStringLiteral("infoText"));
    line->addWidget(facts, 1);
    auto* save = new QPushButton(tr("Save…"), this);
    save->setObjectName(QStringLiteral("attachmentPreviewSaveButton"));
    save->setProperty("role", QStringLiteral("subtleAction"));
    save->setVisible(canSave);
    line->addWidget(save);
    auto* close = new QPushButton(tr("Close"), this);
    close->setObjectName(QStringLiteral("attachmentPreviewCloseButton"));
    close->setProperty("role", QStringLiteral("primaryAction"));
    close->setDefault(true);
    line->addWidget(close);
    layout->addLayout(line);
    connect(save, &QPushButton::clicked, this, &AttachmentDialog::saveRequested);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
}

void AttachmentDialog::wipe()
{
    emit wiped();
    reject();
}
