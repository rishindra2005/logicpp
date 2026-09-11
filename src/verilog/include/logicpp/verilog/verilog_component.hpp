#pragma once

#include <string>
#include <string_view>
#include <memory>
#include "logicpp/verilog/expected.hpp"
#include <unordered_map>
#include "logicpp/core/component.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/verilog/ast.hpp"
#include "logicpp/verilog/evaluator.hpp"

namespace logicpp::verilog {

class VerilogComponent : public core::Component {
public:
    VerilogComponent(core::ComponentId id, core::Netlist& netlist, std::string_view source_code = "");
    ~VerilogComponent() override = default;

    VerilogComponent(const VerilogComponent&) = delete;
    VerilogComponent& operator=(const VerilogComponent&) = delete;
    VerilogComponent(VerilogComponent&&) noexcept = default;
    VerilogComponent& operator=(VerilogComponent&&) noexcept = default;

    // Simulation Lifecycle
    void reset(core::SimulationEngine& sim) override;
    void evaluate(core::SimulationEngine& sim) override;
    void commit(core::SimulationEngine& sim) override;

    // Source Code & Compilation Management
    [[nodiscard]] const std::string& source_code() const noexcept { return source_code_; }
    [[nodiscard]] const std::string& module_name() const noexcept { return module_name_; }
    [[nodiscard]] const std::vector<core::Port>& ports() const noexcept { return ports_; }

    expected<void, std::string> set_source(core::Netlist& netlist, std::string_view source_code);

    [[nodiscard]] bool has_compile_error() const noexcept { return has_compile_error_; }
    [[nodiscard]] const std::string& compile_error() const noexcept { return compile_error_; }

    void sync_properties(core::Netlist& netlist);

    [[nodiscard]] VerilogEvaluator* evaluator() noexcept { return evaluator_.get(); }
    [[nodiscard]] const VerilogEvaluator* evaluator() const noexcept { return evaluator_.get(); }

private:
    std::string                      source_code_;
    std::string                      module_name_;
    std::unique_ptr<ast::ModuleNode> ast_module_;
    std::unique_ptr<VerilogEvaluator> evaluator_;
    bool                             has_compile_error_{false};
    std::string                      compile_error_;

    expected<void, std::string> compile_and_reconcile(core::Netlist& netlist, std::string_view source_code);
};

void register_verilog_component(core::ComponentRegistry& reg);

} // namespace logicpp::verilog

namespace logicpp::core {
    using VerilogComponent = ::logicpp::verilog::VerilogComponent;
}
