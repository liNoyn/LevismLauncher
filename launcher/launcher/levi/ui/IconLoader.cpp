// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#include "levi/ui/IconLoader.h"

#include <QBuffer>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QPixmapCache>
#include <QUrl>
#include <utility>

#include "Application.h"

namespace Levi {

namespace {

constexpr qint64 MaxPictureBytes = 8 * 1024 * 1024;

QPixmap decode(const QByteArray& data, int size)
{
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const auto natural = reader.size();
    const bool vector = reader.format().startsWith("svg");
    if (natural.isValid() && (vector || natural.width() > size || natural.height() > size)) {
        // A vector picture is drawn at this size; others are only made smaller
        reader.setScaledSize(natural.scaled(size, size, Qt::KeepAspectRatio));
    }
    const auto image = reader.read();
    if (image.isNull()) {
        return {};
    }
    if (image.width() == image.height()) {
        return QPixmap::fromImage(image);
    }
    const int side = std::max(image.width(), image.height());
    QPixmap square(side, side);
    square.fill(Qt::transparent);
    QPainter painter(&square);
    painter.drawImage((side - image.width()) / 2, (side - image.height()) / 2, image);
    return square;
}

}  // namespace

QString ownerPicture(const QString& packageId)
{
    auto id = packageId;
    if (id.startsWith("github.com/", Qt::CaseInsensitive)) {
        id.remove(0, 11);
    }
    const auto owner = id.section('/', 0, 0);
    return owner.isEmpty() ? QString() : QString("https://github.com/%1.png?size=96").arg(owner);
}

void loadPicture(QObject* context, const QString& url, const QString& fallback, int size, std::function<void(const QPixmap&)> show)
{
    const QUrl address(url);
    if (address.scheme() != "https" || address.host().isEmpty()) {
        if (!fallback.isEmpty()) {
            loadPicture(context, fallback, {}, size, std::move(show));
        }
        return;
    }
    const auto key = QString("levi:%1:%2").arg(size).arg(url);
    if (QPixmap cached; QPixmapCache::find(key, &cached)) {
        show(cached);
        return;
    }
    QNetworkRequest request(address);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(15000);
    auto* reply = APPLICATION->network()->get(request);
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > MaxPictureBytes) {
            reply->abort();
        }
    });
    QObject::connect(reply, &QNetworkReply::finished, context, [context, reply, key, fallback, size, show = std::move(show)] {
        const auto pixmap = reply->error() == QNetworkReply::NoError ? decode(reply->readAll(), size) : QPixmap();
        if (!pixmap.isNull()) {
            QPixmapCache::insert(key, pixmap);
            show(pixmap);
        } else if (!fallback.isEmpty()) {
            loadPicture(context, fallback, {}, size, show);
        }
    });
}

}  // namespace Levi
