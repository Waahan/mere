#pragma once

#include "unordered_map.h"

#include "object_forward.h"
#include "chunk.h"

struct ObjectString
{
    public:
    ObjectString() : object{ObjectType::String}, size{0}, characters{nullptr} {}

    ObjectString(std::string_view data) : object{ObjectType::String}, size{data.size()}, characters{new char[size + 1]}
    {
        std::memcpy(characters, data.data(), data.size());
        characters[data.size()] = '\0';
    }

    ObjectString(size_t setSize, char* setCharacters) : object{ObjectType::String}, size{setSize}, characters{setCharacters} {}

    void free() { delete[] characters; }

    const char* cstring() const { return characters; }
    size_t getSize() const { return size; }

    private:
    Object object;
    size_t size;
    char* characters;
};

inline bool operator==(const ObjectString& a, const ObjectString& b)
{
    if(a.getSize() != b.getSize())
        return false;

    return std::memcmp(a.cstring(), b.cstring(), a.getSize()) == 0;
}

inline bool operator!=(const ObjectString& a, const ObjectString& b)
{
    return !(a == b);
}

struct ObjectFunction
{
    public:
    ObjectFunction(ObjectString* setName = nullptr) : object{ObjectType::Function}, arity{0}, chunk{}, name{setName} {}
    ObjectFunction(Chunk&& setChunk) : object{ObjectType::Function}, arity{0}, chunk{std::move(setChunk)}, name{nullptr} {}

    std::string getName() const
    {
        if(!name)
            return "<script>";

        return name->getSize() == 0 ? "<fn>" : std::format("<fn {}>", name->cstring());
    }

    const ObjectString* getNameString() const { return name; }
    ObjectString* getNameString() { return name; }

    void setNameString(ObjectString* setName) { name = setName; }

    Chunk& getChunk() { return chunk; }

    uint8_t& setArity() { return arity; }
    uint8_t getArity() const { return arity; }
    uint8_t getUpvalueCount() const { return upvalueCount; }
    void setUpvalueCount(uint8_t setCount) { upvalueCount = setCount; }

    private:
    Object object;
    uint8_t arity;
    uint8_t upvalueCount = 0;
    Chunk chunk;
    ObjectString* name;
};

struct VM;
typedef Value (*NativeFunction)(uint8_t argumentCount, Value* arguments, VM& vm);

struct ObjectNativeFunction
{
    public:
    ObjectNativeFunction(uint8_t setArity, NativeFunction setFunction) : object{ObjectType::NativeFunction}, arity{setArity}, function{setFunction} {}

    std::string getName() const { return "<fn native>"; }
    NativeFunction getFunction() const { return function; }
    uint8_t getArity() const { return arity; }

    private:
    Object object;
    uint8_t arity;
    NativeFunction function;
};

struct ObjectClosure
{
    public:
    ObjectClosure(ObjectFunction* setFunction) : object{ObjectType::Closure}, function{setFunction}, upvalues{function->getUpvalueCount() > 0 ? new ObjectUpvalue*[function->getUpvalueCount()]{nullptr} : nullptr}, upvalueCount{function->getUpvalueCount()} {}

    ObjectFunction* getFunction() { return function; }
    const ObjectFunction* getFunction() const { return function; }

    uint8_t getUpvalueCount() const { return upvalueCount; }

    void free() { delete[] upvalues; }

    Object object;
    ObjectFunction* function;
    ObjectUpvalue** upvalues;
    uint8_t upvalueCount;
};

struct ObjectUpvalue
{
    public:
    ObjectUpvalue(Value* setLocation, ObjectUpvalue* setNext) : object{ObjectType::Upvalue}, location{setLocation}, next{setNext} {}

    std::string getName() const { return "upvalue"; }

    Object object;
    Value* location;
    Value closed{};
    ObjectUpvalue* next{nullptr};
};

inline std::string objectString(const Object* object)
{
    switch(object->type)
    {
        case ObjectType::String:
            return reinterpret_cast<const ObjectString*>(object)->cstring();

        case ObjectType::Function:
            return reinterpret_cast<const ObjectFunction*>(object)->getName();

        case ObjectType::NativeFunction:
            return reinterpret_cast<const ObjectNativeFunction*>(object)->getName();

        case ObjectType::Closure:
            return reinterpret_cast<const ObjectClosure*>(object)->getFunction()->getName();

        case ObjectType::Upvalue:
            return reinterpret_cast<const ObjectUpvalue*>(object)->getName();
    }

    return "Invalid object";
}

template<>
struct Hasher<ObjectString*>
{
    HasherType operator()(const ObjectString* string)
    {
        Hash hash;
        for(size_t byteIndex = 0; byteIndex < string->getSize(); byteIndex++)
            hash.update(string->cstring()[byteIndex]);

        return hash.digest();
    }
};

template<>
struct Hasher<ObjectString>
{
    HasherType operator()(const ObjectString& string)
    {
        return Hasher<ObjectString*>{}(&string);
    }
};

template<>
struct Hasher<ObjectFunction*>
{
    HasherType operator()(const ObjectFunction* function)
    {
        if(function->getNameString())
            return Hasher<ObjectString*>{}(function->getNameString());

        return 0;
    }
};

template<>
struct Hasher<ObjectNativeFunction*>
{
    HasherType operator()(const ObjectNativeFunction* function)
    {
        Hash hash;
        for(size_t byteIndex = 0; byteIndex < sizeof(function->getFunction()); byteIndex++)
            hash.update(reinterpret_cast<uint8_t*>(function->getFunction())[byteIndex]);

        return hash.digest();
    }
};

template<>
struct Hasher<ObjectClosure*>
{
    HasherType operator()(const ObjectClosure* closure)
    {
        Hash hash;
        for(size_t byteIndex = 0; byteIndex < sizeof(closure); byteIndex++)
            hash.update(reinterpret_cast<const uint8_t*>(closure)[byteIndex]);

        return hash.digest();
    }
};

template<>
struct Hasher<ObjectUpvalue*>
{
    HasherType operator()(const ObjectUpvalue* upvalue)
    {
        Hash hash;
        for(size_t byteIndex = 0; byteIndex < sizeof(upvalue->location); byteIndex++)
            hash.update(reinterpret_cast<const uint8_t*>(upvalue->location)[byteIndex]);

        return hash.digest();
    }
};

template<>
struct Hasher<Object>
{
    HasherType operator()(const Object* object)
    {
        Hash hash;

        hash.update(static_cast<uint8_t>(object->type));

        switch(object->type)
        {
            case ObjectType::String:
            {
                const ObjectString* string = reinterpret_cast<const ObjectString*>(object);
                hash.add(Hasher<ObjectString*>{}(string));
                break;
            }

            case ObjectType::Function:
            {
                const ObjectFunction* function = reinterpret_cast<const ObjectFunction*>(object);
                hash.add(Hasher<ObjectFunction*>{}(function));
                break;
            }

            case ObjectType::NativeFunction:
            {
                const ObjectNativeFunction* function = reinterpret_cast<const ObjectNativeFunction*>(object);
                hash.add(Hasher<ObjectNativeFunction*>{}(function));
                break;
            }

            case ObjectType::Closure:
            {
                const ObjectClosure* closure = reinterpret_cast<const ObjectClosure*>(object);
                hash.add(Hasher<ObjectClosure*>{}(closure));
                break;
            }

            case ObjectType::Upvalue:
            {
                const ObjectUpvalue* upvalue = reinterpret_cast<const ObjectUpvalue*>(object);
                hash.add(Hasher<ObjectUpvalue*>{}(upvalue));
            }
        }

        return hash.digest();
    }
};

inline HasherType hashObject(const Object* object)
{
    return Hasher<Object>{}(object);
}

inline void freeObject(Object* object)
{
    switch(object->type)
    {
        case ObjectType::String:
        {
            ObjectString* string = reinterpret_cast<ObjectString*>(object);
            string->free();
            delete string;
            break;
        }

        case ObjectType::Function:
        {
            ObjectFunction* function = reinterpret_cast<ObjectFunction*>(object);
            delete function;
            break;
        }

        case ObjectType::NativeFunction:
        {
            ObjectNativeFunction* function = reinterpret_cast<ObjectNativeFunction*>(object);
            delete function;
            break;
        }

        case ObjectType::Closure:
        {
            ObjectClosure* closure = reinterpret_cast<ObjectClosure*>(object);
            closure->free();
            delete closure;
            break;
        }

        case ObjectType::Upvalue:
        {
            ObjectUpvalue* upvalue = reinterpret_cast<ObjectUpvalue*>(object);
            delete upvalue;
            break;
        }
    }
}

inline size_t objectSize(const Object* object)
{
    switch(object->type)
    {
        case ObjectType::String:
        {
            const ObjectString* string = reinterpret_cast<const ObjectString*>(object);
            return sizeof(*string) + sizeof(char) * string->getSize();
        }

        case ObjectType::Function:
        {
            const ObjectFunction* function = reinterpret_cast<const ObjectFunction*>(object);
            size_t functionSize = sizeof(*function);

            if(function->getNameString())
                functionSize += objectSize(reinterpret_cast<const Object*>(function->getNameString()));

            return functionSize;
        }

        case ObjectType::NativeFunction:
        {
            const ObjectNativeFunction* function = reinterpret_cast<const ObjectNativeFunction*>(object);
            return sizeof(*function);
        }

        case ObjectType::Closure:
        {
            const ObjectClosure* closure = reinterpret_cast<const ObjectClosure*>(object);

            return sizeof(*closure) + objectSize(reinterpret_cast<const Object*>(closure->function)) + sizeof(ObjectUpvalue) * closure->upvalueCount;
        }

        case ObjectType::Upvalue:
        {
            const ObjectUpvalue* upvalue = reinterpret_cast<const ObjectUpvalue*>(object);
            return sizeof(*upvalue);
        }
    }

    return 0;
}
