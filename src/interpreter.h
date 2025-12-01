#pragma once

#include "ast_nodes.h"

#include <functional>

class Interpreter : public ast::Visitor
{
    public:
    Interpreter(std::function<void(tokens::Token, std::string)> setErrorReporter) : errorReporter{setErrorReporter} {}

    Interpreter(const Interpreter& copyFrom) = delete;
    Interpreter& operator=(const Interpreter& copyFrom) = delete;

    Interpreter(Interpreter&& moveFrom) = default;
    Interpreter& operator=(Interpreter&& moveFrom) = default;

    ~Interpreter() = default;

    std::any evaluate(ast::Expression& expression);
    std::any visitLiteral(ast::Literal& expression) override;
    std::any visitGrouping(ast::Grouping& expression) override;
    std::any visitUnary(ast::Unary& expression) override;
    std::any visitBinary(ast::Binary& expression) override;

    void interpret(std::vector<std::unique_ptr<ast::Statement>>& statements);
    void execute(ast::Statement& statement);
    std::any visitExpressionStatement(ast::ExpressionStatement& statement) override;
    std::any visitPrintStatement(ast::PrintStatement& statement) override;

    private:
    bool assertNumberOperands(tokens::Token operation, std::any left, std::any right);

    std::function<void(tokens::Token, std::string&&)> errorReporter;
};
