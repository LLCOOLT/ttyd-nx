#pragma once

// snd::Manager: the sound library's root object, which owns the pools of slots, voices, actors,
// listeners and signals (snd::fnd::FastAlloc). Only the parts decompiled so far are declared.

#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Actor;
class EffectSignal;
class Listener;
class SeqVoice;
class Slot;
class SoundSignal;
class VibVoice;
class Voice;

namespace data {
class SeqVoiceBuffer;
class VibrationBuffer;
class VoiceBuffer;
}  // namespace data

class Bus;
class Effect;

namespace fx {
class FxBase;
}  // namespace fx

namespace evt {
class Manager;
}  // namespace evt

// The bus and effect set-ups (RTTI class names). Only the parts the API uses are declared.
class Bus {
public:
    virtual ~Bus();

    // Switches to the set-up `id` (0x7100098128).
    void Change(s32 mode, const char* id);
};

class Effect {
public:
    virtual ~Effect();

    // Switches to the set-up `id` (0x71000299d4) and sets a parameter of a bus (0x7100029c24).
    void Change(s32 mode, const char* id);
    void SetParam(s32 bus, s32 param, f32 value, f32 fade);
};

// How a voice is to be played: its fade-in, delay and volume, the three play parameters of the
// snd::se functions (`mode`, `flags`, `id`) and whether it is only prepared. The fade is copied
// member by member (the plain assignment), not with Fade::Assign.
struct PlayParam {
    PlayParam(Fade fade, f32 delay, f32 volume, s32 mode, u32 flags, s32 id) : m_Fade(0.0f) {
        m_Count = 0;
        m_NoSlot = false;
        m_NoActor = false;
        m_Prepare = false;
        m_Fade = fade;
        m_Delay = delay;
        m_Volume = volume;
        m_Restart = false;
        m_Mode = mode;
        m_Flags = flags;
        m_Id = id;
    }

    Fade m_Fade;
    f32 m_Delay;
    f32 m_Volume;
    bool m_Restart;
    s32 m_Mode;
    u32 m_Flags;
    s32 m_Id;
    bool m_NoSlot;
    bool m_NoActor;
    bool m_Prepare;
    // Counted up by the manager while it plays the voice.
    s32 m_Count;
};

class Manager {
public:
    class PlayList;

    virtual ~Manager();

    // Handles to the voice and the mixer slot called `name` (0x7100037d08, 0x7100037bb0).
    VoiceHandle GetVoiceHandle(const char* name);
    SlotHandle GetSlotHandle(const char* name);
    // A handle to the voice called `name` that `actor` plays (0x7100037c70).
    VoiceHandle GetVoiceHandle(const char* name, Handle& actor);
    // Stops the sound effects of `actor` (0x71000373d0).
    void StopAllSE(Fade fade, Handle actor);
    // Restarts the sequence voice `label` (0x71000375c0).
    void ResetSeqVoice(const char* label);
    // Kills every sound effect (0x71000321f4).
    void KillAllSE();
    // Stops the voice `voice` of `actor` over `fade`, without its release if `noRelease`
    // (0x7100037338); stops every sound effect (0x7100037448); kills a voice at once
    // (0x71000374e4); whether a voice plays (0x7100037550).
    void StopVoice(Handle& voice, Fade fade, Handle actor, bool noRelease);
    void StopAllSE(Fade fade);
    void KillVoice(Handle& voice, Handle actor);
    bool IsActiveVoice(Handle& voice);
    // Takes back an effect it made (0x7100039634).
    void ReleaseFx(fx::FxBase* fx);
    // A handle to the actor `name` (0x71000379a4); the sound signals take the default one.
    Handle GetActorHandle(const char* name, s32 group, s32 index);
    // Makes a sound signal and starts it (0x710003a0d4); takes one back (0x710003ab48).
    Handle CreateSoundSignal(const char* name = nullptr, s32 group = 1, s32 index = 1);
    void ReleaseSoundSignal(SoundSignal* signal);
    // Takes back the sound signal a handle names (0x710003a2a0).
    void ReleaseSoundSignal(Handle& signal);
    // Plays the voice `name` with the replace flag `flag_name` (hashed with fnd::CalcCrc32), for
    // `actor`, or at a position (0x7100033470, 0x710003697c).
    VoiceHandle PlayVoice(const Handle& owner, const char* name, const char* flag_name, const char* sub_name,
                          const Handle& actor, const PlayParam& param, const Handle& listener);
    VoiceHandle PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                             const char* sub_name, const PlayParam& param);

    // The library's manager (0x71024d41d0).
    static Manager* s_Instance;

    // While set, CreateSoundSignal hands out empty handles.
    bool m_Finalized;
    u8 pad_09[0x968 - 0x09];
    Effect* m_Effect;
    Bus* m_Bus;
    u8 pad_978[0x980 - 0x978];
    evt::Manager* m_EvtManager;
    u8 pad_988[0xd8c - 0x988];
    // Which battle music the badge selects (1: the original game's) and whether the moon
    // variants of the music play (1); set by the snd natives.
    s32 m_BadgeBGMMode;
    s32 m_MoonMode;
};

// The manager, as kept with the game's other start-up objects (0x7102525000).
extern Manager* g_Manager;

}  // namespace snd
