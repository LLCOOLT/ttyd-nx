// wld::chr::PeraCalculator and its derived classes (how a paper model turns toward the camera),
// with the members of wld::chr::Direction that use them.

#include "wld/chr/pera_calculator.h"

#include <cmath>

#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "wld/chr/chr.h"
#include "wld/fld/player/manager.h"

namespace wld {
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

PeraCalculator_HaveBackModel::~PeraCalculator_HaveBackModel() {}
PeraCalculator_Normal::~PeraCalculator_Normal() {}
PeraCalculator_NoFlip::~PeraCalculator_NoFlip() {}
PeraCalculator_PaperMode::~PeraCalculator_PaperMode() {}
PeraCalculator_Hammer::~PeraCalculator_Hammer() {}
PeraCalculator_DotMode::~PeraCalculator_DotMode() {}
PeraCalculator_NoFlip_ForPeraDirCheck::~PeraCalculator_NoFlip_ForPeraDirCheck() {}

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
    f32 margin = fld::player::g_Manager->m_HammerPeraMargin;
    f32 angle = WrapDeg(diff);
    s32 side;
    if (margin + 0.0f <= angle && angle < 80.0f) {
        side = 3;
    } else if (angle >= 80.0f && angle < 180.0f - margin) {
        side = 0;
    } else if (180.0f - margin <= angle && angle < margin + 180.0f) {
        side = 4;
    } else if (margin + 180.0f <= angle && angle < 280.0f) {
        side = 1;
    } else if (angle >= 280.0f && angle < 360.0f - margin) {
        side = 2;
    } else {
        side = 5;
    }
    m_CurrentSide = side;
    m_TargetSide = side;
    m_Rest = diff + HammerSideOffset(side);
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
        m_Side = m_CurrentSide;
    } else {
        m_RotY = 180.0f - rot;
        m_Side = HammerTurnedAwaySide(m_CurrentSide);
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

// Not matched: main turns the last two range tests of QuarterSide into selects for the target
// side and into one compare chain for the lean.
void PeraCalculator_HaveBackModel::calc(f32 camDir, f32 dir, f32, f32 correctAngle, f32 baseAngle,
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

u32 Direction::calcSide(f32 angle) const {
    if (m_Flags & DIRECTION_FIX_PERA_DIR) {
        return m_Side;
    }
    f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(angle));
    f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(angle));
    f32 limit = nn::util::CosEst(nn::util::DegreeToRadian(80.0f));
    return cos < limit ? (!(sin >= 0.0f) ? 1 : 0) : (!(sin >= 0.0f) ? 2 : 3);
}

void Direction::updateFlip() {
    f32 prev = m_FlipScale;
    u32 flags = m_Flags & ~DIRECTION_FLIP_MASK;
    if (m_Flags & DIRECTION_SIDE_FROM_ANGLE) {
        m_FlipScale = 1.0f;
        m_BaseFlipScale = 1.0f;
        if (prev != 1.0f) {
            m_Flags = flags | 1;
        }
    } else {
        f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(m_Angle));
        m_FlipScale = !(sin >= 0.0f) ? 1.0f : -1.0f;
        m_BaseFlipScale = !(nn::util::SinEst(nn::util::DegreeToRadian(m_TargetAngle)) >= 0.0f) ? 1.0f : -1.0f;
        if (prev == m_FlipScale) {
            return;
        }
        if (sin >= 0.0f) {
            m_Flags = flags | 2;
            return;
        }
        m_Flags = flags | 1;
    }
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

void Direction::update(f32 camDir, f32 dir, f32 viewAngle, Chr* chr, const math::Vec3& pos,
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
    for (;;) {
        m_FrameStep = !paused && m_FrameCount >= 2.0f ? 1.0f : 0.0f;
        if (m_Pera == nullptr) {
            // Not matched: main keeps pos in the lower of the two spill slots.
            (this->*m_Calc)(camDir, dir, viewAngle, pos, view, fix);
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
