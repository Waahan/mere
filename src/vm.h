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

    Value& operator[](size_t index)
    {
        debug_assert(index < STACK_MAX, "Index for stack out of range");
        return stack[index];
    }

    void push(Value value)
    {
        debug_assert(size() < STACK_MAX, "Stack overflow");

        *stackTop = value;
        stackTop++;
    }

    Value pop()
    {
        debug_assert(size() > 0, "Stack underflow");

        stackTop--;
        return *stackTop;
    }

    Value peek(size_t distance)
    {
        debug_assert((-1 - distance) >= -size(), "Can't peek past end of array");

        return stackTop[-1 - distance];
    }

    void reset() { stackTop = stack; }

    Value* begin() { return stack; }
    Value* top() { return stackTop; }
    Value* end() { return stackTop; }

    size_t size() const { return stackTop - stack; }

    static constexpr const size_t STACK_MAX = 256;

    private:
    Value stack[STACK_MAX];
    Value* stackTop;
};

class VM
{
    public:
    VM() = default;

    VM(const VM& copyFrom) = delete;
    VM& operator=(const VM& copyFrom) = delete;

    VM(VM&& moveFrom) = default;
    VM& operator=(VM&& moveFrom) = default;

    ~VM()
    {
        Object* currentObject = firstObject;
        while(currentObject)
        {
            Object* nextObject = currentObject->next;
            freeObject(currentObject);
            currentObject = nextObject;
        }
    }

    InterpretResult interpret(Chunk&& newChunk);

    private:
    void runtimeError(std::string errorMessage, uint8_t* instructionPointer);
    InterpretResult run();

    void addObject(Value& newValue)
    {
        if(newValue.isString())
            newValue = internString(newValue.asString());
        else
            registerObject(newValue.asObject());
    }

    ObjectString* getGlobalVariableName(uint8_t* instructionPointer)
    {
        uint8_t globalNameIndex = *instructionPointer;
        Value& variableName = currentChunk.getConstants()[globalNameIndex];
        variableName = internString(variableName.asString());

        return variableName.asString();
    }

    Chunk currentChunk;
    StaticStack stack;

    unordered_map<ObjectString, Value> globalVariables;

    unordered_map<ObjectString, ObjectString*> stringsTable;
    Value internString(ObjectString* newString);

    Object* firstObject = nullptr;
    void registerObject(Object* newObject)
    {
        newObject->next = firstObject;
        firstObject = newObject;
    }
};
