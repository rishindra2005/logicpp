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

QPointF CadWireRouter::snapPosition(const QPointF& pt) const {
    if (scene_) {
        qreal best_pin_dist = 15.0;
        QPointF best_pin_pt;
        bool found_pin = false;

        for (const auto* comp : scene_->components()) {
            for (const auto& pin : comp->pins()) {
                QPointF p_pos = comp->pinScenePos(pin.pin_index);
                qreal d = QLineF(pt, p_pos).length();
                if (d <= best_pin_dist) {
                    best_pin_dist = d;
                    best_pin_pt = p_pos;
                    found_pin = true;
                }
            }
        }
        if (found_pin) {
            return best_pin_pt;
        }

        // Snap to existing wire endpoints or vertices
        qreal best_wire_dist = 12.0;
        QPointF best_wire_pt;
        bool found_wire = false;
        for (const auto* wire : scene_->wires()) {
            for (const auto& seg : wire->segments()) {
                qreal d1 = QLineF(pt, seg.start).length();
                if (d1 <= best_wire_dist) {
                    best_wire_dist = d1;
                    best_wire_pt = seg.start;
                    found_wire = true;
                }
                qreal d2 = QLineF(pt, seg.end).length();
                if (d2 <= best_wire_dist) {
                    best_wire_dist = d2;
                    best_wire_pt = seg.end;
                    found_wire = true;
                }
            }
        }
        if (found_wire) {
            return best_wire_pt;
        }
    }
    return snap_pt_10(pt);
}

void CadWireRouter::startRouting(const QPointF& start_pos) {
    waypoints_.clear();
    QPointF snapped = snapPosition(start_pos);
    waypoints_.push_back(snapped);
    current_cursor_ = snapped;
    is_routing_ = true;
    emit routeUpdated();
}

void CadWireRouter::addWaypoint(const QPointF& pos) {
    if (!is_routing_) return;
    QPointF snapped = snapPosition(pos);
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
    current_cursor_ = snapPosition(pos);

    if (scene_) {
        for (auto* comp : scene_->components()) {
            int hovered_idx = -1;
            for (const auto& pin : comp->pins()) {
                QPointF p_pos = comp->pinScenePos(pin.pin_index);
                if (QLineF(current_cursor_, p_pos).length() <= 4.0) {
                    hovered_idx = static_cast<int>(pin.pin_index);
                    break;
                }
            }
            comp->setHoveredPin(hovered_idx);
        }
    }

    emit routeUpdated();
}

void CadWireRouter::commitRoute(const QPointF& end_pos) {
    if (!is_routing_) return;

    QPointF snapped = snapPosition(end_pos);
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

    if (scene_) {
        for (auto* comp : scene_->components()) {
            comp->setHoveredPin(-1);
        }
    }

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
        if (scene_) {
            for (auto* comp : scene_->components()) {
                comp->setHoveredPin(-1);
            }
        }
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

    QPointF snapped = snapPosition(scene_pos);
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
