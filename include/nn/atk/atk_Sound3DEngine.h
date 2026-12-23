#pragma once

// The toolkit's 3D sound engine (nn::atk::Sound3DEngine, statically linked into main): what turns
// an actor's place into the volume, pan, pitch and filter of its sound. Only what the game's
// engine (snd::Sound3DEngineGogoS) uses is declared; the layouts are the ones its code reads.

#include <stddef.h>
#include <stdint.h>

#include "nn/atk/atk_SoundArchivePlayer.h"
#include "nn/atk/atk_SoundHandle.h"

namespace nn {
namespace atk {

// The flags UpdateAmbientParam is called with: which parts of the ambient parameter to compute.
enum Sound3DUpdateFlag {
    SOUND3D_UPDATE_VOLUME = 1 << 0,
    SOUND3D_UPDATE_PRIORITY = 1 << 1,
    SOUND3D_UPDATE_PAN = 1 << 2,
    SOUND3D_UPDATE_SPAN = 1 << 3,
    SOUND3D_UPDATE_FILTER = 1 << 4,
    SOUND3D_UPDATE_PITCH = 1 << 5,
};

// What an actor hands the engine for one sound.
struct Sound3DParam {
    float position[4];  // 0x00
    float velocity[4];  // 0x10
    // Byte 1 (bits 8 to 15) holds the game's distance rate in percent (100: as is).
    uint32_t soundUserParam;  // 0x20
};
static_assert(sizeof(Sound3DParam) == 0x24, "Sound3DParam layout");
static_assert(offsetof(Sound3DParam, soundUserParam) == 0x20, "Sound3DParam layout");

// What the engine computes for one sound.
struct SoundAmbientParam {
    uint8_t pad_00[0x4];
    float pitch;              // 0x04
    uint8_t pad_08[0xc - 0x8];
    float biquadFilterValue;  // 0x0c
    int32_t biquadFilterType;  // 0x10
    int32_t priority;          // 0x14
    uint8_t pad_18[0x20 - 0x18];
    float volume;  // 0x20
    float pan;     // 0x24
    float span;    // 0x28
};
static_assert(sizeof(SoundAmbientParam) == 0x2c, "SoundAmbientParam layout");
static_assert(offsetof(SoundAmbientParam, span) == 0x28, "SoundAmbientParam layout");

// The toolkit's per-listener calculations (0x710017e854, 0x710017e914, 0x710017e988,
// 0x710017ea80).
class Sound3DCalculator {
public:
    struct CalcPanParam {
        uint8_t pad_00[0x10];
    };

    static void CalcVolumeAndPriority(float* volume, int32_t* priority, const Sound3DManager& manager,
                                      const Sound3DListener& listener, const Sound3DParam& actor,
                                      float distance);
    static void CalcPan(float* pan, float* span, const Sound3DManager& manager,
                        const Sound3DListener& listener, const Sound3DParam& actor,
                        const CalcPanParam& panParam);
    static void CalcPitch(float* pitch, const Sound3DManager& manager, const Sound3DListener& listener,
                          const Sound3DParam& actor, const float (&actorToListener)[4], float distance);
    static void CalcBiquadFilterValue(float* value, const Sound3DManager& manager,
                                      const Sound3DListener& listener, const Sound3DParam& actor,
                                      float distance);
};

// 0x18 bytes; its constructor is 0x710017edc0.
class Sound3DEngine {
public:
    Sound3DEngine();
    virtual ~Sound3DEngine() {}
    // Slots 2 and 3 (0x710017f0a4, 0x710017f0e0).
    virtual void UpdateAmbientParam(const Sound3DManager* manager, const Sound3DParam* actor,
                                    uint32_t soundId, int32_t voiceOutCount, SoundAmbientParam* out);
    virtual int32_t GetAmbientPriority(const Sound3DManager* manager, const Sound3DParam* actor,
                                       uint32_t soundId);
    // Slot 4: computes `updateFlags` (SOUND3D_UPDATE_*) of `out` over the listeners.
    virtual void UpdateAmbientParam(SoundAmbientParam* out, const Sound3DManager* manager,
                                    const Sound3DParam* actor, uint32_t soundId, uint32_t updateFlags);

    Sound3DCalculator::CalcPanParam m_CalcPanParam;  // 0x08
};
static_assert(sizeof(Sound3DEngine) == 0x18, "Sound3DEngine layout");
static_assert(offsetof(Sound3DEngine, m_CalcPanParam) == 0x8, "Sound3DEngine layout");

}  // namespace atk
}  // namespace nn
