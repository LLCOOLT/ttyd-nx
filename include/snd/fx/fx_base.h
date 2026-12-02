#pragma once

// snd::fx::FxBase: an effect on a bus (class name from RTTI). Each kind of effect (snd::fx::FxReverb,
// FxDelay, ...) derives from it, and the back end's version of each (snd::target::FxReverbNX, ...)
// from that; the back-end object is m_Target. Like the other sound objects it joins snd::Obj,
// snd::Param and snd::HandlePtr. Only the parts decompiled so far are declared.

#include "snd/fnd/list.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

namespace target {
class FxBase;
}  // namespace target

namespace fx {

class FxBase : public Obj, public Param, public HandlePtr {
public:
    // (0x71000251f4)
    FxBase(Manager* owner, const char* name, s32 type, s32 option);
    // (0x7100025294)
    ~FxBase() override;

    // Gives the effect back to its manager (0x71000254cc).
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO_ROOT()

    // Moves the effect's volume by `time` milliseconds.
    virtual void UpdateTime(f32 time) { UpdateVolume(time); }
    virtual void Apply() {}
    // The bus and channel the effect is on; an aux bus sets m_IsAux.
    virtual bool IsAux() const { return m_IsAux; }
    virtual void SetBus(s32 bus, s32 ch) {
        m_Bus = bus;
        m_Channel = ch;
        m_IsAux = false;
    }
    virtual void SetAuxBus(s32 bus, s32 ch) {
        m_Bus = bus;
        m_Channel = ch;
        m_IsAux = true;
    }
    virtual s32 GetBus() const { return m_Bus; }
    virtual s32 GetAuxBus() const { return m_Bus; }
    virtual s32 GetChannel() const { return m_Channel; }
    virtual s32 GetType() const { return m_Type; }
    virtual void* GetTarget() const { return m_Target; }
    // Passes the signal through untouched (only the equaliser's back end implements it).
    virtual void SetBypass(bool bypass) {}
    virtual bool IsBypassed() const { return false; }
    // Switch the effect on and off in the back end.
    virtual void Enable();
    virtual void Disable();
    virtual bool IsRemovable();

    fnd::ListNode<FxBase> m_Node;
    target::FxBase* m_Target;
    bool m_IsAux;
    s32 m_Bus;
    s32 m_Channel;
    s32 m_Type;
    s32 m_Option;
    // The back end's work memory for the effect and its size.
    size_t m_WorkSize;
    void* m_Work;
};

}  // namespace fx
}  // namespace snd
