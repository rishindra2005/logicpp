#include "logicpp/verilog/parser.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>

namespace logicpp::verilog {

Parser::Parser(std::vector<Token> tokens)
    : tokens_(std::move(tokens)) {}

bool Parser::is_eof() const noexcept {
    return cursor_ >= tokens_.size() || tokens_[cursor_].kind == TokenKind::Eof;
}

const Token& Parser::current() const noexcept {
    static const Token s_eof{
        .kind = TokenKind::Eof,
        .text = "",
        .location = SourceLocation{},
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
    if (cursor_ >= tokens_.size()) return s_eof;
    return tokens_[cursor_];
}

const Token& Parser::peek(size_t offset) const noexcept {
    static const Token s_eof{
        .kind = TokenKind::Eof,
        .text = "",
        .location = SourceLocation{},
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
    if (cursor_ + offset >= tokens_.size()) return s_eof;
    return tokens_[cursor_ + offset];
}

const Token& Parser::advance() noexcept {
    if (!is_eof()) {
        cursor_++;
    }
    return tokens_[cursor_ - 1];
}

bool Parser::match(TokenKind kind) noexcept {
    if (current().kind == kind) {
        advance();
        return true;
    }
    return false;
}

expected<Token, ParseError> Parser::expect(TokenKind kind, std::string_view ctx_msg) {
    if (current().kind == kind) {
        return advance();
    }
    std::string msg = "Expected '" + std::string(token_kind_to_string(kind)) + "'";
    if (!ctx_msg.empty()) {
        msg += " while parsing " + std::string(ctx_msg);
    }
    msg += ", got '" + std::string(token_kind_to_string(current().kind)) + "'";
    return unexpected(ParseError{
        .message = std::move(msg),
        .location = current().location
    });
}

// Pratt Parser Binding Powers
uint8_t Parser::get_lbp(TokenKind kind) const noexcept {
    switch (kind) {
        case TokenKind::Question: return 2; // Ternary
        case TokenKind::Pipe2: return 4;    // ||
        case TokenKind::Ampersand2: return 6; // &&
        case TokenKind::Pipe: return 8;     // |
        case TokenKind::Caret:
        case TokenKind::CaretTilde:
        case TokenKind::TildeCaret: return 10; // ^, ~^, ^~
        case TokenKind::Ampersand: return 12; // &
        case TokenKind::Equal2:
        case TokenKind::ExclamationEqual:
        case TokenKind::Equal3:
        case TokenKind::ExclamationEqual2: return 14; // ==, !=, ===, !==
        case TokenKind::LessThan:
        case TokenKind::LessEqual:
        case TokenKind::GreaterThan:
        case TokenKind::GreaterEqual: return 16; // <, <=, >, >=
        case TokenKind::ShiftLeft:
        case TokenKind::ShiftRight:
        case TokenKind::ArithShiftLeft:
        case TokenKind::ArithShiftRight: return 18; // <<, >>, <<<, >>>
        case TokenKind::Plus:
        case TokenKind::Minus: return 20; // +, -
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent: return 22; // *, /, %
        case TokenKind::Power: return 25; // **
        default: return 0;
    }
}

expected<ast::SourceFileNode, ParseError> Parser::parse_source_file() {
    ast::SourceFileNode file_node;

    while (!is_eof()) {
        // Skip directives like `timescale
        if (current().kind == TokenKind::DirectiveTimescale ||
            current().kind == TokenKind::DirectiveDefine ||
            current().kind == TokenKind::DirectiveIfdef ||
            current().kind == TokenKind::DirectiveIfndef ||
            current().kind == TokenKind::DirectiveElse ||
            current().kind == TokenKind::DirectiveEndif ||
            current().kind == TokenKind::DirectiveInclude ||
            current().kind == TokenKind::DirectiveDefaultNettype) {
            advance();
            continue;
        }

        if (current().kind == TokenKind::Kw_module || current().kind == TokenKind::Kw_macromodule) {
            auto mod_res = parse_module();
            if (!mod_res) return unexpected(mod_res.error());
            file_node.modules.push_back(std::move(*mod_res));
        } else {
            advance(); // Skip unexpected or trailing tokens
        }
    }

    return file_node;
}

expected<ast::ModuleNode, ParseError> Parser::parse_module() {
    ast::ModuleNode mod;
    mod.location = current().location;

    // 'module' or 'macromodule'
    if (!match(TokenKind::Kw_module) && !match(TokenKind::Kw_macromodule)) {
        return unexpected(ParseError{
            .message = "Expected 'module' or 'macromodule'",
            .location = current().location
        });
    }

    auto name_tok = expect(TokenKind::Identifier, "module name");
    if (!name_tok) return unexpected(name_tok.error());
    mod.name = name_tok->text;

    // Optional parameter port list: #(parameter ...)
    if (current().kind == TokenKind::Hash) {
        auto param_res = parse_parameter_port_list(mod.parameters);
        if (!param_res) return unexpected(param_res.error());
    }

    // Optional port list: (...)
    if (current().kind == TokenKind::LParen) {
        auto port_res = parse_ansi_or_non_ansi_port_list(mod.ports);
        if (!port_res) return unexpected(port_res.error());
    }

    auto semi = expect(TokenKind::Semicolon, "module header terminator");
    if (!semi) return unexpected(semi.error());

    // Parse module items until 'endmodule'
    while (!is_eof() && current().kind != TokenKind::Kw_endmodule) {
        auto item_res = parse_module_item(mod);
        if (!item_res) return unexpected(item_res.error());
    }

    auto endmod = expect(TokenKind::Kw_endmodule, "module end");
    if (!endmod) return unexpected(endmod.error());

    return mod;
}

expected<void, ParseError> Parser::parse_parameter_port_list(std::vector<ast::ParamDecl>& params) {
    advance(); // consume '#'
    auto lparen = expect(TokenKind::LParen, "parameter list opening");
    if (!lparen) return unexpected(lparen.error());

    while (!is_eof() && current().kind != TokenKind::RParen) {
        if (match(TokenKind::Kw_parameter) || match(TokenKind::Kw_localparam)) {
            // parameter [signed] [range] name = expr
        }
        bool is_signed = match(TokenKind::Kw_signed);
        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        auto id_tok = expect(TokenKind::Identifier, "parameter name");
        if (!id_tok) return unexpected(id_tok.error());

        auto eq_tok = expect(TokenKind::Assign, "parameter assignment");
        if (!eq_tok) return unexpected(eq_tok.error());

        auto expr_res = parse_expression(0);
        if (!expr_res) return unexpected(expr_res.error());

        ast::ParamDecl decl{
            .location = id_tok->location,
            .name = id_tok->text,
            .is_local = false,
            .is_signed = is_signed,
            .range = std::move(*range_res),
            .default_value = std::move(*expr_res),
            .resolved_value = core::LogicVector(32, core::Logic4::Zero)
        };
        params.push_back(std::move(decl));

        if (!match(TokenKind::Comma)) {
            break;
        }
    }

    auto rparen = expect(TokenKind::RParen, "parameter list closing");
    if (!rparen) return unexpected(rparen.error());
    return {};
}

expected<void, ParseError> Parser::parse_ansi_or_non_ansi_port_list(std::vector<ast::PortDecl>& ports) {
    advance(); // consume '('

    while (!is_eof() && current().kind != TokenKind::RParen) {
        SourceLocation loc = current().location;
        ast::PortDirection dir = ast::PortDirection::Input;
        if (match(TokenKind::Kw_input)) {
            dir = ast::PortDirection::Input;
        } else if (match(TokenKind::Kw_output)) {
            dir = ast::PortDirection::Output;
        } else if (match(TokenKind::Kw_inout)) {
            dir = ast::PortDirection::InOut;
        }

        bool is_reg = match(TokenKind::Kw_reg);
        if (!is_reg) match(TokenKind::Kw_wire);
        if (!is_reg && match(TokenKind::Kw_reg)) is_reg = true;

        bool is_signed = match(TokenKind::Kw_signed);

        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        auto id_tok = expect(TokenKind::Identifier, "port name");
        if (!id_tok) return unexpected(id_tok.error());

        ast::PortDecl decl{
            .location = loc,
            .name = id_tok->text,
            .direction = dir,
            .is_reg = is_reg,
            .is_signed = is_signed,
            .range = std::move(*range_res)
        };
        ports.push_back(std::move(decl));

        if (!match(TokenKind::Comma)) {
            break;
        }
    }

    auto rparen = expect(TokenKind::RParen, "port list closing");
    if (!rparen) return unexpected(rparen.error());
    return {};
}

expected<std::optional<ast::Range>, ParseError> Parser::parse_optional_range() {
    if (current().kind != TokenKind::LBracket) {
        return std::optional<ast::Range>{std::nullopt};
    }

    advance(); // consume '['
    auto msb_res = parse_expression(0);
    if (!msb_res) return unexpected(msb_res.error());

    auto colon = expect(TokenKind::Colon, "range separator");
    if (!colon) return unexpected(colon.error());

    auto lsb_res = parse_expression(0);
    if (!lsb_res) return unexpected(lsb_res.error());

    auto rbracket = expect(TokenKind::RBracket, "range closing bracket");
    if (!rbracket) return unexpected(rbracket.error());

    int32_t msb_val = evaluate_constant_int(**msb_res);
    int32_t lsb_val = evaluate_constant_int(**lsb_res);
    uint8_t w = static_cast<uint8_t>(std::abs(msb_val - lsb_val) + 1);

    ast::Range r{
        .msb = std::shared_ptr<ast::Expression>(std::move(*msb_res)),
        .lsb = std::shared_ptr<ast::Expression>(std::move(*lsb_res)),
        .resolved_msb = msb_val,
        .resolved_lsb = lsb_val,
        .resolved_width = w
    };
    return std::optional<ast::Range>{std::move(r)};
}

expected<void, ParseError> Parser::parse_module_item(ast::ModuleNode& mod) {
    TokenKind k = current().kind;

    // Skip semicolons or directives
    if (k == TokenKind::Semicolon) {
        advance();
        return {};
    }
    if (k == TokenKind::DirectiveTimescale ||
        k == TokenKind::DirectiveDefine ||
        k == TokenKind::DirectiveIfdef ||
        k == TokenKind::DirectiveIfndef ||
        k == TokenKind::DirectiveElse ||
        k == TokenKind::DirectiveEndif ||
        k == TokenKind::DirectiveInclude ||
        k == TokenKind::DirectiveDefaultNettype) {
        advance();
        return {};
    }

    // Continuous assignment
    if (k == TokenKind::Kw_assign) {
        auto assign_res = parse_continuous_assign();
        if (!assign_res) return unexpected(assign_res.error());
        mod.continuous_assigns.push_back(std::move(*assign_res));
        return {};
    }

    // Always block
    if (k == TokenKind::Kw_always) {
        auto always_res = parse_always_block();
        if (!always_res) return unexpected(always_res.error());
        mod.always_blocks.push_back(std::move(*always_res));
        return {};
    }

    // Initial block
    if (k == TokenKind::Kw_initial) {
        auto init_res = parse_initial_block();
        if (!init_res) return unexpected(init_res.error());
        mod.initial_blocks.push_back(std::move(*init_res));
        return {};
    }

    // Wire / Tri / Supply net declarations
    if (k == TokenKind::Kw_wire || k == TokenKind::Kw_tri || k == TokenKind::Kw_supply0 || k == TokenKind::Kw_supply1) {
        Token net_tok = advance();
        ast::NetType ntype = ast::NetType::Wire;
        if (net_tok.kind == TokenKind::Kw_tri) ntype = ast::NetType::Tri;
        else if (net_tok.kind == TokenKind::Kw_supply0) ntype = ast::NetType::Supply0;
        else if (net_tok.kind == TokenKind::Kw_supply1) ntype = ast::NetType::Supply1;

        bool is_signed = match(TokenKind::Kw_signed);
        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        while (!is_eof()) {
            auto id_tok = expect(TokenKind::Identifier, "net name");
            if (!id_tok) return unexpected(id_tok.error());

            // Check if this net reconciles an existing port declaration
            for (auto& port : mod.ports) {
                if (port.name == id_tok->text) {
                    if (range_res->has_value() && !port.range.has_value()) {
                        port.range = *range_res;
                    }
                    break;
                }
            }

            ast::ExprPtr init_val = nullptr;
            if (match(TokenKind::Assign)) {
                auto expr_res = parse_expression(0);
                if (!expr_res) return unexpected(expr_res.error());
                init_val = ast::clone_expression(*expr_res);

                // Wire declaration assignment creates continuous assign
                auto lhs = std::make_unique<ast::Lhs>();
                lhs->location = id_tok->location;
                lhs->node = ast::LhsIdent{.name = id_tok->text};
                mod.continuous_assigns.push_back(ast::AssignNode{
                    .location = id_tok->location,
                    .lhs = std::move(lhs),
                    .rhs = std::move(*expr_res)
                });
            }

            ast::NetDecl net_decl{
                .location = id_tok->location,
                .name = id_tok->text,
                .type = ntype,
                .is_signed = is_signed,
                .range = *range_res,
                .initial_value = std::move(init_val)
            };
            mod.nets.push_back(std::move(net_decl));

            if (!match(TokenKind::Comma)) break;
        }

        auto semi = expect(TokenKind::Semicolon, "net declaration terminator");
        if (!semi) return unexpected(semi.error());
        return {};
    }

    // Reg / Integer declarations
    if (k == TokenKind::Kw_reg || k == TokenKind::Kw_integer) {
        Token reg_tok = advance();
        bool is_signed = match(TokenKind::Kw_signed) || (reg_tok.kind == TokenKind::Kw_integer);
        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        while (!is_eof()) {
            auto id_tok = expect(TokenKind::Identifier, "reg name");
            if (!id_tok) return unexpected(id_tok.error());

            // Optional memory array range [0:255]
            auto arr_range_res = parse_optional_range();
            if (!arr_range_res) return unexpected(arr_range_res.error());

            // Reconcile with existing ports
            for (auto& port : mod.ports) {
                if (port.name == id_tok->text) {
                    port.is_reg = true;
                    if (range_res->has_value() && !port.range.has_value()) {
                        port.range = *range_res;
                    }
                    break;
                }
            }

            ast::RegDecl rdecl{
                .location = id_tok->location,
                .name = id_tok->text,
                .is_signed = is_signed,
                .range = *range_res,
                .array_range = *arr_range_res
            };
            mod.regs.push_back(std::move(rdecl));

            if (!match(TokenKind::Comma)) break;
        }

        auto semi = expect(TokenKind::Semicolon, "reg declaration terminator");
        if (!semi) return unexpected(semi.error());
        return {};
    }

    // Parameter / Localparam
    if (k == TokenKind::Kw_parameter || k == TokenKind::Kw_localparam) {
        bool is_local = (k == TokenKind::Kw_localparam);
        advance();
        bool is_signed = match(TokenKind::Kw_signed);
        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        while (!is_eof()) {
            auto id_tok = expect(TokenKind::Identifier, "parameter identifier");
            if (!id_tok) return unexpected(id_tok.error());

            auto eq_tok = expect(TokenKind::Assign, "parameter assignment");
            if (!eq_tok) return unexpected(eq_tok.error());

            auto expr_res = parse_expression(0);
            if (!expr_res) return unexpected(expr_res.error());

            ast::ParamDecl pdecl{
                .location = id_tok->location,
                .name = id_tok->text,
                .is_local = is_local,
                .is_signed = is_signed,
                .range = *range_res,
                .default_value = std::move(*expr_res),
                .resolved_value = core::LogicVector(32, core::Logic4::Zero)
            };
            mod.parameters.push_back(std::move(pdecl));

            if (!match(TokenKind::Comma)) break;
        }

        auto semi = expect(TokenKind::Semicolon, "parameter declaration terminator");
        if (!semi) return unexpected(semi.error());
        return {};
    }

    // Non-ANSI Port declarations in body: input, output, inout
    if (k == TokenKind::Kw_input || k == TokenKind::Kw_output || k == TokenKind::Kw_inout) {
        ast::PortDirection dir = ast::PortDirection::Input;
        if (k == TokenKind::Kw_output) dir = ast::PortDirection::Output;
        else if (k == TokenKind::Kw_inout) dir = ast::PortDirection::InOut;
        advance();

        bool is_reg = match(TokenKind::Kw_reg);
        if (!is_reg) match(TokenKind::Kw_wire);
        if (!is_reg && match(TokenKind::Kw_reg)) is_reg = true;
        bool is_signed = match(TokenKind::Kw_signed);

        auto range_res = parse_optional_range();
        if (!range_res) return unexpected(range_res.error());

        while (!is_eof()) {
            auto id_tok = expect(TokenKind::Identifier, "port declaration name");
            if (!id_tok) return unexpected(id_tok.error());

            bool found = false;
            for (auto& port : mod.ports) {
                if (port.name == id_tok->text) {
                    port.direction = dir;
                    port.is_reg = is_reg || port.is_reg;
                    port.is_signed = is_signed;
                    if (range_res->has_value()) port.range = *range_res;
                    found = true;
                    break;
                }
            }
            if (!found) {
                ast::PortDecl p{
                    .location = id_tok->location,
                    .name = id_tok->text,
                    .direction = dir,
                    .is_reg = is_reg,
                    .is_signed = is_signed,
                    .range = *range_res
                };
                mod.ports.push_back(std::move(p));
            }

            if (!match(TokenKind::Comma)) break;
        }

        auto semi = expect(TokenKind::Semicolon, "port declaration terminator");
        if (!semi) return unexpected(semi.error());
        return {};
    }

    // Built-in Gate Primitives: and, nand, nor, xor, xnor, buf, not, bufif0, bufif1
    if (k == TokenKind::Kw_and || k == TokenKind::Kw_nand || k == TokenKind::Kw_nor ||
        k == TokenKind::Kw_xor || k == TokenKind::Kw_xnor || k == TokenKind::Kw_buf ||
        k == TokenKind::Kw_not || k == TokenKind::Kw_bufif0 || k == TokenKind::Kw_bufif1) {
        std::string prim_name = token_kind_to_string(k);
        advance();
        auto inst_res = parse_gate_primitive(prim_name);
        if (!inst_res) return unexpected(inst_res.error());
        mod.instances.push_back(std::move(*inst_res));
        return {};
    }

    // Module instance
    if (k == TokenKind::Identifier) {
        std::string mod_type = advance().text;
        auto inst_res = parse_module_instance(mod_type);
        if (!inst_res) return unexpected(inst_res.error());
        mod.instances.push_back(std::move(*inst_res));
        return {};
    }

    return unexpected(ParseError{
        .message = "Unexpected token in module item: " + std::string(token_kind_to_string(k)),
        .location = current().location
    });
}

expected<ast::AssignNode, ParseError> Parser::parse_continuous_assign() {
    SourceLocation loc = current().location;
    advance(); // consume 'assign'

    auto lhs_res = parse_lhs();
    if (!lhs_res) return unexpected(lhs_res.error());

    auto eq_tok = expect(TokenKind::Assign, "continuous assign '='");
    if (!eq_tok) return unexpected(eq_tok.error());

    auto rhs_res = parse_expression(0);
    if (!rhs_res) return unexpected(rhs_res.error());

    auto semi = expect(TokenKind::Semicolon, "continuous assign terminator");
    if (!semi) return unexpected(semi.error());

    return ast::AssignNode{
        .location = loc,
        .lhs = std::move(*lhs_res),
        .rhs = std::move(*rhs_res)
    };
}

expected<ast::AlwaysBlockNode, ParseError> Parser::parse_always_block() {
    SourceLocation loc = current().location;
    advance(); // consume 'always'

    auto at_tok = expect(TokenKind::At, "'@' after 'always'");
    if (!at_tok) return unexpected(at_tok.error());

    ast::SensitivityList sens;

    // Check for @* or @(*)
    if (match(TokenKind::Star)) {
        sens.kind = ast::SensitivityKind::Star;
    } else if (current().kind == TokenKind::LParen && peek(1).kind == TokenKind::Star) {
        advance(); // consume '('
        advance(); // consume '*'
        auto rparen = expect(TokenKind::RParen, "closing ')' for @(*)");
        if (!rparen) return unexpected(rparen.error());
        sens.kind = ast::SensitivityKind::Star;
    } else {
        auto lparen = expect(TokenKind::LParen, "opening '(' for event sensitivity list");
        if (!lparen) return unexpected(lparen.error());

        sens.kind = ast::SensitivityKind::Explicit;

        while (!is_eof() && current().kind != TokenKind::RParen) {
            ast::EdgeType edge = ast::EdgeType::AnyChange;
            if (match(TokenKind::Kw_posedge)) {
                edge = ast::EdgeType::Posedge;
            } else if (match(TokenKind::Kw_negedge)) {
                edge = ast::EdgeType::Negedge;
            }

            auto sig_tok = expect(TokenKind::Identifier, "signal name in sensitivity list");
            if (!sig_tok) return unexpected(sig_tok.error());

            sens.events.push_back(ast::EventItem{
                .edge = edge,
                .signal_name = sig_tok->text
            });

            if (!match(TokenKind::Kw_or) && !match(TokenKind::Comma)) {
                break;
            }
        }

        auto rparen = expect(TokenKind::RParen, "closing ')' for event sensitivity list");
        if (!rparen) return unexpected(rparen.error());
    }

    auto body_res = parse_statement();
    if (!body_res) return unexpected(body_res.error());

    return ast::AlwaysBlockNode{
        .location = loc,
        .sensitivity = std::move(sens),
        .body = std::move(*body_res)
    };
}

expected<ast::InitialBlockNode, ParseError> Parser::parse_initial_block() {
    SourceLocation loc = current().location;
    advance(); // consume 'initial'

    auto body_res = parse_statement();
    if (!body_res) return unexpected(body_res.error());

    return ast::InitialBlockNode{
        .location = loc,
        .body = std::move(*body_res)
    };
}

expected<ast::InstanceNode, ParseError> Parser::parse_gate_primitive(std::string_view prim_type) {
    SourceLocation loc = current().location;
    std::string inst_name;
    if (current().kind == TokenKind::Identifier) {
        inst_name = advance().text;
    }

    auto lparen = expect(TokenKind::LParen, "gate primitive '('");
    if (!lparen) return unexpected(lparen.error());

    std::vector<ast::PortBinding> bindings;
    while (!is_eof() && current().kind != TokenKind::RParen) {
        auto expr_res = parse_expression(0);
        if (!expr_res) return unexpected(expr_res.error());

        bindings.push_back(ast::PortBinding{
            .port_name = "",
            .connected_expr = std::move(*expr_res)
        });

        if (!match(TokenKind::Comma)) break;
    }

    auto rparen = expect(TokenKind::RParen, "gate primitive ')'");
    if (!rparen) return unexpected(rparen.error());
    auto semi = expect(TokenKind::Semicolon, "gate primitive terminator");
    if (!semi) return unexpected(semi.error());

    return ast::InstanceNode{
        .location = loc,
        .module_type = std::string(prim_type),
        .instance_name = std::move(inst_name),
        .param_overrides = {},
        .port_bindings = std::move(bindings),
        .is_primitive = true
    };
}

expected<ast::InstanceNode, ParseError> Parser::parse_module_instance(std::string_view mod_type) {
    SourceLocation loc = current().location;
    std::vector<ast::ParamOverride> param_overrides;

    // Optional parameter override: #( .P(val) ) or #(val)
    if (match(TokenKind::Hash)) {
        auto lp = expect(TokenKind::LParen, "parameter override '('");
        if (!lp) return unexpected(lp.error());
        while (!is_eof() && current().kind != TokenKind::RParen) {
            std::string pname;
            if (match(TokenKind::Dot)) {
                auto id_t = expect(TokenKind::Identifier, "parameter name override");
                if (!id_t) return unexpected(id_t.error());
                pname = id_t->text;
                auto in_lp = expect(TokenKind::LParen, "parameter value '('");
                if (!in_lp) return unexpected(in_lp.error());
                auto expr_res = parse_expression(0);
                if (!expr_res) return unexpected(expr_res.error());
                auto in_rp = expect(TokenKind::RParen, "parameter value ')'");
                if (!in_rp) return unexpected(in_rp.error());
                param_overrides.push_back({.param_name = std::move(pname), .value_expr = std::move(*expr_res)});
            } else {
                auto expr_res = parse_expression(0);
                if (!expr_res) return unexpected(expr_res.error());
                param_overrides.push_back({.param_name = "", .value_expr = std::move(*expr_res)});
            }
            if (!match(TokenKind::Comma)) break;
        }
        auto rp = expect(TokenKind::RParen, "parameter override ')'");
        if (!rp) return unexpected(rp.error());
    }

    auto inst_tok = expect(TokenKind::Identifier, "instance name");
    if (!inst_tok) return unexpected(inst_tok.error());

    auto lp = expect(TokenKind::LParen, "instance port connections '('");
    if (!lp) return unexpected(lp.error());

    std::vector<ast::PortBinding> port_bindings;
    while (!is_eof() && current().kind != TokenKind::RParen) {
        std::string port_name;
        if (match(TokenKind::Dot)) {
            // Named connection: .port_name(expr)
            auto port_id = expect(TokenKind::Identifier, "port connection identifier");
            if (!port_id) return unexpected(port_id.error());
            port_name = port_id->text;

            auto in_lp = expect(TokenKind::LParen, "port connection '('");
            if (!in_lp) return unexpected(in_lp.error());

            ast::ExprPtr conn_expr = nullptr;
            if (current().kind != TokenKind::RParen) {
                auto expr_res = parse_expression(0);
                if (!expr_res) return unexpected(expr_res.error());
                conn_expr = std::move(*expr_res);
            }

            auto in_rp = expect(TokenKind::RParen, "port connection ')'");
            if (!in_rp) return unexpected(in_rp.error());

            port_bindings.push_back(ast::PortBinding{
                .port_name = std::move(port_name),
                .connected_expr = std::move(conn_expr)
            });
        } else {
            // Positional connection
            auto expr_res = parse_expression(0);
            if (!expr_res) return unexpected(expr_res.error());
            port_bindings.push_back(ast::PortBinding{
                .port_name = "",
                .connected_expr = std::move(*expr_res)
            });
        }

        if (!match(TokenKind::Comma)) break;
    }

    auto rp = expect(TokenKind::RParen, "instance port connections ')'");
    if (!rp) return unexpected(rp.error());

    auto semi = expect(TokenKind::Semicolon, "instance statement terminator");
    if (!semi) return unexpected(semi.error());

    return ast::InstanceNode{
        .location = loc,
        .module_type = std::string(mod_type),
        .instance_name = inst_tok->text,
        .param_overrides = std::move(param_overrides),
        .port_bindings = std::move(port_bindings),
        .is_primitive = false
    };
}

expected<ast::StmtPtr, ParseError> Parser::parse_statement() {
    SourceLocation loc = current().location;
    auto stmt = std::make_unique<ast::Statement>();
    stmt->location = loc;

    // Null statement ';'
    if (match(TokenKind::Semicolon)) {
        stmt->node = ast::NullStmt{};
        return stmt;
    }

    // Begin ... end sequential block
    if (match(TokenKind::Kw_begin)) {
        std::string label;
        if (match(TokenKind::Colon)) {
            auto id_tok = expect(TokenKind::Identifier, "block label");
            if (!id_tok) return unexpected(id_tok.error());
            label = id_tok->text;
        }

        std::vector<ast::StmtPtr> stmts;
        while (!is_eof() && current().kind != TokenKind::Kw_end) {
            auto sub_res = parse_statement();
            if (!sub_res) return unexpected(sub_res.error());
            stmts.push_back(std::move(*sub_res));
        }

        auto end_tok = expect(TokenKind::Kw_end, "'end' for begin block");
        if (!end_tok) return unexpected(end_tok.error());

        // Optional label after end: 'end : label'
        if (match(TokenKind::Colon)) {
            match(TokenKind::Identifier);
        }

        stmt->node = ast::SeqBlockStmt{
            .label = std::move(label),
            .statements = std::move(stmts)
        };
        return stmt;
    }

    // If ... else statement
    if (match(TokenKind::Kw_if)) {
        auto lp = expect(TokenKind::LParen, "'(' after 'if'");
        if (!lp) return unexpected(lp.error());

        auto cond_res = parse_expression(0);
        if (!cond_res) return unexpected(cond_res.error());

        auto rp = expect(TokenKind::RParen, "')' after if condition");
        if (!rp) return unexpected(rp.error());

        auto then_res = parse_statement();
        if (!then_res) return unexpected(then_res.error());

        ast::StmtPtr else_branch = nullptr;
        if (match(TokenKind::Kw_else)) {
            auto else_res = parse_statement();
            if (!else_res) return unexpected(else_res.error());
            else_branch = std::move(*else_res);
        }

        stmt->node = ast::IfStmt{
            .condition = std::move(*cond_res),
            .then_branch = std::move(*then_res),
            .else_branch = std::move(else_branch)
        };
        return stmt;
    }

    // Case statement (case, casez, casex)
    if (current().kind == TokenKind::Kw_case || current().kind == TokenKind::Kw_casez || current().kind == TokenKind::Kw_casex) {
        Token case_tok = advance();
        ast::CaseKind ckind = ast::CaseKind::Exact;
        if (case_tok.kind == TokenKind::Kw_casez) ckind = ast::CaseKind::WildcardZ;
        else if (case_tok.kind == TokenKind::Kw_casex) ckind = ast::CaseKind::WildcardXZ;

        auto lp = expect(TokenKind::LParen, "'(' after case");
        if (!lp) return unexpected(lp.error());

        auto expr_res = parse_expression(0);
        if (!expr_res) return unexpected(expr_res.error());

        auto rp = expect(TokenKind::RParen, "')' after case expression");
        if (!rp) return unexpected(rp.error());

        std::vector<ast::CaseItem> items;
        while (!is_eof() && current().kind != TokenKind::Kw_endcase) {
            ast::CaseItem item;
            if (match(TokenKind::Kw_default)) {
                item.is_default = true;
                match(TokenKind::Colon); // optional colon after default
            } else {
                while (!is_eof()) {
                    auto pat_res = parse_expression(0);
                    if (!pat_res) return unexpected(pat_res.error());
                    item.patterns.push_back(std::move(*pat_res));
                    if (!match(TokenKind::Comma)) break;
                }
                auto col = expect(TokenKind::Colon, "colon after case patterns");
                if (!col) return unexpected(col.error());
            }

            auto item_body_res = parse_statement();
            if (!item_body_res) return unexpected(item_body_res.error());
            item.body = std::move(*item_body_res);

            items.push_back(std::move(item));
        }

        auto endcase = expect(TokenKind::Kw_endcase, "'endcase'");
        if (!endcase) return unexpected(endcase.error());

        stmt->node = ast::CaseStmt{
            .kind = ckind,
            .expression = std::move(*expr_res),
            .items = std::move(items)
        };
        return stmt;
    }

    // System task calls e.g. $finish; $display;
    if (current().kind == TokenKind::SystemIdentifier) {
        advance();
        if (match(TokenKind::LParen)) {
            while (!is_eof() && current().kind != TokenKind::RParen) {
                (void)parse_expression(0);
                if (!match(TokenKind::Comma)) break;
            }
            match(TokenKind::RParen);
        }
        match(TokenKind::Semicolon);
        stmt->node = ast::NullStmt{};
        return stmt;
    }

    // Procedural assignments: Blocking (=) or Non-Blocking (<=)
    auto lhs_res = parse_lhs();
    if (!lhs_res) return unexpected(lhs_res.error());

    if (match(TokenKind::Assign)) {
        auto rhs_res = parse_expression(0);
        if (!rhs_res) return unexpected(rhs_res.error());
        auto semi = expect(TokenKind::Semicolon, "blocking assignment terminator");
        if (!semi) return unexpected(semi.error());

        stmt->node = ast::BlockingAssignStmt{
            .lhs = std::move(*lhs_res),
            .rhs = std::move(*rhs_res)
        };
        return stmt;
    } else if (match(TokenKind::LessEqual)) {
        auto rhs_res = parse_expression(0);
        if (!rhs_res) return unexpected(rhs_res.error());
        auto semi = expect(TokenKind::Semicolon, "non-blocking assignment terminator");
        if (!semi) return unexpected(semi.error());

        stmt->node = ast::NonBlockingAssignStmt{
            .lhs = std::move(*lhs_res),
            .rhs = std::move(*rhs_res)
        };
        return stmt;
    }

    return unexpected(ParseError{
        .message = "Expected '=' or '<=' in procedural assignment",
        .location = current().location
    });
}

expected<ast::LhsPtr, ParseError> Parser::parse_lhs() {
    SourceLocation loc = current().location;
    auto lhs = std::make_unique<ast::Lhs>();
    lhs->location = loc;

    // Concatenation on LHS: { a, b }
    if (match(TokenKind::LBrace)) {
        std::vector<ast::LhsPtr> targets;
        while (!is_eof() && current().kind != TokenKind::RBrace) {
            auto sub_lhs = parse_lhs();
            if (!sub_lhs) return unexpected(sub_lhs.error());
            targets.push_back(std::move(*sub_lhs));
            if (!match(TokenKind::Comma)) break;
        }
        auto rb = expect(TokenKind::RBrace, "closing '}' for LHS concatenation");
        if (!rb) return unexpected(rb.error());
        lhs->node = ast::LhsConcat{.targets = std::move(targets)};
        return lhs;
    }

    auto id_tok = expect(TokenKind::Identifier, "assignment LHS identifier");
    if (!id_tok) return unexpected(id_tok.error());

    if (match(TokenKind::LBracket)) {
        auto expr1_res = parse_expression(0);
        if (!expr1_res) return unexpected(expr1_res.error());

        if (match(TokenKind::Colon)) {
            // Part-select LHS: id[msb : lsb]
            auto expr2_res = parse_expression(0);
            if (!expr2_res) return unexpected(expr2_res.error());
            auto rb = expect(TokenKind::RBracket, "closing ']' for LHS part-select");
            if (!rb) return unexpected(rb.error());

            lhs->node = ast::LhsPartSelect{
                .name = id_tok->text,
                .msb = std::move(*expr1_res),
                .lsb = std::move(*expr2_res)
            };
            return lhs;
        } else {
            // Bit-select LHS: id[index]
            auto rb = expect(TokenKind::RBracket, "closing ']' for LHS bit-select");
            if (!rb) return unexpected(rb.error());

            lhs->node = ast::LhsBitSelect{
                .name = id_tok->text,
                .index = std::move(*expr1_res)
            };
            return lhs;
        }
    }

    lhs->node = ast::LhsIdent{.name = id_tok->text};
    return lhs;
}

// Pratt Parser for Expressions
expected<ast::ExprPtr, ParseError> Parser::parse_expression(uint8_t rbp) {
    if (is_eof()) {
        return unexpected(ParseError{
            .message = "Unexpected EOF in expression",
            .location = current().location
        });
    }

    Token tok = advance();
    auto left_res = parse_nud(tok);
    if (!left_res) return unexpected(left_res.error());
    auto left = std::move(*left_res);

    while (rbp < get_lbp(current().kind)) {
        Token op_tok = advance();
        auto led_res = parse_led(op_tok, std::move(left));
        if (!led_res) return unexpected(led_res.error());
        left = std::move(*led_res);
    }

    return left;
}

expected<ast::ExprPtr, ParseError> Parser::parse_nud(const Token& token) {
    auto expr = std::make_unique<ast::Expression>();
    expr->location = token.location;

    switch (token.kind) {
        case TokenKind::NumberLiteral: {
            expr->deduced_width = token.bit_width;
            expr->is_signed = token.is_signed;
            expr->node = ast::LiteralExpr{
                .value = token.parsed_value,
                .is_signed = token.is_signed,
                .raw_text = token.text
            };
            return expr;
        }

        case TokenKind::StringLiteral: {
            expr->deduced_width = token.bit_width;
            expr->is_signed = false;
            expr->node = ast::LiteralExpr{
                .value = token.parsed_value,
                .is_signed = false,
                .raw_text = token.text
            };
            return expr;
        }

        case TokenKind::Identifier: {
            // Check if followed by '['
            if (match(TokenKind::LBracket)) {
                auto expr1 = parse_expression(0);
                if (!expr1) return unexpected(expr1.error());

                if (match(TokenKind::Colon)) {
                    // Part-select: [msb : lsb]
                    auto expr2 = parse_expression(0);
                    if (!expr2) return unexpected(expr2.error());
                    auto rb = expect(TokenKind::RBracket, "closing ']' for part-select");
                    if (!rb) return unexpected(rb.error());

                    expr->node = ast::PartSelectExpr{
                        .name = token.text,
                        .msb = std::move(*expr1),
                        .lsb = std::move(*expr2)
                    };
                    return expr;
                } else if (match(TokenKind::IndexedPlusColon)) {
                    // Indexed part-select up: [base +: width]
                    auto width_expr = parse_expression(0);
                    if (!width_expr) return unexpected(width_expr.error());
                    auto rb = expect(TokenKind::RBracket, "closing ']' for indexed part-select");
                    if (!rb) return unexpected(rb.error());

                    uint8_t w = static_cast<uint8_t>(evaluate_constant_int(**width_expr));
                    expr->node = ast::IndexedPartSelectExpr{
                        .name = token.text,
                        .base = std::move(*expr1),
                        .width = w,
                        .is_up = true
                    };
                    expr->deduced_width = w;
                    return expr;
                } else if (match(TokenKind::IndexedMinusColon)) {
                    // Indexed part-select down: [base -: width]
                    auto width_expr = parse_expression(0);
                    if (!width_expr) return unexpected(width_expr.error());
                    auto rb = expect(TokenKind::RBracket, "closing ']' for indexed part-select");
                    if (!rb) return unexpected(rb.error());

                    uint8_t w = static_cast<uint8_t>(evaluate_constant_int(**width_expr));
                    expr->node = ast::IndexedPartSelectExpr{
                        .name = token.text,
                        .base = std::move(*expr1),
                        .width = w,
                        .is_up = false
                    };
                    expr->deduced_width = w;
                    return expr;
                } else {
                    // Bit-select: [index]
                    auto rb = expect(TokenKind::RBracket, "closing ']' for bit-select");
                    if (!rb) return unexpected(rb.error());

                    expr->deduced_width = 1;
                    expr->is_signed = false;
                    expr->node = ast::BitSelectExpr{
                        .name = token.text,
                        .index = std::move(*expr1)
                    };
                    return expr;
                }
            }

            expr->node = ast::IdentifierExpr{.name = token.text};
            return expr;
        }

        case TokenKind::SystemIdentifier: {
            // System functions e.g. $signed(a), $unsigned(a)
            auto lp = expect(TokenKind::LParen, "'(' for system function call");
            if (!lp) return unexpected(lp.error());

            std::vector<ast::ExprPtr> args;
            while (!is_eof() && current().kind != TokenKind::RParen) {
                auto arg = parse_expression(0);
                if (!arg) return unexpected(arg.error());
                args.push_back(std::move(*arg));
                if (!match(TokenKind::Comma)) break;
            }

            auto rp = expect(TokenKind::RParen, "')' for system function call");
            if (!rp) return unexpected(rp.error());

            expr->node = ast::SysCallExpr{
                .name = token.text,
                .arguments = std::move(args)
            };
            if (token.text == "$signed") {
                expr->is_signed = true;
            } else if (token.text == "$unsigned") {
                expr->is_signed = false;
            }
            return expr;
        }

        case TokenKind::LParen: {
            auto inner = parse_expression(0);
            if (!inner) return unexpected(inner.error());
            auto rp = expect(TokenKind::RParen, "matching ')'");
            if (!rp) return unexpected(rp.error());
            return inner;
        }

        case TokenKind::LBrace: {
            // Concatenation or replication: { a, b } or { 4 { a } }
            auto first_elem = parse_expression(0);
            if (!first_elem) return unexpected(first_elem.error());

            if (match(TokenKind::LBrace)) {
                // Replication: { count { elem1, elem2 } }
                uint32_t count = static_cast<uint32_t>(evaluate_constant_int(**first_elem));
                std::vector<ast::ExprPtr> rep_elems;
                while (!is_eof() && current().kind != TokenKind::RBrace) {
                    auto rep_elem = parse_expression(0);
                    if (!rep_elem) return unexpected(rep_elem.error());
                    rep_elems.push_back(std::move(*rep_elem));
                    if (!match(TokenKind::Comma)) break;
                }
                auto inner_rb = expect(TokenKind::RBrace, "closing inner '}' in replication");
                if (!inner_rb) return unexpected(inner_rb.error());
                auto outer_rb = expect(TokenKind::RBrace, "closing outer '}' in replication");
                if (!outer_rb) return unexpected(outer_rb.error());

                expr->node = ast::ReplicationExpr{
                    .count_expr = std::move(*first_elem),
                    .constant_count = count,
                    .elements = std::move(rep_elems)
                };
                return expr;
            } else {
                // Concatenation: { elem1, elem2, ... }
                std::vector<ast::ExprPtr> elements;
                elements.push_back(std::move(*first_elem));
                while (match(TokenKind::Comma)) {
                    auto next_elem = parse_expression(0);
                    if (!next_elem) return unexpected(next_elem.error());
                    elements.push_back(std::move(*next_elem));
                }
                auto rb = expect(TokenKind::RBrace, "closing '}' in concatenation");
                if (!rb) return unexpected(rb.error());

                expr->node = ast::ConcatExpr{.elements = std::move(elements)};
                return expr;
            }
        }

        // Unary and reduction operators (RBP = 28)
        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Tilde:
        case TokenKind::Exclamation:
        case TokenKind::Ampersand:
        case TokenKind::Pipe:
        case TokenKind::Caret:
        case TokenKind::TildeCaret:
        case TokenKind::CaretTilde: {
            ast::UnaryOp uop = ast::UnaryOp::Plus;
            switch (token.kind) {
                case TokenKind::Plus: uop = ast::UnaryOp::Plus; break;
                case TokenKind::Minus: uop = ast::UnaryOp::Minus; break;
                case TokenKind::Tilde: uop = ast::UnaryOp::BitNot; break;
                case TokenKind::Exclamation: uop = ast::UnaryOp::LogNot; break;
                case TokenKind::Ampersand: uop = ast::UnaryOp::RedAnd; break;
                case TokenKind::Pipe: uop = ast::UnaryOp::RedOr; break;
                case TokenKind::Caret: uop = ast::UnaryOp::RedXor; break;
                case TokenKind::TildeCaret:
                case TokenKind::CaretTilde: uop = ast::UnaryOp::RedXnor; break;
                default: break;
            }

            auto operand = parse_expression(28);
            if (!operand) return unexpected(operand.error());

            expr->node = ast::UnaryExpr{
                .op = uop,
                .operand = std::move(*operand)
            };
            return expr;
        }

        default:
            return unexpected(ParseError{
                .message = "Unexpected token in expression nud: " + std::string(token_kind_to_string(token.kind)),
                .location = token.location
            });
    }
}

expected<ast::ExprPtr, ParseError> Parser::parse_led(const Token& token, ast::ExprPtr left) {
    auto expr = std::make_unique<ast::Expression>();
    expr->location = token.location;

    // Ternary operator '?' : right-associative (RBP = 1)
    if (token.kind == TokenKind::Question) {
        auto true_branch = parse_expression(0);
        if (!true_branch) return unexpected(true_branch.error());

        auto colon = expect(TokenKind::Colon, "':' in ternary operator");
        if (!colon) return unexpected(colon.error());

        auto false_branch = parse_expression(1);
        if (!false_branch) return unexpected(false_branch.error());

        expr->node = ast::TernaryExpr{
            .condition = std::move(left),
            .true_val = std::move(*true_branch),
            .false_val = std::move(*false_branch)
        };
        return expr;
    }

    // Binary operators
    ast::BinaryOp bop = ast::BinaryOp::Add;
    uint8_t rbp = get_lbp(token.kind);

    // Power '**' is right-associative
    if (token.kind == TokenKind::Power) {
        rbp = 24;
    }

    switch (token.kind) {
        case TokenKind::Plus: bop = ast::BinaryOp::Add; break;
        case TokenKind::Minus: bop = ast::BinaryOp::Sub; break;
        case TokenKind::Star: bop = ast::BinaryOp::Mul; break;
        case TokenKind::Slash: bop = ast::BinaryOp::Div; break;
        case TokenKind::Percent: bop = ast::BinaryOp::Mod; break;
        case TokenKind::Power: bop = ast::BinaryOp::Power; break;
        case TokenKind::Ampersand: bop = ast::BinaryOp::BitAnd; break;
        case TokenKind::Pipe: bop = ast::BinaryOp::BitOr; break;
        case TokenKind::Caret: bop = ast::BinaryOp::BitXor; break;
        case TokenKind::CaretTilde:
        case TokenKind::TildeCaret: bop = ast::BinaryOp::BitXnor; break;
        case TokenKind::ShiftLeft: bop = ast::BinaryOp::ShiftLeft; break;
        case TokenKind::ShiftRight: bop = ast::BinaryOp::ShiftRight; break;
        case TokenKind::ArithShiftLeft: bop = ast::BinaryOp::ArithShiftLeft; break;
        case TokenKind::ArithShiftRight: bop = ast::BinaryOp::ArithShiftRight; break;
        case TokenKind::LessThan: bop = ast::BinaryOp::LessThan; break;
        case TokenKind::LessEqual: bop = ast::BinaryOp::LessEqual; break;
        case TokenKind::GreaterThan: bop = ast::BinaryOp::GreaterThan; break;
        case TokenKind::GreaterEqual: bop = ast::BinaryOp::GreaterEqual; break;
        case TokenKind::Equal2: bop = ast::BinaryOp::Equal; break;
        case TokenKind::ExclamationEqual: bop = ast::BinaryOp::NotEqual; break;
        case TokenKind::Equal3: bop = ast::BinaryOp::CaseEqual; break;
        case TokenKind::ExclamationEqual2: bop = ast::BinaryOp::CaseNotEqual; break;
        case TokenKind::Ampersand2: bop = ast::BinaryOp::LogAnd; break;
        case TokenKind::Pipe2: bop = ast::BinaryOp::LogOr; break;
        default:
            return unexpected(ParseError{
                .message = "Unknown binary operator: " + std::string(token_kind_to_string(token.kind)),
                .location = token.location
            });
    }

    auto right = parse_expression(rbp);
    if (!right) return unexpected(right.error());

    expr->node = ast::BinaryExpr{
        .op = bop,
        .left = std::move(left),
        .right = std::move(*right)
    };
    return expr;
}

int32_t Parser::evaluate_constant_int(const ast::Expression& expr) const {
    if (auto* lit = std::get_if<ast::LiteralExpr>(&expr.node)) {
        return static_cast<int32_t>(lit->value.to_int64_lossy());
    }
    if (auto* bin = std::get_if<ast::BinaryExpr>(&expr.node)) {
        int32_t l = evaluate_constant_int(*bin->left);
        int32_t r = evaluate_constant_int(*bin->right);
        switch (bin->op) {
            case ast::BinaryOp::Add: return l + r;
            case ast::BinaryOp::Sub: return l - r;
            case ast::BinaryOp::Mul: return l * r;
            case ast::BinaryOp::Div: return (r != 0) ? (l / r) : 0;
            case ast::BinaryOp::Mod: return (r != 0) ? (l % r) : 0;
            default: break;
        }
    }
    if (auto* un = std::get_if<ast::UnaryExpr>(&expr.node)) {
        int32_t v = evaluate_constant_int(*un->operand);
        if (un->op == ast::UnaryOp::Minus) return -v;
        if (un->op == ast::UnaryOp::Plus) return v;
    }
    return 0;
}

} // namespace logicpp::verilog
