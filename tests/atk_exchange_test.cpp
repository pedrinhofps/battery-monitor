#include "atk_experiment/exchange.hpp"

#include <deque>
#include <stdexcept>

namespace {
using namespace atk_experiment;

// M04 wireless capture, followed by synthetic variations.
constexpr Report observed{8, 4, 0, 0, 0, 2, 0x46, 0, 0x10, 0x37, 0, 0, 0, 0, 0, 0, 0xba};

struct Script {
    std::deque<Report> pending, replies;
    int writes = 0;

    Result run()
    {
        return exchange("fixture", build_battery_query(), [&](auto& input, int timeout) {
            if (timeout < 0 || timeout > 3000 || (timeout > 0) != (writes == 1))
                throw std::logic_error("unexpected read phase or deadline");
            auto& queue = writes ? replies : pending;
            if (queue.empty()) return 0;
            std::ranges::copy(queue.front(), input.begin());
            queue.pop_front();
            return static_cast<int>(report_size);
        }, [&](const Report& query) {
            if (++writes != 1 || !pending.empty() || query != build_battery_query())
                throw std::logic_error("unexpected request");
            return static_cast<int>(query.size());
        });
    }
};

ProbeError failure(Script& script)
{
    return std::get<ProbeFailure>(script.run().outcome).error;
}
} // namespace

int main()
{
    auto other = observed;
    ++other[1];
    --other.back();
    auto corrupt = observed;
    ++corrupt.back();
    auto fresh = observed;
    fresh[6] += 5;
    fresh.back() -= 5;

    Script timeout{{observed}, {other}};
    if (failure(timeout) != ProbeError::timeout || timeout.writes != 1) return 1;
    Script invalid{{}, {corrupt, other}};
    if (failure(invalid) != ProbeError::invalid_response) return 2;
    Script recovery{{observed}, {other, corrupt, fresh}};
    auto result = recovery.run();
    if (result.packet != fresh || std::get<BatteryReading>(result.outcome).percent != 75) return 3;
    Script flood{std::deque<Report>(65, observed), {}};
    if (failure(flood) != ProbeError::communication_error || flood.writes ||
        flood.pending.size() != 1) return 4;
}
