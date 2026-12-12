#pragma once
#include <algorithm>
#include <chrono>
#include <string>
#include "DictionaryFactory.hpp"
#include "Paginator.hpp"
#include "Position.hpp"
#include "Tokenizer.hpp"

using PositionList = DynamicArray<Position>;
using IndexDictionary = IDictionary<std::string, PositionList>;

struct IndexOptions {
    size_t pageSize = 300;     // размер страницы в символах
    bool normalize = true;     // нижний регистр + обрезка знаков препинания
    DictionaryOptions dict;
};

struct IndexEntry {
    std::string word;
    PositionList positions;
};

// Алфавитный указатель: слово -> список позиций (страница, строка).
// Структура хранения выбирается в options.dict, весь остальной код от неё не зависит.
class TextIndex {
private:
    IndexOptions options;
    std::string text;
    DynamicArray<Token> tokens;
    PaginationResult pagination;
    IndexDictionary* dict;
    double buildMicros;

    TextIndex(const TextIndex&) = delete;
    TextIndex& operator=(const TextIndex&) = delete;

    static void AddPosition(IndexDictionary& target, const std::string& key, const Position& pos) {
        PositionList* list = target.Find(key);
        if(list==nullptr) {
            PositionList fresh;
            fresh.Add(pos);
            target.Add(key, fresh);
        }
        else if(list->IsEmpty() || (*list)[list->GetSize()-1]!=pos) { list->Add(pos); }
    }

    std::string NormalizeQuery(const std::string& word) const {
        return options.normalize ? Utf8::Normalize(word) : word;
    }

public:
    TextIndex() : options(), text(), tokens(), pagination(), dict(nullptr), buildMicros(0) {}
    ~TextIndex() { delete dict; }

    // Строит указатель заново. При ошибке (например, размер страницы 0) прежнее состояние не меняется.
    void Build(const std::string& newText, const IndexOptions& newOptions) {
        DynamicArray<Token> newTokens = Tokenize(newText, newOptions.normalize);
        PaginationResult newPagination = Paginate(newTokens, newOptions.pageSize);
        IndexDictionary* newDict = CreateStringDictionary<PositionList>(newOptions.dict);

        auto start = std::chrono::steady_clock::now();
        try {
            for(size_t i=0; i<newTokens.GetSize(); ++i) {
                if(newTokens[i].key.empty()) { continue; }
                Position pos = { newPagination.pageOfToken[i], newTokens[i].line };
                AddPosition(*newDict, newTokens[i].key, pos);
            }
        }
        catch(...) {
            delete newDict;
            throw;
        }
        auto stop = std::chrono::steady_clock::now();

        delete dict;
        dict = newDict;
        options = newOptions;
        text = newText;
        tokens = std::move(newTokens);
        pagination = std::move(newPagination);
        buildMicros = std::chrono::duration<double, std::micro>(stop-start).count();
    }

    bool IsBuilt() const { return dict!=nullptr; }
    size_t GetCount() const { return dict==nullptr ? 0 : dict->GetCount(); }   // число разных слов
    size_t GetPageCount() const { return pagination.pages.GetSize(); }
    double GetBuildMicros() const { return buildMicros; }
    const IndexOptions& GetOptions() const { return options; }
    const std::string& GetText() const { return text; }
    const DynamicArray<Token>& GetTokens() const { return tokens; }
    const PaginationResult& GetPagination() const { return pagination; }
    const IndexDictionary* GetDictionary() const { return dict; }

    // Позиции слова или nullptr, если слова нет. Запрос нормализуется так же, как текст.
    const PositionList* Lookup(const std::string& word) const {
        if(dict==nullptr) { return nullptr; }
        std::string key = NormalizeQuery(word);
        if(key.empty()) { return nullptr; }
        return dict->Find(key);
    }

    // Все записи в алфавитном порядке (у деревьев порядок и так сортированный).
    DynamicArray<IndexEntry> GetSortedEntries() {
        DynamicArray<IndexEntry> entries;
        if(dict==nullptr) { return entries; }
        IIterator<Pair<std::string, PositionList>>* it = dict->CreateIterator();
        while(it->Next()) {
            IndexEntry entry;
            entry.word = it->GetCurrentItem().key;
            entry.positions = it->GetCurrentItem().value;
            entries.Add(std::move(entry));
        }
        delete it;
        if(!IsTree(options.dict.structure)) {
            std::sort(entries.begin(), entries.end(),
                      [](const IndexEntry& a, const IndexEntry& b) { return a.word < b.word; });
        }
        return entries;
    }

    DynamicArray<IndexEntry> FindByPrefix(const std::string& prefix) {
        DynamicArray<IndexEntry> result;
        std::string key = NormalizeQuery(prefix);
        DynamicArray<IndexEntry> all = GetSortedEntries();
        for(size_t i=0; i<all.GetSize(); ++i) {
            if(all[i].word.compare(0, key.size(), key)==0) { result.Add(all[i]); }
        }
        return result;
    }

    std::string GetPageText(size_t pageNumber) const {
        if(pageNumber==0 || pageNumber>pagination.pages.GetSize()) { throw std::out_of_range("Page is not found"); }
        const Page& page = pagination.pages[pageNumber-1];
        std::string result;
        for(size_t i=0; i<page.tokenCount; ++i) {
            if(i>0) { result += ' '; }
            result += tokens[page.firstToken+i].text;
        }
        return result;
    }

    // Автоматическая проверка: строим указатель «в лоб» (линейным поиском по массиву записей)
    // и сравниваем с тем, что получилось в выбранной структуре.
    bool Verify(std::string& report) const {
        if(dict==nullptr) { report = "Указатель не построен"; return false; }
        DynamicArray<IndexEntry> naive;
        size_t totalPositions = 0;
        for(size_t i=0; i<tokens.GetSize(); ++i) {
            if(tokens[i].key.empty()) { continue; }
            Position pos = { pagination.pageOfToken[i], tokens[i].line };
            size_t found = naive.GetSize();
            for(size_t j=0; j<naive.GetSize(); ++j) {
                if(naive[j].word==tokens[i].key) { found = j; break; }
            }
            if(found==naive.GetSize()) {
                IndexEntry entry;
                entry.word = tokens[i].key;
                naive.Add(entry);
            }
            PositionList& list = naive[found].positions;
            if(list.IsEmpty() || list[list.GetSize()-1]!=pos) { list.Add(pos); ++totalPositions; }
        }
        if(naive.GetSize()!=dict->GetCount()) {
            report = "Не совпадает число слов: эталон " + std::to_string(naive.GetSize()) +
                     ", структура " + std::to_string(dict->GetCount());
            return false;
        }
        for(size_t i=0; i<naive.GetSize(); ++i) {
            const PositionList* list = dict->Find(naive[i].word);
            if(list==nullptr || list->GetSize()!=naive[i].positions.GetSize()) {
                report = "Не совпадают позиции слова «" + naive[i].word + "»";
                return false;
            }
            for(size_t k=0; k<list->GetSize(); ++k) {
                if((*list)[k]!=naive[i].positions[k]) {
                    report = "Не совпадают позиции слова «" + naive[i].word + "»";
                    return false;
                }
            }
        }
        report = "Указатель совпадает с эталоном: " + std::to_string(naive.GetSize()) + " слов, " +
                 std::to_string(totalPositions) + " позиций";
        return true;
    }

    StructureStats GetStats() const {
        const IStructureInfo* info = dynamic_cast<const IStructureInfo*>(dict);
        return info==nullptr ? StructureStats() : info->GetStats();
    }
    DynamicArray<size_t> GetLoadProfile() const {
        const IStructureInfo* info = dynamic_cast<const IStructureInfo*>(dict);
        return info==nullptr ? DynamicArray<size_t>() : info->GetLoadProfile();
    }

    // Корень дерева для визуализации (nullptr, если выбрана хеш-таблица).
    const TreeNode<std::string, PositionList>* GetTreeRoot() const {
        const auto* avl = dynamic_cast<const AvlDictionary<std::string, PositionList>*>(dict);
        if(avl!=nullptr) { return avl->GetRoot(); }
        const auto* bst = dynamic_cast<const BstDictionary<std::string, PositionList>*>(dict);
        return bst==nullptr ? nullptr : bst->GetRoot();
    }
};
