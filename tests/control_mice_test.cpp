// Synthetic descriptors and exchanges. No opened device, even for positive matches.
#include "atk_experiment/exchange.hpp"
#include "atk_experiment/models.hpp"
#include "core/discovery.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using namespace atk_experiment;
using Bytes = std::vector<unsigned char>;

void check(bool ok)
{
    if (!ok) throw std::logic_error("control mouse validation failed");
}

int main()
{
    const Bytes descriptor{6,2,255,9,2,0xa1,1,0x85,8,0x95,16,0x75,8,0x91,2,0x81,2,0xc0};
    char pattern[] = "/tmp/battery-control-XXXXXX";
    const fs::path root = mkdtemp(pattern);
    struct Cleanup { fs::path path; ~Cleanup() { fs::remove_all(path); } } cleanup{root};
    const auto nodes = root / "class";
    int number = 0;
    auto add = [&](const Model& m, std::string serial, const Bytes& layout,
                   std::string iface = "01", std::string driver = "hid-generic") {
        const auto index = std::to_string(++number);
        const auto usb = root / index;
        const auto interface = usb / "interface";
        const auto hid = interface / "0003:fixture";
        const auto node = nodes / ("hidraw" + index);
        fs::create_directories(hid);
        fs::create_directories(node);
        fs::create_directory_symlink(hid, node / "device");
        fs::create_symlink("/drivers/" + driver, hid / "driver");
        std::ofstream(usb / "idVendor") << m.vendor;
        std::ofstream(usb / "idProduct") << m.product;
        std::ofstream(usb / "bcdDevice") << (m.revision.empty() ? "0100" : m.revision);
        std::ofstream(usb / "serial") << serial;
        std::ofstream(interface / "bInterfaceNumber") << iface;
        std::ofstream(hid / "report_descriptor").write(reinterpret_cast<const char*>(layout.data()), layout.size());
        return hid;
    };
    int profiles = 0;
    for (const auto& m : models) {
        if (!m.control_output) continue;
        ++profiles;
        check(m.interface_number == "01" && m.protocol == Protocol::v1);
        check(!identify(m.vendor, m.product, "1") && !identify(m.vendor, m.product, "zzzz"));
        check(matches_descriptor(m, descriptor));
        auto corrupt = descriptor;
        for (int i : {1, 4, 8, 10, 12, 14, 16}) {
            corrupt[i] ^= 1;
            check(!matches_descriptor(m, corrupt));
            corrupt = descriptor;
        }
        for (unsigned char usage : {2, 6}) {
            auto mixed = descriptor;
            mixed.insert(mixed.end(), {5,1,9,usage,0xa1,1,0x85,1,0x81,2,0xc0});
            check(!matches_descriptor(m, mixed));
            // A 32-bit local Usage can override the vendor page without
            // changing the global page at the Input item.
            mixed = descriptor;
            mixed.insert(mixed.end() - 1, {0x85,1,0x0b,usage,0,1,0,0x81,2});
            check(!matches_descriptor(m, mixed));
        }
        auto range = descriptor;
        range.insert(range.end() - 1, {0x85,1,0x1b,4,0,7,0,0x2b,5,0,7,0,0x81,2});
        check(!matches_descriptor(m, range));
        auto nested = descriptor;
        nested.insert(nested.end() - 1, {5,1,9,6,0xa1,0,6,2,255,0x85,1,0x81,2,0xc0});
        check(!matches_descriptor(m, nested));
        add(m, "wrong", descriptor, "02");
        add(m, "bound", descriptor, "01", "pulsar");
        add(m, "ok-" + std::to_string(profiles), descriptor);
    }
    check(profiles == 7 && !identify("3554", "f5d5", "0100") && !identify("373b", "1216", "0800"));
#ifdef BATTERY_CONTROL_OUTPUT
    check(battery::scan_hidraw(nodes).size() == 7);
    const auto& rf = *identify("3554", "f508", "0100");
    const auto& cable = *identify("3554", "f507", "0100");
    const auto id = unit_key(rf, "same", "port1");
    check(id == unit_key(cable, "same", "port2") && id != unit_key(cable, "other", "port1"));
    check(unit_key(rf, "", "port") != unit_key(cable, "", "port"));
    check(unit_key(*identify("373b", "1085", "0100"), "pair", "") ==
          unit_key(*identify("3554", "f58f", "0315"), "pair", ""));
    check(unit_key(*identify("3554", "f58c", "0100"), "pair", "") ==
          unit_key(*identify("3554", "f58a", "0109"), "pair", ""));
    auto receiver = add(rf, "same", descriptor);
    check(battery::scan_hidraw(nodes).at(id).instance == receiver);
    auto wired = add(cable, "same", descriptor);
    check(battery::scan_hidraw(nodes).at(id).instance == wired);
    fs::remove(nodes / ("hidraw" + std::to_string(number)) / "device");
    check(battery::scan_hidraw(nodes).at(id).instance == receiver);
    add(rf, "same", descriptor);
    auto conflict = battery::scan_hidraw(nodes).at(id);
    check(conflict.instance.empty() && conflict.provider->poll({}).fault == battery::Fault::ambiguous);
#else
    check(battery::scan_hidraw(nodes).empty());
#endif

    for (int level : {0, 100, 101, 255, -1}) {
        Report reply{8,4,0,0,0,2,static_cast<unsigned char>(level),1};
        reply.back() = static_cast<unsigned char>(0x55 - 8 - 4 - 2 - level - 1);
        int writes = 0, reads = 0;
        const auto result = exchange("mock", build_battery_query(), [&](auto& bytes, int timeout) {
            if (!timeout || reads++ || level < 0) return 0;
            std::ranges::copy(reply, bytes.begin());
            return int(reply.size());
        }, [&](const Report& query) {
            Report expected{8,4};
            expected.back() = 0x49;
            check(query == expected);
            ++writes;
            return int(expected.size());
        });
        check(writes == 1);
        if (level < 0 || level > 100)
            check(std::get<ProbeFailure>(result.outcome).error ==
                  (level < 0 ? ProbeError::timeout : ProbeError::invalid_response));
        else {
            const auto reading = std::get<BatteryReading>(result.outcome);
            check(int(reading.percent) == level && reading.charging_indicator == 1);
        }
    }
}
