#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace battery {
using Clock = std::chrono::steady_clock;
enum class Connection { unknown, absent, responding, sleeping };
enum class Transport { wireless, usb };
enum class Charge { unknown, not_charging, charging, full };
enum class Fault { none, timeout, invalid, access, ambiguous, incompatible, transport };
enum class Availability { unavailable, current, stale };

struct Sample {
    Connection connection = Connection::unknown;
    std::optional<int> percent;
    Charge charge = Charge::unknown;
    Fault fault = Fault::none;
    Transport transport = Transport::wireless;
    // Ephemeral HID instance, never serialized. Empty disables extended retention.
    std::string instance{};
};

struct Snapshot {
    std::string id;
    std::string name;
    Sample sample;
    Clock::time_point updated{};
    std::size_t sequence = 0;
    std::optional<int> last_percent{};
    Clock::time_point last_valid{};
    std::optional<Clock::time_point> next_transition{};
    Availability availability = Availability::unavailable;
    bool experimental = false;
    std::string attachment{}; // Scan identity, independent of provider-specific sample tokens.
};

struct Provider {
    std::string id;
    std::string name;
    // Resolve the target on every call. Bound I/O and honor cancellation when possible.
    std::function<Sample(std::stop_token)> poll;
    bool experimental = false;
};

class Monitor {
public:
    explicit Monitor(Clock::duration period = std::chrono::seconds(10),
                     Clock::duration retention = std::chrono::seconds(60));
    ~Monitor();
    // Registration and lifecycle calls belong to the owner thread.
    void add(Provider provider, bool visible = true);
    // Keys are logical IDs, values identify a particular attachment.
    struct Attachment {
        std::string instance;
        std::shared_ptr<const Provider> provider;
        Attachment(std::string key = {}, std::shared_ptr<const Provider> target = {})
            : instance(std::move(key)), provider(std::move(target)) {}
        Attachment(const char* key) : instance(key) {}
    };
    using Presence = std::map<std::string, Attachment>;
    void discover(std::function<Presence()> scan);
    struct Mirror { Sample sample; Clock::time_point expires; };
    using Mirrors = std::map<std::string, Mirror>;
    void set_mirrors(Mirrors mirrors);
    // Called on worker threads after publication. Keep the callback nonblocking.
    void start(std::size_t max_polls = 0, std::function<void()> on_update = {});
    void stop();
    std::vector<Snapshot> snapshots(bool keepLast = false) const;
    bool wait_for_update(std::size_t seen, Clock::duration timeout) const;
    bool wait_for_scan(std::size_t round, Clock::duration timeout) const;
    bool wait_for_round(std::size_t round, Clock::duration timeout) const;

private:
    void schedule(std::stop_token token, std::size_t rounds);
    void consume(std::stop_token token);
    void publish(const std::string& id, Sample sample);
    struct Job {
        std::shared_ptr<const Provider> provider;
        std::string instance;
        std::stop_source cancel;
        bool obsolete = false;
    };
    Clock::duration period_;
    Clock::duration retention_;
    std::map<std::string, std::shared_ptr<const Provider>> providers_;
    std::function<Presence()> scan_;
    std::size_t scans_ = 0, publications_ = 0;
    Mirrors mirrors_;
    std::map<std::string, Job> pending_;
    std::deque<std::string> queue_;
    std::condition_variable_any ready_;
    std::jthread scheduler_;
    mutable std::mutex mutex_;
    mutable std::condition_variable changed_;
    std::map<std::string, Snapshot> states_;
    std::function<void()> on_update_;
    std::vector<std::jthread> workers_;
};
} // namespace battery
