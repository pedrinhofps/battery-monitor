#include "openrazer.hpp"
#include "core/input_catalog.hpp"
#include <QDBusMetaType>
#include "system_reading.hpp"

#include <QDBusConnectionInterface>
#include <QDBusPendingReply>
#include <QXmlStreamReader>
#include <cmath>
#include <optional>

namespace {
const QString service = "org.razer";
const QString root = "/org/razer";
const QString manager = "razer.devices";
const QString misc = "razer.device.misc";
const QString power = "razer.device.power";

template<class T, class F>
void readMethod(QObject* parent, const QString& owner, const QString& path,
                const QString& interface, const QString& method, F done)
{
    // Pin all calls to the existing owner. A replacement must enumerate again.
    auto call = QDBusMessage::createMethodCall(owner, path, interface, method);
    call.setAutoStartService(false);
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), parent);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, parent, [watcher, done] {
        QDBusPendingReply<T> reply = *watcher;
        watcher->deleteLater();
        done(reply.isError() ? std::nullopt : std::optional<T>(reply.value()));
    });
}

QSet<QString> deviceMethods(const QString& xml)
{
    QSet<QString> methods;
    QXmlStreamReader reader(xml);
    if (!reader.readNextStartElement() || reader.name() != u"node") return {};
    while (reader.readNextStartElement()) {
        const auto iface = reader.attributes().value("name").toString();
        if (reader.name() != u"interface" || (iface != power && iface != misc)) {
            reader.skipCurrentElement();
            continue;
        }
        while (reader.readNextStartElement()) {
            if (reader.name() == u"method") methods.insert(iface + "." + reader.attributes().value("name").toString());
            reader.skipCurrentElement();
        }
    }
    return reader.hasError() ? QSet<QString>{} : methods;
}
} // namespace

QString OpenRazer::identity(const QString& serial)
{
    // The daemon also manufactures UNKNOWN_<vidpid>_<index> placeholders.
    static const QRegularExpression valid(R"(\A[A-Z0-9]{1,128}\z)");
    if (!valid.match(serial).hasMatch()) return {};
    return system_reading::key("razer", serial);
}

OpenRazer::OpenRazer()
{
    qDBusRegisterMetaType<QList<int>>();
    auto bus = QDBusConnection::sessionBus();
    watcher_.setConnection(bus);
    watcher_.addWatchedService(service);
    debounce_.setSingleShot(true);
    debounce_.setInterval(75);
    timer_.setInterval(10000);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&debounce_, &QTimer::timeout, this, [this] { discover(true); });
    connect(&timer_, &QTimer::timeout, this, [this] {
        for (const auto& id : devices_.keys()) poll(id);
    });
    connect(&watcher_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
        owner_ = owner;
        devices_.clear();
        readings_.clear();
        topologyChanged();
        emit changed();
    });
    for (auto event : {"device_added", "device_removed"})
        bus.connect(service, root, manager, event, this, SLOT(topologyChanged()));
    if (bus.interface()) owner_ = bus.interface()->serviceOwner(service).value();
    if (!owner_.isEmpty()) debounce_.start();
}

void OpenRazer::topologyChanged()
{
    ++generation_;
    // The same object path can be reused before the debounced inventory.
    // Discard pending replies and resume on the usual tick after inspection.
    for (auto& device : devices_) device.request = 0;
    debounce_.stop();
    if (owner_.isEmpty()) timer_.stop();
    else debounce_.start();
}

void OpenRazer::discover(bool retry)
{
    readMethod<QStringList>(this, owner_, root, manager, "getDevices",
        [this, version = generation_, retry](const std::optional<QStringList>& serials) {
        if (version != generation_) return;
        // The name can be acquired before the manager is exported.
        if (!serials && retry) {
            QTimer::singleShot(timer_.interval(), this, [this, version] {
                if (version == generation_) discover(false);
            });
        }
        QMap<QString, QString> paths;
        QSet<QString> conflicts;
        for (const auto& serial : serials.value_or(QStringList{})) {
            const auto id = identity(serial);
            if (id.isEmpty()) continue;
            if (paths.contains(id)) conflicts.insert(id);
            paths[id] = root + "/device/" + serial;
        }
        for (const auto& id : conflicts) paths.remove(id);
        for (const auto& id : devices_.keys()) {
            if (paths.contains(id)) continue;
            devices_.remove(id);
            readings_.remove(id);
        }
        for (auto it = paths.cbegin(); it != paths.cend(); ++it)
            inspect(it.key(), it.value());
        updateTimer();
        emit changed();
    });
}

void OpenRazer::inspect(const QString& id, const QString& path)
{
    readMethod<QString>(this, owner_, path, "org.freedesktop.DBus.Introspectable", "Introspect",
        [this, version = generation_, id, path](const std::optional<QString>& xml) {
        if (version != generation_) return;
        const auto methods = deviceMethods(xml.value_or(""));
        if (!methods.contains(power + ".getBattery")) {
            devices_.remove(id);
            updateTimer();
            if (readings_.remove(id)) emit changed();
            return;
        }
        const bool charge = methods.contains(power + ".isCharging");
        const bool product = methods.contains(misc + ".getVidPid");
        readMethod<QString>(this, owner_, path, misc, "getDeviceType",
            [this, version, id, path, charge, product](const std::optional<QString>& deviceType) {
            if (version != generation_) return;
            const auto type = deviceType.value_or("");
            readMethod<QString>(this, owner_, path, misc, "getDeviceName",
                [this, version, id, path, charge, product, type](const std::optional<QString>& deviceName) {
                if (version != generation_) return;
                const auto name = deviceName.value_or("").trimmed().left(100);
                const bool known = type == "mouse" || type == "keyboard" || type == "headset";
                auto accept = [this, version, id, path, name, known, type, charge](std::optional<QList<int>> ids) {
                    if (version != generation_) return;
                    using namespace battery::inputs;
                    const auto* model = ids && ids->size() == 2 && ids->first() == 0x1532 ?
                        lookup(razer, ids->last()) : nullptr;
                    const bool match = model && type == (model->keyboard ? "keyboard" : "mouse");
                    const QString link = !match ? "system" : model->link == Link::usb ? "usb" : "wireless";
                    const auto label = match ? QString::fromUtf8(model->name.data()) :
                                       name.isEmpty() ? QString("Razer") : name;
                    const auto kind = known ? type : QString("device");
                    const auto old = devices_.value(id);
                    if (old.path == path && old.transport == link && old.kind == kind &&
                        old.name == label && old.charge == charge) {
                        devices_[id].generation = version;
                        return;
                    }
                    devices_[id] = {path, label, kind, link, charge, version};
                    if (readings_.remove(id)) emit changed();
                    poll(id);
                    updateTimer();
                };
                if (product) readMethod<QList<int>>(this, owner_, path, misc, "getVidPid", accept);
                else accept(std::nullopt);
            });
        });
    });
}

void OpenRazer::setCovered(QSet<QString> ids)
{
    if (covered_ == ids) return;
    const auto resume = covered_ - ids;
    covered_ = std::move(ids);
    for (const auto& id : covered_) {
        readings_.remove(id);
        if (devices_.contains(id)) devices_[id].request = 0;
    }
    for (const auto& id : resume) poll(id);
    updateTimer();
}

void OpenRazer::updateTimer()
{
    for (auto it = devices_.cbegin(); it != devices_.cend(); ++it) {
        if (!covered_.contains(it.key())) {
            if (!timer_.isActive()) timer_.start();
            return;
        }
    }
    timer_.stop();
}

void OpenRazer::poll(const QString& id)
{
    auto it = devices_.find(id);
    if (it == devices_.end() || it->generation != generation_ || it->request || covered_.contains(id)) return;
    const auto token = it->request = ++sequence_;
    readMethod<double>(this, owner_, it->path, power, "getBattery",
        [this, token, id](std::optional<double> level) {
        const auto dev = devices_.value(id);
        if (dev.request != token) return;
        if (!level || !std::isfinite(*level) || *level < 0 || *level > 100) {
            devices_[id].request = 0;
            if (readings_.remove(id)) emit changed();
            return;
        }
        auto finish = [this, token, id, dev, percent = qRound(*level)](std::optional<bool> charging) {
            if (devices_.value(id).request != token) return;
            devices_[id].request = 0;
            auto fields = system_reading::fields(dev.name, dev.kind, dev.transport, percent,
                !charging ? "unknown" : *charging ? "charging" : "not_charging");
            fields["Experimental"] = true;
            if (readings_.value(id) == fields) return;
            readings_[id] = fields;
            emit changed();
        };
        if (dev.charge) readMethod<bool>(this, owner_, dev.path, power, "isCharging", finish);
        else finish(std::nullopt);
    });
}
