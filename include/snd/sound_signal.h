#pragma once

// snd::SoundSignal: a sound object that follows a target outside the library (an effect, a model,
// a menu), playing the sounds its signal data names when the target's animation reaches them
// (class name from RTTI). snd::Manager::CreateSoundSignal makes one; the target implements
// snd::SoundSignalTarget. Only the parts decompiled so far are declared.

#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class SoundSignalTarget;

class SoundSignal : public Obj, public Param, public HandlePtr {
public:
    // (0x7100050b14)
    ~SoundSignal() override;

    // Takes the default actor, once (0x7100052e94). The game calls these three on the result of a
    // handle's GetPtr() and keeps the cast's null test, so they are static: a member call would let
    // the compiler assume `this` is not null.
    static void Start(SoundSignal* signal);
    // Follows `target` with the signal data called `name` (0x71000542c0).
    static void SetTarget(SoundSignal* signal, SoundSignalTarget* target, const char* name);
    // Stops the sounds it plays (0x7100052cf8).
    void Stop();
    // Stops the signal and gives it back to the manager (0x7100052e64).
    static void Destroy(SoundSignal* signal);
    // Plays the sounds of animation `name` of `target` on channel `index` (0x71000530e0), and
    // stops those of channel `index`, killing them at once if `kill`, else over `fade` frames
    // (0x71000533f4).
    static void StartAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopAnime(SoundSignal* signal, s32 index, bool kill, f32 fade);
    // The name added to the signal data's (0x7100052f70); turns the control `name` on or off
    // without playing it (0x71000556d0); stops the sounds it plays over `fade` (0x71000554cc).
    static void SetAddName(SoundSignal* signal, const char* name);
    static void SetCtrlNameNoPlay(SoundSignal* signal, const char* name, bool on);
    static void Stop(SoundSignal* signal, f32 fade);

    u8 pad_8a0[0x8b0 - 0x8a0];
    SoundSignalTarget* m_Target;
    u8 pad_8b8[0x8c8 - 0x8b8];
    Handle m_Actor;
    u8 pad_8d8[0x8e8 - 0x8d8];
    bool m_Started;
    u8 pad_8e9[0x9b1 - 0x8e9];
    bool m_Destroyed;
};

}  // namespace snd
