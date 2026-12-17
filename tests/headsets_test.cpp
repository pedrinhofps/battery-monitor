#include "core/headset_exchange.hpp"
#include "core/discovery.hpp"

#include "core/headset_cache.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace battery;
using namespace battery::headsets;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using Frame = std::vector<unsigned char>;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while (false)

namespace {
struct Script {
    Protocol protocol;
    Frame level, charge;
    std::size_t out, in, percent, flag;
    Sample run(int value, int status, int error = 0) const
    {
        std::stop_source cancel;
        int writes = 0, reads = 0;
        auto sample = exchange(protocol, cancel.get_token(), [&](auto& buffer, int ms) {
            CHECK(ms > 0 && ms <= 1000);
            ++reads;
            if (error == 1) return 0;
            if (error == 2) return -1;
            if (error == 3 && reads == 1) { buffer[0] = 0xee; return 8; }
            if (error == 4) cancel.request_stop();
            if (error == 5 && writes == 2) return 0;
            const auto& prefix = writes == 1 ? level : charge;
            std::ranges::fill(buffer, 0);
            std::ranges::copy(prefix, buffer.begin());
            if (writes == 1) buffer[percent] = value;
            if (writes == 2 || charge.empty()) buffer[flag] = status;
            if (error == 6) buffer[1] ^= 1;
            if (error == 7) buffer[0] ^= 1;
            if (error == 8) buffer[prefix.size()-1] ^= 1;
            return int(in) + (error == 9) - (error == 10);
        }, [&](auto bytes) {
            Frame expected = ++writes == 1 ? level : charge;
            CHECK(!expected.empty() && writes <= 2);
            expected.resize(out);
            CHECK(std::ranges::equal(expected, bytes));
            return int(out) - (error == 11);
        });
        CHECK(writes == (sample.percent && !charge.empty() ? 2 : error == 5 ? 2 : 1));
        CHECK(reads <= 8);
        return sample;
    }
};

void exchanges()
{
    const Script cloud{Protocol::cloud_ii, {6,255,187,2}, {6,255,187,3}, 52,20,7,4};
    const Script arctis{Protocol::arctis, {6,18}, {}, 2,8,3,2};
    const Script cloud_s{Protocol::cloud_iii_s, {12,2,3,1,0,6}, {12,2,3,1,0,72}, 64,64,6,6};
    for (const auto& s : {cloud, cloud_s, arctis}) {
        const bool steel = s.protocol == Protocol::arctis;
        const int state = steel ? 3 : 1;
        for (int n : {0, 1, 59, 100}) {
            const auto sample = s.run(n, state);
            CHECK(sample.percent == n && sample.connection == Connection::responding);
            CHECK(sample.charge == (steel ? Charge::unknown : Charge::charging));
        }
        CHECK(s.run(101, state).fault == Fault::invalid);
        CHECK(s.run(76, state, 1).fault == Fault::timeout);
        CHECK(s.run(76, state, 2).fault == Fault::transport);
        CHECK(s.run(76, state, 3).percent == 76);
        CHECK(s.run(76, state, 4).fault == Fault::transport);
        CHECK(s.run(76, state, 11).fault == Fault::transport);
        for (int error : {6,7,8,9,10}) CHECK(s.run(76, state, error).fault == Fault::invalid);
        if (!steel) {
            CHECK(s.run(16, 0).charge == Charge::not_charging);
            CHECK(s.run(16, 2).charge == Charge::unknown);
            CHECK(s.run(16, 255).charge == Charge::unknown);
            CHECK(s.run(16, 1, 5).fault == Fault::timeout);
        }
    }
    CHECK(arctis.run(75, 1).connection == Connection::absent);
    CHECK(arctis.run(75, 255).fault == Fault::invalid);
    CHECK(cloud_s.run(255, 0).connection == Connection::absent);
    CHECK(cloud.run(255, 0).fault == Fault::invalid);
}

void discovery()
{
    char pattern[] = "/tmp/battery-headset-XXXXXX";
    const fs::path root = mkdtemp(pattern);
    struct Cleanup { fs::path path; ~Cleanup() { fs::remove_all(path); } } cleanup{root};
    const auto nodes = root / "class";
    unsigned index = 0;
    auto add = [&](const Model& model, std::string serial, Frame descriptor,
                   std::string interface = "03", std::string driver = "hid-generic") {
        const auto number = std::to_string(++index);
        const auto usb = root / number;
        const auto hid = usb / "interface" / "0003:synthetic";
        const auto node = nodes / ("hidraw" + number);
        fs::create_directories(hid);
        fs::create_directories(node);
        fs::create_directory_symlink(hid, node / "device");
        fs::create_symlink("/drivers/" + driver, hid / "driver");
        std::ofstream(usb / "idVendor") << model.vendor;
        std::ofstream(usb / "idProduct") << model.product;
        std::ofstream(usb / "bcdDevice") << "0123";
        std::ofstream(usb / "serial") << serial;
        std::ofstream(hid.parent_path() / "bInterfaceNumber") << interface;
        std::ofstream(hid / "report_descriptor").write(reinterpret_cast<char*>(descriptor.data()), descriptor.size());
        return node;
    };
    for (const auto& model : models) {
        const auto spec = collection(model.protocol);
        Frame descriptor{6, static_cast<unsigned char>(spec.usage >> 16), static_cast<unsigned char>(spec.usage >> 24),
            10, static_cast<unsigned char>(spec.usage), static_cast<unsigned char>(spec.usage >> 8),
            0xa1,1, 0x85,spec.id, 0x75,8, 0x95,static_cast<unsigned char>(spec.input-1), 0x81,2,
            0x95,static_cast<unsigned char>(spec.output-1), 0x91,2, 0xc0};
        CHECK(hid::matches(descriptor, spec));
        for (int pos : {1,4,7,9,11,13,15,18,19,20}) {
            auto bad = descriptor;
            bad[pos] ^= 1;
            CHECK(!hid::matches(bad, spec));
        }
        add(model, "unit-one", descriptor);
        add(model, "unit-two", descriptor);
        add(model, "wrong", descriptor, "02");
        add(model, "kernel", descriptor, "03", "hid-steelseries-arctis");
        descriptor.pop_back();
        add(model, "truncated", descriptor);
    }
    auto found = scan_hidraw(nodes);
    CHECK(found.size() == 2 * models.size());
    for (const auto& [id, ep] : found)
        CHECK(ep.provider && ep.provider->experimental && id.find("unit") == std::string::npos);
    const Frame desc{6,144,255,10,3,3,161,1,133,6,117,8,149,19,129,2,149,51,145,2,192};
    const auto duplicate = add(models.front(), "unit-one", desc);
    const auto id = unit_key("03f0","018b","unit-one","");
    CHECK(scan_hidraw(nodes).at(id).provider->poll({}).fault == Fault::ambiguous);
    fs::remove(duplicate / "device");
    fs::remove(nodes / "hidraw1/device");
    add(models.front(), "unit-one", desc);
    CHECK(scan_hidraw(nodes).at(id).instance != found.at(id).instance);
    CHECK(!identify("03f0","018b","ZZZZ","03"));
    CHECK(!identify("03f0","0d93","0123","03"));
    CHECK(!identify("1038","2202","0123","03"));
    for (const auto& profile : cached) CHECK(cached_model(profile.vendor, profile.product) == &profile);
    CHECK(!cached_model("1038", "2202") && !cached_model("1b1c", "0a52"));
}

void retention()
{
    Monitor monitor(10s, 10ms);
    const auto id = unit_key("03f0", "02cc", "test", "");
    monitor.add({id, "Cloud III S", [count = 0](auto) mutable -> Sample {
        if (++count == 1) return {Connection::responding, 57, Charge::charging, Fault::none,
                                  Transport::wireless, "same"};
        return {Connection::unknown, {}, Charge::unknown, Fault::timeout, Transport::wireless, "same"};
    }, true});
    for (int i = 1; i <= 2; ++i) {
        monitor.start(1);
        CHECK(monitor.wait_for_round(i, 1s));
        monitor.stop();
    }
    std::this_thread::sleep_for(15ms);
    const auto state = monitor.snapshots(true).front();
    CHECK(!state.last_percent && !state.sample.percent && state.sample.charge == Charge::unknown);
    CHECK(state.sample.fault == Fault::timeout && state.availability == Availability::unavailable);
}
} // namespace

int main()
{
    try { exchanges(); discovery(); retention(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
