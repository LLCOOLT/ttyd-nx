#pragma once

// snd::fx::FxSample (class name from RTTI): an effect the game makes without a back-end class
// of its own; it holds the toolkit user effect nn::atk::FxSample itself. The game's mono effects
// ("mono", "mono_bgm" and "mono_bgm2") are of this class: they fold the bus to mono at m_Rate,
// through a low-pass filter that is fully open at m_LpfMax, and GogoS reaches them through the
// back end.

#include <stddef.h>

#include "nn/os/os_Mutex.h"
#include "snd/coef/bi_quad_coef.h"
#include "snd/fx/atk/fx_sample.h"
#include "snd/fx/fx_base.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace fx {

class FxSample : public FxBase {
public:
    FxSample(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSample() override;

    void Release() override;
    void Update() override;
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    /** The toolkit effect that does the work. */
    nn::atk::FxSample* GetMonoAux() const { return static_cast<nn::atk::FxSample*>(m_Target->m_Aux.get()); }
};

}  // namespace fx
}  // namespace snd
