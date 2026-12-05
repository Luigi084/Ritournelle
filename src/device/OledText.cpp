// SPDX-License-Identifier: GPL-3.0-or-later
#include "OledText.h"

#include <cstdint>

namespace rt::device {
namespace {

// U+00A0 .. U+00FF (Latin-1 Supplement)
const char* const kLatin1[96] = {
    " ",  "!",  "c",  "L",  "$",  "Y",  "|",  "S",  "\"", "(c)", "a", "\"", "-", "",   "(R)", "-",    // A0-AF
    "o",  "+-", "2",  "3",  "'",  "u",  "P",  ".",  ",",  "1",  "o",  "\"", "1/4", "1/2", "3/4", "?", // B0-BF
    "A",  "A",  "A",  "A",  "A",  "A",  "AE", "C",  "E",  "E",  "E",  "E",  "I",  "I",  "I",  "I",   // C0-CF
    "D",  "N",  "O",  "O",  "O",  "O",  "O",  "x",  "O",  "U",  "U",  "U",  "U",  "Y",  "TH", "ss",  // D0-DF
    "a",  "a",  "a",  "a",  "a",  "a",  "ae", "c",  "e",  "e",  "e",  "e",  "i",  "i",  "i",  "i",   // E0-EF
    "d",  "n",  "o",  "o",  "o",  "o",  "o",  "/",  "o",  "u",  "u",  "u",  "u",  "y",  "th", "y",   // F0-FF
};

// U+0100 .. U+017F (Latin Extended-A)
const char* const kLatinExtA[128] = {
    "A", "a", "A", "a", "A", "a", "C", "c", "C", "c", "C", "c", "C", "c", "D", "d",   // 0100
    "D", "d", "E", "e", "E", "e", "E", "e", "E", "e", "E", "e", "G", "g", "G", "g",   // 0110
    "G", "g", "G", "g", "H", "h", "H", "h", "I", "i", "I", "i", "I", "i", "I", "i",   // 0120
    "I", "i", "IJ", "ij", "J", "j", "K", "k", "k", "L", "l", "L", "l", "L", "l", "L", // 0130
    "l", "L", "l", "N", "n", "N", "n", "N", "n", "n", "N", "n", "O", "o", "O", "o",   // 0140
    "O", "o", "OE", "oe", "R", "r", "R", "r", "R", "r", "S", "s", "S", "s", "S", "s", // 0150
    "S", "s", "T", "t", "T", "t", "T", "t", "U", "u", "U", "u", "U", "u", "U", "u",   // 0160
    "U", "u", "U", "u", "W", "w", "Y", "y", "Y", "Z", "z", "Z", "z", "Z", "z", "s",   // 0170
};

// U+0410 .. U+042F (Russian capitals); the small letters U+0430 .. U+044F use the same table in lower case.
const char* const kCyrillic[32] = {
    "A", "B", "V", "G", "D", "E", "Zh", "Z", "I", "Y", "K", "L", "M", "N", "O", "P",
    "R", "S", "T", "U", "F", "Kh", "Ts", "Ch", "Sh", "Shch", "", "Y", "", "E", "Yu", "Ya",
};

void appendLower(std::string& out, const char* s) {
    for (; *s; ++s) out += (*s >= 'A' && *s <= 'Z') ? static_cast<char>(*s - 'A' + 'a') : *s;
}

// Latin form of one code point (not ASCII), or nullptr when it has none.
const char* latinOf(char32_t c, bool& lower) {
    lower = false;
    if (c >= 0xA0 && c <= 0xFF) return kLatin1[c - 0xA0];
    if (c >= 0x100 && c <= 0x17F) return kLatinExtA[c - 0x100];
    if (c >= 0x410 && c <= 0x42F) return kCyrillic[c - 0x410];
    if (c >= 0x430 && c <= 0x44F) { lower = true; return kCyrillic[c - 0x430]; }
    if (c >= 0xFF01 && c <= 0xFF5E) return nullptr;   // full-width ASCII: handled by the caller
    switch (c) {
    case 0x401: return "Yo";       // Ё
    case 0x451: return "yo";       // ё
    case 0x404: return "Ye";       // Є (Ukrainian)
    case 0x454: return "ye";
    case 0x406: return "I";        // І
    case 0x456: return "i";
    case 0x407: return "Yi";       // Ї
    case 0x457: return "yi";
    case 0x490: return "G";        // Ґ
    case 0x491: return "g";
    case 0x218: return "S";        // Ș (Romanian)
    case 0x219: return "s";
    case 0x21A: return "T";        // Ț
    case 0x21B: return "t";
    case 0x2002: case 0x2003: case 0x2004: case 0x2005: case 0x2006: case 0x2007: case 0x2008:
    case 0x2009: case 0x200A: case 0x202F: case 0x3000: return " ";
    case 0x200B: case 0x200C: case 0x200D: case 0xFEFF: return "";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return "-";
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033: return "\"";
    case 0x2039: return "<";
    case 0x203A: return ">";
    case 0x2022: case 0x2023: case 0x25CF: return "*";
    case 0x2026: return "...";
    case 0x20AC: return "EUR";
    case 0x2122: return "TM";
    case 0x2190: return "<-";
    case 0x2192: return "->";
    case 0x2191: return "^";
    case 0x2193: return "v";
    case 0x266D: return "b";       // flat
    case 0x266E: return "";        // natural
    case 0x266F: return "#";       // sharp
    case 0x3001: return ",";       // ideographic comma
    case 0x3002: return ".";       // ideographic full stop
    default: return nullptr;
    }
}

// Next code point of UTF-8 text, or 0xFFFFFFFF for an invalid sequence (one byte is consumed then).
char32_t nextCodePoint(const std::string& s, size_t& i) {
    const auto b = [&](size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char c = b(i);
    if (c < 0x80) { ++i; return c; }
    int len = 0;
    char32_t cp = 0;
    if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
    else { ++i; return 0xFFFFFFFF; }
    if (i + len > s.size()) { ++i; return 0xFFFFFFFF; }
    for (int k = 1; k < len; ++k) {
        const unsigned char cc = b(i + k);
        if ((cc & 0xC0) != 0x80) { ++i; return 0xFFFFFFFF; }
        cp = (cp << 6) | (cc & 0x3F);
    }
    // Overlong forms, surrogates and values past U+10FFFF are invalid.
    static const char32_t minimum[5] = {0, 0, 0x80, 0x800, 0x10000};
    if (cp < minimum[len] || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) { ++i; return 0xFFFFFFFF; }
    i += len;
    return cp;
}

} // namespace

std::string toOledAscii(const std::string& utf8, int* unmapped) {
    std::string out;
    out.reserve(utf8.size());
    int missing = 0;
    for (size_t i = 0; i < utf8.size();) {
        const char32_t c = nextCodePoint(utf8, i);
        if (c == 0xFFFFFFFF) { out += '?'; ++missing; continue; }
        if (c < 0x80) {
            // Control characters (tabs, line feeds) would garble the line: a space instead.
            out += (c < 0x20 || c == 0x7F) ? ' ' : static_cast<char>(c);
            continue;
        }
        if (c >= 0xFF01 && c <= 0xFF5E) { out += static_cast<char>(c - 0xFF01 + 0x21); continue; }
        bool lower = false;
        const char* latin = latinOf(c, lower);
        if (!latin) { out += '?'; ++missing; continue; }
        if (lower) appendLower(out, latin);
        else out += latin;
    }
    if (unmapped) *unmapped = missing;
    return out;
}

bool readsOnOled(const std::string& utf8) {
    int missing = 0;
    toOledAscii(utf8, &missing);
    return missing == 0;
}

} // namespace rt::device
