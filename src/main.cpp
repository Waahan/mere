#include <iostream>
#include <print>
#include <fstream>
#include <sstream>

#include "lexer.h"
#include "ast_nodes.h"
#include "parser.h"
#include "interpreter.h"

namespace
{
    void evaluateString(std::istream& iterator)
    {
        lexer::Tokenizer iter{iterator};

        std::expected<std::unique_ptr<ast::Expression>, parser::Error> expression = parser::parse(iter);

        if(expression.has_value())
        {
            std::any result = Interpreter{[](tokens::Token token, std::string&& message){ std::println("Error: {} at line: {}", message, token.line); }}.evaluate(*expression.value());

            if(tokens::NumberType* number = std::any_cast<tokens::NumberType>(&result))
                std::println("{}", *number);
            else if(bool* boolean = std::any_cast<bool>(&result))
                std::println("{}", *boolean);
            else if(std::string* str = std::any_cast<std::string>(&result))
                std::println("{}", *str);
            else if(!result.has_value())
                std::println("null");
        }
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
