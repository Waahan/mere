#pragma once

#include "chunk.h"

#include "object.h"

enum class InterpretResult
{
    Ok,
    Error
};

template<size_t STACK_MAX>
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
    void setTop(Value* newTop) { stackTop = newTop; }

    Value* begin() { return stack; }
    Value* top() { return stackTop; }
    Value* end() { return stackTop; }

    size_t size() const { return stackTop - stack; }

    private:
    Value stack[STACK_MAX];
    Value* stackTop;
};

struct CallFrame
{
    ObjectFunction* function;
    uint8_t* instructionPointer;
    Value* slots;
};

class VM
{
    public:
    VM();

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
    void defineNativeFunction(std::string_view name, NativeFunction function, uint8_t arity);
    void functionRuntimeError(std::string errorMessage)
    {
        nativeFunctionError = true;
        runtimeError(errorMessage);
    }
    Value callFunction(std::string_view name, Vector<Value>&& arguments);
    Value getVariable(std::string_view name)
    {
        ObjectString* nameString = internString(new ObjectString{name}).asString();
        if(!globalVariables.contains(*nameString))
            return Value{};

        return globalVariables[*nameString];
    }
    void setVariable(std::string_view name, Value&& value)
    {
        if(value.isObject())
            addObject(value);

        globalVariables.insert(*internString(new ObjectString{name}).asString(), value);
    }

    private:
    void runtimeError(std::string errorMessage);
    InterpretResult run();

    void addObject(Value& newValue)
    {
        switch(newValue.getObjectType())
        {
            case ObjectType::String:
                newValue = internString(newValue.asString());
                break;

            case ObjectType::Function:
                newValue.asFunction()->setNameString(internString(newValue.asFunction()->getNameString()).asString());
                for(Value& value : newValue.asFunction()->getChunk().getConstants())
                {
                    if(value.isObject())
                        addObject(value);
                }
                [[fallthrough]];
            default:
                registerObject(newValue.asObject());
                break;
        }
    }

    ObjectString* getGlobalVariableName(CallFrame* frame)
    {
        uint8_t globalNameIndex = *frame->instructionPointer;
        Value& variableName = frame->function->getChunk().getConstants()[globalNameIndex];
        variableName = internString(variableName.asString());

        return variableName.asString();
    }

    bool call(ObjectFunction* function, uint8_t argumentCount);
    bool callValue(Value callee, uint8_t argumentCount);

    static constexpr const size_t FRAMES_MAX = 64;
    CallFrame frames[FRAMES_MAX];
    size_t frameCount = 0;

    StaticStack<std::numeric_limits<uint8_t>::max() * FRAMES_MAX> stack;

    bool nativeFunctionError = false;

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
