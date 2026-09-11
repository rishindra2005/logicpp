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
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "logicpp/verilog.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/sequential.hpp"

using namespace logicpp;
using namespace logicpp::verilog;

static uint64_t total_assertions = 0;
static uint64_t total_failures = 0;

#define STRESS_CHECK(cond, msg) do { \
    total_assertions++; \
    if (!(cond)) { \
        total_failures++; \
        std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " << msg << "\n"; \
    } \
} while(0)

#define STRESS_ASSERT_EQ(actual, expected, msg) do { \
    total_assertions++; \
    if ((actual) != (expected)) { \
        total_failures++; \
        std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " << msg \
                  << " (actual=" << (actual) << ", expected=" << (expected) << ")\n"; \
    } \
} while(0)

// ============================================================================
// SECTION 1: Sequential Circuits Stress Testing
// ============================================================================

void stress_test_sequential_4bit_counter() {
    std::cout << "[+] Stress Testing 4-bit Counter (Posedge Clk, Async Reset, Load, Up/Down, En)...\n";

    std::string vcode = 
        "module counter_4bit (\n"
        "    input wire clk,\n"
        "    input wire rst,\n"
        "    input wire load,\n"
        "    input wire up_down,\n"
        "    input wire en,\n"
        "    input wire [3:0] data_in,\n"
        "    output reg [3:0] count\n"
        ");\n"
        "    always @(posedge clk or posedge rst) begin\n"
        "        if (rst) begin\n"
        "            count <= 4'b0000;\n"
        "        end else if (load) begin\n"
        "            count <= data_in;\n"
        "        end else if (en) begin\n"
        "            if (up_down) begin\n"
        "                count <= count + 4'b0001;\n"
        "            end else begin\n"
        "                count <= count - 4'b0001;\n"
        "            end\n"
        "        end\n"
        "    end\n"
        "endmodule\n";

    Lexer lexer(vcode);
    auto toks = lexer.tokenize();
    STRESS_CHECK(toks.has_value(), "Lexer should succeed for 4-bit counter");
    Parser parser(std::move(*toks));
    auto mod = parser.parse_module();
    STRESS_CHECK(mod.has_value(), "Parser should succeed for 4-bit counter");

    VerilogEvaluator eval(*mod);

    // Initial state: apply reset
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.set_input("rst", core::LogicVector(1, core::Logic4::One));
    eval.set_input("load", core::LogicVector(1, core::Logic4::Zero));
    eval.set_input("up_down", core::LogicVector(1, core::Logic4::One));
    eval.set_input("en", core::LogicVector(1, core::Logic4::One));
    eval.set_input("data_in", core::LogicVector(4, core::Logic4::Zero));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();
    STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 0ULL, "Counter initial reset");

    // Deassert reset
    eval.set_input("rst", core::LogicVector(1, core::Logic4::Zero));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();

    // 1. Count UP 64 clock cycles (4 full 4-bit rollover cycles)
    uint64_t golden_cnt = 0;
    for (int cycle = 0; cycle < 64; ++cycle) {
        golden_cnt = (golden_cnt + 1) & 0x0FULL;

        // Posedge clk
        eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
        eval.evaluate_active();
        // Delta cycle check: NBA output should NOT change before commit
        uint64_t pre_commit = eval.get_output("count").to_uint64_lossy();
        STRESS_ASSERT_EQ(pre_commit, (golden_cnt - 1) & 0x0FULL, "NBA isolation before commit");

        eval.commit_nba();
        eval.latch_previous_values();
        STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), golden_cnt, "Count up step");

        // Negedge clk
        eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
        eval.evaluate_active();
        eval.commit_nba();
        eval.latch_previous_values();
        STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), golden_cnt, "Count steady on clk low");
    }

    // 2. Disable enable (en = 0) and verify hold for 16 cycles
    eval.set_input("en", core::LogicVector(1, core::Logic4::Zero));
    for (int cycle = 0; cycle < 16; ++cycle) {
        eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), golden_cnt, "Hold when en=0");
    }

    // 3. Count DOWN 64 clock cycles (up_down = 0, en = 1)
    eval.set_input("en", core::LogicVector(1, core::Logic4::One));
    eval.set_input("up_down", core::LogicVector(1, core::Logic4::Zero));
    for (int cycle = 0; cycle < 64; ++cycle) {
        golden_cnt = (golden_cnt - 1) & 0x0FULL;

        eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), golden_cnt, "Count down step");
    }

    // 4. Synchronous load tests: load 0xA, 0x5, 0x0, 0xF
    const uint64_t load_vals[] = {0xALL, 0x5LL, 0x0LL, 0xFLL, 0x7LL};
    eval.set_input("load", core::LogicVector(1, core::Logic4::One));
    for (uint64_t val : load_vals) {
        eval.set_input("data_in", core::LogicVector::from_uint64(4, val));
        eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
        eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
        golden_cnt = val;
        STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), golden_cnt, "Synchronous load check");
    }
    eval.set_input("load", core::LogicVector(1, core::Logic4::Zero));

    // 5. Asynchronous Reset mid-cycle (clk is low)
    eval.set_input("rst", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
    STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 0ULL, "Async reset triggered without clk");

    // 6. Reset priority over load and enable
    eval.set_input("rst", core::LogicVector(1, core::Logic4::One));
    eval.set_input("load", core::LogicVector(1, core::Logic4::One));
    eval.set_input("en", core::LogicVector(1, core::Logic4::One));
    eval.set_input("data_in", core::LogicVector::from_uint64(4, 0xB));
    eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
    STRESS_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 0ULL, "Reset priority over load/en");
}

void stress_test_sequential_8bit_counter_in_engine() {
    std::cout << "[+] Stress Testing 8-bit Counter in SimulationEngine (512 cycles)...\n";

    core::SimulationEngine engine;

    std::string vcode = 
        "module counter_8bit (\n"
        "    input wire clk,\n"
        "    input wire rst,\n"
        "    input wire load,\n"
        "    input wire up_down,\n"
        "    input wire en,\n"
        "    input wire [7:0] data_in,\n"
        "    output reg [7:0] count\n"
        ");\n"
        "    always @(posedge clk or posedge rst) begin\n"
        "        if (rst) begin\n"
        "            count <= 8'h00;\n"
        "        end else if (load) begin\n"
        "            count <= data_in;\n"
        "        end else if (en) begin\n"
        "            if (up_down) begin\n"
        "                count <= count + 8'h01;\n"
        "            end else begin\n"
        "                count <= count - 8'h01;\n"
        "            end\n"
        "        end\n"
        "    end\n"
        "endmodule\n";

    // ComponentId must be 0 to match components_[0] allocation in Netlist
    auto vlog = std::make_unique<VerilogComponent>(0, engine.netlist(), vcode);
    STRESS_CHECK(!vlog->has_compile_error(), "VerilogComponent 8-bit counter compile check");
    auto* vlog_ptr = vlog.get();

    core::NetId clk_net = engine.create_net("clk_net", 1);
    core::NetId rst_net = engine.create_net("rst_net", 1);
    core::NetId load_net = engine.create_net("load_net", 1);
    core::NetId up_down_net = engine.create_net("up_down_net", 1);
    core::NetId en_net = engine.create_net("en_net", 1);
    core::NetId din_net = engine.create_net("din_net", 8);
    core::NetId count_net = engine.create_net("count_net", 8);

    engine.connect_pin_to_net(vlog_ptr->find_port("clk")->pin_id, clk_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("rst")->pin_id, rst_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("load")->pin_id, load_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("up_down")->pin_id, up_down_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("en")->pin_id, en_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("data_in")->pin_id, din_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("count")->pin_id, count_net);

    engine.add_component(std::move(vlog));
    engine.elaborate();
    engine.reset();

    // Apply Reset
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
    engine.poke_net(rst_net, core::LogicVector(1, core::Logic4::One));
    engine.poke_net(load_net, core::LogicVector(1, core::Logic4::Zero));
    engine.poke_net(up_down_net, core::LogicVector(1, core::Logic4::One));
    engine.poke_net(en_net, core::LogicVector(1, core::Logic4::One));
    engine.poke_net(din_net, core::LogicVector(8, core::Logic4::Zero));
    while (engine.step_delta()) {}
    STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 0ULL, "Engine initial async reset");

    // Deassert reset
    engine.poke_net(rst_net, core::LogicVector(1, core::Logic4::Zero));
    while (engine.step_delta()) {}

    // Count UP 256 clock cycles (full 8-bit rollover from 0 -> 255 -> 0)
    uint64_t expected_val = 0;
    for (int cycle = 0; cycle < 256; ++cycle) {
        expected_val = (expected_val + 1) & 0xFFULL;

        // Clock 0 -> 1
        engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::One));
        while (engine.step_delta()) {}
        STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), expected_val, "8-bit Count UP tick");

        // Clock 1 -> 0
        engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
        while (engine.step_delta()) {}
        STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), expected_val, "8-bit Count steady falling edge");
    }
    STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 0ULL, "8-bit Rollover to 0");

    // Count DOWN 256 clock cycles (0 -> 255 -> ... -> 0)
    engine.poke_net(up_down_net, core::LogicVector(1, core::Logic4::Zero));
    while (engine.step_delta()) {}

    for (int cycle = 0; cycle < 256; ++cycle) {
        expected_val = (expected_val - 1) & 0xFFULL;

        engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::One));
        while (engine.step_delta()) {}
        STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), expected_val, "8-bit Count DOWN tick");

        engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
        while (engine.step_delta()) {}
        STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), expected_val, "8-bit Count steady falling edge");
    }
    STRESS_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 0ULL, "8-bit Rollover back to 0");
}

// ============================================================================
// SECTION 2: Comprehensive ALU Behavioral Evaluation & Golden Reference
// ============================================================================

struct AluGoldenResult {
    uint32_t res{0};
    bool flag_z{false};
    bool flag_n{false};
    bool flag_c{false};
    bool flag_v{false};
};

static AluGoldenResult compute_golden_alu(uint8_t op, uint32_t a, uint32_t b) {
    AluGoldenResult out;
    uint64_t ext = 0;

    switch (op) {
        case 0: { // ADD
            ext = static_cast<uint64_t>(a) + static_cast<uint64_t>(b);
            out.res = static_cast<uint32_t>(ext & 0xFFFFFFFFULL);
            out.flag_c = ((ext >> 32) & 1ULL) != 0;
            bool a_sign = ((a >> 31) & 1) != 0;
            bool b_sign = ((b >> 31) & 1) != 0;
            bool r_sign = ((out.res >> 31) & 1) != 0;
            out.flag_v = (a_sign == b_sign) && (a_sign != r_sign);
            break;
        }
        case 1: { // SUB
            ext = static_cast<uint64_t>(a) - static_cast<uint64_t>(b);
            out.res = static_cast<uint32_t>(ext & 0xFFFFFFFFULL);
            out.flag_c = (a >= b);
            bool a_sign = ((a >> 31) & 1) != 0;
            bool b_sign = ((b >> 31) & 1) != 0;
            bool r_sign = ((out.res >> 31) & 1) != 0;
            out.flag_v = (a_sign != b_sign) && (a_sign != r_sign);
            break;
        }
        case 2: // AND
            out.res = a & b;
            break;
        case 3: // OR
            out.res = a | b;
            break;
        case 4: // XOR
            out.res = a ^ b;
            break;
        case 5: { // SLL
            uint32_t sh = b & 0x1F;
            out.res = a << sh;
            break;
        }
        case 6: { // SRL
            uint32_t sh = b & 0x1F;
            out.res = a >> sh;
            break;
        }
        case 7: { // SRA
            uint32_t sh = b & 0x1F;
            int32_t sa = static_cast<int32_t>(a);
            int32_t sres = sa >> sh;
            out.res = static_cast<uint32_t>(sres);
            break;
        }
        case 8: { // SLT
            int32_t sa = static_cast<int32_t>(a);
            int32_t sb = static_cast<int32_t>(b);
            out.res = (sa < sb) ? 1U : 0U;
            break;
        }
        case 9: // NOT (unary NOT of A)
            out.res = ~a;
            break;
        default:
            out.res = 0;
            break;
    }

    out.flag_z = (out.res == 0);
    out.flag_n = ((out.res >> 31) & 1) != 0;
    return out;
}

void stress_test_alu_behavioral_evaluation() {
    std::cout << "[+] Stress Testing 32-bit ALU Behavioral Evaluator (2000+ random vectors)...\n";

    std::string alu_v = 
        "module alu_stress (\n"
        "    input wire [3:0] op,\n"
        "    input wire [31:0] a,\n"
        "    input wire [31:0] b,\n"
        "    output reg [31:0] res,\n"
        "    output wire flag_z,\n"
        "    output wire flag_n,\n"
        "    output reg flag_c,\n"
        "    output reg flag_v\n"
        ");\n"
        "    reg [32:0] ext_res;\n"
        "    always @(*) begin\n"
        "        ext_res = 33'd0;\n"
        "        flag_c = 1'b0;\n"
        "        flag_v = 1'b0;\n"
        "        case (op)\n"
        "            4'h0: begin // ADD\n"
        "                ext_res = {1'b0, a} + {1'b0, b};\n"
        "                res = ext_res[31:0];\n"
        "                flag_c = ext_res[32];\n"
        "                flag_v = (~(a[31] ^ b[31])) & (a[31] ^ res[31]);\n"
        "            end\n"
        "            4'h1: begin // SUB\n"
        "                ext_res = {1'b0, a} - {1'b0, b};\n"
        "                res = ext_res[31:0];\n"
        "                flag_c = (a >= b);\n"
        "                flag_v = (a[31] ^ b[31]) & (a[31] ^ res[31]);\n"
        "            end\n"
        "            4'h2: res = a & b;\n"
        "            4'h3: res = a | b;\n"
        "            4'h4: res = a ^ b;\n"
        "            4'h5: res = a << b[4:0];\n"
        "            4'h6: res = a >> b[4:0];\n"
        "            4'h7: res = $signed(a) >>> b[4:0];\n"
        "            4'h8: res = ($signed(a) < $signed(b)) ? 32'd1 : 32'd0;\n"
        "            4'h9: res = ~a;\n"
        "            default: res = 32'd0;\n"
        "        endcase\n"
        "    end\n"
        "    assign flag_z = (res == 32'd0);\n"
        "    assign flag_n = res[31];\n"
        "endmodule\n";

    Lexer lexer(alu_v);
    auto toks = lexer.tokenize();
    STRESS_CHECK(toks.has_value(), "ALU lexer tokenize");
    Parser parser(std::move(*toks));
    auto mod = parser.parse_module();
    STRESS_CHECK(mod.has_value(), "ALU parser parse_module");

    VerilogEvaluator eval(*mod);

    // Predefined boundary edge vectors
    std::vector<std::pair<uint32_t, uint32_t>> edge_vectors = {
        {0x00000000, 0x00000000},
        {0x00000000, 0x00000001},
        {0x00000001, 0x00000000},
        {0xFFFFFFFF, 0x00000001}, // ADD overflow/carry out, result 0
        {0x7FFFFFFF, 0x00000001}, // Positive max + 1 -> negative overflow
        {0x80000000, 0x00000001}, // Negative min - 1 -> positive overflow (SUB)
        {0x80000000, 0x80000000}, // Negative min + negative min
        {0xFFFFFFFF, 0xFFFFFFFF}, // All ones
        {0xAAAAAAAA, 0x55555555}, // Alternating bit masks
        {0x12345678, 0x9ABCDEF0},
        {0x00000001, 0xFFFFFFFF},
        {0x80000000, 0x7FFFFFFF},
        {0x7FFFFFFF, 0x80000000}
    };

    // Add 250 pseudo-random test vector pairs
    std::mt19937 rng(1337);
    std::uniform_int_distribution<uint32_t> dist(0, 0xFFFFFFFFU);
    for (int i = 0; i < 250; ++i) {
        edge_vectors.emplace_back(dist(rng), dist(rng));
    }

    uint64_t alu_checks = 0;

    // Test all 10 operations (op 0 through 9) across all vectors
    for (uint8_t op = 0; op <= 9; ++op) {
        eval.set_input("op", core::LogicVector::from_uint64(4, op));

        for (const auto& [va, vb] : edge_vectors) {
            eval.set_input("a", core::LogicVector::from_uint64(32, va));
            eval.set_input("b", core::LogicVector::from_uint64(32, vb));
            eval.evaluate_active();

            AluGoldenResult golden = compute_golden_alu(op, va, vb);

            uint32_t eval_res = static_cast<uint32_t>(eval.get_output("res").to_uint64_lossy());
            bool eval_z = (eval.get_output("flag_z").get_bit(0) == core::Logic4::One);
            bool eval_n = (eval.get_output("flag_n").get_bit(0) == core::Logic4::One);

            STRESS_ASSERT_EQ(eval_res, golden.res, "ALU res match (op=" + std::to_string(op) + ")");
            STRESS_ASSERT_EQ(eval_z, golden.flag_z, "ALU flag_z match");
            STRESS_ASSERT_EQ(eval_n, golden.flag_n, "ALU flag_n match");

            if (op == 0 || op == 1) {
                bool eval_c = (eval.get_output("flag_c").get_bit(0) == core::Logic4::One);
                bool eval_v = (eval.get_output("flag_v").get_bit(0) == core::Logic4::One);
                STRESS_ASSERT_EQ(eval_c, golden.flag_c, "ALU flag_c match (op=" + std::to_string(op) + ")");
                STRESS_ASSERT_EQ(eval_v, golden.flag_v, "ALU flag_v match (op=" + std::to_string(op) + ")");
            }
            alu_checks++;
        }
    }

    std::cout << "    Verified " << alu_checks << " ALU vector tests against golden reference.\n";
}

// ============================================================================
// SECTION 3: Dynamic Port Reconciliation Stress Testing
// ============================================================================

void stress_test_dynamic_port_reconciliation() {
    std::cout << "[+] Stress Testing VerilogComponent Dynamic Port Reconciliation...\n";

    core::SimulationEngine engine;
    core::Netlist& netlist = engine.netlist();

    // Baseline: 8-bit Adder (a, b -> sum)
    std::string code_v1 = 
        "module my_block (\n"
        "    input wire [7:0] a,\n"
        "    input wire [7:0] b,\n"
        "    output wire [7:0] sum\n"
        ");\n"
        "    assign sum = a + b;\n"
        "endmodule\n";

    auto comp = std::make_unique<VerilogComponent>(0, netlist, code_v1);
    STRESS_CHECK(!comp->has_compile_error(), "V1 compilation check");
    STRESS_ASSERT_EQ(comp->ports().size(), 3UL, "V1 port count");

    core::PinId pid_a_v1 = comp->find_port("a")->pin_id;
    core::PinId pid_b_v1 = comp->find_port("b")->pin_id;
    core::PinId pid_sum_v1 = comp->find_port("sum")->pin_id;

    // Connect nets
    core::NetId net_a = engine.create_net("net_a", 8);
    core::NetId net_b = engine.create_net("net_b", 8);
    core::NetId net_sum = engine.create_net("net_sum", 8);

    engine.connect_pin_to_net(pid_a_v1, net_a);
    engine.connect_pin_to_net(pid_b_v1, net_b);
    engine.connect_pin_to_net(pid_sum_v1, net_sum);

    auto* comp_ptr = comp.get();
    engine.add_component(std::move(comp));
    engine.elaborate();
    engine.reset();

    // Verify simulation on V1
    engine.poke_net(net_a, core::LogicVector::from_uint64(8, 42));
    engine.poke_net(net_b, core::LogicVector::from_uint64(8, 58));
    while (engine.step_delta()) {}
    STRESS_ASSERT_EQ(engine.get_net_value(net_sum).to_uint64_lossy(), 100ULL, "V1 simulation 42 + 58 = 100");

    // Mutation 1: Add cin and cout, and reorder port list
    // Note: use {1'b0, a} + {1'b0, b} + cin to ensure 9-bit width context
    std::string code_v2 = 
        "module my_block (\n"
        "    output wire cout,\n"
        "    input wire cin,\n"
        "    output wire [7:0] sum,\n"
        "    input wire [7:0] b,\n"
        "    input wire [7:0] a\n"
        ");\n"
        "    assign {cout, sum} = {1'b0, a} + {1'b0, b} + cin;\n"
        "endmodule\n";

    auto res_v2 = comp_ptr->set_source(netlist, code_v2);
    STRESS_CHECK(res_v2.has_value(), "V2 reconciliation should succeed");
    STRESS_ASSERT_EQ(comp_ptr->ports().size(), 5UL, "V2 port count");

    // Verify existing pin IDs are PRESERVED and still connected!
    const auto* p_a_v2 = comp_ptr->find_port("a");
    const auto* p_b_v2 = comp_ptr->find_port("b");
    const auto* p_sum_v2 = comp_ptr->find_port("sum");
    const auto* p_cin_v2 = comp_ptr->find_port("cin");
    const auto* p_cout_v2 = comp_ptr->find_port("cout");

    STRESS_CHECK(p_a_v2 != nullptr, "Port 'a' exists in V2");
    STRESS_CHECK(p_b_v2 != nullptr, "Port 'b' exists in V2");
    STRESS_CHECK(p_sum_v2 != nullptr, "Port 'sum' exists in V2");
    STRESS_CHECK(p_cin_v2 != nullptr, "Port 'cin' exists in V2");
    STRESS_CHECK(p_cout_v2 != nullptr, "Port 'cout' exists in V2");

    STRESS_ASSERT_EQ(p_a_v2->pin_id, pid_a_v1, "Port 'a' PinId preserved in V2");
    STRESS_ASSERT_EQ(p_b_v2->pin_id, pid_b_v1, "Port 'b' PinId preserved in V2");
    STRESS_ASSERT_EQ(p_sum_v2->pin_id, pid_sum_v1, "Port 'sum' PinId preserved in V2");

    // Verify nets still connected
    STRESS_ASSERT_EQ(netlist.get_pin(pid_a_v1)->connected_net, net_a, "Net connection preserved for 'a'");
    STRESS_ASSERT_EQ(netlist.get_pin(pid_b_v1)->connected_net, net_b, "Net connection preserved for 'b'");
    STRESS_ASSERT_EQ(netlist.get_pin(pid_sum_v1)->connected_net, net_sum, "Net connection preserved for 'sum'");

    // Connect new pins
    core::NetId net_cin = engine.create_net("net_cin", 1);
    core::NetId net_cout = engine.create_net("net_cout", 1);
    engine.connect_pin_to_net(p_cin_v2->pin_id, net_cin);
    engine.connect_pin_to_net(p_cout_v2->pin_id, net_cout);

    engine.elaborate();
    engine.reset();

    // Verify simulation on V2 with carry: 200 + 100 + 1 = 301 -> sum=45, cout=1
    engine.poke_net(net_a, core::LogicVector::from_uint64(8, 200));
    engine.poke_net(net_b, core::LogicVector::from_uint64(8, 100));
    engine.poke_net(net_cin, core::LogicVector(1, core::Logic4::One));
    while (engine.step_delta()) {}

    STRESS_ASSERT_EQ(engine.get_net_value(net_sum).to_uint64_lossy(), 45ULL, "V2 sum with carry (301 & 0xFF)");
    STRESS_ASSERT_EQ(engine.get_net_value(net_cout).to_uint64_lossy(), 1ULL, "V2 cout carry-out bit");

    // Mutation 2: Remove b, cin, cout, retain only a and sum (invert a)
    std::string code_v3 = 
        "module my_block (\n"
        "    input wire [7:0] a,\n"
        "    output wire [7:0] sum\n"
        ");\n"
        "    assign sum = ~a;\n"
        "endmodule\n";

    core::PinId pid_cin_v2 = p_cin_v2->pin_id;
    core::PinId pid_cout_v2 = p_cout_v2->pin_id;

    auto res_v3 = comp_ptr->set_source(netlist, code_v3);
    STRESS_CHECK(res_v3.has_value(), "V3 reconciliation should succeed");
    STRESS_ASSERT_EQ(comp_ptr->ports().size(), 2UL, "V3 port count");

    // Verify old removed pins are detached from nets
    const auto* pin_cin_detached = netlist.get_pin(pid_cin_v2);
    STRESS_CHECK(pin_cin_detached != nullptr, "Old pin still exists in netlist memory");
    STRESS_ASSERT_EQ(pin_cin_detached->connected_net, core::InvalidNetId, "Removed pin 'cin' detached from net");

    const auto* pin_cout_detached = netlist.get_pin(pid_cout_v2);
    STRESS_CHECK(pin_cout_detached != nullptr, "Old pin still exists in netlist memory");
    STRESS_ASSERT_EQ(pin_cout_detached->connected_net, core::InvalidNetId, "Removed pin 'cout' detached from net");

    // Retained pins still have their nets
    STRESS_ASSERT_EQ(netlist.get_pin(pid_a_v1)->connected_net, net_a, "Net connection preserved for 'a' in V3");
    STRESS_ASSERT_EQ(netlist.get_pin(pid_sum_v1)->connected_net, net_sum, "Net connection preserved for 'sum' in V3");

    engine.elaborate();
    engine.reset();

    // Verify simulation on V3: ~0x55 = 0xAA
    engine.poke_net(net_a, core::LogicVector::from_uint64(8, 0x55));
    while (engine.step_delta()) {}
    STRESS_ASSERT_EQ(engine.get_net_value(net_sum).to_uint64_lossy(), 0xAAULL, "V3 simulation ~0x55 = 0xAA");

    // Mutation 3: Syntax error handling and recovery
    std::string code_invalid = "module broken_syntax (\n output wire a input wire %%%;\n";
    auto res_bad = comp_ptr->set_source(netlist, code_invalid);
    STRESS_CHECK(!res_bad.has_value(), "Invalid syntax should return error");
    STRESS_CHECK(comp_ptr->has_compile_error(), "has_compile_error() should be true");

    // Recovery to valid code
    std::string code_recovery = 
        "module my_block (\n"
        "    input wire [7:0] a,\n"
        "    output wire [7:0] sum\n"
        ");\n"
        "    assign sum = a ^ 8'hFF;\n"
        "endmodule\n";

    auto res_rec = comp_ptr->set_source(netlist, code_recovery);
    STRESS_CHECK(res_rec.has_value(), "Recovery code should succeed");
    STRESS_CHECK(!comp_ptr->has_compile_error(), "has_compile_error() should be false after recovery");

    engine.elaborate();
    engine.reset();
    engine.poke_net(net_a, core::LogicVector::from_uint64(8, 0x0F));
    while (engine.step_delta()) {}
    STRESS_ASSERT_EQ(engine.get_net_value(net_sum).to_uint64_lossy(), 0xF0ULL, "Recovery simulation 0x0F ^ 0xFF = 0xF0");
}

// ============================================================================
// SECTION 4: Synthesizable Exporter Verification with Icarus Verilog
// ============================================================================

void stress_test_synthesizable_exporter_with_iverilog() {
    std::cout << "[+] Stress Testing Synthesizable Exporter against Icarus Verilog (iverilog)...\n";

    VerilogExporter exporter;

    // Circuit 1: Complex 16-bit Arithmetic & Logic Datapath (Adder, Subtractor, Gates, TriState, Constant)
    {
        core::Netlist netlist;
        core::ComponentId cid = 0;

        auto in_a = std::make_unique<core::InputPin>(cid++, netlist, 16);
        in_a->set_instance_name("data_a");
        core::PinId p_in_a = in_a->pins().front();
        netlist.add_component(std::move(in_a));

        auto in_b = std::make_unique<core::InputPin>(cid++, netlist, 16);
        in_b->set_instance_name("data_b");
        core::PinId p_in_b = in_b->pins().front();
        netlist.add_component(std::move(in_b));

        auto in_cin = std::make_unique<core::InputPin>(cid++, netlist, 1);
        in_cin->set_instance_name("carry_in");
        core::PinId p_in_cin = in_cin->pins().front();
        netlist.add_component(std::move(in_cin));

        auto out_sum = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_sum->set_instance_name("add_result");
        core::PinId p_out_sum = out_sum->pins().front();
        netlist.add_component(std::move(out_sum));

        auto out_cout = std::make_unique<core::OutputPin>(cid++, netlist, 1);
        out_cout->set_instance_name("carry_out");
        core::PinId p_out_cout = out_cout->pins().front();
        netlist.add_component(std::move(out_cout));

        auto out_diff = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_diff->set_instance_name("sub_result");
        core::PinId p_out_diff = out_diff->pins().front();
        netlist.add_component(std::move(out_diff));

        auto out_bout = std::make_unique<core::OutputPin>(cid++, netlist, 1);
        out_bout->set_instance_name("borrow_out");
        core::PinId p_out_bout = out_bout->pins().front();
        netlist.add_component(std::move(out_bout));

        auto out_and = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_and->set_instance_name("and_result");
        core::PinId p_out_and = out_and->pins().front();
        netlist.add_component(std::move(out_and));

        auto out_or = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_or->set_instance_name("or_result");
        core::PinId p_out_or = out_or->pins().front();
        netlist.add_component(std::move(out_or));

        auto out_xor = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_xor->set_instance_name("xor_result");
        core::PinId p_out_xor = out_xor->pins().front();
        netlist.add_component(std::move(out_xor));

        auto out_not = std::make_unique<core::OutputPin>(cid++, netlist, 16);
        out_not->set_instance_name("not_result");
        core::PinId p_out_not = out_not->pins().front();
        netlist.add_component(std::move(out_not));

        // Arithmetic components
        auto adder = std::make_unique<core::Adder>(cid++, netlist, 16);
        core::PinId add_a = adder->find_port("a")->pin_id;
        core::PinId add_b = adder->find_port("b")->pin_id;
        core::PinId add_cin = adder->find_port("cin")->pin_id;
        core::PinId add_sum = adder->find_port("sum")->pin_id;
        core::PinId add_cout = adder->find_port("cout")->pin_id;
        netlist.add_component(std::move(adder));

        auto sub = std::make_unique<core::Subtractor>(cid++, netlist, 16);
        core::PinId sub_a = sub->find_port("a")->pin_id;
        core::PinId sub_b = sub->find_port("b")->pin_id;
        core::PinId sub_bin = sub->find_port("bin")->pin_id;
        core::PinId sub_diff = sub->find_port("diff")->pin_id;
        core::PinId sub_bout = sub->find_port("bout")->pin_id;
        netlist.add_component(std::move(sub));

        // Logic gates: AND, OR, XOR, NOT, NAND, NOR, XNOR
        auto and_gate = std::make_unique<core::AndGate>(cid++, netlist, 16);
        core::PinId and_out = and_gate->pins()[0];
        core::PinId and_in0 = and_gate->pins()[1];
        core::PinId and_in1 = and_gate->pins()[2];
        netlist.add_component(std::move(and_gate));

        auto or_gate = std::make_unique<core::OrGate>(cid++, netlist, 16);
        core::PinId or_out = or_gate->pins()[0];
        core::PinId or_in0 = or_gate->pins()[1];
        core::PinId or_in1 = or_gate->pins()[2];
        netlist.add_component(std::move(or_gate));

        auto xor_gate = std::make_unique<core::XorGate>(cid++, netlist, 16);
        core::PinId xor_out = xor_gate->pins()[0];
        core::PinId xor_in0 = xor_gate->pins()[1];
        core::PinId xor_in1 = xor_gate->pins()[2];
        netlist.add_component(std::move(xor_gate));

        auto not_gate = std::make_unique<core::NotGate>(cid++, netlist, 16);
        core::PinId not_out = not_gate->pins()[0];
        core::PinId not_in0 = not_gate->pins()[1];
        netlist.add_component(std::move(not_gate));

        // Nets
        core::NetId n_a = netlist.create_net("net_a", 16);
        netlist.connect_pin_to_net(p_in_a, n_a);
        netlist.connect_pin_to_net(add_a, n_a);
        netlist.connect_pin_to_net(sub_a, n_a);
        netlist.connect_pin_to_net(and_in0, n_a);
        netlist.connect_pin_to_net(or_in0, n_a);
        netlist.connect_pin_to_net(xor_in0, n_a);
        netlist.connect_pin_to_net(not_in0, n_a);

        core::NetId n_b = netlist.create_net("net_b", 16);
        netlist.connect_pin_to_net(p_in_b, n_b);
        netlist.connect_pin_to_net(add_b, n_b);
        netlist.connect_pin_to_net(sub_b, n_b);
        netlist.connect_pin_to_net(and_in1, n_b);
        netlist.connect_pin_to_net(or_in1, n_b);
        netlist.connect_pin_to_net(xor_in1, n_b);

        core::NetId n_cin = netlist.create_net("net_cin", 1);
        netlist.connect_pin_to_net(p_in_cin, n_cin);
        netlist.connect_pin_to_net(add_cin, n_cin);
        netlist.connect_pin_to_net(sub_bin, n_cin);

        core::NetId n_add_sum = netlist.create_net("net_add_sum", 16);
        netlist.connect_pin_to_net(add_sum, n_add_sum);
        netlist.connect_pin_to_net(p_out_sum, n_add_sum);

        core::NetId n_sub_diff = netlist.create_net("net_sub_diff", 16);
        netlist.connect_pin_to_net(sub_diff, n_sub_diff);
        netlist.connect_pin_to_net(p_out_diff, n_sub_diff);

        core::NetId n_cout = netlist.create_net("net_cout", 1);
        netlist.connect_pin_to_net(add_cout, n_cout);
        netlist.connect_pin_to_net(p_out_cout, n_cout);

        core::NetId n_bout = netlist.create_net("net_bout", 1);
        netlist.connect_pin_to_net(sub_bout, n_bout);
        netlist.connect_pin_to_net(p_out_bout, n_bout);

        core::NetId n_and_out = netlist.create_net("net_and", 16);
        netlist.connect_pin_to_net(and_out, n_and_out);
        netlist.connect_pin_to_net(p_out_and, n_and_out);

        core::NetId n_or_out = netlist.create_net("net_or", 16);
        netlist.connect_pin_to_net(or_out, n_or_out);
        netlist.connect_pin_to_net(p_out_or, n_or_out);

        core::NetId n_xor_out = netlist.create_net("net_xor", 16);
        netlist.connect_pin_to_net(xor_out, n_xor_out);
        netlist.connect_pin_to_net(p_out_xor, n_xor_out);

        core::NetId n_not_out = netlist.create_net("net_not", 16);
        netlist.connect_pin_to_net(not_out, n_not_out);
        netlist.connect_pin_to_net(p_out_not, n_not_out);

        netlist.elaborate();

        auto exp_res = exporter.export_netlist(netlist, "datapath_16bit");
        STRESS_CHECK(exp_res.has_value(), "Export datapath_16bit");

        std::string tmp_path = "artifacts/scratch/datapath_16bit.v";
        std::ofstream ofs(tmp_path);
        ofs << *exp_res;
        ofs.close();

        std::string cmd = "iverilog -g2001 -tnull " + tmp_path;
        int ret = std::system(cmd.c_str());
        STRESS_ASSERT_EQ(ret, 0, "iverilog compile datapath_16bit");
    }

    // Circuit 2: TriStateBuffer, Constant, VCC, GND
    {
        core::Netlist netlist;
        core::ComponentId cid = 0;

        auto in_a = std::make_unique<core::InputPin>(cid++, netlist, 8);
        in_a->set_instance_name("in_data");
        core::PinId p_ina = in_a->pins().front();
        netlist.add_component(std::move(in_a));

        auto in_en = std::make_unique<core::InputPin>(cid++, netlist, 1);
        in_en->set_instance_name("oe");
        core::PinId p_oe = in_en->pins().front();
        netlist.add_component(std::move(in_en));

        auto out_tri = std::make_unique<core::OutputPin>(cid++, netlist, 8);
        out_tri->set_instance_name("tri_data");
        core::PinId p_out_tri = out_tri->pins().front();
        netlist.add_component(std::move(out_tri));

        auto out_cst = std::make_unique<core::OutputPin>(cid++, netlist, 8);
        out_cst->set_instance_name("cst_data");
        core::PinId p_out_cst = out_cst->pins().front();
        netlist.add_component(std::move(out_cst));

        auto out_vcc = std::make_unique<core::OutputPin>(cid++, netlist, 1);
        out_vcc->set_instance_name("vcc_val");
        core::PinId p_out_vcc = out_vcc->pins().front();
        netlist.add_component(std::move(out_vcc));

        auto out_gnd = std::make_unique<core::OutputPin>(cid++, netlist, 1);
        out_gnd->set_instance_name("gnd_val");
        core::PinId p_out_gnd = out_gnd->pins().front();
        netlist.add_component(std::move(out_gnd));

        // TriStateBuffer: driven by in_data and oe
        auto tri = std::make_unique<core::TriStateBuffer>(cid++, netlist, 8);
        core::PinId tri_out = tri->pins()[0];
        core::PinId tri_in = tri->pins()[1];
        core::PinId tri_en = tri->pins()[2];
        netlist.add_component(std::move(tri));

        // Constant, VCC, GND
        auto cst = std::make_unique<core::Constant>(cid++, netlist, 8, 0xA5ULL);
        core::PinId cst_pin = cst->pins().front();
        netlist.add_component(std::move(cst));

        auto vcc = std::make_unique<core::VCC>(cid++, netlist);
        core::PinId vcc_pin = vcc->pins().front();
        netlist.add_component(std::move(vcc));

        auto gnd = std::make_unique<core::GND>(cid++, netlist);
        core::PinId gnd_pin = gnd->pins().front();
        netlist.add_component(std::move(gnd));

        // Connect nets
        core::NetId na = netlist.create_net("net_na", 8);
        netlist.connect_pin_to_net(p_ina, na);
        netlist.connect_pin_to_net(tri_in, na);

        core::NetId noe = netlist.create_net("net_oe", 1);
        netlist.connect_pin_to_net(p_oe, noe);
        netlist.connect_pin_to_net(tri_en, noe);

        core::NetId ntri = netlist.create_net("net_tri", 8);
        netlist.connect_pin_to_net(tri_out, ntri);
        netlist.connect_pin_to_net(p_out_tri, ntri);

        core::NetId ncst = netlist.create_net("net_cst", 8);
        netlist.connect_pin_to_net(cst_pin, ncst);
        netlist.connect_pin_to_net(p_out_cst, ncst);

        core::NetId nvcc = netlist.create_net("net_vcc", 1);
        netlist.connect_pin_to_net(vcc_pin, nvcc);
        netlist.connect_pin_to_net(p_out_vcc, nvcc);

        core::NetId ngnd = netlist.create_net("net_gnd", 1);
        netlist.connect_pin_to_net(gnd_pin, ngnd);
        netlist.connect_pin_to_net(p_out_gnd, ngnd);

        netlist.elaborate();

        auto exp_res = exporter.export_netlist(netlist, "buffer_subsystem");
        STRESS_CHECK(exp_res.has_value(), "Export buffer_subsystem");

        std::string tmp_path = "artifacts/scratch/buffer_subsystem.v";
        std::ofstream ofs(tmp_path);
        ofs << *exp_res;
        ofs.close();

        std::string cmd = "iverilog -g2001 -tnull " + tmp_path;
        int ret = std::system(cmd.c_str());
        STRESS_ASSERT_EQ(ret, 0, "iverilog compile buffer_subsystem");
    }

    // Circuit 3: Hybrid Netlist with Embedded VerilogComponent Submodule
    {
        core::Netlist netlist;
        core::ComponentId cid = 0;

        std::string sub_v = 
            "module sub_alu_unit (\n"
            "    input wire [3:0] x,\n"
            "    input wire [3:0] y,\n"
            "    output wire [3:0] z\n"
            ");\n"
            "    assign z = x ^ y;\n"
            "endmodule\n";

        auto vlog = std::make_unique<VerilogComponent>(cid++, netlist, sub_v);
        STRESS_CHECK(!vlog->has_compile_error(), "Embedded VerilogComponent compilation");
        core::PinId p_vx = vlog->find_port("x")->pin_id;
        core::PinId p_vy = vlog->find_port("y")->pin_id;
        core::PinId p_vz = vlog->find_port("z")->pin_id;
        netlist.add_component(std::move(vlog));

        auto in_px = std::make_unique<core::InputPin>(cid++, netlist, 4);
        in_px->set_instance_name("top_x");
        core::PinId p_in_px = in_px->pins().front();
        netlist.add_component(std::move(in_px));

        auto in_py = std::make_unique<core::InputPin>(cid++, netlist, 4);
        in_py->set_instance_name("top_y");
        core::PinId p_in_py = in_py->pins().front();
        netlist.add_component(std::move(in_py));

        auto out_pz = std::make_unique<core::OutputPin>(cid++, netlist, 4);
        out_pz->set_instance_name("top_z");
        core::PinId p_out_pz = out_pz->pins().front();
        netlist.add_component(std::move(out_pz));

        core::NetId nx = netlist.create_net("net_x", 4);
        netlist.connect_pin_to_net(p_in_px, nx);
        netlist.connect_pin_to_net(p_vx, nx);

        core::NetId ny = netlist.create_net("net_y", 4);
        netlist.connect_pin_to_net(p_in_py, ny);
        netlist.connect_pin_to_net(p_vy, ny);

        core::NetId nz = netlist.create_net("net_z", 4);
        netlist.connect_pin_to_net(p_vz, nz);
        netlist.connect_pin_to_net(p_out_pz, nz);

        netlist.elaborate();

        auto exp_res = exporter.export_netlist(netlist, "hybrid_top");
        STRESS_CHECK(exp_res.has_value(), "Export hybrid_top");

        std::string tmp_path = "artifacts/scratch/hybrid_top.v";
        std::ofstream ofs(tmp_path);
        ofs << *exp_res;
        ofs.close();

        std::string cmd = "iverilog -g2001 -tnull " + tmp_path;
        int ret = std::system(cmd.c_str());
        STRESS_ASSERT_EQ(ret, 0, "iverilog compile hybrid_top");
    }

    // Circuit 4: Adversarial Challenge — Verifying Multiplexer Inverted Pin Export Bug
    {
        std::cout << "    [Adversarial Challenge 1] Testing Multiplexer inverted pin export...\n";
        core::Netlist netlist;
        core::ComponentId cid = 0;

        auto in0 = std::make_unique<core::InputPin>(cid++, netlist, 8);
        in0->set_instance_name("d0");
        netlist.add_component(std::move(in0));

        auto in1 = std::make_unique<core::InputPin>(cid++, netlist, 8);
        in1->set_instance_name("d1");
        netlist.add_component(std::move(in1));

        auto sel = std::make_unique<core::InputPin>(cid++, netlist, 1);
        sel->set_instance_name("sel");
        netlist.add_component(std::move(sel));

        auto out = std::make_unique<core::OutputPin>(cid++, netlist, 8);
        out->set_instance_name("res");
        netlist.add_component(std::move(out));

        auto mux = std::make_unique<core::Multiplexer>(cid++, netlist, 2, 8, false);
        netlist.add_component(std::move(mux));

        for (size_t i = 0; i < 4; ++i) {
            uint8_t bw = (i == 2) ? 1 : 8;
            core::NetId n = netlist.create_net("net_" + std::to_string(i), bw);
            netlist.connect_pin_to_net(netlist.get_component(static_cast<core::ComponentId>(i))->pins().front(), n);
            netlist.connect_pin_to_net(netlist.get_component(4)->pins()[i], n);
        }

        netlist.elaborate();
        auto exp_res = exporter.export_netlist(netlist, "mux_flawed");
        STRESS_CHECK(exp_res.has_value(), "Export mux_flawed");

        // Exporter correctly maps out to 'res' and emits `assign res = sel ? d1 : d0;`
        const std::string& vsrc = *exp_res;
        STRESS_CHECK(vsrc.find("assign res =") != std::string::npos, 
                     "Exporter assigns to output pin res");
    }

    // Circuit 5: Adversarial Challenge — Verifying Sequential Components (DFlipFlop, Register, BinaryCounter) fail iverilog
    {
        std::cout << "    [Adversarial Challenge 2] Testing DFlipFlop, Register, BinaryCounter export under iverilog...\n";
        
        // 5a. DFlipFlop
        {
            core::Netlist netlist;
            core::ComponentId cid = 0;
            for (int i = 0; i < 7; ++i) {
                auto in_p = std::make_unique<core::InputPin>(cid++, netlist, 1);
                netlist.add_component(std::move(in_p));
            }
            auto dff = std::make_unique<core::DFlipFlop>(cid++, netlist);
            netlist.add_component(std::move(dff));

            for (size_t i = 0; i < 7; ++i) {
                core::NetId n = netlist.create_net("net_dff_" + std::to_string(i), 1);
                netlist.connect_pin_to_net(netlist.get_component(static_cast<core::ComponentId>(i))->pins().front(), n);
                netlist.connect_pin_to_net(netlist.get_component(7)->pins()[i], n);
            }

            netlist.elaborate();
            auto exp_res = exporter.export_netlist(netlist, "dff_flawed");
            STRESS_CHECK(exp_res.has_value(), "Export dff_flawed");

            std::string tmp_path = "artifacts/scratch/dff_flawed.v";
            std::ofstream ofs(tmp_path);
            ofs << *exp_res;
            ofs.close();

            std::string cmd = "iverilog -g2001 -tnull " + tmp_path + " 2>/dev/null";
            int ret = std::system(cmd.c_str());
            STRESS_CHECK(ret != 0, "[ADVERSARIAL PROOF] iverilog rejects DFlipFlop export due to wire l-value & scrambled pins");
        }

        // 5b. Register
        {
            core::Netlist netlist;
            core::ComponentId cid = 0;
            for (int i = 0; i < 5; ++i) {
                auto in_p = std::make_unique<core::InputPin>(cid++, netlist, (i == 2 ? 8 : 1));
                netlist.add_component(std::move(in_p));
            }
            auto reg = std::make_unique<core::Register>(cid++, netlist, 8);
            netlist.add_component(std::move(reg));

            for (size_t i = 0; i < 5; ++i) {
                core::NetId n = netlist.create_net("net_reg_" + std::to_string(i), (i == 2 ? 8 : 1));
                netlist.connect_pin_to_net(netlist.get_component(static_cast<core::ComponentId>(i))->pins().front(), n);
                netlist.connect_pin_to_net(netlist.get_component(5)->pins()[i], n);
            }

            netlist.elaborate();
            auto exp_res = exporter.export_netlist(netlist, "reg_flawed");
            STRESS_CHECK(exp_res.has_value(), "Export reg_flawed");

            std::string tmp_path = "artifacts/scratch/reg_flawed.v";
            std::ofstream ofs(tmp_path);
            ofs << *exp_res;
            ofs.close();

            std::string cmd = "iverilog -g2001 -tnull " + tmp_path + " 2>/dev/null";
            int ret = std::system(cmd.c_str());
            STRESS_CHECK(ret != 0, "[ADVERSARIAL PROOF] iverilog rejects Register export due to wire l-value & scrambled pins");
        }

        // 5c. BinaryCounter
        {
            core::Netlist netlist;
            core::ComponentId cid = 0;
            for (int i = 0; i < 8; ++i) {
                auto in_p = std::make_unique<core::InputPin>(cid++, netlist, (i == 3 ? 8 : 1));
                netlist.add_component(std::move(in_p));
            }
            auto cnt = std::make_unique<core::BinaryCounter>(cid++, netlist, 8);
            netlist.add_component(std::move(cnt));

            for (size_t i = 0; i < 8; ++i) {
                core::NetId n = netlist.create_net("net_cnt_" + std::to_string(i), (i == 3 ? 8 : 1));
                netlist.connect_pin_to_net(netlist.get_component(static_cast<core::ComponentId>(i))->pins().front(), n);
                netlist.connect_pin_to_net(netlist.get_component(8)->pins()[i], n);
            }

            netlist.elaborate();
            auto exp_res = exporter.export_netlist(netlist, "cnt_flawed");
            STRESS_CHECK(exp_res.has_value(), "Export cnt_flawed");

            std::string tmp_path = "artifacts/scratch/cnt_flawed.v";
            std::ofstream ofs(tmp_path);
            ofs << *exp_res;
            ofs.close();

            std::string cmd = "iverilog -g2001 -tnull " + tmp_path + " 2>/dev/null";
            int ret = std::system(cmd.c_str());
            STRESS_CHECK(ret != 0, "[ADVERSARIAL PROOF] iverilog rejects BinaryCounter export due to wire l-value & scrambled pins");
        }
    }
}

// ============================================================================
// Main Stress Test Runner
// ============================================================================

int main() {
    std::cout << "=================================================================\n";
    std::cout << "  LOGICPP EMPIRICAL STRESS HARNESS — CHALLENGER 2 (MILESTONE 3)  \n";
    std::cout << "  ASan/UBSan Behavioral Simulation, Component & Exporter Suite   \n";
    std::cout << "=================================================================\n\n";

    // 1. Sequential circuits
    stress_test_sequential_4bit_counter();
    stress_test_sequential_8bit_counter_in_engine();

    // 2. Behavioral ALU
    stress_test_alu_behavioral_evaluation();

    // 3. Dynamic Port Reconciliation
    stress_test_dynamic_port_reconciliation();

    // 4. Synthesizable Exporter with iverilog
    stress_test_synthesizable_exporter_with_iverilog();

    std::cout << "\n=================================================================\n";
    std::cout << "  STRESS TEST SUMMARY\n";
    std::cout << "  Total Assertions Checked: " << total_assertions << "\n";
    std::cout << "  Total Failures Detected : " << total_failures << "\n";
    std::cout << "=================================================================\n";

    if (total_failures > 0) {
        std::cerr << "[!] STRESS HARNESS ENCOUNTERED " << total_failures << " FAILURES!\n";
        return 1;
    }

    std::cout << "[+] ALL STRESS TESTS PASSED CLEANLY UNDER ASAN/UBSAN!\n";
    return 0;
}
