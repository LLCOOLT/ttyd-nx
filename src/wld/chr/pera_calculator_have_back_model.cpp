// wld::chr::PeraCalculator and its derived classes (how a paper model turns toward the camera),
// with the members of wld::chr::Direction that use them.

#include "fake.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/parts.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <string_view>
#include <utility>

#include "dbg/draw_manager.h"
#include "eft/effect.h"
#include "eft/manager.h"
#include "fs/manager.h"
#include "gfx/light_base.h"
#include "gfx/models/pera_chara.h"
#include "gfx/util/texture.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "nn/g3d/g3d_ResFile.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/util/util_MathEst.h"
#include "wld/base/model.h"
#include "wld/chr/slit_model_ctrl.h"
#include "wld/chr/chr.h"
#include "wld/chr/color.h"
#include "wld/chr/talk_anim.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_light.h"
#include "wld/res/res_model.h"
#include "wld/res/res_texture.h"

// Instantiated in src/wld/fld/mobj/mobj.cpp, as in main.
// Kept (possibly original): instantiated in another file, as in main.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace res {

// FAKE: main has a second copy of getAs<ResTexture> in this unit's code (next to
// ModelSet's slots), with the shared not-found block of getAs<ResModel>; res_light.cpp's copy has
// the direct null branch. A file-local specialization gives this unit its own copy.
namespace {
__attribute__((noinline)) ResTexture* GetAsTextureLocal(const ResHandle* h) asm("_ZNK3wld3res9ResHandle5getAsINS0_10ResTextureEEEPT_v");
ResTexture* GetAsTextureLocal(const ResHandle* h) {
    Res* res = h->get();
    if (res != nullptr && res->getType()->isKindOf(GetResType<ResTexture>())) {
        return static_cast<ResTexture*>(res);
    }
    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
    FAKE_BARRIER();
    return nullptr;
}
}  // namespace

}  // namespace res
}  // namespace wld

namespace wld {
namespace base {
// The name of the animation in slot `index` (src/wld/base/model.cpp; inlined at link time).
const char* GetAnimeNameOf(Model* model, s32 index);
}  // namespace base

namespace chr {

namespace {

// The turn still to make on reaching a side (clang makes the switches below lookup tables).
inline f32 SideTurnAngle(s32 side) {
    switch (side) {
    case 0: return 90.0f;
    case 1: return -90.0f;
    case 2: return 90.0f;
    case 3: return -90.0f;
    case 4: return -90.0f;
    case 5: return 90.0f;
    default: return -90.0f;
    }
}

// The model's angle on a side.
inline f32 SideAngle(s32 side) {
    switch (side) {
    case 0: return 90.0f;
    case 1: return 270.0f;
    case 2: return 450.0f;
    case 3: return 630.0f;
    case 4: return 180.0f;
    case 5: return 540.0f;
    default: return 270.0f;
    }
}

// The side a paper-mode model shows when it is turned away from the camera.
inline s32 TurnedAwaySide(s32 side) {
    switch (side) {
    case 0: return 1;
    case 1: return 0;
    case 2: return 0;
    case 3: return 1;
    case 4: return 0;
    case 5: return 1;
    default: return 0;
    }
}

// The side a hammer model shows when it is turned away from the camera.
inline s32 HammerTurnedAwaySide(s32 side) {
    switch (side) {
    case 0: return 2;
    case 1: return 3;
    case 2: return 0;
    case 3: return 1;
    case 4: return 5;
    case 5: return 4;
    default: return 3;
    }
}

// Puts a model on `side` at once (both the side shown and the one turned to).
inline void SetSides(s32& current, s32& target, s32 side) {
    current = side;
    target = side;
}

// What a hammer model's side adds to the angle from the camera.
inline f32 HammerSideOffset(s32 side) {
    switch (side) {
    case 0:
    case 3:
        return -90.0f;
    case 4:
        return -180.0f;
    case 1:
    case 2:
        return -270.0f;
    default:
        return -360.0f;
    }
}

// The flip direction of a side: 1 for the left sides (1 and 2), else -1.
inline f32 SideFlipDir(PeraCalculator* pera) {
    if (pera->getSide() != 1 && pera->getSide() != 2) {
        return -1.0f;
    }
    return 1.0f;
}

}  // namespace

void PeraCalculator::reset(f32, f32) {
    s32 side = m_TargetSide;
    m_Rest = SideTurnAngle(side);
    m_CurrentSide = side;
}

f32 PeraCalculator::getAngle() {
    return SideAngle(m_TargetSide);
}

f32 PeraCalculator_Normal::getFlipDir() {
    return SideFlipDir(this);
}

f32 PeraCalculator_HaveBackModel::getFlipDir() {
    return SideFlipDir(this);
}

f32 PeraCalculator_Hammer::getFlipDir() {
    return SideFlipDir(this);
}

f32 PeraCalculator_DotMode::getFlipDir() {
    return SideFlipDir(this);
}

f32 PeraCalculator_Hammer::getAngle() {
    return SideAngle(m_CurrentSide) + m_Rest;
}

void PeraCalculator_NoFlip::calc(f32 camDir, f32 dir, f32, f32, f32 baseAngle, f32,
                                 bool fixPeraDir, bool) {
    if (m_First) {
        m_First = false;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    // The wrapped difference is computed and not used.
    WrapDeg(dir - camDir);
    m_TargetSide = 1;
    m_Rest = 0.0f;
    m_CurrentSide = 1;
    m_Side = 1;
    m_RotY = -((camDir - baseAngle) + 0.0f);
}

void PeraCalculator_PaperMode::calc(f32 camDir, f32 dir, f32, f32, f32 baseAngle, f32,
                                    bool fixPeraDir, bool) {
    if (m_First) {
        m_First = false;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    s32 side = WrapDeg(WrapDeg(dir - camDir)) >= 180.0f;
    m_TargetSide = side;
    m_CurrentSide = side;
    m_Rest = 0.0f;
    f32 rot = (camDir - baseAngle) + 0.0f;
    f32 target = WrapDeg(rot);
    f32 angle = WrapDeg(camDir);
    if (std::fabs(angle - target) >= 180.0f) {
        if (angle < target) {
            angle += 360.0f;
        } else {
            angle -= 360.0f;
        }
    }
    if (std::fabs(angle - target) < 90.0f) {
        m_RotY = -rot;
        m_Side = m_CurrentSide;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = TurnedAwaySide(m_CurrentSide);
    }
}

// The same as PaperMode.
void PeraCalculator_DotMode::calc(f32 camDir, f32 dir, f32, f32, f32 baseAngle, f32,
                                  bool fixPeraDir, bool) {
    if (m_First) {
        m_First = false;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    s32 side = WrapDeg(WrapDeg(dir - camDir)) >= 180.0f;
    m_TargetSide = side;
    m_CurrentSide = side;
    m_Rest = 0.0f;
    f32 rot = (camDir - baseAngle) + 0.0f;
    f32 target = WrapDeg(rot);
    f32 angle = WrapDeg(camDir);
    if (std::fabs(angle - target) >= 180.0f) {
        if (angle < target) {
            angle += 360.0f;
        } else {
            angle -= 360.0f;
        }
    }
    if (std::fabs(angle - target) < 90.0f) {
        m_RotY = -rot;
        m_Side = m_CurrentSide;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = TurnedAwaySide(m_CurrentSide);
    }
}

void PeraCalculator_NoFlip_ForPeraDirCheck::calc(f32 camDir, f32 dir, f32, f32, f32 baseAngle,
                                                 f32, bool fixPeraDir, bool) {
    if (m_First) {
        m_First = false;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    f32 angle = WrapDeg(WrapDeg(dir - camDir));
    s32 side;
    if (angle >= 0.0f && angle < 80.0f) {
        side = 3;
    } else if (angle >= 80.0f && angle < 180.0f) {
        side = 0;
    } else if (angle >= 180.0f && angle < 280.0f) {
        side = 1;
    } else if (angle >= 280.0f && angle < 360.0f) {
        side = 2;
    } else {
        side = 1;
    }
    m_CurrentSide = side;
    m_TargetSide = side;
    m_Rest = 0.0f;
    m_End = true;
    m_Side = 1;
    m_RotY = -((camDir - baseAngle) + 0.0f);
}

// 0x710050e4c4
void PeraCalculator_Hammer::calc(f32 camDir, f32 dir, f32, f32, f32 baseAngle, f32, bool fixPeraDir,
                                 bool) {
    if (m_First) {
        m_First = false;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    f32 diff = WrapDeg(dir - camDir);
    f32 margin = fld::player::g_Manager->m_DebugInfo.m_HammerPeraMargin;
    f32 angle = WrapDeg(diff);
    s32* sidePtr;
    s32 side30;
    s32 side12;
    f32 offset;
    if (margin + 0.0f <= angle && angle < 80.0f) {
        side30 = 3;
        goto set_30;
    } else if (angle >= 80.0f && angle < 180.0f - margin) {
        side30 = 0;
    set_30:
        SetSides(m_CurrentSide, m_TargetSide, side30);
        sidePtr = &m_CurrentSide;
        offset = -90.0f;
    } else if (180.0f - margin <= angle && angle < margin + 180.0f) {
        SetSides(m_CurrentSide, m_TargetSide, 4);
        sidePtr = &m_CurrentSide;
        offset = -180.0f;
    } else if (margin + 180.0f <= angle && angle < 280.0f) {
        side12 = 1;
        goto set_12;
    } else if (angle >= 280.0f && angle < 360.0f - margin) {
        side12 = 2;
    set_12:
        SetSides(m_CurrentSide, m_TargetSide, side12);
        sidePtr = &m_CurrentSide;
        offset = -270.0f;
    } else {
        SetSides(m_CurrentSide, m_TargetSide, 5);
        sidePtr = &m_CurrentSide;
        offset = -360.0f;
    }
    m_Rest = diff + offset;
    f32 rot = (camDir - baseAngle) + m_Rest;
    f32 target = WrapDeg(rot);
    f32 cam = WrapDeg(camDir);
    if (std::fabs(cam - target) >= 180.0f) {
        if (cam < target) {
            cam += 360.0f;
        } else {
            cam -= 360.0f;
        }
    }
    if (std::fabs(cam - target) < 90.0f) {
        m_RotY = -rot;
        m_Side = *sidePtr;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = HammerTurnedAwaySide(*sidePtr);
    }
}

namespace {

// The side a model at `diff` from the camera turns to: 3 and 0 on the near half (to 80 and to
// 180 degrees), 1 and 2 on the far half.
inline s32 QuarterSide(f32 diff) {
    f32 angle = WrapDeg(diff);
    if (angle >= 0.0f && angle < 80.0f) {
        return 3;
    }
    if (angle >= 80.0f && angle < 180.0f) {
        return 0;
    }
    if (angle >= 180.0f && angle < 280.0f) {
        return 1;
    }
    if (angle >= 280.0f && angle < 360.0f) {
        return 2;
    }
    return 1;
}

// How far a model at `diff` from the camera leans: toward the camera on the sides 0 and 2 of
// QuarterSide, away from it on the others.
inline f32 LeanAngle(f32 diff, f32 correctAngle) {
    switch (QuarterSide(diff)) {
    case 0:
    case 2:
        return correctAngle;
    default:
        return -correctAngle;
    }
}

// `to` moved by a whole turn to lie within a half turn of `from`, less `from`.
inline f32 WrappedDiff(f32 from, f32 to) {
    from = WrapDeg(from);
    to = WrapDeg(to);
    if (std::fabs(to - from) >= 180.0f) {
        if (to < from) {
            to += 360.0f;
        } else {
            to -= 360.0f;
        }
    }
    return to - from;
}

// The side a model with a back face shows when it is turned away from the camera.
inline s32 BackTurnedAwaySide(s32 side) {
    switch (side) {
    case 0: return 2;
    case 1: return 3;
    case 2: return 0;
    case 3: return 1;
    case 4: return 3;
    case 5: return 1;
    default: return 3;
    }
}

}  // namespace

// The first step stores the direction in the same block as a step without fixPeraDir: the back end
// weighs its conversions of the range tests on the path through here.
// 0x710050d638
void PeraCalculator_HaveBackModel::calc(f32 camDir, f32 dir, f32, f32 correctAngle, f32 baseAngle,
                                        f32 frameStep, bool fixPeraDir, bool keepSide) {
    bool jump = keepSide;
    if (m_First) {
        m_First = false;
        jump = true;
        fixPeraDir = false;
    }
    if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    f32 diff = WrapDeg(dir - camDir);
    s32 target = QuarterSide(diff);
    s32 current = m_CurrentSide;
    m_TargetSide = target;
    f32 base = 0.0f;
    if ((current == 3 && target == 0) || (current == 0 && target == 1) ||
        (current == 1 && target == 2) || (current == 2 && target == 3)) {
        base = 180.0f;
    }
    if ((current == 3 && target == 1) || (current == 0 && target == 2) ||
        (current == 1 && target == 3) || (current == 2 && target == 0)) {
        base = m_Rest < 0.0f ? -180.0f : 180.0f;
    }
    if ((current == 3 && target == 2) || (current == 0 && target == 3) ||
        (current == 1 && target == 0) || (current == 2 && target == 1)) {
        base = -180.0f;
    }
    if ((current == 4 && target == 1) || (current == 5 && target == 3) ||
        (current == 5 && target == 0) || (current == 4 && target == 2)) {
        m_CurrentSide = target;
        m_Rest = 90.0f;
    } else if ((current == 4 && target == 0) || (current == 5 && target == 2) ||
        (current == 5 && target == 1) || (current == 4 && target == 3)) {
        m_CurrentSide = target;
        m_Rest = -90.0f;
    }
    if (jump) {
        // Ends on the target side at once.
        m_CurrentSide = m_TargetSide;
        m_Rest = LeanAngle(diff, correctAngle);
        m_End = true;
    } else {
        // Three tenths of the way per step; the side changes past a quarter turn.
        m_End = false;
        f32 goal = base + LeanAngle(diff, correctAngle);
        m_Rest += (goal - m_Rest) * 0.3f * frameStep;
        if (m_Rest > 90.0f) {
            m_CurrentSide = m_TargetSide;
            m_Rest += -180.0f;
        } else if (m_Rest < -90.0f) {
            m_CurrentSide = m_TargetSide;
            m_Rest += 180.0f;
        } else if (std::fabs(WrappedDiff(m_Rest, goal)) < 10.0f) {
            m_End = true;
        }
    }
    f32 rot = (camDir - baseAngle) + m_Rest;
    f32 rotAngle = WrapDeg(rot);
    f32 cam = WrapDeg(camDir);
    if (std::fabs(cam - rotAngle) >= 180.0f) {
        if (cam < rotAngle) {
            cam += 360.0f;
        } else {
            cam -= 360.0f;
        }
    }
    if (std::fabs(cam - rotAngle) < 90.0f) {
        m_RotY = -rot;
        m_Side = m_CurrentSide;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = BackTurnedAwaySide(m_CurrentSide);
    }
}

void PeraCalculator_Normal::calc(f32 camDir, f32 dir, f32, f32 correctAngle, f32 baseAngle,
                                 f32 frameStep, bool fixPeraDir, bool keepSide) {
    bool jump = keepSide;
    if (m_First) {
        m_First = false;
        jump = true;
        m_PrevDir = dir;
    } else if (fixPeraDir) {
        dir = m_PrevDir;
    } else {
        m_PrevDir = dir;
    }
    f32 diff = WrapDeg(dir - camDir);
    s32 target = WrapDeg(diff) >= 180.0f;
    s32 current = m_CurrentSide;
    m_TargetSide = target;
    f32 base = 0.0f;
    if (current == 0 && target == 1) {
        base = 180.0f;
    }
    if (current == 1 && target == 0) {
        base = -180.0f;
    }
    if ((current == 2 && target == 0) || (current == 3 && target == 0) ||
        (current == 4 && target == 1) || (current == 5 && target == 0)) {
        m_CurrentSide = target;
        m_Rest = -90.0f;
    } else if ((current == 3 && target == 1) || (current == 2 && target == 1) ||
        (current == 4 && target == 0) || (current == 5 && target == 1)) {
        m_CurrentSide = target;
        m_Rest = 90.0f;
    }
    if (jump) {
        // Ends on the target side at once.
        m_CurrentSide = m_TargetSide;
        m_Rest = LeanAngle(diff, correctAngle);
        m_End = true;
    } else {
        // Three tenths of the way per step; the side changes past a quarter turn.
        m_End = false;
        f32 goal = base + LeanAngle(diff, correctAngle);
        m_Rest += (goal - m_Rest) * 0.3f * frameStep;
        if (m_Rest > 90.0f) {
            m_CurrentSide = m_TargetSide;
            m_Rest += -180.0f;
        } else if (m_Rest < -90.0f) {
            m_CurrentSide = m_TargetSide;
            m_Rest += 180.0f;
        } else if (std::fabs(WrappedDiff(m_Rest, goal)) < 10.0f) {
            m_End = true;
        }
    }
    f32 rot = (camDir - baseAngle) + m_Rest;
    f32 rotAngle = WrapDeg(rot);
    f32 cam = WrapDeg(camDir);
    if (std::fabs(cam - rotAngle) >= 180.0f) {
        if (cam < rotAngle) {
            cam += 360.0f;
        } else {
            cam -= 360.0f;
        }
    }
    if (std::fabs(cam - rotAngle) < 90.0f) {
        m_RotY = -rot;
        m_Side = m_CurrentSide;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = TurnedAwaySide(m_CurrentSide);
    }
}

void Direction::calcNothing(f32, f32 dir, f32, const math::Vec3&, const math::Vec3&, bool) {
    m_Dir = dir;
}

void Direction::calcNoFlip(f32, f32, f32 viewAngle, const math::Vec3&, const math::Vec3&,
                           bool) {
    m_Dir = WrapDeg(270.0f - (viewAngle + 270.0f));
}

namespace {

// Direction::m_TargetAngle on each side, for the types that flip (calcNormal).
const f32 s_FlipSideAngle[6] = {90.0f, 270.0f, 270.0f, 90.0f, 0.0f, 180.0f};

// The same for a model with a back face, which goes round twice (calcHaveBackModel).
const f32 s_BackSideAngle[6] = {90.0f, 270.0f, 450.0f, 630.0f, 90.0f, 630.0f};

// Which way the angle goes round from one side to another: 1 downward, -1 upward.
const s32 s_TurnDir[6][6] = {
    {0, 1, -1, -1, 1, -1}, {-1, 0, 1, 1, -1, 1}, {-1, -1, 0, 1, -1, 1},
    {1, 1, -1, 0, 1, -1},  {-1, 1, 1, -1, 0, -1}, {1, -1, -1, 1, 1, 0},
};

// `angle` lies in the turn that shows the other face, for a model turning to `target`: past a
// whole turn when the target is, else outside the first turn.
inline bool IsTurned(f32 angle, f32 target) {
    if (target > 360.0f) {
        return angle > 360.0f && angle < 720.0f;
    }
    return angle > 360.0f || angle < 0.0f;
}

}  // namespace

// 0x710050d130
u32 Direction::calcSide(f32 angle) const {
    if (m_Flags & DIRECTION_FIX_PERA_DIR) {
        return m_Side;
    }
    f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(angle));
    f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(angle));
    f32 limit = nn::util::CosEst(nn::util::DegreeToRadian(80.0f));
    return cos < limit ? (!(sin >= 0.0f) ? 1 : 0) : (!(sin >= 0.0f) ? 2 : 3);
}

// 0x710050d310
// The sign tests are `!(x >= 0)` (main's `lt`, true for NaN) and the unchanged tests are written as
// `!=` tests: in that form main's early returns branch to the one return at the end.
void Direction::updateFlip() {
    f32 prev = m_FlipScale;
    if (m_Flags & DIRECTION_SIDE_FROM_ANGLE) {
        m_FlipScale = 1.0f;
        m_BaseFlipScale = 1.0f;
        if (!(prev != 1.0f)) {
            return;
        }
    } else {
        f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(m_Angle));
        m_FlipScale = !(sin >= 0.0f) ? 1.0f : -1.0f;
        m_BaseFlipScale = !(nn::util::SinEst(nn::util::DegreeToRadian(m_TargetAngle)) >= 0.0f) ? 1.0f : -1.0f;
        if (prev != m_FlipScale) {
            if (m_FlipScale <= 0.0f) {
                m_Flags = (m_Flags & ~DIRECTION_FLIP_MASK) | 2;
                return;
            }
        } else {
            return;
        }
    }
    m_Flags = (m_Flags & ~DIRECTION_FLIP_MASK) | 1;
}

// The target angle of a model at `angle` from the camera: its side's angle in `sideAngles`,
// leaning by m_CorrectAngle when the camera is far enough round.
inline f32 Direction::calcFlipTarget(f32 angle, const f32* sideAngles) const {
    u32 side = m_Side;
    if (m_Flags & DIRECTION_FREE_TARGET) {
        return angle;
    }
    f32 base = sideAngles[side];
    if (!(m_Flags & DIRECTION_CORRECT_ANGLE)) {
        return base;
    }
    f32 correct = m_CorrectAngle;
    switch (side) {
    case 0:
        if (correct + 90.0f < angle && angle < 270.0f) {
            return base + correct;
        }
        return base;
    case 1:
        if (270.0f - correct > angle && angle > 90.0f) {
            return base - correct;
        }
        return base;
    case 2: {
        f32 lower = 90.0f - correct;
        f32 upper = correct + 270.0f;
        if (lower > angle || upper < angle) {
            return base + correct;
        }
        return base;
    }
    case 3: {
        f32 lower = 90.0f - correct;
        f32 upper = correct + 270.0f;
        if (lower > angle || upper < angle) {
            return base - correct;
        }
        return base;
    }
    default:
        return base;
    }
}

// Moves the angle toward its target: three tenths of the way on a frame that steps.
inline void Direction::stepTurn() {
    if (m_StopTurn || (m_Flags & DIRECTION_NO_TURN)) {
        return;
    }
    f32 target = m_TargetAngle;
    f32 angle = m_Angle;
    if (std::fabs(target - angle) < 0.001f) {
        m_Angle = target;
        return;
    }
    f32 diff = target - angle;
    if (m_PeraType != PeraType_HaveBackModel && std::fabs(diff) > 180.0f) {
        f32 base;
        if (diff >= 0.0f) {
            if (angle > 0.0f) {
                base = 0.0f;
                while (angle > base) {
                    base += 180.0f;
                }
            } else {
                base = 0.0f;
            }
        } else {
            if (angle > 0.0f) {
                base = 0.0f;
                while (angle > base) {
                    base += 180.0f;
                }
                base -= 180.0f;
            } else {
                base = -180.0f;
            }
        }
        if (std::fabs(target - base) > 180.0f) {
            if (diff >= 0.0f) {
                diff -= 180.0f;
            } else {
                diff += 180.0f;
            }
        }
    }
    turn(std::fmin(std::fmax(diff, -180.0f), 180.0f) * 0.3f);
}

void Direction::calcNormal(f32 camDir, f32, f32 viewAngle, const math::Vec3&, const math::Vec3&,
                           bool fixPeraDir) {
    f32 angle = WrapDeg(camDir - viewAngle);
    u32 prevSide = m_Side;
    m_Side = calcSide(angle);
    if (isTurnEnd()) {
        u32 side = m_Side;
        f32 prevTarget = m_TargetAngle;
        f32 target = calcFlipTarget(angle, s_FlipSideAngle);
        m_TargetAngle = target;
        if (prevTarget != target) {
            s32 turnDir = s_TurnDir[prevSide][side];
            if (turnDir > 0) {
                f32 current = m_Angle;
                if (target < current) {
                    do {
                        current -= 360.0f;
                    } while (target < current);
                    m_Angle = current;
                }
            } else if (turnDir < 0) {
                f32 current = m_Angle;
                if (target > current) {
                    do {
                        current += 360.0f;
                    } while (target > current);
                    m_Angle = current;
                }
            }
        }
        if (fixPeraDir) {
            finishTurn();
        } else {
            stepTurn();
        }
    } else if (fixPeraDir) {
        m_TargetAngle = calcFlipTarget(angle, s_FlipSideAngle);
        finishTurn();
    } else {
        stepTurn();
    }
    updateFlip();
    m_Dir = WrapDeg(270.0f - (m_Angle + viewAngle));
}

// The flip of a model with a back face: its direction from the turn the angle is in, and which
// face shows when that changes.
inline void Direction::updateBackFlip() {
    f32 angle = m_Angle;
    f32 target = m_TargetAngle;
    f32 prev = m_FlipDir;
    m_FlipDir = IsTurned(angle, target) ? -1.0f : 1.0f;
    m_BaseFlipDir = IsTurned(target, target) ? -1.0f : 1.0f;
    if (prev != m_FlipDir) {
        if (isFrontFace()) {
            setFaceSide(DIRECTION_FACE_FRONT);
        } else {
            setFaceSide(DIRECTION_FACE_BACK);
        }
    }
    updateFlip();
}

void Direction::calcHaveBackModel(f32 camDir, f32, f32 viewAngle, const math::Vec3&,
                                  const math::Vec3&, bool fixPeraDir) {
    if (m_StopTurn) {
        if (fixPeraDir) {
            m_Angle = camDir;
            m_TargetAngle = camDir;
        }
        updateBackFlip();
    }
    u32 flags = m_Flags;
    f32 angle = WrapDeg(camDir - viewAngle);
    u32 prevSide = m_Side;
    if (!(flags & DIRECTION_RESET_PERA)) {
        m_Side = calcSide(angle);
        if (m_Side != prevSide) {
            // The side only changes once the angle is a degree past the boundary.
            s32 margin = angle < 90.0f || angle > 270.0f ? 1 : -1;
            if (prevSide == 1 || prevSide == 2) {
                margin = -margin;
            }
            m_Side = calcSide(angle + static_cast<f32>(margin));
        }
    }
    if (flags & DIRECTION_FRONT_SIDES) {
        if (m_Side == 3) {
            m_Side = 0;
        } else if (m_Side == 2) {
            m_Side = 1;
        }
    }
    if (flags & DIRECTION_BACK_SIDES) {
        if (m_Side == 0) {
            m_Side = 3;
        } else if (m_Side == 1) {
            m_Side = 2;
        }
    }
    u32 side = m_Side;
    f32 prevTarget = m_TargetAngle;
    f32 target = calcFlipTarget(angle, s_BackSideAngle) + m_TargetOffset;
    m_TargetAngle = target;
    if (prevTarget != target) {
        s32 turnDir = s_TurnDir[prevSide][side];
        if (turnDir > 0) {
            f32 current = m_Angle;
            if (target < current) {
                do {
                    current -= 720.0f;
                } while (target < current);
                m_Angle = current;
            }
        } else if (turnDir < 0) {
            f32 current = m_Angle;
            if (target > current) {
                do {
                    current += 720.0f;
                } while (target > current);
                m_Angle = current;
            }
        }
    }
    if (flags & DIRECTION_RESET_PERA) {
        // Turns the nearest way to the face shown, a third of a hundred degrees per step, and
        // ends three degrees short of or past the half turn.
        bool front = isFrontFace();
        f32 step = m_FrameStep * 33.333332f;
        f32 wrapped = WrapDeg(m_Angle);
        f32 backEnd;
        f32 frontTarget;
        f32 frontEnd;
        if (wrapped <= 180.0f) {
            backEnd = 183.0f;
            frontTarget = 0.0f;
            frontEnd = 177.0f;
        } else {
            backEnd = 177.0f;
            frontTarget = 360.0f;
            frontEnd = 183.0f;
        }
        f32 newTarget;
        f32 end;
        f32 newAngle;
        if (front) {
            newTarget = frontTarget;
            end = frontEnd;
            newAngle = wrapped;
        } else {
            newTarget = 540.0f;
            end = backEnd;
            newAngle = wrapped + 360.0f;
        }
        target = newTarget;
        f32 current = newAngle;
        m_TargetAngle = target;
        m_Angle = current;
        bool reached;
        if (target - current >= 0.0f) {
            current += step;
            m_Angle = current;
            reached = current - target >= 0.0f;
        } else {
            current -= step;
            m_Angle = current;
            reached = current - target <= 0.0f;
        }
        if (reached) {
            m_Angle = end;
            m_TargetAngle = end;
            m_Flags &= ~DIRECTION_RESET_PERA;
        }
    } else if (fixPeraDir) {
        finishTurn();
    } else {
        stepTurn();
    }
    updateBackFlip();
    if (isFlipChanged()) {
        f32 target = m_TargetAngle;
        f32 current = m_Angle;
        if (std::fabs(target - current) >= 180.0f) {
            m_Angle = current + (target < current ? -180.0f : 180.0f);
            updateBackFlip();
        }
    }
    m_Dir = WrapDeg(270.0f - (m_Angle + viewAngle));
}

void Direction::calc3D(f32 camDir, f32, f32, const math::Vec3&, const math::Vec3&, bool fixPeraDir) {
    if (m_Flags & DIRECTION_FIX_PERA_DIR) {
        m_TargetAngle = m_Angle;
    } else {
        m_TargetAngle = WrapDeg(camDir);
    }
    if (fixPeraDir) {
        m_Angle = m_TargetAngle;
    }
    bool end = isTurnEnd();
    f32 target = m_TargetAngle;
    if (!end) {
        f32 diff = WrappedDiff(m_Angle, target);
        turn(std::fmin(std::fmax(diff, -m_CorrectAngleMax), m_CorrectAngleMax) * 0.5f);
        target = WrapDeg(m_Angle);
    }
    m_Angle = target;
    m_Dir = 180.0f - target;
    m_Dir = WrapDeg(m_Dir);
}

void Direction::calcFixFront(f32 camDir, f32 dir, f32, const math::Vec3& pos, const math::Vec3& view,
                             bool fixPeraDir) {
    calcNormal(camDir, dir, m_FixFrontAngle, pos, view, fixPeraDir);
    if (m_CheckFront) {
        math::Vec3 delta = view - pos;
        math::Vec3 diff(float32x4_t{delta.get_x(), 0.0f, delta.get_z(), 0.0f});
        f32 x = 0.0f;
        f32 z = 0.0f;
        math::MoveDir(x, z, 1.0f, m_FixFrontAngle);
        math::Vec3 front;
        front.set_x(x);
        front.set_z(z);
        bool isFront = diff.Dot(front) >= 0.0f;
        m_Flags = (m_Flags & ~DIRECTION_FRONT) | (isFront ? DIRECTION_FRONT : 0);
    }
}

// 0x710050caa0
void Direction::update(Chr* chr, const math::Vec3& pos, f32 camDir, f32 dir, f32 viewAngle,
                       const math::Vec3& view, bool fixPeraDir, bool paused) {
    if (!paused) {
        m_SideChanged = false;
        m_Started = true;
    }
    u32 flags = m_Flags;
    m_Flags = flags & ~DIRECTION_FRAME_MASK;
    if (flags & DIRECTION_DIR_OVERRIDE) {
        return;
    }
    bool fix = fixPeraDir || (flags & DIRECTION_KEEP_SIDE) != 0;
    if (!paused) {
        m_FrameCount += chr->m_Owner->m_Clock->m_Frames;
    }
    const math::Vec3& v = view;
    const math::Vec3& p = pos;
    for (;;) {
        m_FrameStep = !paused && m_FrameCount >= 2.0f ? 1.0f : 0.0f;
        if (m_Pera == nullptr) {
            (this->*m_Calc)(camDir, dir, viewAngle, p, v, fix);
        } else {
            m_FrameCount = 0.0f;
            f32 frames = chr->m_Owner->m_Clock->m_Frames * 0.5f;
            if (paused) {
                frames = 0.0f;
            }
            f32 correct = m_Flags & DIRECTION_CORRECT_ANGLE ? m_CorrectAngle : 0.0f;
            if (m_Flags & DIRECTION_RESET_PERA) {
                m_Pera->reset(viewAngle, camDir);
                m_Flags &= ~DIRECTION_RESET_PERA;
            }
            bool fixDir = (m_Flags & DIRECTION_FIX_PERA_DIR) != 0;
            bool keepSide = (m_Flags & DIRECTION_KEEP_SIDE) != 0;
            s32 prevSide = m_Pera->getSide();
            m_Pera->calc(viewAngle, camDir, dir, correct, m_BaseAngle, frames, fixDir, keepSide);
            if (prevSide != m_Pera->getSide()) {
                m_SideChanged = true;
            }
            m_Angle = SideAngle(m_Pera->m_CurrentSide) + m_Pera->m_Rest;
            m_Side = m_Pera->getSide();
            m_Dir = WrapDeg(m_Pera->m_RotY);
            f32 flipDir = m_Pera->getFlipDir();
            m_FlipDir = flipDir;
            m_FlipScale = 1.0f;
            m_BaseFlipDir = flipDir;
            m_BaseFlipScale = 1.0f;
            m_TargetAngle = m_Pera->getAngle();
        }
        if (paused) {
            break;
        }
        if (m_FrameCount >= 2.0f) {
            m_FrameCount -= 2.0f;
        }
        if (m_FrameCount < 2.0f) {
            break;
        }
    }
    if (m_Flags & DIRECTION_CHECK_VIEW_SIDE) {
        f32 radian = nn::util::DegreeToRadian(m_Dir);
        f32 sin = nn::util::SinEst(radian);
        f32 cos = nn::util::CosEst(radian);
        math::Vec3 front(sin, 0.0f, cos);
        math::Vec3 delta = view - pos;
        math::Vec3 diff(float32x4_t{delta.get_x(), 0.0f, delta.get_z(), 0.0f});
        m_ViewSide = !(diff.Dot(front) >= 0.0f) ? -1.0f : 1.0f;
    }
}

void Direction::setPeraType(s32 type) {
    m_Started = false;
    std::unique_ptr<PeraCalculator> prev = std::move(m_Pera);
    m_PeraType = type;
    u32 flags = m_Flags;
    m_Flags = (flags & ~DIRECTION_PERA_MASK) | DIRECTION_PERA_DEFAULT;
    switch (type) {
    case PeraType_Nothing:
        m_Calc = &Direction::calcNothing;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        break;
    case PeraType_Normal:
        m_Calc = &Direction::calcNormal;
        m_FlipDir = 1.0f;
        m_Flags = flags | DIRECTION_PERA_MASK;
        break;
    case PeraType_HaveBackModel:
        m_Calc = &Direction::calcHaveBackModel;
        m_FlipScale = 1.0f;
        m_Flags = flags | DIRECTION_PERA_MASK;
        break;
    case PeraType_NoFlip:
        m_Calc = &Direction::calcNoFlip;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        break;
    case PeraType_FixFront:
        m_Calc = &Direction::calcFixFront;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Flags = flags | DIRECTION_PERA_MASK;
        break;
    case PeraType_3D:
        m_Calc = &Direction::calc3D;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        break;
    case PeraType_CalcNormal:
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Calc = nullptr;
        m_Flags = flags | DIRECTION_PERA_MASK;
        m_Pera.reset(new PeraCalculator_Normal());
        break;
    case PeraType_CalcHaveBackModel:
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Calc = nullptr;
        m_Flags = flags | DIRECTION_PERA_MASK;
        m_Pera.reset(new PeraCalculator_HaveBackModel());
        break;
    case PeraType_CalcNoFlip:
        m_Calc = nullptr;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Pera.reset(new PeraCalculator_NoFlip());
        break;
    case PeraType_PaperMode:
        m_Calc = nullptr;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Pera.reset(new PeraCalculator_PaperMode());
        break;
    case PeraType_Hammer:
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Calc = nullptr;
        m_Flags = flags | DIRECTION_PERA_MASK;
        m_Pera.reset(new PeraCalculator_Hammer());
        break;
    case PeraType_DotMode:
        m_Calc = nullptr;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Pera.reset(new PeraCalculator_DotMode());
        break;
    case PeraType_NoFlip_ForPeraDirCheck:
        m_Calc = nullptr;
        m_FlipScale = 1.0f;
        m_FlipDir = 1.0f;
        m_Pera.reset(new PeraCalculator_NoFlip_ForPeraDirCheck());
        break;
    }
    m_BaseFlipDir = m_FlipDir;
    m_BaseFlipScale = m_FlipScale;
    // A new calculator carries on the turn of the one it replaces.
    if (PeraCalculator* pera = m_Pera.get()) {
        if (prev != nullptr) {
            pera->m_Rest = prev->m_Rest;
            pera->m_CurrentSide = prev->m_CurrentSide;
            pera->m_TargetSide = prev->m_TargetSide;
            pera->m_First = prev->m_First;
            pera->m_RotY = prev->m_RotY;
            pera->m_End = prev->m_End;
            pera->m_PrevDir = prev->m_PrevDir;
            pera->m_Side = prev->m_Side;
        }
    }
}

// FAKE: Direction::finishTurn out of line (chr::FinishPera). Inlined only at the link, after the
// native's handle lookup, its accesses keep the lookup's null path in front of them.
void FinishDirectionTurn(Direction& direction) {
    direction.finishTurn();
}

bool Direction::isPeraEnd() const {
    return isTurnEnd();
}

bool Direction::isLeft() const {
    if (PeraCalculator* pera = m_Pera.get()) {
        return pera->getSide() == 1 || pera->getSide() == 2;
    }
    if (!(m_Flags & DIRECTION_SIDE_FROM_ANGLE)) {
        return m_FlipScale * m_FlipDir > 0.0f;
    }
    return nn::util::SinEst(nn::util::DegreeToRadian(m_Angle)) < 0.0f;
}

bool Direction::isTargetLeft() const {
    if (PeraCalculator* pera = m_Pera.get()) {
        return static_cast<u32>(pera->m_TargetSide - 1) < 2;
    }
    bool turned = isTargetTurned();
    f32 side;
    if (m_Flags & DIRECTION_SIDE_FROM_ANGLE) {
        side = 1.0f;
    } else {
        side = !(nn::util::SinEst(nn::util::DegreeToRadian(m_TargetAngle)) >= 0.0f) ? 1.0f : -1.0f;
    }
    if (turned) {
        side = -side;
    }
    return side > 0.0f;
}

}  // namespace chr
}  // namespace wld

// The other members of the characters' parts that main keeps in this unit: the access state, the
// partner's timed effect, the talk animation, the NPC's view and area, the emotion balloon, the
// ride, the jump, the model loads and their containers.



namespace wld {
namespace chr {

namespace {

// The player's settings, through the world's field.
inline fld::player::PlayerParam* GetPlayerParam() {
    return g_Wld->m_FldManager->m_PlayerManager->m_Param.get();
}

// Marks the access entries of `chr` as ended.
inline void EndAccessEntries(Chr* chr) {
    for (fld::player::AccessEntry& entry : GetPlayerParam()->m_AccessList) {
        if (entry.chr == chr) {
            entry.ended = true;
        }
    }
}

// The animations of the model `chr` shows now.
inline gfx::ModelAnimSet* GetAnimSet(Chr* chr) {
    return chr->m_ModelLoads.m_Model->getObj()->m_AnimSet;
}

// Sets the blend alpha of channel `index` when an animation plays there.
inline void SetAnimeAlpha(Chr* chr, s32 index, f32 alpha) {
    // The object is indexed through data() in one expression (the table index loads first).
    gfx::ModelAnimSet* set = chr->m_ModelLoads.m_Model->m_Objs
                                 .data()[chr->m_ModelLoads.m_Model->m_CurrentObj]->obj->m_AnimSet;
    if (set->m_Anims[index] != nullptr) {
        set->m_Alphas[index] = alpha;
    }
}

// Removes the animation of channel `index` when one was played there.
inline void ClearAnime(Chr* chr, s32 index) {
    std::string& name = chr->m_ModelLoads.m_AnimeNames[index];
    if (!name.empty()) {
        name = "";
        chr->m_ModelLoads.m_Model->destroyAnime(index);
    }
}

// Whether the animation of channel `index` still plays.
inline bool IsAnimePlaying(Chr* chr, s32 index) {
    gfx::ModelAnimSet* set = chr->m_ModelLoads.m_Model->m_Objs
                                 .data()[chr->m_ModelLoads.m_Model->m_CurrentObj]->obj->m_AnimSet;
    gfx::ModelAnim* anim = set->m_Anims[index].get();
    return anim != nullptr && !anim->isEnd();
}

}  // namespace

// Makes `name` the motion of `chr` when it follows one and it differs (Chr::changeMotion without
// the test for animations; inlined into the Affect members).
inline void ChangeMotion(Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource != nullptr && std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) != 0) {
        chr->m_ModelLoads.m_MotionName = name;
        chr->m_ModelLoads.reload();
    }
}

// 0x7100501720
void Access::update(Chr* player) {
    if (balloonSubType == 0) {
        return;
    }
    bool disabled = state & (1u << (balloonSubType & 0x1f));
    if (field_8 != 1) {
        if (field_8 == 0 && !disabled && (chr->m_DrawFlags & DRAW_FLAG_ACCESS) &&
            GetPlayerParam()->entryAccess(chr)) {
            field_48 = 0;
            field_8 = 1;
            offered = true;
        }
        return;
    }
    if (!disabled) {
        Chr* owner = chr;
        if (owner->m_DrawFlags & (DRAW_FLAG_HIDDEN | DRAW_FLAG_CULLED)) {
            offered = false;
            field_8 = 2;
            EndAccessEntries(owner);
            return;
        }
        if ((owner->m_DrawFlags & DRAW_FLAG_ACCESS) &&
            fld::player::g_Manager->m_Param->hasAccess(owner->m_Name)) {
            return;
        }
    }
    field_8 = 0;
    offered = false;
    EndAccessEntries(chr);
}

// The fade-in of the talk animation's channel (inlined into update).
inline void TalkAnim::fadeIn(f32 step, Chr* chr) {
    m_Frame += step;
    if (m_Frame >= m_ChangeFrame) {
        m_Frame = m_ChangeFrame;
    }
    f32 alpha = intplGetValue(m_Count, 0.0f, 1.0f, m_Frame, m_ChangeFrame);
    SetAnimeAlpha(chr, m_AlphaIndex, alpha);
    if (m_Frame == m_ChangeFrame) {
        m_FadeState = 2;
        SetAnimeAlpha(chr, m_AlphaIndex, 1.0f);
    }
}

// 0x7100501c40
void TalkAnim::update(f32 step, Chr* chr) {
    switch (m_Type) {
    case TYPE_WAIT:
        if (m_State != 1) {
            return;
        }
        if (IsAnimePlaying(chr, 0)) {
            return;
        }
        chr->changeAnime(m_Anime.c_str(), 0, 0.0f, false, false);
        break;
    case TYPE_ALPHA_WAIT:
        if (m_FadeState == 1) {
            fadeIn(step, chr);
        }
        if (m_State != 1) {
            return;
        }
        if (IsAnimePlaying(chr, m_AlphaIndex)) {
            return;
        }
        chr->changeAnime(m_Anime.c_str(), 0, 0.0f, false, false);
        SetAnimeAlpha(chr, 0, 0.0f);
        ClearAnime(chr, m_AlphaIndex);
        break;
    case TYPE_ALPHA:
        if (m_FadeState == 1) {
            fadeIn(step, chr);
        }
        if (m_State != 1) {
            return;
        }
        m_Frame += step;
        if (m_Frame >= m_ChangeFrame) {
            m_Frame = m_ChangeFrame;
        }
        {
            f32 alpha = intplGetValue(m_Count, 1.0f, 0.0f, m_Frame, m_ChangeFrame);
            SetAnimeAlpha(chr, m_AlphaIndex, alpha);
        }
        if (m_Frame == m_ChangeFrame) {
            m_State = 2;
            ClearAnime(chr, m_AlphaIndex);
        }
        return;
    default:
        return;
    }
    m_State = 2;
}

// 0x7100502158
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void TalkAnim::start(Chr* chr, const char* name) {
    if (m_FadeState != 0) {
        return;
    }
    m_FadeState = 1;
    if (m_Type == TYPE_ALPHA || m_Type == TYPE_ALPHA_WAIT) {
        chr->changeAnime(name, m_AlphaIndex, 0.0f, false, false);
        SetAnimeAlpha(chr, m_AlphaIndex, 0.0f);
        m_Frame = 0.0f;
    } else if (m_Type == TYPE_WAIT) {
        chr->changeAnime(name, 0, 0.0f, false, false);
    }
    m_State = 0;
}

// 0x7100502238
void TalkAnim::startLoop(Chr* chr, const char* name) {
    if (m_State != 0) {
        return;
    }
    switch (m_Type) {
    case TYPE_WAIT:
        if (GetAnimSet(chr)->m_Anims[0] != nullptr && chr->m_ModelLoads.m_AnimeNames[0] == name) {
            m_FadeState = 0;
            return;
        }
        m_Anime = name;
        break;
    case TYPE_ALPHA:
        chr->changeAnime(name, 0, 0.0f, false, false);
        m_Frame = 0.0f;
        break;
    case TYPE_ALPHA_WAIT:
        if (GetAnimSet(chr)->m_Anims[m_AlphaIndex] == nullptr) {
            m_FadeState = 0;
            return;
        }
        m_Anime = name;
        m_Frame = 0.0f;
        break;
    default:
        m_FadeState = 0;
        return;
    }
    m_State = 1;
    m_FadeState = 0;
}

// 0x71005023a4
void TalkAnim::cancel(Chr* chr) {
    if (m_FadeState != 0 || m_State != 0) {
        s32 index = m_AlphaIndex;
        if (GetAnimSet(chr)->m_Anims[index] != nullptr) {
            ClearAnime(chr, index);
        }
    }
    if ((m_Type == TYPE_WAIT || m_Type == TYPE_ALPHA_WAIT) && m_State == 1) {
        chr->changeAnime(m_Anime.c_str(), 0, 0.0f, false, false);
    }
    m_State = 0;
    m_FadeState = 0;
}

// 0x7100503214
void EmotionBalloon::start(f32 frame, s32 type, EmotionBalloonViewType view, bool deferred) {
    if (m_Effect.isValid()) {
        eft::g_Manager->killEffect(m_Effect.m_Effect);
        m_Effect.m_Effect = nullptr;
    }
    std::string label;
    if (type == EMOTION_BALLOON_BIKKURI) {
        switch (view) {
        case EMOTION_BALLOON_VIEW_UPSIDE_DOWN:
            label = "Eff_CMN_FLD_Fukidashi_Surprised_02";
            break;
        case EMOTION_BALLOON_VIEW_DEFERRED:
            label = "Eff_CMN_FLD_Fukidashi_Surprised_03";
            break;
        case EMOTION_BALLOON_VIEW_FRONT:
            label = "Eff_CMN_FLD_Fukidashi_Surprised_Front";
            break;
        default:
            label = "Eff_CMN_FLD_Fukidashi_Surprised";
            break;
        }
    } else if (type == EMOTION_BALLOON_HATENA) {
        label = view == EMOTION_BALLOON_VIEW_UPSIDE_DOWN ? "Eff_CMN_FLD_Fukidashi_Question_02"
                                                         : "Eff_CMN_FLD_Fukidashi_Question";
    }
    // The handle's 0x14 bytes copied as two words and the id word, so &m_Effect is not kept in a
    // register for a memcpy (main addresses every access from this).
    eft::Handle effect = eft::g_Manager->entry(label.c_str());
    u64* dst = reinterpret_cast<u64*>(&m_Effect);
    const u64* src = reinterpret_cast<const u64*>(&effect);
    dst[0] = src[0];
    dst[1] = src[1];
    reinterpret_cast<u32*>(dst)[4] = reinterpret_cast<const u32*>(src)[4];
    // FAKE: FAKE_CLOBBER: main reads m_Effect's effect back after the copy.
    FAKE_CLOBBER();
    m_Effect.m_Effect->m_GroupId = "OffscreenCaptureHide";
    m_Frame = frame;
    m_Deferred = deferred;
    m_Elapsed = 0;
}

// Main has no copy out of line: DirectEmotionBalloonCtrl (script/chr_7.cpp) inlines it at link
// time, and calls setWorldMatrix because that is one import further away.
void EmotionBalloon::setAngle(f32 angle) {
    math::Mtx43 mtx;
    mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(angle + 360.0f), 0.0f));
    eft::Effect* effect = m_Effect.m_Effect;
    mtx._m.val[3] = effect->m_Emitters[0]->m_Translate->m_Vec;
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        if (eft::Emitter* emitter = effect->getEmitter(i)) {
            emitter->setWorldMatrix(mtx);
        }
    }
}

// Counts the balloon's time and kills its effect once it is up (Chr::updateShadow
// takes it from this unit at the link; provisional name).
void UpdateEmotionBalloon(EmotionBalloon* balloon) {
    if (balloon->m_Effect.isValid() && !balloon->m_Deferred) {
        balloon->m_Elapsed += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (balloon->m_Frame < balloon->m_Elapsed) {
            if (balloon->m_Effect.isValid()) {
                eft::g_Manager->killEffect(balloon->m_Effect.m_Effect);
                balloon->m_Effect.m_Effect = nullptr;
            }
        }
    }
}

}  // namespace chr

namespace fld {
namespace party {

// 0x71005018ac
Affect::Affect() : m_Type(0), m_BaseType(0), m_Disabled(false), m_Frames(-1), m_Work() {
    for (std::string& motion : m_Motions) {
        motion = "";
    }
}

// 0x710050196c
void Affect::start(chr::Chr* owner, s32 type, s32 frames) {
    if (m_Disabled) {
        return;
    }
    const std::string& motion = m_Motions[static_cast<u32>(type)];
    if (motion == "") {
        return;
    }
    m_Type = type;
    chr::ChangeMotion(owner, motion.c_str());
    m_Frames = frames;
}

// 0x7100501a58
void Affect::update(chr::Chr* owner) {
    if (m_Disabled || m_Frames == -1 || --m_Frames != 0) {
        return;
    }
    u32 type = m_BaseType;
    const std::string& motion = m_Motions[static_cast<u32>(type)];
    if (motion == "") {
        return;
    }
    m_Type = type;
    chr::ChangeMotion(owner, motion.c_str());
    m_Frames = -1;
}

// 0x7100501b54
void Affect::stop(chr::Chr* owner) {
    if (m_Disabled || m_Frames != -1) {
        return;
    }
    u32 type = m_BaseType;
    const std::string& motion = m_Motions[static_cast<u32>(type)];
    if (motion == "") {
        return;
    }
    m_Type = type;
    chr::ChangeMotion(owner, motion.c_str());
    m_Frames = -1;
}

}  // namespace party

namespace npc {

// 0x7100502580
f32 CalcViewAngle(const chr::Chr* npc, const chr::Chr* target, bool useDir) {
    f32 dir = useDir ? npc->m_Dir : npc->m_Direction.m_Angle;
    if (dir < -180.0f) {
        dir += 360.0f;
    }
    f32 dx = target->m_Position.get_x() - npc->m_Position.get_x();
    f32 dz = target->m_Position.get_z() - npc->m_Position.get_z();
    f32 angle = nn::util::Atan2Est(dx, -dz);
    if (dir > 180.0f) {
        dir -= 360.0f;
    }
    f32 diff = nn::util::RadianToDegree(angle) - dir;
    if (diff < -180.0f) {
        diff += 360.0f;
    }
    if (diff > 180.0f) {
        diff -= 360.0f;
    }
    return std::fabs(diff);
}

// 0x71005024cc
bool IsInsideView(NpcView view, const chr::Chr* npc, const chr::Chr* target) {
    math::Vec3 diff = target->m_Position - npc->m_Position;
    if (view.top != 0.0f || view.bottom != 0.0f) {
        if (!(view.bottom < diff.get_y() && diff.get_y() < view.top)) {
            return false;
        }
    }
    if (!(CalcViewAngle(npc, target, view.useDir) <= view.angle * 0.5f)) {
        return false;
    }
    return diff.LengthSquared() <= view.dist * view.dist;
}

// The origin the view's lines are drawn from (the draw calls are compiled out).
static inline const math::Vec3& ViewOrigin() {
    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    return s_Zero;
}

// 0x71005029dc
// The view's fan in the debug build; the release build keeps the colours and the
// segment matrices without drawing them.
void DrawView(const NpcView& view, const chr::Chr* npc, f32 r, f32 g, f32 b) {
    f32 angle = view.angle;
    f32 segments = (angle + 4.0f) / 5.0f;
    f32 bottom = view.bottom;
    f32 top = view.top;
    math::Vec3 pos = npc->m_Position;
    if (top == 0.0f && bottom == 0.0f) {
        top = 0.5f;
        bottom = -0.5f;
    }
    static_cast<void>(ViewOrigin());
    s32 count = static_cast<s32>(segments);
    f32 step = angle / static_cast<f32>(count);
    // Radians per degree, read once ahead of the loop.
    f32 toRadian = nn::util::DegreeToRadian(1.0f);
    dbg::g_DrawManager->m_Style->m_Color = math::Vec4(r, g, b, 0.3f);
    math::Mtx43 mtx = math::Mtx43::Identity();
    for (s32 i = 0; i < count; i++) {
        math::Vec3 center = pos;
        if (bottom != top) {
            center += math::Vec3(0.0f, top, 0.0f);
        } else {
            center += math::Vec3(0.0f, bottom, 0.0f);
        }
        // The flag and both angles are read before the select (the back end selects the address).
        bool useDir = view.useDir;
        f32 modelDir = npc->m_Direction.m_Angle;
        f32 paramDir = npc->m_Dir;
        f32 dir = useDir ? paramDir : modelDir;
        f32 base = (90.0f - dir) + view.angle * -0.5f;
        mtx.SetRotate(math::Vec3(0.0f, toRadian * (step * static_cast<f32>(i) + base), 0.0f));
        mtx.set_axis_w(center);
    }
    dbg::g_DrawManager->m_Style->m_Color = math::Vec4(1.0f, 1.0f, 1.0f, 0.8f);
    for (s32 i = 0; i <= count; i++) {
        if (i == 0 || i == count) {
            static_cast<void>(ViewOrigin());
        }
    }
}

// 0x7100502d98
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) bool IsInsideArea(NpcArea area, const chr::Chr* chr) {
    if (area.size.x == 0.0f && area.size.z == 0.0f) {
        return false;
    }
    math::Vec3 diff(chr->m_Position.get_x() - area.center.x,
                    chr->m_Position.get_y() - area.center.y,
                    chr->m_Position.get_z() - area.center.z);
    if (area.rot != 0.0f) {
        math::Mtx43 mtx = math::Mtx43::Identity();
        mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(-area.rot), 0.0f));
        diff = mtx.Transform(diff);
    }
    // A zero height leaves the area unbounded in y.
    bool flat = area.size.y == 0.0f;
    bool outX = !(-area.size.x <= diff.get_x()) | !(diff.get_x() <= area.size.x);
    if (flat ? outX : outX || !(-area.size.y <= diff.get_y() && diff.get_y() <= area.size.y)) {
        return false;
    }
    return -area.size.z <= diff.get_z() && diff.get_z() <= area.size.z;
}

// The area's box in the debug build; the release build keeps the colour and the
// box matrix without drawing it.
// 0x7100502f84
void DrawArea(f32 r, f32 g, f32 b, const NpcArea& area) {
    math::Mtx43 mtx = math::Mtx43::Identity();
    mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(area.rot), 0.0f));
    mtx.set_axis_w(math::Vec3(area.center.x, area.center.y, area.center.z));
    dbg::g_DrawManager->m_Style->m_Color = math::Vec4(r, g, b, 0.8f);
    // Each of the box's edges takes the identity matrix once more.
    for (s32 i = 0; i < 4; i++) {
        static_cast<void>(math::Mtx43::Identity());
    }
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

namespace wld {
namespace chr {

// 0x7100503388
Ride::Ride()
    : model(nullptr), unit(nullptr), boneIndex(-1), ignoreVisible(false), keepHitMap(false),
      keepFollowFlag(true), keepRelative(false), relativeFirst(false), moveOnly(false),
      boneLocal(false), field_7b(false), field_7c(false), localMtx(math::Mtx43::Identity()),
      mtx(math::Mtx43::Identity()), flipMtx(math::Mtx43::Identity()) {
    locator[0] = '\0';
    locatorMtx = nullptr;
    flipDir = 1.0f;
    flipScale = 1.0f;
}

// 0x7100503e90
void Ride::detach() {
    if (Chr* ridden = chr.get()) {
        ridden->m_Ridden = false;
    }
    *this = Ride();
}

// The matrix the rider follows on `ridden`: its bone `boneIndex` (world, or local with
// boneLocal), or the model's world matrix without a bone. Null for a bone past the skeleton.
inline const nn::util::MatrixRowMajor4x3fType* Ride::getFollowMtx(base::Model* rideModel) {
    if (boneIndex >= 0) {
        // Main reloads model->obj->locators inside each arm (no common load above the boneLocal
        // test): the boneLocal arm starts with `local`'s lifetime, which stops SimplifyCFG from
        // hoisting the shared loads.
        if (boneLocal) {
            nn::util::MatrixRowMajor4x3fType local;
            if (const nn::util::MatrixRowMajor4x3fType* bone =
                    rideModel->getObj()->m_Locators->getBoneLocalMatrix(&local, boneIndex)) {
                boneMtx._m.val[0] = bone->_m.val[0];
                boneMtx._m.val[1] = bone->_m.val[1];
                boneMtx._m.val[2] = bone->_m.val[2];
                boneMtx._m.val[3] = bone->_m.val[3];
                return &boneMtx;
            }
        } else {
            const nn::g3d::SkeletonObj* skeleton = rideModel->getObj()->m_Locators->m_Skeleton;
            if (boneIndex < skeleton->GetBoneCount()) {
                return &skeleton->GetWorldMtxArray()[boneIndex];
            }
            return nullptr;
        }
    }
    return &rideModel->getSrt().m_WorldMatrix;
}

// FAKE: always_inline + flatten wrapper so the Identity() calls inline in Ride::attach as in main (main calls
// math::Mtx43::Identity() out of line only in btl Effect::update; clang keeps calls here otherwise).
__attribute__((always_inline, flatten)) static inline const math::Mtx43& RideIdentity() {
    return math::Mtx43::Identity();
}

// The model's render unit shown now, or null.
// FAKE: a helper: main keeps the null paths of the handle lookup before it, which clang drops when
// the member reads are written in Ride::attach itself.
static inline base::ModelUnit* GetCurrentUnit(const base::Model* model) {
    return model->m_Objs.empty() ? nullptr : model->m_Objs[model->m_CurrentObj];
}

// nn::util::neon::MatrixInverse4x3 with its steps in the order Ride::attach's inlined copy has them
// (as gfx/lct/locator.cpp's).
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: __builtin_annotation: rank r0 and r2_yzxw late so Reassociate keeps (r1_zxyw * r0) *
    // r2_yzxw, without an asm that would hold back the transpose's zips.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: the annotation hides `vgetq_lane_u64(r2Bits, 1)` from the optimiser.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2Ranked));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

// 0x71005035dc
bool Ride::attach(const ChrHandle& target, const RideRequest& request) {
    detach();
    Chr* ridden = target.get();
    if (ridden == nullptr) {
        return false;
    }
    // The request is read before the ridden character is marked (only ignoreVisible later).
    const char* name = request.param.locator;
    bool keep = request.param.keepRelative;
    bool ignoreHit = request.param.ignoreHit;
    bool local = request.param.boneLocal;
    math::Vec3 pos = request.pos;
    const math::Mtx43* relative = request.relative;
    ridden->m_Ridden = true;
    chr.assign(target.get());
    model = ridden->m_ModelLoads.m_Model.get();
    unit = GetCurrentUnit(model);
    if (name == nullptr || name[0] == '\0') {
        locator[0] = '\0';
        boneIndex = -1;
    } else {
        std::strncpy(locator, name, sizeof(locator) - 1);
        locator[sizeof(locator) - 1] = '\0';
        boneIndex = model->getObj()->m_Locators->findBoneIndex(name);
        if (boneIndex < 0) {
            detach();
            return false;
        }
    }
    keepRelative = keep;
    relativeFirst = request.param.ignoreVisible;
    moveOnly = ignoreHit;
    boneLocal = local;
    if (!keep) {
        if (locator[0] != '\0') {
            ridden->updateAttached();
        } else {
            ridden->updateShadow();
        }
        return true;
    }
    // FAKE: declared before the locator's test: main reads locator[0] again here.
    math::Mtx43 base;
    const nn::util::MatrixRowMajor4x3fType* follow;
    if (locator[0] == '\0') {
        ridden->updateShadow();
        follow = &ridden->m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
    } else {
        ridden->updateAttached();
        base::Model* rideModel = ridden->m_ModelLoads.m_Model.get();
        if (boneIndex < 0) {
            follow = &rideModel->getSrt().m_WorldMatrix;
        } else if (boneLocal) {
            nn::util::MatrixRowMajor4x3fType boneLocalMtx;
            const nn::util::MatrixRowMajor4x3fType* bone =
                rideModel->getObj()->m_Locators->getBoneLocalMatrix(&boneLocalMtx, boneIndex);
            if (bone == nullptr) {
                follow = &rideModel->getSrt().m_WorldMatrix;
            } else {
                boneMtx._m.val[0] = bone->_m.val[0];
                boneMtx._m.val[1] = bone->_m.val[1];
                boneMtx._m.val[2] = bone->_m.val[2];
                boneMtx._m.val[3] = bone->_m.val[3];
                follow = &boneMtx;
            }
        } else {
            follow = &rideModel->getObj()->m_Locators->m_Skeleton->GetWorldMtxArray()[boneIndex];
        }
    }
    base = math::Mtx43(follow->_m);
    // FIXME: main tests 0x78 (relativeFirst, FollowParam+0x9) here for the position-only placement,
    // which the names of 0x78 and 0x79 do not fit.
    if (relativeFirst) {
        if (relative != nullptr) {
            pos = math::Mtx43(*relative).get_axis_w();
        }
        relativeMtx.set_axis_w(pos - base.get_axis_w());
        return true;
    }
    // The flip of a model with a back face is taken out of the followed matrix first.
    ridden = target.operator->();
    if (ridden->m_ModelLoads.m_ModelKind == 1) {
        f32 scale = ridden->m_ImageFlip ? -ridden->m_Direction.m_FlipScale : ridden->m_Direction.m_FlipScale;
        f32 dir = ridden->m_Direction.m_FlipDir;
        flipDir = dir;
        f32 flipVal = scale * dir;
        f32 flipped = dir * flipVal;
        flipScale = flipped;
        math::Mtx43 scaleMtx = RideIdentity();
        math::Mtx43 flip = RideIdentity();
        if (dir < 0.0f) {
            flip.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(180.0f), 0.0f));
        }
        if (flipVal < 0.0f) {
            flipScale = -flipped;
        }
        scaleMtx.SetScale(math::Vec3(flipDir, 1.0f, flipScale));
        base = flip * scaleMtx * base;
    }
    // The rider's placement relative to what it follows: its own world matrix (request.relative, or its
    // model's when none is given) times the inverse of the followed matrix.
    base._m = MatrixInverse4x3Local(base._m);
    if (relative != nullptr) {
        relativeMtx = base * math::Mtx43(*relative);
    } else {
        math::Mtx43 world = RideIdentity();
        world.set_axis_w(pos);
        // FAKE: the position is stored first, so its store is not shared with the position-only
        // arm's, as in main.
        const math::Mtx43 placed = world * base;
        relativeMtx.set_axis_w(placed.get_axis_w());
        relativeMtx.set_axis_x(placed.get_axis_x());
        relativeMtx.set_axis_y(placed.get_axis_y());
        relativeMtx.set_axis_z(placed.get_axis_z());
    }
    return true;
}

// 0x7100504174
bool Ride::isFlipped() const {
    Chr* ridden = chr.get();
    if (ridden != nullptr && ridden->m_ModelLoads.m_ModelKind == 1) {
        return true;
    }
    return false;
}

// 0x71005041cc
void Ride::update() {
    locatorMtx = nullptr;
    Chr* ridden = chr.get();
    if (ridden == nullptr) {
        return;
    }
    bool show;
    if (!ignoreVisible) {
        show = ridden->isVisible() && ridden->isHouseOut() && !ridden->m_DistanceHidden;
    } else {
        show = true;
    }
    const nn::util::MatrixRowMajor4x3fType* follow;
    if (locator[0] == '\0') {
        ridden->updateFollowChain();
        base::Model* rideModel = ridden->m_ModelLoads.m_Model.get();
        if (boneIndex >= 0) {
            follow = getFollowMtx(rideModel);
        } else {
            follow = &rideModel->getSrt().m_WorldMatrix;
        }
    } else {
        base::Model* rideModel = ridden->m_ModelLoads.m_Model.get();
        // Compared as the handle's object: main keeps that pointer apart from the model's.
        gfx::HandlePtr* rideObject = rideModel;
        base::ModelUnit* rideUnit = rideModel == nullptr || rideModel->m_Objs.empty()
                                  ? nullptr
                                  : rideModel->m_Objs[rideModel->m_CurrentObj];
        if (model != rideObject || rideUnit != unit) {
            // The model changed: look the locator's bone up again.
            model = rideModel;
            unit = rideUnit;
            boneIndex = rideModel->getObj()->m_Locators->findBoneIndex(locator);
        }
        if (boneIndex < 0) {
            follow = nullptr;
        } else {
            ridden->updateFollowChain();
            follow = getFollowMtx(rideModel);
            if (!ignoreVisible && show) {
                show = rideModel->getObj()->m_Locators->isBoneVisible(boneIndex, true);
            }
        }
    }
    f32 scale = ridden->m_ImageFlip ? -ridden->m_Direction.m_FlipScale : ridden->m_Direction.m_FlipScale;
    f32 dir = ridden->m_Direction.m_FlipDir;
    flipDir = dir;
    f32 flipVal = scale * dir;
    flipScale = dir * flipVal;
    math::Mtx43 scaleMtx = math::Mtx43::Identity();
    math::Mtx43 rot = math::Mtx43::Identity();
    if (dir < 0.0f) {
        rot.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(180.0f), 0.0f));
    }
    if (flipVal < 0.0f) {
        // Negated from the values computed above (main's `fneg s0, s8` / `fneg s1, s9`), not
        // reloaded from the members.
        flipDir = -dir;
        flipScale = -(dir * flipVal);
    }
    scaleMtx.SetScale(math::Vec3(flipDir, 1.0f, flipScale));
    flipMtx = rot * scaleMtx;
    locatorMtx = follow;
    if (keepFollowFlag != show) {
        keepFollowFlag = show;
    }
}

// 0x7100504718
const math::Mtx43& Ride::getMtx() {
    math::Mtx43& out = mtx;
    if (locatorMtx == nullptr) {
        return out;
    }
    if (keepRelative) {
        math::Mtx43 local = localMtx;
        math::Mtx43 rel = relativeMtx;
        if (!relativeFirst) {
            out = local * rel;
            out = out * math::Mtx43(locatorMtx->_m);
        } else {
            out = rel * local;
            math::Mtx43 move = math::Mtx43::Identity();
            move.set_axis_w(math::Mtx43(locatorMtx->_m).get_axis_w());
            out = move * out;
        }
    } else {
        out = localMtx * math::Mtx43(locatorMtx->_m);
    }
    return out;
}

// Places the rider's model on what it follows.
// 0x710050494c
void Ride::apply() {
    if (chr.get() == nullptr) {
        return;
    }
    update();
    const math::Mtx43* follow = &getMtx();
    Rider* rider = static_cast<Rider*>(this);
    if (!moveOnly) {
        bool local = boneLocal;
        RiderSrt* srt = rider->riderSrt;
        if (!local) {
            srt->applyFlags[3] = false;
            srt->applyFlags[1] = true;
            srt->applyFlags[2] = false;
        } else {
            srt->applyFlags[0] = true;
        }
        rider->riderSrt->keepMatrix = true;
        reinterpret_cast<gfx::Srt*>(rider->riderSrt)
            ->setWorldMatrix(*reinterpret_cast<const nn::util::MatrixRowMajor4x3fType*>(follow));
    } else {
        math::Vec3 pos = follow->get_axis_w();
        if (!boneLocal) {
            RiderSrt* srt = rider->riderSrt;
            srt->applyFlags[1] = false;
            srt->applyFlags[2] = true;
            srt->applyFlags[3] = false;
        }
        gfx::SrtOrderVec3* translate = rider->riderSrt->translateOrder;
        translate->setX(pos.get_x());
        translate->setY(pos.get_y());
        translate->setZ(pos.get_z());
    }
}

// Whether the character carries any rider.
// 0x7100504b84
bool RiderScope::hasRiders() const {
    for (Ride* rider : owner->m_Riders) {
        if (rider != nullptr) {
            return true;
        }
    }
    return false;
}

// Places every rider of the character.
// 0x7100504c98
void RiderScope::updateRiders() {
    for (u32 i = 0; i < sizeof(chr->m_Riders) / sizeof(chr->m_Riders[0]); ++i) {
        if (chr->m_Riders[i] != nullptr) {
            chr->m_Riders[i]->apply();
        }
    }
}

// 0x7100504ebc: how far the jump rises this frame on top of `y`; `fixed` keeps the speed,
// `noRise` reports no rise.
f32 Jump::calcHeight(f32 y, Chr* chr, bool noRise, bool fixed) {
    const JumpData* data = this->data;
    bool slow = data->slow;
    f32 frames = chr->m_Owner->m_Clock->m_Frames;
    f32 count = slow ? frames + frames : frames;
    f32 rise = 0.0f;
    if (count > 0.0f) {
        f32 scale = this->scale;
        if (fixed) {
            do {
                count -= 1.0f;
                rise = scale * speed() + rise;
            } while (count > 0.0f);
        } else {
            f32 step = this->step;
            do {
                step += 1.0f;
                if ((static_cast<s32>(step) & 1) != 0) {
                    accel() = accelStep() + accel();
                    accelBase() = accel() + accelBase();
                    speed() = accelBase() + speed();
                }
                count -= 1.0f;
                rise += scale * speed();
            } while (count > 0.0f);
            this->step = step;
        }
    }
    if (slow) {
        rise *= 0.5f;
    }
    if (!falling) {
        f32 limit = chr->m_Owner->m_Clock->m_Frames * 0.5f * data->riseLimit;
        if (rise > limit) {
            rise = limit;
        }
        rise = noRise ? 0.0f : rise;
        if (rise < 0.0f) {
            // The peak: the fall starts from the data's fall parameters.
            rise = 0.0f;
            std::memcpy(params, data->fallParams, sizeof(params));
            this->step = 0.0f;
            falling = true;
        }
    } else {
        f32 limit = chr->m_Owner->m_Clock->m_Frames * 0.5f * data->hitObjParam;
        if (rise < limit) {
            return limit + y;
        }
    }
    // FAKE: hides y from the merge, so main's register for y (s4 against frames' s3) stays through the function.
    FAKE_VALUE_FP(y);
    return rise + y;
}

// Moves the jump on until its speed falls under `speed`.
// 0x7100504ffc
void Jump::skipTo(f32 target) {
    if (!falling) {
        speed() = (target * 30.0f) / 60.0f;
        return;
    }
    f32 current = speed();
    if (target < current) {
        f32 accelStep = this->accelStep();
        f32 step = this->step;
        do {
            step += 1.0f;
            if ((static_cast<s32>(step) & 1) != 0) {
                f32 accel = this->accel();
                this->accel() = accelStep + accel;
                f32 add = accelStep + accel + accelBase();
                current += add;
                speed() = current;
                accelBase() = add;
            }
        } while (target < current);
        this->step = step;
    }
}

}  // namespace chr
}  // namespace wld

// The model loads. FIXME: ModelCtrl spans Chr 0x740 to 0x8a0 (0x160 bytes) in main, and the
// members Chr declares from 0x7d0 to 0x888 (m_Model to m_MotionName) are its members; the
// functions below use the names of include/wld/chr/chr.h's ModelCtrl comment.

namespace wld {
namespace chr {

namespace {

// The animations of the render object shown now of `model`.
inline gfx::ModelAnimSet* GetObjAnimSet(base::Model* model) {
    return model->m_Objs.data()[model->m_CurrentObj]->obj->m_AnimSet;
}

// Whether `name` is the animation `motion` names (an empty one matches an empty motion).
inline bool SameName(const std::string& name, std::string_view other) {
    return name.size() == other.size() &&
           (other.empty() || std::memcmp(name.data(), other.data(), other.size()) == 0);
}

inline bool SameName(const char* name, std::string_view other) {
    size_t len = std::strlen(name);
    return len == other.size() &&
           (len == 0 || std::memcmp(name, other.data(), len) == 0);
}

}  // namespace

// 0x7100505070
ModelCtrl::ModelCtrl(gfx::SceneObj* scene)
    // The unmapped members at 0xf8 to 0x110 are cleared as well.
    : m_Variants(), m_Variant(0), m_Model(), m_ModelKind(0), m_Scene(nullptr), m_ModelStyle(0), m_Flat(false),
      m_AnimeNames(16), m_LightAnimeNames(2), m_UnkF8(), m_MotionSource(nullptr), m_ObjIndices(),
      m_MotionName(), m_Motions() {
    m_Set.reset(new ModelSet());
    if (scene != nullptr) {
        m_Scene = scene;
        // FAKE: keeps SimplifyCFG from sinking the two m_Scene stores into one.
        FAKE_BARRIER();
    } else {
        m_Scene = g_Wld->m_GfxObj->getSceneObj();
    }
}

// 0x71005051d4
ModelCtrl::~ModelCtrl() {
    if (base::Model* model = m_Model.get()) {
        for (s64 i = 0; static_cast<s32>(i) < static_cast<s32>(model->m_Objs.size()); i++) {
            model->m_CurrentObj = i;
            // main tests the list for emptiness and the unit, not the unit's object.
            if (!model->m_Objs.empty()) {
                if (base::ModelUnit* unit = model->m_Objs[i]) {
                    gfx::models::DefaultObj* obj = unit->obj;
                    if (obj->m_LightAnim != nullptr && model->m_Scene->m_LightGroup != nullptr) {
                        model->m_Scene->m_LightGroup->removeLightAnim(obj);
                    }
                }
            }
        }
        m_Model->destroy();
        m_Model.reset();
    }
}

// The motions of the loads' data: for each, the animations of every model style, keyed by the
// names the motion asks for. Not static: main inlines it into setup only at the link, so setup's
// null check of m_MotionSource is not merged with the loads here.
void BuildMotions(ModelCtrl* loads) {
    loads->m_Motions = std::vector<ModelCtrl::Motion>();
    for (u32 i = 0; i < loads->m_MotionSource->motionCount; i++) {
        ModelCtrl::Motion motion;
        const ModelData::MotionData& source = loads->m_MotionSource->motions[i];
        for (u32 j = 0; j < source.styleCount; j++) {
            const ModelData::StyleAnimes& style = source.styles[j];
            for (u32 k = 0; k < style.modelCount; k++) {
                const ModelData::ModelAnimes& animes = style.models[k];
                for (u32 l = 0; l < animes.animeCount; l++) {
                    const ModelData::Anime& anime = animes.animes[l];
                    if (anime.key == nullptr) {
                        continue;
                    }
                    ModelCtrl::AnimeEntry entry;
                    entry.objIndex = loads->m_ObjIndices[animes.model];
                    entry.key = anime.key;
                    entry.name = anime.anime;
                    entry.style = style.style;
                    motion.styles[style.style].emplace_back(entry);
                }
            }
        }
        motion.name = loads->m_MotionSource->motions[i].name;
        loads->m_Motions.emplace_back(motion);
    }
}

// Loads the models of `data` (their files under each model's directory) and builds
// the motion table from its animation lists.
// 0x7100505a84
void ModelCtrl::setup(const ModelData* data, bool now, const char* textureSuffix, bool noLight,
                       const ModelFilter& filter) {
    m_MotionSource = data;
    if (data == nullptr) {
        return;
    }
    // The models, each under its directory; the render objects are numbered in load order.
    s32 loaded = 0;
    s32 count = data->modelCount;
    const ModelData::Model* models = data->models;
    for (s32 i = 0; i < count; i++) {
        ModelData::Model model = models[i];
        if (filter && !filter(model)) {
            continue;
        }
        m_ObjIndices[i] = loaded++;
        char modelPath[0x80] = {};
        std::snprintf(modelPath, sizeof(modelPath), "contents:/%s/%s.bfres", model.dir, model.name);
        // The caller's texture variant, else (or when it has none) the model's own.
        char texturePath[0x80] = {};
        if (textureSuffix != nullptr && model.texture != nullptr) {
            std::snprintf(texturePath, sizeof(texturePath), "contents:/%s/%s.%s.bntx", model.dir,
                          model.name, textureSuffix);
            if (!fs::g_Manager->exists(texturePath)) {
                std::snprintf(texturePath, sizeof(texturePath), "contents:/%s/%s.%s.bntx", model.dir,
                              model.name, model.texture);
            }
        } else if (model.texture != nullptr) {
            std::snprintf(texturePath, sizeof(texturePath), "contents:/%s/%s.%s.bntx", model.dir,
                          model.name, model.texture);
        }
        char lightPath[0x80] = {};
        if (!noLight) {
            std::snprintf(lightPath, sizeof(lightPath), "contents:/%s/%s.light.bfres", model.dir,
                          model.name);
            if (!fs::g_Manager->exists(lightPath)) {
                lightPath[0] = '\0';
            }
        }
        char extraPath[0x80] = {};
        m_Set->load(modelPath, texturePath, lightPath, extraPath, now);
    }
    if (m_MotionSource == nullptr) {
        return;
    }
    BuildMotions(this);
    if (!m_Motions.empty()) {
        m_MotionName = m_Motions[0].name;
    }
}

// The slot's resource is released and its handle emptied (the destructor's and the move
// assignment's first part).
static inline void ReleaseSlotHandle(res::ResHandle& handle) {
    if (handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(handle.get()));
        handle = res::ResHandle();
    }
}

// 0x7100509600 for ResTexture, 0x71005093c8 for ResModel, 0x71005094e4 for ResLight
// FAKE: noinline: main calls the three destructors out of line (from ModelCtrl's destructor,
// ModelSet::load and the texture map's node destroy).
template <>
__attribute__((noinline)) ResSlot<res::ResTexture>::~ResSlot() {
    if (handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(handle.get()));
        handle = res::ResHandle();
    }
}
// FAKE: noinline, so that it stays a call, as in main.
template <>
__attribute__((noinline)) ResSlot<res::ResModel>::~ResSlot() {
    if (handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(handle.get()));
        handle = res::ResHandle();
    }
}
// FAKE: noinline, so that it stays a call, as in main.
template <>
__attribute__((noinline)) ResSlot<res::ResLight>::~ResSlot() {
    if (handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(handle.get()));
        handle = res::ResHandle();
    }
}

// 0x710050989c
// FAKE: noinline: main calls it out of line from the move constructor of the texture slot.
template <>
__attribute__((noinline)) ResSlot<res::ResTexture>& ResSlot<res::ResTexture>::operator=(ResSlot&& other) {
    if (&other != this) {
        ReleaseSlotHandle(handle);
        handle = other.handle;
        name = other.name;
        loadNow = other.loadNow;
        other.handle.reset();
    }
    return *this;
}

// 0x71005092a8 for ResTexture (inline in ModelSet::load for the others)
template <class T>
ResSlot<T>::ResSlot(const char* path, bool now) : name(path) {
    res::ResHandle h;
    if (now) {
        h = res::g_ResManager->loadNow<T>(path);
    } else {
        h = res::g_ResManager->load<T>(path);
    }
    handle = h;
}

// FAKE: noinline: the texture's constructor is out of line in main.
template <>
__attribute__((noinline)) ResSlot<res::ResTexture>::ResSlot(const char* path, bool now) : name(path) {
    res::ResHandle h;
    if (now) {
        h = res::g_ResManager->loadNow<res::ResTexture>(path);
    } else {
        h = res::g_ResManager->load<res::ResTexture>(path);
    }
    handle = h;
}

// The slot's resource when the handle names a T. A slot is ready once it names one; a loaded
// file is set up first (ResCast).
template <class T>
static inline T* SlotResource(const res::ResHandle& handle) {
    res::Res* res = handle.get();
    if (res == nullptr || !res->getType()->isKindOf(res::GetResType<T>())) {
        return nullptr;
    }
    return static_cast<T*>(res);
}

// 0x7100509fa4
template <>
bool ResSlot<res::ResModel>::isReady() {
    res::ResModel* res = SlotResource<res::ResModel>(handle);
    if (res == nullptr) {
        return false;
    }
    if (res->isLoaded()) {
        nn::g3d::ResFile::ResCast(res->m_File->getData());
    }
    return true;
}

// 0x710050a0f8
template <>
bool ResSlot<res::ResTexture>::isReady() {
    res::ResTexture* res = SlotResource<res::ResTexture>(handle);
    if (res == nullptr) {
        return false;
    }
    if (res->isLoaded()) {
        nn::gfx::ResTextureFile::ResCast(res->m_File->getData());
    }
    return true;
}

// 0x710050a24c
template <>
bool ResSlot<res::ResLight>::isReady() {
    res::ResLight* res = SlotResource<res::ResLight>(handle);
    if (res != nullptr) {
        res->isLoaded();
        return true;
    }
    return false;
}


// The move constructor is inline in the files' constructor: the empty slot takes the other's
// handle and name, and leaves the other empty. The texture slot's goes through its assignment
// (0x710050989c).
template <class T>
ResSlot<T>::ResSlot(ResSlot&& other) {
    if (&other != this) {
        handle = other.handle;
        name = other.name;
        loadNow = other.loadNow;
        other.handle.reset();
    }
}

template <>
ResSlot<res::ResTexture>::ResSlot(ResSlot&& other) {
    *this = std::move(other);
}

// The same move with the test made by the files' move constructor.
template <class T>
ResSlot<T>::ResSlot(ResSlot&& other, bool isSelf) {
    if (!isSelf) {
        handle = other.handle;
        name = other.name;
        loadNow = other.loadNow;
        other.handle.reset();
    }
}

// Whether a files' move takes from itself (the light's and the extra model's test).
// FAKE: the annotated zero: main compares the two entries of vector's growth loop themselves; plain
// pointers fold to the loop's own pointers, one entry further.
static inline bool IsSameLoad(const ModelSet::Load* self, const ModelSet::Load* other) {
    return other + __builtin_annotation(0L, "fake") == self;
}

inline ModelSet::Load::Load(Load&& other) : Load(std::move(other), IsSameLoad(this, &other)) {}

inline ModelSet::Load::Load(Load&& other, bool isSelf)
    : model(std::move(other.model)),
      texture(std::move(other.texture)),
      light(std::move(other.light), isSelf),
      extra(std::move(other.extra), isSelf) {}

// 0x710050971c
ModelSet::Load::Load(ResSlot<res::ResModel>&& model, ResSlot<res::ResTexture>&& texture,
                     ResSlot<res::ResLight>&& light, ResSlot<res::ResModel>&& extra)
    : model(std::move(model)),
      texture(std::move(texture)),
      light(std::move(light)),
      extra(std::move(extra)) {}

// 0x7100506808
void ModelSet::load(const char* model, const char* texture, const char* light, const char* extra,
                    bool now) {
    bool hasTexture = texture != nullptr && texture[0] != '\0';
    bool hasLight = light != nullptr && light[0] != '\0';
    bool hasExtra = extra != nullptr && extra[0] != '\0';
    ResSlot<res::ResModel> modelRes(model, now);
    ResSlot<res::ResTexture> textureRes =
        hasTexture ? ResSlot<res::ResTexture>(texture, now) : ResSlot<res::ResTexture>();
    ResSlot<res::ResLight> lightRes =
        hasLight ? ResSlot<res::ResLight>(light, now) : ResSlot<res::ResLight>();
    ResSlot<res::ResModel> extraRes =
        hasExtra ? ResSlot<res::ResModel>(extra) : ResSlot<res::ResModel>();
    loads.emplace_back(std::move(modelRes), std::move(textureRes), std::move(lightRes),
                       std::move(extraRes));
}

// Loads one model `name` of `dir` with the texture and model variants given.
// 0x7100506f0c
void ModelCtrl::request(const char* dir, const char* name, bool now, bool noTexture,
                      const char* textureSuffix, const char* extraSuffix) {
    m_MotionSource = nullptr;
    char modelPath[0x80] = {};
    std::snprintf(modelPath, sizeof(modelPath), "contents:/%s/%s.bfres", dir, name);
    char texturePath[0x80] = {};
    if (textureSuffix != nullptr) {
        std::snprintf(texturePath, sizeof(texturePath), "contents:/%s/%s.%s.bntx", dir, name,
                      textureSuffix);
        if (!fs::g_Manager->exists(texturePath)) {
            texturePath[0] = '\0';
        }
    }
    char lightPath[0x80] = {};
    std::snprintf(lightPath, sizeof(lightPath), "contents:/%s/%s.light.bfres", dir, name);
    if (!fs::g_Manager->exists(lightPath) || noTexture) {
        lightPath[0] = '\0';
    }
    char extraPath[0x80] = {};
    if (extraSuffix != nullptr) {
        std::snprintf(extraPath, sizeof(extraPath), "contents:/%s/%s.%s.bfres", dir, name,
                      extraSuffix);
        if (!fs::g_Manager->exists(extraPath)) {
            extraPath[0] = '\0';
        }
    }
    m_Set->load(modelPath, texturePath, lightPath, extraPath, now);
}

// 0x71005070d0
bool ModelSet::isDone() const {
    for (const Load& load : loads) {
        if (!const_cast<Load&>(load).model.isReady()) {
            continue;
        }
        if (const_cast<Load&>(load).texture.isReady()) {
            res::Res* res = load.texture.handle.get();
            if (res != nullptr && !res->isLoaded()) {
                return false;
            }
        }
        if (const_cast<Load&>(load).light.isReady()) {
            res::Res* res = load.light.handle.get();
            if (res != nullptr && !res->isLoaded()) {
                return false;
            }
        }
        res::Res* res = load.model.handle.get();
        if (res != nullptr && !res->isLoaded()) {
            return false;
        }
    }
    return true;
}

// Copies the textures of the first load's extra model into the same-named
// textures of `model`'s render object, then lets the extra model go (gmap::state::Prepare).
// 0x7100507210
void ModelSet::copyExtraTextures(base::Model* model) {
    ResSlot<res::ResModel>& extra = loads.at(0).extra;
    res::Res* res = extra.handle.get();
    if (res == nullptr || !res->isLoaded() || !extra.loadNow) {
        return;
    }
    nn::g3d::ResFile* dstFile = model->getObj()->m_G3dFile;
    nn::g3d::ResFile* srcFile =
        nn::g3d::ResFile::ResCast(extra.handle.getAs<res::ResModel>()->m_File->getData());
    s32 dstCount = dstFile->GetExternalFileCount();
    for (s32 i = 0; i < dstCount; i++) {
        s32 srcCount = srcFile->GetExternalFileCount();
        for (s32 j = 0; j < srcCount; j++) {
            if (std::strcmp(dstFile->GetExternalFileDic()->GetKeyString(i),
                            srcFile->GetExternalFileDic()->GetKeyString(j)) == 0) {
                nn::gfx::ResTextureFile* dstTex =
                    nn::gfx::ResTextureFile::ResCast(dstFile->GetExternalFile(i)->pData);
                nn::gfx::ResTextureFile* srcTex =
                    nn::gfx::ResTextureFile::ResCast(srcFile->GetExternalFile(j)->pData);
                gfx::util::InitializeTextureFile(srcTex);
                gfx::util::CopyTextureMemory(dstTex, srcTex);
                gfx::util::FinalizeTextureFile(srcTex);
            }
        }
    }
    if (extra.handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(extra.handle.get()));
        extra.handle = res::ResHandle();
    }
}

namespace color {

// wld::chr::color's texture request (see color.h).
void RequestMarioTexture(ModelCtrl& loads, s32 index, const char* texture) {
    char path[0x80] = {};
    std::snprintf(path, sizeof(path), "contents:/%s/%s.bntx", "character/pera", texture);
    if (fs::g_Manager->exists(path)) {
        loads.m_Set->requestTexture(index, path, true);
    }
}

}  // namespace color

// Asks for the texture `name` of render object `index` (chr::SetBadgeColor);
// applyTextures puts it on once it has loaded.
// 0x7100507450
void ModelSet::requestTexture(u32 index, std::string_view name, bool now) {
    std::string path(name);
    ResSlot<res::ResTexture> texture =
        !path.empty() ? ResSlot<res::ResTexture>(path.c_str(), now) : ResSlot<res::ResTexture>();
    textures[index] = std::move(texture);
}

// Puts the textures asked for on `model` once they have loaded.
// 0x71005076a8
void ModelSet::applyTextures(base::Model* model) {
    for (auto& entry : textures) {
        s32 index = entry.first;
        ResSlot<res::ResTexture>& slot = entry.second;
        if (!slot.isReady()) {
            continue;
        }
        res::Res* res = slot.handle.get();
        if (res != nullptr && !res->isLoaded()) {
            continue;
        }
        nn::gfx::ResTextureFile* texFile =
            nn::gfx::ResTextureFile::ResCast(res::GetAsTextureLocal(&slot.handle)->m_File->getData());
        base::ModelUnit* unit = model->m_Objs[static_cast<u32>(index)];
        nn::g3d::ModelObj* modelObj = &unit->obj->m_G3dModel;
        int materialCount = modelObj->GetMaterialCount();
        for (int i = 0; i < materialCount; i++) {
            nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
            for (int j = 0, textureCount = mat->GetResource()->GetTextureCount(); j < textureCount; j++) {
                mat->SetTexture(j, mat->GetResource()->GetTexture(j));
            }
        }
        // FAKE: block GVN LoadPRE from hoisting unit->obj out of the join block across the materialCount == 0 edge.
        if (materialCount != 0) {
            unit = model->m_Objs[static_cast<u32>(index)];
        }
        FAKE_VALUE(unit);
        unit->obj->setTextureFile(0, texFile);
        loads[index].texture = std::move(slot);
    }
    textures.clear();
}

// FAKE: forgets animation slot `index` of `ctrl` and destroys the model's animation there (the
// native chr::DestroyAnime): inlined only at the link after the native's handle lookup, its
// accesses keep the lookup's null path in front of them.
void DestroyModelAnime(ModelCtrl& ctrl, s32 index) {
    std::string& name = ctrl.m_AnimeNames[index];
    if (!name.empty()) {
        name = "";
        ctrl.m_Model->destroyAnime(index);
    }
}

// Takes the texture of render object `index` off.
// 0x7100507904
void ModelCtrl::resetTexture(u32 index) {
    ModelSet* set = m_Set.get();
    base::Model* model = static_cast<base::Model*>(util::GetHandleObject(m_Model));
    base::ModelUnit* unit = model->m_Objs[index];
    nn::g3d::ModelObj* modelObj = &unit->obj->m_G3dModel;
    int matCount = modelObj->GetMaterialCount();
    for (int i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
        const nn::g3d::ResMaterial* resMat = mat->GetResource();
        int texCount = resMat->GetTextureCount();
        for (int j = 0; j < texCount; j++) {
            mat->SetTexture(j, mat->GetResource()->GetTexture(j));
        }
    }
    // FAKE: block GVN LoadPRE from hoisting unit->obj out of the join block across the matCount == 0 edge.
    if (matCount != 0) {
        unit = model->m_Objs[index];
    }
    FAKE_VALUE(unit);
    unit->obj->setTextureFile(0, nullptr);
    set->loads[static_cast<s32>(index)].texture = ResSlot<res::ResTexture>();
}

// FAKE: an inline setter, so that `flip`'s bool conversion is made where it is used.
inline void SetPeraFlag(gfx::models::PeraChara* pera, bool flag) {
    if (pera->m_Flag != flag) {
        pera->m_FirstCalcFlags[0] = true;
    }
    pera->m_Flag = flag;
}

// Flips the paper model with the ride (Chr::applyRideMtx).
// 0x7100507ad8
void ModelCtrl::setFlip(bool flip) {
    if (m_ModelKind != 1) {
        return;
    }
    base::Model* model = m_Model.get();
    base::ModelUnit* const* objs = model->m_Objs.data();
    base::ModelUnit* unit = objs[model->m_CurrentObj];
    const std::type_info* type = reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
    bool isPera = *type == typeid(gfx::models::PeraChara);
    gfx::models::DefaultObj* obj = unit->obj;
    gfx::models::PeraChara* pera = isPera ? static_cast<gfx::models::PeraChara*>(obj) : nullptr;
    SetPeraFlag(pera, flip);
}

// 0x7100507b4c
void ModelCtrl::reload(bool) {
    for (size_t i = 0; m_AnimeNames.size() > i; i++) {
        std::string& name = m_AnimeNames[i];
        if (name == "") {
            m_Model->destroyAnime(i);
            continue;
        }
        gfx::ModelAnim* first = GetObjAnimSet(m_Model.get())->m_Anims[0].get();
        f32 frame;
        f32 speed;
        f32 end;
        if (first == nullptr) {
            frame = 0.0f;
            speed = 1.0f;
            end = 0.0f;
        } else {
            frame = first->m_FrameCtrl != nullptr ? first->m_FrameCtrl->m_Frame : 0.0f;
            speed = first->m_Speed;
            // FAKE: a value barrier on first: main reads m_FrameCtrl again for the end frame.
            FAKE_VALUE(first);
            end = first->m_FrameCtrl != nullptr ? first->m_FrameCtrl->m_EndFrame : 0.0f;
        }
        if (changeAnime(m_AnimeNames[i].c_str(), i, true, false) == 0) {
            f32 start = frame > end ? end : frame;
            m_Model->setAnimeFrame(start, i);
        }
        if (gfx::ModelAnim* anim = GetObjAnimSet(m_Model.get())->m_Anims[static_cast<s32>(i)].get()) {
            anim->m_Speed = speed;
        }
    }
}

// Makes `name` the motion; with `check`, nothing changes when it already is. The
// animations of every channel are removed. Whether the model follows motions.
// 0x7100507d68
bool ModelCtrl::setMotion(const char* name, bool check) {
    if (m_MotionSource == nullptr) {
        return false;
    }
    if (check && std::strcmp(m_MotionName.c_str(), name) == 0) {
        return false;
    }
    m_MotionName = name;
    for (size_t i = 0; m_AnimeNames.size() > i; i++) {
        std::string& anime = m_AnimeNames[i];
        if (!anime.empty()) {
            anime = "";
            m_Model->destroyAnime(i);
        }
    }
    return true;
}

// The number of animation channels (chr::ResizeCh, the battle set-ups).
// 0x7100507e78
void ModelCtrl::resizeCh(s32 count) {
    m_AnimeNames.resize(count);
    m_AnimeNames.shrink_to_fit();
    base::Model* model = m_Model.get();
    for (base::ModelUnit* unit : model->m_Objs) {
        unit->obj->m_AnimSet->setChannelCount(count);
    }
}

// The render object of the motion entry `anime` shown, switching to it (with every channel's
// animation removed but channel `index`) when another is shown.
inline void ModelCtrl::selectObj(const AnimeEntry* anime, s32 index) {
    if (static_cast<s32>(m_Model.get()->m_CurrentObj) ==
        anime->objIndex + m_Variants[m_Variant].objBase) {
        return;
    }
    ModelSet::Load& load =
        m_Set->loads.at(anime->objIndex + m_Variants[m_Variant].objBase);
    if (load.model.handle.get() == nullptr) {
        return;
    }
    m_Model.get()->destroyAllAnime();
    for (size_t i = 0; i < m_AnimeNames.size(); i++) {
        if (i != static_cast<size_t>(index)) {
            m_AnimeNames[i] = "";
        }
    }
    base::Model* model = m_Model.get();
    model->m_CurrentObj = anime->objIndex + m_Variants[m_Variant].objBase;
}

// Plays the animation `name` of the motion on channel `index`; 1 when it already
// plays and `force` is not set, else 0.
// 0x7100507f98
s32 ModelCtrl::changeAnime(const char* name, s32 index, bool force, u64 flags) {
    if (!force && m_AnimeNames[index] == name) {
        return 1;
    }
    m_AnimeNames[index] = name;
    const AnimeEntry* anime =
        findAnime(m_MotionName, m_ModelStyle, m_AnimeNames[index], true);
    if (anime != nullptr && !anime->name.empty()) {
        selectObj(anime, index);
        const char* playingName = base::GetAnimeNameOf(m_Model.get(), index);
        if (std::strcmp(playingName, anime->name.c_str()) == 0 &&
            m_ModelStyle != static_cast<u32>(anime->style)) {
            // The style changes along with the motion's animation (the odd styles).
            if (static_cast<u32>(m_ModelStyle) < 6 && ((1u << m_ModelStyle) & 0x2a) != 0) {
                m_ModelStyle = anime->style;
            }
            return 1;
        }
        // FAKE: main reloads slot.object from &slot.object after strcmp while reusing the serial check.
        util::HandlePtr** objPtr = &util::g_HandleSlots[m_Model.m_Type][m_Model.m_Index].object;
        FAKE_VALUE(objPtr);
        base::Model* obj = reinterpret_cast<base::Model*>(*objPtr);
        base::Model* model =
            util::g_HandleSlots[m_Model.m_Type][m_Model.m_Index].serial == m_Model.m_Serial
                ? obj
                : nullptr;
        model->changeAnime(anime->name.c_str(), index, static_cast<u32>(flags));
        if (static_cast<u32>(m_ModelStyle) < 6 && ((1u << m_ModelStyle) & 0x2a) != 0) {
            m_ModelStyle = anime->style;
        }
    } else {
        m_Model->changeAnime(name, index, static_cast<u32>(flags));
    }
    if (m_Flat) {
        setFlat(true);
    }
    return 0;
}

// 0x7100508570
const ModelCtrl::AnimeEntry* ModelCtrl::findAnime(std::string_view motion, s32 style,
                                                     std::string_view name, bool fallback) {
    auto it = m_Motions.begin();
    auto end = m_Motions.end();
    for (; it != end; ++it) {
        if (SameName(it->name, motion)) {
            break;
        }
    }
    if (it == end) {
        return nullptr;
    }
    u32 group = style;
    if (name.empty()) {
        if (!fallback) {
            const std::vector<AnimeEntry>& list = it->styles[group];
            auto b = list.begin();
            auto e = list.end();
            for (; b != e; ++b) {
                if (b->key.empty()) {
                    // FAKE: the annotation hides `&*e` from the optimiser.
                    const AnimeEntry* fake_e = reinterpret_cast<const AnimeEntry*>(
                        __builtin_annotation(reinterpret_cast<uintptr_t>(&*e), "fake"));
                    return (&*b != fake_e) ? &*b : nullptr;
                }
            }
            return nullptr;
        }
        for (;;) {
            u32 tried = group;
            const std::vector<AnimeEntry>& list = it->styles[group];
            auto b = list.begin();
            auto e = list.end();
            for (; b != e; ++b) {
                if (b->key.empty()) {
                    // FAKE: the annotation hides `&*e` from the optimiser.
                    const AnimeEntry* fake_e = reinterpret_cast<const AnimeEntry*>(
                        __builtin_annotation(reinterpret_cast<uintptr_t>(&*e), "fake"));
                    if (&*b != fake_e) {
                        return &*b;
                    }
                    break;
                }
            }
            if (tried == 0) {
                return nullptr;
            }
            group = 0;
        }
    } else {
        for (;;) {
            u32 tried = group;
            const std::vector<AnimeEntry>& list = it->styles[group];
            auto e = list.end();
            auto a = std::find_if(list.begin(), e, [&](const AnimeEntry& x) {
                return SameName(x.key, name);
            });
            if (a != e) {
                return &*a;
            }
            if (!fallback || tried == 0) {
                return nullptr;
            }
            group = 0;
        }
    }
}

// Turns the material animation of the model's "Pera" material on or off in every
// animation playing (chr::SetFlat).
// 0x7100508588
void ModelCtrl::setFlat(bool flat) {
    m_Flat = flat;
    gfx::models::DefaultObj* obj = m_Model->getObj();
    gfx::ModelAnimSet* animSet = obj->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(animSet->m_Anims.size()); i++) {
        if (animSet->getAnime(i) == nullptr) {
            continue;
        }
        gfx::ModelAnim* anim = animSet->m_Anims[i].get();
        if (!anim->m_SkeletalAnim.HasResource()) {
            continue;
        }
        nn::g3d::SkeletonObj* skel =
            static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton();
        const nn::g3d::ResDic* boneDic = skel->GetResource()->GetBoneDic();
        s32 boneIdx = boneDic != nullptr ? boneDic->FindIndex("Pera") : -1;
        for (u16 j = 0; j < skel->GetBoneCount(); j++) {
            if (skel->GetBoneArray()[j].GetParentIndex() == boneIdx) {
                anim->m_SkeletalAnim.SetBindFlag(skel->GetResource(), j,
                                                 static_cast<nn::g3d::SkeletalAnimObj::BindFlag>(flat));
            }
        }
    }
}

// The index of the model called `name` in `data`, or -1. No copy in main: SlitModelCtrl::update
// inlines it at the link (its own search loop is unswitched before that).
s32 FindModelIndex(const ModelData* data, std::string_view name) {
    for (u32 i = 0; i < static_cast<u32>(data->modelCount); i++) {
        if (name.empty() ? data->models[i].name[0] == '\0' : SameName(data->models[i].name, name)) {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

// Plays animation `name` of the render object `model` on channel `index`; 0 when
// played, 1 when it already plays on that object, 2 when there is no such object.
// 0x7100508794
s32 ModelCtrl::changeObjAnime(std::string_view model, std::string_view name, s32 index) {
    std::string anime(name);
    const char* animeStr = anime.c_str();
    if (m_AnimeNames[index] == animeStr) {
        u32 current = m_Model.get()->m_CurrentObj;
        const char* curName = m_MotionSource->models[current].name;
        size_t len = std::strlen(curName);
        // FAKE: a hidden copy of `len`, which keeps `len` live over the first length check.
        size_t cmpLen = len;
        FAKE_VALUE(cmpLen);
        // FAKE: the empty test is computed before the compare; the assume keeps it here.
        bool empty = len == 0;
        __builtin_assume(!empty || cmpLen == 0);
        if (len == model.size()) {
            if (empty || std::memcmp(curName, model.data(), cmpLen) == 0) {
                return 1;
            }
        }
    }
    m_AnimeNames[index] = animeStr;
    s32 obj = -1;
    for (size_t i = 0; i < static_cast<u32>(m_MotionSource->modelCount); i++) {
        if (model.empty() ? m_MotionSource->models[i].name[0] == '\0'
                          : SameName(m_MotionSource->models[i].name, model)) {
            // FAKE: hides the found index, so that it stays in its register.
            FAKE_VALUE(i);
            obj = i;
            break;
        }
    }
    if (obj == -1) {
        return 2;
    }
    if (static_cast<s32>(m_Model.get()->m_CurrentObj) != obj) {
        ModelSet::Load& load = m_Set->loads.at(obj);
        if (load.model.handle.get() != nullptr) {
            m_Model.get()->destroyAllAnime();
            for (size_t i = 0; i < m_AnimeNames.size(); i++) {
                if (i != static_cast<size_t>(index)) {
                    m_AnimeNames[i] = "";
                }
            }
            m_Model.get()->m_CurrentObj = obj;
        }
    }
    u32 idx = m_Model.m_Index;
    const ::util::HandleSlot* slots = ::util::g_HandleSlots[m_Model.m_Type];
    u64 serial = slots[idx].serial;
    // FAKE: a hidden copy of the slot index, which keeps the two reads of the slot apart.
    size_t objIdx = idx;
    FAKE_VALUE(objIdx);
    wld::base::Model* objPtr = reinterpret_cast<wld::base::Model*>(slots[objIdx].object);
    wld::base::Model* target = serial == m_Model.m_Serial ? objPtr : nullptr;
    FAKE_VALUE(target);
    target->changeAnime(animeStr, index, 0);
    if (m_Flat) {
        setFlat(true);
    }
    return 0;
}

// Whether playing `name` on channel `index` would switch the render object
// (Chr::changeAnime asks before it plays).
// 0x7100508b60
bool ModelCtrl::changesObj(const char* name, s32 index) {
    if (m_AnimeNames[index] == name) {
        return false;
    }
    s32 style = m_ModelStyle;
    const AnimeEntry* anime = findAnime(m_MotionName, style, name, true);
    if (anime == nullptr || anime->name.empty()) {
        return false;
    }
    s32 current = static_cast<s32>(m_Model->m_CurrentObj);
    s32 obj = anime->objIndex + m_Variants[m_Variant].objBase;
    if (current == obj) {
        return false;
    }
    if (m_Set->loads.at(obj).model.handle.get() == nullptr) {
        return false;
    }
    // FAKE: keeps main's branch to a `return true` block (a cset otherwise); no code.
    __builtin_assume(index >= 0);
    return true;
}

// 0x7100508ce0
bool ModelCtrl::hasAnime(const char* name, s32 style, bool fallback) {
    const AnimeEntry* anime = findAnime(m_MotionName, style, name, fallback);
    if (anime != nullptr && !anime->name.empty()) {
        return true;
    }
    // The slot array is read before the slot index (main's order of the two loads).
    base::Model* model = m_Model.get();
    base::ModelUnit* const* objs = model->m_Objs.data();
    return objs[model->m_CurrentObj]->obj->m_AnimSet->hasAnime(name);
}

// The motion entry of the current motion, or end (inlined into the style tests).
static inline std::vector<ModelCtrl::Motion>::const_iterator FindMotionIt(
    const std::vector<ModelCtrl::Motion>& motions, const std::string& name) {
    if (motions.empty()) {
        return motions.end();
    }
    for (auto it = motions.begin(); it != motions.end(); ++it) {
        if (it->name == name) {
            return it;
        }
    }
    return motions.end();
}

inline const ModelCtrl::Motion* ModelCtrl::findMotion() const {
    auto it = FindMotionIt(m_Motions, m_MotionName);
    return it != m_Motions.end() ? &*it : nullptr;
}

// 0x7100508dd0
bool ModelCtrl::hasBackModel() {
    auto it = FindMotionIt(m_Motions, m_MotionName);
    return it != m_Motions.end() && !it->styles[1].empty();
}

// 0x7100508ec8
bool ModelCtrl::hasNoBackModel() {
    auto it = FindMotionIt(m_Motions, m_MotionName);
    return it != m_Motions.end() && !it->styles[2].empty();
}

// 0x7100508fc0
bool ModelCtrl::hasAltModel() {
    auto it = FindMotionIt(m_Motions, m_MotionName);
    return it != m_Motions.end() && !it->styles[3].empty();
}

// 0x71005090b8
bool ModelCtrl::hasAltBackModels() {
    auto it = FindMotionIt(m_Motions, m_MotionName);
    return it != m_Motions.end() && !it->styles[4].empty() && !it->styles[5].empty();
}

// 0x71005091bc
bool ModelCtrl::hasMotion() {
    return FindMotionIt(m_Motions, m_MotionName) != m_Motions.end();
}

// Adds a render object for each load that has loaded to `model`, with its texture
// and its light animations.
// 0x710050a65c
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void ModelSet::build(base::Model* model, const char* name, s32 type, const s32& option) {
    for (auto it = loads.begin(); it != loads.end(); ++it) {
        s32 i = it - loads.begin();
        Load& load = *it;
        if (!load.model.isReady()) {
            continue;
        }
        Load& item = loads.at(i);
        if (item.texture.isReady()) {
            res::Res* res = item.texture.handle.get();
            if (res != nullptr && !res->isLoaded()) {
                continue;
            }
        }
        if (item.light.isReady()) {
            res::Res* res = item.light.handle.get();
            if (res != nullptr && !res->isLoaded()) {
                continue;
            }
        }
        res::Res* res = item.model.handle.get();
        if (res != nullptr && !res->isLoaded()) {
            continue;
        }
        model->addObj(name, load.model.handle.getAs<res::ResModel>(), type, option);
        if (load.texture.isReady()) {
            nn::gfx::ResTextureFile* texFile = nn::gfx::ResTextureFile::ResCast(
                res::GetAsTextureLocal(&load.texture.handle)->m_File->getData());
            model->m_CurrentObj = i;
            model->getObj()->setTextureFile(0, texFile);
        }
        if (load.light.isReady()) {
            model->m_CurrentObj = i;
            const res::ResHandle& lightHandle = load.light.handle;
            u32 lightIndex = lightHandle.m_Index;
            res::Res* lightRes = static_cast<res::Res*>(
                util::g_HandleSlots[lightHandle.m_Type][lightIndex].object);
            res::ResLight* light = lightRes->getType()->isKindOf(res::GetResType<res::ResLight>())
                                       ? static_cast<res::ResLight*>(lightRes)
                                       : nullptr;
            fs::LightResFile* lightFile = light->m_File;
            ++lightFile->m_RefCount;
            gfx::SceneObj* scene = model->m_Scene;
            gfx::models::DefaultObj* obj = model->getCurrentObj();
            if (gfx::LightGroup* lightGroup = scene->m_LightGroup) {
                lightGroup->addLightAnim(obj, reinterpret_cast<gfx::LightSetting*>(lightFile));
            }
        }
    }
    model->m_CurrentObj = 0;
}

// build() with the default option, for callers in other units.
// FAKE: invented out-of-line helper, not in main: the option temporary is 8 bytes aligned and only
// reaches the caller's frame when this body is inlined at the link.
void BuildModelSet(ModelSet* set, base::Model* model, const char* name, s32 type) {
    alignas(8) s32 option = 1;
    set->build(model, name, type, option);
}

}  // namespace chr
}  // namespace wld
