#pragma once

// nn::atk::FxVib: the sound library's vibration follower as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It runs the mix through a low and a high
// band-pass filter (500 and 2000 Hz at first), keeps the level of each band for the vibration and
// calls a callback after every frame. Each band's gain moves halfway to the one set every frame.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxVib : public FxBase {
public:
    typedef void (*Callback)(void* user);

    FxVib();
    ~FxVib() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Sets the frequency and Q of filter `index` (0 low, 1 high) (0x71000afb48).
    void SetFilterParam(int index, uint16_t frequency, float q);
    // (0x71000afba0)
    uint16_t GetFrequency(int index) const;
    // (0x71000afbc0)
    void SetCallback(void* user, Callback callback);

    // Makes filter `index` a band-pass filter around `frequency`, passing the filtered signal only.
    void InitFilter(int index, uint16_t frequency) {
        m_Filters->m_Coefs[index]->SetType(snd::coef::FILTER_TYPE_BPF);
        m_Filters->m_Coefs[index]->m_Mix = 1.0f;
        snd::coef::Bpf* filter = static_cast<snd::coef::Bpf*>(m_Filters->m_Coefs[index]->GetFilter());
        filter->m_Frequency = frequency;
        filter->m_Q = 1.0f;
        filter->Calc();
    }

    static const int FILTER_COUNT = 2;

    // Runs `first` (plus `second` when given) through filter `index` with channel `channel`'s
    // history and moves `level` halfway to the result's level (0 - 1).
    void MeasureLevel(int channel, int index, const int32_t* first, const int32_t* second, int count, float& level);

    // The filters and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter and passes the filtered signal only.
        void SetSampleRate(uint16_t rate) {
            for (int i = 0; i < FILTER_COUNT; i++) {
                for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
                    m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
                }
                m_Coefs[i]->GetFilter()->Calc();
                m_Coefs[i]->m_Mix = 1.0f;
            }
        }

        snd::coef::BiQuadHistory m_History[2][FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };
    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    // The gains of the high and the low band, and the ones they move towards.
    float m_HighGain;
    float m_TargetHighGain;
    float m_LowGain;
    float m_TargetLowGain;
    snd::fnd::Mutex m_Mutex;
    // The level of each band (0 - 1), measured every frame.
    struct Level {
        float low;
        float high;
    };
    Level m_Levels[2];
    void* m_CallbackUser;
    Callback m_Callback;
};

}  // namespace atk
}  // namespace nn
