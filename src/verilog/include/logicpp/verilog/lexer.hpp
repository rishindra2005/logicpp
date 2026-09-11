#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "logicpp/verilog/expected.hpp"
#include "logicpp/core/types.hpp"

namespace logicpp::verilog {

struct SourceLocation {
    uint32_t line{1};
    uint32_t column{1};
    size_t   offset{0};
};

enum class TokenKind : uint16_t {
    Eof = 0,
    Invalid,

    // Identifiers & Literals
    Identifier,
    SystemIdentifier,
    NumberLiteral,
    StringLiteral,

    // Keywords - Structural & Declarations
    Kw_module,
    Kw_endmodule,
    Kw_macromodule,
    Kw_input,
    Kw_output,
    Kw_inout,
    Kw_wire,
    Kw_reg,
    Kw_integer,
    Kw_parameter,
    Kw_localparam,
    Kw_genvar,
    Kw_generate,
    Kw_endgenerate,
    Kw_signed,
    Kw_tri,
    Kw_tri0,
    Kw_tri1,
    Kw_supply0,
    Kw_supply1,

    // Keywords - Behavioral & Procedural
    Kw_assign,
    Kw_always,
    Kw_initial,
    Kw_begin,
    Kw_end,
    Kw_if,
    Kw_else,
    Kw_case,
    Kw_casex,
    Kw_casez,
    Kw_endcase,
    Kw_default,
    Kw_for,
    Kw_while,
    Kw_repeat,
    Kw_forever,
    Kw_function,
    Kw_endfunction,
    Kw_task,
    Kw_endtask,

    // Keywords - Timing & Sensitivity
    Kw_posedge,
    Kw_negedge,
    Kw_or,

    // Keywords - Gate Primitives
    Kw_and,
    Kw_nand,
    Kw_or_prim,
    Kw_nor,
    Kw_xor,
    Kw_xnor,
    Kw_buf,
    Kw_not,
    Kw_bufif0,
    Kw_bufif1,
    Kw_notif0,
    Kw_notif1,

    // Operators - Arithmetic
    Plus,            // +
    Minus,           // -
    Star,            // *
    Slash,           // /
    Percent,         // %
    Power,           // **

    // Operators - Bitwise
    Tilde,           // ~
    Ampersand,       // &
    Pipe,            // |
    Caret,           // ^
    TildeCaret,      // ~^
    CaretTilde,      // ^~

    // Operators - Logical
    Exclamation,     // !
    Ampersand2,      // &&
    Pipe2,           // ||

    // Operators - Relational & Equality
    LessThan,        // <
    LessEqual,       // <=
    GreaterThan,     // >
    GreaterEqual,    // >=
    Equal2,          // ==
    ExclamationEqual,// !=
    Equal3,          // ===
    ExclamationEqual2,// !==

    // Operators - Shift
    ShiftLeft,       // <<
    ShiftRight,      // >>
    ArithShiftLeft,  // <<<
    ArithShiftRight, // >>>

    // Operators - Ternary & Delimiters
    Question,        // ?
    Colon,           // :
    IndexedPlusColon,// +:
    IndexedMinusColon,// -:
    Assign,          // =
    At,              // @
    Hash,            // #
    Dollar,          // $
    Comma,           // ,
    Semicolon,       // ;
    Dot,             // .
    LParen,          // (
    RParen,          // )
    LBracket,        // [
    RBracket,        // ]
    LBrace,          // {
    RBrace,          // }

    // Directives
    DirectiveTimescale,
    DirectiveDefine,
    DirectiveIfdef,
    DirectiveIfndef,
    DirectiveElse,
    DirectiveEndif,
    DirectiveInclude,
    DirectiveDefaultNettype
};

[[nodiscard]] const char* token_kind_to_string(TokenKind kind) noexcept;

struct Token {
    TokenKind          kind{TokenKind::Invalid};
    std::string        text;
    SourceLocation     location;

    uint8_t            bit_width{32};
    bool               is_signed{false};
    bool               is_sized{false};
    core::LogicVector  parsed_value{32, core::Logic4::Zero};
};

struct LexerError {
    std::string    message;
    SourceLocation location;
};

class Lexer {
public:
    explicit Lexer(std::string_view source);

    [[nodiscard]] expected<std::vector<Token>, LexerError> tokenize();

private:
    std::string_view source_;
    size_t           cursor_{0};
    uint32_t         line_{1};
    uint32_t         col_{1};

    [[nodiscard]] bool is_eof() const noexcept;
    [[nodiscard]] char peek() const noexcept;
    [[nodiscard]] char peek(size_t offset) const noexcept;
    char advance() noexcept;
    bool match(char expected) noexcept;
    [[nodiscard]] SourceLocation current_location() const noexcept;

    void skip_whitespace_and_comments();
    expected<Token, LexerError> scan_identifier_or_keyword();
    expected<Token, LexerError> scan_escaped_identifier();
    expected<Token, LexerError> scan_system_identifier();
    expected<Token, LexerError> scan_number();
    expected<Token, LexerError> scan_based_number_body(SourceLocation loc, uint8_t width, bool is_sized);
    expected<Token, LexerError> scan_string();
    expected<Token, LexerError> scan_compiler_directive();
};

} // namespace logicpp::verilog
