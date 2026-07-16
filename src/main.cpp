#include <fstream>
#include <sstream>

#include "scanner.h"
#include "compiler.h"
#include "disassembler.h"
#include "vm.h"

namespace
{
    void interpretString(std::string&& program)
    {
        Scanner scanner{std::move(program)};
        std::println("=== Tokenization ===");
        outputTokens(scanner);

        Chunk chunk = compile(std::move(scanner));
        disassembleAll(chunk, "Bytecode");

        std::println("=== Output ===");
        static VM vm;
        vm.interpret(std::move(chunk));
    }

    std::string getStringFromFile(const char* fileName)
    {
        std::ifstream file{fileName, std::ios::in};

        if(!file.is_open())
        {
            std::println(std::cerr, "Failed to open file, file name: {}, error: {}", fileName, std::strerror(errno));
            std::exit(66);
        }

        std::ostringstream intermediate;
        intermediate << file.rdbuf();

        return intermediate.str();
    }

    void readEvaluatePrintLoop()
    {
        while(true)
        {
            std::string line;

            std::print("> ");
            std::getline(std::cin, line);

            if (line == "exit")
                return;

            interpretString(std::move(line));
        }
    }
}

int main(int numberOfArguments, char** arguments)
{
    if(numberOfArguments > 2)
    {
        std::println(std::cerr, "Error, incorrect number of arguments supplied.");
        std::println(std::cerr, "Usage: mere [file]");
        return 64;
    }
    else if(numberOfArguments == 2)
        interpretString(getStringFromFile(arguments[1]));
    else
        readEvaluatePrintLoop();

    return 0;
}
