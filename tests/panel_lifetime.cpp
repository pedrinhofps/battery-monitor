#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <memory>
#include <QElapsedTimer>
#include <QThread>

// Exercise the shipped delegates with no plasmashell, physical devices or user settings.
int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    bool warnings = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const auto&) { warnings = true; });
    const auto folder = QString::fromLocal8Bit(argv[1]) + "/contents/ui/";
    QQmlComponent panel(&engine, QUrl::fromLocalFile(folder + "Panel.qml"));
    QQmlComponent popup(&engine, QUrl::fromLocalFile(folder + "PopupView.qml"));
    if (!panel.isReady() || !popup.isReady()) {
        qCritical() << panel.errors() << popup.errors();
        return 1;
    }
    QVariantList cards;
    for (int n : {0, 5, 15, 100})
        cards.append(QVariantMap{{"Name", QString(80, 'A')}, {"Kind", "mouse"}, {"Level", n},
                                 {"Availability", "current"}, {"Charge", "charging"}});
    cards.append(QVariantMap{{"Name", "Pods · Right"}, {"Component", "right"}, {"Id", "bt:a/right"}, {"ParentId", "bt:a"}, {"GroupName","Pods"}, {"Level", 0},
                             {"Kind", "headset"}, {"Availability", "current"}, {"Charge", "charging"}});
    QQuickWindow window;
    window.resize(400, 440);
    window.show();
    const auto scenario = argc == 4 ? QString::fromLocal8Bit(argv[3]) : QString{};
    const bool headsets = scenario == "--headsets";
    const bool inputs = scenario == "--inputs";
    const bool personal = scenario == "--personal" || scenario == "--wired";
    const bool fromBridge = personal || inputs || headsets || scenario == "--generic";
    if (argc == 3 || fromBridge) {
        const QString output = QString::fromLocal8Bit(argv[2]);
        QVariantList mixed, selected;
        auto add = [&](QString id, QString name, QString kind, int level, QString part = {}) {
            QVariantMap card{{"Id",id},{"Name",name},{"Kind",kind},{"Level",level},
                             {"Transport", part.isEmpty() ? "wireless" : "bluetooth"},
                             {"Availability","current"},{"Charge",part == "right" ? "charging" : "not_charging"}};
            if (!part.isEmpty()) {
                card["ParentId"] = "bt:test";
                card["GroupName"] = "AirPods Pro 3";
                card["Component"] = part;
            }
            mixed.append(card);
        };
        add("mouse", "ATK Ghost Extreme+", "mouse", 85);
        add("bt:test/left", "Left", "headset", 85, "left");
        add("bt:test/right", "Right", "headset", 82, "right");
        add("bt:test/case", "Case", "headset", 64, "case");
        add("headset", "MCHOSE V9 Pro 2", "headset", 73);
        if (fromBridge) {
            QQmlComponent probe(&engine);
            probe.setData(R"(
                import QtQml
                import "../bridge"
                import "Devices.js" as Devices
                QtObject {
                    property var rows: Monitor.cards
                    property list<var> selection: Devices.selected(rows, {
                        manual: true, selectedIds: ["a", "b", "bt:fixture"]
                    })
                }
            )", QUrl::fromLocalFile(folder + "Capture.qml"));
            std::unique_ptr<QObject> model(probe.create());
            if (!model) return 7;
            const int expected = personal ? 2 : headsets ? 5 : 7;
            const auto first = personal ? "MCHOSE V9 Pro 2" : inputs ? "Logitech MX Keys" : headsets ? "HyperX Cloud II Wireless" : "Logitech MX Keys Mini";
            QElapsedTimer wait;
            wait.start();
            do {
                app.processEvents();
                mixed = model->property("rows").toList();
                if (mixed.size() == expected) break;
                QThread::msleep(5);
            } while (wait.elapsed() < 3500);
            if (mixed.size() != expected || mixed.first().toMap().value("Name") != first)
                return 8;
            if (inputs) {
                selected = model->property("selection").toList();
                if (selected.size() != 5 || selected.last().toMap().value("ParentId") != "bt:fixture")
                    return 9;
            }
        }
        QStringList modes{"direct", "vertical", "popup"};
        if (inputs || personal) modes << "compact";
        if (inputs) modes << "manual";
        for (const auto& mode : modes) {
            const bool expanded = mode == "popup", vertical = mode == "vertical";
            QVariantMap options{{"popupOnly",mode == "compact"},{"showBars",true},{"dense",false},
                                {"showIcons",true},{"showPercent",true}};
            QVariantMap props{{"cards",mode == "manual" ? selected : mixed},{"pt",true}};
            if (expanded) props.insert("emptyMessage","Offline");
            else props.insert(QVariantMap{{"config",options},{"vertical",vertical},{"status","ready"}});
            auto& component = expanded ? popup : panel;
            std::unique_ptr<QObject> object(component.createWithInitialProperties(props));
            auto* item = qobject_cast<QQuickItem*>(object.get());
            if (!item) return 5;
            item->setParentItem(window.contentItem());
            item->setSize(expanded ? QSizeF(390, personal ? 246 : fromBridge ? 450 : 308) : vertical ? QSizeF(46, 320) : QSizeF(420, 38));
            for (int n = 0; n < 4; ++n) app.processEvents();
            if (!expanded) {
                // Polish nested grids before measuring their implicit size offscreen.
                if (window.grabWindow().isNull()) return 3;
                app.processEvents();
                if (vertical) item->setHeight(item->implicitHeight());
                else item->setWidth(item->implicitWidth());
            }
            item->setPosition({12, 12});
            window.resize(item->size().toSize() + QSize(24, 24));
            for (int n = 0; n < 4; ++n) app.processEvents();
            if (!window.grabWindow().save(output + "/" + mode + ".png") || warnings) return 6;
        }
        return 0;
    }

    for (int i = 0; i < 100; ++i) {
        const bool expanded = i % 2;
        const bool vertical = i % 4 == 0;
        const bool empty = i % 7 == 0;
        const QVariantMap options{{"popupOnly", false}, {"showBars", true}, {"dense", false},
                                  {"showIcons", true}, {"showPercent", true}};
        auto props = expanded ? QVariantMap{{"pt", i % 3 == 0}, {"emptyMessage", "Offline"}}
                              : QVariantMap{{"config", options}, {"vertical", vertical},
                                            {"status", empty ? "offline" : "ready"}};
        props.insert("cards", empty ? QVariantList{} : cards);
        auto& component = expanded ? popup : panel;
        std::unique_ptr<QObject> object(component.createWithInitialProperties(props));
        auto* item = qobject_cast<QQuickItem*>(object.get());
        if (!item) return 2;
        item->setParentItem(window.contentItem());
        item->setSize(expanded ? QSizeF(400, 440) : vertical ? QSizeF(40, 440) : QSizeF(400, 32));
        app.processEvents();
        if (window.grabWindow().isNull()) return 3;
        object.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (!window.contentItem()->childItems().isEmpty() || warnings) return 4;
    }
}
