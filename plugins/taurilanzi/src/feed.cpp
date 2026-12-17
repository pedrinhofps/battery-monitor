#include "feed.hpp"
#include <QJsonArray>
#include <QtDBus>
#include <chrono>

namespace {
constexpr auto service = "org.batterymonitor.Service1";
constexpr auto path = "/org/batterymonitor/Monitor1";
constexpr auto props = "org.freedesktop.DBus.Properties";
constexpr auto api = "org.batterymonitor.Monitor1";
QVariantMap unpack(const QVariant &v) {
    return v.userType() == qMetaTypeId<QDBusArgument>() ? qdbus_cast<QVariantMap>(v.value<QDBusArgument>())
                                                        : v.toMap();
}
} // namespace

Feed::Feed() : owner(service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange) {
    expiry.setSingleShot(true);
    expiry.setTimerType(Qt::PreciseTimer);
    connect(&expiry, &QTimer::timeout, this, &Feed::project);
    connect(&owner, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](QString, QString, QString next) {
        ++generation;
        ready = false;
        raw.clear();
        names = {};
        project();
        if (!next.isEmpty())
            read();
    });
    QDBusConnection::sessionBus().connect(service, path, props, "PropertiesChanged", this,
                                          SLOT(changed(QString, QVariantMap, QStringList)));
    read();
}

void Feed::read() {
    auto call = QDBusMessage::createMethodCall(service, path, props, "GetAll");
    call.setAutoStartService(false);
    call << QString(api);
    auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, version = ++generation] {
        QDBusPendingReply<QVariantMap> result = *pending;
        pending->deleteLater();
        if (version != generation)
            return;
        ready = !result.isError();
        raw.clear();
        names = {};
        apply(ready ? result.value() : QVariantMap{});
    });
}

void Feed::changed(QString interface, QVariantMap values, QStringList invalid) {
    if (interface != api)
        return;
    if (!ready || !invalid.isEmpty()) {
        read();
        return;
    }
    if (values.contains("Devices") || values.contains("SettingsJson"))
        apply(values);
}

void Feed::apply(const QVariantMap &values) {
    if (values.contains("Devices"))
        raw = unpack(values["Devices"]);
    if (values.contains("SettingsJson")) {
        names = {};
        auto list =
            QJsonDocument::fromJson(values["SettingsJson"].toString().toUtf8()).object()["devices"].toArray();
        for (QJsonValue row : list) {
            auto name = row["name"].toString().trimmed();
            names[row["id"].toString()] = QJsonObject{{"custom", name}, {"original", row["original"]}};
        }
    }
    project();
}

void Feed::project() {
    using namespace std::chrono;
    const auto now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    int delay = 60001;
    expiry.stop();
    devices = {};
    for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
        const auto pref = it.value().toObject();
        const auto custom = pref["custom"].toString();
        devices[it.key()] = QJsonObject{{"name", custom.isEmpty() ? pref["original"].toString() : custom}};
    }
    for (auto it = raw.cbegin(); it != raw.cend(); ++it) {
        const auto d = unpack(it.value());
        const auto id = it.key(), part = d["Component"].toString(), parent = d["ParentId"].toString();
        if (id.contains('/') || d.contains("Component") || d.contains("ParentId")) {
            if (parent.isEmpty() || parent.contains('/') || id != parent + "/" + part ||
                !QStringList{"left", "right", "case"}.contains(part))
                continue;
            if (!devices.contains(parent))
                devices[parent] = QJsonObject{{"name", d["Name"].toString().section(" · ", 0, 0)}};
        }
        const auto custom = names.value(id).toObject().value("custom").toString();
        QJsonObject item{{"name", custom.isEmpty() ? d["Name"].toString() : custom},
                         {"kind", d["Kind"].toString()}};
        const auto state = d["Availability"].toString();
        const bool stale = state == "stale";
        const auto level = d[stale ? "LastPercent" : "Percent"];
        bool valid = (stale || state == "current") && d["Connection"].toString() != "absent" &&
                     level.typeId() == QMetaType::Int && level.toInt() >= 0 && level.toInt() <= 100;
        if (stale && valid) {
            const auto stamp = d["LastValidMs"];
            valid =
                stamp.typeId() == QMetaType::LongLong && stamp.toLongLong() >= 0 && stamp.toLongLong() <= now;
            if (valid && !(d["Retained"].typeId() == QMetaType::Bool && d["Retained"].toBool())) {
                auto remaining = 60000 - (now - stamp.toLongLong());
                valid = remaining > 0;
                if (valid)
                    delay = qMin(delay, int(remaining));
            }
        }
        if (valid)
            item["level"] = level.toInt();
        if (valid && !stale && id != "usb:373b:12cc:0503:01" && id != "usb:3837:6011:03" &&
            d["Charge"].toString() == "charging")
            item["charging"] = true;
        devices[id] = item;
    }
    if (delay <= 60000)
        expiry.start(delay);
    emit updated();
}
