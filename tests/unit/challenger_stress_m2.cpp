#include <iostream>
#include <cstdint>
#include <vector>
#include <memory>
#include <random>
#include <cassert>
#include <limits>
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/microarch.hpp"
#include "logicpp/core/components/property_utils.hpp"

using namespace logicpp::core;

static void settle(SimulationEngine& engine) {
    uint32_t limit = 1000;
    while (engine.step_delta() && limit-- > 0) {}
}

int failures = 0;
#define CHECK_STRESS(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "CHALLENGER FAIL: " << msg << " (line " << __LINE__ << ")\n"; \
        failures++; \
    } \
} while(0)

// Helper for mask
static inline uint64_t get_mask(uint8_t width) {
    return (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
}

void stress_test_adder_oracle() {
    std::cout << "[STRESS] 1. Fuzzing Adder against 128-bit Oracle across widths 1..64\n";
    std::mt19937_64 rng(1337);

    std::vector<uint8_t> widths = {1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64};
    for (uint8_t w : widths) {
        uint64_t mask = get_mask(w);

        SimulationEngine engine;
        NetId na = engine.create_net("a", w);
        NetId nb = engine.create_net("b", w);
        NetId ncin = engine.create_net("cin", 1);
        NetId nsum = engine.create_net("sum", w);
        NetId ncout = engine.create_net("cout", 1);

        auto adder = std::make_unique<Adder>(0, engine.netlist(), w);
        engine.connect_pin_to_net(adder->pin_id(0), na);
        engine.connect_pin_to_net(adder->pin_id(1), nb);
        engine.connect_pin_to_net(adder->pin_id(2), ncin);
        engine.connect_pin_to_net(adder->pin_id(3), nsum);
        engine.connect_pin_to_net(adder->pin_id(4), ncout);
        engine.add_component(std::move(adder));

        CHECK_STRESS(engine.elaborate().success, "Adder elaboration for width=" + std::to_string(w));
        engine.reset();

        std::vector<uint64_t> test_vals = {0, 1, mask, mask - 1, mask / 2, (1ULL << (w - 1)) & mask};
        // Add random values
        for (int i = 0; i < 50; ++i) {
            test_vals.push_back(rng() & mask);
        }

        for (uint64_t a : test_vals) {
            for (uint64_t b : test_vals) {
                for (uint64_t cin : {0ULL, 1ULL}) {
                    engine.poke_net(na, LogicVector::from_uint64(w, a));
                    engine.poke_net(nb, LogicVector::from_uint64(w, b));
                    engine.poke_net(ncin, LogicVector::from_uint64(1, cin));
                    settle(engine);

                    __uint128_t oracle_sum = static_cast<__uint128_t>(a) + static_cast<__uint128_t>(b) + cin;
                    uint64_t expected_sum = static_cast<uint64_t>(oracle_sum) & mask;
                    uint64_t expected_cout = (oracle_sum > mask) ? 1ULL : 0ULL;

                    uint64_t actual_sum = engine.get_net_value(nsum).to_uint64().value();
                    uint64_t actual_cout = (engine.get_net_value(ncout)[0] == Logic4::One) ? 1ULL : 0ULL;

                    CHECK_STRESS(actual_sum == expected_sum, "Adder sum mismatch w=" + std::to_string(w));
                    CHECK_STRESS(actual_cout == expected_cout, "Adder cout mismatch w=" + std::to_string(w));
                    if (failures > 10) return;
                }
            }
        }
    }
}

void stress_test_subtractor_oracle() {
    std::cout << "[STRESS] 2. Fuzzing Subtractor against 128-bit Oracle across widths 1..64\n";
    std::mt19937_64 rng(2026);

    std::vector<uint8_t> widths = {1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64};
    for (uint8_t w : widths) {
        uint64_t mask = get_mask(w);

        SimulationEngine engine;
        NetId na = engine.create_net("a", w);
        NetId nb = engine.create_net("b", w);
        NetId nbin = engine.create_net("bin", 1);
        NetId ndiff = engine.create_net("diff", w);
        NetId nbout = engine.create_net("bout", 1);

        auto sub = std::make_unique<Subtractor>(0, engine.netlist(), w);
        engine.connect_pin_to_net(sub->pin_id(0), na);
        engine.connect_pin_to_net(sub->pin_id(1), nb);
        engine.connect_pin_to_net(sub->pin_id(2), nbin);
        engine.connect_pin_to_net(sub->pin_id(3), ndiff);
        engine.connect_pin_to_net(sub->pin_id(4), nbout);
        engine.add_component(std::move(sub));

        CHECK_STRESS(engine.elaborate().success, "Subtractor elaboration for width=" + std::to_string(w));
        engine.reset();

        std::vector<uint64_t> test_vals = {0, 1, mask, mask - 1, mask / 2, (1ULL << (w - 1)) & mask};
        for (int i = 0; i < 50; ++i) {
            test_vals.push_back(rng() & mask);
        }

        for (uint64_t a : test_vals) {
            for (uint64_t b : test_vals) {
                for (uint64_t bin : {0ULL, 1ULL}) {
                    engine.poke_net(na, LogicVector::from_uint64(w, a));
                    engine.poke_net(nb, LogicVector::from_uint64(w, b));
                    engine.poke_net(nbin, LogicVector::from_uint64(1, bin));
                    settle(engine);

                    __int128_t oracle_diff = static_cast<__int128_t>(a) - static_cast<__int128_t>(b) - bin;
                    uint64_t expected_diff = static_cast<uint64_t>(oracle_diff) & mask;
                    uint64_t expected_bout = (oracle_diff < 0) ? 1ULL : 0ULL;

                    uint64_t actual_diff = engine.get_net_value(ndiff).to_uint64().value();
                    uint64_t actual_bout = (engine.get_net_value(nbout)[0] == Logic4::One) ? 1ULL : 0ULL;

                    CHECK_STRESS(actual_diff == expected_diff, "Subtractor diff mismatch w=" + std::to_string(w));
                    CHECK_STRESS(actual_bout == expected_bout, "Subtractor bout mismatch w=" + std::to_string(w));
                    if (failures > 10) return;
                }
            }
        }
    }
}

void stress_test_divider_signed() {
    std::cout << "[STRESS] 3. Fuzzing Signed Divider with extreme boundaries\n";
    std::mt19937_64 rng(999);

    std::vector<uint8_t> widths = {2, 4, 8, 16, 32, 64};
    for (uint8_t w : widths) {
        uint64_t mask = get_mask(w);
        uint64_t sign_bit = 1ULL << (w - 1);
        uint64_t min_neg = sign_bit; // Two's complement INT_MIN for width w
        uint64_t max_pos = sign_bit - 1; // INT_MAX for width w

        SimulationEngine engine;
        NetId nnum = engine.create_net("num", w);
        NetId nden = engine.create_net("den", w);
        NetId nquot = engine.create_net("quot", w);
        NetId nrem = engine.create_net("rem", w);

        auto div = std::make_unique<Divider>(0, engine.netlist(), w, true);
        engine.connect_pin_to_net(div->pin_id(0), nnum);
        engine.connect_pin_to_net(div->pin_id(1), nden);
        engine.connect_pin_to_net(div->pin_id(2), nquot);
        engine.connect_pin_to_net(div->pin_id(3), nrem);
        engine.add_component(std::move(div));

        CHECK_STRESS(engine.elaborate().success, "Divider elaboration for width=" + std::to_string(w));
        engine.reset();

        // 1. Division by 0 -> X
        engine.poke_net(nnum, LogicVector::from_uint64(w, 42 & mask));
        engine.poke_net(nden, LogicVector::from_uint64(w, 0));
        settle(engine);
        CHECK_STRESS(engine.get_net_value(nquot) == LogicVector::all_x(w), "Div by 0 quot must be X");
        CHECK_STRESS(engine.get_net_value(nrem) == LogicVector::all_x(w), "Div by 0 rem must be X");

        // 2. INT_MIN / -1
        engine.poke_net(nnum, LogicVector::from_uint64(w, min_neg));
        engine.poke_net(nden, LogicVector::from_uint64(w, mask)); // -1
        settle(engine);
        uint64_t q = engine.get_net_value(nquot).to_uint64().value();
        uint64_t r = engine.get_net_value(nrem).to_uint64().value();
        CHECK_STRESS(q == min_neg, "INT_MIN / -1 quot must wrap to INT_MIN w=" + std::to_string(w));
        CHECK_STRESS(r == 0ULL, "INT_MIN / -1 rem must be 0 w=" + std::to_string(w));

        // 3. Various combinations
        std::vector<int64_t> sample_vals = {
            to_signed_int64(min_neg, w),
            to_signed_int64(max_pos, w),
            -1, 1, 0, -2, 2, -10, 10
        };
        for (int64_t n_val : sample_vals) {
            for (int64_t d_val : sample_vals) {
                if (d_val == 0) continue;
                uint64_t n_u = static_cast<uint64_t>(n_val) & mask;
                uint64_t d_u = static_cast<uint64_t>(d_val) & mask;

                engine.poke_net(nnum, LogicVector::from_uint64(w, n_u));
                engine.poke_net(nden, LogicVector::from_uint64(w, d_u));
                settle(engine);

                int64_t exp_q_s, exp_r_s;
                if (n_val == std::numeric_limits<int64_t>::min() && d_val == -1) {
                    exp_q_s = n_val;
                    exp_r_s = 0;
                } else if (w < 64 && n_val == to_signed_int64(min_neg, w) && d_val == -1) {
                    exp_q_s = n_val; // wraps to itself
                    exp_r_s = 0;
                } else {
                    exp_q_s = n_val / d_val;
                    exp_r_s = n_val % d_val;
                }

                uint64_t exp_q = static_cast<uint64_t>(exp_q_s) & mask;
                uint64_t exp_r = static_cast<uint64_t>(exp_r_s) & mask;

                uint64_t act_q = engine.get_net_value(nquot).to_uint64().value();
                uint64_t act_r = engine.get_net_value(nrem).to_uint64().value();

                CHECK_STRESS(act_q == exp_q, "Signed div quot mismatch");
                CHECK_STRESS(act_r == exp_r, "Signed div rem mismatch");
            }
        }
    }
}

void stress_test_shifter_rotations() {
    std::cout << "[STRESS] 4. Stressing Shifter ROL, ROR, SRA with large shamt and 64-bit bounds\n";
    SimulationEngine engine;
    NetId nin = engine.create_net("in", 64);
    NetId nsh = engine.create_net("shamt", 6);
    NetId ndir = engine.create_net("dir", 3);
    NetId nout = engine.create_net("out", 64);

    auto sh = std::make_unique<Shifter>(0, engine.netlist(), 64, Shifter::Mode::SLL);
    engine.connect_pin_to_net(sh->pin_id(0), nin);
    engine.connect_pin_to_net(sh->pin_id(1), nsh);
    engine.connect_pin_to_net(sh->pin_id(2), ndir);
    engine.connect_pin_to_net(sh->pin_id(3), nout);
    engine.add_component(std::move(sh));

    CHECK_STRESS(engine.elaborate().success, "64-bit shifter elaboration");
    engine.reset();

    uint64_t test_pattern = 0xFEDCBA9876543210ULL;
    engine.poke_net(nin, LogicVector::from_uint64(64, test_pattern));

    for (uint64_t s = 0; s < 64; ++s) {
        // ROL
        engine.poke_net(ndir, LogicVector::from_uint64(3, 3));
        engine.poke_net(nsh, LogicVector::from_uint64(6, s));
        settle(engine);
        uint64_t rol_act = engine.get_net_value(nout).to_uint64().value();
        uint64_t rol_exp = (s == 0) ? test_pattern : ((test_pattern << s) | (test_pattern >> (64 - s)));
        CHECK_STRESS(rol_act == rol_exp, "ROL mismatch at s=" + std::to_string(s));

        // ROR
        engine.poke_net(ndir, LogicVector::from_uint64(3, 4));
        engine.poke_net(nsh, LogicVector::from_uint64(6, s));
        settle(engine);
        uint64_t ror_act = engine.get_net_value(nout).to_uint64().value();
        uint64_t ror_exp = (s == 0) ? test_pattern : ((test_pattern >> s) | (test_pattern << (64 - s)));
        CHECK_STRESS(ror_act == ror_exp, "ROR mismatch at s=" + std::to_string(s));
    }

    // SRA with shamt >= 64
    engine.poke_net(ndir, LogicVector::from_uint64(3, 2)); // SRA
    engine.poke_net(nin, LogicVector::from_uint64(64, 0x8000000000000000ULL));
    engine.poke_net(nsh, LogicVector::from_uint64(6, 63));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nout).to_uint64().value() == ~0ULL, "SRA shamt 63 msb=1");

    engine.poke_net(nin, LogicVector::from_uint64(64, 0x7FFFFFFFFFFFFFFFULL));
    engine.poke_net(nsh, LogicVector::from_uint64(6, 63));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nout).to_uint64().value() == 0ULL, "SRA shamt 63 msb=0");
}

void stress_test_alu_overflow_flags() {
    std::cout << "[STRESS] 5. Stressing 64-bit ALU Overflow (V) and Carry (C) Flags\n";
    SimulationEngine engine;
    auto alu = std::make_unique<Alu>(0, engine.netlist(), 64);
    NetId na = engine.create_net("a", 64);
    NetId nb = engine.create_net("b", 64);
    NetId nop = engine.create_net("op", 4);
    NetId nout = engine.create_net("out", 64);
    NetId nz = engine.create_net("z", 1);
    NetId nn = engine.create_net("n", 1);
    NetId nc = engine.create_net("c", 1);
    NetId nv = engine.create_net("v", 1);

    engine.connect_pin_to_net(alu->pin_id(0), na);
    engine.connect_pin_to_net(alu->pin_id(1), nb);
    engine.connect_pin_to_net(alu->pin_id(2), nop);
    engine.connect_pin_to_net(alu->pin_id(3), nout);
    engine.connect_pin_to_net(alu->pin_id(4), nz);
    engine.connect_pin_to_net(alu->pin_id(5), nn);
    engine.connect_pin_to_net(alu->pin_id(6), nc);
    engine.connect_pin_to_net(alu->pin_id(7), nv);
    engine.add_component(std::move(alu));

    CHECK_STRESS(engine.elaborate().success, "ALU elaboration");
    engine.reset();

    // 1. ADD INT64_MAX + 1 -> Overflow = 1, Carry = 0
    engine.poke_net(nop, LogicVector::from_uint64(4, 0));
    engine.poke_net(na, LogicVector::from_uint64(64, 0x7FFFFFFFFFFFFFFFULL));
    engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nv)[0] == Logic4::One, "ADD INT64_MAX + 1 V=1");
    CHECK_STRESS(engine.get_net_value(nc)[0] == Logic4::Zero, "ADD INT64_MAX + 1 C=0");
    CHECK_STRESS(engine.get_net_value(nn)[0] == Logic4::One, "ADD INT64_MAX + 1 N=1 (result is negative)");

    // 2. ADD INT64_MIN + (-1) -> Overflow = 1, Carry = 1
    engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
    engine.poke_net(nb, LogicVector::from_uint64(64, ~0ULL));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nv)[0] == Logic4::One, "ADD INT64_MIN + -1 V=1");
    CHECK_STRESS(engine.get_net_value(nc)[0] == Logic4::One, "ADD INT64_MIN + -1 C=1");

    // 3. SUB INT64_MIN - 1 -> Overflow = 1
    engine.poke_net(nop, LogicVector::from_uint64(4, 1)); // SUB
    engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
    engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nv)[0] == Logic4::One, "SUB INT64_MIN - 1 V=1");
    CHECK_STRESS(engine.get_net_value(nout).to_uint64().value() == 0x7FFFFFFFFFFFFFFFULL, "SUB INT64_MIN - 1 Out=INT64_MAX");

    // 4. SUB 0 - 0 -> Zero = 1, Carry = 1 (no borrow)
    engine.poke_net(na, LogicVector::from_uint64(64, 0ULL));
    engine.poke_net(nb, LogicVector::from_uint64(64, 0ULL));
    settle(engine);
    CHECK_STRESS(engine.get_net_value(nz)[0] == Logic4::One, "SUB 0 - 0 Z=1");
    CHECK_STRESS(engine.get_net_value(nc)[0] == Logic4::One, "SUB 0 - 0 C=1 (no borrow)");
    CHECK_STRESS(engine.get_net_value(nv)[0] == Logic4::Zero, "SUB 0 - 0 V=0");
}

int main() {
    std::cout << "======================================================\n";
    std::cout << "EMPIRICAL CHALLENGER STRESS HARNESS - M2 IT2\n";
    std::cout << "======================================================\n";

    stress_test_adder_oracle();
    stress_test_subtractor_oracle();
    stress_test_divider_signed();
    stress_test_shifter_rotations();
    stress_test_alu_overflow_flags();

    std::cout << "======================================================\n";
    std::cout << "Total Challenger Failures: " << failures << "\n";
    std::cout << "======================================================\n";
    return failures ? 1 : 0;
}
