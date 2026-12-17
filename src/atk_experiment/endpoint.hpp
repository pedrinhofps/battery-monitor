#pragma once
#include "models.hpp"
#include "transport.hpp"

#include <stop_token>
#include <vector>

namespace atk_experiment {
struct Endpoint {
    const Model* model;
    std::string node, instance, revision, interface_number;
    std::vector<unsigned char> descriptor;
};

Result query_endpoint(const Endpoint& endpoint, std::stop_token token);
} // namespace atk_experiment
