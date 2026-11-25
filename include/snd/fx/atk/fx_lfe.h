#pragma once

// nn::atk::FxLFE: the sound library's low-frequency channel as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). From the sum of the front and rear pairs it
// adds a low-passed share to the low-frequency channel and a plain share to the centre channel, and
// can silence the four channels it read. Each share moves halfway to the one set every frame.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxLFE : public FxBase {
public:
    FxLFE();
    ~FxLFE() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Switches filter `index` off (0x71000b29b8).
    void ResetFilter(int index);
    // Sets the frequency, Q and bandwidth of filter `index` (0x71000b29cc).
    void SetFilterParam(int index, uint16_t frequency, float q, float bandwidth, bool use_bandwidth);

    static const int FILTER_COUNT = 1;

    // The filter and its state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter.
        void SetSampleRate(uint16_t rate) {
            for (int i = 0; i < FILTER_COUNT; i++) {
                for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
                    m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
                }
                m_Coefs[i]->GetFilter()->Calc();
            }
        }

        // The history of the low-frequency channel.
        snd::coef::BiQuadHistory m_History[FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };
    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    // The shares of the low-frequency and the centre channel, and the ones they move towards.
    float m_LfeVolume;
    float m_TargetLfeVolume;
    float m_CenterVolume;
    float m_TargetCenterVolume;
    // Silences the front and rear pairs.
    bool m_IsMuteOthers;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
