#include "assets.hpp"
#include <QBuffer>
#include <QCache>
#include <QCryptographicHash>
#include <QDir>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
QString directory() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           "/io.github.pedrinhofps.batterymonitor/images";
}
QString digest(const QByteArray &bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
QImage decode(QByteArray bytes) {
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "png");
    reader.setAutoDetectImageFormat(false);
    auto size = reader.size();
    if (size.isEmpty() || size.width() > 512 || size.height() > 512)
        return {};
    return reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
} // namespace

QString storeAsset(const QString &png) {
    if (png.size() > 1400000)
        return {};
    auto image = decode(QByteArray::fromBase64(png.toLatin1(), QByteArray::AbortOnBase64DecodingErrors));
    if (image.isNull() || !QDir().mkpath(directory()))
        return {};
    QByteArray bytes;
    QBuffer out(&bytes);
    out.open(QIODevice::WriteOnly);
    if (!image.save(&out, "PNG"))
        return {};
    auto id = digest(bytes);
    QSaveFile file(directory() + "/" + id + ".png");
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return {};
    return id;
}

QImage asset(const QString &id) {
    static QCache<QString, QImage> cache(4096);
    static const QRegularExpression valid("\\A[0-9a-f]{64}\\z");
    if (!valid.match(id).hasMatch())
        return {};
    if (auto *image = cache.object(id))
        return *image;
    QFile file(directory() + "/" + id + ".png");
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1200000)
        return {};
    auto bytes = file.readAll();
    if (digest(bytes) != id)
        return {};
    auto image = decode(bytes);
    if (!image.isNull())
        cache.insert(id, new QImage(image), 1 + image.sizeInBytes() / 1024);
    return image;
}
