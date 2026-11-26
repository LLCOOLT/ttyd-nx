#include "pouch/switch.h"

namespace pouch {
namespace detail {

std::unique_ptr<u8[]> g_HeapBuffer;
nn::mem::StandardAllocator g_Heap;

}  // namespace detail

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

void Switch::setLsw(const char* group, const char* name, s32 value) {
    detail::unordered_map<detail::string, ST>::iterator g = m_Lsw.find(group);
    if (g == m_Lsw.end()) {
        ST words;
        words.words.emplace(name, value);
        m_Lsw.emplace(group, std::move(words));
        return;
    }
    WordMap::iterator it = g->second.words.find(name);
    if (it != g->second.words.end()) {
        it->second = value;
    } else {
        g->second.words.insert(std::make_pair(name, value));
    }
}

void Switch::setLswf(const char* group, const char* name, bool value) {
    detail::unordered_map<detail::string, FT>::iterator g = m_Lswf.find(group);
    if (g == m_Lswf.end()) {
        FT flags;
        flags.flags.emplace(name, value);
        m_Lswf.emplace(group, std::move(flags));
        return;
    }
    FlagMap::iterator it = g->second.flags.find(name);
    if (it != g->second.flags.end()) {
        it->second = value;
    } else {
        g->second.flags.insert(std::make_pair(name, value));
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

}  // namespace pouch
