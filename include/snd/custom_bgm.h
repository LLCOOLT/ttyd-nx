#pragma once

// snd::CustomBGM: the game's background music player (RTTI: derived from snd::BGM). Besides the
// library's music it handles the train music, which fades with the distance to a position, and
// the music box, a voice the BGM pauses for. Only the parts the script natives use are declared.

#include "math/vector.h"
#include "snd/bgm.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class CustomBGM : public BGM {
public:
    // Pauses the music for the music box (0x710084a49c) and resumes it (0x710084a8b4).
    void PauseForMusicBox(f32 fade);
    void ResumeForMusicBox(f32 fade);
    // Plays the music box `id` (0x710084abf0).
    void PlayMusicBox(const char* id, f32 fade);
    // Stops the music box over `fade` milliseconds (inlined into its one caller, the StopMusicBox
    // native).
    void StopMusicBox(f32 fade);

    u8 pad_28[0x30 - 0x28];
    // The train music: its source, the distance at which it is quietest, the volume and the
    // low-pass filter there, and whether it is on.
    math::Vec3 m_TrainPos;
    f32 m_TrainMaxDist;
    f32 m_TrainMinVol;
    f32 m_TrainMaxLPF;
    u8 pad_4c[0x50 - 0x4c];
    bool m_TrainEnabled;
    u8 pad_51[0x58 - 0x51];
    // The music box voice.
    Handle m_MusicBox;
};

}  // namespace snd
