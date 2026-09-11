#pragma once

#include <string>
#include <iostream>
#include <memory>
#include "circuit_loader.hpp"
#include "vcd_dumper.hpp"

namespace logicpp::cli {

class SimulationRepl {
public:
    static int run(
        const std::string& initial_circuit_path = "",
        std::istream& in = std::cin,
        std::ostream& out = std::cout
    );
};

} // namespace logicpp::cli
