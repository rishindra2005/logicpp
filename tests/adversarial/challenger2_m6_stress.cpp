#include <QApplication>
#include <QTest>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>

#include <iostream>
#include <iomanip>
#include <cstdint>
#include <vector>
#include <memory>
#include <chrono>
#include <string>
#include <sstream>
#include <fstream>
#include <cmath>

#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/wire_tool.hpp"
#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/tools/select_tool.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"

#include "scenario_runner.hpp"
#include "synthetic_input.hpp"
#include "screenshot.hpp"
#include "report_generator.hpp"
#include "verifier_repl.hpp"

using namespace logicpp;
using namespace logicpp::core;
using namespace logicpp::adapter;
using namespace logicpp::gui;
using namespace logicpp::verifier;

static uint64_t total_assertions = 0;
static uint64_t total_failures = 0;

#define STRESS_CHECK(cond, msg) do { \
    total_assertions++; \
    if (!(cond)) { \
        total_failures++; \
        std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "] " << msg << std::endl; \
    } \
} while(0)

#define STRESS_CHECK_EQUAL(a, b, msg) do { \
    total_assertions++; \
    if ((a) != (b)) { \
        total_failures++; \
        std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "] " << msg \
                  << " (expected: " << (b) << ", got: " << (a) << ")" << std::endl; \
    } \
} while(0)

// ============================================================================
// SUITE 1: Synthetic Event Injection, CAD Wiring, & Solder Dot Degree Topology
// ============================================================================
void run_suite1_synthetic_events_and_solder_dots() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 1: Synthetic Event Injection & Solder Dot Degree Topology\n";
    std::cout << "======================================================\n";

    RunnerOptions opts;
    opts.headless = true;
    opts.default_width = 1280;
    opts.default_height = 720;
    ScenarioRunner runner(opts);
    auto* scene = runner.scene();
    auto* view = runner.view();

    STRESS_CHECK(runner.toolManager()->setToolByName("WIRE_TOOL"), "Set WIRE_TOOL");
    STRESS_CHECK(runner.toolManager()->currentMode() == ToolMode::Wire, "Current mode is Wire");

    // 1.1 Single drag L-bend: from (100, 100) to (300, 200)
    std::cout << "1.1 Testing Single-drag L-bend corner absence of solder dot...\n";
    bool drag1 = SyntheticInput::mouseDrag(view, scene, QPointF(100, 100), QPointF(300, 200));
    STRESS_CHECK(drag1, "Single drag L-bend executed");
    scene->updateSolderDots();

    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(300, 100)), false,
                       "Corner at (300, 100) has degree 2 -> solder dot MUST BE ABSENT");
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(100, 100)), false,
                       "Start endpoint (100, 100) has degree 1 -> solder dot MUST BE ABSENT");
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(300, 200)), false,
                       "End endpoint (300, 200) has degree 1 -> solder dot MUST BE ABSENT");
    STRESS_CHECK_EQUAL(scene->solderDots().size(), 0, "No solder dots on simple L-bend");

    // 1.2 Sequential two-drag L-bend: (400, 100) -> (500, 100) then (500, 100) -> (500, 200)
    std::cout << "1.2 Testing Sequential two-drag L-bend...\n";
    bool drag2a = SyntheticInput::mouseDrag(view, scene, QPointF(400, 100), QPointF(500, 100));
    bool drag2b = SyntheticInput::mouseDrag(view, scene, QPointF(500, 100), QPointF(500, 200));
    STRESS_CHECK(drag2a && drag2b, "Sequential drags executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(500, 100)), false,
                       "Sequential corner at (500, 100) has degree 2 -> solder dot MUST BE ABSENT");

    // 1.3 Sequential Collinear Straight Segments: (600, 100) -> (700, 100) then (700, 100) -> (800, 100)
    std::cout << "1.3 Testing Sequential Collinear Straight Segments...\n";
    bool drag3a = SyntheticInput::mouseDrag(view, scene, QPointF(600, 100), QPointF(700, 100));
    bool drag3b = SyntheticInput::mouseDrag(view, scene, QPointF(700, 100), QPointF(800, 100));
    STRESS_CHECK(drag3a && drag3b, "Collinear straight drags executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(700, 100)), false,
                       "Collinear junction at (700, 100) has degree 2 -> solder dot MUST BE ABSENT");

    // 1.4 T-Junction: Draw trunk wire (100, 300) -> (400, 300), then tap branch at (250, 300) down to (250, 450)
    std::cout << "1.4 Testing T-Junction (Degree 3) creation...\n";
    bool drag_t_trunk = SyntheticInput::mouseDrag(view, scene, QPointF(100, 300), QPointF(400, 300));
    STRESS_CHECK(drag_t_trunk, "T-trunk drag executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(250, 300)), false,
                       "Before branch, trunk midpoint has degree 0/continuous -> no solder dot");

    bool drag_t_branch = SyntheticInput::mouseDrag(view, scene, QPointF(250, 300), QPointF(250, 450));
    STRESS_CHECK(drag_t_branch, "T-branch drag executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(250, 300)), true,
                       "T-junction at (250, 300) has degree 3 -> solder dot MUST BE PRESENT");
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(250, 450)), false,
                       "T-branch endpoint has degree 1 -> solder dot MUST BE ABSENT");

    // 1.5 Reverse T-Junction: Draw trunk wire (600, 300) -> (600, 500), then drag branch ending at (600, 400)
    std::cout << "1.5 Testing Reverse T-Junction (ending drag on existing wire)...\n";
    bool drag_rt_trunk = SyntheticInput::mouseDrag(view, scene, QPointF(600, 300), QPointF(600, 500));
    bool drag_rt_branch = SyntheticInput::mouseDrag(view, scene, QPointF(750, 400), QPointF(600, 400));
    STRESS_CHECK(drag_rt_trunk && drag_rt_branch, "Reverse T-junction drags executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(600, 400)), true,
                       "Reverse T-junction at (600, 400) has degree 3 -> solder dot MUST BE PRESENT");

    // 1.6 Cross-Junction (Degree 4): Add 4th arm to the T-junction at (250, 300) dragging up to (250, 150)
    std::cout << "1.6 Testing Cross-Junction (Degree 4)...\n";
    bool drag_cross = SyntheticInput::mouseDrag(view, scene, QPointF(250, 300), QPointF(250, 150));
    STRESS_CHECK(drag_cross, "Cross-junction 4th arm drag executed");
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(QPointF(250, 300)), true,
                       "Cross-junction at (250, 300) has degree 4 -> solder dot MUST BE PRESENT");

    // 1.7 Dynamic Degree Reduction (Degree 3 -> Degree 2 cleanup)
    std::cout << "1.7 Testing Dynamic Degree Reduction and dot cleanup...\n";
    size_t dots_before_clear = scene->solderDots().size();
    STRESS_CHECK(dots_before_clear >= 2, "At least 2 solder dots exist currently");
    scene->clearAll(); // Clear all wires, components and dots cleanly
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->solderDots().size(), 0,
                       "All solder dots must be cleanly removed on scene clear");

    // 1.8 Component Pin Degree Interaction
    std::cout << "1.8 Testing Component Pin Degree Contribution...\n";
    auto* andGate = new ComponentItem(101, "AndGate", "AND_TEST");
    andGate->setPos(200, 200);
    scene->addComponentItem(andGate);
    QPointF pin0_pos = andGate->pinScenePos(0); // Input pin 0
    QPointF pin1_pos = andGate->pinScenePos(1); // Input pin 1

    // Wire terminating at pin: degree = 1 (wire) + 1 (pin) = 2.
    // Degree = 2: Solder dot MUST NOT appear!
    auto* wire_term = new WireItem(1, "net_term", 1);
    wire_term->addSegment(QPointF(pin0_pos.x() - 40, pin0_pos.y()), pin0_pos);
    scene->addWireItem(wire_term);
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(pin0_pos), false,
                       "Wire terminating at pin has degree 2 -> solder dot MUST BE ABSENT");

    // Wire passing THROUGH pin (two wire segments meet at pin):
    // degree = 2 (wire segments) + 1 (pin) = 3!
    // Degree >= 3: Solder dot MUST appear!
    wire_term->addSegment(pin0_pos, QPointF(pin0_pos.x() + 40, pin0_pos.y()));
    scene->updateSolderDots();
    STRESS_CHECK_EQUAL(scene->hasSolderDotAt(pin0_pos), true,
                       "Wire passing through pin has degree 3 -> solder dot MUST BE PRESENT");

    // 1.9 Out-of-Bounds & Extreme Synthetic Clicks
    std::cout << "1.9 Testing Out-of-Bounds and Component Pin Synthetic Clicks...\n";
    STRESS_CHECK(SyntheticInput::mouseClick(view, scene, QPointF(-99999, -99999)),
                 "Click far negative out-of-bounds");
    STRESS_CHECK(SyntheticInput::mouseClick(view, scene, QPointF(99999, 99999)),
                 "Click far positive out-of-bounds");
    STRESS_CHECK(SyntheticInput::mouseClick(view, scene, QPointF(0, 0)),
                 "Click (0,0)");

    // Component clicks: valid pin, invalid pin, center
    STRESS_CHECK(SyntheticInput::clickComponent(view, scene, andGate, 0),
                 "Click valid pin 0 on AndGate");
    STRESS_CHECK(SyntheticInput::clickComponent(view, scene, andGate, 1),
                 "Click valid pin 1 on AndGate");
    STRESS_CHECK(SyntheticInput::clickComponent(view, scene, andGate, 999),
                 "Click out-of-range pin 999 handled safely");
    STRESS_CHECK(SyntheticInput::clickComponent(view, scene, andGate, -1),
                 "Click component center handled safely");
    STRESS_CHECK(!SyntheticInput::clickComponent(view, scene, nullptr, 0),
                 "Click nullptr component safely returns false");

    std::cout << "SUITE 1 COMPLETE: Synthetic events and solder dot degree verified.\n";
}

// ============================================================================
// SUITE 2: 4-State Wire Color Assertion Precision & State Transitions
// ============================================================================
void run_suite2_wire_color_assertions_and_transitions() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 2: 4-State Wire Color Assertion Precision & Transitions\n";
    std::cout << "======================================================\n";

    RunnerOptions opts;
    opts.headless = true;
    ScenarioRunner runner(opts);

    // 2.1 Direct Wire Color Mapping Verification Across All 5 States
    std::cout << "2.1 Testing Direct Wire Color Mapping for 0, 1, Z, X, U...\n";
    WireItem wire(1, "test_wire", 1);

    // Logic 0 -> Dark Green (#006400)
    wire.updateState("0");
    STRESS_CHECK_EQUAL(wire.computeWireColor().name().toUpper().toStdString(), std::string("#006400"), "State 0 is #006400");

    // Logic 1 -> Bright Green (#00FF00)
    wire.updateState("1");
    STRESS_CHECK_EQUAL(wire.computeWireColor().name().toUpper().toStdString(), std::string("#00FF00"), "State 1 is #00FF00");

    // Logic Z -> Blue (#1E90FF)
    wire.updateState("Z");
    STRESS_CHECK_EQUAL(wire.computeWireColor().name().toUpper().toStdString(), std::string("#1E90FF"), "State Z is #1E90FF");

    // Logic X -> Crimson Red (#DC143C)
    wire.updateState("X");
    STRESS_CHECK_EQUAL(wire.computeWireColor().name().toUpper().toStdString(), std::string("#DC143C"), "State X is #DC143C");

    // Logic U -> Amber (#FF8C00)
    wire.updateState("U");
    STRESS_CHECK_EQUAL(wire.computeWireColor().name().toUpper().toStdString(), std::string("#FF8C00"), "State U is #FF8C00");

    // 2.2 Multi-Bit Bus Colors
    std::cout << "2.2 Testing Multi-Bit Bus Colors...\n";
    WireItem bus(2, "test_bus", 8);
    // All 0s
    bus.updateState(LogicVector(8, Logic4::Zero));
    STRESS_CHECK_EQUAL(bus.computeWireColor().name().toUpper().toStdString(), std::string("#006400"), "Bus all 0s is #006400");

    // All 1s
    bus.updateState(LogicVector(8, Logic4::One));
    STRESS_CHECK_EQUAL(bus.computeWireColor().name().toUpper().toStdString(), std::string("#00FF00"), "Bus all 1s is #00FF00");

    // Mixed defined (e.g. 0xA5 = 10100101) -> Bright Green (#00FF00)
    bus.updateState(*LogicVector::from_string("10100101"));
    STRESS_CHECK_EQUAL(bus.computeWireColor().name().toUpper().toStdString(), std::string("#00FF00"), "Bus mixed defined is #00FF00");

    // Bus containing Hi-Z -> Blue (#1E90FF)
    bus.updateState(*LogicVector::from_string("0000ZZZZ"));
    STRESS_CHECK_EQUAL(bus.computeWireColor().name().toUpper().toStdString(), std::string("#1E90FF"), "Bus with Hi-Z is #1E90FF");

    // Bus containing Unknown -> Red (#DC143C)
    bus.updateState(*LogicVector::from_string("0000XXXX"));
    STRESS_CHECK_EQUAL(bus.computeWireColor().name().toUpper().toStdString(), std::string("#DC143C"), "Bus with Unknown is #DC143C");

    // 2.3 ScenarioRunner handleAssertWireColor Case Sensitivity & Tolerances
    std::cout << "2.3 Testing ScenarioRunner handleAssertWireColor Case Sensitivity...\n";
    auto* sceneWire = new WireItem(10, "net_assert_test", 1);
    runner.scene()->addWireItem(sceneWire);

    struct ColorTestCase {
        std::string set_state;
        std::string exp_hex;
        bool should_pass;
        std::string desc;
    };

    std::vector<ColorTestCase> color_cases = {
        {"0", "#006400", true, "State 0 with exact uppercase hex"},
        {"0", "#006400", true, "State 0 with lowercase hex #006400"},
        {"1", "#00FF00", true, "State 1 with exact uppercase hex"},
        {"1", "#00ff00", true, "State 1 with lowercase hex #00ff00"},
        {"Z", "#1E90FF", true, "State Z with exact uppercase hex"},
        {"Z", "#1e90ff", true, "State Z with lowercase hex #1e90ff"},
        {"Z", "#0088FF", true, "State Z with alternative blue #0088FF"},
        {"X", "#DC143C", true, "State X with exact uppercase hex"},
        {"X", "#dc143c", true, "State X with lowercase hex #dc143c"},
        {"X", "#FF0000", true, "State X with alternative red #FF0000"},
        {"U", "#FF8C00", true, "State U with exact uppercase hex"},
        {"U", "#ff8c00", true, "State U with lowercase hex #ff8c00"},
        {"0", "#FF0000", false, "State 0 asserted as Red (must fail)"},
        {"1", "#006400", false, "State 1 asserted as Dark Green (must fail)"},
        {"0", "invalid_hex_string", false, "State 0 asserted with invalid string (must fail)"},
        {"0", "006400", false, "State 0 asserted without '#' prefix (must fail)"}
    };

    for (const auto& tc : color_cases) {
        sceneWire->updateState(tc.set_state);
        QJsonObject step;
        step["action"] = "assert_wire_color";
        step["net"] = "net_assert_test";
        step["expected_hex"] = QString::fromStdString(tc.exp_hex);

        QJsonObject root;
        root["scenario_name"] = "ColorCaseTest";
        QJsonArray steps;
        steps.append(step);
        root["steps"] = steps;

        ScenarioReport rep = runner.runScenario(root);
        STRESS_CHECK_EQUAL(rep.passed, tc.should_pass, tc.desc);
    }

    // 2.4 Color Transitions After Simulation Steps & Contention
    std::cout << "2.4 Testing Wire Color Transitions After Simulation Steps...\n";
    runner.scene()->clearAll();
    auto& netlist = runner.scene()->netlist();
    auto inComp = std::make_unique<InputPin>(0, netlist, 1); inComp->set_instance_name("IN1");
    auto notComp = std::make_unique<NotGate>(1, netlist, 1); notComp->set_instance_name("NOT1");
    auto outComp = std::make_unique<OutputPin>(2, netlist, 1); outComp->set_instance_name("OUT1");

    auto* inPtr = inComp.get();
    auto* notPtr = notComp.get();
    auto* outPtr = outComp.get();

    netlist.add_component(std::move(inComp));  // 0
    netlist.add_component(std::move(notComp)); // 1
    netlist.add_component(std::move(outComp)); // 2

    auto net_in = netlist.create_net("net_in", 1);
    auto net_out = netlist.create_net("net_out", 1);

    netlist.connect_pin_to_net(inPtr->pin_id(0), net_in);
    netlist.connect_pin_to_net(notPtr->pin_id(0), net_in);
    netlist.connect_pin_to_net(notPtr->pin_id(1), net_out);
    netlist.connect_pin_to_net(outPtr->pin_id(0), net_out);

    auto* wireInItem = new WireItem(net_in, "net_in", 1);
    auto* wireOutItem = new WireItem(net_out, "net_out", 1);
    runner.scene()->addWireItem(wireInItem);
    runner.scene()->addWireItem(wireOutItem);

    netlist.elaborate();
    runner.engine()->elaborate();
    runner.engine()->reset();
    runner.controller()->reset();

    // Initial state: IN1 = 0 -> net_in is 0 (#006400), net_out is 1 (#00FF00)
    inPtr->set_value(LogicVector(1, Logic4::Zero));
    runner.engine()->poke_pin(inPtr->pin_id(0), LogicVector(1, Logic4::Zero));
    while (runner.engine()->step_delta()) {}
    runner.controller()->flushUpdates();
    QApplication::processEvents();

    STRESS_CHECK_EQUAL(wireInItem->computeWireColor().name().toUpper().toStdString(), std::string("#006400"),
                       "Initial net_in is 0 -> #006400");
    STRESS_CHECK_EQUAL(wireOutItem->computeWireColor().name().toUpper().toStdString(), std::string("#00FF00"),
                       "Initial net_out (inverter of 0) is 1 -> #00FF00");

    // Transition 1: Poke IN1 = 1
    inPtr->set_value(LogicVector(1, Logic4::One));
    runner.engine()->poke_pin(inPtr->pin_id(0), LogicVector(1, Logic4::One));
    while (runner.engine()->step_delta()) {}
    runner.controller()->flushUpdates();
    QApplication::processEvents();

    STRESS_CHECK_EQUAL(wireInItem->computeWireColor().name().toUpper().toStdString(), std::string("#00FF00"),
                       "Transition 1: net_in transitioned to 1 -> #00FF00");
    STRESS_CHECK_EQUAL(wireOutItem->computeWireColor().name().toUpper().toStdString(), std::string("#006400"),
                       "Transition 1: net_out transitioned to 0 -> #006400");

    // Transition 2: Bus Contention (Conflict 0 and 1 -> Unknown X)
    std::cout << "2.5 Testing Bus Contention (X state / #DC143C)...\n";
    auto conflictIn = std::make_unique<InputPin>(3, netlist, 1); conflictIn->set_instance_name("IN_CONFLICT");
    auto* conflictPtr = conflictIn.get();
    netlist.add_component(std::move(conflictIn)); // 3
    netlist.connect_pin_to_net(conflictPtr->pin_id(0), net_in);
    netlist.elaborate();
    runner.engine()->elaborate();

    // inPtr drives 1, conflictPtr drives 0 on net_in
    runner.engine()->poke_pin(inPtr->pin_id(0), LogicVector(1, Logic4::One));
    runner.engine()->poke_pin(conflictPtr->pin_id(0), LogicVector(1, Logic4::Zero));
    while (runner.engine()->step_delta()) {}
    runner.controller()->flushUpdates();
    QApplication::processEvents();

    std::string contention_str = runner.engine()->get_net_value(net_in).to_string();
    STRESS_CHECK(contention_str == "x" || contention_str == "X",
                 "Net in is in contention (X or x)");
    STRESS_CHECK_EQUAL(wireInItem->computeWireColor().name().toUpper().toStdString(), std::string("#DC143C"),
                       "Contention wire color is Crimson Red (#DC143C)");

    std::cout << "SUITE 2 COMPLETE: 4-State wire color assertions & transitions verified.\n";
}

// ============================================================================
// SUITE 3: Rapid Poke Toggling on Sequential Circuits & Quiescence Propagation
// ============================================================================
void run_suite3_rapid_poke_sequential_quiescence() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 3: Rapid Poke Toggling on Sequential Circuits & Quiescence\n";
    std::cout << "======================================================\n";

    RunnerOptions opts;
    opts.headless = true;
    ScenarioRunner runner(opts);

    // 3.1 D Flip-Flop Sequential Toggling & Quiescence Verification
    std::cout << "3.1 Testing D Flip-Flop Sequential Rapid Poke Toggling...\n";
    runner.scene()->clearAll();
    auto& nl = runner.scene()->netlist();
    auto pinD = std::make_unique<InputPin>(0, nl, 1); pinD->set_instance_name("PIN_D");
    auto pinCLK = std::make_unique<InputPin>(1, nl, 1); pinCLK->set_instance_name("PIN_CLK");
    auto dff = std::make_unique<DFlipFlop>(2, nl); dff->set_instance_name("DFF1");
    auto pinQ = std::make_unique<OutputPin>(3, nl, 1); pinQ->set_instance_name("PIN_Q");

    auto* dPtr = pinD.get();
    auto* clkPtr = pinCLK.get();
    auto* dffPtr = dff.get();
    auto* qPtr = pinQ.get();

    nl.add_component(std::move(pinD));   // index 0
    nl.add_component(std::move(pinCLK)); // index 1
    nl.add_component(std::move(dff));    // index 2
    nl.add_component(std::move(pinQ));   // index 3

    auto net_d = nl.create_net("net_d", 1);
    auto net_clk = nl.create_net("net_clk", 1);
    auto net_q = nl.create_net("net_q", 1);

    // DFlipFlop pin mapping: 0=clk, 1=d, 2=enable, 3=q, 4=qn, 5=rst, 6=set
    nl.connect_pin_to_net(dPtr->pin_id(0), net_d);
    nl.connect_pin_to_net(dffPtr->pin_id(1), net_d); // D pin is index 1

    nl.connect_pin_to_net(clkPtr->pin_id(0), net_clk);
    nl.connect_pin_to_net(dffPtr->pin_id(0), net_clk); // CLK pin is index 0

    nl.connect_pin_to_net(dffPtr->pin_id(3), net_q);   // Q pin is index 3
    nl.connect_pin_to_net(qPtr->pin_id(0), net_q);

    // Add visual items to scene
    auto* compD = new ComponentItem(0, "InputPin", "PIN_D");
    auto* compCLK = new ComponentItem(1, "InputPin", "PIN_CLK");
    auto* compDFF = new ComponentItem(2, "DFlipFlop", "DFF1");
    auto* compQ = new ComponentItem(3, "OutputPin", "PIN_Q");
    runner.scene()->addComponentItem(compD);
    runner.scene()->addComponentItem(compCLK);
    runner.scene()->addComponentItem(compDFF);
    runner.scene()->addComponentItem(compQ);

    auto* wireQ = new WireItem(net_q, "net_q", 1);
    runner.scene()->addWireItem(wireQ);

    nl.elaborate();
    runner.engine()->elaborate();
    runner.engine()->reset();
    runner.controller()->reset();

    // 100 Rapid Poke Iterations
    std::cout << "Executing 100 Rapid Poke Toggles on D Flip-Flop...\n";
    for (int cycle = 0; cycle < 100; ++cycle) {
        Logic4 expected_bit = (cycle % 2 == 0) ? Logic4::One : Logic4::Zero;
        std::string d_str = (expected_bit == Logic4::One) ? "1" : "0";

        // Poke D
        runner.executeCommand("poke PIN_D " + d_str);

        // Falling edge CLK=0
        runner.executeCommand("poke PIN_CLK 0");

        // Rising edge CLK=1 (latches D into Q)
        runner.executeCommand("poke PIN_CLK 1");

        // Verify Quiescence: Engine must have drained all delta cycles
        STRESS_CHECK(runner.engine()->status() == SimStatus::Quiescent,
                     "Engine status must be Quiescent after poke step");

        // Verify Output Q value
        LogicVector q_val = runner.engine()->get_net_value(net_q);
        STRESS_CHECK_EQUAL(q_val.to_string(), d_str,
                           "DFF Q output matches expected latched bit after rising edge");

        // Wire color check
        std::string expected_hex = (expected_bit == Logic4::One) ? "#00FF00" : "#006400";
        STRESS_CHECK_EQUAL(wireQ->computeWireColor().name().toUpper().toStdString(), expected_hex,
                           "Wire color reflects latched Q value");
    }

    // 3.2 Cascaded Ripple Multi-Delta Quiescence Test
    std::cout << "3.2 Testing Cascaded Multi-Delta Ripple Propagation to Quiescence...\n";
    runner.scene()->clearAll();
    auto& nl2 = runner.scene()->netlist();
    auto rippleIn = std::make_unique<InputPin>(0, nl2, 1); rippleIn->set_instance_name("RIPPLE_IN");
    auto inv1 = std::make_unique<NotGate>(1, nl2, 1); inv1->set_instance_name("INV1");
    auto inv2 = std::make_unique<NotGate>(2, nl2, 1); inv2->set_instance_name("INV2");
    auto inv3 = std::make_unique<NotGate>(3, nl2, 1); inv3->set_instance_name("INV3");
    auto inv4 = std::make_unique<NotGate>(4, nl2, 1); inv4->set_instance_name("INV4");
    auto rippleOut = std::make_unique<OutputPin>(5, nl2, 1); rippleOut->set_instance_name("RIPPLE_OUT");

    auto* rInPtr = rippleIn.get();
    auto* inv1Ptr = inv1.get();
    auto* inv2Ptr = inv2.get();
    auto* inv3Ptr = inv3.get();
    auto* inv4Ptr = inv4.get();
    auto* rOutPtr = rippleOut.get();

    nl2.add_component(std::move(rippleIn));  // 0
    nl2.add_component(std::move(inv1));      // 1
    nl2.add_component(std::move(inv2));      // 2
    nl2.add_component(std::move(inv3));      // 3
    nl2.add_component(std::move(inv4));      // 4
    nl2.add_component(std::move(rippleOut)); // 5

    auto net_r0 = nl2.create_net("net_r0", 1);
    auto net_r1 = nl2.create_net("net_r1", 1);
    auto net_r2 = nl2.create_net("net_r2", 1);
    auto net_r3 = nl2.create_net("net_r3", 1);
    auto net_r4 = nl2.create_net("net_r4", 1);

    nl2.connect_pin_to_net(rInPtr->pin_id(0), net_r0);
    nl2.connect_pin_to_net(inv1Ptr->pin_id(0), net_r0);
    nl2.connect_pin_to_net(inv1Ptr->pin_id(1), net_r1);
    nl2.connect_pin_to_net(inv2Ptr->pin_id(0), net_r1);
    nl2.connect_pin_to_net(inv2Ptr->pin_id(1), net_r2);
    nl2.connect_pin_to_net(inv3Ptr->pin_id(0), net_r2);
    nl2.connect_pin_to_net(inv3Ptr->pin_id(1), net_r3);
    nl2.connect_pin_to_net(inv4Ptr->pin_id(0), net_r3);
    nl2.connect_pin_to_net(inv4Ptr->pin_id(1), net_r4);
    nl2.connect_pin_to_net(rOutPtr->pin_id(0), net_r4);

    auto* compRIn = new ComponentItem(0, "InputPin", "RIPPLE_IN");
    auto* compROut = new ComponentItem(5, "OutputPin", "RIPPLE_OUT");
    runner.scene()->addComponentItem(compRIn);
    runner.scene()->addComponentItem(compROut);

    nl2.elaborate();
    runner.engine()->elaborate();
    runner.engine()->reset();
    runner.controller()->reset();

    // Rapid toggle on 4-stage ripple chain (50 toggles)
    for (int i = 0; i < 50; ++i) {
        std::string val_str = (i % 2 == 0) ? "1" : "0";
        runner.executeCommand("poke RIPPLE_IN " + val_str);

        // All 4 delta cycles must have completed to quiescence
        STRESS_CHECK(runner.engine()->status() == SimStatus::Quiescent,
                     "Engine reached Quiescent state through all 4 delta cycles");
        // 4 inverters: output equals input!
        STRESS_CHECK_EQUAL(runner.engine()->get_net_value(net_r4).to_string(), val_str,
                           "Ripple output correctly matches input through 4 delta cycles");
    }

    // 3.3 Ring Oscillator Oscillation Breaker Safety Test
    std::cout << "3.3 Testing Oscillation Breaker in Feedback Loop...\n";
    runner.scene()->clearAll();
    auto& nl3 = runner.scene()->netlist();
    auto osc1 = std::make_unique<NotGate>(0, nl3, 1); osc1->set_instance_name("OSC1");
    auto osc2 = std::make_unique<NotGate>(1, nl3, 1); osc2->set_instance_name("OSC2");
    auto osc3 = std::make_unique<NotGate>(2, nl3, 1); osc3->set_instance_name("OSC3");

    auto* osc1Ptr = osc1.get();
    auto* osc2Ptr = osc2.get();
    auto* osc3Ptr = osc3.get();

    nl3.add_component(std::move(osc1));
    nl3.add_component(std::move(osc2));
    nl3.add_component(std::move(osc3));

    auto net_o1 = nl3.create_net("net_o1", 1);
    auto net_o2 = nl3.create_net("net_o2", 1);
    auto net_o3 = nl3.create_net("net_o3", 1);

    nl3.connect_pin_to_net(osc1Ptr->pin_id(0), net_o3);
    nl3.connect_pin_to_net(osc1Ptr->pin_id(1), net_o1);
    nl3.connect_pin_to_net(osc2Ptr->pin_id(0), net_o1);
    nl3.connect_pin_to_net(osc2Ptr->pin_id(1), net_o2);
    nl3.connect_pin_to_net(osc3Ptr->pin_id(0), net_o2);
    nl3.connect_pin_to_net(osc3Ptr->pin_id(1), net_o3);

    nl3.elaborate();
    runner.engine()->elaborate();
    runner.engine()->reset();

    // Inject 0 into net_o1 to break the uninitialized X fixed point and trigger active oscillation
    runner.engine()->poke_net(net_o1, LogicVector(1, Logic4::Zero));

    // Stepping delta cycles should hit oscillation limit safely
    auto start_osc = std::chrono::steady_clock::now();
    while (runner.engine()->step_delta()) {
        if (runner.engine()->status() == SimStatus::OscillationHalted) break;
    }
    auto osc_dur = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_osc).count();

    STRESS_CHECK(runner.engine()->status() == SimStatus::OscillationHalted,
                 "Oscillation breaker safely tripped to OscillationHalted");
    STRESS_CHECK(osc_dur < 500, "Oscillation breaker halted within 500ms");

    // 3.4 Screenshot Capture Following Rapid Poke
    std::cout << "3.4 Testing Screenshot Capture Immediately Post-Quiescence...\n";
    QTemporaryDir tempDir;
    STRESS_CHECK(tempDir.isValid(), "Temporary directory created");
    std::string shot_path = tempDir.path().toStdString() + "/post_poke_quiescent.png";

    ScreenshotOptions s_opts;
    s_opts.width = 1280;
    s_opts.height = 720;
    std::string shot_err;
    bool shot_ok = Screenshot::captureScene(runner.scene(), shot_path, s_opts, &shot_err);
    STRESS_CHECK(shot_ok, "Screenshot capture succeeded post-quiescence");
    STRESS_CHECK(QFile::exists(QString::fromStdString(shot_path)), "Screenshot file exists");

    // Validate PNG integrity
    std::ifstream in(shot_path, std::ios::binary);
    STRESS_CHECK(in.is_open(), "Screenshot readable");
    char png_hdr[8];
    in.read(png_hdr, 8);
    const unsigned char exp_png[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    bool png_valid = true;
    for (int b = 0; b < 8; ++b) {
        if (static_cast<unsigned char>(png_hdr[b]) != exp_png[b]) png_valid = false;
    }
    STRESS_CHECK(png_valid, "Screenshot contains valid PNG magic bytes");

    std::cout << "SUITE 3 COMPLETE: Rapid poke toggling and delta cycle quiescence verified.\n";
}

// ============================================================================
// SUITE 4: End-to-End Scenarios, REPL Shell & Report Compilation Stress
// ============================================================================
void run_suite4_scenarios_repl_report_stress() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 4: End-to-End Scenarios, REPL Shell & Report Compilation\n";
    std::cout << "======================================================\n";

    RunnerOptions opts;
    opts.headless = true;
    opts.default_width = 1280;
    opts.default_height = 720;
    ScenarioRunner runner(opts);

    // 4.1 Execute standard production scenario files
    std::cout << "4.1 Testing standard production scenario execution...\n";
    std::vector<std::string> scenarios = {
        "tests/e2e/scenarios/half_adder_poke.json",
        "tests/e2e/scenarios/cad_orthogonal_wiring.json",
        "tests/e2e/scenarios/alu_flag_verification.json",
        "tests/e2e/scenarios/uarch_regfile_step.json"
    };

    for (const auto& sc : scenarios) {
        ScenarioReport rep = runner.runFile(sc);
        STRESS_CHECK_EQUAL(rep.passed, true, "Scenario passed: " + sc);
        STRESS_CHECK_EQUAL(rep.failed_steps, 0, "No failed steps in: " + sc);
        STRESS_CHECK(rep.passed_steps > 0, "Steps executed in: " + sc);
    }

    // 4.2 REPL Shell Interactive Stress
    std::cout << "4.2 Testing Verifier REPL Interactive Commands under Stress...\n";
    VerifierRepl repl(runner);

    std::ostringstream script;
    script << "load tests/e2e/circuits/gates_and_or_xor.json\n";
    script << "tool POKE_TOOL\n";
    script << "poke IN_A 1\n";
    script << "poke IN_B 1\n";
    script << "step 5\n";
    script << "status\n";
    script << "tool WIRE_TOOL\n";
    script << "drag 200 60 240 60\n";
    script << "drag 240 60 240 140\n";
    script << "status\n";
    script << "screenshot /tmp/test_repl_out.png\n";
    script << "help\n";
    script << "invalid_cmd_should_fail\n";
    script << "quit\n";

    std::istringstream repl_in(script.str());
    std::ostringstream repl_out;
    int exit_code = repl.run(repl_in, repl_out);
    STRESS_CHECK_EQUAL(exit_code, 0, "REPL exits cleanly with code 0");
    std::string out = repl_out.str();
    STRESS_CHECK(out.find("Circuit loaded") != std::string::npos, "REPL loaded circuit");
    STRESS_CHECK(out.find("Poked IN_A -> 1") != std::string::npos, "REPL poked IN_A");
    STRESS_CHECK(out.find("Stepped 5 tick(s)") != std::string::npos, "REPL stepped simulation");
    STRESS_CHECK(out.find("Dragged") != std::string::npos, "REPL performed drag");
    STRESS_CHECK(out.find("Unknown or invalid command") != std::string::npos, "REPL handled invalid command gracefully");

    // 4.3 Report Generator Stress: Markdown & HTML Output
    std::cout << "4.3 Testing Markdown and HTML Visual Report Compilation...\n";
    ScenarioReport big_rep;
    big_rep.scenario_name = "StressReportCompilation";
    big_rep.description = "100-step scenario report generation stress test";
    big_rep.passed = true;
    big_rep.total_steps = 100;
    big_rep.passed_steps = 100;
    big_rep.failed_steps = 0;
    big_rep.total_duration_ms = 1250.0;
    big_rep.timestamp_iso = "2026-09-11T05:00:00Z";

    for (int s = 1; s <= 100; ++s) {
        StepRecord st;
        st.step_number = s;
        st.action = (s % 2 == 0) ? "poke" : "step_sim";
        st.description = "Step " + std::to_string(s);
        st.passed = true;
        st.duration_ms = 12.5;
        if (s % 10 == 0) {
            st.screenshot_path = "artifacts/screenshots/step_" + std::to_string(s) + ".png";
        }
        big_rep.steps.push_back(st);
    }

    std::string md = ReportGenerator::toMarkdown(big_rep);
    STRESS_CHECK(md.find("# Visual Verification Report: StressReportCompilation") != std::string::npos,
                 "Markdown header generated");
    STRESS_CHECK(md.find("PASS") != std::string::npos, "Markdown status is PASS");
    STRESS_CHECK(md.find("Step 100") != std::string::npos, "All 100 steps present in Markdown");

    std::string html = ReportGenerator::toHtml(big_rep);
    STRESS_CHECK(html.find("<!DOCTYPE html>") != std::string::npos, "HTML doctype present");
    STRESS_CHECK(html.find("StressReportCompilation") != std::string::npos, "HTML scenario title present");
    STRESS_CHECK(html.find("PASS") != std::string::npos, "HTML status is PASS");

    std::cout << "SUITE 4 COMPLETE: Scenarios, REPL, and Reports verified.\n";
}

// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_PLATFORMTHEME", "generic");

    QApplication app(argc, argv);

    std::cout << "===============================================================\n";
    std::cout << "LogiCPP Milestone 6 Empirical Challenger 2 Stress Test Suite\n";
    std::cout << "===============================================================\n";

    auto start_time = std::chrono::steady_clock::now();

    run_suite1_synthetic_events_and_solder_dots();
    run_suite2_wire_color_assertions_and_transitions();
    run_suite3_rapid_poke_sequential_quiescence();
    run_suite4_scenarios_repl_report_stress();

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_time).count();

    std::cout << "\n===============================================================\n";
    std::cout << "FINAL RESULTS: " << total_assertions << " assertions checked in "
              << elapsed << " ms.\n";
    std::cout << "FAILURES: " << total_failures << "\n";
    std::cout << "===============================================================\n";

    return (total_failures == 0) ? 0 : 1;
}
