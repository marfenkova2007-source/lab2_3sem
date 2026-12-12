#include <gtest/gtest.h>
#include <string>
#include "HashTable.hpp"
#include "HashTableOpen.hpp"
#include "HashFunctions.hpp"

static size_t HashInt(const int& key) { return static_cast<size_t>(key); }

TEST(HashTable, ZeroCapacityThrows) {
    EXPECT_THROW((HashTable<int, int>(HashInt, 0)), std::invalid_argument);
    HashConfig bad;
    bad.p = 1.5; bad.q = 2.0;   // нужно p >= q
    EXPECT_THROW((HashTable<int, int>(HashInt, bad)), std::invalid_argument);
    bad.p = 4.0; bad.q = 1.0;   // нужно q > 1
    EXPECT_THROW((HashTableOpen<int, int>(HashInt, bad)), std::invalid_argument);
    EXPECT_THROW((HashTable<int, int>(nullptr, 5)), std::invalid_argument);
}

TEST(HashTable, CapacityIsStored) {
    HashTable<int, int> table(HashInt, 7);
    EXPECT_EQ(table.GetCapacity(), 7u);
}

TEST(HashTable, CollisionsAreResolvedWithLists) {
    HashConfig cfg;
    cfg.initialCapacity = 5;
    cfg.autoRebuild = false;   // без перестройки ключи 1, 6, 11 точно попадают в одну корзину
    HashTable<int, int> table(HashInt, cfg);
    table.Add(1, 10); table.Add(6, 60); table.Add(11, 110);
    EXPECT_EQ(table.GetCapacity(), 5u);
    EXPECT_EQ(table.GetStats().maxChain, 3u);
    EXPECT_EQ(table.GetCollisionCount(), 2u);
    EXPECT_EQ(table.Get(6), 60);
    table.Remove(6);
    EXPECT_FALSE(table.ContainsKey(6));
    EXPECT_EQ(table.Get(1), 10);
    EXPECT_EQ(table.Get(11), 110);
    EXPECT_EQ(table.GetCount(), 2u);
}

TEST(HashTable, GrowsWhenFullAndShrinksWhenSparse) {
    HashConfig cfg;
    cfg.initialCapacity = 4;
    cfg.p = 4.0; cfg.q = 2.0;
    HashTable<int, int> table(HashInt, cfg);
    for(int i=0; i<100; ++i) { table.Add(i, i); }
    EXPECT_GE(table.GetCapacity(), 100u);
    EXPECT_GE(table.GetRebuildCount(), 1u);
    size_t big = table.GetCapacity();
    for(int i=0; i<97; ++i) { table.Remove(i); }
    EXPECT_LT(table.GetCapacity(), big);
    EXPECT_GE(table.GetCapacity(), 4u);          // не меньше начальной вместимости
    for(int i=97; i<100; ++i) { EXPECT_EQ(table.Get(i), i); }   // данные после сжатия целы
}

TEST(HashTable, NoRebuildWhenDisabled) {
    HashConfig cfg;
    cfg.initialCapacity = 4;
    cfg.autoRebuild = false;
    HashTable<int, int> table(HashInt, cfg);
    for(int i=0; i<100; ++i) { table.Add(i, i); }
    EXPECT_EQ(table.GetCapacity(), 4u);
    EXPECT_EQ(table.GetRebuildCount(), 0u);
}

TEST(HashTableOpen, LinearAndQuadraticProbing) {
    for(ProbeKind kind : { ProbeKind::Linear, ProbeKind::Quadratic }) {
        HashConfig cfg;
        cfg.initialCapacity = 8;
        HashTableOpen<int, int> table(HashInt, cfg, kind);
        for(int i=0; i<500; ++i) { table.Add(i*8, i); }   // все ключи с одинаковым остатком: сплошные коллизии
        EXPECT_EQ(table.GetCount(), 500u);
        for(int i=0; i<500; ++i) { EXPECT_EQ(table.Get(i*8), i); }
        EXPECT_GT(table.GetCollisionCount(), 0u);
    }
}

TEST(HashTableOpen, TombstonesDoNotBreakSearch) {
    HashConfig cfg;
    cfg.initialCapacity = 16;
    cfg.autoRebuild = false;
    HashTableOpen<int, int> table(HashInt, cfg);
    table.Add(1, 1); table.Add(17, 17); table.Add(33, 33);   // цепочка проб в одной точке
    table.Remove(17);                                         // в середине цепочки — «удалено»
    EXPECT_TRUE(table.ContainsKey(33));
    EXPECT_FALSE(table.ContainsKey(17));
    table.Add(49, 49);                                        // занимает «удалённую» ячейку
    EXPECT_EQ(table.Get(49), 49);
    EXPECT_EQ(table.GetCount(), 3u);
}

TEST(HashTableOpen, FullTableWithoutRebuildThrows) {
    HashConfig cfg;
    cfg.initialCapacity = 4;
    cfg.autoRebuild = false;
    HashTableOpen<int, int> table(HashInt, cfg);
    for(int i=0; i<4; ++i) { table.Add(i, i); }
    EXPECT_THROW(table.Add(100, 1), std::length_error);
    table.Add(2, 5);   // замена существующего ключа в полной таблице допустима
    EXPECT_EQ(table.Get(2), 5);
}

TEST(HashTableOpen, ShrinksAfterManyRemovals) {
    HashConfig cfg;
    cfg.initialCapacity = 8;
    HashTableOpen<int, int> table(HashInt, cfg);
    for(int i=0; i<200; ++i) { table.Add(i, i); }
    size_t big = table.GetCapacity();
    for(int i=0; i<195; ++i) { table.Remove(i); }
    EXPECT_LT(table.GetCapacity(), big);
    for(int i=195; i<200; ++i) { EXPECT_EQ(table.Get(i), i); }
}

TEST(HashFunctions, EqualStringsGiveEqualHashes) {
    EXPECT_EQ(HashPolynomial("слово"), HashPolynomial("слово"));
    EXPECT_EQ(HashFnv1a("abc"), HashFnv1a("abc"));
    EXPECT_NE(HashFnv1a("abc"), HashFnv1a("abd"));
    EXPECT_EQ(HashCharSum("ab"), HashCharSum("ba"));   // за это её и называют плохой
}
