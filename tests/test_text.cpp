#include <gtest/gtest.h>
#include "Utf8.hpp"
#include "Tokenizer.hpp"
#include "Paginator.hpp"

TEST(Utf8, LengthCountsCharactersNotBytes) {
    EXPECT_EQ(Utf8::Length("Привет"), 6u);
    EXPECT_EQ(Utf8::Length("hello"), 5u);
    EXPECT_EQ(Utf8::Length(""), 0u);
}

TEST(Utf8, NormalizeLowercasesCyrillicAndLatin) {
    EXPECT_EQ(Utf8::Normalize("Привет"), "привет");
    EXPECT_EQ(Utf8::Normalize("ЁЖ"), "ёж");
    EXPECT_EQ(Utf8::Normalize("Hello"), "hello");
}

TEST(Utf8, NormalizeTrimsPunctuationOnlyAtEdges) {
    EXPECT_EQ(Utf8::Normalize("«слово»,"), "слово");
    EXPECT_EQ(Utf8::Normalize("кто-то."), "кто-то");
    EXPECT_EQ(Utf8::Normalize("..."), "");
    EXPECT_EQ(Utf8::Normalize("—"), "");
    EXPECT_EQ(Utf8::Normalize("42!"), "42");
}

TEST(Utf8, InvalidBytesDoNotCrash) {
    std::string broken = "ab\xFF\xC3";
    EXPECT_NO_THROW(Utf8::Normalize(broken));
    EXPECT_NO_THROW(Utf8::Length(broken));
}

TEST(Tokenizer, SplitsBySpacesAndTracksLines) {
    DynamicArray<Token> t = Tokenize("a b\nc  d\n\ne", false);
    ASSERT_EQ(t.GetSize(), 5u);
    EXPECT_EQ(t[0].text, "a"); EXPECT_EQ(t[0].line, 1u);
    EXPECT_EQ(t[1].text, "b"); EXPECT_EQ(t[1].line, 1u);
    EXPECT_EQ(t[2].text, "c"); EXPECT_EQ(t[2].line, 2u);
    EXPECT_EQ(t[3].text, "d"); EXPECT_EQ(t[3].line, 2u);
    EXPECT_EQ(t[4].text, "e"); EXPECT_EQ(t[4].line, 4u);   // пустая строка тоже считается
}

TEST(Tokenizer, EmptyAndBlankTextGiveNoTokens) {
    EXPECT_EQ(Tokenize("", true).GetSize(), 0u);
    EXPECT_EQ(Tokenize("  \n \t\r\n ", true).GetSize(), 0u);
}

TEST(Tokenizer, WindowsLineEndingsAreHandled) {
    DynamicArray<Token> t = Tokenize("a\r\nb", false);
    ASSERT_EQ(t.GetSize(), 2u);
    EXPECT_EQ(t[0].text, "a");
    EXPECT_EQ(t[1].line, 2u);
}

TEST(Tokenizer, NormalizationFillsKeys) {
    DynamicArray<Token> t = Tokenize("Слово, — слово.", true);
    ASSERT_EQ(t.GetSize(), 3u);
    EXPECT_EQ(t[0].key, "слово");
    EXPECT_EQ(t[1].key, "");        // тире занимает место на странице, но не индексируется
    EXPECT_EQ(t[2].key, "слово");
    EXPECT_EQ(t[0].text, "Слово,");
}

static DynamicArray<Token> Words(size_t count, size_t length) {
    DynamicArray<Token> tokens;
    for(size_t i=0; i<count; ++i) {
        Token token;
        token.text = std::string(length, 'a');
        token.key = token.text;
        token.line = 1;
        tokens.Add(token);
    }
    return tokens;
}

TEST(Paginator, PageCapacityRules) {
    EXPECT_EQ(PageCapacity(1, 100), 50u);    // первая — не больше половины
    EXPECT_EQ(PageCapacity(2, 100), 100u);
    EXPECT_EQ(PageCapacity(9, 100), 100u);
    EXPECT_EQ(PageCapacity(10, 100), 75u);   // десятая — не больше 3/4
    EXPECT_EQ(PageCapacity(11, 100), 100u);
    EXPECT_EQ(PageCapacity(20, 100), 75u);
}

TEST(Paginator, SpacesAreCounted) {
    // слова по 4 буквы; на страницу размером 100 (первая — 50): 4 слова = 16+3 = 19 символов...
    // слов по 10 букв: на первой странице (50) влезет 4 слова: 40+3 = 43, пятое дало бы 54 > 50
    PaginationResult r = Paginate(Words(5, 10), 100);
    ASSERT_EQ(r.pages.GetSize(), 2u);
    EXPECT_EQ(r.pages[0].tokenCount, 4u);
    EXPECT_EQ(r.pages[0].usedChars, 43u);
    EXPECT_EQ(r.pages[1].tokenCount, 1u);
    EXPECT_EQ(r.pageOfToken[3], 1u);
    EXPECT_EQ(r.pageOfToken[4], 2u);
}

TEST(Paginator, ExactFitStaysOnPage) {
    // 5 слов по 9 букв: 45+4 = 49 <= 50 — все на первой странице; шестое: 49+1+9 = 59 > 50
    PaginationResult r = Paginate(Words(6, 9), 100);
    EXPECT_EQ(r.pages[0].tokenCount, 5u);
    EXPECT_EQ(r.pages[0].usedChars, 49u);
    PaginationResult exact = Paginate(Words(1, 50), 100);   // ровно половина — допустимо
    EXPECT_EQ(exact.pages.GetSize(), 1u);
}

TEST(Paginator, EveryTenthPageIsThreeQuarters) {
    // слова по 10 букв, размер 100: стр.1 — 4 слова, стр.2..9 — по 9 слов (99), стр.10 (75) — 6 слов (65)
    PaginationResult r = Paginate(Words(200, 10), 100);
    ASSERT_GE(r.pages.GetSize(), 11u);
    EXPECT_EQ(r.pages[0].tokenCount, 4u);
    EXPECT_EQ(r.pages[1].tokenCount, 9u);
    EXPECT_EQ(r.pages[9].tokenCount, 6u);
    EXPECT_LE(r.pages[9].usedChars, 75u);
    EXPECT_EQ(r.pages[10].tokenCount, 9u);
    for(size_t i=0; i<r.pages.GetSize(); ++i) { EXPECT_LE(r.pages[i].usedChars, r.pages[i].capacity); }
}

TEST(Paginator, LengthIsInCharactersForCyrillic) {
    DynamicArray<Token> tokens;
    for(int i=0; i<2; ++i) {
        Token t;
        t.text = "словослово";   // 10 символов, 20 байт
        t.key = t.text;
        t.line = 1;
        tokens.Add(t);
    }
    // 10 + 1 + 10 = 21 символ: при размере 42 первая страница (21) вмещает оба слова.
    PaginationResult r = Paginate(tokens, 42);
    EXPECT_EQ(r.pages.GetSize(), 1u);
    EXPECT_EQ(r.pages[0].usedChars, 21u);
}

TEST(Paginator, WordLongerThanPageGetsItsOwnPage) {
    DynamicArray<Token> tokens = Words(3, 30);
    PaginationResult r = Paginate(tokens, 10);
    EXPECT_EQ(r.pages.GetSize(), 3u);
    for(size_t i=0; i<3; ++i) { EXPECT_EQ(r.pages[i].tokenCount, 1u); }
}

TEST(Paginator, EmptyTextAndZeroSize) {
    DynamicArray<Token> none;
    EXPECT_EQ(Paginate(none, 100).pages.GetSize(), 0u);
    EXPECT_THROW(Paginate(Words(3, 3), 0), std::invalid_argument);
}
