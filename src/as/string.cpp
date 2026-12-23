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

string::string(const char* str) : basic_string(str) {}

string::string(const basic_string& str) : basic_string(str) {}

string::string(const char* str, unsigned int length) : basic_string(str, length) {}

string::string(const string& str) : basic_string(str.data(), str.basic_string::size()) {}

string::string() {}

string& string::operator=(const string& str) {
    assign(str.data(), str.basic_string::size());
    return *this;
}

string& string::operator=(const char* str) {
    if (str != nullptr) {
        assign(str);
    } else {
        assign("");
    }
    return *this;
}

char& string::operator[](size_t index) {
    return basic_string::operator[](index);
}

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

const char* string::c_str() const {
    return basic_string::c_str();
}

bool string::empty() const {
    return basic_string::empty();
}

size_t string::find(const string& str, size_t start) const {
    return basic_string::find(str, start);
}

size_t string::rfind(const string& str, size_t start) const {
    return basic_string::rfind(str, start);
}

size_t string::length() const {
    return basic_string::length();
}

size_t string::size() const {
    return basic_string::size();
}

void string::resize(size_t length) {
    basic_string::resize(length);
}

string string::substr(unsigned int start, int count) const {
    return basic_string::substr(start, count);
}

} // namespace as
