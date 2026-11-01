#pragma once

// snd::BGM: the sound library's background music (RTTI class name). It keeps a stack of entries,
// one per piece of music that was played over another; the top one plays. The library's one
// instance is reached through the snd::bgm functions (include/snd/snd.h). Only the parts
// decompiled so far are declared.

#include <vector>

#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "types.h"

namespace snd {

class BGM {
public:
    // One piece of music on the stack.
    struct Entry {
        // Its voice.
        Handle m_Voice;
        u8 pad_10[0x300 - 0x10];
    };

    BGM() : m_ChangeState(0) {}
    virtual ~BGM();

    // Plays the music `id` under control of the "ctrl" data: `no` picks the part to start with,
    // `sync` starts it in time with the playing one (0x710006fc94).
    void PlayCtrlBGM(const char* id, bool sync, s32 no, s32 skip_time);
    // Loads the music of the list for a later Start; `ch` is the channel or -1 (0x710006fe70).
    void Prepare(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    bool IsPrepared();
    void Play(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    // Stops the top music over `fade` milliseconds; `pop` also removes it from the stack.
    void Stop(f32 fade, bool pop);
    void Mute(f32 fade);
    void ResumeMute(f32 fade);
    // The mute a fanfare puts on the music while it plays (0x7100072438, 0x7100071288).
    void MuteForFF(f32 fade);
    void ResumeMuteForFF(f32 fade);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Pause2(f32 fade);
    void ResumePause2(f32 fade);
    void SetVolume(f32 vol, f32 fade);
    void SetVolumeEx(f32 vol, f32 fade);
    f32 GetVolume();
    void SetVolume(s32 ch, f32 vol, f32 fade);
    void SetPan(f32 pan, f32 fade);
    void SetSurroundPan(f32 pan, f32 fade);
    void SetPitch(f32 pitch, f32 fade);
    f32 GetPitch();
    void SetLPF(f32 lpf, f32 fade);
    void SetLPFEx(f32 lpf, f32 fade);
    void Silent(f32 rate, f32 fade);
    void StopTimer(f32 fade);
    void SetVolumeTimer(f32 vol, f32 fade);
    f32 GetVolumeTimer();
    void PrepareBeat(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void PlayBeat(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void CleanStack();

    // Stops and removes every piece of music on the stack (0x710006ece8).
    void Clear(f32 fade);

    std::vector<Entry> m_Stack;
    // Where ChangeCtrlBGM is (2: done).
    s32 m_ChangeState;
};

namespace bgm {

// The library's BGM: set (0x710006eda0), created (0x710006edac), destroyed (0x710006ede4), read
// (0x710006ee18).
void SetInstance(BGM* bgm);
void Create();
void Destroy();
BGM* GetInstance();

}  // namespace bgm

}  // namespace snd
