#pragma once

#include <string>
#include <vector>
#include <ostream>
#include "logicpp/core/engine.hpp"
#include "circuit_loader.hpp"

namespace logicpp::cli {

struct TruthTableOptions {
    std::vector<std::string> input_names;
    std::vector<std::string> output_names;
    std::string format{"table"}; // table, csv, markdown
    bool force{false};
};

class TruthTableGenerator {
public:
    static bool generate(
        core::SimulationEngine& engine,
        const LoadResult& load_info,
        const TruthTableOptions& options,
        std::ostream& out,
        std::string& error_message
    );
};

} // namespace logicpp::cli
