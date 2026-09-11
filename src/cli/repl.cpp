#include "repl.hpp"
#include "cli_parser.hpp"
#include "truth_table.hpp"
#include "logicpp/verilog/exporter.hpp"
#include <sstream>
#include <vector>
#include <iomanip>

namespace logicpp::cli {

namespace {

std::vector<std::string> tokenize(std::string_view line) {
    std::vector<std::string> tokens;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r' || line[i] == '\n')) {
            i++;
        }
        if (i >= line.size()) break;

        if (line[i] == '"' || line[i] == '\'') {
            char quote = line[i++];
            size_t start = i;
            while (i < line.size() && line[i] != quote) {
                i++;
            }
            tokens.emplace_back(line.substr(start, i - start));
            if (i < line.size()) i++; // consume quote
        } else {
            size_t start = i;
            while (i < line.size() && !(line[i] == ' ' || line[i] == '\t' || line[i] == '\r' || line[i] == '\n')) {
                i++;
            }
            tokens.emplace_back(line.substr(start, i - start));
        }
    }
    return tokens;
}

std::string status_to_string(core::SimStatus s) {
    switch (s) {
        case core::SimStatus::Idle: return "Idle";
        case core::SimStatus::Running: return "Running";
        case core::SimStatus::Paused: return "Paused";
        case core::SimStatus::Quiescent: return "Quiescent";
        case core::SimStatus::OscillationHalted: return "OscillationHalted";
        case core::SimStatus::BreakpointHit: return "BreakpointHit";
        case core::SimStatus::Error: return "Error";
    }
    return "Unknown";
}

} // namespace

int SimulationRepl::run(
    const std::string& initial_circuit_path,
    std::istream& in,
    std::ostream& out
) {
    LoadResult circuit_info;
    std::unique_ptr<VcdDumper> vcd_dumper;

    auto do_load = [&](const std::string& path) -> bool {
        if (vcd_dumper) {
            vcd_dumper->close();
            vcd_dumper.reset();
        }
        circuit_info = CircuitLoader::load_circuit(path);
        if (!circuit_info.success) {
            out << "Error loading circuit: " << circuit_info.error_message << "\n";
            return false;
        }
        out << "Successfully loaded circuit '" << circuit_info.circuit_name
            << "' (" << circuit_info.component_by_name.size() << " components, "
            << circuit_info.net_by_name.size() << " nets)\n";
        return true;
    };

    out << "LogiCPP Interactive Simulation Shell (REPL)\n"
        << "Type 'help' for available commands, 'quit' or 'exit' to exit.\n\n";

    if (!initial_circuit_path.empty()) {
        do_load(initial_circuit_path);
    }

    std::string line;
    while (true) {
        out << "logicpp> " << std::flush;
        if (!std::getline(in, line)) {
            // EOF reached
            break;
        }

        auto tokens = tokenize(line);
        if (tokens.empty()) {
            continue;
        }

        const std::string& cmd = tokens[0];

        if (cmd == "quit" || cmd == "exit") {
            break;
        } else if (cmd == "help") {
            out << "Available commands:\n"
                << "  load <file.logcpp>           Load and elaborate circuit file\n"
                << "  step [N=1]                   Advance simulation by N clock ticks\n"
                << "  delta [M=1]                  Advance simulation by M delta cycles\n"
                << "  set <pin> <val>              Drive input pin or net with value (alias: poke)\n"
                << "  get <pin>                    Inspect resolved pin or net value (alias: inspect)\n"
                << "  assert <pin> <val>           Assert pin/net value matches expected\n"
                << "  truth-table [format]         Generate truth table (table, csv, markdown)\n"
                << "  dump-vcd <file.vcd>          Start recording VCD waveform trace\n"
                << "  vcd <on <file> | off>        Enable or disable VCD waveform tracing\n"
                << "  export <file.v>              Export synthesizable Verilog-2001\n"
                << "  status                       Display current simulation status and time\n"
                << "  reset                        Reset simulation engine and circuit to initial state\n"
                << "  help                         Show this help message\n"
                << "  quit / exit                  Exit REPL\n";
        } else if (cmd == "load") {
            if (tokens.size() < 2) {
                out << "Usage: load <file.logcpp>\n";
            } else {
                do_load(tokens[1]);
            }
        } else if (cmd == "step") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            uint32_t ticks = 1;
            if (tokens.size() >= 2) {
                try {
                    ticks = static_cast<uint32_t>(std::stoul(tokens[1]));
                } catch (...) {
                    out << "Invalid tick count: " << tokens[1] << "\n";
                    continue;
                }
            }
            circuit_info.engine->step_tick(ticks);
            out << "Advanced " << ticks << " tick(s). Current SimTime: "
                << circuit_info.engine->current_time() << "\n";
        } else if (cmd == "delta") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            uint32_t deltas = 1;
            if (tokens.size() >= 2) {
                try {
                    deltas = static_cast<uint32_t>(std::stoul(tokens[1]));
                } catch (...) {
                    out << "Invalid delta count: " << tokens[1] << "\n";
                    continue;
                }
            }
            uint32_t stepped = 0;
            while (stepped < deltas && circuit_info.engine->step_delta()) {
                stepped++;
            }
            out << "Executed " << stepped << " delta cycle(s). Current delta: "
                << circuit_info.engine->current_delta() << ", status: "
                << status_to_string(circuit_info.engine->status()) << "\n";
        } else if (cmd == "set" || cmd == "poke") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() < 3) {
                out << "Usage: " << cmd << " <pin> <value>\n";
                continue;
            }
            const std::string& pin_name = tokens[1];
            const std::string& val_str = tokens[2];

            auto pin_opt = circuit_info.find_pin(pin_name);
            if (pin_opt) {
                const auto* pin = circuit_info.engine->netlist().get_pin(*pin_opt);
                uint8_t w = pin ? pin->bit_width : 1;
                auto lv_opt = CliParser::parse_logic_vector(val_str, w);
                if (!lv_opt) {
                    out << "Error: Could not parse logic vector '" << val_str << "'\n";
                } else {
                    circuit_info.engine->poke_pin(*pin_opt, *lv_opt);
                    out << "Poked pin '" << pin_name << "' = " << lv_opt->to_string(true)
                        << " (" << lv_opt->to_hex_string(true) << ")\n";
                }
            } else {
                auto net_opt = circuit_info.find_net(pin_name);
                if (net_opt) {
                    const auto* net = circuit_info.engine->netlist().get_net(*net_opt);
                    uint8_t w = net ? net->bit_width : 1;
                    auto lv_opt = CliParser::parse_logic_vector(val_str, w);
                    if (!lv_opt) {
                        out << "Error: Could not parse logic vector '" << val_str << "'\n";
                    } else {
                        circuit_info.engine->poke_net(*net_opt, *lv_opt);
                        out << "Poked net '" << pin_name << "' = " << lv_opt->to_string(true)
                            << " (" << lv_opt->to_hex_string(true) << ")\n";
                    }
                } else {
                    out << "Error: Pin or net '" << pin_name << "' not found.\n";
                }
            }
        } else if (cmd == "get" || cmd == "inspect") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() < 2) {
                out << "Usage: " << cmd << " <pin>\n";
                continue;
            }
            const std::string& target_name = tokens[1];
            auto pin_opt = circuit_info.find_pin(target_name);
            if (pin_opt) {
                core::LogicVector val = circuit_info.engine->get_pin_value(*pin_opt);
                out << target_name << " (pin) = " << val.to_string(true)
                    << " (" << val.to_hex_string(true) << ", dec=";
                if (val.is_fully_known()) {
                    out << *val.to_uint64();
                } else {
                    out << "N/A";
                }
                out << ", width=" << static_cast<int>(val.width()) << ")\n";
            } else {
                auto net_opt = circuit_info.find_net(target_name);
                if (net_opt) {
                    core::LogicVector val = circuit_info.engine->get_net_value(*net_opt);
                    out << target_name << " (net) = " << val.to_string(true)
                        << " (" << val.to_hex_string(true) << ", dec=";
                    if (val.is_fully_known()) {
                        out << *val.to_uint64();
                    } else {
                        out << "N/A";
                    }
                    out << ", width=" << static_cast<int>(val.width()) << ")\n";
                } else {
                    out << "Error: Pin or net '" << target_name << "' not found.\n";
                }
            }
        } else if (cmd == "assert") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() < 3) {
                out << "Usage: assert <pin> <expected_value>\n";
                continue;
            }
            const std::string& target_name = tokens[1];
            const std::string& expected_str = tokens[2];

            core::LogicVector actual(1, core::Logic4::Z);
            auto pin_opt = circuit_info.find_pin(target_name);
            if (pin_opt) {
                actual = circuit_info.engine->get_pin_value(*pin_opt);
            } else {
                auto net_opt = circuit_info.find_net(target_name);
                if (net_opt) {
                    actual = circuit_info.engine->get_net_value(*net_opt);
                } else {
                    out << "[FAIL] Error: Pin or net '" << target_name << "' not found.\n";
                    continue;
                }
            }

            bool pass = CliParser::evaluate_assertion(actual, expected_str);
            if (pass) {
                out << "[PASS] " << target_name << " == " << expected_str
                    << " (actual: " << actual.to_hex_string(true) << ")\n";
            } else {
                out << "[FAIL] " << target_name << " expected " << expected_str
                    << " but got " << actual.to_hex_string(true)
                    << " (" << actual.to_string(true) << ")\n";
            }
        } else if (cmd == "truth-table") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            TruthTableOptions tt_opts;
            if (tokens.size() >= 2) {
                tt_opts.format = tokens[1];
            }
            std::string err;
            if (!TruthTableGenerator::generate(*circuit_info.engine, circuit_info, tt_opts, out, err)) {
                out << "Error: " << err << "\n";
            }
        } else if (cmd == "dump-vcd") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() < 2) {
                out << "Usage: dump-vcd <file.vcd>\n";
                continue;
            }
            vcd_dumper = std::make_unique<VcdDumper>();
            if (!vcd_dumper->open(tokens[1], circuit_info.engine->netlist())) {
                out << "Error opening VCD file: " << tokens[1] << "\n";
                vcd_dumper.reset();
            } else {
                circuit_info.engine->add_listener(vcd_dumper.get());
                out << "VCD trace opened and attached to: " << tokens[1] << "\n";
            }
        } else if (cmd == "vcd") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() >= 3 && tokens[1] == "on") {
                vcd_dumper = std::make_unique<VcdDumper>();
                if (!vcd_dumper->open(tokens[2], circuit_info.engine->netlist())) {
                    out << "Error opening VCD file: " << tokens[2] << "\n";
                    vcd_dumper.reset();
                } else {
                    circuit_info.engine->add_listener(vcd_dumper.get());
                    out << "VCD tracing enabled -> " << tokens[2] << "\n";
                }
            } else if (tokens.size() >= 2 && tokens[1] == "off") {
                if (vcd_dumper) {
                    circuit_info.engine->remove_listener(vcd_dumper.get());
                    vcd_dumper->close();
                    vcd_dumper.reset();
                    out << "VCD tracing disabled and file closed.\n";
                } else {
                    out << "VCD tracing was not active.\n";
                }
            } else {
                out << "Usage: vcd on <file.vcd> | vcd off\n";
            }
        } else if (cmd == "export") {
            if (!circuit_info.engine) {
                out << "No circuit loaded. Use 'load <file.logcpp>' first.\n";
                continue;
            }
            if (tokens.size() < 2) {
                out << "Usage: export <output.v>\n";
                continue;
            }
            verilog::VerilogExporter exporter;
            auto res = exporter.export_to_file(circuit_info.engine->netlist(), circuit_info.circuit_name, tokens[1]);
            if (!res) {
                out << "Error exporting Verilog: " << res.error() << "\n";
            } else {
                out << "Exported synthesizable Verilog to " << tokens[1] << "\n";
            }
        } else if (cmd == "status") {
            if (!circuit_info.engine) {
                out << "No circuit loaded.\n";
            } else {
                out << "Circuit: '" << circuit_info.circuit_name << "'\n"
                    << "SimTime: " << circuit_info.engine->current_time() << "\n"
                    << "Delta: " << circuit_info.engine->current_delta() << "\n"
                    << "Status: " << status_to_string(circuit_info.engine->status()) << "\n"
                    << "Components: " << circuit_info.engine->netlist().component_count() << "\n"
                    << "Nets: " << circuit_info.engine->netlist().net_count() << "\n"
                    << "VCD active: " << (vcd_dumper && vcd_dumper->is_open() ? "yes" : "no") << "\n";
            }
        } else if (cmd == "reset") {
            if (!circuit_info.engine) {
                out << "No circuit loaded.\n";
            } else {
                circuit_info.engine->reset();
                out << "Simulation reset to T=0, delta=0.\n";
            }
        } else {
            out << "Unknown command: '" << cmd << "'. Type 'help' for commands.\n";
        }
    }

    if (vcd_dumper && circuit_info.engine) {
        circuit_info.engine->remove_listener(vcd_dumper.get());
        vcd_dumper->close();
    }

    out << "Goodbye!\n";
    return 0;
}

} // namespace logicpp::cli
