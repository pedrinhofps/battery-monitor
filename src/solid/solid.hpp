#pragma once
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

namespace solid {
inline QString resolve(QString kind)
{
    if (kind == "gamepad") return "controller";
    static const QStringList names{"mouse", "headset", "keyboard", "earbuds", "controller",
                                   "microphone", "speaker", "battery"};
    return names.contains(kind) ? kind : QStringLiteral("battery");
}

// Only render the compiled, fixed collection. Holes remain transparent.
inline QImage render(const QString& kind, const QColor& color, int size)
{
    if (size < 1 || size > 512 || !color.isValid()) return {};
    QSvgRenderer svg(QStringLiteral(":/solid/") + resolve(kind) + ".svg");
    if (!svg.isValid()) return {};
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    svg.setAspectRatioMode(Qt::KeepAspectRatio);
    svg.render(&painter);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color);
    painter.end();
    return image;
}
}
