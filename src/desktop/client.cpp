#include "../launcher.hpp"
#include "../component_name.hpp"
#include <QDBusConnection>
#include <QDBusMessage>
#include "client.hpp"
#include <QDBusArgument>
#include <QDBusPendingReply>
#include <chrono>
#include <QMetaMethod>
#include <QCoreApplication>
#include <QProcess>
#include <QLocale>
#include <QJsonDocument>

namespace {
const QString path = "/org/batterymonitor/Monitor1";
const QString api = "org.batterymonitor.Monitor1";
const QString props = "org.freedesktop.DBus.Properties";
QVariantMap unpack(const QVariant& value)
{
    return value.canConvert<QVariantMap>() ? value.toMap() : qdbus_cast<QVariantMap>(value);
}
}

Client::Client(bool demo, QString languageOverride)
    : languageOverride_(languageOverride),
      service_(demo ? "org.batterymonitor.Demo1" : "org.batterymonitor.Service1"), demo_(demo)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect({}, "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local",
                "Disconnected", this, SLOT(disconnected()));
    watcher_.setConnection(bus);
    watcher_.addWatchedService(service_);
    connect(&watcher_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
        reset(owner.isEmpty() ? "offline" : "loading");
        if (!owner.isEmpty()) read();
    });
    bus.connect(service_, path, props, "PropertiesChanged", this,
                SLOT(properties(QString,QVariantMap,QStringList)));
    age_.setSingleShot(true);
    age_.setTimerType(Qt::PreciseTimer);
    connect(&age_, &QTimer::timeout, this, [this] {
        emit tick();
        scheduleExpiry();
    });
    read();
}

void Client::disconnected()
{
    reset("offline");
}

void Client::reset(QString state)
{
    ++generation_;
    status_ = state;
    autostart_ = false;
    devices_.clear();
    preferences({});
    rebuild();
}

void Client::read()
{
    auto call = QDBusMessage::createMethodCall(service_, path, props, "GetAll");
    call.setAutoStartService(false);
    call << api;
    auto* pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, version = ++generation_] {
        QDBusPendingReply<QVariantMap> reply = *pending;
        pending->deleteLater();
        if (version != generation_) return;
        if (reply.isError()) { reset("offline"); return; }
        status_ = "ready";
        autostart_ = reply.value().value("AutostartActive").toBool();
        devices_ = unpack(reply.value().value("Devices"));
        preferences(reply.value().value("SettingsJson").toString());
        rebuild();
    });
}

void Client::properties(const QString& interface, const QVariantMap& changed, const QStringList& invalid)
{
    if (interface != api) return;
    if (!invalid.isEmpty() || status_ != "ready") { read(); return; }
    if (changed.contains("AutostartActive")) autostart_ = changed.value("AutostartActive").toBool();
    if (changed.contains("SettingsJson")) preferences(changed.value("SettingsJson").toString());
    if (changed.contains("Devices")) devices_ = unpack(changed.value("Devices"));
    rebuild();
}

QString Client::language() const
{
    if (!languageOverride_.isEmpty()) return languageOverride_;
    return general().value("language", QLocale::system().name()).toString();
}

QVariantList Client::known() const
{
    auto list = settings_.value("devices").toList();
    QSet<QString> parents;
    for (const auto& item : list) {
        const auto parent = componentParent(item.toMap().value("id").toString());
        if (!parent.isEmpty()) parents.insert(parent);
    }
    if (parents.isEmpty()) return list;
    // Equal display names never establish identity. Number only colliding labels,
    // in stable ID order, including known sets currently offline.
    QMap<QString, QStringList> labels;
    for (const auto& item : list) {
        const auto pref = item.toMap();
        const auto id = pref.value("id").toString();
        if (parents.contains(id) && pref.value("name").toString().isEmpty())
            labels[pref.value("original").toString()].append(id);
    }
    QMap<QString, QString> suffix;
    for (auto& ids : labels) {
        if (ids.size() < 2) continue;
        ids.sort();
        for (int i = 0; i < ids.size(); ++i) suffix[ids[i]] = QString(" · %1").arg(i + 1);
    }
    const bool pt = language().startsWith("pt");
    for (auto& item : list) {
        auto pref = item.toMap();
        const auto id = pref.value("id").toString();
        const auto parent = componentParent(id);
        if (!parent.isEmpty()) {
            pref["parent"] = parent;
            if (suffix.contains(parent)) {
                const auto original = pref.value("original").toString();
                pref["original"] = QString(original).insert(componentSetName(original).size(), suffix[parent]);
            }
            pref["original"] = componentName(id, pref.value("original").toString(), pt);
        } else if (parents.contains(id)) {
            pref["group"] = true;
            if (suffix.contains(id)) {
                pref["suffix"] = suffix[id];
                pref["original"] = pref.value("original").toString() + suffix[id];
            }
            pref["kind"] = "earbuds";
        }
        item = pref;
    }
    return list;
}

void Client::preferences(QString json)
{
    if (revision_ == json) return;
    revision_ = json;
    settings_ = QJsonDocument::fromJson(json.toUtf8()).toVariant().toMap();
    emit preferencesChanged();
}

void Client::edit(QString expected, QString id, QVariantMap patch)
{
    if (id.isEmpty() && patch.contains("language") && !languageOverride_.isEmpty()) {
        languageOverride_.clear();
        emit preferencesChanged();
    }
    auto call = QDBusMessage::createMethodCall(service_, path, api, "UpdateSettings");
    call << expected << id << QString::fromUtf8(QJsonDocument::fromVariant(patch).toJson(QJsonDocument::Compact));
    auto* pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this,pending] {
        QDBusPendingReply<QString> reply = *pending;
        pending->deleteLater();
        if (reply.isError() || reply.value() != "ok") {
            emit failed(reply.isError() ? "storage" : reply.value());
            read();
        }
    });
}

qlonglong Client::nowMs() const
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void Client::rebuild()
{
    const auto now = nowMs();
    const auto previous = std::move(cards_);
    cards_.clear();
    reason_.clear();
    QMap<QString, QVariantMap> groups;

    for (auto it = devices_.cbegin(); it != devices_.cend(); ++it) {
        auto d = unpack(it.value());
        const QString connection = d.value("Connection").toString();
        const QString fault = d.value("Fault").toString();
        const auto availability = d.value("Availability").toString();
        const bool stale = availability == "stale";
        const auto percent = d.value(stale ? "LastPercent" : "Percent");
        if (connection == "absent") { if (reason_.isEmpty()) reason_ = "absent"; continue; }
        if (availability == "unavailable" || (!stale && availability != "current")) {
            if (connection == "sleeping") reason_ = "sleeping";
            else if (fault != "none") reason_ = "error";
            continue;
        }
        if (percent.metaType().id() != QMetaType::Int || percent.toInt() < 0 || percent.toInt() > 100)
            continue;
        if (stale) {
            const auto stamp = d.value("LastValidMs");
            if (stamp.typeId() != QMetaType::LongLong || stamp.toLongLong() > now ||
                (!d.value("Retained").toBool() && stamp.toLongLong() <= now - 60000)) continue;
        }
        if (d.contains("Component")) {
            const auto parent = d.value("ParentId").toString();
            if (parent.isEmpty() || parent != componentParent(it.key()) ||
                it.key() != parent + "/" + d.value("Component").toString()) continue;
            // When only a cached case remains, Linux may again supply a real scalar.
            if (stale && devices_.contains(parent)) continue;
            d["GroupName"] = componentSetName(d.value("Name").toString());
            d["Name"] = componentName(it.key(), d.value("Name").toString(), language().startsWith("pt"));
        }
        d.insert("Id", it.key());
        d.insert("Level", percent.toInt());
        cards_.append(d);
    }
    QVariantList ordered;
    const auto preferences = known();
    for (const auto& item : preferences) {
        const auto pref = item.toMap();
        if (pref.value("group").toBool()) groups.insert(pref.value("id").toString(), pref);
    }
    for (const auto& item : preferences) {
        const auto pref = item.toMap();
        const auto id = pref.value("id").toString();
        if (pref.value("group").toBool() && !devices_.contains(id)) continue;
        if (pref.contains("parent") && devices_.contains(pref.value("parent").toString())) continue;
        auto it = std::find_if(cards_.begin(), cards_.end(), [&](const QVariant& v){
            return v.toMap().value("Id") == id;
        });
        QVariantMap card;
        if (it != cards_.end()) {
            card = it->toMap();
            cards_.erase(it);
        } else {
            const auto visibility = pref.value("visibility").toString();
            const auto groupVisibility = groups.value(pref.value("parent").toString()).value("visibility").toString();
            const bool show = groupVisibility == "show" ||
                (groupVisibility != "hide" && general().value("showDisconnected").toBool());
            if (visibility == "hide" || (visibility == "inherit" && !show))
                continue;
            card = unpack(devices_.value(id));
            card.insert("Id",id);
            if (pref.contains("parent")) {
                card["Component"] = id.section('/', -1);
                card["ParentId"] = pref.value("parent");
                card["GroupName"] = componentSetName(pref.value("original").toString());
            }
            card.insert("Availability","unavailable");
            card.insert("Name",pref.value("original"));
            if (!card.contains("Transport")) card.insert("Transport",pref.value("transport"));
            card.insert("Kind",pref.value("kind"));
        }
        if (pref.value("group").toBool()) card["Kind"] = "earbuds";
        if (!pref.value("name").toString().isEmpty()) card["Name"] = pref.value("name");
        card["prefs"] = pref;
        ordered.append(card);
    }
    cards_ = ordered + cards_;
    if (!groups.isEmpty()) {
        for (auto& value : cards_) {
            auto card = value.toMap();
            if (!card.contains("ParentId")) continue;
            const auto group = groups.value(card.value("ParentId").toString());
            card["GroupPrefs"] = group;
            if (!group.value("name").toString().isEmpty()) card["GroupName"] = group.value("name");
            else if (group.contains("suffix")) card["GroupName"] = group.value("original");
            value = card;
        }
        // The parent owns its position, independently of discovery order.
        QMap<QString, int> ranks;
        for (const auto& item : preferences)
            ranks.insert(item.toMap().value("id").toString(), ranks.size());
        auto rank = [&](const QVariant& value) {
            const auto card = value.toMap();
            return ranks.value(card.value("ParentId", card.value("Id")).toString(), ranks.size());
        };
        std::stable_sort(cards_.begin(), cards_.end(), [&](const auto& a, const auto& b) {
            return rank(a) < rank(b);
        });
    }
    if (previous != cards_) emit cardsChanged();
    emit updated();
    scheduleExpiry();
}

void Client::scheduleExpiry()
{
    const auto now = nowMs();
    qlonglong next = 60001;
    for (const auto& item : std::as_const(cards_)) {
        const auto card = item.toMap();
        if (card.value("Availability") != "stale") continue;
        if (card.value("Retained").toBool()) {
            if (isSignalConnected(QMetaMethod::fromSignal(&Client::tick))) next = std::min(next, 1000LL);
            continue;
        }
        next = std::min(next, card.value("LastValidMs").toLongLong() + 60000 - now);
    }
    age_.stop();
    if (next <= 0) { rebuild(); return; }
    if (next > 60000) return;
    // Only a visible age label needs ticks. The panel sleeps until the deadline.
    if (isSignalConnected(QMetaMethod::fromSignal(&Client::tick))) next = std::min(next, 1000LL);
    age_.start(int(next));
}

void Client::stopMonitoring()
{
    if (!demo_ && status_ == "ready")
        QDBusConnection::sessionBus().call(QDBusMessage::createMethodCall(service_, path, api, "StopMonitoring"),
                                           QDBus::Block, 1000);
}

bool Client::startMonitoring()
{
    if (demo_ || status_ != "offline") return false;
    QProcess process;
    launcher::prepare(process, true);
    return process.startDetached();
}
