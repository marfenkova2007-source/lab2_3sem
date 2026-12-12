#pragma once
#include <string>
#include <cstddef>

// Работа с UTF-8: длина в символах (а не в байтах), приведение к нижнему регистру, обрезка знаков препинания.
namespace Utf8 {

inline std::u32string Decode(const std::string& s) {
    std::u32string out;
    size_t i = 0, n = s.size();
    while(i<n) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = 0;
        size_t len = 0;
        if(c<0x80) { cp = c; len = 1; }
        else if((c&0xE0)==0xC0) { cp = c&0x1F; len = 2; }
        else if((c&0xF0)==0xE0) { cp = c&0x0F; len = 3; }
        else if((c&0xF8)==0xF0) { cp = c&0x07; len = 4; }
        else { out.push_back(0xFFFD); ++i; continue; }
        if(i+len>n) { out.push_back(0xFFFD); ++i; continue; }
        bool ok = true;
        for(size_t k=1; k<len; ++k) {
            unsigned char cc = static_cast<unsigned char>(s[i+k]);
            if((cc&0xC0)!=0x80) { ok = false; break; }
            cp = (cp<<6) | (cc&0x3F);
        }
        if(!ok) { out.push_back(0xFFFD); ++i; continue; }
        out.push_back(cp);
        i += len;
    }
    return out;
}

inline std::string Encode(const std::u32string& cps) {
    std::string out;
    for(char32_t cp : cps) {
        if(cp<0x80) { out.push_back(static_cast<char>(cp)); }
        else if(cp<0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp>>6)));
            out.push_back(static_cast<char>(0x80 | (cp&0x3F)));
        }
        else if(cp<0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp>>12)));
            out.push_back(static_cast<char>(0x80 | ((cp>>6)&0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp&0x3F)));
        }
        else {
            out.push_back(static_cast<char>(0xF0 | (cp>>18)));
            out.push_back(static_cast<char>(0x80 | ((cp>>12)&0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp>>6)&0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp&0x3F)));
        }
    }
    return out;
}

// Количество символов (кодовых точек). «Привет» = 6, хотя в байтах это 12.
inline size_t Length(const std::string& s) {
    size_t n = 0;
    for(unsigned char c : s) { if((c&0xC0)!=0x80) { ++n; } }
    return n;
}

inline char32_t ToLower(char32_t cp) {
    if(cp>='A' && cp<='Z') { return cp+32; }
    if(cp>=0xC0 && cp<=0xDE && cp!=0xD7) { return cp+32; }
    if(cp>=0x410 && cp<=0x42F) { return cp+32; }   // А-Я
    if(cp>=0x400 && cp<=0x40F) { return cp+80; }   // Ѐ-Џ, в т.ч. Ё
    return cp;
}

inline bool IsWordChar(char32_t cp) {
    if(cp>='0' && cp<='9') { return true; }
    if(cp>='A' && cp<='Z') { return true; }
    if(cp>='a' && cp<='z') { return true; }
    if(cp>=0xC0 && cp<=0x24F && cp!=0xD7 && cp!=0xF7) { return true; }
    if(cp>=0x370 && cp<=0x52F) { return true; }    // греческий, кириллица
    return false;
}

// Нижний регистр и удаление знаков препинания по краям слова. Если слово состояло только из них — пустая строка.
inline std::string Normalize(const std::string& s) {
    std::u32string cps = Decode(s);
    for(char32_t& cp : cps) { cp = ToLower(cp); }
    size_t b = 0, e = cps.size();
    while(b<e && !IsWordChar(cps[b])) { ++b; }
    while(e>b && !IsWordChar(cps[e-1])) { --e; }
    return Encode(cps.substr(b, e-b));
}

}  // namespace Utf8
