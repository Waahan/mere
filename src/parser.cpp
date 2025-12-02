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

    std::unique_ptr<ast::Expression> express(lexer::Tokenizer& iterator);

    std::unique_ptr<ast::Expression> primary(lexer::Tokenizer& iterator)
    {
        if(iterator.getCurrentToken().has_value())
        {
            switch(iterator.getCurrentToken().value().type)
            {
                case tokens::TokenType::LeftBracket:
                    {
                        iterator.nextToken();

                        std::unique_ptr<ast::Expression> expression = express(iterator);

                        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                            throw parser::Error{parser::ErrorType::UnclosedBracket, iterator.getCurrentToken(), "Expected an ')' closing the expression"};
                        iterator.nextToken();

                        return std::make_unique<ast::Grouping>(std::move(expression));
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

                case tokens::TokenType::Identifier:
                    return std::make_unique<ast::VariableExpression>(iterator.consumeToken().value());

                default:
                    break;
            }
        }

        throw parser::Error{parser::ErrorType::BadToken, iterator.consumeToken(), "Token was unable to be parsed"};
    }

    std::unique_ptr<ast::Expression> unary(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Bang, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = unary(iterator);

            return std::make_unique<ast::Unary>(operation, std::move(rightExpression));
        }

        return primary(iterator);
    }

    std::unique_ptr<ast::Expression> factor(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = unary(iterator);

        while(is(iterator.getCurrentToken(), {tokens::TokenType::Star, tokens::TokenType::Slash}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = unary(iterator);

            expression = std::make_unique<ast::Binary>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> term(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = factor(iterator);
        
        while(is(iterator.getCurrentToken(), {tokens::TokenType::Plus, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = factor(iterator);

            expression = std::make_unique<ast::Binary>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> comparison(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = term(iterator);

        while(is(iterator.getCurrentToken(), {tokens::TokenType::Greater, tokens::TokenType::Less, tokens::TokenType::GreaterEqual, tokens::TokenType::LessEqual}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = term(iterator);

            expression = std::make_unique<ast::Binary>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> equality(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = comparison(iterator);

        while(is(iterator.getCurrentToken(), {tokens::TokenType::BangEqual, tokens::TokenType::EqualEqual}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = comparison(iterator);

            expression = std::make_unique<ast::Binary>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> assignment(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = equality(iterator);

        if(is(iterator.getCurrentToken(), {tokens::TokenType::Equal}))
        {
            tokens::Token equalToken = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> value = assignment(iterator);

            if(ast::VariableExpression* variableExpression = dynamic_cast<ast::VariableExpression*>(expression.get()))
                return std::make_unique<ast::Assignment>(variableExpression->name, std::move(value));

            throw parser::Error{parser::ErrorType::InvalidAssignment, equalToken, "Invalid assignment target"};
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> express(lexer::Tokenizer& iterator)
    {
        return assignment(iterator);
    }

    std::unique_ptr<ast::Statement> statement(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Print}))
        {
            iterator.nextToken();
            std::unique_ptr<ast::Expression> expression = express(iterator);

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
                throw parser::Error{parser::ErrorType::MissingSemicolon, iterator.consumeToken(), "Expected semicolon"};
            iterator.nextToken();

            return std::make_unique<ast::PrintStatement>(std::move(expression));
        }

        std::unique_ptr<ast::Expression> expression = express(iterator);

        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            throw parser::Error{parser::ErrorType::MissingSemicolon, iterator.consumeToken(), "Expected semicolon"};
        iterator.nextToken();

        return std::make_unique<ast::ExpressionStatement>(std::move(expression));
    }

    std::unique_ptr<ast::Statement> declaration(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Let}))
        {
            iterator.nextToken();

            tokens::Token name = iterator.consumeToken().value();
            if(name.type != tokens::TokenType::Identifier)
                throw parser::Error{parser::ErrorType::BadToken, name, "Expected indentifier after let"};

            std::unique_ptr<ast::Expression> expression{nullptr};
            if(is(iterator.getCurrentToken(), {tokens::TokenType::Equal}))
            {
                iterator.nextToken();
                expression = express(iterator);
            }

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
                throw parser::Error{parser::ErrorType::MissingSemicolon, iterator.consumeToken(), "Expected semicolon"};
            iterator.nextToken();

            return std::make_unique<ast::VariableDeclaration>(name, std::move(expression));
        }

        return statement(iterator);
    }
} //namespace

std::expected<std::vector<std::unique_ptr<ast::Statement>>, parser::Error> parser::parse(lexer::Tokenizer& iterator)
{
    std::vector<std::unique_ptr<ast::Statement>> statements{};

    while(!is(iterator.getCurrentToken(), {tokens::TokenType::EndOfFile}))
    {
        try
        {
            statements.push_back(declaration(iterator));
        }
        catch(parser::Error e)
        {
            return std::unexpected(e);
        }
    }

    return statements;
}
