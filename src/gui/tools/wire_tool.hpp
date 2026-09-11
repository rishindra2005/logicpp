#pragma once

#include "logicpp/gui/tools/tool_manager.hpp"

namespace logicpp::gui {

class WireTool : public ITool {
public:
    explicit WireTool(SchematicScene* scene);
    ~WireTool() override = default;

    [[nodiscard]] ToolMode mode() const noexcept override { return ToolMode::Wire; }
    [[nodiscard]] QString name() const noexcept override { return "Wire"; }

    void setScene(SchematicScene* scene) { scene_ = scene; }

    void activate() override;
    void deactivate() override;

    void mousePress(QGraphicsSceneMouseEvent* event) override;
    void mouseMove(QGraphicsSceneMouseEvent* event) override;
    void mouseRelease(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClick(QGraphicsSceneMouseEvent* event) override;
    void keyPress(QKeyEvent* event) override;

private:
    QPointer<SchematicScene> scene_{nullptr};
};

} // namespace logicpp::gui
