#include <iostream>
#include <cstdint>
#include <vector>
#include <memory>
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/microarch.hpp"

using namespace logicpp::core;

static void settle(SimulationEngine& engine) {
    uint32_t limit = 1000;
    while (engine.step_delta() && limit-- > 0) {}
}

int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << " (line " << __LINE__ << ")\n"; \
        failures++; \
    } else { \
        std::cout << "PASS: " << msg << "\n"; \
    } \
} while(0)

void test_gates_and_plexers_32_and_64bit() {
    std::cout << "======================================================\n";
    std::cout << "1. Gates & Plexers (up to 32 inputs, 64-bit buses)\n";
    std::cout << "======================================================\n";

    // 1.1 32-input AND gate, 64-bit bus
    {
        SimulationEngine engine;
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < 32; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 64));
        NetId out_net = engine.create_net("out", 64);

        auto and_gate = std::make_unique<AndGate>(0, engine.netlist(), 32, 64, 0);
        std::vector<PinId> p_ins;
        for (size_t i = 0; i < 32; ++i) p_ins.push_back(and_gate->pin_id(i));
        PinId p_out = and_gate->pin_id(32);

        engine.add_component(std::move(and_gate));
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(p_ins[i], in_nets[i]);
        engine.connect_pin_to_net(p_out, out_net);

        CHECK(engine.elaborate().success, "32-input 64-bit AND gate elaboration");
        engine.reset();

        for (size_t i = 0; i < 32; ++i) engine.poke_net(in_nets[i], LogicVector::all_ones(64));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::all_ones(64), "32-input AND all ones");

        engine.poke_net(in_nets[17], LogicVector::from_uint64(64, ~1ULL));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(64, ~1ULL), "32-input AND one 0");
    }

    // 1.2 Inverted bubble mask on 32-input gate
    {
        SimulationEngine engine;
        uint32_t mask = (1U << 0) | (1U << 31);
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < 32; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 1));
        NetId out_net = engine.create_net("out", 1);

        auto and_gate = std::make_unique<AndGate>(0, engine.netlist(), 32, 1, mask);
        std::vector<PinId> p_ins;
        for (size_t i = 0; i < 32; ++i) p_ins.push_back(and_gate->pin_id(i));
        PinId p_out = and_gate->pin_id(32);

        engine.add_component(std::move(and_gate));
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(p_ins[i], in_nets[i]);
        engine.connect_pin_to_net(p_out, out_net);

        CHECK(engine.elaborate().success, "32-input inverted bubble elaboration");
        engine.reset();

        for (size_t i = 0; i < 32; ++i) {
            engine.poke_net(in_nets[i], LogicVector(1, (i == 0 || i == 31) ? Logic4::Zero : Logic4::One));
        }
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector(1, Logic4::One), "32-input inverted bubble result 1");
    }

    // 1.3 TriStateBuffer 64-bit
    {
        SimulationEngine engine;
        NetId in_net = engine.create_net("in", 64);
        NetId oe_net = engine.create_net("oe", 1);
        NetId out_net = engine.create_net("out", 64);

        auto tsb = std::make_unique<TriStateBuffer>(0, engine.netlist(), 64, false);
        PinId p_in = tsb->pin_id(0);
        PinId p_oe = tsb->pin_id(1);
        PinId p_out = tsb->pin_id(2);

        engine.add_component(std::move(tsb));
        engine.connect_pin_to_net(p_in, in_net);
        engine.connect_pin_to_net(p_oe, oe_net);
        engine.connect_pin_to_net(p_out, out_net);

        CHECK(engine.elaborate().success, "TriStateBuffer 64-bit elaboration");
        engine.reset();

        engine.poke_net(in_net, LogicVector::from_uint64(64, 0x123456789ABCDEF0ULL));
        engine.poke_net(oe_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::all_z(64), "TSB disabled -> Z");

        engine.poke_net(oe_net, LogicVector(1, Logic4::One));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::from_uint64(64, 0x123456789ABCDEF0ULL), "TSB enabled -> data");

        engine.poke_net(oe_net, LogicVector(1, Logic4::X));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::all_x(64), "TSB OE=X -> X");
    }

    // 1.4 MUX 32:1 64-bit
    {
        SimulationEngine engine;
        std::vector<NetId> in_nets;
        for (size_t i = 0; i < 32; ++i) in_nets.push_back(engine.create_net("in_" + std::to_string(i), 64));
        NetId sel_net = engine.create_net("sel", 5);
        NetId en_net = engine.create_net("en", 1);
        NetId out_net = engine.create_net("out", 64);

        auto mux = std::make_unique<Multiplexer>(0, engine.netlist(), 32, 64, true);
        std::vector<PinId> p_ins;
        for (size_t i = 0; i < 32; ++i) p_ins.push_back(mux->pin_id(i));
        PinId p_sel = mux->pin_id(32);
        PinId p_en = mux->pin_id(33);
        PinId p_out = mux->pin_id(34);

        engine.add_component(std::move(mux));
        for (size_t i = 0; i < 32; ++i) engine.connect_pin_to_net(p_ins[i], in_nets[i]);
        engine.connect_pin_to_net(p_sel, sel_net);
        engine.connect_pin_to_net(p_en, en_net);
        engine.connect_pin_to_net(p_out, out_net);

        CHECK(engine.elaborate().success, "32:1 MUX elaboration");
        engine.reset();

        for (size_t i = 0; i < 32; ++i) engine.poke_net(in_nets[i], LogicVector::from_uint64(64, 1000ULL + i));
        engine.poke_net(en_net, LogicVector(1, Logic4::One));

        for (uint64_t s = 0; s < 32; ++s) {
            engine.poke_net(sel_net, LogicVector::from_uint64(5, s));
            settle(engine);
            CHECK(engine.get_net_value(out_net).to_uint64().value() == 1000ULL + s, "32:1 MUX select " + std::to_string(s));
        }

        engine.poke_net(en_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        CHECK(engine.get_net_value(out_net) == LogicVector::all_zeros(64), "32:1 MUX disabled");
    }
}

void test_full_adder_and_subtractor() {
    std::cout << "\n======================================================\n";
    std::cout << "2. Full Adder & Subtractor (64-bit Bounds & Carry/Borrow)\n";
    std::cout << "======================================================\n";

    // 2.1 64-bit Adder Carry Out
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 64);
        NetId nb = engine.create_net("b", 64);
        NetId ncin = engine.create_net("cin", 1);
        NetId nsum = engine.create_net("sum", 64);
        NetId ncout = engine.create_net("cout", 1);

        auto adder = std::make_unique<Adder>(0, engine.netlist(), 64);
        engine.connect_pin_to_net(adder->pin_id(0), na);
        engine.connect_pin_to_net(adder->pin_id(1), nb);
        engine.connect_pin_to_net(adder->pin_id(2), ncin);
        engine.connect_pin_to_net(adder->pin_id(3), nsum);
        engine.connect_pin_to_net(adder->pin_id(4), ncout);
        engine.add_component(std::move(adder));

        CHECK(engine.elaborate().success, "64-bit adder elaboration");
        engine.reset();

        // UINT64_MAX + 1 -> sum = 0, cout = 1
        engine.poke_net(na, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
        engine.poke_net(ncin, LogicVector(1, Logic4::Zero));
        settle(engine);
        CHECK(engine.get_net_value(nsum).to_uint64().value() == 0ULL, "64-bit adder UINT64_MAX + 1 sum == 0");
        CHECK(engine.get_net_value(ncout)[0] == Logic4::One, "64-bit adder UINT64_MAX + 1 cout == 1");
    }

    // 2.2 64-bit Subtractor Borrow Out
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 64);
        NetId nb = engine.create_net("b", 64);
        NetId nbin = engine.create_net("bin", 1);
        NetId ndiff = engine.create_net("diff", 64);
        NetId nbout = engine.create_net("bout", 1);

        auto sub = std::make_unique<Subtractor>(0, engine.netlist(), 64);
        engine.connect_pin_to_net(sub->pin_id(0), na);
        engine.connect_pin_to_net(sub->pin_id(1), nb);
        engine.connect_pin_to_net(sub->pin_id(2), nbin);
        engine.connect_pin_to_net(sub->pin_id(3), ndiff);
        engine.connect_pin_to_net(sub->pin_id(4), nbout);
        engine.add_component(std::move(sub));

        CHECK(engine.elaborate().success, "64-bit subtractor elaboration");
        engine.reset();

        // 10 - (~0ULL + 1) -> borrows from stage above! bout must be 1!
        engine.poke_net(na, LogicVector::from_uint64(64, 10ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nbin, LogicVector(1, Logic4::One));
        settle(engine);
        CHECK(engine.get_net_value(nbout)[0] == Logic4::One, "64-bit subtractor 10 - (~0ULL + 1) bout == 1");
    }
}

void test_multiplier() {
    std::cout << "\n======================================================\n";
    std::cout << "3. Multiplier (8x8, 16x16, 32x32, 64x64)\n";
    std::cout << "======================================================\n";

    // 3.1 32x32 -> 64
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 32);
        NetId nb = engine.create_net("b", 32);
        NetId np = engine.create_net("prod", 64);

        auto mul = std::make_unique<Multiplier>(0, engine.netlist(), 32, 64);
        engine.connect_pin_to_net(mul->pin_id(0), na);
        engine.connect_pin_to_net(mul->pin_id(1), nb);
        engine.connect_pin_to_net(mul->pin_id(2), np);
        engine.add_component(std::move(mul));

        CHECK(engine.elaborate().success, "32x32 Multiplier elaboration");
        engine.reset();

        engine.poke_net(na, LogicVector::from_uint64(32, 0xFFFFFFFFULL));
        engine.poke_net(nb, LogicVector::from_uint64(32, 0xFFFFFFFFULL));
        settle(engine);
        CHECK(engine.get_net_value(np).to_uint64().value() == 0xFFFFFFFE00000001ULL, "32x32 max product == 0xFFFFFFFE00000001");
    }

    // 3.2 64-bit default output_width clamp
    {
        SimulationEngine engine;
        auto mul = std::make_unique<Multiplier>(0, engine.netlist(), 64);
        CHECK(mul->output_width() <= 64, "64-bit Multiplier default output width must be <= 64 bits (was " + std::to_string(mul->output_width()) + ")");
    }
}

void test_divider() {
    std::cout << "\n======================================================\n";
    std::cout << "4. Divider (Division by Zero, Remainder Signs, INT64_MIN / -1)\n";
    std::cout << "======================================================\n";

    // 4.1 64-bit Signed Division: INT64_MIN / -1
    {
        SimulationEngine engine;
        NetId nnum = engine.create_net("num", 64);
        NetId nden = engine.create_net("den", 64);
        NetId nquot = engine.create_net("quot", 64);
        NetId nrem = engine.create_net("rem", 64);

        auto div = std::make_unique<Divider>(0, engine.netlist(), 64, true);
        engine.connect_pin_to_net(div->pin_id(0), nnum);
        engine.connect_pin_to_net(div->pin_id(1), nden);
        engine.connect_pin_to_net(div->pin_id(2), nquot);
        engine.connect_pin_to_net(div->pin_id(3), nrem);
        engine.add_component(std::move(div));

        CHECK(engine.elaborate().success, "64-bit signed divider elaboration");
        engine.reset();

        uint64_t int64_min = 0x8000000000000000ULL;
        uint64_t minus_one = ~0ULL;

        engine.poke_net(nnum, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nden, LogicVector::from_uint64(64, minus_one));
        settle(engine);
        CHECK(engine.get_net_value(nquot).to_uint64().value() == int64_min, "INT64_MIN / -1 quot == INT64_MIN");
        CHECK(engine.get_net_value(nrem).to_uint64().value() == 0ULL, "INT64_MIN / -1 rem == 0");

        // 64-bit signed -100 / 10
        engine.poke_net(nnum, LogicVector::from_uint64(64, static_cast<uint64_t>(-100LL)));
        engine.poke_net(nden, LogicVector::from_uint64(64, 10ULL));
        settle(engine);
        CHECK(engine.get_net_value(nquot).to_uint64().value() == static_cast<uint64_t>(-10LL), "-100 / 10 == -10");
        CHECK(engine.get_net_value(nrem).to_uint64().value() == 0ULL, "-100 % 10 == 0");
    }
}

void test_comparator() {
    std::cout << "\n======================================================\n";
    std::cout << "5. Comparator (Signed vs Unsigned Boundaries, MSB)\n";
    std::cout << "======================================================\n";

    // 64-bit Signed Comparator
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 64);
        NetId nb = engine.create_net("b", 64);
        NetId nlt = engine.create_net("lt", 1);
        NetId neq = engine.create_net("eq", 1);
        NetId ngt = engine.create_net("gt", 1);

        auto comp = std::make_unique<Comparator>(0, engine.netlist(), 64, true);
        engine.connect_pin_to_net(comp->pin_id(0), na);
        engine.connect_pin_to_net(comp->pin_id(1), nb);
        engine.connect_pin_to_net(comp->pin_id(2), nlt);
        engine.connect_pin_to_net(comp->pin_id(3), neq);
        engine.connect_pin_to_net(comp->pin_id(4), ngt);
        engine.add_component(std::move(comp));

        CHECK(engine.elaborate().success, "64-bit signed comparator elaboration");
        engine.reset();

        uint64_t int64_min = 0x8000000000000000ULL;
        uint64_t int64_max = 0x7FFFFFFFFFFFFFFFULL;

        engine.poke_net(na, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nb, LogicVector::from_uint64(64, 0ULL));
        settle(engine);
        CHECK(engine.get_net_value(nlt)[0] == Logic4::One, "64-bit signed INT64_MIN < 0 lt == 1");

        engine.poke_net(na, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nb, LogicVector::from_uint64(64, int64_max));
        settle(engine);
        CHECK(engine.get_net_value(nlt)[0] == Logic4::One, "64-bit signed INT64_MIN < INT64_MAX lt == 1");
    }
}

void test_shifter() {
    std::cout << "\n======================================================\n";
    std::cout << "6. Shifter (shamt >= bit_width, SRA Sign Ext, Rotations)\n";
    std::cout << "======================================================\n";

    // 64-bit Shifter
    {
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

        CHECK(engine.elaborate().success, "64-bit shifter elaboration");
        engine.reset();

        // SRA: 0x8000000000000000 >> 4 -> 0xF800000000000000
        engine.poke_net(ndir, LogicVector::from_uint64(3, 2)); // SRA
        engine.poke_net(nin, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nsh, LogicVector::from_uint64(6, 4));
        settle(engine);
        CHECK(engine.get_net_value(nout).to_uint64().value() == 0xF800000000000000ULL, "64-bit SRA negative sign extension");

        // ROL with shamt = 0 (no UB val >> 64)
        engine.poke_net(ndir, LogicVector::from_uint64(3, 3)); // ROL
        engine.poke_net(nin, LogicVector::from_uint64(64, 0x123456789ABCDEF0ULL));
        engine.poke_net(nsh, LogicVector::from_uint64(6, 0));
        settle(engine);
        CHECK(engine.get_net_value(nout).to_uint64().value() == 0x123456789ABCDEF0ULL, "64-bit ROL shamt=0");

        // ROR with shamt = 0 (no UB val << 64)
        engine.poke_net(ndir, LogicVector::from_uint64(3, 4)); // ROR
        engine.poke_net(nsh, LogicVector::from_uint64(6, 0));
        settle(engine);
        CHECK(engine.get_net_value(nout).to_uint64().value() == 0x123456789ABCDEF0ULL, "64-bit ROR shamt=0");
    }
}

void test_alu_64bit() {
    std::cout << "\n======================================================\n";
    std::cout << "7. ALU (64-bit Flags: Carry, SLT, SRA)\n";
    std::cout << "======================================================\n";

    {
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

        CHECK(engine.elaborate().success, "64-bit ALU elaboration");
        engine.reset();

        // 7.1 ADD ~0ULL + 1 -> Carry flag must be 1
        engine.poke_net(nop, LogicVector::from_uint64(4, 0)); // ADD
        engine.poke_net(na, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
        settle(engine);
        CHECK(engine.get_net_value(nc)[0] == Logic4::One, "64-bit ALU ADD ~0ULL + 1 Carry flag == 1");

        // 7.2 SLT INT64_MIN < 0 -> Out must be 1
        engine.poke_net(nop, LogicVector::from_uint64(4, 8)); // SLT
        engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 0ULL));
        settle(engine);
        CHECK(engine.get_net_value(nout).to_uint64().value() == 1ULL, "64-bit ALU SLT INT64_MIN < 0 Out == 1");

        // 7.3 SRA 0x8000000000000000 >> 4 -> Out must be 0xF800000000000000
        engine.poke_net(nop, LogicVector::from_uint64(4, 7)); // SRA
        engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 4ULL));
        settle(engine);
        CHECK(engine.get_net_value(nout).to_uint64().value() == 0xF800000000000000ULL, "64-bit ALU SRA sign extension");
    }
}

int main() {
    test_gates_and_plexers_32_and_64bit();
    test_full_adder_and_subtractor();
    test_multiplier();
    test_divider();
    test_comparator();
    test_shifter();
    test_alu_64bit();

    std::cout << "\n======================================================\n";
    std::cout << "Total Adversarial Failures: " << failures << "\n";
    std::cout << "======================================================\n";
    return failures ? 1 : 0;
}
