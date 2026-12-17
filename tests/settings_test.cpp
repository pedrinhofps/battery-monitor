#include "desktop/icons.hpp"
#include "service/settings.hpp"
#include <QFile>
#include <QElapsedTimer>
#include <QThread>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <sys/stat.h>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            qCritical() << #test << __LINE__;                                                                \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    // A v1 preferences file can already have a child with no parent entry.
    Settings legacy(true);
    QVariantMap oldChild{{"Availability", "current"}, {"Percent", 42}, {"Name", "Pods · Left"}};
    CHECK(legacy.discover({{"bt:old/left", oldChild}}));
    CHECK(legacy.update(legacy.json(), "bt:old/left", R"({"low":18,"name":"L","color":"#123456"})") == "ok");
    const auto savedChild = legacy.device("bt:old/left");
    oldChild["ParentId"] = "bt:old";
    oldChild["Component"] = "left";
    CHECK(legacy.discover({{"bt:old/left", oldChild}}));
    CHECK(legacy.device("bt:old/left") == savedChild && legacy.device("bt:old")["original"] == "Pods");
    CHECK(!legacy.discover({{"bt:old/left", oldChild}}));
    Settings synthetic(true);
    QVariantMap cachedCase{{"Name", "Pods · Case"}, {"ParentId", "bt:test"}, {"Component", "case"},
                       {"Availability", "stale"}, {"LastPercent", 0}, {"LastValidMs", 1234}};
    CHECK(synthetic.discover({{"bt:test/case", cachedCase}}));
    CHECK(!synthetic.json().contains("LastPercent") && !synthetic.json().contains("LastValidMs"));
    CHECK(synthetic.device("bt:test")["kind"] == "earbuds");
    CHECK(synthetic.update(synthetic.json(), "bt:test", R"({"name":"Travel"})") == "ok");
    CHECK(synthetic.update(synthetic.json(), "bt:test/case", R"({"mode":"fixed","color":"#ab1234"})") == "ok");
    CHECK(synthetic.discover({{"mouse", QVariantMap{{"Availability","current"},{"Percent",50}}}}));
    CHECK(synthetic.update(synthetic.json(), "bt:test", R"({"move":1})") == "ok");
    CHECK(QJsonDocument::fromJson(synthetic.json().toUtf8()).object()["devices"].toArray()
              .last().toObject()["id"] == "bt:test");
    CHECK(synthetic.device("bt:test/case")["color"] == "#ab1234");
    CHECK(synthetic.device("bt:test")["name"] == "Travel");
    cachedCase.remove("ParentId");
    CHECK(!synthetic.discover({{"unrelated", cachedCase}}));
    Settings prefs;
    CHECK(prefs.general()["autostart"].toBool());
    QVariantMap sample{{"Name", "Twin"}, {"Percent", 0}, {"Availability", "current"}, {"Kind", "mouse"}};
    CHECK(prefs.discover({{"a", sample}, {"b", sample}, {"c", QVariantMap{}}}));
    CHECK(!prefs.discover({{"a", sample}}));
    CHECK(!prefs.json().contains("Percent"));
    const QString atk = "usb:373b:12cc:0503:01";
    CHECK(prefs.discover({{atk, sample}}));
    CHECK(!prefs.device(atk).contains("keepLast"));
    CHECK(prefs.update(prefs.json(), "a", R"({"keepLast":true})") == "invalid");
    CHECK(prefs.update(prefs.json(), atk, R"({"keepLast":1})") == "invalid");
    CHECK(prefs.update(prefs.json(), atk, R"({"keepLast":true})") == "ok");
    CHECK(Settings().device(atk)["keepLast"].toBool());
    CHECK(prefs.update(prefs.json(), atk, R"({"reset":true})") == "ok");
    CHECK(!prefs.device(atk).contains("keepLast"));
    auto stale = prefs.json();
    CHECK(prefs.update(stale, "a", R"({"name":"Desk","low":20,"critical":0})") == "ok");
    CHECK(prefs.update(stale, "a", R"({"name":"Other"})") == "conflict");
    for (auto patch :
         {R"({"low":0})", R"({"critical":20})", R"({"low":101})", R"({"low":1.5})", R"({"id":"b"})",
          R"({"icon":"../bad.png"})", R"({"color":"#fff"})", R"({"full":"yes"})"})
        CHECK(prefs.update(prefs.json(), "a", patch) == "invalid");
    CHECK(prefs.update(prefs.json(), "b", R"({"move":-1})") == "ok");
    Settings restart;
    CHECK(restart.device("a")["name"] == "Desk");
    CHECK(restart.device("b")["name"] == "");
    CHECK(QJsonDocument::fromJson(restart.json().toUtf8())
              .object()["devices"]
              .toArray()
              .first()
              .toObject()["id"] == "b");
    CHECK(restart.update(restart.json(), "a", R"({"reset":true})") == "ok");
    CHECK(restart.device("a")["low"] == 15 && restart.device("a")["name"] == "");
    CHECK(prefs.update(prefs.json(), "", R"({"theme":"dark"})") == "storage");
    QFile file(dir.filePath("battery-monitor/settings.json"));
    auto write = [&](QByteArray data) {
        if (!file.open(QIODevice::WriteOnly)) return false;
        auto n = file.write(data);
        file.close();
        return n == data.size();
    };
    CHECK(write("{invalid"));
    CHECK(Settings().json() == prefs.json());
    CHECK(write(R"({"version":2})"));
    Settings future;
    CHECK(future.update(future.json(), "", R"({"theme":"dark"})") == "storage");
    Icons icons;
    IconStyles reader;
    const auto previous = legacy.json();
    const QVariantMap style{{"collection", "solid"}, {"icon", "microphone"}, {"size", 85}, {"opacity", 70}};
    CHECK(icons.setStyle("fixture", style));
    QElapsedTimer timer;
    timer.start();
    while (reader.styles() != icons.styles() && timer.elapsed() < 1500) {
        app.processEvents();
        QThread::msleep(5);
    }
    CHECK(reader.styles().value("fixture").toMap() == style);
    CHECK(Icons().styles() == reader.styles());
    CHECK(icons.setStyle("fixture", {}) && Icons().styles().isEmpty());
    CHECK(legacy.json() == previous);
    for (int size : {16, 24, 32, 52, 64}) {
        for (auto name : {"mouse", "headset", "keyboard", "earbuds", "controller", "microphone", "speaker", "battery"}) {
            const auto mask = solid::render(name, QColor(20, 100, 200, 180), size);
            CHECK(mask.size() == QSize(size, size) && !mask.pixelColor(0, 0).alpha());
            int peak = 0;
            for (int x = 0; x < size; ++x)
                for (int y = 0; y < size; ++y) {
                    const auto pixel = mask.pixelColor(x, y);
                    peak = qMax(peak, pixel.alpha());
                    if (pixel.alpha() > 150) CHECK(qAbs(pixel.blue() - 200) < 2);
                }
            CHECK(peak > 120 && peak <= 180);
        }
    }
    CHECK(!solid::render("battery", Qt::red, 64).pixelColor(30, 31).alpha());
    file.setFileName(dir.filePath("source.svg"));
    auto url = QUrl::fromLocalFile(file.fileName());
    CHECK(write(
        R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"/></svg>)"));
    auto svg = icons.importFile(url);
    CHECK(!svg.isEmpty());
    for (auto source :
         {"junk", "<svg width='24' height='24'/>", "<svg><script/></svg>", "<svg><image href='file:///etc/passwd'/></svg>",
          "<!DOCTYPE svg><svg/>", "<svg onload='x'/>", "<svg><use href='https://example.com'/></svg>"}) {
        CHECK(write(source));
        CHECK(icons.importFile(url).isEmpty());
    }
    CHECK(write(QByteArray(1048577, 'a')));
    CHECK(icons.importFile(url).isEmpty());
    CHECK(QImage(2049, 2, QImage::Format_RGB32).save(file.fileName(), "PNG"));
    CHECK(icons.importFile(url).isEmpty());
    QImage image(50, 50, QImage::Format_RGB32);
    image.fill(Qt::red);
    CHECK(image.save(file.fileName(), "PNG"));
    auto png = icons.importFile(url);
    CHECK(file.remove());
    CHECK(QImage(icons.source(png).toLocalFile()).pixelColor(2, 2) == Qt::red);
    CHECK(QImage(icons.source(svg).toLocalFile()).size() == QSize(256, 256));
    file.setFileName(icons.source(png).toLocalFile());
    CHECK(write("<svg><script/></svg>"));
    CHECK(icons.source(png).isEmpty());
    CHECK(file.remove());
    CHECK(icons.source(png).isEmpty());

    const auto cached = file.fileName();
    const auto outside = dir.filePath("unrelated");
    file.setFileName(outside);
    CHECK(write("untouched"));
    auto unchanged = [&] {
        QFile check(outside);
        return check.open(QIODevice::ReadOnly) && check.readAll() == "untouched";
    };
    const auto config = dir.filePath("battery-monitor/settings.json");
    CHECK(QFile::remove(config) && QFile::link(outside, config));
    Settings linked;
    CHECK(unchanged());
    CHECK(linked.update(linked.json(), "", R"({"theme":"dark"})") == "storage");
    CHECK(QFile::remove(config));
    CHECK(::mkfifo(QFile::encodeName(config).constData(), 0600) == 0);
    Settings special;
    CHECK(special.update(special.json(), "", R"({"theme":"dark"})") == "storage");
    CHECK(QFile::remove(config));
    CHECK(QFile::link(outside, cached));
    file.setFileName(dir.filePath("source.png"));
    CHECK(image.save(file.fileName(), "PNG"));
    CHECK(icons.importFile(QUrl::fromLocalFile(file.fileName())).isEmpty());
    CHECK(unchanged());
    const auto sourceLink = dir.filePath("linked.png");
    CHECK(QFile::link(file.fileName(), sourceLink));
    CHECK(icons.importFile(QUrl::fromLocalFile(sourceLink)).isEmpty());
    CHECK(QFile::remove(cached));
    CHECK(icons.importFile(QUrl::fromLocalFile(file.fileName())) == png);
    CHECK(!(QFile::permissions(cached) & (QFile::ReadGroup | QFile::ReadOther)));
}
