#include <QCoreApplication>
#include <QDBusConnection>
#include <QVariantMap>
#include <chrono>
#include "../src/service/settings.hpp"
#include <QDBusMessage>

class Demo final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.batterymonitor.Monitor1")
    Q_PROPERTY(QVariantMap Devices READ devices)
    Q_PROPERTY(QString SettingsJson READ json)
    Settings settings_{true};
public slots:
    QString UpdateSettings(QString expected, QString id, QString patch)
    {
        auto result = settings_.update(expected,id,patch);
        if (result=="ok") {
            auto msg = QDBusMessage::createSignal("/org/batterymonitor/Monitor1",
                "org.freedesktop.DBus.Properties","PropertiesChanged");
            msg << QStringLiteral("org.batterymonitor.Monitor1") << QVariantMap{{"SettingsJson",json()}} << QStringList{};
            QDBusConnection::sessionBus().send(msg);
        }
        return result;
    }
public:
    Demo() {
        settings_.discover(devices(true));
        const auto scenario = QCoreApplication::arguments().value(1);
        if (scenario == "personal" || scenario == "wired")
            settings_.update(json(), "usb:3837:6011:03", R"({"move":-1})");
    }
    QString json() const { return settings_.json(); }
    QVariantMap devices() const { return devices(false); }
    QVariantMap devices(bool initial) const
    {
        using namespace std::chrono;
        const auto scenario = QCoreApplication::arguments().value(1);
        if (scenario == "empty") return {};
        QVariantMap result;
        auto add = [&](QString id, QString name, QString kind, QString link, int value, QString charge) {
            result.insert(id, QVariantMap{{"Name",name},{"Kind",kind},{"Transport",link},
                {"Percent",value},{"Availability","current"},{"Charge",charge},
                {"Connection","responding"},{"Fault","none"},{"Experimental",false}});
        };
        if (scenario == "personal" || scenario == "wired") {
            add("usb:3837:6011:03", "MCHOSE V9 Pro 2", "headset", "wireless", 82, "not_charging");
            const QString ghost = "usb:373b:12cc:0503:01";
            add(ghost, "ATK Ghost Extreme+", "mouse", scenario == "wired" ? "usb" : "wireless", 70, "charging");
            auto mouse = result[ghost].toMap();
            mouse["Experimental"] = true;
            result[ghost] = mouse;
            return result;
        }
        if (scenario == "headsets") {
            add("usb:03f0:018b:1", "HyperX Cloud II Wireless", "headset", "wireless", 82, "not_charging");
            add("usb:03f0:02cc:2", "HyperX Cloud III S Wireless", "headset", "wireless", 47, "charging");
            add("usb:1038:12d7:3", "SteelSeries Arctis 7X", "headset", "wireless", 12, "unknown");
            add("usb:1038:227e:4", "SteelSeries Arctis Nova 7 Gen 2", "headset", "wireless", 64, "not_charging");
            add("usb:1b1c:0a51:5", "Corsair Void Elite Wireless", "headset", "wireless", 100, "full");
            for (auto it = result.begin(); it != result.end(); ++it) {
                auto row = it.value().toMap();
                row["Experimental"] = true;
                it.value() = row;
            }
            return result;
        }
        if (scenario == "inputs" || scenario == "parts" || scenario == "generic" || scenario == "mixed" || scenario == "pairs" || scenario == "singleBud") {
            if (scenario == "inputs") {
                add("a", "Logitech MX Keys", "keyboard", "wireless", 86, "not_charging");
                add("b", "Keychron M6 8K", "mouse", "usb", 54, "charging");
                add("c", "Razer BlackWidow V3 Mini HyperSpeed", "keyboard", "wireless", 12, "not_charging");
                add("d", "VXE R1 SE+", "mouse", "wireless", 100, "not_charging");
                for (auto it = result.begin(); it != result.end(); ++it) {
                    auto row = it.value().toMap();
                    row["Experimental"] = true;
                    it.value() = row;
                }
            }
            if (scenario == "generic") {
                add("a", "Logitech MX Keys Mini", "keyboard", "system", 88, "not_charging");
                add("b", "Razer Viper Ultimate", "mouse", "system", 56, "charging");
                auto razer = result["b"].toMap();
                razer["Experimental"] = true;
                result["b"] = razer;
                add("ps:pad", "Sony DualSense", "gamepad", "bluetooth", 35, "not_charging");
                add("speaker", "JBL Flip 6", "speaker", "bluetooth", 12, "unknown");
            }
            if (scenario == "mixed") {
                add("1","ATK Ghost Extreme+","mouse","wireless",85,"not_charging");
                add("z","MCHOSE V9 Pro 2","headset","wireless",73,"not_charging");
                add("zz","Keychron K3","keyboard","bluetooth",14,"unknown");
            }
            const int count = scenario == "pairs" ? 2 : 1;
            for (int i = 0; i < count; ++i) {
                const QString parent = i ? "bt:second" : "bt:fixture";
                for (const auto& part : {QStringLiteral("Left"), QStringLiteral("Right"), QStringLiteral("Case")}) {
                    if (scenario == "singleBud" && part != "Right") continue;
                    if (i && part == "Case") continue;
                    const auto id = parent + "/" + part.toLower();
                    add(id, "AirPods Pro 3 · " + part, "headset", "bluetooth",
                        scenario == "parts" ? (part == "Left" ? 72 : part == "Right" ? 0 : 89) :
                        (part == "Left" ? 85 : part == "Right" ? 82 : 64) - i * 50,
                        part == "Right" ? "charging" : "not_charging");
                    auto entry = result[id].toMap();
                    entry["ParentId"] = parent;
                    entry["Component"] = part.toLower();
                    if (scenario == "parts" && part == "Case") {
                        entry["LastValidMs"] = qlonglong(duration_cast<milliseconds>(
                            steady_clock::now().time_since_epoch()).count() - 12000);
                        entry["Availability"] = "stale";
                        entry["LastPercent"] = entry.take("Percent");
                        entry["Charge"] = "unknown";
                    }
                    result[id] = entry;
                }
            }
            return result;
        }
        if (scenario == "twins") {
            add("usb:373b:1115:112","ATK A9 Plus","mouse","usb",0,"charging");
            add("usb:373b:1115:113","ATK A9 Plus","mouse","usb",89,"not_charging");
            return result;
        }
        add("1","MCHOSE V9 Pro 2","headset","wireless",84,"not_charging");
        add("2","ATK Ghost Extreme+","mouse","wireless",13,"unknown");
        add("3","Keychron K3","keyboard","bluetooth",4,"unknown");
        add("4","Studio Buds","headset","bluetooth",57,"charging");
        auto mouse = result["2"].toMap();
        mouse["Experimental"] = true;
        if (!initial && scenario == "usb") mouse["Transport"] = "usb";
        result["2"] = mouse;
        if (!initial && (scenario == "stale" || scenario == "sleep" || scenario == "expiry")) {
            mouse["Availability"] = "stale";
            mouse["LastPercent"] = mouse.take("Percent");
            mouse["LastValidMs"] = qlonglong(duration_cast<milliseconds>(
                steady_clock::now().time_since_epoch()).count() - (scenario == "expiry" ? 58600 : 16000));
            mouse["Connection"] = scenario == "sleep" ? "sleeping" : "unknown";
            mouse["Fault"] = scenario == "sleep" ? "none" : "timeout";
            result["2"] = mouse;
        }
        return result;
    }
};

int main(int argc,char** argv)
{
    QCoreApplication app(argc,argv);
    Demo demo;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/org/batterymonitor/Monitor1", &demo, QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots)
        || !bus.registerService(app.arguments().contains("--panel") ? "org.batterymonitor.Service1" : "org.batterymonitor.Demo1")) return 1;
    return app.exec();
}
#include "demo.moc"
