#pragma once

#include <string>
#include <vector>
#include <memory>
#include <QJsonObject>
#include "report_generator.hpp"
#include "screenshot.hpp"
#include "synthetic_input.hpp"

namespace logicpp::gui {
class SchematicScene;
class SchematicView;
class ToolManager;
} // namespace logicpp::gui

namespace logicpp::adapter {
class SimulationController;
} // namespace logicpp::adapter

namespace logicpp::core {
class SimulationEngine;
} // namespace logicpp::core

namespace logicpp::verifier {

struct RunnerOptions {
    bool headless{true};
    std::string base_dir{"."};
    std::string report_path;
    uint32_t default_width{1280};
    uint32_t default_height{720};
    bool verbose{false};
};

class ScenarioRunner {
public:
    explicit ScenarioRunner(const RunnerOptions& options = {});
    ~ScenarioRunner();

    // Runs a scenario JSON file from disk
    ScenarioReport runFile(const std::string& json_file_path);

    // Runs a scenario directly from a QJsonObject
    ScenarioReport runScenario(const QJsonObject& scenario_obj);

    // Command execution for REPL
    bool executeCommand(const std::string& cmd_line, std::string* output = nullptr);

    // Accessors for unit testing and REPL
    [[nodiscard]] gui::SchematicScene* scene() const { return scene_.get(); }
    [[nodiscard]] gui::SchematicView* view() const { return view_.get(); }
    [[nodiscard]] gui::ToolManager* toolManager() const { return tool_manager_.get(); }
    [[nodiscard]] adapter::SimulationController* controller() const { return controller_.get(); }
    [[nodiscard]] std::shared_ptr<core::SimulationEngine> engine() const { return engine_; }

    [[nodiscard]] uint32_t canvasWidth() const noexcept { return canvas_width_; }
    [[nodiscard]] uint32_t canvasHeight() const noexcept { return canvas_height_; }

    std::string resolvePath(const std::string& path) const;

private:
    void setupEnvironment();
    bool executeStep(const QJsonObject& step_obj, StepRecord& record);

    // Step action implementations:
    bool handleLoadCircuit(const QJsonObject& step, StepRecord& record);
    bool handlePoke(const QJsonObject& step, StepRecord& record);
    bool handleStepSim(const QJsonObject& step, StepRecord& record);
    bool handleSetTool(const QJsonObject& step, StepRecord& record);
    bool handleMouseDrag(const QJsonObject& step, StepRecord& record);
    bool handleMouseClick(const QJsonObject& step, StepRecord& record);
    bool handleAssertWireColor(const QJsonObject& step, StepRecord& record);
    bool handleAssertSolderDot(const QJsonObject& step, StepRecord& record);
    bool handleCaptureScreenshot(const QJsonObject& step, StepRecord& record);

    RunnerOptions options_;
    std::shared_ptr<core::SimulationEngine> engine_;
    std::unique_ptr<gui::SchematicScene> scene_;
    std::unique_ptr<gui::SchematicView> view_;
    std::unique_ptr<adapter::SimulationController> controller_;
    std::unique_ptr<gui::ToolManager> tool_manager_;
    uint32_t canvas_width_{1280};
    uint32_t canvas_height_{720};
};

} // namespace logicpp::verifier
