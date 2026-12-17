#pragma once
#include "protocol.hpp"
#include "../hid_common.hpp"
#include <chrono>

namespace atk_experiment {
struct Inspection {};
struct Handoff {};
struct Result {
    std::variant<Inspection, BatteryReading, ProbeFailure, Handoff> outcome;
    std::string node;
    Report packet{};
    std::chrono::duration<double, std::milli> latency{};
    bool wired = false;
    std::string instance{};
};
Result probe(bool execute);
Result monitor_battery();
}
