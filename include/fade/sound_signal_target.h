#pragma once

// fade::SoundSignalTarget: what the sounds of a model fade follow. The class name comes from the RTTI; the
// methods answer the questions of snd::SoundSignalTarget (snd/sound_signal_target.h).

#include "snd/sound_signal_target.h"
#include "types.h"

namespace gfx {
namespace models {
class DefaultObj;
}
}  // namespace gfx

namespace fade {

/** A fade's model as the target of a sound signal. */
class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    /** The target for the sounds of `model`. */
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

    gfx::models::DefaultObj* m_Model;  // 0x08: the model the fade is drawn with
};

}  // namespace fade
