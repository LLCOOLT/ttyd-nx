#pragma once

// snd::fnd::StringFind<T, Info>: an index of named T entries, sorted by the hash of the name and
// then by the name, for binary search. The class names are from RTTI.

#include <string.h>

#include <algorithm>
#include <string>
#include <utility>

#include "types.h"

namespace snd {
namespace fnd {

template <typename T, typename Info = void>
class StringFindSearchData {
public:
    virtual ~StringFindSearchData() {}

    u32 m_Hash;
    const char* m_Name;
    T* m_Data;
    Info* m_Info;
};

template <typename T, typename Info = void>
class StringFind {
public:
    typedef StringFindSearchData<T, Info> SearchData;

    // Orders by hash, then by name.
    struct Less {
        bool operator()(const SearchData* lhs, const SearchData* rhs) const {
            if (lhs->m_Hash != rhs->m_Hash) {
                return lhs->m_Hash < rhs->m_Hash;
            }
            return strcmp(lhs->m_Name, rhs->m_Name) < 0;
        }
    };

    // Orders by hash alone.
    struct HashLess {
        bool operator()(const SearchData* lhs, const u32& rhs) const { return lhs->m_Hash < rhs; }
        bool operator()(const u32& lhs, const SearchData* rhs) const { return lhs < rhs->m_Hash; }
    };

    // Orders by name alone.
    struct NameLess {
        bool operator()(const SearchData* lhs, const char* rhs) const { return strcmp(lhs->m_Name, rhs) < 0; }
    };

    // Finds `name` (its first `length` characters if `length` is not 0) among `count` sorted
    // entries; `hash` is its CRC-32. Returns the entry, or null.
    static SearchData** Search(SearchData** sorted, u32 count, const u32& hash, const char* name, u32 length) {
        std::pair<SearchData**, SearchData**> range = std::equal_range(sorted, sorted + count, hash, HashLess());
        if (range.first == range.second) {
            return nullptr;
        }
        if (range.first + 1 == range.second) {
            return range.first;
        }
        std::string key(name);
        if (length != 0) {
            key = key.substr(0, length);
        }
        SearchData** it = std::lower_bound(range.first, range.second, key.c_str(), NameLess());
        if (it != range.second && strcmp((*it)->m_Name, key.c_str()) == 0) {
            return it;
        }
        return nullptr;
    }

    virtual ~StringFind() {
        delete[] m_SearchData;
        delete[] m_Sorted;
    }

    void Sort() { std::sort(m_Sorted, m_Sorted + m_Count, Less()); }

    SearchData* m_SearchData;
    SearchData** m_Sorted;
    s32 m_Capacity;
    s32 m_Count;
};

}  // namespace fnd
}  // namespace snd
