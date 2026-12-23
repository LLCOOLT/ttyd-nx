#pragma once

// snd::CustomBGM: the game's background music player (RTTI: derived from snd::BGM). Besides the
// library's music it handles the train music, which fades with the distance to a position, and
// the music box, a voice the BGM pauses for. Only the parts the script natives use are declared.

#include <list>

#include "math/vector.h"
#include "snd/bgm.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class CustomBGM : public BGM {
public:
    // Out of line for the vtable's sake (see snd::Gobj), inlined by the link.
    CustomBGM();
    ~CustomBGM() override;  // 0x7100849b24 (deleting 0x7100849c34)
    // The library's update, then the flags of the voices that started playing, and the music box
    // stopped unless it is kept (0x7100849c78).
    void Update() override;
    // Through GogoS, which merges the badge's channels (0x710084a48c).
    void SetTrackVolume(s32 ch, f32 vol, f32 fade) override;
    // The train music fades with the listener's distance to m_TrainPos (0x710084a038).
    void UpdateTrain(Entry& entry) override;
    // Keep each voice with its flag name, for Update to set the flag once it is heard
    // (0x710084a2bc, 0x710084a3a4).
    void OnPrepare(Voice* voice, const char* flag_name) override;
    void OnPlay(Voice* voice, const char* flag_name) override;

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
    f32 m_TrainMaxDist = 40.0f;
    f32 m_TrainMinVol = 0.5f;
    f32 m_TrainMaxLPF = 0.5f;
    u8 pad_4c[0x50 - 0x4c];
    bool m_TrainEnabled = false;
    u8 pad_51[0x58 - 0x51];
    // The music box voice.
    Handle m_MusicBox;  // 0x58
    // A voice prepared to take the place of a channel's (GogoS::ChangeBadgeBGM,
    // ResumeForMusicBox), with the flag name of its music.
    struct PendingVoice {
        Handle m_Voice;
        char m_FlagName[0x40];
    };
    // Update stops the music box unless this is set.
    bool m_KeepMusicBox = false;  // 0x68
    u8 pad_69[0x70 - 0x69];
    std::list<PendingVoice*> m_PendingVoices;  // 0x70
};
static_assert(sizeof(CustomBGM) == 0x90, "CustomBGM layout");
static_assert(offsetof(CustomBGM, m_MusicBox) == 0x58, "CustomBGM layout");
static_assert(offsetof(CustomBGM, m_PendingVoices) == 0x70, "CustomBGM layout");

}  // namespace snd
