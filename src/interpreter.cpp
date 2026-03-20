#include "interpreter.h"

#include <print>
#include <limits>
#include <chrono>
#include <optional>

class InterpreterInstance
{
    public:
    InterpreterInstance(std::shared_ptr<interpret::InterpreterClass> setInstanceClass) : instanceClass{setInstanceClass}, fields{} {}

    InterpreterInstance(const InterpreterInstance& copyFrom) = delete;
    InterpreterInstance& operator=(const InterpreterInstance& copyFrom) = delete;

    InterpreterInstance(InterpreterInstance&& moveFrom) = default;
    InterpreterInstance& operator=(InterpreterInstance&& moveFrom) = default;

    ~InterpreterInstance() = default;

    void setMethods(std::unordered_map<std::string, std::shared_ptr<interpret::Callable>>&& setMethods) { methods = std::move(setMethods); }

    std::string toString();
    std::any get(const std::string& name);
    std::any set(const std::string& name, std::any&& value);

    std::optional<std::reference_wrapper<std::shared_ptr<interpret::Callable>>> findMethod(std::string name)
    {
        if(methods.contains(name))
            return methods[name];

        return {};
    }

    private:
    std::shared_ptr<interpret::InterpreterClass> instanceClass;
    std::unordered_map<std::string, std::any> fields;
    std::unordered_map<std::string, std::shared_ptr<interpret::Callable>> methods;
};

class interpret::InterpreterClass : public interpret::Callable
{
    public:
    InterpreterClass(std::string setName, std::vector<std::unique_ptr<ast::FunctionStatement>>&& setMethods) : name{setName}, methods{std::move(setMethods)} {}

    InterpreterClass(const InterpreterClass& copyFrom) = delete;
    InterpreterClass& operator=(const InterpreterClass& copyFrom) = delete;

    InterpreterClass(InterpreterClass&& moveFrom) = default;
    InterpreterClass& operator=(InterpreterClass&& moveFrom) = default;

    ~InterpreterClass() override = default;

    void setSelf(std::weak_ptr<InterpreterClass> setSelf)
    {
        self = setSelf;
    }

    std::any call(interpret::Interpreter& interpreter, std::vector<std::any>&) override;

    std::optional<std::reference_wrapper<std::unique_ptr<ast::FunctionStatement>>> findMethod(std::string name)
    {
        for(std::unique_ptr<ast::FunctionStatement>& method : methods)
        {
            if(std::get<std::string>(method->name.data) == name)
                return method;
        }

        return {};
    }

    unsigned int arity() override
    {
        std::optional<std::reference_wrapper<std::unique_ptr<ast::FunctionStatement>>> init = findMethod("init");

        if(init.has_value())
            return init.value().get()->parameters.size();

        return 0;
    }

    std::string toString() override { return std::format("<class {}>", name); }
    std::string getName() { return name; }

    private:
    std::weak_ptr<InterpreterClass> self;
    std::string name;
    std::vector<std::unique_ptr<ast::FunctionStatement>> methods;
};

std::string InterpreterInstance::toString()
{
    return std::format("<{} instance>", instanceClass->getName());
}

std::any InterpreterInstance::get(const std::string& name)
{
    if(fields.contains(name))
        return fields[name];

    if(methods.contains(name))
        return methods[name];

    return std::any{};
}

std::any InterpreterInstance::set(const std::string& name, std::any&& value)
{
    fields[name] = value;

    return value;
}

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
        else if(const std::shared_ptr<interpret::Callable>* leftValue = std::any_cast<std::shared_ptr<interpret::Callable>>(&left))
        {
            if(const std::shared_ptr<interpret::Callable>* rightValue = std::any_cast<std::shared_ptr<interpret::Callable>>(&right))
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
        else if(std::any_cast<std::shared_ptr<interpret::Callable>>(&value))
            return "function";
        else if(std::any_cast<std::shared_ptr<InterpreterInstance>>(&value))
            return "class instance";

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
        else if(const std::shared_ptr<interpret::Callable>* function = std::any_cast<std::shared_ptr<interpret::Callable>>(&value))
            return (*function)->toString();
        else if(const std::shared_ptr<InterpreterInstance>* instance = std::any_cast<std::shared_ptr<InterpreterInstance>>(&value))
            return (*instance)->toString();

        return "Unknown type";
    }

    struct Break : public std::exception {};
    struct Continue : public std::exception {};
    struct Return : public std::exception
    {
        Return(std::any&& setValue) : value{std::move(setValue)} {}

        std::any value;
    };
} //namespace

class interpret::InterpreterFunction : public interpret::Callable
{
    public:
    InterpreterFunction(ast::FunctionStatement& function, std::shared_ptr<interpret::Environment> setClosure) : name{function.name}, parameters{function.parameters}, body{function.body}, closure{setClosure} {}

    InterpreterFunction(const InterpreterFunction& copyFrom) = default;
    InterpreterFunction& operator=(const InterpreterFunction& copyFrom) = default;

    InterpreterFunction(InterpreterFunction&& moveFrom) = default;
    InterpreterFunction& operator=(InterpreterFunction&& moveFrom) = default;

    ~InterpreterFunction() override = default;

    std::any call(interpret::Interpreter& interpreter, std::vector<std::any>& passedParameters) override
    {
        std::shared_ptr<interpret::Environment> environment{std::make_shared<interpret::Environment>(closure)};
        for(std::vector<tokens::Token>::size_type parameter = 0; parameter < parameters.size(); parameter++)
            environment->define(parameters[parameter], std::move(passedParameters[parameter]));

        try
        {
            interpreter.executeBlock(*body, environment);
        }
        catch(Return& value)
        {
            return std::move(value.value);
        }

        return std::any{};
    }
    unsigned int arity() override { return parameters.size(); }
    std::string toString() override { return std::format("<fn {}>", std::get<std::string>(name.data)); }

    private:
    tokens::Token name;
    std::vector<tokens::Token> parameters;
    std::shared_ptr<std::vector<std::unique_ptr<ast::Statement>>> body;
    std::shared_ptr<interpret::Environment> closure;
};

std::any interpret::InterpreterClass::call(interpret::Interpreter& interpreter, std::vector<std::any>& constructorArguments)
{
    std::shared_ptr<InterpreterInstance> newInstance = std::make_shared<InterpreterInstance>(self.lock());
    std::shared_ptr<interpret::Environment> instanceScope = std::make_shared<interpret::Environment>(interpreter.symbols->closureClone(interpreter.symbols));
    instanceScope->define("this", newInstance);

    std::unordered_map<std::string, std::shared_ptr<interpret::Callable>> instanceMethods{};
    for(std::unique_ptr<ast::FunctionStatement>& method : methods)
        instanceMethods[std::get<std::string>(method->name.data)] = std::make_shared<interpret::InterpreterFunction>(*method, instanceScope);

    newInstance->setMethods(std::move(instanceMethods));

    std::optional<std::reference_wrapper<std::shared_ptr<interpret::Callable>>> init = newInstance->findMethod("init");
    if(init.has_value())
        init.value().get()->call(interpreter, constructorArguments);

    return newInstance;
}

std::expected<void, interpret::Error> interpret::Environment::define(const tokens::Token& name, std::any&& value)
{
    std::string variableName = std::get<std::string>(name.data);

    if(symbols.contains(variableName))
        return std::unexpected(interpret::Error{name, std::format("variable '{}' already defined", variableName)});

    symbols[variableName] = value;

    return std::expected<void, interpret::Error>();
}

std::expected<void, interpret::Error> interpret::Environment::define(const std::string& name, std::any&& value)
{
    return define(tokens::Token{tokens::TokenType::Identifier, std::numeric_limits<tokens::LineType>::max(), name}, std::move(value));
}

std::expected<std::any, interpret::Error> interpret::Environment::get(const tokens::Token& name)
{
    std::string variableName = std::get<std::string>(name.data);

    if(symbols.contains(variableName))
        return symbols[variableName];

    if(enclosing)
        return enclosing->get(name);

    return std::unexpected(interpret::Error{name, std::format("variable '{}' wasn't declared before use", variableName)});
}

std::expected<std::any, interpret::Error> interpret::Environment::assign(const tokens::Token& name, std::any&& value)
{
    std::string variableName = std::get<std::string>(name.data);

    if(symbols.contains(variableName))
        return symbols[variableName] = value;

    if(enclosing)
        return enclosing->assign(name, std::move(value));

    return std::unexpected(interpret::Error{name, std::format("variable '{}' wasn't declared before assignment", variableName)});
}

interpret::Interpreter::Interpreter(ErrorHandler& setErrorHandler)
    : errorHandler{setErrorHandler}, symbols{new Environment{}}, global{*symbols}
{
    global.define("time", std::shared_ptr<Callable>{new NativeFunction{[](Interpreter&, std::vector<std::any>&) -> std::any { return std::chrono::duration<tokens::NumberType>(std::chrono::steady_clock::now().time_since_epoch()).count(); }, 0, "time"}});
}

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
    return symbols->get(expression.name).or_else([&](interpret::Error error) { errorHandler.report(error); return std::expected<std::any, interpret::Error>(std::any{}); }).value();
}

std::any interpret::Interpreter::visitAssignment(ast::Assignment& expression)
{
    return symbols->assign(expression.name, evaluate(*expression.value)).or_else([&](interpret::Error error) { errorHandler.report(error); return std::expected<std::any, interpret::Error>(std::any{}); }).value();
}

std::any interpret::Interpreter::visitLogical(ast::Logical& expression)
{
    std::any leftValue = evaluate(*expression.left);

    if(expression.operation.type == tokens::TokenType::Or)
    {
        if(isTruthful(leftValue))
            return leftValue;
    }
    else
    {
        if(!isTruthful(leftValue))
            return leftValue;
    }

    return evaluate(*expression.right);
}

std::any interpret::Interpreter::visitCall(ast::Call& expression)
{
    std::any callee = evaluate(*expression.callee);

    std::vector<std::any> arguments{};
    for(std::unique_ptr<ast::Expression>& argument : expression.arguments)
        arguments.push_back(evaluate(*argument));

    if(std::shared_ptr<interpret::Callable>* function = std::any_cast<std::shared_ptr<interpret::Callable>>(&callee))
    {
        if(arguments.size() != (*function)->arity())
            errorHandler.report(interpret::Error{expression.bracket, std::format("unexpected number of arguments, expected number: {}, got: {}", (*function)->arity(), arguments.size())});
        else
            return (*function)->call(*this, arguments);
    }
    else
        errorHandler.report(interpret::Error{expression.bracket, std::format("can't call type: '{}', can only call classes and functions", anyTypeToString(callee))});

    return std::any{};
}

std::any interpret::Interpreter::visitGet(ast::Get& expression)
{
    std::any object = evaluate(*expression.object);
    if(std::shared_ptr<InterpreterInstance>* instance = std::any_cast<std::shared_ptr<InterpreterInstance>>(&object))
        return (*instance)->get(std::get<std::string>(expression.name.data));

    errorHandler.report(interpret::Error{expression.name, "only instances have properties"});

    return std::any{};
}

std::any interpret::Interpreter::visitSet(ast::Set& expression)
{
    std::any object = evaluate(*expression.object);

    if(std::shared_ptr<InterpreterInstance>* instance = std::any_cast<std::shared_ptr<InterpreterInstance>>(&object))
        return (*instance)->set(std::get<std::string>(expression.name.data), evaluate(*expression.value));

    errorHandler.report(interpret::Error{expression.name, "only instances have fields"});

    return std::any{};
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
    std::expected<void, interpret::Error> result = symbols->define(statement.name, (statement.initalizer) ? evaluate(*statement.initalizer) : std::any{});

    if(!result.has_value())
        errorHandler.report(result.error());

    return std::any{};
}

std::any interpret::Interpreter::visitBlockStatement(ast::BlockStatement& statement)
{
    executeBlock(statement.statements, std::make_shared<Environment>(symbols));

    return std::any{};
}

std::any interpret::Interpreter::visitIfStatement(ast::IfStatement& statement)
{
    for(auto& [condition, thenBranch] : statement.ifStatements)
    {
        if(isTruthful(evaluate(*condition)))
        {
            execute(*thenBranch);
            return std::any{};
        }
    }

    if(statement.elseBranch)
        execute(*statement.elseBranch);

    return std::any{};
}

std::any interpret::Interpreter::visitWhileStatement(ast::WhileStatement& statement)
{
    while(isTruthful(evaluate(*statement.condition)))
    {
        try
        {
            execute(*statement.body);
        }
        catch(Break&)
        {
            break;
        }
        catch(Continue&)
        {
            if(statement.hasIncrement)
            {
                ast::BlockStatement* block = dynamic_cast<ast::BlockStatement*>(statement.body.get());
                execute(*block->statements[block->statements.size() - 1]);
            }
            continue;
        }
    }

    return std::any{};
}

std::any interpret::Interpreter::visitBreakStatement(ast::BreakStatement&)
{
    throw Break{};
}

std::any interpret::Interpreter::visitContinueStatement(ast::ContinueStatement&)
{
    throw Continue{};
}

std::any interpret::Interpreter::visitFunctionStatement(ast::FunctionStatement& statement)
{
    std::expected<void, interpret::Error> result = symbols->define(statement.name, std::shared_ptr<interpret::Callable>{new InterpreterFunction{statement, symbols->closureClone(symbols)}});

    if(!result.has_value())
        errorHandler.report(result.error());

    return std::any{};
}

std::any interpret::Interpreter::visitReturnStatement(ast::ReturnStatement& statement)
{
    throw Return{(statement.value) ? evaluate(*statement.value) : std::any{}};

    return std::any{};
}

std::any interpret::Interpreter::visitClassStatement(ast::ClassStatement& statement)
{
    std::expected<void, interpret::Error> result = symbols->define(statement.name, std::shared_ptr<interpret::Callable>(nullptr));

    if(!result.has_value())
        errorHandler.report(result.error());

    std::shared_ptr<InterpreterClass> newClass = std::make_shared<InterpreterClass>(std::get<std::string>(statement.name.data), std::move(statement.methods));
    newClass->setSelf(newClass);

    symbols->assign(statement.name, std::shared_ptr<interpret::Callable>{std::move(newClass)});

    return std::any{};
}

bool interpret::Interpreter::assertNumberOperands(tokens::Token operation, const std::any& left, const std::any& right)
{
    if(std::any_cast<tokens::NumberType>(&left) && std::any_cast<tokens::NumberType>(&right))
        return true;

    errorHandler.report(interpret::Error{operation, std::format("unsupported operand types for {}: '{}' and '{}'", operation.type, anyTypeToString(left), anyTypeToString(right))});

    return false;
}

void interpret::Interpreter::executeBlock(std::vector<std::unique_ptr<ast::Statement>>& statements, std::shared_ptr<interpret::Environment> environment)
{
    std::shared_ptr<interpret::Environment> previous = symbols;

    symbols = environment;

    try
    {
        interpret(statements);
    }
    catch(std::exception&)
    {
        symbols = previous;
        throw;
    }

    symbols = previous;
}
