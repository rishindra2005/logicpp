#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/property_utils.hpp"

namespace logicpp::core {

// ============================================================================
// GateBase
// ============================================================================
GateBase::GateBase(ComponentId id, std::string type_name, Netlist& netlist,
                   size_t input_count, uint8_t bit_width,
                   uint32_t inverted_inputs_mask, bool invert_output)
    : Component(id, std::move(type_name)),
      bit_width_(bit_width ? bit_width : 1),
      invert_output_(invert_output) {
    size_t count = input_count ? input_count : 1;
    in_pins_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        bool inv = ((inverted_inputs_mask >> (i < 32 ? i : 0)) & 1U) != 0;
        std::string name = (count == 1) ? "in" : ("in_" + std::to_string(i));
        in_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Input, bit_width_, inv));
    }
    out_pin_ = add_port(netlist, "out", PinDirection::Output, bit_width_);
}

void GateBase::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void GateBase::evaluate(SimulationEngine& sim) {
    LogicVector res = compute(sim);
    if (invert_output_) {
        res = ~res;
    }
    sim.stage_pin_value(out_pin_, res);
}

// ============================================================================
// AND / NAND
// ============================================================================
AndGate::AndGate(ComponentId id, Netlist& netlist, size_t input_count,
                 uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "AndGate", netlist, input_count, bit_width, inverted_inputs_mask, false) {}

LogicVector AndGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res & get_effective_input(sim, i);
    }
    return res;
}

NandGate::NandGate(ComponentId id, Netlist& netlist, size_t input_count,
                   uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "NandGate", netlist, input_count, bit_width, inverted_inputs_mask, true) {}

LogicVector NandGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res & get_effective_input(sim, i);
    }
    return res;
}

// ============================================================================
// OR / NOR
// ============================================================================
OrGate::OrGate(ComponentId id, Netlist& netlist, size_t input_count,
               uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "OrGate", netlist, input_count, bit_width, inverted_inputs_mask, false) {}

LogicVector OrGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res | get_effective_input(sim, i);
    }
    return res;
}

NorGate::NorGate(ComponentId id, Netlist& netlist, size_t input_count,
                 uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "NorGate", netlist, input_count, bit_width, inverted_inputs_mask, true) {}

LogicVector NorGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res | get_effective_input(sim, i);
    }
    return res;
}

// ============================================================================
// XOR / XNOR
// ============================================================================
XorGate::XorGate(ComponentId id, Netlist& netlist, size_t input_count,
                 uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "XorGate", netlist, input_count, bit_width, inverted_inputs_mask, false) {}

LogicVector XorGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res ^ get_effective_input(sim, i);
    }
    return res;
}

XnorGate::XnorGate(ComponentId id, Netlist& netlist, size_t input_count,
                   uint8_t bit_width, uint32_t inverted_inputs_mask)
    : GateBase(id, "XnorGate", netlist, input_count, bit_width, inverted_inputs_mask, true) {}

LogicVector XnorGate::compute(SimulationEngine& sim) const {
    LogicVector res = get_effective_input(sim, 0);
    for (size_t i = 1; i < in_pins_.size(); ++i) {
        res = res ^ get_effective_input(sim, i);
    }
    return res;
}

// ============================================================================
// NOT / BUFFER
// ============================================================================
NotGate::NotGate(ComponentId id, Netlist& netlist, uint8_t bit_width)
    : GateBase(id, "NotGate", netlist, 1, bit_width, 0, false) {}

LogicVector NotGate::compute(SimulationEngine& sim) const {
    return ~get_effective_input(sim, 0);
}

BufferGate::BufferGate(ComponentId id, Netlist& netlist, uint8_t bit_width)
    : GateBase(id, "BufferGate", netlist, 1, bit_width, 0, false) {}

LogicVector BufferGate::compute(SimulationEngine& sim) const {
    return get_effective_input(sim, 0);
}

// ============================================================================
// TriStateBuffer
// ============================================================================
TriStateBuffer::TriStateBuffer(ComponentId id, Netlist& netlist, uint8_t width,
                               bool active_low_enable)
    : Component(id, "TriStateBuffer"),
      width_(width ? width : 1),
      active_low_enable_(active_low_enable) {
    in_pin_  = add_port(netlist, "in",  PinDirection::Input,  width_);
    oe_pin_  = add_port(netlist, "oe",  PinDirection::Input,  1);
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void TriStateBuffer::sync_properties() {
    if (const auto* p = get_property("active_low_enable")) {
        active_low_enable_ = parse_bool_from_prop(*p, active_low_enable_);
    }
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
}

void TriStateBuffer::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void TriStateBuffer::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 oe_val = sim.get_pin_value(oe_pin_)[0];
    const auto& in_val = sim.get_pin_value(in_pin_);

    bool is_enabled = false;
    bool is_unknown = false;

    if (active_low_enable_) {
        if (oe_val == Logic4::Zero) is_enabled = true;
        else if (oe_val == Logic4::One) is_enabled = false;
        else is_unknown = true;
    } else {
        if (oe_val == Logic4::One) is_enabled = true;
        else if (oe_val == Logic4::Zero) is_enabled = false;
        else is_unknown = true;
    }

    if (is_unknown) {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(width_));
    } else if (is_enabled) {
        sim.stage_pin_value(out_pin_, in_val);
    } else {
        sim.stage_pin_value(out_pin_, LogicVector::all_z(width_));
    }
}

} // namespace logicpp::core
