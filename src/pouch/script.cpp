// The pouch script natives and pouch::GswEvent (script type sw::GswEvent).

#include <string.h>

#include <algorithm>
#include <string>

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"

namespace pouch {

namespace {

const s32 GSW_EVENT_COUNT = 406;

}  // namespace

// The name of every story event, by number (0x71025a2cf0). Filled from the field data at start.
static std::string s_GswEventNames[GSW_EVENT_COUNT];

as::string GswEvent::get_v() { return as::string(g_PouchData->gswEvent); }

void GswEvent::set_v_direct(const as::string& v) {
    const char* name = v.c_str();
    strcpy(g_PouchData->gswEvent, name);
}

void GswEvent::set_no_direct(s32 no) {
    const char* name = s_GswEventNames[std::max(no, 0)].c_str();
    strcpy(g_PouchData->gswEvent, name);
}

as::string GswEvent::GetDbgCode() const { return as::string(""); }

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
