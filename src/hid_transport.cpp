#include "hid_transport.hpp"

#include <hidapi.h>

#include <cerrno>
#include <cstdint>
#include <iomanip>
#include <filesystem>
#include <memory>
#include <ostream>
#include <vector>

#include <unistd.h>

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr unsigned short vendor_id = 0x3837;
constexpr unsigned short product_id = 0x6011;
constexpr int usb_interface = 3;
constexpr auto reply_timeout = 400ms;
constexpr int drain_limit = 32;

bool is_target_interface(const hid_device_info& info)
{
    return info.vendor_id == vendor_id && info.product_id == product_id &&
           info.bus_type == HID_API_BUS_USB && info.interface_number == usb_interface;
}

bool permission_error(int error)
{
    return error == EACCES || error == EPERM;
}

bool supports_battery_report(std::span<const unsigned char> descriptor)
{
    // HID global items apply to later main items, including across collections.
    struct Globals {
        std::uint32_t report_size = 0;
        std::uint32_t report_count = 0;
        std::uint32_t report_id = 0;
    };
    Globals globals;
    std::vector<Globals> stack;
    constexpr auto required_bits = (mc::report_size - 1) * 8;
    std::uint64_t input_bits = 0;
    std::uint64_t output_bits = 0;
    constexpr std::array<std::size_t, 4> item_sizes{0, 1, 2, 4};

    for (std::size_t pos = 0; pos < descriptor.size();) {
        const auto prefix = descriptor[pos++];
        if (prefix == 0xFE) { // Long item with a size and tag byte.
            if (descriptor.size() - pos < 2 || descriptor[pos] > descriptor.size() - pos - 2) {
                return false;
            }
            pos += std::size_t{descriptor[pos]} + 2;
            continue;
        }

        const auto size = item_sizes[prefix & 0x03];
        if (size > descriptor.size() - pos) {
            return false;
        }
        std::uint32_t value = 0;
        for (std::size_t byte = 0; byte < size; ++byte) {
            value |= static_cast<std::uint32_t>(descriptor[pos++]) << (byte * 8);
        }

        switch (prefix & 0xFC) {
        case 0x74: // Report Size
            globals.report_size = value;
            break;
        case 0x84: // Report ID
            if (size != 1 || value == 0) {
                return false;
            }
            globals.report_id = value;
            break;
        case 0x94: // Report Count
            globals.report_count = value;
            break;
        case 0xA4: // Push
            stack.push_back(globals);
            break;
        case 0xB4: // Pop
            if (stack.empty()) {
                return false;
            }
            globals = stack.back();
            stack.pop_back();
            break;
        case 0x80: // Input
        case 0x90: // Output
            if (globals.report_id == mc::report_id) {
                const auto bits = static_cast<std::uint64_t>(globals.report_size) *
                                  globals.report_count;
                auto& total = (prefix & 0xFC) == 0x80 ? input_bits : output_bits;
                if (bits == 0 || bits > required_bits - total) {
                    return false;
                }
                total += bits;
            }
            break;
        }
    }
    return stack.empty() && input_bits == required_bits && output_bits == required_bits;
}

void debug_report(std::ostream& out, std::string_view label, std::string_view node,
                  std::span<const unsigned char> report)
{
    const auto flags = out.flags();
    const auto fill = out.fill();
    out << '[' << node << "] " << label << ' ' << report.size() << " bytes:";
    out << std::hex << std::setfill('0');
    for (const auto byte : report) {
        out << ' ' << std::setw(2) << static_cast<unsigned int>(byte);
    }
    out.flags(flags);
    out.fill(fill);
    out << '\n';
}

} // namespace

ProbeResult query_mchose_battery(std::ostream* debug)
{
    std::string node;
    const auto fail = [&node](ProbeError error, std::string_view message) {
        return ProbeResult{ProbeFailure{error, message}, node, std::nullopt};
    };

    auto target = hid::discover(vendor_id, product_id, is_target_interface);
    if (auto* error = std::get_if<ProbeFailure>(&target))
        return fail(error->error, error->message);
    node = std::get<std::string>(target);

    // Discard a reply from a removed receiver, even if its hidraw number was reused.
    const auto instance = [&] {
        std::error_code error;
        return std::filesystem::canonical(std::filesystem::path("/sys/class/hidraw") /
                                          std::filesystem::path(node).filename() / "device", error);
    };
    const auto original = instance();
    if (original.empty()) return fail(ProbeError::incompatible, "Missing HID instance");

    errno = 0;
    const hid::Device
        device{hid_open_path(node.c_str()), hid_close};
    if (!device) {
        const int open_error = errno;
        if (permission_error(open_error) ||
            (::access(node.c_str(), R_OK | W_OK) == -1 && permission_error(errno))) {
            return fail(ProbeError::permission, "Read/write access to the receiver is denied");
        }
        return fail(ProbeError::communication_error, "Cannot open the receiver HID interface");
    }

    const auto* opened = hid_get_device_info(device.get());
    if (!opened) {
        return fail(ProbeError::communication_error, "Cannot identify the opened HID interface");
    }
    if (!is_target_interface(*opened)) {
        return fail(ProbeError::incompatible, "Opened HID interface no longer matches the receiver");
    }

    std::array<unsigned char, HID_API_MAX_REPORT_DESCRIPTOR_SIZE> descriptor{};
    const int descriptor_size = hid_get_report_descriptor(device.get(), descriptor.data(),
                                                          descriptor.size());
    if (descriptor_size < 0 || static_cast<std::size_t>(descriptor_size) > descriptor.size()) {
        return fail(ProbeError::communication_error, "Cannot read the HID report descriptor");
    }
    const auto descriptor_bytes = std::span{descriptor}.first(static_cast<std::size_t>(descriptor_size));
    if (!supports_battery_report(descriptor_bytes)) {
        return fail(ProbeError::incompatible, "Expected 64-byte Input and Output reports for ID 0x55");
    }

    // Read one extra byte so oversized reports cannot be accepted as 64 bytes.
    std::array<unsigned char, mc::report_size + 1> report{};
    int discarded = 0;
    while (discarded < drain_limit) {
        const int count = hid_read_timeout(device.get(), report.data(), report.size(), 0);
        if (count == 0) {
            break;
        }
        if (count < 0) {
            return fail(ProbeError::communication_error, "Cannot clear queued receiver reports");
        }
        ++discarded;
    }
    if (discarded == drain_limit) {
        return fail(ProbeError::communication_error, "Receiver input queue did not clear");
    }

    const auto query = mc::build_battery_query();
    if (debug) {
        debug_report(*debug, "TX", node, query);
    }
    const auto start = Clock::now();
    if (instance() != original) return fail(ProbeError::incompatible, "Receiver replaced before query");
    const auto written = hid_write(device.get(), query.data(), query.size());
    if (written != static_cast<int>(query.size())) {
        return fail(ProbeError::communication_error, "Battery query write failed or was incomplete");
    }

    const auto deadline = start + reply_timeout;
    auto now = Clock::now();
    bool malformed_reply = false;
    while (now < deadline) {
        const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(deadline - now);
        const int received = hid_read_timeout(device.get(), report.data(), report.size(),
                                              static_cast<int>(remaining.count()));
        now = Clock::now();
        if (received < 0 || static_cast<std::size_t>(received) > report.size()) {
            return fail(ProbeError::communication_error, "Cannot read from the receiver");
        }
        if (received == 0) {
            break;
        }

        const auto packet = std::span{report}.first(static_cast<std::size_t>(received));
        const auto reply = mc::parse_battery_reply(packet);
        if (const auto* reading = std::get_if<mc::BatteryReading>(&reply)) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start);
            if (debug) {
                debug_report(*debug, "RX", node, packet);
                *debug << "Response time: " << elapsed.count() << " ms\n";
            }
            if (instance() != original) return fail(ProbeError::incompatible, "Receiver replaced during query");
            return {*reading, node, elapsed};
        }
        malformed_reply |= std::get<mc::ReplyError>(reply) == mc::ReplyError::malformed_reply;
    }

    if (debug) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start);
        *debug << "Elapsed without an accepted reply: " << elapsed.count() << " ms\n";
    }
    if (malformed_reply) {
        return fail(ProbeError::invalid_response, "Malformed MC reply and no valid battery response");
    }
    return fail(ProbeError::timeout, "No battery response within 400 ms");
}
