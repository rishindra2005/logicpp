#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <optional>
#include <algorithm>
#include <span>
#include <ostream>
#include <format>
#include <charconv>
#include <limits>

namespace logicpp::core {

// ============================================================================
// Entity Identifiers and Time Types
// ============================================================================
using SimTime       = uint64_t;
using DeltaCycle    = uint32_t;
using EventSequence = uint64_t;
using ComponentId   = uint32_t;
using NetId         = uint32_t;
using PinId         = uint32_t;

constexpr SimTime     InfiniteSimTime    = std::numeric_limits<SimTime>::max();
constexpr DeltaCycle  MaxDeltaCycle      = std::numeric_limits<DeltaCycle>::max();
constexpr ComponentId InvalidComponentId = std::numeric_limits<ComponentId>::max();
constexpr NetId       InvalidNetId       = std::numeric_limits<NetId>::max();
constexpr PinId       InvalidPinId       = std::numeric_limits<PinId>::max();

// ============================================================================
// 1. Logic4: 4-State Logic Enumeration (IEEE 1364 Verilog)
// ============================================================================
enum class Logic4 : uint8_t {
    Zero = 0,
    One = 1,
    Z = 2,
    X = 3
};

constexpr char to_char(Logic4 s) noexcept {
    switch (s) {
        case Logic4::Zero: return '0';
        case Logic4::One:  return '1';
        case Logic4::Z:    return 'z';
        case Logic4::X:    return 'x';
    }
    return 'x';
}

constexpr Logic4 logic4_from_char(char c) noexcept {
    switch (c) {
        case '0': return Logic4::Zero;
        case '1': return Logic4::One;
        case 'z': case 'Z': return Logic4::Z;
        default:  return Logic4::X;
    }
}

// ============================================================================
// 2. Logic9: IEEE 1164 9-State Logic Enumeration
// ============================================================================
enum class Logic9 : uint8_t {
    U = 0,        // Uninitialized
    X = 1,        // Forcing Unknown
    Zero = 2,     // Forcing 0
    One = 3,      // Forcing 1
    Z = 4,        // High Impedance
    W = 5,        // Weak Unknown
    L = 6,        // Weak 0 (Pull-Down)
    H = 7,        // Weak 1 (Pull-Up)
    DontCare = 8  // Don't Care (-)
};

constexpr char to_char(Logic9 s) noexcept {
    switch (s) {
        case Logic9::U:        return 'U';
        case Logic9::X:        return 'X';
        case Logic9::Zero:     return '0';
        case Logic9::One:      return '1';
        case Logic9::Z:        return 'Z';
        case Logic9::W:        return 'W';
        case Logic9::L:        return 'L';
        case Logic9::H:        return 'H';
        case Logic9::DontCare: return '-';
    }
    return 'X';
}

constexpr Logic9 logic9_from_char(char c) noexcept {
    switch (c) {
        case 'u': case 'U': return Logic9::U;
        case 'x': case 'X': return Logic9::X;
        case '0':           return Logic9::Zero;
        case '1':           return Logic9::One;
        case 'z': case 'Z': return Logic9::Z;
        case 'w': case 'W': return Logic9::W;
        case 'l': case 'L': return Logic9::L;
        case 'h': case 'H': return Logic9::H;
        case '-':           return Logic9::DontCare;
        default:            return Logic9::X;
    }
}

constexpr Logic4 to_logic4(Logic9 s) noexcept {
    switch (s) {
        case Logic9::Zero: case Logic9::L: return Logic4::Zero;
        case Logic9::One:  case Logic9::H: return Logic4::One;
        case Logic9::Z:                    return Logic4::Z;
        default:                           return Logic4::X;
    }
}

constexpr Logic9 to_logic9(Logic4 s) noexcept {
    switch (s) {
        case Logic4::Zero: return Logic9::Zero;
        case Logic4::One:  return Logic9::One;
        case Logic4::Z:    return Logic9::Z;
        case Logic4::X:    return Logic9::X;
    }
    return Logic9::X;
}

// ============================================================================
// 3. IEEE 1164 Multi-Driver Contention Resolution Table
// ============================================================================
inline constexpr Logic9 IEEE1164_RESOLUTION_TABLE[9][9] = {
//       U         X         0         1         Z         W         L         H         -
/* U */ {Logic9::U,Logic9::U,Logic9::U,Logic9::U,Logic9::U,Logic9::U,Logic9::U,Logic9::U,Logic9::U},
/* X */ {Logic9::U,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X},
/* 0 */ {Logic9::U,Logic9::X,Logic9::Zero,Logic9::X,Logic9::Zero,Logic9::Zero,Logic9::Zero,Logic9::Zero,Logic9::X},
/* 1 */ {Logic9::U,Logic9::X,Logic9::X,Logic9::One,Logic9::One,Logic9::One,Logic9::One,Logic9::One,Logic9::X},
/* Z */ {Logic9::U,Logic9::X,Logic9::Zero,Logic9::One,Logic9::Z,Logic9::W,Logic9::L,Logic9::H,Logic9::X},
/* W */ {Logic9::U,Logic9::X,Logic9::Zero,Logic9::One,Logic9::W,Logic9::W,Logic9::W,Logic9::W,Logic9::X},
/* L */ {Logic9::U,Logic9::X,Logic9::Zero,Logic9::One,Logic9::L,Logic9::W,Logic9::L,Logic9::W,Logic9::X},
/* H */ {Logic9::U,Logic9::X,Logic9::Zero,Logic9::One,Logic9::H,Logic9::W,Logic9::W,Logic9::H,Logic9::X},
/* - */ {Logic9::U,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X,Logic9::X}
};

constexpr Logic9 resolve(Logic9 a, Logic9 b) noexcept {
    return IEEE1164_RESOLUTION_TABLE[static_cast<uint8_t>(a)][static_cast<uint8_t>(b)];
}

// ============================================================================
// 4. Net Pull Mode
// ============================================================================
enum class PullMode : uint8_t {
    None = 0,
    PullUp = 1,
    PullDown = 2
};

[[nodiscard]] constexpr std::string_view to_string(PullMode mode) noexcept {
    switch (mode) {
        case PullMode::None:     return "None";
        case PullMode::PullUp:   return "PullUp";
        case PullMode::PullDown: return "PullDown";
    }
    return "None";
}

// ============================================================================
// 5. LogicVector: 1 to 64-Bit Bit-Sliced Logic Vector
// ============================================================================
class LogicVector {
public:
    // Default constructor: 1-bit High-Z
    constexpr LogicVector() noexcept : width_(1), val_(0), unknown_(0), hiz_(1) {}

    // Uniform state constructor
    constexpr explicit LogicVector(uint8_t width, Logic4 state = Logic4::Zero) noexcept
        : width_(std::clamp<uint8_t>(width, 1, 64)), val_(0), unknown_(0), hiz_(0) {
        uint64_t m = mask();
        switch (state) {
            case Logic4::Zero: break;
            case Logic4::One:  val_ = m; break;
            case Logic4::Z:    hiz_ = m; break;
            case Logic4::X:    unknown_ = m; break;
        }
    }

    constexpr explicit LogicVector(uint8_t width, Logic9 state) noexcept
        : width_(std::clamp<uint8_t>(width, 1, 64)), val_(0), unknown_(0), hiz_(0) {
        uint64_t m = mask();
        switch (state) {
            case Logic9::Zero: case Logic9::L: break;
            case Logic9::One:  case Logic9::H: val_ = m; break;
            case Logic9::Z:                    hiz_ = m; break;
            default:                           unknown_ = m; break;
        }
    }

    // Raw triple constructor enforcing orthogonal invariant
    constexpr LogicVector(uint8_t width, uint64_t val, uint64_t unknown = 0, uint64_t hiz = 0) noexcept
        : width_(std::clamp<uint8_t>(width, 1, 64)) {
        uint64_t m = mask();
        hiz_ = hiz & m;
        unknown_ = (unknown & ~hiz_) & m;
        val_ = (val & ~(unknown_ | hiz_)) & m;
    }

    // Inspection
    [[nodiscard]] constexpr uint8_t width() const noexcept { return width_; }
    [[nodiscard]] constexpr uint64_t val() const noexcept { return val_; }
    [[nodiscard]] constexpr uint64_t unknown() const noexcept { return unknown_; }
    [[nodiscard]] constexpr uint64_t hiz() const noexcept { return hiz_; }

    [[nodiscard]] constexpr uint64_t mask() const noexcept {
        return (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);
    }

    [[nodiscard]] constexpr bool is_fully_known() const noexcept {
        return ((unknown_ | hiz_) & mask()) == 0ULL;
    }

    [[nodiscard]] constexpr bool has_unknown() const noexcept {
        return (unknown_ & mask()) != 0ULL;
    }

    [[nodiscard]] constexpr bool has_hiz() const noexcept {
        return (hiz_ & mask()) != 0ULL;
    }

    [[nodiscard]] constexpr bool is_zero() const noexcept {
        return is_fully_known() && (val_ == 0ULL);
    }

    [[nodiscard]] constexpr bool is_all_ones() const noexcept {
        return is_fully_known() && (val_ == mask());
    }

    [[nodiscard]] constexpr Logic4 get_bit(uint8_t idx) const noexcept {
        if (idx >= width_) return Logic4::X;
        uint64_t bit = 1ULL << idx;
        if (hiz_ & bit) return Logic4::Z;
        if (unknown_ & bit) return Logic4::X;
        return (val_ & bit) ? Logic4::One : Logic4::Zero;
    }

    [[nodiscard]] constexpr Logic4 operator[](uint8_t idx) const noexcept {
        return get_bit(idx);
    }

    constexpr void set_bit(uint8_t idx, Logic4 state) noexcept {
        if (idx >= width_) return;
        uint64_t bit = 1ULL << idx;
        val_ &= ~bit;
        unknown_ &= ~bit;
        hiz_ &= ~bit;
        switch (state) {
            case Logic4::Zero: break;
            case Logic4::One:  val_ |= bit; break;
            case Logic4::Z:    hiz_ |= bit; break;
            case Logic4::X:    unknown_ |= bit; break;
        }
    }

    constexpr void set_bit(uint8_t idx, Logic9 state) noexcept {
        set_bit(idx, to_logic4(state));
    }

    // Conversions
    [[nodiscard]] constexpr std::optional<uint64_t> to_uint64() const noexcept {
        if (!is_fully_known()) return std::nullopt;
        return val_;
    }

    [[nodiscard]] constexpr uint64_t to_uint64_lossy() const noexcept {
        return val_;
    }

    [[nodiscard]] constexpr std::optional<int64_t> to_int64() const noexcept {
        if (!is_fully_known()) return std::nullopt;
        uint64_t v = val_;
        if (width_ < 64 && (v & (1ULL << (width_ - 1)))) {
            v |= ~mask(); // Sign-extend
        }
        return static_cast<int64_t>(v);
    }

    [[nodiscard]] constexpr int64_t to_int64_lossy() const noexcept {
        uint64_t v = val_;
        if (width_ < 64 && (v & (1ULL << (width_ - 1)))) {
            v |= ~mask();
        }
        return static_cast<int64_t>(v);
    }

    static constexpr LogicVector from_uint64(uint8_t width, uint64_t val) noexcept {
        return LogicVector(width, val, 0, 0);
    }

    static constexpr LogicVector from_int64(uint8_t width, int64_t val) noexcept {
        return LogicVector(width, static_cast<uint64_t>(val), 0, 0);
    }

    static constexpr LogicVector all_zeros(uint8_t width) noexcept {
        return LogicVector(width, Logic4::Zero);
    }

    static constexpr LogicVector all_ones(uint8_t width) noexcept {
        return LogicVector(width, Logic4::One);
    }

    static constexpr LogicVector all_x(uint8_t width) noexcept {
        return LogicVector(width, Logic4::X);
    }

    static constexpr LogicVector all_z(uint8_t width) noexcept {
        return LogicVector(width, Logic4::Z);
    }

    // 4-State Bitwise Operations (IEEE 1364 Gate Semantics)
    [[nodiscard]] constexpr LogicVector operator~() const noexcept {
        uint64_t m = mask();
        uint64_t eff_unk = (unknown_ | hiz_) & m;
        uint64_t eff_val = val_ & ~eff_unk & m;
        uint64_t out_val = (~eff_val) & ~eff_unk & m;
        return LogicVector(width_, out_val, eff_unk, 0);
    }

    [[nodiscard]] constexpr LogicVector operator&(const LogicVector& rhs) const noexcept {
        uint8_t w = std::max(width_, rhs.width_);
        uint64_t m = (w >= 64) ? ~0ULL : ((1ULL << w) - 1ULL);
        
        uint64_t eff_unk_a = (unknown_ | hiz_) & m;
        uint64_t eff_val_a = val_ & ~eff_unk_a & m;
        uint64_t zero_a = (~eff_val_a) & (~eff_unk_a) & m;
        uint64_t one_a = eff_val_a & (~eff_unk_a) & m;

        uint64_t eff_unk_b = (rhs.unknown_ | rhs.hiz_) & m;
        uint64_t eff_val_b = rhs.val_ & ~eff_unk_b & m;
        uint64_t zero_b = (~eff_val_b) & (~eff_unk_b) & m;
        uint64_t one_b = eff_val_b & (~eff_unk_b) & m;

        uint64_t res_zero = (zero_a | zero_b) & m;
        uint64_t res_one = (one_a & one_b) & m;
        uint64_t res_unk = m & ~(res_zero | res_one);

        return LogicVector(w, res_one, res_unk, 0);
    }

    [[nodiscard]] constexpr LogicVector operator|(const LogicVector& rhs) const noexcept {
        uint8_t w = std::max(width_, rhs.width_);
        uint64_t m = (w >= 64) ? ~0ULL : ((1ULL << w) - 1ULL);

        uint64_t eff_unk_a = (unknown_ | hiz_) & m;
        uint64_t eff_val_a = val_ & ~eff_unk_a & m;
        uint64_t zero_a = (~eff_val_a) & (~eff_unk_a) & m;
        uint64_t one_a = eff_val_a & (~eff_unk_a) & m;

        uint64_t eff_unk_b = (rhs.unknown_ | rhs.hiz_) & m;
        uint64_t eff_val_b = rhs.val_ & ~eff_unk_b & m;
        uint64_t zero_b = (~eff_val_b) & (~eff_unk_b) & m;
        uint64_t one_b = eff_val_b & (~eff_unk_b) & m;

        uint64_t res_one = (one_a | one_b) & m;
        uint64_t res_zero = (zero_a & zero_b) & m;
        uint64_t res_unk = m & ~(res_one | res_zero);

        return LogicVector(w, res_one, res_unk, 0);
    }

    [[nodiscard]] constexpr LogicVector operator^(const LogicVector& rhs) const noexcept {
        uint8_t w = std::max(width_, rhs.width_);
        uint64_t m = (w >= 64) ? ~0ULL : ((1ULL << w) - 1ULL);

        uint64_t eff_unk = ((unknown_ | hiz_) | (rhs.unknown_ | rhs.hiz_)) & m;
        uint64_t res_val = (val_ ^ rhs.val_) & ~eff_unk & m;

        return LogicVector(w, res_val, eff_unk, 0);
    }

    // Reductions
    [[nodiscard]] constexpr Logic4 reduce_and() const noexcept {
        uint64_t m = mask();
        uint64_t eff_unk = (unknown_ | hiz_) & m;
        uint64_t eff_val = val_ & ~eff_unk & m;
        uint64_t zeros = (~eff_val) & ~eff_unk & m;
        if (zeros != 0) return Logic4::Zero;
        if (eff_unk != 0) return Logic4::X;
        return Logic4::One;
    }

    [[nodiscard]] constexpr Logic4 reduce_or() const noexcept {
        uint64_t m = mask();
        uint64_t eff_unk = (unknown_ | hiz_) & m;
        uint64_t eff_val = val_ & ~eff_unk & m;
        uint64_t ones = eff_val & m;
        if (ones != 0) return Logic4::One;
        if (eff_unk != 0) return Logic4::X;
        return Logic4::Zero;
    }

    [[nodiscard]] constexpr Logic4 reduce_xor() const noexcept {
        uint64_t m = mask();
        uint64_t eff_unk = (unknown_ | hiz_) & m;
        if (eff_unk != 0) return Logic4::X;
        uint64_t eff_val = val_ & m;
        unsigned int ones_count = 0;
        for (uint8_t i = 0; i < width_; ++i) {
            if (eff_val & (1ULL << i)) ++ones_count;
        }
        return (ones_count % 2 == 1) ? Logic4::One : Logic4::Zero;
    }

    // Shifts
    [[nodiscard]] constexpr LogicVector operator<<(uint8_t shift) const noexcept {
        if (shift >= width_) return LogicVector(width_, 0, 0, 0);
        uint64_t m = mask();
        return LogicVector(width_, (val_ << shift) & m, (unknown_ << shift) & m, (hiz_ << shift) & m);
    }

    [[nodiscard]] constexpr LogicVector operator>>(uint8_t shift) const noexcept {
        if (shift >= width_) return LogicVector(width_, 0, 0, 0);
        return LogicVector(width_, val_ >> shift, unknown_ >> shift, hiz_ >> shift);
    }

    [[nodiscard]] constexpr LogicVector arithmetic_shift_right(uint8_t shift) const noexcept {
        if (shift == 0) return *this;
        uint64_t m = mask();
        uint64_t sign_bit = 1ULL << (width_ - 1);
        bool sign_is_one = (val_ & sign_bit) != 0;
        bool sign_is_unk = ((unknown_ | hiz_) & sign_bit) != 0;

        if (shift >= width_) {
            if (sign_is_unk) return LogicVector(width_, 0, m, 0);
            if (sign_is_one) return LogicVector(width_, m, 0, 0);
            return LogicVector(width_, 0, 0, 0);
        }

        uint64_t fill_mask = m & ~(m >> shift);
        uint64_t new_val = (val_ >> shift);
        uint64_t new_unk = (unknown_ >> shift);
        uint64_t new_hiz = (hiz_ >> shift) & ~fill_mask;

        if (sign_is_unk) {
            new_unk |= fill_mask;
            new_val &= ~fill_mask;
        } else if (sign_is_one) {
            new_val |= fill_mask;
            new_unk &= ~fill_mask;
        } else {
            new_val &= ~fill_mask;
            new_unk &= ~fill_mask;
        }

        return LogicVector(width_, new_val & m, new_unk & m, new_hiz & m);
    }

    // Slice and Concatenate
    [[nodiscard]] constexpr LogicVector slice(uint8_t start_bit, uint8_t length) const noexcept {
        length = std::clamp<uint8_t>(length, 1, 64);
        uint64_t slice_mask = (length >= 64) ? ~0ULL : ((1ULL << length) - 1ULL);
        if (start_bit >= width_) {
            return LogicVector(length, 0, slice_mask, 0); // Verilog out-of-bounds yields X
        }
        uint64_t v = val_ >> start_bit;
        uint64_t u = unknown_ >> start_bit;
        uint64_t z = hiz_ >> start_bit;

        if (start_bit + length > width_) {
            uint8_t valid_bits = width_ - start_bit;
            uint64_t valid_mask = (valid_bits >= 64) ? ~0ULL : ((1ULL << valid_bits) - 1ULL);
            uint64_t invalid_mask = slice_mask & ~valid_mask;
            v &= valid_mask;
            u = (u & valid_mask) | invalid_mask;
            z &= valid_mask;
        }

        return LogicVector(length, v & slice_mask, u & slice_mask, z & slice_mask);
    }

    static constexpr LogicVector concat(const LogicVector& hi, const LogicVector& lo) noexcept {
        uint8_t new_w = std::min<uint8_t>(64, static_cast<uint8_t>(hi.width_ + lo.width_));
        uint64_t m = (new_w >= 64) ? ~0ULL : ((1ULL << new_w) - 1ULL);

        uint64_t hi_v = (lo.width_ >= 64) ? 0ULL : (hi.val_ << lo.width_);
        uint64_t hi_u = (lo.width_ >= 64) ? 0ULL : (hi.unknown_ << lo.width_);
        uint64_t hi_z = (lo.width_ >= 64) ? 0ULL : (hi.hiz_ << lo.width_);

        uint64_t v = (lo.val_ | hi_v) & m;
        uint64_t u = (lo.unknown_ | hi_u) & m;
        uint64_t z = (lo.hiz_ | hi_z) & m;

        return LogicVector(new_w, v, u, z);
    }

    // Contention Resolution
    [[nodiscard]] constexpr LogicVector resolve(const LogicVector& other) const noexcept {
        uint8_t w = std::max(width_, other.width_);
        uint64_t m = (w >= 64) ? ~0ULL : ((1ULL << w) - 1ULL);
        uint64_t m_a = mask();
        uint64_t m_b = other.mask();

        uint64_t eff_hiz_a = hiz_ | (m & ~m_a);
        uint64_t eff_hiz_b = other.hiz_ | (m & ~m_b);

        uint64_t act_a = (~hiz_) & m_a;
        uint64_t act_b = (~other.hiz_) & m_b;

        uint64_t a_only = act_a & eff_hiz_b;
        uint64_t b_only = act_b & eff_hiz_a;
        uint64_t both_act = act_a & act_b;
        uint64_t both_z = eff_hiz_a & eff_hiz_b & m;

        uint64_t contention = both_act & ((val_ ^ other.val_) | unknown_ | other.unknown_);
        uint64_t agreement = both_act & ~contention;

        uint64_t res_val = (a_only & val_) | (b_only & other.val_) | (agreement & val_);
        uint64_t res_unk = (a_only & unknown_) | (b_only & other.unknown_) | contention;
        uint64_t res_hiz = both_z;

        return LogicVector(w, res_val, res_unk, res_hiz);
    }

    static LogicVector resolve_all(std::span<const LogicVector> drivers, PullMode pull = PullMode::None, uint8_t default_width = 1) noexcept {
        if (drivers.empty()) {
            LogicVector res(default_width, Logic4::Z);
            res.apply_pull(pull);
            return res;
        }
        if (drivers.size() == 1) {
            LogicVector res = drivers[0];
            res.apply_pull(pull);
            return res;
        }
        LogicVector res = drivers[0];
        for (size_t i = 1; i < drivers.size(); ++i) {
            res = res.resolve(drivers[i]);
        }
        res.apply_pull(pull);
        return res;
    }

    // Pull Resistors
    constexpr void apply_pull(PullMode mode) noexcept {
        if (mode == PullMode::PullUp) {
            val_ |= hiz_;
            hiz_ = 0;
        } else if (mode == PullMode::PullDown) {
            hiz_ = 0;
        }
    }

    // Formatting & Parsing
    [[nodiscard]] std::string to_string(bool prefix = false) const {
        std::string s;
        if (prefix) {
            s += std::to_string(width_) + "'b";
        }
        s.reserve(s.size() + width_);
        for (int i = width_ - 1; i >= 0; --i) {
            s += to_char(get_bit(static_cast<uint8_t>(i)));
        }
        return s;
    }

    [[nodiscard]] std::string to_hex_string(bool prefix = true) const {
        std::string s;
        if (prefix) {
            s += std::to_string(width_) + "'h";
        }
        uint8_t nibbles = static_cast<uint8_t>((width_ + 3) / 4);
        s.reserve(s.size() + nibbles);

        for (int nib = nibbles - 1; nib >= 0; --nib) {
            uint8_t shift = static_cast<uint8_t>(nib * 4);
            uint64_t n_val = (val_ >> shift) & 0xF;
            uint64_t n_unk = (unknown_ >> shift) & 0xF;
            uint64_t n_hiz = (hiz_ >> shift) & 0xF;

            if (shift + 4 > width_) {
                uint8_t valid = static_cast<uint8_t>(width_ - shift);
                uint64_t v_mask = (1ULL << valid) - 1ULL;
                n_val &= v_mask;
                n_unk &= v_mask;
                n_hiz &= v_mask;
            }

            if (n_hiz != 0 && n_val == 0 && n_unk == 0) {
                s += 'z';
            } else if (n_unk != 0 || n_hiz != 0) {
                s += 'x';
            } else {
                char hex_c = (n_val < 10) ? ('0' + static_cast<char>(n_val)) : ('A' + static_cast<char>(n_val - 10));
                s += hex_c;
            }
        }
        return s;
    }

    static std::optional<LogicVector> from_string(std::string_view str) {
        if (str.empty()) return std::nullopt;

        size_t start = str.find_first_not_of(" \t\r\n");
        if (start == std::string_view::npos) return std::nullopt;
        size_t end = str.find_last_not_of(" \t\r\n");
        str = str.substr(start, end - start + 1);

        auto tick_pos = str.find('\'');
        if (tick_pos != std::string_view::npos) {
            if (tick_pos + 2 >= str.size()) return std::nullopt;

            uint8_t w = 0;
            auto width_str = str.substr(0, tick_pos);
            auto [ptr, ec] = std::from_chars(width_str.data(), width_str.data() + width_str.size(), w);
            if (ec != std::errc() || ptr != width_str.data() + width_str.size() || w == 0 || w > 64) {
                return std::nullopt;
            }

            char radix = str[tick_pos + 1];
            auto digits = str.substr(tick_pos + 2);

            if (radix == 'b' || radix == 'B') {
                size_t valid_digits = 0;
                for (char c : digits) {
                    if (c == '_') continue;
                    if (c == '0' || c == '1' || c == 'x' || c == 'X' || c == 'z' || c == 'Z') {
                        ++valid_digits;
                    } else {
                        return std::nullopt;
                    }
                }
                if (valid_digits == 0) return std::nullopt;

                LogicVector res(w, Logic4::Zero);
                int bit_idx = 0;
                for (int i = static_cast<int>(digits.size()) - 1; i >= 0 && bit_idx < w; --i) {
                    char c = digits[static_cast<size_t>(i)];
                    if (c == '_') continue;
                    if (c == '0') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::Zero);
                    else if (c == '1') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::One);
                    else if (c == 'x' || c == 'X') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::X);
                    else if (c == 'z' || c == 'Z') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::Z);
                }
                return res;
            } else if (radix == 'h' || radix == 'H') {
                size_t valid_digits = 0;
                for (char c : digits) {
                    if (c == '_') continue;
                    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') ||
                        c == 'x' || c == 'X' || c == 'z' || c == 'Z') {
                        ++valid_digits;
                    } else {
                        return std::nullopt;
                    }
                }
                if (valid_digits == 0) return std::nullopt;

                LogicVector res(w, Logic4::Zero);
                int nib_idx = 0;
                for (int i = static_cast<int>(digits.size()) - 1; i >= 0 && (nib_idx * 4) < w; --i) {
                    char c = digits[static_cast<size_t>(i)];
                    if (c == '_') continue;
                    uint8_t base_bit = static_cast<uint8_t>(nib_idx * 4);
                    if (c >= '0' && c <= '9') {
                        uint8_t v = static_cast<uint8_t>(c - '0');
                        for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                            res.set_bit(static_cast<uint8_t>(base_bit + b), ((v >> b) & 1) ? Logic4::One : Logic4::Zero);
                        }
                    } else if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
                        uint8_t v = static_cast<uint8_t>((c >= 'a' && c <= 'f') ? (c - 'a' + 10) : (c - 'A' + 10));
                        for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                            res.set_bit(static_cast<uint8_t>(base_bit + b), ((v >> b) & 1) ? Logic4::One : Logic4::Zero);
                        }
                    } else if (c == 'x' || c == 'X') {
                        for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                            res.set_bit(static_cast<uint8_t>(base_bit + b), Logic4::X);
                        }
                    } else if (c == 'z' || c == 'Z') {
                        for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                            res.set_bit(static_cast<uint8_t>(base_bit + b), Logic4::Z);
                        }
                    }
                    ++nib_idx;
                }
                return res;
            } else {
                return std::nullopt;
            }
        }

        if (str.starts_with("0x") || str.starts_with("0X")) {
            auto hex_digits = str.substr(2);
            if (hex_digits.empty()) return std::nullopt;

            size_t valid_hex_count = 0;
            for (char c : hex_digits) {
                if (c == '_') continue;
                if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
                    ++valid_hex_count;
                } else {
                    return std::nullopt;
                }
            }
            if (valid_hex_count == 0) return std::nullopt;

            uint8_t w = std::min<uint8_t>(64, static_cast<uint8_t>(valid_hex_count * 4));
            LogicVector res(w, Logic4::Zero);
            int nib_idx = 0;
            for (int i = static_cast<int>(hex_digits.size()) - 1; i >= 0 && (nib_idx * 4) < w; --i) {
                char c = hex_digits[static_cast<size_t>(i)];
                if (c == '_') continue;
                uint8_t base_bit = static_cast<uint8_t>(nib_idx * 4);
                if (c >= '0' && c <= '9') {
                    uint8_t v = static_cast<uint8_t>(c - '0');
                    for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                        res.set_bit(static_cast<uint8_t>(base_bit + b), ((v >> b) & 1) ? Logic4::One : Logic4::Zero);
                    }
                } else if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
                    uint8_t v = static_cast<uint8_t>((c >= 'a' && c <= 'f') ? (c - 'a' + 10) : (c - 'A' + 10));
                    for (uint8_t b = 0; b < 4 && (base_bit + b) < w; ++b) {
                        res.set_bit(static_cast<uint8_t>(base_bit + b), ((v >> b) & 1) ? Logic4::One : Logic4::Zero);
                    }
                }
                ++nib_idx;
            }
            return res;
        }

        bool all_bin = true;
        for (char c : str) {
            if (c != '0' && c != '1' && c != 'x' && c != 'X' && c != 'z' && c != 'Z' && c != '_') {
                all_bin = false;
                break;
            }
        }
        if (all_bin) {
            uint8_t count = 0;
            for (char c : str) if (c != '_') ++count;
            if (count == 0 || count > 64) return std::nullopt;
            LogicVector res(count, Logic4::Zero);
            int bit_idx = 0;
            for (int i = static_cast<int>(str.size()) - 1; i >= 0; --i) {
                char c = str[static_cast<size_t>(i)];
                if (c == '_') continue;
                if (c == '0') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::Zero);
                else if (c == '1') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::One);
                else if (c == 'x' || c == 'X') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::X);
                else if (c == 'z' || c == 'Z') res.set_bit(static_cast<uint8_t>(bit_idx++), Logic4::Z);
            }
            return res;
        }

        uint64_t val = 0;
        auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), val);
        if (ec == std::errc() && ptr == str.data() + str.size()) {
            uint8_t w = (val == 0) ? 1 : static_cast<uint8_t>(64 - __builtin_clzll(val));
            return LogicVector::from_uint64(w, val);
        }

        return std::nullopt;
    }

    // Equality: Strict Case Equality (===)
    constexpr bool operator==(const LogicVector& rhs) const noexcept {
        return width_ == rhs.width_ && val_ == rhs.val_ && unknown_ == rhs.unknown_ && hiz_ == rhs.hiz_;
    }

    constexpr bool operator!=(const LogicVector& rhs) const noexcept {
        return !(*this == rhs);
    }

private:
    uint8_t width_{1};
    uint64_t val_{0};
    uint64_t unknown_{0};
    uint64_t hiz_{0};
};

// Aliased type for interchangeable usage
using BusValue = LogicVector;

// Stream operators
inline std::ostream& operator<<(std::ostream& os, const LogicVector& v) {
    return os << v.to_string();
}

inline std::ostream& operator<<(std::ostream& os, Logic4 s) {
    return os << to_char(s);
}

inline std::ostream& operator<<(std::ostream& os, Logic9 s) {
    return os << to_char(s);
}

inline std::ostream& operator<<(std::ostream& os, PullMode p) {
    return os << to_string(p);
}

} // namespace logicpp::core

// ============================================================================
// std::formatter Specializations for C++20 std::format
// ============================================================================
template <>
struct std::formatter<logicpp::core::Logic4> : std::formatter<char> {
    auto format(logicpp::core::Logic4 s, format_context& ctx) const {
        return std::formatter<char>::format(logicpp::core::to_char(s), ctx);
    }
};

template <>
struct std::formatter<logicpp::core::Logic9> : std::formatter<char> {
    auto format(logicpp::core::Logic9 s, format_context& ctx) const {
        return std::formatter<char>::format(logicpp::core::to_char(s), ctx);
    }
};

template <>
struct std::formatter<logicpp::core::LogicVector> : std::formatter<std::string> {
    auto format(const logicpp::core::LogicVector& v, format_context& ctx) const {
        return std::formatter<std::string>::format(v.to_string(), ctx);
    }
};

// ============================================================================
// Top-level namespace exports per PROJECT.md §Interface Contracts
// ============================================================================
namespace logicpp {
    // 4-state logic alias
    using LogicValue    = core::Logic4;
    using Logic4        = core::Logic4;
    using Logic9        = core::Logic9;
    using LogicVector   = core::LogicVector;
    using BusValue      = core::BusValue;

    // Time and entity identifiers
    using SimTime       = core::SimTime;
    using DeltaCycle    = core::DeltaCycle;
    using EventSequence = core::EventSequence;
    using ComponentId   = core::ComponentId;
    using NetId         = core::NetId;
    using PinId         = core::PinId;
    using PullMode      = core::PullMode;

    // Sentinels
    inline constexpr SimTime     InfiniteSimTime    = core::InfiniteSimTime;
    inline constexpr DeltaCycle  MaxDeltaCycle      = core::MaxDeltaCycle;
    inline constexpr ComponentId InvalidComponentId = core::InvalidComponentId;
    inline constexpr NetId       InvalidNetId       = core::InvalidNetId;
    inline constexpr PinId       InvalidPinId       = core::InvalidPinId;

    // Functions
    using core::to_char;
    using core::logic4_from_char;
    using core::logic9_from_char;
    using core::to_logic4;
    using core::to_logic9;
    using core::resolve;
} // namespace logicpp

