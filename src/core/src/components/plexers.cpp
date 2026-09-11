#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/property_utils.hpp"
#include <algorithm>

namespace logicpp::core {

namespace {
uint8_t calc_sel_width(size_t count) {
    if (count <= 1) return 1;
    uint8_t w = 1;
    while ((1ULL << w) < count && w < 64) {
        w++;
    }
    return w;
}
} // namespace

// ============================================================================
// Multiplexer
// ============================================================================
Multiplexer::Multiplexer(ComponentId id, Netlist& netlist, size_t input_count,
                         uint8_t data_width, bool has_enable)
    : Component(id, "Multiplexer"),
      data_width_(data_width ? data_width : 1),
      has_enable_(has_enable) {
    size_t count = std::max<size_t>(2, input_count);
    sel_width_ = calc_sel_width(count);

    in_pins_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        std::string name = "in_" + std::to_string(i);
        in_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Input, data_width_));
    }
    sel_pin_ = add_port(netlist, "sel", PinDirection::Input, sel_width_);
    if (has_enable_) {
        en_pin_ = add_port(netlist, "en", PinDirection::Input, 1);
    }
    out_pin_ = add_port(netlist, "out", PinDirection::Output, data_width_);
}

void Multiplexer::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void Multiplexer::evaluate(SimulationEngine& sim) {
    if (has_enable_) {
        Logic4 en_val = sim.get_pin_value(en_pin_)[0];
        if (en_val != Logic4::One) {
            sim.stage_pin_value(out_pin_, LogicVector::all_zeros(data_width_));
            return;
        }
    }

    const auto& sel_vec = sim.get_pin_value(sel_pin_);
    if (!sel_vec.is_fully_known()) {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(data_width_));
        return;
    }

    uint64_t idx = sel_vec.to_uint64().value();
    if (idx < in_pins_.size()) {
        sim.stage_pin_value(out_pin_, sim.get_pin_value(in_pins_[idx]));
    } else {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(data_width_));
    }
}

// ============================================================================
// Demultiplexer
// ============================================================================
Demultiplexer::Demultiplexer(ComponentId id, Netlist& netlist, size_t output_count,
                             uint8_t data_width, bool has_enable)
    : Component(id, "Demultiplexer"),
      data_width_(data_width ? data_width : 1),
      has_enable_(has_enable) {
    size_t count = std::max<size_t>(2, output_count);
    sel_width_ = calc_sel_width(count);

    in_pin_  = add_port(netlist, "in",  PinDirection::Input, data_width_);
    sel_pin_ = add_port(netlist, "sel", PinDirection::Input, sel_width_);
    if (has_enable_) {
        en_pin_ = add_port(netlist, "en", PinDirection::Input, 1);
    }
    out_pins_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        std::string name = "out_" + std::to_string(i);
        out_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Output, data_width_));
    }
}

void Demultiplexer::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void Demultiplexer::evaluate(SimulationEngine& sim) {
    bool enabled = true;
    if (has_enable_) {
        Logic4 en_val = sim.get_pin_value(en_pin_)[0];
        if (en_val != Logic4::One) {
            enabled = false;
        }
    }

    if (!enabled) {
        for (PinId pid : out_pins_) {
            sim.stage_pin_value(pid, LogicVector::all_zeros(data_width_));
        }
        return;
    }

    const auto& sel_vec = sim.get_pin_value(sel_pin_);
    if (!sel_vec.is_fully_known()) {
        for (PinId pid : out_pins_) {
            sim.stage_pin_value(pid, LogicVector::all_x(data_width_));
        }
        return;
    }

    uint64_t idx = sel_vec.to_uint64().value();
    const auto& in_val = sim.get_pin_value(in_pin_);
    for (size_t i = 0; i < out_pins_.size(); ++i) {
        if (i == idx) {
            sim.stage_pin_value(out_pins_[i], in_val);
        } else {
            sim.stage_pin_value(out_pins_[i], LogicVector::all_zeros(data_width_));
        }
    }
}

// ============================================================================
// BinaryDecoder
// ============================================================================
BinaryDecoder::BinaryDecoder(ComponentId id, Netlist& netlist, uint8_t select_width,
                             bool has_enable)
    : Component(id, "BinaryDecoder"),
      sel_width_(select_width ? select_width : 1),
      has_enable_(has_enable) {
    size_t count = 1ULL << sel_width_;
    sel_pin_ = add_port(netlist, "sel", PinDirection::Input, sel_width_);
    if (has_enable_) {
        en_pin_ = add_port(netlist, "en", PinDirection::Input, 1);
    }
    out_pins_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        std::string name = "out_" + std::to_string(i);
        out_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Output, 1));
    }
}

void BinaryDecoder::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void BinaryDecoder::evaluate(SimulationEngine& sim) {
    bool enabled = true;
    if (has_enable_) {
        Logic4 en_val = sim.get_pin_value(en_pin_)[0];
        if (en_val != Logic4::One) enabled = false;
    }

    if (!enabled) {
        for (PinId pid : out_pins_) {
            sim.stage_pin_value(pid, LogicVector(1, Logic4::Zero));
        }
        return;
    }

    const auto& sel_vec = sim.get_pin_value(sel_pin_);
    if (!sel_vec.is_fully_known()) {
        for (PinId pid : out_pins_) {
            sim.stage_pin_value(pid, LogicVector(1, Logic4::X));
        }
        return;
    }

    uint64_t idx = sel_vec.to_uint64().value();
    for (size_t i = 0; i < out_pins_.size(); ++i) {
        sim.stage_pin_value(out_pins_[i], LogicVector(1, (i == idx) ? Logic4::One : Logic4::Zero));
    }
}

// ============================================================================
// PriorityEncoder
// ============================================================================
PriorityEncoder::PriorityEncoder(ComponentId id, Netlist& netlist, size_t input_count,
                                 bool priority_high)
    : Component(id, "PriorityEncoder"),
      priority_high_(priority_high) {
    size_t count = std::max<size_t>(2, input_count);
    out_width_ = calc_sel_width(count);

    in_pins_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        std::string name = "in_" + std::to_string(i);
        in_pins_.push_back(add_port(netlist, std::move(name), PinDirection::Input, 1));
    }
    out_pin_   = add_port(netlist, "out",   PinDirection::Output, out_width_);
    valid_pin_ = add_port(netlist, "valid", PinDirection::Output, 1);
}

void PriorityEncoder::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void PriorityEncoder::evaluate(SimulationEngine& sim) {
    size_t count = in_pins_.size();
    bool found_one = false;
    size_t selected_idx = 0;
    bool has_unknown = false;

    if (priority_high_) {
        for (size_t i = count; i > 0; --i) {
            size_t idx = i - 1;
            Logic4 bit = sim.get_pin_value(in_pins_[idx])[0];
            if (bit == Logic4::One) {
                found_one = true;
                selected_idx = idx;
                break;
            }
            if (bit == Logic4::X || bit == Logic4::Z) {
                has_unknown = true;
            }
        }
    } else {
        for (size_t idx = 0; idx < count; ++idx) {
            Logic4 bit = sim.get_pin_value(in_pins_[idx])[0];
            if (bit == Logic4::One) {
                found_one = true;
                selected_idx = idx;
                break;
            }
            if (bit == Logic4::X || bit == Logic4::Z) {
                has_unknown = true;
            }
        }
    }

    if (found_one) {
        sim.stage_pin_value(out_pin_, LogicVector::from_uint64(out_width_, selected_idx));
        sim.stage_pin_value(valid_pin_, LogicVector(1, Logic4::One));
    } else if (has_unknown) {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(out_width_));
        sim.stage_pin_value(valid_pin_, LogicVector(1, Logic4::X));
    } else {
        sim.stage_pin_value(out_pin_, LogicVector::all_zeros(out_width_));
        sim.stage_pin_value(valid_pin_, LogicVector(1, Logic4::Zero));
    }
}

// ============================================================================
// BitSelector
// ============================================================================
BitSelector::BitSelector(ComponentId id, Netlist& netlist, uint8_t input_width,
                         uint8_t output_width)
    : Component(id, "BitSelector"),
      input_width_(input_width ? input_width : 2),
      output_width_(output_width ? output_width : 1) {
    sel_width_ = calc_sel_width(input_width_);
    in_pin_  = add_port(netlist, "in",  PinDirection::Input,  input_width_);
    sel_pin_ = add_port(netlist, "sel", PinDirection::Input,  sel_width_);
    out_pin_ = add_port(netlist, "out", PinDirection::Output, output_width_);
}

void BitSelector::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void BitSelector::evaluate(SimulationEngine& sim) {
    const auto& in_val = sim.get_pin_value(in_pin_);
    const auto& sel_val = sim.get_pin_value(sel_pin_);

    if (!sel_val.is_fully_known()) {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(output_width_));
        return;
    }

    uint64_t start_bit = sel_val.to_uint64().value();
    sim.stage_pin_value(out_pin_, in_val.slice(static_cast<uint8_t>(start_bit), output_width_));
}

} // namespace logicpp::core
