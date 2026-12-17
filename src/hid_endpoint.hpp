#pragma once
#include "hid_common.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <unistd.h>

namespace hid {
template<class Endpoint>
bool current(const Endpoint& ep)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    auto path = fs::canonical(fs::path("/sys/class/hidraw") / fs::path(ep.node).filename() / "device", ec);
    return !ec && path == ep.instance && fs::read_symlink(path / "driver", ec).filename() == "hid-generic";
}

// Caller has already matched the static profile and passive descriptor.
template<class Endpoint>
std::variant<Device, ProbeError> open_verified(const Endpoint& ep)
{
    const auto& model = *ep.model;
    if (::access(ep.node.c_str(), R_OK | W_OK)) return ProbeError::permission;
    if (!hid::initialized()) return ProbeError::communication_error;
    hid::Device device{hid_open_path(ep.node.c_str()), hid_close};
    if (!device) return ProbeError::communication_error;
    const auto* info = hid_get_device_info(device.get());
    auto number = [](std::string_view value) { return std::stoi(std::string(value), nullptr, 16); };
    if (!info || !info->path || ep.node != info->path || info->bus_type != HID_API_BUS_USB ||
        info->vendor_id != number(model.vendor) || info->product_id != number(model.product) ||
        info->release_number != number(ep.revision) || info->interface_number != number(ep.interface_number))
        return ProbeError::incompatible;
    std::array<unsigned char, HID_API_MAX_REPORT_DESCRIPTOR_SIZE> opened{};
    const int n = hid_get_report_descriptor(device.get(), opened.data(), opened.size());
    if (n != int(ep.descriptor.size()) || !std::equal(ep.descriptor.begin(), ep.descriptor.end(), opened.begin()))
        return ProbeError::incompatible;
    return device;
}
} // namespace hid
