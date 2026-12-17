#include "native.hpp"
#include "catalog.hpp"
#include "atk_experiment/transport.hpp"
#include "hid_transport.hpp"

namespace battery {
namespace {
Sample failure(ProbeError error)
{
    Sample sample;
    switch (error) {
    case ProbeError::absent: sample.connection = Connection::absent; break;
    case ProbeError::permission: sample.fault = Fault::access; break;
    case ProbeError::timeout: sample.fault = Fault::timeout; break;
    case ProbeError::invalid_response: sample.fault = Fault::invalid; break;
    case ProbeError::ambiguous: sample.fault = Fault::ambiguous; break;
    case ProbeError::incompatible: sample.fault = Fault::incompatible; break;
    default: sample.fault = Fault::transport;
    }
    return sample;
}

} // namespace

Sample atk_sample(const atk_experiment::Result& result)
{
    const auto transport = result.wired ? Transport::usb : Transport::wireless;
    if (const auto* error = std::get_if<ProbeFailure>(&result.outcome)) {
        auto sample = failure(error->error);
        sample.transport = transport;
        sample.instance = result.instance;
        return sample;
    }
    if (std::holds_alternative<atk_experiment::Handoff>(result.outcome))
        return {Connection::unknown, {}, Charge::unknown, Fault::none, transport};
    const auto& reading = std::get<atk_experiment::BatteryReading>(result.outcome);
    // HUB CompX uses 0/1. Keep the v1 non-charging state and reject unknown flags.
    Charge charge = Charge::unknown;
    if (reading.charging_indicator == 0) charge = Charge::not_charging;
    if (reading.charging_indicator == 1) charge = Charge::charging;
    return {Connection::responding, static_cast<int>(reading.percent), charge, Fault::none, transport, result.instance};
}

namespace {
Sample mchose(std::stop_token)
{
    const auto result = query_mchose_battery(nullptr);
    if (const auto* error = std::get_if<ProbeFailure>(&result.outcome))
        return failure(error->error);
    const auto& reading = std::get<mc::BatteryReading>(result.outcome);
    if (reading.state == mc::BatteryState::sleep)
        return {Connection::sleeping, {}};
    return {Connection::responding, reading.percent,
            reading.state == mc::BatteryState::charging ? Charge::charging : Charge::not_charging};
}
} // namespace

void register_receivers(Monitor& monitor)
{
    monitor.discover(scan_receivers);
    monitor.add({atk_id, "ATK Ghost Extreme+", [](auto) {
        return atk_sample(atk_experiment::monitor_battery());
    }, true});
    monitor.add({mchose_id, "MCHOSE V9 Pro 2", mchose});
}
} // namespace battery
