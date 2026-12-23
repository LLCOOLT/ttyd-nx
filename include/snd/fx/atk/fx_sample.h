#pragma once

// nn::atk::FxSample: the toolkit user effect of snd::fx::FxSample (class name from RTTI; the
// library puts it in the audio toolkit's namespace). It filters the samples through a set of
// biquad filters (BiQuad4) under a mutex. Only the constructor and destructor are mapped.

#include <stddef.h>

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxSample : public FxBase {
public:
    // The filter (0x50 bytes).
    class BiQuad4 {
    public:
        static const int CHANNEL_COUNT = 4;

        // (0x710086800c)
        BiQuad4();
        virtual ~BiQuad4() { m_Coef.reset(nullptr); }

        snd::coef::BiQuadHistory m_History[CHANNEL_COUNT];  // 0x08
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coef;  // 0x48
    };

    FxSample();
    ~FxSample() override;

    // (0x7100867c30, not decompiled yet)
    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    snd::fnd::UniquePtr<BiQuad4> m_BiQuad;  // 0x68
    snd::fnd::Mutex m_Mutex;               // 0x70
    // 0x90: cleared by the constructor. UpdateSamples reads it as two floats: how much of each
    // channel of a pair goes into the other, and how much of the filtered signal is mixed in
    // (scaled by the first). Names invented.
    union {
        void* m_Work;
        struct {
            f32 m_Crossfeed;
            f32 m_Wet;
        };
    };
};
static_assert(sizeof(FxSample) == 0x98, "FxSample layout");
static_assert(offsetof(FxSample, m_BiQuad) == 0x68, "FxSample layout");
static_assert(offsetof(FxSample, m_Mutex) == 0x70, "FxSample layout");
static_assert(sizeof(FxSample::BiQuad4) == 0x50, "FxSample::BiQuad4 layout");
static_assert(offsetof(FxSample::BiQuad4, m_Coef) == 0x48, "FxSample::BiQuad4 layout");

}  // namespace atk
}  // namespace nn
