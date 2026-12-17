#include "core/native.hpp"
#include "core/usb_identity.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>

namespace battery {
void register_receivers(Monitor& monitor)
{
    const auto* mouse = std::getenv("BATTERY_FIXTURE_MOUSE");
    if (const auto* instance = mouse ? mouse : std::getenv("BATTERY_FIXTURE_HEADSET")) {
        const auto id = mouse ? unit_key("3554", "f507", "native-unit", "") :
                                unit_key("03f0", "018b", "native-unit", "");
        auto provider = std::make_shared<Provider>(Provider{
            id, mouse ? "Pulsar" : "HyperX Cloud II Wireless", [path = std::string(instance)](auto) {
            std::puts("native");
            std::fflush(stdout);
            return Sample{Connection::responding, 79, Charge::unknown, Fault::none, Transport::wireless, path};
        }, true});
        monitor.discover([provider, path = std::string(instance)] {
            std::error_code error;
            if (std::filesystem::read_symlink(path + "/driver", error).filename() != "hid-generic")
                return Monitor::Presence{};
            return Monitor::Presence{{provider->id, {path, provider}}};
        });
        return;
    }
    if (const auto* twins = std::getenv("BATTERY_FIXTURE_TWINS"); twins && *twins) {
        monitor.discover([] {
            Monitor::Presence result;
            for (int n : {0, 89}) {
                const auto id = "usb:373b:1115:" + std::to_string(n);
                result[id] = Monitor::Attachment{id, std::make_shared<Provider>(Provider{
                    id, "ATK A9 Plus", [n](auto) {
                        return Sample{Connection::responding, n, Charge::unknown, Fault::none, Transport::usb};
                    }, true})};
            }
            return result;
        });
        return;
    }
    if (const auto* mode = std::getenv("BATTERY_FIXTURE_STATE");
        mode && (std::string_view(mode) == "atk-retain" || std::string_view(mode) == "atk-restart")) {
        monitor.add({"usb:373b:12cc:0503:01", "ATK fixture",
            [initial = std::string_view(mode) == "atk-retain"](auto) mutable -> Sample {
                if (initial) {
                    initial = false;
                    return {Connection::responding, 0, Charge::not_charging, Fault::none,
                            Transport::wireless, "receiver"};
                }
                return {Connection::unknown, {}, Charge::unknown, Fault::timeout,
                        Transport::wireless, "receiver"};
            }, true});
        return;
    }
    monitor.add({"fixture", "Synthetic", [n = 0](auto) mutable -> Sample {
        std::puts("poll");
        std::fflush(stdout);
        if (const auto* mode = std::getenv("BATTERY_FIXTURE_STATE")) {
            if (std::string_view(mode) == "atk-cycle") {
                // Accelerated, synthetic M16.1 sequence on the isolated test bus.
                switch (++n) {
                case 1: case 4: return {Connection::responding, 75, Charge::not_charging};
                case 2: case 3: return {Connection::unknown, {}, Charge::unknown, Fault::timeout};
                case 5: return {Connection::responding, 95, Charge::charging, Fault::none, Transport::usb};
                case 6: return {Connection::responding, 80, Charge::not_charging};
                case 7: return {Connection::absent, {}};
                default: return {Connection::responding, 73};
                }
            }
            if (std::string_view(mode) == "absent") return {Connection::absent, {}};
            if (std::string_view(mode) == "timeout" && n >= 1)
                return {Connection::unknown, {}, Charge::unknown, Fault::timeout};
        }
        switch (++n) {
        case 1: return {Connection::responding, 0, Charge::charging};
        case 2: return {Connection::unknown, {}, Charge::unknown, Fault::timeout};
        case 3: return {Connection::responding, 72, Charge::not_charging, Fault::none, Transport::usb};
        case 4: return {Connection::absent, {}};
        default: return {Connection::responding, 73};
        }
    }, true});
}
}
