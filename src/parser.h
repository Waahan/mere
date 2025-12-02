#pragma once

#include <vector>

#include "ast_nodes.h"
#include "lexer.h"

namespace parser
{
    enum class ErrorType : unsigned char
    {
        BadToken,
        UnclosedBracket,
        MissingSemicolon,
        InvalidAssignment
    };

    struct Error
    {
        ErrorType type;
        std::expected<tokens::Token, lexer::Error> token;
        std::string message;
    };

    std::expected<std::vector<std::unique_ptr<ast::Statement>>, Error> parse(lexer::Tokenizer& iterator);
} //parser
