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
        Environment(std::unordered_map<std::string, std::any> setSymbols, std::shared_ptr<Environment> setEnclosing) : symbols{setSymbols}, enclosing{setEnclosing} {}
        Environment(std::shared_ptr<Environment> setEnclosing) : symbols{}, enclosing{setEnclosing} {}
        Environment() : Environment{nullptr} {}

        Environment(const Environment& copyFrom) = default;
        Environment& operator=(const Environment& copyFrom) = default;

        Environment(Environment&& moveFrom) = default;
        Environment& operator=(Environment&& moveFrom) = default;

        ~Environment() = default;

        std::expected<void, Error> define(const std::string& name, std::any&& value);
        std::expected<void, Error> define(const tokens::Token& name, std::any&& value);
        std::expected<std::any, Error> get(const tokens::Token& name);
        std::expected<std::any, Error> assign(const tokens::Token& name, std::any&& value);

        std::shared_ptr<Environment> closureClone(std::shared_ptr<Environment> self) { return (enclosing) ? std::make_shared<Environment>(symbols, enclosing->closureClone(enclosing)) : self; }

        std::unordered_map<std::string, std::any> symbols;
        std::shared_ptr<Environment> enclosing;
    };

    class Interpreter;

    class Callable
    {
        public:
        virtual ~Callable() = default;

        virtual std::any call(Interpreter& interpreter, std::vector<std::any>& arguments) =0;
        virtual unsigned int arity() =0;
        virtual std::string toString() =0;
    };

    class NativeFunction : public Callable
    {
        public:
        NativeFunction(std::function<std::any(Interpreter&, std::vector<std::any>&)> setFunction, unsigned int setNumberArguments, std::string setFunctionName) : realFunction{setFunction}, numberArguments{setNumberArguments}, functionName{setFunctionName} {}

        NativeFunction(const NativeFunction& copyFrom) = delete;
        NativeFunction& operator=(const NativeFunction& copyFrom) = delete;

        NativeFunction(NativeFunction&& moveFrom) = default;
        NativeFunction& operator=(NativeFunction&& moveFrom) = default;

        ~NativeFunction() override = default;

        std::any call(Interpreter& interpreter, std::vector<std::any>& arguments) override { return realFunction(interpreter, arguments); }
        unsigned int arity() override { return numberArguments; }
        std::string toString() override { return std::format("<native fn: {}>", functionName); }

        private:
        std::function<std::any(Interpreter&, std::vector<std::any>&)> realFunction;
        unsigned int numberArguments;
        std::string functionName;
    };

    class InterpreterFunction;
    class InterpreterClass;

    class Interpreter : public ast::Visitor
    {
        friend class InterpreterFunction;
        friend class InterpreterClass;

        public:
        Interpreter(ErrorHandler& setErrorHandler);

        Interpreter(const Interpreter& copyFrom) = default;
        Interpreter& operator=(const Interpreter& copyFrom) = default;

        Interpreter(Interpreter&& moveFrom) = default;
        Interpreter& operator=(Interpreter&& moveFrom) = default;

        ~Interpreter() override = default;

        std::any evaluate(ast::Expression& expression);
        std::any visitLiteral(ast::Literal& expression) override;
        std::any visitGrouping(ast::Grouping& expression) override;
        std::any visitUnary(ast::Unary& expression) override;
        std::any visitBinary(ast::Binary& expression) override;
        std::any visitVariable(ast::Variable& expression) override;
        std::any visitAssignment(ast::Assignment& expression) override;
        std::any visitLogical(ast::Logical& expression) override;
        std::any visitCall(ast::Call& expression) override;
        std::any visitGet(ast::Get& expression) override;
        std::any visitSet(ast::Set& expression) override;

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
        std::any visitFunctionStatement(ast::FunctionStatement& statement) override;
        std::any visitReturnStatement(ast::ReturnStatement& statement) override;
        std::any visitClassStatement(ast::ClassStatement& statement) override;

        void reportError(const Error& error) { errorHandler.report(error); }

        private:
        bool assertNumberOperands(tokens::Token operation, const std::any& left, const std::any& right);
        void executeBlock(std::vector<std::unique_ptr<ast::Statement>>& statements, std::shared_ptr<Environment> environment);

        ErrorHandler& errorHandler;
        std::shared_ptr<Environment> symbols;
        Environment& global;
    };
} //interpret
