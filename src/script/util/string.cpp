// The script namespace `util::string`: UTF-8 lengths and substrings.

#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"

namespace {

/** The first byte of a UTF-8 sequence (not a continuation byte 10xxxxxx). */
inline bool IsLeadByte(char c) {
    return static_cast<s8>(c) >= 0 || static_cast<u8>(c) >= 0xc0;
}

}  // namespace

/** The number of characters of the UTF-8 text `utf8`. */
static s32 Utf8Length(const as::string& utf8) {
    as::Context::current()->done();
    std::string str = utf8.c_str();
    size_t length = 0;
    for (const u8* p = reinterpret_cast<const u8*>(str.c_str()); *p != '\0'; p++) {
        if (*p >= 0xc0 || (*p & 0x80) == 0) {
            length++;
        }
    }
    return length;
}

/**
 * The first `n` UTF-8 characters of `str` from character `pos` (all of the rest when `n` is negative); empty
 * when `str` has fewer than `pos` characters.
 */
inline std::string Utf8Substring(const std::string& str, s32 pos, s32 n) {
    size_t count = n < 0 ? std::string::npos : n;
    const char* begin = str.c_str();
    const char* start = begin;
    if (pos != 0) {
        for (s64 i = 0;; start++) {
            if (*start == '\0') {
                return "";
            }
            if (IsLeadByte(*start)) {
                if (i == pos) {
                    break;
                }
                i++;
            }
        }
    }
    if (n >= 0) {
        size_t chars = 0;
        for (size_t i = 0; start[i] != '\0'; i++) {
            if (IsLeadByte(start[i])) {
                if (chars == count) {
                    return str.substr(start - begin, i);
                }
                chars++;
            }
        }
    }
    return str.substr(start - begin, std::string::npos);
}

/** `n` characters of the UTF-8 text `utf8` from character `pos` on. */
static as::string Utf8Substr(const as::string& utf8, s32 pos, s32 n) {
    as::Context::current()->done();
    return as::string(Utf8Substring(utf8.c_str(), pos, n).c_str());
}

/** The script API of namespace `util::string`. */
static as::RegisterGlobalFunction s_Utf8Length("util::string", asFUNCTION(Utf8Length), "as_s32 Utf8Length(const string& utf8_str)");
static as::RegisterGlobalFunction s_Utf8Substr("util::string", asFUNCTION(Utf8Substr), "string Utf8Substr(const string& utf8_str, as_s32 utf8_pos = 0, as_s32 utf8_n = -1)");
