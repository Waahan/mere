#include "scanner.h"

namespace
{
    bool isNumerical(char character)
    {
        return character >= '0' && character <= '9';
    }

    bool isIdentifierPart(char character)
    {
        return (character >= 'a' && character <= 'z') ||
               (character >= 'A' && character <= 'Z') ||
                character == '_';
    }

    TokenType checkKeyword(std::string_view word, std::string::size_type start, std::string_view rest, TokenType possibleType)
    {
        if(word.size() - start == rest.size() && word.compare(start, rest.size(), rest) == 0)
            return possibleType;

        return TokenType::Identifier;
    }
}

bool Scanner::match(char expectedCharacter)
{
    if(isEnd())
        return false;

    if(*current != expectedCharacter)
        return false;

    current++;
    return true;
}

void Scanner::skipWhitespace()
{
    while(true)
    {
        char character = peek();
        switch(character)
        {
            case ' ':
            case '\r':
            case '\t':
                advance();
                break;

            case '\n':
                line++;
                advance();
                break;

            case '/':
                if(peekNext() == '/')
                    while(peek() != '\n' && !isEnd()) advance();
                else
                    return;
                break;

            default:
                return;
        }
    }
}

std::expected<Token, ScannerError> Scanner::string()
{
    while(peek() != '"' && !isEnd())
    {
        if(peek() == '\n') line++;
        advance();
    }

    if(isEnd())
        return std::unexpected(ScannerError{"Unterminated string", line});

    advance(); // "
    return makeToken(TokenType::String);
}

Token Scanner::number()
{
    while(isNumerical(peek())) advance();

    if(peek() == '.' && isNumerical(peekNext()))
    {
        advance(); // .
        while(isNumerical(peek())) advance();
    }

    return makeToken(TokenType::Number);
}

TokenType Scanner::identifierType()
{
    std::string_view name{start, current};
    switch(name[0])
    {
        case 'a': return checkKeyword(name, 1, "nd", TokenType::And);
        case 'b': return checkKeyword(name, 1, "reak", TokenType::Break);
        case 'c':
            if(name.size() > 1)
            {
                switch(name[1])
                {
                    case 'a': return checkKeyword(name, 2, "se", TokenType::Case);
                    case 'l': return checkKeyword(name, 2, "ass", TokenType::Class);
                    case 'o': return checkKeyword(name, 2, "ntinue", TokenType::Continue);
                }
            }
            break;
        case 'd': return checkKeyword(name, 1, "efault", TokenType::Default);
        case 'e': return checkKeyword(name, 1, "lse", TokenType::Else);
        case 'f':
            if(name.size() > 1)
            {
                switch(name[1])
                {
                    case 'a': return checkKeyword(name, 2, "lse", TokenType::False);
                    case 'o': return checkKeyword(name, 2, "r", TokenType::For);
                    case 'u': return checkKeyword(name, 2, "n", TokenType::Fun);
                }
            }
            break;
        case 'i': return checkKeyword(name, 1, "f", TokenType::If);
        case 'l': return checkKeyword(name, 1, "et", TokenType::Let);
        case 'n': return checkKeyword(name, 1, "ull", TokenType::Null);
        case 'o': return checkKeyword(name, 1, "r", TokenType::Or);
        case 'p': return checkKeyword(name, 1, "rint", TokenType::Print);
        case 'r': return checkKeyword(name, 1, "eturn", TokenType::Return);
        case 's':
            if(name.size() > 1)
            {
                switch(name[1])
                {
                    case 'u': return checkKeyword(name, 2, "per", TokenType::Super);
                    case 'w': return checkKeyword(name, 2, "itch", TokenType::Switch);
                }
            }
            break;
        case 't':
            if(name.size() > 1)
            {
                switch(name[1])
                {
                    case 'h': return checkKeyword(name, 2, "is", TokenType::This);
                    case 'r': return checkKeyword(name, 2, "ue", TokenType::True);
                }
            }
            break;
        case 'w': return checkKeyword(name, 1, "hile", TokenType::While);
    }

    return TokenType::Identifier;
}

Token Scanner::identifier()
{
    while(isIdentifierPart(peek()) || isNumerical(peek())) advance();
    return makeToken(identifierType());
}

std::expected<Token, ScannerError> Scanner::nextToken()
{
    skipWhitespace();

    start = current;

    if(isEnd())
        return makeToken(TokenType::EndOfFile);

    char character = advance();

    if(isIdentifierPart(character))
        return identifier();

    if(isNumerical(character))
        return number();

    switch(character)
    {
        case '(': return makeToken(TokenType::LeftBracket);
        case ')': return makeToken(TokenType::RightBracket);
        case '{': return makeToken(TokenType::LeftBrace);
        case '}': return makeToken(TokenType::RightBrace);
        case ';': return makeToken(TokenType::Semicolon);
        case ':': return makeToken(TokenType::Colon);
        case '?': return makeToken(TokenType::QuestionMark);
        case ',': return makeToken(TokenType::Comma);
        case '.':
            if(isNumerical(peek()))
            {
                advance();
                while(isNumerical(peek())) advance();
                return makeToken(TokenType::Number);
            }
            else
                return makeToken(TokenType::Dot);
        case '-': return makeToken(match('=') ? TokenType::MinusEqual : TokenType::Minus);
        case '+': return makeToken(match('=') ? TokenType::PlusEqual : TokenType::Plus);
        case '/': return makeToken(match('=') ? TokenType::SlashEqual : TokenType::Slash);
        case '*': return makeToken(match('=') ? TokenType::StarEqual : TokenType::Star);
        case '!': return makeToken(match('=') ? TokenType::BangEqual : TokenType::Bang);
        case '=': return makeToken(match('=') ? TokenType::EqualEqual : TokenType::Equal);
        case '<': return makeToken(match('=') ? TokenType::LessEqual : TokenType::Less);
        case '>': return makeToken(match('=') ? TokenType::GreaterEqual : TokenType::Greater);
        case '"': return string();
    }

    return std::unexpected(ScannerError{std::format("Unrecognized character '{}'", character), line});
}

void outputTokens(Scanner& scanner)
{
    uint32_t line = -1;
    while(true)
    {
        std::expected<Token, ScannerError> token = scanner.nextToken();

        if(!token)
        {
            std::println("Error: {} on line: {}", token.error().message, token.error().line);
            continue;
        }

        if(token->line != line)
        {
            std::print("{:4} ", token->line);
            line = token->line;
        }
        else
            std::print("   | ");

        std::println("{:2} {:<12} '{}'", static_cast<int>(token->type), tokenTypeToString(token->type), token->string);

        if(token->type == TokenType::EndOfFile)
            break;
    }

    scanner.reset();
}
