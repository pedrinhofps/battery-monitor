#pragma once

#include <cstdint>
#include <span>

namespace hid {
// Combined usage page/usage. Sizes include the numbered report byte.
struct Collection {
    std::uint32_t usage;
    unsigned char id;
    unsigned input, output;
    enum class Layout { bytes, vendor_bytes, compx, compx_with_report_13 } layout = Layout::bytes;
    unsigned max_output = 0; // Optional upper bound for a documented short request.
};

bool matches(std::span<const unsigned char> descriptor, Collection expected);
} // namespace hid
