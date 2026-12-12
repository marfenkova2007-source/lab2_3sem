#pragma once
#include <cstddef>
#include <stdexcept>
#include "Pair.hpp"

// Итератор по коллекции. Изначально стоит «перед первым» элементом: нужно вызвать Next().
template <typename TElement>
class IIterator {
public:
    virtual ~IIterator() {}

    virtual TElement& GetCurrentItem() = 0;   // исключение out_of_range, если итератор вне коллекции
    virtual bool HasNext() = 0;
    virtual bool Next() = 0;                  // true, если удалось перейти к следующему

    bool TryGetCurrentItem(TElement& element) {
        try { element = GetCurrentItem(); return true; }
        catch(const std::out_of_range&) { return false; }
    }
};

// Ассоциативная память. Реализуется деревьями и хеш-таблицами.
template <typename TKey, typename TElement>
class IDictionary {
public:
    virtual ~IDictionary() {}

    virtual void Add(const TKey& key, const TElement& element) = 0;   // существующий ключ — значение заменяется
    virtual void Remove(const TKey& key) = 0;                          // нет ключа — out_of_range
    virtual bool ContainsKey(const TKey& key) const = 0;
    virtual size_t GetCount() const = 0;
    virtual TElement Get(const TKey& key) const = 0;                   // нет ключа — out_of_range
    virtual TElement* Find(const TKey& key) = 0;                       // nullptr, если нет ключа
    virtual const TElement* Find(const TKey& key) const = 0;
    virtual void Clear() = 0;

    // Вызывающий удаляет итератор сам (delete). Порядок обхода зависит от структуры.
    virtual IIterator<Pair<TKey, TElement>>* CreateIterator() = 0;
};
