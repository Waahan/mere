#include "lexer.h"

#include <iostream>
#include <print>
#include <fstream>
#include <sstream>

namespace
{
    void evaluateString(std::istream& iterator)
    {
        lexer::Tokenizer iter{iterator};

        while(true)
        {
            if(iter.getCurrentToken().has_value())
            {
                std::println("{}", iter.getCurrentToken().value());

                if(iter.getCurrentToken().value().type == tokens::TokenType::EndOfFile)
                    break;
            }
            else
                std::println("{}", iter.getCurrentToken().error().message);

            iter.nextToken();
        }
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
