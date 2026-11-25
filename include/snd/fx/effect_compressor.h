#pragma once

// nn::atk::EffectCompressor: the sound library's compressor for the audio renderer (class name
// from RTTI; the library puts it in the audio toolkit's namespace). Only the parts decompiled so
// far are declared.

#include "nn/atk/atk_EffectBase.h"

namespace nn {
namespace atk {

class EffectCompressor : public EffectBase {
public:
    // (0x71000a9188, 0x71000a9190)
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);
};

}  // namespace atk
}  // namespace nn
