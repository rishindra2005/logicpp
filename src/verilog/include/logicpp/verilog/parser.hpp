#pragma once

#include <vector>
#include <memory>
#include <string>
#include "logicpp/verilog/expected.hpp"
#include "logicpp/verilog/lexer.hpp"
#include "logicpp/verilog/ast.hpp"

namespace logicpp::verilog {

struct ParseError {
    std::string    message;
    SourceLocation location;
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    [[nodiscard]] expected<ast::SourceFileNode, ParseError> parse_source_file();
    [[nodiscard]] expected<ast::ModuleNode, ParseError> parse_module();

private:
    std::vector<Token> tokens_;
    size_t             cursor_{0};

    [[nodiscard]] bool is_eof() const noexcept;
    [[nodiscard]] const Token& current() const noexcept;
    [[nodiscard]] const Token& peek(size_t offset = 1) const noexcept;
    const Token& advance() noexcept;
    bool match(TokenKind kind) noexcept;
    expected<Token, ParseError> expect(TokenKind kind, std::string_view ctx_msg = "");

    // Expressions - Pratt Parsing
    [[nodiscard]] uint8_t get_lbp(TokenKind kind) const noexcept;
    [[nodiscard]] expected<ast::ExprPtr, ParseError> parse_expression(uint8_t rbp = 0);
    [[nodiscard]] expected<ast::ExprPtr, ParseError> parse_nud(const Token& token);
    [[nodiscard]] expected<ast::ExprPtr, ParseError> parse_led(const Token& token, ast::ExprPtr left);

    // Statements and LHS
    [[nodiscard]] expected<ast::StmtPtr, ParseError> parse_statement();
    [[nodiscard]] expected<ast::LhsPtr, ParseError>  parse_lhs();

    // Declarations and Module Items
    expected<void, ParseError> parse_parameter_port_list(std::vector<ast::ParamDecl>& params);
    expected<void, ParseError> parse_ansi_or_non_ansi_port_list(std::vector<ast::PortDecl>& ports);
    expected<void, ParseError> parse_module_item(ast::ModuleNode& mod);

    expected<ast::AssignNode, ParseError>       parse_continuous_assign();
    expected<ast::AlwaysBlockNode, ParseError>   parse_always_block();
    expected<ast::InitialBlockNode, ParseError>  parse_initial_block();
    expected<ast::InstanceNode, ParseError>      parse_gate_primitive(std::string_view prim_type);
    expected<ast::InstanceNode, ParseError>      parse_module_instance(std::string_view mod_type);

    expected<std::optional<ast::Range>, ParseError> parse_optional_range();

    // Constant evaluation for ranges/parameters
    int32_t evaluate_constant_int(const ast::Expression& expr) const;
};

} // namespace logicpp::verilog
