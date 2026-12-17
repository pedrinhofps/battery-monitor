#include "system.hpp"
#include "settings.hpp"
#include "core/catalog.hpp"
#include "core/headsets.hpp"
#include "core/components.hpp"
#include <algorithm>
#include "atk_experiment/models.hpp"

#include "system_reading.hpp"
#include <QDBusMetaType>
#include <QDBusConnectionInterface>
#include <QDBusPendingReply>
#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QRegularExpression>
#include <cmath>
#include <memory>

namespace {
const QString pods = "io.github.madeitdisfar.Podsd";
const QString podsRoot = "/io/github/madeitdisfar/Podsd";
const QString podsDevice = pods + ".Device1";
const QString blue = "org.bluez";
const QString power = "org.freedesktop.UPower";
const QString root = "/org/freedesktop/UPower";
const QString props = "org.freedesktop.DBus.Properties";
const QString manager = "org.freedesktop.DBus.ObjectManager";
const QString device = "org.bluez.Device1";
const QString batteryInterface = "org.bluez.Battery1";
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

template<class T, class F>
void request(QObject* owner, QDBusConnection bus, QDBusMessage message, F callback)
{
    message.setAutoStartService(false);
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, 3000), owner);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner, [watcher, callback] {
        QDBusPendingReply<T> reply = *watcher;
        watcher->deleteLater();
        callback(reply.isError() ? T{} : reply.value());
    });
}

using namespace system_reading;

// A USB ancestor by itself cannot identify the child of a receiver.
struct UsbSource {
    std::string id;
    bool wired;
    QString instance;
    bool headset = false;
    bool controlMouse = false;
};

std::optional<UsbSource> nativeReceiver(QString native)
{
    if (native.isEmpty()) return {};
    if (!native.contains('/') && native != "." && native != "..")
        native.prepend("/sys/class/power_supply/");
    if (native.startsWith("/devices/")) native.prepend("/sys");
    if (!native.startsWith("/sys/")) return {};
#ifdef BATTERY_TEST_FIXTURE
    const auto sys = qEnvironmentVariable("BATTERY_TEST_SYSFS");
    if (sys.isEmpty()) return {};
#else
    const QString sys = "/sys";
#endif
    auto dir = QDir(sys + native.mid(4)).canonicalPath();
    while (dir.startsWith(sys + "/devices/")) {
        if (dir.section('/', -1).startsWith("0003:")) {
            const QString interface = dir.section('/', 0, -2);
            const QString usb = interface.section('/', 0, -2);
            auto read = [](const QString& path) {
                QFile file(path);
                if (!file.open(QFile::ReadOnly)) return std::string{};
                auto data = file.readAll();
                if (data.endsWith('\n')) data.chop(1);
                return data.toStdString();
            };
            const auto vid = read(usb + "/idVendor"), pid = read(usb + "/idProduct");
            const auto revision = read(usb + "/bcdDevice");
            const auto* target = battery::native_target(vid, pid, revision);
            if (target && target->interface_number == read(interface + "/bInterfaceNumber"))
                return UsbSource{std::string(target->logical_id), pid == "128a", dir, target->logical_id == battery::mchose_id};
            const auto* headset = battery::headsets::identify(vid, pid, revision, read(interface + "/bInterfaceNumber"));
            const auto* model = atk_experiment::identify(vid, pid, revision);
            if (headset || model) {
                if (model && !model->interface_number.empty() &&
                    read(interface + "/bInterfaceNumber") != model->interface_number) return {};
                const QDir nodes(dir + "/hidraw");
                if (nodes.entryList({"hidraw*"}, QDir::Dirs).isEmpty() ||
                    QDir(dir + "/driver").canonicalPath() != sys + "/bus/hid/drivers/hid-generic")
                    return {};
                QFile descriptorFile(dir + "/report_descriptor");
                if (!descriptorFile.open(QFile::ReadOnly)) return {};
                const auto descriptor = descriptorFile.readAll();
                const auto bytes = std::span{reinterpret_cast<const unsigned char*>(descriptor.data()),
                                             static_cast<std::size_t>(descriptor.size())};
                if (headset) {
                    if (!hid::matches(bytes, battery::headsets::collection(headset->protocol))) return {};
                    return UsbSource{battery::unit_key(vid, pid, read(usb + "/serial"), usb.toStdString()),
                                     false, dir, true};
                }
                if (atk_experiment::matches_descriptor(*model, bytes))
                    return UsbSource{atk_experiment::unit_key(*model, read(usb + "/serial"), usb.toStdString()),
                                     !model->wireless, dir, false, model->control_output};
            }
            return {};
        }
        dir.truncate(dir.lastIndexOf('/'));
    }
    return {};
}

void addPower(QVariantMap& out, battery::Monitor::Mirrors& mirrors, const QString& path, const QVariantMap& p,
              const KernelBatteries& kernel)
{
    const uint type = p.value("Type").toUInt();
    if (p.value("Type").typeId() != QMetaType::UInt || type < 5 || type > 28 ||
        type == 11 || type == 16 || p.value("PowerSupply").typeId() != QMetaType::Bool ||
        p.value("PowerSupply").toBool() || p.value("IsPresent").typeId() != QMetaType::Bool ||
        !p.value("IsPresent").toBool()) return;
    const auto coarse = p.value("BatteryLevel");
    if (coarse.isValid() && (coarse.typeId() != QMetaType::UInt || coarse.toUInt() != 1)) return;
    const auto raw = p.value("Percentage");
    const double n = raw.toDouble();
    if (raw.metaType().id() != QMetaType::Double || !std::isfinite(n) || n < 0 || n > 100) return;
    const auto native = p.value("NativePath").toString();
    if (const auto source = nativeReceiver(native);
        source && (source->headset ? type == 17 || type == 19 : type == 5)) {
        const auto& id = source->id;
        const auto timestamp = p.value("UpdateTime").toLongLong();
        const auto now = QDateTime::currentSecsSinceEpoch();
        const auto state = p.value("State").typeId() == QMetaType::UInt ? p.value("State").toUInt() : 0;
        // A level alone is adequate for the new receivers. Never invent charge.
        const bool receiver = source->controlMouse || (source->headset && id != battery::mchose_id);
        if (!mirrors.contains(id) && (!receiver || p.value("UpdateTime").typeId() == QMetaType::ULongLong) &&
            timestamp <= now && timestamp > now - 10 &&
            (receiver || state == 1 || state == 2) && n == std::floor(n)) {
            battery::Sample sample{battery::Connection::responding, int(n),
                state == 1 ? battery::Charge::charging : state == 2 ? battery::Charge::not_charging :
                state == 4 ? battery::Charge::full : battery::Charge::unknown,
                battery::Fault::none, source->wired ? battery::Transport::usb :
                battery::Transport::wireless, source->instance.toStdString()};
            mirrors[id] = {sample, battery::Clock::now() + std::chrono::seconds(10 - (now - timestamp))};
        } else {
            mirrors[id] = {};
        }
        return;
    }
    QString mac = address(p.value("Serial").toString());
    if (native.startsWith("/org/bluez/")) {
        const auto pathAddress = address(native.section("/dev_", -1));
        if (pathAddress.isEmpty() || (!mac.isEmpty() && mac != pathAddress)) return;
        mac = pathAddress;
    }
    if (mac.isEmpty()) mac = address(native);
    QString id = mac.isEmpty() ? key("upower", path) : key("bt", mac);
    const auto vendor = p.value("Vendor").toString().trimmed();
    if (mac.isEmpty() && vendor.compare("Razer", Qt::CaseInsensitive) == 0) {
        const auto serialId = OpenRazer::identity(p.value("Serial").toString());
        if (!serialId.isEmpty()) id = serialId;
    }
    const auto kernelId = kernel.identity(native);
    if (!kernelId) return;
    if (!kernelId->id.isEmpty()) id = kernelId->id;
    else if (native.isEmpty() && vendor.compare("Logitech", Qt::CaseInsensitive) == 0) {
        // HID++ USB exports four serial bytes, unlike a Bluetooth address.
        static const QRegularExpression hidppSerial(R"(\A(?:[0-9A-F]{2}-){3}[0-9A-F]{2}\z)");
        const auto serial = p.value("Serial").toString().toUpper();
        if (hidppSerial.match(serial).hasMatch() && serial != "00-00-00-00" && serial != "FF-FF-FF-FF")
            id = key("hidpp", serial);
    }
    static const QMap<uint, QString> kinds{{5,"mouse"}, {6,"keyboard"}, {12,"gamepad"},
        {17,"headset"}, {19,"headset"}, {18,"speaker"}, {8,"phone"}};
    const auto state = p.value("State").typeId() == QMetaType::UInt ? p.value("State").toUInt() : 0;
    const auto charge = state == 1 ? "charging" : state == 2 ? "not_charging" :
                        state == 4 ? "full" : "unknown";
    if (!kernelId->kind.isEmpty()) {
        auto data = fields(kernelId->name, kernelId->kind, kernelId->transport, qRound(n), charge);
        data["Experimental"] = true;
        out.insert(id, data);
        return;
    }
    if (id.startsWith("usb:")) {
        auto data = fields(p.value("Model").toString(), "headset", "wireless", qRound(n),
                           id.startsWith("usb:1038:12b6:") ? "unknown" : charge);
        data["Experimental"] = true;
        out.insert(id, data);
        return;
    }
    out.insert(id, fields(p.value("Model").toString(), kinds.value(type, "device"),
                          !id.startsWith("bt:") && type != 28 ? "system" : "bluetooth", qRound(n), charge));
}
} // namespace

SystemBatteries::SystemBatteries(QDBusConnection bus, const Settings& settings)
    : settings_(settings), bus_(bus)
{
    connect(&kernel_, &KernelBatteries::changed, this, &SystemBatteries::changed);
    connect(&razer_, &OpenRazer::changed, this, &SystemBatteries::changed);
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    for (auto* timer : {&blueTimer_, &powerTimer_}) {
        timer->setSingleShot(true);
        timer->setInterval(75);
    }
    connect(&blueTimer_, &QTimer::timeout, this, &SystemBatteries::blueScan);
    connect(&powerTimer_, &QTimer::timeout, this, &SystemBatteries::powerScan);
    owners_.setConnection(bus_);
    owners_.setWatchedServices({blue, power});
    connect(&owners_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString& name, const QString&, const QString&) {
        if (name == blue) {
            blue_.clear(); disconnected_.clear(); connected_.clear();
            parts_.clear(); ++podsVersion_; blueEvent();
        } else {
            mirrors_.clear();
            power_.clear();
            powerEntries_.clear();
            pendingRemoved_.clear();
            removed_.clear();
            powerEvent();
        }
        updateCoverage();
        emit changed();
    });
    for (const auto& member : {"InterfacesAdded", "InterfacesRemoved"})
        bus_.connect(blue, "/", manager, member, this, SLOT(blueEvent()));
    bus_.connect(power, root, power, "DeviceAdded", this, SLOT(powerEvent()));
    bus_.connect(power, root, power, "DeviceRemoved", this, SLOT(powerRemoved(QDBusObjectPath)));
    bus_.connect(blue, {}, props, "PropertiesChanged", this,
                 SLOT(blueProperties(QString,QVariantMap,QStringList)));
    bus_.connect(power, {}, props, "PropertiesChanged", this, SLOT(powerProperties(QString,QVariantMap,QStringList,QDBusMessage)));
    auto session = QDBusConnection::sessionBus();
    podsOwner_.setConnection(session);
    podsOwner_.addWatchedService(pods);
    podsTimer_.setSingleShot(true);
    podsTimer_.setInterval(75);
    podsRunning_ = session.interface() && session.interface()->isServiceRegistered(pods).value();
    connect(&podsTimer_, &QTimer::timeout, this, &SystemBatteries::podsScan);
    connect(&podsOwner_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
        parts_.clear();
        podsTimer_.stop();
        ++podsVersion_;
        podsRunning_ = !owner.isEmpty();
        if (podsRunning_) podsEvent();
        emit changed();
    });
    for (const auto& member : {"InterfacesAdded", "InterfacesRemoved"})
        session.connect(pods, podsRoot, manager, member, this, SLOT(podsEvent()));
    session.connect(pods, {}, props, "PropertiesChanged", this,
                    SLOT(podsProperties(QString,QVariantMap,QStringList)));
    blueScan();
    powerScan();
}

void SystemBatteries::blueProperties(const QString& iface, const QVariantMap& values,
                                     const QStringList& invalid)
{
    if (iface == batteryInterface) blueEvent();
    if (iface == device) {
        for (auto name : {"Connected", "Alias", "Name", "Icon", "Address"})
            if (values.contains(name) || invalid.contains(name)) { blueEvent(); break; }
    }
}

void SystemBatteries::powerRemoved(const QDBusObjectPath& path)
{
    const auto id = powerEntries_.value(path.path()).reading;
    if (!id.isEmpty()) pendingRemoved_.insert(id.firstKey());
    powerEvent();
}

void SystemBatteries::powerProperties(const QString& iface, const QVariantMap& values,
                                      const QStringList& invalid, const QDBusMessage& signal)
{
    if (iface != power + ".Device") return;
    bool relevant = values.isEmpty() && invalid.isEmpty();
    for (auto name : {"Type", "PowerSupply", "IsPresent", "BatteryLevel", "Percentage",
                      "NativePath", "Serial", "Vendor", "Model", "State"}) {
        if (values.contains(name) || invalid.contains(name)) relevant = true;
    }
    // UpdateTime alone can renew a native mirror. Ignore unrelated timestamp churn.
    if (!relevant && (values.contains("UpdateTime") || invalid.contains("UpdateTime"))) {
        const auto entry = powerEntries_.constFind(signal.path());
        relevant = entry != powerEntries_.cend() && !entry->mirrors.empty();
    }
    if (!relevant) return;
    // Only enumerated paths may trigger a read. DeviceAdded handles a new path.
    if (!enumeratePower_ && !powerEntries_.contains(signal.path())) return;
    dirtyPower_.insert(signal.path());
    if (!enumeratePower_ && !pendingPower_.contains(signal.path()) && !powerTimer_.isActive())
        powerTimer_.start();
}

void SystemBatteries::blueEvent() { ++blueVersion_; blueTimer_.start(); }
void SystemBatteries::powerEvent()
{
    enumeratePower_ = true;
    pendingPower_.clear();
    dirtyPower_.clear();
    ++powerVersion_;
    powerTimer_.start();
}

void SystemBatteries::podsProperties(const QString& iface, const QVariantMap& values,
                                      const QStringList& invalid)
{
    if (iface != podsDevice) return;
    auto relevant = [](const QString& name) {
        return name.startsWith("Battery") || name.startsWith("Charging") ||
               name == "Connected" || name == "Ready" || name == "Address" || name == "Name";
    };
    if (std::ranges::any_of(values.keys(), relevant) || std::ranges::any_of(invalid, relevant))
        podsEvent();
}

void SystemBatteries::podsEvent()
{
    ++podsVersion_;
    if (podsRunning_ && !connected_.isEmpty()) podsTimer_.start();
}

void SystemBatteries::podsScan()
{
    if (connected_.isEmpty()) return;
    // No activation, Bluetooth calls, control methods or periodic refresh.
    request<Objects>(this, QDBusConnection::sessionBus(),
        QDBusMessage::createMethodCall(pods, podsRoot, manager, "GetManagedObjects"),
        [this, version = podsVersion_](const Objects& objects) {
        if (version != podsVersion_) return;
        using namespace std::chrono;
        parts_.clear();
        const auto now = battery::Clock::now();
        const auto wall = QDateTime::currentMSecsSinceEpoch();
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const auto data = it.value().value(podsDevice);
            const auto mac = address(data.value("Address").toString());
            const auto parent = key("bt", mac);
            if (mac.isEmpty() || !connected_.contains(parent) ||
                it.key().path() != podsRoot + "/dev_" + QString(mac).replace(':', '_')) continue;
            auto flag = [&](const QString& name) -> std::optional<bool> {
                const auto value = data.value(name);
                if (value.typeId() != QMetaType::Bool) return {};
                return value.toBool();
            };
            if (flag("Connected") != true || flag("Ready") != true ||
                data.value("BatterySource").toString() != "aacp") continue;
            auto name = data.value("Name").toString().trimmed().left(100);
            if (name.isEmpty()) name = "AirPods";
            for (const QString& part : {QStringLiteral("Left"), QStringLiteral("Right"), QStringLiteral("Case")}) {
                const auto level = data.value("Battery" + part);
                if (level.typeId() != QMetaType::Int) continue;
                const auto charging = flag("Charging" + part);
                const auto charge = !charging ? battery::Charge::unknown :
                    *charging ? battery::Charge::charging : battery::Charge::not_charging;
                std::optional<battery::Clock::duration> age;
                if (part == "Case") {
                    const auto live = flag("BatteryCaseLive");
                    if (!live) continue;
                    if (!*live) {
                        const auto stamp = data.value("BatteryCaseTime");
                        const auto unixTime = stamp.toLongLong();
                        if (stamp.typeId() != QMetaType::LongLong || unixTime <= 0 ||
                            unixTime > wall / 1000 || unixTime < wall / 1000 - 60) continue;
                        age = milliseconds(wall - unixTime * 1000);
                    }
                }
                const auto reading = battery::component(level.toInt(), charge, now, age);
                if (!reading.percent) continue;
                const auto state = reading.charge == battery::Charge::unknown ? "unknown" :
                    reading.charge == battery::Charge::charging ? "charging" : "not_charging";
                auto d = fields(name + " · " + part, "headset", "bluetooth", *reading.percent, state);
                d["ParentId"] = parent;
                d["Component"] = part.toLower();
                if (reading.availability == battery::Availability::stale) {
                    d["Availability"] = "stale";
                    d["LastPercent"] = d.take("Percent");
                    d["LastValidMs"] = qlonglong(duration_cast<milliseconds>(
                        reading.last_valid->time_since_epoch()).count());
                }
                parts_.insert(parent + "/" + part.toLower(), d);
            }
        }
        emit changed();
    });
}

void SystemBatteries::blueScan()
{
    request<Objects>(this, bus_, QDBusMessage::createMethodCall(blue, "/", manager, "GetManagedObjects"),
        [this, version = blueVersion_](const Objects& objects) {
        if (version != blueVersion_) return;
        blue_.clear();
        disconnected_.clear();
        QSet<QString> conflicts, connected, ambiguous;
        for (const auto& interfaces : objects) {
            const auto dev = interfaces.value(device);
            const auto mac = address(dev.value("Address").toString());
            if (mac.isEmpty()) continue;
            const auto id = key("bt", mac);
            if (dev.value("Connected").typeId() != QMetaType::Bool || !dev.value("Connected").toBool()) {
                if (dev.value("Connected").typeId() == QMetaType::Bool) disconnected_.insert(id);
                continue;
            }
            if (connected.contains(id)) ambiguous.insert(id);
            connected.insert(id);
            const auto percent = interfaces.value(batteryInterface).value("Percentage");
            if (percent.metaType().id() != QMetaType::UChar || percent.toUInt() > 100) continue;
            const auto icon = dev.value("Icon").toString();
            QString kind = "device";
            for (auto type : {"mouse","keyboard","headset","headphones","gamepad","phone","speaker"})
                if (icon.contains(type)) kind = QString(type) == "headphones" ? "headset" : type;
            if (blue_.contains(id)) conflicts.insert(id);
            blue_.insert(id, fields(dev.value("Alias", dev.value("Name")).toString(), kind,
                                    "bluetooth", percent.toInt(), "unknown"));
        }
        for (const auto& id : conflicts | disconnected_) blue_.remove(id);
        connected.subtract(disconnected_).subtract(ambiguous);
        if (connected != connected_) {
            connected_ = connected;
            parts_.removeIf([this](auto it) {
                return !connected_.contains(it.value().toMap().value("ParentId").toString());
            });
            podsEvent();
        }
        updateCoverage();
        emit changed();
    });
}

void SystemBatteries::powerScan()
{
    if (!enumeratePower_) {
        const auto paths = dirtyPower_ - pendingPower_;
        if (!paths.isEmpty()) readPower(paths.values(), false);
        return;
    }
    request<QList<QDBusObjectPath>>(this, bus_,
        QDBusMessage::createMethodCall(power, root, power, "EnumerateDevices"),
        [this, version = powerVersion_](const QList<QDBusObjectPath>& paths) {
        if (version != powerVersion_) return;
        QStringList names;
        for (const auto& path : paths) names.append(path.path());
        names.removeDuplicates();
        readPower(names, true);
    });
}

void SystemBatteries::readPower(const QStringList& paths, bool replace)
{
    struct Batch {
        QMap<QString, PowerEntry> entries;
        qsizetype pending = 0;
    };
    if (replace) dirtyPower_.clear();
    if (paths.isEmpty()) {
        if (replace) powerEntries_.clear();
        return publishPower();
    }
    auto batch = std::make_shared<Batch>();
    batch->pending = paths.size();
    for (const auto& path : paths) {
        pendingPower_.insert(path);
        dirtyPower_.remove(path);
        auto message = QDBusMessage::createMethodCall(power, path, props, "GetAll");
        message << power + ".Device";
        request<QVariantMap>(this, bus_, message, [this, path, batch, replace, version = powerVersion_]
                             (const QVariantMap& data) {
            if (version != powerVersion_) return;
            auto& entry = batch->entries[path];
            addPower(entry.reading, entry.mirrors, path, data, kernel_);
            entry.absent = data.value("IsPresent").typeId() == QMetaType::Bool &&
                           !data.value("IsPresent").toBool();
            if (--batch->pending) return;
            for (auto it = batch->entries.begin(); it != batch->entries.end(); ++it) {
                pendingPower_.remove(it.key());
                // A newer signal arrived during GetAll or while a sibling was pending.
                // Keep the last published entry until the coalesced follow-up completes.
                if (dirtyPower_.contains(it.key())) {
                    it.value() = powerEntries_.value(it.key());
                    continue;
                }
                if (!it->absent) continue;
                const auto old = powerEntries_.value(it.key()).reading;
                if (!old.isEmpty()) pendingRemoved_.insert(old.firstKey());
            }
            if (replace) powerEntries_.clear();
            powerEntries_.insert(batch->entries);
            publishPower();
        });
    }
}

void SystemBatteries::publishPower()
{
    enumeratePower_ = false;
    dirtyPower_.removeIf([this](const QString& path) { return !powerEntries_.contains(path); });
    if (!(dirtyPower_ - pendingPower_).isEmpty() && !powerTimer_.isActive()) powerTimer_.start();
    mirrors_.clear();
    power_.clear();
    QSet<QString> conflicts;
    removed_.swap(pendingRemoved_);
    for (auto it = powerEntries_.cbegin(); it != powerEntries_.cend(); ++it) {
        const auto& entry = it.value();
        for (const auto& [id, mirror] : entry.mirrors) {
            if (!mirrors_.emplace(id, mirror).second) mirrors_[id] = {};
        }
        if (entry.reading.isEmpty()) continue;
        const auto id = entry.reading.firstKey();
        // Keep the original v1 selection and customization if a stronger identity
        // becomes available for an already configured UPower path.
        if (!id.startsWith("bt:") && !id.startsWith("upower:") && !legacyKeys_.contains(id)) {
            const auto legacy = key("upower", it.key());
            if (settings_.device(legacy).contains("id") && !settings_.device(id).contains("id"))
                legacyKeys_.insert(id, legacy);
        }
        removed_.remove(id);
        if (power_.contains(id)) conflicts.insert(id);
        power_.insert(entry.reading);
    }
    for (const auto& id : conflicts) power_.remove(id);
    for (const auto& id : std::as_const(removed_).values()) {
        if (legacyKeys_.contains(id)) {
            removed_.remove(id);
            removed_.insert(legacyKeys_.value(id));
        }
    }
    updateCoverage();
    emit changed();
    removed_.clear();
}

void SystemBatteries::updateCoverage()
{
    QSet<QString> razer, kernel = disconnected_;
    for (auto it = power_.cbegin(); it != power_.cend(); ++it) {
        if (it.key().startsWith("razer:")) razer.insert(it.key());
        else if (!it.key().startsWith("upower:")) kernel.insert(it.key());
    }
    for (auto it = blue_.cbegin(); it != blue_.cend(); ++it) kernel.insert(it.key());
    razer_.setCovered(std::move(razer));
    kernel_.setCovered(std::move(kernel));
}

QVariantMap SystemBatteries::devices(std::optional<battery::Clock::time_point>* deadline) const
{
    auto result = kernel_.devices();
    result.insert(razer_.devices());
    result.insert(power_);
    for (const auto& id : disconnected_) result.remove(id);
    for (auto it = blue_.cbegin(); it != blue_.cend(); ++it) result.insert(it.key(), it.value());
    const auto now = battery::Clock::now();
    for (auto it = parts_.cbegin(); it != parts_.cend(); ++it) {
        const auto d = it.value().toMap();
        if (d.value("Availability") == "current")
            result.remove(d.value("ParentId").toString());
        else {
            const battery::Clock::time_point expires{
                std::chrono::milliseconds(d.value("LastValidMs").toLongLong() + 60000)};
            if (expires <= now) continue;
            if (deadline && (!*deadline || expires < **deadline)) *deadline = expires;
        }
        result.insert(it.key(), d);
    }
    for (auto it = legacyKeys_.cbegin(); it != legacyKeys_.cend(); ++it)
        if (result.contains(it.key()) && !result.contains(it.value()))
            result.insert(it.value(), result.take(it.key()));
    return result;
}
