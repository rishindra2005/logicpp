#include "test_framework.hpp"
#include "logicpp/verilog.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/sequential.hpp"
#include <fstream>
#include <cstdlib>

using namespace logicpp;
using namespace logicpp::verilog;

// ============================================================================
// 1. Lexer Unit Tests
// ============================================================================
void test_lexer_keywords_and_identifiers() {
    std::string src = "module my_mod (input wire clk, output reg [3:0] q); \\escaped[0] $signed $finish endmodule";
    Lexer lexer(src);
    auto res = lexer.tokenize();
    TEST_ASSERT(res.has_value());

    const auto& toks = *res;
    TEST_ASSERT_EQ(toks[0].kind, TokenKind::Kw_module);
    TEST_ASSERT_EQ(toks[1].kind, TokenKind::Identifier);
    TEST_ASSERT_EQ(toks[1].text, "my_mod");
    TEST_ASSERT_EQ(toks[2].kind, TokenKind::LParen);
    TEST_ASSERT_EQ(toks[3].kind, TokenKind::Kw_input);
    TEST_ASSERT_EQ(toks[4].kind, TokenKind::Kw_wire);
    TEST_ASSERT_EQ(toks[5].kind, TokenKind::Identifier);
    TEST_ASSERT_EQ(toks[5].text, "clk");
    TEST_ASSERT_EQ(toks[6].kind, TokenKind::Comma);
    TEST_ASSERT_EQ(toks[7].kind, TokenKind::Kw_output);
    TEST_ASSERT_EQ(toks[8].kind, TokenKind::Kw_reg);
    TEST_ASSERT_EQ(toks[9].kind, TokenKind::LBracket);
    TEST_ASSERT_EQ(toks[10].kind, TokenKind::NumberLiteral);
    TEST_ASSERT_EQ(toks[11].kind, TokenKind::Colon);
    TEST_ASSERT_EQ(toks[12].kind, TokenKind::NumberLiteral);
    TEST_ASSERT_EQ(toks[13].kind, TokenKind::RBracket);
    TEST_ASSERT_EQ(toks[14].kind, TokenKind::Identifier);
    TEST_ASSERT_EQ(toks[14].text, "q");
    TEST_ASSERT_EQ(toks[15].kind, TokenKind::RParen);
    TEST_ASSERT_EQ(toks[16].kind, TokenKind::Semicolon);
    TEST_ASSERT_EQ(toks[17].kind, TokenKind::Identifier);
    TEST_ASSERT_EQ(toks[17].text, "escaped[0]");
    TEST_ASSERT_EQ(toks[18].kind, TokenKind::SystemIdentifier);
    TEST_ASSERT_EQ(toks[18].text, "$signed");
    TEST_ASSERT_EQ(toks[19].kind, TokenKind::SystemIdentifier);
    TEST_ASSERT_EQ(toks[19].text, "$finish");
    TEST_ASSERT_EQ(toks[20].kind, TokenKind::Kw_endmodule);
}

void test_lexer_numbers_and_extensions() {
    std::string src = "42 4'b1010 8'hFF 8'bx0 8'bz1 8'b0x 'b11";
    Lexer lexer(src);
    auto res = lexer.tokenize();
    TEST_ASSERT(res.has_value());

    const auto& toks = *res;
    // 42: unsized decimal -> width 32, value 42
    TEST_ASSERT_EQ(toks[0].kind, TokenKind::NumberLiteral);
    TEST_ASSERT_EQ(toks[0].bit_width, 32);
    TEST_ASSERT_EQ(toks[0].parsed_value.to_uint64_lossy(), 42ULL);

    // 4'b1010 -> 4-bit, value 10
    TEST_ASSERT_EQ(toks[1].kind, TokenKind::NumberLiteral);
    TEST_ASSERT_EQ(toks[1].bit_width, 4);
    TEST_ASSERT_EQ(toks[1].parsed_value.to_uint64_lossy(), 10ULL);

    // 8'hFF -> 8-bit, value 255
    TEST_ASSERT_EQ(toks[2].kind, TokenKind::NumberLiteral);
    TEST_ASSERT_EQ(toks[2].bit_width, 8);
    TEST_ASSERT_EQ(toks[2].parsed_value.to_uint64_lossy(), 255ULL);

    // 8'bx0 -> upper 6 bits filled with X (Edge case 1)
    TEST_ASSERT_EQ(toks[3].bit_width, 8);
    TEST_ASSERT_EQ(toks[3].parsed_value.get_bit(0), core::Logic4::Zero);
    for (uint8_t i = 1; i < 8; ++i) {
        TEST_ASSERT_EQ(toks[3].parsed_value.get_bit(i), core::Logic4::X);
    }

    // 8'bz1 -> upper 6 bits filled with Z (Edge case 2)
    TEST_ASSERT_EQ(toks[4].bit_width, 8);
    TEST_ASSERT_EQ(toks[4].parsed_value.get_bit(0), core::Logic4::One);
    for (uint8_t i = 1; i < 8; ++i) {
        TEST_ASSERT_EQ(toks[4].parsed_value.get_bit(i), core::Logic4::Z);
    }

    // 8'b0x -> upper 6 bits zero-extended, not X-extended (Edge case 3)
    TEST_ASSERT_EQ(toks[5].bit_width, 8);
    TEST_ASSERT_EQ(toks[5].parsed_value.get_bit(0), core::Logic4::X);
    for (uint8_t i = 1; i < 8; ++i) {
        TEST_ASSERT_EQ(toks[5].parsed_value.get_bit(i), core::Logic4::Zero);
    }
}

void test_lexer_operators_and_comments() {
    std::string src = "// Line comment\n"
                      "/* Block comment */\n"
                      "+ - * / % ** ~ & | ^ ~^ ^~ ! && || < <= > >= == != === !== << >> <<< >>> ? : +: -: =";
    Lexer lexer(src);
    auto res = lexer.tokenize();
    TEST_ASSERT(res.has_value());

    const auto& toks = *res;
    size_t idx = 0;
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Plus);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Minus);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Star);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Slash);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Percent);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Power);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Tilde);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Ampersand);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Pipe);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Caret);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::TildeCaret);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::CaretTilde);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Exclamation);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Ampersand2);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Pipe2);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::LessThan);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::LessEqual);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::GreaterThan);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::GreaterEqual);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Equal2);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ExclamationEqual);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Equal3);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ExclamationEqual2);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ShiftLeft);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ShiftRight);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ArithShiftLeft);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::ArithShiftRight);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Question);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Colon);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::IndexedPlusColon);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::IndexedMinusColon);
    TEST_ASSERT_EQ(toks[idx++].kind, TokenKind::Assign);
}

// ============================================================================
// 2. Parser Unit Tests
// ============================================================================
void test_parser_module_and_declarations() {
    std::string src = "module test_mod #(\n"
                      "    parameter WIDTH = 8\n"
                      ") (\n"
                      "    input wire clk,\n"
                      "    input wire rst,\n"
                      "    input wire [WIDTH-1:0] data_in,\n"
                      "    output reg [WIDTH-1:0] data_out\n"
                      ");\n"
                      "    wire [WIDTH-1:0] internal_wire;\n"
                      "    reg [7:0] mem [0:255];\n"
                      "    assign internal_wire = data_in;\n"
                      "endmodule";

    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto file_res = parser.parse_source_file();
    TEST_ASSERT(file_res.has_value());
    TEST_ASSERT_EQ(file_res->modules.size(), 1);

    const auto& mod = file_res->modules.front();
    TEST_ASSERT_EQ(mod.name, "test_mod");
    TEST_ASSERT_EQ(mod.parameters.size(), 1);
    TEST_ASSERT_EQ(mod.parameters[0].name, "WIDTH");

    TEST_ASSERT_EQ(mod.ports.size(), 4);
    TEST_ASSERT_EQ(mod.ports[0].name, "clk");
    TEST_ASSERT_EQ(mod.ports[0].direction, ast::PortDirection::Input);
    TEST_ASSERT(!mod.ports[0].is_reg);

    TEST_ASSERT_EQ(mod.ports[3].name, "data_out");
    TEST_ASSERT_EQ(mod.ports[3].direction, ast::PortDirection::Output);
    TEST_ASSERT(mod.ports[3].is_reg);

    TEST_ASSERT_EQ(mod.continuous_assigns.size(), 1);
}

void test_parser_procedural_always_and_case() {
    std::string src = "module mux4 (\n"
                      "    input wire [1:0] sel,\n"
                      "    input wire [7:0] a, b, c, d,\n"
                      "    output reg [7:0] out\n"
                      ");\n"
                      "    always @* begin\n"
                      "        case (sel)\n"
                      "            2'b00: out = a;\n"
                      "            2'b01: out = b;\n"
                      "            2'b10: out = c;\n"
                      "            default: out = d;\n"
                      "        endcase\n"
                      "    end\n"
                      "endmodule";

    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto file_res = parser.parse_source_file();
    TEST_ASSERT(file_res.has_value());

    const auto& mod = file_res->modules.front();
    TEST_ASSERT_EQ(mod.always_blocks.size(), 1);
    TEST_ASSERT_EQ(mod.always_blocks[0].sensitivity.kind, ast::SensitivityKind::Star);

    const auto& stmt = *mod.always_blocks[0].body;
    TEST_ASSERT(std::holds_alternative<ast::SeqBlockStmt>(stmt.node));
    const auto& seq = std::get<ast::SeqBlockStmt>(stmt.node);
    TEST_ASSERT_EQ(seq.statements.size(), 1);
    TEST_ASSERT(std::holds_alternative<ast::CaseStmt>(seq.statements[0]->node));
    const auto& case_stmt = std::get<ast::CaseStmt>(seq.statements[0]->node);
    TEST_ASSERT_EQ(case_stmt.items.size(), 4);
    TEST_ASSERT(case_stmt.items[3].is_default);
}

void test_parser_operator_precedence() {
    // Test: 1 & 2 == 2 -> (1 & (2 == 2))
    std::string src = "module expr_test(output wire out); assign out = 1 & 2 == 2; endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    const auto& assign = mod_res->continuous_assigns.front();
    TEST_ASSERT(std::holds_alternative<ast::BinaryExpr>(assign.rhs->node));
    const auto& root_bin = std::get<ast::BinaryExpr>(assign.rhs->node);
    // & should be root binary operator because == has higher precedence
    TEST_ASSERT_EQ(root_bin.op, ast::BinaryOp::BitAnd);
    TEST_ASSERT(std::holds_alternative<ast::BinaryExpr>(root_bin.right->node));
    const auto& right_bin = std::get<ast::BinaryExpr>(root_bin.right->node);
    TEST_ASSERT_EQ(right_bin.op, ast::BinaryOp::Equal);
}

// ============================================================================
// 3. Evaluator Unit Tests
// ============================================================================
void test_evaluator_alu_behavioral() {
    std::string alu_v = "module alu_behavioral (\n"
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
                        "            default: res = 32'd0;\n"
                        "        endcase\n"
                        "    end\n"
                        "    assign flag_z = (res == 32'd0);\n"
                        "    assign flag_n = res[31];\n"
                        "endmodule";

    Lexer lexer(alu_v);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto mod = parser.parse_module();
    TEST_ASSERT(mod.has_value());

    VerilogEvaluator eval(*mod);

    // 1. Test ADD: 15 + 27 = 42
    eval.set_input("op", core::LogicVector::from_uint64(4, 0)); // ADD
    eval.set_input("a", core::LogicVector::from_uint64(32, 15));
    eval.set_input("b", core::LogicVector::from_uint64(32, 27));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("res").to_uint64_lossy(), 42ULL);
    TEST_ASSERT_EQ(eval.get_output("flag_z").get_bit(0), core::Logic4::Zero);
    TEST_ASSERT_EQ(eval.get_output("flag_c").get_bit(0), core::Logic4::Zero);

    // 2. Test SUB: 50 - 50 = 0 (Flag Z should be 1)
    eval.set_input("op", core::LogicVector::from_uint64(4, 1)); // SUB
    eval.set_input("a", core::LogicVector::from_uint64(32, 50));
    eval.set_input("b", core::LogicVector::from_uint64(32, 50));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("res").to_uint64_lossy(), 0ULL);
    TEST_ASSERT_EQ(eval.get_output("flag_z").get_bit(0), core::Logic4::One);

    // 3. Test XOR: 0xAAAA5555 ^ 0xFFFF0000 = 0x55555555
    eval.set_input("op", core::LogicVector::from_uint64(4, 4)); // XOR
    eval.set_input("a", core::LogicVector::from_uint64(32, 0xAAAA5555ULL));
    eval.set_input("b", core::LogicVector::from_uint64(32, 0xFFFF0000ULL));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("res").to_uint64_lossy(), 0x55555555ULL);

    // 4. Test SLL: 1 << 4 = 16
    eval.set_input("op", core::LogicVector::from_uint64(4, 5)); // SLL
    eval.set_input("a", core::LogicVector::from_uint64(32, 1));
    eval.set_input("b", core::LogicVector::from_uint64(32, 4));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("res").to_uint64_lossy(), 16ULL);
}

void test_evaluator_sequential_counter() {
    std::string cnt_v = "module counter_4bit (\n"
                        "    input wire clk,\n"
                        "    input wire rst,\n"
                        "    input wire en,\n"
                        "    output reg [3:0] count\n"
                        ");\n"
                        "    always @(posedge clk or posedge rst) begin\n"
                        "        if (rst) begin\n"
                        "            count <= 4'b0000;\n"
                        "        end else if (en) begin\n"
                        "            count <= count + 1'b1;\n"
                        "        end\n"
                        "    end\n"
                        "endmodule";

    Lexer lexer(cnt_v);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto mod = parser.parse_module();
    TEST_ASSERT(mod.has_value());

    VerilogEvaluator eval(*mod);

    // Apply Reset
    eval.set_input("rst", core::LogicVector(1, core::Logic4::One));
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.set_input("en", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();
    TEST_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 0ULL);

    // Deassert Reset
    eval.set_input("rst", core::LogicVector(1, core::Logic4::Zero));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();

    // Pulse clock posedge 1
    eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();
    TEST_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 1ULL);

    // Clock to low
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();

    // Pulse clock posedge 2
    eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active();
    eval.commit_nba();
    eval.latch_previous_values();
    TEST_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 2ULL);

    // Pulse clock posedge 3
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
    eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active(); eval.commit_nba(); eval.latch_previous_values();
    TEST_ASSERT_EQ(eval.get_output("count").to_uint64_lossy(), 3ULL);
}

void test_evaluator_delta_nba_swap() {
    std::string swap_v = "module swap_test (\n"
                         "    input wire clk,\n"
                         "    output reg [7:0] a,\n"
                         "    output reg [7:0] b\n"
                         ");\n"
                         "    initial begin\n"
                         "        a = 8'd10;\n"
                         "        b = 8'd20;\n"
                         "    end\n"
                         "    always @(posedge clk) begin\n"
                         "        a <= b;\n"
                         "        b <= a;\n"
                         "    end\n"
                         "endmodule";

    Lexer lexer(swap_v);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());

    Parser parser(std::move(*toks));
    auto mod = parser.parse_module();
    TEST_ASSERT(mod.has_value());

    VerilogEvaluator eval(*mod);
    TEST_ASSERT_EQ(eval.get_output("a").to_uint64_lossy(), 10ULL);
    TEST_ASSERT_EQ(eval.get_output("b").to_uint64_lossy(), 20ULL);

    // Trigger posedge clk
    eval.set_input("clk", core::LogicVector(1, core::Logic4::Zero));
    eval.latch_previous_values();

    eval.set_input("clk", core::LogicVector(1, core::Logic4::One));
    eval.evaluate_active();
    // Before commit, values are NOT swapped yet
    TEST_ASSERT_EQ(eval.get_output("a").to_uint64_lossy(), 10ULL);
    TEST_ASSERT_EQ(eval.get_output("b").to_uint64_lossy(), 20ULL);

    eval.commit_nba();
    // After NBA commit, values are cleanly swapped simultaneously without race conditions
    TEST_ASSERT_EQ(eval.get_output("a").to_uint64_lossy(), 20ULL);
    TEST_ASSERT_EQ(eval.get_output("b").to_uint64_lossy(), 10ULL);
}

// ============================================================================
// 4. VerilogComponent & Dynamic Reconciliation Tests
// ============================================================================
void test_verilog_component_in_netlist() {
    core::SimulationEngine engine;

    // Create VerilogComponent with counter
    std::string vcode = "module counter_4bit (\n"
                        "    input wire clk,\n"
                        "    input wire rst,\n"
                        "    input wire en,\n"
                        "    output reg [3:0] count\n"
                        ");\n"
                        "    always @(posedge clk or posedge rst) begin\n"
                        "        if (rst) count <= 4'b0000;\n"
                        "        else if (en) count <= count + 1'b1;\n"
                        "    end\n"
                        "endmodule";

    auto vlog = std::make_unique<VerilogComponent>(0, engine.netlist(), vcode);
    TEST_ASSERT(!vlog->has_compile_error());
    TEST_ASSERT_EQ(vlog->ports().size(), 4);
    auto* vlog_ptr = vlog.get();

    core::NetId clk_net = engine.create_net("clk_net", 1);
    core::NetId rst_net = engine.create_net("rst_net", 1);
    core::NetId en_net = engine.create_net("en_net", 1);
    core::NetId count_net = engine.create_net("count_net", 4);

    engine.connect_pin_to_net(vlog_ptr->find_port("clk")->pin_id, clk_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("rst")->pin_id, rst_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("en")->pin_id, en_net);
    engine.connect_pin_to_net(vlog_ptr->find_port("count")->pin_id, count_net);

    engine.add_component(std::move(vlog));
    engine.elaborate();

    engine.reset();

    // Enable = 1
    engine.poke_net(en_net, core::LogicVector(1, core::Logic4::One));
    // Reset counter
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
    engine.poke_net(rst_net, core::LogicVector(1, core::Logic4::One));
    while (engine.step_delta()) {}
    engine.poke_net(rst_net, core::LogicVector(1, core::Logic4::Zero));
    while (engine.step_delta()) {}

    TEST_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 0ULL);

    // Clock pulse 1: 0 -> 1 -> 0
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::One));
    while (engine.step_delta()) {}
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
    while (engine.step_delta()) {}

    TEST_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 1ULL);

    // Clock pulse 2: 1 -> 2
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::One));
    while (engine.step_delta()) {}
    engine.poke_net(clk_net, core::LogicVector(1, core::Logic4::Zero));
    while (engine.step_delta()) {}

    TEST_ASSERT_EQ(engine.get_net_value(count_net).to_uint64_lossy(), 2ULL);
}

void test_verilog_component_port_reconciliation() {
    core::Netlist netlist;

    std::string code1 = "module adder(input wire [7:0] a, input wire [7:0] b, output wire [7:0] sum);\n"
                        "assign sum = a + b;\n"
                        "endmodule";

    auto vlog = std::make_unique<VerilogComponent>(1, netlist, code1);
    TEST_ASSERT(!vlog->has_compile_error());
    TEST_ASSERT_EQ(vlog->ports().size(), 3);
    core::PinId old_sum_pin = vlog->ports()[2].pin_id;

    // Connect sum pin to a net
    core::NetId net_sum = netlist.create_net("sum_net", 8);
    netlist.connect_pin_to_net(old_sum_pin, net_sum);

    // Recompile with an extra carry out port and different input order
    std::string code2 = "module adder(input wire [7:0] b, input wire [7:0] a, output wire cout, output wire [7:0] sum);\n"
                        "assign {cout, sum} = a + b;\n"
                        "endmodule";

    auto res = vlog->set_source(netlist, code2);
    TEST_ASSERT(res.has_value());
    TEST_ASSERT_EQ(vlog->ports().size(), 4);

    // The 'sum' port pin ID should be preserved
    const auto* sum_port = vlog->find_port("sum");
    TEST_ASSERT(sum_port != nullptr);
    TEST_ASSERT_EQ(sum_port->pin_id, old_sum_pin);

    // Connection to net_sum should still be intact!
    const auto* sum_pin = netlist.get_pin(old_sum_pin);
    TEST_ASSERT(sum_pin != nullptr);
    TEST_ASSERT_EQ(sum_pin->connected_net, net_sum);
}

// ============================================================================
// 5. Exporter & Importer Tests
// ============================================================================
void test_verilog_exporter_and_iverilog() {
    core::Netlist netlist;

    // Build schematic with 8-bit Adder
    core::ComponentId comp_id = 1;
    auto in_a = std::make_unique<core::InputPin>(comp_id++, netlist, 8);
    in_a->set_instance_name("in_a");
    core::PinId in_a_pin = in_a->pins().front();
    netlist.add_component(std::move(in_a));

    auto in_b = std::make_unique<core::InputPin>(comp_id++, netlist, 8);
    in_b->set_instance_name("in_b");
    core::PinId in_b_pin = in_b->pins().front();
    netlist.add_component(std::move(in_b));

    auto in_cin = std::make_unique<core::InputPin>(comp_id++, netlist, 1);
    in_cin->set_instance_name("cin");
    core::PinId cin_pin = in_cin->pins().front();
    netlist.add_component(std::move(in_cin));

    auto out_sum = std::make_unique<core::OutputPin>(comp_id++, netlist, 8);
    out_sum->set_instance_name("sum");
    core::PinId sum_pin = out_sum->pins().front();
    netlist.add_component(std::move(out_sum));

    auto out_cout = std::make_unique<core::OutputPin>(comp_id++, netlist, 1);
    out_cout->set_instance_name("cout");
    core::PinId cout_pin = out_cout->pins().front();
    netlist.add_component(std::move(out_cout));

    auto adder = std::make_unique<core::Adder>(comp_id++, netlist, 8);
    core::PinId add_a = adder->find_port("a")->pin_id;
    core::PinId add_b = adder->find_port("b")->pin_id;
    core::PinId add_cin = adder->find_port("cin")->pin_id;
    core::PinId add_sum = adder->find_port("sum")->pin_id;
    core::PinId add_cout = adder->find_port("cout")->pin_id;
    netlist.add_component(std::move(adder));

    // Connect nets
    core::NetId na = netlist.create_net("net_a", 8);
    netlist.connect_pin_to_net(in_a_pin, na);
    netlist.connect_pin_to_net(add_a, na);

    core::NetId nb = netlist.create_net("net_b", 8);
    netlist.connect_pin_to_net(in_b_pin, nb);
    netlist.connect_pin_to_net(add_b, nb);

    core::NetId ncin = netlist.create_net("net_cin", 1);
    netlist.connect_pin_to_net(cin_pin, ncin);
    netlist.connect_pin_to_net(add_cin, ncin);

    core::NetId nsum = netlist.create_net("net_sum", 8);
    netlist.connect_pin_to_net(sum_pin, nsum);
    netlist.connect_pin_to_net(add_sum, nsum);

    core::NetId ncout = netlist.create_net("net_cout", 1);
    netlist.connect_pin_to_net(cout_pin, ncout);
    netlist.connect_pin_to_net(add_cout, ncout);

    netlist.elaborate();

    VerilogExporter exporter;
    auto exp_res = exporter.export_netlist(netlist, "full_adder_8bit");
    TEST_ASSERT(exp_res.has_value());

    const std::string& v_code = *exp_res;
    TEST_ASSERT(v_code.find("module full_adder_8bit") != std::string::npos);
    TEST_ASSERT(v_code.find("input wire [7:0] in_a") != std::string::npos);
    TEST_ASSERT(v_code.find("output wire [7:0] sum") != std::string::npos);
    TEST_ASSERT(v_code.find("assign {cout, sum} = in_a + in_b + cin;") != std::string::npos);

    // Verify with iverilog
    std::string tmp_file = "/tmp/test_exported_adder.v";
    std::ofstream ofs(tmp_file);
    ofs << v_code;
    ofs.close();

    std::string cmd = "iverilog -g2001 -tnull " + tmp_file;
    int ret = std::system(cmd.c_str());
    TEST_ASSERT_EQ(ret, 0);
    std::remove(tmp_file.c_str());
}

void test_verilog_importer() {
    std::string vcode = "module counter_4bit (\n"
                        "    input wire clk,\n"
                        "    input wire rst,\n"
                        "    input wire en,\n"
                        "    output reg [3:0] count\n"
                        ");\n"
                        "    always @(posedge clk or posedge rst) begin\n"
                        "        if (rst) count <= 4'b0000;\n"
                        "        else if (en) count <= count + 1'b1;\n"
                        "    end\n"
                        "endmodule";

    VerilogImporter importer;
    auto netlist_res = importer.import_source(vcode);
    TEST_ASSERT(netlist_res.has_value());

    const auto& netlist = *netlist_res;
    TEST_ASSERT(netlist->component_count() >= 5); // 1 VerilogComponent + 3 inputs + 1 output

    // Test import to JSON file
    std::string tmp_v = "/tmp/test_import.v";
    std::string tmp_json = "/tmp/test_import.json";
    {
        std::ofstream ofs(tmp_v);
        ofs << vcode;
    }

    auto json_res = importer.import_to_json_file(tmp_v, tmp_json);
    TEST_ASSERT(json_res.has_value());

    // Verify JSON file exists and has content
    std::ifstream jfile(tmp_json);
    TEST_ASSERT(jfile.is_open());
    std::string line;
    bool found_schema = false;
    while (std::getline(jfile, line)) {
        if (line.find("\"schema_version\": \"1.0\"") != std::string::npos) {
            found_schema = true;
        }
    }
    TEST_ASSERT(found_schema);

    std::remove(tmp_v.c_str());
    std::remove(tmp_json.c_str());
}

// ============================================================================
// 6. Remediation Unit Tests (Milestone 3 Iteration 2)
// ============================================================================

void test_remediation_inline_net_assign() {
    std::string src = "module wire_assign(input wire [7:0] in, output wire [7:0] out);\n"
                      "    wire [7:0] mid = in;\n"
                      "    assign out = mid;\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());
    TEST_ASSERT_EQ(mod_res->continuous_assigns.size(), 2);
    // Continuous assignment must have 'in' as RHS, not placeholder literal 0
    const auto& ca0 = mod_res->continuous_assigns[0];
    TEST_ASSERT(std::holds_alternative<ast::IdentifierExpr>(ca0.rhs->node));
    TEST_ASSERT_EQ(std::get<ast::IdentifierExpr>(ca0.rhs->node).name, "in");
    // Verify NetDecl initial_value is cloned
    TEST_ASSERT_EQ(mod_res->nets.size(), 1);
    TEST_ASSERT(mod_res->nets[0].initial_value != nullptr);
    TEST_ASSERT(std::holds_alternative<ast::IdentifierExpr>(mod_res->nets[0].initial_value->node));
    TEST_ASSERT_EQ(std::get<ast::IdentifierExpr>(mod_res->nets[0].initial_value->node).name, "in");

    // Behavioral simulation verification
    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    eval.set_input("in", core::LogicVector::from_uint64(8, 0xA5));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("out").to_uint64_lossy(), 0xA5ULL);
}

void test_remediation_reduction_nor() {
    std::string src = "module red_nor(input wire [3:0] in, output wire out);\n"
                      "    assign out = ~|in;\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    for (const auto& t : *toks) {
        TEST_ASSERT(t.kind != TokenKind::Invalid);
    }
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    // in = 4'b0000 -> NOR = 1
    eval.set_input("in", core::LogicVector::from_uint64(4, 0x0));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("out").get_bit(0), core::Logic4::One);
    // in = 4'b0010 -> NOR = 0
    eval.set_input("in", core::LogicVector::from_uint64(4, 0x2));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("out").get_bit(0), core::Logic4::Zero);
}

void test_remediation_time0_always_star() {
    std::string src = "module time0_star(output reg [7:0] out);\n"
                      "    reg [3:0] sel;\n"
                      "    always @* begin\n"
                      "        case (sel)\n"
                      "            4'd0: out = 8'd10;\n"
                      "            default: out = 8'd99;\n"
                      "        endcase\n"
                      "    end\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    // initialize() evaluates always @* at time 0
    eval.initialize();
    TEST_ASSERT_EQ(eval.get_output("out").to_uint64_lossy(), 10ULL);
}

void test_remediation_full_vector_sensitivity() {
    std::string src = "module vec_sens(input wire [7:0] in, output reg [7:0] out);\n"
                      "    always @(in) begin\n"
                      "        out = in;\n"
                      "    end\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    // Transition in from 8'h00 to 8'h02 (bit 0 unchanged at 0, bit 1 transitions 0 -> 1)
    eval.set_input("in", core::LogicVector::from_uint64(8, 0x02));
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("out").to_uint64_lossy(), 2ULL);
}

void test_remediation_nonzero_lsb_signals() {
    std::string src = "module nonzero_lsb(input wire [15:8] in, output wire out_bit, output wire [3:0] out_nib);\n"
                      "    assign out_bit = in[8];\n"
                      "    assign out_nib = in[11:8];\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    eval.set_input("in", core::LogicVector::from_uint64(8, 0xA5)); // LSB bit 0 is 1, lower nibble is 5
    eval.evaluate_active();
    TEST_ASSERT_EQ(eval.get_output("out_bit").get_bit(0), core::Logic4::One);
    TEST_ASSERT_EQ(eval.get_output("out_nib").to_uint64_lossy(), 0x5ULL);
}

void test_remediation_signed_relational_comparisons() {
    std::string src = "module signed_cmp(input wire signed [7:0] a, input wire signed [7:0] b,\n"
                      "                         output wire o_lt, output wire o_le, output wire o_gt, output wire o_ge);\n"
                      "    assign o_lt = a < b;\n"
                      "    assign o_le = a <= b;\n"
                      "    assign o_gt = a > b;\n"
                      "    assign o_ge = a >= b;\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    // a = -5 (8'hFB), b = 5 (8'h05). Signed comparison: -5 < 5 is true (1).
    core::LogicVector val_a = core::LogicVector::from_int64(8, -5);
    core::LogicVector val_b = core::LogicVector::from_int64(8, 5);

    eval.set_input("a", val_a);
    eval.set_input("b", val_b);
    eval.evaluate_active();

    TEST_ASSERT_EQ(eval.get_output("o_lt").get_bit(0), core::Logic4::One);
    TEST_ASSERT_EQ(eval.get_output("o_le").get_bit(0), core::Logic4::One);
    TEST_ASSERT_EQ(eval.get_output("o_gt").get_bit(0), core::Logic4::Zero);
    TEST_ASSERT_EQ(eval.get_output("o_ge").get_bit(0), core::Logic4::Zero);
}

void test_remediation_lhs_concat_context_width() {
    std::string src = "module concat_add(input wire [7:0] a, input wire [7:0] b, input wire cin,\n"
                      "                         output wire cout, output wire [7:0] sum);\n"
                      "    assign {cout, sum} = a + b + cin;\n"
                      "endmodule";
    Lexer lexer(src);
    auto toks = lexer.tokenize();
    TEST_ASSERT(toks.has_value());
    Parser parser(std::move(*toks));
    auto mod_res = parser.parse_module();
    TEST_ASSERT(mod_res.has_value());

    VerilogEvaluator eval(*mod_res);
    eval.initialize();
    // a = 200, b = 100, cin = 1. Sum = 301 = 0x12D -> sum = 45 (0x2D), cout = 1
    eval.set_input("a", core::LogicVector::from_uint64(8, 200));
    eval.set_input("b", core::LogicVector::from_uint64(8, 100));
    eval.set_input("cin", core::LogicVector::from_uint64(1, 1));
    eval.evaluate_active();

    TEST_ASSERT_EQ(eval.get_output("sum").to_uint64_lossy(), 45ULL);
    TEST_ASSERT_EQ(eval.get_output("cout").get_bit(0), core::Logic4::One);
}

void test_remediation_synthesizable_export_sequential_iverilog() {
    core::Netlist netlist;
    core::ComponentId cid = 0;

    // 1. Clock input
    auto clk_pin = std::make_unique<core::InputPin>(cid++, netlist, 1);
    clk_pin->set_instance_name("clk");
    core::PinId p_clk = clk_pin->pins().front();
    netlist.add_component(std::move(clk_pin));

    // 2. Reset input
    auto rst_pin = std::make_unique<core::InputPin>(cid++, netlist, 1);
    rst_pin->set_instance_name("rst");
    core::PinId p_rst = rst_pin->pins().front();
    netlist.add_component(std::move(rst_pin));

    // 3. DFlipFlop data input & outputs
    auto d_pin = std::make_unique<core::InputPin>(cid++, netlist, 1);
    d_pin->set_instance_name("d");
    core::PinId p_d = d_pin->pins().front();
    netlist.add_component(std::move(d_pin));

    auto q_dff_pin = std::make_unique<core::OutputPin>(cid++, netlist, 1);
    q_dff_pin->set_instance_name("q_dff");
    core::PinId p_q_dff = q_dff_pin->pins().front();
    netlist.add_component(std::move(q_dff_pin));

    auto dff = std::make_unique<core::DFlipFlop>(cid++, netlist);
    core::ComponentId dff_id = dff->id();
    netlist.add_component(std::move(dff));

    // 4. Register (8-bit)
    auto reg_din = std::make_unique<core::InputPin>(cid++, netlist, 8);
    reg_din->set_instance_name("reg_din");
    core::PinId p_reg_din = reg_din->pins().front();
    netlist.add_component(std::move(reg_din));

    auto reg_load = std::make_unique<core::InputPin>(cid++, netlist, 1);
    reg_load->set_instance_name("reg_load");
    core::PinId p_reg_load = reg_load->pins().front();
    netlist.add_component(std::move(reg_load));

    auto reg_out = std::make_unique<core::OutputPin>(cid++, netlist, 8);
    reg_out->set_instance_name("q_reg");
    core::PinId p_reg_out = reg_out->pins().front();
    netlist.add_component(std::move(reg_out));

    auto reg = std::make_unique<core::Register>(cid++, netlist, 8);
    core::ComponentId reg_id = reg->id();
    netlist.add_component(std::move(reg));

    // 5. BinaryCounter (4-bit)
    auto cnt_en = std::make_unique<core::InputPin>(cid++, netlist, 1);
    cnt_en->set_instance_name("cnt_en");
    core::PinId p_cnt_en = cnt_en->pins().front();
    netlist.add_component(std::move(cnt_en));

    auto cnt_out = std::make_unique<core::OutputPin>(cid++, netlist, 4);
    cnt_out->set_instance_name("cnt_out");
    core::PinId p_cnt_out = cnt_out->pins().front();
    netlist.add_component(std::move(cnt_out));

    auto counter = std::make_unique<core::BinaryCounter>(cid++, netlist, 4);
    core::ComponentId cnt_id = counter->id();
    netlist.add_component(std::move(counter));

    // Connect DFlipFlop
    core::NetId net_clk = netlist.create_net("net_clk", 1);
    netlist.connect_pin_to_net(p_clk, net_clk);
    netlist.connect_pin_to_net(netlist.get_component(dff_id)->find_port("clk")->pin_id, net_clk);
    netlist.connect_pin_to_net(netlist.get_component(reg_id)->find_port("clk")->pin_id, net_clk);
    netlist.connect_pin_to_net(netlist.get_component(cnt_id)->find_port("clk")->pin_id, net_clk);

    core::NetId net_rst = netlist.create_net("net_rst", 1);
    netlist.connect_pin_to_net(p_rst, net_rst);
    netlist.connect_pin_to_net(netlist.get_component(dff_id)->find_port("async_rst")->pin_id, net_rst);
    netlist.connect_pin_to_net(netlist.get_component(reg_id)->find_port("clear")->pin_id, net_rst);
    netlist.connect_pin_to_net(netlist.get_component(cnt_id)->find_port("reset")->pin_id, net_rst);

    core::NetId net_d = netlist.create_net("net_d", 1);
    netlist.connect_pin_to_net(p_d, net_d);
    netlist.connect_pin_to_net(netlist.get_component(dff_id)->find_port("d")->pin_id, net_d);

    core::NetId net_qdff = netlist.create_net("net_qdff", 1);
    netlist.connect_pin_to_net(netlist.get_component(dff_id)->find_port("q")->pin_id, net_qdff);
    netlist.connect_pin_to_net(p_q_dff, net_qdff);

    // Connect Register
    core::NetId net_reg_d = netlist.create_net("net_reg_d", 8);
    netlist.connect_pin_to_net(p_reg_din, net_reg_d);
    netlist.connect_pin_to_net(netlist.get_component(reg_id)->find_port("d")->pin_id, net_reg_d);

    core::NetId net_reg_ld = netlist.create_net("net_reg_ld", 1);
    netlist.connect_pin_to_net(p_reg_load, net_reg_ld);
    netlist.connect_pin_to_net(netlist.get_component(reg_id)->find_port("load")->pin_id, net_reg_ld);

    core::NetId net_qreg = netlist.create_net("net_qreg", 8);
    netlist.connect_pin_to_net(netlist.get_component(reg_id)->find_port("q")->pin_id, net_qreg);
    netlist.connect_pin_to_net(p_reg_out, net_qreg);

    // Connect Counter
    core::NetId net_cnt_e = netlist.create_net("net_cnt_e", 1);
    netlist.connect_pin_to_net(p_cnt_en, net_cnt_e);
    netlist.connect_pin_to_net(netlist.get_component(cnt_id)->find_port("enable")->pin_id, net_cnt_e);

    core::NetId net_qcnt = netlist.create_net("net_qcnt", 4);
    netlist.connect_pin_to_net(netlist.get_component(cnt_id)->find_port("count")->pin_id, net_qcnt);
    netlist.connect_pin_to_net(p_cnt_out, net_qcnt);

    netlist.elaborate();

    VerilogExporter exporter;
    auto exp_res = exporter.export_netlist(netlist, "sequential_top");
    TEST_ASSERT(exp_res.has_value());

    // Verify output reg declarations for procedural outputs
    TEST_ASSERT(exp_res->find("output reg") != std::string::npos);

    // Verify against iverilog -g2001 -tnull
    std::string tmp_v = "/tmp/test_sequential_export.v";
    {
        std::ofstream ofs(tmp_v);
        ofs << *exp_res;
    }

    std::string cmd = "iverilog -g2001 -tnull " + tmp_v;
    int ret = std::system(cmd.c_str());
    std::remove(tmp_v.c_str());

    TEST_ASSERT_EQ(ret, 0);
}

// ============================================================================
// Main Test Runner
// ============================================================================
int main() {
    std::cout << "==========================================\n";
    std::cout << "  LogiCPP Milestone 3: Verilog Subsystem  \n";
    std::cout << "==========================================\n";

    // 1. Lexer Tests
    RUN_TEST(test_lexer_keywords_and_identifiers);
    RUN_TEST(test_lexer_numbers_and_extensions);
    RUN_TEST(test_lexer_operators_and_comments);

    // 2. Parser Tests
    RUN_TEST(test_parser_module_and_declarations);
    RUN_TEST(test_parser_procedural_always_and_case);
    RUN_TEST(test_parser_operator_precedence);

    // 3. Evaluator Tests
    RUN_TEST(test_evaluator_alu_behavioral);
    RUN_TEST(test_evaluator_sequential_counter);
    RUN_TEST(test_evaluator_delta_nba_swap);

    // 4. VerilogComponent & Reconciliation Tests
    RUN_TEST(test_verilog_component_in_netlist);
    RUN_TEST(test_verilog_component_port_reconciliation);

    // 5. Exporter & Importer Tests
    RUN_TEST(test_verilog_exporter_and_iverilog);
    RUN_TEST(test_verilog_importer);

    // 6. Remediation Tests (Iteration 2)
    RUN_TEST(test_remediation_inline_net_assign);
    RUN_TEST(test_remediation_reduction_nor);
    RUN_TEST(test_remediation_time0_always_star);
    RUN_TEST(test_remediation_full_vector_sensitivity);
    RUN_TEST(test_remediation_nonzero_lsb_signals);
    RUN_TEST(test_remediation_signed_relational_comparisons);
    RUN_TEST(test_remediation_lhs_concat_context_width);
    RUN_TEST(test_remediation_synthesizable_export_sequential_iverilog);

    return logicpp::test::test_summary();
}
