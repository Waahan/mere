#pragma once

enum class ObjectType : uint8_t
{
    String,
    Function,
    NativeFunction,
    Closure,
    Upvalue,
    Class,
    Instance,
    BoundMethod
};

struct ObjectClass;

struct Object
{
    ObjectType type;
    ObjectClass* theClass = nullptr;
    Object* next = nullptr;
    bool isMarked = false;
};

inline std::string objectString(const Object* object);
inline HasherType hashObject(const Object* object);

struct ObjectString;

struct ObjectFunction; // forward declaration resolves chunk circular references
struct ObjectNativeFunction;

struct ObjectClosure;
struct ObjectUpvalue;

struct ObjectInstance;
struct ObjectBoundMethod;
