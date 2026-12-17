#pragma once

#include <hidapi.h>

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <variant>

enum class ProbeError {
    absent = 2, permission, timeout, invalid_response, communication_error,
    ambiguous, incompatible, usage_error = 64,
};

struct ProbeFailure {
    ProbeError error;
    std::string_view message;
};

namespace hid {
using Device = std::unique_ptr<hid_device, decltype(&hid_close)>;

inline bool initialized()
{
    struct Runtime {
        bool ready = hid_init() == 0;
        ~Runtime() { if (ready) hid_exit(); }
    };
    static Runtime runtime;
    return runtime.ready;
}

// HIDAPI has process-global initialization and enumeration diagnostics.
// Release the lock before opening a device or waiting for a reply.
inline std::variant<std::string, ProbeFailure> discover(unsigned short vendor,
    unsigned short product, bool (*matches)(const hid_device_info&))
{
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    if (!initialized())
        return ProbeFailure{ProbeError::communication_error, "HIDAPI initialization failed"};
    const std::unique_ptr<hid_device_info, decltype(&hid_free_enumeration)>
        devices{hid_enumerate(vendor, product), hid_free_enumeration};
    if (!devices) {
        const auto* error = hid_error(nullptr);
        const std::wstring_view message = error ? error : L"";
        if (message == L"No HID devices found in the system." ||
            message == L"No HID devices with requested VID/PID found in the system.")
            return ProbeFailure{ProbeError::absent, "Receiver not found"};
        return ProbeFailure{ProbeError::communication_error, "HIDAPI enumeration failed"};
    }
    std::string node;
    for (auto* info = devices.get(); info; info = info->next) {
        if (!matches(*info)) continue;
        const std::string_view path = info->path ? info->path : "";
        constexpr std::string_view prefix = "/dev/hidraw";
        if (!path.starts_with(prefix) || path.size() == prefix.size() ||
            path.find_first_not_of("0123456789", prefix.size()) != std::string_view::npos)
            return ProbeFailure{ProbeError::incompatible, "Invalid hidraw path"};
        if (!node.empty() && node != path)
            return ProbeFailure{ProbeError::ambiguous, "Multiple matching receivers"};
        node = path;
    }
    if (node.empty())
        return ProbeFailure{ProbeError::incompatible, "Expected USB interface or revision missing"};
    return node;
}
} // namespace hid
