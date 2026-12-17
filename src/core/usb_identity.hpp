#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace battery {
// Stable local key, not authentication. Never publish a raw serial or sysfs path.
inline std::string unit_key(std::string_view vendor, std::string_view product,
                            const std::string& serial, const std::string& port)
{
    const auto identity = serial.empty() ? "port:" + port : "serial:" + serial;
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : identity) hash = (hash ^ byte) * 1099511628211ULL;
    return "usb:" + std::string(vendor) + ":" + std::string(product) + ":" + std::to_string(hash);
}
} // namespace battery
