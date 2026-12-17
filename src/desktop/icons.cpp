#include "icons.hpp"
#include "icon_path.hpp"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QImageReader>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QXmlStreamReader>
#include <algorithm>

namespace
{
// Allow only static, local vector primitives. No CSS, links, fonts, entities or embedded documents.
bool simpleSvg(const QByteArray& data)
{
    const QStringList tags{"svg",  "g",        "path",    "circle", "ellipse", "rect",
                           "line", "polyline", "polygon", "title",  "desc"};
    const auto attrs =
        QString(
            "width height viewBox version x y rx ry cx cy r x1 x2 y1 y2 d points transform "
            "fill fill-rule fill-opacity stroke stroke-width stroke-opacity stroke-linecap stroke-linejoin "
            "stroke-miterlimit opacity id preserveAspectRatio")
            .split(' ');
    QXmlStreamReader xml(data);
    int depth = 0, count = 0;
    while (!xml.atEnd()) {
        auto token = xml.readNext();
        if (token == QXmlStreamReader::DTD || token == QXmlStreamReader::ProcessingInstruction ||
            token == QXmlStreamReader::EntityReference)
            return false;
        if (xml.isEndElement()) --depth;
        if (!xml.isStartElement()) continue;
        const auto name = xml.qualifiedName().toString();
        if (++depth > 32 || ++count > 2048 || (depth == 1) != (name == "svg") || !tags.contains(name))
            return false;
        for (const auto& attr : xml.attributes())
            if (!attrs.contains(attr.qualifiedName().toString()) ||
                attr.value().contains(u"url", Qt::CaseInsensitive))
                return false;
    }
    return count && !xml.hasError();
}
} // namespace

QUrl Icons::source(const QString& name) const
{
    return importedIcon(name);
}

QString Icons::importFile(const QUrl& url) const
{
    constexpr int limit = 1024 * 1024;
    QFile f(url.toLocalFile());
    if (!url.isLocalFile() || !url.host().isEmpty() || QFileInfo(f).isSymLink() || !QFileInfo(f).isFile() || !f.open(QIODevice::ReadOnly))
        return {};
    auto bytes = f.read(limit + 1);
    if (bytes.isEmpty() || bytes.size() > limit) return {};
    QImage image(256, 256, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    auto fits = [](QSize size) { return !size.isEmpty() && size.width() <= 2048 && size.height() <= 2048; };
    if (bytes.startsWith("\x89PNG\r\n\x1a\n")) {
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "png");
        reader.setAutoDetectImageFormat(false);
        if (!fits(reader.size())) return {};
        auto png = reader.read();
        if (png.isNull()) return {};
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        auto size = png.size().scaled(image.size(), Qt::KeepAspectRatio);
        painter.drawImage(
            QRect((256 - size.width()) / 2, (256 - size.height()) / 2, size.width(), size.height()), png);
    } else {
        if (!simpleSvg(bytes)) return {};
        QSvgRenderer svg(bytes);
        if (!svg.isValid() || svg.animated() || !fits(svg.defaultSize())) return {};
        svg.setAspectRatioMode(Qt::KeepAspectRatio);
        svg.render(&painter);
    }
    painter.end();
    bool visible = false;
    for (int y = 0; y < image.height() && !visible; ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        visible = std::any_of(row, row + image.width(), [](QRgb pixel) { return qAlpha(pixel) > 0; });
    }
    if (!visible) return {};
    QBuffer output;
    output.open(QIODevice::WriteOnly);
    if (!image.save(&output, "PNG")) return {};
    auto name =
        QString::fromLatin1(QCryptographicHash::hash(output.data(), QCryptographicHash::Sha256).toHex()) +
        ".png";
    const auto path = iconDirectory() + name;
    if (!local_files::regularOrMissing(path, 2) || !QDir().mkpath(iconDirectory()) ||
        !local_files::save(path, output.data(), 2)) return {};
    return name;
}
