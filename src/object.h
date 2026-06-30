#pragma once

#include "unordered_map.h"

enum class ObjectType : uint8_t
{
    String
};

struct Object
{
    ObjectType type;
    Object* next = nullptr;
};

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

inline std::string objectString(Object* object)
{
    switch(object->type)
    {
        case ObjectType::String:
            return reinterpret_cast<ObjectString*>(object)->cstring();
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
struct Hasher<Object>
{
    HasherType operator()(const Object* object)
    {
        Hash hash;

        hash.update(static_cast<uint8_t>(object->type));

        switch(object->type)
        {
            case ObjectType::String: {
                const ObjectString* string = reinterpret_cast<const ObjectString*>(object);
                hash.add(Hasher<ObjectString*>{}(string));
                break;
            }
        }

        return hash.digest();
    }
};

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
    }
}
