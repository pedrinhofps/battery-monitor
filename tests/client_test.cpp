#include "client.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QProcess>
#include <QThread>
#include <functional>
#include <iostream>

static bool waitFor(std::function<bool()> predicate, int timeout = 1500)
{
    QElapsedTimer clock;
    clock.start();
    while (!predicate() && clock.elapsed() < timeout) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return predicate();
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    Client client(false);
    if (client.status() != "loading") return 1;
    if (!waitFor([&] { return client.status() == "offline"; })) return 2;
    QProcess service;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("DBUS_SYSTEM_BUS_ADDRESS", env.value("DBUS_SESSION_BUS_ADDRESS"));
    service.setProcessEnvironment(env);
    for (int i = 0; i < 2; ++i) {
        service.start(argv[1], {});
        if (!service.waitForStarted()) return 3;
        if (!waitFor([&] { return client.status() == "ready" && client.cards().size() == 1; })) return 4;
        auto first = [&] { return client.cards().value(0).toMap(); };
        if (first().value("Level").toInt() != 0 || first().value("Availability") != "current") return 5;
        Client late(false);
        if (!waitFor([&] { return late.cards() == client.cards(); })) return 6;
        int replacements = 0;
        QObject::connect(&late, &Client::cardsChanged, &late, [&] { ++replacements; });
        client.edit(client.revision(), "", {{"tray", true}});
        if (!waitFor([&] { return late.general().value("tray").toBool() &&
                                  late.revision() == client.revision(); }) || replacements != 0) return 16;
        const auto revision = late.revision();
        bool conflict = false;
        QObject::connect(&late, &Client::failed, &late, [&](QString reason) { conflict = reason == "conflict"; });
        const auto name = QString("Desk %1").arg(i);
        client.edit(revision, "fixture", {{"name", name}});
        if (!waitFor([&] { return first().value("Name") == name && late.cards() == client.cards(); })) return 14;
        late.edit(revision, "fixture", {{"name", "obsolete"}});
        if (!waitFor([&] { return conflict; }) || first().value("Id") != "fixture") return 15;
        if (!waitFor([&] { return first().value("Availability") == "stale"; })) return 7;
        if (first().contains("Percent") || !first().contains("LastPercent") || !first().contains("LastValidMs")) return 8;
        if (!waitFor([&] { return client.cards().isEmpty() && client.reason() == "error"; })) return 9;
        if (!waitFor([&] { return first().value("Percent").toInt() == 72; })) return 10;
        if (client.cards().size() != 1 || first().value("Transport") != "usb" ||
            first().value("Id") != "fixture" || first().value("Name") != name) return 17;
        if (!waitFor([&] { return client.cards().isEmpty() && client.reason() == "absent"; })) return 11;
        service.terminate();
        if (!service.waitForFinished(1500) || service.exitCode() != 0) return 12;
        if (!waitFor([&] { return client.status() == "offline" && client.cards().isEmpty(); })) return 13;
    }
    env.insert("BATTERY_FIXTURE_TWINS", "1");
    service.setProcessEnvironment(env);
    service.start(argv[1], {});
    if (!service.waitForStarted() || !waitFor([&] { return client.cards().size() == 2; })) return 18;
    const auto a = client.cards().at(0).toMap(), b = client.cards().at(1).toMap();
    if (a["Id"] == b["Id"] || a["Name"] != b["Name"] || a["Level"] == b["Level"]) return 19;
    service.terminate();
    if (!service.waitForFinished(1500) || service.exitCode() != 0) return 20;
}
