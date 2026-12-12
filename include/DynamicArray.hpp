#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>

// Собственный динамический массив (без std::vector).
// Память растёт с запасом (удвоение), поэтому Add работает за амортизированное O(1).
template <typename T>
class DynamicArray {
private:
    T* data;
    size_t size;
    size_t capacity;

    void Reserve(size_t newCapacity) {
        if(newCapacity <= capacity) { return; }
        T* newData = new T[newCapacity];
        for(size_t i=0; i<size; ++i) { newData[i] = std::move(data[i]); }
        delete[] data;
        data = newData;
        capacity = newCapacity;
    }
    void Grow() { Reserve(capacity==0 ? 4 : capacity*2); }

public:
    DynamicArray() : data(nullptr), size(0), capacity(0) {}
    explicit DynamicArray(size_t count) : data(nullptr), size(count), capacity(count) {
        if(count>0) { data = new T[count](); }
    }
    ~DynamicArray() { delete[] data; }

    DynamicArray(const DynamicArray& other) : data(nullptr), size(other.size), capacity(other.size) {
        if(size>0) {
            data = new T[size];
            for(size_t i=0; i<size; ++i) { data[i] = other.data[i]; }
        }
    }
    DynamicArray& operator=(const DynamicArray& other) {
        if(this!=&other) {
            DynamicArray copy(other);
            Swap(copy);
        }
        return *this;
    }
    DynamicArray(DynamicArray&& other) noexcept : data(other.data), size(other.size), capacity(other.capacity) {
        other.data = nullptr;
        other.size = 0;
        other.capacity = 0;
    }
    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if(this!=&other) {
            delete[] data;
            data = other.data;
            size = other.size;
            capacity = other.capacity;
            other.data = nullptr;
            other.size = 0;
            other.capacity = 0;
        }
        return *this;
    }

    void Add(const T& element) {
        if(size==capacity) {
            T copy = element;   // element может лежать внутри самого массива
            Grow();
            data[size++] = std::move(copy);
        }
        else { data[size++] = element; }
    }
    void Add(T&& element) {
        if(size==capacity) { Grow(); }
        data[size++] = std::move(element);
    }
    void RemoveLast() {
        if(size==0) { throw std::out_of_range("Array is empty"); }
        --size;
        data[size] = T();   // освобождаем ресурсы удалённого элемента
    }
    void Resize(size_t newSize) {
        if(newSize>capacity) { Reserve(newSize); }
        if(newSize>size) {
            for(size_t i=size; i<newSize; ++i) { data[i] = T(); }
        }
        else {
            for(size_t i=newSize; i<size; ++i) { data[i] = T(); }
        }
        size = newSize;
    }
    void Clear() {
        delete[] data;
        data = nullptr;
        size = 0;
        capacity = 0;
    }
    void Swap(DynamicArray& other) noexcept {
        std::swap(data, other.data);
        std::swap(size, other.size);
        std::swap(capacity, other.capacity);
    }

    T& operator[](size_t index) {
        if(index>=size) { throw std::out_of_range("Index out of range"); }
        return data[index];
    }
    const T& operator[](size_t index) const {
        if(index>=size) { throw std::out_of_range("Index out of range"); }
        return data[index];
    }

    size_t GetSize() const { return size; }
    bool IsEmpty() const { return size==0; }

    T* begin() { return data; }
    T* end() { return data+size; }
    const T* begin() const { return data; }
    const T* end() const { return data+size; }
};
