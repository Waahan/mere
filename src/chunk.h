#pragma once

#include <stdint.h>

#include "error.h"
#include "vector.h"
#include "endian_conversion.h"
#include "value.h"

enum class Opcode : uint8_t
{
    CONSTANT,
    CONSTANT_LONG,
    CONSTANT_NULL,
    CONSTANT_TRUE,
    CONSTANT_FALSE,
    POP,
    DUPLICATE,
    DEFINE_GLOBAL,
    GET_GLOBAL,
    SET_GLOBAL,
    GET_LOCAL,
    SET_LOCAL,
    GET_UPVALUE,
    SET_UPVALUE,
    EQUAL,
    NOT_EQUAL,
    GREATER,
    GREATER_EQUAL,
    LESS,
    LESS_EQUAL,
    ADD,
    SUBTRACT,
    MULTIPLY,
    DIVIDE,
    NEGATE,
    NOT,
    JUMP,
    JUMP_IF_FALSE,
    LOOP,
    CALL,
    INVOKE,
    SUPER_INVOKE,
    CLOSURE,
    CLOSE_UPVALUE,
    CLASS,
    INHERIT,
    GET_PROPERTY,
    SET_PROPERTY,
    GET_SUPER,
    METHOD,
    PRINT,
    RETURN
};

struct LineChunk
{
    size_t offset;
    uint32_t line;
};

// Multi byte sequences are in little endian
class Chunk
{
    public:
    Chunk() = default;

    Chunk(const Chunk& copyFrom) = delete;
    Chunk& operator=(const Chunk& copyFrom) = delete;

    Chunk(Chunk&& moveFrom) = default;
    Chunk& operator=(Chunk&& moveFrom) = default;

    ~Chunk() = default;

    void writeConstantIndex(size_t index, uint32_t line)
    {
        if(index < 256)
        {
            writeCode(Opcode::CONSTANT, line);
            writeCode(index, line);
        }
        else
        {
            release_assert(index <= 16777216, "Error too many constants added to chunk, limit of 16777215");

            writeCode(Opcode::CONSTANT_LONG, line);

            uint32_t indexBytes = native_to_little(static_cast<uint32_t>(index));

            uint8_t* bytes = reinterpret_cast<uint8_t*>(&indexBytes);
            writeCode(bytes[0], line);
            writeCode(bytes[1], line);
            writeCode(bytes[2], line);
        }
    }

    size_t addConstant(Value value)
    {
        constants.push_back(value);
        return constants.size() - 1;
    }

    size_t writeConstant(Value value, uint32_t line)
    {
        constants.push_back(value);
        writeConstantIndex(constants.size() - 1, line);

        return constants.size() - 1;
    }

    void writeCode(uint8_t data, uint32_t line)
    {
        code.push_back(data);

        if(lines.size() == 0)
            lines.push_back(LineChunk{code.size() - 1, line});
        else if(!(lines[currentLine].line == line))
        {
            lines.push_back(LineChunk{code.size() - 1, line});
            currentLine++;
        }
        else
            lines[currentLine].offset = code.size() - 1;
    }

    void writeCode(Opcode data, uint32_t line)
    {
        writeCode(static_cast<uint8_t>(data), line);
    }

    const Vector<uint8_t>& getCode() const { return code; }
    Vector<uint8_t>& getCode() { return code; }

    const Vector<Value>& getConstants() const { return constants; }
    Vector<Value>& getConstants() { return constants; }

    uint32_t getLine(size_t offset) const
    {
        for(size_t lineIndex = 0; lineIndex < lines.size(); lineIndex++)
        {
            if(offset <= lines[lineIndex].offset)
                return lines[lineIndex].line;
        }

        return 0;
    }

    private:
    Vector<Value> constants;
    Vector<uint8_t> code;

    size_t currentLine = 0;
    Vector<LineChunk> lines;
};
