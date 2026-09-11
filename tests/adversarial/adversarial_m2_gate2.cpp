#include <iostream>
#include <vector>
#include <string>
#include <cstdint>
#include <cassert>
#include <sstream>
#include <fstream>
#include <memory>
#include <iomanip>

#include "logicpp/core/engine.hpp"
#include "logicpp/core/component.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/core/components/microarch.hpp"

using namespace logicpp::core;

static int g_tests_run = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define ADV_CHECK(cond, msg) do { \
    g_tests_run++; \
    if (cond) { \
        g_tests_passed++; \
    } else { \
        g_tests_failed++; \
        std::cerr << "[-] FAILURE [" << __FILE__ << ":" << __LINE__ << "]: " << msg << std::endl; \
    } \
} while(0)

#define ADV_CHECK_EQ(a, b, msg) do { \
    g_tests_run++; \
    auto _a = (a); \
    auto _b = (b); \
    if (_a == _b) { \
        g_tests_passed++; \
    } else { \
        g_tests_failed++; \
        std::cerr << "[-] FAILURE [" << __FILE__ << ":" << __LINE__ << "]: " << msg \
                  << " (Expected 0x" << std::hex << (uint64_t)_b \
                  << ", Got 0x" << (uint64_t)_a << std::dec << ")" << std::endl; \
    } \
} while(0)

static void settle(SimulationEngine& engine) {
    uint32_t limit = 1000;
    while (engine.step_delta() && limit-- > 0) {}
}

// ============================================================================
// 1. REGISTER FILE STRESS TESTS
// ============================================================================
void stress_test_register_file() {
    std::cout << "[+] [SUITE 1] Stress-Testing Register File..." << std::endl;

    // 1.1 Write forwarding (enabled vs disabled)
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nr1    = engine.create_net("raddr1", 5);
        NetId nr2    = engine.create_net("raddr2", 5);
        NetId nw     = engine.create_net("waddr", 5);
        NetId nwen   = engine.create_net("wen", 1);
        NetId nrd1   = engine.create_net("rdata1", 32);
        NetId nrd2   = engine.create_net("rdata2", 32);
        NetId nwd    = engine.create_net("wdata", 32);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
            engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(rf));
        ADV_CHECK(engine.elaborate().success, "RF 32x32 elaboration");
        engine.reset();

        // Write forwarding enabled: target R12
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nw, LogicVector::from_uint64(5, 12));
        engine.poke_net(nwd, LogicVector::from_uint64(32, 0xCAFEBABE));
        engine.poke_net(nwen, LogicVector(1, Logic4::One));
        engine.poke_net(nr1, LogicVector::from_uint64(5, 12));
        engine.poke_net(nr2, LogicVector::from_uint64(5, 12));
        settle(engine);

        // Before clock edge, read ports MUST forward 0xCAFEBABE
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0xCAFEBABEULL, "RF Forwarding Port 1 before edge");
        ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), 0xCAFEBABEULL, "RF Forwarding Port 2 before edge");

        // When wen is 0, forwarding must not occur
        engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0ULL, "RF No forwarding when wen=0");
        ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), 0ULL, "RF No forwarding when wen=0 (port 2)");

        // Clock edge commits write
        engine.poke_net(nwen, LogicVector(1, Logic4::One));
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);

        // Post-commit: both ports still see 0xCAFEBABE even with wen deasserted
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nwd, LogicVector::from_uint64(32, 0x0));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0xCAFEBABEULL, "RF Committed value port 1");
        ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), 0xCAFEBABEULL, "RF Committed value port 2");
    }

    // 1.2 Simultaneous dual-read of the same register across all registers 1..31
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nr1    = engine.create_net("raddr1", 5);
        NetId nr2    = engine.create_net("raddr2", 5);
        NetId nw     = engine.create_net("waddr", 5);
        NetId nwen   = engine.create_net("wen", 1);
        NetId nrd1   = engine.create_net("rdata1", 32);
        NetId nrd2   = engine.create_net("rdata2", 32);
        NetId nwd    = engine.create_net("wdata", 32);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
        auto* rf_ptr = rf.get();
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
            engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(rf));
        engine.elaborate();
        engine.reset();

        // Populate registers 1..31 with unique values
        for (uint64_t reg = 1; reg < 32; ++reg) {
            uint64_t val = 0x55000000ULL + (reg << 8) + reg;
            rf_ptr->set_register(static_cast<size_t>(reg), LogicVector::from_uint64(32, val));
        }

        // Perform simultaneous dual-read of the same register for each reg 0..31
        for (uint64_t reg = 0; reg < 32; ++reg) {
            engine.poke_net(nr1, LogicVector::from_uint64(5, reg));
            engine.poke_net(nr2, LogicVector::from_uint64(5, reg));
            engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
            settle(engine);

            uint64_t expected = (reg == 0) ? 0ULL : (0x55000000ULL + (reg << 8) + reg);
            ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), expected, "Dual-read port 1 reg " + std::to_string(reg));
            ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), expected, "Dual-read port 2 reg " + std::to_string(reg));
        }
    }

    // 1.3 Simultaneous write and read of the same register:
    // Port 1 reads write-reg, Port 2 reads another reg
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nr1    = engine.create_net("raddr1", 5);
        NetId nr2    = engine.create_net("raddr2", 5);
        NetId nw     = engine.create_net("waddr", 5);
        NetId nwen   = engine.create_net("wen", 1);
        NetId nrd1   = engine.create_net("rdata1", 32);
        NetId nrd2   = engine.create_net("rdata2", 32);
        NetId nwd    = engine.create_net("wdata", 32);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
        auto* rf_ptr = rf.get();
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
            engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(rf));
        engine.elaborate();
        engine.reset();

        rf_ptr->set_register(8, LogicVector::from_uint64(32, 0x88888888));

        // Write to R7 while reading R7 on Port 1 and R8 on Port 2
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nw, LogicVector::from_uint64(5, 7));
        engine.poke_net(nwd, LogicVector::from_uint64(32, 0x77777777));
        engine.poke_net(nwen, LogicVector(1, Logic4::One));
        engine.poke_net(nr1, LogicVector::from_uint64(5, 7));
        engine.poke_net(nr2, LogicVector::from_uint64(5, 8));
        settle(engine);

        // Port 1 gets forwarded R7 (0x77777777); Port 2 gets stored R8 (0x88888888)
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0x77777777ULL, "Simult write/read R7 on Port 1");
        ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), 0x88888888ULL, "Simult read R8 on Port 2 during R7 write");
    }

    // 1.4 R0 zero-invariance (enabled vs disabled)
    {
        // 1.4.1 When zero_register_zero is true (default)
        {
            SimulationEngine engine;
            NetId nclk   = engine.create_net("clk", 1);
            NetId nr1    = engine.create_net("raddr1", 5);
            NetId nr2    = engine.create_net("raddr2", 5);
            NetId nw     = engine.create_net("waddr", 5);
            NetId nwen   = engine.create_net("wen", 1);
            NetId nrd1   = engine.create_net("rdata1", 32);
            NetId nrd2   = engine.create_net("rdata2", 32);
            NetId nwd    = engine.create_net("wdata", 32);

            auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
            auto* rf_ptr = rf.get();
            for (size_t i = 0; i < 8; ++i) {
                static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
                engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
            }
            engine.add_component(std::move(rf));
            engine.elaborate();
            engine.reset();

            // Attempt write forwarding to R0
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            engine.poke_net(nw, LogicVector::from_uint64(5, 0));
            engine.poke_net(nwd, LogicVector::from_uint64(32, 0xFFFFFFFF));
            engine.poke_net(nwen, LogicVector(1, Logic4::One));
            engine.poke_net(nr1, LogicVector::from_uint64(5, 0));
            engine.poke_net(nr2, LogicVector::from_uint64(5, 0));
            settle(engine);
            ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0ULL, "R0 zero-invariance before edge");
            ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), 0ULL, "R0 zero-invariance port 2 before edge");

            // Attempt commit to R0
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
            ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0ULL, "R0 zero-invariance after edge");

            // C++ programmatic accessor
            rf_ptr->set_register(0, LogicVector::from_uint64(32, 0x12345678));
            ADV_CHECK_EQ(rf_ptr->get_register(0).to_uint64().value(), 0ULL, "R0 get_register(0) invariant");
        }

        // 1.4.2 When zero_register_zero is false: R0 acts as standard register
        {
            SimulationEngine engine;
            NetId nclk   = engine.create_net("clk", 1);
            NetId nr1    = engine.create_net("raddr1", 5);
            NetId nr2    = engine.create_net("raddr2", 5);
            NetId nw     = engine.create_net("waddr", 5);
            NetId nwen   = engine.create_net("wen", 1);
            NetId nrd1   = engine.create_net("rdata1", 32);
            NetId nrd2   = engine.create_net("rdata2", 32);
            NetId nwd    = engine.create_net("wdata", 32);

            auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 32, 32);
            rf->set_property("zero_register_zero", std::string("false"));
            auto* rf_ptr = rf.get();

            for (size_t i = 0; i < 8; ++i) {
                static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
                engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
            }
            engine.add_component(std::move(rf));
            engine.elaborate();
            engine.reset();

            // Write 0xA5A5A5A5 to R0
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            engine.poke_net(nw, LogicVector::from_uint64(5, 0));
            engine.poke_net(nwd, LogicVector::from_uint64(32, 0xA5A5A5A5));
            engine.poke_net(nwen, LogicVector(1, Logic4::One));
            engine.poke_net(nr1, LogicVector::from_uint64(5, 0));
            settle(engine);
            ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0xA5A5A5A5ULL, "R0 writable when zero_register_zero=false (forwarded)");

            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
            engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
            settle(engine);
            ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), 0xA5A5A5A5ULL, "R0 persistent when zero_register_zero=false");
            ADV_CHECK_EQ(rf_ptr->get_register(0).to_uint64().value(), 0xA5A5A5A5ULL, "R0 get_register(0) when zero_register_zero=false");
        }
    }

    // 1.5 64-bit Register File Stress (64-bit data width, 64 registers)
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nr1    = engine.create_net("raddr1", 6); // 6-bit addr for 64 regs
        NetId nr2    = engine.create_net("raddr2", 6);
        NetId nw     = engine.create_net("waddr", 6);
        NetId nwen   = engine.create_net("wen", 1);
        NetId nrd1   = engine.create_net("rdata1", 64);
        NetId nrd2   = engine.create_net("rdata2", 64);
        NetId nwd    = engine.create_net("wdata", 64);

        auto rf = std::make_unique<RegisterFile>(0, engine.netlist(), 64, 64);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nr1, nr2, nw, nwen, nrd1, nrd2, nwd};
            engine.connect_pin_to_net(rf->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(rf));
        ADV_CHECK(engine.elaborate().success, "64x64 RF elaboration");
        engine.reset();

        // Write 0xFEDCBA9876543210ULL to R63
        uint64_t wide_val = 0xFEDCBA9876543210ULL;
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nw, LogicVector::from_uint64(6, 63));
        engine.poke_net(nwd, LogicVector::from_uint64(64, wide_val));
        engine.poke_net(nwen, LogicVector(1, Logic4::One));
        engine.poke_net(nr1, LogicVector::from_uint64(6, 63));
        engine.poke_net(nr2, LogicVector::from_uint64(6, 63));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), wide_val, "64-bit RF forwarding port 1");
        ADV_CHECK_EQ(engine.get_net_value(nrd2).to_uint64().value(), wide_val, "64-bit RF forwarding port 2");

        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        engine.poke_net(nwen, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nrd1).to_uint64().value(), wide_val, "64-bit RF committed value");
    }
}

// ============================================================================
// 2. MEMORY STRESS TESTS (Synchronous/Asynchronous, Multi-bank, ROM Hex)
// ============================================================================
void stress_test_memory() {
    std::cout << "[+] [SUITE 2] Stress-Testing Memory (RAM & ROM)..." << std::endl;

    // 2.1 Asynchronous vs Synchronous RAM
    {
        // 2.1.1 Asynchronous RAM: immediate write on WE without clock
        SimulationEngine engine;
        NetId na  = engine.create_net("addr", 8);
        NetId ndi = engine.create_net("din", 8);
        NetId nwe = engine.create_net("we", 1);
        NetId noe = engine.create_net("oe", 1);
        NetId ndo = engine.create_net("dout", 8);

        auto ram = std::make_unique<RAM>(0, engine.netlist(), 8, 8, RAM::Mode::Asynchronous);
        for (size_t i = 0; i < 5; ++i) {
            static const NetId nets[] = {na, ndi, nwe, noe, ndo};
            engine.connect_pin_to_net(ram->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(ram));
        engine.elaborate();
        engine.reset();

        engine.poke_net(na, LogicVector::from_uint64(8, 0x42));
        engine.poke_net(ndi, LogicVector::from_uint64(8, 0x99));
        engine.poke_net(noe, LogicVector(1, Logic4::One));
        engine.poke_net(nwe, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0ULL, "Async RAM unwritten is 0");

        // Assert WE: immediately updates output
        engine.poke_net(nwe, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0x99ULL, "Async RAM immediate write without clock");

        // Deassert WE, change din: value in memory persists
        engine.poke_net(nwe, LogicVector(1, Logic4::Zero));
        engine.poke_net(ndi, LogicVector::from_uint64(8, 0x00));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0x99ULL, "Async RAM persists value");

        // OE deassertion yields High-Z
        engine.poke_net(noe, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK(engine.get_net_value(ndo) == LogicVector::all_z(8), "Async RAM OE=0 -> High-Z");
    }

    {
        // 2.1.2 Synchronous RAM: writes gated strictly by clock rising edge
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId na   = engine.create_net("addr", 8);
        NetId ndi  = engine.create_net("din", 8);
        NetId nwe  = engine.create_net("we", 1);
        NetId noe  = engine.create_net("oe", 1);
        NetId ndo  = engine.create_net("dout", 8);

        auto ram = std::make_unique<RAM>(0, engine.netlist(), 8, 8, RAM::Mode::Synchronous);
        for (size_t i = 0; i < 6; ++i) {
            static const NetId nets[] = {nclk, na, ndi, nwe, noe, ndo};
            engine.connect_pin_to_net(ram->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(ram));
        engine.elaborate();
        engine.reset();

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(na, LogicVector::from_uint64(8, 0x10));
        engine.poke_net(ndi, LogicVector::from_uint64(8, 0x55));
        engine.poke_net(nwe, LogicVector(1, Logic4::One));
        engine.poke_net(noe, LogicVector(1, Logic4::One));
        settle(engine);

        // Before clock edge: must NOT be written yet
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0ULL, "Sync RAM no write before clock edge");

        // Falling edge (1 -> 0): must NOT commit
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0ULL, "Sync RAM no write on level 0");

        // Rising edge (0 -> 1): commit write
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0x55ULL, "Sync RAM write committed on rising edge");

        // Lower WE, change din, clock again: memory must not be overwritten
        engine.poke_net(nwe, LogicVector(1, Logic4::Zero));
        engine.poke_net(ndi, LogicVector::from_uint64(8, 0xFF));
        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        settle(engine);
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndo).to_uint64().value(), 0x55ULL, "Sync RAM no overwrite when WE=0");
    }

    // 2.2 Multi-bank addressing: 4 distinct RAM banks selected via Demux / address decoding
    {
        SimulationEngine engine;
        // Address: 10 bits total -> bits [9:8] bank select (4 banks), bits [7:0] word offset
        NetId nbank_sel = engine.create_net("bank_sel", 2);
        NetId noffset   = engine.create_net("offset", 8);
        NetId ndin      = engine.create_net("din", 8);
        NetId nwe       = engine.create_net("we", 1);
        NetId noe       = engine.create_net("oe", 1);

        // 4 RAM banks
        std::vector<NetId> ndout_banks;
        for (int b = 0; b < 4; ++b) {
            ndout_banks.push_back(engine.create_net("dout_bank" + std::to_string(b), 8));
        }

        // Decoder for bank enable
        auto dec = std::make_unique<BinaryDecoder>(0, engine.netlist(), 2, true);
        PinId p_dec_sel = dec->pin_id(0);
        PinId p_dec_en  = dec->pin_id(1);
        std::vector<PinId> p_dec_outs;
        for (size_t i = 0; i < 4; ++i) p_dec_outs.push_back(dec->pin_id(2 + i));
        engine.add_component(std::move(dec));
        engine.connect_pin_to_net(p_dec_sel, nbank_sel);
        engine.connect_pin_to_net(p_dec_en, nwe);

        std::vector<NetId> nwe_banks;
        for (int b = 0; b < 4; ++b) {
            NetId nwe_b = engine.create_net("we_bank" + std::to_string(b), 1);
            nwe_banks.push_back(nwe_b);
            engine.connect_pin_to_net(p_dec_outs[b], nwe_b);

            auto ram = std::make_unique<RAM>(static_cast<ComponentId>(1 + b), engine.netlist(), 8, 8, RAM::Mode::Asynchronous);
            engine.connect_pin_to_net(ram->pin_id(0), noffset);
            engine.connect_pin_to_net(ram->pin_id(1), ndin);
            engine.connect_pin_to_net(ram->pin_id(2), nwe_b);
            engine.connect_pin_to_net(ram->pin_id(3), noe);
            engine.connect_pin_to_net(ram->pin_id(4), ndout_banks[b]);
            engine.add_component(std::move(ram));
        }

        ADV_CHECK(engine.elaborate().success, "Multi-bank RAM elaboration");
        engine.reset();
        engine.poke_net(noe, LogicVector(1, Logic4::One));

        // Write different data to each bank at the SAME word offset 0x20
        const uint64_t bank_vals[4] = {0xAA, 0xBB, 0xCC, 0xDD};
        for (uint64_t b = 0; b < 4; ++b) {
            engine.poke_net(nbank_sel, LogicVector::from_uint64(2, b));
            engine.poke_net(noffset, LogicVector::from_uint64(8, 0x20));
            engine.poke_net(ndin, LogicVector::from_uint64(8, bank_vals[b]));
            engine.poke_net(nwe, LogicVector(1, Logic4::One));
            settle(engine);
            engine.poke_net(nwe, LogicVector(1, Logic4::Zero));
            settle(engine);
        }

        // Verify each bank stored its distinct value at offset 0x20
        for (int b = 0; b < 4; ++b) {
            uint64_t act = engine.get_net_value(ndout_banks[b]).to_uint64().value();
            ADV_CHECK_EQ(act, bank_vals[b], "Multi-bank RAM Bank " + std::to_string(b) + " independent storage");
        }
    }

    // 2.3 ROM hex loading: valid, malformed, and partial records
    {
        // 2.3.1 Valid Intel HEX loading
        std::string valid_hex = "tests/adversarial/valid_rom_test.hex";
        {
            std::ofstream out(valid_hex);
            out << "# Valid Intel HEX test file\n";
            out << ":04000000A1B2C3D452\n"; // 4 bytes: A1, B2, C3, D4 at 0x0000
            out << ":04000400112233444E\n"; // 4 bytes: 11, 22, 33, 44 at 0x0004
            out << ":00000001FF\n";         // EOF
        }

        SimulationEngine engine;
        auto rom = std::make_unique<ROM>(0, engine.netlist(), 8, 32);
        bool ok = rom->load_hex_file(valid_hex);
        ADV_CHECK(ok, "Valid Intel HEX loads successfully");
        // Word 0: 0xD4C3B2A1 (little endian)
        ADV_CHECK_EQ(rom->get_data(0).to_uint64().value(), 0xD4C3B2A1ULL, "ROM valid hex word 0");
        // Word 1: 0x44332211
        ADV_CHECK_EQ(rom->get_data(1).to_uint64().value(), 0x44332211ULL, "ROM valid hex word 1");

        // 2.3.2 Malformed Hex (corrupt characters, missing EOF, bad formatting)
        // Must NOT crash, throw uncaught exception, or segfault!
        std::string malformed_hex = "tests/adversarial/malformed_rom_test.hex";
        {
            std::ofstream out(malformed_hex);
            out << ":04000000ZZZZZZZZ00\n";  // Invalid hex characters Z
            out << ":9999\n";                // Truncated record line
            out << ":::invalid\n";            // Corrupted line
            out << "0400000011223344\n";     // Missing leading colon
            out << ":02000000AABBCC\n";       // Partial data
            // NO EOF RECORD
        }

        auto rom_malformed = std::make_unique<ROM>(1, engine.netlist(), 8, 32);
        bool caught_exception = false;
        try {
            rom_malformed->load_hex_file(malformed_hex);
        } catch (const std::exception& e) {
            std::cerr << "[-] EMPIRICAL FINDING: ROM::load_hex_file threw unhandled exception on malformed hex: "
                      << e.what() << std::endl;
            caught_exception = true;
        }
        ADV_CHECK(!caught_exception, "ROM::load_hex_file handles malformed hex gracefully without uncaught exceptions");

        // 2.3.3 Partial Records (odd byte count for 32-bit words)
        std::string partial_hex = "tests/adversarial/partial_rom_test.hex";
        {
            std::ofstream out(partial_hex);
            // 3 bytes at 0x0000 -> partial 32-bit word (bytes 0xAA, 0xBB, 0xCC)
            out << ":03000000AABBCC9C\n";
            out << ":00000001FF\n";
        }
        auto rom_partial = std::make_unique<ROM>(2, engine.netlist(), 8, 32);
        bool part_ok = rom_partial->load_hex_file(partial_hex);
        ADV_CHECK(part_ok, "Partial record Intel HEX loads safely");
        uint64_t part_val = rom_partial->get_data(0).to_uint64().value();
        ADV_CHECK_EQ(part_val, 0x00CCBBAAULL, "Partial 3-byte record loads into 32-bit word");

        // 2.3.4 Non-existent hex file rejection
        auto rom_nonexist = std::make_unique<ROM>(3, engine.netlist(), 8, 32);
        bool fail_ok = rom_nonexist->load_hex_file("non_existent_path_404.hex");
        ADV_CHECK(!fail_ok, "Non-existent file safely rejected returning false");
    }
}

// ============================================================================
// 3. PROGRAM COUNTER SEQUENCER STRESS TESTS
// ============================================================================
void stress_test_pc_sequencer() {
    std::cout << "[+] [SUITE 3] Stress-Testing Program Counter Sequencer..." << std::endl;

    // 3.1 Signed offset branching
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nrst   = engine.create_net("rst", 1);
        NetId nbtk   = engine.create_net("btaken", 1);
        NetId nboff  = engine.create_net("boff", 32);
        NetId njtgt  = engine.create_net("jtgt", 32);
        NetId njen   = engine.create_net("jen", 1);
        NetId npcout = engine.create_net("pcout", 32);
        NetId nstall = engine.create_net("stall", 1);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 32);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nrst, nbtk, nboff, njtgt, njen, npcout, nstall};
            engine.connect_pin_to_net(pc_seq->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(pc_seq));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nbtk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0));
        settle(engine);

        // Jump to 0x1000
        engine.poke_net(njen, LogicVector(1, Logic4::One));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0x1000));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x1000ULL, "PC Jump to 0x1000");

        // Forward branch +0x24 (positive signed offset)
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nbtk, LogicVector(1, Logic4::One));
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0x24));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x1024ULL, "PC Forward branch +0x24 -> 0x1024");

        // Backward branch -0x24 (negative signed offset in two's complement: 0xFFFFFFDC)
        uint64_t neg_24 = static_cast<uint64_t>(-0x24);
        engine.poke_net(nboff, LogicVector::from_uint64(32, neg_24));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x1000ULL, "PC Backward branch -0x24 -> 0x1000");

        // Zero offset branch: branch to self
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x1000ULL, "PC Zero offset branch -> remains 0x1000");

        // -4 offset branch: loops back by 4 bytes
        uint64_t neg_4 = static_cast<uint64_t>(-4);
        engine.poke_net(nboff, LogicVector::from_uint64(32, neg_4));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x0FFCULL, "PC -4 offset branch -> 0x0FFC");
    }

    // 3.2 Reset sequence & priority
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nrst   = engine.create_net("rst", 1);
        NetId nbtk   = engine.create_net("btaken", 1);
        NetId nboff  = engine.create_net("boff", 32);
        NetId njtgt  = engine.create_net("jtgt", 32);
        NetId njen   = engine.create_net("jen", 1);
        NetId npcout = engine.create_net("pcout", 32);
        NetId nstall = engine.create_net("stall", 1);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 32);
        pc_seq->set_property("reset_address", static_cast<uint64_t>(0x80000000ULL));
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nrst, nbtk, nboff, njtgt, njen, npcout, nstall};
            engine.connect_pin_to_net(pc_seq->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(pc_seq));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nbtk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0));
        settle(engine);

        // On reset, PC must be reset_address (0x80000000)
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x80000000ULL, "PC custom reset address 0x80000000");

        // Advance 2 cycles
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        engine.poke_net(nbtk, LogicVector(1, Logic4::Zero));
        tick();
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x80000008ULL, "PC advanced +8");

        // Assert reset simultaneously with stall, jump, branch: reset MUST dominate!
        engine.poke_net(nrst, LogicVector(1, Logic4::One));
        engine.poke_net(nstall, LogicVector(1, Logic4::One));
        engine.poke_net(njen, LogicVector(1, Logic4::One));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0x11111111));
        engine.poke_net(nbtk, LogicVector(1, Logic4::One));
        engine.poke_net(nboff, LogicVector::from_uint64(32, 0x22222222));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x80000000ULL, "Reset dominates stall, jump, and branch");
    }

    // 3.3 Wrapping behavior at max address (32-bit and 64-bit)
    {
        // 32-bit wrap at 0xFFFFFFFC + 4 -> 0x0
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nrst   = engine.create_net("rst", 1);
        NetId nbtk   = engine.create_net("btaken", 1);
        NetId nboff  = engine.create_net("boff", 32);
        NetId njtgt  = engine.create_net("jtgt", 32);
        NetId njen   = engine.create_net("jen", 1);
        NetId npcout = engine.create_net("pcout", 32);
        NetId nstall = engine.create_net("stall", 1);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 32);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nrst, nbtk, nboff, njtgt, njen, npcout, nstall};
            engine.connect_pin_to_net(pc_seq->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(pc_seq));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        // Jump to 0xFFFFFFFC
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        engine.poke_net(njen, LogicVector(1, Logic4::One));
        engine.poke_net(njtgt, LogicVector::from_uint64(32, 0xFFFFFFFC));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0xFFFFFFFCULL, "PC at 0xFFFFFFFC");

        // Increment by 4 -> must wrap cleanly to 0
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x0ULL, "PC 32-bit wrap around to 0");

        // Negative branch underflow: PC = 4, branch -8 -> 0xFFFFFFFC
        tick(); // PC = 4
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 4ULL, "PC at 4");
        engine.poke_net(nbtk, LogicVector(1, Logic4::One));
        engine.poke_net(nboff, LogicVector::from_uint64(32, static_cast<uint64_t>(-8)));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0xFFFFFFFCULL, "PC negative underflow wrap to 0xFFFFFFFC");
    }

    // 3.4 64-bit PC Sequencer Wrapping
    {
        SimulationEngine engine;
        NetId nclk   = engine.create_net("clk", 1);
        NetId nrst   = engine.create_net("rst", 1);
        NetId nbtk   = engine.create_net("btaken", 1);
        NetId nboff  = engine.create_net("boff", 64);
        NetId njtgt  = engine.create_net("jtgt", 64);
        NetId njen   = engine.create_net("jen", 1);
        NetId npcout = engine.create_net("pcout", 64);
        NetId nstall = engine.create_net("stall", 1);

        auto pc_seq = std::make_unique<ProgramCounterSequencer>(0, engine.netlist(), 64);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nrst, nbtk, nboff, njtgt, njen, npcout, nstall};
            engine.connect_pin_to_net(pc_seq->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(pc_seq));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        // Jump to 0xFFFFFFFFFFFFFFFC
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nstall, LogicVector(1, Logic4::Zero));
        engine.poke_net(njen, LogicVector(1, Logic4::One));
        engine.poke_net(njtgt, LogicVector::from_uint64(64, 0xFFFFFFFFFFFFFFFCULL));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0xFFFFFFFFFFFFFFFCULL, "64-bit PC near boundary");

        // +4 increment wraps to 0
        engine.poke_net(njen, LogicVector(1, Logic4::Zero));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(npcout).to_uint64().value(), 0x0ULL, "64-bit PC wraps to 0");
    }
}

// ============================================================================
// 4. MEMORY BUS CONTROLLER STRESS TESTS
// ============================================================================
void stress_test_memory_bus_controller() {
    std::cout << "[+] [SUITE 4] Stress-Testing Memory Bus Controller..." << std::endl;

    // 4.1 MMIO address decoding boundaries & unaligned access
    {
        SimulationEngine engine;
        NetId nclk      = engine.create_net("clk", 1);
        NetId naddr     = engine.create_net("cpu_addr", 32);
        NetId nwdata    = engine.create_net("cpu_wdata", 32);
        NetId nreq      = engine.create_net("cpu_req", 1);
        NetId nwe       = engine.create_net("cpu_we", 1);
        NetId nram_cs   = engine.create_net("ram_cs", 1);
        NetId nrom_cs   = engine.create_net("rom_cs", 1);
        NetId nmmio_cs  = engine.create_net("mmio_cs", 1);

        auto mbc = std::make_unique<MemoryBusController>(0, engine.netlist());
        // Defaults:
        // ROM:  [0x00000000, 0x00010000)
        // RAM:  [0x10000000, 0x10040000)
        // MMIO: [0x20000000, 0x20001000)
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, naddr, nwdata, nreq, nwe, nram_cs, nrom_cs, nmmio_cs};
            engine.connect_pin_to_net(mbc->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(mbc));
        engine.elaborate();
        engine.reset();

        auto check_cs = [&](uint64_t addr, bool exp_ram, bool exp_rom, bool exp_mmio, const std::string& desc) {
            engine.poke_net(nreq, LogicVector(1, Logic4::One));
            engine.poke_net(naddr, LogicVector::from_uint64(32, addr));
            settle(engine);
            bool act_ram  = (engine.get_net_value(nram_cs)[0]  == Logic4::One);
            bool act_rom  = (engine.get_net_value(nrom_cs)[0]  == Logic4::One);
            bool act_mmio = (engine.get_net_value(nmmio_cs)[0] == Logic4::One);
            ADV_CHECK_EQ(act_ram,  exp_ram,  desc + " [RAM CS]");
            ADV_CHECK_EQ(act_rom,  exp_rom,  desc + " [ROM CS]");
            ADV_CHECK_EQ(act_mmio, exp_mmio, desc + " [MMIO CS]");
        };

        // ROM tests
        check_cs(0x00000000, false, true,  false, "ROM base address");
        check_cs(0x0000FFFF, false, true,  false, "ROM upper boundary");
        check_cs(0x00010000, false, false, false, "ROM unmapped hole at 0x00010000");

        // RAM tests (including unaligned byte accesses within word)
        check_cs(0x10000000, true,  false, false, "RAM base address (aligned)");
        check_cs(0x10000001, true,  false, false, "RAM unaligned byte offset 1");
        check_cs(0x10000002, true,  false, false, "RAM unaligned halfword offset 2");
        check_cs(0x10000003, true,  false, false, "RAM unaligned byte offset 3");
        check_cs(0x1003FFFF, true,  false, false, "RAM upper boundary");
        check_cs(0x10040000, false, false, false, "RAM unmapped hole at 0x10040000");

        // MMIO tests (including unaligned accesses)
        check_cs(0x20000000, false, false, true,  "MMIO base address (aligned)");
        check_cs(0x20000001, false, false, true,  "MMIO unaligned offset 1");
        check_cs(0x20000002, false, false, true,  "MMIO unaligned offset 2");
        check_cs(0x20000003, false, false, true,  "MMIO unaligned offset 3");
        check_cs(0x20000FFF, false, false, true,  "MMIO upper boundary");
        check_cs(0x20001000, false, false, false, "MMIO unmapped hole at 0x20001000");

        // Completely unmapped addresses
        check_cs(0x30000000, false, false, false, "Unmapped 0x30000000");
        check_cs(0xFFFFFFFF, false, false, false, "Unmapped 0xFFFFFFFF");

        // cpu_req = 0 -> all CS must be deasserted regardless of address
        engine.poke_net(nreq, LogicVector(1, Logic4::Zero));
        engine.poke_net(naddr, LogicVector::from_uint64(32, 0x10000000));
        settle(engine);
        ADV_CHECK(engine.get_net_value(nram_cs)[0]  == Logic4::Zero, "req=0 -> RAM CS=0");
        ADV_CHECK(engine.get_net_value(nrom_cs)[0]  == Logic4::Zero, "req=0 -> ROM CS=0");
        ADV_CHECK(engine.get_net_value(nmmio_cs)[0] == Logic4::Zero, "req=0 -> MMIO CS=0");

        // Address with unknown/high-impedance bits (X) -> all CS = 0 safely
        engine.poke_net(nreq, LogicVector(1, Logic4::One));
        engine.poke_net(naddr, LogicVector(32, Logic4::X));
        settle(engine);
        ADV_CHECK(engine.get_net_value(nram_cs)[0]  == Logic4::Zero, "X address -> RAM CS=0");
        ADV_CHECK(engine.get_net_value(nrom_cs)[0]  == Logic4::Zero, "X address -> ROM CS=0");
        ADV_CHECK(engine.get_net_value(nmmio_cs)[0] == Logic4::Zero, "X address -> MMIO CS=0");
    }

    // 4.2 Bus Contention Resolution with TriStateBuffers and PullResistors
    {
        SimulationEngine engine;
        // Shared 8-bit bus driven by two devices A and B via tri-state buffers
        NetId nbus  = engine.create_net("shared_bus", 8);
        NetId ndatA = engine.create_net("data_a", 8);
        NetId noeA  = engine.create_net("oe_a", 1);
        NetId ndatB = engine.create_net("data_b", 8);
        NetId noeB  = engine.create_net("oe_b", 1);

        auto tsbA = std::make_unique<TriStateBuffer>(0, engine.netlist(), 8, false);
        engine.connect_pin_to_net(tsbA->pin_id(0), ndatA);
        engine.connect_pin_to_net(tsbA->pin_id(1), noeA);
        engine.connect_pin_to_net(tsbA->pin_id(2), nbus);
        engine.add_component(std::move(tsbA));

        auto tsbB = std::make_unique<TriStateBuffer>(1, engine.netlist(), 8, false);
        engine.connect_pin_to_net(tsbB->pin_id(0), ndatB);
        engine.connect_pin_to_net(tsbB->pin_id(1), noeB);
        engine.connect_pin_to_net(tsbB->pin_id(2), nbus);
        engine.add_component(std::move(tsbB));

        ADV_CHECK(engine.elaborate().success, "Shared tri-state bus elaboration");
        engine.reset();

        // 4.2.1 Only Driver A active: Bus = Data A
        engine.poke_net(ndatA, LogicVector::from_uint64(8, 0xAA));
        engine.poke_net(noeA,  LogicVector(1, Logic4::One));
        engine.poke_net(ndatB, LogicVector::from_uint64(8, 0x55));
        engine.poke_net(noeB,  LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nbus).to_uint64().value(), 0xAAULL, "Bus: Driver A active alone");

        // 4.2.2 Only Driver B active: Bus = Data B
        engine.poke_net(noeA,  LogicVector(1, Logic4::Zero));
        engine.poke_net(noeB,  LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nbus).to_uint64().value(), 0x55ULL, "Bus: Driver B active alone");

        // 4.2.3 Contention Injection: Both drivers active simultaneously with conflicting data!
        // 0xAA (10101010) vs 0x55 (01010101): all 8 bits conflict (0 vs 1) -> must resolve to X!
        engine.poke_net(noeA,  LogicVector(1, Logic4::One));
        engine.poke_net(noeB,  LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK(engine.get_net_value(nbus) == LogicVector::all_x(8), "Bus contention: 0 vs 1 resolves to all X");

        // 4.2.4 Both drivers high-Z: bus resolves to all Z
        engine.poke_net(noeA,  LogicVector(1, Logic4::Zero));
        engine.poke_net(noeB,  LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK(engine.get_net_value(nbus) == LogicVector::all_z(8), "Bus floating: all Z");
    }
}

// ============================================================================
// 5. SEQUENTIAL ELEMENTS STRESS TESTS (Flip-Flops, D-Latch, Shift Registers)
// ============================================================================
void stress_test_sequential_elements() {
    std::cout << "[+] [SUITE 5] Stress-Testing Sequential Elements (FFs, Latches, ShiftRegs)..." << std::endl;

    // 5.1 JK Flip-Flop Toggle Mode & Recovery
    {
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId nj   = engine.create_net("j", 1);
        NetId nk   = engine.create_net("k", 1);
        NetId nen  = engine.create_net("en", 1);
        NetId nq   = engine.create_net("q", 1);
        NetId nqn  = engine.create_net("qn", 1);
        NetId nrst = engine.create_net("rst", 1);
        NetId nset = engine.create_net("set", 1);

        auto jk = std::make_unique<JKFlipFlop>(0, engine.netlist(), true);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, nj, nk, nen, nq, nqn, nrst, nset};
            engine.connect_pin_to_net(jk->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(jk));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nen,  LogicVector(1, Logic4::One));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nset, LogicVector(1, Logic4::Zero));

        // J=1, K=0 -> Set Q=1
        engine.poke_net(nj, LogicVector(1, Logic4::One));
        engine.poke_net(nk, LogicVector(1, Logic4::Zero));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::One, "JK set Q=1");
        ADV_CHECK_EQ(engine.get_net_value(nqn)[0], Logic4::Zero, "JK set Qn=0");

        // J=0, K=0 -> Hold Q=1
        engine.poke_net(nj, LogicVector(1, Logic4::Zero));
        engine.poke_net(nk, LogicVector(1, Logic4::Zero));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::One, "JK hold Q=1");

        // J=1, K=1 -> TOGGLE MODE across 10 clock pulses!
        // Should alternate 0, 1, 0, 1, 0, 1, 0, 1, 0, 1
        engine.poke_net(nj, LogicVector(1, Logic4::One));
        engine.poke_net(nk, LogicVector(1, Logic4::One));
        Logic4 expected = Logic4::Zero; // since currently Q=1, first toggle gives 0
        for (int i = 0; i < 10; ++i) {
            tick();
            ADV_CHECK_EQ(engine.get_net_value(nq)[0], expected, "JK toggle pulse " + std::to_string(i));
            expected = (expected == Logic4::One) ? Logic4::Zero : Logic4::One;
        }

        // Asynchronous reset overrides clock
        engine.poke_net(nrst, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::Zero, "JK async reset overrides toggle");
    }

    // 5.2 SR Flip-Flop Forbidden State ($S=1, R=1$) and Recovery
    {
        SimulationEngine engine;
        NetId nclk = engine.create_net("clk", 1);
        NetId ns   = engine.create_net("s", 1);
        NetId nr   = engine.create_net("r", 1);
        NetId nen  = engine.create_net("en", 1);
        NetId nq   = engine.create_net("q", 1);
        NetId nqn  = engine.create_net("qn", 1);
        NetId nrst = engine.create_net("rst", 1);
        NetId nset = engine.create_net("set", 1);

        auto sr = std::make_unique<SRFlipFlop>(0, engine.netlist(), true);
        for (size_t i = 0; i < 8; ++i) {
            static const NetId nets[] = {nclk, ns, nr, nen, nq, nqn, nrst, nset};
            engine.connect_pin_to_net(sr->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(sr));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
        engine.poke_net(nen,  LogicVector(1, Logic4::One));
        engine.poke_net(nrst, LogicVector(1, Logic4::Zero));
        engine.poke_net(nset, LogicVector(1, Logic4::Zero));

        // Normal Set: S=1, R=0 -> Q=1
        engine.poke_net(ns, LogicVector(1, Logic4::One));
        engine.poke_net(nr, LogicVector(1, Logic4::Zero));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::One, "SR set Q=1");

        // FORBIDDEN STATE: S=1, R=1 on clock edge -> Q must become X!
        engine.poke_net(ns, LogicVector(1, Logic4::One));
        engine.poke_net(nr, LogicVector(1, Logic4::One));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::X, "SR forbidden state (S=1, R=1) -> Q=X");
        ADV_CHECK_EQ(engine.get_net_value(nqn)[0], Logic4::X, "SR forbidden state (S=1, R=1) -> QN=X");

        // Recovery from forbidden state: assert Reset (S=0, R=1) -> Q recovers to 0 cleanly
        engine.poke_net(ns, LogicVector(1, Logic4::Zero));
        engine.poke_net(nr, LogicVector(1, Logic4::One));
        tick();
        ADV_CHECK_EQ(engine.get_net_value(nq)[0], Logic4::Zero, "SR recovery from forbidden state to Q=0");
        ADV_CHECK_EQ(engine.get_net_value(nqn)[0], Logic4::One,  "SR recovery from forbidden state to QN=1");
    }

    // 5.3 D-Latch Transparency vs D Flip-Flop Edge Triggering
    {
        // Contrast level-sensitive transparent D-latch against edge-triggered DFF
        SimulationEngine engine;
        NetId nd_in = engine.create_net("d_in", 1);
        NetId nclk  = engine.create_net("clk_enable", 1);

        // Edge-triggered DFF
        NetId ndff_q  = engine.create_net("dff_q", 1);
        NetId ndff_qn = engine.create_net("dff_qn", 1);
        NetId nen     = engine.create_net("en", 1);
        NetId nrst    = engine.create_net("rst", 1);
        NetId nset    = engine.create_net("set", 1);

        auto dff = std::make_unique<DFlipFlop>(0, engine.netlist(), true);
        engine.connect_pin_to_net(dff->pin_id(0), nclk);
        engine.connect_pin_to_net(dff->pin_id(1), nd_in);
        engine.connect_pin_to_net(dff->pin_id(2), nen);
        engine.connect_pin_to_net(dff->pin_id(3), ndff_q);
        engine.connect_pin_to_net(dff->pin_id(4), ndff_qn);
        engine.connect_pin_to_net(dff->pin_id(5), nrst);
        engine.connect_pin_to_net(dff->pin_id(6), nset);
        engine.add_component(std::move(dff));

        // Transparent D-Latch constructed from 2:1 Multiplexer with feedback:
        // out = (enable == 1) ? D : out
        NetId nlatch_q = engine.create_net("latch_q", 1);
        auto mux_latch = std::make_unique<Multiplexer>(1, engine.netlist(), 2, 1, false);
        engine.connect_pin_to_net(mux_latch->pin_id(0), nlatch_q); // in0: feedback from Q (latched)
        engine.connect_pin_to_net(mux_latch->pin_id(1), nd_in);    // in1: D input (transparent)
        engine.connect_pin_to_net(mux_latch->pin_id(2), nclk);     // sel: enable / clock
        engine.connect_pin_to_net(mux_latch->pin_id(3), nlatch_q); // out: latch Q
        engine.add_component(std::move(mux_latch));

        ADV_CHECK(engine.elaborate().success, "DFF vs D-Latch elaboration");
        engine.reset();

        engine.poke_net(nen,   LogicVector(1, Logic4::One));
        engine.poke_net(nrst,  LogicVector(1, Logic4::Zero));
        engine.poke_net(nset,  LogicVector(1, Logic4::Zero));
        engine.poke_net(nd_in, LogicVector(1, Logic4::Zero));
        engine.poke_net(nclk,  LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndff_q)[0], Logic4::Zero, "DFF initialized to 0");

        // Phase 1: Set clock HIGH with D=0 -> DFF captures D=0 on edge, latch tracks D=0
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(ndff_q)[0],   Logic4::Zero, "DFF at clk=1 with D=0");
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::Zero, "D-Latch at clk=1 with D=0");

        // Now test steady HIGH: While clock remains steady High, change D from 0 to 1
        engine.poke_net(nd_in, LogicVector(1, Logic4::One));
        settle(engine);

        // TRANSPARENCY: D-Latch IMMEDIATELY passes D (Q=1)
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::One, "D-Latch transparent while enable=1 (D=1 -> Q=1)");
        // EDGE-TRIGGER: DFF did NOT see a rising edge while clk was steady 1, so DFF remains 0!
        ADV_CHECK_EQ(engine.get_net_value(ndff_q)[0], Logic4::Zero, "DFF immune to D change while clk is steady High");

        // While clock still High, change D from 1 to 0
        engine.poke_net(nd_in, LogicVector(1, Logic4::Zero));
        settle(engine);
        // TRANSPARENCY: D-Latch tracks D back to 0 immediately
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::Zero, "D-Latch transparent while enable=1 (D=0 -> Q=0)");
        ADV_CHECK_EQ(engine.get_net_value(ndff_q)[0], Logic4::Zero, "DFF still 0 while clk steady High");

        // Set D back to 1, then lower clock to 0 (latching the 1)
        engine.poke_net(nd_in, LogicVector(1, Logic4::One));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::One, "D-Latch tracks D=1");

        engine.poke_net(nclk, LogicVector(1, Logic4::Zero)); // Falling edge latches value in D-Latch
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::One, "D-Latch latches 1 on falling edge");

        // Phase 2: While clock is LOW (enable = 0), change D to 0
        engine.poke_net(nd_in, LogicVector(1, Logic4::Zero));
        settle(engine);
        // D-Latch is OPAQUE: preserves the latched 1!
        ADV_CHECK_EQ(engine.get_net_value(nlatch_q)[0], Logic4::One, "D-Latch opaque while enable=0 (preserves 1 despite D=0)");

        // Phase 3: Now provide a real RISING CLOCK EDGE for DFF (0 -> 1) with D=0
        engine.poke_net(nclk, LogicVector(1, Logic4::One));
        settle(engine);
        // DFF now samples D (0) on rising edge!
        ADV_CHECK_EQ(engine.get_net_value(ndff_q)[0], Logic4::Zero, "DFF samples D=0 on rising edge");
    }

    // 5.4 Shift Registers: Serial-In / Parallel-Out (SIPO) & Parallel-In / Serial-Out (PISO)
    {
        // 5.4.1 8-bit SIPO Shift Register (Direction::Left)
        // Bit 0 receives sin; shifts left toward MSB
        SimulationEngine engine;
        NetId nclk  = engine.create_net("clk", 1);
        NetId nsin  = engine.create_net("sin", 1);
        NetId npout = engine.create_net("pout", 8);
        NetId nsout = engine.create_net("sout", 1);
        NetId ndin  = engine.create_net("din", 8);
        NetId nload = engine.create_net("load", 1);
        NetId nen   = engine.create_net("en", 1);

        auto sipo = std::make_unique<ShiftRegister>(0, engine.netlist(), 8, ShiftRegister::Direction::Left);
        for (size_t i = 0; i < 7; ++i) {
            static const NetId nets[] = {nclk, nsin, npout, nsout, ndin, nload, nen};
            engine.connect_pin_to_net(sipo->pin_id(i), nets[i]);
        }
        engine.add_component(std::move(sipo));
        engine.elaborate();
        engine.reset();

        auto tick = [&]() {
            engine.poke_net(nclk, LogicVector(1, Logic4::Zero));
            settle(engine);
            engine.poke_net(nclk, LogicVector(1, Logic4::One));
            settle(engine);
        };

        engine.poke_net(nload, LogicVector(1, Logic4::Zero));
        engine.poke_net(nen,   LogicVector(1, Logic4::One));

        // Shift in 8 bits: 1, 0, 1, 1, 0, 0, 1, 0
        // MSB first shifted will end up at bit 7
        const Logic4 bits[8] = {
            Logic4::One, Logic4::Zero, Logic4::One, Logic4::One,
            Logic4::Zero, Logic4::Zero, Logic4::One, Logic4::Zero
        };

        for (int i = 0; i < 8; ++i) {
            engine.poke_net(nsin, LogicVector(1, bits[i]));
            tick();
        }

        // Expected in pout: bit 7 has bits[0], bit 6 has bits[1], etc.
        // bits: [1, 0, 1, 1, 0, 0, 1, 0]
        // bit 7 = 1, bit 6 = 0, bit 5 = 1, bit 4 = 1, bit 3 = 0, bit 2 = 0, bit 1 = 1, bit 0 = 0
        // Value = 0b10110010 = 0xB2
        ADV_CHECK_EQ(engine.get_net_value(npout).to_uint64().value(), 0xB2ULL, "SIPO 8-bit shifted sequence is 0xB2");

        // 5.4.2 PISO Shift Register (Parallel-In / Serial-Out)
        // Load 0b10110010 into the shift register
        engine.poke_net(ndin, LogicVector::from_uint64(8, 0xB2));
        engine.poke_net(nload, LogicVector(1, Logic4::One));
        tick();
        engine.poke_net(nload, LogicVector(1, Logic4::Zero));
        settle(engine);

        // Verify parallel output is 0xB2 and sout initially outputs MSB (bit 7 = 1)
        ADV_CHECK_EQ(engine.get_net_value(npout).to_uint64().value(), 0xB2ULL, "PISO Parallel Load 0xB2");
        ADV_CHECK_EQ(engine.get_net_value(nsout)[0], Logic4::One, "PISO Sout bit 0 (MSB) is 1");

        // Shift out bits serially with sin = 0, observing sout
        // Loaded: 0b10110010
        // Cycle 0 sout: 1
        // After tick 1: state is 0b01100100 -> sout = 0
        // After tick 2: state is 0b11001000 -> sout = 1
        // After tick 3: state is 0b10010000 -> sout = 1
        // After tick 4: state is 0b00100000 -> sout = 0
        // After tick 5: state is 0b01000000 -> sout = 0
        // After tick 6: state is 0b10000000 -> sout = 1
        // After tick 7: state is 0b00000000 -> sout = 0
        const Logic4 expected_sout[7] = {
            Logic4::Zero, Logic4::One, Logic4::One, Logic4::Zero,
            Logic4::Zero, Logic4::One, Logic4::Zero
        };

        engine.poke_net(nsin, LogicVector(1, Logic4::Zero));
        for (int i = 0; i < 7; ++i) {
            tick();
            ADV_CHECK_EQ(engine.get_net_value(nsout)[0], expected_sout[i], "PISO Serial Out bit " + std::to_string(i + 1));
        }

        // 5.4.3 Freeze / Enable deassertion
        // Now state is 0. Load 0xAA
        engine.poke_net(ndin, LogicVector::from_uint64(8, 0xAA));
        engine.poke_net(nload, LogicVector(1, Logic4::One));
        tick();
        engine.poke_net(nload, LogicVector(1, Logic4::Zero));
        settle(engine);
        ADV_CHECK_EQ(engine.get_net_value(npout).to_uint64().value(), 0xAAULL, "ShiftReg pre-freeze state");

        // Deassert enable (en = 0), pulse clock 5 times: state must remain 0xAA!
        engine.poke_net(nen, LogicVector(1, Logic4::Zero));
        for (int i = 0; i < 5; ++i) {
            tick();
        }
        ADV_CHECK_EQ(engine.get_net_value(npout).to_uint64().value(), 0xAAULL, "ShiftReg frozen while en=0 across 5 ticks");
    }
}

// ============================================================================
// MAIN RUNNER
// ============================================================================
int main() {
    std::cout << "================================================================\n";
    std::cout << " LOGICPP GATE 2 ADVERSARIAL STRESS SUITE (CHALLENGER 2)        \n";
    std::cout << " Target: Sequential, Memory, Wiring, & Advanced Microarch      \n";
    std::cout << "================================================================\n";

    stress_test_register_file();
    stress_test_memory();
    stress_test_pc_sequencer();
    stress_test_memory_bus_controller();
    stress_test_sequential_elements();

    std::cout << "\n================================================================\n";
    std::cout << " EXECUTION SUMMARY: " << g_tests_run << " assertions checked\n";
    std::cout << " PASSED: " << g_tests_passed << "\n";
    std::cout << " FAILED: " << g_tests_failed << "\n";
    std::cout << "================================================================\n";

    return (g_tests_failed == 0) ? 0 : 1;
}
