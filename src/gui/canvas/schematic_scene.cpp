#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include <QPainter>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <cmath>
#include <algorithm>

namespace logicpp::gui {

static inline int64_t coord_key(const QPointF& pt) noexcept {
    int32_t gx = static_cast<int32_t>(std::round(pt.x() / 10.0));
    int32_t gy = static_cast<int32_t>(std::round(pt.y() / 10.0));
    return (static_cast<int64_t>(gx) << 32) | (static_cast<int64_t>(gy) & 0xFFFFFFFFLL);
}

static inline QPointF coord_from_key(int64_t key) noexcept {
    int32_t gx = static_cast<int32_t>(key >> 32);
    int32_t gy = static_cast<int32_t>(key & 0xFFFFFFFFLL);
    return QPointF(gx * 10.0, gy * 10.0);
}

QPointF SchematicScene::snapToGrid(const QPointF& pt, qreal grid_size) noexcept {
    qreal x = std::round(pt.x() / grid_size) * grid_size;
    qreal y = std::round(pt.y() / grid_size) * grid_size;
    return QPointF(x, y);
}

SchematicScene::SchematicScene(QObject* parent)
    : QGraphicsScene(parent),
      fallback_netlist_(std::make_unique<core::Netlist>()) {
    initialize();
}

SchematicScene::SchematicScene(std::shared_ptr<core::SimulationEngine> engine, QObject* parent)
    : QGraphicsScene(parent),
      engine_(std::move(engine)),
      fallback_netlist_(std::make_unique<core::Netlist>()) {
    initialize();
}

void SchematicScene::initialize() {
    setSceneRect(0, 0, 5000, 5000);
    router_ = new CadWireRouter(this, this);

    connect(router_, &CadWireRouter::routeUpdated, this, [this]() {
        update();
    });

    connect(router_, &CadWireRouter::routeCommitted, this,
            &SchematicScene::addWireRoute);
}

SchematicScene::~SchematicScene() {
    disconnect();
    if (tool_manager_) {
        if (tool_manager_->scene() == this) {
            tool_manager_->setScene(nullptr);
        }
        tool_manager_ = nullptr;
    }
    clearAll();
}

void SchematicScene::setEngine(std::shared_ptr<core::SimulationEngine> engine) {
    engine_ = std::move(engine);
}

core::Netlist& SchematicScene::netlist() noexcept {
    return engine_ ? engine_->netlist() : *fallback_netlist_;
}

const core::Netlist& SchematicScene::netlist() const noexcept {
    return engine_ ? engine_->netlist() : *fallback_netlist_;
}

ToolManager* SchematicScene::toolManager() const noexcept {
    return tool_manager_.data();
}

void SchematicScene::setToolManager(ToolManager* tm) {
    tool_manager_ = tm;
}

void SchematicScene::addComponentItem(ComponentItem* item) {
    if (!item) return;
    components_.push_back(item);
    addItem(item);
    connect(item, &ComponentItem::componentMoved, this, &SchematicScene::onComponentMoved);
    connect(item, &ComponentItem::componentMovedWithDelta, this, &SchematicScene::onComponentMovedWithDelta);
    updateSolderDots();
}

void SchematicScene::removeComponentItem(ComponentItem* item) {
    if (!item) return;
    auto it = std::find(components_.begin(), components_.end(), item);
    if (it != components_.end()) {
        components_.erase(it);
        removeItem(item);
        updateSolderDots();
    }
}

ComponentItem* SchematicScene::findComponent(uint32_t id) const {
    for (auto* comp : components_) {
        if (comp->componentId() == id) return comp;
    }
    return nullptr;
}

ComponentItem* SchematicScene::findComponentByName(const QString& name) const {
    for (auto* comp : components_) {
        if (comp->instanceName() == name) return comp;
    }
    return nullptr;
}

std::vector<ComponentItem*> SchematicScene::components() const {
    return components_;
}

void SchematicScene::addWireItem(WireItem* item) {
    if (!item) return;
    wires_.push_back(item);
    addItem(item);
    updateSolderDots();
}

void SchematicScene::removeWireItem(WireItem* item) {
    if (!item) return;
    auto it = std::find(wires_.begin(), wires_.end(), item);
    if (it != wires_.end()) {
        wires_.erase(it);
        removeItem(item);
        updateSolderDots();
    }
}

WireItem* SchematicScene::findWire(uint32_t net_id) const {
    for (auto* w : wires_) {
        if (w->netId() == net_id) return w;
    }
    return nullptr;
}

WireItem* SchematicScene::findWireByName(const QString& name) const {
    for (auto* w : wires_) {
        if (w->netName() == name) return w;
    }
    return nullptr;
}

WireItem* SchematicScene::findWireAt(const QPointF& scene_pos, qreal tol) const {
    for (auto* w : wires_) {
        if (w->containsCoordinate(scene_pos, tol)) return w;
    }
    return nullptr;
}

std::vector<WireItem*> SchematicScene::wires() const {
    return wires_;
}

void SchematicScene::addWireRoute(const std::vector<GraphicWireSegment>& segs,
                                  const QPointF& start_pt, const QPointF& end_pt) {
    if (segs.empty()) return;

    // Check if start or end taps into an existing wire
    WireItem* start_wire = findWireAt(start_pt, 4.0);
    WireItem* end_wire = findWireAt(end_pt, 4.0);

    WireItem* target_wire = start_wire ? start_wire : (end_wire ? end_wire : nullptr);

    // If both start and end touch distinct existing wires, merge end_wire into start_wire
    if (start_wire && end_wire && start_wire != end_wire) {
        target_wire = start_wire;
        uint32_t keep_net_id = start_wire->netId();
        uint32_t remove_net_id = end_wire->netId();

        for (const auto& s : end_wire->segments()) {
            start_wire->addSegment(s);
        }

        // Migrate connected pins from remove_net_id to keep_net_id
        for (auto& pin : netlist().pins()) {
            if (pin.connected_net == remove_net_id) {
                netlist().connect_pin_to_net(pin.id, keep_net_id);
            }
        }

        removeWireItem(end_wire);
        delete end_wire;
        end_wire = nullptr;
    }

    if (!target_wire) {
        // Create new WireItem
        uint32_t net_id = std::max(next_net_id_++, static_cast<uint32_t>(netlist().nets().size()));
        next_net_id_ = net_id + 1;
        while (netlist().nets().size() <= net_id) {
            uint32_t nid = static_cast<uint32_t>(netlist().nets().size());
            QString nname = QString("net_%1").arg(nid);
            netlist().create_net(nname.toStdString(), 1);
        }
        QString name = QString("net_%1").arg(net_id);
        target_wire = new WireItem(net_id, name, 1);
        addWireItem(target_wire);
    } else {
        while (netlist().nets().size() <= target_wire->netId()) {
            uint32_t nid = static_cast<uint32_t>(netlist().nets().size());
            QString nname = QString("net_%1").arg(nid);
            netlist().create_net(nname.toStdString(), target_wire->bitWidth());
        }
    }

    // Split any existing segments tapped at start_pt or end_pt
    if (start_wire) {
        start_wire->splitSegmentAt(start_pt);
    }
    if (end_wire) {
        end_wire->splitSegmentAt(end_pt);
    } else if (target_wire) {
        target_wire->splitSegmentAt(start_pt);
        target_wire->splitSegmentAt(end_pt);
    }

    // Add all new segments to target_wire
    for (const auto& s : segs) {
        target_wire->addSegment(s);
    }

    // Helper to connect pin at a given position to net
    auto connectPinAt = [&](const QPointF& pt, uint32_t net_id) {
        for (auto* comp_item : components_) {
            int pin_idx = comp_item->findPinAtScenePos(pt, 12.0);
            if (pin_idx >= 0) {
                uint32_t comp_id = comp_item->componentId();
                auto* comp = netlist().get_component(comp_id);
                if (comp && static_cast<size_t>(pin_idx) < comp->pin_count()) {
                    core::PinId pid = comp->pin_id(static_cast<uint16_t>(pin_idx));
                    while (netlist().nets().size() <= net_id) {
                        uint32_t nid = static_cast<uint32_t>(netlist().nets().size());
                        netlist().create_net(QString("net_%1").arg(nid).toStdString(), 1);
                    }
                    netlist().connect_pin_to_net(pid, net_id);
                }
            }
        }
    };

    // Check pins at start_pt and end_pt, and all segment vertices
    connectPinAt(start_pt, target_wire->netId());
    connectPinAt(end_pt, target_wire->netId());
    for (const auto& s : segs) {
        connectPinAt(s.start, target_wire->netId());
        connectPinAt(s.end, target_wire->netId());
    }

    netlist().elaborate();
    if (engine_) {
        engine_->elaborate();
    }

    updateSolderDots();
}

void SchematicScene::updateSolderDots() {
    // Collect degree per 10px coordinate
    struct NodeDegree {
        int seg_count{0};
        int pin_count{0};
        uint32_t net_id{0};
    };

    std::unordered_map<int64_t, NodeDegree> degrees;

    for (auto* wire : wires_) {
        for (const auto& s : wire->segments()) {
            int64_t k1 = coord_key(s.start);
            int64_t k2 = coord_key(s.end);
            degrees[k1].seg_count++;
            degrees[k1].net_id = wire->netId();
            degrees[k2].seg_count++;
            degrees[k2].net_id = wire->netId();
        }
    }

    for (auto* comp : components_) {
        for (const auto& pin : comp->pins()) {
            QPointF p_pos = comp->pinScenePos(pin.pin_index);
            int64_t k = coord_key(p_pos);
            degrees[k].pin_count++;
        }
    }

    // Existing dots map
    std::unordered_map<int64_t, SolderDotItem*> existing_dots;
    for (auto* dot : solder_dots_) {
        existing_dots[coord_key(dot->position())] = dot;
    }

    std::vector<SolderDotItem*> updated_dots;

    for (const auto& [k, node] : degrees) {
        int total_degree = node.seg_count + node.pin_count;
        if (total_degree >= 3) {
            // Must have a solder dot
            auto it = existing_dots.find(k);
            if (it != existing_dots.end()) {
                updated_dots.push_back(it->second);
                existing_dots.erase(it);
            } else {
                QPointF pos = coord_from_key(k);
                auto* new_dot = new SolderDotItem(pos, node.net_id);
                addItem(new_dot);
                // Synchronize color if wire exists
                WireItem* w = findWire(node.net_id);
                if (w) {
                    new_dot->setColor(w->computeWireColor());
                }
                updated_dots.push_back(new_dot);
            }
        }
    }

    // Remove any leftover dots that now have degree < 3
    for (auto& [k, dot] : existing_dots) {
        removeItem(dot);
        delete dot;
    }

    solder_dots_ = std::move(updated_dots);
    update();
}

bool SchematicScene::hasSolderDotAt(const QPointF& pos, qreal tol) const {
    for (auto* dot : solder_dots_) {
        if (QLineF(dot->position(), pos).length() <= tol) {
            return true;
        }
    }
    return false;
}

std::vector<SolderDotItem*> SchematicScene::solderDots() const {
    return solder_dots_;
}

void SchematicScene::onNetStateChanged(uint32_t net_id, const core::LogicVector& val) {
    WireItem* wire = findWire(net_id);
    if (wire) {
        wire->updateState(val);
        QColor col = wire->computeWireColor();
        // Update connected solder dots
        for (auto* dot : solder_dots_) {
            if (dot->netId() == net_id) {
                dot->setColor(col);
            }
        }
    }
    update();
}

void SchematicScene::onComponentMoved(ComponentItem*) {
    updateSolderDots();
    update();
}

void SchematicScene::onComponentMovedWithDelta(ComponentItem* comp, const QPointF& delta) {
    if (!comp || (std::abs(delta.x()) < 1e-4 && std::abs(delta.y()) < 1e-4)) return;

    // For each pin on this component, find where it was before the move
    std::vector<QPointF> old_pin_positions;
    old_pin_positions.reserve(comp->pins().size());
    for (const auto& pin : comp->pins()) {
        old_pin_positions.push_back(comp->pinScenePos(pin.pin_index) - delta);
    }

    for (auto* wire : wires_) {
        bool wire_modified = false;
        auto segs = wire->segments();
        for (auto& seg : segs) {
            for (const auto& old_pin : old_pin_positions) {
                if (QLineF(seg.start, old_pin).length() <= 4.0) {
                    seg.start += delta;
                    wire_modified = true;
                }
                if (QLineF(seg.end, old_pin).length() <= 4.0) {
                    seg.end += delta;
                    wire_modified = true;
                }
            }
        }
        if (wire_modified) {
            wire->setSegments(segs);
        }
    }

    updateSolderDots();
    update();
}

void SchematicScene::clearAll() {
    for (auto* dot : solder_dots_) {
        removeItem(dot);
        delete dot;
    }
    solder_dots_.clear();

    for (auto* w : wires_) {
        removeItem(w);
        delete w;
    }
    wires_.clear();

    for (auto* c : components_) {
        removeItem(c);
        delete c;
    }
    components_.clear();

    if (engine_) {
        engine_->netlist().clear();
    } else if (fallback_netlist_) {
        fallback_netlist_->clear();
    }
    next_net_id_ = 1;
    clear();
}

void SchematicScene::drawBackground(QPainter* painter, const QRectF& rect) {
    painter->save();
    // Fill background
    QColor bgColor = dark_mode_ ? QColor(30, 30, 30) : QColor(250, 250, 250);
    painter->fillRect(rect, bgColor);

    // Minor & Major dot grid
    QColor minorColor = dark_mode_ ? QColor(60, 60, 60) : QColor(210, 210, 210);
    QColor majorColor = dark_mode_ ? QColor(100, 100, 100) : QColor(160, 160, 160);

    qreal left = std::floor(rect.left() / 10.0) * 10.0;
    qreal top = std::floor(rect.top() / 10.0) * 10.0;
    qreal right = rect.right();
    qreal bottom = rect.bottom();

    std::vector<QPointF> minor_points;
    std::vector<QPointF> major_points;

    for (qreal x = left; x <= right; x += 10.0) {
        bool major_x = (static_cast<int>(std::round(x)) % 50 == 0);
        for (qreal y = top; y <= bottom; y += 10.0) {
            bool major_y = (static_cast<int>(std::round(y)) % 50 == 0);
            if (major_x && major_y) {
                major_points.emplace_back(x, y);
            } else {
                minor_points.emplace_back(x, y);
            }
        }
    }

    painter->setPen(QPen(minorColor, 1.0));
    painter->drawPoints(minor_points.data(), static_cast<int>(minor_points.size()));

    painter->setPen(QPen(majorColor, 2.0));
    painter->drawPoints(major_points.data(), static_cast<int>(major_points.size()));

    painter->restore();
}

void SchematicScene::drawForeground(QPainter* painter, const QRectF&) {
    if (router_ && router_->isRouting()) {
        auto preview = router_->currentPreview();
        if (!preview.empty()) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(0, 229, 255, 200), 1.5, Qt::DashLine));
            for (const auto& s : preview) {
                painter->drawLine(s.start, s.end);
            }
            painter->restore();
        }
    }
}

void SchematicScene::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (tool_manager_) {
        tool_manager_->handleMousePress(event);
        if (event->isAccepted()) return;
    }
    QGraphicsScene::mousePressEvent(event);
}

void SchematicScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    if (tool_manager_) {
        tool_manager_->handleMouseMove(event);
        if (event->isAccepted()) return;
    }
    QGraphicsScene::mouseMoveEvent(event);
}

void SchematicScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (tool_manager_) {
        tool_manager_->handleMouseRelease(event);
        if (event->isAccepted()) return;
    }
    QGraphicsScene::mouseReleaseEvent(event);
}

void SchematicScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) {
    if (tool_manager_) {
        tool_manager_->handleMouseDoubleClick(event);
        if (event->isAccepted()) return;
    }
    QGraphicsScene::mouseDoubleClickEvent(event);
}

void SchematicScene::keyPressEvent(QKeyEvent* event) {
    if (tool_manager_) {
        tool_manager_->handleKeyPress(event);
        if (event->isAccepted()) return;
    }
    QGraphicsScene::keyPressEvent(event);
}

} // namespace logicpp::gui
