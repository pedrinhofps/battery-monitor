#pragma once
#include <algorithm>
#include <array>
#include <string_view>

namespace battery::headsets {
// Cached power_supply only. Never selects an endpoint for a HID request.
struct Cached {
    std::string_view vendor, product, name;
};
inline constexpr std::array cached{
    Cached{"1038","12b6","SteelSeries Arctis 1 Xbox"},
    Cached{"1038","2258","SteelSeries Arctis Nova 7X Gen 2"},
    Cached{"1038","227e","SteelSeries Arctis Nova 7 Gen 2"},
    Cached{"1038","229e","SteelSeries Arctis Nova 7X Gen 2"},
    Cached{"1038","22a1","SteelSeries Arctis Nova 7"},
    Cached{"1038","22a5","SteelSeries Arctis Nova 7X"},
    Cached{"1038","22a7","SteelSeries Arctis Nova 7P"},
    Cached{"1038","22a9","SteelSeries Arctis Nova 7 Diablo IV"},
    Cached{"1038","22ad","SteelSeries Arctis Nova 7X Gen 2"},
    Cached{"1b1c","0a0c","Corsair Void Wireless"},
    Cached{"1b1c","0a14","Corsair Void Pro Wireless"},
    Cached{"1b1c","0a16","Corsair Void Pro Wireless"},
    Cached{"1b1c","0a1a","Corsair Void Pro Wireless"},
    Cached{"1b1c","0a2b","Corsair Void Wireless"},
    Cached{"1b1c","0a51","Corsair Void Elite Wireless"},
    Cached{"1b1c","0a55","Corsair Void Elite Wireless"},
    Cached{"1b1c","0a75","Corsair Void Elite Wireless"},
    Cached{"1b1c","1b23","Corsair Void Wireless"},
    Cached{"1b1c","1b25","Corsair Void Wireless"},
    Cached{"1b1c","1b27","Corsair Void Wireless"},
};
constexpr auto cache_key(const Cached& entry) { return std::pair{entry.vendor, entry.product}; }
static_assert(std::ranges::is_sorted(cached, {}, cache_key));
constexpr const Cached* cached_model(std::string_view vendor, std::string_view product)
{
    const auto key = std::pair{vendor, product};
    auto it = std::ranges::lower_bound(cached, key, {}, cache_key);
    return it != cached.end() && cache_key(*it) == key ? &*it : nullptr;
}
} // namespace battery::headsets
