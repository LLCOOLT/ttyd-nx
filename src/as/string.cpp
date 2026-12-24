// as::string: the scripts' string type. Most functions only pass on to std::basic_string.

#define AS_STRING_DEFINE_SIZE
#include "as/string.h"

#include "as/memory.h"

namespace as {

/** Memory for as::string's characters. */
void* AllocString(size_t size) {
    return Alloc(size);
}

/** Frees the memory of a script string. */
void FreeString(void* ptr, size_t size) {
    Free(ptr);
}

/** A copy of the C string `str`. */
string::string(const char* str) : basic_string(str) {}

/** A copy of the standard string `str`. */
string::string(const basic_string& str) : basic_string(str) {}

/** The first `length` characters of `str`. */
string::string(const char* str, unsigned int length) : basic_string(str, length) {}

/** A copy of `str`. */
string::string(const string& str) : basic_string(str.data(), str.basic_string::size()) {}

/** An empty string. */
string::string() {}

/** Becomes a copy of `str`. */
string& string::operator=(const string& str) {
    assign(str.data(), str.basic_string::size());
    return *this;
}

/** Becomes a copy of the C string `str`; empty for null. */
string& string::operator=(const char* str) {
    if (str != nullptr) {
        assign(str);
    } else {
        assign("");
    }
    return *this;
}

/** The character at `index`. */
char& string::operator[](size_t index) {
    return basic_string::operator[](index);
}

/** The character at `index`, to read only. */
const char& string::operator[](size_t index) const {
    return basic_string::operator[](index);
}

/** The characters, or null when the string is empty. */
const char* string::c_str_or_null() const {
    const char* str = basic_string::c_str();
    if (str != nullptr && *str == '\0') {
        return nullptr;
    }
    return str;
}

/** The characters, ended by a 0. */
const char* string::c_str() const {
    return basic_string::c_str();
}

/** Whether it has no characters. */
bool string::empty() const {
    return basic_string::empty();
}

/** Where `str` first occurs, looking from `start` on; the largest size_t if it does not. */
size_t string::find(const string& str, size_t start) const {
    return basic_string::find(str, start);
}

/** Where `str` last occurs, looking from `start` backwards; the largest size_t if it does not. */
size_t string::rfind(const string& str, size_t start) const {
    return basic_string::rfind(str, start);
}

/** The number of characters. */
size_t string::length() const {
    return basic_string::length();
}

/** The number of characters. */
size_t string::size() const {
    return basic_string::size();
}

/** Cuts it, or fills it up with zeros, to `length` characters. */
void string::resize(size_t length) {
    basic_string::resize(length);
}

/** Up to `count` characters from `start` on. */
string string::substr(unsigned int start, int count) const {
    return basic_string::substr(start, count);
}

} // namespace as
