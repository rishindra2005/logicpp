#pragma once

#include <string>
#include <string_view>
#include "logicpp/verilog/expected.hpp"
#include "logicpp/core/netlist.hpp"

namespace logicpp::verilog {

struct ExporterOptions {
    bool include_header_comment{true};
    bool emit_timescale{false};
    std::string timescale{"1ns/1ps"};
};

class VerilogExporter {
public:
    explicit VerilogExporter(ExporterOptions options = {});

    [[nodiscard]] expected<std::string, std::string> export_netlist(
        const core::Netlist& netlist,
        std::string_view top_module_name = "top"
    ) const;

    [[nodiscard]] expected<void, std::string> export_to_file(
        const core::Netlist& netlist,
        std::string_view top_module_name,
        std::string_view file_path
    ) const;

private:
    ExporterOptions options_;
};

} // namespace logicpp::verilog
