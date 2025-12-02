#include "interpreter.h"

#include <print>

namespace
{
    bool isTruthful(std::any value)
    {
        if(!value.has_value())
            return false;
        else if(bool* boolean = std::any_cast<bool>(&value))
            return *boolean;

        return true;
    }

    bool equivalent(std::any left, std::any right)
    {
        if(!left.has_value() && !right.has_value())
            return true;
        else if(bool* leftValue = std::any_cast<bool>(&left))
        {
            if(bool* rightValue = std::any_cast<bool>(&right))
                return *leftValue == *rightValue;
        }
        else if(tokens::NumberType* leftValue = std::any_cast<tokens::NumberType>(&left))
        {
            if(tokens::NumberType* rightValue = std::any_cast<tokens::NumberType>(&right))
                return *leftValue == *rightValue;
        }
        else if(std::string* leftValue = std::any_cast<std::string>(&left))
        {
            if(std::string* rightValue = std::any_cast<std::string>(&right))
                return *leftValue == *rightValue;
        }

        return false;
    }
} //namespace

std::any interpret::Interpreter::evaluate(ast::Expression& expression)
{
    return expression.accept(*this);
}

std::any interpret::Interpreter::visitLiteral(ast::Literal& expression)
{
    return expression.value;
}

std::any interpret::Interpreter::visitGrouping(ast::Grouping& expression)
{
    return evaluate(*expression.expression);
}

std::any interpret::Interpreter::visitUnary(ast::Unary& expression)
{
    std::any rightValue = evaluate(*expression.right);

    switch(expression.operation.type)
    {
        case tokens::TokenType::Bang:
            return !isTruthful(rightValue);
        case tokens::TokenType::Minus:
            if(tokens::NumberType* rightNumber = std::any_cast<tokens::NumberType>(&rightValue))
                return -*rightNumber;
            else
                errorReporter(expression.operation, "Couldn't negate operand");
            break;

        default:
            break;
    }

    return std::any{};
}

std::any interpret::Interpreter::visitBinary(ast::Binary& expression)
{
    std::any leftValue = evaluate(*expression.left);
    std::any rightValue = evaluate(*expression.right);

    switch(expression.operation.type)
    {
        case tokens::TokenType::Plus:
            if(tokens::NumberType* leftNumber = std::any_cast<tokens::NumberType>(&leftValue))
            {
                if(tokens::NumberType* rightNumber = std::any_cast<tokens::NumberType>(&rightValue))
                    return *leftNumber + *rightNumber;
            }
            else if(std::string* leftString = std::any_cast<std::string>(&leftValue))
            {
                if(std::string* rightString = std::any_cast<std::string>(&rightValue))
                    return *leftString + *rightString;
            }
            errorReporter(expression.operation, "Couldn't add operands");
            break;

        case tokens::TokenType::Minus:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) - std::any_cast<tokens::NumberType>(rightValue);
        
        case tokens::TokenType::Star:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) * std::any_cast<tokens::NumberType>(rightValue);

        case tokens::TokenType::Slash:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) / std::any_cast<tokens::NumberType>(rightValue);

        case tokens::TokenType::Greater:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) > std::any_cast<tokens::NumberType>(rightValue);

        case tokens::TokenType::Less:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) < std::any_cast<tokens::NumberType>(rightValue);

        case tokens::TokenType::BangEqual:
            return !equivalent(leftValue, rightValue);

        case tokens::TokenType::EqualEqual:
            return equivalent(leftValue, rightValue);

        case tokens::TokenType::GreaterEqual:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) >= std::any_cast<tokens::NumberType>(rightValue);

        case tokens::TokenType::LessEqual:
            if(!assertNumberOperands(expression.operation, leftValue, rightValue)) break;
            return std::any_cast<tokens::NumberType>(leftValue) <= std::any_cast<tokens::NumberType>(rightValue);

        default:
            break;
    }

    return std::any{};
}

std::any interpret::Interpreter::visitVariableExpression(ast::VariableExpression& expression)
{
    if(!variables.contains(std::get<std::string>(expression.name.data)))
        errorReporter(expression.name, "Varible wasn't declared before use");
    return variables[std::get<std::string>(expression.name.data)];
}

std::any interpret::Interpreter::visitAssignment(ast::Assignment& expression)
{
    if(!variables.contains(std::get<std::string>(expression.name.data)))
        errorReporter(expression.name, "Varible wasn't declared before assignment");
    return variables[std::get<std::string>(expression.name.data)] = evaluate(*expression.value);
}

void interpret::Interpreter::interpret(std::vector<std::unique_ptr<ast::Statement>>& statements)
{
    for(std::unique_ptr<ast::Statement>& statement : statements)
        execute(*statement);
}

void interpret::Interpreter::execute(ast::Statement& statement)
{
    statement.accept(*this);
}

std::any interpret::Interpreter::visitExpressionStatement(ast::ExpressionStatement& statement)
{
    evaluate(*statement.expression);
    return std::any{};
}

std::any interpret::Interpreter::visitPrintStatement(ast::PrintStatement& statement)
{
    std::any value = evaluate(*statement.expression);

    if(tokens::NumberType* number = std::any_cast<tokens::NumberType>(&value))
        std::println("{}", *number);
    else if(bool* boolean = std::any_cast<bool>(&value))
        std::println("{}", *boolean);
    else if(std::string* str = std::any_cast<std::string>(&value))
        std::println("{}", *str);
    else if(!value.has_value())
        std::println("null");

    return std::any{};
}

std::any interpret::Interpreter::visitVariableDeclaration(ast::VariableDeclaration& statement)
{
    if(variables.contains(std::get<std::string>(statement.name.data)))
        errorReporter(statement.name, "Variable already defined");
    variables[std::get<std::string>(statement.name.data)] = (statement.initalizer) ? evaluate(*statement.initalizer) : std::any{};

    return std::any{};
}

bool interpret::Interpreter::assertNumberOperands(tokens::Token operation, std::any left, std::any right)
{
    if(std::any_cast<tokens::NumberType>(&left) && std::any_cast<tokens::NumberType>(&right))
        return true;

    errorReporter(operation, "Operands must be numbers");

    return false;
}
