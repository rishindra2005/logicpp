#pragma once

#include <QGraphicsScene>
#include <QColor>
#include <QPointF>
#include <QPointer>
#include <vector>
#include <unordered_map>
#include <memory>

#include "logicpp/core/types.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"

namespace logicpp::gui {

class CadWireRouter;
class ToolManager;

class SchematicScene : public QGraphicsScene {
    Q_OBJECT

public:
    explicit SchematicScene(QObject* parent = nullptr);
    explicit SchematicScene(std::shared_ptr<core::SimulationEngine> engine, QObject* parent = nullptr);
    ~SchematicScene() override;

    [[nodiscard]] std::shared_ptr<core::SimulationEngine> engine() const noexcept { return engine_; }
    void setEngine(std::shared_ptr<core::SimulationEngine> engine);

    [[nodiscard]] core::Netlist& netlist() noexcept;
    [[nodiscard]] const core::Netlist& netlist() const noexcept;

    [[nodiscard]] CadWireRouter* router() const noexcept { return router_; }
    [[nodiscard]] ToolManager* toolManager() const noexcept;
    void setToolManager(ToolManager* tm);

    // Component Management
    void addComponentItem(ComponentItem* item);
    void removeComponentItem(ComponentItem* item);
    [[nodiscard]] ComponentItem* findComponent(uint32_t id) const;
    [[nodiscard]] ComponentItem* findComponentByName(const QString& name) const;
    [[nodiscard]] std::vector<ComponentItem*> components() const;

    // Wire Management
    void addWireItem(WireItem* item);
    void removeWireItem(WireItem* item);
    [[nodiscard]] WireItem* findWire(uint32_t net_id) const;
    [[nodiscard]] WireItem* findWireByName(const QString& name) const;
    [[nodiscard]] WireItem* findWireAt(const QPointF& scene_pos, qreal tol = 5.0) const;
    [[nodiscard]] std::vector<WireItem*> wires() const;

    // Solder Dots Management
    void updateSolderDots();
    [[nodiscard]] bool hasSolderDotAt(const QPointF& pos, qreal tol = 4.0) const;
    [[nodiscard]] std::vector<SolderDotItem*> solderDots() const;

    // Wire Routing Integration
    void addWireRoute(const std::vector<GraphicWireSegment>& segs,
                      const QPointF& start_pt, const QPointF& end_pt);

    // Grid Snapping
    static QPointF snapToGrid(const QPointF& pt, qreal grid_size = 10.0) noexcept;

    // Clear Scene and Netlist
    void clearAll();
    [[nodiscard]] uint32_t nextNetId() const noexcept { return next_net_id_; }
    void setNextNetId(uint32_t id) noexcept { next_net_id_ = id; }

public slots:
    void onNetStateChanged(uint32_t net_id, const core::LogicVector& val);
    void onComponentMoved(ComponentItem* item);
    void onComponentMovedWithDelta(ComponentItem* comp, const QPointF& delta);

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void drawForeground(QPainter* painter, const QRectF& rect) override;

    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void initialize();

    std::shared_ptr<core::SimulationEngine> engine_;
    std::unique_ptr<core::Netlist> fallback_netlist_;
    CadWireRouter* router_{nullptr};
    QPointer<ToolManager> tool_manager_{nullptr};

    std::vector<ComponentItem*> components_;
    std::vector<WireItem*> wires_;
    std::vector<SolderDotItem*> solder_dots_;

    bool dark_mode_{true};
    uint32_t next_net_id_{1};
};

} // namespace logicpp::gui
