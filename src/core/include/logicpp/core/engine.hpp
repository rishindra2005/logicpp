#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <functional>
#include "logicpp/core/types.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/component.hpp"
#include "logicpp/core/event_queue.hpp"
#include "logicpp/core/listener.hpp"

namespace logicpp::core {

struct EngineConfig {
    uint32_t   max_net_toggles_per_tick{500};   // Threshold 1: per-net oscillation breaker
    uint32_t   max_delta_cycles_per_tick{5000}; // Threshold 2: per-tick delta cycle ceiling
    DelayModel default_delay_model{DelayModel::Inertial};
    SimTime    default_gate_delay{0};           // Default gate delay in ticks (0 = pure delta)
};

struct EngineStats {
    uint64_t total_ticks{0};
    uint64_t total_delta_cycles{0};
    uint64_t total_events_processed{0};
    uint64_t oscillations_detected{0};
};

class SimulationEngine {
public:
    explicit SimulationEngine(EngineConfig config = {});
    ~SimulationEngine();

    // Non-copyable, movable
    SimulationEngine(const SimulationEngine&) = delete;
    SimulationEngine& operator=(const SimulationEngine&) = delete;
    SimulationEngine(SimulationEngine&&) noexcept;
    SimulationEngine& operator=(SimulationEngine&&) noexcept;

    // Configuration & Stats
    void configure(const EngineConfig& config);
    [[nodiscard]] const EngineConfig& config() const noexcept;
    [[nodiscard]] const EngineStats& stats() const noexcept;
    void reset_stats() noexcept;

    // Simulation Execution Control
    void reset();                             // Reinitialize circuit state, time=0, delta=0
    bool step_delta();                        // Executes single delta cycle. Returns true if active, false if quiescent/halted
    bool step_tick(uint32_t tick_count = 1);  // Advances simulation time by tick_count ticks
    void run_until(SimTime target_time);       // Simulates until target_time is reached
    void run_for(SimTime duration);           // Simulates for duration ticks
    void pause();
    void stop();

    // Event & Delay Scheduling APIs
    void schedule_action(SimTime delay_ticks, DeltaCycle delta, EventPriority priority, EventCallback action);
    void schedule_event(SimTime time, uint32_t delta, EventCallback cb);
    void schedule_event(SimTime time, uint32_t delta, EventPriority priority, EventCallback cb);
    void schedule_pin_update(PinId pin, const LogicVector& new_val, SimTime delay_ticks, DelayModel model);
    void stage_pin_value(PinId pin, const LogicVector& new_val); // Phase 1 staged pin assignment (zero delay)

    // Oscillation Breaker Trigger
    void trigger_oscillation_breaker(NetId offending_net, uint32_t toggle_count);

    // State Inspection & Interactive Poking
    [[nodiscard]] SimTime current_time() const noexcept;
    [[nodiscard]] DeltaCycle current_delta() const noexcept;
    [[nodiscard]] SimStatus status() const noexcept;
    [[nodiscard]] const LogicVector& get_net_value(NetId net) const;
    [[nodiscard]] const LogicVector& get_pin_value(PinId pin) const;
    void poke_pin(PinId pin, const LogicVector& val);
    void poke_net(NetId net, const LogicVector& val);

    // Observer Pattern
    void add_listener(ISimulationListener* listener);
    void remove_listener(ISimulationListener* listener);

    // Netlist & Graph Registration
    [[nodiscard]] Netlist& netlist() noexcept;
    [[nodiscard]] const Netlist& netlist() const noexcept;
    ComponentId add_component(std::unique_ptr<Component> comp);
    NetId create_net(std::string name, uint8_t bit_width = 1, PullMode pull = PullMode::None);
    void connect_pin_to_net(PinId pin, NetId net);
    ElaborationResult elaborate();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace logicpp::core

namespace logicpp {
    using EngineConfig     = core::EngineConfig;
    using EngineStats      = core::EngineStats;
    using SimulationEngine = core::SimulationEngine;
} // namespace logicpp

