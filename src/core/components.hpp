#pragma once

#include "monitor.hpp"

namespace battery {
// Independent, source-reported levels. Missing components have no implied value.
struct Component {
    Availability availability = Availability::unavailable;
    std::optional<int> percent;
    Charge charge = Charge::unknown;
    std::optional<Clock::time_point> last_valid;

    bool valid() const
    {
        if (availability == Availability::unavailable)
            return !percent && !last_valid && charge == Charge::unknown;
        return percent && *percent >= 0 && *percent <= 100 && last_valid &&
               (availability == Availability::current || charge == Charge::unknown);
    }
};
// A source can explicitly mark a reading as cached. Never retain its charge flag.
inline Component component(int level, Charge charge, Clock::time_point now,
                           std::optional<Clock::duration> cached_age = {})
{
    if (level < 0 || level > 100) return {};
    if (!cached_age) return {Availability::current, level, charge, now};
    if (*cached_age < Clock::duration::zero() || *cached_age >= std::chrono::seconds(60))
        return {};
    return {Availability::stale, level, Charge::unknown, now - *cached_age};
}

using Components = std::map<std::string, Component>;
} // namespace battery
