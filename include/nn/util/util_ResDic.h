#pragma once

// A resource dictionary (nn::util::ResDic): names of a resource's entries, found by a Patricia
// trie. Entry 0 is the root; entry i + 1 is the i-th name.

#include <algorithm>
#include <cstring>
#include <string_view>

#include "types.h"

namespace nn {
namespace util {

/** A length-prefixed name in a resource file: the characters follow the 16-bit length. */
struct BinString {
    u16 length;
    char chars[1];
};

class ResDic {
public:
    /** The number of names. */
    int GetCount() const { return m_Count; }
    /** The i-th name (a length-prefixed string; the characters follow the 16-bit length). */
    const char* GetKeyString(int index) const { return m_Entries[index + 1].pKey->chars; }
    std::string_view GetKey(int index) const {
        const BinString* pKey = m_Entries[index + 1].pKey;
        return std::string_view(pKey->chars, pKey->length);
    }

    /** The index of the name `key`, or -1. */
    int FindIndex(const std::string_view& key) const {
        const Entry* pEntry = FindImpl(key);
        const BinString* found = pEntry->pKey;
        size_t foundLength = found->length;
        size_t length = std::min(foundLength, key.length());
        int result = length != 0 ? std::memcmp(found->chars, key.data(), length) : 0;
        if (result == 0 && key.length() >= foundLength && key.length() <= foundLength) {
            return static_cast<int>(pEntry - &m_Entries[1]);
        }
        return -1;
    }

    /** The index of the name `pKey` (null for the empty name), or -1. */
    int FindIndex(const char* pKey) const {
        return FindIndex(std::string_view(pKey, pKey != nullptr ? std::strlen(pKey) : 0));
    }

    /**
     * The index of the entry the trie leads `pKey` to, for a name known to be there (no compare of the name).
     */
    int FindIndexUnverified(const char* pKey) const {
        std::string_view key(pKey, pKey != nullptr ? std::strlen(pKey) : 0);
        return static_cast<int>(FindImpl(key) - &m_Entries[1]);
    }

private:
    struct Entry;

    /**
     * The entry the trie leads `key` to: each step down tests the bit `refBit` of the key, counted
     * from its last character, until the bits stop increasing.
     */
    const Entry* FindImpl(const std::string_view& key) const {
        const Entry* pParent = &m_Entries[0];
        const Entry* pChild = &m_Entries[pParent->children[0]];
        while (pParent->refBit < pChild->refBit) {
            pParent = pChild;
            pChild = &m_Entries[pChild->children[ExtractRefBit(key, pChild->refBit)]];
        }
        return pChild;
    }

    static size_t ExtractRefBit(std::string_view key, int refBit) {
        int charIndex = refBit >> 3;
        if (static_cast<size_t>(charIndex) < key.length()) {
            int bitIndex = refBit & 7;
            // FAKE: the signed char matches main's ldrsb; bits 0-7 are the same either way.
            return (static_cast<signed char>(key[key.length() - charIndex - 1]) >> bitIndex) & 1;
        }
        return 0;
    }

    struct Entry {
        s32 refBit;
        u16 children[2];
        const BinString* pKey;
    };

    u32 m_Signature;  // 0x0
    s32 m_Count;      // 0x4
    Entry m_Entries[1];  // 0x8
};
static_assert(sizeof(ResDic) == 0x18, "ResDic layout");

}  // namespace util
}  // namespace nn
