#include "parser.h"

namespace
{
    bool is(std::expected<tokens::Token, lexer::Error> token, std::initializer_list<tokens::TokenType> types)
    {
        if(!token.has_value())
            return false;

        for(tokens::TokenType type : types)
        {
            if(token.value().type == type)
                return true;
        }

        return false;
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> express(lexer::Tokenizer& iterator);

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> primary(lexer::Tokenizer& iterator)
    {
        if(iterator.getCurrentToken().has_value())
        {
            switch(iterator.getCurrentToken().value().type)
            {
                case tokens::TokenType::LeftBracket:
                    {
                        iterator.nextToken();

                        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = express(iterator);
                        if(!expression.has_value())
                            return expression;

                        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                            return std::unexpected(parser::Error{parser::ErrorType::UnclosedBracket, iterator.getCurrentToken(), "Expected an ')' closing the expression"});
                        iterator.nextToken();

                        return std::make_unique<ast::Grouping>(std::move(expression.value()));
                    }

                case tokens::TokenType::True:
                    iterator.nextToken();
                    return std::make_unique<ast::Literal>(true);

                case tokens::TokenType::False:
                    iterator.nextToken();
                    return std::make_unique<ast::Literal>(false);

                case tokens::TokenType::Null:
                    iterator.nextToken();
                    return std::make_unique<ast::Literal>(std::any{});

                case tokens::TokenType::Number:
                    return std::make_unique<ast::Literal>(std::get<tokens::NumberType>(iterator.consumeToken().value().data));

                case tokens::TokenType::String:
                    return std::make_unique<ast::Literal>(std::get<std::string>(iterator.consumeToken().value().data));

                default:
                    break;
            }
        }

        return std::unexpected(parser::Error{parser::ErrorType::BadToken, iterator.consumeToken(), "Token was unable to be parsed"});
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> unary(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Bang, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> rightExpression = unary(iterator);
            if(!rightExpression.has_value())
                return rightExpression;

            return std::make_unique<ast::Unary>(operation, std::move(rightExpression.value()));
        }

        return primary(iterator);
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> factor(lexer::Tokenizer& iterator)
    {
        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = unary(iterator);
        if(!expression.has_value())
            return expression;

        while(is(iterator.getCurrentToken(), {tokens::TokenType::Star, tokens::TokenType::Slash}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> rightExpression = unary(iterator);
            if(!rightExpression.has_value())
                return rightExpression;

            expression = std::make_unique<ast::Binary>(std::move(expression.value()), operation, std::move(rightExpression.value()));
        }

        return expression;
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> term(lexer::Tokenizer& iterator)
    {
        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = factor(iterator);
        if(!expression.has_value())
            return expression;
        
        while(is(iterator.getCurrentToken(), {tokens::TokenType::Plus, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> rightExpression = factor(iterator);
            if(!rightExpression.has_value())
                return rightExpression;

            expression = std::make_unique<ast::Binary>(std::move(expression.value()), operation, std::move(rightExpression.value()));
        }

        return expression;
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> comparison(lexer::Tokenizer& iterator)
    {
        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = term(iterator);
        if(!expression.has_value())
            return expression;

        while(is(iterator.getCurrentToken(), {tokens::TokenType::Greater, tokens::TokenType::Less, tokens::TokenType::GreaterEqual, tokens::TokenType::LessEqual}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> rightExpression = term(iterator);
            if(!rightExpression.has_value())
                return rightExpression;

            expression = std::make_unique<ast::Binary>(std::move(expression.value()), operation, std::move(rightExpression.value()));
        }

        return expression;
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> equality(lexer::Tokenizer& iterator)
    {
        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = comparison(iterator);
        if(!expression.has_value())
            return expression;

        while(is(iterator.getCurrentToken(), {tokens::TokenType::BangEqual, tokens::TokenType::EqualEqual}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> rightExpression = comparison(iterator);
            if(!rightExpression.has_value())
                return rightExpression;

            expression = std::make_unique<ast::Binary>(std::move(expression.value()), operation, std::move(rightExpression.value()));
        }

        return expression;
    }

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> express(lexer::Tokenizer& iterator)
    {
        return equality(iterator);
    }

    std::expected<std::unique_ptr<ast::Statement>, parser::Error> statement(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Print}))
        {
            iterator.nextToken();
            std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = express(iterator);
            if(!expression.has_value())
                return std::unexpected(expression.error());

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
                return std::unexpected(parser::Error{parser::ErrorType::MissingSemicolon, iterator.consumeToken(), "Expected semicolon"});
            iterator.nextToken();

            return std::make_unique<ast::PrintStatement>(std::move(expression.value()));
        }

        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = express(iterator);
        if(!expression.has_value())
            return std::unexpected(expression.error());

        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            return std::unexpected(parser::Error{parser::ErrorType::MissingSemicolon, iterator.consumeToken(), "Expected semicolon"});
        iterator.nextToken();

        return std::make_unique<ast::ExpressionStatement>(std::move(expression.value()));
    }
} //namespace

std::expected<std::vector<std::unique_ptr<ast::Statement>>, parser::Error> parser::parse(lexer::Tokenizer& iterator)
{
    std::vector<std::unique_ptr<ast::Statement>> statements{};

    while(!is(iterator.getCurrentToken(), {tokens::TokenType::EndOfFile}))
    {
        std::expected<std::unique_ptr<ast::Statement>, parser::Error> result = statement(iterator);
        if(result.has_value())
            statements.push_back(std::move(result.value()));
        else
            return std::unexpected(result.error());
    }

    return statements;
}
