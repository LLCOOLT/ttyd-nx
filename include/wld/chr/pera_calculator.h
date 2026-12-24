#pragma once

// How a character's paper model turns toward the camera (wld::chr::PeraCalculator, with one derived class per
// Direction::m_PeraType: _Normal, _HaveBackModel, _NoFlip, _PaperMode, _Hammer, _DotMode,
// _NoFlip_ForPeraDirCheck). Direction::setPeraType makes one (0x28 bytes) and keeps it at Direction + 0x80;
// the base class is abstract. The turn is described by "side" numbers 0-5, each with an angle (tables in
// src/wld/chr/pera_calculator.cpp): sides 1 and 2 face left (Direction::isLeft).

#include <cmath>

#include "types.h"

namespace wld {
namespace chr {

/** `angle` wrapped into [0, 360) (the added 0 is the lower bound of the game's range helper). */
inline f32 WrapDeg(f32 angle) {
    return 0.0f + std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);
}


class PeraCalculator {
public:
    PeraCalculator() {}
    virtual ~PeraCalculator() {}

    /**
     * Slot 2: one frame of the turn. `camDir` is the camera's direction and `dir` the
     * character's; with `fixPeraDir` (DIRECTION_FIX_PERA_DIR) the direction of the first frame
     * is kept.
     */
    virtual void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle,
                      f32 frameStep, bool fixPeraDir, bool keepSide) = 0;
    /** Slot 3: 1 when the model shows its left side (getSide 1 or 2), else -1; the base gives 1. */
    virtual f32 getFlipDir() { return 1.0f; }
    /** Slot 4: the side shown. */
    virtual s32 getSide() { return m_Side; }
    /** Slot 5: jumps to the target side at once. */
    virtual void reset(f32 camDir, f32 dir);
    /** Slot 6: the model's angle for the target side. */
    virtual f32 getAngle();
    /** Slot 7: 1 for a type that turns by flipping the paper, else 0 (chr::IsDoingPeraFlip). */
    virtual f32 getFlipRate() = 0;
    /** Slot 8: 1 for a type whose front and back models change with the side shown, else 0 (Chr::applyDir). */
    virtual f32 getTurnRate() = 0;

    /** Ends the turn on the target side (chr::FinishPera). */
    void finish() {
        m_Rest = 0.0f;
        m_CurrentSide = m_TargetSide;
        m_Side = m_TargetSide;
    }

    f32 m_Rest = 0.0f;         // 0x8: the angle still to turn
    // The sides: 0, 1 and 4 with the model at 90, 270 and 180 degrees, which counts as its front (Chr::getFaceAngle),
    // and 2, 3 and 5 a whole turn on, at 450, 630 and 540 degrees.
    s32 m_CurrentSide = 0;     // 0xc
    s32 m_TargetSide = 0;      // 0x10
    f32 m_RotY = 0.0f;         // 0x14: the model's rotation
    bool m_First = true;       // 0x18: no frame calculated yet
    bool m_End = true;         // 0x19: the turn has ended (Direction::isPeraEnd)
    f32 m_PrevDir = 0.0f;      // 0x1c: the direction kept while fixPeraDir is set
    s32 m_Side = 0;            // 0x20
};
static_assert(sizeof(PeraCalculator) == 0x28, "PeraCalculator layout");
static_assert(offsetof(PeraCalculator, m_Side) == 0x20, "PeraCalculator layout");

/** PeraType_Normal: a model with one face, flipped to the side it turns to. */
class PeraCalculator_Normal : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipDir() override;
    f32 getFlipRate() override { return 1.0f; }
    f32 getTurnRate() override { return 1.0f; }
};

/** PeraType_HaveBackModel: a model with a back face of its own. */
class PeraCalculator_HaveBackModel : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipDir() override;
    f32 getFlipRate() override { return 1.0f; }
    f32 getTurnRate() override { return 1.0f; }
};

/** PeraType_NoFlip: the model only follows the camera. */
class PeraCalculator_NoFlip : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipRate() override { return 0.0f; }
    f32 getTurnRate() override { return 0.0f; }
};

/** PeraType_PaperMode: Mario's thin paper, which keeps facing the camera and changes its side at once. */
class PeraCalculator_PaperMode : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipRate() override { return 0.0f; }
    f32 getTurnRate() override { return 1.0f; }
};

/** PeraType_Hammer: the angle follows the side turned from. */
class PeraCalculator_Hammer : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipDir() override;
    /** The current side's angle plus the rest still to turn. */
    f32 getAngle() override;
    f32 getFlipRate() override { return 1.0f; }
    f32 getTurnRate() override { return 1.0f; }
};

/** PeraType_DotMode: Mario as pixels, which only keeps facing the camera. */
class PeraCalculator_DotMode : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    f32 getFlipDir() override;
    f32 getFlipRate() override { return 0.0f; }
    f32 getTurnRate() override { return 0.0f; }
};

/** PeraType_NoFlip_ForPeraDirCheck: like NoFlip, but reports the side it was set to. */
class PeraCalculator_NoFlip_ForPeraDirCheck : public PeraCalculator {
public:
    void calc(f32 camDir, f32 dir, f32 viewAngle, f32 correctAngle, f32 baseAngle, f32 frameStep,
              bool fixPeraDir, bool keepSide) override;
    s32 getSide() override { return m_CurrentSide; }
    f32 getFlipRate() override { return 0.0f; }
    f32 getTurnRate() override { return 0.0f; }
};

}  // namespace chr
}  // namespace wld
