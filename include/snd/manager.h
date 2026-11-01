#pragma once

// snd::Manager: the sound library's root object, which owns the pools of slots, voices, actors,
// listeners and signals (snd::fnd::FastAlloc). Only the parts decompiled so far are declared.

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

class Manager {
public:
    class PlayList;

    virtual ~Manager();

    // Handles to the voice and the mixer slot called `name` (0x7100037d08, 0x7100037bb0).
    VoiceHandle GetVoiceHandle(const char* name);
    SlotHandle GetSlotHandle(const char* name);
    // Restarts the sequence voice `label` (0x71000375c0).
    void ResetSeqVoice(const char* label);
    // Kills every sound effect (0x71000321f4).
    void KillAllSE();

    // The library's manager (0x71024d41d0).
    static Manager* s_Instance;

    u8 pad_08[0x968 - 0x08];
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
