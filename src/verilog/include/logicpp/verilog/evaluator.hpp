#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <memory>
#include "logicpp/core/types.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/verilog/ast.hpp"

namespace logicpp::verilog {

struct EvaluatorConfig {
    uint32_t max_loop_iterations{1000};
    uint32_t max_cascade_iterations{64};
};

struct SignalState {
    std::string       name;
    uint8_t           width{1};
    int32_t           msb{0};
    int32_t           lsb{0};
    bool              is_signed{false};
    bool              is_reg{false};
    bool              is_port{false};
    ast::PortDirection direction{ast::PortDirection::Input};

    core::LogicVector current_value{1, core::Logic4::Zero};
    core::LogicVector previous_value{1, core::Logic4::Zero};
};

struct NbaEntry {
    enum class TargetKind : uint8_t { Full, BitSelect, PartSelect, Concat };
    TargetKind                     kind{TargetKind::Full};
    std::string                    target_name;
    uint8_t                        start_bit{0};
    uint8_t                        length{1};
    std::vector<std::string>       concat_targets;
    std::vector<uint8_t>           concat_widths;
    core::LogicVector              value{1, core::Logic4::Zero};
};

class VerilogEvaluator {
public:
    /// \brief Construct evaluator borrowing an external ModuleNode reference.
    /// \warning The caller must ensure module_node outlives this evaluator instance.
    explicit VerilogEvaluator(const ast::ModuleNode& module_node, EvaluatorConfig config = {});
    /// \brief Construct evaluator taking shared ownership of a ModuleNode.
    explicit VerilogEvaluator(std::shared_ptr<const ast::ModuleNode> module_ptr, EvaluatorConfig config = {});

    void initialize();
    void set_input(std::string_view port_name, const core::LogicVector& value);
    [[nodiscard]] const core::LogicVector& get_output(std::string_view port_name) const;

    [[nodiscard]] const core::LogicVector& get_signal_value(std::string_view name) const;
    void set_signal_value(std::string_view name, const core::LogicVector& val);
    [[nodiscard]] bool is_registered_output(std::string_view port_name) const noexcept;

    // Simulation Phase Hooks
    void evaluate_active();
    void evaluate_active_phase(core::SimulationEngine& sim);
    void commit_nba();
    void commit_delta_phase(core::SimulationEngine& sim);
    void latch_previous_values();

    // Expression & Statement Evaluation
    [[nodiscard]] core::LogicVector evaluate_expression(const ast::Expression& expr, uint8_t context_width = 0);
    void execute_statement(const ast::Statement& stmt);
    bool assign_to_lhs(const ast::Lhs& lhs, const core::LogicVector& rhs);
    void queue_nba(const ast::Lhs& lhs, const core::LogicVector& rhs);

    void evaluate_continuous_assigns();

private:
    std::shared_ptr<const ast::ModuleNode> module_owner_{nullptr};
    const ast::ModuleNode& module_;
    EvaluatorConfig        config_;

    std::unordered_map<std::string, SignalState>       signals_;
    std::unordered_map<std::string, core::LogicVector> parameters_;
    std::vector<NbaEntry>                              pending_nba_;

    [[nodiscard]] bool check_sensitivity(const ast::SensitivityList& sens) const;
    [[nodiscard]] bool is_expression_signed(const ast::Expression& expr) const;
    [[nodiscard]] uint8_t get_target_width(const ast::Lhs& lhs) const;
};

using BehavioralEvaluator = VerilogEvaluator;

} // namespace logicpp::verilog
