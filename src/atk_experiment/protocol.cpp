#include "hid_collection.hpp"
#include "protocol.hpp"

#include <cstdint>
#include <numeric>
#include <vector>

// V1 framing follows atk-control. See docs/LICENSE-atk-control.txt.
namespace atk_experiment {
namespace {

constexpr unsigned int checksum_total = 0x55;


unsigned int byte_sum(std::span<const unsigned char> bytes)
{
    return std::accumulate(bytes.begin(), bytes.end(), 0U) & 0xFFU;
}

} // namespace

Report build_battery_query()
{
    Report report{report_id, battery_command};
    report.back() = static_cast<unsigned char>((checksum_total - byte_sum(report)) & 0xFFU);
    return report;
}

bool valid_checksum(std::span<const unsigned char> report)
{
    return report.size() == report_size && byte_sum(report) == checksum_total;
}

bool has_battery_identity(std::span<const unsigned char> report)
{
    return report.size() >= 2 && report[0] == report_id && report[1] == battery_command;
}

std::variant<BatteryReading, ReplyError> parse_battery_reply(std::span<const unsigned char> report)
{
    if (report.size() != report_size) {
        return ReplyError::wrong_size;
    }
    if (report[0] != report_id) {
        return ReplyError::wrong_report_id;
    }
    if (report[1] != battery_command) {
        return ReplyError::wrong_command;
    }
    if (report[2] != 0) {
        return ReplyError::error_status;
    }
    if (!valid_checksum(report)) {
        return ReplyError::bad_checksum;
    }
    if (report[5] < 2 || report[5] > 10) {
        return ReplyError::invalid_length;
    }
    if (report[6] > 100) {
        return ReplyError::invalid_percent;
    }

    std::optional<unsigned int> millivolts;
    if (report[5] >= 4) {
        const auto value = (static_cast<unsigned int>(report[8]) << 8) | report[9];
        if (value != 0) {
            millivolts = value;
        }
    }
    return BatteryReading{report[6], report[7], millivolts};
}

bool supports_battery_collection(std::span<const unsigned char> descriptor, Protocol protocol,
                                 bool allow_report_13)
{
    const bool v1 = protocol == Protocol::v1;
    const unsigned size = v1 ? report_size : 64;
    using Layout = hid::Collection::Layout;
    return hid::matches(descriptor, {v1 ? 0xFF020002u : 0xFF050001u, report_id, size, size,
                                     allow_report_13 ? Layout::compx_with_report_13 : Layout::compx});
}

} // namespace atk_experiment
