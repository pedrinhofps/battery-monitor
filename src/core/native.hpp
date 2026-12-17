#pragma once
#include "monitor.hpp"

namespace battery {
Monitor::Presence scan_receivers();
void register_receivers(Monitor& monitor);
}
