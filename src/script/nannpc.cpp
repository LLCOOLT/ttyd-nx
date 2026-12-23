// The script namespace `nannpc`: crowds of simple NPCs, set up and moved one by one or as arrays.

#include <cstdio>
#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "math/vector.h"
#include "nn/util/util_VectorZeroW.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/nannpc.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"
#include "gfx/camera.h"
#include "gfx/cam/viewproj.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include <cmath>

using wld::fld::nannpc::NanNpc;
using wld::fld::nannpc::Paper;

namespace mri {
// Show and hide the punis' models of the Great Tree (0x7100a8f840 and 0x7100a8fa80; not
// decompiled yet).
void ExtDispOn();
void ExtDispOff();
}  // namespace mri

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

// How many members the crowd has.
static s32 GetMaxNum() {
    as::Context::current()->done();
    return wld::fld::nannpc::g_Work.tableSize;
}

// Sets the position of a member of the crowd.
static void SetPos(s32 index, const math::Vec3& pos) {
    NanNpc* npc = Find(index);
    npc->pos = pos;
    npc->prevPos = npc->pos;
    as::Context::current()->done();
}

// The position of a member of the crowd.
static math::Vec3 GetPos(s32 index) {
    math::Vec3 pos = Search(index)->pos;
    as::Context::current()->done();
    return pos;
}

// Sets the size of a member of the crowd.
static void SetScale(s32 index, const math::Vec3& scale) {
    NanNpc* npc = Find(index);
    npc->paper->scale.set_x(scale.get_x());
    npc->paper->scale.set_y(scale.get_y());
    npc->paper->scale.set_z(scale.get_z());
    as::Context::current()->done();
}

// Sets the size of a member of the crowd along the x axis.
static void SetScaleX(s32 index, const f32 sx) {
    Find(index)->paper->scale.set_x(sx);
    as::Context::current()->done();
}

// Sets the size of a member of the crowd along the y axis.
static void SetScaleY(s32 index, const f32 sy) {
    Find(index)->paper->scale.set_y(sy);
    as::Context::current()->done();
}

// Sets the size of a member of the crowd along the z axis.
static void SetScaleZ(s32 index, const f32 sz) {
    Find(index)->paper->scale.set_z(sz);
    as::Context::current()->done();
}

// Sets the size of `num` members of the crowd from `start_index` on.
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

// Sets the size of `num` members of the crowd from `start_index` on, along the x axis.
static void ArraySetScaleX(s32 start_index, s32 num, const f32 sx) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_x(sx);
        }
    }
    as::Context::current()->done();
}

// Sets the size of `num` members of the crowd from `start_index` on, along the y axis.
static void ArraySetScaleY(s32 start_index, s32 num, const f32 sy) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_y(sy);
        }
    }
    as::Context::current()->done();
}

// Sets the size of `num` members of the crowd from `start_index` on, along the z axis.
static void ArraySetScaleZ(s32 start_index, s32 num, const f32 sz) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->scale.set_z(sz);
        }
    }
    as::Context::current()->done();
}

// Sets the rotation of a member of the crowd about the x axis.
static void SetRotX(s32 index, const f32 rx) {
    Find(index)->paper->rotX = rx;
    as::Context::current()->done();
}

// Sets the rotation of `num` members of the crowd from `start_index` on about the x axis.
static void ArraySetRotX(s32 start_index, s32 num, const f32 rx) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotX = rx;
        }
    }
    as::Context::current()->done();
}

// Sets the rotation of a member of the crowd about the z axis.
static void SetRotZ(s32 index, const f32 rz) {
    Find(index)->paper->rotZ = rz;
    as::Context::current()->done();
}

// Sets the rotation of `num` members of the crowd from `start_index` on about the z axis.
static void ArraySetRotZ(s32 start_index, s32 num, const f32 rz) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotZ = rz;
        }
    }
    as::Context::current()->done();
}

// The rotation of a member of the crowd about the x axis.
static f32 GetRotX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotX;
}

// The rotation of a member of the crowd about the z axis.
static f32 GetRotZ(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotZ;
}

// Sets the x position of the point a member of the crowd turns around.
static void SetRotCenterX(s32 index, const f32 x) {
    Find(index)->paper->rotCenterX = x;
    as::Context::current()->done();
}

// Sets the x position of the point that `num` members of the crowd from `start_index` on turn
// around.
static void ArraySetRotCenterX(s32 start_index, s32 num, const f32 x) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotCenterX = x;
        }
    }
    as::Context::current()->done();
}

// Sets the y position of the point a member of the crowd turns around.
static void SetRotCenterY(s32 index, const f32 y) {
    Find(index)->paper->rotCenterY = y;
    as::Context::current()->done();
}

// Sets the y position of the point that `num` members of the crowd from `start_index` on turn
// around.
static void ArraySetRotCenterY(s32 start_index, s32 num, const f32 y) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->rotCenterY = y;
        }
    }
    as::Context::current()->done();
}

// The x position of the point a member of the crowd turns around.
static f32 GetRotCenterX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotCenterX;
}

// The y position of the point a member of the crowd turns around.
static f32 GetRotCenterY(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->rotCenterY;
}

// Sets the x position of the base point of a member of the crowd.
static void SetBasePosX(s32 index, const f32 x) {
    Find(index)->paper->basePosX = x;
    as::Context::current()->done();
}

// Sets the x position of the base point of `num` members of the crowd from `start_index` on.
static void ArraySetBasePosX(s32 start_index, s32 num, const f32 x) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->basePosX = x;
        }
    }
    as::Context::current()->done();
}

// Sets the y position of the base point of a member of the crowd.
static void SetBasePosY(s32 index, const f32 y) {
    Find(index)->paper->basePosY = y;
    as::Context::current()->done();
}

// Sets the y position of the base point of `num` members of the crowd from `start_index` on.
static void ArraySetBasePosY(s32 start_index, s32 num, const f32 y) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->basePosY = y;
        }
    }
    as::Context::current()->done();
}

// The x position of the base point of a member of the crowd.
static f32 GetBasePosX(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->basePosX;
}

// The y position of the base point of a member of the crowd.
static f32 GetBasePosY(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->basePosY;
}

// Sets the home position of a member of the crowd, to which it goes back.
static void SetHPos(s32 index, const math::Vec3& pos) {
    Find(index)->hpos = pos;
    as::Context::current()->done();
}

// Sets the width and height of a member of the crowd, for keeping it apart from others.
static void SetSize(s32 index, const f32 w, const f32 h) {
    NanNpc* npc = Find(index);
    npc->width = w;
    npc->height = h;
    as::Context::current()->done();
}

// Work value `no` of a member of the crowd.
static s32 GetWork(s32 index, s32 no) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->work[no];
}

// Sets work value `no` of a member of the crowd.
static void SetWork(s32 index, s32 no, s32 value) {
    Find(index)->work[no] = value;
    as::Context::current()->done();
}

// The direction in which a member of the crowd walks, in degrees.
static f32 GetDir(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->dir;
}

// Sets the direction in which a member of the crowd walks, in degrees.
static void SetDir(s32 index, f32 deg) {
    Find(index)->dir = deg;
    as::Context::current()->done();
}

// How far the paper of a member of the crowd is turned now, in degrees.
static f32 GetPaperRy(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->ry;
}

// How far the paper of a member of the crowd shall be turned, in degrees.
static f32 GetPaperReqRy(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->paper->reqRy;
}

// Turns the paper of a member of the crowd at once.
static void SetPaperReqRy(s32 index, f32 deg) {
    NanNpc* npc = Find(index);
    npc->paper->reqRy = deg;
    npc->paper->ry = deg;
    as::Context::current()->done();
}

// Sets flags of a member of the crowd.
static void NFlagOn(s32 index, s32 flag) {
    Find(index)->flags |= flag;
    as::Context::current()->done();
}

// Sets flags of `num` members of the crowd from `start_index` on.
static void ArrayNFlagOn(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->flags |= flag;
        }
    }
    as::Context::current()->done();
}

// Clears flags of a member of the crowd.
static void NFlagOff(s32 index, s32 flag) {
    Find(index)->flags &= ~flag;
    as::Context::current()->done();
}

// Clears flags of `num` members of the crowd from `start_index` on.
static void ArrayNFlagOff(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        s64 i = 0;
        do {
            Find(start_index + i)->flags &= ~flag;
            i++;
        } while (i != (u32)num);
    }
    as::Context::current()->done();
}

// Sets flags of the paper of a member of the crowd.
static void PpFlagOn(s32 index, s32 flag) {
    Find(index)->paper->flags |= flag;
    as::Context::current()->done();
}

// Sets flags of the paper of `num` members of the crowd from `start_index` on.
static void ArrayPpFlagOn(s32 start_index, s32 num, s32 flag) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Find(start_index + i)->paper->flags |= flag;
        }
    }
    as::Context::current()->done();
}

// Clears flags of the paper of a member of the crowd.
static void PpFlagOff(s32 index, s32 flag) {
    Find(index)->paper->flags &= ~flag;
    as::Context::current()->done();
}

// Clears flags of the paper of `num` members of the crowd from `start_index` on.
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

// Whether a member of the crowd has all the flags `flag_mask`.
static bool NFlagCheck(s32 index, s32 flag_mask) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return (flag_mask & ~npc->flags) == 0;
}

// Sets flags of the whole crowd.
static void WorkFlagOn(s32 flag) {
    wld::fld::nannpc::g_Work.flags |= flag;
    as::Context::current()->done();
}

// Clears flags of the whole crowd.
static void WorkFlagOff(s32 flag) {
    wld::fld::nannpc::g_Work.flags &= ~flag;
    as::Context::current()->done();
}

// The field clock the timed moves run on: the checked one, or the plain one while
// gameoverNoCheck is set.
static s64 MoveClock() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    return pouch->gameoverNoCheck ? pouch->fieldTime : pouch->fieldTimeChecked;
}

// The milliseconds of os ticks `ticks`.
static s32 TicksToMsec(s64 ticks) {
    nn::os::Tick tick = {static_cast<int64_t>(ticks)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

// Moves the crowd NPC `index` to `pos` at `secspeed` units a second; `trg` is set by the script
// for the first call and cleared here.
// 0x710066b9e0
static void MovePosition2(bool& trg, s32 index, math::Vec3& pos, f32 secspeed) {
    NanNpc* npc = Search(index);
    s64 now = MoveClock();
    math::Vec3 target(nn::util::neon::VectorZeroW(pos._v));
    if (trg) {
        npc->startTime = now;
        npc->moveStart = npc->pos;
        trg = false;
    }
    math::Vec3 delta;
    delta = target - npc->moveStart;
    f32 distance = math::Vec3Static::Distance(math::Vec3::Zero(), delta);
    if (std::isnan(distance)) {
        distance = 0.0f;
    }
    f32 msec = distance * 1000.0f / secspeed;
    s64 ticks = now - npc->startTime;
    f32 elapsed = static_cast<f32>(static_cast<u32>(TicksToMsec(ticks)));
    if (elapsed < msec) {
        math::Vec3 offset;
        offset = delta * (elapsed / msec);
        npc->pos = offset + npc->moveStart;
        as::Context::running()->wait();
        return;
    }
    npc->pos = target;
    as::Context::current()->done();
}

// Jumps the crowd NPC `index` to `pos` in `msec` milliseconds, `height` high at the top.
// 0x710066bd20
static void JumpPosition(bool& trg, s32 index, math::Vec3& pos, f32 msec, f32 height) {
    NanNpc* npc = Search(index);
    math::Vec3 target = pos;
    if (trg) {
        f32 targetY = target.get_y();
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->jumpStart[0] = static_cast<s32>(npc->pos.get_x() * 10000.0f);
        npc->jumpStart[1] = static_cast<s32>(npc->pos.get_y() * 10000.0f);
        npc->jumpStart[2] = static_cast<s32>(npc->pos.get_z() * 10000.0f);
        f32 jumpA = height * -4.0f;
        npc->jumpA = jumpA;
        npc->jumpB = (targetY - npc->jumpStart[1] / 10000.0f) - jumpA;
        trg = false;
    }
    s32 elapsed = TicksToMsec(pouch::g_PouchData->fieldTime - npc->startTime);
    if (static_cast<f32>(static_cast<u32>(elapsed)) < msec) {
        f32 t = static_cast<u32>(elapsed) / msec;
        f32 tz = target.get_z();
        f32 x = IntplValue(npc->jumpStart[0] / 10000.0f, target.get_x(), 0, elapsed, static_cast<s32>(msec), false);
        npc->pos.set_x(x);
        f32 z = IntplValue(npc->jumpStart[2] / 10000.0f, tz, 0, elapsed, static_cast<s32>(msec), false);
        npc->pos.set_z(z);
        npc->pos.set_y(t * (t * npc->jumpA + npc->jumpB) + npc->jumpStart[1] / 10000.0f);
        as::Context::running()->wait();
        return;
    }
    npc->pos = target;
    as::Context::current()->done();
}

// Puts the shadow of a member of the crowd at a height of its own.
static void SetShadowPos(s32 index, f32 shadowY) {
    NanNpc* npc = Find(index);
    npc->paper->flags |= 0x10;
    npc->paper->shadowY = shadowY;
    as::Context::current()->done();
}

// Keeps the paper of a member of the crowd from turning, or lets it turn again.
static void FixPeraDir(s32 index, bool is_fix) {
    Paper* paper = Find(index)->paper;
    if (paper->fixPeraDir != is_fix) {
        paper->fixPeraDir = is_fix;
        paper->fixPeraDirChanged = true;
    }
    as::Context::current()->done();
}

// Keeps a paper from turning, or lets it turn again.
static inline void SetPeraDirFix(Paper* paper, bool fix) {
    if (paper->fixPeraDir != fix) {
        paper->fixPeraDir = fix;
        paper->fixPeraDirChanged = true;
    }
}

// Keeps the paper of `num` members of the crowd from `start_index` on from turning, or lets it turn
// again.
// 0x710066c320
static void ArrayFixPeraDir(s32 start_index, s32 num, bool is_fix) {
    // FAKE: guard and zero-extended bound steer the loop's widened counter
    if (num > 0) {
        for (s64 i = 0; i < (u32)num; i++) {
            Paper* paper = Find(start_index + i)->paper;
            SetPeraDirFix(paper, is_fix);
        }
    }
    as::Context::current()->done();
}

// The directions of the script's codeLook values, as camera-relative angles.
static const f32 s_LookDirs[4] = {-90.0f, 90.0f, -90.0f, 90.0f};  // 0x7100c35470

// The view of the 3D camera in use.
static const gfx::cam::View* CameraView() {
    return ::g_Wld->m_GfxObj->getCamera3d()->m_View;
}

// The direction in degrees, 0 to 360, of code `codeLook` seen from a camera turned `camRy`.
static f32 WrapDir(f32 dir) {
    dir = std::fmod(dir, 360.0f);
    return std::fmod(dir + 360.0f, 360.0f) + 0.0f;
}

// The direction the camera looks in on the XZ plane, in degrees from 0 to 360.
static f32 CameraYaw() {
    const gfx::cam::View* view = CameraView();
    // Main works out the z part first (its lane extract comes before the x part's negate).
    f32 dz = -(view->m_At.GetZ() - view->m_Eye.GetZ());
    f32 dx = -(view->m_At.GetX() - view->m_Eye.GetX());
    f32 yaw = wld::Atan2(dx, dz) * 57.29579f;
    while (yaw >= 360.0f) {
        yaw -= 360.0f;
    }
    if (yaw < 0.0f) {
        yaw += 360.0f;
    }
    return yaw;
}

// Turns the crowd NPC `index` to `codeLook` (0 to 3); `direct` turns its paper at once.
// 0x710066c4a0
static void Look(s32 index, s32 codeLook, bool direct) {
    f32 camRy = CameraView()->m_RotDeg.GetY();
    // A switch, not a read of s_LookDirs: main's table load keeps the sign extension (sxtw) and
    // branches over the body on `codeLook > 3`, the shape of a switch that the back end turns into
    // a lookup table after CorrelatedValuePropagation has run.
    f32 base;
    switch (codeLook) {
    case 0:
        base = -90.0f;
        break;
    case 1:
        base = 90.0f;
        break;
    case 2:
        base = -90.0f;
        break;
    case 3:
        base = 90.0f;
        break;
    default:
        return;
    }
    NanNpc* npc = Find(index);
    f32 dir = WrapDir(base - camRy);
    npc->dir = dir;
    Paper* paper = npc->paper;
    if (direct && (paper->flags & 2) != 0) {
        paper->dir = -dir;
        f32 yaw = CameraYaw();
        f32 diff = yaw - paper->dir + 90.0f;
        while (diff < -360.0f) {
            diff += 360.0f;
        }
        while (diff >= 360.0f) {
            diff -= 360.0f;
        }
        f32 ry;
        if ((diff > 90.0f && diff <= 270.0f) || (diff < -90.0f && diff >= -270.0f)) {
            ry = yaw + 180.0f;
            // Main wraps `diff` here, not `ry` (ry is stored unwrapped); the loops are kept as in main.
            while (diff < -360.0f) {
                diff += 360.0f;
            }
            while (diff >= 360.0f) {
                diff -= 360.0f;
            }
        } else {
            ry = CameraYaw();
        }
        paper->reqRy = ry;
        paper->ry = ry;
    }
    as::Context::current()->done();
}

// Turns `num` crowd NPCs from `start_index` to `codeLook` (0 to 3).
// 0x710066d130. In main the range test is the `!(a && b)` form (the `||` form lays the early return
// out after the test), the camera is the scene-0-first ternary (getCamera3d's order swaps the csel),
// and the code's direction is a switch read after the camera, so its table load keeps the sxtw and
// comes after the camera loads; the 64-bit counter compares with the guarded (zero-extended) count.
static void ArrayLook(s32 start_index, s32 num, s32 codeLook) {
    if (!(codeLook >= 0 && codeLook < 4)) {
        return;
    }
    auto* gfx = ::g_Wld->m_GfxObj;
    f32 camRy = (gfx->m_SceneIndex == 0 ? gfx->m_Scenes[0].m_Camera3d : gfx->m_Scenes[1].m_Camera3d)->m_View->m_RotDeg.GetY();
    f32 base;
    switch (codeLook) {
    case 0:
        base = -90.0f;
        break;
    case 1:
        base = 90.0f;
        break;
    case 2:
        base = -90.0f;
        break;
    case 3:
        base = 90.0f;
        break;
    default:
        return;
    }
    f32 look = base - camRy;
    if (num > 0) {
        for (s64 i = 0; i < num; i++) {
            NanNpc* npc = Find(start_index + i);
            npc->dir = WrapDir(look);
        }
    }
    as::Context::current()->done();
}

// A fixed pseudo-random rate, 0 to 0.99, of crowd NPC `index`: when it turns in ArrayLookWait.
static f32 LookWaitRate(s32 index) {
    u32 a = index < 0 ? -index : index;
    u32 v;
    switch (a & 3) {
    case 0:
        v = (a * 0x17b + 0x665) % 0x713;
        break;
    case 1:
        v = ((0x4639 - a % 0x4639) * 0x125 + 0xbcc) % 0xc2f;
        break;
    case 2:
        v = (a * 0x20b + 0x59f) % 0x64d;
        break;
    default:
        v = ((0x18f9a - a % 0x18f9b) * 0x5ab + 0x7ed) % 0x2b7b;
        break;
    }
    return static_cast<u16>(v % 100) / 100.0f;
}

// The frames of game time per frame of the context's timer (its own, or the base timer).
static f32 GetFrameRate(as::Context* context) {
    return context->m_Timer != nullptr ? context->m_Timer->m_Rate
                                       : sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
}

// Turns `num` crowd NPCs from `start_index` to `codeLook` (0 to 3) one after another over
// `delay_msec` milliseconds, each at its own LookWaitRate; the frames passed are kept in
// m_NativeWork.
// 0x710066ca80
static void ArrayLookWait(s32 start_index, s32 num, f32 delay_msec, s32 codeLook) {
    f32 total = std::ceil((delay_msec * 0.06f + 1.0f) * 0.5f);
    total += total;
    f32 camRy = CameraView()->m_RotDeg.GetY();
    f32 frame = 0.0f;
    if (!as::Context::running()->isFirstCall()) {
        frame = as::Context::current()->m_NativeWork.getFloat();
        if (frame > total) {
            frame = total;
        }
    }
    f32 rate = GetFrameRate(as::Context::running());
    f32 prevRate = frame != 0.0f ? frame / total : -1.0f;
    frame += rate;
    as::Context::current()->m_NativeWork.setFloat(frame);
    // The code's direction from the camera, read before the code is checked.
    f32 look = s_LookDirs[codeLook] - camRy;
    if (!(codeLook >= 0 && codeLook < 4)) {
        as::Context::current()->done();
        return;
    }
    if (num > 0) {
        f32 curRate = frame / total;
        for (s64 i = 0; i < static_cast<u32>(num); i++) {
            s32 index = start_index + i;
            f32 npcRate = LookWaitRate(index);
            if (npcRate > prevRate && npcRate <= curRate) {
                auto* npc = Find(index);
                npc->dir = WrapDir(look);
            }
        }
    }
    bool finished = !(frame < total);
    as::Context* ctx = as::Context::current();
    if (finished) {
        ctx->done();
    } else {
        ctx->wait();
    }
}

// Shows the large crowd (the Great Tree's punis on the mri maps).
// 0x710066d0a0
static void ext_disp_on() {
    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "mri") == 0) {
        mri::ExtDispOn();
    } else {
        wld::fld::nannpc::GetMassWork().disp = true;
    }
    as::Context::current()->done();
}

// Hides the large crowd (the Great Tree's punis on the mri maps).
// 0x710066d1b0
static void ext_disp_off() {
    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "mri") == 0) {
        mri::ExtDispOff();
    } else {
        wld::fld::nannpc::GetMassWork().disp = false;
    }
    as::Context::current()->done();
}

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
