#pragma once

#include "ast_nodes.h"

#include <functional>
#include <unordered_map>

namespace interpret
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

        virtual void report(const Error& error) =0;
    };

    class Interpreter : public ast::Visitor
    {
        public:
        Interpreter(ErrorHandler& setErrorHandler) : errorHandler{setErrorHandler} {}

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
        std::any visitVariable(ast::Variable& expression) override;
        std::any visitAssignment(ast::Assignment& expression) override;

        void interpret(std::vector<std::unique_ptr<ast::Statement>>& statements);
        void execute(ast::Statement& statement);
        std::any visitExpressionStatement(ast::ExpressionStatement& statement) override;
        std::any visitPrintStatement(ast::PrintStatement& statement) override;
        std::any visitVariableStatement(ast::VariableStatement& statement) override;

        private:
        bool assertNumberOperands(tokens::Token operation, const std::any& left, const std::any& right);

        ErrorHandler& errorHandler;
        std::unordered_map<std::string, std::any> symbols;
    };
} //interpret
