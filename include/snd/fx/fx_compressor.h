#pragma once

// snd::fx::FxCompressor: the compressor (class name from RTTI); snd::target::FxCompressorNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

// The compressor's parameters in the sound data: times in milliseconds.
struct CompressorParam {
    s32 attackTime;
    s32 releaseTime;
    f32 threshold;
    f32 ratio;
    f32 outGain;
    bool makeupGainEnabled;
};

class FxCompressor : public FxBase {
public:
    FxCompressor(Manager* owner, const char* name, s32 type);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const CompressorParam* param) {}
};

}  // namespace fx
}  // namespace snd
