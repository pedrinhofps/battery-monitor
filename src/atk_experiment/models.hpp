#pragma once
#include "protocol.hpp"
#include "hid_collection.hpp"
#include "core/usb_identity.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace atk_experiment {
// Only battery evidence. No identity, wake or setup transactions.
// VID/PID sorted. See docs/DEVICE_COMPATIBILITY.md for evidence per transport.
struct Model {
    std::string_view vendor, product, revision, name;
    Protocol protocol;
    bool wireless;
    bool enabled;
    std::string_view interface_number{};
    bool control_output = false;
};

// Linux hid-pulsar owns these exchanges when bound. The generic fallback
// never queries the paired device ID, so shared IDs get family labels only.
constexpr Model control_mouse(std::string_view vid, std::string_view pid, std::string_view name, bool rf)
{
#ifdef BATTERY_CONTROL_OUTPUT
    constexpr bool enabled = true;
#else
    constexpr bool enabled = false;
#endif
    return {vid, pid, "", name, Protocol::v1, rf, enabled, "01", true};
}

inline constexpr std::array models{
    Model{"3554", "f505", "0109", "VXE R1 Pro (4K)", Protocol::v1, true, true},
    control_mouse("3554", "f507", "Pulsar", false),
    control_mouse("3554", "f508", "Pulsar", true),
    control_mouse("3554", "f509", "Pulsar", true),
    control_mouse("3554", "f57c", "Kysona M600", true),
    control_mouse("3554", "f57d", "Kysona M600", false),
    Model{"3554", "f58a", "0109", "VXE R1 Pro (1K)", Protocol::v1, true, true},
    control_mouse("3554", "f58c", "VXE R1 Pro (1K)", false),
    Model{"3554", "f58f", "0315", "VXE R1 SE+", Protocol::v1, false, true, "01"},
    Model{"373b", "1017", "0218", "ATK X1 Pro Max", Protocol::v1, false, true, "01"},
    Model{"373b", "1040", "0215", "ATK MAD R+ (8K)", Protocol::v1, true, true},
    control_mouse("373b", "1085", "VXE R1 SE+", true),
    Model{"373b", "10c9", "", "NearLink (shared)", Protocol::v1, true, false},
    Model{"373b", "1115", "", "ATK A9 Plus", Protocol::v1, false, true},
    Model{"373b", "11b6", "0303", "ATK A9 Ultimate", Protocol::v1, false, true},
    Model{"373b", "11d9", "0301", "ATK A9 Ultimate", Protocol::v1, true, true},
    Model{"373b", "11dc", "0800", "ATK A9 Pro Max 2.0", Protocol::v2, true, true},
    Model{"373b", "1216", "0800", "NK NANO (shared)", Protocol::v2, true, false},
    Model{"373b", "1224", "", "ATK A9 Plus NK", Protocol::v2, false, false},
    Model{"373b", "124c", "", "VXE R1 NK", Protocol::v2, false, true},
    Model{"373b", "1263", "0800", "ATK A9 Plus 2.0", Protocol::v2, false, true},
    Model{"373b", "1264", "0800", "ATK A9 Pro Max 2.0", Protocol::v2, false, true},
    Model{"373b", "1300", "", "ATK A9 Plus NK", Protocol::v2, false, false},
    Model{"373b", "1337", "", "ATK A9 Plus 3.0 NK", Protocol::v2, false, false},
    Model{"373b", "134f", "", "ATK A9 Plus 3.0 NK", Protocol::v2, false, false},
};

constexpr auto model_key(const Model& m) { return std::pair{m.vendor, m.product}; }
static_assert(std::ranges::is_sorted(models, {}, model_key));

constexpr const Model* identify(std::string_view vendor, std::string_view product, std::string_view revision)
{
    const auto key = std::pair{vendor, product};
    const auto it = std::ranges::lower_bound(models, key, {}, model_key);
    if (it == models.end() || model_key(*it) != key || !it->enabled ||
        (!it->revision.empty() && revision != it->revision) || revision.size() != 4 ||
        revision.find_first_not_of("0123456789abcdef") != std::string_view::npos) return nullptr;
    return &*it;
}

inline bool matches_descriptor(const Model& model, std::span<const unsigned char> descriptor)
{
    if (model.control_output)
        return hid::matches(descriptor, {0xff020002, report_id, report_size, report_size,
                                         hid::Collection::Layout::vendor_bytes});
    return supports_battery_collection(descriptor, model.protocol, model.product == "1115");
}

// Stable local key, not authentication. Never publish a raw serial or sysfs path.
inline std::string unit_key(const Model& model, const std::string& serial, const std::string& port)
{
    // Only the documented cable/receiver pairs share a model key.
    auto pid = model.product;
    if (!serial.empty()) {
        if (pid == "f508" || pid == "f509") pid = "f507";
        if (pid == "f57d") pid = "f57c";
        if (pid == "f58c") pid = "f58a";
        if (pid == "1085") return battery::unit_key("3554", "f58f", serial, port);
    }
    if (pid == "11d9") pid = "11b6";
    if (pid == "11dc") pid = "1264";
    return battery::unit_key(model.vendor, pid, serial, port);
}

} // namespace atk_experiment
