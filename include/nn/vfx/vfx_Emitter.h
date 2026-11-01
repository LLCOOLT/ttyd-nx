#pragma once

// nn::vfx::Emitter, nn::vfx::EmitterSet and nn::vfx::Handle from NintendoWare's effect runtime
// (statically linked into main). Only the members the game reads are laid out; the rest of each
// object is padding. Member names follow the runtime's public API where it has one, otherwise
// they are invented (NAME_PROVENANCE.md). Vectors are the runtime's 16-byte NEON vectors.

#include <arm_neon.h>

#include "types.h"

namespace nn {
namespace vfx {

class EmitterSet;

namespace detail {

// The resource an emitter set was built from.
struct EmitterSetResource {
    s32 m_EmitterCount;
};

// The resource an emitter was built from. Its name is stored inline.
struct EmitterResource {
    u8 pad_00[0x10];
    char name[1];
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
    u8 pad_0a8[0x370 - 0xa8];
    float32x4_t m_WorldPosition;  // 0x370
    u8 pad_380[0x410 - 0x380];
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

    u8 pad_000[8];
    bool m_IsLoopForced;   // 0x08
    bool m_IsFadeRequest;  // 0x09
    u8 pad_00a[0xc - 0xa];
    bool m_IsReady;        // 0x0c
    u8 pad_00d[0x2c - 0xd];
    s32 m_CreateId;        // 0x2c
    u8 pad_030[0x90 - 0x30];
    float32x4_t m_Position;  // 0x90
    u8 pad_0a0[0x17c - 0xa0];
    s32 m_EmitterCount;  // 0x17c
    u8 pad_180[0x1c0 - 0x180];
    void* m_pUserData;  // 0x1c0
    u8 pad_1c8[0x238 - 0x1c8];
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

    EmitterSet* m_pEmitterSet;
    s32 m_EmitterSetCreateId;
};

}  // namespace vfx
}  // namespace nn
