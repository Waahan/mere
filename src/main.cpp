#include <iostream>
#include <print>
#include <fstream>
#include <sstream>

#include "lexer.h"
#include "ast_nodes.h"
#include "parser.h"

namespace
{
    class ASTPrinter : public ast::Visitor
    {
        public:
        std::string print(std::unique_ptr<ast::Expression>& expression)
        {
            return std::any_cast<std::string>(expression->accept(*this));
        }

        std::any visitLiteral(ast::Literal& expression) override
        {
            return std::format("Literal: {}", expression.value);
        }

        std::any visitGrouping(ast::Grouping& expression) override
        {
            return std::format("(Grouping: {})", print(expression.expression));
        }

        std::any visitUnary(ast::Unary& expression) override
        {
            return std::format("(Unary: {}, {})", expression.operation, print(expression.right));
        }

        std::any visitBinary(ast::Binary& expression) override
        {
            return std::format("(Binary: {}, {}, {})", expression.operation, print(expression.left), print(expression.right));
        }
    };

    void evaluateString(std::istream& iterator)
    {
        lexer::Tokenizer iter{iterator};

        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = parser::parse(iter);

        if(expression.has_value())
            std::println("{}", ASTPrinter{}.print(expression.value()));
        else
            std::println("{}", expression.error().message);
    }

    void runFile(const char* fileName)
    {
        std::ifstream file{fileName, std::ios::in};

        if(!file.is_open())
            std::println(std::cerr, "Failed to open file, file name: {}", fileName);

        evaluateString(file);
    }

    void readEvaluatePrintLoop()
    {
        std::string line;

        while(true)
        {
            std::print("> ");
            std::getline(std::cin, line);

            if (line == "exit")
                return;

            std::istringstream stream{line};
            evaluateString(stream);
        }
    }
} //namespace

int main(int numberOfArguments, char** arguments)
{
    if(numberOfArguments > 2)
    {
        std::println(std::cerr, "Error, incorrect number of arguments supplied.");
        std::println(std::cerr, "Usage: mere [file]");
        return 64;
    }
    else if(numberOfArguments == 2)
        runFile(arguments[1]);
    else
        readEvaluatePrintLoop();

    return 0;
}
