#pragma once

// snd::fx::FxWaveform: the waveform capture (class name from RTTI); snd::target::FxWaveformNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxWaveform : public FxBase {
public:
    FxWaveform(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Copies the samples captured since the last call to `buffers` (one per channel) and returns
    // how many there are of each channel.
    virtual s32 ReadSamples(s32** buffers) { return 0; }
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }
};

}  // namespace fx
}  // namespace snd
