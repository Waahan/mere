#include "disassembler.h"

namespace
{
    size_t simpleInstruction(std::string_view name, size_t offset)
    {
        std::println("{}", name);
        return offset + 1;
    }

    size_t constantInstruction(std::string_view name, const Chunk& chunk, size_t offset, bool isLong)
    {
        if(offset + 1 >= chunk.getCode().size() || (isLong && offset + 3 >= chunk.getCode().size()))
        {
            std::println("error '{}' not provided an index", name);
            return offset + 1;
        }

        uint32_t constantIndex = 0;
        if(isLong)
        {
            constantIndex = bytes_to_uint24(&chunk.getCode()[offset + 1], chunk.getEndian());
            offset += 2;
        }
        else
            constantIndex = chunk.getCode()[offset + 1];


        if(constantIndex < chunk.getConstants().size())
            std::println("{:<16} {:4} '{}'", name, constantIndex, valueString(chunk.getConstants()[constantIndex]));
        else
            std::println("error constant index '{}' is outside the constant pool range 0..{}", constantIndex, chunk.getConstants().size());

        return offset + 2;
    }
}

size_t disassembleInstruction(const Chunk& chunk, size_t offset)
{
    debug_assert(offset < chunk.getCode().size(), std::format("offset '{}' is outside of chunk size '{}'", offset, chunk.getCode().size()));

    std::print("{:04} ", offset);

    if(offset > 0 && chunk.getLine(offset - 1) == chunk.getLine(offset))
        std::print("   | ");
    else
        std::print("{:4} ", chunk.getLine(offset));

    switch(Opcode instruction = static_cast<Opcode>(chunk.getCode()[offset]); instruction)
    {
        case Opcode::CONSTANT:
            return constantInstruction("OP_CONSTANT", chunk, offset, false);

        case Opcode::CONSTANT_LONG:
            return constantInstruction("OP_CONSTANT_LONG", chunk, offset, true);

        case Opcode::ADD:
            return simpleInstruction("OP_ADD", offset);

        case Opcode::SUBTRACT:
            return simpleInstruction("OP_SUBTRACT", offset);

        case Opcode::MULTIPLY:
            return simpleInstruction("OP_MULTIPLY", offset);

        case Opcode::DIVIDE:
            return simpleInstruction("OP_DIVIDE", offset);

        case Opcode::NEGATE:
            return simpleInstruction("OP_NEGATE", offset);

        case Opcode::RETURN:
            return simpleInstruction("OP_RETURN", offset);

        default:
            std::println("Unknown opcode {}", static_cast<int>(instruction));
            return offset + 1;
    }
}

void disassembleChunk(const Chunk& chunk, std::string_view name)
{
    std::println("=== {} ===", name);

    for(size_t offset = 0; offset < chunk.getCode().size();)
    {
        offset = disassembleInstruction(chunk, offset);
    }
}
