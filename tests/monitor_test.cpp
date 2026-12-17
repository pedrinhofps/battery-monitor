#include "core/monitor.hpp"

#include <atomic>
#include <future>
#include <iostream>
#include <stdexcept>

using namespace battery;
using namespace std::chrono_literals;

void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void lifecycle()
{
    Monitor monitor(20ms);
    std::atomic<int> active = 0;
    std::atomic<bool> overlap = false;
    int index = 0;
    const Sample script[] = {
        {Connection::absent, {}},
        {Connection::responding, 0, Charge::not_charging},
        {Connection::responding, 42, Charge::charging},
        {Connection::unknown, {}, Charge::unknown, Fault::timeout},
        {Connection::sleeping, {}},
        {Connection::absent, {}},
        {Connection::responding, 67},
        {Connection::responding, 101}
    };
    monitor.add({"stable", "simulated", [&](std::stop_token) {
        if (++active > 1) overlap = true;
        std::this_thread::sleep_for(2ms);
        --active;
        return script[std::min(index++, 7)];
    }});
    try {
        monitor.add({"stable", "duplicate", [](auto) { return Sample{}; }});
        check(false, "duplicate accepted");
    } catch (const std::invalid_argument&) {}
    check(!monitor.snapshots()[0].sample.percent, "invented initial percentage");
    const auto start = Clock::now();
    monitor.start();
    for (std::size_t i = 0; i < std::size(script); ++i) {
        check(monitor.wait_for_round(i+1, 1s), "periodic update missing");
        const auto state = monitor.snapshots().at(0);
        check(state.id == "stable" && state.sequence == i+1, "identity or sequence");
        const auto& actual = state.sample;
        if (i == 7) {
            check(!actual.percent && actual.fault == Fault::invalid, "invalid percentage");
            break;
        }
        const auto& expected = script[i];
        check(actual.percent == expected.percent && actual.connection == expected.connection &&
              actual.charge == expected.charge && actual.fault == expected.fault, "state transition");
        const bool stale = i == 3 || i == 4;
        check(state.availability == (expected.percent ? Availability::current :
              stale ? Availability::stale : Availability::unavailable), "availability");
        check(state.last_percent == (stale ? std::optional{42} : std::nullopt), "retention");
    }
    monitor.stop();
    check(!overlap && Clock::now() - start >= 140ms, "serialized cadence");
}

void isolation()
{
    Monitor monitor(10ms);
    std::promise<void> pending;
    auto entered = pending.get_future();
    std::atomic<int> slow_calls = 0;
    std::atomic<bool> cancelled = false;
    monitor.add({"a", "slow", [&](std::stop_token token) {
        if (++slow_calls == 1) return Sample{Connection::responding, 61};
        pending.set_value();
        std::mutex mutex;
        std::unique_lock lock(mutex);
        std::condition_variable_any cv;
        cv.wait_for(lock, token, 2s, [] { return false; });
        cancelled = token.stop_requested();
        return Sample{Connection::responding, 62};
    }});
    monitor.add({"b", "broken", [](auto) -> Sample { throw std::runtime_error("fault"); }});
    std::promise<void> progress;
    auto advanced = progress.get_future();
    int calls = 0;
    monitor.add({"c", "fast", [&](auto) {
        if (++calls == 7) progress.set_value();
        return Sample{Connection::responding, 90};
    }});
    monitor.start();
    check(entered.wait_for(1s) == std::future_status::ready, "slow operation missing");
    check(advanced.wait_for(1s) == std::future_status::ready, "fast provider blocked");
    const auto states = monitor.snapshots();
    check(states[0].availability == Availability::stale && slow_calls == 2, "stale or overlap");
    check(states[1].sample.fault == Fault::transport, "exception not isolated");
    check(states[2].sequence >= 6 && states[2].sample.percent == 90, "healthy provider");
    const auto start = Clock::now();
    monitor.stop();
    check(cancelled && Clock::now() - start < 500ms, "pending shutdown");
    check(monitor.snapshots()[0].sequence == 1, "published cancelled result");
}

void expiry()
{
    Monitor monitor(20ms, 90ms);
    monitor.add({"device", "fixture", [n = 0](auto) mutable -> Sample {
        ++n;
        if (n == 1 || n == 8) return {Connection::responding, n == 1 ? 0 : 51};
        return {Connection::unknown, {}, Charge::unknown, Fault::timeout};
    }});
    monitor.start(8);
    check(monitor.wait_for_round(2, 1s), "missing failure");
    auto state = monitor.snapshots().front();
    check(state.last_percent == 0 && !state.sample.percent, "stale zero");
    check(monitor.wait_for_round(7, 1s), "expiry deadline");
    state = monitor.snapshots().front();
    check(!state.last_percent && state.availability == Availability::unavailable, "expired");
    check(monitor.wait_for_round(8, 1s), "recovery deadline");
    state = monitor.snapshots().front();
    check(!state.last_percent && state.sample.percent == 51, "fresh recovery");
}

void retainedTimeout()
{
    Monitor monitor(30ms, 50ms);
    monitor.add({"usb:373b:12cc:0503:01", "fixture", [n = 0](auto) mutable -> Sample {
        ++n;
        if (n == 1) return {Connection::responding, 75, Charge::not_charging, Fault::none,
                            Transport::wireless, "instance-a"};
        return {Connection::unknown, {}, Charge::unknown, Fault::timeout, Transport::wireless,
                n < 6 ? "instance-a" : "instance-b"};
    }});
    monitor.start(6);
    check(monitor.wait_for_round(4, 1s), "timeout polls missing");
    auto current = monitor.snapshots().front();
    auto retained = monitor.snapshots(true).front();
    check(!current.last_percent && retained.last_percent == 75 && !retained.sample.percent &&
          retained.sample.charge == Charge::unknown && retained.availability == Availability::stale &&
          !retained.next_transition, "old value leaked or treated as current");
    check(monitor.wait_for_round(6, 1s), "replacement missing");
    check(!monitor.snapshots(true).front().last_percent, "old value moved to a new receiver");
}

void retainedRecovery()
{
    Monitor monitor(10s);
    const Sample timeout{Connection::unknown, {}, Charge::unknown, Fault::timeout,
                         Transport::wireless, "receiver"};
    Sample next;
    monitor.add({"usb:373b:12cc:0503:01", "fixture", [&](auto) { return next; }});
    std::size_t round = 0;
    auto poll = [&](Sample sample) {
        next = sample;
        monitor.start(1);
        check(monitor.wait_for_round(++round, 1s), "missing scripted poll");
        monitor.stop();
        return monitor.snapshots(true).front();
    };
    const auto first = poll({Connection::responding, 85, Charge::charging, Fault::none,
                             Transport::wireless, "receiver"});
    for (int i = 0; i < 2; ++i) {
        const auto old = poll(timeout);
        check(old.availability == Availability::stale && old.last_percent == 85 &&
              old.sample.connection == Connection::unknown && old.sample.fault == Fault::timeout &&
              !old.sample.percent && old.sample.charge == Charge::unknown &&
              old.last_valid == first.last_valid, "timeout refreshed or misclassified the reading");
    }
    const auto recovered = poll({Connection::responding, 80, Charge::not_charging, Fault::none,
                                 Transport::wireless, "receiver"});
    check(recovered.availability == Availability::current && recovered.sample.percent == 80 &&
          recovered.sample.charge == Charge::not_charging && !recovered.last_percent &&
          recovered.last_valid == recovered.updated && recovered.last_valid > first.last_valid,
          "fresh reply did not replace retained data");
    check(poll(timeout).last_percent == 80, "retained pre-recovery level");
    check(!poll({Connection::absent, {}}).last_percent && !poll(timeout).last_percent,
          "retained data survived receiver removal");
}

int main()
{
    retainedRecovery();
    retainedTimeout();
    expiry();
    lifecycle();
    isolation();
}
