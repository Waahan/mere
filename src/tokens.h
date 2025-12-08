#pragma once

#include <variant>
#include <string>
#include <format>

namespace tokens
{
    enum class TokenType : unsigned char
    {
        // Single character tokens.
        LeftBracket,
        RightBracket,
        LeftBrace,
        RightBrace,
        Comma,
        Dot,
        Plus,
        Minus,
        Star,
        Semicolon,
        Slash,

        // One or two character tokens.
        Bang,
        Equal,
        Greater,
        Less,
        BangEqual,
        EqualEqual,
        GreaterEqual,
        LessEqual,

        // Literals.
        Identifier,
        String,
        Number,

        // Keywords.
        Class,
        This,
        Func,
        Return,

        True,
        False,
        And,
        Or,
        If,
        Else,
        For,
        While,
        Break,
        Continue,

        Let,
        Null,

        Print,

        EndOfFile
    };

    using LineType = unsigned int;
    using NumberType = double;
    using DataType = std::variant<std::monostate, NumberType, std::string>;

    struct Token
    {
        TokenType type;
        LineType line;
        DataType data{};
    };

    constexpr inline std::string toString(tokens::TokenType token)
    {
        using enum TokenType;

        switch(token)
        {
            case LeftBracket:
                return "LeftBracket";
            case RightBracket:
                return "RightBracket";
            case LeftBrace:
                return "LeftBrace";
            case RightBrace:
                return "RightBrace";
            case Comma:
                return "Comma";
            case Dot:
                return "Dot";
            case Plus:
                return "Plus";
            case Minus:
                return "Minus";
            case Star:
                return "Star";
            case Semicolon:
                return "Semicolon";
            case Slash:
                return "Slash";
            case Bang:
                return "Bang";
            case Equal:
                return "Equal";
            case Greater:
                return "Greater";
            case Less:
                return "Less";
            case BangEqual:
                return "BangEqual";
            case EqualEqual:
                return "EqualEqual";
            case GreaterEqual:
                return "GreaterEqual";
            case LessEqual:
                return "LessEqual";
            case Identifier:
                return "Identifier";
            case String:
                return "String";
            case Number:
                return "Number";
            case Class:
                return "Class";
            case This:
                return "This";
            case Func:
                return "Func";
            case Return:
                return "Return";
            case True:
                return "True";
            case False:
                return "False";
            case And:
                return "And";
            case Or:
                return "Or";
            case If:
                return "If";
            case Else:
                return "Else";
            case For:
                return "For";
            case While:
                return "While";
            case Break:
                return "Break";
            case Continue:
                return "Continue";
            case Let:
                return "Let";
            case Null:
                return "Null";
            case Print:
                return "Print";
            case EndOfFile:
                return "EndOfFile";
        }

        return "Unrecognised token";
    }
} //tokens

template <>
struct std::formatter<tokens::Token> : std::formatter<std::string> {
    auto format(tokens::Token token, format_context& context) const {
        std::string data;

        if(token.type == tokens::TokenType::Identifier || token.type == tokens::TokenType::String)
            data = std::get<std::string>(token.data);
        else if(token.type == tokens::TokenType::Number)
            data = std::to_string(std::get<tokens::NumberType>(token.data));

        return formatter<string>::format(std::format("Token(type: {}, line: {}, data: {})", tokens::toString(token.type), token.line, data), context);
    }
};

template<>
struct std::formatter<tokens::TokenType> : std::formatter<std::string> {
    auto format(tokens::TokenType type, format_context& context) const {
        return formatter<string>::format(tokens::toString(type), context);
    }
};
