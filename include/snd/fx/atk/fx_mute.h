#pragma once

// nn::atk::FxMute: the sound library's mute as a user effect (class name from RTTI; the library
// puts it in the audio toolkit's namespace). It silences the samples it is given.

#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxMute : public FxBase {
public:
    FxMute();
    ~FxMute() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;
};

}  // namespace atk
}  // namespace nn
