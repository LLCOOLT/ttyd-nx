#pragma once

// nn::atk::FxMSCtrl: the sound library's mid/side control as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It only measures the front pair.

#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxMSCtrl : public FxBase {
public:
    FxMSCtrl();
    ~FxMSCtrl() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // The level of the front pair's sum: 100 times its log10 over that of the full scale, less
    // one, from -100 to 0.
    int m_Level;
};

}  // namespace atk
}  // namespace nn
