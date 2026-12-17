#include "monitor.hpp"
#include "catalog.hpp"

#include <algorithm>
#include <stdexcept>

namespace battery {
Monitor::Monitor(Clock::duration period, Clock::duration retention)
    : period_(period), retention_(retention)
{
    if (period <= Clock::duration::zero() || retention <= Clock::duration::zero()) throw std::invalid_argument("Invalid period");
}

Monitor::~Monitor() { stop(); }

void Monitor::add(Provider provider, bool visible)
{
    if (scheduler_.joinable()) throw std::logic_error("Monitor already started");
    if (provider.id.empty() || !provider.poll || providers_.contains(provider.id))
        throw std::invalid_argument("Invalid or duplicate provider");
    if (visible) {
        Snapshot state{provider.id, provider.name, {}};
        state.experimental = provider.experimental;
        states_.emplace(provider.id, std::move(state));
    }
    auto entry = std::make_shared<Provider>(std::move(provider));
    providers_.emplace(entry->id, entry);
}

void Monitor::discover(std::function<Presence()> scan)
{
    if (scheduler_.joinable()) throw std::logic_error("Monitor already started");
    scan_ = std::move(scan);
}

void Monitor::set_mirrors(Mirrors mirrors)
{
    std::lock_guard lock(mutex_);
    mirrors_ = std::move(mirrors);
}

void Monitor::start(std::size_t max_polls, std::function<void()> on_update)
{
    if (scheduler_.joinable()) throw std::logic_error("Monitor already started");
    {
        std::lock_guard lock(mutex_);
        scans_ = 0;
    }
    on_update_ = std::move(on_update);
    scheduler_ = std::jthread([this, max_polls](std::stop_token token) { schedule(token, max_polls); });
}

void Monitor::stop()
{
    if (!scheduler_.joinable()) return;
    scheduler_.request_stop();
    scheduler_.join();
    for (auto& worker : workers_) worker.request_stop();
    std::vector<std::stop_source> cancellations;
    {
        std::lock_guard lock(mutex_);
        for (auto& [id, job] : pending_) cancellations.push_back(job.cancel);
    }
    for (auto& source : cancellations) source.request_stop();
    workers_.clear();
    std::lock_guard lock(mutex_);
    queue_.clear();
    pending_.clear();
}

void Monitor::schedule(std::stop_token token, std::size_t rounds)
{
    std::mutex timer_mutex;
    std::condition_variable_any timer;
    auto due = Clock::now();
    while (!token.stop_requested()) {
        Presence present;
        bool failed = false;
        try {
            if (scan_) present = scan_();
            else for (const auto& [id, provider] : providers_) present.emplace(id, id);
        } catch (...) {
            failed = true;
        }
        std::vector<std::stop_source> cancellations;
        bool updated = false;
        std::size_t count;
        {
            std::lock_guard lock(mutex_);
            if (token.stop_requested()) break;
            for (auto& [id, job] : pending_) {
                auto it = present.find(id);
                if (it == present.end() || it->second.instance != job.instance) {
                    job.obsolete = true;
                    cancellations.push_back(job.cancel);
                }
            }
            // Keep one disconnected publication for clients, then free dynamic instances.
            std::erase_if(states_, [&](const auto& item) {
                const bool expired = !providers_.contains(item.first) && !present.contains(item.first) &&
                                     item.second.sample.connection == Connection::absent;
                updated |= expired;
                return expired;
            });
            for (auto& [id, state] : states_) {
                if (const auto found = present.find(id); found != present.end()) {
                    if (state.attachment != found->second.instance) {
                        // Invalidate before waiting for cancellation or a replacement poll.
                        state.attachment = found->second.instance;
                        state.sample = {};
                        state.last_percent.reset();
                        state.last_valid = {};
                        updated |= state.sequence != 0;
                    }
                    continue;
                }
                Sample sample{Connection::absent, {}};
                if (failed) sample = {Connection::unknown, {}, Charge::unknown, Fault::transport};
                updated |= !state.sequence || state.sample.connection != sample.connection ||
                           state.sample.fault != sample.fault;
                publish(id, sample);
            }
            for (const auto& [id, attachment] : present) {
                if (pending_.contains(id)) continue;
                const auto& instance = attachment.instance;
                const auto it = providers_.find(id);
                auto provider = it == providers_.end() ? attachment.provider : it->second;
                if (!provider || !provider->poll || provider->id != id) continue;
                if (!states_.contains(id)) {
                    Snapshot state{id, provider->name, {}};
                    state.experimental = provider->experimental;
                    state.attachment = instance;
                    states_.emplace(id, std::move(state));
                }
                const auto mirror = mirrors_.find(id);
                if (mirror != mirrors_.end() && mirror->second.expires > Clock::now()) {
                    const auto& sample = mirror->second.sample;
                    if (!instance.empty() && instance == sample.instance && sample.percent &&
                        *sample.percent >= 0 && *sample.percent <= 100 &&
                        sample.connection == Connection::responding && sample.fault == Fault::none) {
                        publish(id, sample);
                        updated = true;
                        continue;
                    }
                }
                pending_.emplace(id, Job{provider, instance, {}});
                queue_.push_back(id);
            }
            ++scans_;
            count = pending_.size();
        }
        for (auto& source : cancellations) source.request_stop();
        while (workers_.size() < std::min<std::size_t>(4, count))
            workers_.emplace_back([this](std::stop_token stop) { consume(stop); });
        if (!count) workers_.clear();
        ready_.notify_all();
        changed_.notify_all();
        if (updated && on_update_) on_update_();
        if (rounds && --rounds == 0) break;
        due += period_ * (1 + (Clock::now() - due) / period_);
        std::unique_lock lock(timer_mutex);
        timer.wait_until(lock, token, due, [] { return false; });
    }
}

void Monitor::consume(std::stop_token token)
{
    while (!token.stop_requested()) {
        std::unique_lock lock(mutex_);
        ready_.wait(lock, token, [this] { return !queue_.empty(); });
        if (token.stop_requested()) break;
        auto id = std::move(queue_.front());
        queue_.pop_front();
        const auto job = pending_.at(id);
        lock.unlock();
        Sample sample;
        try {
            if (!job.obsolete && !job.cancel.stop_requested()) sample = job.provider->poll(job.cancel.get_token());
            if (sample.percent && (*sample.percent < 0 || *sample.percent > 100))
                sample = {Connection::unknown, {}, Charge::unknown, Fault::invalid};
        } catch (...) {
            sample.fault = Fault::transport;
        }
        lock.lock();
        const bool obsolete = pending_.at(id).obsolete;
        pending_.erase(id);
        if (obsolete || token.stop_requested() || job.cancel.stop_requested()) {
            changed_.notify_all();
            continue;
        }
        publish(id, std::move(sample));
        lock.unlock();
        changed_.notify_all();
        if (on_update_) on_update_();
    }
}

// Caller holds mutex_.
void Monitor::publish(const std::string& id, Sample sample)
{
    if (sample.fault != Fault::none || sample.connection != Connection::responding) {
        sample.percent.reset();
        sample.charge = Charge::unknown;
    }
    const auto now = Clock::now();
    auto& state = states_.at(id);
    // A cached level belongs to the transport that reported it.
    if (state.sample.transport != sample.transport || state.sample.instance != sample.instance)
        state.last_percent.reset();
    state.sample = sample;
    state.updated = now;
    if (sample.percent) {
        state.last_valid = now;
        state.last_percent = sample.percent;
    } else if (sample.connection == Connection::absent ||
               sample.fault == Fault::ambiguous || sample.fault == Fault::incompatible ||
               (now - state.last_valid >= retention_ &&
                (sample.instance.empty() || sample.fault != Fault::timeout))) {
        state.last_percent.reset();
    }
    ++state.sequence;
    ++publications_;
}

std::vector<Snapshot> Monitor::snapshots(bool keepLast) const
{
    std::lock_guard lock(mutex_);
    std::vector<Snapshot> result;
    const auto now = Clock::now();
    for (const auto& [id, state] : states_) {
        auto& copy = result.emplace_back(state);
        const bool retained = keepLast && id == atk_id && !copy.sample.instance.empty() &&
                              copy.sample.fault == Fault::timeout;
        if (!retained && now - copy.last_valid >= retention_) copy.last_percent.reset();
        if (copy.sample.percent && copy.last_percent && now - copy.updated < 2 * period_) {
            copy.next_transition = std::min(copy.updated + 2 * period_, copy.last_valid + retention_);
            copy.availability = Availability::current;
            copy.last_percent.reset();
        } else {
            copy.sample.percent.reset();
            copy.sample.charge = Charge::unknown;
            if (copy.last_percent) {
                copy.availability = Availability::stale;
                if (!retained) copy.next_transition = copy.last_valid + retention_;
            }
        }
    }
    return result;
}

bool Monitor::wait_for_update(std::size_t seen, Clock::duration timeout) const
{
    std::unique_lock lock(mutex_);
    return changed_.wait_for(lock, timeout, [&] {
        return publications_ > seen;
    });
}

bool Monitor::wait_for_scan(std::size_t round, Clock::duration timeout) const
{
    std::unique_lock lock(mutex_);
    return changed_.wait_for(lock, timeout, [&] { return scans_ >= round && pending_.empty(); });
}

bool Monitor::wait_for_round(std::size_t round, Clock::duration timeout) const
{
    std::unique_lock lock(mutex_);
    return changed_.wait_for(lock, timeout, [&] {
        return !states_.empty() && std::ranges::all_of(states_, [round](const auto& entry) {
            return entry.second.sequence >= round;
        });
    });
}
} // namespace battery
