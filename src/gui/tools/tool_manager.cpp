#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/select_tool.hpp"
#include "logicpp/gui/tools/wire_tool.hpp"
#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"

namespace logicpp::gui {

ToolManager::ToolManager(SchematicScene* scene, adapter::SimulationController* controller, QObject* parent)
    : QObject(parent), scene_(scene), controller_(controller) {
    initializeDefaultTools();
}

ToolManager::~ToolManager() {
    if (scene_ && scene_->toolManager() == this) {
        scene_->setToolManager(nullptr);
    }
}

void ToolManager::initializeDefaultTools() {
    registerTool(std::make_unique<SelectTool>(scene_));
    registerTool(std::make_unique<WireTool>(scene_));
    registerTool(std::make_unique<PokeTool>(scene_, controller_));

    current_mode_ = ToolMode::Select;
    current_tool_ = tools_[ToolMode::Select].get();
    if (current_tool_) {
        current_tool_->activate();
    }
}

void ToolManager::setScene(SchematicScene* scene) {
    scene_ = scene;
    for (auto& [mode, tool] : tools_) {
        if (mode == ToolMode::Select) {
            static_cast<SelectTool*>(tool.get())->setScene(scene_);
        } else if (mode == ToolMode::Wire) {
            static_cast<WireTool*>(tool.get())->setScene(scene_);
        } else if (mode == ToolMode::Poke) {
            static_cast<PokeTool*>(tool.get())->setScene(scene_);
        }
    }
}

void ToolManager::setSimulationController(adapter::SimulationController* controller) {
    controller_ = controller;
    auto it = tools_.find(ToolMode::Poke);
    if (it != tools_.end()) {
        static_cast<PokeTool*>(it->second.get())->setSimulationController(controller);
    }
}

void ToolManager::registerTool(std::unique_ptr<ITool> tool) {
    if (!tool) return;
    ToolMode m = tool->mode();
    tools_[m] = std::move(tool);
}

void ToolManager::setTool(ToolMode mode) {
    if (current_mode_ == mode && current_tool_) return;

    auto it = tools_.find(mode);
    if (it != tools_.end()) {
        if (current_tool_) {
            current_tool_->deactivate();
        }
        current_mode_ = mode;
        current_tool_ = it->second.get();
        current_tool_->activate();
        emit toolChanged(current_mode_, current_tool_->name());
    }
}

bool ToolManager::setToolByName(const QString& tool_name) {
    QString upper = tool_name.trimmed().toUpper();
    if (upper == "SELECT_TOOL" || upper == "SELECT") {
        setTool(ToolMode::Select);
        return true;
    }
    if (upper == "WIRE_TOOL" || upper == "WIRE") {
        setTool(ToolMode::Wire);
        return true;
    }
    if (upper == "POKE_TOOL" || upper == "POKE") {
        setTool(ToolMode::Poke);
        return true;
    }
    return false;
}

void ToolManager::handleMousePress(QGraphicsSceneMouseEvent* event) {
    if (current_tool_) {
        current_tool_->mousePress(event);
    }
}

void ToolManager::handleMouseMove(QGraphicsSceneMouseEvent* event) {
    if (current_tool_) {
        current_tool_->mouseMove(event);
    }
}

void ToolManager::handleMouseRelease(QGraphicsSceneMouseEvent* event) {
    if (current_tool_) {
        current_tool_->mouseRelease(event);
    }
}

void ToolManager::handleMouseDoubleClick(QGraphicsSceneMouseEvent* event) {
    if (current_tool_) {
        current_tool_->mouseDoubleClick(event);
    }
}

void ToolManager::handleKeyPress(QKeyEvent* event) {
    if (current_tool_) {
        current_tool_->keyPress(event);
    }
}

} // namespace logicpp::gui
