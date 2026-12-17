#include "hid_collection.hpp"

#include <array>
#include <optional>
#include <vector>

bool hid::matches(std::span<const unsigned char> descriptor, Collection expected)
{
    const bool vendor_only = expected.layout == Collection::Layout::vendor_bytes;
    const bool byte_data = vendor_only || expected.layout == Collection::Layout::bytes;
    struct ReportGlobals {
        std::uint32_t usage_page = 0;
        std::uint32_t size = 0;
        std::uint32_t count = 0;
        std::uint32_t id = 0;
    };
    ReportGlobals globals;
    std::vector<ReportGlobals> stack;
    std::optional<std::uint32_t> usage;
    std::size_t depth = 0;
    bool target_collection = false;
    bool found = false;
    bool sibling = false;
    bool uses_target = false, uses_13 = false;
    std::uint64_t input_bits = 0;
    std::uint64_t output_bits = 0;
    constexpr std::array<std::size_t, 4> item_sizes{0, 1, 2, 4};
    if (!expected.id || expected.input < 2 || expected.output < 2) return false;
    const auto input_limit = (expected.input - 1ULL) * 8;
    const auto output_min = (expected.output - 1ULL) * 8;
    const auto output_limit = expected.max_output ? (expected.max_output - 1ULL) * 8 : output_min;

    for (std::size_t pos = 0; pos < descriptor.size();) {
        const auto prefix = descriptor[pos++];
        if (prefix == 0xFE) {
            if (byte_data) return false;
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
        for (std::size_t index = 0; index < size; ++index) {
            value |= static_cast<std::uint32_t>(descriptor[pos++]) << (index * 8);
        }

        const auto tag = prefix & 0xFC;
        if (vendor_only) {
            // Local 32-bit usages carry their own page. Check every usage,
            // including ranges and nested collections, before discarding it.
            if (tag == 0x04 && (value < 0xff00 || value > 0xffff)) return false;
            if (tag == 0x08 || tag == 0x18 || tag == 0x28) {
                const auto page = size == 4 ? value >> 16 : globals.usage_page;
                if (!size || page < 0xff00) return false;
            }
        }
        switch (tag) {
        case 0x04: // Usage Page
            globals.usage_page = value;
            break;
        case 0x74: // Report Size
            globals.size = value;
            break;
        case 0x84: // Report ID
            if (size != 1 || value == 0) {
                return false;
            }
            globals.id = value;
            break;
        case 0x94: // Report Count
            globals.count = value;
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
        case 0x08: // Usage
            if (!usage) {
                usage = size == 4 ? value : (globals.usage_page << 16) | value;
            }
            break;
        case 0xA0: // Collection
            // A hidraw handle receives every input on its interface. Never
            // accept a mixed keyboard/pointer interface for control mice.
            if (vendor_only && depth == 0 && (!usage || (*usage >> 16) < 0xff00 || value != 1))
                return false;
            if (depth == 0 && value == 1 && usage == expected.usage) {
                target_collection = true;
                uses_target = uses_13 = false;
            }
            ++depth;
            break;
        case 0xC0: // End Collection
            if (depth == 0) {
                return false;
            }
            if (--depth == 0) {
                if (target_collection) {
                    // A9 Plus also exposes an independent FF02:0002 report 13.
                    if (uses_target && !uses_13 && !found) found = true;
                    else if (expected.layout == Collection::Layout::compx_with_report_13 &&
                             uses_13 && !uses_target && !sibling) sibling = true;
                    else return false;
                }
                target_collection = false;
            }
            break;
        case 0x80: // Input
        case 0x90: // Output
            if (vendor_only && (!depth || !globals.id || globals.usage_page < 0xff00)) return false;
            if (!byte_data && target_collection && globals.id == 0x13) uses_13 = true;
            if (globals.id == expected.id) {
                if (byte_data && (globals.size != 8 || !size || (value & 1))) return false;
                uses_target = true;
                const auto bits = std::uint64_t{globals.size} * globals.count;
                auto& total = tag == 0x80 ? input_bits : output_bits;
                if (!target_collection || bits == 0 || bits > (tag == 0x80 ? input_limit : output_limit) - total) {
                    return false;
                }
                total += bits;
            }
            break;
        }
        if ((prefix & 0x0C) == 0) {
            usage.reset(); // Local usage applies only to the next main item.
        }
    }

    return found && depth == 0 && stack.empty() &&
           input_bits == input_limit && output_bits >= output_min && output_bits % 8 == 0;
}
