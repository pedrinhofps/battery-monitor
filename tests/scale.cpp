// Synthetic indexed discovery + the real scheduler. No HID or D-Bus.
#include "core/catalog.hpp"
#include "core/monitor.hpp"

#include <atomic>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>

using namespace battery;
using namespace std::chrono_literals;

static int metric(const char* path, std::string key)
{
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream stream(line);
        std::string field;
        int value;
        if (stream >> field >> value && field == key) return value;
    }
    return -1;
}

static double micros(Clock::duration duration)
{
    return std::chrono::duration<double, std::micro>(duration).count();
}

int main(int argc, char** argv)
{
    const bool timeouts = argc == 4 && std::string_view(argv[3]) == "--timeouts";
    if (argc != 3 && !timeouts) return 1;
    const int models = std::stoi(argv[1]), present = std::stoi(argv[2]);
    if (models < 1 || models > 1000 || present < 0 || present > models) return 2;
    // Initialize instrumentation (TSan starts its helper on first thread creation).
    std::jthread([] {}).join();
    const int baseline = metric("/proc/self/status", "Threads:");
    const auto start = Clock::now();
    Monitor monitor(10ms);
    std::atomic<int> polls = 0;
    std::vector<std::string> products;
    products.reserve(models);
    std::vector<NativeTarget> catalog;
    for (int i = 0; i < models; ++i) {
        const auto& id = products.emplace_back(std::to_string(1000 + i));
        catalog.push_back({"1234", id, "0100", "01", id});
        monitor.add({id, "Twin", [&, i](auto) {
            ++polls;
            if (timeouts && i % 2 == 0) {
                std::this_thread::sleep_for(2ms);
                return Sample{Connection::unknown, {}, Charge::unknown, Fault::timeout};
            }
            return Sample{Connection::responding, 42};
        }}, false);
    }
    std::atomic<long long> discovery_ns = 0;
    std::atomic<int> scans = 0;
    monitor.discover([&] {
        const auto before = Clock::now();
        Monitor::Presence result;
        for (int i = 0; i < present; ++i) {
            const auto& pid = products[models - i - 1];
            const auto* found = native_target("1234", pid, "0100", catalog);
            if (!found) std::terminate();
            result.emplace(found->logical_id, pid);
        }
        discovery_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before).count();
        ++scans;
        return result;
    });
    monitor.start();
    if (!monitor.wait_for_scan(1, 2s)) return 3;
    const auto ready = Clock::now();
    const auto cpu = std::clock();
    if (!monitor.wait_for_scan(51, 3s)) return 4;
    const double cpu_ms = 1000.0 * (std::clock() - cpu) / CLOCKS_PER_SEC;
    const auto elapsed = micros(Clock::now() - ready);
    const int threads = metric("/proc/self/status", "Threads:");
    const int rss = metric("/proc/self/smaps_rollup", "Rss:");
    const int pss = metric("/proc/self/smaps_rollup", "Pss:");
    int fds = -1; // exclude the directory iterator
    for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator("/proc/self/fd")) ++fds;
    monitor.stop();
    if (timeouts) {
        for (const auto& state : monitor.snapshots()) {
            const bool slow = (std::stoi(state.id) - 1000) % 2 == 0;
            if (slow ? state.sample.fault != Fault::timeout : state.sample.percent != 42) return 6;
        }
    }
    std::cout << models << ',' << present << ',' << micros(ready - start) << ','
              << discovery_ns / (1000.0 * scans) << ',' << cpu_ms << ',' << elapsed / 1000 << ','
              << rss << ',' << pss << ',' << threads << ',' << fds << ',' << scans << ',' << polls << '\n';
    if (polls != present * scans || threads > baseline + 5 || monitor.snapshots().size() != std::size_t(present))
        return 5;
}
