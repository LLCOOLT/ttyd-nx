#pragma once

// The sound signal target of a model fade: sounds follow the model being faded. The class name
// comes from the RTTI; method names follow snd::SoundSignalTarget (snd/sound_signal_target.h).

#include "snd/sound_signal_target.h"
#include "types.h"

namespace gfx {
namespace models {
class DefaultObj;
}
}  // namespace gfx

namespace fade {

class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    explicit SoundSignalTarget(gfx::models::DefaultObj* model) : m_Model(model) {}
    ~SoundSignalTarget() override;
    bool isAlive() override;                     // 0x7100868e10
    bool isDisp() override;                       // 0x7100868e18
    bool isEffect() override;                    // 0x710086905c
    f32 getAnimeFrame(s32 index) override;       // 0x7100868e2c
    f32 getAnimeEndFrame(s32 index) override;       // 0x7100868e54
    f32 getLightAnimeFrame(s32 index) override;          // 0x7100868e7c
    f32 getLightAnimeEndFrame(s32 index) override;          // 0x7100868e84
    bool isAnimeLooped(s32 index) override;          // 0x7100868e8c
    const char* getName() override;              // 0x7100868e94
    const char* getAnimeName() override;         // 0x7100868ea0
    snd::fnd::Vec3 getPosition() override;       // 0x7100868ec4
    snd::fnd::Vec3 getBonePosition(const char* bone) override;  // 0x7100868eec
    void updateBones() override;                 // 0x7100868ffc
    void update() override;                      // 0x7100869030

    gfx::models::DefaultObj* m_Model;  // the model being faded
};

}  // namespace fade
