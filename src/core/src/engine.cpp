#include "logicpp/core/engine.hpp"
#include <unordered_set>
#include <unordered_map>
#include <algorithm>

namespace logicpp::core {

struct SimulationEngine::Impl {
    SimulationEngine* engine_ptr_{nullptr};
    EngineConfig config_;
    EngineStats stats_;
    SimTime current_time_{0};
    DeltaCycle current_delta_{0};
    SimStatus status_{SimStatus::Idle};
    EventQueue event_queue_;
    Netlist netlist_;
    SimulationListenerDispatcher dispatcher_;

    std::unordered_map<PinId, LogicVector> pin_driven_values_;
    std::unordered_map<PinId, LogicVector> staged_pins_;
    std::unordered_set<NetId> active_nets_;

    std::vector<ComponentId> dirty_components_;
    std::unordered_set<ComponentId> dirty_set_;

    explicit Impl(SimulationEngine* owner, EngineConfig cfg)
        : engine_ptr_(owner), config_(cfg) {}

    void mark_component_dirty(ComponentId cid) {
        if (cid != InvalidComponentId && dirty_set_.insert(cid).second) {
            dirty_components_.push_back(cid);
        }
    }

    void stage_pin(PinId pin, const LogicVector& val) {
        staged_pins_[pin] = val;
        Pin* p = netlist_.get_pin(pin);
        if (p && p->connected_net != InvalidNetId) {
            active_nets_.insert(p->connected_net);
        }
    }

    void reset() {
        event_queue_.clear();
        current_time_ = 0;
        current_delta_ = 0;
        status_ = SimStatus::Idle;
        stats_ = {};
        staged_pins_.clear();
        pin_driven_values_.clear();
        active_nets_.clear();
        dirty_components_.clear();
        dirty_set_.clear();

        for (auto& net : netlist_.nets()) {
            net.toggle_count_in_tick = 0;
            net.current_value = LogicVector(net.bit_width, Logic4::Z);
            net.current_value.apply_pull(net.pull_mode);
        }

        for (auto& comp : netlist_.components()) {
            if (comp) {
                comp->reset(*engine_ptr_);
            }
        }

        for (size_t i = 0; i < netlist_.component_count(); ++i) {
            mark_component_dirty(static_cast<ComponentId>(i));
        }

        dispatcher_.on_simulation_status_changed(SimStatus::Idle);
    }

    void trigger_oscillation_breaker(NetId offending_net, uint32_t toggle_count) {
        stats_.oscillations_detected++;
        status_ = SimStatus::OscillationHalted;

        Net* net = netlist_.get_net(offending_net);
        if (net) {
            net->current_value = LogicVector::all_x(net->bit_width);
            dispatcher_.on_net_state_changed(offending_net, net->current_value);
            for (PinId pid : net->driver_pins) {
                pin_driven_values_[pid] = LogicVector::all_x(net->bit_width);
                staged_pins_.erase(pid);
            }
        }

        dirty_components_.clear();
        dirty_set_.clear();
        staged_pins_.clear();
        active_nets_.clear();

        dispatcher_.on_oscillation_detected(offending_net, toggle_count);
        dispatcher_.on_simulation_status_changed(SimStatus::OscillationHalted);
    }

    bool step_delta() {
        if (status_ == SimStatus::OscillationHalted || status_ == SimStatus::Error) {
            return false;
        }
        bool was_paused = (status_ == SimStatus::Paused);
        if (!was_paused) {
            status_ = SimStatus::Running;
        }

        // 1. Process HighPriorityClock events for (current_time_, current_delta_)
        while (!event_queue_.empty()) {
            const auto& ev = event_queue_.peek();
            if (ev.key.time > current_time_ || ev.key.delta > current_delta_) {
                break;
            }
            if (ev.key.priority != EventPriority::HighPriorityClock) {
                break;
            }
            auto event = event_queue_.pop();
            if (event_queue_.is_event_valid(event)) {
                stats_.total_events_processed++;
                if (event.action) event.action();
            }
        }

        // 2. Phase 1: Component Evaluation Phase
        std::vector<ComponentId> evaluating;
        if (!dirty_components_.empty()) {
            evaluating = std::move(dirty_components_);
            dirty_set_.clear();

            for (ComponentId cid : evaluating) {
                Component* comp = netlist_.get_component(cid);
                if (comp) {
                    comp->evaluate(*engine_ptr_);
                }
            }
        }

        // 3. Process Evaluation and Commit events scheduled for (current_time_, current_delta_)
        while (!event_queue_.empty()) {
            const auto& ev = event_queue_.peek();
            if (ev.key.time > current_time_ || ev.key.delta > current_delta_) {
                break;
            }
            if (ev.key.priority == EventPriority::Notification) {
                break;
            }
            auto event = event_queue_.pop();
            if (event_queue_.is_event_valid(event)) {
                stats_.total_events_processed++;
                if (event.action) event.action();
            }
        }

        // 4. Phase 2: Resolution & Commit Phase
        for (ComponentId cid : evaluating) {
            Component* comp = netlist_.get_component(cid);
            if (comp) {
                comp->commit(*engine_ptr_);
            }
        }

        for (const auto& [pid, val] : staged_pins_) {
            pin_driven_values_[pid] = val;
            Pin* pin = netlist_.get_pin(pid);
            if (pin && pin->connected_net != InvalidNetId) {
                active_nets_.insert(pin->connected_net);
            }
        }
        staged_pins_.clear();

        std::unordered_set<NetId> nets_to_resolve = std::move(active_nets_);
        active_nets_.clear();

        bool any_net_changed = false;
        for (NetId nid : nets_to_resolve) {
            Net* net = netlist_.get_net(nid);
            if (!net) continue;

            std::vector<LogicVector> driver_vals;
            driver_vals.reserve(net->driver_pins.size());
            for (PinId pid : net->driver_pins) {
                auto it = pin_driven_values_.find(pid);
                if (it != pin_driven_values_.end()) {
                    driver_vals.push_back(it->second);
                } else {
                    Pin* p = netlist_.get_pin(pid);
                    uint8_t w = p ? p->bit_width : net->bit_width;
                    driver_vals.push_back(LogicVector(w, Logic4::Z));
                }
            }

            LogicVector resolved = LogicVector::resolve_all(driver_vals, net->pull_mode, net->bit_width);

            if (resolved != net->current_value) {
                any_net_changed = true;
                net->current_value = resolved;
                net->toggle_count_in_tick++;

                dispatcher_.on_net_state_changed(net->id, resolved);

                // Threshold 1: Per-net toggle limit
                if (net->toggle_count_in_tick >= config_.max_net_toggles_per_tick) {
                    trigger_oscillation_breaker(net->id, net->toggle_count_in_tick);
                    return false;
                }

                for (ComponentId cid : net->reader_components) {
                    mark_component_dirty(cid);
                }
            }
        }

        // 5. Process Notification events for (current_time_, current_delta_)
        while (!event_queue_.empty()) {
            const auto& ev = event_queue_.peek();
            if (ev.key.time > current_time_ || ev.key.delta > current_delta_) {
                break;
            }
            auto event = event_queue_.pop();
            if (event_queue_.is_event_valid(event)) {
                stats_.total_events_processed++;
                if (event.action) event.action();
            }
        }

        // 6. Threshold 2: Global Delta Cycles Limit
        if (current_delta_ >= config_.max_delta_cycles_per_tick) {
            NetId max_net = InvalidNetId;
            uint32_t max_toggles = 0;
            for (const auto& net : netlist_.nets()) {
                if (net.toggle_count_in_tick > max_toggles) {
                    max_toggles = net.toggle_count_in_tick;
                    max_net = net.id;
                }
            }
            if (max_net == InvalidNetId && !netlist_.nets().empty()) {
                max_net = netlist_.nets().front().id;
            }
            trigger_oscillation_breaker(max_net, max_toggles);
            return false;
        }

        // Delta cycle finished
        dispatcher_.on_delta_cycle_finished(current_delta_);
        current_delta_++;
        stats_.total_delta_cycles++;

        bool more_events_this_tick = false;
        if (!event_queue_.empty()) {
            const auto& ev = event_queue_.peek();
            if (ev.key.time == current_time_) {
                more_events_this_tick = true;
            }
        }

        if (dirty_components_.empty() && !more_events_this_tick && !any_net_changed) {
            for (auto& net : netlist_.nets()) {
                net.toggle_count_in_tick = 0;
            }
            if (!was_paused) {
                status_ = SimStatus::Quiescent;
            }
            dispatcher_.on_step_finished(current_time_);
            return false;
        }

        return true;
    }

    bool step_tick(uint32_t tick_count) {
        if (status_ == SimStatus::OscillationHalted) {
            status_ = SimStatus::Running;
        }
        bool was_paused = (status_ == SimStatus::Paused);

        for (uint32_t t = 0; t < tick_count; ++t) {
            // Settle current tick
            while (step_delta()) {
                if (status_ == SimStatus::OscillationHalted) return false;
            }
            if (status_ == SimStatus::OscillationHalted) return false;

            // Advance macroscopic time
            current_time_++;
            current_delta_ = 0;
            stats_.total_ticks++;
            dispatcher_.on_time_advanced(current_time_, current_delta_);

            // If events exist at new time, execute
            if (!event_queue_.empty() && event_queue_.peek().key.time <= current_time_) {
                while (step_delta()) {
                    if (status_ == SimStatus::OscillationHalted) return false;
                }
                if (status_ == SimStatus::OscillationHalted) return false;
            }
        }
        if (was_paused && status_ != SimStatus::OscillationHalted && status_ != SimStatus::Error) {
            status_ = SimStatus::Paused;
        }
        return true;
    }

    void run_until(SimTime target_time) {
        if (status_ == SimStatus::OscillationHalted) {
            status_ = SimStatus::Running;
        }

        while (current_time_ < target_time) {
            while (step_delta()) {
                if (status_ == SimStatus::OscillationHalted) return;
            }
            if (current_time_ >= target_time) break;

            SimTime next_time = target_time;
            if (!event_queue_.empty()) {
                SimTime ev_t = event_queue_.peek().key.time;
                if (ev_t > current_time_ && ev_t < target_time) {
                    next_time = ev_t;
                }
            }

            current_time_ = next_time;
            current_delta_ = 0;
            dispatcher_.on_time_advanced(current_time_, current_delta_);

            while (step_delta()) {
                if (status_ == SimStatus::OscillationHalted) return;
            }
        }
    }
};

SimulationEngine::SimulationEngine(EngineConfig config)
    : impl_(std::make_unique<Impl>(this, config)) {}

SimulationEngine::~SimulationEngine() = default;
SimulationEngine::SimulationEngine(SimulationEngine&&) noexcept = default;
SimulationEngine& SimulationEngine::operator=(SimulationEngine&&) noexcept = default;

void SimulationEngine::configure(const EngineConfig& config) {
    impl_->config_ = config;
}

const EngineConfig& SimulationEngine::config() const noexcept {
    return impl_->config_;
}

const EngineStats& SimulationEngine::stats() const noexcept {
    return impl_->stats_;
}

void SimulationEngine::reset_stats() noexcept {
    impl_->stats_ = {};
}

void SimulationEngine::reset() {
    impl_->reset();
}

bool SimulationEngine::step_delta() {
    return impl_->step_delta();
}

bool SimulationEngine::step_tick(uint32_t tick_count) {
    return impl_->step_tick(tick_count);
}

void SimulationEngine::run_until(SimTime target_time) {
    impl_->run_until(target_time);
}

void SimulationEngine::run_for(SimTime duration) {
    run_until(impl_->current_time_ + duration);
}

void SimulationEngine::pause() {
    impl_->status_ = SimStatus::Paused;
    impl_->dispatcher_.on_simulation_status_changed(SimStatus::Paused);
}

void SimulationEngine::stop() {
    impl_->status_ = SimStatus::Idle;
    impl_->dispatcher_.on_simulation_status_changed(SimStatus::Idle);
}

void SimulationEngine::schedule_action(SimTime delay_ticks, DeltaCycle delta, EventPriority priority, EventCallback action) {
    impl_->event_queue_.push(impl_->current_time_ + delay_ticks, delta, priority, std::move(action));
}

void SimulationEngine::schedule_event(SimTime time, uint32_t delta, EventCallback cb) {
    schedule_event(time, delta, EventPriority::Evaluation, std::move(cb));
}

void SimulationEngine::schedule_event(SimTime time, uint32_t delta, EventPriority priority, EventCallback cb) {
    if (time < impl_->current_time_ || (time == impl_->current_time_ && delta < impl_->current_delta_)) {
        impl_->dispatcher_.on_error("schedule_event: Cannot schedule event in the past");
        return;
    }
    impl_->event_queue_.push(time, delta, priority, std::move(cb));
}

void SimulationEngine::schedule_pin_update(PinId pin, const LogicVector& new_val, SimTime delay_ticks, DelayModel model) {
    if (delay_ticks == 0) {
        stage_pin_value(pin, new_val);
        return;
    }

    SimTime target_time = impl_->current_time_ + delay_ticks;

    if (model == DelayModel::Inertial) {
        Pin* p = impl_->netlist_.get_pin(pin);
        uint8_t w = p ? p->bit_width : new_val.width();
        LogicVector cur_val(w, Logic4::Z);
        auto it = impl_->pin_driven_values_.find(pin);
        if (it != impl_->pin_driven_values_.end()) {
            cur_val = it->second;
        }

        if (new_val == cur_val) {
            // Glitch suppression! Pulse returned to current committed state before delay elapsed
            impl_->event_queue_.invalidate_pin_events(pin);
            return;
        }

        uint64_t gen = impl_->event_queue_.invalidate_pin_events(pin);
        impl_->event_queue_.push_pin_event(target_time, 0, EventPriority::Evaluation, pin, gen,
            [this, pin, new_val]() {
                stage_pin_value(pin, new_val);
            });
    } else {
        // Transport delay: transmits pulse after delay unconditionally (bypass generational cancellation)
        impl_->event_queue_.push(target_time, 0, EventPriority::Evaluation,
            [this, pin, new_val]() {
                stage_pin_value(pin, new_val);
            });
    }
}

void SimulationEngine::stage_pin_value(PinId pin, const LogicVector& new_val) {
    impl_->stage_pin(pin, new_val);
}

void SimulationEngine::trigger_oscillation_breaker(NetId offending_net, uint32_t toggle_count) {
    impl_->trigger_oscillation_breaker(offending_net, toggle_count);
}

SimTime SimulationEngine::current_time() const noexcept {
    return impl_->current_time_;
}

DeltaCycle SimulationEngine::current_delta() const noexcept {
    return impl_->current_delta_;
}

SimStatus SimulationEngine::status() const noexcept {
    return impl_->status_;
}

const LogicVector& SimulationEngine::get_net_value(NetId net) const {
    const Net* n = impl_->netlist_.get_net(net);
    if (!n) {
        static const LogicVector def_unk(1, Logic4::X);
        return def_unk;
    }
    return n->current_value;
}

const LogicVector& SimulationEngine::get_pin_value(PinId pin) const {
    const Pin* p = impl_->netlist_.get_pin(pin);
    if (!p) {
        static const LogicVector def_unk(1, Logic4::X);
        return def_unk;
    }
    if (p->connected_net != InvalidNetId) {
        return get_net_value(p->connected_net);
    }
    auto it = impl_->pin_driven_values_.find(pin);
    if (it != impl_->pin_driven_values_.end()) {
        return it->second;
    }
    static const LogicVector def_z(1, Logic4::Z);
    return def_z;
}

void SimulationEngine::poke_pin(PinId pin, const LogicVector& val) {
    impl_->stage_pin(pin, val);
    impl_->pin_driven_values_[pin] = val;
    Pin* p = impl_->netlist_.get_pin(pin);
    if (p && p->connected_net != InvalidNetId) {
        Net* net = impl_->netlist_.get_net(p->connected_net);
        if (net) {
            std::vector<LogicVector> driver_vals;
            for (PinId d_pid : net->driver_pins) {
                auto it = impl_->pin_driven_values_.find(d_pid);
                if (it != impl_->pin_driven_values_.end()) {
                    driver_vals.push_back(it->second);
                } else {
                    Pin* dp = impl_->netlist_.get_pin(d_pid);
                    uint8_t w = dp ? dp->bit_width : net->bit_width;
                    driver_vals.push_back(LogicVector(w, Logic4::Z));
                }
            }
            LogicVector resolved = LogicVector::resolve_all(driver_vals, net->pull_mode, net->bit_width);
            net->current_value = resolved;
            impl_->dispatcher_.on_net_state_changed(net->id, resolved);
            for (ComponentId cid : net->reader_components) {
                impl_->mark_component_dirty(cid);
            }
        }
    }
}

void SimulationEngine::poke_net(NetId net, const LogicVector& val) {
    Net* n = impl_->netlist_.get_net(net);
    if (!n) return;
    n->current_value = val;
    for (PinId pid : n->driver_pins) {
        impl_->pin_driven_values_[pid] = val;
    }
    impl_->dispatcher_.on_net_state_changed(net, val);
    for (ComponentId cid : n->reader_components) {
        impl_->mark_component_dirty(cid);
    }
}

void SimulationEngine::add_listener(ISimulationListener* listener) {
    impl_->dispatcher_.add_listener(listener);
}

void SimulationEngine::remove_listener(ISimulationListener* listener) {
    impl_->dispatcher_.remove_listener(listener);
}

Netlist& SimulationEngine::netlist() noexcept {
    return impl_->netlist_;
}

const Netlist& SimulationEngine::netlist() const noexcept {
    return impl_->netlist_;
}

ComponentId SimulationEngine::add_component(std::unique_ptr<Component> comp) {
    return impl_->netlist_.add_component(std::move(comp));
}

NetId SimulationEngine::create_net(std::string name, uint8_t bit_width, PullMode pull) {
    return impl_->netlist_.create_net(std::move(name), bit_width, pull);
}

void SimulationEngine::connect_pin_to_net(PinId pin, NetId net) {
    impl_->netlist_.connect_pin_to_net(pin, net);
}

ElaborationResult SimulationEngine::elaborate() {
    ElaborationResult res = impl_->netlist_.elaborate();
    for (size_t i = 0; i < impl_->netlist_.component_count(); ++i) {
        impl_->mark_component_dirty(static_cast<ComponentId>(i));
    }
    return res;
}

} // namespace logicpp::core
