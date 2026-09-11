#include "cli_parser.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <charconv>

namespace logicpp::cli {

namespace {

std::string to_lower(std::string_view sv) {
    std::string s(sv);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::optional<KeyValue> parse_key_value(std::string_view sv) {
    auto eq_pos = sv.find('=');
    if (eq_pos == std::string_view::npos || eq_pos == 0 || eq_pos + 1 > sv.size()) {
        return std::nullopt;
    }
    return KeyValue{
        .key = std::string(sv.substr(0, eq_pos)),
        .value = std::string(sv.substr(eq_pos + 1))
    };
}

std::vector<std::string> split_comma(std::string_view sv) {
    std::vector<std::string> res;
    size_t start = 0;
    while (start < sv.size()) {
        auto comma = sv.find(',', start);
        if (comma == std::string_view::npos) {
            res.emplace_back(sv.substr(start));
            break;
        }
        res.emplace_back(sv.substr(start, comma - start));
        start = comma + 1;
    }
    return res;
}

} // namespace

CliOptions CliParser::parse(int argc, char* argv[]) {
    std::vector<std::string> args;
    args.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }
    return parse(args);
}

CliOptions CliParser::parse(const std::vector<std::string>& args) {
    CliOptions opt;
    if (args.empty()) {
        opt.error_message = "No arguments provided";
        return opt;
    }

    size_t idx = 1; // skip binary name if present

    if (idx >= args.size()) {
        opt.show_help = true;
        return opt;
    }

    // Check for global flags like --help or --version before subcommand
    if (args[idx] == "--help" || args[idx] == "-h") {
        opt.show_help = true;
        opt.subcommand = Subcommand::Help;
        return opt;
    }
    if (args[idx] == "--version" || args[idx] == "-v") {
        opt.show_version = true;
        opt.subcommand = Subcommand::Version;
        return opt;
    }

    std::string subcmd_str = to_lower(args[idx]);
    idx++;

    if (subcmd_str == "run") {
        opt.subcommand = Subcommand::Run;
    } else if (subcmd_str == "export-verilog") {
        opt.subcommand = Subcommand::ExportVerilog;
    } else if (subcmd_str == "import-verilog") {
        opt.subcommand = Subcommand::ImportVerilog;
    } else if (subcmd_str == "truth-table") {
        opt.subcommand = Subcommand::TruthTable;
    } else if (subcmd_str == "render") {
        opt.subcommand = Subcommand::Render;
    } else if (subcmd_str == "repl") {
        opt.subcommand = Subcommand::Repl;
    } else if (subcmd_str == "help") {
        opt.subcommand = Subcommand::Help;
        opt.show_help = true;
        return opt;
    } else if (subcmd_str == "version") {
        opt.subcommand = Subcommand::Version;
        opt.show_version = true;
        return opt;
    } else {
        opt.error_message = "Unknown subcommand: " + args[idx - 1];
        return opt;
    }

    // Parse arguments and options for the subcommand
    bool positional_assigned = false;

    while (idx < args.size()) {
        const std::string& arg = args[idx];

        if (arg == "--help" || arg == "-h") {
            opt.show_help = true;
            return opt;
        } else if (arg == "--ticks" || arg == "-t") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --ticks";
                return opt;
            }
            try {
                opt.ticks = static_cast<uint32_t>(std::stoul(args[++idx]));
                opt.ticks_specified = true;
            } catch (...) {
                opt.error_message = "Invalid integer for --ticks: " + args[idx];
                return opt;
            }
        } else if (arg == "--deltas" || arg == "-d") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --deltas";
                return opt;
            }
            try {
                opt.deltas = static_cast<uint32_t>(std::stoul(args[++idx]));
                opt.deltas_specified = true;
            } catch (...) {
                opt.error_message = "Invalid integer for --deltas: " + args[idx];
                return opt;
            }
        } else if (arg == "-o" || arg == "--output") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for " + arg;
                return opt;
            }
            opt.output_path = args[++idx];
        } else if (arg == "--vcd") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --vcd";
                return opt;
            }
            opt.vcd_path = args[++idx];
        } else if (arg == "--set" || arg == "--poke") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for " + arg;
                return opt;
            }
            auto kv = parse_key_value(args[++idx]);
            if (!kv) {
                opt.error_message = "Invalid key-value format for " + arg + ": expected Pin=Value";
                return opt;
            }
            opt.set_pins.push_back(std::move(*kv));
        } else if (arg == "--assert" || arg == "--expect") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for " + arg;
                return opt;
            }
            auto kv = parse_key_value(args[++idx]);
            if (!kv) {
                opt.error_message = "Invalid key-value format for " + arg + ": expected Pin=Value";
                return opt;
            }
            opt.assertions.push_back(std::move(*kv));
        } else if (arg == "--inputs") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --inputs";
                return opt;
            }
            opt.inputs = split_comma(args[++idx]);
        } else if (arg == "--outputs") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --outputs";
                return opt;
            }
            opt.outputs = split_comma(args[++idx]);
        } else if (arg == "--format" || arg == "-f") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --format";
                return opt;
            }
            opt.format = to_lower(args[++idx]);
        } else if (arg == "--force") {
            opt.force = true;
        } else if (arg == "--width") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --width";
                return opt;
            }
            try {
                opt.width = static_cast<uint32_t>(std::stoul(args[++idx]));
            } catch (...) {
                opt.error_message = "Invalid integer for --width: " + args[idx];
                return opt;
            }
        } else if (arg == "--height") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --height";
                return opt;
            }
            try {
                opt.height = static_cast<uint32_t>(std::stoul(args[++idx]));
            } catch (...) {
                opt.error_message = "Invalid integer for --height: " + args[idx];
                return opt;
            }
        } else if (arg == "--module-name") {
            if (idx + 1 >= args.size()) {
                opt.error_message = "Missing value for --module-name";
                return opt;
            }
            opt.module_name = args[++idx];
        } else if (!arg.empty() && arg[0] == '-') {
            opt.error_message = "Unknown option: " + arg;
            return opt;
        } else {
            // Positional argument
            if (!positional_assigned) {
                opt.circuit_path = arg;
                positional_assigned = true;
            } else {
                opt.error_message = "Unexpected positional argument: " + arg;
                return opt;
            }
        }
        idx++;
    }

    // Validate requirements per subcommand
    switch (opt.subcommand) {
        case Subcommand::Run:
            if (opt.circuit_path.empty()) {
                opt.error_message = "Missing required circuit file path for 'run'";
            }
            break;
        case Subcommand::ExportVerilog:
            if (opt.circuit_path.empty()) {
                opt.error_message = "Missing required circuit file path for 'export-verilog'";
            } else if (opt.output_path.empty()) {
                opt.error_message = "Missing required output path (-o) for 'export-verilog'";
            }
            break;
        case Subcommand::ImportVerilog:
            if (opt.circuit_path.empty()) {
                opt.error_message = "Missing required Verilog input file path for 'import-verilog'";
            } else if (opt.output_path.empty()) {
                opt.error_message = "Missing required output path (-o) for 'import-verilog'";
            }
            break;
        case Subcommand::TruthTable:
            if (opt.circuit_path.empty()) {
                opt.error_message = "Missing required circuit file path for 'truth-table'";
            }
            break;
        case Subcommand::Render:
            if (opt.circuit_path.empty()) {
                opt.error_message = "Missing required circuit file path for 'render'";
            } else if (opt.output_path.empty()) {
                opt.error_message = "Missing required output path (-o) for 'render'";
            }
            break;
        case Subcommand::Repl:
            // Positional circuit path is optional for repl
            break;
        default:
            break;
    }

    return opt;
}

void CliParser::print_help(std::string_view app_name) {
    std::cout << "LogiCPP Headless Command-Line Interface (logicpp-cli)\n"
              << "Usage: " << app_name << " <subcommand> [options] [arguments]\n\n"
              << "Subcommands:\n"
              << "  run <circuit.logcpp>           Run simulation headless\n"
              << "    --ticks N                    Step simulation for N clock ticks\n"
              << "    --deltas M                   Step simulation for M delta cycles\n"
              << "    --vcd <file.vcd>             Dump waveform trace in IEEE 1364 VCD format\n"
              << "    --set <Pin=Val>              Drive input pin before simulation\n"
              << "    --assert <Pin=Val>           Verify expected pin/net value after run\n"
              << "    --expect <Pin=Val>           Alias for --assert\n\n"
              << "  export-verilog <circuit.logcpp> -o <out.v>  Export synthesizable Verilog-2001\n"
              << "    --module-name <name>         Top module name (default: circuit name or 'top')\n\n"
              << "  import-verilog <module.v> -o <out.logcpp>   Import Verilog module to circuit JSON\n\n"
              << "  truth-table <circuit.logcpp>   Generate combinatorial truth table\n"
              << "    --inputs <A,B,...>           Input pins to enumerate (auto-detected if omitted)\n"
              << "    --outputs <Y,Z,...>          Output pins to evaluate (auto-detected if omitted)\n"
              << "    --format <table|csv|markdown> Output format (default: table)\n"
              << "    --force                      Force execution when inputs exceed 16 bits\n\n"
              << "  render <circuit.logcpp> -o <out.png>  Headless schematic rasterization to PNG\n"
              << "    --width W                    Image width in pixels (default: 1920)\n"
              << "    --height H                   Image height in pixels (default: 1080)\n\n"
              << "  repl [circuit.logcpp]          Launch interactive simulation shell\n\n"
              << "Global Options:\n"
              << "  -h, --help                     Display this help message\n"
              << "  -v, --version                  Display version information\n";
}

void CliParser::print_version() {
    std::cout << "logicpp-cli version 1.0.0 (LogiCPP Digital Logic EDA Suite)\n"
              << "Built with C++20 and Qt 6\n";
}

std::optional<core::LogicVector> CliParser::parse_logic_vector(std::string_view str, uint8_t target_width) {
    if (str.empty()) return std::nullopt;

    // Single logic state characters
    if (str.size() == 1) {
        char c = str[0];
        uint8_t w = (target_width > 0) ? target_width : 1;
        if (c == '0') return core::LogicVector::from_uint64(w, 0);
        if (c == '1') return core::LogicVector::from_uint64(w, 1);
        if (c == 'x' || c == 'X') return core::LogicVector::all_x(w);
        if (c == 'z' || c == 'Z') return core::LogicVector(w, core::Logic4::Z);
    }

    // Try core::LogicVector::from_string
    auto res = core::LogicVector::from_string(str);
    if (res) {
        if (target_width > 0 && res->width() != target_width) {
            if (res->is_fully_known()) {
                return core::LogicVector::from_uint64(target_width, *res->to_uint64());
            }
        }
        return res;
    }

    // Try parsing as uint64 with auto-radix (0x, 0b, dec)
    try {
        size_t idx = 0;
        std::string s(str);
        int base = 10;
        if (s.starts_with("0x") || s.starts_with("0X")) {
            base = 16;
        } else if (s.starts_with("0b") || s.starts_with("0B")) {
            base = 2;
            s = s.substr(2);
        }
        uint64_t val = std::stoull(s, &idx, base);
        uint8_t w = (target_width > 0) ? target_width : 64;
        return core::LogicVector::from_uint64(w, val);
    } catch (...) {
        // Fallback: check if entire string is 'x' or 'z'
        bool all_x = true;
        bool all_z = true;
        for (char c : str) {
            if (c != 'x' && c != 'X') all_x = false;
            if (c != 'z' && c != 'Z') all_z = false;
        }
        uint8_t w = (target_width > 0) ? target_width : static_cast<uint8_t>(str.size());
        if (all_x) return core::LogicVector::all_x(w);
        if (all_z) return core::LogicVector(w, core::Logic4::Z);
    }

    return std::nullopt;
}

bool CliParser::evaluate_assertion(const core::LogicVector& actual, std::string_view expected_str) {
    if (expected_str.empty()) return false;

    // Special handling for X (unknown)
    if (expected_str == "X" || expected_str == "x") {
        return actual.has_unknown() || actual == core::LogicVector::all_x(actual.width());
    }

    // Special handling for Z (high impedance)
    if (expected_str == "Z" || expected_str == "z") {
        return actual.has_hiz() || actual == core::LogicVector(actual.width(), core::Logic4::Z);
    }

    // If expected is 0 or 1 on 1-bit or multi-bit
    if (actual.width() == 1) {
        if (expected_str == "0") return actual.is_fully_known() && *actual.to_uint64() == 0;
        if (expected_str == "1") return actual.is_fully_known() && *actual.to_uint64() == 1;
    }

    // Check string match with hex string
    std::string hex_str = actual.to_hex_string(true); // e.g. "0x00"
    if (to_lower(hex_str) == to_lower(expected_str)) return true;

    // Numeric comparison
    try {
        std::string exp(expected_str);
        int base = 10;
        if (exp.starts_with("0x") || exp.starts_with("0X")) {
            base = 16;
        } else if (exp.starts_with("0b") || exp.starts_with("0B")) {
            base = 2;
            exp = exp.substr(2);
        } else if (exp.find('\'') != std::string::npos) {
            // Verilog literal like 8'h00 or 8'b0
            auto parsed = core::LogicVector::from_string(exp);
            if (parsed && actual.is_fully_known() && parsed->is_fully_known()) {
                return (*actual.to_uint64() & actual.mask()) == (*parsed->to_uint64() & parsed->mask());
            }
        }
        uint64_t expected_val = std::stoull(exp, nullptr, base);
        if (actual.is_fully_known()) {
            return (*actual.to_uint64() & actual.mask()) == (expected_val & actual.mask());
        }
    } catch (...) {
    }

    // Vector comparison via parse_logic_vector
    auto parsed_opt = parse_logic_vector(expected_str, actual.width());
    if (parsed_opt) {
        if (actual == *parsed_opt) return true;
        if (actual.is_fully_known() && parsed_opt->is_fully_known()) {
            return (*actual.to_uint64() & actual.mask()) == (*parsed_opt->to_uint64() & parsed_opt->mask());
        }
    }

    return false;
}

} // namespace logicpp::cli
