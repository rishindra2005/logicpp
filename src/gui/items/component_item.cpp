#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/symbol_renderer.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include <QPainter>
#include <cmath>
#include <algorithm>

namespace logicpp::gui {

static inline qreal snap_coord(qreal val, qreal grid = 10.0) noexcept {
    return std::round(val / grid) * grid;
}

static inline QPointF snap_pt(const QPointF& pt, qreal grid = 10.0) noexcept {
    return QPointF(snap_coord(pt.x(), grid), snap_coord(pt.y(), grid));
}

ComponentItem::ComponentItem(uint32_t id, const QString& type_name, const QString& name, QGraphicsItem* parent)
    : QGraphicsObject(parent),
      component_id_(id),
      type_name_(type_name),
      instance_name_(name.isEmpty() ? QString("%1_%2").arg(type_name).arg(id) : name) {
    setFlags(QGraphicsItem::ItemIsSelectable |
             QGraphicsItem::ItemIsMovable |
             QGraphicsItem::ItemSendsGeometryChanges);
    setZValue(2.0);
    setupGeometry();
    updateDefaultPins();
}

void ComponentItem::setInstanceName(const QString& name) {
    if (instance_name_ != name) {
        instance_name_ = name;
        update();
        emit componentModified(this);
    }
}

void ComponentItem::setRotationAngle(int degrees) {
    int normalized = ((degrees % 360) + 360) % 360;
    // Snap to closest 90
    int snapped = static_cast<int>(std::round(normalized / 90.0)) * 90 % 360;
    if (rotation_deg_ != snapped) {
        prepareGeometryChange();
        rotation_deg_ = snapped;
        setRotation(rotation_deg_);
        update();
        emit componentModified(this);
    }
}

void ComponentItem::setProperty(const std::string& key, const std::string& val) {
    properties_[key] = val;
    emit componentModified(this);
}

QString ComponentItem::getProperty(const std::string& key, const QString& default_val) const {
    auto it = properties_.find(key);
    return (it != properties_.end()) ? QString::fromStdString(it->second) : default_val;
}

void ComponentItem::setupGeometry() {
    if (type_name_ == "InputPin" || type_name_ == "OutputPin") {
        body_rect_ = QRectF(-20, -10, 40, 20);
    } else if (type_name_ == "AndGate" || type_name_ == "OrGate" || type_name_ == "XorGate" ||
               type_name_ == "NandGate" || type_name_ == "NorGate" || type_name_ == "XnorGate") {
        body_rect_ = QRectF(-20, -20, 60, 40);
    } else if (type_name_ == "NotGate" || type_name_ == "BufferGate" || type_name_ == "TriStateBuffer") {
        body_rect_ = QRectF(-20, -15, 40, 30);
    } else if (type_name_ == "Multiplexer" || type_name_ == "Demultiplexer") {
        body_rect_ = QRectF(-20, -30, 40, 60);
    } else if (type_name_ == "Alu") {
        body_rect_ = QRectF(-30, -30, 60, 60);
    } else if (type_name_ == "Led") {
        body_rect_ = QRectF(-15, -15, 30, 30);
    } else if (type_name_ == "PushButton" || type_name_ == "ToggleSwitch") {
        body_rect_ = QRectF(-20, -15, 40, 30);
    } else if (type_name_ == "SevenSegmentDisplay" || type_name_ == "HexDigitDisplay") {
        body_rect_ = QRectF(-25, -35, 50, 70);
    } else if (type_name_ == "VerilogComponent") {
        body_rect_ = QRectF(-50, -40, 100, 80);
    } else {
        body_rect_ = QRectF(-30, -20, 60, 40);
    }
}

void ComponentItem::clearPins() {
    prepareGeometryChange();
    pins_.clear();
    update();
}

void ComponentItem::addPin(uint16_t pin_idx, const QString& name, core::PinDirection dir,
                          const QPointF& rel_pos, uint8_t bit_width, bool inverted) {
    prepareGeometryChange();
    // Enforce 10px snapping
    QPointF snapped = snap_pt(rel_pos, 10.0);
    pins_.push_back(PinTerminal{
        .pin_index = pin_idx,
        .name = name,
        .direction = dir,
        .rel_pos = snapped,
        .bit_width = bit_width,
        .is_inverted = inverted
    });
    update();
}

void ComponentItem::setPinRelPos(uint16_t pin_idx, const QPointF& rel_pos) {
    prepareGeometryChange();
    QPointF snapped = snap_pt(rel_pos, 10.0);
    for (auto& pin : pins_) {
        if (pin.pin_index == pin_idx) {
            pin.rel_pos = snapped;
            break;
        }
    }
    update();
}

void ComponentItem::updateDefaultPins() {
    clearPins();

    if (type_name_ == "InputPin") {
        addPin(0, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "OutputPin") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
    } else if (type_name_ == "NotGate") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "BufferGate") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "TriStateBuffer") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "enable", core::PinDirection::Input, QPointF(0, 10));
        addPin(2, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "AndGate" || type_name_ == "NandGate" ||
               type_name_ == "OrGate" || type_name_ == "NorGate" ||
               type_name_ == "XorGate" || type_name_ == "XnorGate") {
        addPin(0, "in0", core::PinDirection::Input, QPointF(-20, -10));
        addPin(1, "in1", core::PinDirection::Input, QPointF(-20, 10));
        addPin(2, "out", core::PinDirection::Output, QPointF(40, 0));
    } else if (type_name_ == "Multiplexer") {
        addPin(0, "d0", core::PinDirection::Input, QPointF(-20, -10));
        addPin(1, "d1", core::PinDirection::Input, QPointF(-20, 10));
        addPin(2, "sel", core::PinDirection::Input, QPointF(0, 20));
        addPin(3, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "Demultiplexer") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "sel", core::PinDirection::Input, QPointF(0, 20));
        addPin(2, "y0", core::PinDirection::Output, QPointF(20, -10));
        addPin(3, "y1", core::PinDirection::Output, QPointF(20, 10));
    } else if (type_name_ == "Adder" || type_name_ == "Subtractor" || type_name_ == "Multiplier") {
        addPin(0, "a", core::PinDirection::Input, QPointF(-30, -10));
        addPin(1, "b", core::PinDirection::Input, QPointF(-30, 10));
        addPin(2, "out", core::PinDirection::Output, QPointF(30, 0));
    } else if (type_name_ == "DFlipFlop") {
        addPin(0, "d", core::PinDirection::Input, QPointF(-30, -10));
        addPin(1, "clk", core::PinDirection::Input, QPointF(-30, 10));
        addPin(2, "q", core::PinDirection::Output, QPointF(30, -10));
        addPin(3, "qn", core::PinDirection::Output, QPointF(30, 10));
    } else if (type_name_ == "Led") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-10, 0));
    } else if (type_name_ == "PushButton" || type_name_ == "ToggleSwitch") {
        addPin(0, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "HexDigitDisplay") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, -10), 4);
        addPin(1, "dp", core::PinDirection::Input, QPointF(-20, 10), 1);
    } else if (type_name_ == "SevenSegmentDisplay") {
        addPin(0, "a", core::PinDirection::Input, QPointF(-20, -30), 1);
        addPin(1, "b", core::PinDirection::Input, QPointF(-20, -20), 1);
        addPin(2, "c", core::PinDirection::Input, QPointF(-20, -10), 1);
        addPin(3, "d", core::PinDirection::Input, QPointF(-20, 0), 1);
        addPin(4, "e", core::PinDirection::Input, QPointF(-20, 10), 1);
        addPin(5, "f", core::PinDirection::Input, QPointF(-20, 20), 1);
        addPin(6, "g", core::PinDirection::Input, QPointF(-20, 30), 1);
        addPin(7, "dp", core::PinDirection::Input, QPointF(20, 30), 1);
    } else if (type_name_ == "ClockGenerator" || type_name_ == "Clock") {
        addPin(0, "clk", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "VCC") {
        addPin(0, "vcc", core::PinDirection::Output, QPointF(0, 10));
    } else if (type_name_ == "GND") {
        addPin(0, "gnd", core::PinDirection::Output, QPointF(0, -10));
    } else {
        // Generic 2-in 1-out
        addPin(0, "in0", core::PinDirection::Input, QPointF(-30, -10));
        addPin(1, "in1", core::PinDirection::Input, QPointF(-30, 10));
        addPin(2, "out", core::PinDirection::Output, QPointF(30, 0));
    }
}

QPointF ComponentItem::rotatePoint(const QPointF& pt) const {
    qreal rad = rotation_deg_ * M_PI / 180.0;
    qreal cos_a = std::cos(rad);
    qreal sin_a = std::sin(rad);
    return QPointF(pt.x() * cos_a - pt.y() * sin_a,
                   pt.x() * sin_a + pt.y() * cos_a);
}

QPointF ComponentItem::pinRelPos(uint16_t pin_idx) const {
    for (const auto& pin : pins_) {
        if (pin.pin_index == pin_idx) {
            return pin.rel_pos;
        }
    }
    return QPointF(0, 0);
}

QPointF ComponentItem::pinScenePos(uint16_t pin_idx) const {
    return scenePos() + rotatePoint(pinRelPos(pin_idx));
}

int ComponentItem::findPinAtScenePos(const QPointF& scene_pos, qreal tolerance) const {
    for (size_t i = 0; i < pins_.size(); ++i) {
        QPointF p_scene = pinScenePos(pins_[i].pin_index);
        if (QLineF(scene_pos, p_scene).length() <= tolerance) {
            return static_cast<int>(pins_[i].pin_index);
        }
    }
    return -1;
}

void ComponentItem::setDisplayState(const core::LogicVector& state) {
    display_state_ = state;
    update();
}

void ComponentItem::setActive(bool active) {
    if (is_active_ != active) {
        is_active_ = active;
        update();
        emit componentModified(this);
    }
}

void ComponentItem::toggleActive() {
    setActive(!is_active_);
}

QRectF ComponentItem::boundingRect() const {
    QRectF r = body_rect_;
    for (const auto& pin : pins_) {
        r = r.united(QRectF(pin.rel_pos.x() - 6, pin.rel_pos.y() - 6, 12, 12));
    }
    return r.adjusted(-4, -4, 4, 4);
}

QPainterPath ComponentItem::shape() const {
    QPainterPath path;
    path.addRect(body_rect_);
    return path;
}

void ComponentItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    painter->save();

    // Draw Selection Box
    if (isSelected()) {
        painter->setPen(QPen(QColor(0, 180, 255, 180), 1.5, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(boundingRect().adjusted(1, 1, -1, -1));
    }

    // Draw Component Body via SymbolRenderer
    if (type_name_ == "AndGate" || type_name_ == "NandGate" ||
        type_name_ == "OrGate" || type_name_ == "NorGate" ||
        type_name_ == "XorGate" || type_name_ == "XnorGate" ||
        type_name_ == "NotGate" || type_name_ == "BufferGate" || type_name_ == "TriStateBuffer") {
        bool inv_out = (type_name_ == "NandGate" || type_name_ == "NorGate" ||
                        type_name_ == "XnorGate" || type_name_ == "NotGate");
        SymbolRenderer::drawGate(painter, type_name_, body_rect_, inv_out);
    } else if (type_name_ == "Multiplexer" || type_name_ == "Demultiplexer" ||
               type_name_ == "BinaryDecoder" || type_name_ == "PriorityEncoder" ||
               type_name_ == "BitSelector") {
        SymbolRenderer::drawPlexer(painter, type_name_, body_rect_, instance_name_);
    } else if (type_name_ == "Adder" || type_name_ == "Subtractor" ||
               type_name_ == "Multiplier" || type_name_ == "Divider" ||
               type_name_ == "Negator" || type_name_ == "Comparator" ||
               type_name_ == "Shifter") {
        SymbolRenderer::drawArithmetic(painter, type_name_, body_rect_);
    } else if (type_name_ == "DFlipFlop" || type_name_ == "TFlipFlop" ||
               type_name_ == "JKFlipFlop" || type_name_ == "SRFlipFlop" ||
               type_name_ == "Register" || type_name_ == "ShiftRegister" ||
               type_name_ == "BinaryCounter") {
        SymbolRenderer::drawSequential(painter, type_name_, body_rect_, instance_name_);
    } else if (type_name_ == "RAM" || type_name_ == "ROM") {
        SymbolRenderer::drawMemory(painter, type_name_, body_rect_, instance_name_);
    } else if (type_name_ == "Alu" || type_name_ == "RegisterFile" ||
               type_name_ == "MemoryBusController" || type_name_ == "ProgramCounterSequencer") {
        SymbolRenderer::drawMicroarch(painter, type_name_, body_rect_, instance_name_);
    } else if (type_name_ == "Led" || type_name_ == "PushButton" ||
               type_name_ == "ToggleSwitch" || type_name_ == "DipSwitch" ||
               type_name_ == "SevenSegmentDisplay" || type_name_ == "HexDigitDisplay" ||
               type_name_ == "DotMatrixDisplay" || type_name_ == "TtyTerminal") {
        QString text = "";
        bool active = is_active_;
        if (scene()) {
            if (auto* sc = dynamic_cast<SchematicScene*>(scene())) {
                const auto* comp = sc->netlist().get_component(component_id_);
                if (const auto* s7 = dynamic_cast<const core::SevenSegmentDisplay*>(comp)) {
                    if (auto ch = s7->decode_numeral()) {
                        text = QString(ch.value());
                    }
                    active = s7->is_segment_on(7);
                } else if (const auto* h7 = dynamic_cast<const core::HexDigitDisplay*>(comp)) {
                    text = QString(h7->displayed_char());
                    active = h7->dp_on();
                }
            }
        }
        SymbolRenderer::drawDisplay(painter, type_name_, body_rect_, display_state_, active, text);
    } else if (type_name_ == "VerilogComponent") {
        SymbolRenderer::drawVerilog(painter, instance_name_, body_rect_);
    } else {
        SymbolRenderer::drawWiring(painter, type_name_, body_rect_, instance_name_, display_state_);
    }

    // Draw Terminal Pins
    for (const auto& pin : pins_) {
        SymbolRenderer::drawTerminalPin(painter, pin.rel_pos, false, pin.is_inverted);
    }

    painter->restore();
}

QVariant ComponentItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == ItemPositionChange && scene()) {
        QPointF newPos = value.toPointF();
        QPointF snapped = snap_pt(newPos, 10.0);
        return snapped;
    }
    if (change == ItemPositionHasChanged) {
        emit componentMoved(this);
    }
    return QGraphicsObject::itemChange(change, value);
}

} // namespace logicpp::gui
