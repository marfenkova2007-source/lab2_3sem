#pragma once
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

// Минимальный JSON: ровно столько, сколько нужно для сохранения указателя.
struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<JsonValue> items;        // элементы массива или значения объекта
    std::vector<std::string> keys;       // ключи объекта (keys[i] соответствует items[i])

    bool Has(const std::string& key) const {
        for(const std::string& k : keys) { if(k==key) { return true; } }
        return false;
    }
    const JsonValue& At(const std::string& key) const {
        for(size_t i=0; i<keys.size(); ++i) { if(keys[i]==key) { return items[i]; } }
        throw std::runtime_error("В файле нет поля \"" + key + "\"");
    }
    size_t AsSize() const {
        if(type!=Type::Number || number<0) { throw std::runtime_error("Ожидалось неотрицательное число"); }
        return static_cast<size_t>(number);
    }
    const std::string& AsString() const {
        if(type!=Type::String) { throw std::runtime_error("Ожидалась строка"); }
        return string;
    }
    bool AsBool() const {
        if(type!=Type::Bool) { throw std::runtime_error("Ожидалось true/false"); }
        return boolean;
    }
};

inline std::string JsonEscape(const std::string& s) {
    std::string out = "\"";
    for(unsigned char c : s) {
        switch(c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if(c<0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                }
                else { out.push_back(static_cast<char>(c)); }
        }
    }
    out += "\"";
    return out;
}

class JsonParser {
private:
    const std::string& s;
    size_t i;

    [[noreturn]] void Fail(const std::string& what) const {
        throw std::runtime_error("Ошибка формата JSON (позиция " + std::to_string(i) + "): " + what);
    }
    void SkipSpaces() { while(i<s.size() && (s[i]==' ' || s[i]=='\n' || s[i]=='\r' || s[i]=='\t')) { ++i; } }
    void Expect(char c) {
        SkipSpaces();
        if(i>=s.size() || s[i]!=c) { Fail(std::string("ожидался символ '") + c + "'"); }
        ++i;
    }
    bool Match(const char* word) {
        size_t n = std::string(word).size();
        if(s.compare(i, n, word)==0) { i += n; return true; }
        return false;
    }

    static void AppendUtf8(std::string& out, unsigned cp) {
        if(cp<0x80) { out.push_back(static_cast<char>(cp)); }
        else if(cp<0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp>>6)));
            out.push_back(static_cast<char>(0x80 | (cp&0x3F)));
        }
        else {
            out.push_back(static_cast<char>(0xE0 | (cp>>12)));
            out.push_back(static_cast<char>(0x80 | ((cp>>6)&0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp&0x3F)));
        }
    }

    std::string ParseString() {
        Expect('"');
        std::string out;
        while(true) {
            if(i>=s.size()) { Fail("строка не закрыта"); }
            char c = s[i++];
            if(c=='"') { break; }
            if(c!='\\') { out.push_back(c); continue; }
            if(i>=s.size()) { Fail("обрыв экранирования"); }
            char e = s[i++];
            switch(e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'u': {
                    if(i+4>s.size()) { Fail("короткая последовательность \\u"); }
                    unsigned cp = static_cast<unsigned>(std::strtoul(s.substr(i, 4).c_str(), nullptr, 16));
                    i += 4;
                    AppendUtf8(out, cp);
                    break;
                }
                default: Fail("неизвестное экранирование");
            }
        }
        return out;
    }

    JsonValue ParseValue() {
        SkipSpaces();
        if(i>=s.size()) { Fail("неожиданный конец файла"); }
        JsonValue v;
        char c = s[i];
        if(c=='{') {
            v.type = JsonValue::Type::Object;
            ++i;
            SkipSpaces();
            if(i<s.size() && s[i]=='}') { ++i; return v; }
            while(true) {
                SkipSpaces();
                std::string key = ParseString();
                Expect(':');
                v.keys.push_back(key);
                v.items.push_back(ParseValue());
                SkipSpaces();
                if(i<s.size() && s[i]==',') { ++i; continue; }
                Expect('}');
                break;
            }
        }
        else if(c=='[') {
            v.type = JsonValue::Type::Array;
            ++i;
            SkipSpaces();
            if(i<s.size() && s[i]==']') { ++i; return v; }
            while(true) {
                v.items.push_back(ParseValue());
                SkipSpaces();
                if(i<s.size() && s[i]==',') { ++i; continue; }
                Expect(']');
                break;
            }
        }
        else if(c=='"') { v.type = JsonValue::Type::String; v.string = ParseString(); }
        else if(Match("true")) { v.type = JsonValue::Type::Bool; v.boolean = true; }
        else if(Match("false")) { v.type = JsonValue::Type::Bool; v.boolean = false; }
        else if(Match("null")) { v.type = JsonValue::Type::Null; }
        else {
            char* end = nullptr;
            v.number = std::strtod(s.c_str()+i, &end);
            if(end==s.c_str()+i) { Fail("непонятное значение"); }
            i = static_cast<size_t>(end - s.c_str());
            v.type = JsonValue::Type::Number;
        }
        return v;
    }

public:
    explicit JsonParser(const std::string& text) : s(text), i(0) {}

    JsonValue Parse() {
        JsonValue v = ParseValue();
        SkipSpaces();
        if(i!=s.size()) { Fail("лишние данные после значения"); }
        return v;
    }
};
