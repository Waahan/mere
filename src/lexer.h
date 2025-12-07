#pragma once

#include <istream>
#include <expected>

#include "tokens.h"

namespace lexer
{
    struct Error
    {
        tokens::LineType line;
        std::string message;
    };

    class Tokenizer
    {
        public:
        Tokenizer(std::istream& setStream) : stream{setStream} { nextToken(); }

        std::expected<tokens::Token, Error> getCurrentToken() const { return currentToken; }
        tokens::Token tryGetCurrentToken() const { if(currentToken.has_value()) return currentToken.value(); else throw currentToken.error(); }
        void nextToken();
        std::expected<tokens::Token, Error> consumeToken() { std::expected<tokens::Token, Error> old = currentToken; nextToken(); return old; }
        tokens::Token tryConsumeToken() { std::expected<tokens::Token, Error> old = consumeToken(); if(old.has_value()) return old.value(); else throw old.error(); }

        private:
        std::istream& stream;
        tokens::LineType line = 1;
        std::expected<tokens::Token, Error> currentToken;
    };
} //lexer
