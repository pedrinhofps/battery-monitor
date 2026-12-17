#pragma once

#include "headsets.hpp"
#include "monitor.hpp"

namespace battery::headsets {
// Only these fixed requests can reach the transport. Both HyperX formats
// echo the entire prefix. Arctis has no separate charge query.
template<class Read, class Write>
Sample exchange(Protocol protocol, std::stop_token token, Read read, Write write)
{
    using namespace std::chrono;
    using Bytes = std::span<const unsigned char>;
    const auto spec = collection(protocol);
    if (!spec.id) return {Connection::unknown, {}, Charge::unknown, Fault::incompatible};
    const auto deadline = Clock::now() + milliseconds(1000);
    std::array<unsigned char, 65> reply{}; // One extra byte detects oversized input.
    auto request = [&](Bytes prefix) -> Fault {
        std::array<unsigned char, 64> frame{};
        std::ranges::copy(prefix, frame.begin());
        if (token.stop_requested()) return Fault::transport;
        if (Clock::now() >= deadline) return Fault::timeout;
        if (write(Bytes(frame).first(spec.output)) != int(spec.output)) return Fault::transport;
        for (int i = 0; i < 8; ++i) {
            if (token.stop_requested()) return Fault::transport;
            const auto left = ceil<milliseconds>(deadline - Clock::now()).count();
            if (left <= 0) return Fault::timeout;
            const int n = read(reply, int(left));
            if (token.stop_requested() || n < 0) return Fault::transport;
            if (n == 0 || Clock::now() >= deadline) return Fault::timeout;
            if (reply[0] != spec.id) continue;
            if (n != int(spec.input) || !std::ranges::equal(prefix, Bytes(reply).first(prefix.size())))
                return Fault::invalid;
            return Fault::none;
        }
        return Fault::invalid;
    };
    const auto fail = [](Fault fault) { return Sample{Connection::unknown, {}, Charge::unknown, fault}; };
    if (protocol == Protocol::arctis) {
        constexpr unsigned char status[]{6, 0x12};
        if (auto error = request(status); error != Fault::none) return fail(error);
        if (reply[2] == 1) return {Connection::absent, {}};
        if (reply[2] != 3 || reply[3] > 100) return fail(Fault::invalid);
        return {Connection::responding, reply[3]};
    }
    constexpr unsigned char level_ii[]{6, 0xff, 0xbb, 2}, charge_ii[]{6, 0xff, 0xbb, 3};
    constexpr unsigned char level_s[]{12, 2, 3, 1, 0, 6}, charge_s[]{12, 2, 3, 1, 0, 0x48};
    const bool cloud_ii = protocol == Protocol::cloud_ii;
    if (auto error = request(cloud_ii ? Bytes(level_ii) : Bytes(level_s)); error != Fault::none)
        return fail(error);
    const int level = reply[cloud_ii ? 7 : 6];
    if (!cloud_ii && level == 255) return {Connection::absent, {}};
    if (level > 100) return fail(Fault::invalid);
    if (auto error = request(cloud_ii ? Bytes(charge_ii) : Bytes(charge_s)); error != Fault::none)
        return fail(error);
    const auto flag = reply[cloud_ii ? 4 : 6];
    // Unconfirmed flags (including 02) cannot establish full charge.
    return {Connection::responding, level, flag == 1 ? Charge::charging :
        flag == 0 ? Charge::not_charging : Charge::unknown};
}
} // namespace battery::headsets
