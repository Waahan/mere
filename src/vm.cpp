#include "vm.h"

#include <chrono>

//#define DEBUG_TRACE_EXECUTION
#include "disassembler.h"

namespace
{
    bool isFalsey(Value value)
    {
        return value.isNull() || (value.isBool() && !value.asBool());
    }

    Value time(uint8_t, Value*, VM&)
    {
        return Value{static_cast<NumberType>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count())};
    }
}

VM::VM()
{
    defineNativeFunction("time", time, 0);
}

void VM::defineNativeFunction(std::string_view name, NativeFunction function, uint8_t arity)
{
    Object* newFunction = reinterpret_cast<Object*>(new ObjectNativeFunction{arity, function});
    registerObject(newFunction);

    globalVariables.insert(*internString(new ObjectString{name}).asString(), Value{newFunction});
}

Value VM::callFunction(std::string_view name, Vector<Value>&& arguments)
{
    ObjectString* nameString = internString(new ObjectString{name}).asString();
    if(!globalVariables.contains(*nameString))
        return Value{};

    Value function = globalVariables[*nameString];
    stack.push(function);

    for(Value& argument : arguments)
    {
        if(argument.isObject())
            addObject(argument);

        stack.push(argument);
    }

    call(function.asFunction(), arguments.size());

    run();

    return *(stack.top() + arguments.size());
}

InterpretResult VM::interpret(Chunk&& newChunk)
{
    stack.reset();
    frameCount = 0;
    nativeFunctionError = false;

    ObjectFunction* function = new ObjectFunction{std::move(newChunk)};
    registerObject(reinterpret_cast<Object*>(function));

    stack.push(Value{reinterpret_cast<Object*>(function)});
    call(function, 0);

    for(Value& value : frames[frameCount - 1].function->getChunk().getConstants())
    {
        if(value.isObject())
            addObject(value);
    }

    return run();
}

void VM::runtimeError(std::string errorMessage)
{
    std::println(std::cerr, "{}", errorMessage);

    std::println("Traceback:");
    for(int frameIndex = frameCount - 1; frameIndex >= 0; frameIndex--)
    {
        CallFrame& frame = frames[frameIndex];
        const ObjectString* name = frame.function->getNameString();
        uint32_t line = frame.function->getChunk().getLine(frame.instructionPointer - frame.function->getChunk().getCode().begin());

        std::println(std::cerr, "line {} in {}", line, name ? name->cstring() : "script");
    }
}

Value VM::internString(ObjectString* newString)
{
    if(stringsTable.contains(*newString) && stringsTable[*newString]->cstring() != newString->cstring())
    {
        Object* oldObject = reinterpret_cast<Object*>(newString);
        newString = stringsTable[*newString];
        freeObject(oldObject);
    }
    else if(!stringsTable.contains(*newString))
    {
        registerObject(reinterpret_cast<Object*>(newString));
        stringsTable.insert(*newString, newString);
    }

    return Value{reinterpret_cast<Object*>(newString)};
}

bool VM::call(ObjectFunction* function, uint8_t argumentCount)
{
    if(argumentCount != function->getArity())
    {
        runtimeError(std::format("{}() expected {} arguments got {}", function->getNameString() ? function->getNameString()->cstring() : "script", function->getArity(), argumentCount));
        return false;
    }

    if(frameCount == FRAMES_MAX)
    {
        runtimeError("Stack overflow.");
        return false;
    }

    CallFrame& newFrame = frames[frameCount++];
    newFrame.function = function;
    newFrame.instructionPointer = newFrame.function->getChunk().getCode().begin();
    newFrame.slots = stack.top() - argumentCount - 1;

    return true;
}

bool VM::callValue(Value callee, uint8_t argumentCount)
{
    if(callee.isObject())
    {
        switch(callee.getObjectType())
        {
            case ObjectType::Function:
                return call(callee.asFunction(), argumentCount);

            case ObjectType::NativeFunction:
            {
                ObjectNativeFunction* nativeFunction = callee.asNativeFunction();
                if(nativeFunction->getArity() != argumentCount)
                {
                    runtimeError(std::format("{} expected {} arguments got {}", nativeFunction->getName(), nativeFunction->getArity(), argumentCount));
                    return false;
                }

                Value result = nativeFunction->getFunction()(argumentCount, stack.top() - argumentCount, *this);

                if(nativeFunctionError)
                    return false;

                stack.setTop(stack.top() - argumentCount - 1);
                stack.push(result);

                return true;
            }

            default:
                break;
        }
    }

    runtimeError("Can only call functions and classes");

    return false;
}

InterpretResult VM::run()
{
#ifdef DEBUG_TRACE_EXECUTION
    std::println("=== VM Trace Begin ===");
#endif

    CallFrame* frame = &frames[frameCount - 1];

    while(true)
    {
#ifdef DEBUG_TRACE_EXECUTION
        std::print("          ");
        for(Value value : stack)
            std::print("[ {} ]", valueString(value));
        std::println();

        disassembleInstruction(frame->function->getChunk(), frame->instructionPointer - frame->function->getChunk().getCode().begin());
#endif
        switch(static_cast<Opcode>(*frame->instructionPointer++))
        {
            case Opcode::CONSTANT:
            {
                uint8_t index = *frame->instructionPointer++;

                Value newValue = frame->function->getChunk().getConstants()[index];

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_LONG:
            {
                uint32_t index = little_to_native(static_cast<uint32_t>(frame->instructionPointer[0] | (frame->instructionPointer[1] << 8) | (frame->instructionPointer[2] << 16)));
                frame->instructionPointer += 3;

                Value newValue = frame->function->getChunk().getConstants()[index];

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_NULL:
                stack.push(Value{});
                break;

            case Opcode::CONSTANT_TRUE:
                stack.push(Value{true});
                break;

            case Opcode::CONSTANT_FALSE:
                stack.push(Value{false});
                break;

            case Opcode::POP:
                stack.pop();
                break;

            case Opcode::DEFINE_GLOBAL:
                globalVariables.insert(*getGlobalVariableName(frame), stack.peek(0));
                frame->instructionPointer++;
                stack.pop();
                break;

            case Opcode::GET_GLOBAL:
            {
                ObjectString* variableName = getGlobalVariableName(frame);
                frame->instructionPointer++;

                if(!globalVariables.contains(*variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()));
                    return InterpretResult::Error;
                }

                stack.push(globalVariables[*variableName]);
                break;
            }

            case Opcode::SET_GLOBAL:
            {
                ObjectString* variableName = getGlobalVariableName(frame);
                frame->instructionPointer++;

                if(!globalVariables.contains(*variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()));
                    return InterpretResult::Error;
                }

                globalVariables[*variableName] = stack.peek(0);
                break;
            }

            case Opcode::GET_LOCAL:
            {
                uint8_t variableSlot = *frame->instructionPointer++;

                stack.push(frame->slots[variableSlot]);
                break;
            }

            case Opcode::SET_LOCAL:
            {
                uint8_t variableSlot = *frame->instructionPointer++;

                frame->slots[variableSlot] = stack.peek(0);
                break;
            }

            case Opcode::EQUAL:
            {
                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1] == b;
                break;
            }

            case Opcode::NOT_EQUAL:
            {
                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1] != b;
                break;
            }

            case Opcode::GREATER:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't compare with > '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() > b.asNumber();
                break;
            }

            case Opcode::GREATER_EQUAL:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't compare with >= '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() >= b.asNumber();
                break;
            }

            case Opcode::LESS:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't compare with < '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() < b.asNumber();
                break;
            }

            case Opcode::LESS_EQUAL:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't compare with <= '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() <= b.asNumber();
                break;
            }

            case Opcode::ADD:
            {
                if(stack.peek(0).isNumber() && stack.peek(1).isNumber())
                {
                    Value b = stack.pop();
                    stack.top()[-1] = stack.top()[-1].asNumber() + b.asNumber();
                }
                else if(stack.peek(0).isString() && stack.peek(1).isString())
                {
                    ObjectString* b = stack.pop().asString();
                    ObjectString* a = stack.pop().asString();

                    size_t newSize = a->getSize() + b->getSize();
                    char* newCharacters = new char[newSize + 1];
                    std::memcpy(newCharacters, a->cstring(), a->getSize());
                    std::memcpy(newCharacters + a->getSize(), b->cstring(), b->getSize());
                    newCharacters[newSize] = '\0';

                    stack.push(internString(new ObjectString{newSize, newCharacters}));
                }
                else
                {
                    runtimeError(std::format("Error: can't add '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                break;
            }

            case Opcode::SUBTRACT:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't subtract '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() - b.asNumber();
                break;
            }

            case Opcode::MULTIPLY:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't multiply '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() * b.asNumber();
                break;
            }

            case Opcode::DIVIDE:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't divide '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())));
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() / b.asNumber();
                break;
            }

            case Opcode::NEGATE:
                if(!stack.peek(0).isNumber())
                {
                    runtimeError(std::format("Error: can't negate '{}'", valueTypeString(stack.peek(0).getType())));
                    return InterpretResult::Error;
                }

                stack.top()[-1] = -stack.top()[-1].asNumber();
                break;

            case Opcode::NOT:
                stack.top()[-1] = Value{isFalsey(stack.top()[-1])};
                break;

            case Opcode::JUMP:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(frame->instructionPointer[0] | (frame->instructionPointer[1] << 8)));
                frame->instructionPointer += 2;

                frame->instructionPointer += offset;
                break;
            }

            case Opcode::JUMP_IF_FALSE:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(frame->instructionPointer[0] | (frame->instructionPointer[1] << 8)));
                frame->instructionPointer += 2;

                if(isFalsey(stack.peek(0)))
                    frame->instructionPointer += offset;
                break;
            }

            case Opcode::LOOP:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(frame->instructionPointer[0] | (frame->instructionPointer[1] << 8)));
                frame->instructionPointer += 2;

                frame->instructionPointer -= offset;
                break;
            }

            case Opcode::CALL:
            {
                uint8_t argumentCount = *frame->instructionPointer++;

                if(!callValue(stack.peek(argumentCount), argumentCount))
                    return InterpretResult::Error;
                frame = &frames[frameCount - 1];
                break;
            }

            case Opcode::PRINT:
                std::println("{}", valueString(stack.pop()));
                break;

            case Opcode::RETURN:
            {
                Value result = stack.pop();

                frameCount--;

                if(frameCount == 0)
                {
                    stack.pop();
                    return InterpretResult::Ok;
                }

                stack.setTop(frame->slots);
                stack.push(result);

                frame = &frames[frameCount - 1];
                break;
            }
        }
    }
}
