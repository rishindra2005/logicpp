#include "test_framework.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/component.hpp"
#include "logicpp/logicpp.hpp"
#include <vector>

using namespace logicpp::core;

namespace {

class LifecycleSpyComponent : public Component {
public:
    LifecycleSpyComponent(ComponentId id, Netlist& netlist)
        : Component(id, "LifecycleSpy", "spy_" + std::to_string(id)) {
        in_pin_ = add_port(netlist, "in", PinDirection::Input, 1);
        out_pin_ = add_port(netlist, "out", PinDirection::Output, 1);
    }

    void reset(SimulationEngine& sim) override {
        lifecycle_events.push_back("reset");
    }

    void evaluate(SimulationEngine& sim) override {
        lifecycle_events.push_back("evaluate");
        LogicVector in_val = sim.get_pin_value(in_pin_);
        staged_state_ = in_val;
        sim.stage_pin_value(out_pin_, staged_state_);
    }

    void commit(SimulationEngine& sim) override {
        lifecycle_events.push_back("commit");
        committed_state_ = staged_state_;
    }

    PinId in_pin() const { return in_pin_; }
    PinId out_pin() const { return out_pin_; }

    std::vector<std::string> lifecycle_events;
    LogicVector staged_state_{1, Logic4::Zero};
    LogicVector committed_state_{1, Logic4::Zero};

private:
    PinId in_pin_{InvalidPinId};
    PinId out_pin_{InvalidPinId};
};

class TwoPhaseRegisterComponent : public Component {
public:
    TwoPhaseRegisterComponent(ComponentId id, Netlist& netlist)
        : Component(id, "TwoPhaseRegister", "reg_" + std::to_string(id)) {
        clk_pin_ = add_port(netlist, "clk", PinDirection::Input, 1);
        d_pin_   = add_port(netlist, "d",   PinDirection::Input, 8);
        q_pin_   = add_port(netlist, "q",   PinDirection::Output, 8);
    }

    void reset(SimulationEngine& sim) override {
        q_state_ = LogicVector(8, Logic4::Zero);
        next_q_ = q_state_;
        sim.stage_pin_value(q_pin_, q_state_);
    }

    void evaluate(SimulationEngine& sim) override {
        LogicVector clk = sim.get_pin_value(clk_pin_);
        Logic4 clk_val = clk[0];
        // Detect rising edge
        if (prev_clk_ == Logic4::Zero && clk_val == Logic4::One) {
            next_q_ = sim.get_pin_value(d_pin_);
        }
        prev_clk_ = clk_val;
    }

    void commit(SimulationEngine& sim) override {
        if (q_state_ != next_q_) {
            q_state_ = next_q_;
            sim.stage_pin_value(q_pin_, q_state_);
        }
    }

    PinId clk_pin() const { return clk_pin_; }
    PinId d_pin() const { return d_pin_; }
    PinId q_pin() const { return q_pin_; }
    const LogicVector& q_state() const { return q_state_; }

private:
    PinId clk_pin_{InvalidPinId};
    PinId d_pin_{InvalidPinId};
    PinId q_pin_{InvalidPinId};
    Logic4 prev_clk_{Logic4::Zero};
    LogicVector next_q_{8, Logic4::Zero};
    LogicVector q_state_{8, Logic4::Zero};
};

class SimpleInverter : public Component {
public:
    SimpleInverter(ComponentId id, Netlist& netlist, uint64_t delay = 0, DelayModel model = DelayModel::Inertial)
        : Component(id, "SimpleInverter", "inv_" + std::to_string(id)) {
        set_propagation_delay(delay);
        set_delay_model(model);
        in_pin_ = add_port(netlist, "in", PinDirection::Input, 1);
        out_pin_ = add_port(netlist, "out", PinDirection::Output, 1);
    }

    void reset(SimulationEngine& sim) override {
        sim.stage_pin_value(out_pin_, LogicVector(1, Logic4::One));
    }

    void evaluate(SimulationEngine& sim) override {
        LogicVector in_val = sim.get_pin_value(in_pin_);
        LogicVector out_val = ~in_val;
        if (propagation_delay_ == 0) {
            sim.stage_pin_value(out_pin_, out_val);
        } else {
            sim.schedule_pin_update(out_pin_, out_val, propagation_delay_, delay_model_);
        }
    }

    void commit(SimulationEngine&) override {}

    PinId in_pin() const { return in_pin_; }
    PinId out_pin() const { return out_pin_; }

private:
    PinId in_pin_{InvalidPinId};
    PinId out_pin_{InvalidPinId};
};

class SimpleBuffer : public Component {
public:
    SimpleBuffer(ComponentId id, Netlist& netlist, uint64_t delay = 0, DelayModel model = DelayModel::Inertial)
        : Component(id, "SimpleBuffer", "buf_" + std::to_string(id)) {
        set_propagation_delay(delay);
        set_delay_model(model);
        in_pin_ = add_port(netlist, "in", PinDirection::Input, 1);
        out_pin_ = add_port(netlist, "out", PinDirection::Output, 1);
    }

    void reset(SimulationEngine& sim) override {
        sim.stage_pin_value(out_pin_, LogicVector(1, Logic4::Zero));
    }

    void evaluate(SimulationEngine& sim) override {
        LogicVector in_val = sim.get_pin_value(in_pin_);
        if (propagation_delay_ == 0) {
            sim.stage_pin_value(out_pin_, in_val);
        } else {
            sim.schedule_pin_update(out_pin_, in_val, propagation_delay_, delay_model_);
        }
    }

    void commit(SimulationEngine&) override {}

    PinId in_pin() const { return in_pin_; }
    PinId out_pin() const { return out_pin_; }

private:
    PinId in_pin_{InvalidPinId};
    PinId out_pin_{InvalidPinId};
};

class SimpleTriStateBuffer : public Component {
public:
    SimpleTriStateBuffer(ComponentId id, Netlist& netlist, uint8_t width = 1)
        : Component(id, "SimpleTriStateBuffer", "tsb_" + std::to_string(id)) {
        in_pin_ = add_port(netlist, "in", PinDirection::Input, width);
        enable_pin_ = add_port(netlist, "en", PinDirection::Input, 1);
        out_pin_ = add_port(netlist, "out", PinDirection::Output, width);
    }

    void reset(SimulationEngine& sim) override {
        sim.stage_pin_value(out_pin_, LogicVector(ports_[0].bit_width, Logic4::Z));
    }

    void evaluate(SimulationEngine& sim) override {
        LogicVector in_val = sim.get_pin_value(in_pin_);
        LogicVector en_val = sim.get_pin_value(enable_pin_);
        Logic4 en_bit = en_val[0];
        uint8_t w = ports_[0].bit_width;

        if (en_bit == Logic4::One) {
            sim.stage_pin_value(out_pin_, in_val);
        } else if (en_bit == Logic4::Zero) {
            sim.stage_pin_value(out_pin_, LogicVector(w, Logic4::Z));
        } else {
            sim.stage_pin_value(out_pin_, LogicVector(w, Logic4::X));
        }
    }

    void commit(SimulationEngine&) override {}

    PinId in_pin() const { return in_pin_; }
    PinId enable_pin() const { return enable_pin_; }
    PinId out_pin() const { return out_pin_; }

private:
    PinId in_pin_{InvalidPinId};
    PinId enable_pin_{InvalidPinId};
    PinId out_pin_{InvalidPinId};
};

class RecordingListener : public ISimulationListener {
public:
    struct NetChange {
        NetId net;
        LogicVector val;
        SimTime time;
        DeltaCycle delta;
    };
    std::vector<NetChange> changes;
    uint32_t oscillations_seen{0};
    NetId last_oscillating_net{InvalidNetId};
    uint32_t last_oscillation_toggle_count{0};

    void on_net_state_changed(NetId net, const LogicVector& val) override {
        changes.push_back({net, val, current_time, current_delta});
    }

    void on_time_advanced(SimTime t, DeltaCycle d) override {
        current_time = t;
        current_delta = d;
    }

    void on_delta_cycle_finished(DeltaCycle d) override {
        current_delta = d;
    }

    void on_oscillation_detected(NetId net, uint32_t toggle_count) override {
        oscillations_seen++;
        last_oscillating_net = net;
        last_oscillation_toggle_count = toggle_count;
    }

    SimTime current_time{0};
    DeltaCycle current_delta{0};
};

} // namespace

void test_event_queue_priority_ordering() {
    EventQueue queue;
    std::vector<int> execution_order;

    // Push events in shuffled order
    // A: (10, 0, Eval)
    queue.push(10, 0, EventPriority::Evaluation, [&]() { execution_order.push_back(100); });
    // B: (0, 1, Eval)
    queue.push(0, 1, EventPriority::Evaluation, [&]() { execution_order.push_back(20); });
    // C: (0, 0, Commit)
    queue.push(0, 0, EventPriority::Commit, [&]() { execution_order.push_back(10); });
    // D: (0, 0, Clock)
    queue.push(0, 0, EventPriority::HighPriorityClock, [&]() { execution_order.push_back(1); });
    // E: (0, 0, Clock) pushed after D
    queue.push(0, 0, EventPriority::HighPriorityClock, [&]() { execution_order.push_back(2); });

    TEST_ASSERT(queue.size() == 5);

    while (!queue.empty()) {
        auto ev = queue.pop();
        ev.action();
    }

    std::vector<int> expected = {1, 2, 10, 20, 100};
    TEST_ASSERT(execution_order == expected);
}

void test_zero_delay_delta_progression() {
    SimulationEngine engine;
    RecordingListener listener;
    engine.add_listener(&listener);

    NetId net_a = engine.create_net("A", 1);
    NetId net_b = engine.create_net("B", 1);
    NetId net_c = engine.create_net("C", 1);

    auto inv1 = std::make_unique<SimpleInverter>(0, engine.netlist(), 0);
    PinId inv1_in = inv1->in_pin();
    PinId inv1_out = inv1->out_pin();
    engine.add_component(std::move(inv1));

    auto inv2 = std::make_unique<SimpleInverter>(1, engine.netlist(), 0);
    PinId inv2_in = inv2->in_pin();
    PinId inv2_out = inv2->out_pin();
    engine.add_component(std::move(inv2));

    engine.connect_pin_to_net(inv1_in, net_a);
    engine.connect_pin_to_net(inv1_out, net_b);
    engine.connect_pin_to_net(inv2_in, net_b);
    engine.connect_pin_to_net(inv2_out, net_c);

    engine.elaborate();

    // Initial state: poke A = 0
    engine.poke_net(net_a, LogicVector(1, Logic4::Zero));
    // Settle initial delta cycles
    while (engine.step_delta()) {}

    TEST_ASSERT(engine.get_net_value(net_a)[0] == Logic4::Zero);
    TEST_ASSERT(engine.get_net_value(net_b)[0] == Logic4::One);
    TEST_ASSERT(engine.get_net_value(net_c)[0] == Logic4::Zero);

    // Stimulus: At T=0, poke A = 1
    engine.poke_net(net_a, LogicVector(1, Logic4::One));

    uint32_t deltas = 0;
    while (engine.step_delta()) {
        deltas++;
    }

    TEST_ASSERT(engine.current_time() == 0);
    TEST_ASSERT(engine.get_net_value(net_a)[0] == Logic4::One);
    TEST_ASSERT(engine.get_net_value(net_b)[0] == Logic4::Zero);
    TEST_ASSERT(engine.get_net_value(net_c)[0] == Logic4::One);
}

void test_inertial_delay_glitch_suppression() {
    SimulationEngine engine;
    RecordingListener listener;
    engine.add_listener(&listener);

    NetId net_in = engine.create_net("IN", 1);
    NetId net_out = engine.create_net("OUT", 1);

    // Buffer with delay = 10 ticks, Inertial
    auto buf = std::make_unique<SimpleBuffer>(0, engine.netlist(), 10, DelayModel::Inertial);
    PinId b_in = buf->in_pin();
    PinId b_out = buf->out_pin();
    engine.add_component(std::move(buf));

    engine.connect_pin_to_net(b_in, net_in);
    engine.connect_pin_to_net(b_out, net_out);
    engine.elaborate();

    // Initialize to 0
    engine.poke_net(net_in, LogicVector(1, Logic4::Zero));
    engine.poke_pin(b_out, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}
    listener.changes.clear();

    // Stimulus:
    // At T=0: Poke IN to 1
    engine.poke_net(net_in, LogicVector(1, Logic4::One));
    while (engine.step_delta()) {}

    // Advance to T=4
    engine.run_until(4);
    TEST_ASSERT(engine.current_time() == 4);
    // At T=4: Poke IN back to 0 (pulse width = 4 < 10)
    engine.poke_net(net_in, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}

    // Run to T=25
    engine.run_until(25);
    TEST_ASSERT(engine.current_time() == 25);

    // Verify net_out remained 0 throughout (glitch suppressed!)
    TEST_ASSERT(engine.get_net_value(net_out)[0] == Logic4::Zero);
    for (const auto& ch : listener.changes) {
        if (ch.net == net_out) {
            TEST_ASSERT(ch.val[0] == Logic4::Zero);
        }
    }
}

void test_transport_delay_faithful_transmission() {
    SimulationEngine engine;
    RecordingListener listener;
    engine.add_listener(&listener);

    NetId net_in = engine.create_net("IN", 1);
    NetId net_out = engine.create_net("OUT", 1);

    // Buffer with delay = 10 ticks, Transport
    auto buf = std::make_unique<SimpleBuffer>(0, engine.netlist(), 10, DelayModel::Transport);
    PinId b_in = buf->in_pin();
    PinId b_out = buf->out_pin();
    engine.add_component(std::move(buf));

    engine.connect_pin_to_net(b_in, net_in);
    engine.connect_pin_to_net(b_out, net_out);
    engine.elaborate();

    engine.poke_net(net_in, LogicVector(1, Logic4::Zero));
    engine.poke_pin(b_out, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}
    listener.changes.clear();

    // Stimulus:
    // At T=0: Poke IN to 1
    engine.poke_net(net_in, LogicVector(1, Logic4::One));
    while (engine.step_delta()) {}

    // Advance to T=4
    engine.run_until(4);
    // At T=4: Poke IN to 0
    engine.poke_net(net_in, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}

    // Run to T=25
    engine.run_until(25);

    // Check listener: net_out must transition to 1 at T=10, then to 0 at T=14!
    bool saw_1_at_10 = false;
    bool saw_0_at_14 = false;
    for (const auto& ch : listener.changes) {
        if (ch.net == net_out) {
            if (ch.val[0] == Logic4::One && ch.time == 10) saw_1_at_10 = true;
            if (ch.val[0] == Logic4::Zero && ch.time == 14) saw_0_at_14 = true;
        }
    }
    TEST_ASSERT(saw_1_at_10);
    TEST_ASSERT(saw_0_at_14);
}

void test_oscillation_breaker_net_toggle_limit() {
    SimulationEngine engine(EngineConfig{
        .max_net_toggles_per_tick = 500,
        .max_delta_cycles_per_tick = 5000
    });
    RecordingListener listener;
    engine.add_listener(&listener);

    NetId net_loop = engine.create_net("LOOP", 1);
    auto inv = std::make_unique<SimpleInverter>(0, engine.netlist(), 0);
    PinId in_p = inv->in_pin();
    PinId out_p = inv->out_pin();
    engine.add_component(std::move(inv));

    // Connect output directly back into input
    engine.connect_pin_to_net(in_p, net_loop);
    engine.connect_pin_to_net(out_p, net_loop);
    engine.elaborate();

    // Explorer 1 Section 6 Test Case 5: Initial state: Net 0 = 0
    engine.poke_net(net_loop, LogicVector(1, Logic4::Zero));

    // Trigger simulation tick
    bool ok = engine.step_tick(1);
    TEST_ASSERT(!ok); // Halted due to oscillation

    TEST_ASSERT(engine.status() == SimStatus::OscillationHalted);
    TEST_ASSERT(listener.oscillations_seen == 1);
    TEST_ASSERT(listener.last_oscillating_net == net_loop);
    TEST_ASSERT(listener.last_oscillation_toggle_count == 500);

    // Offending net must be forced to X
    TEST_ASSERT(engine.get_net_value(net_loop)[0] == Logic4::X);
}

void test_oscillation_breaker_global_delta_limit() {
    SimulationEngine engine(EngineConfig{
        .max_net_toggles_per_tick = 5000, // High per-net limit
        .max_delta_cycles_per_tick = 100   // Low global limit for fast test
    });
    RecordingListener listener;
    engine.add_listener(&listener);

    // Ring of 3 inverters: N0 -> Inv1 -> N1 -> Inv2 -> N2 -> Inv3 -> N0
    NetId n0 = engine.create_net("N0", 1);
    NetId n1 = engine.create_net("N1", 1);
    NetId n2 = engine.create_net("N2", 1);

    auto i1 = std::make_unique<SimpleInverter>(0, engine.netlist(), 0);
    auto i2 = std::make_unique<SimpleInverter>(1, engine.netlist(), 0);
    auto i3 = std::make_unique<SimpleInverter>(2, engine.netlist(), 0);

    PinId i1_in = i1->in_pin(); PinId i1_out = i1->out_pin();
    PinId i2_in = i2->in_pin(); PinId i2_out = i2->out_pin();
    PinId i3_in = i3->in_pin(); PinId i3_out = i3->out_pin();

    engine.add_component(std::move(i1));
    engine.add_component(std::move(i2));
    engine.add_component(std::move(i3));

    engine.connect_pin_to_net(i1_in, n0);
    engine.connect_pin_to_net(i1_out, n1);

    engine.connect_pin_to_net(i2_in, n1);
    engine.connect_pin_to_net(i2_out, n2);

    engine.connect_pin_to_net(i3_in, n2);
    engine.connect_pin_to_net(i3_out, n0);

    engine.elaborate();

    // Initial state: N0 = 0
    engine.poke_net(n0, LogicVector(1, Logic4::Zero));

    bool ok = engine.step_tick(1);
    TEST_ASSERT(!ok);
    TEST_ASSERT(engine.status() == SimStatus::OscillationHalted);
    TEST_ASSERT(listener.oscillations_seen == 1);
}

void test_simulation_recovery_after_oscillation() {
    SimulationEngine engine(EngineConfig{
        .max_net_toggles_per_tick = 100,
        .max_delta_cycles_per_tick = 1000
    });

    NetId net_loop = engine.create_net("LOOP", 1);
    auto inv = std::make_unique<SimpleInverter>(0, engine.netlist(), 0);
    engine.connect_pin_to_net(inv->in_pin(), net_loop);
    engine.connect_pin_to_net(inv->out_pin(), net_loop);
    engine.add_component(std::move(inv));

    NetId independent_net = engine.create_net("INDEP", 1);

    engine.elaborate();

    // Initial state: Net 0 = 0
    engine.poke_net(net_loop, LogicVector(1, Logic4::Zero));

    // Step at T=0: oscillation halts and sets net_loop to X
    engine.step_tick(1);
    TEST_ASSERT(engine.status() == SimStatus::OscillationHalted);
    TEST_ASSERT(engine.get_net_value(net_loop)[0] == Logic4::X);

    // Schedule independent action at T=100
    engine.schedule_action(100, 0, EventPriority::Evaluation, [&engine, independent_net]() {
        engine.poke_net(independent_net, LogicVector(1, Logic4::One));
    });

    // Advance simulation to T=150
    engine.run_until(150);

    TEST_ASSERT(engine.current_time() == 150);
    TEST_ASSERT(engine.get_net_value(independent_net)[0] == Logic4::One);
    // Net loop remains stable at X without further oscillations
    TEST_ASSERT(engine.get_net_value(net_loop)[0] == Logic4::X);
}

void test_multidriver_bus_contention_commit() {
    SimulationEngine engine;

    NetId bus_net = engine.create_net("BUS", 1, PullMode::PullUp);
    NetId in1 = engine.create_net("IN1", 1);
    NetId en1 = engine.create_net("EN1", 1);
    NetId in2 = engine.create_net("IN2", 1);
    NetId en2 = engine.create_net("EN2", 1);

    auto tsb1 = std::make_unique<SimpleTriStateBuffer>(0, engine.netlist(), 1);
    PinId tsb1_in = tsb1->in_pin();
    PinId tsb1_en = tsb1->enable_pin();
    PinId tsb1_out = tsb1->out_pin();
    engine.add_component(std::move(tsb1));

    auto tsb2 = std::make_unique<SimpleTriStateBuffer>(1, engine.netlist(), 1);
    PinId tsb2_in = tsb2->in_pin();
    PinId tsb2_en = tsb2->enable_pin();
    PinId tsb2_out = tsb2->out_pin();
    engine.add_component(std::move(tsb2));

    engine.connect_pin_to_net(tsb1_in, in1);
    engine.connect_pin_to_net(tsb1_en, en1);
    engine.connect_pin_to_net(tsb1_out, bus_net);

    engine.connect_pin_to_net(tsb2_in, in2);
    engine.connect_pin_to_net(tsb2_en, en2);
    engine.connect_pin_to_net(tsb2_out, bus_net);

    engine.elaborate();

    // Driver 1 drives 1, Driver 2 drives 0
    engine.poke_net(in1, LogicVector(1, Logic4::One));
    engine.poke_net(in2, LogicVector(1, Logic4::Zero));

    // Case 1: EN1=1, EN2=0 -> Bus = 1
    engine.poke_net(en1, LogicVector(1, Logic4::One));
    engine.poke_net(en2, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}
    TEST_ASSERT(engine.get_net_value(bus_net)[0] == Logic4::One);

    // Case 2: EN1=0, EN2=1 -> Bus = 0
    engine.poke_net(en1, LogicVector(1, Logic4::Zero));
    engine.poke_net(en2, LogicVector(1, Logic4::One));
    while (engine.step_delta()) {}
    TEST_ASSERT(engine.get_net_value(bus_net)[0] == Logic4::Zero);

    // Case 3: EN1=1, EN2=1 -> Contention! Bus = X
    engine.poke_net(en1, LogicVector(1, Logic4::One));
    engine.poke_net(en2, LogicVector(1, Logic4::One));
    while (engine.step_delta()) {}
    TEST_ASSERT(engine.get_net_value(bus_net)[0] == Logic4::X);

    // Case 4: EN1=0, EN2=0 -> Both Z, Pull-Up attached -> Bus = 1
    engine.poke_net(en1, LogicVector(1, Logic4::Zero));
    engine.poke_net(en2, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}
    TEST_ASSERT(engine.get_net_value(bus_net)[0] == Logic4::One);
}

void test_transport_delay_after_inertial_glitch_cancellation() {
    SimulationEngine engine;
    RecordingListener listener;
    engine.add_listener(&listener);

    NetId net_out = engine.create_net("OUT", 1);
    PinId pin_out = engine.netlist().allocate_pin(0, 0, PinDirection::Output, 1, "out");
    engine.connect_pin_to_net(pin_out, net_out);
    engine.elaborate();

    // Initial state: Net is 0
    engine.poke_net(net_out, LogicVector(1, Logic4::Zero));
    engine.poke_pin(pin_out, LogicVector(1, Logic4::Zero));
    while (engine.step_delta()) {}

    // 1. Induce an inertial glitch cancellation on pin_out
    // Schedule pulse 1 for T=5, then cancel it at T=2 by scheduling 0
    engine.schedule_pin_update(pin_out, LogicVector(1, Logic4::One), 5, DelayModel::Inertial);
    engine.run_until(2);
    // Glitch suppression triggered: pulse cancelled, generation counter advanced
    engine.schedule_pin_update(pin_out, LogicVector(1, Logic4::Zero), 3, DelayModel::Inertial);
    engine.run_until(6);

    TEST_ASSERT_EQ(engine.get_net_value(net_out)[0], Logic4::Zero);

    // 2. Schedule transport delay events on the SAME pin at T=6
    // Event 1: Transport delay 10 -> arrive at T=16 (drive 1)
    // Event 2: Transport delay 14 -> arrive at T=20 (drive 0)
    listener.changes.clear();
    engine.schedule_pin_update(pin_out, LogicVector(1, Logic4::One), 10, DelayModel::Transport);
    engine.schedule_pin_update(pin_out, LogicVector(1, Logic4::Zero), 14, DelayModel::Transport);

    // Advance to T=15: must still be 0
    engine.run_until(15);
    TEST_ASSERT_EQ(engine.get_net_value(net_out)[0], Logic4::Zero);

    // Advance to T=16: Event 1 MUST have executed! (Previously dropped!)
    engine.run_until(16);
    TEST_ASSERT_EQ(engine.get_net_value(net_out)[0], Logic4::One);

    // Advance to T=20: Event 2 MUST have executed!
    engine.run_until(20);
    TEST_ASSERT_EQ(engine.get_net_value(net_out)[0], Logic4::Zero);

    // Advance to T=30: verify stability
    engine.run_until(30);
    TEST_ASSERT_EQ(engine.get_net_value(net_out)[0], Logic4::Zero);
}

void test_multi_delta_progression_in_single_tick() {
    SimulationEngine engine;

    struct StepRecord {
        SimTime time;
        DeltaCycle delta;
        int id;
    };
    std::vector<StepRecord> records;

    // Schedule events at different deltas at time 0
    // Direct scheduling at delta 2
    engine.schedule_event(0, 2, [&]() {
        records.push_back({engine.current_time(), engine.current_delta(), 2});
        // Dynamically schedule delta 4 from delta 2 callback
        engine.schedule_event(0, 4, [&]() {
            records.push_back({engine.current_time(), engine.current_delta(), 4});
        });
    });

    // Direct scheduling at delta 5
    engine.schedule_event(0, 5, [&]() {
        records.push_back({engine.current_time(), engine.current_delta(), 5});
    });

    // Advance 1 tick
    bool ok = engine.step_tick(1);
    TEST_ASSERT(ok);

    // Verify all 3 events executed
    TEST_ASSERT_EQ(records.size(), 3UL);

    // Verify all executed during tick 0
    for (const auto& r : records) {
        TEST_ASSERT_EQ(r.time, 0ULL);
    }

    // Verify execution order and deltas
    TEST_ASSERT_EQ(records[0].id, 2);
    TEST_ASSERT_EQ(records[0].delta, 2U);

    TEST_ASSERT_EQ(records[1].id, 4);
    TEST_ASSERT_EQ(records[1].delta, 4U);

    TEST_ASSERT_EQ(records[2].id, 5);
    TEST_ASSERT_EQ(records[2].delta, 5U);

    // Simulation time has now advanced to 1
    TEST_ASSERT_EQ(engine.current_time(), 1ULL);
    TEST_ASSERT_EQ(engine.current_delta(), 0U);
}

void test_component_commit_invocation_lifecycle() {
    SimulationEngine engine;
    NetId n_in = engine.create_net("IN", 1);
    NetId n_out = engine.create_net("OUT", 1);

    auto spy = std::make_unique<LifecycleSpyComponent>(0, engine.netlist());
    auto* spy_ptr = spy.get();
    PinId in_p = spy->in_pin();
    PinId out_p = spy->out_pin();
    engine.add_component(std::move(spy));

    engine.connect_pin_to_net(in_p, n_in);
    engine.connect_pin_to_net(out_p, n_out);
    engine.elaborate();

    // Reset circuit
    engine.reset();
    TEST_ASSERT(!spy_ptr->lifecycle_events.empty());
    TEST_ASSERT_EQ(spy_ptr->lifecycle_events.back(), "reset");
    spy_ptr->lifecycle_events.clear();

    // Trigger input change
    engine.poke_net(n_in, LogicVector(1, Logic4::One));
    engine.step_delta();

    // Verify evaluate was called followed by commit
    TEST_ASSERT_MSG(spy_ptr->lifecycle_events.size() >= 2, "Both evaluate and commit must be invoked");
    TEST_ASSERT_EQ(spy_ptr->lifecycle_events[0], "evaluate");
    TEST_ASSERT_EQ(spy_ptr->lifecycle_events[1], "commit");
    TEST_ASSERT_EQ(spy_ptr->committed_state_[0], Logic4::One);

    // 2. Test sequential clocked register requiring commit
    SimulationEngine reg_engine;
    NetId clk_net = reg_engine.create_net("CLK", 1);
    NetId d_net   = reg_engine.create_net("D", 8);
    NetId q_net   = reg_engine.create_net("Q", 8);

    auto reg = std::make_unique<TwoPhaseRegisterComponent>(0, reg_engine.netlist());
    auto* reg_ptr = reg.get();
    reg_engine.connect_pin_to_net(reg->clk_pin(), clk_net);
    reg_engine.connect_pin_to_net(reg->d_pin(), d_net);
    reg_engine.connect_pin_to_net(reg->q_pin(), q_net);
    reg_engine.add_component(std::move(reg));
    reg_engine.elaborate();

    reg_engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
    reg_engine.poke_net(d_net, LogicVector(8, 0xA5, 0, 0));
    while (reg_engine.step_delta()) {}

    TEST_ASSERT_EQ(reg_ptr->q_state().val(), 0x00ULL);

    // Rising clock edge
    reg_engine.poke_net(clk_net, LogicVector(1, Logic4::One));
    while (reg_engine.step_delta()) {}

    // Latch must have committed 0xA5!
    TEST_ASSERT_EQ(reg_ptr->q_state().val(), 0xA5ULL);
    TEST_ASSERT_EQ(reg_engine.get_net_value(q_net).val(), 0xA5ULL);
}

void test_interface_contracts_conformance() {
    // 1. Verify types in namespace logicpp
    logicpp::LogicValue v0 = logicpp::LogicValue::Zero;
    logicpp::LogicValue v1 = logicpp::LogicValue::One;
    logicpp::LogicValue vz = logicpp::LogicValue::Z;
    logicpp::LogicValue vx = logicpp::LogicValue::X;

    TEST_ASSERT(logicpp::to_char(v0) == '0');
    TEST_ASSERT(logicpp::to_char(v1) == '1');
    TEST_ASSERT(logicpp::to_char(vz) == 'z');
    TEST_ASSERT(logicpp::to_char(vx) == 'x');

    logicpp::LogicVector vec(8, v1);
    TEST_ASSERT_EQ(vec.width(), 8);
    TEST_ASSERT_EQ(vec.val(), 0xFFULL);

    logicpp::SimTime target_time = 42;
    logicpp::DeltaCycle target_delta = 3;

    // 2. Verify SimulationEngine schedule_event API
    logicpp::SimulationEngine engine;
    bool event_executed = false;

    engine.schedule_event(target_time, target_delta, [&]() {
        event_executed = true;
    });

    engine.run_until(target_time);

    TEST_ASSERT(event_executed);
    TEST_ASSERT_EQ(engine.current_time(), target_time);
}

void run_event_engine_suite() {
    RUN_TEST(test_event_queue_priority_ordering);
    RUN_TEST(test_zero_delay_delta_progression);
    RUN_TEST(test_inertial_delay_glitch_suppression);
    RUN_TEST(test_transport_delay_faithful_transmission);
    RUN_TEST(test_oscillation_breaker_net_toggle_limit);
    RUN_TEST(test_oscillation_breaker_global_delta_limit);
    RUN_TEST(test_simulation_recovery_after_oscillation);
    RUN_TEST(test_multidriver_bus_contention_commit);
    RUN_TEST(test_transport_delay_after_inertial_glitch_cancellation);
    RUN_TEST(test_multi_delta_progression_in_single_tick);
    RUN_TEST(test_component_commit_invocation_lifecycle);
    RUN_TEST(test_interface_contracts_conformance);
}
