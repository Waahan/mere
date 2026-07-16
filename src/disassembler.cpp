#include "disassembler.h"

#include "object.h"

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
            constantIndex = little_to_native(chunk.getCode()[offset + 1] | (chunk.getCode()[offset + 2] << 8) | (chunk.getCode()[offset + 3] << 16));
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

    size_t byteInstruction(std::string_view name, const Chunk& chunk, size_t offset)
    {
        if(offset + 1 >= chunk.getCode().size())
        {
            std::println("error no index given");
            return offset + 1;
        }

        uint8_t slot = chunk.getCode()[offset + 1];
        std::println("{:<16} {:4}", name, slot);

        return offset + 2;
    }

    size_t jumpInstruction(std::string_view name, int sign, const Chunk& chunk, size_t offset)
    {
        if(offset + 2 >= chunk.getCode().size())
        {
            std::println("error no operand given for jump instruction");
            return offset + 1;
        }

        uint16_t jump = little_to_native(static_cast<uint16_t>(chunk.getCode()[offset + 1] | (chunk.getCode()[offset + 2] << 8)));

        std::println("{:<16} {:4} -> {}", name, offset, offset + 3 + sign * jump);

        return offset + 3;
    }

    size_t closureInstruction(std::string_view name, const Chunk& chunk, size_t offset)
    {
        offset++;

        if(offset + 1 >= chunk.getCode().size())
        {
            std::println("error no index given");
            return offset;
        }

        uint8_t constantIndex = chunk.getCode()[offset++];

        if(constantIndex > chunk.getConstants().size())
        {
            std::println("constant index outside of constant pool");
            return offset;
        }

        std::println("{:<16} {:4} {}", name, constantIndex, valueString(chunk.getConstants()[constantIndex]));

        if(!chunk.getConstants()[constantIndex].isFunction())
        {
            std::println("error {} operand must be a function", name);
            return offset;
        }

        const ObjectFunction* function = chunk.getConstants()[constantIndex].asFunction();
        for(size_t upvalueIndex = 0; upvalueIndex < function->getUpvalueCount(); upvalueIndex++)
        {
            if(offset + 2 >= chunk.getCode().size())
            {
                std::println("error malformed upvalue in {}", name);
                return offset;
            }

            bool isLocal = chunk.getCode()[offset++];
            uint8_t index = chunk.getCode()[offset++];

            std::println("{:04}    |                       {} {}", offset - 2, isLocal ? "local" : "upvalue", index);
        }

        return offset;
    }

    size_t invokeInstruction(std::string_view name, const Chunk& chunk, size_t offset)
    {
        if(offset + 2 >= chunk.getCode().size())
        {
            std::println("error {} requires two operands", name);
            return offset + 1;
        }

        uint8_t methodNameIndex = chunk.getCode()[offset + 1];
        uint8_t argumentCount = chunk.getCode()[offset + 2];

        if(methodNameIndex >= chunk.getConstants().size())
        {
            std::println("error {} is outside of constant pool range", methodNameIndex);
            return offset + 3;
        }

        std::println("{:<17}{:4} '{}'", std::format("{}({} args)", name, argumentCount), methodNameIndex, valueString(chunk.getConstants()[methodNameIndex]));

        return offset + 3;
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

    Opcode instruction = static_cast<Opcode>(chunk.getCode()[offset]);

    switch(instruction)
    {
        case Opcode::CONSTANT:
            return constantInstruction("OP_CONSTANT", chunk, offset, false);

        case Opcode::CONSTANT_LONG:
            return constantInstruction("OP_CONSTANT_LONG", chunk, offset, true);

        case Opcode::CONSTANT_NULL:
            return simpleInstruction("OP_NULL", offset);

        case Opcode::CONSTANT_TRUE:
            return simpleInstruction("OP_TRUE", offset);

        case Opcode::CONSTANT_FALSE:
            return simpleInstruction("OP_FALSE", offset);

        case Opcode::POP:
            return simpleInstruction("OP_POP", offset);

        case Opcode::DUPLICATE:
            return simpleInstruction("OP_DUPLICATE", offset);

        case Opcode::DEFINE_GLOBAL:
            return constantInstruction("OP_DEFINE_GLOBAL", chunk, offset, false);

        case Opcode::GET_GLOBAL:
            return constantInstruction("OP_GET_GLOBAL", chunk, offset, false);

        case Opcode::SET_GLOBAL:
            return constantInstruction("OP_SET_GLOBAL", chunk, offset, false);

        case Opcode::GET_LOCAL:
            return byteInstruction("OP_GET_LOCAL", chunk, offset);

        case Opcode::SET_LOCAL:
            return byteInstruction("OP_SET_LOCAL", chunk, offset);

        case Opcode::GET_UPVALUE:
            return byteInstruction("OP_GET_UPVALUE", chunk, offset);

        case Opcode::SET_UPVALUE:
            return byteInstruction("OP_SET_UPVALUE", chunk, offset);

        case Opcode::EQUAL:
            return simpleInstruction("OP_EQUAL", offset);

        case Opcode::NOT_EQUAL:
            return simpleInstruction("OP_NOT_EQUAL", offset);

        case Opcode::GREATER:
            return simpleInstruction("OP_GREATER", offset);

        case Opcode::GREATER_EQUAL:
            return simpleInstruction("OP_GREATER_EQUAL", offset);

        case Opcode::LESS:
            return simpleInstruction("OP_LESS", offset);

        case Opcode::LESS_EQUAL:
            return simpleInstruction("OP_LESS_EQUAL", offset);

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

        case Opcode::NOT:
            return simpleInstruction("OP_NOT", offset);

        case Opcode::JUMP:
            return jumpInstruction("OP_JUMP", 1, chunk, offset);

        case Opcode::JUMP_IF_FALSE:
            return jumpInstruction("OP_JUMP_IF_FALSE", 1, chunk, offset);

        case Opcode::LOOP:
            return jumpInstruction("OP_LOOP", -1, chunk, offset);

        case Opcode::CALL:
            return byteInstruction("OP_CALL", chunk, offset);

        case Opcode::INVOKE:
            return invokeInstruction("OP_INVOKE", chunk, offset);

        case Opcode::SUPER_INVOKE:
            return invokeInstruction("OP_SUPER_INVOKE", chunk, offset);

        case Opcode::CLOSURE:
            return closureInstruction("OP_CLOSURE", chunk, offset);

        case Opcode::CLOSE_UPVALUE:
            return simpleInstruction("OP_CLOSE_UPVALUE", offset);

        case Opcode::CLASS:
            return constantInstruction("OP_CLASS", chunk, offset, false);

        case Opcode::INHERIT:
            return simpleInstruction("OP_INHERIT", offset);

        case Opcode::GET_PROPERTY:
            return constantInstruction("OP_GET_PROPERTY", chunk, offset, false);

        case Opcode::SET_PROPERTY:
            return constantInstruction("OP_SET_PROPERTY", chunk, offset, false);

        case Opcode::GET_SUPER:
            return constantInstruction("OP_GET_SUPER", chunk, offset, false);

        case Opcode::METHOD:
            return constantInstruction("OP_METHOD", chunk, offset, false);

        case Opcode::PRINT:
            return simpleInstruction("OP_PRINT", offset);

        case Opcode::RETURN:
            return simpleInstruction("OP_RETURN", offset);
    }

    std::println("Unknown opcode: {}", static_cast<int>(instruction));
    return offset + 1;
}

void disassembleChunk(const Chunk& chunk)
{
    for(size_t offset = 0; offset < chunk.getCode().size();)
        offset = disassembleInstruction(chunk, offset);
}

void disassembleAll(const Chunk& chunk, std::string_view name)
{
    std::println("=== {} ===", name);
    std::println("-- Constant Pool");
    for(size_t constantIndex = 0; constantIndex < chunk.getConstants().size(); constantIndex++)
    {
        const Value& value = chunk.getConstants()[constantIndex];
        const std::string line = std::format("{:03}: '{}'", constantIndex, valueString(value));

        if(value.isFunction())
        {
            disassembleAll(value.asFunction()->getChunk(), line);
            std::println("=== End '{}' === ", line);
        }
        else
            std::println("{}", line);
    }

    std::println("-- Code");
    disassembleChunk(chunk);
}
