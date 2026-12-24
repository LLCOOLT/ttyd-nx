#pragma once

// snd::target::FxSpeakerNX: the speaker meter in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_speaker.h"
#include "snd/fx/fx_speaker.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxSpeakerNX : public fx::FxSpeaker {
public:
    FxSpeakerNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSpeakerNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSpeaker)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    f32 GetLevel(s32 index, s32 channel) override;

    nn::atk::FxSpeaker* GetEffect() const { return static_cast<nn::atk::FxSpeaker*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
