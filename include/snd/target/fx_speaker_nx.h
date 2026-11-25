#pragma once

// snd::target::FxSpeakerNX: the speaker meter in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_speaker.h"

namespace snd {
namespace target {

class FxSpeakerNX : public fx::FxSpeaker {
public:
    ~FxSpeakerNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSpeaker)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
