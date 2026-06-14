#pragma once

#include "chunk.h"

enum class InterpretResult
{
    Ok,
    Error
};

class StaticStack
{
    public:
    StaticStack() : stackTop{stack} {}

    void push(ValueType value)
    {
        debug_assert(size() < STACK_MAX, "Stack overflow");

        *stackTop = value;
        stackTop++;
    }

    ValueType pop()
    {
        debug_assert(size() > 0, "Stack underflow");

        stackTop--;
        return *stackTop;
    }

    void reset() { stackTop = stack; }

    ValueType* begin() { return stack; }
    ValueType* top() { return stackTop; }
    ValueType* end() { return stackTop; }

    size_t size() const { return stackTop - stack; }

    static constexpr const size_t STACK_MAX = 256;

    private:
    ValueType stack[STACK_MAX];
    ValueType* stackTop;
};

class VM
{
    public:
    VM() = default;

    VM(const VM& copyFrom) = delete;
    VM& operator=(const VM& copyFrom) = delete;

    VM(VM&& moveFrom) = default;
    VM& operator=(VM&& moveFrom) = default;

    ~VM() = default;

    InterpretResult interpret(Chunk&& newChunk);

    private:
    InterpretResult run();

    Chunk currentChunk;
    StaticStack stack;
};
