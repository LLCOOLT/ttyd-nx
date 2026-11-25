// The pouch script natives and pouch::GswEvent (script type sw::GswEvent).

#include <string.h>

#include <algorithm>
#include <string>

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "snd/fnd/string_find.h"

namespace pouch {

namespace {

const s32 GSW_EVENT_COUNT = 406;

}  // namespace

// The name of every story event, by number (0x71025a2cf0). Filled from the field data at start.
static std::string s_GswEventNames[GSW_EVENT_COUNT];

// The numbers of the story events by name (0x71025a2cd0); filled with the names. Not defined
// yet: this unit's start-up code builds it.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable;

namespace {

// The number of the story event called `name`, which must exist.
inline s32 GetEventNo(const char* name) {
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    return *(*snd::fnd::StringFind<s32>::Search(s_GswEventTable.m_Sorted, s_GswEventTable.m_Count, hash, name, 0))
                ->m_Data;
}

// The number of the current story event.
inline s32 GetCurrentEventNo() {
    as::string v(g_PouchData->gswEvent);
    return GetEventNo(v.c_str());
}

}  // namespace

as::string GswEvent::get_v() { return as::string(g_PouchData->gswEvent); }

s32 GswEvent::get_no() const { return GetCurrentEventNo(); }

s32 GswEvent::CompareNo(const char* v) const {
    s32 current = GetCurrentEventNo();
    s32 no = GetEventNo(v);
    if (current == no) {
        return 0;
    }
    return current >= no ? 1 : -1;
}

void GswEvent::set_v_direct(const as::string& v) {
    const char* name = v.c_str();
    strcpy(g_PouchData->gswEvent, name);
}

void GswEvent::set_no_direct(s32 no) {
    const char* name = s_GswEventNames[std::max(no, 0)].c_str();
    strcpy(g_PouchData->gswEvent, name);
}

as::string GswEvent::GetDbgCode() const { return as::string(""); }

bool GswEvent::CompareLE(const as::string& v) const {
    s32 order = CompareNo(v.c_str());
    return order == 0 || order == 1;
}

bool GswEvent::CompareSE(s32 v) const { return get_no() <= v; }

bool GswEvent::CompareLE(s32 v) const { return get_no() >= v; }

bool GswEvent::CompareBW(s32 s, s32 e) const {
    bool afterStart = get_no() >= s;
    bool beforeEnd = get_no() <= e;
    return afterStart && beforeEnd;
}

bool GswEvent::CompareE(s32 v) const { return get_no() == v; }

bool GswEvent::CompareNE(s32 v) const { return get_no() != v; }

bool GswEvent::CompareL(s32 v) const { return get_no() > v; }

bool GswEvent::CompareS(s32 v) const { return get_no() < v; }

}  // namespace pouch
