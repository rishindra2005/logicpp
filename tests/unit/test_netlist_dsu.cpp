#include "test_framework.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/component.hpp"
#include "logicpp/core/listener.hpp"

using namespace logicpp::core;

namespace {

class DummyComponent : public Component {
public:
    DummyComponent(ComponentId id, Netlist& netlist, uint8_t width = 1)
        : Component(id, "DummyComponent", "dummy_" + std::to_string(id)) {
        p0_ = add_port(netlist, "p0", PinDirection::Input, width);
        p1_ = add_port(netlist, "p1", PinDirection::Output, width);
    }

    void reset(SimulationEngine&) override {}
    void evaluate(SimulationEngine&) override {}
    void commit(SimulationEngine&) override {}

    PinId p0() const { return p0_; }
    PinId p1() const { return p1_; }

private:
    PinId p0_{InvalidPinId};
    PinId p1_{InvalidPinId};
};

class MockListener : public ISimulationListener {
public:
    int net_state_changes{0};
    int time_advances{0};
    int delta_finishes{0};
    int step_finishes{0};
    int oscillations{0};
    NetId last_changed_net{InvalidNetId};

    void on_net_state_changed(NetId net_id, const LogicVector&) override {
        net_state_changes++;
        last_changed_net = net_id;
    }

    void on_time_advanced(SimTime, DeltaCycle) override {
        time_advances++;
    }

    void on_delta_cycle_finished(DeltaCycle) override {
        delta_finishes++;
    }

    void on_step_finished(SimTime) override {
        step_finishes++;
    }

    void on_oscillation_detected(NetId, uint32_t) override {
        oscillations++;
    }
};

} // namespace

void test_dsu_basic_and_transitive() {
    DisjointSetUnion dsu(10);
    for (uint32_t i = 0; i < 10; ++i) {
        TEST_ASSERT(dsu.find(i) == i);
    }

    // Unite 0 and 1
    TEST_ASSERT(dsu.unite(0, 1));
    TEST_ASSERT(dsu.connected(0, 1));
    TEST_ASSERT(!dsu.connected(0, 2));

    // Redundant unite returns false
    TEST_ASSERT(!dsu.unite(0, 1));

    // Transitive: unite 1 and 2 implies connected(0, 2)
    TEST_ASSERT(dsu.unite(1, 2));
    TEST_ASSERT(dsu.connected(0, 2));
    TEST_ASSERT(dsu.find(0) == dsu.find(2));

    // Multiple components
    dsu.unite(3, 4);
    dsu.unite(4, 5);
    TEST_ASSERT(dsu.connected(3, 5));
    TEST_ASSERT(!dsu.connected(0, 5));

    // Merge both large groups
    dsu.unite(2, 3);
    TEST_ASSERT(dsu.connected(0, 5));
}

void test_netlist_coordinate_wire_elaboration() {
    Netlist netlist;

    auto c1 = std::make_unique<DummyComponent>(0, netlist, 1);
    PinId p_out = c1->p1();
    netlist.add_component(std::move(c1));

    auto c2 = std::make_unique<DummyComponent>(1, netlist, 1);
    PinId p_in = c2->p0();
    netlist.add_component(std::move(c2));

    // Attach p_out to (10, 20) and p_in to (100, 20)
    netlist.attach_pin_to_coordinate(p_out, Point2D{10, 20});
    netlist.attach_pin_to_coordinate(p_in, Point2D{100, 20});

    // Add wire segment (10, 20) -> (100, 20)
    netlist.add_wire_segment(Point2D{10, 20}, Point2D{100, 20}, 1);

    ElaborationResult res = netlist.elaborate();
    TEST_ASSERT(res.success);
    TEST_ASSERT(!res.has_errors());

    const Pin* pin_out_ptr = netlist.get_pin(p_out);
    const Pin* pin_in_ptr = netlist.get_pin(p_in);
    TEST_ASSERT(pin_out_ptr && pin_in_ptr);
    TEST_ASSERT(pin_out_ptr->connected_net != InvalidNetId);
    TEST_ASSERT(pin_out_ptr->connected_net == pin_in_ptr->connected_net);

    const Net* net = netlist.get_net(pin_out_ptr->connected_net);
    TEST_ASSERT(net != nullptr);
    TEST_ASSERT(net->driver_pins.size() == 1 && net->driver_pins[0] == p_out);
    TEST_ASSERT(net->reader_pins.size() == 1 && net->reader_pins[0] == p_in);
    TEST_ASSERT(net->reader_components.size() == 1 && net->reader_components[0] == 1);
}

void test_netlist_tunnel_elaboration() {
    Netlist netlist;

    auto c1 = std::make_unique<DummyComponent>(0, netlist, 1);
    PinId p1 = c1->p0();
    netlist.add_component(std::move(c1));

    auto c2 = std::make_unique<DummyComponent>(1, netlist, 1);
    PinId p2 = c2->p0();
    netlist.add_component(std::move(c2));

    auto c3 = std::make_unique<DummyComponent>(2, netlist, 1);
    PinId p3 = c3->p0();
    netlist.add_component(std::move(c3));

    // Register p1 and p2 on "CLK", p3 on "DATA"
    netlist.register_tunnel("CLK", p1);
    netlist.register_tunnel("CLK", p2);
    netlist.register_tunnel("DATA", p3);

    ElaborationResult res = netlist.elaborate();
    TEST_ASSERT(res.success);

    const Pin* pin1 = netlist.get_pin(p1);
    const Pin* pin2 = netlist.get_pin(p2);
    const Pin* pin3 = netlist.get_pin(p3);

    TEST_ASSERT(pin1->connected_net == pin2->connected_net);
    TEST_ASSERT(pin1->connected_net != pin3->connected_net);
}

void test_netlist_bit_width_mismatch() {
    Netlist netlist;

    // Component 1 has width 8
    auto c1 = std::make_unique<DummyComponent>(0, netlist, 8);
    PinId p_w8 = c1->p1();
    netlist.add_component(std::move(c1));

    // Component 2 has width 16
    auto c2 = std::make_unique<DummyComponent>(1, netlist, 16);
    PinId p_w16 = c2->p0();
    netlist.add_component(std::move(c2));

    // Connect them via wire segment
    netlist.attach_pin_to_coordinate(p_w8, Point2D{0, 0});
    netlist.attach_pin_to_coordinate(p_w16, Point2D{10, 0});
    netlist.add_wire_segment(Point2D{0, 0}, Point2D{10, 0}, 8);

    ElaborationResult res = netlist.elaborate();
    TEST_ASSERT(!res.success);
    TEST_ASSERT(res.has_errors());
    TEST_ASSERT(res.errors[0].kind == ElaborationErrorKind::BitWidthMismatch);
}

void test_simulation_listener_dispatcher() {
    SimulationListenerDispatcher dispatcher;
    MockListener l1;
    MockListener l2;

    dispatcher.add_listener(&l1);
    dispatcher.add_listener(&l2);
    TEST_ASSERT(dispatcher.size() == 2);

    dispatcher.on_net_state_changed(5, LogicVector(1, Logic4::One));
    TEST_ASSERT(l1.net_state_changes == 1 && l1.last_changed_net == 5);
    TEST_ASSERT(l2.net_state_changes == 1 && l2.last_changed_net == 5);

    dispatcher.on_time_advanced(100, 2);
    TEST_ASSERT(l1.time_advances == 1);
    TEST_ASSERT(l2.time_advances == 1);

    dispatcher.remove_listener(&l1);
    TEST_ASSERT(dispatcher.size() == 1);

    dispatcher.on_net_state_changed(6, LogicVector(1, Logic4::Zero));
    TEST_ASSERT(l1.net_state_changes == 1); // Not incremented
    TEST_ASSERT(l2.net_state_changes == 2 && l2.last_changed_net == 6);
}

void test_component_factory_registry() {
    auto& reg = ComponentRegistry::instance();
    reg.register_factory("TestDummy", [](ComponentId id, Netlist& netlist) {
        return std::make_unique<DummyComponent>(id, netlist, 4);
    });

    TEST_ASSERT(reg.is_registered("TestDummy"));

    Netlist netlist;
    auto comp = reg.create("TestDummy", 0, netlist);
    TEST_ASSERT(comp != nullptr);
    TEST_ASSERT(comp->type_name() == "DummyComponent");
    TEST_ASSERT(comp->pin_count() == 2);
    TEST_ASSERT(comp->port(0).bit_width == 4);

    comp->set_property("bit_width", int64_t(4));
    const auto* prop = comp->get_property("bit_width");
    TEST_ASSERT(prop != nullptr);
    TEST_ASSERT(std::holds_alternative<int64_t>(*prop) && std::get<int64_t>(*prop) == 4);
}

void run_netlist_dsu_suite() {
    RUN_TEST(test_dsu_basic_and_transitive);
    RUN_TEST(test_netlist_coordinate_wire_elaboration);
    RUN_TEST(test_netlist_tunnel_elaboration);
    RUN_TEST(test_netlist_bit_width_mismatch);
    RUN_TEST(test_simulation_listener_dispatcher);
    RUN_TEST(test_component_factory_registry);
}
