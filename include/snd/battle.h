#pragma once

// snd::Battle: the battle music (RTTI class name). It plays the battle's music and keeps handles
// to the two voices of the current track. Only the parts the script natives use are declared.

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Battle {
public:
    virtual ~Battle();

    // Plays the battle music of flag `flag_name` (0x71007eac44); the natives pass `resume` false.
    void Play(const char* flag_name, bool resume);
    // Stops it over `fade` milliseconds (0x71007eaaf8).
    void Stop(f32 fade);
    // Sets the volume of the battle music (0x71007eaee0).
    void SetVolume(f32 vol, f32 fade);

    u8 pad_08[0x270 - 0x08];
    // The voices of the playing track.
    Handle m_Voice;
    Handle m_SubVoice;
    u8 pad_290[0x2af - 0x290];
    // Whether the normal battle music plays (the btl native IsNormalBGM).
    bool m_NormalBGM;
};

// The battle music, created with the sound manager (0x71025dbb90). Defined with snd::GogoS, whose
// unit and the natives' reach it directly.
extern __attribute__((visibility("hidden"))) Battle* g_Battle;

}  // namespace snd
