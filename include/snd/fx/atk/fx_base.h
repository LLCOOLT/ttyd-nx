#pragma once

// nn::atk::FxBase: the base of the sound library's user effects (class name from RTTI; the library
// puts them in the audio toolkit's namespace). It adds nothing to nn::atk::EffectAux.

#include "nn/atk/atk_EffectBase.h"

namespace nn {
namespace atk {

class FxBase : public EffectAux {
public:
    FxBase() {}
};

}  // namespace atk
}  // namespace nn
