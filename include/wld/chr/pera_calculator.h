#pragma once

// How a character's paper model turns toward the camera (RTTI wld::chr::PeraCalculator, with one
// derived class per Direction::m_PeraType: _Normal, _HaveBackModel, _NoFlip, _PaperMode, _Hammer,
// _DotMode, _NoFlip_ForPeraDirCheck). Direction::setPeraType makes one (0x28 bytes) and keeps it
// at Direction + 0x80; the base class has no vtable of its own in main (it is abstract).
//
// The turn is described by "side" numbers 0-5, each with an angle (tables in src/wld/chr/pera_calculator_have_back_model.cpp):
// sides 1 and 2 face left (Direction::isLeft).

#include <cmath>

#include "types.h"

namespace wld {
namespace chr {

// `angle` wrapped into [0, 360) (the added 0 is the lower bound of the game's range helper).
inline f32 WrapDeg(f32 angle) {
    return 0.0f + std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);
}


class PeraCalculator {
public:
    PeraCalculator() {}
    virtual ~PeraCalculator() {}  // 0x710050e7c8 (every derived class's complete destructor)

    // Slot 2: one frame of the turn. `camDir` is the camera's direction and `dir` the
    // character's; with `fixPeraDir` (DIRECTION_FIX_PERA_DIR) the direction of the first frame
    // is kept.
    virtual void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle,
                      f32 frameStep, bool fixPeraDir, bool keepSide) = 0;
    // Slot 3: 1 when the model shows its left side (getSide() 1 or 2), else -1; the base gives 1
    // (0x710050dcbc).
    virtual f32 getFlipDir() { return 1.0f; }
    // Slot 4: the side shown (0x710050dc48).
    virtual s32 getSide() { return m_Side; }
    // Slot 5: jumps to the target side at once (0x710050dc50).
    virtual void reset(f32 camDir, f32 dir);
    // Slot 6: the model's angle for the target side (0x710050dc84).
    virtual f32 getAngle();
    // Slot 7: non-zero while the model flips (chr::IsDoingPeraFlip).
    virtual f32 getFlipRate() = 0;
    // Slot 8: non-zero when the model follows the turn (Chr::applyDir).
    virtual f32 getTurnRate() = 0;

    // Ends the turn on the target side (chr::FinishPera; inlined).
    void finish() {
        m_Rest = 0.0f;
        m_CurrentSide = m_TargetSide;
        m_Side = m_TargetSide;
    }

    f32 m_Rest = 0.0f;         // 0x8: the angle still to turn
    s32 m_CurrentSide = 0;     // 0xc
    s32 m_TargetSide = 0;      // 0x10
    f32 m_RotY = 0.0f;         // 0x14: the model's rotation
    bool m_First = true;       // 0x18: no frame calculated yet
    bool m_End = true;         // 0x19: the turn has ended (Direction::isPeraEnd)
    f32 m_PrevDir = 0.0f;      // 0x1c: the direction kept while fixPeraDir is set
    s32 m_Side = 0;            // 0x20
};

// PeraType_Normal: a model with one face, flipped to the side it turns to.
class PeraCalculator_Normal : public PeraCalculator {
public:
    ~PeraCalculator_Normal() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050dcec
    f32 getFlipDir() override;  // 0x710050e1b0
    f32 getFlipRate() override { return 1.0f; }  // 0x710050e204
    f32 getTurnRate() override { return 1.0f; }  // 0x710050e20c
};

// PeraType_HaveBackModel: a model with a back face of its own.
class PeraCalculator_HaveBackModel : public PeraCalculator {
public:
    ~PeraCalculator_HaveBackModel() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050d638
    f32 getFlipDir() override;  // 0x710050dbf4
    f32 getFlipRate() override { return 1.0f; }  // 0x710050dcac
    f32 getTurnRate() override { return 1.0f; }  // 0x710050dcb4
};

// PeraType_NoFlip: the model only follows the camera.
class PeraCalculator_NoFlip : public PeraCalculator {
public:
    ~PeraCalculator_NoFlip() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050e23c
    f32 getFlipRate() override { return 0.0f; }  // 0x710050e2d8
    f32 getTurnRate() override { return 0.0f; }  // 0x710050e2e0
};

// PeraType_PaperMode.
class PeraCalculator_PaperMode : public PeraCalculator {
public:
    ~PeraCalculator_PaperMode() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050e310
    f32 getFlipRate() override { return 0.0f; }  // 0x710050e48c
    f32 getTurnRate() override { return 1.0f; }  // 0x710050e494
};

// PeraType_Hammer: the angle follows the side turned from.
class PeraCalculator_Hammer : public PeraCalculator {
public:
    ~PeraCalculator_Hammer() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050e4c4
    f32 getFlipDir() override;  // 0x710050e734
    // 0x710050e788: the current side's angle plus the rest still to turn.
    f32 getAngle() override;
    f32 getFlipRate() override { return 1.0f; }  // 0x710050e7b8
    f32 getTurnRate() override { return 1.0f; }  // 0x710050e7c0
};

// PeraType_DotMode.
class PeraCalculator_DotMode : public PeraCalculator {
public:
    ~PeraCalculator_DotMode() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050e7f4
    f32 getFlipDir() override;  // 0x710050e970
    f32 getFlipRate() override { return 0.0f; }  // 0x710050e9c4
    f32 getTurnRate() override { return 0.0f; }  // 0x710050e9cc
};

// PeraType_NoFlip_ForPeraDirCheck: like NoFlip, but reports the side it was set to.
class PeraCalculator_NoFlip_ForPeraDirCheck : public PeraCalculator {
public:
    ~PeraCalculator_NoFlip_ForPeraDirCheck() override;
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;  // 0x710050e9fc
    s32 getSide() override { return m_CurrentSide; }  // 0x710050eb30
    f32 getFlipRate() override { return 0.0f; }  // 0x710050eb38
    f32 getTurnRate() override { return 0.0f; }  // 0x710050eb40
};

}  // namespace chr
}  // namespace wld
