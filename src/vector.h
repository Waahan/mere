#pragma once

#include <cstring>

template<typename T>
class Vector
{
    public:
    Vector() = default;

    Vector(const Vector& copyFrom) = delete;
    Vector& operator=(const Vector& copyFrom) = delete;

    Vector(Vector&& moveFrom) : count{moveFrom.count}, capacity{moveFrom.capacity}, data{moveFrom.data}
    {
        moveFrom.count = 0;
        moveFrom.capacity = 0;
        moveFrom.data = nullptr;
    }

    Vector& operator=(Vector&& moveFrom)
    {
        count = moveFrom.count;
        capacity = moveFrom.capacity;

        delete[] data;
        data = moveFrom.data;
        moveFrom.data = nullptr;

        return *this;
    }

    ~Vector() { delete[] data; }

    void push_back(T&& newElement)
    {
        if(count + 1 > capacity)
        {
            size_t oldCapacity = capacity;
            capacity = (capacity < MINIMUM_SIZE) ? MINIMUM_SIZE : capacity * GROWTH_FACTOR;

            T* newData = new T[capacity];
            std::memcpy(newData, data, sizeof(T) * oldCapacity);

            delete[] data;
            data = newData;
        }

        data[count] = std::move(newElement);
        count++;
    }

    void push_back(const T& newElement)
    {
        T elementCopy = newElement;
        push_back(std::move(elementCopy));
    }

    T pop()
    {
        count--;
        return data[count];
    }

    T& operator[](size_t index) { return data[index]; }
    const T& operator[](size_t index) const { return data[index]; }

    size_t size() const { return count; }

    T* begin() { return data; }
    const T* begin() const { return data; }

    T* end() { return data + count; }
    const T* end() const { return data + count; }

    private:
    static constexpr const size_t MINIMUM_SIZE = 8;
    static constexpr const float GROWTH_FACTOR = 1.5;

    size_t count = 0;
    size_t capacity = 0;
    T* data = nullptr;
};
