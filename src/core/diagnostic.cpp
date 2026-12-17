#include "native.hpp"

#include <array>
#include <iostream>
#include <string_view>

using namespace std::chrono_literals;

int main(int argc, char** argv)
{
    if (argc != 2 || std::string_view(argv[1]) != "--three-rounds") {
        std::cerr << "Use --three-rounds for three scheduled battery checks per receiver.\n";
        return 1;
    }
    battery::Monitor monitor;
    battery::register_receivers(monitor);
    monitor.start(3);
    constexpr std::array connections{"unknown", "absent", "responding", "sleeping"};
    constexpr std::array charges{"unknown", "not_charging", "charging", "full"};
    constexpr std::array faults{"none", "timeout", "invalid", "access", "ambiguous",
                                "incompatible", "transport"};
    constexpr std::array availability{"unavailable", "current", "stale"};
    for (std::size_t round = 1; round <= 3; ++round) {
        if (!monitor.wait_for_scan(round, 15s)) {
            std::cerr << "Round deadline exceeded\n";
            return 2;
        }
        for (const auto& state : monitor.snapshots()) {
            const auto& s = state.sample;
            std::cout << state.sequence << " " << state.name << " " << state.id
                      << " connection=" << connections.at(static_cast<int>(s.connection))
                      << " battery=" << (s.percent ? std::to_string(*s.percent) + "%" : "n/a")
                      << " last=" << (state.last_percent ? std::to_string(*state.last_percent) + "%" : "n/a")
                      << " charge=" << charges.at(static_cast<int>(s.charge))
                      << " reading=" << availability.at(static_cast<int>(state.availability))
                      << " fault=" << faults.at(static_cast<int>(s.fault)) << std::endl;
        }
    }
    monitor.stop();
}
