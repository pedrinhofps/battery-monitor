#pragma once

#include "hid_collection.hpp"
#include "usb_identity.hpp"

#include <algorithm>
#include <array>

namespace battery::headsets {
// See docs/COMPATIBILITY_REVIEW.md#headsets. No vendor-wide fallback.
enum class Protocol { cloud_ii, cloud_iii_s, arctis };
struct Model {
    std::string_view vendor, product, name;
    Protocol protocol;
};
inline constexpr std::array models{
    Model{"03f0", "018b", "HyperX Cloud II Wireless", Protocol::cloud_ii},
    Model{"03f0", "02cc", "HyperX Cloud III S Wireless", Protocol::cloud_iii_s},
    Model{"03f0", "0696", "HyperX Cloud II Wireless", Protocol::cloud_ii},
    Model{"1038", "12b3", "SteelSeries Arctis 1 Wireless", Protocol::arctis},
    Model{"1038", "12b6", "SteelSeries Arctis 1 Xbox", Protocol::arctis},
    Model{"1038", "12d5", "SteelSeries Arctis 7P", Protocol::arctis},
    Model{"1038", "12d7", "SteelSeries Arctis 7X", Protocol::arctis},
};
constexpr auto model_key(const Model& model) { return std::pair{model.vendor, model.product}; }
static_assert(std::ranges::is_sorted(models, {}, model_key));

constexpr const Model* identify(std::string_view vid, std::string_view pid,
                                std::string_view revision, std::string_view interface)
{
    const auto key = std::pair{vid, pid};
    const auto it = std::ranges::lower_bound(models, key, {}, model_key);
    if (it == models.end() || model_key(*it) != key || interface != "03" || revision.size() != 4 ||
        revision.find_first_not_of("0123456789abcdef") != std::string_view::npos) return nullptr;
    return &*it;
}

constexpr hid::Collection collection(Protocol protocol)
{
    switch (protocol) {
    case Protocol::cloud_ii: return {0xff900303, 6, 20, 52};
    case Protocol::cloud_iii_s: return {0x01c00001, 12, 64, 64};
    // The short request uses only two bytes of the output report.
    case Protocol::arctis: return {0xff430202, 6, 8, 2, hid::Collection::Layout::bytes, 64};
    }
    return {};
}
} // namespace battery::headsets
