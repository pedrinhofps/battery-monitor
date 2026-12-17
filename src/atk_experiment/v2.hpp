#pragma once

#include "transport.hpp"

#include <numeric>
#include <stop_token>

// Battery-only CompX FF05. See docs/COMPATIBILITY_REVIEW.md and LICENSE-atk-control.txt.
namespace atk_experiment::v2 {
using Frame = std::array<unsigned char, 64>;
enum class Field : unsigned char { level = 7, charge = 15 };

constexpr Frame request(Field field, bool wireless)
{
    Frame frame{8, 0, 0x72, 2, 0, static_cast<unsigned char>(wireless),
                static_cast<unsigned char>(field), 1};
    frame[1] = static_cast<unsigned char>(std::accumulate(frame.begin() + 2, frame.end(), 0U));
    return frame;
}

struct Payload {
    unsigned char value;
    std::optional<unsigned> millivolts;
};

enum class Error { unrelated, invalid, timeout, transport };
using Reply = std::variant<Payload, Error>;

inline Reply parse(std::span<const unsigned char> bytes, Field field)
{
    // Some receivers return 3b 00 even when the request target is 1.
    // Neither those bytes nor the padding are a documented reply checksum.
    if (bytes.size() < 6 || bytes[0] != 8 || bytes[1] != 0x72 ||
        bytes[2] == 0x73 || bytes[5] != static_cast<unsigned char>(field)) return Error::unrelated;
    if (bytes.size() != 64 || bytes[2] != 0 || bytes[4] != 0) return Error::invalid;
    if (field == Field::charge)
        return bytes[6] == 1 ? Reply{Payload{bytes[7], {}}} : Reply{Error::invalid};
    if ((bytes[6] != 1 && bytes[6] != 3) || bytes[7] > 100) return Error::invalid;
    Payload result{bytes[7], {}};
    if (bytes[6] == 3) {
        const unsigned mv = bytes[8] + 256U * bytes[9];
        if (mv >= 1000 && mv <= 6000) result.millivolts = mv;
    }
    return result;
}

inline std::variant<BatteryReading, Error> exchange(bool wireless, std::stop_token stop,
                                                     auto read, auto write)
{
    using namespace std::chrono;
    using Clock = steady_clock;
    const auto query = [&](Field field) -> Reply {
        std::array<unsigned char, 65> buffer{};
        for (int i = 0; ; ++i) {
            if (stop.stop_requested() || i == 64) return Error::transport;
            const int n = read(buffer, 0);
            if (n < 0) return Error::transport;
            if (!n) break;
        }
        if (stop.stop_requested() || write(request(field, wireless)) != 64) return Error::transport;
        const auto deadline = Clock::now() + milliseconds(700);
        while (!stop.stop_requested()) {
            const auto remaining = ceil<milliseconds>(deadline - Clock::now()).count();
            if (remaining <= 0) break;
            const int n = read(buffer, static_cast<int>(remaining));
            if (n < 0 || n > int(buffer.size())) return Error::transport;
            if (!n || Clock::now() > deadline) break;
            auto reply = parse(std::span{buffer}.first(n), field);
            if (auto* error = std::get_if<Error>(&reply); error && *error == Error::unrelated) continue;
            return reply;
        }
        return Error::timeout;
    };
    auto level = query(Field::level);
    if (auto* error = std::get_if<Error>(&level)) return *error;
    const auto value = std::get<Payload>(level);
    BatteryReading reading{value.value, 0xff, value.millivolts};
    auto charge = query(Field::charge);
    if (auto* flag = std::get_if<Payload>(&charge)) {
        if (flag->value == 1 || flag->value == 0x3b) reading.charging_indicator = 1;
        if (flag->value == 0) reading.charging_indicator = 0;
    }
    return reading;
}
} // namespace atk_experiment::v2
