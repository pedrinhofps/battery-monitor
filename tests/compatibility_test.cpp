#include "core/catalog.hpp"
#include "core/input_catalog.hpp"
#include "core/components.hpp"
#include <stdexcept>

using namespace battery;

static_assert(!native_target("373b", "1216", "0503"));
static_assert(!native_target("373b", "12cc", "0504"));
static_assert(!native_target("373b", "128a", ""));
static_assert(!native_target("ffff", "6011", "0033"));
static_assert(native_target("3837", "6011", "0033")->interface_number == "03");
static_assert(native_target("373b", "128a", "0520")->logical_id ==
              native_target("373b", "12cc", "0503")->logical_id);

int main()
{
    using namespace inputs;
    for (const auto& tableEntry : logitech) {
        if (lookup(logitech, tableEntry.product) != &tableEntry) return 1;
        if (tableEntry.paired_product) {
            const auto* child = lookup(logitech, tableEntry.paired_product);
            if (!child || child->link != Link::wireless || child->keyboard != tableEntry.keyboard) return 2;
        }
    }
    for (const auto& entry : razer)
        if (lookup(razer, entry.product) != &entry) return 3;
    for (const auto& entry : keychron)
        if (lookup(keychron, entry.product) != &entry) return 4;
    if (lookup(logitech, 0xc52b) || lookup(keychron, 0xd028) || lookup(razer, 0x1007b)) return 5;
    const auto now = Clock::now();
    using namespace std::chrono_literals;
    const auto cached = component(0, Charge::charging, now, 59s);
    if (!cached.valid() || cached.percent != 0 || cached.last_valid != now - 59s ||
        cached.charge != Charge::unknown || cached.availability != Availability::stale ||
        component(44, Charge::unknown, now, 60s).percent ||
        component(44, Charge::unknown, now, -1s).percent ||
        component(-1, Charge::unknown, now).percent || component(101, Charge::unknown, now).percent)
        throw std::logic_error("invalid component retention");
    Components parts;
    if (!parts.empty()) throw std::logic_error("unexpected children");
    parts.emplace("left", Component{Availability::current, 0, Charge::charging, now});
    parts.emplace("right", Component{Availability::stale, 80, Charge::unknown, now - std::chrono::seconds(30)});
    parts.emplace("case", Component{});
    for (const auto& [id, part] : parts)
        if (!part.valid()) throw std::logic_error(id);
    if (parts.at("case").percent || parts.at("left").percent != 0 ||
        parts.at("right").last_valid == now)
        throw std::logic_error("component identity or freshness lost");
    parts.at("right").charge = Charge::charging;
    parts.at("case").percent = 0;
    parts.at("left").percent = 101;
    for (const auto& [id, part] : parts)
        if (part.valid()) throw std::logic_error(id);
}
