#pragma once
#include <fstream>
#include <sstream>
#include <stdexcept>
#include "Json.hpp"
#include "TextIndex.hpp"

// Хранение в файле (О-2): указатель сохраняется в JSON вместе с исходным текстом и настройками.
namespace IndexStorage {

constexpr int FormatVersion = 1;

inline std::string ReadTextFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if(!in) { throw std::runtime_error("Не удалось открыть файл: " + path); }
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string text = buffer.str();
    if(text.size()>=3 && static_cast<unsigned char>(text[0])==0xEF &&
       static_cast<unsigned char>(text[1])==0xBB && static_cast<unsigned char>(text[2])==0xBF) {
        text.erase(0, 3);   // BOM
    }
    return text;
}

inline void WriteTextFile(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    if(!out) { throw std::runtime_error("Не удалось создать файл: " + path); }
    out << content;
    if(!out) { throw std::runtime_error("Ошибка записи в файл: " + path); }
}

inline std::string ToJson(TextIndex& index) {
    if(!index.IsBuilt()) { throw std::runtime_error("Указатель не построен"); }
    const IndexOptions& o = index.GetOptions();
    std::ostringstream out;
    out << "{\n";
    out << "  \"format\": \"alphabet-index\",\n";
    out << "  \"version\": " << FormatVersion << ",\n";
    out << "  \"options\": {\"pageSize\": " << o.pageSize
        << ", \"normalize\": " << (o.normalize ? "true" : "false")
        << ", \"structure\": " << JsonEscape(StructureId(o.dict.structure))
        << ", \"hash\": " << JsonEscape(HashId(o.dict.hash))
        << ", \"probe\": " << JsonEscape(ProbeId(o.dict.probe))
        << ", \"hashCapacity\": " << o.dict.hashConfig.initialCapacity
        << ", \"p\": " << o.dict.hashConfig.p
        << ", \"q\": " << o.dict.hashConfig.q
        << ", \"autoRebuild\": " << (o.dict.hashConfig.autoRebuild ? "true" : "false") << "},\n";
    out << "  \"text\": " << JsonEscape(index.GetText()) << ",\n";
    out << "  \"entries\": [\n";
    DynamicArray<IndexEntry> entries = index.GetSortedEntries();
    for(size_t i=0; i<entries.GetSize(); ++i) {
        out << "    {\"word\": " << JsonEscape(entries[i].word) << ", \"positions\": [";
        for(size_t k=0; k<entries[i].positions.GetSize(); ++k) {
            if(k>0) { out << ", "; }
            out << "[" << entries[i].positions[k].page << ", " << entries[i].positions[k].line << "]";
        }
        out << "]}" << (i+1<entries.GetSize() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
    return out.str();
}

inline void Save(const std::string& path, TextIndex& index) { WriteTextFile(path, ToJson(index)); }

// Загружает файл, перестраивает указатель по сохранённому тексту и настройкам
// и сверяет результат с записями из файла. Повреждённый файл даёт runtime_error, состояние index не меняется.
inline void FromJson(const std::string& json, TextIndex& index) {
    JsonValue root = JsonParser(json).Parse();
    if(root.type!=JsonValue::Type::Object || !root.Has("format") || root.At("format").AsString()!="alphabet-index") {
        throw std::runtime_error("Это не файл алфавитного указателя");
    }
    if(root.At("version").AsSize()!=static_cast<size_t>(FormatVersion)) {
        throw std::runtime_error("Неподдерживаемая версия файла");
    }

    const JsonValue& opt = root.At("options");
    IndexOptions options;
    options.pageSize = opt.At("pageSize").AsSize();
    options.normalize = opt.At("normalize").AsBool();
    options.dict.structure = ParseStructure(opt.At("structure").AsString());
    options.dict.hash = ParseHash(opt.At("hash").AsString());
    options.dict.probe = ParseProbe(opt.At("probe").AsString());
    options.dict.hashConfig.initialCapacity = opt.At("hashCapacity").AsSize();
    options.dict.hashConfig.p = opt.At("p").number;
    options.dict.hashConfig.q = opt.At("q").number;
    options.dict.hashConfig.autoRebuild = opt.At("autoRebuild").AsBool();

    TextIndex fresh;
    fresh.Build(root.At("text").AsString(), options);

    const JsonValue& entries = root.At("entries");
    if(entries.items.size()!=fresh.GetCount()) {
        throw std::runtime_error("Файл повреждён: число слов не совпадает с текстом");
    }
    for(const JsonValue& entry : entries.items) {
        const PositionList* list = fresh.Lookup(entry.At("word").AsString());
        const JsonValue& positions = entry.At("positions");
        if(list==nullptr || list->GetSize()!=positions.items.size()) {
            throw std::runtime_error("Файл повреждён: позиции слова не совпадают с текстом");
        }
        for(size_t k=0; k<positions.items.size(); ++k) {
            const JsonValue& pair = positions.items[k];
            if(pair.items.size()!=2 || pair.items[0].AsSize()!=(*list)[k].page || pair.items[1].AsSize()!=(*list)[k].line) {
                throw std::runtime_error("Файл повреждён: позиции слова не совпадают с текстом");
            }
        }
    }
    index.Build(root.At("text").AsString(), options);
}

inline void Load(const std::string& path, TextIndex& index) { FromJson(ReadTextFile(path), index); }

}  // namespace IndexStorage
