#pragma once

// The scripts' string type (as::string) and the memory it uses.

#include <stddef.h>
#include <string>

namespace as {

/** Memory for as::string's characters. */
void* AllocString(size_t size);
void FreeString(void* ptr, size_t size);

/** The allocator of as::string: every block comes from as::AllocString. */
template <class T>
class StringAllocator {
public:
    typedef T value_type;

    StringAllocator() {}
    template <class U>
    StringAllocator(const StringAllocator<U>&) {}

    T* allocate(size_t n) { return n != 0 ? static_cast<T*>(AllocString(n * sizeof(T))) : nullptr; }
    void deallocate(T* ptr, size_t n) { FreeString(ptr, n * sizeof(T)); }
};

template <class T, class U>
inline bool operator==(const StringAllocator<T>&, const StringAllocator<U>&) {
    return true;
}
template <class T, class U>
inline bool operator!=(const StringAllocator<T>&, const StringAllocator<U>&) {
    return false;
}

typedef std::basic_string<char, std::char_traits<char>, StringAllocator<char> > basic_string;

/** The script string type (AngelScript's "string"). It is a libc++ basic_string with its own allocator. */
class string : public basic_string {
public:
    string(const char* str);
    string(const basic_string& str);
    string(const char* str, unsigned int length);
    string(const string& str);
    string();

    string& operator=(const string& str);
    string& operator=(const char* str);

    char& operator[](size_t index);
    const char& operator[](size_t index) const;

    // The rest are std::string's functions under the same names, for the script registration.
    /** The characters, or null when the string is empty. */
    const char* c_str_or_null() const;
    const char* c_str() const;
    bool empty() const;

    size_t find(const string& str, size_t start = 0) const;
    size_t rfind(const string& str, size_t start = npos) const;

    size_t length() const;
    // FAKE: the game's code has a copy of size() at every use, AngelScript's add-ons (built as C++14) call the one in
    // string.cpp.
#if __cplusplus >= 201703L && !defined(AS_STRING_DEFINE_SIZE)
    size_t size() const { return basic_string::size(); }
#else
    size_t size() const;
#endif
    void resize(size_t length);

    string substr(unsigned int start, int count) const;
};

} // namespace as
