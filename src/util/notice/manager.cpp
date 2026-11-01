#include "util/notice/manager.h"

#include <algorithm>
#include <new>

#include <angelscript.h>

namespace as {
namespace util {
namespace notice {

namespace {

const u32 NO_THREAD = 0x2000;

typedef std::vector<Manager::Entry> Entries;

// The entries [begin, begin + num) of a list, clipped to its size; num < 0 runs to the end.
struct Range {
    Range(Entries& entries, s32 begin, s32 num) {
        s32 size = static_cast<s32>(entries.size());
        s32 index = std::min(begin, size);
        if (begin < 0) {
            index = 0;
        }
        s64 stop = static_cast<s64>(index) + num;
        last = static_cast<u64>(stop) < entries.size() ? entries.begin() + stop : entries.end();
        if (num < 0) {
            last = entries.end();
        }
        first = entries.begin() + index;
    }

    Entries::iterator Find(asIScriptFunction* func) const {
        return std::find_if(first, last, [func](const Manager::Entry& entry) { return entry.func == func; });
    }

    Entries::iterator first;
    Entries::iterator last;
};

inline Entries::iterator FindID(Entries& entries, u32 id) {
    return std::find_if(entries.begin(), entries.end(), [id](const Manager::Entry& entry) { return entry.id == id; });
}

inline bool IsPriorityLevel(s32 priority_level) {
    return priority_level >= PriorityLevel_Highest && priority_level <= PriorityLevel_Lowest;
}

}  // namespace

Manager::Entry::Entry(const Entry& other) {
    func = other.func;
    func->AddRef();
    id = other.id;
    priority = other.priority;
}

Manager::Entry& Manager::Entry::operator=(const Entry& other) {
    if (func != nullptr) {
        func->Release();
    }
    func = other.func;
    func->AddRef();
    id = other.id;
    priority = other.priority;
    return *this;
}

Manager::Entry::~Entry() { func->Release(); }

Manager::Manager()
    : TypeMax(0x100),
      m_CounterMask(0x00FFFFFF),
      m_TypeMask(0xFF000000),
      m_CounterShift(0),
      m_TypeShift(24),
      m_NoticeThread{0, NO_THREAD},
      m_NoticeThreadObj(nullptr),
      m_NoticeType(nullptr) {}

Manager::~Manager() {}

void Manager::Construct(Manager* self) { new (self) Manager(); }

void Manager::Destruct(Manager* self) { self->~Manager(); }

u32 Manager::AddFunc(s32 type, asIScriptFunction* func, s32 priority_level) {
    return AddFuncInsert(type, -1, func, priority_level);
}

u32 Manager::AddFuncInsert(s32 type, s32 index, asIScriptFunction* func, s32 priority_level) {
    if (!IsPriorityLevel(priority_level) || type < 0 || type >= TypeMax || func == nullptr) {
        return 0;
    }
    if (type >= static_cast<s32>(m_Types.size())) {
        if (index > 0) {
            index = -1;
        }
        m_Types.resize(type + 1);
    }
    Type& t = m_Types[type];
    if (static_cast<u64>(static_cast<s64>(index)) >= t.entries.size()) {
        index = -1;
    }
    u32 counter = ++t.counter & m_CounterMask;
    if (counter == 0) {
        counter = 1;
    }
    t.counter = counter;
    u32 id = (counter << m_CounterShift & m_CounterMask) | (type << m_TypeShift & m_TypeMask);
    Entry entry(id, priority_level, func);
    if (index < 0) {
        t.entries.push_back(entry);
    } else {
        t.entries.insert(t.entries.begin() + index, entry);
    }
    return entry.id;
}

bool Manager::RemoveFunc(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (func == nullptr || t.entries.empty()) {
        return false;
    }
    Range range(t.entries, begin_index, num_index);
    Entries::iterator it = range.Find(func);
    if (it == range.last) {
        return false;
    }
    t.entries.erase(it);
    return true;
}

bool Manager::RemoveID(s32 type, u32 id) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || !IsTypeID(type, id)) {
        return false;
    }
    Entries::iterator it = FindID(t.entries, id);
    if (it == t.entries.end()) {
        return false;
    }
    t.entries.erase(it);
    return true;
}

bool Manager::RemoveIndex(s32 type, s32 index) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || index < 0 || static_cast<u32>(index) >= t.entries.size()) {
        return false;
    }
    Entries::iterator it = t.entries.begin() + index;
    if (it == t.entries.end()) {
        return false;
    }
    t.entries.erase(it);
    return true;
}

bool Manager::RemoveTypeAll(s32 type) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    t.entries.clear();
    return true;
}

bool Manager::RemoveAll() {
    m_Types.clear();
    return true;
}

bool Manager::SetPriorityFunc(s32 type, asIScriptFunction* func, s32 priority_level, s32 begin_index,
                              s32 num_index) {
    if (!IsPriorityLevel(priority_level)) {
        return false;
    }
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (func == nullptr || t.entries.empty()) {
        return false;
    }
    Range range(t.entries, begin_index, num_index);
    Entries::iterator it = range.Find(func);
    if (it == range.last) {
        return false;
    }
    it->priority = priority_level;
    return true;
}

bool Manager::SetPriorityID(s32 type, u32 id, s32 priority_level) {
    if (!IsPriorityLevel(priority_level)) {
        return false;
    }
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || !IsTypeID(type, id)) {
        return false;
    }
    Entries::iterator it = FindID(t.entries, id);
    if (it == t.entries.end()) {
        return false;
    }
    it->priority = priority_level;
    return true;
}

bool Manager::SetPriorityIndex(s32 type, s32 index, s32 priority_level) {
    if (!IsPriorityLevel(priority_level)) {
        return false;
    }
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || index < 0 || static_cast<u32>(index) >= t.entries.size()) {
        return false;
    }
    Entries::iterator it = t.entries.begin() + index;
    if (it == t.entries.end()) {
        return false;
    }
    it->priority = priority_level;
    return true;
}

s32 Manager::GetIndex(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index) {
    if (!HasType(type)) {
        return -1;
    }
    Type& t = m_Types[type];
    if (func == nullptr || t.entries.empty()) {
        return -1;
    }
    Range range(t.entries, begin_index, num_index);
    Entries::iterator it = range.Find(func);
    if (it == range.last) {
        return -1;
    }
    return static_cast<s32>(it - t.entries.begin());
}

s32 Manager::GetIndex(s32 type, u32 id) {
    if (!HasType(type)) {
        return -1;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || !IsTypeID(type, id)) {
        return -1;
    }
    Entries::iterator it = FindID(t.entries, id);
    if (it == t.entries.end()) {
        return -1;
    }
    return static_cast<s32>(it - t.entries.begin());
}

asIScriptFunction* Manager::GetFunc(s32 type, s32 index) {
    if (!HasType(type)) {
        return nullptr;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || index < 0 || static_cast<u32>(index) >= t.entries.size()) {
        return nullptr;
    }
    Entries::iterator it = t.entries.begin() + index;
    if (it == t.entries.end()) {
        return nullptr;
    }
    return it->func;
}

asIScriptFunction* Manager::GetFunc(s32 type, u32 id) {
    if (!HasType(type)) {
        return nullptr;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || !IsTypeID(type, id)) {
        return nullptr;
    }
    Entries::iterator it = FindID(t.entries, id);
    if (it == t.entries.end()) {
        return nullptr;
    }
    return it->func;
}

u32 Manager::GetID(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index) {
    if (!HasType(type)) {
        return 0;
    }
    Type& t = m_Types[type];
    if (func == nullptr || t.entries.empty()) {
        return 0;
    }
    Range range(t.entries, begin_index, num_index);
    Entries::iterator it = range.Find(func);
    if (it == range.last) {
        return 0;
    }
    return it->id;
}

u32 Manager::GetID(s32 type, s32 index) {
    if (!HasType(type)) {
        return 0;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || index < 0 || static_cast<u32>(index) >= t.entries.size()) {
        return 0;
    }
    Entries::iterator it = t.entries.begin() + index;
    if (it == t.entries.end()) {
        return 0;
    }
    return it->id;
}

s32 Manager::Size() { return static_cast<s32>(m_Types.size()); }

s32 Manager::TypeSize(s32 type) {
    if (!HasType(type)) {
        return 0;
    }
    Type& t = m_Types[type];
    return static_cast<s32>(t.entries.size());
}

bool Manager::Notice(s32 type, s32 begin_index, s32 num_index) { return NoticeInOrder(type, false, begin_index, num_index); }

bool Manager::NoticeAscending(s32 type, s32 begin_index, s32 num_index) {
    return NoticeInOrder(type, false, begin_index, num_index);
}

bool Manager::NoticeDescending(s32 type, s32 begin_index, s32 num_index) {
    return NoticeInOrder(type, true, begin_index, num_index);
}

}  // namespace notice
}  // namespace util
}  // namespace as
