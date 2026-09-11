#pragma once

#include <string>
#include <string_view>
#include "logicpp/verilog/expected.hpp"
#include <memory>
#include "logicpp/core/netlist.hpp"

namespace logicpp::verilog {

struct ImportError {
    std::string message;
};

class VerilogImporter {
public:
    VerilogImporter() = default;

    [[nodiscard]] expected<std::unique_ptr<core::Netlist>, ImportError> import_source(
        std::string_view source
    );

    [[nodiscard]] expected<std::unique_ptr<core::Netlist>, ImportError> import_file(
        const std::string& filepath
    );

    [[nodiscard]] expected<void, ImportError> import_to_json_file(
        std::string_view verilog_file_path,
        std::string_view output_json_path
    );
};

} // namespace logicpp::verilog
