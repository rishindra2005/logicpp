#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/property_utils.hpp"
#include <sstream>
#include <iomanip>

namespace logicpp::core {

// ============================================================================
// InputPin
// ============================================================================
InputPin::InputPin(ComponentId id, Netlist& netlist, uint8_t width,
                   const LogicVector& default_val)
    : Component(id, "InputPin"), width_(width), val_(default_val) {
    if (val_.width() != width_) {
        val_ = LogicVector(width_, Logic4::Zero);
    }
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void InputPin::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w != width_ && w > 0 && w <= 64) {
            width_ = w;
            if (val_.width() != width_) {
                val_ = LogicVector(width_, Logic4::Zero);
            }
        }
    }
    if (const auto* p = get_property("default_value")) {
        uint64_t u = parse_uint64_from_prop(*p, 0);
        val_ = LogicVector::from_uint64(width_, u);
    }
}

void InputPin::reset(SimulationEngine& sim) {
    sync_properties();
    sim.stage_pin_value(out_pin_, val_);
}

void InputPin::evaluate(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, val_);
}

void InputPin::set_value(SimulationEngine& sim, const LogicVector& val) {
    val_ = val;
    sim.stage_pin_value(out_pin_, val_);
}

void InputPin::set_value(const LogicVector& val) {
    val_ = val;
}

// ============================================================================
// OutputPin
// ============================================================================
OutputPin::OutputPin(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "OutputPin"), width_(width), val_(width, Logic4::Z) {
    in_pin_ = add_port(netlist, "in", PinDirection::Input, width_);
}

void OutputPin::reset(SimulationEngine& sim) {
    val_ = sim.get_pin_value(in_pin_);
}

void OutputPin::evaluate(SimulationEngine& sim) {
    val_ = sim.get_pin_value(in_pin_);
}

// ============================================================================
// TriStatePin
// ============================================================================
TriStatePin::TriStatePin(ComponentId id, Netlist& netlist, uint8_t width,
                         bool has_control_pins)
    : Component(id, "TriStatePin"),
      width_(width),
      has_control_pins_(has_control_pins),
      val_(width, Logic4::Zero),
      read_val_(width, Logic4::Z) {
    io_pin_ = add_port(netlist, "io", PinDirection::InOut, width_);
    if (has_control_pins_) {
        in_pin_  = add_port(netlist, "in",  PinDirection::Input,  width_);
        oe_pin_  = add_port(netlist, "oe",  PinDirection::Input,  1);
        out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
    }
}

void TriStatePin::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void TriStatePin::evaluate(SimulationEngine& sim) {
    if (has_control_pins_) {
        Logic4 oe_val = sim.get_pin_value(oe_pin_)[0];
        const auto& in_val = sim.get_pin_value(in_pin_);
        if (oe_val == Logic4::One) {
            sim.stage_pin_value(io_pin_, in_val);
        } else if (oe_val == Logic4::Zero) {
            sim.stage_pin_value(io_pin_, LogicVector::all_z(width_));
        } else {
            sim.stage_pin_value(io_pin_, LogicVector::all_x(width_));
        }
        read_val_ = sim.get_pin_value(io_pin_);
        sim.stage_pin_value(out_pin_, read_val_);
    } else {
        if (output_enabled_) {
            sim.stage_pin_value(io_pin_, val_);
        } else {
            sim.stage_pin_value(io_pin_, LogicVector::all_z(width_));
        }
        read_val_ = sim.get_pin_value(io_pin_);
    }
}

// ============================================================================
// BusSplitter
// ============================================================================
BusSplitter::BusSplitter(ComponentId id, Netlist& netlist, uint8_t input_width,
                         uint8_t fanout)
    : Component(id, "BusSplitter"),
      input_width_(input_width),
      fanout_(fanout ? fanout : 1) {
    in_pin_ = add_port(netlist, "in", PinDirection::Input, input_width_);
    slice_width_ = std::max<uint8_t>(1, static_cast<uint8_t>(input_width_ / fanout_));
    out_pins_.reserve(fanout_);
    for (uint8_t i = 0; i < fanout_; ++i) {
        std::string name = "out_" + std::to_string(i);
        out_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Output, slice_width_));
    }
}

void BusSplitter::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void BusSplitter::evaluate(SimulationEngine& sim) {
    const auto& in_val = sim.get_pin_value(in_pin_);
    for (uint8_t i = 0; i < fanout_; ++i) {
        uint8_t start_bit = static_cast<uint8_t>(i * slice_width_);
        sim.stage_pin_value(out_pins_[i], in_val.slice(start_bit, slice_width_));
    }
}

// ============================================================================
// BusMerger
// ============================================================================
BusMerger::BusMerger(ComponentId id, Netlist& netlist, uint8_t inputs,
                     uint8_t input_width, uint8_t output_width)
    : Component(id, "BusMerger"),
      inputs_(inputs ? inputs : 1),
      input_width_(input_width ? input_width : 1),
      output_width_(output_width ? output_width : static_cast<uint8_t>(inputs_ * input_width_)) {
    in_pins_.reserve(inputs_);
    for (uint8_t i = 0; i < inputs_; ++i) {
        std::string name = "in_" + std::to_string(i);
        in_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Input, input_width_));
    }
    out_pin_ = add_port(netlist, "out", PinDirection::Output, output_width_);
}

void BusMerger::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void BusMerger::evaluate(SimulationEngine& sim) {
    uint64_t val = 0;
    uint64_t unk = 0;
    uint64_t hiz = 0;
    uint8_t curr_bit = 0;

    for (PinId pid : in_pins_) {
        const auto& in_v = sim.get_pin_value(pid);
        uint8_t w = in_v.width();
        for (uint8_t b = 0; b < w && curr_bit < output_width_; ++b, ++curr_bit) {
            Logic4 state = in_v[b];
            if (state == Logic4::One) {
                val |= (1ULL << curr_bit);
            } else if (state == Logic4::X) {
                unk |= (1ULL << curr_bit);
            } else if (state == Logic4::Z) {
                hiz |= (1ULL << curr_bit);
            }
        }
    }
    sim.stage_pin_value(out_pin_, LogicVector(output_width_, val, unk, hiz));
}

// ============================================================================
// Tunnel
// ============================================================================
Tunnel::Tunnel(ComponentId id, Netlist& netlist, std::string label, uint8_t width)
    : Component(id, "Tunnel"), label_(std::move(label)), width_(width) {
    pin_ = add_port(netlist, "pin", PinDirection::InOut, width_);
    netlist.register_tunnel(label_, pin_);
}

// ============================================================================
// Probe
// ============================================================================
Probe::Probe(ComponentId id, Netlist& netlist, uint8_t width, std::string radix)
    : Component(id, "Probe"), width_(width), radix_(std::move(radix)), val_(width, Logic4::Z) {
    in_pin_ = add_port(netlist, "in", PinDirection::Input, width_);
}

void Probe::reset(SimulationEngine& sim) {
    val_ = sim.get_pin_value(in_pin_);
}

void Probe::evaluate(SimulationEngine& sim) {
    val_ = sim.get_pin_value(in_pin_);
}

std::string Probe::formatted_value() const {
    if (radix_ == "hex") {
        return val_.to_hex_string();
    }
    if (radix_ == "dec") {
        if (auto u = val_.to_uint64()) {
            return std::to_string(*u);
        }
        return val_.to_string();
    }
    if (radix_ == "signed_dec") {
        if (auto u = val_.to_uint64()) {
            return std::to_string(to_signed_int64(*u, width_));
        }
        return val_.to_string();
    }
    return val_.to_string();
}

// ============================================================================
// ClockGenerator
// ============================================================================
ClockGenerator::ClockGenerator(ComponentId id, Netlist& netlist, uint32_t high_ticks,
                               uint32_t low_ticks, double frequency_hz, uint8_t start_state)
    : Component(id, "ClockGenerator"),
      high_ticks_(high_ticks ? high_ticks : 1),
      low_ticks_(low_ticks ? low_ticks : 1),
      frequency_hz_(frequency_hz),
      state_(start_state != 0) {
    clk_pin_ = add_port(netlist, "clk", PinDirection::Output, 1);
}

void ClockGenerator::sync_properties() {
    if (const auto* p = get_property("high_ticks")) {
        high_ticks_ = static_cast<uint32_t>(parse_uint64_from_prop(*p, high_ticks_));
        if (high_ticks_ == 0) high_ticks_ = 1;
    }
    if (const auto* p = get_property("low_ticks")) {
        low_ticks_ = static_cast<uint32_t>(parse_uint64_from_prop(*p, low_ticks_));
        if (low_ticks_ == 0) low_ticks_ = 1;
    }
    if (const auto* p = get_property("frequency_hz")) {
        frequency_hz_ = parse_double_from_prop(*p, frequency_hz_);
    }
    if (const auto* p = get_property("start_state")) {
        state_ = (parse_uint64_from_prop(*p, state_ ? 1 : 0) != 0);
    }
}

void ClockGenerator::schedule_next_toggle(SimulationEngine& sim) {
    SimTime delay = state_ ? high_ticks_ : low_ticks_;
    if (delay == 0) delay = 1;
    sim.schedule_action(delay, 0, EventPriority::HighPriorityClock, [this, &sim]() {
        toggle(sim);
    });
}

void ClockGenerator::reset(SimulationEngine& sim) {
    sync_properties();
    sim.stage_pin_value(clk_pin_, LogicVector(1, state_ ? Logic4::One : Logic4::Zero));
    schedule_next_toggle(sim);
}

void ClockGenerator::evaluate(SimulationEngine& sim) {
    sim.stage_pin_value(clk_pin_, LogicVector(1, state_ ? Logic4::One : Logic4::Zero));
}

void ClockGenerator::toggle(SimulationEngine& sim) {
    state_ = !state_;
    sim.stage_pin_value(clk_pin_, LogicVector(1, state_ ? Logic4::One : Logic4::Zero));
    schedule_next_toggle(sim);
}

void ClockGenerator::set_state(bool st, SimulationEngine& sim) {
    state_ = st;
    sim.stage_pin_value(clk_pin_, LogicVector(1, state_ ? Logic4::One : Logic4::Zero));
}

// ============================================================================
// Constant
// ============================================================================
Constant::Constant(ComponentId id, Netlist& netlist, uint8_t width, uint64_t val)
    : Component(id, "Constant"),
      width_(width ? width : 1),
      val_(LogicVector::from_uint64(width ? width : 1, val)) {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void Constant::sync_properties() {
    if (const auto* p = get_property("width")) {
        width_ = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (width_ == 0) width_ = 1;
    }
    if (const auto* p = get_property("value")) {
        uint64_t u = parse_uint64_from_prop(*p, 0);
        val_ = LogicVector::from_uint64(width_, u);
    }
}

void Constant::reset(SimulationEngine& sim) {
    sync_properties();
    sim.stage_pin_value(out_pin_, val_);
}

void Constant::evaluate(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, val_);
}

// ============================================================================
// PullResistor
// ============================================================================
PullResistor::PullResistor(ComponentId id, Netlist& netlist, PullMode mode)
    : Component(id, "PullResistor"), mode_(mode) {
    pin_ = add_port(netlist, "pin", PinDirection::Input, 1);
}

void PullResistor::reset(SimulationEngine& sim) {
    if (const auto* p = get_property("pull_direction")) {
        std::string s = parse_string_from_prop(*p, "up");
        if (s == "down" || s == "DOWN") mode_ = PullMode::PullDown;
        else if (s == "none" || s == "NONE") mode_ = PullMode::None;
        else mode_ = PullMode::PullUp;
    }
    const Pin* pin_obj = sim.netlist().get_pin(pin_);
    if (pin_obj && pin_obj->connected_net != InvalidNetId) {
        Net* net = sim.netlist().get_net(pin_obj->connected_net);
        if (net) {
            net->pull_mode = mode_;
            net->current_value.apply_pull(mode_);
        }
    }
}

// ============================================================================
// VCC and GND
// ============================================================================
VCC::VCC(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "VCC"), width_(width ? width : 1) {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void VCC::reset(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, LogicVector::all_ones(width_));
}

void VCC::evaluate(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, LogicVector::all_ones(width_));
}

GND::GND(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "GND"), width_(width ? width : 1) {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void GND::reset(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, LogicVector::all_zeros(width_));
}

void GND::evaluate(SimulationEngine& sim) {
    sim.stage_pin_value(out_pin_, LogicVector::all_zeros(width_));
}

// ============================================================================
// BitExtender
// ============================================================================
BitExtender::BitExtender(ComponentId id, Netlist& netlist, uint8_t input_width,
                         uint8_t output_width, std::string extension_type)
    : Component(id, "BitExtender"),
      input_width_(input_width ? input_width : 1),
      output_width_(output_width ? output_width : 1),
      extension_type_(std::move(extension_type)) {
    in_pin_  = add_port(netlist, "in",  PinDirection::Input,  input_width_);
    out_pin_ = add_port(netlist, "out", PinDirection::Output, output_width_);
}

void BitExtender::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void BitExtender::evaluate(SimulationEngine& sim) {
    if (const auto* p = get_property("extension_type")) {
        extension_type_ = parse_string_from_prop(*p, extension_type_);
    }
    const auto& in_val = sim.get_pin_value(in_pin_);
    if (output_width_ == input_width_) {
        sim.stage_pin_value(out_pin_, in_val);
        return;
    }
    if (output_width_ < input_width_) {
        sim.stage_pin_value(out_pin_, in_val.slice(0, output_width_));
        return;
    }

    // output_width_ > input_width_
    uint64_t val = 0;
    uint64_t unk = 0;
    uint64_t hiz = 0;

    for (uint8_t b = 0; b < input_width_; ++b) {
        Logic4 st = in_val[b];
        if (st == Logic4::One) val |= (1ULL << b);
        else if (st == Logic4::X) unk |= (1ULL << b);
        else if (st == Logic4::Z) hiz |= (1ULL << b);
    }

    Logic4 fill_bit = Logic4::Zero;
    if (extension_type_ == "one") {
        fill_bit = Logic4::One;
    } else if (extension_type_ == "sign") {
        fill_bit = in_val[input_width_ - 1];
    }

    for (uint8_t b = input_width_; b < output_width_; ++b) {
        if (fill_bit == Logic4::One) val |= (1ULL << b);
        else if (fill_bit == Logic4::X) unk |= (1ULL << b);
        else if (fill_bit == Logic4::Z) hiz |= (1ULL << b);
    }

    sim.stage_pin_value(out_pin_, LogicVector(output_width_, val, unk, hiz));
}

} // namespace logicpp::core
