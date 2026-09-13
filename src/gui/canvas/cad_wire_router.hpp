#pragma once

#include <QObject>
#include <QPointF>
#include <vector>
#include "logicpp/gui/items/wire_item.hpp"

namespace logicpp::gui {

class SchematicScene;

enum class RouterOrientation {
    HorizontalFirst,
    VerticalFirst
};

class CadWireRouter : public QObject {
    Q_OBJECT

public:
    explicit CadWireRouter(SchematicScene* scene, QObject* parent = nullptr);
    ~CadWireRouter() override = default;

    [[nodiscard]] bool isRouting() const noexcept { return is_routing_; }
    [[nodiscard]] RouterOrientation orientation() const noexcept { return orientation_; }
    void toggleOrientation();
    void setOrientation(RouterOrientation orient);

    void startRouting(const QPointF& start_pos);
    void addWaypoint(const QPointF& pos);
    void updateCursor(const QPointF& pos);
    void commitRoute(const QPointF& end_pos);
    void cancelRouting();

    // Event handlers for both click-move-click and press-drag-release gestures
    bool handleMousePress(const QPointF& scene_pos);
    bool handleMouseMove(const QPointF& scene_pos);
    bool handleMouseRelease(const QPointF& scene_pos);
    bool handleKeyPress(int key);

    [[nodiscard]] std::vector<GraphicWireSegment> currentPreview() const;
    [[nodiscard]] const std::vector<QPointF>& waypoints() const noexcept { return waypoints_; }

signals:
    void routeUpdated();
    void routeCommitted(const std::vector<GraphicWireSegment>& segments,
                        const QPointF& start_pt, const QPointF& end_pt);
    void routeCancelled();

private:
    SchematicScene* scene_{nullptr};
    bool is_routing_{false};
    bool is_mouse_down_{false};
    QPointF current_cursor_;
    std::vector<QPointF> waypoints_;
    RouterOrientation orientation_{RouterOrientation::HorizontalFirst};

    std::vector<GraphicWireSegment> generateOrthogonalSegments(const QPointF& from, const QPointF& to,
                                                               RouterOrientation orient) const;
    QPointF snapPosition(const QPointF& pt) const;
};

} // namespace logicpp::gui
