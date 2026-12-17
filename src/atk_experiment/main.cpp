#include "transport.hpp"
#include <iostream>
#include <iomanip>

namespace {
namespace atk = atk_experiment;
void print_report(std::string_view label, std::span<const unsigned char> report)
{
    std::cout << label << " (" << report.size() << " bytes):";
    const auto flags = std::cout.flags();
    const auto fill = std::cout.fill();
    std::cout << std::hex << std::setfill('0');
    for (const auto byte : report) {
        std::cout << ' ' << std::setw(2) << static_cast<unsigned int>(byte);
    }
    std::cout.flags(flags);
    std::cout.fill(fill);
    std::cout << '\n';
}


int run(bool execute)
{
    const auto result = atk::probe(execute);
    if (auto* error = std::get_if<ProbeFailure>(&result.outcome)) {
        std::cerr << error->message << '\n';
        return static_cast<int>(error->error);
    }
    std::cout << "ATK 373b:12cc rev 0503 interface 01 " << result.node << '\n';
    print_report(execute ? "TX" : "Candidate TX", atk::build_battery_query());
    if (!execute) {
        std::cout << "Inspection passed, no report sent.\n";
        return 0;
    }
    print_report("RX", result.packet);
    const auto& reading = std::get<atk::BatteryReading>(result.outcome);
    std::cout << "Response after write: " << result.latency.count() << " ms\n"
              << "Battery: " << reading.percent << "% charging_indicator="
              << static_cast<int>(reading.charging_indicator) << '\n';
    return 0;
}
} // namespace

int main(int argc, char* argv[])
{
    if (argc == 1) {
        return run(false);
    }
    if (argc == 2 && std::string_view{argv[1]} == "--execute-once") {
        return run(true);
    }
    if (argc == 2 && std::string_view{argv[1]} == "--help") {
        std::cout << "Usage: battery-experiment-atk [--help | --execute-once]\n"
                     "Default: inspect the receiver without sending a report.\n"
                     "--execute-once: send one battery query after explicit authorization.\n";
        return 0;
    }
    std::cerr << "Invalid arguments. Use --help.\n";
    return 1;
}
