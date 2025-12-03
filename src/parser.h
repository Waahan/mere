#pragma once

#include <vector>
#include <functional>

#include "ast_nodes.h"
#include "lexer.h"

namespace parser
{
    struct Error
    {
        tokens::Token token;
        std::string message;
    };

    class ErrorHandler
    {
        public:
        virtual ~ErrorHandler() = default;

        virtual void report(const parser::Error& error) =0;
        virtual void report(const lexer::Error& error) =0;
    };

    std::vector<std::unique_ptr<ast::Statement>> parse(lexer::Tokenizer& iterator, ErrorHandler& errorHandler);
} //parser
