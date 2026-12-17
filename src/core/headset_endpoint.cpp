#include "headset_endpoint.hpp"
#include "headset_exchange.hpp"
#include "hid_endpoint.hpp"

namespace battery::headsets {
Sample query(const Endpoint& ep, std::stop_token token)
{
    const auto& model = *ep.model;
    auto fail = [&](Fault fault) { return Sample{Connection::unknown, {}, Charge::unknown, fault}; };
    if (token.stop_requested() || !hid::current(ep) ||
        identify(model.vendor, model.product, ep.revision, ep.interface_number) != ep.model ||
        !hid::matches(ep.descriptor, collection(model.protocol))) return fail(Fault::incompatible);

    auto opened = hid::open_verified(ep);
    if (const auto* error = std::get_if<ProbeError>(&opened)) {
        if (*error == ProbeError::permission) return fail(Fault::access);
        return fail(*error == ProbeError::incompatible ? Fault::incompatible : Fault::transport);
    }
    const auto device = std::get<hid::Device>(opened).get();
    auto sample = exchange(model.protocol, token, [device](auto& buffer, int timeout) {
        return hid_read_timeout(device, buffer.data(), buffer.size(), timeout);
    }, [&](auto frame) {
        if (!hid::current(ep) || token.stop_requested()) return -1;
        return hid_write(device, frame.data(), frame.size());
    });
    if (!hid::current(ep)) return fail(Fault::incompatible);
    sample.instance = ep.instance;
    return sample;
}
} // namespace battery::headsets
