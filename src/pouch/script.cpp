// pouch::GswEvent (script type sw::GswEvent): the story's progress, and the table of the story's events.

// FAKE: the switch makes the name searches of snd/fnd/string_find.h pass their hash by address, as the original's do
// here.
#define SND_FND_STRING_FIND_HASH_ESCAPES

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "snd/fnd/string_find.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace pouch {

namespace {

const s32 GSW_EVENT_COUNT = 406;

}  // namespace

/** The numbers of the story events by name; filled with the names. */
// Kept (possibly original): hidden visibility, here and below: other files reach it directly.
__attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable(GSW_EVENT_COUNT);

// The name of every story event, by number. Filled from the field data at start.
static std::string s_GswEventNames[GSW_EVENT_COUNT];

// The number of each name of s_GswEventNames, which s_GswEventTable points at.
static s32 s_GswEventNumbers[GSW_EVENT_COUNT];

namespace {

/** The number of the story event called `name`, which must exist. */
inline s32 GetEventNo(const char* name) {
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    return *(*snd::fnd::StringFind<s32>::Search(s_GswEventTable.m_Sorted, s_GswEventTable.m_Count, hash, name, 0))
                ->m_Data;
}

/** The number of the current story event. */
inline s32 GetCurrentEventNo() {
    as::string v(g_PouchData->gswEvent);
    return GetEventNo(v.c_str());
}

}  // namespace

/** The warning print, compiled out in the release build. */
// FAKE: an invented function: the message is passed by value, so that it is built although nothing prints it.
static void PrintWarning(std::string) {}

/**
 * Moves the story progress to the event called `name`. The progress never goes back: an earlier
 * event only builds a warning (whose print is compiled out).
 */
static void SetGswEvent(const char* name) {
    const char* current = g_PouchData->gswEvent;
    s32 currentNo;
    {
        u32 hash = snd::fnd::CalcCrc32(current, 0);
        currentNo = *(*snd::fnd::StringFind<s32>::Search(s_GswEventTable.m_Sorted, s_GswEventTable.m_Count, hash,
                                                         current, 0))
                         ->m_Data;
    }
    s32 no;
    {
        u32 hash = snd::fnd::CalcCrc32(name, 0);
        no = *(*snd::fnd::StringFind<s32>::Search(s_GswEventTable.m_Sorted, s_GswEventTable.m_Count, hash, name, 0))
                  ->m_Data;
    }
    if (currentNo > no) {
        char message[0x80];
        sprintf(message, "#警告...進行フラグは戻せません！(%s->%s)", g_PouchData->gswEvent, name);
        PrintWarning(message);
        return;
    }
    strcpy(g_PouchData->gswEvent, name);
}

/** The number of the story event called `name` (which must exist) plus `offset`. */
s32 GetGswEventNo(const char* name, s32 offset) {
    return GetEventNo(name) + offset;
}

/** The name of the current story event. */
as::string GswEvent::get_v() {
    return as::string(g_PouchData->gswEvent);
}

/** The number of the current story event. */
s32 GswEvent::get_no() const {
    return GetCurrentEventNo();
}

/** Where the current event stands against the event called `v`: -1 before it, 0 at it, 1 after it. */
s32 GswEvent::CompareNo(const char* v) const {
    s32 current = GetCurrentEventNo();
    s32 no = GetEventNo(v);
    if (current == no) {
        return 0;
    }
    return current >= no ? 1 : -1;
}

/** Moves the story on to the event `v`, as SetGswEvent. */
void GswEvent::set_v(const as::string& v) {
    SetGswEvent(v.c_str());
}

/** Moves the story on to the event with the number `no`. */
void GswEvent::set_no(s32 no) {
    SetGswEvent(s_GswEventNames[std::max(no, 0)].c_str());
}

/** Sets the story event, even back to an earlier one. */
void GswEvent::set_v_direct(const as::string& v) {
    const char* name = v.c_str();
    strcpy(g_PouchData->gswEvent, name);
}

/** Sets the story event by its number, even back to an earlier one. */
void GswEvent::set_no_direct(s32 no) {
    const char* name = s_GswEventNames[std::max(no, 0)].c_str();
    strcpy(g_PouchData->gswEvent, name);
}

/** The debugger's text; empty in this build. */
as::string GswEvent::GetDbgCode() const {
    return as::string("");
}

/** Whether the story is at the event `v` or past it. */
bool GswEvent::CompareLE(const as::string& v) const {
    s32 order = CompareNo(v.c_str());
    return order == 0 || order == 1;
}

/** Whether the current event lies between `s` and `e`, both included. */
bool GswEvent::CompareBW(const as::string& s, const as::string& e) const {
    s32 fromStart = CompareNo(as::string(s.c_str()).c_str());
    s32 fromEnd = CompareNo(as::string(e.c_str()).c_str());
    bool beforeEnd = (fromEnd == -1 || fromEnd == 0);
    bool afterStart = (fromStart == 0 || fromStart == 1);
    return afterStart && beforeEnd;
}

/** Whether the story is at the event `v` or before it. */
bool GswEvent::CompareSE(const as::string& v) const {
    s32 order = CompareNo(v.c_str());
    return order == -1 || order == 0;
}

/** Whether the story is at the event `v`. */
bool GswEvent::CompareE(const as::string& v) const {
    return CompareNo(v.c_str()) == 0;
}

/** Whether the story is not at the event `v`. */
bool GswEvent::CompareNE(const as::string& v) const {
    return CompareNo(v.c_str()) != 0;
}

/** Whether the story is past the event `v`. */
bool GswEvent::CompareL(const as::string& v) const {
    return CompareNo(v.c_str()) == 1;
}

/** Whether the story is before the event `v`. */
bool GswEvent::CompareS(const as::string& v) const {
    return CompareNo(v.c_str()) == -1;
}

/** Whether the current event lies between `s` and `e`, both included. */
bool GswEvent::CompareBW(const as::string& s, s32 e) const {
    s32 fromStart = CompareNo(as::string(s.c_str()).c_str());
    bool afterStart = (fromStart == 0 || fromStart == 1);
    bool beforeEnd = get_no() <= e;
    return afterStart && beforeEnd;
}

/** Whether the current event lies between `s` and `e`, both included. */
bool GswEvent::CompareBW(s32 s, const as::string& e) const {
    s32 cur = get_no();
    s32 fromEnd = CompareNo(as::string(e.c_str()).c_str());
    bool beforeEnd = (fromEnd == -1 || fromEnd == 0);
    bool afterStart = cur >= s;
    return afterStart && beforeEnd;
}

/** Whether the story is at the event `v` or before it. */
bool GswEvent::CompareSE(s32 v) const {
    return get_no() <= v;
}

/** Whether the story is at the event `v` or past it. */
bool GswEvent::CompareLE(s32 v) const {
    return get_no() >= v;
}

/** Whether the current event lies between `s` and `e`, both included. */
bool GswEvent::CompareBW(s32 s, s32 e) const {
    bool afterStart = get_no() >= s;
    bool beforeEnd = get_no() <= e;
    return afterStart && beforeEnd;
}

/** Whether the story is at the event `v`. */
bool GswEvent::CompareE(s32 v) const {
    return get_no() == v;
}

/** Whether the story is not at the event `v`. */
bool GswEvent::CompareNE(s32 v) const {
    return get_no() != v;
}

/** Whether the story is past the event `v`. */
bool GswEvent::CompareL(s32 v) const {
    return get_no() > v;
}

/** Whether the story is before the event `v`. */
bool GswEvent::CompareS(s32 v) const {
    return get_no() < v;
}

}  // namespace pouch

/**
 * Builds the story event tables from the event list of EventFlg.elf ("wld::fld::data::s_data",
 * "wld::fld::data::kNum" names): the entries that follow one another under one name share its
 * number, and the index finds each name's number.
 */
void SetupDataCounts() {
    using pouch::s_GswEventTable;
    for (s32 i = 0; i < s_GswEventTable.m_Capacity; i++) {
        snd::fnd::StringFind<s32>::SearchData& entry = s_GswEventTable.m_SearchData[i];
        entry.m_Hash = 0;
        entry.m_Name = nullptr;
        entry.m_Data = nullptr;
        entry.m_Info = nullptr;
        s_GswEventTable.m_Sorted[i] = nullptr;
    }
    s_GswEventTable.m_Count = 0;
    std::string last = "";
    const s32* count = static_cast<const s32*>(
        g_Wld->m_EventFlagData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::kNum"));
    if (count != nullptr && *count > 0) {
        s32 no = 0;
        s32 n = *count;
        for (s32 i = 0; i < n; i++) {
            const char* const* names = static_cast<const char* const*>(
                g_Wld->m_EventFlagData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_data"));
            const char* const* name = names != nullptr ? &names[i] : nullptr;
            if (last.empty() && last == "") {
                last = *name;
                pouch::s_GswEventNumbers[no] = no;
                pouch::s_GswEventNames[no] = *name;
            } else if (last != *name) {
                last = *name;
                no++;
                pouch::s_GswEventNumbers[no] = no;
                pouch::s_GswEventNames[no] = *name;
            }
            s_GswEventTable.Push(*name, &pouch::s_GswEventNumbers[no], nullptr);
        }
    }
    if (s_GswEventTable.m_Sorted != nullptr) {
        s_GswEventTable.Sort();
    }
}
