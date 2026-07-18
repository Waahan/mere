#include "vm.h"

#include <chrono>

//#define DEBUG_TRACE_EXECUTION
//#define DEBUG_STRESS_GC
//#define DEBUG_LOG_GC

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
    initString = internString(new ObjectString{"init"}).asString();
    defineNativeFunction("time", time, 0);
}

void VM::defineNativeFunction(std::string_view name, NativeFunction function, uint8_t arity)
{
    Object* newFunction = reinterpret_cast<Object*>(new ObjectNativeFunction{arity, function});
    globalVariables.insert(internString(new ObjectString{name}).asString(), Value{newFunction});

    registerObject(newFunction);
}

Value VM::callFunction(std::string_view name, Vector<Value>&& arguments)
{
    ObjectString* nameString = internString(new ObjectString{name}).asString();
    if(!globalVariables.contains(nameString))
        return Value{};

    Value function = globalVariables[nameString];
    stack.push(function);

    for(Value& argument : arguments)
    {
        if(argument.isObject())
            addObject(argument);

        stack.push(argument);
    }

    call(function.asClosure(), arguments.size());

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
    ObjectClosure* closure = new ObjectClosure{function};
    registerObject(reinterpret_cast<Object*>(closure));
    stack.pop();
    stack.push(Value{reinterpret_cast<Object*>(closure)});

    call(closure, 0);

    for(Value& value : frames[frameCount - 1].closure->getFunction()->getChunk().getConstants())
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
        const ObjectString* name = frame.closure->getFunction()->getNameString();
        uint32_t line = frame.closure->getFunction()->getChunk().getLine(frame.instructionPointer - frame.closure->getFunction()->getChunk().getCode().begin());

        std::println(std::cerr, "line {} in {}", line, name ? name->cstring() : "script");
    }
}

Value VM::internString(ObjectString* newString)
{
    if(stringsTable.contains(*newString) && stringsTable[*newString] != newString)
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

bool VM::call(ObjectClosure* closure, uint8_t argumentCount)
{
    if(argumentCount != closure->getFunction()->getArity())
    {
        runtimeError(std::format("{}() expected {} arguments got {}", closure->getFunction()->getNameString() ? closure->getFunction()->getNameString()->cstring() : "script", closure->getFunction()->getArity(), argumentCount));
        return false;
    }

    if(frameCount == FRAMES_MAX)
    {
        runtimeError("Stack overflow.");
        return false;
    }

    CallFrame& newFrame = frames[frameCount++];
    newFrame.closure = closure;
    newFrame.instructionPointer = newFrame.closure->getFunction()->getChunk().getCode().begin();
    newFrame.slots = stack.top() - argumentCount - 1;

    return true;
}

bool VM::callValue(Value callee, uint8_t argumentCount)
{
    if(callee.isObject())
    {
        switch(callee.getObjectType())
        {
            case ObjectType::BoundMethod:
            {
                ObjectBoundMethod* boundMethod = callee.asBoundMethod();

                stack.top()[-argumentCount - 1] = boundMethod->receiver;
                return call(boundMethod->method, argumentCount);
            }

            case ObjectType::Class:
            {
                ObjectClass* theClass = callee.asClass();
                ObjectInstance* newInstance = new ObjectInstance{theClass};
                registerObject(reinterpret_cast<Object*>(newInstance));

                stack.top()[-argumentCount - 1] = Value{reinterpret_cast<Object*>(newInstance)};

                if(theClass->methods.contains(initString))
                    return callValue(reinterpret_cast<Object*>(theClass->methods[initString].asClosure()), argumentCount);
                else if(argumentCount != 0)
                {
                    runtimeError(std::format("Expected 0 arguments got {}", argumentCount));
                    return false;
                }

                return true;
            }

            case ObjectType::Closure:
                return call(callee.asClosure(), argumentCount);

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

bool VM::bindMethod(ObjectClass* theClass, ObjectString* name)
{
    if(!theClass->methods.contains(name))
    {
        runtimeError(std::format("Undefine property '{}'", name->cstring()));
        return false;
    }

    ObjectBoundMethod* boundMethod = new ObjectBoundMethod{stack.peek(0), theClass->methods[name].asClosure()};
    registerObject(reinterpret_cast<Object*>(boundMethod));

    stack.pop();
    stack.push(Value{reinterpret_cast<Object*>(boundMethod)});
    return true;
}

bool VM::invokeFromClass(ObjectClass* theClass, ObjectString* methodName, uint8_t argumentCount)
{
    if(!theClass->methods.contains(methodName))
    {
        runtimeError(std::format("Undefined method '{}'", methodName->cstring()));
        return false;
    }

    return callValue(theClass->methods[methodName], argumentCount);
}

bool VM::invoke(ObjectString* methodName, uint8_t argumentCount)
{
    Value receiver = stack.peek(argumentCount);

    if(receiver.isInstance())
    {
        ObjectInstance* instance = receiver.asInstance();

        if(instance->fields.contains(methodName))
        {
            Value method = instance->fields[methodName];
            stack.top()[-argumentCount - 1] = method;

            return callValue(method, argumentCount);
        }
    }
    else if(!receiver.asObject()->theClass)
    {
        runtimeError(std::format("Can't call methods on type '{}'", valueTypeString(receiver.getType())));
        return false;
    }

    return invokeFromClass(receiver.asObject()->theClass, methodName, argumentCount);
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

        disassembleInstruction(frame->closure->getFunction()->getChunk(), frame->instructionPointer - frame->closure->getFunction()->getChunk().getCode().begin());
#endif
        switch(static_cast<Opcode>(*frame->instructionPointer++))
        {
            case Opcode::CONSTANT:
            {
                uint8_t index = *frame->instructionPointer++;

                Value newValue = frame->closure->getFunction()->getChunk().getConstants()[index];

                stack.push(newValue);
                break;
            }

            case Opcode::CONSTANT_LONG:
            {
                uint32_t index = little_to_native(static_cast<uint32_t>(frame->instructionPointer[0] | (frame->instructionPointer[1] << 8) | (frame->instructionPointer[2] << 16)));
                frame->instructionPointer += 3;

                Value newValue = frame->closure->getFunction()->getChunk().getConstants()[index];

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

            case Opcode::DUPLICATE:
                stack.push(stack.peek(0));
                break;

            case Opcode::DEFINE_GLOBAL:
            {
                ObjectString* variableName = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                if(globalVariables.contains(variableName))
                {
                    runtimeError(std::format("Error: already define variable '{}'", variableName->cstring()));
                    return InterpretResult::Error;
                }

                globalVariables.insert(variableName, stack.peek(0));
                stack.pop();
                break;
            }

            case Opcode::GET_GLOBAL:
            {
                ObjectString* variableName = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                if(!globalVariables.contains(variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()));
                    return InterpretResult::Error;
                }

                stack.push(globalVariables[variableName]);
                break;
            }

            case Opcode::SET_GLOBAL:
            {
                ObjectString* variableName = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                if(!globalVariables.contains(variableName))
                {
                    runtimeError(std::format("Error: undefined variable '{}'", variableName->cstring()));
                    return InterpretResult::Error;
                }

                globalVariables[variableName] = stack.peek(0);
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

            case Opcode::GET_UPVALUE:
            {
                uint8_t slot = *frame->instructionPointer++;
                stack.push(*frame->closure->upvalues[slot]->location);
                break;
            }

            case Opcode::SET_UPVALUE:
            {
                uint8_t slot = *frame->instructionPointer++;
                *frame->closure->upvalues[slot]->location = stack.peek(0);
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
                    ObjectString* b = stack.peek(0).asString();
                    ObjectString* a = stack.peek(1).asString();

                    size_t newSize = a->getSize() + b->getSize();
                    char* newCharacters = new char[newSize + 1];
                    std::memcpy(newCharacters, a->cstring(), a->getSize());
                    std::memcpy(newCharacters + a->getSize(), b->cstring(), b->getSize());
                    newCharacters[newSize] = '\0';

                    stack.pop(); // For garbage collector
                    stack.pop();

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

            case Opcode::INVOKE:
            {
                ObjectString* methodName = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();
                uint8_t argumentCount = *frame->instructionPointer++;

                if(!invoke(methodName, argumentCount))
                    return InterpretResult::Error;

                frame = &frames[frameCount - 1];
                break;
            }

            case Opcode::SUPER_INVOKE:
            {
                ObjectString* methodName = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();
                uint8_t argumentCount = *frame->instructionPointer++;

                ObjectClass* superclass = stack.pop().asClass();
                if(!invokeFromClass(superclass, methodName, argumentCount))
                    return InterpretResult::Error;

                frame = &frames[frameCount - 1];
                break;
            }

            case Opcode::CLOSURE:
            {
                ObjectFunction* function = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asFunction();
                ObjectClosure* closure = new ObjectClosure{function};
                registerObject(reinterpret_cast<Object*>(closure));

                stack.push(Value{reinterpret_cast<Object*>(closure)});

                for(size_t upvalueIndex = 0; upvalueIndex < closure->getUpvalueCount(); upvalueIndex++)
                {
                    bool isLocal = *frame->instructionPointer++;
                    uint8_t index = *frame->instructionPointer++;

                    if(isLocal)
                        closure->upvalues[upvalueIndex] = captureUpvalue(frame->slots + index);
                    else
                        closure->upvalues[upvalueIndex] = frame->closure->upvalues[index];
                }

                break;
            }

            case Opcode::CLOSE_UPVALUE:
            {
                closeUpvalues(stack.top() - 1);
                stack.pop();
                break;
            }

            case Opcode::CLASS:
            {
                Object* theClass = reinterpret_cast<Object*>(new ObjectClass{frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString()});
                registerObject(theClass);

                stack.push(Value{theClass});

                break;
            }

            case Opcode::INHERIT:
            {
                Value superclass = stack.peek(1);

                if(!superclass.isClass())
                {
                    runtimeError("Superclass must be a class");
                    return InterpretResult::Error;
                }

                ObjectClass* subclass = stack.peek(0).asClass();

                subclass->methods.add(superclass.asClass()->methods);

                stack.pop();
                break;
            }

            case Opcode::GET_PROPERTY:
            {
                if(!stack.peek(0).asObject()->theClass)
                {
                    runtimeError("Only objects have properties");
                    return InterpretResult::Error;
                }

                Value object = stack.peek(0);
                ObjectString* name = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                if(object.isInstance() && object.asInstance()->fields.contains(name))
                {
                    stack.pop(); // instance
                    stack.push(object.asInstance()->fields[name]);
                    break;
                }

                if(!bindMethod(object.asObject()->theClass, name))
                    return InterpretResult::Error;

                break;
            }

            case Opcode::SET_PROPERTY:
            {
                if(!stack.peek(1).isInstance())
                {
                    runtimeError("Only instances have properties");
                    return InterpretResult::Error;
                }

                ObjectInstance* instance = stack.peek(1).asInstance();
                ObjectString* name = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                instance->fields.insert(name, stack.peek(0));

                Value value = stack.pop();
                stack.pop();
                stack.push(value);
                break;
            }

            case Opcode::GET_SUPER:
            {
                ObjectString* name = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();
                ObjectClass* superclass = stack.pop().asClass();

                if(!bindMethod(superclass, name))
                    return InterpretResult::Error;

                break;
            }

            case Opcode::METHOD:
            {
                ObjectString* name = frame->closure->getFunction()->getChunk().getConstants()[*frame->instructionPointer++].asString();

                Value method = stack.peek(0);
                ObjectClass* theClass = stack.peek(1).asClass();

                theClass->methods.insert(name, method);

                stack.pop();
                break;
            }

            case Opcode::PRINT:
                std::println("{}", valueString(stack.pop()));
                break;

            case Opcode::RETURN:
            {
                Value result = stack.pop();

                closeUpvalues(frame->slots);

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

void VM::registerObject(Object* newObject)
{
    bytesAllocated += objectSize(newObject);

#ifdef DEBUG_STRESS_GC
    collectGarbage();
#endif

    if(bytesAllocated > nextCollection)
    {
        collectGarbage();
        nextCollection = bytesAllocated * GC_GROWTH_FACTOR;
    }

    newObject->next = firstObject;
    firstObject = newObject;
}

void VM::markObject(Object* object)
{
    if(!object)
        return;

    if(object->isMarked)
        return;

#ifdef DEBUG_LOG_GC
    std::println("{} mark {}", (void*)object, objectString(object));
#endif

    object->isMarked = true;

    grayStack.push_back(object);
}

void VM::markValue(Value value)
{
    if(!value.isObject())
        return;

    markObject(value.asObject());
}

void VM::markMap(unordered_map<ObjectString*, Value>& map)
{
    for(Entry<ObjectString*, Value>& entry : map)
    {
        if(entry.state != EntryState::Occupied)
            continue;

        markObject(reinterpret_cast<Object*>(entry.key));
        markObject(reinterpret_cast<Object*>(&stringsTable.find(*entry.key)->key));

        if(entry.value.isObject())
            markValue(entry.value);
    }
}

void VM::markArray(Vector<Value>& array)
{
    for(Value value : array)
        markValue(value);
}

void VM::markRoots()
{
    for(Value* slot = stack.begin(); slot < stack.top(); slot++)
        markValue(*slot);

    for(size_t frameIndex = 0; frameIndex < frameCount; frameIndex++)
        markObject(reinterpret_cast<Object*>(frames[frameIndex].closure));

    for(ObjectUpvalue* upvalue = openUpvalues; upvalue; upvalue = upvalue->next)
        markObject(reinterpret_cast<Object*>(upvalue));

    markMap(globalVariables);
    markObject(reinterpret_cast<Object*>(initString));
}

void VM::blackenObject(Object* object)
{
#ifdef DEBUG_LOG_GC
    std::println("{} blacken {}", (void*)object, objectString(object));
#endif

    markObject(reinterpret_cast<Object*>(object->theClass));

    switch(object->type)
    {
        case ObjectType::BoundMethod:
        {
            ObjectBoundMethod* boundMethod = reinterpret_cast<ObjectBoundMethod*>(object);
            markValue(boundMethod->receiver);
            markObject(reinterpret_cast<Object*>(boundMethod->method));
            break;
        }

        case ObjectType::Instance:
        {
            ObjectInstance* instance = reinterpret_cast<ObjectInstance*>(object);
            markMap(instance->fields);
            break;
        }

        case ObjectType::Class:
        {
            ObjectClass* theClass = reinterpret_cast<ObjectClass*>(object);
            markObject(reinterpret_cast<Object*>(theClass->getNameString()));
            markMap(theClass->methods);
            break;
        }

        case ObjectType::Closure:
        {
            ObjectClosure* closure = reinterpret_cast<ObjectClosure*>(object);
            markObject(reinterpret_cast<Object*>(closure->function));
            for(size_t upvalueIndex = 0; upvalueIndex < closure->upvalueCount; upvalueIndex++)
                markObject(reinterpret_cast<Object*>(closure->upvalues[upvalueIndex]));

            break;
        }

        case ObjectType::Function:
        {
            ObjectFunction* function = reinterpret_cast<ObjectFunction*>(object);
            markObject(reinterpret_cast<Object*>(function->getNameString()));
            markArray(function->getChunk().getConstants());
            break;
        }

        case ObjectType::Upvalue:
            markValue(reinterpret_cast<ObjectUpvalue*>(object)->closed);
            break;

        case ObjectType::NativeFunction:
        case ObjectType::String:
            break;
    }
}

void VM::traceReferences()
{
    while(grayStack.size() > 0)
    {
        Object* object = grayStack.pop();
        blackenObject(object);
    }
}

void VM::handleStringsTable()
{
    for(Entry<ObjectString, ObjectString*>& entry : stringsTable)
    {
        if(entry.state == EntryState::Occupied && !reinterpret_cast<Object*>(&entry.key)->isMarked)
            stringsTable.remove(entry.key);
    }
}

void VM::sweep()
{
    Object* previous{nullptr};
    Object* object = firstObject;

    while(object)
    {
        if(object->isMarked)
        {
            object->isMarked = false;
            previous = object;
            object = object->next;
        }
        else
        {
            Object* unreached = object;

            object = object->next;
            if(previous)
                previous->next = object;
            else
                firstObject = object;

#ifdef DEBUG_LOG_GC
            std::println("{} freeing {}", (void*)unreached, objectString(unreached));
#endif

            bytesAllocated -= objectSize(unreached);
            freeObject(unreached);
        }
    }
}

void VM::collectGarbage()
{
#ifdef DEBUG_LOG_GC
    std::println("-- gc begin");
    size_t bytesBefore = bytesAllocated;
#endif

    markRoots();
    traceReferences();
    handleStringsTable();
    sweep();

#ifdef DEBUG_LOG_GC
    std::println("-- gc end");
    std::println("   collected {} bytes (from {} to {}) next collection at {}", (bytesBefore - bytesAllocated), bytesBefore, bytesAllocated, nextCollection);
#endif

}
