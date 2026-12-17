#include "kernel_batteries.hpp"
#include "system_reading.hpp"
#include "core/headset_cache.hpp"
#include "core/input_catalog.hpp"
#include "core/usb_identity.hpp"

#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QSocketNotifier>
#include <optional>
#ifdef BATTERY_UDEV
#include <libudev.h>
#include <memory>
#endif

namespace {
using namespace system_reading;
namespace inputs = battery::inputs;

QString attribute(const QString& path)
{
    QFile file(path);
    if (!file.open(QFile::ReadOnly)) return {};
    return QString::fromUtf8(file.read(512)).trimmed();
}

struct Source {
    QString path;
    KernelBatteries::Identity identity;
    bool bluetooth, controller;
    const battery::headsets::Cached* headset = nullptr;
    bool keychron = false;
    const inputs::Model* logitech = nullptr;
};

bool headsetSupply(const QString& name)
{
    static const QRegularExpression corsair(R"(\Acorsair-void-[0-9]+-battery\z)");
    return name.startsWith("steelseries_headset_battery_") || corsair.match(name).hasMatch();
}

std::optional<Source> usbSource(const QString& root, const QString& path, const QString& parent)
{
    const bool keychron = path.endsWith("/keychron_mouse");
    const bool steel = path.section('/', -1).startsWith("steelseries_");
    const auto driver = keychron ? "keychron" : steel ? "hid-steelseries-arctis" : "hid-corsair-void";
    const auto interface = parent.section('/', 0, -2);
    const auto usb = interface.section('/', 0, -2);
    const auto vid = attribute(usb + "/idVendor"), pid = attribute(usb + "/idProduct");
    const auto* model = battery::headsets::cached_model(vid.toStdString(), pid.toStdString());
    static const QRegularExpression hid(R"(\A0003:([0-9A-F]{4}):([0-9A-F]{4})\.[0-9A-F]+\z)");
    const auto match = hid.match(parent.section('/', -1));
    static const QRegularExpression revision(R"(\A[0-9a-f]{4}\z)");
    if (!match.hasMatch() ||
        match.captured(1) != vid.toUpper() || match.captured(2) != pid.toUpper() ||
        !revision.match(attribute(usb + "/bcdDevice")).hasMatch() ||
        (steel && attribute(interface + "/bInterfaceNumber") != "03") ||
        (keychron && attribute(interface + "/bInterfaceNumber") != "04") ||
        QDir(parent + "/driver").canonicalPath() != root + "/bus/hid/drivers/" + driver ||
        attribute(path + "/type") != "Battery" || attribute(path + "/scope") != "Device" ||
        !QFile::exists(path + "/capacity")) return {};
    if (keychron) {
        if (vid != "3434" && vid != "362d") return {};
        const bool wireless = pid == "d028";
        const auto name = attribute(path + "/model_name");
        // The shared receiver ID alone says nothing about its paired model.
        const auto* mouse = inputs::lookup(inputs::keychron, pid.toUInt(nullptr, 16));
        if (wireless) {
            auto it = std::ranges::find_if(inputs::keychron, [&](const auto& m) {
                return name == QString::fromUtf8(m.name.data());
            });
            if (it == inputs::keychron.end()) return {};
            mouse = &*it;
        }
        if (!mouse || (vid == "362d") != (mouse->product == 0xd033) ||
            name != QString::fromUtf8(mouse->name.data())) return {};
        const auto id = battery::unit_key(vid.toStdString(), pid.toStdString(),
            attribute(usb + "/serial").toStdString(), usb.toStdString());
        // A dongle serial is not the mouse serial. Separate replacement models.
        return Source{path, {QString::fromStdString(id) + ":" + QString::number(mouse->product, 16),
                     name, "mouse", wireless ? "wireless" : "usb"}, false, false, nullptr, true};
    }
    if (!model || steel != (vid == "1038")) return {};
    const auto key = battery::unit_key(model->vendor, model->product,
                                       attribute(usb + "/serial").toStdString(), usb.toStdString());
    return Source{path, {QString::fromStdString(key), {}, {}, {}}, false, false, model};
}

const inputs::Model* hidppModel(const QString& root, const QString& parent, bool bluetooth, int product)
{
    const auto* model = inputs::lookup(inputs::logitech, product);
    if (!model || bluetooth != (model->link == inputs::Link::bluetooth)) return nullptr;
    if (bluetooth) return model;
    auto interface = parent.section('/', 0, -2);
    if (model->link == inputs::Link::wireless) {
        static const QRegularExpression receiver(R"(\A0003:046D:([0-9A-F]{4})\.[0-9A-F]+\z)");
        const auto match = receiver.match(interface.section('/', -1));
        if (!match.hasMatch() ||
            QDir(interface + "/driver").canonicalPath() != root + "/bus/hid/drivers/logitech-djreceiver")
            return nullptr;
        product = match.captured(1).toInt(nullptr, 16);
        if (!std::ranges::binary_search(inputs::receivers, product)) return nullptr;
        interface = interface.section('/', 0, -2);
    }
    const auto usb = interface.section('/', 0, -2);
    if (attribute(usb + "/idVendor") != "046d" ||
        attribute(usb + "/idProduct") != QString::number(product, 16)) return nullptr;
    return model;
}

// Only these drivers serve capacity from memory. Generic HID can perform I/O
// merely by reading an attribute, including the aggregate "uevent" file.
std::optional<Source> identify(const QString& root, const QString& name)
{
    static const QRegularExpression hidppName(R"(\Ahidpp_battery_[0-9]+\z)");
    static const QString psPrefix = "ps-controller-battery-";
    const auto mac = name.startsWith(psPrefix) ? address(name.mid(psPrefix.size())) : QString{};
    const bool controller = !mac.isEmpty();
    if (!controller && !hidppName.match(name).hasMatch() && !headsetSupply(name) &&
        name != "keychron_mouse") return {};
    const auto path = QDir(root + "/class/power_supply/" + name).canonicalPath();
    if (!path.startsWith(root + "/devices/") || !path.endsWith("/power_supply/" + name)) return {};
    const auto parent = path.section('/', 0, -3);
    if (headsetSupply(name) || name == "keychron_mouse") return usbSource(root, path, parent);
    static const QRegularExpression hid(R"(\A(0003|0005):(046D|054C):([0-9A-F]{4})\.[0-9A-F]+\z)");
    const auto match = hid.match(parent.section('/', -1));
    if (!match.hasMatch() || match.captured(2) != (controller ? "054C" : "046D")) return {};
    const auto driver = controller ? "playstation" : "logitech-hidpp-device";
    if (QDir(parent + "/driver").canonicalPath() != root + "/bus/hid/drivers/" + driver ||
        attribute(path + "/type") != "Battery" || attribute(path + "/scope") != "Device" ||
        !QFile::exists(path + "/capacity")) return {};
    const bool bluetooth = match.captured(1) == "0005";
    auto serial = controller ? mac : attribute(path + "/serial_number").toUpper();
    if (bluetooth) serial = address(serial);
    if (serial.isEmpty() || serial == "00:00:00:00:00:00" || serial == "FF:FF:FF:FF:FF:FF" ||
        serial == "00-00-00-00" || serial == "FF-FF-FF-FF") return {};
    const auto id = key(bluetooth ? "bt" : controller ? "ps" : "hidpp", serial);
    const auto* model = controller ? nullptr : hidppModel(root, parent, bluetooth, match.captured(3).toInt(nullptr, 16));
    if (model)
        return Source{path, {id, QString::fromUtf8(model->name.data()), model->keyboard ? "keyboard" : "mouse",
                      bluetooth ? "bluetooth" : model->link == inputs::Link::usb ? "usb" : "wireless"},
                      bluetooth, false, nullptr, false, model};
    return Source{path, {id, {}, {}, {}}, bluetooth, controller};
}

QString usableStatus(const Source& source)
{
    const auto path = source.path;
    if ((source.headset || source.keychron || QFile::exists(path + "/present")) && attribute(path + "/present") != "1") return {};
    if (!source.controller && !source.headset && !source.keychron && attribute(path + "/online") != "1") return {};
    const auto status = attribute(path + "/status");
    // The PlayStation driver initializes to 100/Unknown and uses 0 on errors.
    if (status != "Discharging" && status != "Charging" && status != "Full") return {};
    return status;
}

QVariantMap readCached(const Source& source)
{
    const auto status = usableStatus(source);
    if (status.isEmpty()) return {};
    const auto& path = source.path;
    const auto raw = attribute(path + "/capacity");
    static const QRegularExpression percent(R"(\A(?:[0-9]{1,2}|100)\z)");
    if (!percent.match(raw).hasMatch()) return {};
    const auto charge = status == "Full" ? "full" : status == "Charging" ? "charging" : "not_charging";
    const auto& identity = source.identity;
    if (!identity.kind.isEmpty()) {
        auto entry = fields(identity.name, identity.kind, identity.transport, raw.toInt(), charge);
        entry["Experimental"] = true;
        return entry;
    }
    if (source.headset) {
        // Arctis 1 Xbox does not transmit a charging flag.
        auto entry = fields(QString::fromUtf8(source.headset->name.data()), "headset", "wireless",
                            raw.toInt(), source.headset->product == "12b6" ? "unknown" : charge);
        entry["Experimental"] = true;
        return entry;
    }
    auto name = source.controller ? QString("PlayStation") : attribute(path + "/model_name").left(100);
    if (name.isEmpty()) name = "Logitech HID++";
    return fields(name, source.controller ? "gamepad" : "device",
                  source.bluetooth ? "bluetooth" : "system", raw.toInt(), charge);
}
} // namespace

KernelBatteries::KernelBatteries()
{
    debounce_.setSingleShot(true);
    debounce_.setInterval(75);
    refresh_.setInterval(10000);
    refresh_.setTimerType(Qt::PreciseTimer);
    connect(&debounce_, &QTimer::timeout, this, &KernelBatteries::scan);
    connect(&refresh_, &QTimer::timeout, this, &KernelBatteries::scan);
#ifdef BATTERY_TEST_FIXTURE
    root_ = qEnvironmentVariable("BATTERY_TEST_SYSFS");
    if (root_.isEmpty()) return;
    auto* watcher = new QFileSystemWatcher(this);
    watching_ = watcher->addPath(root_ + "/class/power_supply");
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, &KernelBatteries::schedule);
#else
    root_ = "/sys";
#ifdef BATTERY_UDEV
    // Filter before delivery, so unrelated USB, input and network events do not wake us.
    std::shared_ptr<udev> context(udev_new(), udev_unref);
    if (context) {
        std::shared_ptr<udev_monitor> monitor(udev_monitor_new_from_netlink(context.get(), "udev"),
                                              udev_monitor_unref);
        if (monitor && udev_monitor_filter_add_match_subsystem_devtype(monitor.get(), "power_supply", nullptr) >= 0 &&
            udev_monitor_enable_receiving(monitor.get()) >= 0) {
            auto* listener = new QSocketNotifier(udev_monitor_get_fd(monitor.get()), QSocketNotifier::Read, this);
            connect(listener, &QSocketNotifier::activated, this, [this, context, monitor] {
                while (auto* event = udev_monitor_receive_device(monitor.get())) {
                    const auto name = QByteArray(udev_device_get_sysname(event));
                    if (name == "keychron_mouse" || name.startsWith("hidpp_battery_") ||
                        name.startsWith("ps-controller-battery-") ||
                        headsetSupply(QString::fromUtf8(name)))
                        schedule();
                    udev_device_unref(event);
                }
            });
            watching_ = true;
        }
    }
#endif
#endif
    schedule();
}

void KernelBatteries::schedule()
{
    if (!root_.isEmpty() && !debounce_.isActive()) debounce_.start();
}

std::optional<KernelBatteries::Identity> KernelBatteries::identity(QString native) const
{
    if (root_.isEmpty() || native.isEmpty()) return Identity{};
    const auto name = native.section('/', -1);
    const auto source = identify(root_, name);
    // Reject mirrors of known driver placeholders or quantized variants.
    if (!source) {
        if (headsetSupply(name)) {
            // Keep existing UPower support for unrelated models. The known
            // stepped Nova variants and conflicting Nova 5X layout cannot
            // provide a trustworthy scalar through this driver.
            const auto path = QDir(root_ + "/class/power_supply/" + name).canonicalPath();
            const auto hid = path.section('/', -3, -3);
            static const QRegularExpression unreliable(
                R"(\A0003:1038:(2202|2206|220A|223A|227A|22A4|2253)\.[0-9A-F]+\z)");
            if (unreliable.match(hid).hasMatch()) return std::nullopt;
        }
        return Identity{};
    }
    if (native.startsWith("/devices/")) native.prepend("/sys");
    if (native != name && native != "/sys/class/power_supply/" + name &&
        native != "/sys" + source->path.mid(root_.size())) return Identity{};
    // Apply the same presence and status gates without rereading capacity.
    if (usableStatus(*source).isEmpty()) return std::nullopt;
    return source->identity;
}

void KernelBatteries::setCovered(QSet<QString> covered)
{
    if (covered == covered_) return;
    const bool changedCoverage = (covered_ & candidates_) != (covered & candidates_);
    covered_ = std::move(covered);
    if (changedCoverage) schedule();
}

void KernelBatteries::scan()
{
    QMap<QString, Source> sources;
    QSet<QString> conflicts, paired;
    const QDir supplies(root_ + "/class/power_supply");
    for (const auto& name : supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const auto source = identify(root_, name);
        if (!source) continue;
        const auto& id = source->identity.id;
        if (sources.contains(id)) {
            const auto* old = sources.constFind(id)->logitech;
            const auto* next = source->logitech;
            // Only one cable and one matching paired child may share a serial.
            if (old && next && !paired.contains(id) &&
                (old->paired_product == next->product || next->paired_product == old->product)) {
                paired.insert(id);
                if (old->link == inputs::Link::usb) continue;
            } else conflicts.insert(id);
        }
        sources.insert(id, *source);
    }
    candidates_.clear();
    QVariantMap next;
    bool refresh = !watching_;
    for (const auto& source : std::as_const(sources)) {
        candidates_.insert(source.identity.id);
        if (covered_.contains(source.identity.id) || conflicts.contains(source.identity.id)) continue;
        refresh = true; // Some drivers update their cache without emitting a change event.
        const auto data = readCached(source);
        if (!data.isEmpty()) next.insert(source.identity.id, data);
    }
    if (refresh && !refresh_.isActive()) refresh_.start();
    if (!refresh) refresh_.stop();
    if (readings_ == next) return;
    readings_ = next;
    emit changed();
}
