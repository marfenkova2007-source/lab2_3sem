#pragma once
#include <string>
#include "DynamicArray.hpp"
#include "Utf8.hpp"

// Слово исходного текста. text — как написано, key — ключ для указателя (после нормализации).
// Токен с пустым key (например, «—») занимает место на странице, но в указатель не попадает.
struct Token {
    std::string text;
    std::string key;
    size_t line;   // номер строки исходного текста, с 1
};

inline bool IsSeparator(char c) {
    return c==' ' || c=='\t' || c=='\r' || c=='\v' || c=='\f';
}

// Делит текст на слова по пробелам; перевод строки тоже разделитель, но увеличивает номер строки.
inline DynamicArray<Token> Tokenize(const std::string& text, bool normalize) {
    DynamicArray<Token> tokens;
    std::string word;
    size_t line = 1;

    auto flush = [&]() {
        if(word.empty()) { return; }
        Token token;
        token.text = word;
        token.key = normalize ? Utf8::Normalize(word) : word;
        token.line = line;
        tokens.Add(token);
        word.clear();
    };

    for(char c : text) {
        if(c=='\n') { flush(); ++line; }
        else if(IsSeparator(c)) { flush(); }
        else { word.push_back(c); }
    }
    flush();
    return tokens;
}
