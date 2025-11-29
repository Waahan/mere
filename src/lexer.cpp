#include "lexer.h"

#include <unordered_map>

namespace {
    bool isAlphaish(char character)
    {
        return character >= 'A' && character <= 'z';
    }

    bool isDigit(char character)
    {
        return (character >= '0' && character <= '9') || character == '.';
    }

    bool isNameCharacter(char character)
    {
        return isAlphaish(character) || isDigit(character);
    }

    tokens::Token parseName(std::istream& stream, tokens::LineType& line, char currentCharacter)
    {
        const static std::unordered_map<std::string, tokens::TokenType> keywords{{"class", tokens::TokenType::Class},
            {"this", tokens::TokenType::This}, {"func", tokens::TokenType::Func},
            {"return", tokens::TokenType::Return}, {"true", tokens::TokenType::True},
            {"false", tokens::TokenType::False}, {"and", tokens::TokenType::And},
            {"or", tokens::TokenType::Or}, {"if", tokens::TokenType::If},
            {"else", tokens::TokenType::Else}, {"for", tokens::TokenType::For},
            {"while", tokens::TokenType::While}, {"let", tokens::TokenType::Let},
            {"null", tokens::TokenType::Null}, {"print", tokens::TokenType::Print}
        };

        std::string nameString;
        nameString += currentCharacter;

        while(isNameCharacter(stream.peek())) nameString += stream.get();

        if(keywords.contains(nameString))
            return tokens::Token{keywords.at(nameString), line};
        else
            return tokens::Token{tokens::TokenType::Identifier, line, std::move(nameString)};
    }

    std::expected<tokens::Token, lexer::Error> parseNumber(std::istream& stream, tokens::LineType& line, char currentCharacter)
    {
        std::string numberString;
        numberString += currentCharacter;

        while(isDigit(stream.peek())) numberString += stream.get();

        try
        {
            return tokens::Token{tokens::TokenType::Number, line, static_cast<tokens::NumberType>(std::stold(numberString))};
        }
        catch(const std::invalid_argument& e)
        {
            return std::unexpected(lexer::Error{line, lexer::ErrorType::MalformedNumber, std::format("Number: {} couldn't be converted to string", numberString)});
        }
        catch(const std::out_of_range& e)
        {
            return std::unexpected(lexer::Error{line, lexer::ErrorType::NumberOverflow, std::format("Number: {} was out of the range values", numberString)});
        }
    }

    std::expected<tokens::Token, lexer::Error> parseString(std::istream& stream, tokens::LineType& line)
    {
        std::string value;
        while(stream.peek() != '"' && !stream.eof())
        {
            if(stream.peek() == '\n') line++;
            value += stream.get();
        }

        if(stream.eof())
            return std::unexpected(lexer::Error{line, lexer::ErrorType::UnterminatedString, "String missing closing \" character"});

        stream.ignore(); // Get rid of "

        return tokens::Token{tokens::TokenType::String, line, std::move(value)};
    }

    bool advanceIf(std::istream& stream, char nextCharacter)
    {
        if(stream.peek() == nextCharacter)
        {
            stream.ignore();
            return true;
        }

        return false;
    }
} //namespace

void lexer::Tokenizer::nextToken()
{
    char currentCharacter;
    while(stream.get(currentCharacter))
    {
        switch(currentCharacter)
        {
            case '(': currentToken = tokens::Token{tokens::TokenType::LeftBracket, line}; return;
            case ')': currentToken = tokens::Token{tokens::TokenType::RightBracket, line}; return;
            case '{': currentToken = tokens::Token{tokens::TokenType::LeftBrace, line}; return;
            case '}': currentToken = tokens::Token{tokens::TokenType::RightBrace, line}; return;
            case ',': currentToken = tokens::Token{tokens::TokenType::Comma, line}; return;
            case '.': currentToken = tokens::Token{tokens::TokenType::Dot, line}; return;
            case '+': currentToken = tokens::Token{tokens::TokenType::Plus, line}; return;
            case '-': currentToken = tokens::Token{tokens::TokenType::Minus, line}; return;
            case '*': currentToken = tokens::Token{tokens::TokenType::Star, line}; return;
            case ';': currentToken = tokens::Token{tokens::TokenType::Semicolon, line}; return;

            case '!': currentToken = tokens::Token{advanceIf(stream, '=') ? tokens::TokenType::BangEqual : tokens::TokenType::Bang, line}; return;
            case '=': currentToken = tokens::Token{advanceIf(stream, '=') ? tokens::TokenType::EqualEqual : tokens::TokenType::Equal, line}; return;
            case '>': currentToken = tokens::Token{advanceIf(stream, '=') ? tokens::TokenType::GreaterEqual : tokens::TokenType::Greater, line}; return;
            case '<': currentToken = tokens::Token{advanceIf(stream, '=') ? tokens::TokenType::LessEqual : tokens::TokenType::Less, line}; return;

            case '/':
                if(stream.peek() == '/')
                {
                    while(stream.peek() != '\n' && !stream.eof()) stream.ignore();
                    break;
                }
                else
                {
                    currentToken = tokens::Token{tokens::TokenType::Slash, line};
                    return;
                }

            case '"':
                currentToken = parseString(stream, line);
                return;

            case ' ':
                [[fallthrough]];
            case '\t':
                [[fallthrough]];
            case '\r':
                break;

            case '\n': line++; break;

            default:
                if(isDigit(currentCharacter))
                {
                    currentToken = parseNumber(stream, line, currentCharacter);
                    return;
                }
                else if(isAlphaish(currentCharacter))
                {
                    currentToken = parseName(stream, line, currentCharacter);
                    return;
                }
                else
                {
                    currentToken = std::unexpected(lexer::Error{line, lexer::ErrorType::UnrecognisedCharacter, std::format("Unrecognised character: {}", currentCharacter)});
                    return;
                }
        }
    }

    if(stream.eof())
    {
        currentToken = tokens::Token{tokens::TokenType::EndOfFile, line};
        return;
    }
}
