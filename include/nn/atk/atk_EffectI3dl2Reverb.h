#pragma once

// nn::atk::EffectI3dl2Reverb from the NintendoSDK's audio toolkit: the audio renderer's I3DL2 reverb
// (statically linked into main). Only the parts the game's code uses are declared.

#include "nn/atk/atk_EffectBase.h"

namespace nn {
namespace atk {

class EffectI3dl2Reverb : public EffectBase {
public:
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);
};

}  // namespace atk
}  // namespace nn
