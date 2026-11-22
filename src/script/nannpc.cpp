// The script namespace `nannpc`: crowds of simple NPCs, set up and moved one by one or as arrays.

#include <cstdio>
#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/nannpc.h"

using wld::fld::nannpc::NanNpc;
using wld::fld::nannpc::Paper;

#define HIDDEN __attribute__((visibility("hidden")))

// Script constants (registered by address).
static const s32 NANNPC_WORK0 = 0;
static const s32 NANNPC_WORK1 = 1;
static const s32 NANNPC_WORK2 = 2;
static const s32 NANNPC_WORK3 = 3;
static const s32 NANNPC_FLAG_HitCheck = 1;
static const s32 NANNPC_FLAG_NoDisp = 2;
static const s32 NANNPC_FLAG_Option = 4;
static const s32 NANNPC_FLAG_NoWallCheck = 8;
static const s32 EXTPOSE_FLAG_DispOn = 1;
static const s32 EXTPOSE_FLAG_Pera = 2;
static const s32 EXTPOSE_FLAG_ShadowOff = 4;
static const s32 EXTPOSE_FLAG_DirectMtx = 8;
static const s32 EXTPOSE_FLAG_ShadowFix = 16;
static const s32 NANNPCWORK_FLAG_Alpha = 1;

// The script's default index (the first crowd NPC).
static const s32 INDEX_DEFAULT = -250000000;

// The crowd NPC of a script index; the index must exist (the setters' lookup).
static NanNpc* Find(s32 index) {
    if (index == INDEX_DEFAULT) {
        index = 0;
    }
    NanNpc* table;
    s32 i = 0;
    do {
        table = wld::fld::nannpc::g_Work.table;
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", index);
    } while (std::strcmp(table[i++].name, wld::fld::nannpc::g_NameBuffer) != 0);
    return &table[i - 1];
}

// The crowd NPC of a script index, or null (the getters' lookup).
static NanNpc* Search(s32 index) {
    if (index == INDEX_DEFAULT) {
        index = 0;
    }
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", index);
        if (std::strcmp(npc->name, wld::fld::nannpc::g_NameBuffer) == 0) {
            return npc;
        }
    }
    return nullptr;
}

static s32 GetMaxNum() {
    as::Context::current()->done();
    return wld::fld::nannpc::g_Work.tableSize;
}

static void SetPos(s32 index, const math::Vec3& pos) {
    NanNpc* npc = Find(index);
    npc->pos = pos;
    npc->prevPos = npc->pos;
    as::Context::current()->done();
}

static math::Vec3 GetPos(s32 index) {
    math::Vec3 pos = Search(index)->pos;
    as::Context::current()->done();
    return pos;
}

static void SetScale(s32 index, const math::Vec3& scale) {
    NanNpc* npc = Find(index);
    npc->paper->scale.set_x(scale.get_x());
    npc->paper->scale.set_y(scale.get_y());
    npc->paper->scale.set_z(scale.get_z());
    as::Context::current()->done();
}

static void SetScaleX(s32 index, const f32 sx) {
    Find(index)->paper->scale.set_x(sx);
    as::Context::current()->done();
}

static void SetScaleY(s32 index, const f32 sy) {
    Find(index)->paper->scale.set_y(sy);
    as::Context::current()->done();
}

static void SetScaleZ(s32 index, const f32 sz) {
    Find(index)->paper->scale.set_z(sz);
    as::Context::current()->done();
}

static void ArraySetScale(s32 start_index, s32 num, const math::Vec3& scale) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            NanNpc* npc = Find(start_index + i);
            npc->paper->scale.set_x(scale.get_x());
            npc->paper->scale.set_y(scale.get_y());
            npc->paper->scale.set_z(scale.get_z());
        }
    }
    as::Context::current()->done();
}

static void ArraySetScaleX(s32 start_index, s32 num, const f32 sx) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_x(sx);
        }
    }
    as::Context::current()->done();
}

static void ArraySetScaleY(s32 start_index, s32 num, const f32 sy) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_y(sy);
        }
    }
    as::Context::current()->done();
}

static void ArraySetScaleZ(s32 start_index, s32 num, const f32 sz) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_z(sz);
        }
    }
    as::Context::current()->done();
}

static void SetRotX(s32 index, const f32 rx) {
    Find(index)->paper->rotX = rx;
    as::Context::current()->done();
}

static void ArraySetRotX(s32 start_index, s32 num, const f32 rx) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotX = rx;
        }
    }
    as::Context::current()->done();
}

static void SetRotZ(s32 index, const f32 rz) {
    Find(index)->paper->rotZ = rz;
    as::Context::current()->done();
}

static void ArraySetRotZ(s32 start_index, s32 num, const f32 rz) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotZ = rz;
        }
    }
    as::Context::current()->done();
}

static f32 GetRotX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotX;
}

static f32 GetRotZ(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotZ;
}

static void SetRotCenterX(s32 index, const f32 x) {
    Find(index)->paper->rotCenterX = x;
    as::Context::current()->done();
}

static void ArraySetRotCenterX(s32 start_index, s32 num, const f32 x) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotCenterX = x;
        }
    }
    as::Context::current()->done();
}

static void SetRotCenterY(s32 index, const f32 y) {
    Find(index)->paper->rotCenterY = y;
    as::Context::current()->done();
}

static void ArraySetRotCenterY(s32 start_index, s32 num, const f32 y) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotCenterY = y;
        }
    }
    as::Context::current()->done();
}

static f32 GetRotCenterX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotCenterX;
}

static f32 GetRotCenterY(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotCenterY;
}

static void SetBasePosX(s32 index, const f32 x) {
    Find(index)->paper->basePosX = x;
    as::Context::current()->done();
}

static void ArraySetBasePosX(s32 start_index, s32 num, const f32 x) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->basePosX = x;
        }
    }
    as::Context::current()->done();
}

static void SetBasePosY(s32 index, const f32 y) {
    Find(index)->paper->basePosY = y;
    as::Context::current()->done();
}

static void ArraySetBasePosY(s32 start_index, s32 num, const f32 y) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->basePosY = y;
        }
    }
    as::Context::current()->done();
}

static f32 GetBasePosX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->basePosX;
}

static f32 GetBasePosY(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->basePosY;
}

static void SetHPos(s32 index, const math::Vec3& pos) {
    Find(index)->hpos = pos;
    as::Context::current()->done();
}

static void SetSize(s32 index, const f32 w, const f32 h) {
    NanNpc* npc = Find(index);
    npc->width = w;
    npc->height = h;
    as::Context::current()->done();
}

static s32 GetWork(s32 index, s32 no) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->work[no];
}

static void SetWork(s32 index, s32 no, s32 value) {
    Find(index)->work[no] = value;
    as::Context::current()->done();
}

static f32 GetDir(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->dir;
}

static void SetDir(s32 index, f32 deg) {
    Find(index)->dir = deg;
    as::Context::current()->done();
}

static f32 GetPaperRy(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->ry;
}

static f32 GetPaperReqRy(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->reqRy;
}

static void SetPaperReqRy(s32 index, f32 deg) {
    NanNpc* npc = Find(index);
    npc->paper->reqRy = deg;
    npc->paper->ry = deg;
    as::Context::current()->done();
}

static void NFlagOn(s32 index, s32 flag) {
    Find(index)->flags |= flag;
    as::Context::current()->done();
}

static void ArrayNFlagOn(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->flags |= flag;
        }
    }
    as::Context::current()->done();
}

static void NFlagOff(s32 index, s32 flag) {
    Find(index)->flags &= ~flag;
    as::Context::current()->done();
}

static void ArrayNFlagOff(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->flags &= ~flag;
        }
    }
    as::Context::current()->done();
}

static void PpFlagOn(s32 index, s32 flag) {
    Find(index)->paper->flags |= flag;
    as::Context::current()->done();
}

static void ArrayPpFlagOn(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->flags |= flag;
        }
    }
    as::Context::current()->done();
}

static void PpFlagOff(s32 index, s32 flag) {
    Find(index)->paper->flags &= ~flag;
    as::Context::current()->done();
}

static void ArrayPpFlagOff(s32 start_index, s32 num, s32 flag) {
    const s32 mask = ~flag;
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->flags &= mask;
        }
    }
    as::Context::current()->done();
}

static bool NFlagCheck(s32 index, s32 flag_mask) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return (flag_mask & ~npc->flags) == 0;
}

static void WorkFlagOn(s32 flag) {
    wld::fld::nannpc::g_Work.flags |= flag;
    as::Context::current()->done();
}

static void WorkFlagOff(s32 flag) {
    wld::fld::nannpc::g_Work.flags &= ~flag;
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void MovePosition2(bool&, s32, math::Vec3&, f32);
HIDDEN void JumpPosition(bool&, s32, math::Vec3&, f32, f32);
static void SetShadowPos(s32 index, f32 shadowY) {
    NanNpc* npc = Find(index);
    npc->paper->flags |= 0x10;
    npc->paper->shadowY = shadowY;
    as::Context::current()->done();
}

static void FixPeraDir(s32 index, bool is_fix) {
    Paper* paper = Find(index)->paper;
    if (paper->fixPeraDir != is_fix) {
        paper->fixPeraDir = is_fix;
        paper->fixPeraDirChanged = true;
    }
    as::Context::current()->done();
}

static void ArrayFixPeraDir(s32 start_index, s32 num, bool is_fix) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Paper* paper = Find(start_index + i)->paper;
            if (paper->fixPeraDir != is_fix) {
                paper->fixPeraDir = is_fix;
                paper->fixPeraDirChanged = true;
            }
        }
    }
    as::Context::current()->done();
}

HIDDEN void Look(s32, s32, bool);
HIDDEN void ArrayLook(s32, s32, s32);
HIDDEN void ArrayLookWait(s32, s32, f32, s32);
HIDDEN void ext_disp_on();
HIDDEN void ext_disp_off();

static as::RegisterGlobalProperty s_NANNPC_WORK0("nannpc", "const as_s32 NANNPC_WORK0", &NANNPC_WORK0);
static as::RegisterGlobalProperty s_NANNPC_WORK1("nannpc", "const as_s32 NANNPC_WORK1", &NANNPC_WORK1);
static as::RegisterGlobalProperty s_NANNPC_WORK2("nannpc", "const as_s32 NANNPC_WORK2", &NANNPC_WORK2);
static as::RegisterGlobalProperty s_NANNPC_WORK3("nannpc", "const as_s32 NANNPC_WORK3", &NANNPC_WORK3);
static as::RegisterGlobalProperty s_NANNPC_FLAG_HitCheck("nannpc", "const as_s32 NANNPC_FLAG_HitCheck", &NANNPC_FLAG_HitCheck);
static as::RegisterGlobalProperty s_NANNPC_FLAG_NoDisp("nannpc", "const as_s32 NANNPC_FLAG_NoDisp", &NANNPC_FLAG_NoDisp);
static as::RegisterGlobalProperty s_NANNPC_FLAG_Option("nannpc", "const as_s32 NANNPC_FLAG_Option", &NANNPC_FLAG_Option);
static as::RegisterGlobalProperty s_NANNPC_FLAG_NoWallCheck("nannpc", "const as_s32 NANNPC_FLAG_NoWallCheck", &NANNPC_FLAG_NoWallCheck);
static as::RegisterGlobalProperty s_EXTPOSE_FLAG_DispOn("nannpc", "const as_s32 EXTPOSE_FLAG_DispOn", &EXTPOSE_FLAG_DispOn);
static as::RegisterGlobalProperty s_EXTPOSE_FLAG_Pera("nannpc", "const as_s32 EXTPOSE_FLAG_Pera", &EXTPOSE_FLAG_Pera);
static as::RegisterGlobalProperty s_EXTPOSE_FLAG_ShadowOff("nannpc", "const as_s32 EXTPOSE_FLAG_ShadowOff", &EXTPOSE_FLAG_ShadowOff);
static as::RegisterGlobalProperty s_EXTPOSE_FLAG_DirectMtx("nannpc", "const as_s32 EXTPOSE_FLAG_DirectMtx", &EXTPOSE_FLAG_DirectMtx);
static as::RegisterGlobalProperty s_EXTPOSE_FLAG_ShadowFix("nannpc", "const as_s32 EXTPOSE_FLAG_ShadowFix", &EXTPOSE_FLAG_ShadowFix);
static as::RegisterGlobalProperty s_NANNPCWORK_FLAG_Alpha("nannpc", "const as_s32 NANNPCWORK_FLAG_Alpha", &NANNPCWORK_FLAG_Alpha);
static as::RegisterGlobalFunction s_GetMaxNum("nannpc", asFUNCTION(GetMaxNum), "as_s32 GetMaxNum()");
static as::RegisterGlobalFunction s_SetPos("nannpc", asFUNCTION(SetPos), "void SetPos(as_s32 index, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetPos("nannpc", asFUNCTION(GetPos), "math::Vec3 GetPos(as_s32 index)");
static as::RegisterGlobalFunction s_SetScale("nannpc", asFUNCTION(SetScale), "void SetScale(as_s32 index, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetScaleX("nannpc", asFUNCTION(SetScaleX), "void SetScaleX(as_s32 index, const as_f32 sx)");
static as::RegisterGlobalFunction s_SetScaleY("nannpc", asFUNCTION(SetScaleY), "void SetScaleY(as_s32 index, const as_f32 sy)");
static as::RegisterGlobalFunction s_SetScaleZ("nannpc", asFUNCTION(SetScaleZ), "void SetScaleZ(as_s32 index, const as_f32 sz)");
static as::RegisterGlobalFunction s_ArraySetScale("nannpc", asFUNCTION(ArraySetScale), "void ArraySetScale(as_s32 start_index, as_s32 num, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_ArraySetScaleX("nannpc", asFUNCTION(ArraySetScaleX), "void ArraySetScaleX(as_s32 start_index, as_s32 num, const as_f32 sx)");
static as::RegisterGlobalFunction s_ArraySetScaleY("nannpc", asFUNCTION(ArraySetScaleY), "void ArraySetScaleY(as_s32 start_index, as_s32 num, const as_f32 sy)");
static as::RegisterGlobalFunction s_ArraySetScaleZ("nannpc", asFUNCTION(ArraySetScaleZ), "void ArraySetScaleZ(as_s32 start_index, as_s32 num, const as_f32 sz)");
static as::RegisterGlobalFunction s_SetRotX("nannpc", asFUNCTION(SetRotX), "void SetRotX(as_s32 index, const as_f32 rx)");
static as::RegisterGlobalFunction s_ArraySetRotX("nannpc", asFUNCTION(ArraySetRotX), "void ArraySetRotX(as_s32 start_index, as_s32 num, const as_f32 rx)");
static as::RegisterGlobalFunction s_SetRotZ("nannpc", asFUNCTION(SetRotZ), "void SetRotZ(as_s32 index, const as_f32 rz)");
static as::RegisterGlobalFunction s_ArraySetRotZ("nannpc", asFUNCTION(ArraySetRotZ), "void ArraySetRotZ(as_s32 start_index, as_s32 num, const as_f32 rz)");
static as::RegisterGlobalFunction s_GetRotX("nannpc", asFUNCTION(GetRotX), "as_f32 GetRotX(as_s32 index)");
static as::RegisterGlobalFunction s_GetRotZ("nannpc", asFUNCTION(GetRotZ), "as_f32 GetRotZ(as_s32 index)");
static as::RegisterGlobalFunction s_SetRotCenterX("nannpc", asFUNCTION(SetRotCenterX), "void SetRotCenterX(as_s32 index, const as_f32 x)");
static as::RegisterGlobalFunction s_ArraySetRotCenterX("nannpc", asFUNCTION(ArraySetRotCenterX), "void ArraySetRotCenterX(as_s32 start_index, as_s32 num, const as_f32 x)");
static as::RegisterGlobalFunction s_SetRotCenterY("nannpc", asFUNCTION(SetRotCenterY), "void SetRotCenterY(as_s32 index, const as_f32 y)");
static as::RegisterGlobalFunction s_ArraySetRotCenterY("nannpc", asFUNCTION(ArraySetRotCenterY), "void ArraySetRotCenterY(as_s32 start_index, as_s32 num, const as_f32 y)");
static as::RegisterGlobalFunction s_GetRotCenterX("nannpc", asFUNCTION(GetRotCenterX), "as_f32 GetRotCenterX(as_s32 index)");
static as::RegisterGlobalFunction s_GetRotCenterY("nannpc", asFUNCTION(GetRotCenterY), "as_f32 GetRotCenterY(as_s32 index)");
static as::RegisterGlobalFunction s_SetBasePosX("nannpc", asFUNCTION(SetBasePosX), "void SetBasePosX(as_s32 index, const as_f32 x)");
static as::RegisterGlobalFunction s_ArraySetBasePosX("nannpc", asFUNCTION(ArraySetBasePosX), "void ArraySetBasePosX(as_s32 start_index, as_s32 num, const as_f32 x)");
static as::RegisterGlobalFunction s_SetBasePosY("nannpc", asFUNCTION(SetBasePosY), "void SetBasePosY(as_s32 index, const as_f32 y)");
static as::RegisterGlobalFunction s_ArraySetBasePosY("nannpc", asFUNCTION(ArraySetBasePosY), "void ArraySetBasePosY(as_s32 start_index, as_s32 num, const as_f32 y)");
static as::RegisterGlobalFunction s_GetBasePosX("nannpc", asFUNCTION(GetBasePosX), "as_f32 GetBasePosX(as_s32 index)");
static as::RegisterGlobalFunction s_GetBasePosY("nannpc", asFUNCTION(GetBasePosY), "as_f32 GetBasePosY(as_s32 index)");
static as::RegisterGlobalFunction s_SetHPos("nannpc", asFUNCTION(SetHPos), "void SetHPos(as_s32 index, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetSize("nannpc", asFUNCTION(SetSize), "void SetSize(as_s32 index, const as_f32 w, const as_f32 h)");
static as::RegisterGlobalFunction s_GetWork("nannpc", asFUNCTION(GetWork), "as_s32 GetWork(as_s32 index, as_s32 no)");
static as::RegisterGlobalFunction s_SetWork("nannpc", asFUNCTION(SetWork), "void SetWork(as_s32 index, as_s32 no, as_s32 value)");
static as::RegisterGlobalFunction s_GetDir("nannpc", asFUNCTION(GetDir), "as_f32 GetDir(as_s32 index)");
static as::RegisterGlobalFunction s_SetDir("nannpc", asFUNCTION(SetDir), "void SetDir(as_s32 index, as_f32 deg)");
static as::RegisterGlobalFunction s_GetPaperRy("nannpc", asFUNCTION(GetPaperRy), "as_f32 GetPaperRy(as_s32 index)");
static as::RegisterGlobalFunction s_GetPaperReqRy("nannpc", asFUNCTION(GetPaperReqRy), "as_f32 GetPaperReqRy(as_s32 index)");
static as::RegisterGlobalFunction s_SetPaperReqRy("nannpc", asFUNCTION(SetPaperReqRy), "void SetPaperReqRy(as_s32 index, as_f32 deg)");
static as::RegisterGlobalFunction s_NFlagOn("nannpc", asFUNCTION(NFlagOn), "void NFlagOn(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_ArrayNFlagOn("nannpc", asFUNCTION(ArrayNFlagOn), "void ArrayNFlagOn(as_s32 start_index, as_s32 num, as_s32 flag)");
static as::RegisterGlobalFunction s_NFlagOff("nannpc", asFUNCTION(NFlagOff), "void NFlagOff(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_ArrayNFlagOff("nannpc", asFUNCTION(ArrayNFlagOff), "void ArrayNFlagOff(as_s32 start_index, as_s32 num, as_s32 flag)");
static as::RegisterGlobalFunction s_NFlagCheck("nannpc", asFUNCTION(NFlagCheck), "bool NFlagCheck(as_s32 index, as_s32 flag_mask)");
static as::RegisterGlobalFunction s_PpFlagOn("nannpc", asFUNCTION(PpFlagOn), "void PpFlagOn(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_ArrayPpFlagOn("nannpc", asFUNCTION(ArrayPpFlagOn), "void ArrayPpFlagOn(as_s32 start_index, as_s32 num, as_s32 flag)");
static as::RegisterGlobalFunction s_PpFlagOff("nannpc", asFUNCTION(PpFlagOff), "void PpFlagOff(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_ArrayPpFlagOff("nannpc", asFUNCTION(ArrayPpFlagOff), "void ArrayPpFlagOff(as_s32 start_index, as_s32 num, as_s32 flag)");
static as::RegisterGlobalFunction s_WorkFlagOn("nannpc", asFUNCTION(WorkFlagOn), "void WorkFlagOn(as_s32 flag)");
static as::RegisterGlobalFunction s_WorkFlagOff("nannpc", asFUNCTION(WorkFlagOff), "void WorkFlagOff(as_s32 flag)");
static as::RegisterGlobalFunction s_MovePosition2("nannpc", asFUNCTION(MovePosition2), "void MovePosition2(bool& trg, as_s32 index, math::Vec3& pos, as_f32 secspeed)");
static as::RegisterGlobalFunction s_JumpPosition("nannpc", asFUNCTION(JumpPosition), "void JumpPosition(bool& trg, as_s32 index, math::Vec3& pos, as_f32 msec, as_f32 height)");
static as::RegisterGlobalFunction s_SetShadowPos("nannpc", asFUNCTION(SetShadowPos), "void SetShadowPos(as_s32 index, as_f32 shadowY)");
static as::RegisterGlobalFunction s_FixPeraDir("nannpc", asFUNCTION(FixPeraDir), "void FixPeraDir(as_s32 index, bool is_fix)");
static as::RegisterGlobalFunction s_ArrayFixPeraDir("nannpc", asFUNCTION(ArrayFixPeraDir), "void ArrayFixPeraDir(as_s32 start_index, as_s32 num, bool is_fix)");
static as::RegisterGlobalFunction s_Look("nannpc", asFUNCTION(Look), "void Look(as_s32 index, int codeLook, bool direct=false)");
static as::RegisterGlobalFunction s_ArrayLook("nannpc", asFUNCTION(ArrayLook), "void ArrayLook(as_s32 start_index, as_s32 num, int codeLook)");
static as::RegisterGlobalFunction s_ArrayLookWait("nannpc", asFUNCTION(ArrayLookWait), "void ArrayLookWait(as_s32 start_index, as_s32 num, as_f32 delay_msec, int codeLook)");
static as::RegisterGlobalFunction s_ext_disp_on("nannpc", asFUNCTION(ext_disp_on), "void ext_disp_on()");
static as::RegisterGlobalFunction s_ext_disp_off("nannpc", asFUNCTION(ext_disp_off), "void ext_disp_off()");
