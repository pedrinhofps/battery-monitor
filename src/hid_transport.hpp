#pragma once

#include "mc_protocol.hpp"

#include <chrono>
#include <iosfwd>
#include <string>
#include <string_view>

#include "hid_common.hpp"

struct ProbeResult {
    std::variant<mc::BatteryReading, ProbeFailure> outcome;
    std::string node;
    std::optional<std::chrono::milliseconds> response_time;
};

ProbeResult query_mchose_battery(std::ostream* debug);
