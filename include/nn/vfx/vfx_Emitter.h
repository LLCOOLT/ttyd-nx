#pragma once

// nn::vfx::Emitter, nn::vfx::EmitterSet and nn::vfx::Handle from NintendoWare's effect runtime (linked
// into the game). Only the members the game reads are laid out; the rest of each object is padding. The
// member names are invented (docs/NAME_PROVENANCE.md). Vectors are the runtime's 16-byte NEON
// vectors.

#include <arm_neon.h>

#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace util {
namespace neon {
/**
 * The type under the name the SDK's functions take it by; elsewhere this project uses nn::util::Vector4fType.
 */
struct Vector4fType {
    float32x4_t _v;
};
}  // namespace neon
}  // namespace util
}  // namespace nn

namespace nn {
namespace vfx {

class EmitterSet;

namespace detail {

/** The binary data of an emitter set. */
struct ResEmitterSet {
    u8 pad_00[0x54];
    // Bit 0: the set is drawn as a billboard, bit 1: as a Y billboard (eft::EffectEmitter's
    // constructor turns them into the transform's billboard types 2 and 1).
    u16 m_BillboardFlags;  // 0x54
    u8 pad_56[0x58 - 0x56];
    // The low byte, when not 0, is the speed eft::EffectEmitter calculates the set at.
    u32 m_CalcSpeed;  // 0x58
};
static_assert(sizeof(ResEmitterSet) == 0x5c, "ResEmitterSet layout");
static_assert(offsetof(ResEmitterSet, m_CalcSpeed) == 0x58, "ResEmitterSet layout");

/** The resource an emitter set was built from. */
struct EmitterSetResource {
    s32 m_EmitterCount;  // 0x0
    u8 pad_04[0x10 - 0x4];
    ResEmitterSet* m_pResEmitterSet;  // 0x10
};
static_assert(sizeof(EmitterSetResource) == 0x18, "EmitterSetResource layout");
static_assert(offsetof(EmitterSetResource, m_pResEmitterSet) == 0x10, "EmitterSetResource layout");

/** The binary data of an emitter. */
struct ResEmitter {
    u8 pad_000[0x755];
    // Whether an effect light's brightness takes the emitter's scale value A (0x70), and (at 0x75b)
    // value B (0x74) instead of 1 (names invented).
    u8 m_UsesScaleA;  // 0x755
    u8 pad_756[0x75b - 0x756];
    u8 m_UsesScaleB;  // 0x75b
    u8 pad_75c[0x924 - 0x75c];
    // eft::EffectEmitter gives an emitter of type 7 a work buffer (Emitter::m_pUserData).
    s32 m_CalcType;  // 0x924
};
static_assert(sizeof(ResEmitter) == 0x928, "ResEmitter layout");
static_assert(offsetof(ResEmitter, m_CalcType) == 0x924, "ResEmitter layout");

/** The resource an emitter was built from. Its name is stored inline. */
struct EmitterResource {
    u8 pad_00[0x10];
    char name[1];
    u8 pad_11[0x753 - 0x11];
    // How particle coordinates are transformed (0 = emitter world, 2 = particle rotation + emitter
    // world position, other = full particle world matrix; name invented).
    u8 m_CoordType;  // 0x753
    u8 pad_754[0x764 - 0x754];
    // gfx::EffectDistributor moves the emitters whose value is 10 (name invented).
    s32 m_DrawPath;  // 0x764
    u8 pad_768[0x898 - 0x768];
    // The emitter is drawn with the blend state of the gfx::EffectDrawObj drawing it (its
    // render-state callbacks test it; the name is invented).
    bool m_UsesDrawObjBlend;  // 0x898
};
static_assert(sizeof(EmitterResource) == 0x89c, "EmitterResource layout");
static_assert(offsetof(EmitterResource, m_UsesDrawObjBlend) == 0x898, "EmitterResource layout");

/** What the system set up for one emitter's binary data. */
struct EmitterRuntimeResource {
    u8 pad_000[0x10];
    ResEmitter* m_pResEmitter;  // 0x10
    u8 pad_018[0x300 - 0x18];
    // The custom shader parameters; the game's draw paths bind a shader only for an emitter
    // that has them.
    void* m_pCustomShaderParam;  // 0x300
    u8 pad_308[0x310 - 0x308];
    // The parameters of the emitter's custom action (eft's light callbacks take an
    // EmitterLightParam). An emitter that has them is calculated even while it is hidden.
    void* m_pCustomActionParam;  // 0x310
};
static_assert(sizeof(EmitterRuntimeResource) == 0x318, "EmitterRuntimeResource layout");
static_assert(offsetof(EmitterRuntimeResource, m_pCustomActionParam) == 0x310, "EmitterRuntimeResource layout");

}  // namespace detail

class Emitter {
public:
    /** Number of live particles. */
    s32 GetParticleCount() const;
    /** Draws the emitter in view `flag`. */
    void SetDrawViewFlag(s32 flag);

    u8 pad_000[0x70];
    // Two scale values of the emitter (its fade and the like) that eft's lights follow.
    f32 m_ScaleA;  // 0x70
    f32 m_ScaleB;  // 0x74
    EmitterSet* m_pEmitterSet;  // 0x78
    Emitter* m_pNextEmitter;  // 0x80
    u8 pad_088[0x98 - 0x88];
    // The first argument of the particle calculations below. Unknown: what it points to.
    void* m_pCalcWork;  // 0x98
    detail::EmitterResource* m_pEmitterResource;  // 0xa0
    u8 pad_0a8[0x1d0 - 0xa8];
    nn::util::Float4* m_pParticlePos;     // 0x1d0
    u8 pad_1d8[0x1e8 - 0x1d8];
    // One vector per particle, as CalcParticleScale, CalcParticleColor and CalcParticleRotate take them.
    float32x4_t* m_pParticleScale;   // 0x1e8
    float32x4_t* m_pParticleRandom;  // 0x1f0: taken by all three. Guess: its random values
    float32x4_t* m_pParticleRotate;  // 0x1f8
    u8 pad_200[0x210 - 0x200];
    nn::util::Float4* m_pParticleMatX;    // 0x210
    nn::util::Float4* m_pParticleMatY;    // 0x218
    nn::util::Float4* m_pParticleMatZ;    // 0x220
    u8 pad_228[0x238 - 0x228];
    detail::EmitterRuntimeResource* m_pEmitterRes;  // 0x238
    u8 pad_240[0x340 - 0x240];
    // The emitter's world matrix: its three axes (their lengths are its scale) and position.
    float32x4_t m_WorldAxes[3];  // 0x340
    float32x4_t m_WorldPosition;  // 0x370
    u8 pad_380[0x3c0 - 0x380];
    // eft places the emitters of a set drawn on the screen here (the set's translation).
    float32x4_t m_ScreenPosition;  // 0x3c0
    u8 pad_3d0[0x400 - 0x3d0];
    // The draw view the emitter is drawn in, as a bit index (eft::SetDrawViewFlag).
    s32 m_DrawViewFlag;  // 0x400
    u8 pad_404[0x410 - 0x404];
    void* m_pUserData;  // 0x410: freed by the game when it destroys the set
    u8 pad_418[0x420 - 0x418];
    u8 m_ColorWork[0x440 - 0x420];  // 0x420: for CalcParticleColor
    Emitter* m_pChildHead;  // 0x440
    u8 pad_448[0x624 - 0x448];
    nn::util::Float3 m_Color;  // 0x624: for CalcParticleColor. Guess: the emitter's colour
    u8 pad_630[0x654 - 0x630];
    f32 m_Alpha;  // 0x654: for CalcParticleColor. Guess: the emitter's alpha
};
static_assert(sizeof(Emitter) == 0x660, "Emitter layout");
static_assert(offsetof(Emitter, m_pParticleMatX) == 0x210, "Emitter layout");
static_assert(offsetof(Emitter, m_pChildHead) == 0x440, "Emitter layout");

class EmitterSet {
public:
    /** The emitter at `index` in the set's list of live emitters. */
    Emitter* GetAliveEmitter(s32 index);
    /** Whether the set's resource loops. */
    bool IsLoop() const;
    /** Stops emitting and lets the particles die out. */
    void Fade();
    /** Removes the set through its system. */
    void Kill(bool immediate);
    void SetEmissionRatioScale(f32 scale);     // at most 1
    void SetEmissionIntervalScale(f32 scale);  // at least 1
    void SetParticleLifeScale(f32 scale);      // at most 1
    void SetEmitterColor0(const nn::util::neon::Vector4fType& color);
    void SetEmitterColor1(const nn::util::neon::Vector4fType& color);
    /** Shows or hides the set's emitters called `name`. */
    void SetEmitterVisible(const char* name, bool visible);
    /** Sets the matrix the set is placed with. */
    void SetMatrix(const nn::util::MatrixRowMajor4x3fType& matrix);
    /** Calculates the set `numLoop` frames ahead. */
    void ForceCalc(s32 numLoop);
    /** Whether an emitter of the set is still there. */
    bool IsAlive() const { return m_EmitterCount > 0 && m_IsReady; }
    void SetCalcEnable(bool flag) { m_IsCalc = flag; }
    void SetVisible(bool flag) { m_IsDraw = flag; }
    void SetStopCalc(bool isStopCalc) { m_IsCalc = !isStopCalc; }
    void SetStopDraw(bool isStopDraw) { m_IsDraw = !isStopDraw; }
    void SetStopCalcAndDraw(bool isStopCalcAndDraw) {
        SetStopCalc(isStopCalcAndDraw);
        SetStopDraw(isStopCalcAndDraw);
    }

    u8 pad_000[8];
    bool m_IsLoopForced;   // 0x08
    bool m_IsFadeRequest;  // 0x09
    bool m_IsCalc;         // 0x0a: calculated this frame
    bool m_IsDraw;         // 0x0b
    bool m_IsReady;        // 0x0c
    u8 pad_00d[0x2c - 0xd];
    s32 m_CreateId;        // 0x2c
    s32 m_ResourceId;      // 0x30: the vfx resource the set was made from
    u8 pad_034[0x90 - 0x34];
    float32x4_t m_Position;  // 0x90
    u8 pad_0a0[0x100 - 0xa0];
    nn::util::Vector4fType m_Color;  // 0x100
    u8 pad_110[0x140 - 0x110];
    float32x4_t m_Scale;  // 0x140
    u8 pad_150[0x17c - 0x150];
    s32 m_EmitterCount;  // 0x17c
    u8 pad_180[0x1c0 - 0x180];
    void* m_pUserData;  // 0x1c0
    s32 m_CreatedEmitterCount;  // 0x1c8: the emitters GetAliveEmitter can return
    u8 pad_1cc[0x1f0 - 0x1cc];
    // Copied from eft::Emitter::m_SetParam every frame.
    nn::util::Float4 m_UserParam;  // 0x1f0
    u8 pad_200[0x238 - 0x200];
    detail::EmitterSetResource* m_pEmitterSetResource;  // 0x238
};
static_assert(sizeof(EmitterSet) == 0x240, "EmitterSet layout");
static_assert(offsetof(EmitterSet, m_Scale) == 0x140, "EmitterSet layout");
static_assert(offsetof(EmitterSet, m_pEmitterSetResource) == 0x238, "EmitterSet layout");

class Handle {
public:
    bool IsValid() const {
        return m_pEmitterSet != nullptr && m_EmitterSetCreateId == m_pEmitterSet->m_CreateId;
    }
    /** The emitter set, or null once it has been destroyed. */
    EmitterSet* GetEmitterSet();
    const EmitterSet* GetEmitterSet() const;

    EmitterSet* m_pEmitterSet = nullptr;
    s32 m_EmitterSetCreateId = -1;
};

/** Runtime particle attribute evaluation routines (nn::vfx library code). */
void CalcParticleScale(void* work, float32x4_t* outScale, const detail::EmitterRuntimeResource* res,
                       const float32x4_t* scale, const float32x4_t* random, f32 life, f32 frame);
void CalcParticleColor(void* work, float32x4_t* outColor, const detail::EmitterRuntimeResource* res,
                       const float32x4_t* random, const void* colorWork, const float32x4_t* emitterColor,
                       f32 emitterAlpha, f32 life, f32 frame);
void CalcParticleRotate(void* work, float32x4_t* outRotate, const detail::EmitterRuntimeResource* res,
                        const float32x4_t* rotate, const float32x4_t* random, f32 frame);

}  // namespace vfx
}  // namespace nn
