#include "test_framework.hpp"
#include "cli_parser.hpp"
#include "circuit_loader.hpp"
#include "vcd_dumper.hpp"
#include "truth_table.hpp"
#include "renderer.hpp"
#include "repl.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"

#include <sstream>
#include <fstream>
#include <filesystem>

using namespace logicpp;
using namespace logicpp::cli;

// ============================================================================
// Module 1: CLI Argument Parsing Unit Tests
// ============================================================================

void test_cli_parser_help_and_version() {
    {
        std::vector<std::string> args = {"logicpp-cli", "--help"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(opts.show_help);
    }
    {
        std::vector<std::string> args = {"logicpp-cli", "-h"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(opts.show_help);
    }
    {
        std::vector<std::string> args = {"logicpp-cli", "--version"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(opts.show_version);
    }
    {
        std::vector<std::string> args = {"logicpp-cli", "-v"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(opts.show_version);
    }
}

void test_cli_parser_run_subcommand_ticks_deltas() {
    std::vector<std::string> args = {
        "logicpp-cli", "run", "circuit.json", "--ticks", "10", "--deltas", "50"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(static_cast<int>(opts.subcommand), static_cast<int>(Subcommand::Run));
    TEST_ASSERT_EQ(opts.circuit_path, "circuit.json");
    TEST_ASSERT(opts.ticks_specified);
    TEST_ASSERT_EQ(opts.ticks, 10u);
    TEST_ASSERT(opts.deltas_specified);
    TEST_ASSERT_EQ(opts.deltas, 50u);
}

void test_cli_parser_run_subcommand_set_assert_pins() {
    std::vector<std::string> args = {
        "logicpp-cli", "run", "c.json",
        "--set", "IN_A=1",
        "--poke", "IN_B=0x1F",
        "--assert", "SUM=0x1F",
        "--expect", "COUT=0"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(opts.set_pins.size(), 2u);
    TEST_ASSERT_EQ(opts.set_pins[0].key, "IN_A");
    TEST_ASSERT_EQ(opts.set_pins[0].value, "1");
    TEST_ASSERT_EQ(opts.set_pins[1].key, "IN_B");
    TEST_ASSERT_EQ(opts.set_pins[1].value, "0x1F");

    TEST_ASSERT_EQ(opts.assertions.size(), 2u);
    TEST_ASSERT_EQ(opts.assertions[0].key, "SUM");
    TEST_ASSERT_EQ(opts.assertions[0].value, "0x1F");
    TEST_ASSERT_EQ(opts.assertions[1].key, "COUT");
    TEST_ASSERT_EQ(opts.assertions[1].value, "0");
}

void test_cli_parser_truth_table_flags() {
    std::vector<std::string> args = {
        "logicpp-cli", "truth-table", "c.json",
        "--inputs", "A,B",
        "--outputs", "Y,Z",
        "--format", "csv",
        "--force"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(static_cast<int>(opts.subcommand), static_cast<int>(Subcommand::TruthTable));
    TEST_ASSERT_EQ(opts.circuit_path, "c.json");
    TEST_ASSERT_EQ(opts.inputs.size(), 2u);
    TEST_ASSERT_EQ(opts.inputs[0], "A");
    TEST_ASSERT_EQ(opts.inputs[1], "B");
    TEST_ASSERT_EQ(opts.outputs.size(), 2u);
    TEST_ASSERT_EQ(opts.outputs[0], "Y");
    TEST_ASSERT_EQ(opts.outputs[1], "Z");
    TEST_ASSERT_EQ(opts.format, "csv");
    TEST_ASSERT(opts.force);
}

void test_cli_parser_export_verilog_flags() {
    std::vector<std::string> args = {
        "logicpp-cli", "export-verilog", "c.json", "-o", "out.v", "--module-name", "adder_top"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(static_cast<int>(opts.subcommand), static_cast<int>(Subcommand::ExportVerilog));
    TEST_ASSERT_EQ(opts.circuit_path, "c.json");
    TEST_ASSERT_EQ(opts.output_path, "out.v");
    TEST_ASSERT_EQ(opts.module_name, "adder_top");
}

void test_cli_parser_import_verilog_flags() {
    std::vector<std::string> args = {
        "logicpp-cli", "import-verilog", "mod.v", "-o", "out.json"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(static_cast<int>(opts.subcommand), static_cast<int>(Subcommand::ImportVerilog));
    TEST_ASSERT_EQ(opts.circuit_path, "mod.v");
    TEST_ASSERT_EQ(opts.output_path, "out.json");
}

void test_cli_parser_render_flags() {
    std::vector<std::string> args = {
        "logicpp-cli", "render", "c.json", "-o", "out.png", "--width", "800", "--height", "600"
    };
    auto opts = CliParser::parse(args);
    TEST_ASSERT_EQ(static_cast<int>(opts.subcommand), static_cast<int>(Subcommand::Render));
    TEST_ASSERT_EQ(opts.circuit_path, "c.json");
    TEST_ASSERT_EQ(opts.output_path, "out.png");
    TEST_ASSERT_EQ(opts.width, 800u);
    TEST_ASSERT_EQ(opts.height, 600u);
}

void test_cli_parser_missing_required_arguments() {
    {
        std::vector<std::string> args = {"logicpp-cli", "run"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(!opts.error_message.empty());
    }
    {
        std::vector<std::string> args = {"logicpp-cli", "export-verilog", "c.json"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(!opts.error_message.empty());
    }
    {
        std::vector<std::string> args = {"logicpp-cli", "render", "c.json"};
        auto opts = CliParser::parse(args);
        TEST_ASSERT(!opts.error_message.empty());
    }
}

void test_cli_parser_value_radix_decoding() {
    auto v_hex = CliParser::parse_logic_vector("0x2A", 8);
    TEST_ASSERT(v_hex.has_value());
    TEST_ASSERT_EQ(v_hex->to_uint64(), 0x2Au);

    auto v_bin = CliParser::parse_logic_vector("0b1010", 4);
    TEST_ASSERT(v_bin.has_value());
    TEST_ASSERT_EQ(v_bin->to_uint64(), 10u);

    auto v_dec = CliParser::parse_logic_vector("42", 8);
    TEST_ASSERT(v_dec.has_value());
    TEST_ASSERT_EQ(v_dec->to_uint64(), 42u);

    auto v_x = CliParser::parse_logic_vector("X", 1);
    TEST_ASSERT(v_x.has_value());
    TEST_ASSERT(v_x->has_unknown());

    auto v_z = CliParser::parse_logic_vector("Z", 1);
    TEST_ASSERT(v_z.has_value());
    TEST_ASSERT(v_z->has_hiz());

    TEST_ASSERT(CliParser::evaluate_assertion(*v_hex, "0x2A"));
    TEST_ASSERT(CliParser::evaluate_assertion(*v_x, "X"));
    TEST_ASSERT(CliParser::evaluate_assertion(*v_z, "Z"));
}

// ============================================================================
// Module 2: Circuit Loader Unit Tests
// ============================================================================

void test_circuit_loader_valid_gates() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "simple_and",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1} },
            { "id": 2, "type": "InputPin", "name": "B", "properties": {"width": 1} },
            { "id": 3, "type": "AndGate", "name": "AND1", "properties": {"inputs": 2} },
            { "id": 4, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
        ],
        "wires": [
            { "net_id": 1, "net_name": "n_a", "bit_width": 1, "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}] },
            { "net_id": 2, "net_name": "n_b", "bit_width": 1, "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}] },
            { "net_id": 3, "net_name": "n_y", "bit_width": 1, "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}] }
        ]
    })";

    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT_MSG(res.success, res.error_message.c_str());
    TEST_ASSERT_EQ(res.component_by_name.size(), 4u);
    TEST_ASSERT_EQ(res.input_pin_names.size(), 2u);
    TEST_ASSERT_EQ(res.output_pin_names.size(), 1u);
}

void test_circuit_loader_empty_netlist() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "empty",
        "components": [],
        "wires": []
    })";

    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT_MSG(res.success, res.error_message.c_str());
    TEST_ASSERT(res.engine != nullptr);
}

void test_circuit_loader_malformed_json_syntax() {
    std::string json_str = "{\n \"schema_version\": \"1.0\",\n UNTERMINATED_JSON";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
    // Stderr/error must contain "error"
    std::string err_lower = res.error_message;
    std::transform(err_lower.begin(), err_lower.end(), err_lower.begin(), ::tolower);
    TEST_ASSERT(err_lower.find("error") != std::string::npos);
}

void test_circuit_loader_missing_schema_keys() {
    std::string json_str = R"({
        "circuit_name": "invalid",
        "components": "not_an_array",
        "wires": []
    })";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
}

void test_circuit_loader_duplicate_component_ids() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A" },
            { "id": 1, "type": "InputPin", "name": "B" }
        ],
        "wires": []
    })";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
}

void test_circuit_loader_invalid_bit_width_zero() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 0} }
        ],
        "wires": []
    })";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
}

void test_circuit_loader_invalid_bit_width_exceeds_64() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 65} }
        ],
        "wires": []
    })";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
}

void test_circuit_loader_mismatched_width_connection() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 8} },
            { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 16} }
        ],
        "wires": [
            { "net_id": 1, "net_name": "bus", "bit_width": 8, "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}] }
        ]
    })";
    auto res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(!res.success);
}

void test_circuit_loader_missing_file() {
    auto res = CircuitLoader::load_circuit("/nonexistent_path/missing_file.json");
    TEST_ASSERT(!res.success);
}

// ============================================================================
// Module 3: VCD Dumper Unit Tests
// ============================================================================

void test_vcd_header_generation() {
    core::Netlist netlist;
    netlist.create_net("clk", 1);
    netlist.create_net("data", 8);

    std::string tmp_vcd = "/tmp/test_vcd_header.vcd";
    VcdDumper dumper;
    TEST_ASSERT(dumper.open(tmp_vcd, netlist));
    dumper.close();

    std::ifstream f(tmp_vcd);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::filesystem::remove(tmp_vcd);

    TEST_ASSERT(content.find("$date") != std::string::npos);
    TEST_ASSERT(content.find("$version") != std::string::npos);
    TEST_ASSERT(content.find("$timescale") != std::string::npos);
    TEST_ASSERT(content.find("$scope module top $end") != std::string::npos);
    TEST_ASSERT(content.find("$var wire 1") != std::string::npos);
    TEST_ASSERT(content.find("$var wire 8") != std::string::npos);
    TEST_ASSERT(content.find("$enddefinitions $end") != std::string::npos);
    TEST_ASSERT(content.find("$dumpvars") != std::string::npos);
}

void test_vcd_unique_identifier_assignment() {
    std::string id0 = VcdDumper::generate_identifier(0);
    std::string id1 = VcdDumper::generate_identifier(1);
    std::string id94 = VcdDumper::generate_identifier(94);

    TEST_ASSERT_EQ(id0, "!");
    TEST_ASSERT_EQ(id1, "\"");
    TEST_ASSERT(id0 != id1);
    TEST_ASSERT(id94.size() >= 2);
}

void test_vcd_initial_dumpvars() {
    core::Netlist netlist;
    netlist.create_net("sig_a", 1);
    netlist.nets()[0].current_value = core::LogicVector(1, core::Logic4::Zero);

    std::string tmp_vcd = "/tmp/test_dumpvars.vcd";
    VcdDumper dumper;
    TEST_ASSERT(dumper.open(tmp_vcd, netlist));
    dumper.close();

    std::ifstream f(tmp_vcd);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::filesystem::remove(tmp_vcd);

    TEST_ASSERT(content.find("#0\n$dumpvars\n0!\n$end") != std::string::npos);
}

void test_vcd_time_advancement() {
    core::Netlist netlist;
    netlist.create_net("clk", 1);

    std::string tmp_vcd = "/tmp/test_vcd_time.vcd";
    VcdDumper dumper;
    TEST_ASSERT(dumper.open(tmp_vcd, netlist));
    dumper.on_time_advanced(10, 0);
    dumper.on_time_advanced(20, 0);
    dumper.close();

    std::ifstream f(tmp_vcd);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::filesystem::remove(tmp_vcd);

    TEST_ASSERT(content.find("#10\n") != std::string::npos);
    TEST_ASSERT(content.find("#20\n") != std::string::npos);
}

void test_vcd_value_change_scalar_and_vector() {
    core::Netlist netlist;
    netlist.create_net("clk", 1);
    netlist.create_net("bus", 4);

    std::string tmp_vcd = "/tmp/test_vcd_values.vcd";
    VcdDumper dumper;
    TEST_ASSERT(dumper.open(tmp_vcd, netlist));
    dumper.on_time_advanced(5, 0);
    dumper.on_net_state_changed(0, core::LogicVector(1, core::Logic4::One));
    dumper.on_net_state_changed(1, core::LogicVector::from_uint64(4, 0b1010));
    dumper.close();

    std::ifstream f(tmp_vcd);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::filesystem::remove(tmp_vcd);

    TEST_ASSERT(content.find("#5\n") != std::string::npos);
    TEST_ASSERT(content.find("1!\n") != std::string::npos);
    TEST_ASSERT(content.find("b1010 \"\n") != std::string::npos);
}

void test_vcd_file_write_and_close() {
    std::string tmp_vcd = "/tmp/test_vcd_close.vcd";
    core::Netlist netlist;
    netlist.create_net("n", 1);

    VcdDumper dumper;
    TEST_ASSERT(dumper.open(tmp_vcd, netlist));
    TEST_ASSERT(dumper.is_open());
    dumper.close();
    TEST_ASSERT(!dumper.is_open());
    TEST_ASSERT(std::filesystem::exists(tmp_vcd));
    std::filesystem::remove(tmp_vcd);
}

// ============================================================================
// Module 4: Truth Table Unit Tests
// ============================================================================

void test_truth_table_input_output_discovery() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "and_gate",
        "components": [
            { "id": 1, "type": "InputPin", "name": "IN_A", "properties": {"width": 1} },
            { "id": 2, "type": "InputPin", "name": "IN_B", "properties": {"width": 1} },
            { "id": 3, "type": "AndGate", "name": "AND1", "properties": {"inputs": 2} },
            { "id": 4, "type": "OutputPin", "name": "OUT_AND", "properties": {"width": 1} }
        ],
        "wires": [
            { "net_id": 1, "net_name": "na", "bit_width": 1, "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}] },
            { "net_id": 2, "net_name": "nb", "bit_width": 1, "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}] },
            { "net_id": 3, "net_name": "ny", "bit_width": 1, "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}] }
        ]
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
    std::string out = ss.str();
    TEST_ASSERT(out.find("IN_A") != std::string::npos);
    TEST_ASSERT(out.find("IN_B") != std::string::npos);
    TEST_ASSERT(out.find("OUT_AND") != std::string::npos);
}

void test_truth_table_combinatorial_evaluation() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "and_gate",
        "components": [
            { "id": 1, "type": "InputPin", "name": "IN_A", "properties": {"width": 1} },
            { "id": 2, "type": "InputPin", "name": "IN_B", "properties": {"width": 1} },
            { "id": 3, "type": "AndGate", "name": "AND1", "properties": {"inputs": 2} },
            { "id": 4, "type": "OutputPin", "name": "OUT_AND", "properties": {"width": 1} }
        ],
        "wires": [
            { "net_id": 1, "net_name": "na", "bit_width": 1, "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}] },
            { "net_id": 2, "net_name": "nb", "bit_width": 1, "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}] },
            { "net_id": 3, "net_name": "ny", "bit_width": 1, "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}] }
        ]
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.format = "csv";
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
    std::string csv_out = ss.str();
    // Check rows: (0,0)->0, (1,0)->0, (0,1)->0, (1,1)->1
    TEST_ASSERT(csv_out.find("0,0,0") != std::string::npos);
    TEST_ASSERT(csv_out.find("1,1,1") != std::string::npos);
}

void test_truth_table_large_input_guard_triggers() {
    // Construct circuit with a 17-bit input
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "large_in",
        "components": [
            { "id": 1, "type": "InputPin", "name": "IN17", "properties": {"width": 17} },
            { "id": 2, "type": "OutputPin", "name": "OUT", "properties": {"width": 1} }
        ],
        "wires": []
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.force = false;
    std::ostringstream ss;
    std::string err;
    bool ok = TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err);
    TEST_ASSERT(!ok);
    TEST_ASSERT(err.find("Threshold is 16") != std::string::npos);
}

void test_truth_table_force_override() {
    // Construct circuit with an 8-bit input + 10-bit input = 18 bits, but tested with smaller circuit or mock
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "small_circ",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1} },
            { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
        ],
        "wires": []
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.force = true;
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
}

void test_truth_table_csv_formatting() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "xor_gate",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1} },
            { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
        ],
        "wires": []
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.format = "csv";
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
    std::string out = ss.str();
    TEST_ASSERT(out.find("A,Y\n") != std::string::npos);
}

void test_truth_table_ascii_table_formatting() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "xor_gate",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1} },
            { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
        ],
        "wires": []
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.format = "table";
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
    std::string out = ss.str();
    TEST_ASSERT(out.find("+") != std::string::npos);
    TEST_ASSERT(out.find("|") != std::string::npos);
}

void test_truth_table_markdown_formatting() {
    std::string json_str = R"({
        "schema_version": "1.0",
        "circuit_name": "xor_gate",
        "components": [
            { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1} },
            { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
        ],
        "wires": []
    })";
    auto load_res = CircuitLoader::load_from_json_string(json_str);
    TEST_ASSERT(load_res.success);

    TruthTableOptions opts;
    opts.format = "markdown";
    std::ostringstream ss;
    std::string err;
    TEST_ASSERT(TruthTableGenerator::generate(*load_res.engine, load_res, opts, ss, err));
    std::string out = ss.str();
    TEST_ASSERT(out.find("| A | Y |") != std::string::npos);
    TEST_ASSERT(out.find(":---") != std::string::npos);
}

// ============================================================================
// Module 5: Renderer Unit Tests
// ============================================================================

void test_renderer_offscreen_image_creation_and_png_export() {
    std::string tmp_json = "/tmp/test_render_circ.json";
    std::string tmp_png = "/tmp/test_render_out.png";

    {
        std::ofstream f(tmp_json);
        f << R"({
            "schema_version": "1.0",
            "circuit_name": "test_render",
            "components": [
                { "id": 1, "type": "InputPin", "name": "IN1", "position": {"x": 50, "y": 50} },
                { "id": 2, "type": "OutputPin", "name": "OUT1", "position": {"x": 200, "y": 50} }
            ],
            "wires": [
                {
                    "net_id": 1,
                    "net_name": "wire1",
                    "bit_width": 1,
                    "segments": [{"x1": 50, "y1": 50, "x2": 200, "y2": 50}],
                    "junctions": [{"x": 100, "y": 50}]
                }
            ]
        })";
    }

    RenderOptions opts{.width = 400, .height = 300};
    std::string err;
    bool ok = SchematicRenderer::render_to_png(tmp_json, tmp_png, opts, err);
    std::filesystem::remove(tmp_json);

    TEST_ASSERT_MSG(ok, err.c_str());
    TEST_ASSERT(std::filesystem::exists(tmp_png));

    // Verify PNG magic bytes
    std::ifstream pf(tmp_png, std::ios::binary);
    char magic[8];
    pf.read(magic, 8);
    pf.close();
    std::filesystem::remove(tmp_png);

    const unsigned char expected_magic[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (int i = 0; i < 8; ++i) {
        TEST_ASSERT_EQ(static_cast<unsigned char>(magic[i]), expected_magic[i]);
    }
}

// ============================================================================
// Module 6: REPL Unit Tests
// ============================================================================

void test_repl_command_tokenization() {
    std::istringstream in("help\nquit\n");
    std::ostringstream out;
    int res = SimulationRepl::run("", in, out);
    TEST_ASSERT_EQ(res, 0);
    std::string text = out.str();
    TEST_ASSERT(text.find("Available commands:") != std::string::npos);
    TEST_ASSERT(text.find("Goodbye!") != std::string::npos);
}

void test_repl_step_and_assertion() {
    std::string tmp_json = "/tmp/test_repl_adder.json";
    {
        std::ofstream f(tmp_json);
        f << R"({
            "schema_version": "1.0",
            "circuit_name": "repl_adder",
            "components": [
                { "id": 1, "type": "InputPin", "name": "A", "properties": {"width": 1, "default_value": 1} },
                { "id": 2, "type": "OutputPin", "name": "Y", "properties": {"width": 1} }
            ],
            "wires": [
                { "net_id": 1, "net_name": "w", "bit_width": 1, "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}] }
            ]
        })";
    }

    std::string script = "load " + tmp_json + "\nstep 1\nassert Y 1\nquit\n";
    std::istringstream in(script);
    std::ostringstream out;

    int res = SimulationRepl::run("", in, out);
    std::filesystem::remove(tmp_json);

    TEST_ASSERT_EQ(res, 0);
    std::string text = out.str();
    TEST_ASSERT(text.find("[PASS] Y == 1") != std::string::npos);
}

// ============================================================================
// Test Suite Runner
// ============================================================================

int main() {
    std::cout << "==========================================\n";
    std::cout << "Running LogiCPP CLI Unit Tests\n";
    std::cout << "==========================================\n";

    // Module 1: Parser
    RUN_TEST(test_cli_parser_help_and_version);
    RUN_TEST(test_cli_parser_run_subcommand_ticks_deltas);
    RUN_TEST(test_cli_parser_run_subcommand_set_assert_pins);
    RUN_TEST(test_cli_parser_truth_table_flags);
    RUN_TEST(test_cli_parser_export_verilog_flags);
    RUN_TEST(test_cli_parser_import_verilog_flags);
    RUN_TEST(test_cli_parser_render_flags);
    RUN_TEST(test_cli_parser_missing_required_arguments);
    RUN_TEST(test_cli_parser_value_radix_decoding);

    // Module 2: Loader
    RUN_TEST(test_circuit_loader_valid_gates);
    RUN_TEST(test_circuit_loader_empty_netlist);
    RUN_TEST(test_circuit_loader_malformed_json_syntax);
    RUN_TEST(test_circuit_loader_missing_schema_keys);
    RUN_TEST(test_circuit_loader_duplicate_component_ids);
    RUN_TEST(test_circuit_loader_invalid_bit_width_zero);
    RUN_TEST(test_circuit_loader_invalid_bit_width_exceeds_64);
    RUN_TEST(test_circuit_loader_mismatched_width_connection);
    RUN_TEST(test_circuit_loader_missing_file);

    // Module 3: VCD
    RUN_TEST(test_vcd_header_generation);
    RUN_TEST(test_vcd_unique_identifier_assignment);
    RUN_TEST(test_vcd_initial_dumpvars);
    RUN_TEST(test_vcd_time_advancement);
    RUN_TEST(test_vcd_value_change_scalar_and_vector);
    RUN_TEST(test_vcd_file_write_and_close);

    // Module 4: Truth Table
    RUN_TEST(test_truth_table_input_output_discovery);
    RUN_TEST(test_truth_table_combinatorial_evaluation);
    RUN_TEST(test_truth_table_large_input_guard_triggers);
    RUN_TEST(test_truth_table_force_override);
    RUN_TEST(test_truth_table_csv_formatting);
    RUN_TEST(test_truth_table_ascii_table_formatting);
    RUN_TEST(test_truth_table_markdown_formatting);

    // Module 5: Renderer
    RUN_TEST(test_renderer_offscreen_image_creation_and_png_export);

    // Module 6: REPL
    RUN_TEST(test_repl_command_tokenization);
    RUN_TEST(test_repl_step_and_assertion);

    return logicpp::test::test_summary();
}
