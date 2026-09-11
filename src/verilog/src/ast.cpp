#include "logicpp/verilog/ast.hpp"

namespace logicpp::verilog::ast {

ExprPtr make_literal_expr(core::LogicVector val, bool is_signed, SourceLocation loc) {
    auto expr = std::make_unique<Expression>();
    expr->location = loc;
    expr->deduced_width = val.width();
    expr->is_signed = is_signed;
    expr->node = LiteralExpr{
        .value = std::move(val),
        .is_signed = is_signed,
        .raw_text = ""
    };
    return expr;
}

ExprPtr make_identifier_expr(std::string name, SourceLocation loc) {
    auto expr = std::make_unique<Expression>();
    expr->location = loc;
    expr->deduced_width = 1;
    expr->is_signed = false;
    expr->node = IdentifierExpr{
        .name = std::move(name)
    };
    return expr;
}

ExprPtr clone_expression(const Expression& expr) {
    auto copy = std::make_unique<Expression>();
    copy->location = expr.location;
    copy->deduced_width = expr.deduced_width;
    copy->is_signed = expr.is_signed;

    std::visit([&copy](const auto& node_val) {
        using T = std::decay_t<decltype(node_val)>;
        if constexpr (std::is_same_v<T, LiteralExpr>) {
            copy->node = node_val;
        } else if constexpr (std::is_same_v<T, IdentifierExpr>) {
            copy->node = node_val;
        } else if constexpr (std::is_same_v<T, UnaryExpr>) {
            copy->node = UnaryExpr{
                .op = node_val.op,
                .operand = clone_expression(node_val.operand)
            };
        } else if constexpr (std::is_same_v<T, BinaryExpr>) {
            copy->node = BinaryExpr{
                .op = node_val.op,
                .left = clone_expression(node_val.left),
                .right = clone_expression(node_val.right)
            };
        } else if constexpr (std::is_same_v<T, TernaryExpr>) {
            copy->node = TernaryExpr{
                .condition = clone_expression(node_val.condition),
                .true_val = clone_expression(node_val.true_val),
                .false_val = clone_expression(node_val.false_val)
            };
        } else if constexpr (std::is_same_v<T, BitSelectExpr>) {
            copy->node = BitSelectExpr{
                .name = node_val.name,
                .index = clone_expression(node_val.index)
            };
        } else if constexpr (std::is_same_v<T, PartSelectExpr>) {
            copy->node = PartSelectExpr{
                .name = node_val.name,
                .msb = clone_expression(node_val.msb),
                .lsb = clone_expression(node_val.lsb)
            };
        } else if constexpr (std::is_same_v<T, IndexedPartSelectExpr>) {
            copy->node = IndexedPartSelectExpr{
                .name = node_val.name,
                .base = clone_expression(node_val.base),
                .width = node_val.width,
                .is_up = node_val.is_up
            };
        } else if constexpr (std::is_same_v<T, ConcatExpr>) {
            ConcatExpr cat;
            cat.elements.reserve(node_val.elements.size());
            for (const auto& elem : node_val.elements) {
                cat.elements.push_back(clone_expression(elem));
            }
            copy->node = std::move(cat);
        } else if constexpr (std::is_same_v<T, ReplicationExpr>) {
            ReplicationExpr rep;
            rep.count_expr = clone_expression(node_val.count_expr);
            rep.constant_count = node_val.constant_count;
            rep.elements.reserve(node_val.elements.size());
            for (const auto& elem : node_val.elements) {
                rep.elements.push_back(clone_expression(elem));
            }
            copy->node = std::move(rep);
        } else if constexpr (std::is_same_v<T, SysCallExpr>) {
            SysCallExpr sys;
            sys.name = node_val.name;
            sys.arguments.reserve(node_val.arguments.size());
            for (const auto& arg : node_val.arguments) {
                sys.arguments.push_back(clone_expression(arg));
            }
            copy->node = std::move(sys);
        }
    }, expr.node);

    return copy;
}

ExprPtr clone_expression(const ExprPtr& expr) {
    if (!expr) return nullptr;
    return clone_expression(*expr);
}

LhsPtr clone_lhs(const Lhs& lhs) {
    auto copy = std::make_unique<Lhs>();
    copy->location = lhs.location;

    std::visit([&copy](const auto& node_val) {
        using T = std::decay_t<decltype(node_val)>;
        if constexpr (std::is_same_v<T, LhsIdent>) {
            copy->node = node_val;
        } else if constexpr (std::is_same_v<T, LhsBitSelect>) {
            copy->node = LhsBitSelect{
                .name = node_val.name,
                .index = clone_expression(node_val.index)
            };
        } else if constexpr (std::is_same_v<T, LhsPartSelect>) {
            copy->node = LhsPartSelect{
                .name = node_val.name,
                .msb = clone_expression(node_val.msb),
                .lsb = clone_expression(node_val.lsb)
            };
        } else if constexpr (std::is_same_v<T, LhsConcat>) {
            LhsConcat cat;
            cat.targets.reserve(node_val.targets.size());
            for (const auto& target : node_val.targets) {
                cat.targets.push_back(clone_lhs(target));
            }
            copy->node = std::move(cat);
        }
    }, lhs.node);

    return copy;
}

LhsPtr clone_lhs(const LhsPtr& lhs) {
    if (!lhs) return nullptr;
    return clone_lhs(*lhs);
}

} // namespace logicpp::verilog::ast
