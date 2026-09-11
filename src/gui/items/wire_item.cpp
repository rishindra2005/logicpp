#include "logicpp/gui/items/wire_item.hpp"
#include <QPainter>
#include <QPainterPathStroker>
#include <cmath>
#include <algorithm>

namespace logicpp::gui {

WireItem::WireItem(uint32_t net_id, const QString& net_name, uint8_t bit_width, QGraphicsItem* parent)
    : QGraphicsItem(parent),
      net_id_(net_id),
      net_name_(net_name),
      bit_width_(bit_width),
      current_value_(bit_width, core::Logic4::Zero) {
    setFlags(QGraphicsItem::ItemIsSelectable);
    setZValue(5.0); // Render above background/grid, below solder dots
    color_ = computeWireColor();
}

void WireItem::setBitWidth(uint8_t width) {
    if (bit_width_ != width) {
        prepareGeometryChange();
        bit_width_ = width;
        current_value_ = core::LogicVector(bit_width_, core::Logic4::Zero);
        color_ = computeWireColor();
        update();
    }
}

qreal WireItem::penWidth() const noexcept {
    return (bit_width_ > 1) ? 3.0 : 1.0;
}

QColor WireItem::computeWireColor() const noexcept {
    if (is_uninitialized_) {
        return QColor("#FF8C00"); // Amber
    }
    if (current_value_.has_unknown()) {
        return QColor("#DC143C"); // Crimson Red
    }
    if (current_value_.has_hiz()) {
        return QColor("#1E90FF"); // Blue
    }
    if (current_value_.is_all_ones()) {
        return QColor("#00FF00"); // Bright Green
    }
    if (current_value_.is_zero()) {
        return QColor("#006400"); // Dark Green
    }
    return QColor("#00FF00"); // Mixed defined multi-bit bus
}

void WireItem::updateState(const core::LogicVector& val) {
    is_uninitialized_ = false;
    current_value_ = val;
    QColor new_col = computeWireColor();
    if (color_ != new_col) {
        color_ = new_col;
        update();
    }
}

void WireItem::updateState(const std::string& val_str) {
    if (val_str == "U" || val_str == "u") {
        is_uninitialized_ = true;
        current_value_ = core::LogicVector(bit_width_, core::Logic4::X);
        QColor new_col = computeWireColor();
        if (color_ != new_col) {
            color_ = new_col;
            update();
        }
        return;
    }
    is_uninitialized_ = false;
    if (val_str == "1") {
        updateState(core::LogicVector(bit_width_, core::Logic4::One));
    } else if (val_str == "0") {
        updateState(core::LogicVector(bit_width_, core::Logic4::Zero));
    } else if (val_str == "Z" || val_str == "z") {
        updateState(core::LogicVector(bit_width_, core::Logic4::Z));
    } else if (val_str == "X" || val_str == "x") {
        updateState(core::LogicVector(bit_width_, core::Logic4::X));
    } else {
        auto parsed = core::LogicVector::from_string(val_str);
        if (parsed) {
            updateState(*parsed);
        } else {
            updateState(core::LogicVector(bit_width_, core::Logic4::Zero));
        }
    }
}

void WireItem::addSegment(const QPointF& start, const QPointF& end) {
    addSegment(GraphicWireSegment{.start = start, .end = end});
}

void WireItem::addSegment(const GraphicWireSegment& seg) {
    if (seg.start == seg.end) return;
    for (const auto& s : segments_) {
        if (s == seg) return;
    }
    prepareGeometryChange();
    segments_.push_back(seg);
    update();
}

void WireItem::setSegments(const std::vector<GraphicWireSegment>& segs) {
    prepareGeometryChange();
    segments_ = segs;
    update();
}

void WireItem::clearSegments() {
    prepareGeometryChange();
    segments_.clear();
    update();
}

QRectF WireItem::boundingRect() const {
    if (segments_.empty()) return QRectF();
    qreal min_x = segments_[0].start.x();
    qreal max_x = min_x;
    qreal min_y = segments_[0].start.y();
    qreal max_y = min_y;

    for (const auto& s : segments_) {
        min_x = std::min({min_x, s.start.x(), s.end.x()});
        max_x = std::max({max_x, s.start.x(), s.end.x()});
        min_y = std::min({min_y, s.start.y(), s.end.y()});
        max_y = std::max({max_y, s.start.y(), s.end.y()});
    }

    qreal margin = 6.0;
    return QRectF(min_x - margin, min_y - margin,
                  max_x - min_x + 2 * margin, max_y - min_y + 2 * margin);
}

QPainterPath WireItem::shape() const {
    QPainterPath path;
    for (const auto& s : segments_) {
        path.moveTo(s.start);
        path.lineTo(s.end);
    }
    QPainterPathStroker stroker;
    stroker.setWidth(8.0); // 8px hit box envelope
    stroker.setCapStyle(Qt::RoundCap);
    stroker.setJoinStyle(Qt::RoundJoin);
    return stroker.createStroke(path);
}

void WireItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    if (segments_.empty()) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (isSelected()) {
        // Halo for selection
        QPen haloPen(QColor(0, 229, 255, 120), penWidth() + 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter->setPen(haloPen);
        for (const auto& s : segments_) {
            painter->drawLine(s.start, s.end);
        }
    }

    QPen pen(color_, penWidth(), Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin);
    painter->setPen(pen);
    for (const auto& s : segments_) {
        painter->drawLine(s.start, s.end);
    }

    painter->restore();
}

static bool point_on_segment(const QPointF& pt, const QPointF& a, const QPointF& b, qreal tol = 5.0) {
    qreal min_x = std::min(a.x(), b.x()) - tol;
    qreal max_x = std::max(a.x(), b.x()) + tol;
    qreal min_y = std::min(a.y(), b.y()) - tol;
    qreal max_y = std::max(a.y(), b.y()) + tol;

    if (pt.x() < min_x || pt.x() > max_x || pt.y() < min_y || pt.y() > max_y) {
        return false;
    }

    qreal dx = b.x() - a.x();
    qreal dy = b.y() - a.y();
    qreal len_sq = dx * dx + dy * dy;
    if (len_sq == 0.0) {
        return QLineF(pt, a).length() <= tol;
    }

    qreal t = ((pt.x() - a.x()) * dx + (pt.y() - a.y()) * dy) / len_sq;
    t = std::clamp(t, 0.0, 1.0);
    QPointF proj(a.x() + t * dx, a.y() + t * dy);
    return QLineF(pt, proj).length() <= tol;
}

bool WireItem::containsCoordinate(const QPointF& pt, qreal tolerance) const {
    return findSegmentIndex(pt, tolerance) != -1;
}

int WireItem::findSegmentIndex(const QPointF& pt, qreal tolerance) const {
    for (size_t i = 0; i < segments_.size(); ++i) {
        if (point_on_segment(pt, segments_[i].start, segments_[i].end, tolerance)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool WireItem::splitSegmentAt(const QPointF& pt) {
    int idx = findSegmentIndex(pt, 4.0);
    if (idx == -1) return false;

    GraphicWireSegment orig = segments_[static_cast<size_t>(idx)];
    // If pt is already an endpoint, no need to split
    if ((std::abs(orig.start.x() - pt.x()) < 1e-3 && std::abs(orig.start.y() - pt.y()) < 1e-3) ||
        (std::abs(orig.end.x() - pt.x()) < 1e-3 && std::abs(orig.end.y() - pt.y()) < 1e-3)) {
        return false;
    }

    prepareGeometryChange();
    segments_.erase(segments_.begin() + idx);
    segments_.push_back(GraphicWireSegment{.start = orig.start, .end = pt});
    segments_.push_back(GraphicWireSegment{.start = pt, .end = orig.end});
    update();
    return true;
}

} // namespace logicpp::gui
