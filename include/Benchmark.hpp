#pragma once
#include <chrono>
#include <functional>
#include <random>
#include <sstream>
#include <string>
#include "DictionaryFactory.hpp"

// Сравнение структур по времени. Как требует задание, рассматриваются три порядка входных данных:
// уже отсортированный, обратный и случайный. Для деревьев сравнивается время построения.
enum class InputOrder { Sorted, Reverse, Random };

inline std::string OrderId(InputOrder o) {
    switch(o) {
        case InputOrder::Sorted: return "sorted";
        case InputOrder::Reverse: return "reverse";
        default: return "random";
    }
}
inline std::string OrderTitle(InputOrder o) {
    switch(o) {
        case InputOrder::Sorted: return "Отсортированный";
        case InputOrder::Reverse: return "Обратный";
        default: return "Случайный";
    }
}

struct BenchmarkConfig {
    DynamicArray<size_t> sizes;
    DynamicArray<Structure> structures;
    DynamicArray<InputOrder> orders;
    size_t repeats = 3;            // сколько раз строится структура (время усредняется)
    size_t searchQueries = 2000;   // сколько поисков измеряется
    unsigned seed = 42;            // фиксированное зерно: результаты воспроизводимы
    DictionaryOptions dict;        // хеш-функция, параметры перестройки, тип проб
};

struct BenchmarkRow {
    Structure structure;
    InputOrder order;
    size_t n;
    double buildMs;      // среднее время построения (вставка n ключей)
    double searchUs;     // среднее время одного поиска
    size_t height;
    size_t collisions;
    size_t rebuilds;     // повороты (АВЛ) / перестройки таблицы
    size_t maxChain;
};

// Возвращает false, чтобы прервать замеры.
using ProgressCallback = std::function<bool(size_t done, size_t total)>;

// Ключи фиксированной длины в системе счисления с основанием 26: порядок по номеру совпадает со словарным.
inline std::string MakeKey(size_t number, size_t width) {
    std::string key(width, 'a');
    for(size_t i=width; i>0; --i) {
        key[i-1] = static_cast<char>('a' + number%26);
        number /= 26;
    }
    return key;
}

inline DynamicArray<std::string> MakeKeys(size_t n, InputOrder order, unsigned seed) {
    size_t width = 4;
    for(size_t capacity=26*26*26*26; capacity<n; capacity*=26) { ++width; }

    DynamicArray<std::string> keys(n);
    for(size_t i=0; i<n; ++i) {
        size_t number = (order==InputOrder::Reverse) ? (n-1-i) : i;
        keys[i] = MakeKey(number, width);
    }
    if(order==InputOrder::Random && n>1) {
        std::mt19937 gen(seed);
        for(size_t i=n-1; i>0; --i) {
            size_t j = gen() % (i+1);
            std::swap(keys[i], keys[j]);
        }
    }
    return keys;
}

inline BenchmarkRow MeasureOne(Structure structure, InputOrder order, size_t n, const BenchmarkConfig& config) {
    using Clock = std::chrono::steady_clock;
    DictionaryOptions options = config.dict;
    options.structure = structure;

    DynamicArray<std::string> keys = MakeKeys(n, order, config.seed);
    size_t repeats = config.repeats==0 ? 1 : config.repeats;

    BenchmarkRow row = { structure, order, n, 0.0, 0.0, 0, 0, 0, 0 };
    double buildTotal = 0;
    for(size_t r=0; r<repeats; ++r) {
        IDictionary<std::string, size_t>* dict = CreateStringDictionary<size_t>(options);
        auto t0 = Clock::now();
        for(size_t i=0; i<n; ++i) { dict->Add(keys[i], i); }
        auto t1 = Clock::now();
        buildTotal += std::chrono::duration<double, std::milli>(t1-t0).count();

        if(r+1==repeats) {   // поиск и статистику снимаем с последней построенной структуры
            size_t queries = config.searchQueries<n ? config.searchQueries : n;
            std::mt19937 gen(config.seed+1);
            DynamicArray<size_t> picks(queries);
            for(size_t i=0; i<queries; ++i) { picks[i] = gen() % n; }

            size_t checksum = 0;
            auto s0 = Clock::now();
            for(size_t i=0; i<queries; ++i) {
                const size_t* value = dict->Find(keys[picks[i]]);
                if(value!=nullptr) { checksum += *value; }
            }
            auto s1 = Clock::now();
            volatile size_t sink = checksum;
            (void)sink;
            row.searchUs = queries==0 ? 0 : std::chrono::duration<double, std::micro>(s1-s0).count() / queries;

            IStructureInfo* info = dynamic_cast<IStructureInfo*>(dict);
            if(info!=nullptr) {
                StructureStats stats = info->GetStats();
                row.height = stats.height;
                row.collisions = stats.collisions;
                row.rebuilds = stats.rebuilds;
                row.maxChain = stats.maxChain;
            }
        }
        delete dict;
    }
    row.buildMs = buildTotal / repeats;
    return row;
}

inline DynamicArray<BenchmarkRow> RunBenchmark(const BenchmarkConfig& config, const ProgressCallback& progress = nullptr) {
    DynamicArray<BenchmarkRow> rows;
    size_t total = config.sizes.GetSize() * config.structures.GetSize() * config.orders.GetSize();
    size_t done = 0;
    for(size_t o=0; o<config.orders.GetSize(); ++o) {
        for(size_t s=0; s<config.structures.GetSize(); ++s) {
            for(size_t k=0; k<config.sizes.GetSize(); ++k) {
                if(progress && !progress(done, total)) { return rows; }
                rows.Add(MeasureOne(config.structures[s], config.orders[o], config.sizes[k], config));
                ++done;
            }
        }
    }
    if(progress) { progress(done, total); }
    return rows;
}

// CSV в UTF-8, разделитель — запятая, числа с точкой: открывается в Excel, LibreOffice, pandas.
inline std::string ToCsv(const DynamicArray<BenchmarkRow>& rows) {
    std::ostringstream out;
    out << "structure,order,n,build_ms,search_us,height,collisions,rebuilds,max_chain\n";
    for(size_t i=0; i<rows.GetSize(); ++i) {
        const BenchmarkRow& r = rows[i];
        out << StructureId(r.structure) << ',' << OrderId(r.order) << ',' << r.n << ','
            << r.buildMs << ',' << r.searchUs << ',' << r.height << ','
            << r.collisions << ',' << r.rebuilds << ',' << r.maxChain << '\n';
    }
    return out.str();
}
