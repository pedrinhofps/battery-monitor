#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QElapsedTimer>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QThread>
#include <memory>

#define CHECK(x) do { if (!(x)) { qCritical() << "failed at" << __LINE__ << #x; return 1; } } while (false)

static bool until(auto predicate)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!predicate() && elapsed.elapsed() < 3500) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return predicate();
}

int main(int argc, char** argv)
{
    QTemporaryDir home;
    CHECK(home.isValid());
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    QCoreApplication app(argc, argv);
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import "../bridge"
        import "Devices.js" as Devices
        QtObject {
            property bool manual: false
            property var selectedIds: ["2","1"]
            property var customOrder: ["2","1"]
            property string status: Monitor.status
            property int known: Monitor.known.length
            property var rows: Devices.selected(Monitor.cards, this)
            property var groups: Devices.groups(rows)
            property int groupCount: groups.length
            property var choices: Devices.choices(Monitor.known, customOrder)
            property string tooltip: Devices.tooltip(rows, true)
            property string names: groups.map(g => g.Name).join("|")
            property string levels: groups.map(g => (g.Parts || []).map(p => p.Level).join(",")).join("|")
            property bool noMean: groups.every(g => !g.Parts || g.Level === undefined)
            property string toggled: choices.length && choices[0].children.length ?
                Devices.toggle([choices[0].id], choices[0], choices[0].id + "/case", false).sort().join(",") : ""
            property string parts: groups.map(g => (g.Parts || []).map(p => p.Component).join(",")).join("|")
            property int count: rows.length
            property string badge: rows.length ? Devices.initial(rows[0], Monitor.language.startsWith("pt")) : ""
            property string label: rows.length ? Devices.percent(rows[0]) : ""
            property string first: rows.length ? rows[0].Name : ""
            property string state: rows.length ? Devices.detail(rows[0], true) : ""
            property bool presentation: {
                const d = {Name: "Renamed", Experimental: true, Level: 82, Availability: "current"}
                for (const pt of [true, false]) {
                    d.Name = "Renamed"
                    for (const id of ["usb:373b:12cc:0503:01", "usb:3837:6011:03"]) {
                        d.Id = id
                        for (const link of ["wireless", "usb"]) {
                            d.Transport = link
                            const label = link === "usb" ? "USB" : pt ? "Sem fio 2,4 GHz" : "2.4 GHz wireless"
                            for (const state of ["charging", "not_charging", "full", "unknown"]) {
                                d.Charge = state
                                if (Devices.displayCharge(d) !== null || d.Charge !== state ||
                                    Devices.detail(d, pt) !== label ||
                                    Devices.tooltip([d], pt) !== "Renamed  82% · " + label) return false
                            }
                        }
                    }
                    for (const id of ["usb:373b:1115:112", "usb:3837:6011:03:other", "bt:fixture/right"]) {
                        d.Id = id
                        d.Name = "ATK Ghost Extreme+"
                        d.Charge = "charging"
                        if (Devices.displayCharge(d) !== "charging" ||
                            Devices.detail(d, pt) !== (pt ? "USB · Carregando" : "USB · Charging")) return false
                    }
                }
                return true
            }
            property bool fallback: Monitor.source("../external.svg").toString() === ""
        }
    )", QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1]) + "/contents/ui/Probe.qml"));
    if (component.isError()) qCritical() << component.errors();
    CHECK(component.isReady());
    std::unique_ptr<QObject> first(component.create());
    CHECK(first && first->property("fallback").toBool());
    CHECK(first->property("presentation").toBool());
    CHECK(until([&]{ return first->property("status") == "offline"; }));
    QProcess demo;
    demo.start(argv[2], {"parts", "--panel"});
    CHECK(demo.waitForStarted());
    CHECK(until([&]{ return first->property("count") == 3; }));
    CHECK(first->property("known") == 4 && first->property("label") == "89%");
    CHECK(first->property("state").toString().contains("desatualizada"));
    CHECK(first->property("groupCount") == 1 && first->property("parts") == "left,right,case");
    CHECK(first->property("noMean").toBool());
    CHECK(first->property("tooltip").toString().contains("Estojo  89%"));
    CHECK(first->property("tooltip").toString().count("AirPods Pro 3") == 1);
    CHECK(first->property("toggled") == "bt:fixture/left,bt:fixture/right");
    first->setProperty("selectedIds", QVariantList{"bt:fixture"});
    first->setProperty("manual", true);
    CHECK(first->property("count") == 3);
    first->setProperty("selectedIds", QVariantList{"bt:fixture/right"});
    first->setProperty("manual", true);
    CHECK(first->property("count") == 1 && first->property("label") == "0%");
    CHECK(first->property("state").toString().contains("Carregando"));
    {
        QDBusInterface monitor("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1",
                               "org.batterymonitor.Monitor1");
        for (const auto& lang : {QStringLiteral("en"), QStringLiteral("pt_BR")}) {
            QDBusReply<QString> result = monitor.call("UpdateSettings", monitor.property("SettingsJson"),
                QString(""), QString(R"({"language":"%1"})").arg(lang));
            CHECK(result.isValid() && result.value() == "ok");
            CHECK(until([&]{ return first->property("first").toString().endsWith(
                lang == "en" ? "Right" : "Direito"); }));
            CHECK(first->property("badge") == (lang == "en" ? "R" : "D"));
        }
    }
    first->setProperty("manual", false);
    first->setProperty("selectedIds", QVariantList{"2", "1"});
    demo.terminate();
    CHECK(demo.waitForFinished());
    CHECK(until([&]{ return first->property("status") == "offline"; }));
    for (const auto& scenario : {"pairs", "singleBud", "pairs"}) {
        demo.start(argv[2], {scenario, "--panel"});
        CHECK(demo.waitForStarted());
        const bool single = QString(scenario) == "singleBud";
        CHECK(until([&]{ return first->property("groupCount") == (single ? 1 : 2); }));
        CHECK(first->property("noMean").toBool());
        if (single) {
            CHECK(first->property("parts") == "right" && first->property("levels") == "82");
        } else {
            CHECK(first->property("parts") == "left,right,case|left,right");
            CHECK(first->property("levels") == "85,82,64|35,32");
            CHECK(first->property("names") == "AirPods Pro 3 · 1|AirPods Pro 3 · 2");
            first->setProperty("selectedIds", QVariantList{"bt:second"});
            first->setProperty("manual", true);
            CHECK(first->property("levels") == "35,32");
            QDBusInterface monitor("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1",
                                   "org.batterymonitor.Monitor1");
            QDBusReply<QString> result = monitor.call("UpdateSettings", monitor.property("SettingsJson"),
                QString("bt:second"), QString(R"({"name":"Travel"})"));
            CHECK(result.isValid() && result.value() == "ok");
            CHECK(until([&]{ return first->property("names") == "Travel"; }));
            first->setProperty("manual", false);
            first->setProperty("selectedIds", QVariantList{"2", "1"});
        }
        demo.terminate();
        CHECK(demo.waitForFinished());
        CHECK(until([&]{ return first->property("status") == "offline"; }));
    }
    demo.start(argv[2], {"twins", "--panel"});
    CHECK(demo.waitForStarted());
    CHECK(until([&]{ return first->property("count") == 2; }));
    CHECK(first->property("first") == "ATK A9 Plus" && first->property("label") == "0%");
    demo.terminate();
    CHECK(demo.waitForFinished());
    CHECK(until([&]{ return first->property("status") == "offline"; }));
    demo.start(argv[2], {"usb", "--panel"});
    CHECK(demo.waitForStarted());
    CHECK(until([&]{ return first->property("state").toString().contains("USB"); }));
    CHECK(first->property("count") == 4 && first->property("label") == "13%");
    demo.terminate();
    CHECK(demo.waitForFinished());
    CHECK(until([&]{ return first->property("status") == "offline"; }));
    for (int round = 0; round < 2; ++round) {
        demo.start(argv[2], {round ? "sleep" : "expiry", "--panel"});
        CHECK(demo.waitForStarted());
        CHECK(until([&]{ return first->property("count") == 4; }));
        CHECK(first->property("label") == "13%");
        CHECK(first->property("state").toString().contains("Última leitura desatualizada"));
        CHECK(first->property("state").toString().contains(round ? "suspensão" : "Sem resposta"));
        std::unique_ptr<QObject> second(component.create());
        CHECK(second && second->property("count") == 4);
        second->setProperty("manual", true);
        CHECK(second->property("count") == 2 && first->property("count") == 4);
        second->setProperty("customOrder", QVariantList{});
        CHECK(second->property("label") == "84%");
        second->setProperty("selectedIds", QVariantList{});
        CHECK(second->property("count") == 0);
        second.reset();
        QDBusInterface monitor("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1",
                               "org.batterymonitor.Monitor1");
        CHECK(monitor.isValid());
        QDBusReply<QString> result = monitor.call("UpdateSettings", monitor.property("SettingsJson"),
            QString("2"), QString(R"({"name":"Desk","mode":"fixed","color":"#336699"})"));
        CHECK(result.isValid() && result.value() == "ok");
        CHECK(until([&]{ return first->property("first") == "Desk"; }));
        if (!round) {
            CHECK(until([&]{ return first->property("count") == 3; }));
            CHECK(first->property("known") == 4 && first->property("label") == "84%");
        }
        demo.terminate();
        CHECK(demo.waitForFinished());
        CHECK(until([&]{ return first->property("status") == "offline" && first->property("count") == 0; }));
    }
}
