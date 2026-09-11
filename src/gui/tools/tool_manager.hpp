#pragma once

#include <QObject>
#include <QPointer>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <memory>
#include <unordered_map>
#include <QString>
#include "logicpp/gui/canvas/schematic_scene.hpp"

namespace logicpp::adapter {
class SimulationController;
}

namespace logicpp::gui {

class SchematicScene;

enum class ToolMode {
    Select,
    Wire,
    Poke
};

class ITool {
public:
    virtual ~ITool() = default;
    [[nodiscard]] virtual ToolMode mode() const noexcept = 0;
    [[nodiscard]] virtual QString name() const noexcept = 0;
    virtual void activate() = 0;
    virtual void deactivate() = 0;

    virtual void mousePress(QGraphicsSceneMouseEvent* event) = 0;
    virtual void mouseMove(QGraphicsSceneMouseEvent* event) = 0;
    virtual void mouseRelease(QGraphicsSceneMouseEvent* event) = 0;
    virtual void mouseDoubleClick(QGraphicsSceneMouseEvent* event) = 0;
    virtual void keyPress(QKeyEvent* event) = 0;
};

class ToolManager : public QObject {
    Q_OBJECT

public:
    explicit ToolManager(SchematicScene* scene = nullptr,
                         adapter::SimulationController* controller = nullptr,
                         QObject* parent = nullptr);
    ~ToolManager() override;

    void setScene(SchematicScene* scene);
    void setSimulationController(adapter::SimulationController* controller);

    [[nodiscard]] SchematicScene* scene() const noexcept { return scene_.data(); }
    [[nodiscard]] ToolMode currentMode() const noexcept { return current_mode_; }
    [[nodiscard]] ITool* currentTool() const noexcept { return current_tool_; }

    void registerTool(std::unique_ptr<ITool> tool);
    void setTool(ToolMode mode);
    bool setToolByName(const QString& tool_name);

    // Event forwarders called by SchematicScene
    void handleMousePress(QGraphicsSceneMouseEvent* event);
    void handleMouseMove(QGraphicsSceneMouseEvent* event);
    void handleMouseRelease(QGraphicsSceneMouseEvent* event);
    void handleMouseDoubleClick(QGraphicsSceneMouseEvent* event);
    void handleKeyPress(QKeyEvent* event);

signals:
    void toolChanged(ToolMode mode, const QString& tool_name);

private:
    void initializeDefaultTools();

    QPointer<SchematicScene> scene_{nullptr};
    adapter::SimulationController* controller_{nullptr};
    ToolMode current_mode_{ToolMode::Select};
    ITool* current_tool_{nullptr};
    std::unordered_map<ToolMode, std::unique_ptr<ITool>> tools_;
};

} // namespace logicpp::gui
