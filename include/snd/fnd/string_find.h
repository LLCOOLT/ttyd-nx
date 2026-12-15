#pragma once

// snd::fnd::StringFind<T, Info>: an index of named T entries, sorted by the hash of the name and
// then by the name, for binary search. The class names are from RTTI.

#include <string.h>

#include <algorithm>
#include <string>
#include <utility>

#include "snd/fnd/crc32.h"
#include "types.h"

#ifdef SND_FND_STRING_FIND_HASH_ESCAPES
#define SND_FND_STRING_FIND_HASH_NOESCAPE
#else
#define SND_FND_STRING_FIND_HASH_NOESCAPE __attribute__((noescape))
#endif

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

    // An empty index with room for `capacity` entries (the sound data's indexes).
    explicit StringFind(s32 capacity) : m_SearchData(nullptr), m_Sorted(nullptr), m_Capacity(capacity) {
        if (capacity > 0) {
            m_SearchData = new SearchData[capacity];
            m_Sorted = new SearchData*[capacity];
            for (s32 i = 0; i < m_Capacity; i++) {
                SearchData& entry = m_SearchData[i];
                entry.m_Hash = 0;
                entry.m_Name = nullptr;
                entry.m_Data = nullptr;
                entry.m_Info = nullptr;
                m_Sorted[i] = nullptr;
            }
        }
        m_Count = 0;
    }

    // Appends an entry without sorting; Sort orders the index once every entry is in.
    void Push(const char* name, T* data, Info* info) {
        SearchData& entry = m_SearchData[m_Count];
        entry.m_Name = name;
        entry.m_Hash = CalcCrc32(name, 0);
        entry.m_Data = data;
        entry.m_Info = info;
        m_Sorted[m_Count] = &m_SearchData[m_Count];
        m_Count++;
    }

    // The entry of the sorted index called `name` with CRC-32 `hash`, or null.
    SearchData** SearchHash(const char* name, u32 hash) const { return Search(m_Sorted, m_Count, hash, name, 0); }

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
        bool operator()(const SearchData* lhs, const SearchData* rhs) const { return lhs->m_Hash < rhs->m_Hash; }
    };

    // Orders by name alone.
    struct NameLess {
        bool operator()(const SearchData* lhs, const char* rhs) const { return strcmp(lhs->m_Name, rhs) < 0; }
    };

    // Finds `name` (its first `length` characters if `length` is not 0) among `count` sorted
    // entries; `hash` is its CRC-32. Returns the entry, or null.
    // FAKE: noescape stands for the nocapture that link-time optimisation inferred in the game,
    // where the battle tables' searches are defined in another unit than the btl natives. The
    // unit that defines them (src/wld/btl/data/data.cpp) sets SND_FND_STRING_FIND_HASH_ESCAPES:
    // there the hash escapes, and the calls after a search are not tail calls.
    static SearchData** Search(SearchData** sorted, u32 count, const u32& hash SND_FND_STRING_FIND_HASH_NOESCAPE,
                               const char* name, u32 length) {
        // The search key is an entry holding the hash; comparing the hash as a plain value instead
        // lets clang merge the two compares of each equal_range step into one.
        SearchData hashKey;
        hashKey.m_Hash = hash;
        std::pair<SearchData**, SearchData**> range = std::equal_range(sorted, sorted + count, &hashKey, HashLess());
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

    // The data of the entry called `name`: null for a null name, before the index is built, or
    // when no entry has the name.
    T* Find(const char* name) const {
        if (name == nullptr || m_Sorted == nullptr) {
            return nullptr;
        }
        u32 hash = CalcCrc32(name, 0);
        SearchData** found = Search(m_Sorted, m_Count, hash, name, 0);
        if (found == nullptr) {
            return nullptr;
        }
        return (*found)->m_Data;
    }

    virtual ~StringFind() {
        delete[] m_SearchData;
        delete[] m_Sorted;
    }

    // FAKE: always_inline (docs/FAKES.md): InitializeVoiceData (its one caller) has the comparator's
    // slot behind the hash slots of its two inlined Get calls, i.e. the sort was inlined first.
    __attribute__((always_inline)) void Sort() { Sort(m_Sorted, m_Count); }

    // Sorts the first `count` entries of an index.
    static void Sort(SearchData** sorted, u32 count) { std::sort(sorted, sorted + count, Less()); }

    // The data of the entry called `name`, which must not be null: null before the index is
    // built, or when no entry has the name.
    T* Get(const char* name) const {
        if (m_Sorted == nullptr) {
            return nullptr;
        }
        u32 hash = CalcCrc32(name, 0);
        SearchData** found = Search(m_Sorted, m_Count, hash, name, 0);
        if (found == nullptr) {
            return nullptr;
        }
        return (*found)->m_Data;
    }

    // Appends an entry for `data` called `name` and sorts the index again.
    void Append(const char* name, T* data) {
        SearchData& entry = m_SearchData[m_Count];
        entry.m_Name = name;
        entry.m_Hash = CalcCrc32(name, 0);
        entry.m_Data = data;
        entry.m_Info = nullptr;
        m_Sorted[m_Count] = &m_SearchData[m_Count];
        m_Count++;
        if (m_Sorted != nullptr) {
            Sort(m_Sorted, m_Count);
        }
    }

    // Adds `data` as `name` unless an entry already has the name.
    __attribute__((always_inline)) void Add(const char* name, T* data) {  // FAKE: main inlines it into the Add* wrappers
        if (Get(name) != nullptr) {
            return;
        }
        Append(name, data);
    }

    SearchData* m_SearchData;
    SearchData** m_Sorted;
    s32 m_Capacity;
    s32 m_Count;
};

}  // namespace fnd
}  // namespace snd

// FAKE: the int table's vtable and destructors are defined in src/wld/btl/data/data.cpp (where main
// has them, reached directly there); the other units reach them through the GOT.
#ifndef SND_STRING_FIND_DEFINE_INT
extern template class snd::fnd::StringFind<s32>;
extern template class snd::fnd::StringFindSearchData<s32>;
#endif
