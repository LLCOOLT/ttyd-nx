#pragma once

// nn::atk::FxMultiBridge: the sound library's multi-bus bridge as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It runs the user effects put on it, in
// order, on its own bus.

#include "snd/fnd/mutex.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxMultiBridge : public FxBase {
public:
    explicit FxMultiBridge(int count);
    ~FxMultiBridge() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Puts `effect` in the first free place; false if there is none (0x71000b4d30).
    bool Add(EffectAux* effect);
    // Takes `effect` out, moving the ones after it up; false if it is not there (0x71000b4dd0).
    bool Remove(EffectAux* effect);

    // The places, and the effects in them (null for a free place).
    int m_Count;
    EffectAux** m_Effects;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
