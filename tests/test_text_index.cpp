#include <gtest/gtest.h>
#include "TextIndex.hpp"
#include "SampleText.hpp"

static const Structure kAll[] = { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen };

static IndexOptions Options(Structure s, size_t pageSize = 40) {
    IndexOptions o;
    o.pageSize = pageSize;
    o.dict.structure = s;
    return o;
}

TEST(TextIndex, EmptyTextGivesEmptyIndex) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        TextIndex index;
        index.Build("", Options(s));
        EXPECT_EQ(index.GetCount(), 0u);
        EXPECT_EQ(index.GetPageCount(), 0u);
        EXPECT_EQ(index.GetSortedEntries().GetSize(), 0u);
        EXPECT_EQ(index.Lookup("слово"), nullptr);
    }
}

TEST(TextIndex, FindsWordWithPageAndLine) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        TextIndex index;
        // страница 1 вмещает 20 символов: "aaaa bbbb cccc" (14), "dddd" не влезает (19 <= 20 — влезает)
        index.Build("aaaa bbbb cccc\ndddd eeee ffff\ngggg aaaa", Options(s));
        const PositionList* list = index.Lookup("aaaa");
        ASSERT_NE(list, nullptr);
        ASSERT_EQ(list->GetSize(), 2u);
        EXPECT_EQ((*list)[0].line, 1u);
        EXPECT_EQ((*list)[0].page, 1u);
        EXPECT_EQ((*list)[1].line, 3u);
        EXPECT_GE((*list)[1].page, 2u);
    }
}

TEST(TextIndex, RepeatedWordOnSamePositionIsNotDuplicated) {
    TextIndex index;
    index.Build("да да да да", Options(Structure::Avl, 1000));
    const PositionList* list = index.Lookup("да");
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(list->GetSize(), 1u);   // одна страница, одна строка
}

TEST(TextIndex, NormalizationMergesCaseAndPunctuation) {
    TextIndex index;
    index.Build("Слово, слово. СЛОВО! «слово»", Options(Structure::Avl, 1000));
    EXPECT_EQ(index.GetCount(), 1u);
    EXPECT_NE(index.Lookup("слово"), nullptr);
    EXPECT_NE(index.Lookup("Слово!"), nullptr);   // запрос нормализуется так же

    IndexOptions raw = Options(Structure::Avl, 1000);
    raw.normalize = false;
    index.Build("Слово, слово. СЛОВО!", raw);
    EXPECT_EQ(index.GetCount(), 3u);
    EXPECT_EQ(index.Lookup("слово"), nullptr);    // точное совпадение: «слово» без точки отсутствует
}

TEST(TextIndex, PunctuationOnlyTokensAreNotIndexed) {
    TextIndex index;
    index.Build("а — б ... в", Options(Structure::HashChain, 1000));
    EXPECT_EQ(index.GetCount(), 3u);
}

TEST(TextIndex, EntriesAreSortedAlphabeticallyForEveryStructure) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        TextIndex index;
        index.Build("яблоко арбуз груша банан вишня апельсин", Options(s));
        DynamicArray<IndexEntry> entries = index.GetSortedEntries();
        ASSERT_EQ(entries.GetSize(), 6u);
        for(size_t i=1; i<entries.GetSize(); ++i) { EXPECT_TRUE(entries[i-1].word < entries[i].word); }
        EXPECT_EQ(entries[0].word, "апельсин");
        EXPECT_EQ(entries[5].word, "яблоко");
    }
}

TEST(TextIndex, PrefixSearch) {
    TextIndex index;
    index.Build("арбуз апельсин банан абрикос", Options(Structure::Avl));
    DynamicArray<IndexEntry> found = index.FindByPrefix("А");
    ASSERT_EQ(found.GetSize(), 3u);
    EXPECT_EQ(found[0].word, "абрикос");
    EXPECT_EQ(index.FindByPrefix("я").GetSize(), 0u);
    EXPECT_EQ(index.FindByPrefix("").GetSize(), 4u);
}

TEST(TextIndex, AllStructuresGiveIdenticalIndex) {
    std::string text = GenerateText(3000, 7);
    TextIndex reference;
    reference.Build(text, Options(Structure::Avl, 120));
    DynamicArray<IndexEntry> expected = reference.GetSortedEntries();
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        TextIndex index;
        index.Build(text, Options(s, 120));
        DynamicArray<IndexEntry> actual = index.GetSortedEntries();
        ASSERT_EQ(actual.GetSize(), expected.GetSize());
        for(size_t i=0; i<expected.GetSize(); ++i) {
            ASSERT_EQ(actual[i].word, expected[i].word);
            ASSERT_EQ(actual[i].positions.GetSize(), expected[i].positions.GetSize());
            for(size_t k=0; k<expected[i].positions.GetSize(); ++k) {
                EXPECT_TRUE(actual[i].positions[k]==expected[i].positions[k]);
            }
        }
        std::string report;
        EXPECT_TRUE(index.Verify(report));
    }
}

TEST(TextIndex, BuildFailureKeepsPreviousState) {
    TextIndex index;
    index.Build("один два три", Options(Structure::Avl));
    EXPECT_THROW(index.Build("другой текст", Options(Structure::Avl, 0)), std::invalid_argument);
    EXPECT_EQ(index.GetCount(), 3u);
    EXPECT_NE(index.Lookup("два"), nullptr);
}

TEST(TextIndex, PageTextReproducesPage) {
    TextIndex index;
    index.Build("aaaa bbbb cccc dddd eeee", Options(Structure::Avl, 20));
    EXPECT_EQ(index.GetPageText(1), "aaaa bbbb");   // первая страница: 10 символов
    EXPECT_THROW(index.GetPageText(0), std::out_of_range);
    EXPECT_THROW(index.GetPageText(99), std::out_of_range);
}

TEST(TextIndex, TreeRootAvailableOnlyForTrees) {
    TextIndex index;
    index.Build("b a c", Options(Structure::Avl));
    ASSERT_NE(index.GetTreeRoot(), nullptr);
    EXPECT_EQ(index.GetTreeRoot()->item.key, "b");
    index.Build("b a c", Options(Structure::HashChain));
    EXPECT_EQ(index.GetTreeRoot(), nullptr);
    EXPECT_GE(index.GetLoadProfile().GetSize(), 1u);
}
