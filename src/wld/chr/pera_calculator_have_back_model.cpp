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

// Which way the angle goes round from one side to another: 1 downward, -1 upward.
const s32 s_TurnDir[6][6] = {
    {0, 1, -1, -1, 1, -1}, {-1, 0, 1, 1, -1, 1}, {-1, -1, 0, 1, -1, 1},
    {1, 1, -1, 0, 1, -1},  {-1, 1, 1, -1, 0, -1}, {1, -1, -1, 1, 1, 0},
};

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

// The target angle of a flipping model at `angle` from the camera: its side's angle, leaning by
// m_CorrectAngle when the camera is far enough round.
inline f32 Direction::calcFlipTarget(f32 angle) const {
    u32 side = m_Side;
    if (m_Flags & DIRECTION_FREE_TARGET) {
        return angle;
    }
    f32 base = s_FlipSideAngle[side];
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
        f32 target = calcFlipTarget(angle);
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
        m_TargetAngle = calcFlipTarget(angle);
        finishTurn();
    } else {
        stepTurn();
    }
    updateFlip();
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
