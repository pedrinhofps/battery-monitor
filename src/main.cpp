#include "hid_transport.hpp"

#include <iomanip>
#include <iostream>
#include <string_view>

namespace {

constexpr std::string_view help =
    "Usage: battery-probe-mchose [--json] [--debug]\n"
    "       battery-probe-mchose --help\n"
    "Query the MCHOSE V9 Pro 2 receiver once.\n"
    "  --json   Write the result as JSON.\n"
    "  --debug  Write battery report bytes and timing to stderr.\n";

std::string_view status_name(mc::BatteryState state)
{
    switch (state) {
    case mc::BatteryState::discharging: return "discharging";
    case mc::BatteryState::charging: return "charging";
    case mc::BatteryState::sleep: return "sleep";
    }
    return "unknown";
}

std::string_view status_name(ProbeError error)
{
    switch (error) {
    case ProbeError::absent: return "absent";
    case ProbeError::permission: return "permission";
    case ProbeError::timeout: return "timeout";
    case ProbeError::invalid_response: return "invalid_response";
    case ProbeError::communication_error: return "communication_error";
    case ProbeError::ambiguous: return "ambiguous";
    case ProbeError::incompatible: return "incompatible";
    case ProbeError::usage_error: return "usage_error";
    }
    return "unknown";
}

int print_result(const ProbeResult& result, bool json)
{
    std::string_view status;
    std::optional<int> percent;
    int exit_code = 0;
    if (const auto* reading = std::get_if<mc::BatteryReading>(&result.outcome)) {
        status = status_name(reading->state);
        percent = reading->percent;
    } else {
        const auto& failure = std::get<ProbeFailure>(result.outcome);
        status = status_name(failure.error);
        exit_code = static_cast<int>(failure.error);
        std::cerr << failure.message << '\n';
    }

    if (json) {
        std::cout << "{\"status\":" << std::quoted(status) << ",\"percent\":";
        if (percent) {
            std::cout << *percent;
        } else {
            std::cout << "null";
        }
        std::cout << ",\"device\":\"MCHOSE V9 Pro 2\",\"node\":";
        if (result.node.empty()) {
            std::cout << "null";
        } else {
            std::cout << std::quoted(result.node);
        }
        std::cout << ",\"protocol\":\"mc\",\"usb_id\":\"3837:6011\",\"response_ms\":";
        if (result.response_time) {
            std::cout << result.response_time->count();
        } else {
            std::cout << "null";
        }
        std::cout << "}\n";
    } else if (exit_code == 0) {
        std::cout << "MCHOSE V9 Pro 2 (" << result.node << "): ";
        if (percent) {
            std::cout << *percent << "% ";
        }
        std::cout << status << '\n';
    }
    return exit_code;
}

} // namespace

int main(int argc, char* argv[])
{
    bool json = false;
    bool debug = false;
    bool show_help = false;
    bool invalid_option = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view option = argv[i];
        if (option == "--json") {
            json = true;
        } else if (option == "--debug") {
            debug = true;
        } else if (option == "--help") {
            show_help = true;
        } else {
            invalid_option = true;
        }
    }

    if (invalid_option) {
        const ProbeFailure failure{ProbeError::usage_error, "Invalid option. Use --help."};
        return print_result(ProbeResult{failure, {}, std::nullopt}, json);
    }
    if (show_help) {
        std::cout << help;
        return 0;
    }
    return print_result(query_mchose_battery(debug ? &std::cerr : nullptr), json);
}
