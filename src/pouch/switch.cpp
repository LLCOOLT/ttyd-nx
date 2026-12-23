#include "pouch/switch.h"

#include <algorithm>
#include <cstring>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/string.h"
#include "fs/crc32.h"

namespace pouch {
namespace detail {

std::unique_ptr<u8[]> g_HeapBuffer;
nn::mem::StandardAllocator g_Heap;

nn::mem::StandardAllocator& GetHeap() {
    if (!g_HeapBuffer) {
        g_HeapBuffer.reset(new u8[HEAP_SIZE]());
        g_Heap.Initialize(g_HeapBuffer.get(), HEAP_SIZE);
    }
    return g_Heap;
}

}  // namespace detail

// The standard maps under Switch's local word and flag maps.
template <class V>
using SwitchStdMap = std::unordered_map<detail::string, V, std::hash<detail::string>, std::equal_to<detail::string>,
                                        detail::scoped_allocator<std::pair<const detail::string, V> > >;


// 0x71002b025c
void Switch::clearGlobal() {
    m_Gsw.clear();
    m_Gswf.clear();
    m_MessageFlagHashes.clear();
}

s32 Switch::getGsw(const char* name) {
    WordMap::iterator it = m_Gsw.find(name);
    if (it == m_Gsw.end()) {
        return 0;
    }
    return it->second;
}

void Switch::setGsw(const char* name, s32 value) {
    WordMap::iterator it = m_Gsw.find(name);
    if (it != m_Gsw.end()) {
        it->second = value;
    } else {
        m_Gsw.insert(std::make_pair(name, value));
    }
}

bool Switch::getGswf(const char* name) {
    FlagMap::iterator it = m_Gswf.find(name);
    if (it == m_Gswf.end()) {
        return false;
    }
    return it->second;
}

void Switch::setGswf(const char* name, bool value) {
    FlagMap::iterator it = m_Gswf.find(name);
    if (it != m_Gswf.end()) {
        it->second = value;
    } else {
        m_Gswf.insert(std::make_pair(name, value));
    }
}

s32 Switch::getLsw(const char* group, const char* name) {
    detail::unordered_map<detail::string, ST>::iterator g = m_Lsw.find(group);
    if (g == m_Lsw.end()) {
        return 0;
    }
    WordMap::iterator it = g->second.words.find(name);
    if (it == g->second.words.end()) {
        return 0;
    }
    return it->second;
}

// 0x71002b11d0
void Switch::setLsw(const char* group, const char* name, s32 value) {
    detail::unordered_map<detail::string, ST>::iterator g = m_Lsw.find(group);
    if (g == m_Lsw.end()) {
        ST words;
        words.words.emplace(name, value);
        m_Lsw.emplace(group, words);
        return;
    }
    WordMap::iterator it = g->second.words.find(name);
    if (it != g->second.words.end()) {
        it->second = value;
    } else {
        g->second.words.insert(std::make_pair(name, value));
    }
}

// 0x71002b2334
void Switch::setLswf(const char* group, const char* name, bool value) {
    detail::unordered_map<detail::string, FT>::iterator g = m_Lswf.find(group);
    if (g == m_Lswf.end()) {
        FT flags;
        flags.flags.emplace(name, value);
        m_Lswf.emplace(group, flags);
        return;
    }
    FlagMap::iterator it = g->second.flags.find(name);
    if (it != g->second.flags.end()) {
        it->second = value;
    } else {
        g->second.flags.insert(std::make_pair(name, value));
    }
}

void Switch::addMessageFlag(const char* name) {
    u32 hash = crc32(0, name, strlen(name));
    if (std::find(m_MessageFlagHashes.begin(), m_MessageFlagHashes.end(), hash) == m_MessageFlagHashes.end()) {
        m_MessageFlagHashes.push_back(std::move(hash));
    }
}

void Switch::clearGroup(const char* group) {
    detail::unordered_map<detail::string, ST>::iterator g = m_Lsw.find(group);
    if (g != m_Lsw.end()) {
        m_Lsw.erase(g);
    }
    detail::unordered_map<detail::string, FT>::iterator f = m_Lswf.find(group);
    if (f != m_Lswf.end()) {
        m_Lswf.erase(f);
    }
}

bool Switch::getLswf(const char* group, const char* name) {
    detail::unordered_map<detail::string, FT>::iterator g = m_Lswf.find(group);
    if (g == m_Lswf.end()) {
        return false;
    }
    FlagMap::iterator it = g->second.flags.find(name);
    if (it == g->second.flags.end()) {
        return false;
    }
    return it->second;
}

bool Switch::hasGsw(const char* name) { return m_Gsw.find(name) != m_Gsw.end(); }

// 0x71002b34e0
void Switch::keepGlobal(const CScriptArray& words, const CScriptArray& flags) {
    m_SavedGsw.clear();
    s32 wordCount = words.GetSize();
    for (s32 i = 0; i < wordCount; i++) {
        const as::string* name = static_cast<const as::string*>(words.At(i));
        WordMap::iterator it = m_Gsw.find(name->c_str());
        if (it != m_Gsw.end()) {
            m_SavedGsw.emplace(name->c_str(), it->second);
        }
    }
    m_SavedGswf.clear();
    s32 flagCount = flags.GetSize();
    for (s32 i = 0; i < flagCount; i++) {
        const as::string* name = static_cast<const as::string*>(flags.At(i));
        FlagMap::iterator it = m_Gswf.find(name->c_str());
        if (it != m_Gswf.end()) {
            m_SavedGswf.emplace(name->c_str(), it->second);
        }
    }
}

// 0x71002b3b20
void Switch::restoreGlobal() {
    for (std::pair<detail::string, s32> entry : m_SavedGsw) {
        setGsw(entry.first.c_str(), entry.second);
    }
    m_SavedGsw.clear();
    for (std::pair<detail::string, bool> entry : m_SavedGswf) {
        setGswf(entry.first.c_str(), entry.second);
    }
    m_SavedGswf.clear();
}

}  // namespace pouch

// Kept (possibly original): explicit instantiations: main places the node release of the local
// switch maps in this file, next to the heap it frees to (reached directly); src/pouch/pouch.cpp,
// which calls them first, declares them extern.
template void pouch::SwitchStdMap<pouch::Switch::ST>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::ST>::__table::__next_pointer) _NOEXCEPT;
template void pouch::SwitchStdMap<pouch::Switch::FT>::__table::__deallocate_node(pouch::SwitchStdMap<pouch::Switch::FT>::__table::__next_pointer) _NOEXCEPT;
// Kept (possibly original): explicit instantiations: main places the copy of a local word or flag
// map in this file too; the save data's reader (src/save/data/pouch.cpp) calls it out of line.
template void pouch::SwitchStdMap<s32>::__table::__assign_multi<pouch::SwitchStdMap<s32>::__table::const_iterator>(pouch::SwitchStdMap<s32>::__table::const_iterator, pouch::SwitchStdMap<s32>::__table::const_iterator);
template void pouch::SwitchStdMap<bool>::__table::__assign_multi<pouch::SwitchStdMap<bool>::__table::const_iterator>(pouch::SwitchStdMap<bool>::__table::const_iterator, pouch::SwitchStdMap<bool>::__table::const_iterator);
// Kept (possibly original): explicit instantiation: main emits pouch::detail::vector<u32>'s destructors
// (0x71002b6974 D2, 0x71002b6994 D0) here.
template class pouch::detail::vector<u32>;
// Kept (possibly original): explicit instantiations: main keeps the local maps' vtables and
// destructors in this file (0x71002b681c..0x71002b6974), from Switch's constructor.
template class pouch::detail::unordered_map<pouch::detail::string, pouch::Switch::ST>;
template class pouch::detail::unordered_map<pouch::detail::string, pouch::Switch::FT>;

namespace {

// FAKE: a used member pointer keeps vector<u32>::push_back(u32&&) out of line (0x71002b3474), as
// main has it: with addMessageFlag as its only caller clang inlines it.
typedef std::vector<u32, pouch::detail::scoped_allocator<u32> > FlagHashVector;
__attribute__((used)) void (FlagHashVector::*const s_KeepFlagHashPushBack)(u32&&) = &FlagHashVector::push_back;

}  // namespace
