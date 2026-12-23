#pragma once

// ui::SoundSignalTarget (RTTI, derived from snd::SoundSignalTarget): what the sound signal of a
// layer's model (ui::BindModel) follows.

#include "snd/sound_signal_target.h"
#include "types.h"

namespace ui {

class BindModel;

class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    explicit SoundSignalTarget(BindModel* model) : m_Model(model) {}
    ~SoundSignalTarget() override;
    bool isAlive() override;
    bool isDisp() override;
    bool isEffect() override;
    f32 getAnimeFrame(s32 index) override;
    f32 getAnimeEndFrame(s32 index) override;
    bool isAnimeLooped(s32 index) override;
    const char* getName() override;
    const char* getAnimeName() override;
    snd::fnd::Vec3 getPosition() override;
    snd::fnd::Vec3 getBonePosition(const char* bone) override;
    void updateBones() override;
    void update() override;
    // createEffectEmitter and destroyEffectEmitter are snd::SoundSignalTarget's inline defaults.

    BindModel* m_Model;
};

}  // namespace ui
