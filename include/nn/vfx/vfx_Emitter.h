#pragma once

// nn::vfx::Emitter, nn::vfx::EmitterSet and nn::vfx::Handle from NintendoWare's effect runtime
// (statically linked into main). Only the members the game reads are laid out; the rest of each
// object is padding. Member names follow the runtime's public API where it has one, otherwise
// they are invented (NAME_PROVENANCE.md). Vectors are the runtime's 16-byte NEON vectors.

#include <arm_neon.h>

#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace vfx {

class EmitterSet;

namespace detail {

// The binary data of an emitter set.
struct ResEmitterSet {
    u8 pad_00[0x54];
    // Bit 0: the set is drawn as a billboard, bit 1: as a Y billboard (eft::EffectEmitter's
    // constructor turns them into the transform's billboard types 2 and 1).
    u16 m_BillboardFlags;  // 0x54
    u8 pad_56[0x58 - 0x56];
    // The low byte, when not 0, is the speed eft::EffectEmitter calculates the set at.
    u32 m_CalcSpeed;  // 0x58
};

// The resource an emitter set was built from.
struct EmitterSetResource {
    s32 m_EmitterCount;  // 0x0
    u8 pad_04[0x10 - 0x4];
    ResEmitterSet* m_pResEmitterSet;  // 0x10
};

// The binary data of an emitter.
struct ResEmitter {
    u8 pad_000[0x924];
    // eft::EffectEmitter gives an emitter of type 7 a work buffer (Emitter::m_pUserData).
    s32 m_CalcType;  // 0x924
};

// The resource an emitter was built from. Its name is stored inline.
struct EmitterResource {
    u8 pad_00[0x10];
    char name[1];
};

// What the system set up for one emitter's binary data.
struct EmitterRuntimeResource {
    u8 pad_000[0x10];
    ResEmitter* m_pResEmitter;  // 0x10
    u8 pad_018[0x310 - 0x18];
    // Not null for an emitter that eft::EffectEmitter keeps calculating while it is hidden.
    void* m_pCustomShader;  // 0x310
};

}  // namespace detail

class Emitter {
public:
    // Number of live particles (0x71001c1e38).
    s32 GetParticleCount() const;

    u8 pad_000[0x78];
    EmitterSet* m_pEmitterSet;  // 0x78
    Emitter* m_pNextEmitter;  // 0x80
    u8 pad_088[0xa0 - 0x88];
    detail::EmitterResource* m_pEmitterResource;  // 0xa0
    u8 pad_0a8[0x238 - 0xa8];
    detail::EmitterRuntimeResource* m_pEmitterRes;  // 0x238
    u8 pad_240[0x370 - 0x240];
    float32x4_t m_WorldPosition;  // 0x370
    u8 pad_380[0x3c0 - 0x380];
    // eft places the emitters of a set drawn on the screen here (the set's translation).
    float32x4_t m_ScreenPosition;  // 0x3c0
    u8 pad_3d0[0x410 - 0x3d0];
    void* m_pUserData;  // 0x410: freed by the game when it destroys the set
    u8 pad_418[0x440 - 0x418];
    Emitter* m_pChildHead;  // 0x440
};

class EmitterSet {
public:
    // The emitter at `index` in the set's list of live emitters (0x71001c3a1c).
    Emitter* GetAliveEmitter(s32 index);
    // Whether the set's resource loops (0x71001c3a10).
    bool IsLoop() const;
    // Stops emitting and lets the particles die out (0x71001c387c).
    void Fade();
    // Removes the set through its system (0x71001c39fc).
    void Kill(bool immediate);
    void SetEmissionRatioScale(f32 scale);     // 0x71001c3888, at most 1
    void SetEmissionIntervalScale(f32 scale);  // 0x71001c3898, at least 1
    void SetParticleLifeScale(f32 scale);      // 0x71001c38a8, at most 1
    void SetEmitterColor0(const float32x4_t* color);  // 0x71001c3aa0
    void SetEmitterColor1(const float32x4_t* color);  // 0x71001c3ac4
    // Shows or hides the set's emitters called `name` (0x71001c3a48).
    void SetEmitterVisible(const char* name, bool visible);
    // Sets the matrix the set is placed with (0x71001c38b8).
    void SetMatrix(const nn::util::MatrixRowMajor4x3fType& matrix);
    // Calculates the set `numLoop` frames ahead (0x71001c2cd8).
    void ForceCalc(s32 numLoop);
    // Inline accessors.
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
    u8 pad_030[0x90 - 0x30];
    float32x4_t m_Position;  // 0x90
    u8 pad_0a0[0x100 - 0xa0];
    nn::util::Vector4fType m_Color;  // 0x100
    u8 pad_110[0x17c - 0x110];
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

class Handle {
public:
    bool IsValid() const {
        return m_pEmitterSet != nullptr && m_EmitterSetCreateId == m_pEmitterSet->m_CreateId;
    }
    // The emitter set, or null once it has been destroyed (0x71001c3ae8, const 0x71001c3b0c).
    EmitterSet* GetEmitterSet();
    const EmitterSet* GetEmitterSet() const;

    EmitterSet* m_pEmitterSet = nullptr;
    s32 m_EmitterSetCreateId = -1;
};

}  // namespace vfx
}  // namespace nn
