#pragma once
#include <cmath>
#include <stdexcept>
#include "IDictionary.hpp"
#include "IStructureInfo.hpp"
#include "DynamicArray.hpp"

// Параметры автоматической перестройки хеш-таблицы (п. 7 пояснений к заданию).
// Пусть n — число элементов, c — вместимость:
//   n = c      -> расширить в q раз;
//   n <= c / p -> сжать в q раз (но не меньше начальной вместимости).
struct HashConfig {
    size_t initialCapacity = 16;
    double p = 4.0;
    double q = 2.0;
    bool autoRebuild = true;
};

inline void ValidateHashConfig(const HashConfig& config) {
    if(config.initialCapacity==0) { throw std::invalid_argument("Capacity must be >0"); }
    if(!(config.q>1.0) || config.p<config.q) {
        throw std::invalid_argument("Rebuild parameters must satisfy p >= q > 1");
    }
}

inline size_t GrowCapacity(size_t capacity, double q) {
    size_t grown = static_cast<size_t>(std::ceil(static_cast<double>(capacity) * q));
    return grown>capacity ? grown : capacity+1;
}

inline size_t ShrinkCapacity(size_t capacity, double q, size_t minCapacity) {
    size_t shrunk = static_cast<size_t>(std::ceil(static_cast<double>(capacity) / q));
    return shrunk<minCapacity ? minCapacity : shrunk;
}

// Хеш-таблица, коллизии разрешаются списками (метод цепочек): каждая корзина — динамический массив.
template <typename TKey, typename TElement>
class HashTable : public IDictionary<TKey, TElement>, public IStructureInfo {
public:
    using HashFunc = size_t (*)(const TKey&);
    using Bucket = DynamicArray<Pair<TKey, TElement>>;

private:
    DynamicArray<Bucket> buckets;
    size_t count;
    size_t capacity;
    HashFunc hashFunc;
    HashConfig config;
    size_t collisions;
    size_t rebuilds;

    size_t GetIndex(const TKey& key) const { return hashFunc(key) % capacity; }

    const Pair<TKey, TElement>* FindPair(const TKey& key) const {
        const Bucket& bucket = buckets[GetIndex(key)];
        for(size_t i=0; i<bucket.GetSize(); ++i) {
            if(bucket[i].key==key) { return &bucket[i]; }
        }
        return nullptr;
    }

    void Rehash(size_t newCapacity) {
        DynamicArray<Bucket> fresh(newCapacity);
        for(size_t b=0; b<capacity; ++b) {
            Bucket& old = buckets[b];
            for(size_t i=0; i<old.GetSize(); ++i) {
                size_t index = hashFunc(old[i].key) % newCapacity;
                fresh[index].Add(std::move(old[i]));
            }
        }
        buckets = std::move(fresh);
        capacity = newCapacity;
        ++rebuilds;
    }

    class Iterator : public IIterator<Pair<TKey, TElement>> {
    private:
        DynamicArray<Bucket>* buckets;
        size_t bucketIndex;   // позиция следующего кандидата
        size_t itemIndex;
        Pair<TKey, TElement>* current;

        void Seek() {
            while(bucketIndex<buckets->GetSize() && itemIndex>=(*buckets)[bucketIndex].GetSize()) {
                ++bucketIndex;
                itemIndex = 0;
            }
        }
    public:
        explicit Iterator(DynamicArray<Bucket>* b) : buckets(b), bucketIndex(0), itemIndex(0), current(nullptr) {}

        Pair<TKey, TElement>& GetCurrentItem() override {
            if(current==nullptr) { throw std::out_of_range("Iterator is out of range"); }
            return *current;
        }
        bool HasNext() override {
            Seek();
            return bucketIndex<buckets->GetSize();
        }
        bool Next() override {
            if(!HasNext()) {
                current = nullptr;
                return false;
            }
            current = &(*buckets)[bucketIndex][itemIndex];
            ++itemIndex;
            return true;
        }
    };

public:
    HashTable(HashFunc function, const HashConfig& cfg = HashConfig())
        : buckets(), count(0), capacity(0), hashFunc(function), config(cfg), collisions(0), rebuilds(0) {
        if(function==nullptr) { throw std::invalid_argument("Hash function is null"); }
        ValidateHashConfig(cfg);
        capacity = cfg.initialCapacity;
        buckets = DynamicArray<Bucket>(capacity);
    }
    HashTable(HashFunc function, size_t initialCapacity) : HashTable(function, MakeConfig(initialCapacity)) {}

    void Add(const TKey& key, const TElement& element) override {
        Bucket& existing = buckets[GetIndex(key)];
        for(size_t i=0; i<existing.GetSize(); ++i) {
            if(existing[i].key==key) {
                existing[i].value = element;
                return;
            }
        }
        if(config.autoRebuild && count>=capacity) { Rehash(GrowCapacity(capacity, config.q)); }
        Bucket& bucket = buckets[GetIndex(key)];
        if(!bucket.IsEmpty()) { ++collisions; }
        bucket.Add(Pair<TKey, TElement>(key, element));
        ++count;
    }

    void Remove(const TKey& key) override {
        Bucket& bucket = buckets[GetIndex(key)];
        for(size_t i=0; i<bucket.GetSize(); ++i) {
            if(bucket[i].key==key) {
                if(i+1<bucket.GetSize()) { bucket[i] = std::move(bucket[bucket.GetSize()-1]); }
                bucket.RemoveLast();
                --count;
                if(config.autoRebuild && static_cast<double>(count) <= static_cast<double>(capacity)/config.p) {
                    size_t shrunk = ShrinkCapacity(capacity, config.q, config.initialCapacity);
                    if(shrunk<capacity) { Rehash(shrunk); }
                }
                return;
            }
        }
        throw std::out_of_range("Key is not found in the dictionary");
    }

    bool ContainsKey(const TKey& key) const override { return FindPair(key)!=nullptr; }
    size_t GetCount() const override { return count; }
    size_t GetCapacity() const { return capacity; }

    TElement Get(const TKey& key) const override {
        const Pair<TKey, TElement>* pair = FindPair(key);
        if(pair==nullptr) { throw std::out_of_range("Key is not found in the dictionary"); }
        return pair->value;
    }
    TElement* Find(const TKey& key) override {
        const Pair<TKey, TElement>* pair = FindPair(key);
        return pair==nullptr ? nullptr : const_cast<TElement*>(&pair->value);
    }
    const TElement* Find(const TKey& key) const override {
        const Pair<TKey, TElement>* pair = FindPair(key);
        return pair==nullptr ? nullptr : &pair->value;
    }

    void Clear() override {
        buckets = DynamicArray<Bucket>(config.initialCapacity);
        capacity = config.initialCapacity;
        count = 0;
        collisions = 0;
        rebuilds = 0;
    }

    IIterator<Pair<TKey, TElement>>* CreateIterator() override { return new Iterator(&buckets); }

    size_t GetCollisionCount() const { return collisions; }
    size_t GetRebuildCount() const { return rebuilds; }

    DynamicArray<size_t> GetLoadProfile() const override {
        DynamicArray<size_t> profile(capacity);
        for(size_t i=0; i<capacity; ++i) { profile[i] = buckets[i].GetSize(); }
        return profile;
    }

    StructureStats GetStats() const override {
        StructureStats stats;
        stats.collisions = collisions;
        stats.rebuilds = rebuilds;
        stats.capacity = capacity;
        for(size_t i=0; i<capacity; ++i) {
            if(buckets[i].GetSize()>stats.maxChain) { stats.maxChain = buckets[i].GetSize(); }
        }
        return stats;
    }

private:
    static HashConfig MakeConfig(size_t initialCapacity) {
        HashConfig cfg;
        cfg.initialCapacity = initialCapacity;
        return cfg;
    }
};
