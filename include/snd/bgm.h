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
    // One track of a piece of music.
    struct Channel {
        Handle m_Voice;          // 0x00
        // The flag name of the music it plays; PlayTimer compares it, bgm::Stop(ch, ...) empties it.
        char m_FlagName[0x40];   // 0x10
        f32 m_LpfBase;           // 0x50: added to SetLPF(ch, ...)'s value
        u8 pad_54[0x58 - 0x54];
        f32 m_TrackVolume;       // 0x58: the volume SetTrackVolume set
        f32 m_VolumeEx;          // 0x5c: the volume SetVolumeEx(ch, ...) set
        u8 pad_60[0x70 - 0x60];
    };

    static const s32 CHANNEL_COUNT = 6;

    // One piece of music on the stack.
    struct Entry {
        // The channel arguments index unsigned.
        Channel& GetChannel(u32 ch) { return m_Channels[ch]; }

        Channel m_Channels[CHANNEL_COUNT];  // 0x000
        u8 pad_2a0;
        // Set by MuteForFF, Mute, Pause and Pause2, cleared by the Resume functions.
        bool m_IsMutedForFF;  // 0x2a1
        bool m_IsMuted;       // 0x2a2
        bool m_IsPaused;      // 0x2a3
        bool m_IsPaused2;     // 0x2a4
        // The timer's music (PlayTimer): it sits over the music it interrupts, which the
        // functions without "Timer" in their name keep working on.
        bool m_IsTimer;  // 0x2a5
        u8 pad_2a6;
        bool m_IsTrain;  // 0x2a7: EnableTrain, DisableTrain
        u8 pad_2a8[0x2b8 - 0x2a8];
        // The parts of the "ctrl" music: the one playing and the one ChangeCtrlBGM asked for.
        s32 m_CtrlNo;      // 0x2b8
        s32 m_NextCtrlNo;  // 0x2bc
        // The position in the ctrl music, whole and fractional.
        s32 m_Measure;     // 0x2c0
        s32 m_Beat;        // 0x2c4
        s32 m_HalfBeat;    // 0x2c8
        f32 m_MeasureEx;   // 0x2cc
        f32 m_BeatEx;      // 0x2d0
        f32 m_HalfBeatEx;  // 0x2d4
        u8 pad_2d8[0x2e0 - 0x2d8];
        f32 m_ChangeTime;  // 0x2e0: restarted by ChangeCtrlBGM
        s32 m_Time;        // 0x2e4: GetTimeCtrlBGM (4 without music)
        bool m_NoBridge;   // 0x2e8: ChangeCtrlBGM's noBridge
        // PlayCtrlBGM's sync: music started in sync is not changed.
        s32 m_Sync;  // 0x2ec
        u8 pad_2f0[0x300 - 0x2f0];
    };

    BGM() : m_ChangeState(0), m_StopCount(0) {}
    virtual ~BGM();

    // Plays the music `id` under control of the "ctrl" data: `no` picks the part to start with,
    // `sync` starts it in time with the playing one (0x710006fc94).
    void PlayCtrlBGM(const char* id, bool sync, s32 no, s32 skip_time);
    // Loads the music of the list for a later Start; `ch` is the channel or -1 (0x710006fe70).
    void Prepare(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    bool IsPrepared();
    void Play(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    // Plays the list in time with the music playing (0x7100071bac, not decompiled yet).
    void PlaySync(const bgm::NameList& list, f32 fade, f32 dly, f32 vol);
    void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    // Stops the top music over `fade` milliseconds and removes it from the stack; without
    // `force` the timer's music stays.
    void Stop(f32 fade, bool force);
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

    // The per-frame update (0x710006ee24, not decompiled yet).
    virtual void Update();
    // The volumes of one channel of the current music, through the voice's
    // Param::SetVolumeEx (0x710007357c, not decompiled yet) and Param::SetVolumeExEx
    // (0x7100073690); the music under the timer's only takes them while muted or paused.
    virtual void SetTrackVolume(s32 ch, f32 vol, f32 fade);
    virtual void SetVolumeEx(s32 ch, f32 vol, f32 fade);

    std::vector<Entry> m_Stack;
    // Where ChangeCtrlBGM is (1: playing, 3: changing, 2: done).
    s32 m_ChangeState;
    // Cleared when Stop pops an entry.
    s32 m_StopCount;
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
