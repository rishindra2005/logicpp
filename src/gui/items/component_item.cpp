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
      instance_name_(name.isEmpty() ? QString("%1_%2").arg(type_name).arg(id) : name),
      last_pos_(0, 0) {
    setFlags(QGraphicsItem::ItemIsSelectable |
             QGraphicsItem::ItemIsMovable |
             QGraphicsItem::ItemSendsGeometryChanges);
    setZValue(2.0);
    setupGeometry();
    updateDefaultPins();
    initializeDefaultProperties();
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
        body_rect_ = QRectF(-20, -40, 40, 80);
    } else if (type_name_ == "VerilogComponent") {
        body_rect_ = QRectF(-60, -50, 120, 100);
    } else if (type_name_ == "DotMatrixDisplay") {
        body_rect_ = QRectF(-50, -50, 100, 100);
    } else if (type_name_ == "TtyTerminal") {
        body_rect_ = QRectF(-70, -45, 140, 90);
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
        addPin(1, "dp", core::PinDirection::Input, QPointF(20, 30), 1);
    } else if (type_name_ == "DotMatrixDisplay") {
        addPin(0, "row", core::PinDirection::Input, QPointF(-50, -20), 8);
        addPin(1, "col", core::PinDirection::Input, QPointF(-50, 20), 8);
    } else if (type_name_ == "TtyTerminal") {
        addPin(0, "clk", core::PinDirection::Input, QPointF(-70, -20), 1);
        addPin(1, "data_in", core::PinDirection::Input, QPointF(-70, 0), 8);
        addPin(2, "clear", core::PinDirection::Input, QPointF(-70, 20), 1);
        addPin(3, "ready", core::PinDirection::Output, QPointF(70, 0), 1);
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
    } else if (type_name_ == "Constant") {
        addPin(0, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "Probe") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
    } else if (type_name_ == "Tunnel") {
        addPin(0, "pin", core::PinDirection::InOut, QPointF(20, 0));
    } else if (type_name_ == "PullResistor") {
        addPin(0, "out", core::PinDirection::InOut, QPointF(0, -10));
    } else if (type_name_ == "BitExtender") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "out", core::PinDirection::Output, QPointF(20, 0));
    } else if (type_name_ == "BusSplitter") {
        addPin(0, "in", core::PinDirection::Input, QPointF(-20, 0));
        addPin(1, "out0", core::PinDirection::Output, QPointF(20, -10));
        addPin(2, "out1", core::PinDirection::Output, QPointF(20, 10));
    } else if (type_name_ == "BusMerger") {
        addPin(0, "in0", core::PinDirection::Input, QPointF(-20, -10));
        addPin(1, "in1", core::PinDirection::Input, QPointF(-20, 10));
        addPin(2, "out", core::PinDirection::Output, QPointF(20, 0));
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
    } else if (type_name_ == "DotMatrixDisplay") {
        uint64_t row_masks[8] = {0};
        if (scene()) {
            if (auto* sc = dynamic_cast<SchematicScene*>(scene())) {
                const auto* comp = sc->netlist().get_component(component_id_);
                if (const auto* dmd = dynamic_cast<const core::DotMatrixDisplay*>(comp)) {
                    for (uint8_t r = 0; r < dmd->rows() && r < 8; ++r) {
                        row_masks[r] = dmd->row_bitmask(r);
                    }
                }
            }
        }
        SymbolRenderer::drawDotMatrix(painter, body_rect_, row_masks, 8, 8);
    } else if (type_name_ == "Led" || type_name_ == "PushButton" ||
               type_name_ == "ToggleSwitch" || type_name_ == "DipSwitch" ||
               type_name_ == "SevenSegmentDisplay" || type_name_ == "HexDigitDisplay" ||
               type_name_ == "TtyTerminal") {
        QString text = "";
        bool active = is_active_;
        uint8_t seg_mask = 0;
        if (scene()) {
            if (auto* sc = dynamic_cast<SchematicScene*>(scene())) {
                const auto* comp = sc->netlist().get_component(component_id_);
                if (const auto* s7 = dynamic_cast<const core::SevenSegmentDisplay*>(comp)) {
                    seg_mask = s7->active_mask();
                    // Fallback to checking pins directly if simulation hasn't stepped yet
                    if (seg_mask == 0) {
                        for (size_t i = 0; i < std::min<size_t>(8, comp->pin_count()); ++i) {
                            core::PinId pid = comp->pin_id(i);
                            if (pid < sc->netlist().pins().size()) {
                                core::NetId nid = sc->netlist().pins()[pid].connected_net;
                                if (nid != core::InvalidNetId && nid < sc->netlist().nets().size()) {
                                    core::Logic4 b = sc->netlist().nets()[nid].current_value.get_bit(0);
                                    bool on = s7->common_anode() ? (b == core::Logic4::Zero) : (b == core::Logic4::One);
                                    if (on) seg_mask |= static_cast<uint8_t>(1U << i);
                                }
                            }
                        }
                    }
                    if (auto ch = s7->decode_numeral()) {
                        text = QString(ch.value());
                    }
                    active = ((seg_mask & (1U << 7)) != 0);
                } else if (const auto* h7 = dynamic_cast<const core::HexDigitDisplay*>(comp)) {
                    text = QString(h7->displayed_char());
                    active = h7->dp_on();
                    if (comp->pin_count() > 0) {
                        core::PinId pid = comp->pin_id(0);
                        if (pid < sc->netlist().pins().size()) {
                            core::NetId nid = sc->netlist().pins()[pid].connected_net;
                            if (nid != core::InvalidNetId && nid < sc->netlist().nets().size()) {
                                uint64_t val = sc->netlist().nets()[nid].current_value.to_uint64_lossy();
                                text = QString::number(val, 16).toUpper();
                            }
                        }
                    }
                } else if (const auto* tty = dynamic_cast<const core::TtyTerminal*>(comp)) {
                    text = QString::fromUtf8(tty->buffer_text().data(), static_cast<qsizetype>(tty->buffer_text().size()));
                }
            }
        }
        SymbolRenderer::drawDisplay(painter, type_name_, body_rect_, display_state_, active, text, seg_mask);
    } else if (type_name_ == "VerilogComponent") {
        SymbolRenderer::drawVerilog(painter, instance_name_, body_rect_);
    } else {
        SymbolRenderer::drawWiring(painter, type_name_, body_rect_, instance_name_, display_state_);
    }

    // Draw Terminal Pins with connected state & hover detection
    const core::Component* core_comp = nullptr;
    const core::Netlist* netlist_ptr = nullptr;
    if (scene()) {
        if (auto* sc = dynamic_cast<SchematicScene*>(scene())) {
            core_comp = sc->netlist().get_component(component_id_);
            netlist_ptr = &sc->netlist();
        }
    }

    for (const auto& pin : pins_) {
        bool is_conn = false;
        if (core_comp && netlist_ptr && pin.pin_index < core_comp->pin_count()) {
            core::PinId pid = core_comp->pin_id(pin.pin_index);
            if (pid != core::InvalidPinId && pid < netlist_ptr->pins().size()) {
                is_conn = (netlist_ptr->pins()[pid].connected_net != core::InvalidNetId);
            }
        }
        bool is_hov = (hovered_pin_ == static_cast<int>(pin.pin_index));
        SymbolRenderer::drawTerminalPin(painter, pin.rel_pos, is_hov, pin.is_inverted, is_conn);
    }

    painter->restore();
}

void ComponentItem::setHoveredPin(int pin_idx) {
    if (hovered_pin_ != pin_idx) {
        hovered_pin_ = pin_idx;
        update();
    }
}

QVariant ComponentItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == ItemPositionChange && scene()) {
        QPointF newPos = value.toPointF();
        QPointF snapped = snap_pt(newPos, 10.0);
        return snapped;
    }
    if (change == ItemPositionHasChanged) {
        QPointF current_pos = pos();
        QPointF delta = current_pos - last_pos_;
        if (delta.manhattanLength() > 0.001) {
            emit componentMovedWithDelta(this, delta);
        }
        last_pos_ = current_pos;
        emit componentMoved(this);
    }
    return QGraphicsObject::itemChange(change, value);
}

void ComponentItem::initializeDefaultProperties() {
    properties_.clear();
    if (type_name_ == "InputPin") {
        properties_["width"] = "1";
        properties_["default_value"] = "0";
    } else if (type_name_ == "OutputPin") {
        properties_["width"] = "1";
    } else if (type_name_ == "TriStatePin") {
        properties_["width"] = "1";
        properties_["has_control_pins"] = "false";
    } else if (type_name_ == "Constant") {
        properties_["width"] = "1";
        properties_["value"] = "1";
    } else if (type_name_ == "Clock" || type_name_ == "ClockGenerator") {
        properties_["frequency_hz"] = "1000";
        properties_["high_ticks"] = "1";
        properties_["low_ticks"] = "1";
        properties_["start_state"] = "0";
    } else if (type_name_ == "PullResistor") {
        properties_["pull_direction"] = "up";
    } else if (type_name_ == "VCC" || type_name_ == "GND") {
        properties_["width"] = "1";
    } else if (type_name_ == "BitExtender") {
        properties_["input_width"] = "1";
        properties_["output_width"] = "8";
        properties_["extension_type"] = "zero";
    } else if (type_name_ == "BusSplitter") {
        properties_["input_width"] = "2";
        properties_["fanout"] = "2";
    } else if (type_name_ == "BusMerger") {
        properties_["inputs"] = "2";
        properties_["input_width"] = "1";
        properties_["output_width"] = "2";
    } else if (type_name_ == "Tunnel") {
        properties_["label"] = "TUNNEL";
        properties_["width"] = "1";
    } else if (type_name_ == "Probe") {
        properties_["width"] = "1";
        properties_["radix"] = "bin";
    } else if (type_name_ == "AndGate" || type_name_ == "OrGate" || type_name_ == "XorGate" ||
               type_name_ == "NandGate" || type_name_ == "NorGate" || type_name_ == "XnorGate" ||
               type_name_ == "AND" || type_name_ == "OR" || type_name_ == "XOR" ||
               type_name_ == "NAND" || type_name_ == "NOR" || type_name_ == "XNOR") {
        properties_["inputs"] = "2";
        properties_["width"] = "1";
        properties_["inverted_inputs_mask"] = "0";
    } else if (type_name_ == "NotGate" || type_name_ == "BufferGate" || type_name_ == "NOT" ||
               type_name_ == "Buffer" || type_name_ == "Inverter") {
        properties_["width"] = "1";
    } else if (type_name_ == "TriStateBuffer") {
        properties_["width"] = "1";
        properties_["active_low_enable"] = "false";
    } else if (type_name_ == "Multiplexer" || type_name_ == "MUX") {
        properties_["inputs"] = "2";
        properties_["data_width"] = "1";
        properties_["has_enable"] = "false";
    } else if (type_name_ == "Demultiplexer" || type_name_ == "DEMUX") {
        properties_["outputs"] = "2";
        properties_["data_width"] = "1";
        properties_["has_enable"] = "false";
    } else if (type_name_ == "BinaryDecoder" || type_name_ == "Decoder") {
        properties_["select_width"] = "2";
        properties_["has_enable"] = "false";
    } else if (type_name_ == "PriorityEncoder") {
        properties_["inputs"] = "4";
        properties_["priority"] = "high";
    } else if (type_name_ == "BitSelector") {
        properties_["input_width"] = "8";
        properties_["output_width"] = "1";
    } else if (type_name_ == "Adder" || type_name_ == "FullAdder" ||
               type_name_ == "Subtractor" || type_name_ == "Multiplier") {
        properties_["width"] = "8";
    } else if (type_name_ == "Divider" || type_name_ == "Comparator") {
        properties_["width"] = "8";
        properties_["mode"] = "unsigned";
    } else if (type_name_ == "Negator") {
        properties_["width"] = "8";
    } else if (type_name_ == "Shifter" || type_name_ == "BarrelShifter") {
        properties_["width"] = "8";
        properties_["mode"] = "sll";
    } else if (type_name_ == "DFlipFlop" || type_name_ == "TFlipFlop" ||
               type_name_ == "JKFlipFlop" || type_name_ == "SRFlipFlop") {
        properties_["trigger"] = "rising_edge";
    } else if (type_name_ == "Register" || type_name_ == "MultiBitRegister") {
        properties_["width"] = "8";
        properties_["async_clear"] = "true";
    } else if (type_name_ == "ShiftRegister") {
        properties_["width"] = "8";
        properties_["direction"] = "left";
    } else if (type_name_ == "BinaryCounter") {
        properties_["width"] = "8";
        properties_["direction"] = "up";
    } else if (type_name_ == "RAM" || type_name_ == "ROM") {
        properties_["address_width"] = "8";
        properties_["data_width"] = "8";
        properties_["mode"] = "asynchronous";
    } else if (type_name_ == "PushButton") {
        properties_["active_high"] = "true";
    } else if (type_name_ == "ToggleSwitch") {
        properties_["inverted"] = "false";
    } else if (type_name_ == "DipSwitch") {
        properties_["width"] = "8";
    } else if (type_name_ == "Led") {
        properties_["color"] = "Red";
        properties_["active_high"] = "true";
    } else if (type_name_ == "SevenSegmentDisplay") {
        properties_["common_anode"] = "false";
        properties_["color"] = "Red";
    } else if (type_name_ == "HexDigitDisplay") {
        properties_["common_anode"] = "false";
        properties_["color"] = "Red";
    } else if (type_name_ == "DotMatrixDisplay") {
        properties_["rows"] = "8";
        properties_["cols"] = "8";
    } else if (type_name_ == "Alu") {
        properties_["data_width"] = "32";
    } else if (type_name_ == "RegisterFile") {
        properties_["register_count"] = "32";
        properties_["data_width"] = "32";
    } else if (type_name_ == "ProgramCounterSequencer") {
        properties_["width"] = "32";
    }
}

} // namespace logicpp::gui
