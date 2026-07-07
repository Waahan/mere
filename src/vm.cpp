#include "vm.h"

#define DEBUG_TRACE_EXECUTION
#include "disassembler.h"

namespace
{
    bool isFalsey(Value value)
    {
        return value.isNull() || (value.isBool() && !value.asBool());
    }
}

InterpretResult VM::interpret(Chunk&& newChunk)
{
    currentChunk = std::move(newChunk);
    stack.reset();

    for(Value& value : currentChunk.getConstants())
    {
        if(value.isObject())
            addObject(value);
    }

    return run();
}

void VM::runtimeError(std::string errorMessage, uint8_t* instructionPointer)
{
    std::println(std::cerr, "{}", errorMessage);
    std::println(std::cerr, "On line {}", currentChunk.getLine(instructionPointer - currentChunk.getCode().begin() - 1));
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

InterpretResult VM::run()
{
#ifdef DEBUG_TRACE_EXECUTION
    std::println("=== VM Trace Begin ===");
#endif

    uint8_t* instructionPointer = currentChunk.getCode().begin();

    while(true)
    {
#ifdef DEBUG_TRACE_EXECUTION
        std::print("          ");
        for(Value value : stack)
            std::print("[ {} ]", valueString(value));
        std::println();

        disassembleInstruction(currentChunk, instructionPointer - currentChunk.getCode().begin());
#endif
        switch(static_cast<Opcode>(*instructionPointer++))
        {
            case Opcode::CONSTANT:
            {
                uint8_t index = *instructionPointer++;

                Value newValue = currentChunk.getConstants()[index];

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_LONG:
            {
                uint32_t index = little_to_native(static_cast<uint32_t>(instructionPointer[0] | (instructionPointer[1] << 8) | (instructionPointer[2] << 16)));
                instructionPointer += 3;

                Value newValue = currentChunk.getConstants()[index];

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
                globalVariables.insert(*getGlobalVariableName(instructionPointer), stack.peek(0));
                instructionPointer++;
                stack.pop();
                break;

            case Opcode::GET_GLOBAL:
            {
                ObjectString* variableName = getGlobalVariableName(instructionPointer);
                instructionPointer++;

                if(!globalVariables.contains(*variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()), instructionPointer);
                    return InterpretResult::Error;
                }

                stack.push(globalVariables[*variableName]);
                break;
            }

            case Opcode::SET_GLOBAL:
            {
                ObjectString* variableName = getGlobalVariableName(instructionPointer);
                instructionPointer++;

                if(!globalVariables.contains(*variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()), instructionPointer);
                    return InterpretResult::Error;
                }

                globalVariables[*variableName] = stack.peek(0);
                break;
            }

            case Opcode::GET_LOCAL:
            {
                uint8_t variableSlot = *instructionPointer++;

                stack.push(stack[variableSlot]);
                break;
            }

            case Opcode::SET_LOCAL:
            {
                uint8_t variableSlot = *instructionPointer++;

                stack[variableSlot] = stack.peek(0);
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
                    runtimeError(std::format("Error: can't compare with > '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't compare with >= '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't compare with < '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't compare with <= '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't add '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
                    return InterpretResult::Error;
                }

                break;
            }

            case Opcode::SUBTRACT:
            {
                if(!stack.peek(0).isNumber() || !stack.peek(1).isNumber())
                {
                    runtimeError(std::format("Error: can't subtract '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't multiply '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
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
                    runtimeError(std::format("Error: can't divide '{}' and '{}'", valueTypeString(stack.peek(0).getType()), valueTypeString(stack.peek(1).getType())), instructionPointer);
                    return InterpretResult::Error;
                }

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1].asNumber() / b.asNumber();
                break;
            }

            case Opcode::NEGATE:
                if(!stack.peek(0).isNumber())
                {
                    runtimeError(std::format("Error: can't negate '{}'", valueTypeString(stack.peek(0).getType())), instructionPointer);
                    return InterpretResult::Error;
                }

                stack.top()[-1] = -stack.top()[-1].asNumber();
                break;

            case Opcode::NOT:
                stack.top()[-1] = Value{isFalsey(stack.top()[-1])};
                break;

            case Opcode::JUMP:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(instructionPointer[0] | (instructionPointer[1] << 8)));
                instructionPointer += 2;

                instructionPointer += offset;
                break;
            }

            case Opcode::JUMP_IF_FALSE:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(instructionPointer[0] | (instructionPointer[1] << 8)));
                instructionPointer += 2;

                if(isFalsey(stack.peek(0)))
                    instructionPointer += offset;
                break;
            }

            case Opcode::LOOP:
            {
                uint16_t offset = little_to_native(static_cast<uint16_t>(instructionPointer[0] | (instructionPointer[1] << 8)));
                instructionPointer += 2;

                instructionPointer -= offset;
                break;
            }

            case Opcode::PRINT:
                std::println("{}", valueString(stack.pop()));
                break;

            case Opcode::RETURN:
                return InterpretResult::Ok;
        }
    }

    return InterpretResult::Ok;
}
