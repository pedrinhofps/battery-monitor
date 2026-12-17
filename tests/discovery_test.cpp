#include "core/discovery.hpp"
#include "core/catalog.hpp"
#include "atk_experiment/models.hpp"

#include <fstream>
#include <iostream>
#include <unistd.h>

using namespace battery;
namespace fs = std::filesystem;
using atk_experiment::identify;
static_assert(identify("373b", "1115", "0100")->protocol == atk_experiment::Protocol::v1);
static_assert(identify("373b", "1263", "0800")->protocol == atk_experiment::Protocol::v2);
static_assert(identify("3554", "f58f", "0315")->interface_number == "01");
static_assert(identify("373b", "1017", "0218")->interface_number == "01");
static_assert(identify("373b", "124c", "0800")->protocol == atk_experiment::Protocol::v2);
static_assert(!identify("373b", "1263", "0801") && !identify("373b", "1337", "0800"));
static_assert(!identify("373b", "1216", "0800") && !identify("373b", "10c9", "0100"));
static_assert(!identify("373b", "1264", "0801") && !identify("373b", "11b6", "0301"));
static_assert(!identify("373b", "1040", "0214") && !identify("3554", "f505", "0110"));
static_assert(!identify("373b", "1300", "0800") && !identify("373b", "1115", ""));

int main(int argc, char**)
{
    if (argc == 2) {
        // Manual passive check: neither print identifiers nor call any provider.
        const auto present = scan_hidraw("/sys/class/hidraw");
        std::cout << "Ghost " << present.contains(atk_id) << " MCHOSE " << present.contains(mchose_id)
                  << " total " << present.size() << '\n';
        return 0;
    }
    char pattern[] = "/tmp/battery-discovery-XXXXXX";
    const fs::path root = mkdtemp(pattern);
    struct Cleanup { fs::path path; ~Cleanup() { fs::remove_all(path); } } cleanup{root};
    const auto nodes = root / "class";
    auto add = [&](std::string index, std::string pid, std::string rev, std::string serial, bool v2) {
        auto usb = root / index;
        auto interface = usb / "interface";
        auto hid = interface / "0003:synthetic";
        auto node = nodes / ("hidraw" + index);
        fs::create_directories(hid);
        fs::create_directories(node);
        fs::create_directory_symlink(hid, node / "device");
        fs::create_symlink("/drivers/hid-generic", hid / "driver");
        std::ofstream(usb / "idVendor") << "373b";
        std::ofstream(usb / "idProduct") << pid;
        std::ofstream(usb / "bcdDevice") << rev;
        std::ofstream(usb / "serial") << serial;
        std::ofstream(interface / "bInterfaceNumber") << "02";
        unsigned char descriptor[]{6,2,255,9,2,0xa1,1,0x85,8,0x95,16,0x75,8,0x91,2,0x81,0,0xc0};
        if (v2) { descriptor[1] = 5; descriptor[4] = 1; descriptor[10] = 63; }
        std::ofstream(hid / "report_descriptor").write(reinterpret_cast<char*>(descriptor), sizeof descriptor);
    };
    add("0", "1115", "0100", "first", false);
    add("1", "1115", "0100", "second", false);
    add("2", "1115", "0100", "wrong-protocol", true);
    add("3", "1216", "0800", "shared", true);
    add("4", "1263", "0800", "wrong-protocol", false);
    add("5", "ffff", "0100", "unknown", false);
    add("6", "1264", "0800", "pair", true);
    add("7", "11dc", "0800", "pair", true);
    add("8", "1263", "0800", "plus2", true);
    add("11", "1017", "0218", "wrong-interface", false);
    auto found = scan_hidraw(nodes);
    if (found.size() != 4) return 1;
    for (const auto& [id, entry] : found) {
        if (!entry.provider || entry.provider->id != id || id.find("first") != std::string::npos) return 2;
        if (id.starts_with("usb:373b:1264:") && !entry.instance.starts_with((root / "6").string())) return 3;
    }
    fs::remove(nodes / "hidraw0/device");
    if (scan_hidraw(nodes).size() != 3) return 4;
    add("9", "1115", "0100", "first", false);
    auto again = scan_hidraw(nodes);
    if (again.size() != 4) return 5;
    for (const auto& [id, entry] : found) if (!again.contains(id)) return 6;
    add("10", "1115", "0100", "first", false);
    for (const auto& [id, entry] : scan_hidraw(nodes))
        if (entry.instance.empty() && entry.provider->poll({}).fault == Fault::ambiguous) return 0;
    return 7;
}
