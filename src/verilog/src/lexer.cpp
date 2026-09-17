#include "logicpp/verilog/lexer.hpp"
#include <cctype>
#include <unordered_map>
#include <algorithm>

namespace logicpp::verilog {

const char* token_kind_to_string(TokenKind kind) noexcept {
    switch (kind) {
        case TokenKind::Eof: return "EOF";
        case TokenKind::Invalid: return "Invalid";
        case TokenKind::Identifier: return "Identifier";
        case TokenKind::SystemIdentifier: return "SystemIdentifier";
        case TokenKind::NumberLiteral: return "NumberLiteral";
        case TokenKind::StringLiteral: return "StringLiteral";
        case TokenKind::Kw_module: return "module";
        case TokenKind::Kw_endmodule: return "endmodule";
        case TokenKind::Kw_macromodule: return "macromodule";
        case TokenKind::Kw_input: return "input";
        case TokenKind::Kw_output: return "output";
        case TokenKind::Kw_inout: return "inout";
        case TokenKind::Kw_wire: return "wire";
        case TokenKind::Kw_reg: return "reg";
        case TokenKind::Kw_integer: return "integer";
        case TokenKind::Kw_parameter: return "parameter";
        case TokenKind::Kw_localparam: return "localparam";
        case TokenKind::Kw_genvar: return "genvar";
        case TokenKind::Kw_generate: return "generate";
        case TokenKind::Kw_endgenerate: return "endgenerate";
        case TokenKind::Kw_signed: return "signed";
        case TokenKind::Kw_tri: return "tri";
        case TokenKind::Kw_tri0: return "tri0";
        case TokenKind::Kw_tri1: return "tri1";
        case TokenKind::Kw_supply0: return "supply0";
        case TokenKind::Kw_supply1: return "supply1";
        case TokenKind::Kw_assign: return "assign";
        case TokenKind::Kw_always: return "always";
        case TokenKind::Kw_initial: return "initial";
        case TokenKind::Kw_begin: return "begin";
        case TokenKind::Kw_end: return "end";
        case TokenKind::Kw_if: return "if";
        case TokenKind::Kw_else: return "else";
        case TokenKind::Kw_case: return "case";
        case TokenKind::Kw_casex: return "casex";
        case TokenKind::Kw_casez: return "casez";
        case TokenKind::Kw_endcase: return "endcase";
        case TokenKind::Kw_default: return "default";
        case TokenKind::Kw_for: return "for";
        case TokenKind::Kw_while: return "while";
        case TokenKind::Kw_repeat: return "repeat";
        case TokenKind::Kw_forever: return "forever";
        case TokenKind::Kw_function: return "function";
        case TokenKind::Kw_endfunction: return "endfunction";
        case TokenKind::Kw_task: return "task";
        case TokenKind::Kw_endtask: return "endtask";
        case TokenKind::Kw_posedge: return "posedge";
        case TokenKind::Kw_negedge: return "negedge";
        case TokenKind::Kw_or: return "or";
        case TokenKind::Kw_and: return "and";
        case TokenKind::Kw_nand: return "nand";
        case TokenKind::Kw_or_prim: return "or_prim";
        case TokenKind::Kw_nor: return "nor";
        case TokenKind::Kw_xor: return "xor";
        case TokenKind::Kw_xnor: return "xnor";
        case TokenKind::Kw_buf: return "buf";
        case TokenKind::Kw_not: return "not";
        case TokenKind::Kw_bufif0: return "bufif0";
        case TokenKind::Kw_bufif1: return "bufif1";
        case TokenKind::Kw_notif0: return "notif0";
        case TokenKind::Kw_notif1: return "notif1";
        case TokenKind::Plus: return "+";
        case TokenKind::Minus: return "-";
        case TokenKind::Star: return "*";
        case TokenKind::Slash: return "/";
        case TokenKind::Percent: return "%";
        case TokenKind::Power: return "**";
        case TokenKind::Tilde: return "~";
        case TokenKind::Ampersand: return "&";
        case TokenKind::Pipe: return "|";
        case TokenKind::Caret: return "^";
        case TokenKind::TildeCaret: return "~^";
        case TokenKind::CaretTilde: return "^~";
        case TokenKind::Exclamation: return "!";
        case TokenKind::Ampersand2: return "&&";
        case TokenKind::Pipe2: return "||";
        case TokenKind::LessThan: return "<";
        case TokenKind::LessEqual: return "<=";
        case TokenKind::GreaterThan: return ">";
        case TokenKind::GreaterEqual: return ">=";
        case TokenKind::Equal2: return "==";
        case TokenKind::ExclamationEqual: return "!=";
        case TokenKind::Equal3: return "===";
        case TokenKind::ExclamationEqual2: return "!==";
        case TokenKind::ShiftLeft: return "<<";
        case TokenKind::ShiftRight: return ">>";
        case TokenKind::ArithShiftLeft: return "<<<";
        case TokenKind::ArithShiftRight: return ">>>";
        case TokenKind::Question: return "?";
        case TokenKind::Colon: return ":";
        case TokenKind::IndexedPlusColon: return "+:";
        case TokenKind::IndexedMinusColon: return "-:";
        case TokenKind::Assign: return "=";
        case TokenKind::At: return "@";
        case TokenKind::Hash: return "#";
        case TokenKind::Dollar: return "$";
        case TokenKind::Comma: return ",";
        case TokenKind::Semicolon: return ";";
        case TokenKind::Dot: return ".";
        case TokenKind::LParen: return "(";
        case TokenKind::RParen: return ")";
        case TokenKind::LBracket: return "[";
        case TokenKind::RBracket: return "]";
        case TokenKind::LBrace: return "{";
        case TokenKind::RBrace: return "}";
        case TokenKind::DirectiveTimescale: return "`timescale";
        case TokenKind::DirectiveDefine: return "`define";
        case TokenKind::DirectiveIfdef: return "`ifdef";
        case TokenKind::DirectiveIfndef: return "`ifndef";
        case TokenKind::DirectiveElse: return "`else";
        case TokenKind::DirectiveEndif: return "`endif";
        case TokenKind::DirectiveInclude: return "`include";
        case TokenKind::DirectiveDefaultNettype: return "`default_nettype";
    }
    return "Unknown";
}

namespace {

const std::unordered_map<std::string_view, TokenKind>& keyword_map() {
    static const std::unordered_map<std::string_view, TokenKind> s_map = {
        {"module", TokenKind::Kw_module},
        {"endmodule", TokenKind::Kw_endmodule},
        {"macromodule", TokenKind::Kw_macromodule},
        {"input", TokenKind::Kw_input},
        {"output", TokenKind::Kw_output},
        {"inout", TokenKind::Kw_inout},
        {"wire", TokenKind::Kw_wire},
        {"reg", TokenKind::Kw_reg},
        {"integer", TokenKind::Kw_integer},
        {"parameter", TokenKind::Kw_parameter},
        {"localparam", TokenKind::Kw_localparam},
        {"genvar", TokenKind::Kw_genvar},
        {"generate", TokenKind::Kw_generate},
        {"endgenerate", TokenKind::Kw_endgenerate},
        {"signed", TokenKind::Kw_signed},
        {"tri", TokenKind::Kw_tri},
        {"tri0", TokenKind::Kw_tri0},
        {"tri1", TokenKind::Kw_tri1},
        {"supply0", TokenKind::Kw_supply0},
        {"supply1", TokenKind::Kw_supply1},
        {"assign", TokenKind::Kw_assign},
        {"always", TokenKind::Kw_always},
        {"initial", TokenKind::Kw_initial},
        {"begin", TokenKind::Kw_begin},
        {"end", TokenKind::Kw_end},
        {"if", TokenKind::Kw_if},
        {"else", TokenKind::Kw_else},
        {"case", TokenKind::Kw_case},
        {"casex", TokenKind::Kw_casex},
        {"casez", TokenKind::Kw_casez},
        {"endcase", TokenKind::Kw_endcase},
        {"default", TokenKind::Kw_default},
        {"for", TokenKind::Kw_for},
        {"while", TokenKind::Kw_while},
        {"repeat", TokenKind::Kw_repeat},
        {"forever", TokenKind::Kw_forever},
        {"function", TokenKind::Kw_function},
        {"endfunction", TokenKind::Kw_endfunction},
        {"task", TokenKind::Kw_task},
        {"endtask", TokenKind::Kw_endtask},
        {"posedge", TokenKind::Kw_posedge},
        {"negedge", TokenKind::Kw_negedge},
        {"or", TokenKind::Kw_or},
        {"and", TokenKind::Kw_and},
        {"nand", TokenKind::Kw_nand},
        {"nor", TokenKind::Kw_nor},
        {"xor", TokenKind::Kw_xor},
        {"xnor", TokenKind::Kw_xnor},
        {"buf", TokenKind::Kw_buf},
        {"not", TokenKind::Kw_not},
        {"bufif0", TokenKind::Kw_bufif0},
        {"bufif1", TokenKind::Kw_bufif1},
        {"notif0", TokenKind::Kw_notif0},
        {"notif1", TokenKind::Kw_notif1}
    };
    return s_map;
}

} // namespace

Lexer::Lexer(std::string_view source)
    : source_(source) {}

bool Lexer::is_eof() const noexcept {
    return cursor_ >= source_.size();
}

char Lexer::peek() const noexcept {
    if (is_eof()) return '\0';
    return source_[cursor_];
}

char Lexer::peek(size_t offset) const noexcept {
    if (cursor_ + offset >= source_.size()) return '\0';
    return source_[cursor_ + offset];
}

char Lexer::advance() noexcept {
    if (is_eof()) return '\0';
    char c = source_[cursor_++];
    if (c == '\n') {
        line_++;
        col_ = 1;
    } else {
        col_++;
    }
    return c;
}

bool Lexer::match(char expected) noexcept {
    if (is_eof() || source_[cursor_] != expected) return false;
    advance();
    return true;
}

SourceLocation Lexer::current_location() const noexcept {
    return SourceLocation{line_, col_, cursor_};
}

void Lexer::skip_whitespace_and_comments() {
    while (!is_eof()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek(1) == '/') {
            // Single-line comment
            advance();
            advance();
            while (!is_eof() && peek() != '\n') {
                advance();
            }
            if (!is_eof()) advance(); // consume '\n'
        } else if (c == '/' && peek(1) == '*') {
            // Block comment
            advance();
            advance();
            while (!is_eof()) {
                if (peek() == '*' && peek(1) == '/') {
                    advance();
                    advance();
                    break;
                }
                advance();
            }
        } else {
            break;
        }
    }
}

expected<std::vector<Token>, LexerError> Lexer::tokenize() {
    std::vector<Token> tokens;

    while (true) {
        skip_whitespace_and_comments();
        if (is_eof()) {
            tokens.push_back(Token{
                .kind = TokenKind::Eof,
                .text = "",
                .location = current_location(),
                .bit_width = 0,
                .is_signed = false,
                .is_sized = false,
                .parsed_value = core::LogicVector(1, core::Logic4::Zero)
            });
            break;
        }

        SourceLocation loc = current_location();
        char c = peek();

        // Compiler directives starting with `
        if (c == '`') {
            auto directive_res = scan_compiler_directive();
            if (!directive_res) return unexpected(directive_res.error());
            tokens.push_back(*directive_res);
            continue;
        }

        // Numbers: digits or based numbers like 'b101
        if (std::isdigit(static_cast<unsigned char>(c))) {
            auto num_res = scan_number();
            if (!num_res) return unexpected(num_res.error());
            tokens.push_back(*num_res);
            continue;
        }

        if (c == '\'') {
            // Unsized based number e.g. 'b101, 'hFF
            auto num_res = scan_based_number_body(loc, 32, false);
            if (!num_res) return unexpected(num_res.error());
            tokens.push_back(*num_res);
            continue;
        }

        // String literals
        if (c == '"') {
            auto str_res = scan_string();
            if (!str_res) return unexpected(str_res.error());
            tokens.push_back(*str_res);
            continue;
        }

        // Escaped identifiers
        if (c == '\\') {
            auto esc_res = scan_escaped_identifier();
            if (!esc_res) return unexpected(esc_res.error());
            tokens.push_back(*esc_res);
            continue;
        }

        // System identifiers starting with $
        if (c == '$') {
            auto sys_res = scan_system_identifier();
            if (!sys_res) return unexpected(sys_res.error());
            tokens.push_back(*sys_res);
            continue;
        }

        // Standard identifiers or keywords
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            auto id_res = scan_identifier_or_keyword();
            if (!id_res) return unexpected(id_res.error());
            tokens.push_back(*id_res);
            continue;
        }

        // Multi-character and single-character operators
        advance();
        TokenKind kind = TokenKind::Invalid;
        std::string text;
        text.push_back(c);

        switch (c) {
            case '+':
                if (match(':')) {
                    kind = TokenKind::IndexedPlusColon;
                    text = "+:";
                } else {
                    kind = TokenKind::Plus;
                }
                break;
            case '-':
                if (match(':')) {
                    kind = TokenKind::IndexedMinusColon;
                    text = "-:";
                } else {
                    kind = TokenKind::Minus;
                }
                break;
            case '*':
                if (match('*')) {
                    kind = TokenKind::Power;
                    text = "**";
                } else {
                    kind = TokenKind::Star;
                }
                break;
            case '/':
                kind = TokenKind::Slash;
                break;
            case '%':
                kind = TokenKind::Percent;
                break;
            case '~':
                if (match('^')) {
                    kind = TokenKind::TildeCaret;
                    text = "~^";
                } else if (match('&')) {
                    // Verilog reduction NAND ~&
                    kind = TokenKind::Tilde; // handled in parser as ~ and & or custom
                    // Actually, let's treat ~& as Tilde then Ampersand if needed or check
                    // We can emit Tilde and rewind or keep separate
                    cursor_--; col_--; // rewind '&'
                } else if (match('|')) {
                    kind = TokenKind::Tilde;
                    cursor_--; col_--; // rewind '|'
                } else {
                    kind = TokenKind::Tilde;
                }
                break;
            case '&':
                if (match('&')) {
                    kind = TokenKind::Ampersand2;
                    text = "&&";
                } else {
                    kind = TokenKind::Ampersand;
                }
                break;
            case '|':
                if (match('|')) {
                    kind = TokenKind::Pipe2;
                    text = "||";
                } else {
                    kind = TokenKind::Pipe;
                }
                break;
            case '^':
                if (match('~')) {
                    kind = TokenKind::CaretTilde;
                    text = "^~";
                } else {
                    kind = TokenKind::Caret;
                }
                break;
            case '!':
                if (match('=')) {
                    if (match('=')) {
                        kind = TokenKind::ExclamationEqual2;
                        text = "!==";
                    } else {
                        kind = TokenKind::ExclamationEqual;
                        text = "!=";
                    }
                } else {
                    kind = TokenKind::Exclamation;
                }
                break;
            case '=':
                if (match('=')) {
                    if (match('=')) {
                        kind = TokenKind::Equal3;
                        text = "===";
                    } else {
                        kind = TokenKind::Equal2;
                        text = "==";
                    }
                } else {
                    kind = TokenKind::Assign;
                }
                break;
            case '<':
                if (match('<')) {
                    if (match('<')) {
                        kind = TokenKind::ArithShiftLeft;
                        text = "<<<";
                    } else {
                        kind = TokenKind::ShiftLeft;
                        text = "<<";
                    }
                } else if (match('=')) {
                    kind = TokenKind::LessEqual;
                    text = "<=";
                } else {
                    kind = TokenKind::LessThan;
                }
                break;
            case '>':
                if (match('>')) {
                    if (match('>')) {
                        kind = TokenKind::ArithShiftRight;
                        text = ">>>";
                    } else {
                        kind = TokenKind::ShiftRight;
                        text = ">>";
                    }
                } else if (match('=')) {
                    kind = TokenKind::GreaterEqual;
                    text = ">=";
                } else {
                    kind = TokenKind::GreaterThan;
                }
                break;
            case '?': kind = TokenKind::Question; break;
            case ':': kind = TokenKind::Colon; break;
            case '@': kind = TokenKind::At; break;
            case '#': kind = TokenKind::Hash; break;
            case '$': kind = TokenKind::Dollar; break;
            case ',': kind = TokenKind::Comma; break;
            case ';': kind = TokenKind::Semicolon; break;
            case '.': kind = TokenKind::Dot; break;
            case '(': kind = TokenKind::LParen; break;
            case ')': kind = TokenKind::RParen; break;
            case '[': kind = TokenKind::LBracket; break;
            case ']': kind = TokenKind::RBracket; break;
            case '{': kind = TokenKind::LBrace; break;
            case '}': kind = TokenKind::RBrace; break;
            default:
                return unexpected(LexerError{
                    .message = std::string("Unexpected character: '") + c + "'",
                    .location = loc
                });
        }

        tokens.push_back(Token{
            .kind = kind,
            .text = std::move(text),
            .location = loc,
            .bit_width = 0,
            .is_signed = false,
            .is_sized = false,
            .parsed_value = core::LogicVector(1, core::Logic4::Zero)
        });
    }

    return tokens;
}

expected<Token, LexerError> Lexer::scan_identifier_or_keyword() {
    SourceLocation loc = current_location();
    size_t start = cursor_;

    while (!is_eof()) {
        char c = peek();
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$') {
            advance();
        } else {
            break;
        }
    }

    std::string_view text = source_.substr(start, cursor_ - start);
    const auto& kw = keyword_map();
    auto it = kw.find(text);
    if (it != kw.end()) {
        return Token{
            .kind = it->second,
            .text = std::string(text),
            .location = loc,
            .bit_width = 0,
            .is_signed = false,
            .is_sized = false,
            .parsed_value = core::LogicVector(1, core::Logic4::Zero)
        };
    }

    return Token{
        .kind = TokenKind::Identifier,
        .text = std::string(text),
        .location = loc,
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
}

expected<Token, LexerError> Lexer::scan_escaped_identifier() {
    SourceLocation loc = current_location();
    advance(); // consume '\'
    size_t start = cursor_;

    while (!is_eof()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            break;
        }
        advance();
    }

    std::string text(source_.substr(start, cursor_ - start));
    if (text.empty()) {
        return unexpected(LexerError{
            .message = "Empty escaped identifier",
            .location = loc
        });
    }

    return Token{
        .kind = TokenKind::Identifier,
        .text = std::move(text),
        .location = loc,
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
}

expected<Token, LexerError> Lexer::scan_system_identifier() {
    SourceLocation loc = current_location();
    advance(); // consume '$'
    size_t start = cursor_;

    while (!is_eof()) {
        char c = peek();
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$') {
            advance();
        } else {
            break;
        }
    }

    std::string text = "$" + std::string(source_.substr(start, cursor_ - start));
    return Token{
        .kind = TokenKind::SystemIdentifier,
        .text = std::move(text),
        .location = loc,
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
}

expected<Token, LexerError> Lexer::scan_number() {
    SourceLocation loc = current_location();
    size_t start = cursor_;

    // Read initial decimal digits
    uint64_t val = 0;
    while (!is_eof()) {
        char c = peek();
        if (std::isdigit(static_cast<unsigned char>(c))) {
            val = val * 10 + static_cast<uint64_t>(c - '0');
            advance();
        } else if (c == '_') {
            advance();
        } else {
            break;
        }
    }

    // Check if followed by apostrophe (sized based number e.g. 8'hFF)
    if (!is_eof() && peek() == '\'') {
        uint8_t width = static_cast<uint8_t>(std::clamp<uint64_t>(val, 1, 64));
        return scan_based_number_body(loc, width, true);
    }

    // Unsized unbased decimal integer (defaults to 32-bit signed integer per Verilog standard)
    std::string text(source_.substr(start, cursor_ - start));
    uint8_t width = 32;
    core::LogicVector lv = core::LogicVector::from_uint64(width, val);

    return Token{
        .kind = TokenKind::NumberLiteral,
        .text = std::move(text),
        .location = loc,
        .bit_width = width,
        .is_signed = true,
        .is_sized = false,
        .parsed_value = lv
    };
}

expected<Token, LexerError> Lexer::scan_based_number_body(SourceLocation loc, uint8_t width, bool is_sized) {
    // Current char must be '\''
    if (!match('\'')) {
        return unexpected(LexerError{
            .message = "Expected apostrophe in based number",
            .location = loc
        });
    }

    bool is_signed = false;
    if (peek() == 's' || peek() == 'S') {
        is_signed = true;
        advance();
    }

    if (is_eof()) {
        return unexpected(LexerError{
            .message = "Unexpected EOF after base specifier prefix",
            .location = loc
        });
    }

    char base_char = advance();
    int radix = 0;
    switch (base_char) {
        case 'b': case 'B': radix = 2; break;
        case 'o': case 'O': radix = 8; break;
        case 'd': case 'D': radix = 10; break;
        case 'h': case 'H': radix = 16; break;
        default:
            return unexpected(LexerError{
                .message = std::string("Unknown number base '") + base_char + "'",
                .location = loc
            });
    }

    // Gather digit characters
    std::vector<char> digits;
    while (!is_eof()) {
        char c = peek();
        if (c == '_') {
            advance();
            continue;
        }
        if (radix == 2) {
            if (c == '0' || c == '1' || c == 'x' || c == 'X' || c == 'z' || c == 'Z' || c == '?') {
                digits.push_back(c);
                advance();
            } else {
                break;
            }
        } else if (radix == 8) {
            if ((c >= '0' && c <= '7') || c == 'x' || c == 'X' || c == 'z' || c == 'Z' || c == '?') {
                digits.push_back(c);
                advance();
            } else {
                break;
            }
        } else if (radix == 10) {
            if (std::isdigit(static_cast<unsigned char>(c)) || c == 'x' || c == 'X' || c == 'z' || c == 'Z' || c == '?') {
                digits.push_back(c);
                advance();
            } else {
                break;
            }
        } else if (radix == 16) {
            if (std::isxdigit(static_cast<unsigned char>(c)) || c == 'x' || c == 'X' || c == 'z' || c == 'Z' || c == '?') {
                digits.push_back(c);
                advance();
            } else {
                break;
            }
        }
    }

    if (digits.empty()) {
        return unexpected(LexerError{
            .message = "No digits found for based number",
            .location = loc
        });
    }

    // Construct LogicVector according to Verilog rules
    width = std::clamp<uint8_t>(width, 1, 64);
    core::LogicVector result(width, core::Logic4::Zero);

    if (radix == 10) {
        if (digits.size() == 1 && (digits[0] == 'x' || digits[0] == 'X')) {
            result = core::LogicVector::all_x(width);
        } else if (digits.size() == 1 && (digits[0] == 'z' || digits[0] == 'Z' || digits[0] == '?')) {
            result = core::LogicVector::all_z(width);
        } else {
            uint64_t val = 0;
            for (char d : digits) {
                if (std::isdigit(static_cast<unsigned char>(d))) {
                    val = val * 10 + static_cast<uint64_t>(d - '0');
                }
            }
            result = core::LogicVector::from_uint64(width, val);
        }
    } else {
        // Build bit list from LSB to MSB
        std::vector<core::Logic4> bits;
        // Parse from right to left (LSB to MSB)
        for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
            char d = *it;
            if (radix == 2) {
                switch (d) {
                    case '0': bits.push_back(core::Logic4::Zero); break;
                    case '1': bits.push_back(core::Logic4::One); break;
                    case 'x': case 'X': bits.push_back(core::Logic4::X); break;
                    case 'z': case 'Z': case '?': bits.push_back(core::Logic4::Z); break;
                    default: bits.push_back(core::Logic4::Zero); break;
                }
            } else if (radix == 8) {
                if (d == 'x' || d == 'X') {
                    bits.push_back(core::Logic4::X);
                    bits.push_back(core::Logic4::X);
                    bits.push_back(core::Logic4::X);
                } else if (d == 'z' || d == 'Z' || d == '?') {
                    bits.push_back(core::Logic4::Z);
                    bits.push_back(core::Logic4::Z);
                    bits.push_back(core::Logic4::Z);
                } else {
                    int v = d - '0';
                    bits.push_back((v & 1) ? core::Logic4::One : core::Logic4::Zero);
                    bits.push_back((v & 2) ? core::Logic4::One : core::Logic4::Zero);
                    bits.push_back((v & 4) ? core::Logic4::One : core::Logic4::Zero);
                }
            } else if (radix == 16) {
                if (d == 'x' || d == 'X') {
                    for (int i = 0; i < 4; ++i) bits.push_back(core::Logic4::X);
                } else if (d == 'z' || d == 'Z' || d == '?') {
                    for (int i = 0; i < 4; ++i) bits.push_back(core::Logic4::Z);
                } else {
                    int v = 0;
                    if (d >= '0' && d <= '9') v = d - '0';
                    else if (d >= 'a' && d <= 'f') v = 10 + (d - 'a');
                    else if (d >= 'A' && d <= 'F') v = 10 + (d - 'A');
                    bits.push_back((v & 1) ? core::Logic4::One : core::Logic4::Zero);
                    bits.push_back((v & 2) ? core::Logic4::One : core::Logic4::Zero);
                    bits.push_back((v & 4) ? core::Logic4::One : core::Logic4::Zero);
                    bits.push_back((v & 8) ? core::Logic4::One : core::Logic4::Zero);
                }
            }
        }

        // Apply Verilog MSB extension rule
        core::Logic4 extension_bit = core::Logic4::Zero;
        if (!bits.empty()) {
            core::Logic4 msb = bits.back();
            if (msb == core::Logic4::X) {
                extension_bit = core::Logic4::X;
            } else if (msb == core::Logic4::Z) {
                extension_bit = core::Logic4::Z;
            }
        }

        for (uint8_t i = 0; i < width; ++i) {
            if (i < bits.size()) {
                result.set_bit(i, bits[i]);
            } else {
                result.set_bit(i, extension_bit);
            }
        }
    }

    std::string text = std::to_string(width) + "'" + (is_signed ? "s" : "") + base_char;
    for (char d : digits) text.push_back(d);

    return Token{
        .kind = TokenKind::NumberLiteral,
        .text = std::move(text),
        .location = loc,
        .bit_width = width,
        .is_signed = is_signed,
        .is_sized = is_sized,
        .parsed_value = result
    };
}

expected<Token, LexerError> Lexer::scan_string() {
    SourceLocation loc = current_location();
    advance(); // consume opening '"'
    std::string text;

    while (!is_eof()) {
        char c = advance();
        if (c == '"') {
            break;
        }
        if (c == '\\' && !is_eof()) {
            char esc = advance();
            switch (esc) {
                case 'n': text.push_back('\n'); break;
                case 't': text.push_back('\t'); break;
                case 'r': text.push_back('\r'); break;
                case '\\': text.push_back('\\'); break;
                case '"': text.push_back('"'); break;
                default: text.push_back(esc); break;
            }
        } else {
            text.push_back(c);
        }
    }

    uint8_t bw = static_cast<uint8_t>(std::max<size_t>(8, std::min<size_t>(text.size() * 8, 64)));
    core::LogicVector val(bw, core::Logic4::Zero);
    for (size_t i = 0; i < text.size() && i * 8 < bw; ++i) {
        uint8_t byte = static_cast<uint8_t>(text[text.size() - 1 - i]);
        for (uint8_t b = 0; b < 8; ++b) {
            if ((byte >> b) & 1) {
                val.set_bit(static_cast<uint8_t>(i * 8 + b), core::Logic4::One);
            }
        }
    }

    return Token{
        .kind = TokenKind::StringLiteral,
        .text = std::move(text),
        .location = loc,
        .bit_width = bw,
        .is_signed = false,
        .is_sized = true,
        .parsed_value = val
    };
}

expected<Token, LexerError> Lexer::scan_compiler_directive() {
    SourceLocation loc = current_location();
    advance(); // consume '`'
    size_t start = cursor_;

    while (!is_eof() && (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')) {
        advance();
    }

    std::string_view dir = source_.substr(start, cursor_ - start);
    TokenKind kind = TokenKind::Invalid;

    if (dir == "timescale") {
        kind = TokenKind::DirectiveTimescale;
        // Skip timescale values like 1ns/1ps
        while (!is_eof() && peek() != '\n') advance();
    } else if (dir == "define") {
        kind = TokenKind::DirectiveDefine;
    } else if (dir == "ifdef") {
        kind = TokenKind::DirectiveIfdef;
    } else if (dir == "ifndef") {
        kind = TokenKind::DirectiveIfndef;
    } else if (dir == "else") {
        kind = TokenKind::DirectiveElse;
    } else if (dir == "endif") {
        kind = TokenKind::DirectiveEndif;
    } else if (dir == "include") {
        kind = TokenKind::DirectiveInclude;
    } else if (dir == "default_nettype") {
        kind = TokenKind::DirectiveDefaultNettype;
        while (!is_eof() && peek() != '\n') advance();
    } else {
        // Unknown directive - skip rest of line
        while (!is_eof() && peek() != '\n') advance();
        kind = TokenKind::Invalid;
    }

    return Token{
        .kind = kind,
        .text = "`" + std::string(dir),
        .location = loc,
        .bit_width = 0,
        .is_signed = false,
        .is_sized = false,
        .parsed_value = core::LogicVector(1, core::Logic4::Zero)
    };
}

} // namespace logicpp::verilog
