#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <variant>

namespace atk_experiment {

inline constexpr std::size_t report_size = 17;
inline constexpr unsigned char report_id = 0x08;
inline constexpr unsigned char battery_command = 0x04;
using Report = std::array<unsigned char, report_size>;

struct BatteryReading {
    unsigned int percent;
    unsigned char charging_indicator;
    std::optional<unsigned int> millivolts;
};

enum class ReplyError {
    wrong_size,
    wrong_report_id,
    wrong_command,
    error_status,
    bad_checksum,
    invalid_length,
    invalid_percent,
};

Report build_battery_query();
bool valid_checksum(std::span<const unsigned char> report);
bool has_battery_identity(std::span<const unsigned char> report);
std::variant<BatteryReading, ReplyError> parse_battery_reply(std::span<const unsigned char> report);
enum class Protocol { v1, v2 };
bool supports_battery_collection(std::span<const unsigned char> descriptor, Protocol protocol = Protocol::v1,
                                 bool allow_report_13 = false);

} // namespace atk_experiment
