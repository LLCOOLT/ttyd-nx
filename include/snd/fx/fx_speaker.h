#pragma once

// snd::fx::FxSpeaker: the speaker level meter (class name from RTTI); snd::target::FxSpeakerNX is its back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSpeaker : public FxBase {
public:
    FxSpeaker(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /**
     * The level of filter `index` (0: the plain signal, 1 and 2: the band passes at 2 and 4 kHz) on
     * channel `channel` of the front pair, in decibels.
     */
    virtual f32 GetLevel(s32 index, s32 channel) { return 0.0f; }
};

}  // namespace fx
}  // namespace snd
