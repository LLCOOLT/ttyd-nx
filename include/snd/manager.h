#pragma once

// snd::Manager: the sound library's root object, which owns the pools of slots, voices, actors,
// listeners and signals (snd::fnd::FastAlloc). Only the parts decompiled so far are declared.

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

class Manager {
public:
    class PlayList;

    virtual ~Manager();
};

}  // namespace snd
