#pragma once

// snd::fx::FxCompressor: the compressor (class name from RTTI); snd::target::FxCompressorNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxCompressor : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
};

}  // namespace fx
}  // namespace snd
