// The script namespace `dou_10`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include <cstring>

namespace dou_10 {

/**
 * One entry of the entry manager (0x14 bytes): a number the script registers and three values it keeps for
 * it.
 */
struct Entry {
    s32 m_Used;
    s32 m_Data;
    f32 m_Reg[3];
};

struct EntryMgr {
    s32 m_Count;
    Entry* m_Entries;
};

// Kept (possibly original): hidden visibility: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) EntryMgr* g_EntryMgr;

}  // namespace dou_10

using dou_10::Entry;

/** The most waves that can run at once. */
static s32 get_MAX_WAVE_NUM() {
    as::Context::current()->done();
    return 30;
}

/** Makes an empty list with room for `nEntnum` numbers, each with three values. */
static void evt_sub_entrymgr_init(s32 nEntnum) {
    dou_10::g_EntryMgr = static_cast<dou_10::EntryMgr*>(g_ScriptAllocator.Allocate(0x30, 0x20));
    dou_10::g_EntryMgr->m_Count = nEntnum;
    dou_10::g_EntryMgr->m_Entries = static_cast<Entry*>(g_ScriptAllocator.Allocate(nEntnum * sizeof(Entry), 0x20));
    memset(dou_10::g_EntryMgr->m_Entries, 0, dou_10::g_EntryMgr->m_Count * sizeof(Entry));
    as::Context::current()->done();
}

/** Puts the number `data` on the list. Returns false when the list is full. */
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

/** Takes the number `data` off the list. Returns whether it was there. */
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

/** Whether the number `data` is on the list. */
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

/** The entry of `data`, or the one past the last. */
// BUG: the callers do not check for that one, so a missing `data` uses memory past the entries.
static Entry* FindEntry(s32 data) {
    Entry* entry = dou_10::g_EntryMgr->m_Entries;
    for (s32 i = 0; i < dou_10::g_EntryMgr->m_Count; i++, entry++) {
        if (entry->m_Data == data) {
            break;
        }
    }
    return entry;
}

/** Sets the three values kept with the number `data`. */
static void evt_sub_entrymgr_setreg(s32 data, f32 r0, f32 r1, f32 r2) {
    Entry* entry = FindEntry(data);
    entry->m_Reg[0] = r0;
    entry->m_Reg[1] = r1;
    entry->m_Reg[2] = r2;
    as::Context::current()->done();
}

/** The three values kept with the number `data`. */
static void evt_sub_entrymgr_getreg(s32 data, f32& r0, f32& r1, f32& r2) {
    Entry* entry = FindEntry(data);
    r0 = entry->m_Reg[0];
    r1 = entry->m_Reg[1];
    r2 = entry->m_Reg[2];
    as::Context::current()->done();
}

/** The sway of the running on the waves: a sine of the frame count, two degrees a frame, from -10 to 0. */
static f32 nami_running_yure_func() {
    f32 deg = static_cast<f32>(static_cast<u32>(pouch::g_PouchData->vCount)) * 2.0f;
    f32 yure = nn::util::SinEst(deg * 6.2831855f / 360.0f) * 5.0f;
    as::Context::current()->done();
    return yure - 5.0f;
}

// Nothing reads this position. Guess: the map's base point.
// FAKE: `used` keeps its store in the static initialiser.
__attribute__((used)) static math::Vec3 s_BasePos(5.0f, -5.0f, 10.5f);

/** The script API of namespace `dou_10`. */
static as::RegisterGlobalFunction s_get_MAX_WAVE_NUM("dou_10", asFUNCTION(get_MAX_WAVE_NUM), "as_s32 get_MAX_WAVE_NUM()");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_init("dou_10", asFUNCTION(evt_sub_entrymgr_init), "void evt_sub_entrymgr_init(int nEntnum)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_entry("dou_10", asFUNCTION(evt_sub_entrymgr_entry), "bool evt_sub_entrymgr_entry(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_delete("dou_10", asFUNCTION(evt_sub_entrymgr_delete), "bool evt_sub_entrymgr_delete(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_check("dou_10", asFUNCTION(evt_sub_entrymgr_check), "bool evt_sub_entrymgr_check(int data)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_setreg("dou_10", asFUNCTION(evt_sub_entrymgr_setreg), "void evt_sub_entrymgr_setreg(as_s32 data, as_f32 r0, as_f32 r1, as_f32 r2)");
static as::RegisterGlobalFunction s_evt_sub_entrymgr_getreg("dou_10", asFUNCTION(evt_sub_entrymgr_getreg), "void evt_sub_entrymgr_getreg(as_s32 data, as_f32& r0, as_f32& r1, as_f32& r2)");
static as::RegisterGlobalFunction s_nami_running_yure_func("dou_10", asFUNCTION(nami_running_yure_func), "as_f32 nami_running_yure_func()");
