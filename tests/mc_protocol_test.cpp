#include "mc_protocol.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

namespace {

// Full synthetic reports. The first two valid prefixes reproduce M01
// observations, and their trailing bytes are fixture data.
mc::Report synthetic_reply(unsigned char awake, unsigned char level, unsigned char checksum)
{
    return {0x55, 0xAA, 0x01, 0x01, 0x03, 0x00, 0x01, 0x0B, awake, level, checksum};
}

bool reading_is(const mc::BatteryReply& reply, mc::BatteryState state, std::optional<int> percent)
{
    const auto* reading = std::get_if<mc::BatteryReading>(&reply);
    return reading && reading->state == state && reading->percent == percent;
}

bool error_is(const mc::BatteryReply& reply, mc::ReplyError error)
{
    const auto* actual = std::get_if<mc::ReplyError>(&reply);
    return actual && *actual == error;
}

} // namespace

int main()
{
    using mc::BatteryState;
    using mc::ReplyError;
    using mc::parse_battery_reply;

    int failures = 0;
    const auto expect = [&failures](bool pass, std::string_view scenario) {
        if (!pass) {
            std::cerr << "FAIL: " << scenario << '\n';
            ++failures;
        }
    };

    const auto query = mc::build_battery_query();
    constexpr std::array<unsigned char, 9> query_frame{
        0x55, 0xAA, 0x01, 0x00, 0x01, 0x00, 0x01, 0x0B, 0x00,
    };
    expect(query.size() == 64 &&
               std::ranges::equal(std::span{query}.first(query_frame.size()), query_frame) &&
               std::ranges::all_of(std::span{query}.subspan(query_frame.size()),
                                   [](unsigned char byte) { return byte == 0; }),
           "battery command and zero padding across a 64-byte report");
    expect(error_is(parse_battery_reply(query), ReplyError::malformed_reply),
           "the request is not a battery response");

    const auto sixty = synthetic_reply(0x01, 0x3C, 0x35);
    expect(reading_is(parse_battery_reply(sixty), BatteryState::discharging, 60), "60% valid");
    expect(reading_is(parse_battery_reply(synthetic_reply(0x00, 0xFF, 0xF7)),
                      BatteryState::sleep, std::nullopt), "sleep takes precedence over 0xFF");
    expect(reading_is(parse_battery_reply(synthetic_reply(0x01, 0xBC, 0xB5)),
                      BatteryState::charging, 60), "charging uses bit 7");
    expect(reading_is(parse_battery_reply(synthetic_reply(0x01, 0x00, 0x09)),
                      BatteryState::discharging, 0), "0% valid while awake");
    expect(reading_is(parse_battery_reply(synthetic_reply(0x01, 0x64, 0x6D)),
                      BatteryState::discharging, 100), "100% without the charging bit");
    expect(reading_is(parse_battery_reply(synthetic_reply(0x01, 0xE4, 0xED)),
                      BatteryState::charging, 100), "100% with the charging bit");
    expect(error_is(parse_battery_reply(synthetic_reply(0x01, 0xE5, 0xEC)),
                    ReplyError::malformed_reply), "101% invalid even with the charging bit");
    expect(error_is(parse_battery_reply(synthetic_reply(0x01, 0xFF, 0xF6)),
                    ReplyError::malformed_reply), "0xFF invalid while awake");

    expect(error_is(parse_battery_reply(std::span{sixty}.first(10)), ReplyError::malformed_reply),
           "report truncated before the checksum");
    expect(error_is(parse_battery_reply(std::span{sixty}.first(11)), ReplyError::malformed_reply),
           "historical prefix has the whole MC frame and still lacks the complete HID report");
    expect(error_is(parse_battery_reply(synthetic_reply(0x01, 0x3C, 0x34)),
                    ReplyError::malformed_reply), "invalid checksum");

    auto packet = sixty;
    packet[0] = 0x4D;
    expect(error_is(parse_battery_reply(packet), ReplyError::unrelated_report), "different report ID");
    packet = sixty;
    packet[2] = 0x02;
    expect(error_is(parse_battery_reply(packet), ReplyError::malformed_reply), "invalid MC version");
    packet = sixty;
    packet[6] = 0x04;
    packet[10] = 0x30;
    expect(error_is(parse_battery_reply(packet), ReplyError::unrelated_report), "different type");
    packet = sixty;
    packet[7] = 0x0D;
    packet[10] = 0x33;
    expect(error_is(parse_battery_reply(packet), ReplyError::unrelated_report), "different command");
    packet = sixty;
    packet[6] = 0x04;
    packet[7] = 0x22;
    packet[10] = 0x19;
    expect(error_is(parse_battery_reply(packet), ReplyError::unrelated_report),
           "spontaneous battery notification is not the solicited reply");
    packet = sixty;
    packet[4] = 0xFF;
    expect(error_is(parse_battery_reply(packet), ReplyError::malformed_reply),
           "declared length exceeds report bounds");
    packet = sixty;
    packet[3] = 0x00;
    packet[10] = 0x00;
    packet[11] = 0xAA;
    expect(reading_is(parse_battery_reply(packet), BatteryState::discharging, 60),
           "zero checksum with flag 0 and padding outside the MC frame");
    packet[10] = 0x01;
    expect(error_is(parse_battery_reply(packet), ReplyError::malformed_reply),
           "nonzero checksum with flag 0 is invalid");

    return failures == 0 ? 0 : 1;
}
