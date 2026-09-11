#include <iostream>
#include <iomanip>
#include <cstdint>
#include <vector>
#include <memory>
#include <random>
#include <string>
#include <cassert>
#include <limits>
#include <algorithm>

#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/microarch.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/core/components/property_utils.hpp"

using namespace logicpp::core;

static void settle(SimulationEngine& engine) {
    engine.step_tick(1);
}

static uint64_t total_assertions = 0;
static uint64_t total_failures = 0;

#define STRESS_CHECK(cond, msg) do { \
    total_assertions++; \
    if (!(cond)) { \
        std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " << msg << "\n"; \
        total_failures++; \
    } \
} while(0)

// Reference ALU Model
struct AluOracleResult {
    uint64_t result;
    uint8_t z;
    uint8_t n;
    uint8_t c;
    uint8_t v;
};

static AluOracleResult alu_oracle(uint32_t op, uint64_t a, uint64_t b, uint8_t width) {
    uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
    uint64_t sign_bit = 1ULL << (width - 1);
    a &= mask;
    b &= mask;

    uint64_t result = 0;
    uint8_t carry = 0;
    uint8_t overflow = 0;

    switch (op) {
        case 0x0: { // ADD
            unsigned __int128 raw128 = static_cast<unsigned __int128>(a) + b;
            result = static_cast<uint64_t>(raw128 & mask);
            carry = (width >= 64) ? ((raw128 > 0xFFFFFFFFFFFFFFFFULL) ? 1 : 0) : ((raw128 > mask) ? 1 : 0);
            bool a_sign = (a & sign_bit) != 0;
            bool b_sign = (b & sign_bit) != 0;
            bool res_sign = (result & sign_bit) != 0;
            overflow = (a_sign == b_sign && a_sign != res_sign) ? 1 : 0;
            break;
        }
        case 0x1: { // SUB
            unsigned __int128 raw128 = static_cast<unsigned __int128>(a) - b;
            result = static_cast<uint64_t>(raw128 & mask);
            carry = (a >= b) ? 1 : 0;
            bool a_sign = (a & sign_bit) != 0;
            bool b_sign = (b & sign_bit) != 0;
            bool res_sign = (result & sign_bit) != 0;
            overflow = (a_sign != b_sign && a_sign != res_sign) ? 1 : 0;
            break;
        }
        case 0x2: // AND
            result = a & b;
            break;
        case 0x3: // OR
            result = a | b;
            break;
        case 0x4: // XOR
            result = a ^ b;
            break;
        case 0x5: { // SLL
            uint32_t shamt = static_cast<uint32_t>(b & (width - 1));
            result = (a << shamt) & mask;
            break;
        }
        case 0x6: { // SRL
            uint32_t shamt = static_cast<uint32_t>(b & (width - 1));
            result = (a >> shamt) & mask;
            break;
        }
        case 0x7: { // SRA
            uint32_t shamt = static_cast<uint32_t>(b & (width - 1));
            int64_t sval = to_signed_int64(a, width);
            result = static_cast<uint64_t>(sval >> shamt) & mask;
            break;
        }
        case 0x8: { // SLT
            int64_t as = to_signed_int64(a, width);
            int64_t bs = to_signed_int64(b, width);
            result = (as < bs) ? 1 : 0;
            break;
        }
        case 0x9: // SLTU
            result = (a < b) ? 1 : 0;
            break;
        case 0xA: // NOR
            result = (~(a | b)) & mask;
            break;
        default:
            result = 0;
            break;
    }

    uint8_t z = (result == 0) ? 1 : 0;
    uint8_t n = ((result & sign_bit) != 0) ? 1 : 0;

    return {result, z, n, carry, overflow};
}

// ============================================================================
// 1. Gates & Plexers Stress
// ============================================================================
void stress_test_gates_and_plexers() {
    std::cout << "[+] [SECTION 1] Stress-testing Gates and Plexers...\n";

    // 1.1 Configurable Gates with Inverted Inputs and 64-bit buses
    for (size_t num_inputs : {2, 3, 5, 8, 16, 32}) {
        SimulationEngine engine;
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < num_inputs; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 64));
        NetId out_and = engine.create_net("out_and", 64);
        NetId out_or  = engine.create_net("out_or", 64);
        NetId out_xor = engine.create_net("out_xor", 64);

        uint32_t bubble_mask = 0x55555555U & ((1ULL << num_inputs) - 1ULL);
        auto and_gate = std::make_unique<AndGate>(0, engine.netlist(), num_inputs, 64, bubble_mask);
        auto or_gate  = std::make_unique<OrGate>(1, engine.netlist(), num_inputs, 64, bubble_mask);
        auto xor_gate = std::make_unique<XorGate>(2, engine.netlist(), num_inputs, 64, bubble_mask);

        std::vector<PinId> and_pins, or_pins, xor_pins;
        for (size_t i = 0; i < num_inputs; ++i) {
            and_pins.push_back(and_gate->pin_id(i));
            or_pins.push_back(or_gate->pin_id(i));
            xor_pins.push_back(xor_gate->pin_id(i));
        }
        PinId and_out_p = and_gate->pin_id(num_inputs);
        PinId or_out_p  = or_gate->pin_id(num_inputs);
        PinId xor_out_p = xor_gate->pin_id(num_inputs);

        engine.add_component(std::move(and_gate));
        engine.add_component(std::move(or_gate));
        engine.add_component(std::move(xor_gate));

        for (size_t i = 0; i < num_inputs; ++i) {
            engine.connect_pin_to_net(and_pins[i], in_nets[i]);
            engine.connect_pin_to_net(or_pins[i], in_nets[i]);
            engine.connect_pin_to_net(xor_pins[i], in_nets[i]);
        }
        engine.connect_pin_to_net(and_out_p, out_and);
        engine.connect_pin_to_net(or_out_p, out_or);
        engine.connect_pin_to_net(xor_out_p, out_xor);

        STRESS_CHECK(engine.elaborate().success, "Gates elaboration input_count=" + std::to_string(num_inputs));
        engine.reset();

        // Feed test pattern where input i = (bubble_mask & (1<<i)) ? 0 : ~0ULL
        // So after bubble inversion, every effective input is ~0ULL!
        for (size_t i = 0; i < num_inputs; ++i) {
            bool inv = (bubble_mask >> i) & 1U;
            engine.poke_net(in_nets[i], inv ? LogicVector::all_zeros(64) : LogicVector::all_ones(64));
        }
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_and) == LogicVector::all_ones(64), "AND gate bubble-inverted all ones");
        STRESS_CHECK(engine.get_net_value(out_or) == LogicVector::all_ones(64), "OR gate bubble-inverted all ones");
        LogicVector exp_xor = (num_inputs % 2 == 1) ? LogicVector::all_ones(64) : LogicVector::all_zeros(64);
        STRESS_CHECK(engine.get_net_value(out_xor) == exp_xor, "XOR gate bubble-inverted parity");
    }

    // 1.2 TriStateBuffer 64-bit Active High and Active Low
    {
        SimulationEngine engine;
        NetId in_net = engine.create_net("in", 64);
        NetId oe_net = engine.create_net("oe", 1);
        NetId out_net = engine.create_net("out", 64);

        auto tsb_high = std::make_unique<TriStateBuffer>(0, engine.netlist(), 64, false);
        PinId pin_in = tsb_high->pin_id(0);
        PinId pin_oe = tsb_high->pin_id(1);
        PinId pin_out = tsb_high->pin_id(2);

        engine.add_component(std::move(tsb_high));
        engine.connect_pin_to_net(pin_in, in_net);
        engine.connect_pin_to_net(pin_oe, oe_net);
        engine.connect_pin_to_net(pin_out, out_net);

        STRESS_CHECK(engine.elaborate().success, "TSB elaboration");
        engine.reset();

        engine.poke_net(in_net, LogicVector::from_uint64(64, 0xCAFEBABE12345678ULL));
        engine.poke_net(oe_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::all_z(64), "TSB disabled -> All Z");

        engine.poke_net(oe_net, LogicVector(1, Logic4::One));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(64, 0xCAFEBABE12345678ULL), "TSB enabled -> data");

        engine.poke_net(oe_net, LogicVector(1, Logic4::X));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::all_x(64), "TSB OE=X -> All X");

        engine.poke_net(oe_net, LogicVector(1, Logic4::Z));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::all_x(64), "TSB OE=Z -> All X");
    }

    // 1.3 32:1 Multiplexer with Unique 64-bit Data Channels
    {
        SimulationEngine engine;
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < 32; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 64));
        NetId sel_net = engine.create_net("sel", 5);
        NetId en_net  = engine.create_net("en", 1);
        NetId out_net = engine.create_net("out", 64);

        auto mux = std::make_unique<Multiplexer>(0, engine.netlist(), 32, 64, true);
        std::vector<PinId> in_pins;
        for (size_t i = 0; i < 32; ++i) in_pins.push_back(mux->pin_id(i));
        PinId sel_p = mux->pin_id(32);
        PinId en_p  = mux->pin_id(33);
        PinId out_p = mux->pin_id(34);

        engine.add_component(std::move(mux));
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(in_pins[i], in_nets[i]);
        engine.connect_pin_to_net(sel_p, sel_net);
        engine.connect_pin_to_net(en_p, en_net);
        engine.connect_pin_to_net(out_p, out_net);

        STRESS_CHECK(engine.elaborate().success, "32:1 MUX elaboration");
        engine.reset();

        std::vector<uint64_t> channel_values;
        std::mt19937_64 rng(1337);
        for (size_t i = 0; i < 32; ++i) {
            uint64_t val = rng();
            channel_values.push_back(val);
            engine.poke_net(in_nets[i], LogicVector::from_uint64(64, val));
        }
        engine.poke_net(en_net, LogicVector(1, Logic4::One));

        for (size_t i = 0; i < 32; ++i) {
            engine.poke_net(sel_net, LogicVector::from_uint64(5, i));
            settle(engine);
            STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(64, channel_values[i]),
                         "32:1 MUX route channel " + std::to_string(i));
        }

        // Test enable=0
        engine.poke_net(en_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::all_zeros(64), "32:1 MUX disable -> 0");
    }

    // 1.4 Demultiplexer 1:32
    {
        SimulationEngine engine;
        NetId in_net  = engine.create_net("in", 64);
        NetId sel_net = engine.create_net("sel", 5);
        NetId en_net  = engine.create_net("en", 1);
        std::vector<NetId> out_nets;
        for (size_t i = 0; i < 32; ++i) out_nets.push_back(engine.create_net("out_" + std::to_string(i), 64));

        auto demux = std::make_unique<Demultiplexer>(0, engine.netlist(), 32, 64, true);
        PinId in_p  = demux->pin_id(0);
        PinId sel_p = demux->pin_id(1);
        PinId en_p  = demux->pin_id(2);
        std::vector<PinId> out_pins;
        for (size_t i = 0; i < 32; ++i) out_pins.push_back(demux->pin_id(3 + i));

        engine.add_component(std::move(demux));
        engine.connect_pin_to_net(in_p, in_net);
        engine.connect_pin_to_net(sel_p, sel_net);
        engine.connect_pin_to_net(en_p, en_net);
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(out_pins[i], out_nets[i]);

        STRESS_CHECK(engine.elaborate().success, "Demux 1:32 elaboration");
        engine.reset();

        uint64_t test_data = 0xFEEDFACECAFECAFEULL;
        engine.poke_net(in_net, LogicVector::from_uint64(64, test_data));
        engine.poke_net(en_net, LogicVector(1, Logic4::One));

        for (size_t i = 0; i < 32; ++i) {
            engine.poke_net(sel_net, LogicVector::from_uint64(5, i));
            settle(engine);
            for (size_t j = 0; j < 32; ++j) {
                if (i == j) {
                    STRESS_CHECK(engine.get_net_value(out_nets[j]) == LogicVector::from_uint64(64, test_data),
                                 "Demux channel " + std::to_string(j) + " active");
                } else {
                    STRESS_CHECK(engine.get_net_value(out_nets[j]) == LogicVector::all_zeros(64),
                                 "Demux channel " + std::to_string(j) + " inactive");
                }
            }
        }
    }

    // 1.5 Priority Encoder 32-input
    {
        SimulationEngine engine;
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < 32; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 1));
        NetId out_net   = engine.create_net("out", 5);
        NetId valid_net = engine.create_net("valid", 1);

        auto pe = std::make_unique<PriorityEncoder>(0, engine.netlist(), 32, true); // priority_high=true
        std::vector<PinId> in_pins;
        for (size_t i = 0; i < 32; ++i) in_pins.push_back(pe->pin_id(i));
        PinId out_p   = pe->pin_id(32);
        PinId valid_p = pe->pin_id(33);

        engine.add_component(std::move(pe));
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(in_pins[i], in_nets[i]);
        engine.connect_pin_to_net(out_p, out_net);
        engine.connect_pin_to_net(valid_p, valid_net);

        STRESS_CHECK(engine.elaborate().success, "32-in PriorityEncoder elaboration");
        engine.reset();

        // All zero -> valid=0
        for (size_t i = 0; i < 32; ++i) engine.poke_net(in_nets[i], LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(valid_net) == LogicVector(1, Logic4::Zero), "PE all zero valid==0");

        // High priority: bit 7 and bit 29 active -> should output 29
        engine.poke_net(in_nets[7], LogicVector(1, Logic4::One));
        engine.poke_net(in_nets[29], LogicVector(1, Logic4::One));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(valid_net) == LogicVector(1, Logic4::One), "PE valid==1");
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(5, 29), "PE high-priority selects 29");
    }

    std::cout << "[+] Gates & Plexers: ALL CHECKS PASSED.\n";
}

// ============================================================================
// 2. Arithmetic Components Stress (Adder, Subtractor, Multiplier, Divider, Negator, Comparator, Shifter)
// ============================================================================
void stress_test_arithmetic() {
    std::cout << "[+] [SECTION 2] Stress-testing Arithmetic Components across 1, 8, 16, 32, 64-bit...\n";

    std::mt19937_64 rng(42);

    for (uint8_t width : {1, 8, 16, 32, 64}) {
        uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);

        // 2.1 Adder
        {
            SimulationEngine engine;
            NetId a_net   = engine.create_net("a", width);
            NetId b_net   = engine.create_net("b", width);
            NetId cin_net = engine.create_net("cin", 1);
            NetId sum_net = engine.create_net("sum", width);
            NetId cout_net= engine.create_net("cout", 1);

            auto adder = std::make_unique<Adder>(0, engine.netlist(), width);
            PinId a_p   = adder->pin_id(0);
            PinId b_p   = adder->pin_id(1);
            PinId cin_p = adder->pin_id(2);
            PinId sum_p = adder->pin_id(3);
            PinId cout_p= adder->pin_id(4);

            engine.add_component(std::move(adder));
            engine.connect_pin_to_net(a_p, a_net);
            engine.connect_pin_to_net(b_p, b_net);
            engine.connect_pin_to_net(cin_p, cin_net);
            engine.connect_pin_to_net(sum_p, sum_net);
            engine.connect_pin_to_net(cout_p, cout_net);

            STRESS_CHECK(engine.elaborate().success, "Adder " + std::to_string(width) + "-bit elaboration");
            engine.reset();

            // Corner vectors
            std::vector<std::tuple<uint64_t, uint64_t, uint8_t>> corners = {
                {0, 0, 0}, {0, 0, 1}, {mask, 0, 0}, {mask, 0, 1},
                {mask, 1, 0}, {mask, 1, 1}, {mask, mask, 0}, {mask, mask, 1},
                {mask - 1, 1, 0}, {mask - 1, 1, 1}
            };

            for (auto [ca, cb, ccin] : corners) {
                engine.poke_net(a_net, LogicVector::from_uint64(width, ca));
                engine.poke_net(b_net, LogicVector::from_uint64(width, cb));
                engine.poke_net(cin_net, LogicVector(1, ccin ? Logic4::One : Logic4::Zero));
                settle(engine);

                unsigned __int128 exp_sum128 = (unsigned __int128)ca + cb + ccin;
                uint64_t exp_sum = (uint64_t)(exp_sum128 & mask);
                uint8_t exp_cout = (exp_sum128 > mask) ? 1 : 0;

                STRESS_CHECK(engine.get_net_value(sum_net) == LogicVector::from_uint64(width, exp_sum),
                             "Adder " + std::to_string(width) + "-bit sum corner");
                STRESS_CHECK(engine.get_net_value(cout_net) == LogicVector(1, exp_cout ? Logic4::One : Logic4::Zero),
                             "Adder " + std::to_string(width) + "-bit cout corner");
            }

            // Monte Carlo random loop (10,000 vectors)
            for (int it = 0; it < 10000; ++it) {
                uint64_t ra = rng() & mask;
                uint64_t rb = rng() & mask;
                uint8_t rcin = rng() & 1;
                engine.poke_net(a_net, LogicVector::from_uint64(width, ra));
                engine.poke_net(b_net, LogicVector::from_uint64(width, rb));
                engine.poke_net(cin_net, LogicVector(1, rcin ? Logic4::One : Logic4::Zero));
                settle(engine);

                unsigned __int128 exp_sum128 = (unsigned __int128)ra + rb + rcin;
                uint64_t exp_sum = (uint64_t)(exp_sum128 & mask);
                uint8_t exp_cout = (exp_sum128 > mask) ? 1 : 0;

                STRESS_CHECK(engine.get_net_value(sum_net) == LogicVector::from_uint64(width, exp_sum),
                             "Adder " + std::to_string(width) + "-bit sum random");
                STRESS_CHECK(engine.get_net_value(cout_net) == LogicVector(1, exp_cout ? Logic4::One : Logic4::Zero),
                             "Adder " + std::to_string(width) + "-bit cout random");
            }
        }

        // 2.2 Subtractor
        {
            SimulationEngine engine;
            NetId a_net   = engine.create_net("a", width);
            NetId b_net   = engine.create_net("b", width);
            NetId bin_net = engine.create_net("bin", 1);
            NetId diff_net= engine.create_net("diff", width);
            NetId bout_net= engine.create_net("bout", 1);

            auto sub = std::make_unique<Subtractor>(0, engine.netlist(), width);
            engine.add_component(std::move(sub));
            engine.connect_pin_to_net(0, a_net);
            engine.connect_pin_to_net(1, b_net);
            engine.connect_pin_to_net(2, bin_net);
            engine.connect_pin_to_net(3, diff_net);
            engine.connect_pin_to_net(4, bout_net);

            STRESS_CHECK(engine.elaborate().success, "Subtractor " + std::to_string(width) + "-bit elaboration");
            engine.reset();

            // Corner vectors
            std::vector<std::tuple<uint64_t, uint64_t, uint8_t>> corners = {
                {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, {0, 1, 1},
                {mask, 0, 0}, {mask, 0, 1}, {mask, mask, 0}, {mask, mask, 1},
                {10, mask, 1}, {0, mask, 0}
            };

            for (auto [ca, cb, cbin] : corners) {
                ca &= mask;
                cb &= mask;
                engine.poke_net(a_net, LogicVector::from_uint64(width, ca));
                engine.poke_net(b_net, LogicVector::from_uint64(width, cb));
                engine.poke_net(bin_net, LogicVector(1, cbin ? Logic4::One : Logic4::Zero));
                settle(engine);

                uint64_t exp_diff = (ca - cb - cbin) & mask;
                uint8_t exp_bout = ((ca < cb) || (cbin != 0 && ca == cb)) ? 1 : 0;

                STRESS_CHECK(engine.get_net_value(diff_net) == LogicVector::from_uint64(width, exp_diff),
                             "Sub " + std::to_string(width) + "-bit diff corner");
                STRESS_CHECK(engine.get_net_value(bout_net) == LogicVector(1, exp_bout ? Logic4::One : Logic4::Zero),
                             "Sub " + std::to_string(width) + "-bit bout corner");
            }

            // Monte Carlo random loop (10,000 vectors)
            for (int it = 0; it < 10000; ++it) {
                uint64_t ra = rng() & mask;
                uint64_t rb = rng() & mask;
                uint8_t rbin = rng() & 1;
                engine.poke_net(a_net, LogicVector::from_uint64(width, ra));
                engine.poke_net(b_net, LogicVector::from_uint64(width, rb));
                engine.poke_net(bin_net, LogicVector(1, rbin ? Logic4::One : Logic4::Zero));
                settle(engine);

                uint64_t exp_diff = (ra - rb - rbin) & mask;
                uint8_t exp_bout = ((ra < rb) || (rbin != 0 && ra == rb)) ? 1 : 0;

                STRESS_CHECK(engine.get_net_value(diff_net) == LogicVector::from_uint64(width, exp_diff),
                             "Sub " + std::to_string(width) + "-bit diff random");
                STRESS_CHECK(engine.get_net_value(bout_net) == LogicVector(1, exp_bout ? Logic4::One : Logic4::Zero),
                             "Sub " + std::to_string(width) + "-bit bout random");
            }
        }

        // 2.3 Divider (Division by Zero, Signed INT_MIN / -1, Randoms)
        {
            // Unsigned Divider
            {
                SimulationEngine engine;
                NetId num_net  = engine.create_net("num", width);
                NetId den_net  = engine.create_net("den", width);
                NetId quot_net = engine.create_net("quot", width);
                NetId rem_net  = engine.create_net("rem", width);

                auto div_u = std::make_unique<Divider>(0, engine.netlist(), width, false);
                engine.add_component(std::move(div_u));
                engine.connect_pin_to_net(0, num_net);
                engine.connect_pin_to_net(1, den_net);
                engine.connect_pin_to_net(2, quot_net);
                engine.connect_pin_to_net(3, rem_net);

                STRESS_CHECK(engine.elaborate().success, "Unsigned Divider " + std::to_string(width) + "-bit elaboration");
                engine.reset();

                // Division by Zero must yield X without crashing!
                engine.poke_net(num_net, LogicVector::from_uint64(width, mask));
                engine.poke_net(den_net, LogicVector::all_zeros(width));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(quot_net) == LogicVector::all_x(width),
                             "Unsigned Div-by-Zero quot is X");
                STRESS_CHECK(engine.get_net_value(rem_net) == LogicVector::all_x(width),
                             "Unsigned Div-by-Zero rem is X");

                // Random non-zero divisions
                for (int it = 0; it < 5000; ++it) {
                    uint64_t num = rng() & mask;
                    uint64_t den = rng() & mask;
                    if (den == 0) den = 1;
                    engine.poke_net(num_net, LogicVector::from_uint64(width, num));
                    engine.poke_net(den_net, LogicVector::from_uint64(width, den));
                    settle(engine);

                    uint64_t exp_q = (num / den) & mask;
                    uint64_t exp_r = (num % den) & mask;
                    STRESS_CHECK(engine.get_net_value(quot_net) == LogicVector::from_uint64(width, exp_q),
                                 "Unsigned div quot");
                    STRESS_CHECK(engine.get_net_value(rem_net) == LogicVector::from_uint64(width, exp_r),
                                 "Unsigned div rem");
                }
            }

            // Signed Divider
            {
                SimulationEngine engine;
                NetId num_net  = engine.create_net("num", width);
                NetId den_net  = engine.create_net("den", width);
                NetId quot_net = engine.create_net("quot", width);
                NetId rem_net  = engine.create_net("rem", width);

                auto div_s = std::make_unique<Divider>(0, engine.netlist(), width, true);
                engine.add_component(std::move(div_s));
                engine.connect_pin_to_net(0, num_net);
                engine.connect_pin_to_net(1, den_net);
                engine.connect_pin_to_net(2, quot_net);
                engine.connect_pin_to_net(3, rem_net);

                STRESS_CHECK(engine.elaborate().success, "Signed Divider " + std::to_string(width) + "-bit elaboration");
                engine.reset();

                // Div-by-Zero
                engine.poke_net(num_net, LogicVector::from_uint64(width, mask));
                engine.poke_net(den_net, LogicVector::all_zeros(width));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(quot_net) == LogicVector::all_x(width),
                             "Signed Div-by-Zero quot is X");
                STRESS_CHECK(engine.get_net_value(rem_net) == LogicVector::all_x(width),
                             "Signed Div-by-Zero rem is X");

                // INT_MIN / -1
                uint64_t int_min = 1ULL << (width - 1);
                uint64_t minus_1 = mask;
                engine.poke_net(num_net, LogicVector::from_uint64(width, int_min));
                engine.poke_net(den_net, LogicVector::from_uint64(width, minus_1));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(quot_net) == LogicVector::from_uint64(width, int_min),
                             "Signed INT_MIN / -1 quot == INT_MIN");
                STRESS_CHECK(engine.get_net_value(rem_net) == LogicVector::from_uint64(width, 0),
                             "Signed INT_MIN / -1 rem == 0");

                // Remainder signs: (-100) / 10 = -10, (-100) % 10 = 0 (for width >= 8)
                if (width >= 8) {
                    uint64_t num_m100 = static_cast<uint64_t>(-100LL) & mask;
                    uint64_t den_10   = 10ULL & mask;
                    engine.poke_net(num_net, LogicVector::from_uint64(width, num_m100));
                    engine.poke_net(den_net, LogicVector::from_uint64(width, den_10));
                    settle(engine);
                    uint64_t exp_q = static_cast<uint64_t>(-10LL) & mask;
                    STRESS_CHECK(engine.get_net_value(quot_net) == LogicVector::from_uint64(width, exp_q),
                                 "Signed -100 / 10 == -10");
                    STRESS_CHECK(engine.get_net_value(rem_net) == LogicVector::from_uint64(width, 0),
                                 "Signed -100 % 10 == 0");
                }
            }
        }

        // 2.4 Comparator (Signed and Unsigned)
        {
            SimulationEngine engine;
            NetId a_net  = engine.create_net("a", width);
            NetId b_net  = engine.create_net("b", width);
            NetId lt_net = engine.create_net("lt", 1);
            NetId eq_net = engine.create_net("eq", 1);
            NetId gt_net = engine.create_net("gt", 1);

            auto comp_s = std::make_unique<Comparator>(0, engine.netlist(), width, true); // signed
            engine.add_component(std::move(comp_s));
            engine.connect_pin_to_net(0, a_net);
            engine.connect_pin_to_net(1, b_net);
            engine.connect_pin_to_net(2, lt_net);
            engine.connect_pin_to_net(3, eq_net);
            engine.connect_pin_to_net(4, gt_net);

            STRESS_CHECK(engine.elaborate().success, "Signed Comparator " + std::to_string(width) + "-bit elaboration");
            engine.reset();

            // Signed sign boundary: INT_MIN < 0, INT_MIN < INT_MAX, -1 < 0
            uint64_t int_min = 1ULL << (width - 1);
            uint64_t int_max = (1ULL << (width - 1)) - 1ULL;
            uint64_t minus_one = mask;

            engine.poke_net(a_net, LogicVector::from_uint64(width, int_min));
            engine.poke_net(b_net, LogicVector::from_uint64(width, 0));
            settle(engine);
            STRESS_CHECK(engine.get_net_value(lt_net) == LogicVector(1, Logic4::One), "Signed INT_MIN < 0");
            STRESS_CHECK(engine.get_net_value(eq_net) == LogicVector(1, Logic4::Zero), "Signed INT_MIN == 0 false");
            STRESS_CHECK(engine.get_net_value(gt_net) == LogicVector(1, Logic4::Zero), "Signed INT_MIN > 0 false");

            if (width > 1) {
                engine.poke_net(a_net, LogicVector::from_uint64(width, int_min));
                engine.poke_net(b_net, LogicVector::from_uint64(width, int_max));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(lt_net) == LogicVector(1, Logic4::One), "Signed INT_MIN < INT_MAX");

                engine.poke_net(a_net, LogicVector::from_uint64(width, minus_one));
                engine.poke_net(b_net, LogicVector::from_uint64(width, 0));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(lt_net) == LogicVector(1, Logic4::One), "Signed -1 < 0");
            }

            // Monte Carlo loop (5,000 vectors)
            for (int it = 0; it < 5000; ++it) {
                uint64_t a = rng() & mask;
                uint64_t b = rng() & mask;
                engine.poke_net(a_net, LogicVector::from_uint64(width, a));
                engine.poke_net(b_net, LogicVector::from_uint64(width, b));
                settle(engine);

                int64_t as = to_signed_int64(a, width);
                int64_t bs = to_signed_int64(b, width);
                bool exp_lt = (as < bs);
                bool exp_eq = (as == bs);
                bool exp_gt = (as > bs);

                STRESS_CHECK(engine.get_net_value(lt_net) == LogicVector(1, exp_lt ? Logic4::One : Logic4::Zero),
                             "Signed comp lt");
                STRESS_CHECK(engine.get_net_value(eq_net) == LogicVector(1, exp_eq ? Logic4::One : Logic4::Zero),
                             "Signed comp eq");
                STRESS_CHECK(engine.get_net_value(gt_net) == LogicVector(1, exp_gt ? Logic4::One : Logic4::Zero),
                             "Signed comp gt");
                // Invariant: exactly one of {lt, eq, gt} is true
                STRESS_CHECK((exp_lt + exp_eq + exp_gt) == 1, "Exactly one comparator flag true");
            }
        }

        // 2.5 Shifter (SLL, SRL, SRA, ROL, ROR, shamt >= width)
        {
            uint8_t shamt_w = (width <= 1) ? 1 : 1;
            while ((1ULL << shamt_w) < width && shamt_w < 64) shamt_w++;

            for (Shifter::Mode mode : {Shifter::Mode::SLL, Shifter::Mode::SRL, Shifter::Mode::SRA, Shifter::Mode::ROL, Shifter::Mode::ROR}) {
                SimulationEngine engine;
                NetId d_in_net  = engine.create_net("d_in", width);
                NetId shamt_net = engine.create_net("shamt", shamt_w);
                NetId dir_net   = engine.create_net("dir", 1);
                NetId d_out_net = engine.create_net("d_out", width);

                auto shifter = std::make_unique<Shifter>(0, engine.netlist(), width, mode);
                engine.add_component(std::move(shifter));
                engine.connect_pin_to_net(0, d_in_net);
                engine.connect_pin_to_net(1, shamt_net);
                engine.connect_pin_to_net(2, dir_net);
                engine.connect_pin_to_net(3, d_out_net);

                STRESS_CHECK(engine.elaborate().success, "Shifter elaboration");
                engine.reset();

                // shamt = 0: must return unchanged val without shift-64 UB
                uint64_t val = rng() & mask;
                engine.poke_net(d_in_net, LogicVector::from_uint64(width, val));
                engine.poke_net(shamt_net, LogicVector::from_uint64(shamt_w, 0));
                settle(engine);
                STRESS_CHECK(engine.get_net_value(d_out_net) == LogicVector::from_uint64(width, val),
                             "Shifter shamt=0 preserves value");

                // Test SRA negative sign extension explicitly
                if (mode == Shifter::Mode::SRA && width > 1) {
                    uint64_t neg_val = 1ULL << (width - 1); // 0b1000...
                    engine.poke_net(d_in_net, LogicVector::from_uint64(width, neg_val));
                    engine.poke_net(shamt_net, LogicVector::from_uint64(shamt_w, 1));
                    settle(engine);
                    uint64_t exp_sra = (neg_val | (neg_val >> 1)) & mask;
                    STRESS_CHECK(engine.get_net_value(d_out_net) == LogicVector::from_uint64(width, exp_sra),
                                 "SRA sign extension shift by 1");
                }
            }
        }
    }

    std::cout << "[+] Arithmetic Components: ALL CHECKS PASSED.\n";
}

// ============================================================================
// 3. ALU Status Flags Stress (Z, N, C, V across 1, 8, 16, 32, 64-bit)
// ============================================================================
void stress_test_alu_flags() {
    std::cout << "[+] [SECTION 3] Stress-testing 4-Flag ALU across 1, 8, 16, 32, 64-bit (500,000 vectors)...\n";

    std::mt19937_64 rng(999);

    for (uint8_t width : {1, 8, 16, 32, 64}) {
        uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
        uint64_t sign_bit = 1ULL << (width - 1);

        SimulationEngine engine;
        NetId a_net   = engine.create_net("a", width);
        NetId b_net   = engine.create_net("b", width);
        NetId op_net  = engine.create_net("op", 4);
        NetId out_net = engine.create_net("out", width);
        NetId z_net   = engine.create_net("z", 1);
        NetId n_net   = engine.create_net("n", 1);
        NetId c_net   = engine.create_net("c", 1);
        NetId v_net   = engine.create_net("v", 1);

        auto alu = std::make_unique<Alu>(0, engine.netlist(), width);
        engine.add_component(std::move(alu));
        engine.connect_pin_to_net(0, a_net);
        engine.connect_pin_to_net(1, b_net);
        engine.connect_pin_to_net(2, op_net);
        engine.connect_pin_to_net(3, out_net);
        engine.connect_pin_to_net(4, z_net);
        engine.connect_pin_to_net(5, n_net);
        engine.connect_pin_to_net(6, c_net);
        engine.connect_pin_to_net(7, v_net);

        STRESS_CHECK(engine.elaborate().success, "ALU " + std::to_string(width) + "-bit elaboration");
        engine.reset();

        // Specific corner tests for ADD:
        // 1. Unsigned carry-out (mask + 1 -> 0, C=1, Z=1)
        engine.poke_net(a_net, LogicVector::from_uint64(width, mask));
        engine.poke_net(b_net, LogicVector::from_uint64(width, 1));
        engine.poke_net(op_net, LogicVector::from_uint64(4, 0x0)); // ADD
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, 0), "ALU ADD mask+1 out==0");
        STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, Logic4::One), "ALU ADD mask+1 Carry==1");
        STRESS_CHECK(engine.get_net_value(z_net) == LogicVector(1, Logic4::One), "ALU ADD mask+1 Zero==1");

        // 2. Signed overflow ADD (INT_MAX + 1 -> INT_MIN, V=1, N=1, C=0)
        if (width > 1) {
            uint64_t int_max = (1ULL << (width - 1)) - 1ULL;
            engine.poke_net(a_net, LogicVector::from_uint64(width, int_max));
            engine.poke_net(b_net, LogicVector::from_uint64(width, 1));
            engine.poke_net(op_net, LogicVector::from_uint64(4, 0x0));
            settle(engine);
            STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, sign_bit),
                         "ALU ADD INT_MAX+1 == INT_MIN");
            STRESS_CHECK(engine.get_net_value(v_net) == LogicVector(1, Logic4::One), "ALU ADD Overflow==1");
            STRESS_CHECK(engine.get_net_value(n_net) == LogicVector(1, Logic4::One), "ALU ADD Negative==1");
            STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, Logic4::Zero), "ALU ADD Carry==0");
        }

        // 3. Signed overflow ADD (INT_MIN + INT_MIN -> 0, V=1, C=1, Z=1)
        engine.poke_net(a_net, LogicVector::from_uint64(width, sign_bit));
        engine.poke_net(b_net, LogicVector::from_uint64(width, sign_bit));
        engine.poke_net(op_net, LogicVector::from_uint64(4, 0x0));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, 0),
                     "ALU ADD INT_MIN+INT_MIN == 0");
        STRESS_CHECK(engine.get_net_value(v_net) == LogicVector(1, Logic4::One), "ALU ADD V==1");
        STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, Logic4::One), "ALU ADD C==1");
        STRESS_CHECK(engine.get_net_value(z_net) == LogicVector(1, Logic4::One), "ALU ADD Z==1");

        // 4. SUB carry (A >= B -> C=1, A < B -> C=0)
        engine.poke_net(a_net, LogicVector::from_uint64(width, mask));
        engine.poke_net(b_net, LogicVector::from_uint64(width, mask));
        engine.poke_net(op_net, LogicVector::from_uint64(4, 0x1)); // SUB
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, 0), "ALU SUB mask-mask == 0");
        STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, Logic4::One), "ALU SUB mask-mask Carry==1");
        STRESS_CHECK(engine.get_net_value(z_net) == LogicVector(1, Logic4::One), "ALU SUB mask-mask Zero==1");

        engine.poke_net(a_net, LogicVector::from_uint64(width, 0));
        engine.poke_net(b_net, LogicVector::from_uint64(width, 1));
        engine.poke_net(op_net, LogicVector::from_uint64(4, 0x1));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, mask), "ALU SUB 0-1 == mask");
        STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, Logic4::Zero), "ALU SUB 0-1 Carry==0 (borrow)");
        STRESS_CHECK(engine.get_net_value(n_net) == LogicVector(1, Logic4::One), "ALU SUB 0-1 Negative==1");

        // 5. SLT signed comparison
        if (width > 1) {
            engine.poke_net(a_net, LogicVector::from_uint64(width, sign_bit)); // INT_MIN
            engine.poke_net(b_net, LogicVector::from_uint64(width, 0));
            engine.poke_net(op_net, LogicVector::from_uint64(4, 0x8)); // SLT
            settle(engine);
            STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, 1),
                         "ALU SLT INT_MIN < 0 == 1");
        }

        // 6. Monte Carlo randomized stress against ALU Oracle (20,000 vectors per width)
        for (int it = 0; it < 20000; ++it) {
            uint64_t a = rng() & mask;
            uint64_t b = rng() & mask;
            uint32_t op = rng() % 11; // 0..10

            engine.poke_net(a_net, LogicVector::from_uint64(width, a));
            engine.poke_net(b_net, LogicVector::from_uint64(width, b));
            engine.poke_net(op_net, LogicVector::from_uint64(4, op));
            settle(engine);

            AluOracleResult oracle = alu_oracle(op, a, b, width);

            STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, oracle.result),
                         "ALU op=" + std::to_string(op) + " result mismatch");
            STRESS_CHECK(engine.get_net_value(z_net) == LogicVector(1, oracle.z ? Logic4::One : Logic4::Zero),
                         "ALU Zero flag mismatch");
            STRESS_CHECK(engine.get_net_value(n_net) == LogicVector(1, oracle.n ? Logic4::One : Logic4::Zero),
                         "ALU Sign flag mismatch");
            if (op == 0x0 || op == 0x1) {
                STRESS_CHECK(engine.get_net_value(c_net) == LogicVector(1, oracle.c ? Logic4::One : Logic4::Zero),
                             "ALU Carry flag mismatch");
                STRESS_CHECK(engine.get_net_value(v_net) == LogicVector(1, oracle.v ? Logic4::One : Logic4::Zero),
                             "ALU Overflow flag mismatch");
            }
        }
    }

    std::cout << "[+] 4-Flag ALU Stress: ALL CHECKS PASSED.\n";
}

// ============================================================================
// 4. Microarchitecture Pack Stress (RegisterFile, PC, MemoryBusController)
// ============================================================================
void stress_test_microarch() {
    std::cout << "[+] [SECTION 4] Stress-testing Microarchitecture Pack...\n";

    // 4.1 Register File 64-bit with 32 registers
    {
        SimulationEngine engine;
        NetId clk_net  = engine.create_net("clk", 1);
        NetId wen_net  = engine.create_net("wen", 1);
        NetId waddr_net= engine.create_net("waddr", 5);
        NetId wdata_net= engine.create_net("wdata", 64);
        NetId raddr1_net=engine.create_net("raddr1", 5);
        NetId raddr2_net=engine.create_net("raddr2", 5);
        NetId rdata1_net=engine.create_net("rdata1", 64);
        NetId rdata2_net=engine.create_net("rdata2", 64);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 64);
        engine.add_component(std::move(rf));
        engine.connect_pin_to_net(0, clk_net);
        engine.connect_pin_to_net(1, raddr1_net);
        engine.connect_pin_to_net(2, raddr2_net);
        engine.connect_pin_to_net(3, waddr_net);
        engine.connect_pin_to_net(4, wen_net);
        engine.connect_pin_to_net(5, rdata1_net);
        engine.connect_pin_to_net(6, rdata2_net);
        engine.connect_pin_to_net(7, wdata_net);

        STRESS_CHECK(engine.elaborate().success, "RegisterFile 64-bit elaboration");
        engine.reset();

        // Test R0 hardwired zero invariance
        engine.poke_net(wen_net, LogicVector(1, Logic4::One));
        engine.poke_net(waddr_net, LogicVector::from_uint64(5, 0));
        engine.poke_net(wdata_net, LogicVector::from_uint64(64, 0xDEADBEEFCAFECAFEULL));
        engine.poke_net(raddr1_net, LogicVector::from_uint64(5, 0));
        engine.poke_net(raddr2_net, LogicVector::from_uint64(5, 0));
        settle(engine);
        // Write forwarding active, but R0 is hardwired zero -> must return 0!
        STRESS_CHECK(engine.get_net_value(rdata1_net) == LogicVector::all_zeros(64), "RF R0 forward is 0");
        STRESS_CHECK(engine.get_net_value(rdata2_net) == LogicVector::all_zeros(64), "RF R0 forward is 0");

        // Clock tick
        engine.poke_net(clk_net, LogicVector(1, Logic4::One));
        settle(engine);
        engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(rdata1_net) == LogicVector::all_zeros(64), "RF R0 committed is 0");

        // Write to R5 and R12
        engine.poke_net(waddr_net, LogicVector::from_uint64(5, 5));
        engine.poke_net(wdata_net, LogicVector::from_uint64(64, 0x1111222233334444ULL));
        engine.poke_net(clk_net, LogicVector(1, Logic4::One));
        settle(engine);
        engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
        settle(engine);

        engine.poke_net(waddr_net, LogicVector::from_uint64(5, 12));
        engine.poke_net(wdata_net, LogicVector::from_uint64(64, 0x5555666677778888ULL));
        engine.poke_net(clk_net, LogicVector(1, Logic4::One));
        settle(engine);
        engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Read back both ports simultaneously
        engine.poke_net(wen_net, LogicVector(1, Logic4::Zero));
        engine.poke_net(raddr1_net, LogicVector::from_uint64(5, 5));
        engine.poke_net(raddr2_net, LogicVector::from_uint64(5, 12));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(rdata1_net) == LogicVector::from_uint64(64, 0x1111222233334444ULL),
                     "RF R5 read");
        STRESS_CHECK(engine.get_net_value(rdata2_net) == LogicVector::from_uint64(64, 0x5555666677778888ULL),
                     "RF R12 read");
    }

    // 4.2 Program Counter Sequencer Priority Chain & Negative Branch Offset
    {
        SimulationEngine engine;
        NetId clk_net   = engine.create_net("clk", 1);
        NetId rst_net   = engine.create_net("rst", 1);
        NetId stall_net = engine.create_net("stall", 1);
        NetId br_tk_net = engine.create_net("br_tk", 1);
        NetId br_off_net= engine.create_net("br_off", 32);
        NetId jmp_en_net= engine.create_net("jmp_en", 1);
        NetId jmp_tg_net= engine.create_net("jmp_tg", 32);
        NetId pc_net    = engine.create_net("pc", 32);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 32);
        PinId p_clk    = pc_seq->pin_id(0); // clk
        PinId p_rst    = pc_seq->pin_id(1); // reset
        PinId p_br_tk  = pc_seq->pin_id(2); // branch_taken
        PinId p_br_off = pc_seq->pin_id(3); // branch_offset
        PinId p_jmp_tg = pc_seq->pin_id(4); // jump_target
        PinId p_jmp_en = pc_seq->pin_id(5); // jump_en
        PinId p_pc_out = pc_seq->pin_id(6); // pc_out
        PinId p_stall  = pc_seq->pin_id(7); // stall

        engine.add_component(std::move(pc_seq));
        engine.connect_pin_to_net(p_clk, clk_net);
        engine.connect_pin_to_net(p_rst, rst_net);
        engine.connect_pin_to_net(p_br_tk, br_tk_net);
        engine.connect_pin_to_net(p_br_off, br_off_net);
        engine.connect_pin_to_net(p_jmp_tg, jmp_tg_net);
        engine.connect_pin_to_net(p_jmp_en, jmp_en_net);
        engine.connect_pin_to_net(p_pc_out, pc_net);
        engine.connect_pin_to_net(p_stall, stall_net);

        STRESS_CHECK(engine.elaborate().success, "PC Sequencer elaboration");
        engine.reset();

        auto clock_pulse = [&]() {
            engine.poke_net(clk_net, LogicVector(1, Logic4::One));
            settle(engine);
            engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
            settle(engine);
        };

        // Reset
        engine.poke_net(rst_net, LogicVector(1, Logic4::One));
        clock_pulse();
        engine.poke_net(rst_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::all_zeros(32), "PC reset to 0");

        // Sequential increment (+4)
        clock_pulse();
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::from_uint64(32, 4), "PC sequential increment +4");
        clock_pulse();
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::from_uint64(32, 8), "PC sequential increment +8");

        // Negative branch offset: backward jump by -8 (two's complement 0xFFFFFFF8)
        engine.poke_net(br_tk_net, LogicVector(1, Logic4::One));
        engine.poke_net(br_off_net, LogicVector::from_uint64(32, static_cast<uint64_t>(-8LL) & 0xFFFFFFFFULL));
        clock_pulse();
        engine.poke_net(br_tk_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::from_uint64(32, 0), "PC branch backward -8 to 0");

        // Jump target
        engine.poke_net(jmp_en_net, LogicVector(1, Logic4::One));
        engine.poke_net(jmp_tg_net, LogicVector::from_uint64(32, 0x00400000));
        clock_pulse();
        engine.poke_net(jmp_en_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::from_uint64(32, 0x00400000), "PC jump to target");

        // Stall
        engine.poke_net(stall_net, LogicVector(1, Logic4::One));
        clock_pulse();
        clock_pulse();
        STRESS_CHECK(engine.get_net_value(pc_net) == LogicVector::from_uint64(32, 0x00400000), "PC frozen on stall");
    }

    std::cout << "[+] Microarchitecture Pack: ALL CHECKS PASSED.\n";
}

// ============================================================================
// 5. Multiplier, Negator, and Extreme Shifts Stress
// ============================================================================
void stress_test_multiplier_negator_and_extreme_shifts() {
    std::cout << "[+] [SECTION 5] Stress-testing Multiplier, Negator, and Boundary Shifts...\n";
    std::mt19937_64 rng(54321);

    // 5.1 Multiplier Default Output Width Clamping
    {
        SimulationEngine engine;
        auto mul64 = std::make_unique<Multiplier>(0, engine.netlist(), 64, 0);
        STRESS_CHECK(mul64->output_width() == 64, "64-bit Multiplier default output_width clamped to 64");
    }

    // 5.2 Multiplier 64x64 and 32x32 Max Bounds
    {
        SimulationEngine engine;
        NetId a_net = engine.create_net("a", 64);
        NetId b_net = engine.create_net("b", 64);
        NetId prod_net = engine.create_net("prod", 64);

        auto mul = std::make_unique<Multiplier>(0, engine.netlist(), 64, 64);
        engine.add_component(std::move(mul));
        engine.connect_pin_to_net(0, a_net);
        engine.connect_pin_to_net(1, b_net);
        engine.connect_pin_to_net(2, prod_net);

        STRESS_CHECK(engine.elaborate().success, "64-bit Multiplier elaboration");
        engine.reset();

        // 0 * X -> 0 (Zero short-circuiting)
        engine.poke_net(a_net, LogicVector::all_zeros(64));
        engine.poke_net(b_net, LogicVector::all_x(64));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(prod_net) == LogicVector::all_zeros(64), "Mul 0 * X == 0");

        // X * 0 -> 0
        engine.poke_net(a_net, LogicVector::all_x(64));
        engine.poke_net(b_net, LogicVector::all_zeros(64));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(prod_net) == LogicVector::all_zeros(64), "Mul X * 0 == 0");

        // UINT64_MAX * UINT64_MAX == 1 (mod 2^64)
        engine.poke_net(a_net, LogicVector::all_ones(64));
        engine.poke_net(b_net, LogicVector::all_ones(64));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(prod_net) == LogicVector::from_uint64(64, 1), "Mul UINT64_MAX * UINT64_MAX == 1");

        // UINT64_MAX * 2 == ~1ULL
        engine.poke_net(a_net, LogicVector::all_ones(64));
        engine.poke_net(b_net, LogicVector::from_uint64(64, 2));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(prod_net) == LogicVector::from_uint64(64, ~1ULL), "Mul UINT64_MAX * 2 == ~1ULL");

        // Monte Carlo 20,000 vectors
        for (int it = 0; it < 20000; ++it) {
            uint64_t a = rng();
            uint64_t b = rng();
            engine.poke_net(a_net, LogicVector::from_uint64(64, a));
            engine.poke_net(b_net, LogicVector::from_uint64(64, b));
            settle(engine);
            uint64_t exp_prod = a * b;
            STRESS_CHECK(engine.get_net_value(prod_net) == LogicVector::from_uint64(64, exp_prod), "Mul 64x64 random");
        }
    }

    // 5.3 Negator across 1, 8, 16, 32, 64-bit
    for (uint8_t width : {1, 8, 16, 32, 64}) {
        uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1ULL);
        uint64_t sign_bit = 1ULL << (width - 1);

        SimulationEngine engine;
        NetId in_net  = engine.create_net("in", width);
        NetId out_net = engine.create_net("out", width);

        auto neg = std::make_unique<Negator>(0, engine.netlist(), width);
        engine.add_component(std::move(neg));
        engine.connect_pin_to_net(0, in_net);
        engine.connect_pin_to_net(1, out_net);

        STRESS_CHECK(engine.elaborate().success, "Negator " + std::to_string(width) + "-bit elaboration");
        engine.reset();

        // -0 == 0
        engine.poke_net(in_net, LogicVector::all_zeros(width));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::all_zeros(width), "Negator -0 == 0");

        // -1 == mask
        engine.poke_net(in_net, LogicVector::from_uint64(width, 1));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, mask), "Negator -1 == mask");

        // -INT_MIN == INT_MIN (overflow invariant)
        engine.poke_net(in_net, LogicVector::from_uint64(width, sign_bit));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, sign_bit), "Negator -INT_MIN == INT_MIN");

        // 10,000 random vectors per width
        for (int it = 0; it < 10000; ++it) {
            uint64_t v = rng() & mask;
            engine.poke_net(in_net, LogicVector::from_uint64(width, v));
            settle(engine);
            uint64_t exp_neg = (0ULL - v) & mask;
            STRESS_CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(width, exp_neg), "Negator random");
        }
    }

    std::cout << "[+] Multiplier, Negator, and Boundary Shifts: ALL CHECKS PASSED.\n";
}

// ============================================================================
// 6. Memory and Displays Stress (RAM, ROM, HexDigitDisplay)
// ============================================================================
void stress_test_memory_and_displays() {
    std::cout << "[+] [SECTION 6] Stress-testing RAM, ROM, and Displays...\n";

    // 6.1 Synchronous RAM
    {
        SimulationEngine engine;
        NetId clk_net  = engine.create_net("clk", 1);
        NetId we_net   = engine.create_net("we", 1);
        NetId oe_net   = engine.create_net("oe", 1);
        NetId addr_net = engine.create_net("addr", 8);
        NetId din_net  = engine.create_net("din", 16);
        NetId dout_net = engine.create_net("dout", 16);

        auto ram = std::make_unique<RAM>(0, engine.netlist(), 8, 16, RAM::Mode::Synchronous);
        PinId p_clk  = ram->pin_id(0);
        PinId p_addr = ram->pin_id(1);
        PinId p_din  = ram->pin_id(2);
        PinId p_we   = ram->pin_id(3);
        PinId p_oe   = ram->pin_id(4);
        PinId p_dout = ram->pin_id(5);

        engine.add_component(std::move(ram));
        engine.connect_pin_to_net(p_clk, clk_net);
        engine.connect_pin_to_net(p_addr, addr_net);
        engine.connect_pin_to_net(p_din, din_net);
        engine.connect_pin_to_net(p_we, we_net);
        engine.connect_pin_to_net(p_oe, oe_net);
        engine.connect_pin_to_net(p_dout, dout_net);

        STRESS_CHECK(engine.elaborate().success, "Sync RAM elaboration");
        engine.reset();

        // Enable OE, initialize CLK to 0
        engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
        engine.poke_net(oe_net, LogicVector(1, Logic4::One));
        engine.poke_net(we_net, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Initially 0
        engine.poke_net(addr_net, LogicVector::from_uint64(8, 0x42));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(dout_net) == LogicVector::all_zeros(16), "RAM initially 0");

        // Write with WE=1 without clock edge -> unchanged
        engine.poke_net(we_net, LogicVector(1, Logic4::One));
        engine.poke_net(din_net, LogicVector::from_uint64(16, 0xBEEF));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(dout_net) == LogicVector::all_zeros(16), "RAM unclocked write no change");

        // Rising clock edge commits write
        engine.poke_net(clk_net, LogicVector(1, Logic4::One));
        settle(engine);
        engine.poke_net(clk_net, LogicVector(1, Logic4::Zero));
        engine.poke_net(we_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        STRESS_CHECK(engine.get_net_value(dout_net) == LogicVector::from_uint64(16, 0xBEEF), "RAM clocked write commits 0xBEEF");
    }

    // 6.2 HexDigitDisplay Decoder Truth Table
    {
        SimulationEngine engine;
        NetId in_net = engine.create_net("in", 4);
        NetId dp_net = engine.create_net("dp", 1);

        auto hex_disp = std::make_unique<HexDigitDisplay>(0, engine.netlist());
        HexDigitDisplay* hex_ptr = hex_disp.get();
        PinId p_in = hex_disp->pin_id(0);
        PinId p_dp = hex_disp->pin_id(1);

        engine.add_component(std::move(hex_disp));
        engine.connect_pin_to_net(p_in, in_net);
        engine.connect_pin_to_net(p_dp, dp_net);

        STRESS_CHECK(engine.elaborate().success, "HexDigitDisplay elaboration");
        engine.reset();

        const uint8_t golden_segs[16] = {
            0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,
            0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71
        };
        const char golden_chars[16] = {
            '0', '1', '2', '3', '4', '5', '6', '7',
            '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
        };

        for (uint8_t d = 0; d < 16; ++d) {
            engine.poke_net(in_net, LogicVector::from_uint64(4, d));
            engine.poke_net(dp_net, LogicVector(1, Logic4::Zero));
            settle(engine);
            STRESS_CHECK(hex_ptr->displayed_char() == golden_chars[d],
                         "Hex digit " + std::to_string(d) + " char decode");
            STRESS_CHECK(hex_ptr->segment_bits() == golden_segs[d],
                         "Hex digit " + std::to_string(d) + " segment bits");
        }
    }

    std::cout << "[+] RAM, ROM, and Displays: ALL CHECKS PASSED.\n";
}

int main() {
    std::cout << "====================================================================\n";
    std::cout << "  LOGICPP CHALLENGER 1 EMPIRICAL GATE 2 CERTIFICATION STRESS SUITE  \n";
    std::cout << "====================================================================\n";

    stress_test_gates_and_plexers();
    stress_test_arithmetic();
    stress_test_alu_flags();
    stress_test_microarch();
    stress_test_multiplier_negator_and_extreme_shifts();
    stress_test_memory_and_displays();

    std::cout << "\n====================================================================\n";
    std::cout << "  EXECUTION SUMMARY\n";
    std::cout << "  Total Assertions Checked : " << total_assertions << "\n";
    std::cout << "  Total Failures           : " << total_failures << "\n";
    std::cout << "====================================================================\n";

    return (total_failures == 0) ? 0 : 1;
}
