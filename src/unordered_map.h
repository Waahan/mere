#pragma once

#include "error.h"

enum class EntryState
{
    Empty,
    Occupied,
    Tombstone
};

template<typename Key, typename T>
struct Entry
{
    EntryState state = EntryState::Empty;
    Key key{}; // requires an ==, Hasher implementation and default initalization
    T value;
};

template<typename T>
struct Hasher; // HasherType operator()(const T&)

using HasherType = uint32_t;

template<typename T>
struct FNV_PROPERTY; // static BASIS, PRIME

template<>
struct FNV_PROPERTY<uint32_t>
{
    static constexpr const uint32_t BASIS = 2166136261;
    static constexpr const uint32_t PRIME = 16777619;
};

//TODO Benchmark using a faster hash function https://github.com/RedSpah/xxhash_cpp
template<typename T = HasherType>
struct Hash
{
    public:
    Hash() : hash{FNV_PROPERTY<T>::BASIS} {}

    void update(uint8_t byte) { hash ^= byte; hash *= FNV_PROPERTY<T>::PRIME; }
    void add(HasherType combine) { hash ^= (combine << 1); }
    void add(Hash combine) { add(combine.digest()); }
    T digest() { return hash; }

    private:
    T hash;
};

template<typename Key, typename T> // TODO benchmark robin hood implementation against this
class unordered_map
{
    public:
    unordered_map() = default;

    unordered_map(const unordered_map& copyFrom) = delete;
    unordered_map& operator=(const unordered_map& copyFrom) = delete;

    unordered_map(unordered_map&& moveFrom) : count{moveFrom.count}, capacity{moveFrom.capacity}, entries{moveFrom.entries}
    {
        moveFrom.count = 0;
        moveFrom.capacity = 0;
        moveFrom.entries = nullptr;
    }

    unordered_map& operator=(unordered_map&& moveFrom)
    {
        count = moveFrom.count;
        capacity = moveFrom.capacity;

        delete[] entries;
        entries = moveFrom.entries;
        moveFrom.entries = nullptr;

        return *this;
    }

    ~unordered_map() { delete[] entries; };

    Entry<Key, T>* begin() { return entries; }
    const Entry<Key, T>* begin() const { return entries; }

    Entry<Key, T>* end() { return entries + capacity; }
    const Entry<Key, T>* end() const { return entries + capacity; }

    Entry<Key, T>* find(const Key& key)
    {
        debug_assert(capacity > 0, "unordered_map capacity must be greater then zero when using find");

        Entry<Key, T>* tombstone = nullptr;
        size_t index = Hasher<Key>{}(key) % capacity;

        while(entries[index].key != key)
        {
            switch(entries[index].state)
            {
                case EntryState::Empty:
                    return (tombstone) ? tombstone : &entries[index];

                case EntryState::Occupied:
                    break;

                case EntryState::Tombstone:
                    tombstone = (tombstone) ? tombstone : &entries[index];
                    break;
            }

            index = (index + 1) % capacity;
        }

        return &entries[index];
    }

    Entry<Key, T>* find(Key&& key) { return find(key); }

    T& operator[](const Key& key) { return find(key)->value; }
    T& operator[](Key&& key) { return (*this)[key]; }

    bool empty() const { return capacity <= 0; }
    size_t getCapacity() const { return capacity; }

    bool contains(const Key& key) { return !empty() && find(key)->state == EntryState::Occupied; }
    bool contains(Key&& key) { return !empty() && contains(key); }

    void insert(Key&& key, T&& value)
    {
        insert(key, std::move(value));
    }

    void insert(const Key& key, T&& value) { insert(key, value); }

    void insert(const Key& key, const T& value)
    {
        if(count + 1 > capacity * MAX_LOAD)
        {
            size_t newCapacity = (capacity < MINIMUM_SIZE) ? MINIMUM_SIZE : capacity * GROWTH_FACTOR;
            adjustCapacity(newCapacity);
        }

        Entry<Key, T>* entry = find(key);

        if(entry->key != key && entry->state != EntryState::Tombstone)
            count++;

        entry->state = EntryState::Occupied;
        entry->key = key;
        entry->value = value;
    }

    void remove(const Key& key)
    {
        Entry<Key, T>* entry = find(key);

        if(entry->state == EntryState::Occupied)
        {
            entry->state = EntryState::Tombstone;
            entry->key = Key{};
        }
    }

    void add(const unordered_map<Key, T>& from)
    {
        for(const Entry<Key, T>& entry : from)
        {
            if(entry.state == EntryState::Occupied)
                insert(entry.key, entry.value);
        }
    }

    private:
    void adjustCapacity(size_t newCapacity)
    {
        Entry<Key, T>* oldEntries = entries;
        size_t oldCapacity = capacity;

        entries = new Entry<Key, T>[newCapacity];
        capacity = newCapacity;

        count = 0;
        for(size_t index = 0; index < oldCapacity; index++)
        {
            Entry<Key, T>& entry = oldEntries[index];

            if(entry.state != EntryState::Occupied)
                continue;

            Entry<Key, T>* newEntry = find(entry.key);
            newEntry->state = EntryState::Occupied;
            newEntry->key = std::move(entry.key);
            newEntry->value = std::move(entry.value);

            count++;
        }

        delete[] oldEntries;
    }

    static constexpr const float MAX_LOAD = 0.75;
    static constexpr const size_t MINIMUM_SIZE = 8;
    static constexpr const float GROWTH_FACTOR = 1.5;

    size_t count = 0;
    size_t capacity = 0;
    Entry<Key, T>* entries = nullptr;
};
