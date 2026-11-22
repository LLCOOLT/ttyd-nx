#pragma once

// ui::SoundSignalTarget (RTTI, derived from snd::SoundSignalTarget): what the sound signal of a
// layer's model (ui::BindModel) follows. Its code is 0x71003bb488-0x71003bbaec, with the effect
// signals, and not decompiled yet.

#include "snd/sound_signal_target.h"
#include "types.h"

namespace ui {

class BindModel;

class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    explicit SoundSignalTarget(BindModel* model) : m_Model(model) {}
    ~SoundSignalTarget() override;                // 0x71003bb488
    bool isAlive() override;                      // 0x71003bb898
    bool isEnd() override;                        // 0x71003bb8a0
    bool isEffect() override;                     // 0x71003bbae0
    f32 getAnimeFrame(s32 index) override;        // 0x71003bb8ac
    f32 getAnimeSpeed(s32 index) override;        // 0x71003bb8d8
    bool isVisible() override;                    // 0x71003bb904
    const char* getName() override;               // 0x71003bb90c
    const char* getAnimeName() override;          // 0x71003bb91c
    snd::fnd::Vec3 getPosition() override;        // 0x71003bb944
    snd::fnd::Vec3 getBonePosition(const char* bone) override;  // 0x71003bb968
    void updateBones() override;                  // 0x71003bba7c
    void update() override;                       // 0x71003bbab4
    snd::SoundSignalEffectEmitter* createEffectEmitter(const char* name) override;  // 0x71003bb48c
    void destroyEffectEmitter(snd::SoundSignalEffectEmitter* emitter) override;     // 0x71003bb494

    BindModel* m_Model;
};

}  // namespace ui
