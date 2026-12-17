#include "atk_experiment/protocol.hpp"

#include <iostream>
#include <numeric>
#include <vector>
#include <string_view>

namespace {

namespace atk = atk_experiment;

// Captured reports are identified separately from synthetic fixtures.
atk::Report synthetic_reply(unsigned char id = 0x08, unsigned char command = 0x04,
                            unsigned char status = 0, unsigned char length = 4,
                            unsigned char percent = 64, unsigned char charging = 1)
{
    atk::Report report{id, command, status, 0, 0, length, percent, charging, 0x0F, 0xC6};
    const auto total = std::accumulate(report.begin(), report.end(), 0U);
    report.back() = static_cast<unsigned char>((0x55U + 256U - (total % 256U)) % 256U);
    return report;
}

bool error_is(std::span<const unsigned char> report, atk::ReplyError expected)
{
    const auto parsed = atk::parse_battery_reply(report);
    const auto* error = std::get_if<atk::ReplyError>(&parsed);
    return error && *error == expected;
}

} // namespace

int main()
{
    int failures = 0;
    const auto require = [&failures](bool passed, std::string_view description) {
        if (!passed) {
            std::cerr << "FAIL: " << description << '\n';
            ++failures;
        }
    };

    constexpr atk::Report expected{0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x49};
    require(atk::build_battery_query() == expected, "exact 17-byte battery query");
    require(atk::valid_checksum(expected), "request sums to 0x55 modulo 256");

    // Real 373b:12cc rev 0503 reply. Bytes beyond the declared length are
    // covered by the checksum but must not be interpreted as voltage.
    constexpr atk::Report observed{0x08, 0x04, 0, 0, 0, 2, 0x46, 0, 0x10, 0x37,
                                   0, 0, 0, 0, 0, 0, 0xBA};
    const auto result = atk::parse_battery_reply(observed);
    const auto* actual = std::get_if<atk::BatteryReading>(&result);
    require(actual && actual->percent == 70 && actual->charging_indicator == 0 &&
                !actual->millivolts, "observed Ghost Extreme+ battery reply");

    // M16.1 captured wireless frames. Only the two declared bytes carry
    // battery data, even though the following bytes varied between polls.
    for (const auto& frame : {
             atk::Report{8, 4, 0, 0, 0, 2, 75, 0, 0x10, 0x0e, 0, 0, 0, 0, 0, 0, 0xde},
             atk::Report{8, 4, 0, 0, 0, 2, 75, 0, 0x10, 0x13, 0, 0, 0, 0, 0, 0, 0xd9}}) {
        const auto value = std::get<atk::BatteryReading>(atk::parse_battery_reply(frame));
        require(value.percent == 75 && !value.millivolts && value.charging_indicator == 0,
                "M16.1 wireless level independent of undeclared bytes");
    }
    // Reconstruct the logged levels and flags. No raw wired packets were saved.
    for (unsigned char level : {85, 90, 95, 80}) {
        const auto flag = static_cast<unsigned char>(level != 80);
        const auto frame = synthetic_reply(8, 4, 0, 2, level, flag);
        const auto value = std::get<atk::BatteryReading>(atk::parse_battery_reply(frame));
        require(value.percent == level && value.charging_indicator == flag && !value.millivolts,
                "preserve device percentage across charge changes");
    }

    auto reply = synthetic_reply();
    const auto parsed = atk::parse_battery_reply(reply);
    const auto* reading = std::get_if<atk::BatteryReading>(&parsed);
    require(reading && reading->percent == 64 && reading->charging_indicator == 1 &&
                reading->millivolts == 4038U,
            "valid synthetic battery reply");
    const auto no_voltage = atk::parse_battery_reply(synthetic_reply(0x08, 0x04, 0, 2, 100, 0));
    reading = std::get_if<atk::BatteryReading>(&no_voltage);
    require(reading && reading->percent == 100 && reading->charging_indicator == 0 &&
                !reading->millivolts,
            "100 percent with no charging indication or voltage");
    const auto zero = atk::parse_battery_reply(synthetic_reply(0x08, 0x04, 0, 2, 0, 0));
    reading = std::get_if<atk::BatteryReading>(&zero);
    require(reading && reading->percent == 0, "zero percent is a reading");
    require(error_is(std::span{reply}.first(16), atk::ReplyError::wrong_size), "truncated reply");
    require(error_is(std::span{reply}.subspan(1), atk::ReplyError::wrong_size), "missing report ID");
    require(error_is(synthetic_reply(0x10), atk::ReplyError::wrong_report_id), "wrong report ID");
    require(!atk::has_battery_identity(synthetic_reply(0x10)), "unrelated report filtered");
    require(error_is(synthetic_reply(0x08, 0x10), atk::ReplyError::wrong_command), "wrong command");
    require(!atk::has_battery_identity(synthetic_reply(0x08, 0x10)), "unrelated command filtered");
    require(error_is(synthetic_reply(0x08, 0x04, 1), atk::ReplyError::error_status), "error status");
    reply.back() ^= 1;
    require(!atk::valid_checksum(reply), "corrupted checksum");
    require(error_is(reply, atk::ReplyError::bad_checksum), "reply checksum enforced");
    require(error_is(synthetic_reply(0x08, 0x04, 0, 1), atk::ReplyError::invalid_length),
            "declared length lacks charging data");
    require(error_is(synthetic_reply(0x08, 0x04, 0, 11), atk::ReplyError::invalid_length),
            "declared length exceeds payload");
    require(error_is(synthetic_reply(0x08, 0x04, 0, 4, 101), atk::ReplyError::invalid_percent),
            "percentage above 100");
    require(error_is(synthetic_reply(0x08, 0x04, 0, 4, 0xFF), atk::ReplyError::invalid_percent),
            "unexpected 0xFF percentage");
    require(error_is(expected, atk::ReplyError::invalid_length), "empty query echo");

    const std::array<unsigned char, 20> descriptor{
        0x06, 0x02, 0xFF, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x08, 0x75,
        0x08, 0x95, 0x10, 0x09, 0x02, 0x81, 0x00, 0x91, 0x00, 0xC0,
    };
    require(atk::supports_battery_collection(descriptor), "verified vendor application collection");
    // Synthetic descriptor matching the independent A9 Plus report collections.
    auto sibling = descriptor;
    sibling[8] = 0x13;
    sibling[12] = 19;
    std::vector<unsigned char> pair(sibling.begin(), sibling.end());
    pair.insert(pair.end(), descriptor.begin(), descriptor.end());
    require(atk::supports_battery_collection(pair, atk::Protocol::v1, true), "A9 Plus sibling");
    require(!atk::supports_battery_collection(pair), "Ghost descriptor policy unchanged");
    pair.insert(pair.end(), descriptor.begin(), descriptor.end());
    require(!atk::supports_battery_collection(pair, atk::Protocol::v1, true), "duplicate 08");
    auto wrong_usage = descriptor;
    wrong_usage[4] = 0x03;
    require(!atk::supports_battery_collection(wrong_usage), "wrong top-level usage");
    auto wrong_page = descriptor;
    wrong_page[1] = 0x05;
    require(!atk::supports_battery_collection(wrong_page), "wrong top-level usage page");
    auto wrong_length = descriptor;
    wrong_length[12] = 0x3F;
    require(!atk::supports_battery_collection(wrong_length), "wrong payload length");
    auto no_output = descriptor;
    no_output[17] = 0xB1;
    require(!atk::supports_battery_collection(no_output), "Feature is not Output");

    return failures == 0 ? 0 : 1;
}
