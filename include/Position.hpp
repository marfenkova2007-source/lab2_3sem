#pragma once
#include <cstddef>

// Место вхождения слова: страница и строка исходного текста (обе нумеруются с 1).
struct Position {
    size_t page;
    size_t line;

    bool operator==(const Position& other) const { return page==other.page && line==other.line; }
    bool operator!=(const Position& other) const { return !(*this==other); }
};
