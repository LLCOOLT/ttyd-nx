#pragma once

// snd::fx::FxSpectrum: the spectrum meter (class name from RTTI); snd::target::FxSpectrumNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSpectrum : public FxBase {
public:
    // (0x71000add3c)
    ~FxSpectrum() override;
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }
};

}  // namespace fx
}  // namespace snd
