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
    bool isAlive() override;
    bool isDisp() override;
    bool isEffect() override;
    f32 getAnimeFrame(s32 index) override;
    f32 getAnimeEndFrame(s32 index) override;
    f32 getLightAnimeFrame(s32 index) override;
    f32 getLightAnimeEndFrame(s32 index) override;
    bool isAnimeLooped(s32 index) override;
    const char* getName() override;
    const char* getAnimeName() override;
    snd::fnd::Vec3 getPosition() override;
    snd::fnd::Vec3 getBonePosition(const char* bone) override;
    void updateBones() override;
    void update() override;

    gfx::models::DefaultObj* m_Model;  // the model being faded
};

}  // namespace fade
