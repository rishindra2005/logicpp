#pragma once

#include <cstdint>
#include <compare>
#include <functional>
#include <queue>
#include <vector>
#include <optional>
#include <limits>
#include <unordered_map>
#include "logicpp/core/types.hpp"

namespace logicpp::core {

enum class EventPriority : uint8_t {
    HighPriorityClock = 0, // Clocks and synchronous external inputs
    Evaluation        = 1, // Gate / component evaluation phase
    Commit            = 2, // Net resolution and commit phase
    Notification      = 3  // Observers, VCD dumpers, waveform monitors
};

enum class DelayModel : uint8_t {
    Inertial, // Suppresses pulses shorter than delay (standard semiconductor gates)
    Transport // Faithfully transmits all pulses after delay (transmission lines/PCB)
};

struct EventKey {
    SimTime       time{0};
    DeltaCycle    delta{0};
    EventPriority priority{EventPriority::Evaluation};
    EventSequence sequence{0};

    constexpr auto operator<=>(const EventKey& other) const noexcept = default;
};

using EventCallback = std::function<void()>;

struct Event {
    EventKey      key;
    EventCallback action;
    PinId         target_pin{InvalidPinId};
    uint64_t      generation{0}; // For O(1) inertial cancellation

    [[nodiscard]] bool operator>(const Event& other) const noexcept {
        return key > other.key;
    }
};

class EventQueue {
public:
    EventQueue() = default;
    ~EventQueue() = default;

    EventQueue(const EventQueue&) = delete;
    EventQueue& operator=(const EventQueue&) = delete;
    EventQueue(EventQueue&&) noexcept = default;
    EventQueue& operator=(EventQueue&&) noexcept = default;

    // Push generic callback event
    void push(SimTime time, DeltaCycle delta, EventPriority priority, EventCallback action) {
        Event ev{
            .key        = {time, delta, priority, next_sequence_++},
            .action     = std::move(action),
            .target_pin = InvalidPinId,
            .generation = 0
        };
        queue_.push(std::move(ev));
    }

    // Push pin update event with generational cancellation tracking
    void push_pin_event(SimTime time, DeltaCycle delta, EventPriority priority,
                        PinId pin, uint64_t generation, EventCallback action) {
        Event ev{
            .key        = {time, delta, priority, next_sequence_++},
            .action     = std::move(action),
            .target_pin = pin,
            .generation = generation
        };
        queue_.push(std::move(ev));
    }

    [[nodiscard]] bool empty() const noexcept {
        return queue_.empty();
    }

    [[nodiscard]] size_t size() const noexcept {
        return queue_.size();
    }

    [[nodiscard]] const Event& peek() const {
        return queue_.top();
    }

    Event pop() {
        Event top_event = std::move(const_cast<Event&>(queue_.top()));
        queue_.pop();
        return top_event;
    }

    [[nodiscard]] std::optional<SimTime> next_event_time() const noexcept {
        if (queue_.empty()) return std::nullopt;
        return queue_.top().key.time;
    }

    [[nodiscard]] std::optional<DeltaCycle> next_event_delta() const noexcept {
        if (queue_.empty()) return std::nullopt;
        return queue_.top().key.delta;
    }

    // Invalidate pending inertial events for a specific pin in O(1)
    uint64_t invalidate_pin_events(PinId pin) {
        return ++pin_generations_[pin];
    }

    [[nodiscard]] uint64_t get_pin_generation(PinId pin) const {
        auto it = pin_generations_.find(pin);
        return (it != pin_generations_.end()) ? it->second : 0ULL;
    }

    [[nodiscard]] bool is_event_valid(const Event& ev) const {
        if (ev.target_pin == InvalidPinId) {
            return true; // Non-pin events are unconditionally valid
        }
        return ev.generation == get_pin_generation(ev.target_pin);
    }

    void clear() {
        while (!queue_.empty()) {
            queue_.pop();
        }
        pin_generations_.clear();
        next_sequence_ = 0;
    }

private:
    std::priority_queue<Event, std::vector<Event>, std::greater<Event>> queue_;
    std::unordered_map<PinId, uint64_t> pin_generations_;
    EventSequence next_sequence_{0};
};

} // namespace logicpp::core

namespace logicpp {
    using EventPriority = core::EventPriority;
    using DelayModel    = core::DelayModel;
    using EventKey      = core::EventKey;
    using EventCallback = core::EventCallback;
    using Event         = core::Event;
    using EventQueue    = core::EventQueue;
} // namespace logicpp

