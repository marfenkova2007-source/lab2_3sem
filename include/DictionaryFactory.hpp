#pragma once
#include <string>
#include <stdexcept>
#include "TreeDictionary.hpp"
#include "HashTable.hpp"
#include "HashTableOpen.hpp"
#include "HashFunctions.hpp"

enum class Structure { Bst, Avl, HashChain, HashOpen };
enum class HashKind { Polynomial, Fnv1a, CharSum };

struct DictionaryOptions {
    Structure structure = Structure::Avl;
    HashKind hash = HashKind::Polynomial;
    HashConfig hashConfig;
    ProbeKind probe = ProbeKind::Linear;
};

inline bool IsTree(Structure s) { return s==Structure::Bst || s==Structure::Avl; }

inline size_t (*GetStringHash(HashKind kind))(const std::string&) {
    switch(kind) {
        case HashKind::Fnv1a: return HashFnv1a;
        case HashKind::CharSum: return HashCharSum;
        default: return HashPolynomial;
    }
}

// Одна точка создания любого словаря: остальной код работает через IDictionary.
template <typename TElement>
IDictionary<std::string, TElement>* CreateStringDictionary(const DictionaryOptions& options) {
    switch(options.structure) {
        case Structure::Bst: return new BstDictionary<std::string, TElement>();
        case Structure::Avl: return new AvlDictionary<std::string, TElement>();
        case Structure::HashChain:
            return new HashTable<std::string, TElement>(GetStringHash(options.hash), options.hashConfig);
        case Structure::HashOpen:
            return new HashTableOpen<std::string, TElement>(GetStringHash(options.hash), options.hashConfig, options.probe);
    }
    throw std::invalid_argument("Unknown structure");
}

// Идентификаторы (для файлов и CSV) и названия (для интерфейса).
inline std::string StructureId(Structure s) {
    switch(s) {
        case Structure::Bst: return "bst";
        case Structure::Avl: return "avl";
        case Structure::HashChain: return "hash_chain";
        default: return "hash_open";
    }
}
inline std::string StructureTitle(Structure s) {
    switch(s) {
        case Structure::Bst: return "Бинарное дерево";
        case Structure::Avl: return "АВЛ-дерево";
        case Structure::HashChain: return "Хеш-таблица (списки)";
        default: return "Хеш-таблица (адресация)";
    }
}
inline Structure ParseStructure(const std::string& id) {
    if(id=="bst") { return Structure::Bst; }
    if(id=="avl") { return Structure::Avl; }
    if(id=="hash_chain") { return Structure::HashChain; }
    if(id=="hash_open") { return Structure::HashOpen; }
    throw std::invalid_argument("Unknown structure id: " + id);
}

inline std::string HashId(HashKind h) {
    switch(h) {
        case HashKind::Fnv1a: return "fnv1a";
        case HashKind::CharSum: return "char_sum";
        default: return "polynomial";
    }
}
inline std::string HashTitle(HashKind h) {
    switch(h) {
        case HashKind::Fnv1a: return "FNV-1a";
        case HashKind::CharSum: return "Сумма кодов (плохая)";
        default: return "Полиномиальная";
    }
}
inline HashKind ParseHash(const std::string& id) {
    if(id=="fnv1a") { return HashKind::Fnv1a; }
    if(id=="char_sum") { return HashKind::CharSum; }
    if(id=="polynomial") { return HashKind::Polynomial; }
    throw std::invalid_argument("Unknown hash id: " + id);
}

inline std::string ProbeId(ProbeKind p) { return p==ProbeKind::Linear ? "linear" : "quadratic"; }
inline ProbeKind ParseProbe(const std::string& id) {
    if(id=="linear") { return ProbeKind::Linear; }
    if(id=="quadratic") { return ProbeKind::Quadratic; }
    throw std::invalid_argument("Unknown probe id: " + id);
}
