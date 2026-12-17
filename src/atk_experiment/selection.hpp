#pragma once

#include "transport.hpp"

namespace atk_experiment {

struct Candidate {
    std::string node;
    std::string serial;
    bool wired = false;
    std::string instance{};
};
using Discovery = std::variant<Candidate, ProbeFailure>;

inline Discovery select_target(const Discovery& receiver, const Discovery& cable)
{
    const auto* wireless = std::get_if<Candidate>(&receiver);
    const auto* wired = std::get_if<Candidate>(&cable);
    if (!wired && std::get<ProbeFailure>(cable).error != ProbeError::absent) return cable;
    if (!wireless && std::get<ProbeFailure>(receiver).error != ProbeError::absent) return receiver;
    if (wired && wireless && (wired->serial.empty() || wired->serial != wireless->serial))
        return ProbeFailure{ProbeError::ambiguous, "Cannot associate ATK mouse and receiver"};
    return wired ? cable : receiver;
}

// Recheck a vanished HID instance without writing to a replacement in this poll.
// Only a fresh absence of both endpoints justifies a disconnect notification.
inline Result poll_target(auto discover, auto query, auto still_present)
{
    const auto selected = discover();
    if (const auto* error = std::get_if<ProbeFailure>(&selected)) return {*error, {}};
    const auto& candidate = std::get<Candidate>(selected);
    auto result = query(candidate);
    result.wired = candidate.wired;
    if (still_present(candidate)) {
        result.instance = candidate.instance;
        return result;
    }

    const auto current = discover();
    if (const auto* error = std::get_if<ProbeFailure>(&current)) return {*error, {}};
    const auto& replacement = std::get<Candidate>(current);
    if (candidate.wired != replacement.wired) {
        if (candidate.serial.empty() || candidate.serial != replacement.serial)
            return {ProbeFailure{ProbeError::ambiguous, "Cannot verify ATK handoff"}, {}};
        return {Handoff{}, replacement.node, {}, {}, replacement.wired};
    }
    // Discard the old sample even if the kernel reused the same hidraw path.
    return {ProbeFailure{ProbeError::incompatible, "ATK identity changed during query"},
            replacement.node, {}, {}, replacement.wired};
}

} // namespace atk_experiment
