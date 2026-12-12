#pragma once
#include <stdexcept>
#include "HashTable.hpp"

enum class ProbeKind { Linear, Quadratic };

// Хеш-таблица с открытой адресацией: коллизии разрешаются смещением адреса (пробированием).
// Удалённые ячейки помечаются как «удалено» (tombstone), чтобы не рвать цепочки проб.
template <typename TKey, typename TElement>
class HashTableOpen : public IDictionary<TKey, TElement>, public IStructureInfo {
public:
    using HashFunc = size_t (*)(const TKey&);

private:
    enum class SlotState : unsigned char { Empty, Used, Deleted };

    struct Slot {
        Pair<TKey, TElement> item;
        SlotState state;
        Slot() : item(), state(SlotState::Empty) {}
    };

    static constexpr size_t NotFound = static_cast<size_t>(-1);

    DynamicArray<Slot> cells;
    size_t count;
    size_t tombstones;
    size_t capacity;
    HashFunc hashFunc;
    HashConfig config;
    ProbeKind probe;
    size_t collisions;
    size_t rebuilds;
    size_t maxProbe;

    size_t ProbeIndex(size_t hash, size_t step, size_t cap) const {
        if(probe==ProbeKind::Linear) { return (hash + step) % cap; }
        return (hash + step*(step+1)/2) % cap;   // треугольные числа: обходит все ячейки при cap = 2^k
    }

    size_t FindSlot(const TKey& key) const {
        size_t hash = hashFunc(key);
        for(size_t step=0; step<capacity; ++step) {
            const Slot& slot = cells[ProbeIndex(hash, step, capacity)];
            if(slot.state==SlotState::Empty) { return NotFound; }
            if(slot.state==SlotState::Used && slot.item.key==key) { return ProbeIndex(hash, step, capacity); }
        }
        return NotFound;
    }

    // Кладёт пару в первую свободную (пустую или удалённую) ячейку цепочки проб.
    // Возвращает число сделанных проб или 0, если место не нашлось.
    static bool PlaceInto(DynamicArray<Slot>& target, size_t cap, ProbeKind kind, size_t hash,
                          const Pair<TKey, TElement>& item, size_t& probes, bool& reusedTombstone) {
        for(size_t step=0; step<cap; ++step) {
            size_t index = (kind==ProbeKind::Linear) ? (hash + step) % cap : (hash + step*(step+1)/2) % cap;
            Slot& slot = target[index];
            if(slot.state!=SlotState::Used) {
                reusedTombstone = (slot.state==SlotState::Deleted);
                slot.item = item;
                slot.state = SlotState::Used;
                probes = step+1;
                return true;
            }
        }
        return false;
    }

    void Rehash(size_t newCapacity) {
        for(;;) {
            DynamicArray<Slot> fresh(newCapacity);
            bool ok = true;
            for(size_t i=0; i<capacity && ok; ++i) {
                if(cells[i].state!=SlotState::Used) { continue; }
                size_t probes = 0;
                bool reused = false;
                ok = PlaceInto(fresh, newCapacity, probe, hashFunc(cells[i].item.key), cells[i].item, probes, reused);
            }
            if(ok) {
                cells = std::move(fresh);
                capacity = newCapacity;
                tombstones = 0;
                ++rebuilds;
                return;
            }
            newCapacity = GrowCapacity(newCapacity, config.q);   // квадратичные пробы могли не найти место
        }
    }

    void Insert(const TKey& key, const TElement& element) {
        Pair<TKey, TElement> item(key, element);
        for(;;) {
            size_t probes = 0;
            bool reused = false;
            if(PlaceInto(cells, capacity, probe, hashFunc(key), item, probes, reused)) {
                ++count;
                if(reused) { --tombstones; }
                collisions += probes-1;
                if(probes>maxProbe) { maxProbe = probes; }
                return;
            }
            if(!config.autoRebuild) { throw std::length_error("Hash table is full"); }
            Rehash(GrowCapacity(capacity, config.q));
        }
    }

    class Iterator : public IIterator<Pair<TKey, TElement>> {
    private:
        DynamicArray<Slot>* cells;
        size_t next;
        Pair<TKey, TElement>* current;

        void Seek() {
            while(next<cells->GetSize() && (*cells)[next].state!=SlotState::Used) { ++next; }
        }
    public:
        explicit Iterator(DynamicArray<Slot>* s) : cells(s), next(0), current(nullptr) {}

        Pair<TKey, TElement>& GetCurrentItem() override {
            if(current==nullptr) { throw std::out_of_range("Iterator is out of range"); }
            return *current;
        }
        bool HasNext() override {
            Seek();
            return next<cells->GetSize();
        }
        bool Next() override {
            if(!HasNext()) {
                current = nullptr;
                return false;
            }
            current = &(*cells)[next].item;
            ++next;
            return true;
        }
    };

public:
    HashTableOpen(HashFunc function, const HashConfig& cfg = HashConfig(), ProbeKind kind = ProbeKind::Linear)
        : cells(), count(0), tombstones(0), capacity(0), hashFunc(function), config(cfg), probe(kind),
          collisions(0), rebuilds(0), maxProbe(0) {
        if(function==nullptr) { throw std::invalid_argument("Hash function is null"); }
        ValidateHashConfig(cfg);
        capacity = cfg.initialCapacity;
        cells = DynamicArray<Slot>(capacity);
    }

    void Add(const TKey& key, const TElement& element) override {
        size_t found = FindSlot(key);
        if(found!=NotFound) {
            cells[found].item.value = element;
            return;
        }
        // загрузка (с учётом удалённых ячеек) не выше 3/4
        if(config.autoRebuild && (count + tombstones + 1)*4 > capacity*3) {
            if((count+1)*4 > capacity*3) { Rehash(GrowCapacity(capacity, config.q)); }
            else { Rehash(capacity); }   // много «удалённых»: просто очищаем таблицу
        }
        Insert(key, element);
    }

    void Remove(const TKey& key) override {
        size_t found = FindSlot(key);
        if(found==NotFound) { throw std::out_of_range("Key is not found in the dictionary"); }
        cells[found].state = SlotState::Deleted;
        cells[found].item = Pair<TKey, TElement>();
        --count;
        ++tombstones;
        if(config.autoRebuild && static_cast<double>(count) <= static_cast<double>(capacity)/config.p) {
            size_t shrunk = ShrinkCapacity(capacity, config.q, config.initialCapacity);
            if(shrunk<capacity) { Rehash(shrunk); }
        }
    }

    bool ContainsKey(const TKey& key) const override { return FindSlot(key)!=NotFound; }
    size_t GetCount() const override { return count; }
    size_t GetCapacity() const { return capacity; }

    TElement Get(const TKey& key) const override {
        size_t found = FindSlot(key);
        if(found==NotFound) { throw std::out_of_range("Key is not found in the dictionary"); }
        return cells[found].item.value;
    }
    TElement* Find(const TKey& key) override {
        size_t found = FindSlot(key);
        return found==NotFound ? nullptr : &cells[found].item.value;
    }
    const TElement* Find(const TKey& key) const override {
        size_t found = FindSlot(key);
        return found==NotFound ? nullptr : &cells[found].item.value;
    }

    void Clear() override {
        cells = DynamicArray<Slot>(config.initialCapacity);
        capacity = config.initialCapacity;
        count = 0;
        tombstones = 0;
        collisions = 0;
        rebuilds = 0;
        maxProbe = 0;
    }

    IIterator<Pair<TKey, TElement>>* CreateIterator() override { return new Iterator(&cells); }

    size_t GetCollisionCount() const { return collisions; }
    size_t GetRebuildCount() const { return rebuilds; }

    DynamicArray<size_t> GetLoadProfile() const override {
        DynamicArray<size_t> profile(capacity);
        for(size_t i=0; i<capacity; ++i) {
            if(cells[i].state==SlotState::Used) { profile[i] = 1; }
            else if(cells[i].state==SlotState::Deleted) { profile[i] = 2; }
        }
        return profile;
    }

    StructureStats GetStats() const override {
        StructureStats stats;
        stats.collisions = collisions;
        stats.rebuilds = rebuilds;
        stats.maxChain = maxProbe;
        stats.capacity = capacity;
        return stats;
    }
};
