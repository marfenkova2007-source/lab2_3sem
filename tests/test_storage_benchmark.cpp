#include <gtest/gtest.h>
#include <cstdio>
#include "IndexStorage.hpp"
#include "Benchmark.hpp"
#include "SampleText.hpp"

TEST(Json, ParsesNestedValuesAndEscapes) {
    JsonValue v = JsonParser("{\"a\": [1, 2.5, true, null], \"s\": \"x\\n\\\"y\\\" \\u0416\"}").Parse();
    EXPECT_EQ(v.At("a").items.size(), 4u);
    EXPECT_EQ(v.At("a").items[0].AsSize(), 1u);
    EXPECT_EQ(v.At("s").AsString(), "x\n\"y\" Ж");
    EXPECT_THROW(v.At("missing"), std::runtime_error);
}

TEST(Json, RejectsBrokenInput) {
    EXPECT_THROW(JsonParser("{\"a\": ").Parse(), std::runtime_error);
    EXPECT_THROW(JsonParser("[1, 2").Parse(), std::runtime_error);
    EXPECT_THROW(JsonParser("{} extra").Parse(), std::runtime_error);
    EXPECT_THROW(JsonParser("").Parse(), std::runtime_error);
}

TEST(Json, EscapeRoundTrip) {
    std::string s = "строка \"в кавычках\"\n\ttab \\ слеш";
    JsonValue v = JsonParser(JsonEscape(s)).Parse();
    EXPECT_EQ(v.AsString(), s);
}

TEST(Storage, SaveAndLoadRestoresIndex) {
    IndexOptions o;
    o.pageSize = 150;
    o.dict.structure = Structure::HashOpen;
    o.dict.probe = ProbeKind::Quadratic;
    o.dict.hash = HashKind::Fnv1a;
    o.dict.hashConfig.initialCapacity = 8;
    TextIndex original;
    original.Build(SampleText(), o);

    std::string path = "test_index_tmp.json";
    IndexStorage::Save(path, original);
    TextIndex loaded;
    IndexStorage::Load(path, loaded);
    std::remove(path.c_str());

    EXPECT_EQ(loaded.GetCount(), original.GetCount());
    EXPECT_EQ(loaded.GetPageCount(), original.GetPageCount());
    EXPECT_EQ(loaded.GetOptions().pageSize, 150u);
    EXPECT_EQ(loaded.GetOptions().dict.structure, Structure::HashOpen);
    EXPECT_EQ(loaded.GetOptions().dict.probe, ProbeKind::Quadratic);
    EXPECT_EQ(loaded.GetText(), original.GetText());
    std::string report;
    EXPECT_TRUE(loaded.Verify(report));
}

TEST(Storage, CorruptedOrForeignFilesAreRejectedWithoutChangingIndex) {
    TextIndex index;
    IndexOptions o;
    index.Build("один два три", o);

    EXPECT_THROW(IndexStorage::FromJson("не json", index), std::runtime_error);
    EXPECT_THROW(IndexStorage::FromJson("{\"format\": \"other\"}", index), std::runtime_error);
    EXPECT_THROW(IndexStorage::FromJson("[]", index), std::runtime_error);
    EXPECT_THROW(IndexStorage::Load("no_such_file.json", index), std::runtime_error);

    // подменяем число слов в корректном файле
    std::string json = IndexStorage::ToJson(index);
    size_t pos = json.find("\"word\": \"два\"");
    ASSERT_NE(pos, std::string::npos);
    json.replace(pos, std::string("\"word\": \"два\"").size(), "\"word\": \"чужое\"");
    EXPECT_THROW(IndexStorage::FromJson(json, index), std::runtime_error);
    EXPECT_EQ(index.GetCount(), 3u);
}

TEST(Storage, SpecialCharactersInTextSurvive) {
    TextIndex index;
    IndexOptions o;
    index.Build("он сказал: \"привет\"\n\tи ушёл\\", o);
    TextIndex loaded;
    IndexStorage::FromJson(IndexStorage::ToJson(index), loaded);
    EXPECT_EQ(loaded.GetText(), index.GetText());
}

TEST(Benchmark, KeysAreUniqueAndOrdered) {
    DynamicArray<std::string> sorted = MakeKeys(1000, InputOrder::Sorted, 1);
    for(size_t i=1; i<sorted.GetSize(); ++i) { EXPECT_TRUE(sorted[i-1] < sorted[i]); }
    DynamicArray<std::string> reverse = MakeKeys(1000, InputOrder::Reverse, 1);
    for(size_t i=1; i<reverse.GetSize(); ++i) { EXPECT_TRUE(reverse[i-1] > reverse[i]); }
    DynamicArray<std::string> random = MakeKeys(1000, InputOrder::Random, 1);
    DynamicArray<std::string> again = MakeKeys(1000, InputOrder::Random, 1);
    bool differsFromSorted = false;
    for(size_t i=0; i<1000; ++i) {
        EXPECT_EQ(random[i], again[i]);          // одно зерно — одинаковый порядок
        if(random[i]!=sorted[i]) { differsFromSorted = true; }
    }
    EXPECT_TRUE(differsFromSorted);
    AvlDictionary<std::string, int> unique;
    for(size_t i=0; i<random.GetSize(); ++i) { unique.Add(random[i], 1); }
    EXPECT_EQ(unique.GetCount(), 1000u);
}

TEST(Benchmark, ProducesRowForEveryCombinationAndValidCsv) {
    BenchmarkConfig config;
    config.sizes.Add(200); config.sizes.Add(400);
    config.structures.Add(Structure::Bst); config.structures.Add(Structure::HashChain);
    config.orders.Add(InputOrder::Sorted); config.orders.Add(InputOrder::Random);
    config.repeats = 2;
    DynamicArray<BenchmarkRow> rows = RunBenchmark(config);
    ASSERT_EQ(rows.GetSize(), 8u);
    for(size_t i=0; i<rows.GetSize(); ++i) {
        EXPECT_GE(rows[i].buildMs, 0.0);
        EXPECT_GE(rows[i].searchUs, 0.0);
    }
    std::string csv = ToCsv(rows);
    size_t lines = 0;
    for(char c : csv) { if(c=='\n') { ++lines; } }
    EXPECT_EQ(lines, 9u);   // заголовок + 8 строк
    EXPECT_EQ(csv.compare(0, 9, "structure"), 0);
}

TEST(Benchmark, SortedInputShowsDegenerateTree) {
    BenchmarkConfig config;
    config.sizes.Add(1000);
    config.structures.Add(Structure::Bst); config.structures.Add(Structure::Avl);
    config.orders.Add(InputOrder::Sorted);
    config.repeats = 1;
    DynamicArray<BenchmarkRow> rows = RunBenchmark(config);
    ASSERT_EQ(rows.GetSize(), 2u);
    EXPECT_EQ(rows[0].height, 1000u);   // обычное дерево — список
    EXPECT_LE(rows[1].height, 11u);     // АВЛ — логарифмическая высота
}

TEST(Benchmark, CanBeCancelled) {
    BenchmarkConfig config;
    config.sizes.Add(100); config.sizes.Add(200); config.sizes.Add(300);
    config.structures.Add(Structure::Avl);
    config.orders.Add(InputOrder::Random);
    size_t calls = 0;
    DynamicArray<BenchmarkRow> rows = RunBenchmark(config, [&](size_t, size_t) { return ++calls<2; });
    EXPECT_LT(rows.GetSize(), 3u);
}
