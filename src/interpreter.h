#pragma once

#include "ast_nodes.h"

#include <functional>
#include <unordered_map>

namespace interpret
{
    class Interpreter : public ast::Visitor
    {
        public:
        Interpreter(std::function<void(tokens::Token, std::string)> setErrorReporter) : errorReporter{setErrorReporter} {}

        Interpreter(const Interpreter& copyFrom) = default;
        Interpreter& operator=(const Interpreter& copyFrom) = default;

        Interpreter(Interpreter&& moveFrom) = default;
        Interpreter& operator=(Interpreter&& moveFrom) = default;

        ~Interpreter() = default;

        std::any evaluate(ast::Expression& expression);
        std::any visitLiteral(ast::Literal& expression) override;
        std::any visitGrouping(ast::Grouping& expression) override;
        std::any visitUnary(ast::Unary& expression) override;
        std::any visitBinary(ast::Binary& expression) override;
        std::any visitVariableExpression(ast::VariableExpression& expression) override;
        std::any visitAssignment(ast::Assignment& expression) override;

        void interpret(std::vector<std::unique_ptr<ast::Statement>>& statements);
        void execute(ast::Statement& statement);
        std::any visitExpressionStatement(ast::ExpressionStatement& statement) override;
        std::any visitPrintStatement(ast::PrintStatement& statement) override;
        std::any visitVariableDeclaration(ast::VariableDeclaration& statement) override;

        private:
        bool assertNumberOperands(tokens::Token operation, std::any left, std::any right);

        std::function<void(tokens::Token, std::string&&)> errorReporter;
        std::unordered_map<std::string, std::any> variables;
    };
} //interpret
