#include "util/notice/manager.h"

#include <algorithm>
#include <new>

#include <angelscript.h>

#include "as/context.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/script.h"

namespace as {
namespace util {
namespace notice {

namespace {

/** Manager::m_NoticeState: what the current entry is doing. */
enum NoticeState {
    NOTICE_NEXT = 0,     // look for the next entry of the level
    NOTICE_RUNNING = 1,  // its callback runs in m_NoticeContext
    NOTICE_SKIP = 2,     // the entry has another level
};

/** Manager::m_NoticeStep: where the level loop is. */
enum NoticeStep {
    STEP_LEVEL = 0,  // start the next level
    STEP_ENTRY = 1,  // go through the level's entries
};

typedef std::vector<Manager::Entry> Entries;

/** The entries [begin, begin + num) of a list, clipped to its size; num < 0 runs to the end. */
struct Range {
    Range(Entries& entries, s32 begin, s32 num) {
        s32 index = begin < 0 ? 0 : std::min(begin, static_cast<s32>(entries.size()));
        s32 stop = index + num;
        if (num < 0) {
            last = entries.end();
        } else {
            last = static_cast<u64>(stop) < entries.size() ? entries.begin() + stop : entries.end();
        }
        first = entries.begin() + index;
    }

    Entries::iterator Find(asIScriptFunction* func) const {
        return std::find_if(first, last, [func](const Manager::Entry& entry) { return entry.func == func; });
    }

    Entries::iterator first;
    Entries::iterator last;
};

/** The entry with the id `id`. */
inline Entries::iterator FindID(Entries& entries, u32 id) {
    return std::find_if(entries.begin(), entries.end(), [id](const Manager::Entry& entry) { return entry.id == id; });
}

/** Whether `priority_level` is one of the levels. */
inline bool IsPriorityLevel(s32 priority_level) {
    return priority_level >= PriorityLevel_Highest && priority_level <= PriorityLevel_Lowest;
}

}  // namespace

/** Takes a reference of its own to the callback of `other`. */
Manager::Entry::Entry(const Entry& other) {
    func = other.func;
    func->AddRef();
    id = other.id;
    priority = other.priority;
}

/** Takes over the callback of `other`. */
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

/** Lets go of the callback. */
Manager::Entry::~Entry() {
    func->Release();
}

/** Makes a manager without callbacks for up to 256 types of notice. */
Manager::Manager()
    : TypeMax(0x100),
      m_CounterMask(0x00FFFFFF),
      m_TypeMask(0xFF000000),
      m_CounterShift(0),
      m_TypeShift(24),
      m_NoticeType(nullptr) {}

/** Lets go of all callbacks. */
Manager::~Manager() {}

/** Script constructor and destructor (asCALL_CDECL_OBJLAST). */
void Manager::Construct(Manager* self) {
    new (self) Manager();
}

/** The script destructor. */
void Manager::Destruct(Manager* self) {
    self->~Manager();
}

/**
 * Adds `func` to the callbacks of `type`, at `index` or at the end, and returns its id (0 on failure).
 * Takes over the caller's reference to `func`.
 */
u32 Manager::AddFunc(s32 type, asIScriptFunction* func, s32 priority_level) {
    return AddFuncInsert(type, -1, func, priority_level);
}

/**
 * Adds `func` to the callbacks of `type` before the one at `index`, or at the end when `index` is
 * negative, and returns its id (0 on failure).
 */
u32 Manager::AddFuncInsert(s32 type, s32 index, asIScriptFunction* func, s32 priority_level) {
    if (!IsPriorityLevel(priority_level) || type < 0 || type >= TypeMax || func == nullptr) {
        return 0;
    }
    if (type >= Size()) {
        s32 size = type + 1;
        if (index > 0) {
            index = -1;
        }
        m_Types.resize(size);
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
    Entry entry(0, priority_level, func);
    u32 type_mask = m_TypeMask;
    u32 type_shift = m_TypeShift;
    u32 counter_shift = m_CounterShift;
    u32 counter_mask = m_CounterMask;
    entry.id = (type << type_shift & type_mask) | (counter << counter_shift & counter_mask);
    if (index < 0) {
        t.entries.push_back(entry);
    } else {
        t.entries.insert(t.entries.begin() + index, entry);
    }
    return entry.id;
}

/**
 * The `func` forms search the entries [begin_index, begin_index + num_index), all of them after
 * begin_index when num_index is negative.
 */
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

/** Removes the callback with the id `id`. */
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

/** Removes the callback at `index`. */
bool Manager::RemoveIndex(s32 type, s32 index) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (t.entries.empty() || index < 0 || static_cast<u32>(index) >= t.entries.size()) {
        return false;
    }
    Entries::iterator it = t.entries.begin() + index;
    if (it != t.entries.end()) {
        t.entries.erase(it);
        return true;
    }
    return false;
}

/** Removes all callbacks of `type`. */
bool Manager::RemoveTypeAll(s32 type) {
    if (!HasType(type)) {
        return false;
    }
    Type& t = m_Types[type];
    if (!t.entries.empty()) {
        t.entries.clear();
    }
    return true;
}

/** Removes all callbacks. */
bool Manager::RemoveAll() {
    if (!m_Types.empty()) {
        m_Types.clear();
    }
    return true;
}

/** Changes the priority of `func` among the callbacks from `begin_index` on. */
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

/** Changes the priority of the callback with the id `id`. */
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

/** Changes the priority of the callback at `index`. */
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
    if (t.entries.begin() + index == t.entries.end()) {
        return false;
    }
    t.entries[index].priority = priority_level;
    return true;
}

/** The place of `func` among the callbacks from `begin_index` on, -1 for none. */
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

/** The place of the callback with the id `id`, -1 for none. */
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

/** A callback of `type`, null for none. */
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

/** A callback of `type`, null for none. */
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

/** The id of a callback of `type`, 0 for none. */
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

/** The id of a callback of `type`, 0 for none. */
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

/** How many types have a list of callbacks. */
s32 Manager::Size() {
    return static_cast<s32>(m_Types.size());
}

/** The number of callbacks of `type`. */
s32 Manager::TypeSize(s32 type) {
    if (!HasType(type)) {
        return 0;
    }
    Type& t = m_Types[type];
    return static_cast<s32>(t.entries.size());
}

/** Calls the callbacks of `type` in order. */
bool Manager::Notice(s32 type, s32 begin_index, s32 num_index) {
    return NoticeInOrder(type, NoticeOrder_Ascending, begin_index, num_index);
}

/** Calls the callbacks of `type` from the first to the last. */
bool Manager::NoticeAscending(s32 type, s32 begin_index, s32 num_index) {
    return NoticeInOrder(type, NoticeOrder_Ascending, begin_index, num_index);
}

/** Calls the callbacks of `type` from the last to the first. */
bool Manager::NoticeDescending(s32 type, s32 begin_index, s32 num_index) {
    return NoticeInOrder(type, NoticeOrder_Descending, begin_index, num_index);
}

/**
 * Calls the callbacks of `type` level by level, each level in the given index order. A native that
 * waits: each callback runs in its own context, and the next one starts once it has ended.
 */
bool Manager::NoticeInOrder(s32 type, NoticeOrder order, s32 begin_index, s32 num_index) {
    s32 state;
    if (as::Context::running()->isFirstCall()) {
        if (!HasType(type)) {
            as::Context::current()->done();
            return false;
        }
        Type* t = &m_Types[type];
        m_NoticeState = NOTICE_NEXT;
        m_NoticeType = t;
        if (begin_index < 0) {
            m_NoticeBegin = 0;
        } else if (begin_index > static_cast<s32>(t->entries.size())) {
            m_NoticeBegin = static_cast<s32>(t->entries.size());
        } else {
            m_NoticeBegin = begin_index;
        }
        if (num_index < 0 || m_NoticeBegin + num_index > static_cast<s32>(t->entries.size())) {
            num_index = static_cast<s32>(t->entries.size()) - m_NoticeBegin;
        }
        m_NoticeNum = num_index;
        m_NoticeStep = STEP_LEVEL;
        m_NoticeLevel = PriorityLevel_Highest;
        state = NOTICE_NEXT;
    } else {
        state = m_NoticeState;
    }

    for (;;) {
        if (state == NOTICE_NEXT) {
            // Find the next entry: the entries of a level in order, then the next level.
            for (;;) {
                switch (m_NoticeStep) {
                case STEP_LEVEL:
                    m_NoticeLevelValid = m_NoticeLevel <= PriorityLevel_Lowest;
                    if (m_NoticeLevel > PriorityLevel_Lowest) {
                        goto done;
                    }
                    m_NoticeStep = STEP_ENTRY;
                    m_NoticeIndex = m_NoticeBegin;
                    [[fallthrough]];
                case STEP_ENTRY: {
                    bool ended = m_NoticeNum < 0
                                     ? m_NoticeIndex >= static_cast<s32>(m_NoticeType->entries.size())
                                     : m_NoticeIndex >= m_NoticeBegin + m_NoticeNum;
                    if (!ended) {
                        break;
                    }
                    m_NoticeStep = STEP_LEVEL;
                    m_NoticeLevel++;
                    continue;
                }
                }
                break;
            }
            if (!m_NoticeLevelValid) {
                goto done;
            }

            as::Context* context = as::Context::current();
            as::ScriptHandle script(context->m_Script.get());

            // Descending runs the range back to front.
            s32 index;
            if (order == NoticeOrder_Descending) {
                index = m_NoticeBegin + m_NoticeNum - 1 - (m_NoticeIndex - m_NoticeBegin);
            } else {
                index = m_NoticeIndex;
            }
            Entry& entry = m_NoticeType->entries.at(index);
            if (entry.priority != m_NoticeLevel) {
                state = NOTICE_SKIP;
            } else {
                const char* decl = entry.func->GetDeclaration(true, true, false);
                if (as::g_Manager->findFunction(script.get(), decl, nullptr, false) == nullptr) {
                    // Not in the context's script: the script of the module it runs.
                    const char* module = as::Context::running()->m_ScriptContext->GetFunction(0)->GetModuleName();
                    script = as::g_Manager->findScript(module);
                }
                as::Script* target = script.get();
                if (target == nullptr) {
                    goto done;
                }
                m_NoticeContext = as::g_Manager->createContext(target->m_Name, script, decl, entry.func,
                                                               as::Context::current()->m_Priority,
                                                               as::Context::current()->m_RunCtrl,
                                                               as::CONTEXT_MAIN_THREAD);

                // The callback runs with the characters and the work of the calling context.
                as::Context* source = as::Context::running();
                as::Context* run = m_NoticeContext.operator->();
                run->m_Gmap = source->m_Gmap;
                run->m_Player = source->m_Player;
                run->m_Npc = source->m_Npc;
                run->m_Party = source->m_Party;
                run->m_Mobj = source->m_Mobj;
                run->m_Item = source->m_Item;
                run->m_BattleUnitId = source->m_BattleUnitId;
                run->m_InheritWork[0].setVariable(source->m_InheritWork[0]);
                run->m_InheritWork[1].setVariable(source->m_InheritWork[1]);
                run->m_InheritData = source->m_InheritData;
// Kept (possibly original): the loop is written out for every round, as in the original.
#pragma clang loop unroll(full)
                for (s32 i = 0; i < as::LOCAL_WORK_COUNT; i++) {
                    m_NoticeContext.get()->m_LocalWork[i].setVariable(as::Context::current()->m_LocalWork[i]);
                }
                for (u32 i = 0; i < sizeof(source->m_ExitData); i++) {
                    m_NoticeContext->m_ExitData[i] = as::Context::running()->m_ExitData[i];
                }

                as::g_Manager->executeContext(m_NoticeContext);
                state = NOTICE_RUNNING;
            }
            m_NoticeState = state;
        }

        if (state == NOTICE_SKIP) {
            // Nothing to wait for.
        } else if (state == NOTICE_RUNNING) {
            // Wait while the callback's context runs.
            as::Context* callback = m_NoticeContext.get();
            if (callback != nullptr && callback->m_State == as::Context::STATE_RUNNING) {
                as::Context::running()->wait();
                return true;
            }
        } else {
            continue;
        }
        // The entry is done or skipped: on to the next.
        state = NOTICE_NEXT;
        m_NoticeState = NOTICE_NEXT;
        m_NoticeIndex++;
    }

done:
    as::Context::current()->done();
    return true;
}

}  // namespace notice
}  // namespace util
}  // namespace as

/** The script API (util::notice). */
static as::RegisterGlobalProperty s_PriorityLevel_Lowest("util::notice", "const as_s32 PriorityLevel_Lowest", &as::util::notice::PriorityLevel_Lowest);
static as::RegisterGlobalProperty s_PriorityLevel_Low("util::notice", "const as_s32 PriorityLevel_Low", &as::util::notice::PriorityLevel_Low);
static as::RegisterGlobalProperty s_PriorityLevel_Normal("util::notice", "const as_s32 PriorityLevel_Normal", &as::util::notice::PriorityLevel_Normal);
static as::RegisterGlobalProperty s_PriorityLevel_High("util::notice", "const as_s32 PriorityLevel_High", &as::util::notice::PriorityLevel_High);
static as::RegisterGlobalProperty s_PriorityLevel_Highest("util::notice", "const as_s32 PriorityLevel_Highest", &as::util::notice::PriorityLevel_Highest);
static as::RegisterFuncdef s_NoticeCallback("util::notice", "void NoticeCallback()");
static as::RegisterObjectType s_TypeManager("util::notice", "Manager", sizeof(as::util::notice::Manager), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_ManagerConstruct("util::notice", "Manager", asFUNCTION(as::util::notice::Manager::Construct), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ManagerDestruct("util::notice", "Manager", asFUNCTION(as::util::notice::Manager::Destruct), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectProperty s_Manager_TypeMax("util::notice", "Manager", "const s32 TypeMax", offsetof(as::util::notice::Manager, TypeMax));
static as::RegisterObjectMethod s_Manager_AddFunc("util::notice", "Manager", asMETHOD(as::util::notice::Manager, AddFunc), "u32 AddFunc(s32 type, NoticeCallback ref func, s32 priority_level=util::notice::PriorityLevel_Normal)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_AddFuncInsert("util::notice", "Manager", asMETHOD(as::util::notice::Manager, AddFuncInsert), "u32 AddFuncInsert(s32 type, s32 index, NoticeCallback ref func, s32 priority_level=util::notice::PriorityLevel_Normal)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_RemoveFunc("util::notice", "Manager", asMETHOD(as::util::notice::Manager, RemoveFunc), "bool RemoveFunc(s32 type, NoticeCallback ref func, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_RemoveID("util::notice", "Manager", asMETHOD(as::util::notice::Manager, RemoveID), "bool RemoveID(s32 type, u32 id)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_RemoveIndex("util::notice", "Manager", asMETHOD(as::util::notice::Manager, RemoveIndex), "bool RemoveIndex(s32 type, s32 index)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_RemoveTypeAll("util::notice", "Manager", asMETHOD(as::util::notice::Manager, RemoveTypeAll), "bool RemoveTypeAll(s32 type)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_RemoveAll("util::notice", "Manager", asMETHOD(as::util::notice::Manager, RemoveAll), "bool RemoveAll()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_SetPriorityFunc("util::notice", "Manager", asMETHOD(as::util::notice::Manager, SetPriorityFunc), "bool SetPriorityFunc(s32 type, NoticeCallback ref func, s32 priority_level, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_SetPriorityID("util::notice", "Manager", asMETHOD(as::util::notice::Manager, SetPriorityID), "bool SetPriorityID(s32 type, u32 id, s32 priority_level)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_SetPriorityIndex("util::notice", "Manager", asMETHOD(as::util::notice::Manager, SetPriorityIndex), "bool SetPriorityIndex(s32 type, s32 index, s32 priority_level)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetIndex("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetIndex, (s32, asIScriptFunction*, s32, s32), s32), "s32 GetIndex(s32 type, NoticeCallback ref func, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetIndex2("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetIndex, (s32, u32), s32), "s32 GetIndex(s32 type, as_u32 id)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetFunc("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetFunc, (s32, s32), asIScriptFunction*), "NoticeCallback ref GetFunc(s32 type, s32 index)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetFunc2("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetFunc, (s32, u32), asIScriptFunction*), "NoticeCallback ref GetFunc(s32 type, u32 id)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetID("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetID, (s32, asIScriptFunction*, s32, s32), u32), "u32 GetID(s32 type, NoticeCallback ref func, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_GetID2("util::notice", "Manager", asMETHODPR(as::util::notice::Manager, GetID, (s32, s32), u32), "u32 GetID(s32 type, s32 index)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_Size("util::notice", "Manager", asMETHOD(as::util::notice::Manager, Size), "s32 Size()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_TypeSize("util::notice", "Manager", asMETHOD(as::util::notice::Manager, TypeSize), "s32 TypeSize(s32 type)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_Notice("util::notice", "Manager", asMETHOD(as::util::notice::Manager, Notice), "bool Notice(s32 type, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_NoticeAscending("util::notice", "Manager", asMETHOD(as::util::notice::Manager, NoticeAscending), "bool NoticeAscending(s32 type, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Manager_NoticeDescending("util::notice", "Manager", asMETHOD(as::util::notice::Manager, NoticeDescending), "bool NoticeDescending(s32 type, s32 begin_index=0, s32 num_index=-1)", asCALL_THISCALL);
