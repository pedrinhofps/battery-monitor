// Link the real adapters against deterministic transport substitutes.
#include "core/native.hpp"
#include "core/catalog.hpp"
#include "atk_experiment/selection.hpp"
#include "hid_transport.hpp"

using namespace std::chrono_literals;

battery::Monitor::Presence battery::scan_receivers()
{
    return {{atk_id, "mouse"}, {mchose_id, "headset"}};
}

atk_experiment::Result atk_experiment::monitor_battery()
{
    static int attempt = 0;
    ++attempt;
    if (attempt == 2) return {ProbeFailure{ProbeError::timeout, "timeout"}, {}};
    if (attempt == 3) return {ProbeFailure{ProbeError::absent, "removed"}, {}};
    if (attempt == 7)
        return {ProbeFailure{ProbeError::permission, "USB denied"}, {}, {}, {}, true};
    if (attempt == 9) return {ProbeFailure{ProbeError::timeout, "timeout"}, {}};
    if (attempt == 10) return {Handoff{}, "cable", {}, {}, true};
    Report rx{8, 4, 0, 0, 0, 2, 0x46, 0, 0x10, 0x32, 0, 0, 0, 0, 0, 0, 0xbf};
    if (attempt >= 5) {
        // Synthetic flags at 100%. Neither a full state nor a cable can be inferred.
        rx[6] = 100;
        rx[7] = attempt == 5 ? 1 : 2;
        rx.back() = static_cast<unsigned char>(0xbf - 30 - rx[7]);
    }
    return {std::get<BatteryReading>(parse_battery_reply(rx)), "simulated", rx, {}, attempt == 5 || attempt == 8};
}

ProbeResult query_mchose_battery(std::ostream*)
{
    static int attempt = 0;
    if (++attempt == 2) return {mc::BatteryReading{mc::BatteryState::sleep, {}}, {}, 1ms};
    return {mc::BatteryReading{mc::BatteryState::discharging, 44}, "simulated", 1ms};
}

int main()
{
    using namespace atk_experiment;
    const Candidate receiver{"receiver", "pair"};
    const Candidate cable{"cable", "pair", true};
    const ProbeFailure absent{ProbeError::absent, "absent"};
    const ProbeFailure duplicate{ProbeError::ambiguous, "duplicate"};
    const ProbeFailure invalid{ProbeError::incompatible, "revision"};
    if (std::get<Candidate>(select_target(receiver, absent)).wired ||
        !std::get<Candidate>(select_target(absent, cable)).wired ||
        !std::get<Candidate>(select_target(receiver, cable)).wired ||
        std::get<ProbeFailure>(select_target(absent, absent)).error != ProbeError::absent ||
        std::get<ProbeFailure>(select_target(duplicate, cable)).error != ProbeError::ambiguous ||
        std::get<ProbeFailure>(select_target(receiver, invalid)).error != ProbeError::incompatible ||
        std::get<ProbeFailure>(select_target(receiver, Candidate{"cable", "other", true})).error != ProbeError::ambiguous ||
        std::get<ProbeFailure>(select_target(Candidate{"receiver", ""}, Candidate{"cable", "", true})).error != ProbeError::ambiguous)
        return 15;

    // Removal during the response window must not cause a second query.
    auto race = [&](Discovery after, bool present, std::optional<ProbeError> expected, bool wired) {
        int scans = 0, writes = 0;
        const auto result = poll_target(
            [&]() -> Discovery { return ++scans == 1 ? Discovery{receiver} : after; },
            [&](const Candidate&) -> Result {
                ++writes;
                return {ProbeFailure{ProbeError::timeout, "timeout"}, "receiver"};
            },
            [&](const Candidate&) { return present; });
        return writes == 1 && scans == (present ? 1 : 2) && result.wired == wired &&
               (expected ? std::get<ProbeFailure>(result.outcome).error == *expected
                         : std::holds_alternative<Handoff>(result.outcome));
    };
    if (!race(receiver, true, ProbeError::timeout, false) ||
        !race(absent, false, ProbeError::absent, false) ||
        !race(cable, false, {}, true) ||
        !race(Candidate{"cable", "other", true}, false, ProbeError::ambiguous, false) ||
        !race(receiver, false, ProbeError::incompatible, false) ||
        !race(duplicate, false, ProbeError::ambiguous, false)) return 21;

    battery::Monitor monitor(60ms);
    battery::register_receivers(monitor);
    monitor.start(10);
    if (!monitor.wait_for_round(1, 1s)) return 1;
    const auto states = monitor.snapshots();
    if (states.size() != 2 || states[0].sample.percent != 70 ||
        states[1].sample.percent != 44) return 2;
    for (const auto& state : states) {
        if (state.sample.connection != battery::Connection::responding ||
            state.sample.charge != battery::Charge::not_charging) return 3;
    }
    if (!states[0].experimental || states[1].experimental) return 4;
    if (!monitor.wait_for_round(2, 1s)) return 5;
    auto next = monitor.snapshots();
    if (next[0].sample.connection != battery::Connection::unknown ||
        next[0].sample.fault != battery::Fault::timeout || next[0].sample.percent ||
        next[0].last_percent != 70 || next[1].sample.connection != battery::Connection::sleeping ||
        next[1].sample.percent || next[1].last_percent != 44) return 6;
    if (!monitor.wait_for_round(3, 1s)) return 7;
    next = monitor.snapshots();
    if (next[0].sample.connection != battery::Connection::absent || next[0].last_percent ||
        next[1].sample.percent != 44) return 8;
    if (!monitor.wait_for_round(4, 1s)) return 9;
    if (monitor.snapshots()[0].sample.percent != 70) return 10;
    if (!monitor.wait_for_round(5, 1s)) return 11;
    next = monitor.snapshots();
    if (next[0].sample.percent != 100 || next[0].sample.charge != battery::Charge::charging ||
        next[0].sample.transport != battery::Transport::usb) return 12;
    if (!monitor.wait_for_round(6, 1s)) return 13;
    next = monitor.snapshots();
    if (next[0].sample.percent != 100 || next[0].sample.charge != battery::Charge::unknown ||
        next[0].sample.transport != battery::Transport::wireless ||
        next[1].sample.percent != 44) return 14;
    if (!monitor.wait_for_round(7, 1s)) return 16;
    next = monitor.snapshots();
    if (next[0].sample.transport != battery::Transport::usb ||
        next[0].sample.fault != battery::Fault::access || next[0].last_percent ||
        next[0].availability != battery::Availability::unavailable) return 17;
    if (!monitor.wait_for_round(8, 1s) || monitor.snapshots()[0].sample.percent != 100) return 18;
    if (!monitor.wait_for_round(9, 1s)) return 19;
    next = monitor.snapshots();
    if (next[0].sample.transport != battery::Transport::wireless ||
        next[0].sample.fault != battery::Fault::timeout || next[0].last_percent ||
        next[1].sample.percent != 44) return 20;
    if (!monitor.wait_for_round(10, 1s)) return 22;
    next = monitor.snapshots();
    if (next[0].sample.connection != battery::Connection::unknown ||
        next[0].sample.fault != battery::Fault::none || next[0].sample.transport != battery::Transport::usb ||
        next[0].availability != battery::Availability::unavailable ||
        monitor.wait_for_update(20, 90ms)) return 23;
}
