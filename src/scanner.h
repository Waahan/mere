#pragma once

#include <string>
#include <print>
#include <expected>

#include <stdint.h>

enum class TokenType : uint8_t
{
    LeftBracket, RightBracket,
    LeftBrace, RightBrace,
    Comma, Dot, Minus, Plus,
    Semicolon, Slash, Star,
    Colon, QuestionMark,

    Bang, BangEqual,
    Equal, EqualEqual,
    PlusEqual, MinusEqual,
    SlashEqual, StarEqual,
    Greater, GreaterEqual,
    Less, LessEqual,

    Identifier, String, Number,

    And, Class, Else, False,
    For, Fun, If, Null, Or,
    Print, Return, Super, This,
    True, Let, While, Break,
    Continue, Switch, Case,
    Default,

    EndOfFile,
    Max // For working with arrays has to be last element
};

constexpr inline std::string tokenTypeToString(TokenType type)
{
    switch(type)
    {
        case TokenType::LeftBracket: return "LeftBracket";
        case TokenType::RightBracket: return "RightBracket";
        case TokenType::LeftBrace: return "LeftBrace";
        case TokenType::RightBrace: return "RightBrace";
        case TokenType::Comma: return "Comma";
        case TokenType::Dot: return "Dot";
        case TokenType::Minus: return "Minus";
        case TokenType::Plus: return "Plus";
        case TokenType::Semicolon: return "Semicolon";
        case TokenType::Slash: return "Slash";
        case TokenType::Star: return "Star";
        case TokenType::Colon: return "Colon";
        case TokenType::QuestionMark: return "QuestionMark";
        case TokenType::Bang: return "Bang";
        case TokenType::BangEqual: return "BangEqual";
        case TokenType::Equal: return "Equal";
        case TokenType::EqualEqual: return "EqualEqual";
        case TokenType::PlusEqual: return "PlusEqual";
        case TokenType::MinusEqual: return "MinusEqual";
        case TokenType::SlashEqual: return "SlashEqual";
        case TokenType::StarEqual: return "StarEqual";
        case TokenType::Greater: return "Greater";
        case TokenType::GreaterEqual: return "GreaterEqual";
        case TokenType::Less: return "Less";
        case TokenType::LessEqual: return "LessEqual";
        case TokenType::Identifier: return "Identifier";
        case TokenType::String: return "String";
        case TokenType::Number: return "Number";
        case TokenType::And: return "And";
        case TokenType::Class: return "Class";
        case TokenType::Else: return "Else";
        case TokenType::False: return "False";
        case TokenType::For: return "For";
        case TokenType::Fun: return "Fun";
        case TokenType::If: return "If";
        case TokenType::Null: return "Null";
        case TokenType::Or: return "Or";
        case TokenType::Print: return "Print";
        case TokenType::Return: return "Return";
        case TokenType::Super: return "Super";
        case TokenType::This: return "This";
        case TokenType::True: return "True";
        case TokenType::Let: return "Let";
        case TokenType::While: return "While";
        case TokenType::Break: return "Break";
        case TokenType::Continue: return "Continue";
        case TokenType::Switch: return "Switch";
        case TokenType::Case: return "Case";
        case TokenType::Default: return "Default";
        case TokenType::EndOfFile: return "EndOfFile";
        case TokenType::Max: return "Max";
    }

    return std::format("TokenType of '{}' not found", static_cast<int>(type));
}

struct Token
{
    TokenType type;
    uint32_t line;
    std::string_view string; // Token shouldn't outlive Scanner
};

struct ScannerError
{
    std::string message;
    uint32_t line;
};

class Scanner
{
    public:
    Scanner(std::string&& setSource) : source{std::move(setSource)}, start{source.begin()}, current{source.begin()} {}

    Scanner(const Scanner& copyFrom) = delete;
    Scanner& operator=(const Scanner& copyFrom) = delete;

    Scanner(Scanner&& moveFrom) : source{std::move(moveFrom.source)}, start{source.begin()}, current{source.begin()} {}
    Scanner& operator=(Scanner&& moveFrom) { source = std::move(moveFrom.source); reset(); return *this; }

    ~Scanner() = default;

    std::expected<Token, ScannerError> nextToken();

    void reset() { start = source.begin(); current = source.begin(); }

    private:
    bool isEnd() { return current == source.end(); }

    char advance() { return *current++; }
    char peek() { return *current; }
    char peekNext() { if(isEnd()) return '\0'; return current[1]; }
    bool match(char expectedCharacter);

    void skipWhitespace();
    std::expected<Token, ScannerError> string();
    Token number();
    TokenType identifierType();
    Token identifier();

    Token makeToken(TokenType type) { return Token{type, line, std::string_view{start, current}}; }

    std::string source;
    std::string::const_iterator start;
    std::string::const_iterator current;
    uint32_t line = 1;
};

void outputTokens(Scanner& scanner);
