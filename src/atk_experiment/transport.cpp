#include "exchange.hpp"
#include "selection.hpp"

#include <hidapi.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>

namespace {

namespace fs = std::filesystem;
namespace atk = atk_experiment;

constexpr unsigned short vendor_id = 0x373B;
constexpr unsigned short receiver_id = 0x12CC;
constexpr unsigned short cable_id = 0x128A;
constexpr int usb_interface = 1;
using Descriptor = std::array<unsigned char, HID_API_MAX_REPORT_DESCRIPTOR_SIZE>;

template<bool wired>
bool matches_target(const hid_device_info& info)
{
    return info.vendor_id == vendor_id && info.product_id == (wired ? cable_id : receiver_id) &&
           info.release_number == (wired ? 0x0520 : 0x0503) && info.interface_number == usb_interface &&
           info.bus_type == HID_API_BUS_USB;
}

fs::path sysfs_device(std::string_view node)
{
    std::error_code error;
    const auto device = fs::canonical(fs::path{"/sys/class/hidraw"} / fs::path{node}.filename() /
                                      "device", error);
    if (error) {
        return {};
    }
    const auto driver = fs::read_symlink(device / "driver", error);
    if (error || driver.filename() != "hid-generic") {
        return {};
    }
    return device;
}

atk::Discovery discover(bool wired)
{
    auto target = hid::discover(vendor_id, wired ? cable_id : receiver_id,
                                wired ? matches_target<true> : matches_target<false>);
    if (auto* error = std::get_if<ProbeFailure>(&target)) return *error;
    const auto& node = std::get<std::string>(target);
    const auto device = sysfs_device(node);
    if (device.empty())
        return ProbeFailure{ProbeError::incompatible, "ATK HID instance unavailable"};
    std::ifstream file(device.parent_path().parent_path() / "serial");
    std::string serial;
    std::getline(file, serial);
    return atk::Candidate{node, serial, wired, device.string()};
}

atk::Result inspect(const atk::Candidate& candidate, bool execute)
{
    const auto& node = candidate.node;
    auto fail = [&](std::string_view message, ProbeError error = ProbeError::incompatible) {
        return atk::Result{ProbeFailure{error, message}, node};
    };
    const auto sys_device = sysfs_device(node);
    if (sys_device != candidate.instance) {
        return fail("Inspection failed: expected a hid-generic hidraw node.");
    }

    std::ifstream descriptor_file(sys_device / "report_descriptor", std::ios::binary);
    Descriptor cached{};
    descriptor_file.read(reinterpret_cast<char*>(cached.data()),
                         static_cast<std::streamsize>(cached.size()));
    if (descriptor_file.bad() || descriptor_file.gcount() <= 0) {
        return fail("Inspection failed: cannot read the cached HID descriptor.");
    }
    const auto cached_bytes = std::span{cached}.first(static_cast<std::size_t>(descriptor_file.gcount()));
    if (!atk::supports_battery_collection(cached_bytes)) {
        return fail("Inspection failed: expected FF02:0002 with 17-byte Input and Output ID 08.");
    }
    if (::access(node.c_str(), R_OK | W_OK) != 0) {
        return fail("Inspection failed: read/write access to the selected hidraw node is required.", ProbeError::permission);
    }

    const hid::Device device{hid_open_path(node.c_str()), hid_close};
    if (!device) {
        return fail("Inspection failed: cannot open the selected hidraw node.", ProbeError::communication_error);
    }
    const auto* opened = hid_get_device_info(device.get());
    const auto matches = candidate.wired ? matches_target<true> : matches_target<false>;
    if (!opened || !matches(*opened) || !opened->path || node != opened->path ||
        sysfs_device(node) != sys_device) {
        return fail("Inspection failed: opened HID identity changed or could not be verified.");
    }

    Descriptor opened_descriptor{};
    const int size = hid_get_report_descriptor(device.get(), opened_descriptor.data(),
                                               opened_descriptor.size());
    if (size <= 0 || static_cast<std::size_t>(size) > opened_descriptor.size() ||
        !std::ranges::equal(cached_bytes, std::span{opened_descriptor}.first(static_cast<std::size_t>(size)))) {
        return fail("Inspection failed: opened HID descriptor differs from the verified descriptor.");
    }

    const auto query = atk::build_battery_query();
    if (!atk::has_battery_identity(query) || !atk::valid_checksum(query)) {
        return fail("Inspection failed: candidate query has an invalid size, identity or checksum.");
    }
    if (!execute) return {atk::Inspection{}, node};
    return atk::exchange(node, query,
        [&](auto& input, int timeout) {
            return hid_read_timeout(device.get(), input.data(), input.size(), timeout);
        },
        [&](const auto& output) {
            return hid_write(device.get(), output.data(), output.size());
        });
}

} // namespace

atk::Result atk::probe(bool execute)
{
    auto receiver = discover(false);
    if (auto* error = std::get_if<ProbeFailure>(&receiver)) return {*error, {}};
    return inspect(std::get<Candidate>(receiver), execute);
}

atk::Result atk::monitor_battery()
{
    return poll_target(
        [] { return select_target(discover(false), discover(true)); },
        [](const Candidate& candidate) { return inspect(candidate, true); },
        [](const Candidate& candidate) { return sysfs_device(candidate.node) == candidate.instance; });
}
