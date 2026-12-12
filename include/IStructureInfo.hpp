#pragma once
#include <cstddef>
#include "DynamicArray.hpp"

// Статистика структуры: нужна для замеров и для визуализации.
struct StructureStats {
    size_t height = 0;       // высота дерева (для хеш-таблиц 0)
    size_t collisions = 0;   // коллизии при вставке (хеш-таблицы)
    size_t rebuilds = 0;     // повороты (АВЛ) или перестройки (хеш-таблицы)
    size_t maxChain = 0;     // самая длинная цепочка / самая длинная проба
    size_t capacity = 0;     // вместимость (для деревьев = число элементов)
};

class IStructureInfo {
public:
    virtual ~IStructureInfo() {}
    virtual StructureStats GetStats() const = 0;
    // Для хеш-таблиц: цепочки — длина корзины; открытая адресация — 0 пусто, 1 занято, 2 удалено.
    virtual DynamicArray<size_t> GetLoadProfile() const { return DynamicArray<size_t>(); }
};
