#include "test_framework.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/component.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/core/components/microarch.hpp"
#include "logicpp/core/components/register_components.hpp"
#include <vector>
#include <string>
#include <memory>
#include <sstream>

using namespace logicpp::core;

// Helper to settle engine
static void settle(SimulationEngine& engine) {
    uint32_t limit = 1000;
    while (engine.step_delta() && limit-- > 0) {}
}

// ============================================================================
// 1. Wiring Primitives Test Suite
// ============================================================================
void test_wiring_primitives() {
    // 1.1 InputPin and OutputPin
    {
        SimulationEngine engine;
        NetId n1 = engine.create_net("n1", 8);
        NetId n2 = engine.create_net("n2", 8);

        auto in_pin = std::make_unique<InputPin>(0, engine.netlist(), 8, LogicVector::from_uint64(8, 0xAB));
        auto out_pin = std::make_unique<OutputPin>(1, engine.netlist(), 8);

        PinId in_p = in_pin->pin_id(0);
        PinId out_p = out_pin->pin_id(0);

        engine.add_component(std::move(in_pin));
        engine.add_component(std::move(out_pin));

        engine.connect_pin_to_net(in_p, n1);
        engine.connect_pin_to_net(out_p, n2);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();
        settle(engine);

        TEST_ASSERT_EQ(engine.get_net_value(n1).to_uint64().value(), 0xAB);
    }

    // 1.2 TriStatePin
    {
        SimulationEngine engine;
        NetId bus_net = engine.create_net("bus", 8);
        NetId in_net  = engine.create_net("in", 8);
        NetId oe_net  = engine.create_net("oe", 1);
        NetId out_net = engine.create_net("out", 8);

        auto tsp = std::make_unique<TriStatePin>(0, engine.netlist(), 8, true);
        PinId bus_p = tsp->pin_id(0);
        PinId in_p  = tsp->pin_id(1);
        PinId oe_p  = tsp->pin_id(2);
        PinId out_p = tsp->pin_id(3);

        engine.add_component(std::move(tsp));
        engine.connect_pin_to_net(bus_p, bus_net);
        engine.connect_pin_to_net(in_p, in_net);
        engine.connect_pin_to_net(oe_p, oe_net);
        engine.connect_pin_to_net(out_p, out_net);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // When OE = 0, bus should be Z
        engine.poke_net(oe_net, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(bus_net) == LogicVector::all_z(8));

        // When OE = 1, bus driven by in_net
        engine.poke_net(in_net, LogicVector::from_uint64(8, 0x55));
        engine.poke_net(oe_net, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(bus_net).to_uint64().value(), 0x55);
    }

    // 1.3 BusSplitter & BusMerger
    {
        SimulationEngine engine;
        NetId in8 = engine.create_net("in8", 8);
        NetId lo4 = engine.create_net("lo4", 4);
        NetId hi4 = engine.create_net("hi4", 4);
        NetId out8 = engine.create_net("out8", 8);

        auto splitter = std::make_unique<BusSplitter>(0, engine.netlist(), 8, 2);
        PinId s_in = splitter->pin_id(0);
        PinId s_lo = splitter->pin_id(1);
        PinId s_hi = splitter->pin_id(2);

        auto merger = std::make_unique<BusMerger>(1, engine.netlist(), 2, 4, 8);
        PinId m_lo = merger->pin_id(0);
        PinId m_hi = merger->pin_id(1);
        PinId m_out = merger->pin_id(2);

        engine.add_component(std::move(splitter));
        engine.add_component(std::move(merger));

        engine.connect_pin_to_net(s_in, in8);
        engine.connect_pin_to_net(s_lo, lo4);
        engine.connect_pin_to_net(s_hi, hi4);

        engine.connect_pin_to_net(m_lo, lo4);
        engine.connect_pin_to_net(m_hi, hi4);
        engine.connect_pin_to_net(m_out, out8);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(in8, LogicVector::from_uint64(8, 0x9B));
        settle(engine);

        TEST_ASSERT_EQ(engine.get_net_value(lo4).to_uint64().value(), 0x0B);
        TEST_ASSERT_EQ(engine.get_net_value(hi4).to_uint64().value(), 0x09);
        TEST_ASSERT_EQ(engine.get_net_value(out8).to_uint64().value(), 0x9B);
    }

    // 1.4 BitExtender (Zero and Sign Extension)
    {
        SimulationEngine engine;
        NetId in4 = engine.create_net("in4", 4);
        NetId zext8 = engine.create_net("zext8", 8);
        NetId sext8 = engine.create_net("sext8", 8);

        auto zext = std::make_unique<BitExtender>(0, engine.netlist(), 4, 8, "zero");
        auto sext = std::make_unique<BitExtender>(1, engine.netlist(), 4, 8, "sign");

        PinId z_in = zext->pin_id(0);
        PinId z_out = zext->pin_id(1);
        PinId s_in = sext->pin_id(0);
        PinId s_out = sext->pin_id(1);

        engine.add_component(std::move(zext));
        engine.add_component(std::move(sext));

        engine.connect_pin_to_net(z_in, in4);
        engine.connect_pin_to_net(z_out, zext8);
        engine.connect_pin_to_net(s_in, in4);
        engine.connect_pin_to_net(s_out, sext8);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 0xF (-1 in 4-bit) -> zero extends to 0x0F, sign extends to 0xFF
        engine.poke_net(in4, LogicVector::from_uint64(4, 0xF));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(zext8).to_uint64().value(), 0x0F);
        TEST_ASSERT_EQ(engine.get_net_value(sext8).to_uint64().value(), 0xFF);

        // 0x5 (+5 in 4-bit) -> zero extends to 0x05, sign extends to 0x05
        engine.poke_net(in4, LogicVector::from_uint64(4, 0x5));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(zext8).to_uint64().value(), 0x05);
        TEST_ASSERT_EQ(engine.get_net_value(sext8).to_uint64().value(), 0x05);
    }

    // 1.5 Constant, VCC, GND
    {
        SimulationEngine engine;
        NetId n_vcc = engine.create_net("vcc", 1);
        NetId n_gnd = engine.create_net("gnd", 1);
        NetId n_const = engine.create_net("const", 16);

        auto vcc = std::make_unique<VCC>(0, engine.netlist());
        auto gnd = std::make_unique<GND>(1, engine.netlist());
        auto c16 = std::make_unique<Constant>(2, engine.netlist(), 16, 0x1234);

        PinId p_vcc = vcc->pin_id(0);
        PinId p_gnd = gnd->pin_id(0);
        PinId p_const = c16->pin_id(0);

        engine.add_component(std::move(vcc));
        engine.add_component(std::move(gnd));
        engine.add_component(std::move(c16));

        engine.connect_pin_to_net(p_vcc, n_vcc);
        engine.connect_pin_to_net(p_gnd, n_gnd);
        engine.connect_pin_to_net(p_const, n_const);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();
        settle(engine);

        TEST_ASSERT(engine.get_net_value(n_vcc)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(n_gnd)[0] == Logic4::Zero);
        TEST_ASSERT_EQ(engine.get_net_value(n_const).to_uint64().value(), 0x1234);
    }
}

// ============================================================================
// 2. Logic Gates Suite
// ============================================================================
void test_logic_gates_truth_tables() {
    SimulationEngine engine;
    NetId na = engine.create_net("a", 1);
    NetId nb = engine.create_net("b", 1);

    NetId n_and  = engine.create_net("out_and", 1);
    NetId n_nand = engine.create_net("out_nand", 1);
    NetId n_or   = engine.create_net("out_or", 1);
    NetId n_nor  = engine.create_net("out_nor", 1);
    NetId n_xor  = engine.create_net("out_xor", 1);
    NetId n_xnor = engine.create_net("out_xnor", 1);
    NetId n_not  = engine.create_net("out_not", 1);
    NetId n_buf  = engine.create_net("out_buf", 1);

    auto g_and  = std::make_unique<AndGate>(0, engine.netlist(), 2, 1);
    auto g_nand = std::make_unique<NandGate>(1, engine.netlist(), 2, 1);
    auto g_or   = std::make_unique<OrGate>(2, engine.netlist(), 2, 1);
    auto g_nor  = std::make_unique<NorGate>(3, engine.netlist(), 2, 1);
    auto g_xor  = std::make_unique<XorGate>(4, engine.netlist(), 2, 1);
    auto g_xnor = std::make_unique<XnorGate>(5, engine.netlist(), 2, 1);
    auto g_not  = std::make_unique<NotGate>(6, engine.netlist(), 1);
    auto g_buf  = std::make_unique<BufferGate>(7, engine.netlist(), 1);

    PinId p_and_a  = g_and->pin_id(0);  PinId p_and_b  = g_and->pin_id(1);  PinId p_and_o  = g_and->pin_id(2);
    PinId p_nand_a = g_nand->pin_id(0); PinId p_nand_b = g_nand->pin_id(1); PinId p_nand_o = g_nand->pin_id(2);
    PinId p_or_a   = g_or->pin_id(0);   PinId p_or_b   = g_or->pin_id(1);   PinId p_or_o   = g_or->pin_id(2);
    PinId p_nor_a  = g_nor->pin_id(0);  PinId p_nor_b  = g_nor->pin_id(1);  PinId p_nor_o  = g_nor->pin_id(2);
    PinId p_xor_a  = g_xor->pin_id(0);  PinId p_xor_b  = g_xor->pin_id(1);  PinId p_xor_o  = g_xor->pin_id(2);
    PinId p_xnor_a = g_xnor->pin_id(0); PinId p_xnor_b = g_xnor->pin_id(1); PinId p_xnor_o = g_xnor->pin_id(2);
    PinId p_not_i  = g_not->pin_id(0);  PinId p_not_o  = g_not->pin_id(1);
    PinId p_buf_i  = g_buf->pin_id(0);  PinId p_buf_o  = g_buf->pin_id(1);

    engine.add_component(std::move(g_and));
    engine.add_component(std::move(g_nand));
    engine.add_component(std::move(g_or));
    engine.add_component(std::move(g_nor));
    engine.add_component(std::move(g_xor));
    engine.add_component(std::move(g_xnor));
    engine.add_component(std::move(g_not));
    engine.add_component(std::move(g_buf));

    engine.connect_pin_to_net(p_and_a, na);  engine.connect_pin_to_net(p_and_b, nb);  engine.connect_pin_to_net(p_and_o, n_and);
    engine.connect_pin_to_net(p_nand_a, na); engine.connect_pin_to_net(p_nand_b, nb); engine.connect_pin_to_net(p_nand_o, n_nand);
    engine.connect_pin_to_net(p_or_a, na);   engine.connect_pin_to_net(p_or_b, nb);   engine.connect_pin_to_net(p_or_o, n_or);
    engine.connect_pin_to_net(p_nor_a, na);  engine.connect_pin_to_net(p_nor_b, nb);  engine.connect_pin_to_net(p_nor_o, n_nor);
    engine.connect_pin_to_net(p_xor_a, na);  engine.connect_pin_to_net(p_xor_b, nb);  engine.connect_pin_to_net(p_xor_o, n_xor);
    engine.connect_pin_to_net(p_xnor_a, na); engine.connect_pin_to_net(p_xnor_b, nb); engine.connect_pin_to_net(p_xnor_o, n_xnor);
    engine.connect_pin_to_net(p_not_i, na);  engine.connect_pin_to_net(p_not_o, n_not);
    engine.connect_pin_to_net(p_buf_i, na);  engine.connect_pin_to_net(p_buf_o, n_buf);

    TEST_ASSERT(engine.elaborate().success);
    engine.reset();

    struct TruthRow {
        Logic4 a; Logic4 b;
        Logic4 exp_and; Logic4 exp_nand;
        Logic4 exp_or;  Logic4 exp_nor;
        Logic4 exp_xor; Logic4 exp_xnor;
        Logic4 exp_not; Logic4 exp_buf;
    };

    std::vector<TruthRow> table = {
        {Logic4::Zero, Logic4::Zero, Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::One,  Logic4::Zero},
        {Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::Zero},
        {Logic4::One,  Logic4::Zero, Logic4::Zero, Logic4::One,  Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::Zero, Logic4::One},
        {Logic4::One,  Logic4::One,  Logic4::One,  Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::Zero, Logic4::One,  Logic4::Zero, Logic4::One},
    };

    for (const auto& r : table) {
        engine.poke_net(na, LogicVector(1, r.a));
        engine.poke_net(nb, LogicVector(1, r.b));
        settle(engine);

        TEST_ASSERT(engine.get_net_value(n_and)[0]  == r.exp_and);
        TEST_ASSERT(engine.get_net_value(n_nand)[0] == r.exp_nand);
        TEST_ASSERT(engine.get_net_value(n_or)[0]   == r.exp_or);
        TEST_ASSERT(engine.get_net_value(n_nor)[0]  == r.exp_nor);
        TEST_ASSERT(engine.get_net_value(n_xor)[0]  == r.exp_xor);
        TEST_ASSERT(engine.get_net_value(n_xnor)[0] == r.exp_xnor);
        TEST_ASSERT(engine.get_net_value(n_not)[0]  == r.exp_not);
        TEST_ASSERT(engine.get_net_value(n_buf)[0]  == r.exp_buf);
    }
}

void test_logic_gates_32_inputs_and_bubbles() {
    // 32-input OR gate
    {
        SimulationEngine engine;
        std::vector<NetId> inputs;
        for (int i = 0; i < 32; ++i) {
            inputs.push_back(engine.create_net("in_" + std::to_string(i), 1));
        }
        NetId out_net = engine.create_net("out_or32", 1);

        auto or32 = std::make_unique<OrGate>(0, engine.netlist(), 32, 1);
        for (uint32_t i = 0; i < 32; ++i) {
            engine.connect_pin_to_net(or32->pin_id(i), inputs[i]);
        }
        engine.connect_pin_to_net(or32->pin_id(32), out_net);
        engine.add_component(std::move(or32));

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // All zeros -> out = 0
        for (int i = 0; i < 32; ++i) {
            engine.poke_net(inputs[static_cast<size_t>(i)], LogicVector(1, Logic4::Zero));
        }
        settle(engine);
        TEST_ASSERT(engine.get_net_value(out_net)[0] == Logic4::Zero);

        // Bit 31 = 1 -> out = 1
        engine.poke_net(inputs[31], LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(out_net)[0] == Logic4::One);
    }

    // AND gate with inverted input bubble on input 0: f = (~A) & B
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 1);
        NetId nb = engine.create_net("b", 1);
        NetId nout = engine.create_net("out", 1);

        auto and_bubble = std::make_unique<AndGate>(0, engine.netlist(), 2, 1, 0x1);

        PinId pa = and_bubble->pin_id(0);
        PinId pb = and_bubble->pin_id(1);
        PinId po = and_bubble->pin_id(2);

        engine.add_component(std::move(and_bubble));
        engine.connect_pin_to_net(pa, na);
        engine.connect_pin_to_net(pb, nb);
        engine.connect_pin_to_net(po, nout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // A=0, B=1 -> (~0) & 1 = 1
        engine.poke_net(na, LogicVector(1, Logic4::Zero));
        engine.poke_net(nb, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nout)[0] == Logic4::One);

        // A=1, B=1 -> (~1) & 1 = 0
        engine.poke_net(na, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nout)[0] == Logic4::Zero);
    }

    // TriStateBuffer
    {
        SimulationEngine engine;
        NetId ndata = engine.create_net("data", 8);
        NetId nen   = engine.create_net("en", 1);
        NetId nout  = engine.create_net("out", 8);

        auto tsb = std::make_unique<TriStateBuffer>(0, engine.netlist(), 8);
        PinId pd = tsb->pin_id(0);
        PinId pe = tsb->pin_id(1);
        PinId po = tsb->pin_id(2);

        engine.add_component(std::move(tsb));
        engine.connect_pin_to_net(pd, ndata);
        engine.connect_pin_to_net(pe, nen);
        engine.connect_pin_to_net(po, nout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(ndata, LogicVector::from_uint64(8, 0x42));
        engine.poke_net(nen, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0x42);

        engine.poke_net(nen, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nout) == LogicVector::all_z(8));
    }
}

// ============================================================================
// 3. Plexers and Selectors Suite
// ============================================================================
void test_plexers_and_selectors() {
    // 3.1 4-to-1 Multiplexer (input_count=4, data_width=8)
    {
        SimulationEngine engine;
        NetId d0 = engine.create_net("d0", 8);
        NetId d1 = engine.create_net("d1", 8);
        NetId d2 = engine.create_net("d2", 8);
        NetId d3 = engine.create_net("d3", 8);
        NetId sel = engine.create_net("sel", 2);
        NetId out = engine.create_net("out", 8);

        auto mux = std::make_unique<Multiplexer>(0, engine.netlist(), 4, 8, false);
        PinId p0 = mux->pin_id(0);
        PinId p1 = mux->pin_id(1);
        PinId p2 = mux->pin_id(2);
        PinId p3 = mux->pin_id(3);
        PinId ps = mux->pin_id(4);
        PinId po = mux->pin_id(5);

        engine.add_component(std::move(mux));
        engine.connect_pin_to_net(p0, d0);
        engine.connect_pin_to_net(p1, d1);
        engine.connect_pin_to_net(p2, d2);
        engine.connect_pin_to_net(p3, d3);
        engine.connect_pin_to_net(ps, sel);
        engine.connect_pin_to_net(po, out);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(d0, LogicVector::from_uint64(8, 0x10));
        engine.poke_net(d1, LogicVector::from_uint64(8, 0x20));
        engine.poke_net(d2, LogicVector::from_uint64(8, 0x30));
        engine.poke_net(d3, LogicVector::from_uint64(8, 0x40));

        engine.poke_net(sel, LogicVector::from_uint64(2, 0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(out).to_uint64().value(), 0x10);

        engine.poke_net(sel, LogicVector::from_uint64(2, 2));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(out).to_uint64().value(), 0x30);

        engine.poke_net(sel, LogicVector::from_uint64(2, 3));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(out).to_uint64().value(), 0x40);
    }

    // 3.2 1-to-4 Demultiplexer
    {
        SimulationEngine engine;
        NetId din = engine.create_net("din", 8);
        NetId sel = engine.create_net("sel", 2);
        NetId o0 = engine.create_net("o0", 8);
        NetId o1 = engine.create_net("o1", 8);
        NetId o2 = engine.create_net("o2", 8);
        NetId o3 = engine.create_net("o3", 8);

        auto demux = std::make_unique<Demultiplexer>(0, engine.netlist(), 4, 8, false);
        PinId pi = demux->pin_id(0);
        PinId ps = demux->pin_id(1);
        PinId p0 = demux->pin_id(2);
        PinId p1 = demux->pin_id(3);
        PinId p2 = demux->pin_id(4);
        PinId p3 = demux->pin_id(5);

        engine.add_component(std::move(demux));
        engine.connect_pin_to_net(pi, din);
        engine.connect_pin_to_net(ps, sel);
        engine.connect_pin_to_net(p0, o0);
        engine.connect_pin_to_net(p1, o1);
        engine.connect_pin_to_net(p2, o2);
        engine.connect_pin_to_net(p3, o3);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(din, LogicVector::from_uint64(8, 0xEE));
        engine.poke_net(sel, LogicVector::from_uint64(2, 1));
        settle(engine);

        TEST_ASSERT_EQ(engine.get_net_value(o0).to_uint64().value(), 0x00);
        TEST_ASSERT_EQ(engine.get_net_value(o1).to_uint64().value(), 0xEE);
        TEST_ASSERT_EQ(engine.get_net_value(o2).to_uint64().value(), 0x00);
        TEST_ASSERT_EQ(engine.get_net_value(o3).to_uint64().value(), 0x00);
    }

    // 3.3 PriorityEncoder
    {
        SimulationEngine engine;
        NetId in0 = engine.create_net("in0", 1);
        NetId in1 = engine.create_net("in1", 1);
        NetId in2 = engine.create_net("in2", 1);
        NetId in3 = engine.create_net("in3", 1);
        NetId out = engine.create_net("out", 2);
        NetId valid = engine.create_net("valid", 1);

        auto enc = std::make_unique<PriorityEncoder>(0, engine.netlist(), 4, true);
        PinId p0 = enc->pin_id(0);
        PinId p1 = enc->pin_id(1);
        PinId p2 = enc->pin_id(2);
        PinId p3 = enc->pin_id(3);
        PinId po = enc->pin_id(4);
        PinId pv = enc->pin_id(5);

        engine.add_component(std::move(enc));
        engine.connect_pin_to_net(p0, in0);
        engine.connect_pin_to_net(p1, in1);
        engine.connect_pin_to_net(p2, in2);
        engine.connect_pin_to_net(p3, in3);
        engine.connect_pin_to_net(po, out);
        engine.connect_pin_to_net(pv, valid);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // No input active
        engine.poke_net(in0, LogicVector(1, Logic4::Zero));
        engine.poke_net(in1, LogicVector(1, Logic4::Zero));
        engine.poke_net(in2, LogicVector(1, Logic4::Zero));
        engine.poke_net(in3, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(valid)[0] == Logic4::Zero);

        // in1 and in3 active -> highest priority is 3
        engine.poke_net(in1, LogicVector(1, Logic4::One));
        engine.poke_net(in3, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(valid)[0] == Logic4::One);
        TEST_ASSERT_EQ(engine.get_net_value(out).to_uint64().value(), 3);
    }
}

// ============================================================================
// 4. Arithmetic Components Suite
// ============================================================================
void test_arithmetic_suite() {
    // 4.1 Adder (8-bit)
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 8);
        NetId nb = engine.create_net("b", 8);
        NetId ncin = engine.create_net("cin", 1);
        NetId nsum = engine.create_net("sum", 8);
        NetId ncout = engine.create_net("cout", 1);

        auto adder = std::make_unique<Adder>(0, engine.netlist(), 8);
        PinId pa = adder->pin_id(0);
        PinId pb = adder->pin_id(1);
        PinId pcin = adder->pin_id(2);
        PinId psum = adder->pin_id(3);
        PinId pcout = adder->pin_id(4);

        engine.add_component(std::move(adder));
        engine.connect_pin_to_net(pa, na);
        engine.connect_pin_to_net(pb, nb);
        engine.connect_pin_to_net(pcin, ncin);
        engine.connect_pin_to_net(psum, nsum);
        engine.connect_pin_to_net(pcout, ncout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 100 + 55 = 155
        engine.poke_net(na, LogicVector::from_uint64(8, 100));
        engine.poke_net(nb, LogicVector::from_uint64(8, 55));
        engine.poke_net(ncin, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nsum).to_uint64().value(), 155);
        TEST_ASSERT(engine.get_net_value(ncout)[0] == Logic4::Zero);

        // Carry in: 10 + 20 + 1 = 31
        engine.poke_net(na, LogicVector::from_uint64(8, 10));
        engine.poke_net(nb, LogicVector::from_uint64(8, 20));
        engine.poke_net(ncin, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nsum).to_uint64().value(), 31);

        // Carry out: 255 + 1 = 0 (cout=1)
        engine.poke_net(na, LogicVector::from_uint64(8, 255));
        engine.poke_net(nb, LogicVector::from_uint64(8, 1));
        engine.poke_net(ncin, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nsum).to_uint64().value(), 0);
        TEST_ASSERT(engine.get_net_value(ncout)[0] == Logic4::One);
    }

    // 4.2 Subtractor (8-bit)
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 8);
        NetId nb = engine.create_net("b", 8);
        NetId nbin = engine.create_net("bin", 1);
        NetId ndiff = engine.create_net("diff", 8);
        NetId nbout = engine.create_net("bout", 1);

        auto sub = std::make_unique<Subtractor>(0, engine.netlist(), 8);
        PinId pa = sub->pin_id(0);
        PinId pb = sub->pin_id(1);
        PinId pbin = sub->pin_id(2);
        PinId pdiff = sub->pin_id(3);
        PinId pbout = sub->pin_id(4);

        engine.add_component(std::move(sub));
        engine.connect_pin_to_net(pa, na);
        engine.connect_pin_to_net(pb, nb);
        engine.connect_pin_to_net(pbin, nbin);
        engine.connect_pin_to_net(pdiff, ndiff);
        engine.connect_pin_to_net(pbout, nbout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 75 - 25 = 50
        engine.poke_net(na, LogicVector::from_uint64(8, 75));
        engine.poke_net(nb, LogicVector::from_uint64(8, 25));
        engine.poke_net(nbin, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndiff).to_uint64().value(), 50);
        TEST_ASSERT(engine.get_net_value(nbout)[0] == Logic4::Zero);

        // Borrow out: 10 - 20 = 246 (bout = 1)
        engine.poke_net(na, LogicVector::from_uint64(8, 10));
        engine.poke_net(nb, LogicVector::from_uint64(8, 20));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndiff).to_uint64().value(), 246);
        TEST_ASSERT(engine.get_net_value(nbout)[0] == Logic4::One);
    }

    // 4.3 Multiplier (8-bit x 8-bit -> 16-bit)
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 8);
        NetId nb = engine.create_net("b", 8);
        NetId np = engine.create_net("prod", 16);

        auto mul = std::make_unique<Multiplier>(0, engine.netlist(), 8, 16);
        PinId pa = mul->pin_id(0);
        PinId pb = mul->pin_id(1);
        PinId pp = mul->pin_id(2);

        engine.add_component(std::move(mul));
        engine.connect_pin_to_net(pa, na);
        engine.connect_pin_to_net(pb, nb);
        engine.connect_pin_to_net(pp, np);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 25 * 4 = 100
        engine.poke_net(na, LogicVector::from_uint64(8, 25));
        engine.poke_net(nb, LogicVector::from_uint64(8, 4));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(np).to_uint64().value(), 100);

        // 255 * 255 = 65025 (0xFE01)
        engine.poke_net(na, LogicVector::from_uint64(8, 255));
        engine.poke_net(nb, LogicVector::from_uint64(8, 255));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(np).to_uint64().value(), 65025);
    }

    // 4.4 Divider (8-bit)
    {
        SimulationEngine engine;
        NetId nnum = engine.create_net("num", 8);
        NetId nden = engine.create_net("den", 8);
        NetId nquot = engine.create_net("quot", 8);
        NetId nrem = engine.create_net("rem", 8);

        auto div = std::make_unique<Divider>(0, engine.netlist(), 8, false);
        PinId pnum = div->pin_id(0);
        PinId pden = div->pin_id(1);
        PinId pquot = div->pin_id(2);
        PinId prem = div->pin_id(3);

        engine.add_component(std::move(div));
        engine.connect_pin_to_net(pnum, nnum);
        engine.connect_pin_to_net(pden, nden);
        engine.connect_pin_to_net(pquot, nquot);
        engine.connect_pin_to_net(prem, nrem);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 100 / 7 = 14 rem 2
        engine.poke_net(nnum, LogicVector::from_uint64(8, 100));
        engine.poke_net(nden, LogicVector::from_uint64(8, 7));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nquot).to_uint64().value(), 14);
        TEST_ASSERT_EQ(engine.get_net_value(nrem).to_uint64().value(), 2);

        // Divide by 0 -> X
        engine.poke_net(nden, LogicVector::from_uint64(8, 0));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nquot) == LogicVector::all_x(8));
    }

    // 4.5 Shifter (8-bit)
    {
        SimulationEngine engine;
        NetId nin = engine.create_net("in", 8);
        NetId nsh = engine.create_net("shamt", 3);
        NetId ndir = engine.create_net("dir", 1);
        NetId nout = engine.create_net("out", 8);

        auto sh_left = std::make_unique<Shifter>(0, engine.netlist(), 8, Shifter::Mode::SLL);
        PinId pi = sh_left->pin_id(0);
        PinId ps = sh_left->pin_id(1);
        PinId pd = sh_left->pin_id(2);
        PinId po = sh_left->pin_id(3);

        engine.add_component(std::move(sh_left));
        engine.connect_pin_to_net(pi, nin);
        engine.connect_pin_to_net(ps, nsh);
        engine.connect_pin_to_net(pd, ndir);
        engine.connect_pin_to_net(po, nout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 0x07 << 3 = 0x38
        engine.poke_net(nin, LogicVector::from_uint64(8, 0x07));
        engine.poke_net(nsh, LogicVector::from_uint64(3, 3));
        engine.poke_net(ndir, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0x38);
    }
}

// ============================================================================
// 5. Sequential and Memory Suite
// ============================================================================
void test_sequential_and_memory_suite() {
    // 5.1 DFlipFlop
    {
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId nd   = engine.create_net("d", 1);
        NetId nen  = engine.create_net("en", 1);
        NetId nq   = engine.create_net("q", 1);
        NetId nqn  = engine.create_net("qn", 1);
        NetId nrst = engine.create_net("rst", 1);
        NetId nset = engine.create_net("set", 1);

        auto dff = std::make_unique<DFlipFlop>(0, engine.netlist(), true);
        PinId pclk = dff->pin_id(0);
        PinId pd   = dff->pin_id(1);
        PinId pen  = dff->pin_id(2);
        PinId pq   = dff->pin_id(3);
        PinId pqn  = dff->pin_id(4);
        PinId prst = dff->pin_id(5);
        PinId pset = dff->pin_id(6);

        engine.add_component(std::move(dff));
        engine.connect_pin_to_net(pclk, nclk);
        engine.connect_pin_to_net(pd, nd);
        engine.connect_pin_to_net(pen, nen);
        engine.connect_pin_to_net(pq, nq);
        engine.connect_pin_to_net(pqn, nqn);
        engine.connect_pin_to_net(prst, nrst);
        engine.connect_pin_to_net(pset, nset);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // Enable = 1, rst = 0, set = 0
        engine.poke_net(nen, LogicVector(1, Logic4::One));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nset, LogicVector(1, Logic4::Zero));

        // Initially 0
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nd, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nq)[0] == Logic4::Zero);
        TEST_ASSERT(engine.get_net_value(nqn)[0] == Logic4::One);

        // Rising clock edge captures D=1
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nq)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(nqn)[0] == Logic4::Zero);
    }

    // 5.2 8-bit Register
    {
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId nd   = engine.create_net("d", 8);
        NetId nq   = engine.create_net("q", 8);
        NetId nen  = engine.create_net("en", 1);
        NetId nclr = engine.create_net("clr", 1);

        auto reg = std::make_unique<Register>(0, engine.netlist(), 8);
        PinId pclk = reg->pin_id(0);
        PinId pd   = reg->pin_id(1);
        PinId pq   = reg->pin_id(2);
        PinId pen  = reg->pin_id(3);
        PinId pclr = reg->pin_id(4);

        engine.add_component(std::move(reg));
        engine.connect_pin_to_net(pclk, nclk);
        engine.connect_pin_to_net(pd, nd);
        engine.connect_pin_to_net(pq, nq);
        engine.connect_pin_to_net(pen, nen);
        engine.connect_pin_to_net(pclr, nclr);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nd, LogicVector::from_uint64(8, 0xA5));
        engine.poke_net(nen, LogicVector(1, Logic4::Zero)); // en disabled
        engine.poke_net(nclr, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Clock pulse with en=0 -> Q should stay 0
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nq).to_uint64().value(), 0);

        // Clock low, en=1
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nen, LogicVector(1, Logic4::One));
        settle(engine);

        // Clock high -> Q loaded with 0xA5
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nq).to_uint64().value(), 0xA5);

        // Clear active
        engine.poke_net(nclr, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nq).to_uint64().value(), 0);
    }

    // 5.3 BinaryCounter (8-bit)
    {
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId nd   = engine.create_net("d", 8);
        NetId nq   = engine.create_net("q", 8);
        NetId nen  = engine.create_net("en", 1);
        NetId nload= engine.create_net("load", 1);
        NetId nup  = engine.create_net("up", 1);
        NetId nclr = engine.create_net("clr", 1);
        NetId novf = engine.create_net("ovf", 1);

        auto cnt = std::make_unique<BinaryCounter>(0, engine.netlist(), 8);
        PinId pclk  = cnt->pin_id(0);
        PinId prst  = cnt->pin_id(1);
        PinId pen   = cnt->pin_id(2);
        PinId pq    = cnt->pin_id(3);
        PinId prco  = cnt->pin_id(4);
        PinId pup   = cnt->pin_id(5);
        PinId pload = cnt->pin_id(6);
        PinId pd    = cnt->pin_id(7);

        engine.add_component(std::move(cnt));
        engine.connect_pin_to_net(pclk, nclk);
        engine.connect_pin_to_net(prst, nclr);
        engine.connect_pin_to_net(pen, nen);
        engine.connect_pin_to_net(pq, nq);
        engine.connect_pin_to_net(prco, novf);
        engine.connect_pin_to_net(pup, nup);
        engine.connect_pin_to_net(pload, nload);
        engine.connect_pin_to_net(pd, nd);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nen, LogicVector(1, Logic4::One));
        engine.poke_net(nup, LogicVector(1, Logic4::One));
        engine.poke_net(nload, LogicVector(1, Logic4::Zero));
        engine.poke_net(nclr, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Count up 3 times
        for (int i = 1; i <= 3; ++i) {
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
            TEST_ASSERT_EQ(engine.get_net_value(nq).to_uint64().value(), static_cast<uint64_t>(i));
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
        }
    }

    // 5.4 RAM & ROM
    {
        // Asynchronous RAM write & read
        SimulationEngine engine;
        NetId naddr = engine.create_net("addr", 8);
        NetId ndin  = engine.create_net("din", 8);
        NetId nwe   = engine.create_net("we", 1);
        NetId noe   = engine.create_net("oe", 1);
        NetId ndout = engine.create_net("dout", 8);

        auto ram = std::make_unique<RAM>(0, engine.netlist(), 8, 8, RAM::Mode::Asynchronous);
        PinId pa   = ram->pin_id(0);
        PinId pdi  = ram->pin_id(1);
        PinId pwe  = ram->pin_id(2);
        PinId poe  = ram->pin_id(3);
        PinId pdo  = ram->pin_id(4);

        engine.add_component(std::move(ram));
        engine.connect_pin_to_net(pa, naddr);
        engine.connect_pin_to_net(pdi, ndin);
        engine.connect_pin_to_net(pwe, nwe);
        engine.connect_pin_to_net(poe, noe);
        engine.connect_pin_to_net(pdo, ndout);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // Write 0x77 to address 0x10
        engine.poke_net(naddr, LogicVector::from_uint64(8, 0x10));
        engine.poke_net(ndin, LogicVector::from_uint64(8, 0x77));
        engine.poke_net(nwe, LogicVector(1, Logic4::One));
        engine.poke_net(noe, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Deassert WE, assert OE to read
        engine.poke_net(nwe, LogicVector(1, Logic4::Zero));
        engine.poke_net(noe, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndout).to_uint64().value(), 0x77);

        // Deassert OE -> output should be Z
        engine.poke_net(noe, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(ndout) == LogicVector::all_z(8));
    }

    // ROM inline loading
    {
        SimulationEngine engine;
        NetId naddr = engine.create_net("addr", 8);
        NetId ndout = engine.create_net("dout", 8);
        NetId ncs   = engine.create_net("cs", 1);

        auto rom = std::make_unique<ROM>(0, engine.netlist(), 8, 8);
        rom->load_inline_hex({"10", "20", "30", "40", "FE"});
        PinId pa = rom->pin_id(0);
        PinId pd = rom->pin_id(1);
        PinId pc = rom->pin_id(2);

        engine.add_component(std::move(rom));
        engine.connect_pin_to_net(pa, naddr);
        engine.connect_pin_to_net(pd, ndout);
        engine.connect_pin_to_net(pc, ncs);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(ncs, LogicVector(1, Logic4::One));
        engine.poke_net(naddr, LogicVector::from_uint64(8, 0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndout).to_uint64().value(), 0x10);

        engine.poke_net(naddr, LogicVector::from_uint64(8, 4));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndout).to_uint64().value(), 0xFE);
    }
}

// ============================================================================
// 6. I/O and Displays Suite
// ============================================================================
void test_io_and_displays_suite() {
    SimulationEngine engine;
    NetId btn_net = engine.create_net("btn", 1);
    NetId dip_net = engine.create_net("dip", 4);
    NetId led_net = engine.create_net("led", 1);

    auto btn = std::make_unique<PushButton>(0, engine.netlist());
    auto dip = std::make_unique<DipSwitch>(1, engine.netlist(), 4);
    auto led = std::make_unique<Led>(2, engine.netlist());

    PinId pb = btn->pin_id(0);
    PinId pd = dip->pin_id(0);
    PinId pl = led->pin_id(0);

    engine.add_component(std::move(btn));
    engine.add_component(std::move(dip));
    engine.add_component(std::move(led));

    engine.connect_pin_to_net(pb, btn_net);
    engine.connect_pin_to_net(pd, dip_net);
    engine.connect_pin_to_net(pl, led_net);

    TEST_ASSERT(engine.elaborate().success);
    engine.reset();
    settle(engine);

    // PushButton default is 0
    TEST_ASSERT(engine.get_net_value(btn_net)[0] == Logic4::Zero);

    // DIP switch default is 0
    TEST_ASSERT_EQ(engine.get_net_value(dip_net).to_uint64().value(), 0);

    // HexDigitDisplay decoder check
    {
        HexDigitDisplay hex_disp(10, engine.netlist());
        // Default displayed char is '0' and 7-segment bitmask 0x3F
        TEST_ASSERT_EQ(hex_disp.displayed_char(), '0');
        TEST_ASSERT_EQ(hex_disp.segment_bits(), 0x3F);
    }

    // TtyTerminal buffer check via direct evaluation
    {
        TtyTerminal tty(20, engine.netlist());
        TEST_ASSERT_EQ(tty.buffer_text(), "");
        tty.clear_buffer();
        TEST_ASSERT_EQ(tty.buffer_text(), "");
    }
}

// ============================================================================
// 7. Advanced Microarchitecture Pack Suite
// ============================================================================
void test_microarch_pack_suite() {
    // 7.1 RegisterFile (32x32-bit)
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nraddr1= engine.create_net("raddr1", 5);
        NetId nraddr2= engine.create_net("raddr2", 5);
        NetId nwaddr = engine.create_net("waddr", 5);
        NetId nwen   = engine.create_net("wen", 1);
        NetId nrdata1= engine.create_net("rdata1", 32);
        NetId nrdata2= engine.create_net("rdata2", 32);
        NetId nwdata = engine.create_net("wdata", 32);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
        PinId pclk   = rf->pin_id(0);
        PinId pr1    = rf->pin_id(1);
        PinId pr2    = rf->pin_id(2);
        PinId pw     = rf->pin_id(3);
        PinId pwen   = rf->pin_id(4);
        PinId prd1   = rf->pin_id(5);
        PinId prd2   = rf->pin_id(6);
        PinId pwd    = rf->pin_id(7);

        engine.add_component(std::move(rf));
        engine.connect_pin_to_net(pclk, nclk);
        engine.connect_pin_to_net(pr1, nraddr1);
        engine.connect_pin_to_net(pr2, nraddr2);
        engine.connect_pin_to_net(pw, nwaddr);
        engine.connect_pin_to_net(pwen, nwen);
        engine.connect_pin_to_net(prd1, nrdata1);
        engine.connect_pin_to_net(prd2, nrdata2);
        engine.connect_pin_to_net(pwd, nwdata);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 1. R0 is hardwired to zero
        engine.poke_net(nraddr1, LogicVector::from_uint64(5, 0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nrdata1).to_uint64().value(), 0);

        // 2. Write 0xDEADBEEF to R5 on rising clock edge
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nwaddr, LogicVector::from_uint64(5, 5));
        engine.poke_net(nwdata, LogicVector::from_uint64(32, 0xDEADBEEF));
        engine.poke_net(nwen, LogicVector(1, Logic4::One));
        settle(engine);

        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);

        // 3. Read R5 back on raddr1, R0 on raddr2
        engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nraddr1, LogicVector::from_uint64(5, 5));
        engine.poke_net(nraddr2, LogicVector::from_uint64(5, 0));
        settle(engine);

        TEST_ASSERT_EQ(engine.get_net_value(nrdata1).to_uint64().value(), 0xDEADBEEF);
        TEST_ASSERT_EQ(engine.get_net_value(nrdata2).to_uint64().value(), 0);
    }

    // 7.2 4-Flag ALU
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 32);
        NetId nb = engine.create_net("b", 32);
        NetId nop = engine.create_net("op", 4);
        NetId nout = engine.create_net("out", 32);
        NetId nz = engine.create_net("z", 1);
        NetId nn = engine.create_net("n", 1);
        NetId nc = engine.create_net("c", 1);
        NetId nv = engine.create_net("v", 1);

        auto alu = std::make_unique<Alu>(0, engine.netlist(), 32);
        PinId pa = alu->pin_id(0);
        PinId pb = alu->pin_id(1);
        PinId pop = alu->pin_id(2);
        PinId po = alu->pin_id(3);
        PinId pz = alu->pin_id(4);
        PinId pn = alu->pin_id(5);
        PinId pc = alu->pin_id(6);
        PinId pv = alu->pin_id(7);

        engine.add_component(std::move(alu));
        engine.connect_pin_to_net(pa, na);
        engine.connect_pin_to_net(pb, nb);
        engine.connect_pin_to_net(pop, nop);
        engine.connect_pin_to_net(po, nout);
        engine.connect_pin_to_net(pz, nz);
        engine.connect_pin_to_net(pn, nn);
        engine.connect_pin_to_net(pc, nc);
        engine.connect_pin_to_net(pv, nv);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // OP 0 = ADD: 0xFFFFFFFF + 1 = 0 (z=1, c=1, v=0)
        engine.poke_net(na, LogicVector::from_uint64(32, 0xFFFFFFFF));
        engine.poke_net(nb, LogicVector::from_uint64(32, 1));
        engine.poke_net(nop, LogicVector::from_uint64(4, 0x0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0);
        TEST_ASSERT(engine.get_net_value(nz)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(nc)[0] == Logic4::One);

        // OP 1 = SUB: 10 - 20 = -10 (0xFFFFFFF6), negative=1, c=0
        engine.poke_net(na, LogicVector::from_uint64(32, 10));
        engine.poke_net(nb, LogicVector::from_uint64(32, 20));
        engine.poke_net(nop, LogicVector::from_uint64(4, 0x1));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0xFFFFFFF6);
        TEST_ASSERT(engine.get_net_value(nn)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(nc)[0] == Logic4::Zero);

        // OP 4 = XOR: 0xAAAA5555 ^ 0x5555AAAA = 0xFFFFFFFF
        engine.poke_net(na, LogicVector::from_uint64(32, 0xAAAA5555));
        engine.poke_net(nb, LogicVector::from_uint64(32, 0x5555AAAA));
        engine.poke_net(nop, LogicVector::from_uint64(4, 0x4));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0xFFFFFFFF);
    }

    // 7.3 ProgramCounterSequencer
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nrst   = engine.create_net("rst", 1);
        NetId nbtaken= engine.create_net("btaken", 1);
        NetId nboff  = engine.create_net("boff", 32);
        NetId njtgt  = engine.create_net("jtgt", 32);
        NetId njen   = engine.create_net("jen", 1);
        NetId npcout = engine.create_net("pcout", 32);
        NetId nstall = engine.create_net("stall", 1);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 32);
        PinId pclk   = pc_seq->pin_id(0);
        PinId prst   = pc_seq->pin_id(1);
        PinId pbt    = pc_seq->pin_id(2);
        PinId pbo    = pc_seq->pin_id(3);
        PinId pjt    = pc_seq->pin_id(4);
        PinId pje    = pc_seq->pin_id(5);
        PinId ppo    = pc_seq->pin_id(6);
        PinId pst    = pc_seq->pin_id(7);

        engine.add_component(std::move(pc_seq));
        engine.connect_pin_to_net(pclk, nclk);
        engine.connect_pin_to_net(prst, nrst);
        engine.connect_pin_to_net(pbt, nbtaken);
        engine.connect_pin_to_net(pbo, nboff);
        engine.connect_pin_to_net(pjt, njtgt);
        engine.connect_pin_to_net(pje, njen);
        engine.connect_pin_to_net(ppo, npcout);
        engine.connect_pin_to_net(pst, nstall);

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nbtaken, LogicVector(1, Logic4::Zero));
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0));
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Initially PC is 0
        TEST_ASSERT_EQ(engine.get_net_value(npcout).to_uint64().value(), 0);

        // Step 1: Clock rising edge -> PC increments by 4
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(npcout).to_uint64().value(), 4);

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Step 2: Jump target 0x1000
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0x1000));
        engine.poke_net(njen, LogicVector(1, Logic4::One));
        settle(engine);

        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x1000);
    }
}

// ============================================================================
// 8. Component Registry Suite
// ============================================================================
void test_component_registry() {
    auto& reg = ComponentRegistry::instance();
    register_all_components(reg);

    // Verify all core M2 components are registered
    std::vector<std::string> expected_types = {
        "InputPin", "OutputPin", "TriStatePin", "BusSplitter", "BusMerger",
        "BitExtender", "Constant", "VCC", "GND", "PullResistor",
        "AndGate", "NandGate", "OrGate", "NorGate", "XorGate", "XnorGate", "NotGate", "BufferGate", "TriStateBuffer",
        "Multiplexer", "Demultiplexer", "BinaryDecoder", "PriorityEncoder", "BitSelector",
        "Adder", "Subtractor", "Multiplier", "Divider", "Negator", "Comparator", "Shifter",
        "DFlipFlop", "TFlipFlop", "JKFlipFlop", "SRFlipFlop", "Register", "ShiftRegister", "BinaryCounter",
        "RAM", "ROM",
        "PushButton", "ToggleSwitch", "DipSwitch", "Led", "SevenSegmentDisplay", "HexDigitDisplay", "DotMatrixDisplay", "TtyTerminal",
        "RegisterFile", "ALU", "MemoryBusController", "ProgramCounterSequencer"
    };

    for (const auto& type : expected_types) {
        TEST_ASSERT_MSG(reg.is_registered(type), ("Type not registered: " + type).c_str());
    }

    // Test configured creation
    Netlist netlist;
    PropertyMap props;
    props["width"] = static_cast<uint64_t>(16);
    auto comp = reg.create("Adder", 100, netlist, props);
    TEST_ASSERT(comp != nullptr);
    TEST_ASSERT_EQ(comp->type_name(), "Adder");
    TEST_ASSERT_EQ(comp->port(0).bit_width, 16);
}

// ============================================================================
// 9. Adversarial 64-Bit Boundary & UB Regression Suite
// ============================================================================
void test_adversarial_64bit_boundary_suite() {
    // 9.1 64-bit Adder Carry Out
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // UINT64_MAX + 1 -> sum = 0, cout = 1
        engine.poke_net(na, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
        engine.poke_net(ncin, LogicVector(1, Logic4::Zero));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nsum).to_uint64().value(), 0ULL);
        TEST_ASSERT(engine.get_net_value(ncout)[0] == Logic4::One);
    }

    // 9.2 64-bit Subtractor Borrow Out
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 10 - (~0ULL + 1) -> bout must be 1
        engine.poke_net(na, LogicVector::from_uint64(64, 10ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nbin, LogicVector(1, Logic4::One));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(ndiff).to_uint64().value(), 10ULL);
        TEST_ASSERT(engine.get_net_value(nbout)[0] == Logic4::One);
    }

    // 9.3 Multiplier (32x32 -> 64, and 64-bit default output width clamp)
    {
        SimulationEngine engine;
        NetId na = engine.create_net("a", 32);
        NetId nb = engine.create_net("b", 32);
        NetId np = engine.create_net("prod", 64);

        auto mul32 = std::make_unique<Multiplier>(0, engine.netlist(), 32, 64);
        engine.connect_pin_to_net(mul32->pin_id(0), na);
        engine.connect_pin_to_net(mul32->pin_id(1), nb);
        engine.connect_pin_to_net(mul32->pin_id(2), np);
        engine.add_component(std::move(mul32));

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        engine.poke_net(na, LogicVector::from_uint64(32, 0xFFFFFFFFULL));
        engine.poke_net(nb, LogicVector::from_uint64(32, 0xFFFFFFFFULL));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(np).to_uint64().value(), 0xFFFFFFFE00000001ULL);

        auto mul64 = std::make_unique<Multiplier>(1, engine.netlist(), 64);
        TEST_ASSERT(mul64->output_width() <= 64);
        TEST_ASSERT_EQ(mul64->output_width(), 64);
    }

    // 9.4 64-bit Signed Divider: INT64_MIN / -1 and -100 / 10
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        uint64_t int64_min = 0x8000000000000000ULL;
        uint64_t minus_one = ~0ULL;

        engine.poke_net(nnum, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nden, LogicVector::from_uint64(64, minus_one));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nquot).to_uint64().value(), int64_min);
        TEST_ASSERT_EQ(engine.get_net_value(nrem).to_uint64().value(), 0ULL);

        // -100 / 10
        engine.poke_net(nnum, LogicVector::from_uint64(64, static_cast<uint64_t>(-100LL)));
        engine.poke_net(nden, LogicVector::from_uint64(64, 10ULL));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nquot).to_uint64().value(), static_cast<uint64_t>(-10LL));
        TEST_ASSERT_EQ(engine.get_net_value(nrem).to_uint64().value(), 0ULL);
    }

    // 9.5 64-bit Signed Comparator: INT64_MIN < 0 and INT64_MIN < INT64_MAX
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        uint64_t int64_min = 0x8000000000000000ULL;
        uint64_t int64_max = 0x7FFFFFFFFFFFFFFFULL;

        engine.poke_net(na, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nb, LogicVector::from_uint64(64, 0ULL));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nlt)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(neq)[0] == Logic4::Zero);
        TEST_ASSERT(engine.get_net_value(ngt)[0] == Logic4::Zero);

        engine.poke_net(na, LogicVector::from_uint64(64, int64_min));
        engine.poke_net(nb, LogicVector::from_uint64(64, int64_max));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nlt)[0] == Logic4::One);
        TEST_ASSERT(engine.get_net_value(neq)[0] == Logic4::Zero);
        TEST_ASSERT(engine.get_net_value(ngt)[0] == Logic4::Zero);
    }

    // 9.6 64-bit Shifter (SRA sign extension, ROL/ROR shamt=0 UB guards)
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // SRA: 0x8000000000000000 >> 4 -> 0xF800000000000000
        engine.poke_net(ndir, LogicVector::from_uint64(3, 2)); // SRA
        engine.poke_net(nin, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nsh, LogicVector::from_uint64(6, 4));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0xF800000000000000ULL);

        // ROL with shamt = 0 (checks no val >> 64 UB)
        engine.poke_net(ndir, LogicVector::from_uint64(3, 3)); // ROL
        engine.poke_net(nin, LogicVector::from_uint64(64, 0x123456789ABCDEF0ULL));
        engine.poke_net(nsh, LogicVector::from_uint64(6, 0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0x123456789ABCDEF0ULL);

        // ROR with shamt = 0 (checks no val << 64 UB)
        engine.poke_net(ndir, LogicVector::from_uint64(3, 4)); // ROR
        engine.poke_net(nsh, LogicVector::from_uint64(6, 0));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0x123456789ABCDEF0ULL);
    }

    // 9.7 64-bit ALU Flags (ADD Carry, SLT signed comparison, SRA sign extension)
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

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // 1. ADD ~0ULL + 1 -> Carry flag must be 1
        engine.poke_net(nop, LogicVector::from_uint64(4, 0)); // ADD
        engine.poke_net(na, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 1ULL));
        settle(engine);
        TEST_ASSERT(engine.get_net_value(nc)[0] == Logic4::One);

        // 2. SLT INT64_MIN < 0 -> Out must be 1
        engine.poke_net(nop, LogicVector::from_uint64(4, 8)); // SLT
        engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 0ULL));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 1ULL);

        // 3. SRA 0x8000000000000000 >> 4 -> Out must be 0xF800000000000000
        engine.poke_net(nop, LogicVector::from_uint64(4, 7)); // SRA
        engine.poke_net(na, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(nb, LogicVector::from_uint64(64, 4ULL));
        settle(engine);
        TEST_ASSERT_EQ(engine.get_net_value(nout).to_uint64().value(), 0xF800000000000000ULL);
    }

    // 9.8 64-bit Probe Signed Decimal Formatting
    {
        SimulationEngine engine;
        NetId n64 = engine.create_net("n64", 64);
        NetId n8  = engine.create_net("n8", 8);

        auto probe_s64 = std::make_unique<Probe>(0, engine.netlist(), 64, "signed_dec");
        auto probe_s8  = std::make_unique<Probe>(1, engine.netlist(), 8, "signed_dec");

        Probe* p_s64 = probe_s64.get();
        Probe* p_s8  = probe_s8.get();

        engine.connect_pin_to_net(probe_s64->pin_id(0), n64);
        engine.connect_pin_to_net(probe_s8->pin_id(0), n8);

        engine.add_component(std::move(probe_s64));
        engine.add_component(std::move(probe_s8));

        TEST_ASSERT(engine.elaborate().success);
        engine.reset();

        // INT64_MIN
        engine.poke_net(n64, LogicVector::from_uint64(64, 0x8000000000000000ULL));
        engine.poke_net(n8, LogicVector::from_uint64(8, 0xFF));
        settle(engine);
        TEST_ASSERT_EQ(p_s64->formatted_value(), "-9223372036854775808");
        TEST_ASSERT_EQ(p_s8->formatted_value(), "-1");

        // -1
        engine.poke_net(n64, LogicVector::from_uint64(64, ~0ULL));
        engine.poke_net(n8, LogicVector::from_uint64(8, 0x7F));
        settle(engine);
        TEST_ASSERT_EQ(p_s64->formatted_value(), "-1");
        TEST_ASSERT_EQ(p_s8->formatted_value(), "127");
    }
}

// ============================================================================
// Runner
// ============================================================================
void run_components_suite() {
    RUN_TEST(test_wiring_primitives);
    RUN_TEST(test_logic_gates_truth_tables);
    RUN_TEST(test_logic_gates_32_inputs_and_bubbles);
    RUN_TEST(test_plexers_and_selectors);
    RUN_TEST(test_arithmetic_suite);
    RUN_TEST(test_sequential_and_memory_suite);
    RUN_TEST(test_io_and_displays_suite);
    RUN_TEST(test_microarch_pack_suite);
    RUN_TEST(test_component_registry);
    RUN_TEST(test_adversarial_64bit_boundary_suite);
}
