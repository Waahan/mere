#include "vm.h"

#define DEBUG_TRACE_EXECUTION
#include "disassembler.h"

InterpretResult VM::interpret(Chunk&& newChunk)
{
    currentChunk = std::move(newChunk);
    stack.reset();

    return run();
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
        for(ValueType value : stack)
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

                stack.push(currentChunk.getConstants()[index]);
                break;
            }

            case Opcode::CONSTANT_LONG:
            {
                debug_assert((instructionPointer + 2) <= currentChunk.getCode().end(), "No operand for OP_CONSTANT_LONG");

                uint32_t index = bytes_to_uint24(instructionPointer, currentChunk.getEndian());
                instructionPointer += 3;

                debug_assert(index < currentChunk.getConstants().size(), "Constant index not in constant pool")

                debug_assert(stack.size() < stack.STACK_MAX, "Stack overflow error when pushing long constant");

                stack.push(currentChunk.getConstants()[index]);
                break;
            }

            case Opcode::ADD:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_ADD")

                ValueType b = stack.pop();
                stack.top()[-1] = stack.top()[-1] + b;
                break;
            }

            case Opcode::SUBTRACT:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_SUBTRACT")

                ValueType b = stack.pop();
                stack.top()[-1] = stack.top()[-1] - b;
                break;
            }

            case Opcode::MULTIPLY:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_MULTIPLY")

                ValueType b = stack.pop();
                stack.top()[-1] = stack.top()[-1] * b;
                break;
            }

            case Opcode::DIVIDE:
            {
                debug_assert(stack.size() >= 2, "No operands in stack for OP_DIVIDE")

                ValueType b = stack.pop();
                stack.top()[-1] = stack.top()[-1] / b;
                break;
            }

            case Opcode::NEGATE:
                debug_assert(stack.size() >= 1, "No operand in stack for OP_NEGATE");

                stack.top()[-1] = -stack.top()[-1];
                break;

            case Opcode::RETURN:
                std::println("{}", valueString(stack.pop()));
                return InterpretResult::Ok;
        }
    }

    return InterpretResult::Ok;
}
