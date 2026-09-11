#pragma once

#include <string>
#include <vector>
#include <memory>
#include <variant>
#include <optional>
#include "logicpp/core/types.hpp"
#include "logicpp/verilog/lexer.hpp"

namespace logicpp::verilog::ast {

// Forward declarations
struct Expression;
struct Statement;
struct Lhs;

using ExprPtr = std::unique_ptr<Expression>;
using StmtPtr = std::unique_ptr<Statement>;
using LhsPtr  = std::unique_ptr<Lhs>;

// ============================================================================
// Expressions
// ============================================================================
enum class UnaryOp : uint8_t {
    Plus, Minus, BitNot, LogNot,
    RedAnd, RedNand, RedOr, RedNor, RedXor, RedXnor
};

enum class BinaryOp : uint8_t {
    Add, Sub, Mul, Div, Mod, Power,
    BitAnd, BitOr, BitXor, BitXnor,
    ShiftLeft, ShiftRight, ArithShiftLeft, ArithShiftRight,
    LessThan, LessEqual, GreaterThan, GreaterEqual,
    Equal, NotEqual, CaseEqual, CaseNotEqual,
    LogAnd, LogOr
};

struct LiteralExpr {
    core::LogicVector value;
    bool              is_signed{false};
    std::string       raw_text;
};

struct IdentifierExpr {
    std::string name;
};

struct UnaryExpr {
    UnaryOp op;
    ExprPtr operand;
};

struct BinaryExpr {
    BinaryOp op;
    ExprPtr  left;
    ExprPtr  right;
};

struct TernaryExpr {
    ExprPtr condition;
    ExprPtr true_val;
    ExprPtr false_val;
};

struct BitSelectExpr {
    std::string name;
    ExprPtr     index;
};

struct PartSelectExpr {
    std::string name;
    ExprPtr     msb;
    ExprPtr     lsb;
};

struct IndexedPartSelectExpr {
    std::string name;
    ExprPtr     base;
    uint8_t     width{1};
    bool        is_up{true}; // true: +: , false: -:
};

struct ConcatExpr {
    std::vector<ExprPtr> elements;
};

struct ReplicationExpr {
    ExprPtr              count_expr;
    uint32_t             constant_count{1};
    std::vector<ExprPtr> elements;
};

struct SysCallExpr {
    std::string          name; // e.g. "$signed", "$unsigned"
    std::vector<ExprPtr> arguments;
};

struct Expression {
    SourceLocation location;
    std::variant<
        LiteralExpr,
        IdentifierExpr,
        UnaryExpr,
        BinaryExpr,
        TernaryExpr,
        BitSelectExpr,
        PartSelectExpr,
        IndexedPartSelectExpr,
        ConcatExpr,
        ReplicationExpr,
        SysCallExpr
    > node;

    uint8_t deduced_width{1};
    bool    is_signed{false};
};

// ============================================================================
// Left-Hand Side (Assignment Targets)
// ============================================================================
struct LhsIdent {
    std::string name;
};

struct LhsBitSelect {
    std::string name;
    ExprPtr     index;
};

struct LhsPartSelect {
    std::string name;
    ExprPtr     msb;
    ExprPtr     lsb;
};

struct LhsConcat {
    std::vector<LhsPtr> targets;
};

struct Lhs {
    SourceLocation location;
    std::variant<
        LhsIdent,
        LhsBitSelect,
        LhsPartSelect,
        LhsConcat
    > node;
};

// ============================================================================
// Statements
// ============================================================================
struct BlockingAssignStmt {
    LhsPtr  lhs;
    ExprPtr rhs;
};

struct NonBlockingAssignStmt {
    LhsPtr  lhs;
    ExprPtr rhs;
};

struct IfStmt {
    ExprPtr condition;
    StmtPtr then_branch;
    StmtPtr else_branch; // optional (nullptr if omitted)
};

enum class CaseKind : uint8_t {
    Exact,      // case
    WildcardZ,  // casez
    WildcardXZ  // casex
};

struct CaseItem {
    std::vector<ExprPtr> patterns; // empty for default
    StmtPtr              body;
    bool                 is_default{false};
};

struct CaseStmt {
    CaseKind              kind{CaseKind::Exact};
    ExprPtr               expression;
    std::vector<CaseItem> items;
};

struct SeqBlockStmt {
    std::string          label;
    std::vector<StmtPtr> statements;
};

struct NullStmt {};

struct Statement {
    SourceLocation location;
    std::variant<
        BlockingAssignStmt,
        NonBlockingAssignStmt,
        IfStmt,
        CaseStmt,
        SeqBlockStmt,
        NullStmt
    > node;
};

// ============================================================================
// Sensitivity & Procedural Blocks
// ============================================================================
enum class EdgeType : uint8_t {
    Posedge,
    Negedge,
    AnyChange
};

struct EventItem {
    EdgeType    edge{EdgeType::AnyChange};
    std::string signal_name;
};

enum class SensitivityKind : uint8_t {
    Star,
    Explicit
};

struct SensitivityList {
    SensitivityKind        kind{SensitivityKind::Star};
    std::vector<EventItem> events;
};

struct AlwaysBlockNode {
    SourceLocation  location;
    SensitivityList sensitivity;
    StmtPtr         body;
};

struct InitialBlockNode {
    SourceLocation location;
    StmtPtr        body;
};

// ============================================================================
// Continuous Assignments & Instantiations
// ============================================================================
struct AssignNode {
    SourceLocation location;
    LhsPtr         lhs;
    ExprPtr        rhs;
};

struct PortBinding {
    std::string port_name; // empty for positional
    ExprPtr     connected_expr;
};

struct ParamOverride {
    std::string param_name; // empty for positional
    ExprPtr     value_expr;
};

struct InstanceNode {
    SourceLocation             location;
    std::string                module_type;
    std::string                instance_name;
    std::vector<ParamOverride> param_overrides;
    std::vector<PortBinding>   port_bindings;
    bool                       is_primitive{false};
};

// ============================================================================
// Declarations
// ============================================================================
enum class PortDirection : uint8_t {
    Input,
    Output,
    InOut
};

enum class NetType : uint8_t {
    Wire,
    Tri,
    Supply0,
    Supply1
};

struct Range {
    std::shared_ptr<Expression> msb;
    std::shared_ptr<Expression> lsb;
    int32_t resolved_msb{0};
    int32_t resolved_lsb{0};
    uint8_t resolved_width{1};
};

struct PortDecl {
    SourceLocation       location;
    std::string          name;
    PortDirection        direction{PortDirection::Input};
    bool                 is_reg{false};
    bool                 is_signed{false};
    std::optional<Range> range;
};

struct NetDecl {
    SourceLocation       location;
    std::string          name;
    NetType              type{NetType::Wire};
    bool                 is_signed{false};
    std::optional<Range> range;
    ExprPtr              initial_value;
};

struct RegDecl {
    SourceLocation       location;
    std::string          name;
    bool                 is_signed{false};
    std::optional<Range> range;
    std::optional<Range> array_range; // for memory arrays: reg [7:0] mem [0:255]
};

struct ParamDecl {
    SourceLocation       location;
    std::string          name;
    bool                 is_local{false};
    bool                 is_signed{false};
    std::optional<Range> range;
    ExprPtr              default_value;
    core::LogicVector    resolved_value{32, core::Logic4::Zero};
};

// ============================================================================
// Module & Root AST
// ============================================================================
struct ModuleNode {
    SourceLocation                location;
    std::string                   name;
    std::vector<ParamDecl>        parameters;
    std::vector<PortDecl>         ports;
    std::vector<NetDecl>          nets;
    std::vector<RegDecl>          regs;
    std::vector<AssignNode>       continuous_assigns;
    std::vector<AlwaysBlockNode>  always_blocks;
    std::vector<InitialBlockNode> initial_blocks;
    std::vector<InstanceNode>     instances;
};

struct SourceFileNode {
    std::vector<ModuleNode> modules;
};

// Helper methods for cloning or inspecting AST
ExprPtr make_literal_expr(core::LogicVector val, bool is_signed, SourceLocation loc);
ExprPtr make_identifier_expr(std::string name, SourceLocation loc);
ExprPtr clone_expression(const Expression& expr);
ExprPtr clone_expression(const ExprPtr& expr);
LhsPtr  clone_lhs(const Lhs& lhs);
LhsPtr  clone_lhs(const LhsPtr& lhs);

} // namespace logicpp::verilog::ast
