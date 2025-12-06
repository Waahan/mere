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

                        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}) && iterator.getCurrentToken().has_value())
                            throw parser::Error{iterator.getCurrentToken().value(), "expected an ')' closing the expression"};
                        else if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                            throw iterator.getCurrentToken().error();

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
                    return std::make_unique<ast::Variable>(iterator.consumeToken().value());

                default:
                    break;
            }

            throw parser::Error{iterator.consumeToken().value(), "unexpected token"};
        }

        throw iterator.consumeToken().error();
    }

    std::unique_ptr<ast::Expression> unary(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Bang, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = unary(iterator);

            return std::make_unique<ast::Unary>(std::move(operation), std::move(rightExpression));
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

            expression = std::make_unique<ast::Binary>(std::move(expression), std::move(operation), std::move(rightExpression));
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

            expression = std::make_unique<ast::Binary>(std::move(expression), std::move(operation), std::move(rightExpression));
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

            expression = std::make_unique<ast::Binary>(std::move(expression), std::move(operation), std::move(rightExpression));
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

            expression = std::make_unique<ast::Binary>(std::move(expression), std::move(operation), std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> logicalAnd(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = equality(iterator);

        while(is(iterator.getCurrentToken(), {tokens::TokenType::And}))
        {
            tokens::Token operation = iterator.consumeToken().value();

            std::unique_ptr<ast::Expression> rightExpression = equality(iterator);

            expression = std::make_unique<ast::Logical>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> logicalOr(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = logicalAnd(iterator);

        while(is(iterator.getCurrentToken(), {tokens::TokenType::Or}))
        {
            tokens::Token operation = iterator.consumeToken().value();

            std::unique_ptr<ast::Expression> rightExpression = logicalAnd(iterator);

            expression = std::make_unique<ast::Logical>(std::move(expression), operation, std::move(rightExpression));
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> assignment(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = logicalOr(iterator);

        if(is(iterator.getCurrentToken(), {tokens::TokenType::Equal}))
        {
            tokens::Token equalToken = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> value = assignment(iterator);

            if(ast::Variable* variableExpression = dynamic_cast<ast::Variable*>(expression.get()))
                return std::make_unique<ast::Assignment>(variableExpression->name, std::move(value));

            throw parser::Error{equalToken, "invalid assignment target"};
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> express(lexer::Tokenizer& iterator)
    {
        return assignment(iterator);
    }

    void expectSemicolon(lexer::Tokenizer& iterator)
    {
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}) && iterator.getCurrentToken().has_value())
            throw parser::Error{iterator.consumeToken().value(), "expected semicolon"};
        else if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            throw iterator.getCurrentToken().error();

        iterator.nextToken();
    }

    std::unique_ptr<ast::Statement> declaration(lexer::Tokenizer& iterator);

    std::unique_ptr<ast::Statement> statement(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Print}))
        {
            iterator.nextToken();
            std::unique_ptr<ast::Expression> expression = express(iterator);
            expectSemicolon(iterator);

            return std::make_unique<ast::PrintStatement>(std::move(expression));
        }
        else if(is(iterator.getCurrentToken(), {tokens::TokenType::LeftBrace}))
        {
            iterator.nextToken();

            std::vector<std::unique_ptr<ast::Statement>> statements{};

            while(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBrace, tokens::TokenType::EndOfFile}))
                statements.push_back(declaration(iterator));

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBrace}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected closing '}' for block"};
            iterator.nextToken();

            return std::make_unique<ast::BlockStatement>(std::move(statements));
        }
        else if(is(iterator.getCurrentToken(), {tokens::TokenType::If}))
        {
            iterator.nextToken();

            std::vector<std::pair<std::unique_ptr<ast::Expression>, std::unique_ptr<ast::Statement>>> ifStatements{};

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::LeftBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected '(' after if"};
            iterator.nextToken();

            std::unique_ptr<ast::Expression> firstCondition = express(iterator);

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected closing ')' for if condition"};
            iterator.nextToken();

            std::unique_ptr<ast::Statement> thenBranch = statement(iterator);

            ifStatements.emplace_back(std::move(firstCondition), std::move(thenBranch));

            std::unique_ptr<ast::Statement> elseBranch{nullptr};
            while(is(iterator.getCurrentToken(), {tokens::TokenType::Else}))
            {
                iterator.nextToken();

                if(is(iterator.getCurrentToken(), {tokens::TokenType::If}))
                {
                    iterator.nextToken();

                    if(!is(iterator.getCurrentToken(), {tokens::TokenType::LeftBracket}))
                        throw parser::Error{iterator.getCurrentToken().value(), "expected '(' after if"};
                    iterator.nextToken();

                    std::unique_ptr<ast::Expression> condition = express(iterator);

                    if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                        throw parser::Error{iterator.getCurrentToken().value(), "expected closing ')' for if condition"};
                    iterator.nextToken();

                    ifStatements.emplace_back(std::move(condition), statement(iterator));
                }
                else
                {
                    elseBranch = statement(iterator);
                    break;
                }
            }

            return std::make_unique<ast::IfStatement>(std::move(ifStatements), std::move(elseBranch));
        }
        else if(is(iterator.getCurrentToken(), {tokens::TokenType::While}))
        {
            iterator.nextToken();

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::LeftBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected '(' after while"};
            iterator.nextToken();

            std::unique_ptr<ast::Expression> condition = express(iterator);

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected closing ')' for while condition"};
            iterator.nextToken();

            return std::make_unique<ast::WhileStatement>(std::move(condition), statement(iterator));
        }
        else if(is(iterator.getCurrentToken(), {tokens::TokenType::For}))
        {
            iterator.nextToken();

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::LeftBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected '(' after for"};
            iterator.nextToken();

            std::unique_ptr<ast::Statement> initialisation{nullptr};
            if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
                initialisation = declaration(iterator);
            else
                iterator.nextToken();

            std::unique_ptr<ast::Expression> condition{nullptr};
            if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
                condition = express(iterator);

            expectSemicolon(iterator);

            std::unique_ptr<ast::Expression> increment{nullptr};
            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                increment = express(iterator);

            if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
                throw parser::Error{iterator.getCurrentToken().value(), "expected ending ')' for for loop"};
            iterator.nextToken();

            std::unique_ptr<ast::Statement> body = statement(iterator);

            if(increment)
            {
                std::vector<std::unique_ptr<ast::Statement>> newBody{};
                newBody.push_back(std::move(body));
                newBody.push_back(std::make_unique<ast::ExpressionStatement>(std::move(increment)));
                body = std::make_unique<ast::BlockStatement>(std::move(newBody));
            }

            if(!condition)
                condition = std::make_unique<ast::Literal>(true);

            body = std::make_unique<ast::WhileStatement>(std::move(condition), std::move(body));

            if(initialisation)
            {
                std::vector<std::unique_ptr<ast::Statement>> newBody{};
                newBody.push_back(std::move(initialisation));
                newBody.push_back(std::move(body));
                body = std::make_unique<ast::BlockStatement>(std::move(newBody));
            }

            return body;
        }

        std::unique_ptr<ast::Expression> expression = express(iterator);
        expectSemicolon(iterator);

        return std::make_unique<ast::ExpressionStatement>(std::move(expression));
    }

    std::unique_ptr<ast::Statement> declaration(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Let}))
        {
            iterator.nextToken();

            tokens::Token name = iterator.consumeToken().value();
            if(name.type != tokens::TokenType::Identifier)
                throw parser::Error{name, "expected indentifier after let"};

            std::unique_ptr<ast::Expression> expression{nullptr};
            if(is(iterator.getCurrentToken(), {tokens::TokenType::Equal}))
            {
                iterator.nextToken();
                expression = express(iterator);
            }
            expectSemicolon(iterator);

            return std::make_unique<ast::VariableStatement>(std::move(name), std::move(expression));
        }

        return statement(iterator);
    }

    void synchronize(lexer::Tokenizer& iterator)
    {
        while(!is(iterator.getCurrentToken(), {tokens::TokenType::Class, tokens::TokenType::Func, tokens::TokenType::Return, tokens::TokenType::If, tokens::TokenType::Else, tokens::TokenType::For, tokens::TokenType::While, tokens::TokenType::Let, tokens::TokenType::EndOfFile}))
            iterator.nextToken();
    }
} //namespace

std::vector<std::unique_ptr<ast::Statement>> parser::parse(lexer::Tokenizer& iterator, parser::ErrorHandler& errorHandler)
{
    std::vector<std::unique_ptr<ast::Statement>> statements{};
    bool hadError = false;

    while(!is(iterator.getCurrentToken(), {tokens::TokenType::EndOfFile}))
    {
        try
        {
            statements.push_back(declaration(iterator));
        }
        catch(parser::Error& e)
        {
            errorHandler.report(e);
            synchronize(iterator);
            hadError = true;
        }
        catch(lexer::Error& e)
        {
            errorHandler.report(e);
            synchronize(iterator);
            hadError = true;
        }
    }

    if(hadError)
        statements.clear();

    return statements;
}
