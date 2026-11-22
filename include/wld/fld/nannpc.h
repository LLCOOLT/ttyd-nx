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
    u8 pad_80[0xd8 - 0x80];
    s32 work[WORK_COUNT];     // 0xd8
};

// The table (0x710255aaf0) and its size (0x710255ab08).
extern __attribute__((visibility("hidden"))) NanNpc* g_Table;
extern __attribute__((visibility("hidden"))) s32 g_TableSize;
// The flags of the crowd (nannpc::WorkFlagOn, WorkFlagOff, 0x710255ab0c).
extern __attribute__((visibility("hidden"))) s32 g_WorkFlags;
// The name buffer the natives format an index into (0x710255ab28).
extern __attribute__((visibility("hidden"))) char g_NameBuffer[0x10];

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
