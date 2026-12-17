#include "endpoint.hpp"
#include "exchange.hpp"
#include "v2.hpp"

#include "hid_endpoint.hpp"

namespace atk_experiment {

Result query_endpoint(const Endpoint& ep, std::stop_token token)
{
    const auto& model = *ep.model;
    auto fail = [&](ProbeError error) {
        return Result{ProbeFailure{error, "CompX battery exchange unavailable"}, ep.node,
                      {}, {}, !model.wireless};
    };
    if (token.stop_requested() || !hid::current(ep) ||
        (!model.interface_number.empty() && model.interface_number != ep.interface_number) ||
        identify(model.vendor, model.product, ep.revision) != ep.model ||
        !matches_descriptor(model, ep.descriptor)) return fail(ProbeError::incompatible);
    auto opened = hid::open_verified(ep);
    if (const auto* error = std::get_if<ProbeError>(&opened)) return fail(*error);
    const auto& device = std::get<hid::Device>(opened);
    const auto read = [&](auto& input, int timeout) {
        if (token.stop_requested()) return -1;
        return hid_read_timeout(device.get(), input.data(), input.size(), timeout);
    };
    const auto write = [&](const auto& frame) {
        if (token.stop_requested() || !hid::current(ep)) return -1;
        if (model.control_output) {
#ifdef BATTERY_CONTROL_OUTPUT
            return hid_send_output_report(device.get(), frame.data(), frame.size());
#else
            return -1;
#endif
        }
        return hid_write(device.get(), frame.data(), frame.size());
    };
    Result result = fail(ProbeError::communication_error);
    if (model.protocol == Protocol::v1) {
        result = exchange(ep.node, build_battery_query(), read, write);
    } else {
        const auto outcome = v2::exchange(model.wireless, token, read, write);
        if (const auto* reading = std::get_if<BatteryReading>(&outcome)) result.outcome = *reading;
        else if (std::get<v2::Error>(outcome) == v2::Error::timeout) result = fail(ProbeError::timeout);
        else if (std::get<v2::Error>(outcome) == v2::Error::invalid) result = fail(ProbeError::invalid_response);
    }
    if (!hid::current(ep)) return fail(ProbeError::incompatible);
    result.wired = !model.wireless;
    return result;
}
} // namespace atk_experiment
