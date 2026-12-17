#include "discovery.hpp"
#include "native.hpp"
#include "headset_endpoint.hpp"
#include "catalog.hpp"
#include "atk_experiment/endpoint.hpp"

#include <fstream>
#include <set>

namespace battery {
namespace fs = std::filesystem;
namespace atk = atk_experiment;

Sample atk_sample(const atk::Result& result);

namespace {
std::string attribute(const fs::path& path)
{
    std::ifstream file(path);
    std::string value;
    std::getline(file, value);
    return value;
}

void add_endpoint(Monitor::Presence& result, const std::string& id, std::vector<atk::Endpoint>& group)
{
    auto& attachment = result[id];
    auto& first = group.front();
    const auto& model = *first.model;
    // Same serial, different transport and exactly one endpoint on each side.
    if (group.size() == 2 && model.wireless != group.back().model->wireless) {
        if (model.wireless) std::swap(first, group.back());
    } else if (group.size() != 1) {
        attachment.provider = std::make_shared<Provider>(Provider{id, std::string(model.name),
            [](auto) { return Sample{Connection::unknown, {}, Charge::unknown, Fault::ambiguous}; }, true});
        return;
    }
    attachment.instance = first.instance;
    attachment.provider = std::make_shared<Provider>(Provider{id, std::string(model.name),
        [ep = std::move(first)](std::stop_token token) {
            return atk_sample(atk::query_endpoint(ep, token));
        }, true});
}
} // namespace

Monitor::Presence scan_hidraw(const fs::path& root)
{
    std::map<std::string, std::set<std::string>> attachments;
    std::map<std::string, std::vector<atk::Endpoint>> endpoints;
    Monitor::Presence result;
    std::error_code error;
    if (!fs::exists(root)) return {};
    for (const auto& entry : fs::directory_iterator(root)) {
        const auto node = entry.path().filename().string();
        if (!node.starts_with("hidraw") || node.size() == 6 ||
            node.find_first_not_of("0123456789", 6) != std::string::npos) continue;
        const auto hid = fs::canonical(entry.path() / "device", error);
        if (error || !hid.filename().string().starts_with("0003:")) continue;
        const auto interface = hid.parent_path();
        const auto usb = interface.parent_path();
        const auto vendor = attribute(usb / "idVendor"), product = attribute(usb / "idProduct");
        const auto revision = attribute(usb / "bcdDevice");
        const auto number = attribute(interface / "bInterfaceNumber");
        if (const auto* target = native_target(vendor, product, revision)) {
            if (target->interface_number == number)
                attachments[std::string(target->logical_id)].insert(hid.string());
            continue;
        }
        const auto* model = atk::identify(vendor, product, revision);
        const auto* headset = headsets::identify(vendor, product, revision, number);
        if ((!model && !headset) || (model && !model->interface_number.empty() && number != model->interface_number) ||
            number.size() != 2 || number.find_first_not_of("0123456789abcdef") != std::string::npos ||
            fs::read_symlink(hid / "driver", error).filename() != "hid-generic") continue;
        std::ifstream file(hid / "report_descriptor", std::ios::binary);
        std::vector<unsigned char> descriptor(HID_API_MAX_REPORT_DESCRIPTOR_SIZE + 1);
        file.read(reinterpret_cast<char*>(descriptor.data()), descriptor.size());
        if (file.bad() || !file.eof()) continue;
        descriptor.resize(file.gcount());
        if (headset) {
            if (!hid::matches(descriptor, headsets::collection(headset->protocol))) continue;
            const auto id = unit_key(vendor, product, attribute(usb / "serial"), usb.string());
            auto& attachment = result[id];
            Provider provider{id, std::string(headset->name), {}, true};
            if (attachment.provider) {
                attachment.instance.clear();
                provider.poll = [](auto) { return Sample{Connection::unknown, {}, Charge::unknown, Fault::ambiguous}; };
            } else {
                attachment.instance = hid.string();
                headsets::Endpoint ep{headset, "/dev/" + node, attachment.instance, revision, number, std::move(descriptor)};
                provider.poll = [ep = std::move(ep)](auto token) { return headsets::query(ep, token); };
            }
            attachment.provider = std::make_shared<Provider>(std::move(provider));
            continue;
        }
        if (!atk::matches_descriptor(*model, descriptor)) continue;
        endpoints[atk::unit_key(*model, attribute(usb / "serial"), usb.string())].push_back(
            {model, "/dev/" + node, hid.string(), revision, number, std::move(descriptor)});
    }
    for (const auto& [id, paths] : attachments)
        for (const auto& path : paths) {
            if (!result[id].instance.empty()) result[id].instance += '\n';
            result[id].instance += path;
        }
    for (auto& [id, group] : endpoints) add_endpoint(result, id, group);
    return result;
}

Monitor::Presence scan_receivers() { return scan_hidraw("/sys/class/hidraw"); }
} // namespace battery
