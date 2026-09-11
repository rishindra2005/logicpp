#include <QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QFile>
#include <QJsonObject>
#include <QJsonArray>
#include <sstream>
#include <fstream>

#include "scenario_runner.hpp"
#include "synthetic_input.hpp"
#include "screenshot.hpp"
#include "report_generator.hpp"
#include "verifier_repl.hpp"

#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/core/engine.hpp"

using namespace logicpp;
using namespace logicpp::gui;
using namespace logicpp::verifier;

class TestVerifier : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }

    void cleanupTestCase() {}

    // 1. Scenario Loading & Validation
    void testScenarioJsonParsing() {
        QJsonObject root;
        root["scenario_name"] = "UnitTestScenario";
        root["description"] = "A unit test scenario";
        QJsonObject canvas;
        canvas["width"] = 800;
        canvas["height"] = 600;
        root["canvas"] = canvas;

        QJsonArray steps;
        QJsonObject step1;
        step1["step"] = 1;
        step1["action"] = "set_tool";
        step1["tool"] = "WIRE_TOOL";
        steps.append(step1);
        root["steps"] = steps;

        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);
        ScenarioReport rep = runner.runScenario(root);

        QCOMPARE(rep.scenario_name, std::string("UnitTestScenario"));
        QCOMPARE(rep.total_steps, 1);
        QCOMPARE(rep.passed_steps, 1);
        QVERIFY(rep.passed);
    }

    void testScenarioMalformedJsonHandling() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        // Non-existent file
        ScenarioReport rep = runner.runFile("non_existent_file_xyz_123.json");
        QVERIFY(!rep.passed);
        QCOMPARE(rep.failed_steps, 1);

        // Malformed action
        QJsonObject malformed;
        malformed["scenario_name"] = "MalformedScenario";
        QJsonArray steps;
        QJsonObject step1;
        step1["step"] = 1;
        step1["action"] = "unsupported_bogus_action";
        steps.append(step1);
        malformed["steps"] = steps;

        ScenarioReport rep2 = runner.runScenario(malformed);
        QVERIFY(!rep2.passed);
        QCOMPARE(rep2.failed_steps, 1);
    }

    void testLoadCircuitAction() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        QJsonObject root;
        root["scenario_name"] = "LoadTest";
        QJsonArray steps;
        QJsonObject step1;
        step1["step"] = 1;
        step1["action"] = "load_circuit";
        step1["file"] = "tests/e2e/circuits/gates_and_or_xor.json";
        steps.append(step1);
        root["steps"] = steps;

        ScenarioReport rep = runner.runScenario(root);
        QVERIFY2(rep.passed, rep.steps[0].error_message.c_str());
        QCOMPARE(runner.scene()->components().size(), static_cast<size_t>(8));
        QCOMPARE(runner.scene()->wires().size(), static_cast<size_t>(5));
    }

    // 2. Synthetic Event Injection
    void testSyntheticMouseClick() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        // Add a component
        auto* comp = new ComponentItem(1, "InputPin", "IN_A");
        comp->setPos(100, 100);
        runner.scene()->addComponentItem(comp);

        bool clickOk = SyntheticInput::mouseClick(runner.view(), runner.scene(), QPointF(100, 100));
        QVERIFY(clickOk);

        bool clickCompOk = SyntheticInput::clickComponent(runner.view(), runner.scene(), comp);
        QVERIFY(clickCompOk);
    }

    void testSyntheticMouseDragAndWireDrawing() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        // Switch to WIRE_TOOL
        runner.toolManager()->setToolByName("WIRE_TOOL");
        QCOMPARE(runner.toolManager()->currentMode(), ToolMode::Wire);

        // Mouse drag to create horizontal wire segment
        bool dragOk = SyntheticInput::mouseDrag(runner.view(), runner.scene(), QPointF(200, 60), QPointF(240, 60));
        QVERIFY(dragOk);

        QVERIFY(!runner.scene()->wires().empty());

        // Mouse drag down to form T-junction
        dragOk = SyntheticInput::mouseDrag(runner.view(), runner.scene(), QPointF(240, 60), QPointF(240, 140));
        QVERIFY(dragOk);
    }

    void testToolSwitching() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        QVERIFY(runner.toolManager()->setToolByName("WIRE_TOOL"));
        QCOMPARE(runner.toolManager()->currentMode(), ToolMode::Wire);

        QVERIFY(runner.toolManager()->setToolByName("POKE_TOOL"));
        QCOMPARE(runner.toolManager()->currentMode(), ToolMode::Poke);

        QVERIFY(runner.toolManager()->setToolByName("SELECT_TOOL"));
        QCOMPARE(runner.toolManager()->currentMode(), ToolMode::Select);
    }

    // 3. Screenshot Capture & Validation
    void testScreenshotRasterizationToPng() {
        SchematicScene scene;
        auto* comp = new ComponentItem(1, "AndGate", "AND1");
        comp->setPos(200, 200);
        scene.addComponentItem(comp);

        ScreenshotOptions opts;
        opts.width = 640;
        opts.height = 480;

        QImage img = Screenshot::renderSceneToImage(&scene, opts);
        QVERIFY(!img.isNull());
        QCOMPARE(img.width(), 640);
        QCOMPARE(img.height(), 480);
    }

    void testScreenshotFileIntegrity() {
        SchematicScene scene;
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        std::string filePath = tempDir.path().toStdString() + "/test_render.png";

        ScreenshotOptions opts;
        opts.width = 800;
        opts.height = 600;

        std::string errMsg;
        bool ok = Screenshot::captureScene(&scene, filePath, opts, &errMsg);
        QVERIFY2(ok, errMsg.c_str());

        // Verify file exists
        QVERIFY(QFile::exists(QString::fromStdString(filePath)));

        // Read and verify PNG magic bytes and IHDR header
        std::ifstream in(filePath, std::ios::binary);
        QVERIFY(in.is_open());
        char header[24];
        in.read(header, 24);
        QCOMPARE(static_cast<size_t>(in.gcount()), static_cast<size_t>(24));

        // Magic bytes: 89 50 4E 47 0D 0A 1A 0A
        const unsigned char magic[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
        for (int i = 0; i < 8; ++i) {
            QCOMPARE(static_cast<unsigned char>(header[i]), magic[i]);
        }

        // IHDR chunk signature at offset 12..15
        QCOMPARE(header[12], 'I');
        QCOMPARE(header[13], 'H');
        QCOMPARE(header[14], 'D');
        QCOMPARE(header[15], 'R');
    }

    // 4. Color & Solder Dot Assertions
    void testWireColorAssertionLogic() {
        WireItem wire(1, "test_wire", 1);
        wire.updateState("0");
        QCOMPARE(wire.computeWireColor().name().toUpper(), QString("#006400"));

        wire.updateState("1");
        QCOMPARE(wire.computeWireColor().name().toUpper(), QString("#00FF00"));

        wire.updateState("Z");
        QCOMPARE(wire.computeWireColor().name().toUpper(), QString("#1E90FF"));

        wire.updateState("X");
        QCOMPARE(wire.computeWireColor().name().toUpper(), QString("#DC143C"));

        wire.updateState("U");
        QCOMPARE(wire.computeWireColor().name().toUpper(), QString("#FF8C00"));
    }

    void testSolderDotAssertionLogic() {
        SchematicScene scene;
        auto* wire = new WireItem(1, "net_test", 1);
        scene.addWireItem(wire);

        // Add 3 segments meeting at (240, 60) -> T-junction, degree = 3!
        wire->addSegment(QPointF(200, 60), QPointF(240, 60));
        wire->addSegment(QPointF(240, 60), QPointF(280, 60));
        wire->addSegment(QPointF(240, 60), QPointF(240, 100));

        scene.updateSolderDots();
        QCOMPARE(scene.hasSolderDotAt(QPointF(240, 60)), true);
        QCOMPARE(scene.hasSolderDotAt(QPointF(200, 60)), false);
    }

    // 5. Poke Tool & Simulation Stepping
    void testPokeToolInjectionAndPropagation() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        // Load gates circuit
        QJsonObject loadStep;
        loadStep["action"] = "load_circuit";
        loadStep["file"] = "tests/e2e/circuits/gates_and_or_xor.json";
        StepRecord rec1;
        QVERIFY(runner.scene());
        // Run scenario load
        QJsonObject root;
        root["scenario_name"] = "PokeTest";
        QJsonArray steps;
        steps.append(loadStep);

        QJsonObject pokeStep;
        pokeStep["action"] = "poke";
        pokeStep["target_component"] = "IN_A";
        pokeStep["target_state"] = "1";
        steps.append(pokeStep);

        root["steps"] = steps;
        ScenarioReport rep = runner.runScenario(root);
        QVERIFY(rep.passed);

        auto* inA = runner.scene()->findComponentByName("IN_A");
        QVERIFY(inA != nullptr);
        QCOMPARE(inA->displayState().to_string(), std::string("1"));
        QVERIFY(inA->isActive());
    }

    void testSimStepWithPinAssertions() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        QJsonObject root;
        root["scenario_name"] = "SimStepTest";
        QJsonArray steps;

        QJsonObject loadStep;
        loadStep["action"] = "load_circuit";
        loadStep["file"] = "tests/e2e/circuits/gates_and_or_xor.json";
        steps.append(loadStep);

        QJsonObject stepStep;
        stepStep["action"] = "step_sim";
        stepStep["ticks"] = 1;
        QJsonArray asserts;
        QJsonObject a1; a1["pin"] = "OUT_AND"; a1["expected"] = 0;
        QJsonObject a2; a2["pin"] = "OUT_OR";  a2["expected"] = 0;
        QJsonObject a3; a3["pin"] = "OUT_XOR"; a3["expected"] = 0;
        asserts.append(a1); asserts.append(a2); asserts.append(a3);
        stepStep["asserts"] = asserts;
        steps.append(stepStep);

        root["steps"] = steps;
        ScenarioReport rep = runner.runScenario(root);
        QVERIFY2(rep.passed, rep.steps.empty() ? "No steps" : rep.steps.back().error_message.c_str());
    }

    // 6. Report Generation
    void testMarkdownReportGeneration() {
        ScenarioReport rep;
        rep.scenario_name = "SampleMarkdownTest";
        rep.description = "Testing markdown report compilation";
        rep.timestamp_iso = "2026-09-11T00:00:00Z";
        rep.passed = true;
        rep.total_steps = 1;
        rep.passed_steps = 1;
        rep.failed_steps = 0;
        rep.total_duration_ms = 42.5;

        StepRecord st;
        st.step_number = 1;
        st.action = "poke";
        st.description = "Poke test";
        st.passed = true;
        st.duration_ms = 10.0;
        st.screenshot_path = "artifacts/screenshots/shot.png";
        rep.steps.push_back(st);

        std::string md = ReportGenerator::toMarkdown(rep);
        QVERIFY(md.find("# Visual Verification Report: SampleMarkdownTest") != std::string::npos);
        QVERIFY(md.find("PASS") != std::string::npos);
        QVERIFY(md.find("artifacts/screenshots/shot.png") != std::string::npos);

        QTemporaryFile tempFile;
        QVERIFY(tempFile.open());
        std::string tempPath = tempFile.fileName().toStdString() + ".md";
        tempFile.close();

        std::string err;
        bool ok = ReportGenerator::generateMarkdown(rep, tempPath, &err);
        QVERIFY2(ok, err.c_str());
        QVERIFY(QFile::exists(QString::fromStdString(tempPath)));
    }

    void testHtmlReportGeneration() {
        ScenarioReport rep;
        rep.scenario_name = "SampleHtmlTest";
        rep.passed = true;
        rep.total_steps = 1;
        rep.passed_steps = 1;
        rep.failed_steps = 0;

        std::string html = ReportGenerator::toHtml(rep);
        QVERIFY(html.find("<!DOCTYPE html>") != std::string::npos);
        QVERIFY(html.find("SampleHtmlTest") != std::string::npos);
        QVERIFY(html.find("PASS") != std::string::npos);

        QTemporaryFile tempFile;
        QVERIFY(tempFile.open());
        std::string tempPath = tempFile.fileName().toStdString() + ".html";
        tempFile.close();

        std::string err;
        bool ok = ReportGenerator::generateHtml(rep, tempPath, &err);
        QVERIFY2(ok, err.c_str());
        QVERIFY(QFile::exists(QString::fromStdString(tempPath)));
    }

    // 7. Interactive REPL
    void testReplCommandsExecution() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);
        VerifierRepl repl(runner);

        std::istringstream input(
            "tool WIRE_TOOL\n"
            "step 2\n"
            "status\n"
            "help\n"
            "quit\n"
        );
        std::ostringstream output;

        int exitCode = repl.run(input, output);
        QCOMPARE(exitCode, 0);

        std::string outStr = output.str();
        QVERIFY(outStr.find("Tool set to WIRE_TOOL") != std::string::npos);
        QVERIFY(outStr.find("Stepped 2 tick(s)") != std::string::npos);
        QVERIFY(outStr.find("--- Verifier Status ---") != std::string::npos);
        QVERIFY(outStr.find("Available commands") != std::string::npos);
    }

    // 8. End-to-End Scenarios
    void testHalfAdderPokeScenario() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        ScenarioReport rep = runner.runFile("tests/e2e/scenarios/half_adder_poke.json");
        QVERIFY2(rep.passed, rep.steps.empty() ? "Empty steps" : rep.steps.back().error_message.c_str());
        QCOMPARE(rep.total_steps, 6);
        QCOMPARE(rep.passed_steps, 6);
    }

    void testCadOrthogonalWiringScenario() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        ScenarioReport rep = runner.runFile("tests/e2e/scenarios/cad_orthogonal_wiring.json");
        QVERIFY2(rep.passed, rep.steps.empty() ? "Empty steps" : rep.steps.back().error_message.c_str());
        QCOMPARE(rep.total_steps, 6);
        QCOMPARE(rep.passed_steps, 6);
    }

    void testAluFlagsScenario() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        ScenarioReport rep = runner.runFile("tests/e2e/scenarios/alu_flag_verification.json");
        QVERIFY2(rep.passed, rep.steps.empty() ? "Empty steps" : rep.steps.back().error_message.c_str());
        QCOMPARE(rep.total_steps, 3);
        QCOMPARE(rep.passed_steps, 3);
    }

    void testRegFileScenario() {
        RunnerOptions opts;
        opts.headless = true;
        ScenarioRunner runner(opts);

        ScenarioReport rep = runner.runFile("tests/e2e/scenarios/uarch_regfile_step.json");
        QVERIFY2(rep.passed, rep.steps.empty() ? "Empty steps" : rep.steps.back().error_message.c_str());
        QCOMPARE(rep.total_steps, 5);
        QCOMPARE(rep.passed_steps, 5);
    }
};

QTEST_MAIN(TestVerifier)
#include "verifier_tests.moc"
