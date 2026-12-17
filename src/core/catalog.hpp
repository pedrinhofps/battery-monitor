#pragma once

#include <array>
#include <algorithm>
#include <span>
#include <utility>
#include <string_view>

namespace battery {
// Passive USB ancestry for deduplication only. Never authorizes opening a HID node.
struct NativeTarget {
    std::string_view vendor, product, revision, interface_number, logical_id;
};

inline constexpr auto atk_id = "usb:373b:12cc:0503:01";
inline constexpr auto mchose_id = "usb:3837:6011:03";

inline constexpr std::array native_targets{
    NativeTarget{"373b", "128a", "0520", "01", atk_id},
    NativeTarget{"373b", "12cc", "0503", "01", atk_id},
    NativeTarget{"3837", "6011", "", "03", mchose_id},
};

constexpr auto usb_key(const NativeTarget& target)
{
    return std::pair{target.vendor, target.product};
}
static_assert(std::ranges::is_sorted(native_targets, {}, usb_key));

constexpr const NativeTarget* native_target(std::string_view vendor, std::string_view product,
                                            std::string_view revision,
                                            std::span<const NativeTarget> catalog = native_targets)
{
    const auto key = std::pair{vendor, product};
    auto it = std::ranges::lower_bound(catalog, key, {}, usb_key);
    for (; it != catalog.end() && usb_key(*it) == key; ++it)
        if (it->revision.empty() || it->revision == revision) return &*it;
    return nullptr;
}
} // namespace battery
