#include "core/monitor.hpp"

#include <atomic>
#include <future>
#include <stdexcept>

using namespace battery;
using namespace std::chrono_literals;

int main()
{
    Monitor monitor(15ms);
    std::atomic<int> calls = 0, scans = 0;
    std::atomic<bool> cancelled = false;
    monitor.add({"a", "Twin", [&](std::stop_token token) {
        if (++calls == 1) {
            std::condition_variable_any cv;
            std::mutex mutex;
            std::unique_lock lock(mutex);
            cv.wait_for(lock, token, 1s, [] { return false; });
            cancelled = token.stop_requested();
            return Sample{Connection::responding, 99};
        }
        return Sample{Connection::responding, 12};
    }});
    monitor.add({"b", "Twin", [](auto) { return Sample{Connection::responding, 37}; }});
    monitor.discover([&]() -> Monitor::Presence {
        switch (++scans) {
        case 1: return {{"unknown", "x"}};
        case 2: return {{"a", "old"}, {"b", "other"}};
        case 3: return {{"b", "other"}};
        case 4: throw std::runtime_error("discovery");
        default: return {{"a", "replacement"}, {"b", "other"}};
        }
    });
    monitor.start(6);
    if (!monitor.wait_for_scan(6, 2s)) return 1;
    monitor.stop();
    const auto states = monitor.snapshots();
    if (states.size() != 2 || calls != 3 || !cancelled ||
        states[0].sample.percent != 12 || states[1].sample.percent != 37) return 2;

    Monitor source;
    int queries = 0;
    source.add({"mouse", "Twin", [&](auto) {
        ++queries;
        return Sample{Connection::responding, 33};
    }});
    source.discover([] { return Monitor::Presence{{"mouse", "hid-a"}}; });
    auto run = [&](int round, std::string instance, Clock::duration age, int percent) {
        Sample sample{Connection::responding, percent, Charge::charging,
                      Fault::none, Transport::usb, instance};
        source.set_mirrors({{"mouse", {sample, Clock::now() + age}}});
        source.start(1);
        if (!source.wait_for_round(round, 1s)) throw std::runtime_error("missing round");
        source.stop();
        return source.snapshots().at(0).sample.percent;
    };
    if (run(1, "hid-a", 10s, 0) != 0 || queries ||
        run(2, "hid-b", 10s, 45) != 33 || run(3, "hid-a", -1s, 90) != 33 ||
        run(4, "hid-a", 10s, 101) != 33 || queries != 3) return 3;

    // Same USB port and logical ID, new kernel HID instance between scans.
    // This provider (like MCHOSE) has no per-sample instance token.
    Monitor swapped;
    bool replacement = false;
    bool inherited = false;
    swapped.discover([&] {
        return Monitor::Presence{{"same-port", replacement ? "1-2/0003:synthetic.002" :
                                                            "1-2/0003:synthetic.001"}};
    });
    swapped.add({"same-port", "Twin", [&](auto) {
        if (!replacement) return Sample{Connection::responding, 87};
        inherited = swapped.snapshots(true).at(0).availability != Availability::unavailable;
        return Sample{Connection::unknown, {}, Charge::unknown, Fault::timeout};
    }});
    for (int i = 0; i < 2; ++i) {
        replacement = i == 1;
        swapped.start(1);
        if (!swapped.wait_for_scan(1, 1s)) return 4;
        swapped.stop();
        if (!replacement && swapped.snapshots().at(0).sample.percent != 87) return 5;
    }
    if (inherited || swapped.snapshots(true).at(0).last_percent) return 6;
}
