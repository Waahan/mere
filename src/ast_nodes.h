#pragma once

#include <memory>
#include <any>
#include <vector>

#include "tokens.h"

namespace ast
{
    struct Literal;
    struct Grouping;
    struct Unary;
    struct Binary;
    struct Variable;
    struct Assignment;
    struct Logical;
    struct Call;
    struct Get;
    struct Set;

    struct ExpressionStatement;
    struct PrintStatement;
    struct VariableStatement;
    struct BlockStatement;
    struct IfStatement;
    struct WhileStatement;
    struct BreakStatement;
    struct ContinueStatement;
    struct FunctionStatement;
    struct ReturnStatement;
    struct ClassStatement;

    class Visitor
    {
        public:
        virtual ~Visitor() = default;

        virtual std::any visitLiteral(Literal&) =0;
        virtual std::any visitGrouping(Grouping&) =0;
        virtual std::any visitUnary(Unary&) =0;
        virtual std::any visitBinary(Binary&) =0;
        virtual std::any visitVariable(Variable&) =0;
        virtual std::any visitAssignment(Assignment&) =0;
        virtual std::any visitLogical(Logical&) =0;
        virtual std::any visitCall(Call&) =0;
        virtual std::any visitGet(Get&) =0;
        virtual std::any visitSet(Set&) =0;

        virtual std::any visitExpressionStatement(ExpressionStatement&) =0;
        virtual std::any visitPrintStatement(PrintStatement&) =0;
        virtual std::any visitVariableStatement(VariableStatement&) =0;
        virtual std::any visitBlockStatement(BlockStatement&) =0;
        virtual std::any visitIfStatement(IfStatement&) =0;
        virtual std::any visitWhileStatement(WhileStatement&) =0;
        virtual std::any visitBreakStatement(BreakStatement&) =0;
        virtual std::any visitContinueStatement(ContinueStatement&) =0;
        virtual std::any visitFunctionStatement(FunctionStatement&) =0;
        virtual std::any visitReturnStatement(ReturnStatement&) =0;
        virtual std::any visitClassStatement(ClassStatement&) =0;
    };

    struct Node
    {
        public:
        virtual ~Node() = default;

        virtual std::any accept(Visitor& visitor) =0;
    };

    struct Expression : public Node
    {
        public:
        virtual std::any accept(Visitor& visitor) =0;
    };

    struct Statement : public Node
    {
        public:
        virtual std::any accept(Visitor& visitor) =0;
    };

    struct Literal : public Expression
    {
        public:
        Literal(std::any&& setValue) : value{std::move(setValue)} {}

        Literal(const Literal& copyFrom) = delete;
        Literal& operator=(const Literal& copyFrom) = delete;

        Literal(Literal&& moveFrom) = default;
        Literal& operator=(Literal&& moveFrom) = default;

        ~Literal() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitLiteral(*this); }

        std::any value;
    };

    struct Grouping : public Expression
    {
        public:
        Grouping(std::unique_ptr<Expression>&& setExpression) : expression{std::move(setExpression)} {}

        Grouping(const Grouping& copyFrom) = delete;
        Grouping& operator=(const Grouping& copyFrom) = delete;

        Grouping(Grouping&& moveFrom) = default;
        Grouping& operator=(Grouping&& moveFrom) = default;

        ~Grouping() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitGrouping(*this); }

        std::unique_ptr<Expression> expression;
    };

    struct Unary : public Expression
    {
        public:
        Unary(tokens::Token setOperation, std::unique_ptr<Expression>&& setRight) : operation{setOperation}, right{std::move(setRight)} {}

        Unary(const Unary& copyFrom) = delete;
        Unary& operator=(const Unary& copyFrom) = delete;

        Unary(Unary&& moveFrom) = default;
        Unary& operator=(Unary&& moveFrom) = default;

        ~Unary() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitUnary(*this); }

        tokens::Token operation;
        std::unique_ptr<Expression> right;
    };

    struct Binary : public Expression
    {
        public:
        Binary(std::unique_ptr<Expression>&& setLeft, tokens::Token setOperation, std::unique_ptr<Expression>&& setRight) : left{std::move(setLeft)}, operation{setOperation}, right{std::move(setRight)} {}

        Binary(const Binary& copyFrom) = delete;
        Binary& operator=(const Binary& copyFrom) = delete;

        Binary(Binary&& moveFrom) = default;
        Binary& operator=(Binary&& moveFrom) = default;

        ~Binary() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitBinary(*this); }

        std::unique_ptr<Expression> left;
        tokens::Token operation;
        std::unique_ptr<Expression> right;
    };

    struct Variable : public Expression
    {
        public:
        Variable(tokens::Token setName) : name{setName} {}

        Variable(const Variable& copyFrom) = delete;
        Variable& operator=(const Variable& copyFrom) = delete;

        Variable(Variable&& moveFrom) = default;
        Variable& operator=(Variable&& moveFrom) = default;

        ~Variable() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitVariable(*this); }

        tokens::Token name;
    };

    struct Assignment : public Expression
    {
        public:
        Assignment(tokens::Token setName, std::unique_ptr<Expression>&& setValue) : name{setName}, value{std::move(setValue)} {}

        Assignment(const Assignment& copyFrom) = delete;
        Assignment& operator=(const Assignment& copyFrom) = delete;

        Assignment(Assignment&& moveFrom) = default;
        Assignment& operator=(Assignment&& moveFrom) = default;

        ~Assignment() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitAssignment(*this); }

        tokens::Token name;
        std::unique_ptr<Expression> value;
    };

    struct Logical : public Expression
    {
        public:
        Logical(std::unique_ptr<Expression>&& setLeft, tokens::Token setOperation, std::unique_ptr<Expression>&& setRight) : left{std::move(setLeft)}, operation{setOperation}, right{std::move(setRight)} {}

        Logical(const Logical& copyFrom) = delete;
        Logical& operator=(const Logical& copyFrom) = delete;

        Logical(Logical&& moveFrom) = default;
        Logical& operator=(Logical&& moveFrom) = default;

        ~Logical() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitLogical(*this); }

        std::unique_ptr<Expression> left;
        tokens::Token operation;
        std::unique_ptr<Expression> right;
    };

    struct Call : public Expression
    {
        public:
        Call(std::unique_ptr<Expression>&& setCallee, tokens::Token setBracket, std::vector<std::unique_ptr<Expression>>&& setArguments) : callee{std::move(setCallee)}, bracket{setBracket}, arguments{std::move(setArguments)} {}

        Call(const Call& copyFrom) = delete;
        Call& operator=(const Call& copyFrom) = delete;

        Call(Call&& moveFrom) = default;
        Call& operator=(Call&& moveFrom) = default;

        ~Call() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitCall(*this); }

        std::unique_ptr<Expression> callee;
        tokens::Token bracket;
        std::vector<std::unique_ptr<Expression>> arguments;
    };

    struct Get : public Expression
    {
        public:
        Get(std::unique_ptr<Expression>&& setObject, tokens::Token&& setName) : object{std::move(setObject)}, name{std::move(setName)} {}

        Get(const Get& copyFrom) = delete;
        Get& operator=(const Get& copyFrom) = delete;

        Get(Get&& moveFrom) = default;
        Get& operator=(Get&& moveFrom) = default;

        ~Get() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitGet(*this); }

        std::unique_ptr<Expression> object;
        tokens::Token name;
    };

    struct Set : public Expression
    {
        Set(std::unique_ptr<Expression>&& setObject, tokens::Token&& setName, std::unique_ptr<Expression>&& setValue) : object{std::move(setObject)}, name{std::move(setName)}, value{std::move(setValue)} {}

        Set(const Set& copyFrom) = delete;
        Set& operator=(const Set& copyFrom) = delete;

        Set(Set&& moveFrom) = default;
        Set& operator=(Set&& moveFrom) = default;

        ~Set() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitSet(*this); }

        std::unique_ptr<Expression> object;
        tokens::Token name;
        std::unique_ptr<Expression> value;
    };

    struct ExpressionStatement : public Statement
    {
        public:
        ExpressionStatement(std::unique_ptr<Expression>&& setExpression) : expression{std::move(setExpression)} {}

        ExpressionStatement(const ExpressionStatement& copyFrom) = delete;
        ExpressionStatement& operator=(const ExpressionStatement& copyFrom) = delete;

        ExpressionStatement(ExpressionStatement&& moveFrom) = default;
        ExpressionStatement& operator=(ExpressionStatement&& moveFrom) = default;

        ~ExpressionStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitExpressionStatement(*this); }

        std::unique_ptr<Expression> expression;
    };

    struct PrintStatement : public Statement
    {
        public:
        PrintStatement(std::unique_ptr<Expression>&& setExpression) : expression{std::move(setExpression)} {}

        PrintStatement(const PrintStatement& copyFrom) = delete;
        PrintStatement& operator=(const PrintStatement& copyFrom) = delete;

        PrintStatement(PrintStatement&& moveFrom) = default;
        PrintStatement& operator=(PrintStatement&& moveFrom) = default;

        ~PrintStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitPrintStatement(*this); }

        std::unique_ptr<Expression> expression;
    };

    struct VariableStatement : public Statement
    {
        public:
        VariableStatement(tokens::Token setName, std::unique_ptr<Expression>&& setInitalizer) : name{setName}, initalizer{std::move(setInitalizer)} {}

        VariableStatement(const VariableStatement& copyFrom) = delete;
        VariableStatement& operator=(const VariableStatement& copyFrom) = delete;

        VariableStatement(VariableStatement&& moveFrom) = default;
        VariableStatement& operator=(VariableStatement&& moveFrom) = default;

        ~VariableStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitVariableStatement(*this); }

        tokens::Token name;
        std::unique_ptr<Expression> initalizer;
    };

    struct BlockStatement : public Statement
    {
        public:
        BlockStatement(std::vector<std::unique_ptr<Statement>>&& setStatements) : statements{std::move(setStatements)} {}

        BlockStatement(const BlockStatement& copyFrom) = delete;
        BlockStatement& operator=(const BlockStatement& copyFrom) = delete;

        BlockStatement(BlockStatement&& moveFrom) = default;
        BlockStatement& operator=(BlockStatement&& moveFrom) = default;

        ~BlockStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitBlockStatement(*this); }

        std::vector<std::unique_ptr<Statement>> statements;
    };

    struct IfStatement : public Statement
    {
        public:
        IfStatement(std::vector<std::pair<std::unique_ptr<Expression>, std::unique_ptr<Statement>>>&& setIfStatements, std::unique_ptr<Statement>&& setElseBranch) : ifStatements{std::move(setIfStatements)}, elseBranch{std::move(setElseBranch)} {}

        IfStatement(const IfStatement& copyFrom) = delete;
        IfStatement& operator=(const IfStatement& copyFrom) = delete;

        IfStatement(IfStatement&& moveFrom) = default;
        IfStatement& operator=(IfStatement&& moveFrom) = default;

        ~IfStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitIfStatement(*this); }

        std::vector<std::pair<std::unique_ptr<Expression>, std::unique_ptr<Statement>>> ifStatements;
        std::unique_ptr<Statement> elseBranch;
    };

    struct WhileStatement : public Statement
    {
        public:
        WhileStatement(std::unique_ptr<Expression>&& setCondition, std::unique_ptr<Statement> setBody, bool setHasIncrement = false) : condition{std::move(setCondition)}, body{std::move(setBody)}, hasIncrement{setHasIncrement} {}

        WhileStatement(const WhileStatement& copyFrom) = delete;
        WhileStatement& operator=(const WhileStatement& copyFrom) = delete;

        WhileStatement(WhileStatement&& moveFrom) = default;
        WhileStatement& operator=(WhileStatement&& moveFrom) = default;

        ~WhileStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitWhileStatement(*this); }

        std::unique_ptr<Expression> condition;
        std::unique_ptr<Statement> body;
        bool hasIncrement;
    };

    struct BreakStatement : public Statement
    {
        public:
        BreakStatement() = default;

        BreakStatement(const BreakStatement& copyFrom) = delete;
        BreakStatement& operator=(const BreakStatement& copyFrom) = delete;

        BreakStatement(BreakStatement&& moveFrom) = default;
        BreakStatement& operator=(BreakStatement&& moveFrom) = default;

        ~BreakStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitBreakStatement(*this); }
    };

    struct ContinueStatement : public Statement
    {
        public:
        ContinueStatement() = default;

        ContinueStatement(const ContinueStatement& copyFrom) = delete;
        ContinueStatement& operator=(const ContinueStatement& copyFrom) = delete;

        ContinueStatement(ContinueStatement&& moveFrom) = default;
        ContinueStatement& operator=(ContinueStatement&& moveFrom) = default;

        ~ContinueStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitContinueStatement(*this); }
    };

    struct FunctionStatement : public Statement
    {
        public:
        FunctionStatement(tokens::Token&& setName, std::vector<tokens::Token>&& setParameters, std::shared_ptr<std::vector<std::unique_ptr<ast::Statement>>>&& setBody) : name{std::move(setName)}, parameters{std::move(setParameters)}, body{std::move(setBody)} {}

        FunctionStatement(const FunctionStatement& copyFrom) = delete;
        FunctionStatement& operator=(const FunctionStatement& copyFrom) = delete;

        FunctionStatement(FunctionStatement&& moveFrom) = default;
        FunctionStatement& operator=(FunctionStatement&& moveFrom) = default;

        ~FunctionStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitFunctionStatement(*this); }

        tokens::Token name;
        std::vector<tokens::Token> parameters;
        std::shared_ptr<std::vector<std::unique_ptr<ast::Statement>>> body;
    };

    struct ReturnStatement : public Statement
    {
        public:
        ReturnStatement(tokens::Token&& setName, std::unique_ptr<Expression>&& setValue) : name{std::move(setName)}, value{std::move(setValue)} {}

        ReturnStatement(const ReturnStatement& copyFrom) = delete;
        ReturnStatement& operator=(const ReturnStatement& copyFrom) = delete;

        ReturnStatement(ReturnStatement&& moveFrom) = default;
        ReturnStatement& operator=(ReturnStatement&& moveFrom) = default;

        ~ReturnStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitReturnStatement(*this); }

        tokens::Token name;
        std::unique_ptr<Expression> value;
    };

    struct ClassStatement : public Statement
    {
        public:
        ClassStatement(tokens::Token&& setName, std::vector<std::unique_ptr<FunctionStatement>>&& setMethods) : name{std::move(setName)}, methods{std::move(setMethods)} {}

        ClassStatement(const ClassStatement& copyFrom) = delete;
        ClassStatement& operator=(const ClassStatement& copyFrom) = delete;

        ClassStatement(ClassStatement&& moveFrom) = default;
        ClassStatement& operator=(ClassStatement&& moveFrom) = default;

        ~ClassStatement() override = default;

        std::any accept(Visitor& visitor) override { return visitor.visitClassStatement(*this); }

        tokens::Token name;
        std::vector<std::unique_ptr<FunctionStatement>> methods;
    };
} // ast
