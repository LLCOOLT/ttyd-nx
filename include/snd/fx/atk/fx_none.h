#pragma once

// nn::atk::FxNone: the sound library's pass-through effect as a user effect (class name from RTTI; the library
// puts it in the audio toolkit's namespace). It silences the samples it is given.

#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxNone : public FxBase {
public:
    FxNone();
    ~FxNone() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;
};

}  // namespace atk
}  // namespace nn
