#pragma once

// The field's crowd NPCs (the script namespace `nannpc`): a table of simple NPCs that the script
// names by a six-digit hexadecimal index. The table and its code live outside the natives
// (0x710045bb50 onward, not decompiled yet). Only what the natives use is mapped; the names are
// the natives'.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace fld {
namespace nannpc {

// The paper model of a crowd NPC (the class has no RTTI).
struct Paper {
    u32 flags;                // 0x00 (nannpc::PpFlagOn, PpFlagOff)
    u8 pad_4[0x8 - 0x4];
    f32 shadowY;              // 0x08 (nannpc::SetShadowPos)
    u8 pad_c[0x58 - 0xc];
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
    u8 pad_68[0x7c - 0x68];
    f32 dir;                  // 0x7c
    void (*update)(NanNpc*);  // 0x80: the map's own behaviour of this NPC (muj_00, muj_20, gor_00)
    s32 mode;                 // 0x88: its state, set by the map's natives
    u8 pad_8c[0xd8 - 0x8c];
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
// The main hook the maps install after the set-up (0x710045c470; not decompiled yet): each NPC's
// update, then its motion stepped through its motion table.
void UpdateWithAnime();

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

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
