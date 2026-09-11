#pragma once

#include <cstdint>
#include <string_view>
#include <vector>
#include <algorithm>
#include "logicpp/core/types.hpp"

namespace logicpp::core {

enum class SimStatus : uint8_t {
    Idle,
    Running,
    Paused,
    Quiescent,
    OscillationHalted,
    BreakpointHit,
    Error
};

[[nodiscard]] constexpr std::string_view to_string(SimStatus status) noexcept {
    switch (status) {
        case SimStatus::Idle:              return "Idle";
        case SimStatus::Running:           return "Running";
        case SimStatus::Paused:            return "Paused";
        case SimStatus::Quiescent:         return "Quiescent";
        case SimStatus::OscillationHalted: return "OscillationHalted";
        case SimStatus::BreakpointHit:     return "BreakpointHit";
        case SimStatus::Error:             return "Error";
    }
    return "Unknown";
}

// ============================================================================
// Pure C++ Abstract Observer Interface (Zero Qt / GUI dependencies)
// ============================================================================
class ISimulationListener {
public:
    virtual ~ISimulationListener() = default;

    // Fired when a net commits a new resolved value
    virtual void on_net_state_changed(NetId net_id, const LogicVector& new_value) {}

    // Fired when simulation clock time advances (T -> T')
    virtual void on_time_advanced(SimTime new_time, DeltaCycle delta) {}

    // Fired when a delta cycle concludes within the current tick
    virtual void on_delta_cycle_finished(DeltaCycle delta) {}

    // Fired when all delta cycles settle and quiescence is reached for time T
    virtual void on_step_finished(SimTime current_time) {}

    // Fired when the simulation changes execution state
    virtual void on_simulation_status_changed(SimStatus status) {}
    virtual void on_status_changed(SimStatus status) { on_simulation_status_changed(status); }

    // Fired when loop oscillation breaker intervenes
    virtual void on_oscillation_detected(NetId net_id, uint32_t toggle_count) {}
    virtual void on_oscillation_warning(NetId net_id, DeltaCycle delta, uint32_t toggle_count) {
        (void)delta;
        on_oscillation_detected(net_id, toggle_count);
    }

    // Fired on runtime simulation errors (e.g. invalid memory access, Verilog eval error)
    virtual void on_error(std::string_view message) {}
    virtual void on_runtime_error(std::string_view message) { on_error(message); }
};

// ============================================================================
// High-Performance Listener Dispatcher
// ============================================================================
class SimulationListenerDispatcher : public ISimulationListener {
public:
    void add_listener(ISimulationListener* listener) {
        if (listener && std::find(listeners_.begin(), listeners_.end(), listener) == listeners_.end()) {
            listeners_.push_back(listener);
        }
    }

    void remove_listener(ISimulationListener* listener) {
        std::erase(listeners_, listener);
    }

    void clear() noexcept {
        listeners_.clear();
    }

    [[nodiscard]] bool empty() const noexcept {
        return listeners_.empty();
    }

    [[nodiscard]] size_t size() const noexcept {
        return listeners_.size();
    }

    void on_net_state_changed(NetId net_id, const LogicVector& new_value) override {
        for (auto* listener : listeners_) {
            listener->on_net_state_changed(net_id, new_value);
        }
    }

    void on_time_advanced(SimTime new_time, DeltaCycle delta) override {
        for (auto* listener : listeners_) {
            listener->on_time_advanced(new_time, delta);
        }
    }

    void on_delta_cycle_finished(DeltaCycle delta) override {
        for (auto* listener : listeners_) {
            listener->on_delta_cycle_finished(delta);
        }
    }

    void on_step_finished(SimTime current_time) override {
        for (auto* listener : listeners_) {
            listener->on_step_finished(current_time);
        }
    }

    void on_simulation_status_changed(SimStatus status) override {
        for (auto* listener : listeners_) {
            listener->on_simulation_status_changed(status);
        }
    }

    void on_status_changed(SimStatus status) override {
        for (auto* listener : listeners_) {
            listener->on_status_changed(status);
        }
    }

    void on_oscillation_detected(NetId net_id, uint32_t toggle_count) override {
        for (auto* listener : listeners_) {
            listener->on_oscillation_detected(net_id, toggle_count);
        }
    }

    void on_oscillation_warning(NetId net_id, DeltaCycle delta, uint32_t toggle_count) override {
        for (auto* listener : listeners_) {
            listener->on_oscillation_warning(net_id, delta, toggle_count);
        }
    }

    void on_error(std::string_view message) override {
        for (auto* listener : listeners_) {
            listener->on_error(message);
        }
    }

    void on_runtime_error(std::string_view message) override {
        for (auto* listener : listeners_) {
            listener->on_runtime_error(message);
        }
    }

private:
    std::vector<ISimulationListener*> listeners_;
};

} // namespace logicpp::core

namespace logicpp {
    using SimStatus                    = core::SimStatus;
    using ISimulationListener          = core::ISimulationListener;
    using SimulationListenerDispatcher = core::SimulationListenerDispatcher;
    using core::to_string;
} // namespace logicpp

