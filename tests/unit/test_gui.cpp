#include <QApplication>
#include <QTest>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <iostream>
#include <cmath>

#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/canvas/tabbed_canvas.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/dialogs/memory_hex_editor_dialog.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"
#include "logicpp/gui/main_window.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/gui/panels/property_inspector.hpp"
#include "logicpp/gui/panels/waveform_view.hpp"
#include "logicpp/core/components/io_displays.hpp"

using namespace logicpp;
using namespace logicpp::gui;
using namespace logicpp::core;

class TestGui : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }

    void testComponentItemAndTerminalSnapping() {
        ComponentItem andGate(1, "AndGate", "AND1");
        andGate.setPos(QPointF(160, 60));

        QVERIFY(!andGate.pins().empty());
        for (const auto& pin : andGate.pins()) {
            // Check that relative offsets are strict multiples of 10
            int rx = static_cast<int>(std::round(pin.rel_pos.x()));
            int ry = static_cast<int>(std::round(pin.rel_pos.y()));
            QCOMPARE(rx % 10, 0);
            QCOMPARE(ry % 10, 0);

            // Scene pos must also be strict multiple of 10
            QPointF sp = andGate.pinScenePos(pin.pin_index);
            int sx = static_cast<int>(std::round(sp.x()));
            int sy = static_cast<int>(std::round(sp.y()));
            QCOMPARE(sx % 10, 0);
            QCOMPARE(sy % 10, 0);
        }

        // Test rotation preserving 10px snap
        for (int angle : {90, 180, 270}) {
            andGate.setRotationAngle(angle);
            for (const auto& pin : andGate.pins()) {
                QPointF sp = andGate.pinScenePos(pin.pin_index);
                int sx = static_cast<int>(std::round(sp.x()));
                int sy = static_cast<int>(std::round(sp.y()));
                QCOMPARE(sx % 10, 0);
                QCOMPARE(sy % 10, 0);
            }
        }

        // Test Clock alias to ClockGenerator
        ComponentItem clockItem(2, "Clock", "CLK");
        QCOMPARE(clockItem.pins().size(), static_cast<size_t>(1));
        QCOMPARE(clockItem.pins().front().name, QString("clk"));
        QCOMPARE(clockItem.pins().front().direction, core::PinDirection::Output);
        QCOMPARE(clockItem.pins().front().rel_pos, QPointF(20, 0));
    }

    void testWireItemColorsAndBuses() {
        WireItem wire1(1, "net_1", 1);
        QCOMPARE(wire1.bitWidth(), 1);
        QCOMPARE(wire1.penWidth(), 1.0);

        // State 0: Dark Green #006400
        wire1.updateState("0");
        QCOMPARE(wire1.computeWireColor().name().toUpper(), QString("#006400"));

        // State 1: Bright Green #00FF00
        wire1.updateState("1");
        QCOMPARE(wire1.computeWireColor().name().toUpper(), QString("#00FF00"));

        // State Z: Blue #1E90FF
        wire1.updateState("Z");
        QCOMPARE(wire1.computeWireColor().name().toUpper(), QString("#1E90FF"));

        // State X: Red #DC143C
        wire1.updateState("X");
        QCOMPARE(wire1.computeWireColor().name().toUpper(), QString("#DC143C"));

        // State U: Amber #FF8C00
        wire1.updateState("U");
        QCOMPARE(wire1.computeWireColor().name().toUpper(), QString("#FF8C00"));

        SolderDotItem dot(QPointF(10, 10), 1);
        dot.updateState("U");
        QCOMPARE(dot.color().name().toUpper(), QString("#FF8C00"));

        // Multi-bit bus
        WireItem bus(2, "bus_8", 8);
        QCOMPARE(bus.bitWidth(), 8);
        QCOMPARE(bus.penWidth(), 3.0);

        bus.updateState(LogicVector(8, Logic4::Zero));
        QCOMPARE(bus.computeWireColor().name().toUpper(), QString("#006400"));

        bus.updateState(LogicVector(8, Logic4::One));
        QCOMPARE(bus.computeWireColor().name().toUpper(), QString("#00FF00"));

        LogicVector withX(8, Logic4::Zero);
        withX.set_bit(3, Logic4::X);
        bus.updateState(withX);
        QCOMPARE(bus.computeWireColor().name().toUpper(), QString("#DC143C"));
    }

    void testSolderDotDegreeLogic() {
        SchematicScene scene;

        auto* wire = new WireItem(1, "net_1", 1);
        scene.addWireItem(wire);

        // 1 segment: degree 1 at endpoints -> NO solder dot
        wire->addSegment(QPointF(200, 60), QPointF(240, 60));
        scene.updateSolderDots();
        QCOMPARE(scene.hasSolderDotAt(QPointF(200, 60)), false);
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), false);

        // Add 2nd segment forming 90-degree corner at (240, 60) -> degree 2 -> NO solder dot!
        wire->addSegment(QPointF(240, 60), QPointF(240, 100));
        scene.updateSolderDots();
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), false);

        // Add 3rd segment forming T-junction at (240, 60) -> degree 3 -> MUST HAVE solder dot!
        wire->addSegment(QPointF(240, 60), QPointF(280, 60));
        scene.updateSolderDots();
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), true);

        // Remove 3rd segment -> degree drops to 2 -> solder dot removed!
        wire->setSegments({
            GraphicWireSegment{.start = QPointF(200, 60), .end = QPointF(240, 60)},
            GraphicWireSegment{.start = QPointF(240, 60), .end = QPointF(240, 100)}
        });
        scene.updateSolderDots();
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), false);
    }

    void testCadWireRouterAndSplitting() {
        SchematicScene scene;
        auto* wire = new WireItem(1, "net_out_and", 1);
        wire->addSegment(QPointF(200, 60), QPointF(260, 60));
        scene.addWireItem(wire);

        // Test wire tap splitting at (240, 60)
        bool splitOk = wire->splitSegmentAt(QPointF(240, 60));
        QVERIFY(splitOk);
        QCOMPARE(wire->segments().size(), static_cast<size_t>(2));

        // Add drop segment from (240, 60) to (240, 140)
        wire->addSegment(QPointF(240, 60), QPointF(240, 140));
        scene.updateSolderDots();

        // At (240, 60), there are now 3 incident segment endpoints: degree = 3!
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), true);
        // At (240, 140), degree = 1 < 3 -> no dot
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 140)), false);

        // Test CadWireRouter driving and component pin connection
        SchematicScene routerScene;
        auto inCore = std::make_unique<InputPin>(0, routerScene.netlist(), 1);
        ComponentId inId = routerScene.netlist().add_component(std::move(inCore));
        auto notCore = std::make_unique<NotGate>(1, routerScene.netlist(), 1);
        ComponentId notId = routerScene.netlist().add_component(std::move(notCore));

        auto* inComp = new ComponentItem(inId, "InputPin", "IN1");
        inComp->setPos(100, 100);
        routerScene.addComponentItem(inComp);

        auto* notComp = new ComponentItem(notId, "NotGate", "NOT1");
        notComp->setPos(200, 100);
        routerScene.addComponentItem(notComp);

        CadWireRouter* router = routerScene.router();
        QVERIFY(router != nullptr);
        QPointF p_start = inComp->pinScenePos(0);
        QPointF p_end = notComp->pinScenePos(0);

        router->startRouting(p_start);
        QVERIFY(router->isRouting());
        router->updateCursor(p_end);
        router->commitRoute(p_end);
        QVERIFY(!router->isRouting());

        // Verify wire was added to scene and connected pins in netlist
        QVERIFY(!routerScene.wires().empty());
        uint32_t netId = routerScene.wires().front()->netId();
        const auto* net = routerScene.netlist().get_net(netId);
        QVERIFY(net != nullptr);
        QVERIFY(!net->driver_pins.empty());
        QVERIFY(!net->reader_pins.empty());
    }

    void testToolManagerAndModes() {
        SchematicScene scene;
        auto engine = std::make_shared<SimulationEngine>();
        adapter::SimulationController controller(engine);
        ToolManager toolMgr(&scene, &controller);

        QCOMPARE(toolMgr.currentMode(), ToolMode::Select);

        QVERIFY(toolMgr.setToolByName("WIRE_TOOL"));
        QCOMPARE(toolMgr.currentMode(), ToolMode::Wire);

        QVERIFY(toolMgr.setToolByName("POKE_TOOL"));
        QCOMPARE(toolMgr.currentMode(), ToolMode::Poke);

        auto* pokeTool = dynamic_cast<PokeTool*>(toolMgr.currentTool());
        QVERIFY(pokeTool != nullptr);

        auto* inComp = new ComponentItem(1, "InputPin", "IN_A");
        scene.addComponentItem(inComp);

        // Poke high
        bool pokeOk = pokeTool->poke(inComp, "1");
        QVERIFY(pokeOk);
        QCOMPARE(inComp->displayState().to_string(), std::string("1"));

        // Poke low
        pokeTool->poke(inComp, "0");
        QCOMPARE(inComp->displayState().to_string(), std::string("0"));
    }

    void testCircuitSerializerRoundTrip() {
        SchematicScene scene;
        QString path = "tests/e2e/circuits/gates_and_or_xor.json";
        if (!QFile::exists(path)) {
            if (QFile::exists("../../tests/e2e/circuits/gates_and_or_xor.json")) {
                path = "../../tests/e2e/circuits/gates_and_or_xor.json";
            } else if (QFile::exists("../tests/e2e/circuits/gates_and_or_xor.json")) {
                path = "../tests/e2e/circuits/gates_and_or_xor.json";
            }
        }

        auto res = CircuitSerializer::loadFromFile(scene, path);
        QVERIFY2(res.success, res.error_message.c_str());

        QCOMPARE(scene.components().size(), static_cast<size_t>(8));
        QCOMPARE(scene.wires().size(), static_cast<size_t>(5));

        // Save to temporary file
        QTemporaryFile tempFile;
        QVERIFY(tempFile.open());
        QString tempPath = tempFile.fileName();
        tempFile.close();

        auto saveRes = CircuitSerializer::saveToFile(scene, tempPath);
        QVERIFY2(saveRes.success, saveRes.error_message.c_str());

        // Reload from temporary file
        SchematicScene scene2;
        auto reloadRes = CircuitSerializer::loadFromFile(scene2, tempPath);
        QVERIFY2(reloadRes.success, reloadRes.error_message.c_str());

        QCOMPARE(scene2.components().size(), static_cast<size_t>(8));
        QCOMPARE(scene2.wires().size(), static_cast<size_t>(5));
    }

    void testMemoryHexEditorDialog() {
        auto engine = std::make_shared<SimulationEngine>();
        SchematicScene scene(engine);
        adapter::SimulationController controller(engine);
        ToolManager toolMgr(&scene, &controller);
        toolMgr.setTool(ToolMode::Poke);

        auto* pokeTool = dynamic_cast<PokeTool*>(toolMgr.currentTool());
        QVERIFY(pokeTool != nullptr);

        // Add RAM component to core netlist and scene
        auto ramCore = std::make_unique<RAM>(0, scene.netlist(), 8, 8);
        ramCore->write(0, LogicVector::from_uint64(8, 0xAB));
        ramCore->write(1, LogicVector::from_uint64(8, 0xCD));
        ComponentId ramId = scene.netlist().add_component(std::move(ramCore));

        auto* ramComp = new ComponentItem(ramId, "RAM", "RAM1");
        scene.addComponentItem(ramComp);

        // Open/create memory editor dialog
        auto* editor = pokeTool->createMemoryEditor(ramComp);
        QVERIFY(editor != nullptr);
        QCOMPARE(editor->memoryData().size(), static_cast<size_t>(256));
        QCOMPARE(editor->memoryData()[0], static_cast<uint8_t>(0xAB));
        QCOMPARE(editor->memoryData()[1], static_cast<uint8_t>(0xCD));

        // Modify and apply new data via memoryApplied signal
        std::vector<uint8_t> updated = editor->memoryData();
        updated[0] = 0x55;
        updated[1] = 0xAA;
        emit editor->memoryApplied(updated);

        // Verify that core RAM contents were updated accordingly
        auto* coreComp = dynamic_cast<RAM*>(scene.netlist().get_component(ramId));
        QVERIFY(coreComp != nullptr);
        QCOMPARE(coreComp->read(0).to_uint64().value_or(0), static_cast<uint64_t>(0x55));
        QCOMPARE(coreComp->read(1).to_uint64().value_or(0), static_cast<uint64_t>(0xAA));

        delete editor;
    }

    void testMainWindowBoot() {
        MainWindow win;
        QVERIFY(win.canvas() != nullptr);
        QVERIFY(win.projectExplorer() != nullptr);
        QVERIFY(win.componentPalette() != nullptr);
        QVERIFY(win.propertyInspector() != nullptr);
        QVERIFY(win.waveformView() != nullptr);
        QVERIFY(win.verilogDock() != nullptr);
        QVERIFY(win.controller() != nullptr);

        win.setFrequency(1000.0);
        win.controller()->stepTick(2);
        QCOMPARE(win.controller()->currentTime(), static_cast<SimTime>(2));
    }

    void testTeardownOrderSceneBeforeToolManager() {
        auto* scene = new SchematicScene();
        auto* toolMgr = new ToolManager(scene, nullptr);
        scene->setToolManager(toolMgr);

        // Delete scene first
        delete scene;

        // ToolManager's scene_ should be safely decoupled / null
        QCOMPARE(toolMgr->scene(), nullptr);

        // Delete toolMgr second - must not cause heap-use-after-free
        delete toolMgr;
    }

    void testTeardownOrderToolManagerBeforeScene() {
        auto* scene = new SchematicScene();
        auto* toolMgr = new ToolManager(scene, nullptr);
        scene->setToolManager(toolMgr);

        // Delete toolMgr first
        delete toolMgr;

        // Scene's tool_manager_ should be safely decoupled / null
        QCOMPARE(scene->toolManager(), nullptr);

        // Delete scene second - must not cause heap-use-after-free
        delete scene;
    }

    void testPokeToolMemoryEditorContextSafety() {
        auto engine = std::make_shared<SimulationEngine>();
        SchematicScene scene(engine);
        adapter::SimulationController controller(engine);
        ToolManager toolMgr(&scene, &controller);
        toolMgr.setTool(ToolMode::Poke);

        auto* pokeTool = dynamic_cast<PokeTool*>(toolMgr.currentTool());
        QVERIFY(pokeTool != nullptr);

        auto ramCore = std::make_unique<RAM>(0, scene.netlist(), 8, 8);
        ComponentId ramId = scene.netlist().add_component(std::move(ramCore));

        auto* ramComp = new ComponentItem(ramId, "RAM", "RAM_TEMP");
        scene.addComponentItem(ramComp);

        auto* editor = pokeTool->createMemoryEditor(ramComp);
        QVERIFY(editor != nullptr);

        // Delete the component while dialog is open
        scene.removeComponentItem(ramComp);
        delete ramComp;

        // Emitting memoryApplied should NOT crash or dereference deleted ramComp
        std::vector<uint8_t> testData(256, 0x77);
        emit editor->memoryApplied(testData);

        delete editor;
    }

    void testMainWindowTeardownWithSelectedComponents() {
        MainWindow win;
        win.onComponentPlacementRequested("AndGate");
        win.onComponentPlacementRequested("SevenSegmentDisplay");
        QVERIFY(win.canvas()->currentScene() != nullptr);
        QVERIFY(!win.canvas()->currentScene()->selectedItems().isEmpty());
    }

    void testMainWindowTeardownWithMultipleSheets() {
        MainWindow win;
        win.canvas()->addSheet("Sheet 2");
        win.canvas()->addSheet("Sheet 3");
        win.onComponentPlacementRequested("OrGate");
        win.canvas()->setCurrentIndex(1);
        win.onComponentPlacementRequested("NotGate");
    }

    void testMainWindowTeardownWhileRunning() {
        MainWindow win;
        win.onComponentPlacementRequested("Clock");
        win.controller()->start();
        QVERIFY(win.controller()->isRunning());
    }

    void testMainWindowClose() {
        MainWindow win;
        win.onComponentPlacementRequested("AndGate");
        win.controller()->start();
        win.close();
    }

    void testDefaultComponentProperties() {
        ComponentItem inPin(1, "InputPin");
        QCOMPARE(inPin.getProperty("width"), QString("1"));
        QCOMPARE(inPin.getProperty("default_value"), QString("0"));

        ComponentItem constant(2, "Constant");
        QCOMPARE(constant.getProperty("width"), QString("1"));
        QCOMPARE(constant.getProperty("value"), QString("1"));

        ComponentItem s7(3, "SevenSegmentDisplay");
        QCOMPARE(s7.getProperty("common_anode"), QString("false"));
        QCOMPARE(s7.getProperty("color"), QString("Red"));

        ComponentItem andGate(4, "AndGate");
        QCOMPARE(andGate.getProperty("inputs"), QString("2"));
        QCOMPARE(andGate.getProperty("width"), QString("1"));
    }

    void testMagneticWireSnapping() {
        auto engine = std::make_shared<SimulationEngine>();
        SchematicScene scene(engine);
        auto* comp = new ComponentItem(1, "InputPin", "IN1");
        comp->setPos(QPointF(100, 100));
        scene.addComponentItem(comp);

        // Pin 0 of InputPin is at (100+20, 100+0) = (120, 100)
        QPointF pinPos = comp->pinScenePos(0);
        QCOMPARE(pinPos, QPointF(120, 100));

        CadWireRouter router(&scene);
        // Position slightly off pin (within 15px magnetic snap range, e.g. 124, 103)
        router.startRouting(QPointF(124, 103));
        QVERIFY(!router.waypoints().empty());
        // Must snap magnetically directly to pin pos (120, 100)
        QCOMPARE(router.waypoints().front(), QPointF(120, 100));
    }

    void testWireRubberBandingOnComponentMove() {
        auto engine = std::make_shared<SimulationEngine>();
        SchematicScene scene(engine);
        auto* comp = new ComponentItem(1, "InputPin", "IN1");
        comp->setPos(QPointF(100, 100));
        scene.addComponentItem(comp);

        // Pin pos is (120, 100)
        QPointF pinPos = comp->pinScenePos(0);

        // Route a wire from (120, 100) to (200, 100)
        std::vector<GraphicWireSegment> segs = {
            GraphicWireSegment{.start = pinPos, .end = QPointF(200, 100)}
        };
        scene.addWireRoute(segs, pinPos, QPointF(200, 100));
        QCOMPARE(scene.wires().size(), static_cast<size_t>(1));

        WireItem* wire = scene.wires().front();
        QCOMPARE(wire->segments().size(), static_cast<size_t>(1));
        QCOMPARE(wire->segments().front().start, QPointF(120, 100));
        QCOMPARE(wire->segments().front().end, QPointF(200, 100));

        // Move component by delta (30, 20)
        comp->setPos(QPointF(130, 120));

        // Connected wire start endpoint must have followed the pin to (150, 120)!
        QCOMPARE(comp->pinScenePos(0), QPointF(150, 120));
        QCOMPARE(wire->segments().front().start, QPointF(150, 120));
        QCOMPARE(wire->segments().front().end, QPointF(200, 100));
    }

    void testPropertyChangeAndSevenSegmentLiveUpdate() {
        MainWindow win;
        auto* scene = win.canvas()->currentScene();
        QVERIFY(scene != nullptr);

        // Place InputPin and SevenSegmentDisplay
        win.onComponentPlacementRequested("InputPin");
        auto* inItem = scene->components().back();
        inItem->setPos(QPointF(100, 100));

        win.onComponentPlacementRequested("SevenSegmentDisplay");
        auto* s7Item = scene->components().back();
        s7Item->setPos(QPointF(200, 100));

        // Connect InputPin output (120, 100) to SevenSegmentDisplay segment 'a' input
        // Segment 'a' is at (200 - 20, 100 - 30) = (180, 70)
        QPointF inPinPos = inItem->pinScenePos(0);
        QPointF s7aPos = s7Item->pinScenePos(0);
        std::vector<GraphicWireSegment> segs = {
            GraphicWireSegment{.start = inPinPos, .end = QPointF(180, 100)},
            GraphicWireSegment{.start = QPointF(180, 100), .end = s7aPos}
        };
        scene->addWireRoute(segs, inPinPos, s7aPos);

        // Change default_value on inItem via propertyChanged
        inItem->setProperty("default_value", "1");
        emit win.propertyInspector()->propertyChanged(inItem, "default_value");

        // Verify SevenSegmentDisplay segment 0 (segment 'a') is now lit
        const auto* coreComp = scene->netlist().get_component(s7Item->componentId());
        const auto* s7Core = dynamic_cast<const core::SevenSegmentDisplay*>(coreComp);
        QVERIFY(s7Core != nullptr);
        QVERIFY(s7Core->is_segment_on(0));
    }

    void testWaveformAreaMultiLevelTraces() {
        auto engine = std::make_shared<SimulationEngine>();
        auto controller = std::make_unique<adapter::SimulationController>(engine);
        WaveformView waveView(controller.get());

        // Add 1-bit channel with transitions: Zero, One, Z, X
        waveView.addChannel(1, "test_sig", 1);
        waveView.onNetStateChanged(1, LogicVector::from_string("0").value());
        waveView.onTimeAdvanced(5);
        waveView.onNetStateChanged(1, LogicVector::from_string("1").value());
        waveView.onTimeAdvanced(10);
        waveView.onNetStateChanged(1, LogicVector::from_string("Z").value());
        waveView.onTimeAdvanced(15);
        waveView.onNetStateChanged(1, LogicVector::from_string("X").value());

        // Add bus channel with multi-bit values
        waveView.addChannel(2, "bus_sig", 8);
        waveView.onNetStateChanged(2, LogicVector::from_uint64(8, 0x42));
        waveView.onTimeAdvanced(20);
        waveView.onNetStateChanged(2, LogicVector::from_uint64(8, 0x7E));

        // Offscreen paint test
        QPixmap pixmap(400, 300);
        QPainter painter(&pixmap);
        QVERIFY(!waveView.channels().empty());
        QCOMPARE(waveView.channels().size(), static_cast<size_t>(2));
        QCOMPARE(waveView.maxTime(), static_cast<uint64_t>(20));
    }
};

QTEST_MAIN(TestGui)
#include "test_gui.moc"
