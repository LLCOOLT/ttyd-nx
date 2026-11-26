#pragma once

// The field's crowd NPCs (the script namespace `nannpc`): a table of simple NPCs that the script
// names by a six-digit hexadecimal index. The table and its code live outside the natives
// (0x710045bb50 onward, not decompiled yet). Only what the natives use is mapped; the names are
// the natives'.

#include "math/vector.h"
#include "pouch/pouch.h"
#include "types.h"

namespace wld {
namespace fld {
namespace nannpc {

// The paper model of a crowd NPC (the class has no RTTI).
struct Paper {
    u32 flags;                // 0x00 (nannpc::PpFlagOn, PpFlagOff)
    u8 pad_4[0x8 - 0x4];
    f32 shadowY;              // 0x08 (nannpc::SetShadowPos)
    u8 pad_c[0x54 - 0xc];
    f32 alpha;                // 0x54: 0 to 1 (end_00's nannpc_set_alpha)
    f32 ry;                   // 0x58 (nannpc::GetPaperRy)
    u8 pad_5c[0x60 - 0x5c];
    f32 reqRy;                // 0x60 (nannpc::GetPaperReqRy)
    u8 pad_64[0x80 - 0x64];
    math::Vec3 scale;         // 0x80
    f32 basePosX;             // 0x90
    f32 basePosY;             // 0x94
    f32 rotX;                 // 0x98
    f32 rotZ;                 // 0x9c
    f32 rotCenterX;           // 0xa0
    f32 rotCenterY;           // 0xa4
    bool fixPeraDir;          // 0xa8 (nannpc::FixPeraDir)
    bool fixPeraDirChanged;   // 0xa9
};

// The number of script work values of a crowd NPC (nannpc::GetWork, SetWork).
const s32 WORK_COUNT = 6;

// One crowd NPC (0xf0 bytes).
struct NanNpc {
    char name[0x10];          // 0x00: the index as "%06x"
    Paper* paper;             // 0x10
    u16 flags;                // 0x18 (nannpc::NFlagOn, NFlagOff, NFlagCheck)
    u8 pad_1a[0x20 - 0x1a];
    math::Vec3 pos;           // 0x20
    math::Vec3 hpos;          // 0x30 (nannpc::SetHPos)
    math::Vec3 prevPos;       // 0x40: set with the position
    u8 pad_50[0x60 - 0x50];
    f32 height;               // 0x60 (nannpc::SetSize)
    f32 width;                // 0x64
    u8 pad_68[0x70 - 0x68];
    // The motion ids the crowd's update steps through (UpdateWithAnime), ended by -1, or null; the
    // number of them it uses; and the motion shown.
    const s16* animeTable;    // 0x70
    s16 animeNum;             // 0x78
    s16 anime;                // 0x7a
    f32 dir;                  // 0x7c
    void (*update)(NanNpc*);  // 0x80: the map's own behaviour of this NPC (muj_00, muj_20, gor_00)
    s32 mode;                 // 0x88: its state, set by the map's natives
    s32 subMode;              // 0x8c: a second value of the map's natives (end_00: the motion)
    u8 pad_90[0x9c - 0x90];
    f32 lag;                  // 0x9c: a random wait before the motion starts (muj_00 suifu_set_anime_lag)
    u8 pad_a0[0xa4 - 0xa0];
    f32 optionY;              // 0xa4: a height the map's natives add to the position (muj_10 suifu_option_func)
    u8 pad_a8[0xd8 - 0xa8];
    s32 work[WORK_COUNT];     // 0xd8
};

// One crowd NPC of a map's list (0x18 bytes): its character, motion and motion frame. A null
// character ends the list.
struct Entry {
    const char* chr;    // 0x00
    const char* anime;  // 0x08
    f32 frame;          // 0x10
};

// The crowd's set-up (0x710045c600; not decompiled yet): `count` NPCs from `entries`, with the
// motion pairs `animeIds` (optional) and the crowd's draw and update functions (null: the
// defaults, 0x710045ca00 and 0x710045cb60). It clears g_Work and installs the default main hook.
void Setup(const Entry* entries, const u16* animeIds, void (*draw)(), void (*update)(), s32 count);
// The set-up of the crowd of yuu_03 (0x710045d620; not decompiled yet): the NPCs of
// the list, then the two hooks of the race. The last argument is null.
void SetupWithCount(s32 count, const Entry* entries, void (*first)(), void (*second)(), const u16* animeIds);
// Releases what SetupWithCount set up (0x710045e6c0; not decompiled yet): rsh_05's MoamoaExit and
// hei_10's evt_chorobon_wait call it when the crowd is done. It clears the work in use
// (GetMassWork) and frees what the set-up allocated.
void ReleaseWithCount();
// The main hook the maps install after the set-up (0x710045c470; not decompiled yet): each NPC's
// update, then its motion stepped through its motion table.
void UpdateWithAnime();
// A sub hook the maps install (Work::subFunc; 0x710045bb50, not decompiled yet): it pushes each
// crowd NPC with NanNpc::flags 4 out of the others' width.
void Separate();

// How a crowd NPC is named to AddNpc: by index (formatted "%06x") or by name.
const s32 ID_INDEX = -10000000;
const s32 ID_NAME = -260000000;
struct Id {
    s32 kind;  // ID_INDEX, ID_NAME
    union {
        s64 index;
        const char* name;
    };
};
// Fills the first free slot of the table with the NPC `id` (0x710045cbb0; not decompiled yet).
// FAKE: noescape, which link-time optimisation infers in main from the function's body (the
// callers' last calls are tail calls).
void AddNpc(__attribute__((noescape)) const Id& id);
// Gives `npc` one motion of `table` (ids ended by -1): the one at `rate` (0 to 1) through the
// table, the last one for 1, or a random one for a rate outside (0x710045ce60, src/wld/fld/nannpc.cpp;
// not matching yet).
void SetAnimeTable(NanNpc* npc, const s16* table, f32 rate);
// The same for the NPC `id` (0x710045cfb0; not decompiled yet).
void SetAnimeTable(const Id& id, const s16* table, f32 rate);
// Sets (`clear` 0) or clears the NanNpc::flags `flag` of the NPC `id` (0x710045d250; not
// decompiled yet).
void SetNFlag(const Id& id, s32 clear, u32 flag);
// Sets NanNpc::height and width of the NPC `id` (0x710045cd20; not decompiled yet).
void SetSize(const Id& id, f32 height, f32 width);

// The draw order of a crowd NPC (Work::sortTable): its index and depth.
struct SortEntry {
    s32 index;  // 0x0
    f32 depth;  // 0x4: the NPC's position z
};

// The crowd's work (0x710255aaf0, 0x38 bytes). The crowd's set-up (0x710045c600) clears it,
// allocates the three tables and installs the hooks; the crowd's update (0x710045cb60) calls
// the three hooks in order.
struct Work {
    NanNpc* table;          // 0x00
    SortEntry* sortTable;   // 0x08: one per NPC
    u16* animeIds;          // 0x10: ten values, copied in pairs up to an 0xffff
    s32 tableSize;          // 0x18 (nannpc::GetMaxNum)
    s32 flags;              // 0x1c (nannpc::WorkFlagOn, WorkFlagOff; NANNPCWORK_FLAG_*)
    void (*preFunc)();      // 0x20
    void (*mainFunc)();     // 0x28: by default runs each NPC's update; the maps' set-ups replace it
    void (*subFunc)();      // 0x30: set by the maps' subfunc natives
};

extern __attribute__((visibility("hidden"))) Work g_Work;
// The name buffer the natives format an index into ("%06x", 0x710255ab28). Not part of the
// work: the set-up clears only 0x38 bytes, and the natives address it on its own.
extern __attribute__((visibility("hidden"))) char g_NameBuffer[0x10];

// One NPC of the large crowd of SetupWithCount (0xc0 bytes).
struct MassNpc {
    u32 flags;  // 0x00: cleared by jin_00's DispOff
    u8 pad_4[0x58 - 0x4];
    f32 ry;     // 0x58: cleared with reqRy by rsh_05's and rsh_06's MoamoaRYReset
    u8 pad_5c[0x60 - 0x5c];
    f32 reqRy;  // 0x60
    u8 pad_64[0x70 - 0x64];
    math::Vec3 pos;  // 0x70 (bom_01's bom1000_msg)
    u8 pad_80[0xb0 - 0x80];
    f32 angle;  // 0xb0: -45 once a moamoa has appeared (rsh_00's evt_moamoa_set_one)
    u8 pad_b4[0xc0 - 0xb4];
};

// The work of the large crowd of SetupWithCount (0x90 bytes; 0x710255ab40). There are two, one
// for the field and one used while pouch::PouchData::gameoverNoCheck is set; the crowd's release
// (0x710045e6c0) clears the one in use. Only what the natives use is mapped.
struct MassWork {
    s32 num;         // 0x00: the number of NPCs
    u8 pad_4[0x8 - 0x4];
    MassNpc* table;  // 0x08
    u8 pad_10[0x80 - 0x10];
    bool disp;       // 0x80: eki_00's SetMoamoaDisp
    u8 pad_81[0x90 - 0x81];
};

extern __attribute__((visibility("hidden"))) MassWork g_MassWork[2];

// The large crowd's work in use.
inline MassWork& GetMassWork() {
    return pouch::g_PouchData->gameoverNoCheck ? g_MassWork[1] : g_MassWork[0];
}

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
