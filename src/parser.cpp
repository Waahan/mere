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

    bool consumeIf(lexer::Tokenizer& iterator, std::initializer_list<tokens::TokenType> types)
    {
        if(is(iterator.getCurrentToken(), types))
        {
            iterator.nextToken();
            return true;
        }

        return false;
    }

    void expectTokenType(lexer::Tokenizer& iterator, tokens::TokenType type, std::string errorMessage)
    {
        if(!consumeIf(iterator, {type}))
            throw parser::Error{iterator.tryGetCurrentToken(), errorMessage};
    }

    std::unique_ptr<ast::Expression> express(lexer::Tokenizer& iterator);

    std::unique_ptr<ast::Expression> primary(lexer::Tokenizer& iterator)
    {
        switch(iterator.tryGetCurrentToken().type)
        {
            case tokens::TokenType::LeftBracket:
                {
                    iterator.nextToken();

                    std::unique_ptr<ast::Expression> expression = express(iterator);

                    expectTokenType(iterator, tokens::TokenType::RightBracket, "expected an ')' closing the expression");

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

    std::unique_ptr<ast::Expression> finishCall(lexer::Tokenizer& iterator, std::unique_ptr<ast::Expression>&& callee)
    {
        std::vector<std::unique_ptr<ast::Expression>> arguments{};

        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
        {
            do {
                arguments.push_back(express(iterator));
            } while(consumeIf(iterator, {tokens::TokenType::Comma}));
        }

        if(iterator.tryGetCurrentToken().type != tokens::TokenType::RightBracket)
            throw parser::Error{iterator.consumeToken().value(), "expected ')' after arguments"};

        return std::make_unique<ast::Call>(std::move(callee), iterator.consumeToken().value(), std::move(arguments));
    }

    std::unique_ptr<ast::Expression> call(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = primary(iterator);

        while(true)
        {
            if(consumeIf(iterator, {tokens::TokenType::LeftBracket}))
                expression = finishCall(iterator, std::move(expression));
            else if(consumeIf(iterator, {tokens::TokenType::Dot}))
            {
                if(iterator.tryGetCurrentToken().type != tokens::TokenType::Identifier)
                    throw parser::Error{iterator.consumeToken().value(), "expected property name after '.'"};

                expression = std::make_unique<ast::Get>(std::move(expression), iterator.consumeToken().value());
            }
            else
                break;
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> unary(lexer::Tokenizer& iterator)
    {
        if(is(iterator.getCurrentToken(), {tokens::TokenType::Bang, tokens::TokenType::Minus}))
        {
            tokens::Token operation = iterator.consumeToken().value();
            std::unique_ptr<ast::Expression> rightExpression = unary(iterator);

            return std::make_unique<ast::Unary>(std::move(operation), std::move(rightExpression));
        }

        return call(iterator);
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

            expression = std::make_unique<ast::Logical>(std::move(expression), std::move(operation), std::move(rightExpression));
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

            expression = std::make_unique<ast::Logical>(std::move(expression), std::move(operation), std::move(rightExpression));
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
            else if(ast::Get* setExpression = dynamic_cast<ast::Get*>(expression.get()))
                return std::make_unique<ast::Set>(std::move(setExpression->object), std::move(setExpression->name), std::move(value));

            throw parser::Error{equalToken, "invalid assignment target"};
        }

        return expression;
    }

    std::unique_ptr<ast::Expression> express(lexer::Tokenizer& iterator)
    {
        return assignment(iterator);
    }

    std::unique_ptr<ast::Statement> declaration(lexer::Tokenizer& iterator, unsigned int loopDepth);

    std::unique_ptr<ast::Statement> printStatement(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = express(iterator);
        expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");

        return std::make_unique<ast::PrintStatement>(std::move(expression));
    }

    std::unique_ptr<ast::Statement> expressionStatement(lexer::Tokenizer& iterator)
    {
        std::unique_ptr<ast::Expression> expression = express(iterator);
        expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");

        return std::make_unique<ast::ExpressionStatement>(std::move(expression));
    }

    std::vector<std::unique_ptr<ast::Statement>>  blockStatement(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        std::vector<std::unique_ptr<ast::Statement>> statements{};

        while(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBrace, tokens::TokenType::EndOfFile}))
            statements.push_back(declaration(iterator, loopDepth));
        expectTokenType(iterator, tokens::TokenType::RightBrace, "expected closing '}' for block");

        return statements;
    }

    std::unique_ptr<ast::Statement> statement(lexer::Tokenizer& iterator, unsigned int loopDepth);

    std::pair<std::unique_ptr<ast::Expression>, std::unique_ptr<ast::Statement>> parseIf(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        expectTokenType(iterator, tokens::TokenType::LeftBracket, "expected '(' after if");
        std::unique_ptr<ast::Expression> condition = express(iterator);
        expectTokenType(iterator, tokens::TokenType::RightBracket, "expected closing ')' for if condition");

        return std::make_pair<std::unique_ptr<ast::Expression>, std::unique_ptr<ast::Statement>>(std::move(condition), statement(iterator, loopDepth));
    }

    std::unique_ptr<ast::Statement> ifStatement(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        std::vector<std::pair<std::unique_ptr<ast::Expression>, std::unique_ptr<ast::Statement>>> ifStatements{};

        ifStatements.emplace_back(parseIf(iterator, loopDepth));

        std::unique_ptr<ast::Statement> elseBranch{nullptr};
        while(consumeIf(iterator, {tokens::TokenType::Else}))
        {
            if(consumeIf(iterator, {tokens::TokenType::If}))
                ifStatements.emplace_back(parseIf(iterator, loopDepth));
            else
            {
                elseBranch = statement(iterator, loopDepth);
                break;
            }
        }

        return std::make_unique<ast::IfStatement>(std::move(ifStatements), std::move(elseBranch));
    }

    std::unique_ptr<ast::Statement> whileStatement(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        loopDepth++;

        expectTokenType(iterator, tokens::TokenType::LeftBracket, "expected '(' after while");
        std::unique_ptr<ast::Expression> condition = express(iterator);
        expectTokenType(iterator, tokens::TokenType::RightBracket, "expected closing ')' for while condition");

        std::unique_ptr<ast::Statement> body = statement(iterator, loopDepth);

        return std::make_unique<ast::WhileStatement>(std::move(condition), std::move(body));
    }

    std::unique_ptr<ast::Statement> forStatement(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        loopDepth++;

        expectTokenType(iterator, tokens::TokenType::LeftBracket, "expected '(' after for");

        std::unique_ptr<ast::Statement> initialisation{nullptr};
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            initialisation = declaration(iterator, loopDepth);
        else
            iterator.nextToken();

        std::unique_ptr<ast::Expression> condition{nullptr};
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            condition = express(iterator);
        expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");

        std::unique_ptr<ast::Expression> increment{nullptr};
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
            increment = express(iterator);

        expectTokenType(iterator, tokens::TokenType::RightBracket, "expected ending ')' for for loop");

        std::unique_ptr<ast::Statement> body = statement(iterator, loopDepth);
        bool hasIncrement = (bool)increment;

        if(increment)
        {
            std::vector<std::unique_ptr<ast::Statement>> newBody{};
            newBody.push_back(std::move(body));
            newBody.push_back(std::make_unique<ast::ExpressionStatement>(std::move(increment)));
            body = std::make_unique<ast::BlockStatement>(std::move(newBody));
        }

        if(!condition)
            condition = std::make_unique<ast::Literal>(true);

        body = std::make_unique<ast::WhileStatement>(std::move(condition), std::move(body), hasIncrement);

        if(initialisation)
        {
            std::vector<std::unique_ptr<ast::Statement>> newBody{};
            newBody.push_back(std::move(initialisation));
            newBody.push_back(std::move(body));
            body = std::make_unique<ast::BlockStatement>(std::move(newBody));
        }

        return body;
    }

    std::unique_ptr<ast::Statement> returnStatement(lexer::Tokenizer& iterator)
    {
        tokens::Token keyword = iterator.consumeToken().value();

        std::unique_ptr<ast::Expression> value{nullptr};
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::Semicolon}))
            value = express(iterator);

        expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");

        return std::make_unique<ast::ReturnStatement>(std::move(keyword), std::move(value));
    }

    std::unique_ptr<ast::Statement> statement(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        switch(iterator.tryGetCurrentToken().type)
        {
            case tokens::TokenType::Print:
                iterator.nextToken();
                return printStatement(iterator);

            case tokens::TokenType::LeftBrace:
                iterator.nextToken();
                return std::make_unique<ast::BlockStatement>(blockStatement(iterator, loopDepth));

            case tokens::TokenType::If:
                iterator.nextToken();
                return ifStatement(iterator, loopDepth);

            case tokens::TokenType::While:
                iterator.nextToken();
                return whileStatement(iterator, loopDepth);

            case tokens::TokenType::For:
                iterator.nextToken();
                return forStatement(iterator, loopDepth);

            case tokens::TokenType::Break:
                if(loopDepth == 0)
                    throw parser::Error{iterator.tryConsumeToken(), "break outside of loop"};
                iterator.nextToken();
                expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");
                return std::make_unique<ast::BreakStatement>();

            case tokens::TokenType::Continue:
                if(loopDepth == 0)
                    throw parser::Error{iterator.tryConsumeToken(), "continue outside of loop"};
                iterator.nextToken();
                expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");
                return std::make_unique<ast::ContinueStatement>();

            case tokens::TokenType::Return:
                return returnStatement(iterator);

            default:
                return expressionStatement(iterator);
        }
    }

    std::unique_ptr<ast::Statement> variableDeclaration(lexer::Tokenizer& iterator)
    {
        tokens::Token name = iterator.tryConsumeToken();
        if(name.type != tokens::TokenType::Identifier)
            throw parser::Error{name, "expected identifier after let"};

        std::unique_ptr<ast::Expression> expression{nullptr};
        if(consumeIf(iterator, {tokens::TokenType::Equal}))
            expression = express(iterator);

        expectTokenType(iterator, tokens::TokenType::Semicolon, "expected semicolon");

        return std::make_unique<ast::VariableStatement>(std::move(name), std::move(expression));
    }

    std::unique_ptr<ast::FunctionStatement> functionDeclaration(lexer::Tokenizer& iterator)
    {
        tokens::Token name = iterator.tryConsumeToken();
        if(name.type != tokens::TokenType::Identifier)
            throw parser::Error{name, "expected identifier after func"};

        expectTokenType(iterator, tokens::TokenType::LeftBracket, std::format("expected '(' after {} name", std::get<std::string>(name.data)));

        std::vector<tokens::Token> parameters{};
        if(!is(iterator.getCurrentToken(), {tokens::TokenType::RightBracket}))
        {
            do
            {
                if(iterator.tryGetCurrentToken().type != tokens::TokenType::Identifier)
                    throw parser::Error{iterator.consumeToken().value(), "expected parameter name"};

                parameters.push_back(iterator.consumeToken().value());
            } while(consumeIf(iterator, {tokens::TokenType::Comma}));
        }

        expectTokenType(iterator, tokens::TokenType::RightBracket, "expected ')' after parameters");
        expectTokenType(iterator, tokens::TokenType::LeftBrace, "expected '{' after function declaration");

        return std::make_unique<ast::FunctionStatement>(std::move(name), std::move(parameters), std::make_shared<std::vector<std::unique_ptr<ast::Statement>>>(blockStatement(iterator, 0)));
    }

    std::unique_ptr<ast::Statement> classDeclaration(lexer::Tokenizer& iterator)
    {
        tokens::Token name = iterator.tryConsumeToken();
        if(name.type != tokens::TokenType::Identifier)
            throw parser::Error{name, "expected identifier after class"};

        expectTokenType(iterator, tokens::TokenType::LeftBrace, "expected '{' before class body");

        std::vector<std::unique_ptr<ast::FunctionStatement>> methods;
        while(!is(iterator.tryGetCurrentToken(), {tokens::TokenType::RightBrace, tokens::TokenType::EndOfFile}))
            methods.push_back(functionDeclaration(iterator));

        expectTokenType(iterator, tokens::TokenType::RightBrace, "expected '}' after class body");

        return std::make_unique<ast::ClassStatement>(std::move(name), std::move(methods));
     }

    std::unique_ptr<ast::Statement> declaration(lexer::Tokenizer& iterator, unsigned int loopDepth)
    {
        if(consumeIf(iterator, {tokens::TokenType::Let}))
            return variableDeclaration(iterator);
        else if(consumeIf(iterator, {tokens::TokenType::Func}))
            return functionDeclaration(iterator);
        else if(consumeIf(iterator, {tokens::TokenType::Class}))
            return classDeclaration(iterator);

        return statement(iterator, loopDepth);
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
            statements.push_back(declaration(iterator, 0));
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
