#pragma once

// snd::target::FxCompressorNX: the compressor effect in the back end (class name from RTTI), an nn::atk effect of the audio renderer.

#include "snd/fx/fx_compressor.h"

namespace snd {
namespace target {

class FxCompressorNX : public fx::FxCompressor {
public:
    ~FxCompressorNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCompressor)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
