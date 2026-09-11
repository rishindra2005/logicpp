#pragma once

#include "logicpp/gui/tools/tool_manager.hpp"
#include <QPointF>
#include <QGraphicsRectItem>

namespace logicpp::gui {

class ComponentItem;
class WireItem;

class SelectTool : public ITool {
public:
    explicit SelectTool(SchematicScene* scene);
    ~SelectTool() override;

    [[nodiscard]] ToolMode mode() const noexcept override { return ToolMode::Select; }
    [[nodiscard]] QString name() const noexcept override { return "Select"; }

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
    bool is_box_selecting_{false};
    QPointF drag_start_scene_pos_;
    QGraphicsRectItem* rubber_band_item_{nullptr};
};

} // namespace logicpp::gui
