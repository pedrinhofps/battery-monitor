#include "notifications.hpp"
#include "../component_name.hpp"
#include "settings.hpp"
#include <QDBusConnection>
#include <QDBusMessage>

namespace
{
void notify(const QString& name, const QString& event, bool urgent)
{
    auto message =
        QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                       "org.freedesktop.Notifications", "Notify");
    message.setAutoStartService(false);
    message << QStringLiteral("Battery Monitor") << uint(0) << QStringLiteral("battery") << event
            << name.toHtmlEscaped() << QStringList{}
            << QVariantMap{{"urgency", QVariant::fromValue(uchar(urgent ? 2 : 1))}} << -1;
    QDBusConnection::sessionBus().send(message);
}
} // namespace

void Notifications::observe(const QVariantMap& devices, const QSet<QString>& absent, const Settings& settings)
{
    const bool pt = settings.general()["language"] == "pt_BR";
    // A missing child or a shadowed scalar must establish a new threshold baseline.
    states_.removeIf([&](auto it) {
        const auto& id = it.key();
        return id.startsWith("bt:") && id.contains('/') &&
               devices.value(id).toMap().value("Availability") != "current";
    });
    for (const auto& value : devices) {
        const auto parent = value.toMap().value("ParentId").toString();
        if (!parent.isEmpty() && !devices.contains(parent)) states_.remove(parent);
    }
    // An offline receiver, stale sample or lost system source breaks the
    // threshold history. Keep explicit connection transitions independent.
    for (auto it = states_.begin(); it != states_.end(); ++it) {
        if (!it->resetAfterGap) continue;
        const auto row = devices.value(it.key()).toMap();
        if (row.value("Availability") != "current" || row.value("Fault") != "none") {
            it->low = -1;
            it->full.reset();
        }
    }
    auto ids = absent;
    for (auto it = devices.begin(); it != devices.end(); ++it)
        ids.insert(it.key());
    for (const auto& id : ids) {
        auto d = devices.value(id).toMap();
        const bool away = absent.contains(id) || (d["Connection"] == "absent" && d["Fault"] == "none");
        const auto percent = d.value("Percent");
        if (!away &&
            (d["Availability"] != "current" || d["Connection"] != "responding" || d["Fault"] != "none" ||
             percent.typeId() != QMetaType::Int || percent.toInt() < 0 || percent.toInt() > 100))
            continue;
        auto p = settings.device(id);
        if (!p.contains("id")) continue;
        auto& state = states_[id];
        if (d["Kind"] == "headset" && d["Transport"] == "wireless" && d["Experimental"].toBool())
            state.resetAfterGap = true;
        if ((d["Kind"] == "mouse" || d["Kind"] == "keyboard") &&
            d["Experimental"].toBool() && id != "usb:373b:12cc:0503:01") {
            state.resetAfterGap = true;
            const auto transport = d["Transport"].toString();
            if (state.inputTransport != transport) {
                state.low = -1;
                state.full.reset();
                state.inputTransport = transport;
            }
        }
        auto name = p["name"].toString();
        if (name.isEmpty()) name = componentName(id, p["original"].toString(), pt);
        QStringList events;
        const bool transition = state.connected.has_value() && *state.connected == away;
        state.connected = !away;
        if (away) {
            if (transition && p["disconnected"].toBool())
                notify(name, pt ? "Desconectado" : "Disconnected", false);
            continue;
        }
        if (transition && p["connected"].toBool()) events << (pt ? "Conectado" : "Connected");
        const int n = percent.toInt(), low = p["low"].toInt(), critical = p["critical"].toInt();
        bool urgent = false;
        if (state.low != low || state.critical != critical) {
            // Baseline on first valid reading or changed bands, without retroactive alerts.
            state.low = low;
            state.critical = critical;
            state.lowArmed = n > low;
            state.criticalArmed = n > critical;
        } else {
            if (n >= qMin(100, low + 3) && n > low) state.lowArmed = true;
            if (n >= qMin(100, critical + 3)) state.criticalArmed = true;
            if (n <= critical && state.criticalArmed && p["notifyCritical"].toBool()) {
                events << (pt ? "Bateria crítica" : "Critical battery");
                urgent = true;
            } else if (n <= low && state.lowArmed && p["notifyLow"].toBool())
                events << (pt ? "Bateria baixa" : "Low battery");
            if (n <= low) state.lowArmed = false;
            if (n <= critical) state.criticalArmed = false;
        }
        const auto charge = d["Charge"].toString();
        if (charge == "full" || charge == "charging" || charge == "not_charging") {
            if (charge == "full" && state.full == false && p["full"].toBool())
                events << (pt ? "Carga completa" : "Fully charged");
            state.full = charge == "full";
        }
        if (!events.isEmpty()) notify(name, events.join(" · ") + QString(" · %1%").arg(n), urgent);
    }
}
