#pragma once

// snd::fx::FxSample (class name from RTTI): an effect the game makes without a back-end class
// of its own; it holds the toolkit user effect nn::atk::FxSample itself. The game's mono effects
// ("mono", "mono_bgm" and "mono_bgm2") are of this class: they fold the bus to mono at m_Rate,
// through a low-pass filter that is fully open at m_LpfMax, and GogoS reaches them through the
// back end.

#include "nn/os/os_Mutex.h"
#include "snd/coef/bi_quad_coef.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSample : public FxBase {
public:
    // The filter of the back end: a biquad over the mono signal.
    struct Filter {
        u8 pad_00[0x48];
        coef::BiQuadCoef* m_Coef;  // 0x48
    };
    // What the effect thread reads.
    struct Param {
        u8 pad_00[0x68];
        Filter* m_Filter;           // 0x68
        nn::os::MutexType m_Mutex;  // 0x70: held while the filter's coefficients change
        f32 m_Rate;                 // 0x90
        f32 m_LpfMax;               // 0x94
    };
    // The back end (FxBase::m_Target).
    struct Target {
        u8 pad_00[0x10];
        Param* m_Param;  // 0x10
    };

    // (0x7100866ddc)
    FxSample(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSample() override;

    void Release() override;
    void Update() override;
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    // FIXME: Target is a view of the back end's object, not a class it derives from.
    Target* GetMonoTarget() const { return reinterpret_cast<Target*>(m_Target); }
};

}  // namespace fx
}  // namespace snd
