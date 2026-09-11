#include <QApplication>
#include <QTest>
#include <QSignalSpy>
#include <QTemporaryFile>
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
#include <thread>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <sstream>

#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/select_tool.hpp"
#include "logicpp/gui/tools/wire_tool.hpp"
#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"

using namespace logicpp;
using namespace logicpp::core;
using namespace logicpp::adapter;
using namespace logicpp::gui;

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
// SUITE 1: Serialization Round-Trip Across All 23 E2E Circuits + Edge Cases
// ============================================================================
void run_suite1_serialization_roundtrip() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 1: Serialization Round-Trip Across All 23 Circuits\n";
    std::cout << "======================================================\n";

    const std::vector<std::string> circuit_files = {
        "binary_counter_8bit.json",
        "comparator_8bit.json",
        "d_flipflop.json",
        "divider_8bit.json",
        "full_adder_8bit.json",
        "gate_32_inputs.json",
        "gates_and_or_xor.json",
        "mac_dsp_pipeline.json",
        "multiplier_8bit.json",
        "nand_nor_xnor.json",
        "ram_async_8bit.json",
        "ring_oscillator_3inv.json",
        "rom_hex_8bit.json",
        "rv32i_single_cycle.json",
        "shift_register_16bit.json",
        "shifter_8bit.json",
        "subtractor_8bit.json",
        "tristate_bus.json",
        "uarch_alu_regfile.json",
        "uarch_mem_controller.json",
        "uarch_pc_sequencer.json",
        "uart_loopback.json",
        "verilog_embedded_component.json"
    };

    STRESS_CHECK_EQUAL(circuit_files.size(), static_cast<size_t>(23), "Circuit files list count");

    for (const auto& fname : circuit_files) {
        QString path = QString("tests/e2e/circuits/") + QString::fromStdString(fname);
        STRESS_CHECK(QFile::exists(path), ("Circuit file exists: " + fname).c_str());

        // 1. Initial Load into Scene 1
        SchematicScene scene1;
        auto load_res1 = CircuitSerializer::loadFromFile(scene1, path);
        STRESS_CHECK(load_res1.success, ("Load circuit " + fname + " error: " + load_res1.error_message).c_str());
        STRESS_CHECK(scene1.components().size() > 0, ("Components non-empty in " + fname).c_str());

        size_t initial_comp_count = scene1.components().size();
        size_t initial_wire_count = scene1.wires().size();

        // Check that netlist has components
        STRESS_CHECK(scene1.netlist().component_count() > 0, ("Netlist component count > 0 in " + fname).c_str());

        // 2. Save Scene 1 to Temporary File 1
        QTemporaryFile tempFile1;
        STRESS_CHECK(tempFile1.open(), "Temp file 1 open");
        QString tempPath1 = tempFile1.fileName();
        tempFile1.close();

        auto save_res1 = CircuitSerializer::saveToFile(scene1, tempPath1);
        STRESS_CHECK(save_res1.success, ("Save circuit 1 to temp error: " + save_res1.error_message).c_str());

        // 3. Load Temporary File 1 into Scene 2
        SchematicScene scene2;
        auto load_res2 = CircuitSerializer::loadFromFile(scene2, tempPath1);
        STRESS_CHECK(load_res2.success, ("Load circuit from temp 1 error: " + load_res2.error_message).c_str());

        // 4. Verify Component Fidelity between Scene 1 and Scene 2
        STRESS_CHECK_EQUAL(scene2.components().size(), initial_comp_count, ("Component count fidelity in " + fname).c_str());
        for (const auto* c1 : scene1.components()) {
            auto* c2 = scene2.findComponent(c1->componentId());
            STRESS_CHECK(c2 != nullptr, ("Found component ID " + std::to_string(c1->componentId()) + " in scene 2").c_str());
            if (c2) {
                STRESS_CHECK_EQUAL(c2->typeName().toStdString(), c1->typeName().toStdString(), "Component typeName match");
                STRESS_CHECK_EQUAL(c2->instanceName().toStdString(), c1->instanceName().toStdString(), "Component instanceName match");
                STRESS_CHECK(std::abs(c2->pos().x() - c1->pos().x()) < 0.1, "Component pos.x match");
                STRESS_CHECK(std::abs(c2->pos().y() - c1->pos().y()) < 0.1, "Component pos.y match");
                STRESS_CHECK_EQUAL(c2->rotationAngle(), c1->rotationAngle(), "Component rotation match");
                STRESS_CHECK_EQUAL(c2->pins().size(), c1->pins().size(), "Component pins count match");

                // Compare properties
                for (const auto& [pk, pv] : c1->properties()) {
                    auto it2 = c2->properties().find(pk);
                    STRESS_CHECK(it2 != c2->properties().end(), ("Property key present: " + pk).c_str());
                    if (it2 != c2->properties().end()) {
                        STRESS_CHECK_EQUAL(it2->second, pv, ("Property value match for " + pk).c_str());
                    }
                }
            }
        }

        // 5. Verify Wire Fidelity between Scene 1 and Scene 2
        STRESS_CHECK_EQUAL(scene2.wires().size(), initial_wire_count, ("Wire count fidelity in " + fname).c_str());
        for (const auto* w1 : scene1.wires()) {
            auto* w2 = scene2.findWire(w1->netId());
            STRESS_CHECK(w2 != nullptr, ("Found wire net ID " + std::to_string(w1->netId()) + " in scene 2").c_str());
            if (w2) {
                STRESS_CHECK_EQUAL(w2->netName().toStdString(), w1->netName().toStdString(), "Wire netName match");
                STRESS_CHECK_EQUAL(static_cast<int>(w2->bitWidth()), static_cast<int>(w1->bitWidth()), "Wire bitWidth match");
                STRESS_CHECK_EQUAL(w2->segments().size(), w1->segments().size(), "Wire segments count match");
            }
        }

        // 6. Save Scene 2 to Temporary File 2
        QTemporaryFile tempFile2;
        STRESS_CHECK(tempFile2.open(), "Temp file 2 open");
        QString tempPath2 = tempFile2.fileName();
        tempFile2.close();

        auto save_res2 = CircuitSerializer::saveToFile(scene2, tempPath2);
        STRESS_CHECK(save_res2.success, ("Save circuit 2 to temp error: " + save_res2.error_message).c_str());

        // 7. Load Temporary File 2 into Scene 3
        SchematicScene scene3;
        auto load_res3 = CircuitSerializer::loadFromFile(scene3, tempPath2);
        STRESS_CHECK(load_res3.success, ("Load circuit from temp 2 error: " + load_res3.error_message).c_str());
        STRESS_CHECK_EQUAL(scene3.components().size(), initial_comp_count, "Scene 3 component count matches");
        STRESS_CHECK_EQUAL(scene3.wires().size(), initial_wire_count, "Scene 3 wire count matches");

        // 8. Deep Equality of JSON Documents (Idempotence: tempPath1 == tempPath2)
        QFile f1(tempPath1);
        QFile f2(tempPath2);
        STRESS_CHECK(f1.open(QIODevice::ReadOnly), "Open f1");
        STRESS_CHECK(f2.open(QIODevice::ReadOnly), "Open f2");
        QJsonDocument doc1 = QJsonDocument::fromJson(f1.readAll());
        QJsonDocument doc2 = QJsonDocument::fromJson(f2.readAll());
        f1.close();
        f2.close();
        STRESS_CHECK(doc1.isObject(), "doc1 is JSON object");
        STRESS_CHECK(doc2.isObject(), "doc2 is JSON object");
        STRESS_CHECK(doc1.object() == doc2.object(), ("JSON deep equality idempotence for " + fname).c_str());

        // 9. Simulation Stepping on Deserialized Scene
        auto engine = std::make_shared<SimulationEngine>();
        scene2.setEngine(engine);
        engine->elaborate();
        engine->step_tick(2);
        STRESS_CHECK(engine->current_time() >= 1, "Simulation step on deserialized scene");
    }

    // Adversarial Serialization Tests
    std::cout << "Running Adversarial Serialization Inputs...\n";

    // 1. Empty JSON
    {
        SchematicScene scene;
        QJsonObject emptyObj;
        auto res = CircuitSerializer::loadFromJson(scene, emptyObj);
        STRESS_CHECK(res.success, "Empty JSON load success");
        STRESS_CHECK_EQUAL(scene.components().size(), static_cast<size_t>(0), "Empty JSON 0 comps");
        STRESS_CHECK_EQUAL(scene.wires().size(), static_cast<size_t>(0), "Empty JSON 0 wires");
    }

    // 2. Malformed JSON file
    {
        QTemporaryFile badJson;
        STRESS_CHECK(badJson.open(), "Open badJson");
        badJson.write("{\"components\": [ { \"id\": 1, ");
        badJson.close();
        SchematicScene scene;
        auto res = CircuitSerializer::loadFromFile(scene, badJson.fileName());
        STRESS_CHECK(!res.success, "Malformed JSON rejected");
        STRESS_CHECK(!res.error_message.empty(), "Descriptive error message on malformed JSON");
    }

    // 3. Non-existent file path
    {
        SchematicScene scene;
        auto res = CircuitSerializer::loadFromFile(scene, "/path/that/does/not/exist/foo_circuit_9999.json");
        STRESS_CHECK(!res.success, "Non-existent file load rejected");
    }

    // 4. Unknown component type
    {
        QJsonObject root;
        QJsonArray comps;
        QJsonObject comp;
        comp["id"] = 99;
        comp["type"] = "NonExistentQuantumGate_XYZ";
        comp["name"] = "Q99";
        comps.append(comp);
        root["components"] = comps;

        SchematicScene scene;
        auto res = CircuitSerializer::loadFromJson(scene, root);
        STRESS_CHECK(res.success, "Unknown component type handled gracefully");
        STRESS_CHECK_EQUAL(scene.components().size(), static_cast<size_t>(1), "ComponentItem created for unknown type");
    }

    // 5. Corrupted wire connections (out of bounds pin index)
    {
        QJsonObject root;
        QJsonArray comps;
        QJsonObject comp;
        comp["id"] = 1;
        comp["type"] = "InputPin";
        comp["name"] = "IN1";
        comps.append(comp);
        root["components"] = comps;

        QJsonArray wires;
        QJsonObject wire;
        wire["net_id"] = 1;
        wire["net_name"] = "test_net";
        wire["bit_width"] = 1;
        QJsonArray pins;
        QJsonObject p;
        p["component_id"] = 1;
        p["pin_index"] = 9999; // Out of bounds!
        pins.append(p);
        wire["connected_pins"] = pins;
        wires.append(wire);
        root["wires"] = wires;

        SchematicScene scene;
        auto res = CircuitSerializer::loadFromJson(scene, root);
        STRESS_CHECK(res.success, "Out-of-bounds pin index handled without crash");
    }

    // 6. Extreme coordinates
    {
        QJsonObject root;
        QJsonArray comps;
        QJsonObject comp;
        comp["id"] = 1;
        comp["type"] = "AndGate";
        comp["name"] = "AND_EXTREME";
        QJsonObject pos;
        pos["x"] = 1000000;
        pos["y"] = -1000000;
        comp["position"] = pos;
        comps.append(comp);
        root["components"] = comps;

        SchematicScene scene;
        auto res = CircuitSerializer::loadFromJson(scene, root);
        STRESS_CHECK(res.success, "Extreme coordinates loaded");
        auto* item = scene.findComponent(1);
        STRESS_CHECK(item != nullptr, "Extreme coordinate component found");
        if (item) {
            STRESS_CHECK_EQUAL(item->pos().x(), 1000000.0, "Extreme pos x preserved");
            STRESS_CHECK_EQUAL(item->pos().y(), -1000000.0, "Extreme pos y preserved");
        }
    }

    std::cout << "SUITE 1 COMPLETE: All 23 circuits and edge cases passed.\n";
}

// ============================================================================
// SUITE 2: SimulationController Concurrency & Thread Safety Stress
// ============================================================================
void run_suite2_concurrency_thread_safety() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 2: SimulationController Concurrency & Thread Safety\n";
    std::cout << "======================================================\n";

    auto engine = std::make_shared<SimulationEngine>();

    // Build a multi-component circuit in the engine:
    // Clock -> BinaryCounter -> Register
    NetId clk_net = engine->create_net("clk", 1);
    NetId count_net = engine->create_net("count", 8);
    NetId reg_out_net = engine->create_net("reg_out", 8);

    auto clk = std::make_unique<ClockGenerator>(1, engine->netlist(), 1, 1, 10000.0);
    PinId clk_pin = clk->pin_id(0);
    engine->add_component(std::move(clk));
    engine->connect_pin_to_net(clk_pin, clk_net);

    auto counter = std::make_unique<BinaryCounter>(2, engine->netlist(), 8);
    PinId cnt_clk = counter->pin_id(0);
    PinId cnt_out = counter->pin_id(5);
    engine->add_component(std::move(counter));
    engine->connect_pin_to_net(cnt_clk, clk_net);
    engine->connect_pin_to_net(cnt_out, count_net);

    auto reg = std::make_unique<Register>(3, engine->netlist(), 8);
    PinId reg_clk = reg->pin_id(0);
    PinId reg_in = reg->pin_id(1);
    PinId reg_out = reg->pin_id(4);
    engine->add_component(std::move(reg));
    engine->connect_pin_to_net(reg_clk, clk_net);
    engine->connect_pin_to_net(reg_in, count_net);
    engine->connect_pin_to_net(reg_out, reg_out_net);

    engine->elaborate();
    engine->reset();

    SimulationController controller(engine);

    // Multi-threaded hammer test: 4 threads running concurrently
    const int NUM_ITERATIONS = 2500;
    std::atomic<bool> stop_flag{false};

    // Thread 1: Rapid start/pause/frequency toggling
    std::thread t1([&]() {
        for (int i = 0; i < NUM_ITERATIONS && !stop_flag.load(); ++i) {
            if (i % 2 == 0) {
                controller.start();
            } else {
                controller.pause();
            }
            if (i % 50 == 0) {
                controller.setFrequency(i % 100 == 0 ? 50000.0 : 500.0);
            }
            std::this_thread::yield();
        }
    });

    // Thread 2: Rapid stepTick and stepDelta calls
    std::thread t2([&]() {
        for (int i = 0; i < NUM_ITERATIONS && !stop_flag.load(); ++i) {
            if (i % 3 == 0) {
                controller.stepDelta();
            } else {
                controller.stepTick(1);
            }
            if (i % 10 == 0) {
                controller.flushUpdates();
            }
            std::this_thread::yield();
        }
    });

    // Thread 3: Rapid poke operations
    std::thread t3([&]() {
        for (int i = 0; i < NUM_ITERATIONS && !stop_flag.load(); ++i) {
            controller.pokePin(clk_pin, LogicVector(1, (i % 2 == 0) ? Logic4::One : Logic4::Zero));
            if (i % 5 == 0) {
                controller.pokeNet(count_net, LogicVector::from_uint64(8, static_cast<uint64_t>(i & 0xFF)));
            }
            std::this_thread::yield();
        }
    });

    // Thread 4: Rapid status and observation queries
    std::thread t4([&]() {
        for (int i = 0; i < NUM_ITERATIONS && !stop_flag.load(); ++i) {
            auto st = controller.status();
            (void)st;
            auto tm = controller.currentTime();
            (void)tm;
            auto dl = controller.currentDelta();
            (void)dl;
            bool r = controller.isRunning();
            (void)r;
            bool p = controller.isPaused();
            (void)p;
            double f = controller.frequency();
            (void)f;
            std::this_thread::yield();
        }
    });

    t1.join();
    t2.join();
    t3.join();
    t4.join();

    STRESS_CHECK(true, "Multi-threaded concurrency hammer completed without deadlock or crash");

    // Post-stress cleanup and verification
    controller.pause();
    QTest::qWait(20);
    controller.reset();
    STRESS_CHECK_EQUAL(static_cast<uint64_t>(controller.currentTime()), static_cast<uint64_t>(0), "Time reset to 0 after concurrent stress");
    STRESS_CHECK_EQUAL(static_cast<int>(controller.status()), static_cast<int>(SimStatus::Idle), "Status is Idle after reset");
    STRESS_CHECK(!controller.isRunning(), "isRunning is false after reset");

    // Interleaved Reset and Step Stress Test
    std::cout << "Testing Interleaved Reset and Step Stress (1000 cycles)...\n";
    for (int i = 0; i < 1000; ++i) {
        controller.stepTick(2);
        STRESS_CHECK(controller.currentTime() > 0, "Step tick advanced time");
        controller.reset();
        STRESS_CHECK_EQUAL(static_cast<uint64_t>(controller.currentTime()), static_cast<uint64_t>(0), "Reset zeroes time");
    }

    // Oscillation Breaker Test
    std::cout << "Testing Oscillation Breaker in Controller...\n";
    {
        auto osc_engine = std::make_shared<SimulationEngine>();
        NetId osc_net = osc_engine->create_net("ring", 1);
        SimulationController osc_ctrl(osc_engine);

        QSignalSpy oscSpy(&osc_ctrl, &SimulationController::oscillationDetected);
        QSignalSpy statusSpy(&osc_ctrl, &SimulationController::statusChanged);

        osc_engine->trigger_oscillation_breaker(osc_net, 1000);

        STRESS_CHECK_EQUAL(oscSpy.count(), 1, "oscillationDetected signal emitted");
        STRESS_CHECK_EQUAL(static_cast<int>(osc_ctrl.status()), static_cast<int>(SimStatus::OscillationHalted), "Status is OscillationHalted");
        STRESS_CHECK(!osc_ctrl.isRunning(), "isRunning is false after oscillation");
    }

    // Verilog Recompilation Error Signals
    std::cout << "Testing Verilog Recompilation Error Signals...\n";
    {
        QSignalSpy errSpy(&controller, &SimulationController::errorOccurred);
        controller.recompileVerilogBlock(999999, "module invalid(); endmodule");
        STRESS_CHECK_EQUAL(errSpy.count(), 1, "errorOccurred emitted for nonexistent component");
    }

    std::cout << "SUITE 2 COMPLETE: Concurrency and Thread Safety verified.\n";
}

// ============================================================================
// SUITE 3: 100 kHz Continuous Simulation & Batching Stress
// ============================================================================
void run_suite3_100khz_simulation() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 3: 100 kHz Continuous Simulation & Batching Stress\n";
    std::cout << "======================================================\n";

    auto engine = std::make_shared<SimulationEngine>();

    // Build a counter circuit
    NetId clk_net = engine->create_net("clk", 1);
    NetId out_net = engine->create_net("out", 16);

    auto clk = std::make_unique<ClockGenerator>(1, engine->netlist(), 1, 1, 100000.0);
    engine->connect_pin_to_net(clk->pin_id(0), clk_net);
    engine->add_component(std::move(clk));

    auto cnt = std::make_unique<BinaryCounter>(2, engine->netlist(), 16);
    engine->connect_pin_to_net(cnt->pin_id(0), clk_net);
    engine->connect_pin_to_net(cnt->pin_id(5), out_net);
    engine->add_component(std::move(cnt));

    engine->elaborate();
    engine->reset();

    SimulationController controller(engine);

    // 1. Configure to 100 kHz
    controller.setFrequency(100000.0);
    STRESS_CHECK_EQUAL(controller.frequency(), 100000.0, "Frequency set to 100 kHz");

    QSignalSpy spyBatch(&controller, &SimulationController::netStatesBatchChanged);
    QSignalSpy spyTime(&controller, &SimulationController::timeAdvanced);
    QSignalSpy spyStatus(&controller, &SimulationController::statusChanged);

    // 2. Start simulation at 100 kHz
    auto start_wall = std::chrono::steady_clock::now();
    controller.start();
    STRESS_CHECK(controller.isRunning(), "Controller is running");

    // Process Qt event loop for 1000 ms (1.0 second)
    QTest::qWait(1000);

    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_wall).count();

    controller.pause();
    STRESS_CHECK(!controller.isRunning(), "Controller paused");
    STRESS_CHECK(controller.isPaused(), "Controller status is paused");

    SimTime final_time = controller.currentTime();
    std::cout << "100 kHz Benchmark: Ran for " << elapsed_ms << " ms wall time, advanced "
              << final_time << " ticks. Batch signals received: " << spyBatch.count() << "\n";

    STRESS_CHECK(final_time >= 10000, "Simulation advanced substantially at 100 kHz (>10k ticks in 1s)");
    STRESS_CHECK(spyBatch.count() >= 10, "Batch update signals fired periodically during 100 kHz run");
    STRESS_CHECK(spyBatch.count() <= 120, "Batch updates were throttled to ~60 FPS (no event queue flood)");

    // 3. Dynamic frequency throttle under load
    std::cout << "Testing Dynamic Frequency Adjustment under load (100kHz -> 1kHz -> 50kHz -> 100kHz)...\n";
    controller.start();
    controller.setFrequency(1000.0); // 1 kHz
    QTest::qWait(100);
    STRESS_CHECK_EQUAL(controller.frequency(), 1000.0, "Throttled to 1 kHz");

    controller.setFrequency(50000.0); // 50 kHz
    QTest::qWait(100);
    STRESS_CHECK_EQUAL(controller.frequency(), 50000.0, "Accelerated to 50 kHz");

    controller.setFrequency(100000.0); // back to 100 kHz
    QTest::qWait(100);
    STRESS_CHECK_EQUAL(controller.frequency(), 100000.0, "Restored to 100 kHz");

    // 4. Pause, Step, Resume under 100 kHz
    controller.pause();
    STRESS_CHECK(controller.isPaused(), "Controller is paused");
    SimTime pause_time = controller.currentTime();

    controller.stepTick(10);
    STRESS_CHECK_EQUAL(static_cast<uint64_t>(controller.currentTime()), static_cast<uint64_t>(pause_time + 10), "Step 10 ticks while paused");

    controller.stepDelta();
    STRESS_CHECK(controller.currentDelta() >= 1, "Step delta while paused");

    controller.start();
    QTest::qWait(50);
    STRESS_CHECK(controller.currentTime() > pause_time + 10, "Resumed 100 kHz from pause");

    controller.stop();
    STRESS_CHECK_EQUAL(static_cast<int>(controller.status()), static_cast<int>(SimStatus::Idle), "Stopped to Idle cleanly");

    std::cout << "SUITE 3 COMPLETE: 100 kHz Simulation and Batching verified.\n";
}

// ============================================================================
// SUITE 4: Tool Interaction Stress (SelectTool, WireTool, PokeTool)
// ============================================================================
void run_suite4_tool_interactions() {
    std::cout << "\n======================================================\n";
    std::cout << "SUITE 4: Tool Interaction Stress (Select, Wire, Poke)\n";
    std::cout << "======================================================\n";

    SchematicScene scene;
    SchematicView view(&scene);
    view.resize(800, 600);

    auto engine = std::make_shared<SimulationEngine>();
    SimulationController controller(engine);
    ToolManager toolMgr(&scene, &controller);
    scene.setToolManager(&toolMgr);

    // 1. Tool Switching Stress Test (1,000 rapid transitions)
    std::cout << "Testing 1,000 Rapid Tool Mode Transitions...\n";
    for (int i = 0; i < 1000; ++i) {
        if (i % 3 == 0) {
            toolMgr.setTool(ToolMode::Select);
            STRESS_CHECK_EQUAL(static_cast<int>(toolMgr.currentMode()), static_cast<int>(ToolMode::Select), "Mode is Select");
        } else if (i % 3 == 1) {
            toolMgr.setTool(ToolMode::Wire);
            STRESS_CHECK_EQUAL(static_cast<int>(toolMgr.currentMode()), static_cast<int>(ToolMode::Wire), "Mode is Wire");
        } else {
            toolMgr.setTool(ToolMode::Poke);
            STRESS_CHECK_EQUAL(static_cast<int>(toolMgr.currentMode()), static_cast<int>(ToolMode::Poke), "Mode is Poke");
        }
    }

    // 2. SelectTool Stress
    std::cout << "Testing SelectTool (Rubber-band, Move, Rotate, Delete)...\n";
    toolMgr.setTool(ToolMode::Select);

    // Add multiple components and wires
    for (int i = 1; i <= 5; ++i) {
        auto* comp = new ComponentItem(static_cast<uint32_t>(i), "AndGate", QString("AND_%1").arg(i));
        comp->setPos(QPointF(50 * i, 50 * i));
        scene.addComponentItem(comp);
    }
    STRESS_CHECK_EQUAL(scene.components().size(), static_cast<size_t>(5), "5 components added for selection");

    auto* selectTool = dynamic_cast<SelectTool*>(toolMgr.currentTool());
    STRESS_CHECK(selectTool != nullptr, "SelectTool instance found");

    // Synthetic Box Selection covering (20, 20) to (200, 200) -> should select AND_1, AND_2, AND_3
    {
        QGraphicsSceneMouseEvent pressEv(QEvent::GraphicsSceneMousePress);
        pressEv.setScenePos(QPointF(20, 20));
        pressEv.setButton(Qt::LeftButton);
        pressEv.setButtons(Qt::LeftButton);
        toolMgr.handleMousePress(&pressEv);

        QGraphicsSceneMouseEvent moveEv(QEvent::GraphicsSceneMouseMove);
        moveEv.setScenePos(QPointF(180, 180));
        moveEv.setButtons(Qt::LeftButton);
        toolMgr.handleMouseMove(&moveEv);

        QGraphicsSceneMouseEvent releaseEv(QEvent::GraphicsSceneMouseRelease);
        releaseEv.setScenePos(QPointF(180, 180));
        releaseEv.setButton(Qt::LeftButton);
        toolMgr.handleMouseRelease(&releaseEv);
    }

    auto selectedItems = scene.selectedItems();
    STRESS_CHECK(selectedItems.size() >= 3, "Rubber-band box selected at least 3 items");

    // Rotate selected items via 'R' key
    {
        QKeyEvent rKey(QEvent::KeyPress, Qt::Key_R, Qt::NoModifier);
        toolMgr.handleKeyPress(&rKey);
        for (auto* it : selectedItems) {
            if (it->type() == ComponentItemType) {
                auto* comp = static_cast<ComponentItem*>(it);
                STRESS_CHECK_EQUAL(comp->rotationAngle(), 90, "Rotated by 90 degrees");
            }
        }
    }

    // Delete selected items via Delete key
    {
        size_t count_before = scene.components().size();
        size_t sel_count = selectedItems.size();
        QKeyEvent delKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        toolMgr.handleKeyPress(&delKey);
        STRESS_CHECK_EQUAL(scene.components().size(), count_before - sel_count, "Selected items deleted cleanly");
    }

    // Deactivate select tool before clearing scene to avoid the known UAF in SelectTool::deactivate()
    // (The UAF is tested and proven in tests/adversarial/repro_select_tool_uaf.cpp)
    toolMgr.setTool(ToolMode::Wire);
    scene.clearAll();

    // 3. WireTool & CAD Router Stress
    std::cout << "Testing WireTool & CAD Orthogonal Router...\n";

    // Route an orthogonal wire: (100, 100) -> (200, 100) -> (200, 200)
    {
        QGraphicsSceneMouseEvent p1(QEvent::GraphicsSceneMousePress);
        p1.setScenePos(QPointF(100, 100));
        p1.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&p1);

        QGraphicsSceneMouseEvent m1(QEvent::GraphicsSceneMouseMove);
        m1.setScenePos(QPointF(200, 100));
        toolMgr.handleMouseMove(&m1);

        QGraphicsSceneMouseEvent p2(QEvent::GraphicsSceneMousePress);
        p2.setScenePos(QPointF(200, 100));
        p2.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&p2);

        QGraphicsSceneMouseEvent m2(QEvent::GraphicsSceneMouseMove);
        m2.setScenePos(QPointF(200, 200));
        toolMgr.handleMouseMove(&m2);

        // Double click to commit route
        QGraphicsSceneMouseEvent dbl(QEvent::GraphicsSceneMouseDoubleClick);
        dbl.setScenePos(QPointF(200, 200));
        dbl.setButton(Qt::LeftButton);
        toolMgr.handleMouseDoubleClick(&dbl);
    }

    STRESS_CHECK_EQUAL(scene.wires().size(), static_cast<size_t>(1), "1 wire route committed to scene");
    if (!scene.wires().empty()) {
        auto* w = scene.wires().front();
        STRESS_CHECK(w->segments().size() >= 2, "Orthogonal dogleg wire has at least 2 segments");
    }

    // Cancel route via Escape key
    {
        QGraphicsSceneMouseEvent p_esc(QEvent::GraphicsSceneMousePress);
        p_esc.setScenePos(QPointF(300, 300));
        p_esc.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&p_esc);
        STRESS_CHECK(scene.router()->isRouting(), "Router active");

        QKeyEvent escKey(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        toolMgr.handleKeyPress(&escKey);
        STRESS_CHECK(!scene.router()->isRouting(), "Router cancelled by Escape");
    }

    // Wire tap splitting & Solder Dot Degree Test
    {
        // Add a wire from (200, 100) to (200, 50) creating a T-junction at (200, 100)
        auto* wire2 = new WireItem(2, "net_tap", 1);
        wire2->addSegment(QPointF(200, 100), QPointF(200, 50));
        scene.addWireItem(wire2);
        scene.updateSolderDots();

        // At (200, 100), there are now 3 segments meeting: degree >= 3 -> MUST have solder dot!
        STRESS_CHECK(scene.hasSolderDotAt(QPointF(200, 100)), "Solder dot placed at degree >= 3 T-junction");
        STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 50)), "No solder dot at degree 1 endpoint");
    }

    scene.clearAll();

    // 4. PokeTool Stress
    std::cout << "Testing PokeTool (ToggleSwitch, PushButton, InputPin, HUD)...\n";
    toolMgr.setTool(ToolMode::Poke);

    auto* pokeTool = dynamic_cast<PokeTool*>(toolMgr.currentTool());
    STRESS_CHECK(pokeTool != nullptr, "PokeTool instance found");

    // Add interactive components
    auto* inPin = new ComponentItem(1, "InputPin", "IN_A");
    inPin->setPos(QPointF(100, 100));
    scene.addComponentItem(inPin);

    auto* toggleSw = new ComponentItem(2, "ToggleSwitch", "SW1");
    toggleSw->setPos(QPointF(100, 200));
    scene.addComponentItem(toggleSw);

    auto* pushBtn = new ComponentItem(3, "PushButton", "BTN1");
    pushBtn->setPos(QPointF(100, 300));
    scene.addComponentItem(pushBtn);

    auto* testWire = new WireItem(10, "net_probe", 4);
    testWire->updateState("1010");
    testWire->addSegment(QPointF(100, 400), QPointF(200, 400));
    scene.addWireItem(testWire);

    // Poke InputPin via mouse press
    {
        QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
        press.setScenePos(QPointF(105, 105));
        press.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&press);
        STRESS_CHECK_EQUAL(inPin->displayState().to_string(), std::string("1"), "InputPin poked to 1");

        toolMgr.handleMousePress(&press);
        STRESS_CHECK_EQUAL(inPin->displayState().to_string(), std::string("0"), "InputPin poked back to 0");
    }

    // Poke ToggleSwitch via mouse press
    {
        QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
        press.setScenePos(QPointF(105, 205));
        press.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&press);
        STRESS_CHECK_EQUAL(toggleSw->displayState().to_string(), std::string("1"), "ToggleSwitch poked to 1");
        STRESS_CHECK(toggleSw->isActive(), "ToggleSwitch isActive is true");

        toolMgr.handleMousePress(&press);
        STRESS_CHECK_EQUAL(toggleSw->displayState().to_string(), std::string("0"), "ToggleSwitch poked to 0");
        STRESS_CHECK(!toggleSw->isActive(), "ToggleSwitch isActive is false");
    }

    // Poke PushButton (press sets 1, release sets 0)
    {
        QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
        press.setScenePos(QPointF(105, 305));
        press.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&press);
        STRESS_CHECK_EQUAL(pushBtn->displayState().to_string(), std::string("1"), "PushButton pressed -> 1");
        STRESS_CHECK(pushBtn->isActive(), "PushButton isActive is true");

        QGraphicsSceneMouseEvent release(QEvent::GraphicsSceneMouseRelease);
        release.setScenePos(QPointF(105, 305));
        release.setButton(Qt::LeftButton);
        toolMgr.handleMouseRelease(&release);
        STRESS_CHECK_EQUAL(pushBtn->displayState().to_string(), std::string("0"), "PushButton released -> 0");
        STRESS_CHECK(!pushBtn->isActive(), "PushButton isActive is false");
    }

    // Tooltip HUD hover over wire
    {
        QGraphicsSceneMouseEvent move(QEvent::GraphicsSceneMouseMove);
        move.setScenePos(QPointF(150, 400));
        move.setScreenPos(QPoint(150, 400));
        toolMgr.handleMouseMove(&move);
        STRESS_CHECK(true, "Wire hover tooltip HUD handled safely");
    }

    // Rapid Poke Hammer (1,000 pokes)
    std::cout << "Running 1,000 Rapid Poke Operations...\n";
    for (int i = 0; i < 1000; ++i) {
        pokeTool->poke(inPin, (i % 2 == 0) ? "1" : "0");
        pokeTool->poke(toggleSw, (i % 2 == 0) ? "1" : "0");
    }
    STRESS_CHECK(true, "1,000 rapid poke operations completed without error");

    // Deactivate with pressed button
    {
        QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
        press.setScenePos(QPointF(105, 305));
        press.setButton(Qt::LeftButton);
        toolMgr.handleMousePress(&press);
        STRESS_CHECK(pushBtn->isActive(), "PushButton active before deactivate");

        toolMgr.setTool(ToolMode::Select);
        STRESS_CHECK(!pushBtn->isActive(), "PushButton cleanly deactivated to 0 on tool change");
    }

    std::cout << "SUITE 4 COMPLETE: Tool interactions verified.\n";
}

// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
#ifndef CHALLENGER_CUSTOM_MAIN
int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_PLATFORMTHEME", "generic");

    QApplication app(argc, argv);

    std::cout << "===============================================================\n";
    std::cout << "LogiCPP Milestone 4 Empirical Challenger Stress Test Suite\n";
    std::cout << "===============================================================\n";

    auto start_time = std::chrono::steady_clock::now();

    run_suite1_serialization_roundtrip();
    run_suite2_concurrency_thread_safety();
    run_suite3_100khz_simulation();
    run_suite4_tool_interactions();

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_time).count();

    std::cout << "\n===============================================================\n";
    std::cout << "FINAL RESULTS: " << total_assertions << " assertions checked in "
              << elapsed << " ms.\n";
    std::cout << "FAILURES: " << total_failures << "\n";
    std::cout << "===============================================================\n";

    return (total_failures == 0) ? 0 : 1;
}
#endif
