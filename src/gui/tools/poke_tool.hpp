#pragma once

#include "logicpp/gui/tools/tool_manager.hpp"
#include <QString>
#include "logicpp/core/types.hpp"

namespace logicpp::adapter {
class SimulationController;
}

namespace logicpp::gui {

class ComponentItem;
class WireItem;
class MemoryHexEditorDialog;

class PokeTool : public ITool {
public:
    PokeTool(SchematicScene* scene, adapter::SimulationController* controller);
    ~PokeTool() override = default;

    [[nodiscard]] ToolMode mode() const noexcept override { return ToolMode::Poke; }
    [[nodiscard]] QString name() const noexcept override { return "Poke"; }

    void setScene(SchematicScene* scene) { scene_ = scene; }
    void setSimulationController(adapter::SimulationController* controller) {
        controller_ = controller;
    }

    void activate() override;
    void deactivate() override;

    void mousePress(QGraphicsSceneMouseEvent* event) override;
    void mouseMove(QGraphicsSceneMouseEvent* event) override;
    void mouseRelease(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClick(QGraphicsSceneMouseEvent* event) override;
    void keyPress(QKeyEvent* event) override;

    // Programmatic Poke API for E2E scenarios & Verifier
    bool poke(ComponentItem* comp, const QString& value_str);
    bool poke(const QString& comp_name, const QString& value_str);

    // Memory Hex Editor Integration
    MemoryHexEditorDialog* createMemoryEditor(ComponentItem* comp, QWidget* parent = nullptr);
    void openMemoryEditor(ComponentItem* comp, QWidget* parent = nullptr);

private:
    QPointer<SchematicScene> scene_{nullptr};
    adapter::SimulationController* controller_{nullptr};
    ComponentItem* active_pressed_button_{nullptr};
};

} // namespace logicpp::gui
