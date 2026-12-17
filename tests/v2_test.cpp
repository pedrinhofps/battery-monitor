#include "atk_experiment/v2.hpp"

#include <algorithm>
#include <deque>
#include <stdexcept>

using namespace atk_experiment;
using namespace atk_experiment::v2;

// Synthetic envelopes around the published 52 c6 0f payload, not local captures.
constexpr Frame level{8, 0x72, 0, 0x3b, 0, 7, 3, 0x52, 0xc6, 0x0f};
constexpr Frame charge{8, 0x72, 0, 0x3b, 0, 15, 1, 0x3b};
static_assert(request(Field::level, true) == Frame{8, 0x7d, 0x72, 2, 0, 1, 7, 1});
static_assert(request(Field::charge, false) == Frame{8, 0x84, 0x72, 2, 0, 0, 15, 1});

int main()
{
    constexpr unsigned char descriptor[]{6,5,255,9,1,0xa1,1,0x85,8,0x95,63,0x75,8,0x91,2,0x81,0,0xc0};
    if (!supports_battery_collection(descriptor, Protocol::v2) || supports_battery_collection(descriptor))
        return 1;
    auto invalid = [](auto data) { return !std::holds_alternative<Payload>(parse(data, Field::level)); };
    if (!invalid(std::span{level}.first(63)) || !invalid(std::array<unsigned char, 65>{}) ||
        !invalid(build_battery_query()) || !invalid(charge)) return 2;
    for (auto [offset, value] : {std::pair{0, 9}, {1, 0x73}, {2, 0x73}, {2, 0xff}, {2, 1},
                                 {4, 2}, {5, 8}, {6, 0}, {6, 2}, {6, 58}, {7, 101}}) {
        auto frame = level;
        frame[offset] = value;
        if (!invalid(frame)) return 3;
    }
    auto zero = level;
    zero[6] = 1;
    zero[7] = 0;
    auto payload = std::get<Payload>(parse(zero, Field::level));
    if (payload.value || payload.millivolts) return 4;
    auto event = level;
    event[2] = 0x73;
    for (int flag : {0, 1, 0x3b, 2, -1}) {
        int writes = 0;
        std::deque<Frame> queue{zero};
        auto result = exchange(true, {}, [&](auto& input, int wait) {
            if (queue.empty()) return 0;
            if (wait < 0 || wait > 700) throw std::logic_error("deadline");
            std::ranges::copy(queue.front(), input.begin());
            queue.pop_front();
            return 64;
        }, [&](const Frame& out) {
            if (!queue.empty() || out != request(writes ? Field::charge : Field::level, true))
                throw std::logic_error("write or drain");
            if (++writes == 1) queue = {event, charge, level};
            else if (flag >= 0) {
                queue.push_back(charge);
                queue.back()[7] = flag;
            }
            return 64;
        });
        const auto reading = std::get<BatteryReading>(result);
        if (writes != 2 || reading.percent != 82 || reading.millivolts != 4038 ||
            reading.charging_indicator != (flag == 0 ? 0 : flag == 1 || flag == 0x3b ? 1 : 255)) return 5;
    }
    int writes = 0;
    auto writer = [&](const Frame&) { ++writes; return 64; };
    if (std::get<Error>(exchange(false, {}, [](auto&, int) { return 0; }, writer)) != Error::timeout ||
        std::get<Error>(exchange(false, {}, [](auto&, int) { return 1; }, writer)) != Error::transport ||
        writes != 1) return 6;
}
