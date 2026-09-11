#include "test_framework.hpp"
#include <iostream>

void run_types_suite();
void run_event_engine_suite();
void run_netlist_dsu_suite();
void run_components_suite();

int main() {
    std::cout << "==========================================\n";
    std::cout << "Starting LogiCPP Core M1 & M2 Unit Test Suite\n";
    std::cout << "==========================================\n\n";

    std::cout << "--- 1. Logic Types & Contention Suite ---\n";
    run_types_suite();

    std::cout << "\n--- 2. Discrete Event Engine Suite ---\n";
    run_event_engine_suite();

    std::cout << "\n--- 3. Netlist & DSU Elaboration Suite ---\n";
    run_netlist_dsu_suite();

    std::cout << "\n--- 4. Milestone 2 Component Suite ---\n";
    run_components_suite();

    return logicpp::test::test_summary();
}
