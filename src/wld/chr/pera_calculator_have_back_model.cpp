// wld::chr::PeraCalculator and its derived classes (how a paper model turns toward the camera),
// with the members of wld::chr::Direction that use them.

#include "wld/chr/pera_calculator.h"

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "wld/chr/chr.h"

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

// `angle` wrapped into [0, 360) (the added 0 is the lower bound of the game's range helper).
inline f32 WrapDeg(f32 angle) {
    return 0.0f + std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);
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

void Direction::calcNothing(f32, f32 dir, f32, const math::Vec3&, const math::Vec3&, bool) {
    m_Dir = dir;
}

void Direction::calcNoFlip(f32, f32, f32 viewAngle, const math::Vec3&, const math::Vec3&,
                           bool) {
    m_Dir = WrapDeg(270.0f - (viewAngle + 270.0f));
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
    if (m_Pera != nullptr) {
        return m_Pera->m_End;
    }
    if (m_PeraType == PeraType_Nothing) {
        return true;
    }
    f32 target = m_TargetAngle;
    f32 angle = m_Angle;
    f32 diff;
    if (static_cast<u32>(m_PeraType - 1) <= 1) {
        diff = target - angle;
    } else {
        target = WrapDeg(target);
        angle = WrapDeg(angle);
        if (std::fabs(angle - target) >= 180.0f) {
            if (angle < target) {
                angle += 360.0f;
            } else {
                angle -= 360.0f;
            }
        }
        diff = angle - target;
    }
    return std::fabs(diff) < 10.0f;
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
