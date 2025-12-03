#include <iostream>
#include <print>
#include <fstream>
#include <sstream>
#include <cstring>

#include "lexer.h"
#include "ast_nodes.h"
#include "parser.h"
#include "interpreter.h"

namespace
{
    class ErrorHandler : public parser::ErrorHandler, public interpret::ErrorHandler
    {
        public:
        ErrorHandler() = default;

        ErrorHandler(const ErrorHandler& copyFrom) = delete;
        ErrorHandler& operator=(const ErrorHandler& copyFrom) = delete;

        ErrorHandler(ErrorHandler&& moveFrom) = default;
        ErrorHandler& operator=(ErrorHandler&& moveFrom) = default;

        ~ErrorHandler() override = default;

        void report(const parser::Error& error) override
        {
            std::println(std::cerr, "Error: {}, token: {}, on line: {}", error.message, error.token.type, error.token.line);
        }

        void report(const lexer::Error& error) override
        {
            std::println(std::cerr, "Error: {} on line: {}", error.message, error.line);
        }

        void report(const interpret::Error& error) override
        {
            throw std::runtime_error{std::format("Runtime error: {} on line: {}", error.message, error.token.line)};
        }
    };

    void evaluateString(std::istream& iterator)
    {
        static ErrorHandler errorHandler{};
        static interpret::Interpreter interpreter{errorHandler};
        lexer::Tokenizer iter{iterator};

        std::vector<std::unique_ptr<ast::Statement>> expression = parser::parse(iter, errorHandler);

        try
        {
            interpreter.interpret(expression);
        }
        catch(std::runtime_error& error)
        {
            std::println(std::cerr, "{}", error.what());
        }
    }

    void runFile(const char* fileName)
    {
        std::ifstream file{fileName, std::ios::in};

        if(!file.is_open())
        {
            std::println(std::cerr, "Failed to open file, file name: {}, error: {}", fileName, std::strerror(errno));
            std::exit(66);
        }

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
