#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/property_utils.hpp"
#include <algorithm>

namespace logicpp::core {

namespace {
inline Logic4 and4(Logic4 a, Logic4 b) {
    if (a == Logic4::Zero || b == Logic4::Zero) return Logic4::Zero;
    if (a == Logic4::One && b == Logic4::One) return Logic4::One;
    return Logic4::X;
}

inline Logic4 or4(Logic4 a, Logic4 b) {
    if (a == Logic4::One || b == Logic4::One) return Logic4::One;
    if (a == Logic4::Zero && b == Logic4::Zero) return Logic4::Zero;
    return Logic4::X;
}

inline Logic4 xor4(Logic4 a, Logic4 b) {
    if (a == Logic4::X || a == Logic4::Z || b == Logic4::X || b == Logic4::Z) return Logic4::X;
    return (a == b) ? Logic4::Zero : Logic4::One;
}

inline uint8_t calc_shamt_width(uint8_t width) {
    if (width <= 1) return 1;
    uint8_t w = 1;
    while ((1ULL << w) < width && w < 64) w++;
    return w;
}
} // namespace

// ============================================================================
// Adder
// ============================================================================
Adder::Adder(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "Adder"), width_(width ? width : 1) {
    a_pin_    = add_port(netlist, "a",    PinDirection::Input,  width_);
    b_pin_    = add_port(netlist, "b",    PinDirection::Input,  width_);
    cin_pin_  = add_port(netlist, "cin",  PinDirection::Input,  1);
    sum_pin_  = add_port(netlist, "sum",  PinDirection::Output, width_);
    cout_pin_ = add_port(netlist, "cout", PinDirection::Output, 1);
}

void Adder::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
}

void Adder::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Adder::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& a_vec = sim.get_pin_value(a_pin_);
    const auto& b_vec = sim.get_pin_value(b_pin_);
    const auto& cin_vec = sim.get_pin_value(cin_pin_);

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);

    if (a_vec.is_fully_known() && b_vec.is_fully_known() && cin_vec.is_fully_known()) {
        uint64_t a = a_vec.to_uint64().value() & mask;
        uint64_t b = b_vec.to_uint64().value() & mask;
        uint64_t cin = (cin_vec[0] == Logic4::One) ? 1 : 0;
        uint64_t sum_raw = a + b + cin;
        uint64_t sum = sum_raw & mask;
        uint64_t cout = (width_ >= 64) ? (((sum_raw < a) || (cin != 0 && sum_raw == a)) ? 1ULL : 0ULL) : ((sum_raw > mask) ? 1ULL : 0ULL);
        sim.stage_pin_value(sum_pin_, LogicVector::from_uint64(width_, sum));
        sim.stage_pin_value(cout_pin_, LogicVector(1, cout ? Logic4::One : Logic4::Zero));
    } else {
        uint64_t s_val = 0, s_unk = 0, s_hiz = 0;
        Logic4 c = cin_vec[0];
        for (uint8_t i = 0; i < width_; ++i) {
            Logic4 ai = a_vec[i];
            Logic4 bi = b_vec[i];
            Logic4 si = xor4(xor4(ai, bi), c);
            if (si == Logic4::One) s_val |= (1ULL << i);
            else if (si == Logic4::X) s_unk |= (1ULL << i);
            else if (si == Logic4::Z) s_hiz |= (1ULL << i);
            c = or4(and4(ai, bi), and4(c, xor4(ai, bi)));
        }
        sim.stage_pin_value(sum_pin_, LogicVector(width_, s_val, s_unk, s_hiz));
        sim.stage_pin_value(cout_pin_, LogicVector(1, c));
    }
}

// ============================================================================
// Subtractor
// ============================================================================
Subtractor::Subtractor(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "Subtractor"), width_(width ? width : 1) {
    a_pin_    = add_port(netlist, "a",    PinDirection::Input,  width_);
    b_pin_    = add_port(netlist, "b",    PinDirection::Input,  width_);
    bin_pin_  = add_port(netlist, "bin",  PinDirection::Input,  1);
    diff_pin_ = add_port(netlist, "diff", PinDirection::Output, width_);
    bout_pin_ = add_port(netlist, "bout", PinDirection::Output, 1);
}

void Subtractor::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
}

void Subtractor::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Subtractor::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& a_vec = sim.get_pin_value(a_pin_);
    const auto& b_vec = sim.get_pin_value(b_pin_);
    const auto& bin_vec = sim.get_pin_value(bin_pin_);

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);

    if (a_vec.is_fully_known() && b_vec.is_fully_known() && bin_vec.is_fully_known()) {
        uint64_t a = a_vec.to_uint64().value() & mask;
        uint64_t b = b_vec.to_uint64().value() & mask;
        uint64_t bin = (bin_vec[0] == Logic4::One) ? 1 : 0;
        uint64_t diff = (a - b - bin) & mask;
        uint64_t bout = ((a < b) || (bin != 0 && a == b)) ? 1ULL : 0ULL;
        sim.stage_pin_value(diff_pin_, LogicVector::from_uint64(width_, diff));
        sim.stage_pin_value(bout_pin_, LogicVector(1, bout ? Logic4::One : Logic4::Zero));
    } else {
        uint64_t d_val = 0, d_unk = 0, d_hiz = 0;
        Logic4 b_in = bin_vec[0];
        for (uint8_t i = 0; i < width_; ++i) {
            Logic4 ai = a_vec[i];
            Logic4 bi = b_vec[i];
            Logic4 di = xor4(xor4(ai, bi), b_in);
            if (di == Logic4::One) d_val |= (1ULL << i);
            else if (di == Logic4::X) d_unk |= (1ULL << i);
            else if (di == Logic4::Z) d_hiz |= (1ULL << i);
            Logic4 not_a = (ai == Logic4::One) ? Logic4::Zero : (ai == Logic4::Zero ? Logic4::One : Logic4::X);
            Logic4 x = xor4(ai, bi);
            Logic4 not_x = (x == Logic4::One) ? Logic4::Zero : (x == Logic4::Zero ? Logic4::One : Logic4::X);
            b_in = or4(and4(not_a, bi), and4(not_x, b_in));
        }
        sim.stage_pin_value(diff_pin_, LogicVector(width_, d_val, d_unk, d_hiz));
        sim.stage_pin_value(bout_pin_, LogicVector(1, b_in));
    }
}

// ============================================================================
// Multiplier
// ============================================================================
Multiplier::Multiplier(ComponentId id, Netlist& netlist, uint8_t width, uint8_t output_width)
    : Component(id, "Multiplier"),
      width_(width ? width : 1),
      output_width_(output_width ? std::min<uint8_t>(output_width, 64)
                                 : std::min<uint8_t>(64, static_cast<uint8_t>(width_ * 2))) {
    a_pin_    = add_port(netlist, "a",    PinDirection::Input,  width_);
    b_pin_    = add_port(netlist, "b",    PinDirection::Input,  width_);
    prod_pin_ = add_port(netlist, "prod", PinDirection::Output, output_width_);
}

void Multiplier::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("output_width")) {
        auto ow = static_cast<uint8_t>(parse_uint64_from_prop(*p, output_width_));
        if (ow > 0 && ow <= 64) output_width_ = ow;
    }
}

void Multiplier::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Multiplier::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& a_vec = sim.get_pin_value(a_pin_);
    const auto& b_vec = sim.get_pin_value(b_pin_);

    uint64_t in_mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    uint64_t out_mask = (output_width_ >= 64) ? ~0ULL : ((1ULL << output_width_) - 1ULL);

    if (a_vec.is_fully_known() && (a_vec.to_uint64().value() & in_mask) == 0) {
        sim.stage_pin_value(prod_pin_, LogicVector::all_zeros(output_width_));
        return;
    }
    if (b_vec.is_fully_known() && (b_vec.to_uint64().value() & in_mask) == 0) {
        sim.stage_pin_value(prod_pin_, LogicVector::all_zeros(output_width_));
        return;
    }

    if (!a_vec.is_fully_known() || !b_vec.is_fully_known()) {
        sim.stage_pin_value(prod_pin_, LogicVector::all_x(output_width_));
        return;
    }

    uint64_t a_val = a_vec.to_uint64().value() & in_mask;
    uint64_t b_val = b_vec.to_uint64().value() & in_mask;
    uint64_t prod_val = (a_val * b_val) & out_mask;

    sim.stage_pin_value(prod_pin_, LogicVector::from_uint64(output_width_, prod_val));
}

// ============================================================================
// Divider
// ============================================================================
Divider::Divider(ComponentId id, Netlist& netlist, uint8_t width, bool is_signed)
    : Component(id, "Divider"), width_(width ? width : 1), is_signed_(is_signed) {
    num_pin_  = add_port(netlist, "numerator",   PinDirection::Input,  width_);
    den_pin_  = add_port(netlist, "denominator", PinDirection::Input,  width_);
    quot_pin_ = add_port(netlist, "quotient",    PinDirection::Output, width_);
    rem_pin_  = add_port(netlist, "remainder",   PinDirection::Output, width_);
}

void Divider::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("mode")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "signed") is_signed_ = true;
        else if (s == "unsigned") is_signed_ = false;
    }
}

void Divider::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Divider::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& num_vec = sim.get_pin_value(num_pin_);
    const auto& den_vec = sim.get_pin_value(den_pin_);

    if (!num_vec.is_fully_known() || !den_vec.is_fully_known()) {
        sim.stage_pin_value(quot_pin_, LogicVector::all_x(width_));
        sim.stage_pin_value(rem_pin_,  LogicVector::all_x(width_));
        return;
    }

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    uint64_t den_raw = den_vec.to_uint64().value() & mask;
    uint64_t num_raw = num_vec.to_uint64().value() & mask;

    if (den_raw == 0) {
        sim.stage_pin_value(quot_pin_, LogicVector::all_x(width_));
        sim.stage_pin_value(rem_pin_,  LogicVector::all_x(width_));
        return;
    }

    if (!is_signed_) {
        uint64_t q = (num_raw / den_raw) & mask;
        uint64_t r = (num_raw % den_raw) & mask;
        sim.stage_pin_value(quot_pin_, LogicVector::from_uint64(width_, q));
        sim.stage_pin_value(rem_pin_,  LogicVector::from_uint64(width_, r));
    } else {
        int64_t num_s = to_signed_int64(num_raw, width_);
        int64_t den_s = to_signed_int64(den_raw, width_);

        int64_t q_s = 0;
        int64_t r_s = 0;
        if (num_s == std::numeric_limits<int64_t>::min() && den_s == -1) {
            q_s = num_s;
            r_s = 0;
        } else {
            q_s = num_s / den_s;
            r_s = num_s % den_s;
        }
        uint64_t q_u = static_cast<uint64_t>(q_s) & mask;
        uint64_t r_u = static_cast<uint64_t>(r_s) & mask;
        sim.stage_pin_value(quot_pin_, LogicVector::from_uint64(width_, q_u));
        sim.stage_pin_value(rem_pin_,  LogicVector::from_uint64(width_, r_u));
    }
}

// ============================================================================
// Negator
// ============================================================================
Negator::Negator(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "Negator"), width_(width ? width : 1) {
    in_pin_  = add_port(netlist, "in",  PinDirection::Input,  width_);
    out_pin_ = add_port(netlist, "out", PinDirection::Output, width_);
}

void Negator::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
}

void Negator::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Negator::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& in_vec = sim.get_pin_value(in_pin_);
    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);

    if (in_vec.is_fully_known()) {
        uint64_t v = in_vec.to_uint64().value() & mask;
        uint64_t neg_v = (0ULL - v) & mask;
        sim.stage_pin_value(out_pin_, LogicVector::from_uint64(width_, neg_v));
    } else {
        // ~in + 1
        uint64_t s_val = 0, s_unk = 0, s_hiz = 0;
        Logic4 c = Logic4::One;
        for (uint8_t i = 0; i < width_; ++i) {
            Logic4 bi = in_vec[i];
            Logic4 not_bi = (bi == Logic4::One) ? Logic4::Zero : (bi == Logic4::Zero ? Logic4::One : Logic4::X);
            Logic4 si = xor4(not_bi, c);
            if (si == Logic4::One) s_val |= (1ULL << i);
            else if (si == Logic4::X) s_unk |= (1ULL << i);
            else if (si == Logic4::Z) s_hiz |= (1ULL << i);
            c = and4(not_bi, c);
        }
        sim.stage_pin_value(out_pin_, LogicVector(width_, s_val, s_unk, s_hiz));
    }
}

// ============================================================================
// Comparator
// ============================================================================
Comparator::Comparator(ComponentId id, Netlist& netlist, uint8_t width, bool is_signed)
    : Component(id, "Comparator"), width_(width ? width : 1), is_signed_(is_signed) {
    a_pin_  = add_port(netlist, "a",  PinDirection::Input,  width_);
    b_pin_  = add_port(netlist, "b",  PinDirection::Input,  width_);
    lt_pin_ = add_port(netlist, "lt", PinDirection::Output, 1);
    eq_pin_ = add_port(netlist, "eq", PinDirection::Output, 1);
    gt_pin_ = add_port(netlist, "gt", PinDirection::Output, 1);
}

void Comparator::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("mode")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "signed") is_signed_ = true;
        else if (s == "unsigned") is_signed_ = false;
    }
}

void Comparator::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Comparator::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& a_vec = sim.get_pin_value(a_pin_);
    const auto& b_vec = sim.get_pin_value(b_pin_);

    if (!a_vec.is_fully_known() || !b_vec.is_fully_known()) {
        sim.stage_pin_value(lt_pin_, LogicVector(1, Logic4::X));
        sim.stage_pin_value(eq_pin_, LogicVector(1, Logic4::X));
        sim.stage_pin_value(gt_pin_, LogicVector(1, Logic4::X));
        return;
    }

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    uint64_t a = a_vec.to_uint64().value() & mask;
    uint64_t b = b_vec.to_uint64().value() & mask;

    bool lt = false, eq = false, gt = false;
    if (!is_signed_) {
        lt = (a < b);
        eq = (a == b);
        gt = (a > b);
    } else {
        int64_t as = to_signed_int64(a, width_);
        int64_t bs = to_signed_int64(b, width_);
        lt = (as < bs);
        eq = (as == bs);
        gt = (as > bs);
    }

    sim.stage_pin_value(lt_pin_, LogicVector(1, lt ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(eq_pin_, LogicVector(1, eq ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(gt_pin_, LogicVector(1, gt ? Logic4::One : Logic4::Zero));
}

// ============================================================================
// Shifter
// ============================================================================
Shifter::Shifter(ComponentId id, Netlist& netlist, uint8_t width, Mode default_mode)
    : Component(id, "Shifter"),
      width_(width ? width : 1),
      mode_(default_mode) {
    shamt_width_ = calc_shamt_width(width_);
    data_in_pin_  = add_port(netlist, "data_in",  PinDirection::Input,  width_);
    shamt_pin_    = add_port(netlist, "shamt",    PinDirection::Input,  shamt_width_);
    dir_pin_      = add_port(netlist, "dir",      PinDirection::Input,  1);
    data_out_pin_ = add_port(netlist, "data_out", PinDirection::Output, width_);
}

void Shifter::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("mode")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "sll") mode_ = Mode::SLL;
        else if (s == "srl") mode_ = Mode::SRL;
        else if (s == "sra") mode_ = Mode::SRA;
        else if (s == "rol") mode_ = Mode::ROL;
        else if (s == "ror") mode_ = Mode::ROR;
    }
}

void Shifter::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Shifter::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& data_in = sim.get_pin_value(data_in_pin_);
    const auto& shamt_vec = sim.get_pin_value(shamt_pin_);
    const auto& dir_vec = sim.get_pin_value(dir_pin_);

    if (!data_in.is_fully_known() || !shamt_vec.is_fully_known()) {
        sim.stage_pin_value(data_out_pin_, LogicVector::all_x(width_));
        return;
    }

    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    uint64_t val = data_in.to_uint64().value() & mask;
    uint64_t shamt = shamt_vec.to_uint64().value();

    Mode eff_mode = mode_;
    if (dir_vec.is_fully_known()) {
        uint64_t dir_val = dir_vec.to_uint64().value();
        if (dir_val <= 4) {
            eff_mode = static_cast<Mode>(dir_val);
        }
    }

    uint64_t res = 0;
    switch (eff_mode) {
        case Mode::SLL: {
            if (shamt >= width_) res = 0;
            else res = (val << shamt) & mask;
            break;
        }
        case Mode::SRL: {
            if (shamt >= width_) res = 0;
            else res = (val >> shamt) & mask;
            break;
        }
        case Mode::SRA: {
            int64_t sval = to_signed_int64(val, width_);
            if (shamt >= width_) {
                res = (sval < 0) ? mask : 0ULL;
            } else {
                res = static_cast<uint64_t>(sval >> shamt) & mask;
            }
            break;
        }
        case Mode::ROL: {
            uint32_t s = static_cast<uint32_t>(shamt % width_);
            res = (s == 0) ? val : (((val << s) | (val >> (width_ - s))) & mask);
            break;
        }
        case Mode::ROR: {
            uint32_t s = static_cast<uint32_t>(shamt % width_);
            res = (s == 0) ? val : (((val >> s) | (val << (width_ - s))) & mask);
            break;
        }
    }

    sim.stage_pin_value(data_out_pin_, LogicVector::from_uint64(width_, res));
}

} // namespace logicpp::core
