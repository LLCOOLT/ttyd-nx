#pragma once

// snd::target::FxBase: the back end's part of an effect (class name from RTTI), which an
// snd::fx::FxBase keeps in m_Target: the audio toolkit's device effect (m_Effect) or its user
// effect (m_Aux), owned through the sound library's memory. The back-end effects
// (snd::target::FxReverbNX, ...) make one in their constructors and delete it in their destructors.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/fnd/unique_ptr.h"

namespace snd {
namespace target {

class FxBase {
public:
    FxBase() {}
    SND_RUNTIME_TYPEINFO_ROOT()
    virtual ~FxBase() {
        m_Effect.reset();
        m_Aux.reset(nullptr);
    }

    fnd::UniquePtr<nn::atk::EffectBase> m_Effect;
    fnd::UniquePtr<nn::atk::EffectAux> m_Aux;
};

}  // namespace target
}  // namespace snd
