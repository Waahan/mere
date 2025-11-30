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

    std::expected<std::unique_ptr<ast::Expression>, parser::Error> primary(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::LeftBracket}))
        {
            iterator.nextToken();

            std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = parser::parse(iterator);
            if(!expression.has_value())
                return expression;

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                return std::unexpected(parser::Error{parser::ErrorType::UnclosedBracket, iterator.getCurrentToken(), "Expected an ')' closing the expression"});
            iterator.nextToken();

            return std::make_unique<ast::Grouping>(std::move(expression.value()));
        }
        else if(is(iterator.getCurrentToken(), {tokens::TokenType::True, tokens::TokenType::False, tokens::TokenType::Null, tokens::TokenType::Number, tokens::TokenType::String}))
            return std::make_unique<ast::Literal>(iterator.consumeToken().value());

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
} //namespace

std::expected<std::unique_ptr<ast::Expression>, parser::Error> parser::parse(lexer::Tokenizer& iterator)
{
    return equality(iterator);
}
