#pragma once

// snd::fx::FxMultiBridge: the multi-bus bridge (class name from RTTI); snd::target::FxMultiBridgeNX is
// its back-end version. It holds handles to up to m_Count other effects of its own type and passes
// its updates on to them; the back end runs their user effects in its own.

#include "snd/fnd/mutex.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxMultiBridge : public FxBase {
public:
    FxMultiBridge(Manager* owner, const char* name, s32 type, s32 option, s32 count);
    ~FxMultiBridge() override;

    void Release() override;
    /** Updates each effect on the bridge. */
    void Update() override;
    SND_RUNTIME_TYPEINFO(FxBase)
    void UpdateTime(f32 time) override;
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /**
     * Puts the effect `handle` names on the bridge, in the first free place; it must be of the
     * bridge's type. False if it is not, or the bridge is full.
     */
    virtual bool Add(Handle handle);
    /** Takes the effect off the bridge, moving the ones after it up. False if it is not on it. */
    virtual bool Remove(Handle handle);

    // The places on the bridge, and the effects in them (an invalid handle for a free place).
    s32 m_Count;
    Handle* m_Effects;
    fnd::Mutex m_Mutex;
};

}  // namespace fx
}  // namespace snd
