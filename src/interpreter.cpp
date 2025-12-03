#include "interpreter.h"

#include <print>

namespace
{
    bool isTruthful(const std::any& value)
    {
        if(!value.has_value())
            return false;
        else if(const bool* boolean = std::any_cast<bool>(&value))
            return *boolean;

        return true;
    }

    bool equivalent(const std::any& left, const std::any& right)
    {
        if(!left.has_value() && !right.has_value())
            return true;
        else if(const bool* leftValue = std::any_cast<bool>(&left))
        {
            if(const bool* rightValue = std::any_cast<bool>(&right))
                return *leftValue == *rightValue;
        }
        else if(const tokens::NumberType* leftValue = std::any_cast<tokens::NumberType>(&left))
        {
            if(const tokens::NumberType* rightValue = std::any_cast<tokens::NumberType>(&right))
                return *leftValue == *rightValue;
        }
        else if(const std::string* leftValue = std::any_cast<std::string>(&left))
        {
            if(const std::string* rightValue = std::any_cast<std::string>(&right))
                return *leftValue == *rightValue;
        }

        return false;
    }

    std::string anyTypeToString(const std::any& value)
    {
        if(!value.has_value())
            return "null";
        else if(std::any_cast<bool>(&value))
            return "bool";
        else if(std::any_cast<tokens::NumberType>(&value))
            return "float";
        else if(std::any_cast<std::string>(&value))
            return "string";

        return "Unknown type";
    }

    std::string anyToString(const std::any& value)
    {
        if(!value.has_value())
            return "null";
        else if(const bool* boolean = std::any_cast<bool>(&value))
            return (*boolean) ? "true" : "false";
        else if(const tokens::NumberType* number = std::any_cast<tokens::NumberType>(&value))
            return std::format("{}", *number);
        else if(const std::string* str = std::any_cast<std::string>(&value))
            return *str;

        return "Unknown type";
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
                errorHandler.report(interpret::Error{expression.operation, std::format("unsupported negate of type '{}'", anyTypeToString(rightValue))});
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
                return *leftString + anyToString(rightValue);

            if(std::string* rightString = std::any_cast<std::string>(&rightValue))
                return anyToString(leftValue) + *rightString;

            errorHandler.report(interpret::Error{expression.operation, std::format("unsupported + of types: '{}' and '{}'", anyTypeToString(leftValue), anyTypeToString(rightValue))});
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

std::any interpret::Interpreter::visitVariable(ast::Variable& expression)
{
    std::string variableName = std::get<std::string>(expression.name.data);

    if(!symbols.contains(variableName))
        errorHandler.report(interpret::Error{expression.name, std::format("variable '{}' wasn't declared before use", variableName)});

    return symbols[variableName];
}

std::any interpret::Interpreter::visitAssignment(ast::Assignment& expression)
{
    std::string variableName = std::get<std::string>(expression.name.data);

    if(!symbols.contains(variableName))
        errorHandler.report(interpret::Error{expression.name, std::format("variable '{}' wasn't declared before assignment", variableName)});

    return symbols[variableName] = evaluate(*expression.value);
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

    std::println("{}", anyToString(value));

    return std::any{};
}

std::any interpret::Interpreter::visitVariableStatement(ast::VariableStatement& statement)
{
    std::string variableName = std::get<std::string>(statement.name.data);

    if(symbols.contains(variableName))
        errorHandler.report(interpret::Error{statement.name, std::format("variable '{}' already defined", variableName)});
    symbols[variableName] = (statement.initalizer) ? evaluate(*statement.initalizer) : std::any{};

    return std::any{};
}

bool interpret::Interpreter::assertNumberOperands(tokens::Token operation, const std::any& left, const std::any& right)
{
    if(std::any_cast<tokens::NumberType>(&left) && std::any_cast<tokens::NumberType>(&right))
        return true;

    errorHandler.report(interpret::Error{operation, std::format("unsupported operand types for {}: '{}' and '{}'", operation.type, anyTypeToString(left), anyTypeToString(right))});

    return false;
}
