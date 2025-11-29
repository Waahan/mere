#pragma once

#include <istream>
#include <expected>

#include "tokens.h"

namespace lexer
{
    enum class ErrorType : unsigned char
    {
        UnrecognisedCharacter,
        UnterminatedString,
        MalformedNumber,
        NumberOverflow
    };

    struct Error
    {
        tokens::LineType line;
        ErrorType type;
        std::string message;
    };

    class Tokenizer
    {
        public:
        Tokenizer(std::istream& setStream) : stream{setStream} { nextToken(); }

        std::expected<tokens::Token, Error> getCurrentToken() const { return currentToken; }
        void nextToken();
        std::expected<tokens::Token, Error> consumeToken() { std::expected<tokens::Token, Error> old = currentToken; nextToken(); return old; }

        private:
        std::istream& stream;
        tokens::LineType line = 1;
        std::expected<tokens::Token, Error> currentToken;
    };
} //lexer
