#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <variant>

namespace mc {

inline constexpr unsigned char report_id = 0x55;
inline constexpr std::size_t report_size = 64;
using Report = std::array<unsigned char, report_size>;

enum class BatteryState { discharging, charging, sleep };

struct BatteryReading {
    BatteryState state;
    std::optional<int> percent;
};

enum class ReplyError { unrelated_report, malformed_reply };
using BatteryReply = std::variant<BatteryReading, ReplyError>;

Report build_battery_query();
BatteryReply parse_battery_reply(std::span<const unsigned char> report);

} // namespace mc
