// No Qt or hardware. Exit after 32 observations per provider at production cadence.
#include "core/monitor.hpp"
#include <chrono>
#include <cstdio>

int main()
{
    using namespace battery;
    Monitor monitor;
    for (const char* id : {"a", "b"})
        monitor.add({id, id, [](auto) { return Sample{Connection::responding, 68}; }});
    monitor.start(32);
    std::puts("ready");
    std::fflush(stdout);
    if (!monitor.wait_for_round(32, std::chrono::seconds(320))) return 1;
    monitor.stop();
    for (const auto& state : monitor.snapshots())
        if (state.sequence != 32 || state.sample.percent != 68) return 2;
}
