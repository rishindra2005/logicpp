#include "test_framework.hpp"
#include <vector>
#include "logicpp/core/types.hpp"

using namespace logicpp::core;

void test_ieee1164_symmetry() {
    // TS1.1: Complete Symmetry for all 9x9 = 81 pairs
    for (uint8_t i = 0; i < 9; ++i) {
        for (uint8_t j = 0; j < 9; ++j) {
            Logic9 a = static_cast<Logic9>(i);
            Logic9 b = static_cast<Logic9>(j);
            TEST_ASSERT(resolve(a, b) == resolve(b, a));
        }
    }
}

void test_ieee1164_associativity() {
    // TS1.2: Complete Associativity for all 9x9x9 = 729 triples
    for (uint8_t i = 0; i < 9; ++i) {
        for (uint8_t j = 0; j < 9; ++j) {
            for (uint8_t k = 0; k < 9; ++k) {
                Logic9 a = static_cast<Logic9>(i);
                Logic9 b = static_cast<Logic9>(j);
                Logic9 c = static_cast<Logic9>(k);
                TEST_ASSERT(resolve(resolve(a, b), c) == resolve(a, resolve(b, c)));
            }
        }
    }
}

void test_ieee1164_identity_and_absorbing() {
    // TS1.3: Identity Element Z (resolve(Z, s) == s for s != DontCare, resolve(Z, '-') == X)
    for (uint8_t i = 0; i < 9; ++i) {
        Logic9 s = static_cast<Logic9>(i);
        if (s == Logic9::DontCare) {
            TEST_ASSERT(resolve(Logic9::Z, s) == Logic9::X);
        } else {
            TEST_ASSERT(resolve(Logic9::Z, s) == s);
        }
    }

    // TS1.4: Absorbing Uninitialized U (resolve(U, s) == U for all s)
    for (uint8_t i = 0; i < 9; ++i) {
        Logic9 s = static_cast<Logic9>(i);
        TEST_ASSERT(resolve(Logic9::U, s) == Logic9::U);
    }
}

void test_contention_and_pull_resistors() {
    // TS2.1: Active Driver Contention
    TEST_ASSERT(resolve(Logic9::Zero, Logic9::One) == Logic9::X);

    // TS2.2: Forcing Driver Over Pull-Up
    TEST_ASSERT(resolve(Logic9::Zero, Logic9::H) == Logic9::Zero);
    TEST_ASSERT(resolve(Logic9::One, Logic9::H) == Logic9::One);

    // TS2.3: Forcing Driver Over Pull-Down
    TEST_ASSERT(resolve(Logic9::One, Logic9::L) == Logic9::One);
    TEST_ASSERT(resolve(Logic9::Zero, Logic9::L) == Logic9::Zero);

    // TS2.4: Dual Resistor Conflict
    TEST_ASSERT(resolve(Logic9::L, Logic9::H) == Logic9::W);

    // TS2.5: Floating Net Pulling
    TEST_ASSERT(resolve(Logic9::Z, Logic9::H) == Logic9::H);
    TEST_ASSERT(resolve(Logic9::Z, Logic9::L) == Logic9::L);
}

void test_logicvector_construction_and_invariants() {
    // TS3.1: Width Clamping
    LogicVector v0(0, Logic4::Zero);
    TEST_ASSERT(v0.width() == 1);
    LogicVector v100(100, Logic4::Zero);
    TEST_ASSERT(v100.width() == 64);

    // TS3.2: Orthogonal Invariant Enforcement
    // Pass overlapping masks: val=0xFF, unk=0xF0, hiz=0x0F
    LogicVector v(8, 0xFF, 0xF0, 0x0F);
    TEST_ASSERT(v.hiz() == 0x0F);
    TEST_ASSERT(v.unknown() == 0xF0);
    TEST_ASSERT(v.val() == 0x00);

    // TS3.3: Upper Bits Masking
    LogicVector v5(5, ~0ULL, ~0ULL, ~0ULL);
    TEST_ASSERT(v5.val() == 0);
    TEST_ASSERT(v5.unknown() == 0);
    TEST_ASSERT(v5.hiz() == 0x1F);

    // TS3.4: Fully Known & Predicates
    LogicVector v_known(8, 0xAA, 0, 0);
    TEST_ASSERT(v_known.is_fully_known());
    TEST_ASSERT(!v_known.has_unknown());
    TEST_ASSERT(!v_known.has_hiz());

    LogicVector v_unk(8, 0, 0x01, 0);
    TEST_ASSERT(!v_unk.is_fully_known());
    TEST_ASSERT(v_unk.has_unknown());

    LogicVector v_z(8, 0, 0, 0x02);
    TEST_ASSERT(!v_z.is_fully_known());
    TEST_ASSERT(v_z.has_hiz());

    LogicVector v_zero = LogicVector::all_zeros(8);
    TEST_ASSERT(v_zero.is_zero());
    TEST_ASSERT(!v_zero.is_all_ones());

    LogicVector v_ones = LogicVector::all_ones(8);
    TEST_ASSERT(!v_ones.is_zero());
    TEST_ASSERT(v_ones.is_all_ones());
}

void test_4state_bitwise_operations() {
    // TS4.1: NOT Inversion
    LogicVector zero(1, Logic4::Zero);
    LogicVector one(1, Logic4::One);
    LogicVector z(1, Logic4::Z);
    LogicVector x(1, Logic4::X);

    TEST_ASSERT((~zero)[0] == Logic4::One);
    TEST_ASSERT((~one)[0] == Logic4::Zero);
    TEST_ASSERT((~x)[0] == Logic4::X);
    TEST_ASSERT((~z)[0] == Logic4::X);

    // TS4.2: AND Dominance (0 dominant over X/Z)
    TEST_ASSERT((zero & x)[0] == Logic4::Zero);
    TEST_ASSERT((zero & z)[0] == Logic4::Zero);
    TEST_ASSERT((one & x)[0] == Logic4::X);
    TEST_ASSERT((one & one)[0] == Logic4::One);
    TEST_ASSERT((x & x)[0] == Logic4::X);

    // TS4.3: OR Dominance (1 dominant over X/Z)
    TEST_ASSERT((one | x)[0] == Logic4::One);
    TEST_ASSERT((one | z)[0] == Logic4::One);
    TEST_ASSERT((zero | x)[0] == Logic4::X);
    TEST_ASSERT((zero | zero)[0] == Logic4::Zero);
    TEST_ASSERT((x | x)[0] == Logic4::X);

    // TS4.4: XOR Indeterminacy
    TEST_ASSERT((zero ^ one)[0] == Logic4::One);
    TEST_ASSERT((one ^ one)[0] == Logic4::Zero);
    TEST_ASSERT((zero ^ x)[0] == Logic4::X);
    TEST_ASSERT((one ^ x)[0] == Logic4::X);

    // TS4.5: Reductions
    LogicVector all1(4, Logic4::One);
    TEST_ASSERT(all1.reduce_and() == Logic4::One);
    TEST_ASSERT(all1.reduce_or() == Logic4::One);
    TEST_ASSERT(all1.reduce_xor() == Logic4::Zero); // Even number of 1s

    LogicVector odd1(3, Logic4::One);
    TEST_ASSERT(odd1.reduce_xor() == Logic4::One);

    LogicVector with0(4, 0b1110, 0, 0);
    TEST_ASSERT(with0.reduce_and() == Logic4::Zero);
    TEST_ASSERT(with0.reduce_or() == Logic4::One);

    LogicVector with_x(4, 0b1100, 0b0010, 0);
    TEST_ASSERT(with_x.reduce_and() == Logic4::Zero); // Has 0 -> 0
    TEST_ASSERT(with_x.reduce_or() == Logic4::One);   // Has 1 -> 1
    TEST_ASSERT(with_x.reduce_xor() == Logic4::X);   // Unknown parity
}

void test_64bit_bus_contention() {
    // TS5.1: 64-Bit Bitwise Resolution
    // Driver A: alternating 0xAAAAAAAAAAAAAAAA (bit 0 = 0, bit 1 = 1)
    // Driver B: bit 0 is 1 (contention with A!), bit 1 is Z (A wins bit 1!)
    LogicVector drv_a(64, 0xAAAAAAAAAAAAAAAAULL, 0, 0);
    LogicVector drv_b(64, 1ULL, 0, 2ULL); // Bit 0=1, Bit 1=Z

    LogicVector res = drv_a.resolve(drv_b);
    TEST_ASSERT(res[0] == Logic4::X); // 0 vs 1 -> X
    TEST_ASSERT(res[1] == Logic4::One); // 1 vs Z -> 1
    TEST_ASSERT(res[2] == Logic4::Zero); // 0 vs Z -> 0

    // TS5.2: Multi-Driver resolve_all
    LogicVector d1(8, Logic4::Z);
    LogicVector d2(8, 0x55, 0, 0);
    LogicVector d3(8, Logic4::Z);
    std::vector<LogicVector> drivers = {d1, d2, d3};
    LogicVector res_all = LogicVector::resolve_all(drivers);
    TEST_ASSERT(res_all.is_fully_known());
    TEST_ASSERT(res_all.val() == 0x55);

    // TS5.3: Floating Bus with Pull-Up
    std::vector<LogicVector> floating = {d1, d3};
    LogicVector pulled = LogicVector::resolve_all(floating, PullMode::PullUp, 8);
    TEST_ASSERT(pulled.is_fully_known());
    TEST_ASSERT(pulled.val() == 0xFF);
}

void test_slicing_concatenation_shifts() {
    // TS6.1: Sub-Bus Slicing
    LogicVector orig(16, 0x1234, 0, 0);
    LogicVector lo = orig.slice(0, 8);
    LogicVector hi = orig.slice(8, 8);
    TEST_ASSERT(lo.width() == 8 && lo.val() == 0x34);
    TEST_ASSERT(hi.width() == 8 && hi.val() == 0x12);

    // TS6.2: Out-of-Bounds Slicing
    LogicVector oob = orig.slice(12, 8);
    TEST_ASSERT(oob.width() == 8);
    // Bits 0-3 are from orig (0x1), bits 4-7 are out of bounds -> X
    TEST_ASSERT(oob.get_bit(0) == Logic4::One);
    TEST_ASSERT(oob.get_bit(1) == Logic4::Zero);
    TEST_ASSERT(oob.get_bit(2) == Logic4::Zero);
    TEST_ASSERT(oob.get_bit(3) == Logic4::Zero);
    TEST_ASSERT(oob.get_bit(4) == Logic4::X);
    TEST_ASSERT(oob.get_bit(7) == Logic4::X);

    // TS6.3: Bus Concatenation
    LogicVector combined = LogicVector::concat(hi, lo);
    TEST_ASSERT(combined == orig);

    // TS6.4: Shifts
    LogicVector v(8, 0b10001001, 0, 0);
    LogicVector v_shl = v << 2;
    TEST_ASSERT(v_shl.val() == 0b00100100);

    LogicVector v_shr = v >> 2;
    TEST_ASSERT(v_shr.val() == 0b00100010);

    LogicVector v_asr = v.arithmetic_shift_right(2);
    TEST_ASSERT(v_asr.val() == 0b11100010); // Sign bit replicated

    LogicVector v_unk_sign(8, 0, 0x80, 0); // Unknown sign
    LogicVector v_unk_asr = v_unk_sign.arithmetic_shift_right(2);
    TEST_ASSERT(v_unk_asr.get_bit(7) == Logic4::X);
    TEST_ASSERT(v_unk_asr.get_bit(6) == Logic4::X);
}

void test_conversions_and_formatting() {
    // TS7.1: Safe Unsigned Conversions
    LogicVector known(16, 0xBEEF, 0, 0);
    auto u_opt = known.to_uint64();
    TEST_ASSERT(u_opt.has_value() && *u_opt == 0xBEEF);

    LogicVector tainted(16, 0xBEEF, 0x01, 0);
    TEST_ASSERT(!tainted.to_uint64().has_value());
    TEST_ASSERT(tainted.to_uint64_lossy() == (0xBEEF & ~1ULL));

    // TS7.2: Two's Complement Signed Conversions
    // 12-bit value 0xF00 is -256 in 12-bit two's complement
    LogicVector signed_val(12, 0xF00, 0, 0);
    auto s_opt = signed_val.to_int64();
    TEST_ASSERT(s_opt.has_value() && *s_opt == -256);

    // TS8.1: Binary String Round-Trip
    auto parsed_bin = LogicVector::from_string("4'b10xz");
    TEST_ASSERT(parsed_bin.has_value());
    TEST_ASSERT(parsed_bin->width() == 4);
    TEST_ASSERT(parsed_bin->get_bit(3) == Logic4::One);
    TEST_ASSERT(parsed_bin->get_bit(2) == Logic4::Zero);
    TEST_ASSERT(parsed_bin->get_bit(1) == Logic4::X);
    TEST_ASSERT(parsed_bin->get_bit(0) == Logic4::Z);
    TEST_ASSERT(parsed_bin->to_string() == "10xz");

    // TS8.2: Hex Formatting with Unknowns
    LogicVector hex_v(8, 0xA0, 0x0B, 0);
    std::string h_str = hex_v.to_hex_string(false);
    TEST_ASSERT(h_str == "Ax");

    // TS8.3: Literal Parsing
    auto p1 = LogicVector::from_string("8'hA5");
    TEST_ASSERT(p1.has_value() && p1->val() == 0xA5 && p1->width() == 8);

    auto p2 = LogicVector::from_string("16'hDEAD");
    TEST_ASSERT(p2.has_value() && p2->val() == 0xDEAD && p2->width() == 16);

    auto p3 = LogicVector::from_string("0x1234");
    TEST_ASSERT(p3.has_value() && p3->val() == 0x1234 && p3->width() == 16);

    auto p4 = LogicVector::from_string("42");
    TEST_ASSERT(p4.has_value() && p4->val() == 42);

    auto p5 = LogicVector::from_string("1010");
    TEST_ASSERT(p5.has_value() && p5->val() == 0b1010 && p5->width() == 4);

    // TS8.4: Strict String Validation
    TEST_ASSERT(!LogicVector::from_string("42abc").has_value());
    TEST_ASSERT(!LogicVector::from_string("123foo").has_value());
    TEST_ASSERT(!LogicVector::from_string("0x").has_value());
    TEST_ASSERT(!LogicVector::from_string("0X").has_value());
    TEST_ASSERT(!LogicVector::from_string("0x_").has_value());
    TEST_ASSERT(!LogicVector::from_string("0x123G").has_value());
    TEST_ASSERT(!LogicVector::from_string("8'").has_value());
    TEST_ASSERT(!LogicVector::from_string("8'b").has_value());
    TEST_ASSERT(!LogicVector::from_string("8'b1010abc").has_value());
    TEST_ASSERT(!LogicVector::from_string("8foo'b1010").has_value());
    TEST_ASSERT(!LogicVector::from_string("").has_value());
    TEST_ASSERT(!LogicVector::from_string("   ").has_value());
}

void test_unequal_width_vector_contention_resolution() {
    // 1. Non-conflicting active 1s across differing widths (4-bit with 8-bit)
    LogicVector a4_ones(4, Logic4::One);  // 4'b1111
    LogicVector b8_ones(8, Logic4::One);  // 8'b11111111
    LogicVector res1 = a4_ones.resolve(b8_ones);
    TEST_ASSERT_EQ(res1.width(), 8);
    TEST_ASSERT_EQ(res1.to_string(), "11111111");
    // Verify commutativity
    TEST_ASSERT_EQ(b8_ones.resolve(a4_ones).to_string(), "11111111");

    // 2. 4-bit driving 0s, 8-bit driving 1s on upper nibble, 0s on lower nibble
    LogicVector a4_zeros(4, Logic4::Zero); // 4'b0000
    LogicVector b8_upper(8, 0xF0, 0, 0);   // 8'b11110000
    LogicVector res2 = a4_zeros.resolve(b8_upper);
    TEST_ASSERT_EQ(res2.width(), 8);
    TEST_ASSERT_EQ(res2.to_string(), "11110000");
    TEST_ASSERT_EQ(b8_upper.resolve(a4_zeros).to_string(), "11110000");

    // 3. Genuine contention on lower 4 bits, non-contending 0s on upper 4 bits
    LogicVector b8_zeros(8, Logic4::Zero); // 8'b00000000
    LogicVector res3 = a4_ones.resolve(b8_zeros);
    TEST_ASSERT_EQ(res3.width(), 8);
    // Lower 4 bits contend (1 vs 0 -> X), upper 4 bits driven solely by b8 (0)
    TEST_ASSERT_EQ(res3.to_string(), "0000xxxx");
    TEST_ASSERT_EQ(b8_zeros.resolve(a4_ones).to_string(), "0000xxxx");

    // 4. Resolving High-Z: 4-bit Z with 8-bit Z
    LogicVector a4_z(4, Logic4::Z);
    LogicVector b8_z(8, Logic4::Z);
    LogicVector res4 = a4_z.resolve(b8_z);
    TEST_ASSERT_EQ(res4.width(), 8);
    TEST_ASSERT_EQ(res4.to_string(), "zzzzzzzz");

    // 5. 4-bit '1111' resolved with 8-bit High-Z -> upper 4 bits remain Z, lower 4 bits are 1
    LogicVector res5 = a4_ones.resolve(b8_z);
    TEST_ASSERT_EQ(res5.width(), 8);
    TEST_ASSERT_EQ(res5.to_string(), "zzzz1111");

    // 6. Extreme width disparity: 1-bit driving 1 with 64-bit driving Z
    LogicVector a1_one(1, Logic4::One);
    LogicVector b64_z(64, Logic4::Z);
    LogicVector res6 = a1_one.resolve(b64_z);
    TEST_ASSERT_EQ(res6.width(), 64);
    TEST_ASSERT_EQ(res6[0], Logic4::One);
    for (uint8_t i = 1; i < 64; ++i) {
        TEST_ASSERT_EQ(res6[i], Logic4::Z);
    }

    // 7. Multi-driver resolution via resolve_all
    LogicVector d1(4, Logic4::Zero);         // 4'b0000
    LogicVector d2(8, Logic4::Z);            // 8'bzzzz_zzzz
    LogicVector d3(8, 0xF0, 0, 0);           // 8'b1111_0000
    std::vector<LogicVector> drivers = {d1, d2, d3};
    LogicVector r_all = LogicVector::resolve_all(drivers);
    TEST_ASSERT(r_all.width() == 8 && r_all.to_string() == "11110000");
}

void test_64bit_vector_concat_no_ub() {
    // 1. 1-bit HI with 64-bit LO: lo bit 0 is 0 (0xAAAAAAAAAAAAAAAA)
    LogicVector hi_1(1, Logic4::One);
    LogicVector lo_64(64, 0xAAAAAAAAAAAAAAAAULL, 0, 0);

    LogicVector res1 = LogicVector::concat(hi_1, lo_64);
    TEST_ASSERT_EQ(res1.width(), 64);
    // Lower bits must NOT be corrupted by wrapped shift (hi bit must NOT bleed into bit 0)
    TEST_ASSERT_EQ(res1.val(), 0xAAAAAAAAAAAAAAAAULL);
    TEST_ASSERT_EQ(res1.has_unknown(), false);
    TEST_ASSERT_EQ(res1.has_hiz(), false);

    // 2. 64-bit HI with 64-bit LO: result must be exactly lo_64
    LogicVector hi_64(64, 0xFFFFFFFFFFFFFFFFULL, 0, 0);
    LogicVector res2 = LogicVector::concat(hi_64, lo_64);
    TEST_ASSERT_EQ(res2.width(), 64);
    TEST_ASSERT_EQ(res2.val(), 0xAAAAAAAAAAAAAAAAULL);

    // 3. 64-bit LO with High-Z
    LogicVector lo_64_z(64, Logic4::Z);
    LogicVector res3 = LogicVector::concat(hi_1, lo_64_z);
    TEST_ASSERT_EQ(res3.width(), 64);
    TEST_ASSERT_EQ(res3.hiz(), ~0ULL);

    // 4. Boundary test: 2-bit HI with 63-bit LO (hi bit 0 fits, hi bit 1 discarded)
    LogicVector hi_2(2, 0b10, 0, 0); // bit 0 = 0, bit 1 = 1
    LogicVector lo_63(63, 0x7FFFFFFFFFFFFFFFULL, 0, 0); // 63 ones
    LogicVector res4 = LogicVector::concat(hi_2, lo_63);
    TEST_ASSERT_EQ(res4.width(), 64);
    // Bit 63 comes from hi bit 0 (0)
    TEST_ASSERT_EQ(res4[63], Logic4::Zero);
    TEST_ASSERT_EQ(res4.val(), 0x7FFFFFFFFFFFFFFFULL);

    // 5. Concatenating 64-bit hi onto 1-bit lo
    LogicVector lo1(1, Logic4::One);
    LogicVector hi64_val(64, 0x7FFFFFFFFFFFFFFFULL);
    LogicVector cat5 = LogicVector::concat(hi64_val, lo1);
    TEST_ASSERT_EQ(cat5.width(), 64);
    TEST_ASSERT_EQ(cat5.val() & 1, 1ULL);
}

void run_types_suite() {
    RUN_TEST(test_ieee1164_symmetry);
    RUN_TEST(test_ieee1164_associativity);
    RUN_TEST(test_ieee1164_identity_and_absorbing);
    RUN_TEST(test_contention_and_pull_resistors);
    RUN_TEST(test_logicvector_construction_and_invariants);
    RUN_TEST(test_4state_bitwise_operations);
    RUN_TEST(test_64bit_bus_contention);
    RUN_TEST(test_slicing_concatenation_shifts);
    RUN_TEST(test_conversions_and_formatting);
    RUN_TEST(test_unequal_width_vector_contention_resolution);
    RUN_TEST(test_64bit_vector_concat_no_ub);
}
