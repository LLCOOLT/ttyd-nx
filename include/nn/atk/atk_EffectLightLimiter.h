#pragma once

// nn::atk::EffectLightLimiter from the NintendoSDK's audio toolkit: the audio renderer's light limiter
// (statically linked into main). Only the parts the game's code uses are declared.

#include "nn/atk/atk_EffectBase.h"

namespace nn {
namespace atk {

class EffectLightLimiter : public EffectBase {
public:
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);
};

}  // namespace atk
}  // namespace nn
