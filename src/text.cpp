/**
 * @file text.cpp
 * @brief Texte in UTF-8 umwandeln und sicher kopieren.
 */
#include "text.h"

#include <cstring>

namespace gtwlib {
namespace {

bool isUtf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        size_t n = 0;
        if (c < 0x80) n = 1;
        else if (c >= 0xC2 && c < 0xE0) n = 2;
        else if (c >= 0xE0 && c < 0xF0) n = 3;
        else if (c >= 0xF0 && c < 0xF5) n = 4;
        else return false;
        if (n > s.size() - i) return false;
        for (size_t k = 1; k < n; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        i += n;
    }
    return true;
}

}

std::string toUtf8(const std::string& s) {
    if (isUtf8(s)) return s;
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c < 0x80) {
            out += ch;
        } else {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

void copyText(const std::string& s, char* out, size_t size) {
    size_t n = s.size();
    if (n >= size) {
        n = size - 1;
        while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    }
    std::memcpy(out, s.data(), n);
    out[n] = 0;
}

}
