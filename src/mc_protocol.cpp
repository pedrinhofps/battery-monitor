#include "mc_protocol.hpp"

// MC framing and battery fields follow mchosectl (MIT). See docs/REFERENCES.md.
namespace mc {
namespace {

constexpr unsigned char magic = 0xAA;
constexpr unsigned char version = 0x01;
constexpr unsigned char battery_type_high = 0x00;
constexpr unsigned char battery_type_low = 0x01;
constexpr unsigned char battery_command = 0x0B;
constexpr std::size_t command_offset = 7;
constexpr std::size_t body_offset = command_offset + 1;

unsigned char checksum(std::span<const unsigned char> report, std::size_t end)
{
    if (report[3] != 1) { // Flags other than 1 use a zero checksum.
        return 0;
    }
    unsigned char value = 0;
    for (const auto byte : report.subspan(3, end - 3)) {
        value ^= byte;
    }
    return value;
}

} // namespace

Report build_battery_query()
{
    Report report{report_id, magic, version, 0x00, 0x01,
                  battery_type_high, battery_type_low, battery_command};
    report[body_offset] = checksum(report, body_offset);
    return report;
}

BatteryReply parse_battery_reply(std::span<const unsigned char> report)
{
    if (report.empty() || report.front() != report_id) {
        return ReplyError::unrelated_report;
    }
    if (report.size() < body_offset) {
        return ReplyError::malformed_reply;
    }
    if (report[1] != magic || report[2] != version) {
        return ReplyError::malformed_reply;
    }
    if (report[5] != battery_type_high || report[6] != battery_type_low ||
        report[command_offset] != battery_command) {
        return ReplyError::unrelated_report;
    }

    // The declared length includes the command, followed by the body.
    const auto length = report[4];
    const auto end = command_offset + length;
    if (report.size() != report_size || length < 3 || end >= report.size() ||
        report[end] != checksum(report, end)) {
        return ReplyError::malformed_reply;
    }
    if (report[body_offset] == 0) {
        return BatteryReading{BatteryState::sleep, std::nullopt};
    }

    const auto value = report[body_offset + 1];
    const int percent = value & 0x7F;
    if (percent > 100) {
        return ReplyError::malformed_reply;
    }
    const auto state = (value & 0x80) ? BatteryState::charging : BatteryState::discharging;
    return BatteryReading{state, percent};
}

} // namespace mc
