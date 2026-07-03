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

    //TODO move all checks into a seperate pass over a chunk to validate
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
                debug_assert((instructionPointer + 1) <= currentChunk.getCode().end(), "No operand for OP_CONSTANT")

                uint8_t index = *instructionPointer++;

                debug_assert(index < currentChunk.getConstants().size(), "Constant index not in constant pool")

                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing constant");

                Value newValue = currentChunk.getConstants()[index];

                if(newValue.isObject())
                {
                    if(newValue.isString())
                        newValue = internString(newValue.asString());
                    else
                        registerObject(newValue.asObject());
                }

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_LONG:
            {
                debug_assert((instructionPointer + 2) <= currentChunk.getCode().end(), "No operand for OP_CONSTANT_LONG");

                uint32_t index = bytes_to_uint24(instructionPointer, currentChunk.getEndian());
                instructionPointer += 3;

                debug_assert(index < currentChunk.getConstants().size(), "Constant index not in constant pool")

                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing long constant");

                Value newValue = currentChunk.getConstants()[index];

                if(newValue.isObject())
                {
                    if(newValue.isString())
                        newValue = internString(newValue.asString());
                    else
                        registerObject(newValue.asObject());
                }

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_NULL:
            {
                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing constant");

                stack.push(Value{});
                break;
            }

            case Opcode::CONSTANT_TRUE:
            {
                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing constant");

                stack.push(Value{true});
                break;
            }

            case Opcode::CONSTANT_FALSE:
            {
                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing constant");

                stack.push(Value{false});
                break;
            }

            case Opcode::POP:
                debug_assert(stack.size() > 0, "No operand for OP_POP");

                stack.pop();
                break;

            case Opcode::DEFINE_GLOBAL:
            {
                debug_assert(stack.size() > 0, "No value for OP_DEFINE_GLOBAL on stack");

                globalVariables.insert(*getVariableName(instructionPointer), stack.peek(0));
                instructionPointer++;
                stack.pop();
                break;
            }

            case Opcode::GET_GLOBAL:
            {
                ObjectString* variableName = getVariableName(instructionPointer);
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
                ObjectString* variableName = getVariableName(instructionPointer);
                instructionPointer++;

                if(!globalVariables.contains(*variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()), instructionPointer);
                    return InterpretResult::Error;
                }

                debug_assert(stack.size() > 0, "No value for OP_SET_GLOBAL on stack");

                globalVariables[*variableName] = stack.peek(0);
                break;
            }

            case Opcode::GET_LOCAL:
            {
                debug_assert((instructionPointer + 1) != currentChunk.getCode().end(), "No operand for OP_LOCAL_GET");

                uint8_t variableSlot = *instructionPointer++;

                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when getting local variable");

                stack.push(stack[variableSlot]);
                break;
            }

            case Opcode::SET_LOCAL:
            {
                debug_assert((instructionPointer + 1) != currentChunk.getCode().end(), "No operand for OP_LOCAL_SET");

                uint8_t variableSlot = *instructionPointer++;

                debug_assert(stack.size() > 0, "No operand to set local variable");
                debug_assert(variableSlot < stack.size(), "Local variable slot out of range");

                stack[variableSlot] = stack.peek(0);
                break;
            }

            case Opcode::EQUAL:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_EQUAL");

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1] == b;
                break;
            }

            case Opcode::NOT_EQUAL:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_NOT_EQUAL");

                Value b = stack.pop();
                stack.top()[-1] = stack.top()[-1] != b;
                break;
            }

            case Opcode::GREATER:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_GREATER")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_GREATER_EQUAL")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_LESS")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_LESS_EQUAL")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_ADD")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_SUBTRACT")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_MULTIPLY")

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
                debug_assert(stack.size() >= 2, "No operands in stack for OP_DIVIDE")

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
                debug_assert(stack.size() >= 1, "No operand in stack for OP_NEGATE");

                if(!stack.peek(0).isNumber())
                {
                    runtimeError(std::format("Error: can't negate '{}'", valueTypeString(stack.peek(0).getType())), instructionPointer);
                    return InterpretResult::Error;
                }

                stack.top()[-1] = -stack.top()[-1].asNumber();
                break;

            case Opcode::NOT:
                debug_assert(stack.size() >= 1, "No operand in stack for OP_NOT");

                stack.top()[-1] = Value{isFalsey(stack.top()[-1])};
                break;

            case Opcode::JUMP:
            {
                debug_assert(instructionPointer + 2 < currentChunk.getCode().end(), "No jump offset operand for OP_JUMP");

                instructionPointer += 2;
                uint16_t offset = (uint16_t)((instructionPointer[-2] << 8) | instructionPointer[-1]);

                debug_assert(instructionPointer + offset < currentChunk.getCode().end(), "Jump offset is out of range");

                instructionPointer += offset;
                break;
            }

            case Opcode::JUMP_IF_FALSE:
            {
                debug_assert(instructionPointer + 2 < currentChunk.getCode().end(), "No jump offset operand for OP_JUMP_IF_FALSE");

                instructionPointer += 2;
                uint16_t offset = (uint16_t)((instructionPointer[-2] << 8) | instructionPointer[-1]);

                debug_assert(instructionPointer + offset < currentChunk.getCode().end(), "Jump offset is out of range");
                debug_assert(stack.size() > 0, "No expression for if statement");

                if(isFalsey(stack.peek(0)))
                    instructionPointer += offset;
                break;
            }

            case Opcode::LOOP:
            {
                debug_assert(instructionPointer + 2 < currentChunk.getCode().end(), "No loop offset operand for OP_LOOP");

                instructionPointer += 2;
                uint16_t offset = (uint16_t)((instructionPointer[-2] << 8) | instructionPointer[-1]);

                debug_assert(instructionPointer - offset >= currentChunk.getCode().begin(), "Loop offset is out of range");

                instructionPointer -= offset;
                break;
            }

            case Opcode::PRINT:
                debug_assert(stack.size() > 0, "No operand for OP_PRINT");

                std::println("{}", valueString(stack.pop()));
                break;

            case Opcode::RETURN:
                return InterpretResult::Ok;
        }
    }

    return InterpretResult::Ok;
}
