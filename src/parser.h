#pragma once

#include "ast_nodes.h"
#include "lexer.h"

namespace parser
{
    enum class ErrorType : unsigned char
    {
        BadToken,
        UnclosedBracket
    };

    struct Error
    {
        ErrorType type;
        std::expected<tokens::Token, lexer::Error> token;
        std::string message;
    };

    std::expected<std::unique_ptr<ast::Expression>, Error> parse(lexer::Tokenizer& iterator);
} //parser
