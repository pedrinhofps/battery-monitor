#pragma once
#include "headsets.hpp"
#include "monitor.hpp"

namespace battery::headsets {
struct Endpoint {
    const Model* model;
    std::string node, instance, revision, interface_number;
    std::vector<unsigned char> descriptor;
};
Sample query(const Endpoint& ep, std::stop_token token);
} // namespace battery::headsets
