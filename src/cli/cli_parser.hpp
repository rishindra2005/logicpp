#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <optional>
#include <cstdint>
#include "logicpp/core/types.hpp"

namespace logicpp::cli {

enum class Subcommand {
    None,
    Run,
    ExportVerilog,
    ImportVerilog,
    TruthTable,
    Render,
    Repl,
    Help,
    Version
};

struct KeyValue {
    std::string key;
    std::string value;
};

struct CliOptions {
    Subcommand subcommand{Subcommand::None};
    std::string circuit_path;
    std::string output_path;
    std::string module_name{"top"};
    std::string format{"table"}; // table, csv, markdown

    uint32_t ticks{0};
    bool ticks_specified{false};

    uint32_t deltas{0};
    bool deltas_specified{false};

    std::string vcd_path;
    std::vector<KeyValue> set_pins;
    std::vector<KeyValue> assertions; // --assert and --expect

    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    bool force{false};

    uint32_t width{1920};
    uint32_t height{1080};

    bool show_help{false};
    bool show_version{false};
    std::string error_message;
};

class CliParser {
public:
    static CliOptions parse(int argc, char* argv[]);
    static CliOptions parse(const std::vector<std::string>& args);
    static void print_help(std::string_view app_name = "logicpp-cli");
    static void print_version();

    // Value parsing helper for logic vectors and numbers
    static std::optional<core::LogicVector> parse_logic_vector(std::string_view str, uint8_t target_width = 0);
    static bool evaluate_assertion(const core::LogicVector& actual, std::string_view expected_str);
};

} // namespace logicpp::cli
