#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

// Passive metadata only. These IDs never authorize a HID request.
namespace battery::inputs {
enum class Link { usb, wireless, bluetooth };
struct Model {
    std::uint16_t product;
    std::string_view name;
    bool keyboard;
    Link link;
    std::uint16_t paired_product = 0;
};

template<std::size_t N>
constexpr const Model* lookup(const std::array<Model, N>& table, unsigned product)
{
    auto it = std::ranges::lower_bound(table, product, {}, &Model::product);
    return it != table.end() && it->product == product ? &*it : nullptr;
}

// USB children use the paired WPID. Never identify a child from a receiver PID.
inline constexpr std::array logitech{
    Model{0x4041, "Logitech MX Master", false, Link::wireless},
    Model{0x405b, "Logitech K780", true, Link::wireless},
    Model{0x4066, "Logitech Craft", true, Link::wireless},
    Model{0x4069, "Logitech MX Master 2S", false, Link::wireless},
    Model{0x407b, "Logitech MX Vertical", false, Link::wireless},
    Model{0x4082, "Logitech MX Master 3", false, Link::wireless},
    Model{0x408a, "Logitech MX Keys", true, Link::wireless},
    Model{0x408e, "Logitech G915 TKL", true, Link::wireless},
    Model{0x4093, "Logitech PRO X", false, Link::wireless},
    Model{0xb012, "Logitech MX Master", false, Link::bluetooth},
    Model{0xb019, "Logitech MX Master 2S", false, Link::bluetooth},
    Model{0xb020, "Logitech MX Vertical", false, Link::bluetooth},
    Model{0xb023, "Logitech MX Master 3", false, Link::bluetooth},
    Model{0xb350, "Logitech Craft", true, Link::bluetooth},
    Model{0xb35b, "Logitech MX Keys", true, Link::bluetooth},
    Model{0xc08a, "Logitech MX Vertical", false, Link::usb, 0x407b},
    Model{0xc094, "Logitech PRO X", false, Link::usb, 0x4093},
    Model{0xc343, "Logitech G915 TKL", true, Link::usb, 0x408e},
};
inline constexpr std::array receivers{0xc52b,0xc532,0xc539,0xc53f,0xc541,0xc543,0xc545,0xc547,0xc54d};
static_assert(std::ranges::is_sorted(receivers));

inline constexpr std::array razer{
    Model{0x007a, "Razer Viper Ultimate", false, Link::usb},
    Model{0x007b, "Razer Viper Ultimate", false, Link::wireless},
    Model{0x007c, "Razer DeathAdder V2 Pro", false, Link::usb},
    Model{0x007d, "Razer DeathAdder V2 Pro", false, Link::wireless},
    Model{0x00b6, "Razer DeathAdder V3 Pro", false, Link::usb},
    Model{0x00b7, "Razer DeathAdder V3 Pro", false, Link::wireless},
    Model{0x00c2, "Razer DeathAdder V3 Pro", false, Link::usb},
    Model{0x00c3, "Razer DeathAdder V3 Pro", false, Link::wireless},
    Model{0x0258, "Razer BlackWidow V3 Mini HyperSpeed", true, Link::usb},
    Model{0x025a, "Razer BlackWidow V3 Pro", true, Link::usb},
    Model{0x025c, "Razer BlackWidow V3 Pro", true, Link::wireless},
    Model{0x0271, "Razer BlackWidow V3 Mini HyperSpeed", true, Link::wireless},
    Model{0x02b9, "Razer BlackWidow V4 Mini HyperSpeed", true, Link::usb},
    Model{0x02ba, "Razer BlackWidow V4 Mini HyperSpeed", true, Link::wireless},
    Model{0x02d5, "Razer BlackWidow V4 TKL HyperSpeed", true, Link::wireless},
    Model{0x02d7, "Razer BlackWidow V4 TKL HyperSpeed", true, Link::usb},
};

inline constexpr std::array keychron{
    Model{0xd033, "Lemokey G1", false, Link::usb},
    Model{0xd048, "Keychron M5", false, Link::usb},
    Model{0xd049, "Keychron M6 8K", false, Link::usb},
    Model{0xd06d, "Keychron G4", false, Link::usb},
};
static_assert(std::ranges::is_sorted(logitech, {}, &Model::product));
static_assert(std::ranges::is_sorted(razer, {}, &Model::product));
static_assert(std::ranges::is_sorted(keychron, {}, &Model::product));
} // namespace battery::inputs
