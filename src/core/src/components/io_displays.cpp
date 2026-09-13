#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/core/components/property_utils.hpp"

namespace logicpp::core {

// ============================================================================
// PushButton
// ============================================================================
PushButton::PushButton(ComponentId id, Netlist& netlist)
    : Component(id, "PushButton") {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, 1);
}

void PushButton::sync_properties() {
    if (const auto* p = get_property("active_high")) active_high_ = parse_bool_from_prop(*p, active_high_);
    if (const auto* p = get_property("high_z_when_released")) high_z_when_released_ = parse_bool_from_prop(*p, high_z_when_released_);
    if (const auto* p = get_property("initial_pressed")) pressed_ = parse_bool_from_prop(*p, pressed_);
}

void PushButton::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void PushButton::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 out_val = Logic4::Zero;
    if (pressed_) {
        out_val = active_high_ ? Logic4::One : Logic4::Zero;
    } else {
        if (high_z_when_released_) {
            out_val = Logic4::Z;
        } else {
            out_val = active_high_ ? Logic4::Zero : Logic4::One;
        }
    }
    sim.stage_pin_value(out_pin_, LogicVector(1, out_val));
}

void PushButton::press(SimulationEngine& sim) {
    pressed_ = true;
    evaluate(sim);
}

void PushButton::release(SimulationEngine& sim) {
    pressed_ = false;
    evaluate(sim);
}

void PushButton::set_pressed(bool pressed, SimulationEngine& sim) {
    pressed_ = pressed;
    evaluate(sim);
}

// ============================================================================
// ToggleSwitch
// ============================================================================
ToggleSwitch::ToggleSwitch(ComponentId id, Netlist& netlist)
    : Component(id, "ToggleSwitch") {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, 1);
}

void ToggleSwitch::sync_properties() {
    if (const auto* p = get_property("initial_state")) state_ = parse_bool_from_prop(*p, state_);
    if (const auto* p = get_property("high_z_when_off")) high_z_when_off_ = parse_bool_from_prop(*p, high_z_when_off_);
    if (const auto* p = get_property("inverted")) inverted_ = parse_bool_from_prop(*p, inverted_);
}

void ToggleSwitch::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void ToggleSwitch::evaluate(SimulationEngine& sim) {
    sync_properties();
    bool eff = inverted_ ? !state_ : state_;
    Logic4 val = eff ? Logic4::One : (high_z_when_off_ ? Logic4::Z : Logic4::Zero);
    sim.stage_pin_value(out_pin_, LogicVector(1, val));
}

void ToggleSwitch::toggle(SimulationEngine& sim) {
    state_ = !state_;
    evaluate(sim);
}

void ToggleSwitch::set_state(bool state, SimulationEngine& sim) {
    state_ = state;
    evaluate(sim);
}

// ============================================================================
// DipSwitch
// ============================================================================
DipSwitch::DipSwitch(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "DipSwitch"), width_(width ? width : 1) {
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void DipSwitch::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("initial_value")) {
        value_ = parse_uint64_from_prop(*p, value_);
    }
    if (const auto* p = get_property("high_z_when_off")) {
        high_z_when_off_ = parse_bool_from_prop(*p, high_z_when_off_);
    }
}

void DipSwitch::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void DipSwitch::evaluate(SimulationEngine& sim) {
    sync_properties();
    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    uint64_t v = value_ & mask;

    if (!high_z_when_off_) {
        sim.stage_pin_value(out_pin_, LogicVector::from_uint64(width_, v));
    } else {
        uint64_t hiz = (~v) & mask;
        sim.stage_pin_value(out_pin_, LogicVector(width_, v, 0, hiz));
    }
}

void DipSwitch::set_value(uint64_t val, SimulationEngine& sim) {
    value_ = val;
    evaluate(sim);
}

void DipSwitch::toggle_switch(uint8_t index, SimulationEngine& sim) {
    if (index < width_) {
        value_ ^= (1ULL << index);
        evaluate(sim);
    }
}

void DipSwitch::set_switch(uint8_t index, bool on, SimulationEngine& sim) {
    if (index < width_) {
        if (on) value_ |= (1ULL << index);
        else value_ &= ~(1ULL << index);
        evaluate(sim);
    }
}

bool DipSwitch::get_switch(uint8_t index) const noexcept {
    if (index < width_) {
        return (value_ & (1ULL << index)) != 0;
    }
    return false;
}

// ============================================================================
// Led
// ============================================================================
Led::Led(ComponentId id, Netlist& netlist)
    : Component(id, "Led") {
    in_pin_ = add_port(netlist, "in", PinDirection::Input, 1);
}

void Led::sync_properties() {
    if (const auto* p = get_property("active_high")) active_high_ = parse_bool_from_prop(*p, active_high_);
    if (const auto* p = get_property("color")) color_ = parse_string_from_prop(*p, color_);
}

void Led::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Led::evaluate(SimulationEngine& sim) {
    sync_properties();
    last_val_ = sim.get_pin_value(in_pin_)[0];
}

VisualLedState Led::visual_state() const noexcept {
    if (last_val_ == Logic4::Z) return VisualLedState::HighZ;
    if (last_val_ == Logic4::X) return VisualLedState::Unknown;
    if (is_lit()) return VisualLedState::On;
    return VisualLedState::Off;
}

bool Led::is_lit() const noexcept {
    if (last_val_ == Logic4::One) return active_high_;
    if (last_val_ == Logic4::Zero) return !active_high_;
    return false;
}

// ============================================================================
// SevenSegmentDisplay
// ============================================================================
SevenSegmentDisplay::SevenSegmentDisplay(ComponentId id, Netlist& netlist)
    : Component(id, "SevenSegmentDisplay") {
    static const char* seg_names[8] = {"a", "b", "c", "d", "e", "f", "g", "dp"};
    for (size_t i = 0; i < 8; ++i) {
        seg_pins_[i] = add_port(netlist, seg_names[i], PinDirection::Input, 1);
    }
}

void SevenSegmentDisplay::sync_properties() {
    if (const auto* p = get_property("common_anode")) common_anode_ = parse_bool_from_prop(*p, common_anode_);
}

void SevenSegmentDisplay::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void SevenSegmentDisplay::evaluate(SimulationEngine& sim) {
    sync_properties();
    active_mask_ = 0;
    for (size_t i = 0; i < 8; ++i) {
        Logic4 b = sim.get_pin_value(seg_pins_[i])[0];
        bool on = common_anode_ ? (b == Logic4::Zero) : (b == Logic4::One);
        if (on) {
            active_mask_ |= static_cast<uint8_t>(1U << i);
        }
    }
}

bool SevenSegmentDisplay::is_segment_on(uint8_t seg_idx) const noexcept {
    if (seg_idx < 8) {
        return (active_mask_ & (1U << seg_idx)) != 0;
    }
    return false;
}

std::optional<char> SevenSegmentDisplay::decode_numeral() const noexcept {
    uint8_t digit_mask = active_mask_ & 0x7F;
    switch (digit_mask) {
        case 0x3F: return '0';
        case 0x06: return '1';
        case 0x5B: return '2';
        case 0x4F: return '3';
        case 0x66: return '4';
        case 0x6D: return '5';
        case 0x7D: return '6';
        case 0x07: return '7';
        case 0x7F: return '8';
        case 0x6F: return '9';
        case 0x77: return 'A';
        case 0x7C: return 'B';
        case 0x39: return 'C';
        case 0x5E: return 'D';
        case 0x79: return 'E';
        case 0x71: return 'F';
        default:   return std::nullopt;
    }
}

// ============================================================================
// HexDigitDisplay
// ============================================================================
HexDigitDisplay::HexDigitDisplay(ComponentId id, Netlist& netlist)
    : Component(id, "HexDigitDisplay") {
    in_pin_ = add_port(netlist, "in", PinDirection::Input, 4);
    dp_pin_ = add_port(netlist, "dp", PinDirection::Input, 1);
}

void HexDigitDisplay::reset(SimulationEngine& sim) {
    evaluate(sim);
}

void HexDigitDisplay::evaluate(SimulationEngine& sim) {
    const auto& in_vec = sim.get_pin_value(in_pin_);
    Logic4 dp_val = sim.get_pin_value(dp_pin_)[0];
    dp_on_ = (dp_val == Logic4::One);

    if (!in_vec.is_fully_known()) {
        displayed_char_ = '?';
        segment_bits_ = 0;
        return;
    }

    uint64_t val = in_vec.to_uint64().value() & 0xF;
    static constexpr uint8_t hex_masks[16] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,
        0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71
    };
    static constexpr char hex_chars[16] = {
        '0', '1', '2', '3', '4', '5', '6', '7',
        '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
    };

    segment_bits_ = hex_masks[val];
    displayed_char_ = hex_chars[val];
}

// ============================================================================
// DotMatrixDisplay
// ============================================================================
DotMatrixDisplay::DotMatrixDisplay(ComponentId id, Netlist& netlist, uint8_t rows, uint8_t cols)
    : Component(id, "DotMatrixDisplay"),
      rows_(rows ? rows : 8),
      cols_(cols ? cols : 8) {
    row_pin_ = add_port(netlist, "row", PinDirection::Input, rows_);
    col_pin_ = add_port(netlist, "col", PinDirection::Input, cols_);
    frame_buffer_.assign(rows_, 0);
}

void DotMatrixDisplay::sync_properties() {
    if (const auto* p = get_property("row_active_low")) row_active_low_ = parse_bool_from_prop(*p, row_active_low_);
    if (const auto* p = get_property("col_active_low")) col_active_low_ = parse_bool_from_prop(*p, col_active_low_);
}

void DotMatrixDisplay::reset(SimulationEngine& sim) {
    sync_properties();
    frame_buffer_.assign(rows_, 0);
    evaluate(sim);
}

void DotMatrixDisplay::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& r_vec = sim.get_pin_value(row_pin_);
    const auto& c_vec = sim.get_pin_value(col_pin_);

    for (uint8_t r = 0; r < rows_; ++r) {
        Logic4 r_st = r_vec[r];
        bool r_on = row_active_low_ ? (r_st == Logic4::Zero) : (r_st == Logic4::One);
        if (r_on) {
            uint32_t mask = 0;
            for (uint8_t c = 0; c < cols_; ++c) {
                Logic4 c_st = c_vec[c];
                bool c_on = col_active_low_ ? (c_st == Logic4::Zero) : (c_st == Logic4::One);
                if (c_on) {
                    mask |= (1U << c);
                }
            }
            frame_buffer_[r] = mask;
        }
    }
}

bool DotMatrixDisplay::is_dot_on(uint8_t row, uint8_t col) const noexcept {
    if (row < rows_ && col < cols_) {
        return (frame_buffer_[row] & (1U << col)) != 0;
    }
    return false;
}

uint64_t DotMatrixDisplay::row_bitmask(uint8_t row) const noexcept {
    if (row < rows_) return frame_buffer_[row];
    return 0;
}

// ============================================================================
// TtyTerminal
// ============================================================================
TtyTerminal::TtyTerminal(ComponentId id, Netlist& netlist)
    : Component(id, "TtyTerminal") {
    clk_pin_   = add_port(netlist, "clk",     PinDirection::Input,  1);
    data_pin_  = add_port(netlist, "data_in", PinDirection::Input,  8);
    clear_pin_ = add_port(netlist, "clear",   PinDirection::Input,  1);
    ready_pin_ = add_port(netlist, "ready",   PinDirection::Output, 1);
}

void TtyTerminal::sync_properties() {
    if (const auto* p = get_property("buffer_capacity")) {
        buffer_capacity_ = static_cast<size_t>(parse_uint64_from_prop(*p, buffer_capacity_));
    }
    if (const auto* p = get_property("auto_newline_cr")) {
        auto_newline_cr_ = parse_bool_from_prop(*p, auto_newline_cr_);
    }
}

void TtyTerminal::reset(SimulationEngine& sim) {
    sync_properties();
    text_buffer_.clear();
    prev_clk_ = Logic4::Zero;
    sim.stage_pin_value(ready_pin_, LogicVector(1, Logic4::One));
}

void TtyTerminal::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 clr = sim.get_pin_value(clear_pin_)[0];
    if (clr == Logic4::One) {
        text_buffer_.clear();
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);

    if (is_edge) {
        const auto& d_vec = sim.get_pin_value(data_pin_);
        if (d_vec.is_fully_known()) {
            char ch = static_cast<char>(d_vec.to_uint64().value() & 0xFF);
            if (auto_newline_cr_ && ch == '\r') {
                ch = '\n';
            }
            if (text_buffer_.size() >= buffer_capacity_) {
                text_buffer_.erase(0, text_buffer_.size() - buffer_capacity_ + 1);
            }
            text_buffer_.push_back(ch);
        }
    }
    prev_clk_ = cur_clk;

    sim.stage_pin_value(ready_pin_, LogicVector(1, Logic4::One));
}

} // namespace logicpp::core
