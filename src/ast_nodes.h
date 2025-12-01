#pragma once

#include <memory>
#include <any>

#include "tokens.h"

namespace ast
{
    class Literal;
    class Grouping;
    class Unary;
    class Binary;
    class ExpressionStatement;
    class PrintStatement;

    class Visitor
    {
        public:
        virtual std::any visitLiteral(Literal&) =0;
        virtual std::any visitGrouping(Grouping&) =0;
        virtual std::any visitUnary(Unary&) =0;
        virtual std::any visitBinary(Binary&) =0;

        virtual std::any visitExpressionStatement(ExpressionStatement&) =0;
        virtual std::any visitPrintStatement(PrintStatement&) =0;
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

    struct ExpressionStatement : public Statement
    {
        public:
        ExpressionStatement(std::unique_ptr<Expression>&& setExpression) : expression{std::move(setExpression)} {}

        ExpressionStatement(const ExpressionStatement& copyFrom) = delete;
        ExpressionStatement& operator=(const ExpressionStatement& copyFrom) = delete;

        ExpressionStatement(ExpressionStatement&& moveFrom) = default;
        ExpressionStatement& operator=(ExpressionStatement&& moveFrom) = default;

        ~ExpressionStatement() = default;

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

        ~PrintStatement() = default;

        std::any accept(Visitor& visitor) override { return visitor.visitPrintStatement(*this); }

        std::unique_ptr<Expression> expression;
    };
} // ast
