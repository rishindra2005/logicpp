#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include <cmath>
#include <algorithm>

namespace logicpp::gui {

static inline QPointF snap_pt_10(const QPointF& pt) noexcept {
    qreal x = std::round(pt.x() / 10.0) * 10.0;
    qreal y = std::round(pt.y() / 10.0) * 10.0;
    return QPointF(x, y);
}

CadWireRouter::CadWireRouter(SchematicScene* scene, QObject* parent)
    : QObject(parent), scene_(scene) {}

void CadWireRouter::toggleOrientation() {
    orientation_ = (orientation_ == RouterOrientation::HorizontalFirst)
                       ? RouterOrientation::VerticalFirst
                       : RouterOrientation::HorizontalFirst;
    emit routeUpdated();
}

void CadWireRouter::setOrientation(RouterOrientation orient) {
    if (orientation_ != orient) {
        orientation_ = orient;
        emit routeUpdated();
    }
}

void CadWireRouter::startRouting(const QPointF& start_pos) {
    waypoints_.clear();
    QPointF snapped = snap_pt_10(start_pos);
    waypoints_.push_back(snapped);
    current_cursor_ = snapped;
    is_routing_ = true;
    emit routeUpdated();
}

void CadWireRouter::addWaypoint(const QPointF& pos) {
    if (!is_routing_) return;
    QPointF snapped = snap_pt_10(pos);
    if (!waypoints_.empty() && waypoints_.back() == snapped) return;

    // Expand orthogonal segments from last waypoint to snapped
    auto segs = generateOrthogonalSegments(waypoints_.back(), snapped, orientation_);
    if (!segs.empty()) {
        for (const auto& s : segs) {
            waypoints_.push_back(s.end);
        }
    } else {
        waypoints_.push_back(snapped);
    }
    current_cursor_ = snapped;
    emit routeUpdated();
}

void CadWireRouter::updateCursor(const QPointF& pos) {
    if (!is_routing_) return;
    current_cursor_ = snap_pt_10(pos);
    emit routeUpdated();
}

void CadWireRouter::commitRoute(const QPointF& end_pos) {
    if (!is_routing_) return;

    QPointF snapped = snap_pt_10(end_pos);
    std::vector<GraphicWireSegment> all_segments;

    if (!waypoints_.empty()) {
        QPointF last = waypoints_.front();
        for (size_t i = 1; i < waypoints_.size(); ++i) {
            if (last != waypoints_[i]) {
                all_segments.push_back(GraphicWireSegment{.start = last, .end = waypoints_[i]});
                last = waypoints_[i];
            }
        }
        auto final_segs = generateOrthogonalSegments(last, snapped, orientation_);
        for (const auto& s : final_segs) {
            if (s.start != s.end) {
                all_segments.push_back(s);
            }
        }
    }

    QPointF start_pt = waypoints_.empty() ? snapped : waypoints_.front();
    waypoints_.clear();
    is_routing_ = false;
    is_mouse_down_ = false;

    if (!all_segments.empty()) {
        emit routeCommitted(all_segments, start_pt, snapped);
    }
    emit routeUpdated();
}

void CadWireRouter::cancelRouting() {
    if (is_routing_) {
        waypoints_.clear();
        is_routing_ = false;
        is_mouse_down_ = false;
        emit routeCancelled();
        emit routeUpdated();
    }
}

bool CadWireRouter::handleMousePress(const QPointF& scene_pos) {
    is_mouse_down_ = true;
    if (!is_routing_) {
        startRouting(scene_pos);
        return true;
    } else {
        // Human interactive click: add intermediate corner
        addWaypoint(scene_pos);
        return true;
    }
}

bool CadWireRouter::handleMouseMove(const QPointF& scene_pos) {
    if (is_routing_) {
        updateCursor(scene_pos);
        return true;
    }
    return false;
}

bool CadWireRouter::handleMouseRelease(const QPointF& scene_pos) {
    if (!is_routing_) return false;
    is_mouse_down_ = false;

    QPointF snapped = snap_pt_10(scene_pos);
    if (!waypoints_.empty() && (waypoints_.front() != snapped || waypoints_.size() > 1)) {
        // Dragged to a different point: commit route immediately!
        commitRoute(snapped);
        return true;
    }
    return false;
}

bool CadWireRouter::handleKeyPress(int key) {
    if (key == Qt::Key_Escape) {
        cancelRouting();
        return true;
    }
    if (key == Qt::Key_Space) {
        toggleOrientation();
        return true;
    }
    return false;
}

std::vector<GraphicWireSegment> CadWireRouter::generateOrthogonalSegments(
    const QPointF& from, const QPointF& to, RouterOrientation orient) const {
    std::vector<GraphicWireSegment> result;
    if (from == to) return result;

    if (std::abs(from.x() - to.x()) < 1e-3 || std::abs(from.y() - to.y()) < 1e-3) {
        result.push_back(GraphicWireSegment{.start = from, .end = to});
        return result;
    }

    if (orient == RouterOrientation::HorizontalFirst) {
        QPointF corner(to.x(), from.y());
        result.push_back(GraphicWireSegment{.start = from, .end = corner});
        result.push_back(GraphicWireSegment{.start = corner, .end = to});
    } else {
        QPointF corner(from.x(), to.y());
        result.push_back(GraphicWireSegment{.start = from, .end = corner});
        result.push_back(GraphicWireSegment{.start = corner, .end = to});
    }
    return result;
}

std::vector<GraphicWireSegment> CadWireRouter::currentPreview() const {
    if (!is_routing_ || waypoints_.empty()) return {};

    std::vector<GraphicWireSegment> preview;
    QPointF last = waypoints_.front();
    for (size_t i = 1; i < waypoints_.size(); ++i) {
        preview.push_back(GraphicWireSegment{.start = last, .end = waypoints_[i]});
        last = waypoints_[i];
    }
    auto final_segs = generateOrthogonalSegments(last, current_cursor_, orientation_);
    for (const auto& s : final_segs) {
        preview.push_back(s);
    }
    return preview;
}

} // namespace logicpp::gui
