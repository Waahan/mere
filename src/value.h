#pragma once

#include <format>

#include "unordered_map.h"

#include "object_forward.h"

enum class ValueType : uint8_t
{
    Null,
    Bool,
    Number,
    Object
};

inline std::string valueTypeString(ValueType type)
{
    switch(type)
    {
        case ValueType::Null:
            return "Null";

        case ValueType::Bool:
            return "Bool";

        case ValueType::Number:
            return "Number";

        case ValueType::Object:
            return "Object";
    }

    return "Invalid ValueType";
}

using NumberType = float;

class Value
{
    public:
    Value() : type{ValueType::Null} {}
    Value(bool value) : type{ValueType::Bool} { as.boolean = value; }
    Value(NumberType value) : type{ValueType::Number} { as.number = value; }
    Value(Object* value) : type{ValueType::Object} { as.object = value; }

    bool isNull() const { return type == ValueType::Null; }
    bool isBool() const { return type == ValueType::Bool; }
    bool isNumber() const { return type == ValueType::Number; }
    bool isObject() const { return type == ValueType::Object; }
    bool isString() const { return isObject() && asObject()->type == ObjectType::String; }
    bool isFunction() const { return isObject() && asObject()->type == ObjectType::Function; }
    bool isNativeFunction() const { return isObject() && asObject()->type == ObjectType::NativeFunction; }
    bool isClosure() const { return isObject() && asObject()->type == ObjectType::Closure; }
    bool isClass() const { return isObject() && asObject()->type == ObjectType::Class; }
    bool isInstance() const { return isObject() && asObject()->type == ObjectType::Instance; }
    bool isBoundMethod() const { return isObject() && asObject()->type == ObjectType::BoundMethod; }

    bool asBool() const { return as.boolean; }
    NumberType asNumber() const { return as.number; }

    Object* asObject() { return as.object; }
    const Object* asObject() const { return as.object; }

    ObjectString* asString() { return reinterpret_cast<ObjectString*>(as.object); }
    const ObjectString* asString() const { return reinterpret_cast<ObjectString*>(as.object); }

    ObjectFunction* asFunction() { return reinterpret_cast<ObjectFunction*>(as.object); }
    const ObjectFunction* asFunction() const { return reinterpret_cast<ObjectFunction*>(as.object); }

    ObjectNativeFunction* asNativeFunction() { return reinterpret_cast<ObjectNativeFunction*>(as.object); }
    const ObjectNativeFunction* asNativeFunction() const { return reinterpret_cast<ObjectNativeFunction*>(as.object); }

    ObjectClosure* asClosure() { return reinterpret_cast<ObjectClosure*>(as.object); }
    const ObjectClosure* asClosure() const { return reinterpret_cast<ObjectClosure*>(as.object); }

    ObjectClass* asClass() { return reinterpret_cast<ObjectClass*>(as.object); }
    const ObjectClass* asClass() const { return reinterpret_cast<ObjectClass*>(as.object); }

    ObjectInstance* asInstance() { return reinterpret_cast<ObjectInstance*>(as.object); }
    const ObjectInstance* asInstance() const { return reinterpret_cast<ObjectInstance*>(as.object); }

    ObjectBoundMethod* asBoundMethod() { return reinterpret_cast<ObjectBoundMethod*>(as.object); }
    const ObjectBoundMethod* asBoundMethod() const { return reinterpret_cast<ObjectBoundMethod*>(as.object); }

    ValueType getType() const { return type; }
    ObjectType getObjectType() const { return asObject()->type; }

    private:
    ValueType type;
    union
    {
        bool boolean;
        NumberType number;
        Object* object;
    } as;
};

inline std::string valueString(Value value)
{
    switch(value.getType())
    {
        case ValueType::Null:
            return "null";

        case ValueType::Bool:
            return (value.asBool()) ? "true" : "false";

        case ValueType::Number:
            return std::format("{}", value.asNumber());

        case ValueType::Object:
            return objectString(value.asObject());
    }

    return "Invalid value";
}

inline bool operator==(const Value a, const Value b)
{
    if(a.getType() != b.getType())
        return false;

    switch(a.getType())
    {
        case ValueType::Null:   return true;
        case ValueType::Bool:   return a.asBool() == b.asBool();
        case ValueType::Number: return a.asNumber() == b.asNumber();
        case ValueType::Object: return a.asObject() == b.asObject();
    }

    debug_assert(true, std::format("Value type of '{}' is unable to be compared", static_cast<int>(a.getType())));

    return false;
}

inline bool operator!=(const Value a, const Value b)
{
    return !(a == b);
}

template<>
struct Hasher<Value>
{
    HasherType operator()(const Value& value)
    {
        Hash hash;

        hash.update(static_cast<uint8_t>(value.getType()));

        switch(value.getType())
        {
            case ValueType::Null:
                break;

            case ValueType::Bool:
                hash.update(static_cast<uint8_t>(value.asBool()));
                break;

            case ValueType::Number: {
                // Not portable across computers due to endian but fine for local use here
                const NumberType number = value.asNumber();
                const uint8_t* numberBytes = reinterpret_cast<const uint8_t*>(&number);
                for(size_t byteIndex = 0; byteIndex < sizeof(NumberType); byteIndex++)
                    hash.update(numberBytes[byteIndex]);
                break;
            }

            case ValueType::Object:
                hash.add(hashObject(value.asObject()));
                break;
        }

        return hash.digest();
    }
};
