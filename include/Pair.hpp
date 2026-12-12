#pragma once

// Пара «ключ — значение». Хранится в узлах деревьев и в ячейках хеш-таблиц.
template <typename TKey, typename TElement>
struct Pair {
    TKey key;
    TElement value;

    Pair() : key(), value() {}
    Pair(const TKey& k, const TElement& v) : key(k), value(v) {}
};
