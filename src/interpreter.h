#pragma once

#include "ast_nodes.h"

#include <functional>
#include <unordered_map>
#include <expected>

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

    class Environment
    {
        friend class Interpreter;

        public:
        Environment(std::unique_ptr<Environment>&& setEnclosing) : symbols{}, enclosing{std::move(setEnclosing)} {}
        Environment() : Environment{nullptr} {}

        Environment(const Environment& copyFrom) = default;
        Environment& operator=(const Environment& copyFrom) = default;

        Environment(Environment&& moveFrom) = default;
        Environment& operator=(Environment&& moveFrom) = default;

        ~Environment() = default;

        private:
        std::expected<void, Error> define(const tokens::Token& name, std::any&& value);
        std::expected<std::any, Error> get(const tokens::Token& name);
        std::expected<std::any, Error> assign(const tokens::Token& name, std::any&& value);

        Environment* releaseEnclosing() { return enclosing.release(); }

        std::unordered_map<std::string, std::any> symbols;
        std::unique_ptr<Environment> enclosing;
    };

    class Interpreter : public ast::Visitor
    {
        public:
        Interpreter(ErrorHandler& setErrorHandler) : errorHandler{setErrorHandler}, symbols{new Environment{}} {}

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
        std::any visitLogical(ast::Logical& expression) override;

        void interpret(std::vector<std::unique_ptr<ast::Statement>>& statements);
        void execute(ast::Statement& statement);
        std::any visitExpressionStatement(ast::ExpressionStatement& statement) override;
        std::any visitPrintStatement(ast::PrintStatement& statement) override;
        std::any visitVariableStatement(ast::VariableStatement& statement) override;
        std::any visitBlockStatement(ast::BlockStatement& statement) override;
        std::any visitIfStatement(ast::IfStatement& statement) override;
        std::any visitWhileStatement(ast::WhileStatement& statement) override;
        std::any visitBreakStatement(ast::BreakStatement& statement) override;
        std::any visitContinueStatement(ast::ContinueStatement& statement) override;

        private:
        bool assertNumberOperands(tokens::Token operation, const std::any& left, const std::any& right);
        void executeBlock(std::vector<std::unique_ptr<ast::Statement>>& statements);

        ErrorHandler& errorHandler;
        std::unique_ptr<Environment> symbols;
    };
} //interpret
