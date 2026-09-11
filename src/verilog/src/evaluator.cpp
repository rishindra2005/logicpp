#include "logicpp/verilog/evaluator.hpp"
#include <algorithm>
#include <iostream>

namespace logicpp::verilog {

namespace {

constexpr bool is_posedge(core::Logic4 old_val, core::Logic4 new_val) noexcept {
    return (old_val == core::Logic4::Zero && (new_val == core::Logic4::One || new_val == core::Logic4::X || new_val == core::Logic4::Z))
        || ((old_val == core::Logic4::X || old_val == core::Logic4::Z) && new_val == core::Logic4::One);
}

constexpr bool is_negedge(core::Logic4 old_val, core::Logic4 new_val) noexcept {
    return (old_val == core::Logic4::One && (new_val == core::Logic4::Zero || new_val == core::Logic4::X || new_val == core::Logic4::Z))
        || ((old_val == core::Logic4::X || old_val == core::Logic4::Z) && new_val == core::Logic4::Zero);
}

bool match_casez(const core::LogicVector& expr, const core::LogicVector& pat) noexcept {
    uint8_t w = std::max(expr.width(), pat.width());
    for (uint8_t i = 0; i < w; ++i) {
        core::Logic4 b_expr = (i < expr.width()) ? expr.get_bit(i) : core::Logic4::Zero;
        core::Logic4 b_pat  = (i < pat.width()) ? pat.get_bit(i) : core::Logic4::Zero;
        if (b_expr == core::Logic4::Z || b_pat == core::Logic4::Z) continue;
        if (b_expr != b_pat) return false;
    }
    return true;
}

bool match_casex(const core::LogicVector& expr, const core::LogicVector& pat) noexcept {
    uint8_t w = std::max(expr.width(), pat.width());
    for (uint8_t i = 0; i < w; ++i) {
        core::Logic4 b_expr = (i < expr.width()) ? expr.get_bit(i) : core::Logic4::Zero;
        core::Logic4 b_pat  = (i < pat.width()) ? pat.get_bit(i) : core::Logic4::Zero;
        if (b_expr == core::Logic4::X || b_expr == core::Logic4::Z ||
            b_pat  == core::Logic4::X || b_pat  == core::Logic4::Z) continue;
        if (b_expr != b_pat) return false;
    }
    return true;
}

core::LogicVector merge_ternary(const core::LogicVector& a, const core::LogicVector& b) {
    uint8_t w = std::max(a.width(), b.width());
    core::LogicVector res(w, core::Logic4::Zero);
    for (uint8_t i = 0; i < w; ++i) {
        core::Logic4 ba = (i < a.width()) ? a.get_bit(i) : core::Logic4::Zero;
        core::Logic4 bb = (i < b.width()) ? b.get_bit(i) : core::Logic4::Zero;
        res.set_bit(i, (ba == bb) ? ba : core::Logic4::X);
    }
    return res;
}

} // namespace

VerilogEvaluator::VerilogEvaluator(const ast::ModuleNode& module_node, EvaluatorConfig config)
    : module_owner_(nullptr), module_(module_node), config_(config) {
    initialize();
}

VerilogEvaluator::VerilogEvaluator(std::shared_ptr<const ast::ModuleNode> module_ptr, EvaluatorConfig config)
    : module_owner_(std::move(module_ptr)), module_(*module_owner_), config_(config) {
    initialize();
}

void VerilogEvaluator::initialize() {
    signals_.clear();
    parameters_.clear();
    pending_nba_.clear();

    // 1. Initialize parameters
    for (const auto& param : module_.parameters) {
        if (param.default_value) {
            parameters_[param.name] = evaluate_expression(*param.default_value);
        } else {
            parameters_[param.name] = core::LogicVector(32, core::Logic4::Zero);
        }
    }

    // 2. Initialize ports
    for (const auto& port : module_.ports) {
        uint8_t w = port.range.has_value() ? port.range->resolved_width : 1;
        int32_t msb = port.range.has_value() ? port.range->resolved_msb : 0;
        int32_t lsb = port.range.has_value() ? port.range->resolved_lsb : 0;

        SignalState sig{
            .name = port.name,
            .width = w,
            .msb = msb,
            .lsb = lsb,
            .is_signed = port.is_signed,
            .is_reg = port.is_reg,
            .is_port = true,
            .direction = port.direction,
            .current_value = core::LogicVector(w, core::Logic4::Zero),
            .previous_value = core::LogicVector(w, core::Logic4::Zero)
        };
        signals_[port.name] = std::move(sig);
    }

    // 3. Initialize nets
    for (const auto& net : module_.nets) {
        if (signals_.contains(net.name)) continue; // already declared as port

        uint8_t w = net.range.has_value() ? net.range->resolved_width : 1;
        int32_t msb = net.range.has_value() ? net.range->resolved_msb : 0;
        int32_t lsb = net.range.has_value() ? net.range->resolved_lsb : 0;

        SignalState sig{
            .name = net.name,
            .width = w,
            .msb = msb,
            .lsb = lsb,
            .is_signed = net.is_signed,
            .is_reg = false,
            .is_port = false,
            .direction = ast::PortDirection::Input,
            .current_value = core::LogicVector(w, core::Logic4::Zero),
            .previous_value = core::LogicVector(w, core::Logic4::Zero)
        };
        signals_[net.name] = std::move(sig);
    }

    // 4. Initialize regs
    for (const auto& reg : module_.regs) {
        if (signals_.contains(reg.name)) {
            signals_[reg.name].is_reg = true;
            continue;
        }

        uint8_t w = reg.range.has_value() ? reg.range->resolved_width : 1;
        int32_t msb = reg.range.has_value() ? reg.range->resolved_msb : 0;
        int32_t lsb = reg.range.has_value() ? reg.range->resolved_lsb : 0;

        SignalState sig{
            .name = reg.name,
            .width = w,
            .msb = msb,
            .lsb = lsb,
            .is_signed = reg.is_signed,
            .is_reg = true,
            .is_port = false,
            .direction = ast::PortDirection::Input,
            .current_value = core::LogicVector(w, core::Logic4::Zero),
            .previous_value = core::LogicVector(w, core::Logic4::Zero)
        };
        signals_[reg.name] = std::move(sig);
    }

    // 5. Execute initial blocks
    for (const auto& init_blk : module_.initial_blocks) {
        if (init_blk.body) {
            execute_statement(*init_blk.body);
        }
    }

    // 6. Evaluate initial continuous assignments
    evaluate_continuous_assigns();

    // 7. Evaluate combinational always @* blocks at time 0
    for (const auto& blk : module_.always_blocks) {
        if (blk.sensitivity.kind == ast::SensitivityKind::Star) {
            if (blk.body) {
                execute_statement(*blk.body);
            }
        }
    }

    // 8. Cascade continuous assignments if always @* updated signals
    evaluate_continuous_assigns();

    // 9. Latch history for clean edge detection
    latch_previous_values();
}

void VerilogEvaluator::set_input(std::string_view port_name, const core::LogicVector& value) {
    auto it = signals_.find(std::string(port_name));
    if (it != signals_.end()) {
        if (it->second.width == value.width()) {
            it->second.current_value = value;
        } else {
            // Resize / slice or zero-extend to port width
            core::LogicVector resized(it->second.width, core::Logic4::Zero);
            for (uint8_t i = 0; i < it->second.width; ++i) {
                resized.set_bit(i, (i < value.width()) ? value.get_bit(i) : core::Logic4::Zero);
            }
            it->second.current_value = resized;
        }
    }
}

const core::LogicVector& VerilogEvaluator::get_output(std::string_view port_name) const {
    static const core::LogicVector s_zero(1, core::Logic4::Zero);
    auto it = signals_.find(std::string(port_name));
    if (it != signals_.end()) {
        return it->second.current_value;
    }
    return s_zero;
}

const core::LogicVector& VerilogEvaluator::get_signal_value(std::string_view name) const {
    return get_output(name);
}

void VerilogEvaluator::set_signal_value(std::string_view name, const core::LogicVector& val) {
    set_input(name, val);
}

bool VerilogEvaluator::is_registered_output(std::string_view port_name) const noexcept {
    auto it = signals_.find(std::string(port_name));
    if (it != signals_.end()) {
        return it->second.is_reg;
    }
    return false;
}

bool VerilogEvaluator::check_sensitivity(const ast::SensitivityList& sens) const {
    if (sens.kind == ast::SensitivityKind::Star) {
        // Trigger if any signal changed
        for (const auto& [name, sig] : signals_) {
            if (sig.current_value != sig.previous_value) {
                return true;
            }
        }
        return false;
    }

    for (const auto& ev : sens.events) {
        auto it = signals_.find(ev.signal_name);
        if (it == signals_.end()) continue;

        if (ev.edge == ast::EdgeType::AnyChange) {
            if (it->second.previous_value != it->second.current_value) return true;
        } else {
            core::Logic4 old_bit = it->second.previous_value.get_bit(0);
            core::Logic4 new_bit = it->second.current_value.get_bit(0);
            if (ev.edge == ast::EdgeType::Posedge && is_posedge(old_bit, new_bit)) return true;
            if (ev.edge == ast::EdgeType::Negedge && is_negedge(old_bit, new_bit)) return true;
        }
    }

    return false;
}

void VerilogEvaluator::evaluate_active() {
    // 1. Evaluate continuous assignments first
    evaluate_continuous_assigns();

    // 2. Evaluate triggered always blocks
    for (const auto& blk : module_.always_blocks) {
        if (check_sensitivity(blk.sensitivity)) {
            if (blk.body) {
                execute_statement(*blk.body);
            }
        }
    }

    // 3. Cascade continuous assigns if blocking statements updated nets
    evaluate_continuous_assigns();
}

void VerilogEvaluator::evaluate_active_phase(core::SimulationEngine&) {
    evaluate_active();
}

void VerilogEvaluator::commit_nba() {
    for (const auto& entry : pending_nba_) {
        if (entry.kind == NbaEntry::TargetKind::Full) {
            auto it = signals_.find(entry.target_name);
            if (it != signals_.end()) {
                if (it->second.width == entry.value.width()) {
                    it->second.current_value = entry.value;
                } else {
                    core::LogicVector val(it->second.width, core::Logic4::Zero);
                    for (uint8_t i = 0; i < it->second.width; ++i) {
                        val.set_bit(i, (i < entry.value.width()) ? entry.value.get_bit(i) : core::Logic4::Zero);
                    }
                    it->second.current_value = val;
                }
            }
        } else if (entry.kind == NbaEntry::TargetKind::BitSelect) {
            auto it = signals_.find(entry.target_name);
            if (it != signals_.end() && entry.start_bit < it->second.width) {
                it->second.current_value.set_bit(entry.start_bit, entry.value.get_bit(0));
            }
        } else if (entry.kind == NbaEntry::TargetKind::PartSelect) {
            auto it = signals_.find(entry.target_name);
            if (it != signals_.end()) {
                for (uint8_t i = 0; i < entry.length; ++i) {
                    if (entry.start_bit + i < it->second.width) {
                        it->second.current_value.set_bit(static_cast<uint8_t>(entry.start_bit + i), entry.value.get_bit(i));
                    }
                }
            }
        } else if (entry.kind == NbaEntry::TargetKind::Concat) {
            uint8_t shift = 0;
            for (size_t i = entry.concat_targets.size(); i > 0; --i) {
                size_t idx = i - 1;
                const auto& tname = entry.concat_targets[idx];
                uint8_t tw = entry.concat_widths[idx];
                core::LogicVector s = entry.value.slice(shift, tw);
                auto it = signals_.find(tname);
                if (it != signals_.end()) {
                    it->second.current_value = s;
                }
                shift = static_cast<uint8_t>(shift + tw);
            }
        }
    }
    pending_nba_.clear();

    evaluate_continuous_assigns();
}

void VerilogEvaluator::commit_delta_phase(core::SimulationEngine&) {
    commit_nba();
    latch_previous_values();
}

void VerilogEvaluator::latch_previous_values() {
    for (auto& [name, sig] : signals_) {
        sig.previous_value = sig.current_value;
    }
}

void VerilogEvaluator::evaluate_continuous_assigns() {
    for (uint32_t iter = 0; iter < config_.max_cascade_iterations; ++iter) {
        bool changed = false;
        for (const auto& assign_node : module_.continuous_assigns) {
            uint8_t target_w = get_target_width(*assign_node.lhs);
            core::LogicVector rhs_val = evaluate_expression(*assign_node.rhs, target_w);
            if (rhs_val.width() != target_w) {
                core::LogicVector adjusted(target_w, core::Logic4::Zero);
                for (uint8_t i = 0; i < target_w; ++i) {
                    adjusted.set_bit(i, (i < rhs_val.width()) ? rhs_val.get_bit(i) : core::Logic4::Zero);
                }
                rhs_val = adjusted;
            }

            if (assign_to_lhs(*assign_node.lhs, rhs_val)) {
                changed = true;
            }
        }
        if (!changed) break;
    }
}

uint8_t VerilogEvaluator::get_target_width(const ast::Lhs& lhs) const {
    if (auto* ident = std::get_if<ast::LhsIdent>(&lhs.node)) {
        auto it = signals_.find(ident->name);
        if (it != signals_.end()) return it->second.width;
        return 1;
    }
    if (std::holds_alternative<ast::LhsBitSelect>(lhs.node)) {
        return 1;
    }
    if (auto* part_sel = std::get_if<ast::LhsPartSelect>(&lhs.node)) {
        int32_t msb = static_cast<int32_t>(const_cast<VerilogEvaluator*>(this)->evaluate_expression(*part_sel->msb).to_int64_lossy());
        int32_t lsb = static_cast<int32_t>(const_cast<VerilogEvaluator*>(this)->evaluate_expression(*part_sel->lsb).to_int64_lossy());
        return static_cast<uint8_t>(std::abs(msb - lsb) + 1);
    }
    if (auto* concat = std::get_if<ast::LhsConcat>(&lhs.node)) {
        uint8_t total = 0;
        for (const auto& t : concat->targets) {
            total = static_cast<uint8_t>(total + get_target_width(*t));
        }
        return total;
    }
    return 1;
}

bool VerilogEvaluator::assign_to_lhs(const ast::Lhs& lhs, const core::LogicVector& rhs) {
    if (auto* ident = std::get_if<ast::LhsIdent>(&lhs.node)) {
        auto it = signals_.find(ident->name);
        if (it != signals_.end()) {
            core::LogicVector new_val(it->second.width, core::Logic4::Zero);
            if (it->second.width == rhs.width()) {
                new_val = rhs;
            } else {
                for (uint8_t i = 0; i < it->second.width; ++i) {
                    new_val.set_bit(i, (i < rhs.width()) ? rhs.get_bit(i) : core::Logic4::Zero);
                }
            }
            if (it->second.current_value != new_val) {
                it->second.current_value = std::move(new_val);
                return true;
            }
        }
        return false;
    } else if (auto* bit_sel = std::get_if<ast::LhsBitSelect>(&lhs.node)) {
        auto it = signals_.find(bit_sel->name);
        if (it != signals_.end()) {
            int64_t raw_idx = evaluate_expression(*bit_sel->index).to_int64_lossy();
            int64_t norm_idx = raw_idx - it->second.lsb;
            if (norm_idx >= 0 && static_cast<uint64_t>(norm_idx) < it->second.width) {
                uint8_t idx = static_cast<uint8_t>(norm_idx);
                core::Logic4 old_bit = it->second.current_value.get_bit(idx);
                core::Logic4 new_bit = rhs.get_bit(0);
                if (old_bit != new_bit) {
                    it->second.current_value.set_bit(idx, new_bit);
                    return true;
                }
            }
        }
        return false;
    } else if (auto* part_sel = std::get_if<ast::LhsPartSelect>(&lhs.node)) {
        auto it = signals_.find(part_sel->name);
        if (it != signals_.end()) {
            int32_t msb = static_cast<int32_t>(evaluate_expression(*part_sel->msb).to_int64_lossy());
            int32_t lsb = static_cast<int32_t>(evaluate_expression(*part_sel->lsb).to_int64_lossy());
            int32_t min_idx = std::min(msb, lsb);
            int32_t norm_start = min_idx - it->second.lsb;
            uint8_t len = static_cast<uint8_t>(std::abs(msb - lsb) + 1);
            bool any_changed = false;
            for (uint8_t i = 0; i < len; ++i) {
                int32_t bit_idx = norm_start + i;
                if (bit_idx >= 0 && static_cast<uint64_t>(bit_idx) < it->second.width) {
                    uint8_t idx = static_cast<uint8_t>(bit_idx);
                    core::Logic4 old_bit = it->second.current_value.get_bit(idx);
                    core::Logic4 new_bit = (i < rhs.width()) ? rhs.get_bit(i) : core::Logic4::Zero;
                    if (old_bit != new_bit) {
                        it->second.current_value.set_bit(idx, new_bit);
                        any_changed = true;
                    }
                }
            }
            return any_changed;
        }
        return false;
    } else if (auto* concat = std::get_if<ast::LhsConcat>(&lhs.node)) {
        // Concatenation: first element gets upper bits, last element gets lower bits
        uint8_t total_w = 0;
        std::vector<uint8_t> widths;
        for (const auto& t : concat->targets) {
            uint8_t w = get_target_width(*t);
            widths.push_back(w);
            total_w = static_cast<uint8_t>(total_w + w);
        }

        core::LogicVector rhs_adj = rhs;
        if (rhs_adj.width() < total_w) {
            core::LogicVector ext(total_w, core::Logic4::Zero);
            for (uint8_t b = 0; b < rhs_adj.width(); ++b) {
                ext.set_bit(b, rhs_adj.get_bit(b));
            }
            rhs_adj = ext;
        }

        uint8_t shift = total_w;
        bool any_changed = false;
        for (size_t i = 0; i < concat->targets.size(); ++i) {
            uint8_t tw = widths[i];
            shift = static_cast<uint8_t>(shift - tw);
            core::LogicVector slice_val = rhs_adj.slice(shift, tw);
            if (assign_to_lhs(*concat->targets[i], slice_val)) {
                any_changed = true;
            }
        }
        return any_changed;
    }
    return false;
}

void VerilogEvaluator::queue_nba(const ast::Lhs& lhs, const core::LogicVector& rhs) {
    if (auto* ident = std::get_if<ast::LhsIdent>(&lhs.node)) {
        pending_nba_.push_back(NbaEntry{
            .kind = NbaEntry::TargetKind::Full,
            .target_name = ident->name,
            .start_bit = 0,
            .length = 0,
            .concat_targets = {},
            .concat_widths = {},
            .value = rhs
        });
    } else if (auto* bit_sel = std::get_if<ast::LhsBitSelect>(&lhs.node)) {
        auto it = signals_.find(bit_sel->name);
        int32_t lsb_offset = (it != signals_.end()) ? it->second.lsb : 0;
        int64_t raw_idx = evaluate_expression(*bit_sel->index).to_int64_lossy();
        int64_t norm_idx = raw_idx - lsb_offset;
        pending_nba_.push_back(NbaEntry{
            .kind = NbaEntry::TargetKind::BitSelect,
            .target_name = bit_sel->name,
            .start_bit = static_cast<uint8_t>(std::max<int64_t>(0, norm_idx)),
            .length = 1,
            .concat_targets = {},
            .concat_widths = {},
            .value = rhs
        });
    } else if (auto* part_sel = std::get_if<ast::LhsPartSelect>(&lhs.node)) {
        auto it = signals_.find(part_sel->name);
        int32_t lsb_offset = (it != signals_.end()) ? it->second.lsb : 0;
        int32_t msb = static_cast<int32_t>(evaluate_expression(*part_sel->msb).to_int64_lossy());
        int32_t lsb = static_cast<int32_t>(evaluate_expression(*part_sel->lsb).to_int64_lossy());
        int32_t min_idx = std::min(msb, lsb);
        int32_t norm_start = min_idx - lsb_offset;
        uint8_t len = static_cast<uint8_t>(std::abs(msb - lsb) + 1);

        pending_nba_.push_back(NbaEntry{
            .kind = NbaEntry::TargetKind::PartSelect,
            .target_name = part_sel->name,
            .start_bit = static_cast<uint8_t>(std::max<int32_t>(0, norm_start)),
            .length = len,
            .concat_targets = {},
            .concat_widths = {},
            .value = rhs
        });
    } else if (auto* concat = std::get_if<ast::LhsConcat>(&lhs.node)) {
        std::vector<std::string> tnames;
        std::vector<uint8_t> tws;
        for (const auto& t : concat->targets) {
            if (auto* tid = std::get_if<ast::LhsIdent>(&t->node)) {
                tnames.push_back(tid->name);
                tws.push_back(get_target_width(*t));
            }
        }
        pending_nba_.push_back(NbaEntry{
            .kind = NbaEntry::TargetKind::Concat,
            .target_name = "",
            .start_bit = 0,
            .length = 0,
            .concat_targets = std::move(tnames),
            .concat_widths = std::move(tws),
            .value = rhs
        });
    }
}

void VerilogEvaluator::execute_statement(const ast::Statement& stmt) {
    if (std::holds_alternative<ast::NullStmt>(stmt.node)) {
        return;
    }

    if (auto* seq = std::get_if<ast::SeqBlockStmt>(&stmt.node)) {
        for (const auto& s : seq->statements) {
            execute_statement(*s);
        }
        return;
    }

    if (auto* blk_assign = std::get_if<ast::BlockingAssignStmt>(&stmt.node)) {
        uint8_t target_w = get_target_width(*blk_assign->lhs);
        core::LogicVector rhs_val = evaluate_expression(*blk_assign->rhs, target_w);
        assign_to_lhs(*blk_assign->lhs, rhs_val);
        return;
    }

    if (auto* nba_assign = std::get_if<ast::NonBlockingAssignStmt>(&stmt.node)) {
        uint8_t target_w = get_target_width(*nba_assign->lhs);
        core::LogicVector rhs_val = evaluate_expression(*nba_assign->rhs, target_w);
        queue_nba(*nba_assign->lhs, rhs_val);
        return;
    }

    if (auto* if_stmt = std::get_if<ast::IfStmt>(&stmt.node)) {
        core::LogicVector cond = evaluate_expression(*if_stmt->condition);
        if (cond.is_fully_known() && cond.to_uint64_lossy() != 0) {
            execute_statement(*if_stmt->then_branch);
        } else if (if_stmt->else_branch) {
            execute_statement(*if_stmt->else_branch);
        }
        return;
    }

    if (auto* case_stmt = std::get_if<ast::CaseStmt>(&stmt.node)) {
        core::LogicVector case_val = evaluate_expression(*case_stmt->expression);
        const ast::CaseItem* default_item = nullptr;
        bool matched = false;

        for (const auto& item : case_stmt->items) {
            if (item.is_default) {
                default_item = &item;
                continue;
            }

            for (const auto& pat_expr : item.patterns) {
                core::LogicVector pat_val = evaluate_expression(*pat_expr);
                bool matches = false;

                if (case_stmt->kind == ast::CaseKind::Exact) {
                    matches = (case_val == pat_val);
                } else if (case_stmt->kind == ast::CaseKind::WildcardZ) {
                    matches = match_casez(case_val, pat_val);
                } else if (case_stmt->kind == ast::CaseKind::WildcardXZ) {
                    matches = match_casex(case_val, pat_val);
                }

                if (matches) {
                    execute_statement(*item.body);
                    matched = true;
                    break;
                }
            }
            if (matched) break;
        }

        if (!matched && default_item && default_item->body) {
            execute_statement(*default_item->body);
        }
        return;
    }
}

bool VerilogEvaluator::is_expression_signed(const ast::Expression& expr) const {
    if (expr.is_signed) return true;
    if (auto* ident = std::get_if<ast::IdentifierExpr>(&expr.node)) {
        auto it = signals_.find(ident->name);
        if (it != signals_.end()) {
            return it->second.is_signed;
        }
    } else if (auto* lit = std::get_if<ast::LiteralExpr>(&expr.node)) {
        return lit->is_signed;
    } else if (auto* sys = std::get_if<ast::SysCallExpr>(&expr.node)) {
        if (sys->name == "$signed") return true;
        if (sys->name == "$unsigned") return false;
        if (!sys->arguments.empty()) return is_expression_signed(*sys->arguments.front());
    } else if (auto* un = std::get_if<ast::UnaryExpr>(&expr.node)) {
        if (un->op == ast::UnaryOp::Plus || un->op == ast::UnaryOp::Minus) {
            return is_expression_signed(*un->operand);
        }
    }
    return false;
}

core::LogicVector VerilogEvaluator::evaluate_expression(const ast::Expression& expr, uint8_t context_width) {
    if (auto* lit = std::get_if<ast::LiteralExpr>(&expr.node)) {
        return lit->value;
    }

    if (auto* ident = std::get_if<ast::IdentifierExpr>(&expr.node)) {
        auto it = signals_.find(ident->name);
        if (it != signals_.end()) {
            return it->second.current_value;
        }
        auto p_it = parameters_.find(ident->name);
        if (p_it != parameters_.end()) {
            return p_it->second;
        }
        return core::LogicVector(1, core::Logic4::X);
    }

    if (auto* bit_sel = std::get_if<ast::BitSelectExpr>(&expr.node)) {
        auto it = signals_.find(bit_sel->name);
        if (it != signals_.end()) {
            core::LogicVector idx_val = evaluate_expression(*bit_sel->index);
            if (!idx_val.is_fully_known()) {
                return core::LogicVector(1, core::Logic4::X);
            }
            int64_t raw_idx = idx_val.to_int64_lossy();
            int64_t norm_idx = raw_idx - it->second.lsb;
            if (norm_idx >= 0 && static_cast<uint64_t>(norm_idx) < it->second.width) {
                return core::LogicVector(1, it->second.current_value.get_bit(static_cast<uint8_t>(norm_idx)));
            }
        }
        return core::LogicVector(1, core::Logic4::X);
    }

    if (auto* part_sel = std::get_if<ast::PartSelectExpr>(&expr.node)) {
        auto it = signals_.find(part_sel->name);
        if (it != signals_.end()) {
            core::LogicVector msb_v = evaluate_expression(*part_sel->msb);
            core::LogicVector lsb_v = evaluate_expression(*part_sel->lsb);
            if (msb_v.is_fully_known() && lsb_v.is_fully_known()) {
                int32_t msb = static_cast<int32_t>(msb_v.to_int64_lossy());
                int32_t lsb = static_cast<int32_t>(lsb_v.to_int64_lossy());
                int32_t min_idx = std::min(msb, lsb);
                int32_t norm_start = min_idx - it->second.lsb;
                uint8_t len = static_cast<uint8_t>(std::abs(msb - lsb) + 1);
                if (norm_start >= 0 && static_cast<uint64_t>(norm_start + len) <= it->second.width) {
                    return it->second.current_value.slice(static_cast<uint8_t>(norm_start), len);
                } else {
                    core::LogicVector res(len, core::Logic4::X);
                    for (uint8_t i = 0; i < len; ++i) {
                        int32_t bit_idx = norm_start + i;
                        if (bit_idx >= 0 && static_cast<uint64_t>(bit_idx) < it->second.width) {
                            res.set_bit(i, it->second.current_value.get_bit(static_cast<uint8_t>(bit_idx)));
                        }
                    }
                    return res;
                }
            }
        }
        return core::LogicVector(1, core::Logic4::X);
    }

    if (auto* idx_sel = std::get_if<ast::IndexedPartSelectExpr>(&expr.node)) {
        auto it = signals_.find(idx_sel->name);
        if (it != signals_.end()) {
            core::LogicVector base_v = evaluate_expression(*idx_sel->base);
            if (base_v.is_fully_known()) {
                int64_t raw_base = base_v.to_int64_lossy();
                int64_t norm_base = raw_base - it->second.lsb;
                uint8_t w = idx_sel->width;
                if (norm_base >= 0) {
                    if (idx_sel->is_up) {
                        return it->second.current_value.slice(static_cast<uint8_t>(norm_base), w);
                    } else {
                        uint8_t start = (norm_base >= w - 1) ? static_cast<uint8_t>(norm_base - (w - 1)) : 0;
                        return it->second.current_value.slice(start, w);
                    }
                }
            }
        }
        return core::LogicVector(idx_sel->width, core::Logic4::X);
    }

    if (auto* concat = std::get_if<ast::ConcatExpr>(&expr.node)) {
        if (concat->elements.empty()) return core::LogicVector(1, core::Logic4::Zero);
        core::LogicVector res = evaluate_expression(*concat->elements.front());
        for (size_t i = 1; i < concat->elements.size(); ++i) {
            core::LogicVector next_v = evaluate_expression(*concat->elements[i]);
            res = core::LogicVector::concat(res, next_v);
        }
        return res;
    }

    if (auto* rep = std::get_if<ast::ReplicationExpr>(&expr.node)) {
        if (rep->elements.empty() || rep->constant_count == 0) return core::LogicVector(1, core::Logic4::Zero);
        core::LogicVector base_v = evaluate_expression(*rep->elements.front());
        for (size_t i = 1; i < rep->elements.size(); ++i) {
            base_v = core::LogicVector::concat(base_v, evaluate_expression(*rep->elements[i]));
        }
        core::LogicVector res = base_v;
        for (uint32_t i = 1; i < rep->constant_count; ++i) {
            res = core::LogicVector::concat(res, base_v);
        }
        return res;
    }

    if (auto* sys = std::get_if<ast::SysCallExpr>(&expr.node)) {
        if (sys->arguments.empty()) return core::LogicVector(1, core::Logic4::Zero);
        return evaluate_expression(*sys->arguments.front());
    }

    if (auto* un = std::get_if<ast::UnaryExpr>(&expr.node)) {
        core::LogicVector op_v = evaluate_expression(*un->operand);
        switch (un->op) {
            case ast::UnaryOp::Plus: return op_v;
            case ast::UnaryOp::Minus: {
                if (op_v.is_fully_known()) {
                    uint64_t val = static_cast<uint64_t>(-static_cast<int64_t>(op_v.to_uint64_lossy()));
                    return core::LogicVector::from_uint64(op_v.width(), val);
                }
                return core::LogicVector::all_x(op_v.width());
            }
            case ast::UnaryOp::BitNot: return ~op_v;
            case ast::UnaryOp::LogNot: {
                if (op_v.is_fully_known()) {
                    return (op_v.to_uint64_lossy() == 0) ? core::LogicVector(1, core::Logic4::One) : core::LogicVector(1, core::Logic4::Zero);
                }
                if (op_v.to_uint64_lossy() == 0) return core::LogicVector(1, core::Logic4::X);
                return core::LogicVector(1, core::Logic4::Zero);
            }
            case ast::UnaryOp::RedAnd: return core::LogicVector(1, op_v.reduce_and());
            case ast::UnaryOp::RedNand: {
                core::Logic4 b = op_v.reduce_and();
                if (b == core::Logic4::One) return core::LogicVector(1, core::Logic4::Zero);
                if (b == core::Logic4::Zero) return core::LogicVector(1, core::Logic4::One);
                return core::LogicVector(1, core::Logic4::X);
            }
            case ast::UnaryOp::RedOr: return core::LogicVector(1, op_v.reduce_or());
            case ast::UnaryOp::RedNor: {
                core::Logic4 b = op_v.reduce_or();
                if (b == core::Logic4::One) return core::LogicVector(1, core::Logic4::Zero);
                if (b == core::Logic4::Zero) return core::LogicVector(1, core::Logic4::One);
                return core::LogicVector(1, core::Logic4::X);
            }
            case ast::UnaryOp::RedXor: return core::LogicVector(1, op_v.reduce_xor());
            case ast::UnaryOp::RedXnor: {
                core::Logic4 b = op_v.reduce_xor();
                if (b == core::Logic4::One) return core::LogicVector(1, core::Logic4::Zero);
                if (b == core::Logic4::Zero) return core::LogicVector(1, core::Logic4::One);
                return core::LogicVector(1, core::Logic4::X);
            }
        }
    }

    if (auto* tern = std::get_if<ast::TernaryExpr>(&expr.node)) {
        core::LogicVector cond = evaluate_expression(*tern->condition);
        core::LogicVector true_v = evaluate_expression(*tern->true_val, context_width);
        core::LogicVector false_v = evaluate_expression(*tern->false_val, context_width);

        if (cond.is_fully_known()) {
            return (cond.to_uint64_lossy() != 0) ? true_v : false_v;
        }
        return merge_ternary(true_v, false_v);
    }

    if (auto* bin = std::get_if<ast::BinaryExpr>(&expr.node)) {
        uint8_t child_ctx = 0;
        switch (bin->op) {
            case ast::BinaryOp::Add:
            case ast::BinaryOp::Sub:
            case ast::BinaryOp::Mul:
            case ast::BinaryOp::BitAnd:
            case ast::BinaryOp::BitOr:
            case ast::BinaryOp::BitXor:
            case ast::BinaryOp::BitXnor:
                child_ctx = context_width;
                break;
            default:
                child_ctx = 0;
                break;
        }

        core::LogicVector a = evaluate_expression(*bin->left, child_ctx);
        core::LogicVector b = evaluate_expression(*bin->right, child_ctx);
        uint8_t max_w = std::max({a.width(), b.width(), context_width});

        switch (bin->op) {
            case ast::BinaryOp::Add: {
                if (a.is_fully_known() && b.is_fully_known()) {
                    uint64_t res = a.to_uint64_lossy() + b.to_uint64_lossy();
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::Sub: {
                if (a.is_fully_known() && b.is_fully_known()) {
                    uint64_t res = a.to_uint64_lossy() - b.to_uint64_lossy();
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::Mul: {
                if (a.is_fully_known() && b.is_fully_known()) {
                    uint64_t res = a.to_uint64_lossy() * b.to_uint64_lossy();
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::Div: {
                if (a.is_fully_known() && b.is_fully_known() && b.to_uint64_lossy() != 0) {
                    uint64_t res = a.to_uint64_lossy() / b.to_uint64_lossy();
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::Mod: {
                if (a.is_fully_known() && b.is_fully_known() && b.to_uint64_lossy() != 0) {
                    uint64_t res = a.to_uint64_lossy() % b.to_uint64_lossy();
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::Power: {
                if (a.is_fully_known() && b.is_fully_known()) {
                    uint64_t base = a.to_uint64_lossy();
                    uint64_t exp = b.to_uint64_lossy();
                    uint64_t res = 1;
                    for (uint64_t i = 0; i < exp; ++i) res *= base;
                    return core::LogicVector::from_uint64(max_w, res);
                }
                return core::LogicVector::all_x(max_w);
            }
            case ast::BinaryOp::BitAnd: return a & b;
            case ast::BinaryOp::BitOr: return a | b;
            case ast::BinaryOp::BitXor: return a ^ b;
            case ast::BinaryOp::BitXnor: return ~(a ^ b);
            case ast::BinaryOp::ShiftLeft:
            case ast::BinaryOp::ArithShiftLeft: {
                uint8_t sh = static_cast<uint8_t>(b.to_uint64_lossy());
                return a << sh;
            }
            case ast::BinaryOp::ShiftRight: {
                uint8_t sh = static_cast<uint8_t>(b.to_uint64_lossy());
                return a >> sh;
            }
            case ast::BinaryOp::ArithShiftRight: {
                uint8_t sh = static_cast<uint8_t>(b.to_uint64_lossy());
                return a.arithmetic_shift_right(sh);
            }
            case ast::BinaryOp::LessThan: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                bool is_signed_cmp = is_expression_signed(*bin->left) && is_expression_signed(*bin->right);
                bool val = is_signed_cmp
                    ? (a.to_int64_lossy() < b.to_int64_lossy())
                    : (a.to_uint64_lossy() < b.to_uint64_lossy());
                return core::LogicVector(1, val ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::LessEqual: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                bool is_signed_cmp = is_expression_signed(*bin->left) && is_expression_signed(*bin->right);
                bool val = is_signed_cmp
                    ? (a.to_int64_lossy() <= b.to_int64_lossy())
                    : (a.to_uint64_lossy() <= b.to_uint64_lossy());
                return core::LogicVector(1, val ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::GreaterThan: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                bool is_signed_cmp = is_expression_signed(*bin->left) && is_expression_signed(*bin->right);
                bool val = is_signed_cmp
                    ? (a.to_int64_lossy() > b.to_int64_lossy())
                    : (a.to_uint64_lossy() > b.to_uint64_lossy());
                return core::LogicVector(1, val ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::GreaterEqual: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                bool is_signed_cmp = is_expression_signed(*bin->left) && is_expression_signed(*bin->right);
                bool val = is_signed_cmp
                    ? (a.to_int64_lossy() >= b.to_int64_lossy())
                    : (a.to_uint64_lossy() >= b.to_uint64_lossy());
                return core::LogicVector(1, val ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::Equal: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                return core::LogicVector(1, (a.to_uint64_lossy() == b.to_uint64_lossy()) ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::NotEqual: {
                if (!a.is_fully_known() || !b.is_fully_known()) return core::LogicVector(1, core::Logic4::X);
                return core::LogicVector(1, (a.to_uint64_lossy() != b.to_uint64_lossy()) ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::CaseEqual: {
                return core::LogicVector(1, (a == b) ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::CaseNotEqual: {
                return core::LogicVector(1, (a != b) ? core::Logic4::One : core::Logic4::Zero);
            }
            case ast::BinaryOp::LogAnd: {
                if (a.is_fully_known() && a.to_uint64_lossy() == 0) return core::LogicVector(1, core::Logic4::Zero);
                if (b.is_fully_known() && b.to_uint64_lossy() == 0) return core::LogicVector(1, core::Logic4::Zero);
                if (a.is_fully_known() && b.is_fully_known()) {
                    return core::LogicVector(1, (a.to_uint64_lossy() != 0 && b.to_uint64_lossy() != 0) ? core::Logic4::One : core::Logic4::Zero);
                }
                return core::LogicVector(1, core::Logic4::X);
            }
            case ast::BinaryOp::LogOr: {
                if (a.is_fully_known() && a.to_uint64_lossy() != 0) return core::LogicVector(1, core::Logic4::One);
                if (b.is_fully_known() && b.to_uint64_lossy() != 0) return core::LogicVector(1, core::Logic4::One);
                if (a.is_fully_known() && b.is_fully_known()) {
                    return core::LogicVector(1, (a.to_uint64_lossy() != 0 || b.to_uint64_lossy() != 0) ? core::Logic4::One : core::Logic4::Zero);
                }
                return core::LogicVector(1, core::Logic4::X);
            }
        }
    }

    return core::LogicVector(1, core::Logic4::X);
}

} // namespace logicpp::verilog
