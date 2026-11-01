// The script namespace `dou_10`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "nn/mem/mem_StandardAllocator.h"
#include <cstring>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace dou_10_native {
HIDDEN void nami_running_yure_func();
}  // namespace dou_10_native

using namespace dou_10_native;


namespace dou_10 {

// One entry of the entry manager (0x14 bytes): a number the script registers and three values it
// keeps for it.
struct Entry {
    s32 m_Used;
    s32 m_Data;
    f32 m_Reg[3];
};

struct EntryMgr {
    s32 m_Count;
    Entry* m_Entries;
};

// 0x710260b950. Hidden: main reaches it directly.
extern __attribute__((visibility("hidden"))) EntryMgr* g_EntryMgr;

}  // namespace dou_10

using dou_10::Entry;


static s32 get_MAX_WAVE_NUM() {
    as::Context::current()->done();
    return 30;
}

static void evt_sub_entrymgr_init(s32 nEntnum) {
    dou_10::g_EntryMgr = static_cast<dou_10::EntryMgr*>(g_ScriptAllocator.Allocate(0x30, 0x20));
    dou_10::g_EntryMgr->m_Count = nEntnum;
    dou_10::g_EntryMgr->m_Entries = static_cast<Entry*>(g_ScriptAllocator.Allocate(nEntnum * sizeof(Entry), 0x20));
    memset(dou_10::g_EntryMgr->m_Entries, 0, dou_10::g_EntryMgr->m_Count * sizeof(Entry));
    as::Context::current()->done();
}

static bool evt_sub_entrymgr_entry(s32 data) {
    s32 count = dou_10::g_EntryMgr->m_Count;
    Entry* entry = dou_10::g_EntryMgr->m_Entries;
    bool found = false;
    for (s32 i = 0; i < count; i++, entry++) {
        if (entry->m_Used == 0) {
            entry->m_Used = 1;
            entry->m_Data = data;
            found = true;
            break;
        }
    }
    as::Context::current()->done();
    return found;
}

static bool evt_sub_entrymgr_delete(s32 data) {
    s32 count = dou_10::g_EntryMgr->m_Count;
    Entry* entry = dou_10::g_EntryMgr->m_Entries;
    bool found = false;
    for (s32 i = 0; i < count; i++, entry++) {
        if (entry->m_Data == data) {
            entry->m_Used = 0;
            entry->m_Data = 0;
            found = true;
            break;
        }
    }
    as::Context::current()->done();
    return found;
}

static bool evt_sub_entrymgr_check(s32 data) {
    s32 count = dou_10::g_EntryMgr->m_Count;
    Entry* entry = dou_10::g_EntryMgr->m_Entries;
    bool found = false;
    for (s32 i = 0; i < count; i++, entry++) {
        if (entry->m_Used != 0 && entry->m_Data == data) {
            found = true;
            break;
        }
    }
    as::Context::current()->done();
    return found;
}

// The entry of `data`, or the one past the last.
static Entry* FindEntry(s32 data) {
    Entry* entry = dou_10::g_EntryMgr->m_Entries;
    for (s32 i = dou_10::g_EntryMgr->m_Count; i > 0; i--, entry++) {
        if (entry->m_Data == data) {
            break;
        }
    }
    return entry;
}

static void evt_sub_entrymgr_setreg(s32 data, f32 r0, f32 r1, f32 r2) {
    Entry* entry = FindEntry(data);
    entry->m_Reg[0] = r0;
    entry->m_Reg[1] = r1;
    entry->m_Reg[2] = r2;
    as::Context::current()->done();
}

static void evt_sub_entrymgr_getreg(s32 data, f32& r0, f32& r1, f32& r2) {
    Entry* entry = FindEntry(data);
    r0 = entry->m_Reg[0];
    r1 = entry->m_Reg[1];
    r2 = entry->m_Reg[2];
    as::Context::current()->done();
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(5.0f, -5.0f, 10.5f);

// The script API of namespace `dou_10`.
static as::RegisterGlobalFunction s_get_MAX_WAVE_NUM("dou_10", asFUNCTION(get_MAX_WAVE_NUM), "as_s32 get_MAX_WAVE_NUM()");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_init("dou_10", asFUNCTION(evt_sub_entrymgr_init), "void evt_sub_entrymgr_init(int nEntnum)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_entry("dou_10", asFUNCTION(evt_sub_entrymgr_entry), "bool evt_sub_entrymgr_entry(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_delete("dou_10", asFUNCTION(evt_sub_entrymgr_delete), "bool evt_sub_entrymgr_delete(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_check("dou_10", asFUNCTION(evt_sub_entrymgr_check), "bool evt_sub_entrymgr_check(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_setreg("dou_10", asFUNCTION(evt_sub_entrymgr_setreg), "void evt_sub_entrymgr_setreg(as_s32 data, as_f32 r0, as_f32 r1, as_f32 r2)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_getreg("dou_10", asFUNCTION(evt_sub_entrymgr_getreg), "void evt_sub_entrymgr_getreg(as_s32 data, as_f32& r0, as_f32& r1, as_f32& r2)");
static as::RegisterGlobalFunction s_nami_running_yure_func("dou_10", asFUNCTION(nami_running_yure_func), "as_f32 nami_running_yure_func()");
