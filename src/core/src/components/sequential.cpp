#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/property_utils.hpp"

namespace logicpp::core {

namespace {
inline Logic4 invert4(Logic4 val) {
    if (val == Logic4::One) return Logic4::Zero;
    if (val == Logic4::Zero) return Logic4::One;
    return Logic4::X;
}
} // namespace

// ============================================================================
// DFlipFlop
// ============================================================================
DFlipFlop::DFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge)
    : Component(id, "DFlipFlop"), rising_edge_(rising_edge) {
    clk_pin_ = add_port(netlist, "clk",       PinDirection::Input,  1);
    d_pin_   = add_port(netlist, "d",         PinDirection::Input,  1);
    en_pin_  = add_port(netlist, "enable",    PinDirection::Input,  1);
    q_pin_   = add_port(netlist, "q",         PinDirection::Output, 1);
    qn_pin_  = add_port(netlist, "q_not",     PinDirection::Output, 1);
    rst_pin_ = add_port(netlist, "async_rst", PinDirection::Input,  1);
    set_pin_ = add_port(netlist, "async_set", PinDirection::Input,  1);
}

void DFlipFlop::sync_properties() {
    if (const auto* p = get_property("trigger")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "falling_edge") rising_edge_ = false;
        else if (s == "rising_edge") rising_edge_ = true;
    }
}

void DFlipFlop::reset(SimulationEngine& sim) {
    sync_properties();
    current_q_ = Logic4::Zero;
    next_q_    = Logic4::Zero;
    prev_clk_  = Logic4::Zero;
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, Logic4::One));
}

void DFlipFlop::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 rst = sim.get_pin_value(rst_pin_)[0];
    Logic4 set = sim.get_pin_value(set_pin_)[0];

    if (rst == Logic4::One && set == Logic4::One) {
        next_q_ = Logic4::X;
        return;
    }
    if (rst == Logic4::One) {
        next_q_ = Logic4::Zero;
        return;
    }
    if (set == Logic4::One) {
        next_q_ = Logic4::One;
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = rising_edge_ ? (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One)
                                : (prev_clk_ == Logic4::One && cur_clk == Logic4::Zero);

    if (is_edge) {
        Logic4 en = sim.get_pin_value(en_pin_)[0];
        if (en != Logic4::Zero) {
            next_q_ = sim.get_pin_value(d_pin_)[0];
        }
    }
}

void DFlipFlop::commit(SimulationEngine& sim) {
    current_q_ = next_q_;
    prev_clk_  = sim.get_pin_value(clk_pin_)[0];
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, invert4(current_q_)));
}

// ============================================================================
// TFlipFlop
// ============================================================================
TFlipFlop::TFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge)
    : Component(id, "TFlipFlop"), rising_edge_(rising_edge) {
    clk_pin_ = add_port(netlist, "clk",       PinDirection::Input,  1);
    t_pin_   = add_port(netlist, "t",         PinDirection::Input,  1);
    en_pin_  = add_port(netlist, "enable",    PinDirection::Input,  1);
    q_pin_   = add_port(netlist, "q",         PinDirection::Output, 1);
    qn_pin_  = add_port(netlist, "q_not",     PinDirection::Output, 1);
    rst_pin_ = add_port(netlist, "async_rst", PinDirection::Input,  1);
    set_pin_ = add_port(netlist, "async_set", PinDirection::Input,  1);
}

void TFlipFlop::sync_properties() {
    if (const auto* p = get_property("trigger")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "falling_edge") rising_edge_ = false;
        else if (s == "rising_edge") rising_edge_ = true;
    }
}

void TFlipFlop::reset(SimulationEngine& sim) {
    sync_properties();
    current_q_ = Logic4::Zero;
    next_q_    = Logic4::Zero;
    prev_clk_  = Logic4::Zero;
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, Logic4::One));
}

void TFlipFlop::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 rst = sim.get_pin_value(rst_pin_)[0];
    Logic4 set = sim.get_pin_value(set_pin_)[0];

    if (rst == Logic4::One && set == Logic4::One) {
        next_q_ = Logic4::X;
        return;
    }
    if (rst == Logic4::One) {
        next_q_ = Logic4::Zero;
        return;
    }
    if (set == Logic4::One) {
        next_q_ = Logic4::One;
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = rising_edge_ ? (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One)
                                : (prev_clk_ == Logic4::One && cur_clk == Logic4::Zero);

    if (is_edge) {
        Logic4 en = sim.get_pin_value(en_pin_)[0];
        if (en != Logic4::Zero) {
            Logic4 t_val = sim.get_pin_value(t_pin_)[0];
            if (t_val == Logic4::One) {
                next_q_ = invert4(current_q_);
            } else if (t_val == Logic4::X || t_val == Logic4::Z) {
                next_q_ = Logic4::X;
            }
        }
    }
}

void TFlipFlop::commit(SimulationEngine& sim) {
    current_q_ = next_q_;
    prev_clk_  = sim.get_pin_value(clk_pin_)[0];
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, invert4(current_q_)));
}

// ============================================================================
// JKFlipFlop
// ============================================================================
JKFlipFlop::JKFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge)
    : Component(id, "JKFlipFlop"), rising_edge_(rising_edge) {
    clk_pin_ = add_port(netlist, "clk",       PinDirection::Input,  1);
    j_pin_   = add_port(netlist, "j",         PinDirection::Input,  1);
    k_pin_   = add_port(netlist, "k",         PinDirection::Input,  1);
    en_pin_  = add_port(netlist, "enable",    PinDirection::Input,  1);
    q_pin_   = add_port(netlist, "q",         PinDirection::Output, 1);
    qn_pin_  = add_port(netlist, "q_not",     PinDirection::Output, 1);
    rst_pin_ = add_port(netlist, "async_rst", PinDirection::Input,  1);
    set_pin_ = add_port(netlist, "async_set", PinDirection::Input,  1);
}

void JKFlipFlop::sync_properties() {
    if (const auto* p = get_property("trigger")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "falling_edge") rising_edge_ = false;
        else if (s == "rising_edge") rising_edge_ = true;
    }
}

void JKFlipFlop::reset(SimulationEngine& sim) {
    sync_properties();
    current_q_ = Logic4::Zero;
    next_q_    = Logic4::Zero;
    prev_clk_  = Logic4::Zero;
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, Logic4::One));
}

void JKFlipFlop::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 rst = sim.get_pin_value(rst_pin_)[0];
    Logic4 set = sim.get_pin_value(set_pin_)[0];

    if (rst == Logic4::One && set == Logic4::One) {
        next_q_ = Logic4::X;
        return;
    }
    if (rst == Logic4::One) {
        next_q_ = Logic4::Zero;
        return;
    }
    if (set == Logic4::One) {
        next_q_ = Logic4::One;
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = rising_edge_ ? (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One)
                                : (prev_clk_ == Logic4::One && cur_clk == Logic4::Zero);

    if (is_edge) {
        Logic4 en = sim.get_pin_value(en_pin_)[0];
        if (en != Logic4::Zero) {
            Logic4 j = sim.get_pin_value(j_pin_)[0];
            Logic4 k = sim.get_pin_value(k_pin_)[0];

            if (j == Logic4::Zero && k == Logic4::Zero) {
                next_q_ = current_q_;
            } else if (j == Logic4::Zero && k == Logic4::One) {
                next_q_ = Logic4::Zero;
            } else if (j == Logic4::One && k == Logic4::Zero) {
                next_q_ = Logic4::One;
            } else if (j == Logic4::One && k == Logic4::One) {
                next_q_ = invert4(current_q_);
            } else {
                next_q_ = Logic4::X;
            }
        }
    }
}

void JKFlipFlop::commit(SimulationEngine& sim) {
    current_q_ = next_q_;
    prev_clk_  = sim.get_pin_value(clk_pin_)[0];
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, invert4(current_q_)));
}

// ============================================================================
// SRFlipFlop
// ============================================================================
SRFlipFlop::SRFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge)
    : Component(id, "SRFlipFlop"), rising_edge_(rising_edge) {
    clk_pin_ = add_port(netlist, "clk",       PinDirection::Input,  1);
    s_pin_   = add_port(netlist, "s",         PinDirection::Input,  1);
    r_pin_   = add_port(netlist, "r",         PinDirection::Input,  1);
    en_pin_  = add_port(netlist, "enable",    PinDirection::Input,  1);
    q_pin_   = add_port(netlist, "q",         PinDirection::Output, 1);
    qn_pin_  = add_port(netlist, "q_not",     PinDirection::Output, 1);
    rst_pin_ = add_port(netlist, "async_rst", PinDirection::Input,  1);
    set_pin_ = add_port(netlist, "async_set", PinDirection::Input,  1);
}

void SRFlipFlop::sync_properties() {
    if (const auto* p = get_property("trigger")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "falling_edge") rising_edge_ = false;
        else if (s == "rising_edge") rising_edge_ = true;
    }
}

void SRFlipFlop::reset(SimulationEngine& sim) {
    sync_properties();
    current_q_ = Logic4::Zero;
    next_q_    = Logic4::Zero;
    prev_clk_  = Logic4::Zero;
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, Logic4::One));
}

void SRFlipFlop::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 rst = sim.get_pin_value(rst_pin_)[0];
    Logic4 set = sim.get_pin_value(set_pin_)[0];

    if (rst == Logic4::One && set == Logic4::One) {
        next_q_ = Logic4::X;
        return;
    }
    if (rst == Logic4::One) {
        next_q_ = Logic4::Zero;
        return;
    }
    if (set == Logic4::One) {
        next_q_ = Logic4::One;
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = rising_edge_ ? (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One)
                                : (prev_clk_ == Logic4::One && cur_clk == Logic4::Zero);

    if (is_edge) {
        Logic4 en = sim.get_pin_value(en_pin_)[0];
        if (en != Logic4::Zero) {
            Logic4 s = sim.get_pin_value(s_pin_)[0];
            Logic4 r = sim.get_pin_value(r_pin_)[0];

            if (s == Logic4::Zero && r == Logic4::Zero) {
                next_q_ = current_q_;
            } else if (s == Logic4::Zero && r == Logic4::One) {
                next_q_ = Logic4::Zero;
            } else if (s == Logic4::One && r == Logic4::Zero) {
                next_q_ = Logic4::One;
            } else if (s == Logic4::One && r == Logic4::One) {
                next_q_ = Logic4::X;
            } else {
                next_q_ = Logic4::X;
            }
        }
    }
}

void SRFlipFlop::commit(SimulationEngine& sim) {
    current_q_ = next_q_;
    prev_clk_  = sim.get_pin_value(clk_pin_)[0];
    sim.stage_pin_value(q_pin_,  LogicVector(1, current_q_));
    sim.stage_pin_value(qn_pin_, LogicVector(1, invert4(current_q_)));
}

// ============================================================================
// Register (MultiBitRegister)
// ============================================================================
Register::Register(ComponentId id, Netlist& netlist, uint8_t width, bool async_clear)
    : Component(id, "Register"),
      width_(width ? width : 1),
      async_clear_(async_clear),
      current_q_(width ? width : 1, Logic4::Zero),
      next_q_(width ? width : 1, Logic4::Zero) {
    clk_pin_   = add_port(netlist, "clk",   PinDirection::Input,  1);
    d_pin_     = add_port(netlist, "d",     PinDirection::Input,  width_);
    q_pin_     = add_port(netlist, "q",     PinDirection::Output, width_);
    load_pin_  = add_port(netlist, "load",  PinDirection::Input,  1);
    clear_pin_ = add_port(netlist, "clear", PinDirection::Input,  1);
}

void Register::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64 && w != width_) {
            width_ = w;
            current_q_ = LogicVector(width_, Logic4::Zero);
            next_q_    = LogicVector(width_, Logic4::Zero);
        }
    }
}

void Register::reset(SimulationEngine& sim) {
    sync_properties();
    current_q_ = LogicVector(width_, Logic4::Zero);
    next_q_    = LogicVector(width_, Logic4::Zero);
    prev_clk_  = Logic4::Zero;
    sim.stage_pin_value(q_pin_, current_q_);
}

void Register::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 clr = sim.get_pin_value(clear_pin_)[0];
    if (clr == Logic4::One) {
        next_q_ = LogicVector::all_zeros(width_);
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);

    if (is_edge) {
        Logic4 ld = sim.get_pin_value(load_pin_)[0];
        if (ld != Logic4::Zero) { // Default enabled if unconnected (Z) or 1
            next_q_ = sim.get_pin_value(d_pin_);
        }
    }
}

void Register::commit(SimulationEngine& sim) {
    current_q_ = next_q_;
    prev_clk_  = sim.get_pin_value(clk_pin_)[0];
    sim.stage_pin_value(q_pin_, current_q_);
}

// ============================================================================
// ShiftRegister
// ============================================================================
ShiftRegister::ShiftRegister(ComponentId id, Netlist& netlist, uint8_t width,
                             Direction dir)
    : Component(id, "ShiftRegister"),
      width_(width ? width : 1),
      dir_(dir),
      current_state_(width ? width : 1, Logic4::Zero),
      next_state_(width ? width : 1, Logic4::Zero) {
    clk_pin_  = add_port(netlist, "clk",  PinDirection::Input,  1);
    sin_pin_  = add_port(netlist, "sin",  PinDirection::Input,  1);
    pout_pin_ = add_port(netlist, "pout", PinDirection::Output, width_);
    sout_pin_ = add_port(netlist, "sout", PinDirection::Output, 1);
    din_pin_  = add_port(netlist, "din",  PinDirection::Input,  width_);
    load_pin_ = add_port(netlist, "load", PinDirection::Input,  1);
    en_pin_   = add_port(netlist, "en",   PinDirection::Input,  1);

    // Mark pout_pin_ as adaptive for seamless connection to 1-bit, 8-bit, or full N-bit wires
    if (Pin* p = netlist.get_pin(pout_pin_)) {
        p->is_adaptive = true;
    }
}

void ShiftRegister::sync_properties() {
    if (const auto* p = get_property("direction")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "right") dir_ = Direction::Right;
        else if (s == "left") dir_ = Direction::Left;
    }
}

void ShiftRegister::reset(SimulationEngine& sim) {
    sync_properties();
    current_state_ = LogicVector(width_, Logic4::Zero);
    next_state_    = LogicVector(width_, Logic4::Zero);
    prev_clk_      = Logic4::Zero;

    const Pin* p2 = sim.netlist().get_pin(pout_pin_);
    uint8_t p2_w = p2 ? p2->bit_width : width_;
    if (p2_w == 1) {
        Logic4 s_bit = (dir_ == Direction::Left) ? current_state_[width_ - 1] : current_state_[0];
        sim.stage_pin_value(pout_pin_, LogicVector(1, s_bit));
    } else if (p2_w < width_) {
        sim.stage_pin_value(pout_pin_, current_state_.slice(0, p2_w));
    } else {
        sim.stage_pin_value(pout_pin_, current_state_);
    }
    Logic4 sout_bit = (dir_ == Direction::Left) ? current_state_[width_ - 1] : current_state_[0];
    sim.stage_pin_value(sout_pin_, LogicVector(1, sout_bit));
}

void ShiftRegister::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);

    if (is_edge) {
        Logic4 ld = sim.get_pin_value(load_pin_)[0];
        Logic4 en = sim.get_pin_value(en_pin_)[0];

        if (ld == Logic4::One) {
            next_state_ = sim.get_pin_value(din_pin_);
        } else if (en != Logic4::Zero) {
            Logic4 serial_in = sim.get_pin_value(sin_pin_)[0];
            uint64_t val = 0, unk = 0, hiz = 0;

            if (dir_ == Direction::Left) {
                // Shift left: bit 0 receives sin, bits 1..width-1 receive bits 0..width-2
                for (uint8_t i = 1; i < width_; ++i) {
                    Logic4 b = current_state_[i - 1];
                    if (b == Logic4::One) val |= (1ULL << i);
                    else if (b == Logic4::X) unk |= (1ULL << i);
                    else if (b == Logic4::Z) hiz |= (1ULL << i);
                }
                if (serial_in == Logic4::One) val |= 1ULL;
                else if (serial_in == Logic4::X) unk |= 1ULL;
                else if (serial_in == Logic4::Z) hiz |= 1ULL;
            } else {
                // Shift right: bit width-1 receives sin, bits 0..width-2 receive bits 1..width-1
                for (uint8_t i = 0; i < width_ - 1; ++i) {
                    Logic4 b = current_state_[i + 1];
                    if (b == Logic4::One) val |= (1ULL << i);
                    else if (b == Logic4::X) unk |= (1ULL << i);
                    else if (b == Logic4::Z) hiz |= (1ULL << i);
                }
                uint8_t top = width_ - 1;
                if (serial_in == Logic4::One) val |= (1ULL << top);
                else if (serial_in == Logic4::X) unk |= (1ULL << top);
                else if (serial_in == Logic4::Z) hiz |= (1ULL << top);
            }
            next_state_ = LogicVector(width_, val, unk, hiz);
        }
    }
}

void ShiftRegister::commit(SimulationEngine& sim) {
    current_state_ = next_state_;
    prev_clk_      = sim.get_pin_value(clk_pin_)[0];

    const Pin* p2 = sim.netlist().get_pin(pout_pin_);
    uint8_t p2_w = p2 ? p2->bit_width : width_;

    if (p2_w == 1) {
        Logic4 s_bit = (dir_ == Direction::Left) ? current_state_[width_ - 1] : current_state_[0];
        sim.stage_pin_value(pout_pin_, LogicVector(1, s_bit));
    } else if (p2_w < width_) {
        sim.stage_pin_value(pout_pin_, current_state_.slice(0, p2_w));
    } else {
        sim.stage_pin_value(pout_pin_, current_state_);
    }

    Logic4 sout_bit = (dir_ == Direction::Left) ? current_state_[width_ - 1] : current_state_[0];
    sim.stage_pin_value(sout_pin_, LogicVector(1, sout_bit));
}

// ============================================================================
// BinaryCounter
// ============================================================================
BinaryCounter::BinaryCounter(ComponentId id, Netlist& netlist, uint8_t width,
                             Direction dir)
    : Component(id, "BinaryCounter"),
      width_(width ? width : 1),
      dir_(dir) {
    clk_pin_     = add_port(netlist, "clk",     PinDirection::Input,  1);
    reset_pin_   = add_port(netlist, "reset",   PinDirection::Input,  1);
    en_pin_      = add_port(netlist, "enable",  PinDirection::Input,  1);
    count_pin_   = add_port(netlist, "count",   PinDirection::Output, width_);
    rco_pin_     = add_port(netlist, "rco",     PinDirection::Output, 1);
    up_down_pin_ = add_port(netlist, "up_down", PinDirection::Input,  1);
    load_pin_    = add_port(netlist, "load",    PinDirection::Input,  1);
    din_pin_     = add_port(netlist, "data_in", PinDirection::Input,  width_);
}

void BinaryCounter::sync_properties() {
    if (const auto* p = get_property("direction")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "down") dir_ = Direction::Down;
        else if (s == "up") dir_ = Direction::Up;
    }
}

void BinaryCounter::reset(SimulationEngine& sim) {
    sync_properties();
    count_      = 0;
    next_count_ = 0;
    prev_clk_   = Logic4::Zero;
    rco_        = false;
    sim.stage_pin_value(count_pin_, LogicVector::from_uint64(width_, count_));
    sim.stage_pin_value(rco_pin_,   LogicVector(1, Logic4::Zero));
}

void BinaryCounter::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 rst = sim.get_pin_value(reset_pin_)[0];
    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);

    if (rst == Logic4::One) {
        next_count_ = 0;
        return;
    }

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    bool is_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);

    if (is_edge) {
        Logic4 ld = sim.get_pin_value(load_pin_)[0];
        Logic4 en = sim.get_pin_value(en_pin_)[0];

        if (ld == Logic4::One) {
            const auto& din = sim.get_pin_value(din_pin_);
            next_count_ = din.to_uint64().value_or(0) & mask;
        } else if (en != Logic4::Zero) {
            bool up = (dir_ == Direction::Up);
            Logic4 ud = sim.get_pin_value(up_down_pin_)[0];
            if (ud == Logic4::One) up = true;
            else if (ud == Logic4::Zero) up = false;

            if (up) {
                next_count_ = (count_ + 1) & mask;
            } else {
                next_count_ = (count_ == 0 ? mask : count_ - 1) & mask;
            }
        }
    }
}

void BinaryCounter::commit(SimulationEngine& sim) {
    count_    = next_count_;
    prev_clk_ = sim.get_pin_value(clk_pin_)[0];

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    Logic4 en = sim.get_pin_value(en_pin_)[0];

    bool up = (dir_ == Direction::Up);
    Logic4 ud = sim.get_pin_value(up_down_pin_)[0];
    if (ud == Logic4::One) up = true;
    else if (ud == Logic4::Zero) up = false;

    rco_ = (en != Logic4::Zero) && (up ? (count_ == mask) : (count_ == 0));

    sim.stage_pin_value(count_pin_, LogicVector::from_uint64(width_, count_));
    sim.stage_pin_value(rco_pin_,   LogicVector(1, rco_ ? Logic4::One : Logic4::Zero));
}

} // namespace logicpp::core
