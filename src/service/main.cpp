#include "system.hpp"
#include "settings.hpp"
#include "notifications.hpp"
#include "autostart.hpp"
#include "tray.hpp"
#include <QJsonDocument>
#include <QDBusConnectionInterface>
#include <QTemporaryDir>
#include "core/native.hpp"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QSocketNotifier>
#include <QTimer>
#include <QVariantMap>

#include <array>
#include <csignal>
#include <sys/signalfd.h>
#include <unistd.h>

namespace {
constexpr auto service = "org.batterymonitor.Service1";
constexpr auto path = "/org/batterymonitor/Monitor1";

QVariantMap describe(const battery::Snapshot& state)
{
    static constexpr std::array connections{"unknown", "absent", "responding", "sleeping"};
    static constexpr std::array charges{"unknown", "not_charging", "charging", "full"};
    static constexpr std::array faults{"none", "timeout", "invalid", "access", "ambiguous",
                                       "incompatible", "transport"};
    static constexpr std::array availability{"unavailable", "current", "stale"};
    const auto& sample = state.sample;
    QVariantMap fields{
        {"Name", QString::fromStdString(state.name)},
        {"Experimental", state.experimental},
        {"Connection", connections.at(static_cast<int>(sample.connection))},
        {"Charge", charges.at(static_cast<int>(sample.charge))},
        {"Fault", faults.at(static_cast<int>(sample.fault))},
        {"Availability", availability.at(static_cast<int>(state.availability))}
    };
    if (sample.percent) fields.insert("Percent", *sample.percent);
    if (state.last_percent) {
        fields.insert("LastPercent", *state.last_percent);
        fields.insert("LastValidMs", qlonglong(std::chrono::duration_cast<std::chrono::milliseconds>(
            state.last_valid.time_since_epoch()).count()));
    }
    fields.insert("Transport", sample.transport == battery::Transport::usb ? "usb" : "wireless");
    fields.insert("Kind", (state.id.starts_with("usb:373b:") || state.id.starts_with("usb:3554:")) ? "mouse" : "headset");
    return fields;
}

class Endpoint final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.batterymonitor.Monitor1")
    Q_PROPERTY(QVariantMap Devices READ devices)
    Q_PROPERTY(QString SettingsJson READ settingsJson)
    Q_PROPERTY(bool AutostartActive READ autostartActive)
public slots:
    QString UpdateSettings(QString expected, QString id, QString patch)
    {
        const auto before = settings_.general();
        auto result = settings_.update(expected, id, patch);
        if (result != "ok") return result;
        QVariantMap changes;
        auto fields = QJsonDocument::fromJson(patch.toUtf8()).object();
        if (id.isEmpty() && (fields.contains("autostart") || fields.contains("reset"))) {
            if (!Autostart::setEnabled(settings_.general()["autostart"].toBool())) {
                settings_.update(settingsJson(), {}, QString::fromUtf8(QJsonDocument(before).toJson()));
                result = "storage";
            }
            changes["AutostartActive"] = autostartActive();
        }
        if (expected != settingsJson()) {
            updateTray();
            changes["SettingsJson"] = settingsJson();
        }
        if (!changes.isEmpty()) publish(changes);
        if (fields.contains("keepLast") || fields.contains("reset")) refresh();
        return result;
    }
    void StopMonitoring()
    {
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    }
public:
    bool autostartActive() const { return Autostart::active(); }
    void updateTray()
    {
        const auto prefs = settings_.general();
        const bool hidden = prefs["close"] == "hide" && !desktopOpen_;
        tray_.configure(prefs["tray"].toBool() || hidden, prefs["language"] == "pt_BR");
    }
    void startSession()
    {
        connect(&desktop_, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
                desktopOpen_ = !owner.isEmpty();
                updateTray();
            });
        desktopOpen_ = QDBusConnection::sessionBus().interface()->isServiceRegistered("org.batterymonitor.Desktop1");
        updateTray();
    }
    QString settingsJson() const { return settings_.json(); }
    explicit Endpoint(battery::Monitor& monitor) : monitor_(monitor)
    {
        timer_.setSingleShot(true);
        timer_.setTimerType(Qt::PreciseTimer);
        connect(&timer_, &QTimer::timeout, this, &Endpoint::refresh);
        connect(&system_, &SystemBatteries::changed, this, [this] {
            monitor_.set_mirrors(system_.mirrors());
            refresh();
        });
        published_ = devices();
    }

    QVariantMap devices() const
    {
        return collect(nullptr);
    }

    void refresh()
    {
        std::optional<battery::Clock::time_point> next;
        auto current = collect(&next);
        timer_.stop();
        if (next) {
            const auto delay = std::chrono::ceil<std::chrono::milliseconds>(*next - battery::Clock::now());
            timer_.start(std::max(delay, std::chrono::milliseconds::zero()));
        }
        QVariantMap changes;
        if (settings_.discover(current)) changes["SettingsJson"] = settingsJson();
        auto absent = system_.confirmedAbsent();
        for (auto it = current.begin(); it != current.end(); ++it) absent.remove(it.key());
        alerts_.observe(current, absent, settings_);
        if (current != published_) {
            published_ = current;
            changes["Devices"] = current;
        }
        if (!changes.isEmpty()) publish(changes);
    }

private:
    Settings settings_;
    Notifications alerts_;
    Tray tray_;
    bool desktopOpen_ = false;
    QDBusServiceWatcher desktop_{"org.batterymonitor.Desktop1", QDBusConnection::sessionBus()};
    void publish(const QVariantMap& changes)
    {
        auto signal = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
        signal << QStringLiteral("org.batterymonitor.Monitor1") << changes << QStringList{};
        QDBusConnection::sessionBus().send(signal);
    }

    QVariantMap collect(std::optional<battery::Clock::time_point>* deadline) const
    {
        QVariantMap result = system_.devices(deadline);
        const bool keep = settings_.device("usb:373b:12cc:0503:01")["keepLast"].toBool();
        for (const auto& state : monitor_.snapshots(keep)) {
            auto fields = describe(state);
            if (keep && state.id == "usb:373b:12cc:0503:01" && state.last_percent && !state.sample.instance.empty() &&
                state.sample.fault == battery::Fault::timeout)
                fields.insert("Retained", true);
            result.insert(QString::fromStdString(state.id), fields);
            if (deadline && state.next_transition && (!*deadline || state.next_transition < *deadline))
                *deadline = state.next_transition;
        }
        return result;
    }
    battery::Monitor& monitor_;
    SystemBatteries system_{QDBusConnection::systemBus(), settings_};
    QTimer timer_;
    QVariantMap published_;
};
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && QByteArray(argv[1]) == "--version") {
        puts("battery-monitor-service " BATTERY_VERSION);
        return 0;
    }
    if (argc != 1 || geteuid() == 0) return 1;
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &mask, nullptr) != 0) return 1;
    const int fd = signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);
    if (fd < 0) return 1;
    QCoreApplication app(argc, argv);
    app.setApplicationVersion(BATTERY_VERSION);
#ifdef BATTERY_TEST_FIXTURE
    QTemporaryDir isolated;
    if (!isolated.isValid()) return 1;
    qputenv("XDG_CONFIG_HOME", qEnvironmentVariable("BATTERY_TEST_HOME", isolated.path()).toUtf8());
#endif
    QSocketNotifier quit(fd, QSocketNotifier::Read);
    QObject::connect(&quit, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
    auto bus = QDBusConnection::sessionBus();
#ifdef BATTERY_TEST_FIXTURE
    battery::Monitor monitor(std::chrono::milliseconds(500), std::chrono::milliseconds(800));
#else
    battery::Monitor monitor;
#endif
    battery::register_receivers(monitor);
    Endpoint endpoint(monitor);
    if (!bus.isConnected() ||
        !bus.registerObject(path, &endpoint, QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots) ||
        !bus.registerService(service)) {
        qCritical() << "Cannot acquire session service (already running or bus unavailable)"
                    << bus.lastError().message();
        return 2;
    }
    if (!bus.connect({}, "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local",
                     "Disconnected", &app, SLOT(quit()))) return 3;
    endpoint.startSession();
    monitor.start(0, [&endpoint] {
        QMetaObject::invokeMethod(&endpoint, &Endpoint::refresh, Qt::QueuedConnection);
    });
    const int result = app.exec();
    bus.send(QDBusMessage::createSignal(path, "org.batterymonitor.Monitor1", "Stopping"));
    monitor.stop();
    bus.unregisterService(service);
    bus.unregisterObject(path);
    quit.setEnabled(false);
    close(fd);
    return result;
}

#include "main.moc"
