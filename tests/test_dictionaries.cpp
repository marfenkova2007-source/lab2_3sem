// Общие тесты для всех четырёх реализаций IDictionary: дерево, АВЛ, хеш (списки), хеш (адресация).
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include "DictionaryFactory.hpp"

static const Structure kAll[] = { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen };

static IDictionary<std::string, int>* Make(Structure s, size_t capacity = 4) {
    DictionaryOptions options;
    options.structure = s;
    options.hashConfig.initialCapacity = capacity;
    return CreateStringDictionary<int>(options);
}

TEST(Dictionary, EmptyDictionary) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        EXPECT_EQ(d->GetCount(), 0u);
        EXPECT_FALSE(d->ContainsKey("a"));
        EXPECT_THROW(d->Get("a"), std::out_of_range);
        EXPECT_EQ(d->Find("a"), nullptr);
        delete d;
    }
}

TEST(Dictionary, AddAndGet) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        d->Add("m", 1); d->Add("c", 2); d->Add("x", 3);
        EXPECT_EQ(d->GetCount(), 3u);
        EXPECT_EQ(d->Get("m"), 1);
        EXPECT_EQ(d->Get("c"), 2);
        EXPECT_EQ(d->Get("x"), 3);
        EXPECT_TRUE(d->ContainsKey("c"));
        EXPECT_FALSE(d->ContainsKey("zzz"));
        delete d;
    }
}

TEST(Dictionary, DuplicateKeyOverwritesValue) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        d->Add("k", 10);
        d->Add("k", 99);
        EXPECT_EQ(d->GetCount(), 1u);
        EXPECT_EQ(d->Get("k"), 99);
        delete d;
    }
}

TEST(Dictionary, FindAllowsModification) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        d->Add("k", 1);
        int* value = d->Find("k");
        ASSERT_NE(value, nullptr);
        *value = 42;
        EXPECT_EQ(d->Get("k"), 42);
        delete d;
    }
}

TEST(Dictionary, RemoveExistingAndMissing) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        d->Add("a", 1); d->Add("b", 2); d->Add("c", 3);
        d->Remove("b");
        EXPECT_FALSE(d->ContainsKey("b"));
        EXPECT_TRUE(d->ContainsKey("a"));
        EXPECT_TRUE(d->ContainsKey("c"));
        EXPECT_EQ(d->GetCount(), 2u);
        EXPECT_THROW(d->Remove("b"), std::out_of_range);
        EXPECT_THROW(d->Remove("nothing"), std::out_of_range);
        delete d;
    }
}

TEST(Dictionary, ManyKeysAddRemoveAndClear) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        const int n = 2000;
        for(int i=0; i<n; ++i) { d->Add("key" + std::to_string((i*7919)%n), i); }
        EXPECT_EQ(d->GetCount(), static_cast<size_t>(n));
        for(int i=0; i<n; i+=2) { d->Remove("key" + std::to_string(i)); }
        EXPECT_EQ(d->GetCount(), static_cast<size_t>(n/2));
        for(int i=0; i<n; ++i) { EXPECT_EQ(d->ContainsKey("key" + std::to_string(i)), i%2==1); }
        d->Clear();
        EXPECT_EQ(d->GetCount(), 0u);
        d->Add("again", 1);
        EXPECT_EQ(d->Get("again"), 1);
        delete d;
    }
}

TEST(Dictionary, IteratorVisitsEveryElementOnce) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        for(int i=0; i<50; ++i) { d->Add("w" + std::to_string(i), i); }
        IIterator<Pair<std::string, int>>* it = d->CreateIterator();
        int sum = 0;
        size_t visited = 0;
        while(it->HasNext()) {
            EXPECT_TRUE(it->Next());
            sum += it->GetCurrentItem().value;
            ++visited;
        }
        EXPECT_EQ(visited, 50u);
        EXPECT_EQ(sum, 49*50/2);
        EXPECT_FALSE(it->Next());
        EXPECT_THROW(it->GetCurrentItem(), std::out_of_range);
        Pair<std::string, int> out;
        EXPECT_FALSE(it->TryGetCurrentItem(out));
        delete it;
        delete d;
    }
}

TEST(Dictionary, IteratorOnEmptyAndBeforeFirst) {
    for(Structure s : kAll) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        IIterator<Pair<std::string, int>>* it = d->CreateIterator();
        EXPECT_FALSE(it->HasNext());
        EXPECT_FALSE(it->Next());
        delete it;
        d->Add("a", 1);
        it = d->CreateIterator();
        EXPECT_THROW(it->GetCurrentItem(), std::out_of_range);   // ещё не вызвали Next
        EXPECT_TRUE(it->Next());
        Pair<std::string, int> out;
        EXPECT_TRUE(it->TryGetCurrentItem(out));
        EXPECT_EQ(out.key, "a");
        delete it;
        delete d;
    }
}

TEST(Dictionary, TreeIteratorGivesSortedKeys) {
    for(Structure s : { Structure::Bst, Structure::Avl }) {
        SCOPED_TRACE(StructureId(s));
        IDictionary<std::string, int>* d = Make(s);
        d->Add("pear", 1); d->Add("apple", 2); d->Add("fig", 3); d->Add("zebra", 4); d->Add("banana", 5);
        IIterator<Pair<std::string, int>>* it = d->CreateIterator();
        std::string previous;
        while(it->Next()) {
            EXPECT_TRUE(previous < it->GetCurrentItem().key);
            previous = it->GetCurrentItem().key;
        }
        delete it;
        delete d;
    }
}
