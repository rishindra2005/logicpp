#pragma once

#include <string>
#include <iostream>
#include "scenario_runner.hpp"

namespace logicpp::verifier {

class VerifierRepl {
public:
    explicit VerifierRepl(ScenarioRunner& runner);

    int run(std::istream& in = std::cin, std::ostream& out = std::cout);
    bool executeCommand(const std::string& line, std::ostream& out = std::cout);

private:
    void printHelp(std::ostream& out);
    void printStatus(std::ostream& out);

    ScenarioRunner& runner_;
    bool running_{true};
    ScenarioReport session_report_;
    int step_counter_{0};
};

} // namespace logicpp::verifier
