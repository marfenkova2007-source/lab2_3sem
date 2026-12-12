// Консольный режим: те же алгоритмы без Qt. Удобно для автоматической проверки и скриптов.
//   lab2_cli index [файл.txt] [--page N] [--structure bst|avl|hash_chain|hash_open] [--word слово]
//   lab2_cli bench [--max N] [--points K] [--repeats R] [--csv файл.csv]
#include <iostream>
#include <string>
#include "IndexStorage.hpp"
#include "Benchmark.hpp"
#include "SampleText.hpp"

static std::string ArgValue(int argc, char** argv, const std::string& name, const std::string& fallback) {
    for(int i=1; i+1<argc; ++i) { if(name==argv[i]) { return argv[i+1]; } }
    return fallback;
}

static int RunIndex(int argc, char** argv) {
    std::string text = SampleText();
    if(argc>2 && std::string(argv[2]).compare(0, 2, "--")!=0) { text = IndexStorage::ReadTextFile(argv[2]); }

    IndexOptions options;
    options.pageSize = std::stoul(ArgValue(argc, argv, "--page", "300"));
    options.dict.structure = ParseStructure(ArgValue(argc, argv, "--structure", "avl"));

    TextIndex index;
    index.Build(text, options);

    std::string word = ArgValue(argc, argv, "--word", "");
    if(!word.empty()) {
        const PositionList* list = index.Lookup(word);
        if(list==nullptr) { std::cout << "Слово «" << word << "» не найдено\n"; return 0; }
        for(size_t i=0; i<list->GetSize(); ++i) {
            std::cout << "стр. " << (*list)[i].page << ", строка " << (*list)[i].line << "\n";
        }
        return 0;
    }

    DynamicArray<IndexEntry> entries = index.GetSortedEntries();
    for(size_t i=0; i<entries.GetSize(); ++i) {
        std::cout << entries[i].word << ": ";
        size_t lastPage = 0;
        bool first = true;
        for(size_t k=0; k<entries[i].positions.GetSize(); ++k) {
            size_t page = entries[i].positions[k].page;
            if(page==lastPage) { continue; }
            std::cout << (first ? "" : ", ") << page;
            first = false;
            lastPage = page;
        }
        std::cout << "\n";
    }
    std::string report;
    index.Verify(report);
    std::cerr << StructureTitle(options.dict.structure) << ": " << index.GetCount() << " слов, "
              << index.GetPageCount() << " страниц, построено за " << index.GetBuildMicros() << " мкс. "
              << report << "\n";
    return 0;
}

static int RunBench(int argc, char** argv) {
    size_t maxN = std::stoul(ArgValue(argc, argv, "--max", "20000"));
    size_t points = std::stoul(ArgValue(argc, argv, "--points", "5"));

    BenchmarkConfig config;
    for(size_t k=1; k<=points; ++k) { config.sizes.Add(maxN*k/points); }
    for(Structure s : { Structure::Bst, Structure::Avl, Structure::HashChain, Structure::HashOpen }) { config.structures.Add(s); }
    for(InputOrder o : { InputOrder::Sorted, InputOrder::Reverse, InputOrder::Random }) { config.orders.Add(o); }
    config.repeats = std::stoul(ArgValue(argc, argv, "--repeats", "3"));

    DynamicArray<BenchmarkRow> rows = RunBenchmark(config, [](size_t done, size_t total) {
        std::cerr << "\rЗамеры: " << done << "/" << total << std::flush;
        return true;
    });
    std::cerr << "\n";

    std::string csv = ToCsv(rows);
    std::string path = ArgValue(argc, argv, "--csv", "");
    if(path.empty()) { std::cout << csv; }
    else { IndexStorage::WriteTextFile(path, csv); std::cerr << "Сохранено: " << path << "\n"; }
    return 0;
}

int main(int argc, char** argv) {
    try {
        std::string command = argc>1 ? argv[1] : "index";
        if(command=="index") { return RunIndex(argc, argv); }
        if(command=="bench") { return RunBench(argc, argv); }
        std::cerr << "Команды: index, bench\n";
        return 2;
    }
    catch(const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << "\n";
        return 1;
    }
}
