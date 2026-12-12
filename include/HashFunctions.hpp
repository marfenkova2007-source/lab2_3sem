#pragma once
#include <string>
#include <cstddef>

// Хеш-функции для строк. Сумма кодов нарочно плохая — на ней хорошо видны коллизии.
inline size_t HashPolynomial(const std::string& s) {
    size_t h = 0;
    for(unsigned char c : s) { h = h*131 + c; }
    return h;
}

inline size_t HashFnv1a(const std::string& s) {
    unsigned long long h = 14695981039346656037ULL;
    for(unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return static_cast<size_t>(h);
}

inline size_t HashCharSum(const std::string& s) {
    size_t h = 0;
    for(unsigned char c : s) { h += c; }
    return h;
}
