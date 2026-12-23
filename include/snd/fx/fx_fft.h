#pragma once

// snd::fx::FxFFT: the FFT analysis (class name from RTTI); snd::target::FxFFTNX is its back-end version.
// It analyses its bus and drives the bands of up to two equalisers from the levels it finds.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxFFT : public FxBase {
public:
    /** The equalisers it drives: `eq` first, then `eq2` (either may be empty). */
    FxFFT(Manager* owner, const char* name, Handle eq, s32 type, s32 option);
    FxFFT(Manager* owner, const char* name, Handle eq, Handle eq2, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    Handle m_EQ;
    Handle m_EQ2;
};

}  // namespace fx
}  // namespace snd
