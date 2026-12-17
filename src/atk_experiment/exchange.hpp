#pragma once

#include "transport.hpp"

#include <algorithm>

namespace atk_experiment {

// Called only after discovery and verification of the opened descriptor.
inline Result exchange(const std::string& node, const Report& query, auto read, auto write)
{
    using Clock = std::chrono::steady_clock;
    using InputBuffer = std::array<unsigned char, report_size + 1>;
    constexpr auto reply_timeout = std::chrono::milliseconds{3000};
    auto fail = [&](std::string_view message, ProbeError error) {
        return Result{ProbeFailure{error, message}, node};
    };

    // A queued reply predating this write cannot satisfy the new request.
    // Bound the drain even when the interface is continuously active.
    InputBuffer input{};
    constexpr int drain_limit = 64;
    for (int i = 0; i < drain_limit; ++i) {
        const int count = read(input, 0);
        if (count == 0) break;
        if (count < 0 || i + 1 == drain_limit)
            return fail("Cannot clear pending input", ProbeError::communication_error);
    }
    if (write(query) != static_cast<int>(query.size()))
        return fail("Incomplete battery write", ProbeError::communication_error);

    const auto start = Clock::now();
    const auto deadline = start + reply_timeout;
    bool invalid = false;
    auto now = start;
    while (now < deadline) {
        const auto wait = std::chrono::ceil<std::chrono::milliseconds>(deadline - now);
        const int count = read(input, static_cast<int>(wait.count()));
        now = Clock::now();
        if (count < 0 || static_cast<std::size_t>(count) > input.size())
            return fail("Battery read failed", ProbeError::communication_error);
        if (!count || now > deadline) break;
        const auto bytes = std::span{input}.first(static_cast<std::size_t>(count));
        if (!has_battery_identity(bytes)) continue;
        auto parsed = parse_battery_reply(bytes);
        if (auto* reading = std::get_if<BatteryReading>(&parsed)) {
            Result result{*reading, node, {}, now - start};
            std::ranges::copy(bytes, result.packet.begin());
            return result;
        }
        invalid = true;
    }
    if (invalid) return fail("Invalid battery reply", ProbeError::invalid_response);
    return fail("No battery reply within 3000 ms", ProbeError::timeout);
}

} // namespace atk_experiment
