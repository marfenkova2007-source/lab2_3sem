#pragma once
#include <stdexcept>
#include "DynamicArray.hpp"
#include "Tokenizer.hpp"

struct Page {
    size_t firstToken;   // индекс первого слова страницы
    size_t tokenCount;
    size_t usedChars;    // сумма длин слов + (N-1) пробелов
    size_t capacity;     // сколько символов разрешено на этой странице
};

struct PaginationResult {
    DynamicArray<Page> pages;
    DynamicArray<size_t> pageOfToken;   // номер страницы (с 1) для каждого слова
};

// Вместимость страницы по правилам задания: первая — не больше половины,
// каждая десятая — не больше 3/4, остальные — полный размер.
inline size_t PageCapacity(size_t pageNumber, size_t pageSize) {
    if(pageNumber%10==0) { return pageSize*3/4; }
    if(pageNumber==1) { return pageSize/2; }
    return pageSize;
}

// Размер страницы задан в символах (И-4.1). Слово, которое не помещается даже на пустую страницу,
// занимает страницу целиком одно — иначе алгоритм не продвинулся бы вперёд.
inline PaginationResult Paginate(const DynamicArray<Token>& tokens, size_t pageSize) {
    if(pageSize==0) { throw std::invalid_argument("Page size must be >0"); }

    PaginationResult result;
    Page current = { 0, 0, 0, PageCapacity(1, pageSize) };
    bool open = false;

    for(size_t i=0; i<tokens.GetSize(); ++i) {
        size_t length = Utf8::Length(tokens[i].text);
        if(!open) {
            current = Page{ i, 0, 0, PageCapacity(result.pages.GetSize()+1, pageSize) };
            open = true;
        }
        size_t needed = current.tokenCount==0 ? length : current.usedChars + 1 + length;
        if(current.tokenCount>0 && needed>current.capacity) {
            result.pages.Add(current);
            current = Page{ i, 0, 0, PageCapacity(result.pages.GetSize()+1, pageSize) };
            needed = length;
        }
        ++current.tokenCount;
        current.usedChars = needed;
        result.pageOfToken.Add(result.pages.GetSize()+1);
    }
    if(open) { result.pages.Add(current); }
    return result;
}
