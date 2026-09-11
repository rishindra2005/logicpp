#pragma once

#include <string>
#include <string_view>
#include <memory>
#include <vector>
#include <unordered_map>
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/component.hpp"

namespace logicpp::cli {

struct LoadResult {
    bool success{true};
    std::string error_message;
    std::unique_ptr<core::SimulationEngine> engine;
    std::unordered_map<std::string, core::PinId> pin_by_name;
    std::unordered_map<std::string, core::NetId> net_by_name;
    std::unordered_map<std::string, core::Component*> component_by_name;
    std::vector<std::string> input_pin_names;
    std::vector<std::string> output_pin_names;
    std::string circuit_name;

    // Helper lookup to resolve name to PinId or NetId
    [[nodiscard]] std::optional<core::PinId> find_pin(std::string_view name) const;
    [[nodiscard]] std::optional<core::NetId> find_net(std::string_view name) const;
};

class CircuitLoader {
public:
    static LoadResult load_circuit(const std::string& filepath);
    static LoadResult load_from_json_string(std::string_view json_content);
};

} // namespace logicpp::cli
