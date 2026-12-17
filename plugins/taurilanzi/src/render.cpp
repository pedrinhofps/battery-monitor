#include "solid.hpp"
#include "render.hpp"
#include "assets.hpp"
#include <QBuffer>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonArray>
#include <QPainter>
#include <cmath>

QStringList families() {
    static const auto list = QFontDatabase::families();
    return list;
}

namespace {
QString percent(QJsonValue value) { return value.isDouble() ? QString::number(value.toInt()) + "%" : "--%"; }
QString family(QString name) { return families().contains(name) ? name : QGuiApplication::font().family(); }
QColor color(QJsonValue value, const char *fallback) {
    auto s = value.toString();
    return s.size() == 7 && s.startsWith('#') && QColor::isValidColorName(s) ? QColor(s) : QColor(fallback);
}
void label(QPainter &p, QRect rect, QString text, QString font, int pixels, int weight, QString align,
           int dx) {
    QFont f(font);
    f.setWeight(QFont::Weight(weight));
    do {
        f.setPixelSize(pixels--);
        QFontMetrics m(f);
        if (m.horizontalAdvance(text) <= rect.width() && m.height() <= rect.height())
            break;
    } while (pixels >= 12);
    p.setFont(f);
    auto fm = p.fontMetrics();
    text = fm.elidedText(text, Qt::ElideRight, rect.width());
    const int spare = qMax(0, rect.width() - fm.horizontalAdvance(text));
    const int offset = align == "left" ? 0 : align == "right" ? spare : spare / 2;
    if (!dx && align != "left" && align != "right") {
        p.drawText(rect, Qt::AlignCenter | Qt::TextSingleLine, text);
        return;
    }
    rect.setLeft(rect.left() + qBound(0, offset + dx, spare));
    p.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
}
void icon(QPainter &p, QString kind, QColor accent) {
    p.save();
    p.setPen(QPen(accent, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (kind == "mouse") {
        p.drawRoundedRect(-18, -24, 36, 48, 17, 17);
        p.drawLine(0, -14, 0, -7);
    } else if (kind == "headset") {
        p.drawArc(-23, -22, 46, 48, 0, 180 * 16);
        for (int x : {-23, 13})
            p.drawRoundedRect(x, 0, 10, 20, 4, 4);
    } else if (kind == "keyboard") {
        p.drawRoundedRect(-29, -16, 58, 32, 5, 5);
        for (int x = -20; x <= 20; x += 10)
            for (int y : {-7, 0})
                p.drawPoint(x, y);
        p.drawLine(-10, 8, 10, 8);
    } else if (kind == "phone") {
        p.drawRoundedRect(-14, -24, 28, 48, 6, 6);
        p.drawLine(-3, 17, 3, 17);
    } else if (kind == "gamepad") {
        p.drawRoundedRect(-27, -16, 54, 32, 13, 13);
        p.drawLine(-18, 0, -6, 0);
        p.drawLine(-12, -6, -12, 6);
        p.drawPoint(10, 4);
        p.drawPoint(17, -4);
    } else if (kind == "speaker") {
        p.drawRoundedRect(-17, -24, 34, 48, 6, 6);
        p.drawEllipse(QPoint(0, 7), 10, 10);
        p.drawPoint(0, -13);
    } else {
        p.drawRoundedRect(-25, -13, 45, 26, 5, 5);
        p.drawLine(26, -4, 26, 4);
        p.drawLine(-13, 0, 8, 0);
    }
    p.restore();
}
int number(const QJsonObject &o, QString key, int fallback, int lo, int hi) {
    return qBound(lo, o[key].toInt(fallback), hi);
}
QColor paint(const QJsonObject &o, QString key, QColor base) {
    auto result = color(o[key], base.name().toLatin1().constData());
    result.setAlpha(number(o, key + "Alpha", base.alpha(), 0, 255));
    return result;
}
QColor battery(const QJsonObject &c, int level) {
    auto mode = c["battery"].toString();
    if (level < 0 || mode == "fixed" || mode.isEmpty())
        return paint(c, "accent", QColor("#89e5c2"));
    auto low = paint(c, "low", QColor("#ff737b")), high = paint(c, "high", QColor("#89e5c2"));
    if (mode == "gradient") {
        auto mix = [level](int a, int b) { return (a * (100 - level) + b * level + 50) / 100; };
        return QColor(mix(low.red(), high.red()), mix(low.green(), high.green()),
                      mix(low.blue(), high.blue()), mix(low.alpha(), high.alpha()));
    }
    int critical = number(c, "critical", 15, 0, 99), warning = number(c, "warning", 30, critical + 1, 100);
    return level <= critical ? low : level <= warning ? paint(c, "middle", QColor("#ffcf83")) : high;
}
void background(QPainter &p, const QJsonObject &o, QSize size) {
    const auto mode = o["bgMode"].toString(o["transparent"].toBool() ? "transparent" : "solid");
    if (mode == "transparent")
        return;
    p.save();
    p.setOpacity(number(o, "opacity", 100, 0, 100) / 100.);
    QRect bounds({}, size);
    auto base = paint(o, "background", QColor("#111c24"));
    auto img = mode == "image" ? asset(o["bgAsset"].toString()) : QImage{};
    if (mode == "gradient") {
        double radians = number(o, "angle", 45, 0, 360) * std::acos(-1.) / 180.;
        QPointF direction(std::cos(radians), std::sin(radians)),
            center(size.width() / 2., size.height() / 2.);
        auto span = direction * (std::abs(direction.x()) * center.x() + std::abs(direction.y()) * center.y());
        QLinearGradient gradient(center - span, center + span);
        gradient.setColorAt(0, base);
        gradient.setColorAt(1, paint(o, "end", QColor("#375666")));
        p.fillRect(bounds, gradient);
    } else if (!img.isNull()) {
        auto fit = o["fit"].toString();
        auto scaled = img.size().scaled(size, fit == "contain"   ? Qt::KeepAspectRatio
                                              : fit == "stretch" ? Qt::IgnoreAspectRatio
                                                                 : Qt::KeepAspectRatioByExpanding);
        auto at = [&](QString key, int delta) { return delta * number(o, key, 50, 0, 100) / 100; };
        p.drawImage(QRect(QPoint(at("bgX", size.width() - scaled.width()),
                                 at("bgY", size.height() - scaled.height())),
                          scaled),
                    img);
    } else
        p.fillRect(bounds, base);
    p.restore();
}
void drawIcon(QPainter &p, const QJsonObject &c, int w, int y, QColor accent) {
    auto kind = c["icon"].toString("auto");
    if (kind == "hidden")
        return;
    if (kind == "auto")
        kind = c["kind"].toString();
    auto img = kind == "custom" ? asset(c["iconAsset"].toString()) : QImage{};
    int size = number(c, "iconSize", 52, 8, qMin(188, w - 8));
    int half = (size + 1) / 2;
    int x = qBound(half + 1, w / 2 + number(c, "iconX", 0, -226, 226), w - half - 1);
    y = qBound(half + 1, y + number(c, "iconY", 0, -98, 98), 195 - half);
    auto tint = paint(c, "iconColor", accent);
    p.save();
    p.translate(x, y);
    p.setOpacity(number(c, "iconOpacity", 100, 0, 100) / 100.);
    if (c["iconCollection"] == "solid" && kind != "custom") {
        p.drawImage(-size / 2, -size / 2, solid::render(kind, tint, size));
    } else if (!img.isNull()) {
        if (c["tint"].toBool()) {
            QPainter mask(&img);
            mask.setCompositionMode(QPainter::CompositionMode_SourceIn);
            mask.fillRect(img.rect(), tint);
        }
        auto dest = img.size().scaled(size, size, Qt::KeepAspectRatio);
        p.drawImage(QRect(QPoint(-dest.width() / 2, -dest.height() / 2), dest), img);
    } else {
        double scale = size / 52.;
        if (kind != "mouse" && kind != "phone" && kind != "speaker" && kind != "headset")
            scale = qMin(scale, qMin(x, w - x) / 32.);
        p.scale(scale, scale);
        icon(p, kind, tint);
    }
    p.restore();
}
void typography(QPainter &p, const QJsonObject &c, QString key, QString text, int w, int y, int h, int pixels,
                QColor fg) {
    bool name = key == "label";
    int pad = name ? 8 : 7;
    int height = qBound(14, h, 192);
    int top = y + number(c, key + "Y", 0, -190, 190);
    // Clamp the visible line rather than the oversized default line box.
    int line = qMin(height, number(c, key + "Size", pixels, 10, 110) + 3);
    int margin = (height - line) / 2;
    top = qBound(1 - margin, top, 195 - height + margin);
    p.setPen(paint(c, key + "Color", fg));
    label(p, {pad, top, w - 2 * pad, height}, text, c[name ? "labelFont" : "font"].toString(),
          number(c, key + "Size", pixels, 10, 110), number(c, key + "Weight", name ? 500 : 700, 100, 900),
          c[key + "Align"].toString(), number(c, key + "X", 0, -226, 226));
}
void drawBar(QPainter &p, const QJsonObject &c, int w, QColor accent) {
    if (!c["bar"].toBool(true) || !c.value("level").isDouble())
        return;
    int width = number(c, "barWidth", qMin(w - 36, 194), 8, w - 6), height = number(c, "barHeight", 8, 2, 36);
    double x = qBound(2., (w - width) / 2. + number(c, "barX", 0, -226, 226), w - width - 2.);
    QRectF r(x, qBound(1, 166 + number(c, "barY", 0, -166, 28), 195 - height), width, height);
    p.setPen(Qt::NoPen);
    p.setBrush(paint(c, "track", QColor(255, 255, 255, 44)));
    p.drawRoundedRect(r, height / 2., height / 2.);
    p.setBrush(paint(c, "barColor", accent));
    r.setWidth(width * c["level"].toInt() / 100.);
    p.drawRoundedRect(r, height / 2., height / 2.);
}
// Allocate lower rows before the icon. Its requested size is never an input
// to the geometry of another layer. Offsets are relative to the legacy anchors.
QJsonObject fitted(QJsonObject c) {
    if (c["free"].toBool())
        return c;
    const bool group = !c["parts"].toArray().isEmpty();
    const bool name = !c["name"].toString().isEmpty();
    const bool level = c["percent"].toBool(true);
    const bool hasIcon = !group && c["icon"] != "hidden";
    const int iconFloor = hasIcon ? 14 : 2;
    int bottom = 194;
    if (!group && c["bar"].toBool(true)) {
        int height = number(c, "barHeight", 8, 2, 36);
        int top = qBound(iconFloor + (level ? 26 : 0) + (name ? 18 : 0), 166 + number(c, "barY", 0, -166, 28),
                         bottom - height);
        c["barY"] = top - 166;
        bottom = top - 3;
    }
    if (name) {
        int floor = group && level ? 148 : iconFloor + (level ? 22 : 0);
        int size = number(c, "labelSize", 21, 10, qMin(64, bottom - floor - 3));
        int anchor = group ? 165 : 143;
        int half = (size + 3) / 2;
        int center = qBound(floor + half, anchor + number(c, "labelY", 0, -190, 190), bottom - half);
        c["labelY"] = center - anchor;
        c["labelSize"] = size;
        bottom = center - half - 2;
    }
    if (group) {
        if (name)
            c["percentY"] = qMin(c["percentY"].toInt(), bottom - 147);
        return c;
    }
    if (level) {
        int size = number(c, "percentSize", 54, 10, qMin(100, bottom - iconFloor - 3));
        int half = (size + 3) / 2;
        int anchor = name ? 100 : 112;
        int center = qBound(iconFloor + half, anchor + number(c, "percentY", 0, -190, 190), bottom - half);
        c["percentSize"] = size;
        c["percentY"] = center - anchor;
        bottom = center - half - 2;
    }
    if (hasIcon) {
        int size = number(c, "iconSize", 52, 8, qMax(8, bottom - 2));
        int anchor = name ? 40 : 52;
        c["iconSize"] = size;
        c["iconY"] = qMin(number(c, "iconY", 0, -98, 98), bottom - (size + 1) / 2 - anchor);
    }
    return c;
}
} // namespace

QJsonObject scene(QJsonObject settings, const QJsonObject &devices, bool wide) {
    QJsonArray cards;
    auto items = settings.take("items").toArray();
    settings.remove("press");
    if (items.isEmpty())
        items.append(QJsonObject{});
    for (QJsonValue entry : items) {
        if (cards.size() >= (wide ? 3 : 1))
            break;
        auto c = entry.toObject();
        auto id = c.take("id").toString();
        const auto item = devices[id].toObject();
        auto mode = c.take("mode").toString(), custom = c.take("text").toString().left(80);
        c["name"] = mode == "hidden"   ? QString()
                    : mode == "custom" ? custom
                                       : item["name"].toString(id.isEmpty() ? "Selecionar" : "Indisponível");
        c["level"] = item["level"];
        c["kind"] = item["kind"];
        const bool showCharge = c.take("showCharge").toBool();
        c["charging"] = showCharge && item["charging"].toBool();
        c["font"] = family(entry["font"].toString());
        c["labelFont"] = family(entry["labelFont"].toString());
        QJsonArray parts;
        if (!item.contains("level") && !id.contains('/')) {
            for (QString part : {"left", "right", "case"}) {
                auto key = id + "/" + part;
                if (devices.contains(key))
                    parts.append(QJsonObject{{"tag", part == "left"    ? "E  "
                                                     : part == "right" ? "D  "
                                                                       : "C  "},
                                             {"level", devices[key]["level"]},
                                             {"charging", showCharge && devices[key]["charging"].toBool()}});
            }
        }
        if (c["iconCollection"] == "solid") {
            const auto choice = c.take("iconSolid").toString("auto");
            c["icon"] = choice == "auto" && !parts.isEmpty() ? QStringLiteral("earbuds") : choice;
        } else {
            c.remove("iconSolid");
        }
        c["parts"] = parts;
        cards.append(c);
    }
    settings["cards"] = cards;
    return settings;
}

QString render(const QJsonObject &scene, QSize size) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    background(p, scene, size);
    auto cards = scene["cards"].toArray();
    for (int i = 0; i < cards.size(); ++i) {
        const auto c = fitted(cards[i].toObject());
        const int x = i * size.width() / cards.size(), w = (i + 1) * size.width() / cards.size() - x;
        p.save();
        p.translate(x, 0);
        p.setClipRect(0, 0, w, 196);
        if (i && scene["dividers"].toBool(true))
            p.fillRect(0, 20, 1, 156, paint(scene, "divider", QColor(255, 255, 255, 42)));
        auto accent = battery(c, c["level"].toInt(-1));
        auto name = c["name"].toString();
        auto parts = c["parts"].toArray();
        bool visible = c["percent"].toBool(true);
        if (parts.isEmpty()) {
            drawIcon(p, c, w, name.isEmpty() ? 52 : 40, accent);
            if (visible) {
                auto text = percent(c["level"]);
                if (c["charging"].toBool())
                    text.prepend("⚡");
                int h = qMax(65, number(c, "percentSize", 54, 10, 110) * 6 / 5);
                typography(p, c, "percent", text, w, (name.isEmpty() ? 80 : 68) - (h - 65) / 2, h, 54,
                           c["levelColor"].toBool() ? accent : QColor(Qt::white));
            }
            drawBar(p, c, w, accent);
        } else {
            // An explicitly chosen group icon has its own fixed lane.
            // Resizing it leaves each independent reading in the same place.
            const auto choice = c["icon"].toString("auto");
            bool pictured = choice != "auto" && choice != "hidden";
            if (pictured) {
                auto spec = c;
                if (!c["free"].toBool() && visible) {
                    auto iconSize = number(c, "iconSize", 52, 8, 42);
                    spec["iconSize"] = iconSize;
                    spec["iconY"] = qMin(c["iconY"].toInt(), 22 - (iconSize + 1) / 2);
                }
                drawIcon(p, spec, w, 23, accent);
            }
            int top = pictured ? 48 : 9;
            int h = (147 - top) / parts.size();
            for (int j = 0; visible && j < parts.size(); ++j) {
                auto part = parts[j].toObject();
                auto level = part["level"];
                auto style = c;
                const bool bars = c["partBars"].toBool();
                int dy = qBound(pictured ? 0 : -8, c["percentY"].toInt(), 48);
                style["percentY"] = dy;
                auto partColor = battery(c, level.toInt(-1));
                QString line = part["tag"].toString() + percent(level);
                if (part["charging"].toBool())
                    line.prepend("⚡");
                typography(p, style, "percent", line, w, top + j * h, h - (bars ? 6 : 0), 36,
                           c["levelColor"].toBool() ? partColor : QColor(Qt::white));
                if (bars && level.isDouble()) {
                    style["level"] = level;
                    style["barHeight"] = 3;
                    style["barY"] = top + (j + 1) * h + dy - 171;
                    drawBar(p, style, w, partColor);
                }
            }
        }
        if (!name.isEmpty()) {
            int h = qMax(30, number(c, "labelSize", 21, 10, 80) * 6 / 5);
            typography(p, c, "label", name, w, (parts.isEmpty() ? 128 : 150) - (h - 30) / 2, h, 21, accent);
        }
        p.restore();
    }
    p.end();
    QByteArray bytes;
    QBuffer out(&bytes);
    out.open(QIODevice::WriteOnly);
    image.save(&out, "PNG");
    return "data:image/png;base64," + QString::fromLatin1(bytes.toBase64());
}
