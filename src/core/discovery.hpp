#pragma once
#include "monitor.hpp"

#include <filesystem>

namespace battery {
// Metadata only. A different root is used by synthetic tests.
Monitor::Presence scan_hidraw(const std::filesystem::path& root);
}
