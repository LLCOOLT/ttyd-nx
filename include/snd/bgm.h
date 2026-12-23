#pragma once

// snd::BGM: the sound library's background music (RTTI class name). It keeps a stack of entries,
// one per piece of music that was played over another; the top one plays. The library's one
// instance is reached through the snd::bgm functions (include/snd/snd.h). Only the parts
// decompiled so far are declared.

#include <vector>

#include "snd/group_ctrl.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"
#include "types.h"

namespace snd {

class Voice;

// data::CtrlBgmData and data::GetCtrlBgmData (0x7100089920) are in snd/group_ctrl.h.

class BGM {
public:
    // One track of a piece of music.
    struct Channel {
        Channel()
            : m_Voice(),
              m_FlagName(),
              m_LpfBase(0.0f),
              m_Volume(0.0f),
              m_TrackVolume(0.0f),
              m_VolumeEx(0.0f),
              m_SavedSilent(0.0f),
              m_SavedMuteVolume(0.0f),
              m_SavedPauseVolume(0.0f),
              m_PlayTime(0.0f) {}

        Handle m_Voice;          // 0x00
        // The flag name of the music it plays; PlayTimer compares it, bgm::Stop(ch, ...) empties it.
        char m_FlagName[0x40];   // 0x10
        f32 m_LpfBase;           // 0x50: added to SetLPF(ch, ...)'s value
        f32 m_Volume;            // 0x54: the volume SetVolume(ch, ...) set
        f32 m_TrackVolume;       // 0x58: the volume SetTrackVolume set
        f32 m_VolumeEx;          // 0x5c: the volume SetVolumeEx(ch, ...) set
        // The silence, mute and pause volumes of the voice, saved while the music box plays
        // (CustomBGM::PauseForMusicBox, which saves the voice's VolumeExEx in m_VolumeEx).
        f32 m_SavedSilent;       // 0x60
        f32 m_SavedMuteVolume;   // 0x64
        f32 m_SavedPauseVolume;  // 0x68
        // The voice's play time, taken each frame (UpdateCtrlBGM).
        f32 m_PlayTime;  // 0x6c
    };

    static const s32 CHANNEL_COUNT = 6;

    // One piece of music on the stack.
    struct Entry {
        Entry()
            : m_StartOnPrepared(false),
              m_IsMutedForFF(false),
              m_IsMuted(false),
              m_IsPaused(false),
              m_IsPaused2(false),
              m_IsTimer(false),
              m_IsBeat(false),
              m_IsTrain(false),
              m_Keep(false),
              m_CtrlData(nullptr),
              m_CtrlNo(0),
              m_NextCtrlNo(0),
              m_Measure(0),
              m_Beat(0),
              m_HalfBeat(0),
              m_MeasureEx(0.0f),
              m_BeatEx(0.0f),
              m_HalfBeatEx(0.0f),
              m_FadeOutWait(0),
              m_ChangeWait(0),
              m_ChangeTime(0.0f),
              m_Time(0),
              m_NoBridge(false),
              m_Sync(0),
              m_Unk2F0() {}

        // The channel arguments index unsigned.
        Channel& GetChannel(u32 ch) { return m_Channels[ch]; }

        Channel m_Channels[CHANNEL_COUNT];  // 0x000
        // Set by Play, PlaySync and PlayBeat: UpdateCtrlBGM starts the voices once they are all
        // prepared.
        bool m_StartOnPrepared;  // 0x2a0
        // Set by MuteForFF, Mute, Pause and Pause2, cleared by the Resume functions.
        bool m_IsMutedForFF;  // 0x2a1
        bool m_IsMuted;       // 0x2a2
        bool m_IsPaused;      // 0x2a3
        bool m_IsPaused2;     // 0x2a4
        // The timer's music (PlayTimer): it sits over the music it interrupts, which the
        // functions without "Timer" in their name keep working on.
        bool m_IsTimer;  // 0x2a5
        // Beat music (PrepareBeat, PlayBeat): its beat is taken from channel 0.
        bool m_IsBeat;   // 0x2a6
        bool m_IsTrain;  // 0x2a7: EnableTrain, DisableTrain
        // Keeps the entry on the stack after its voices end (CustomBGM::PauseForMusicBox sets
        // it, ResumeForMusicBox clears it).
        bool m_Keep;  // 0x2a8
        u8 pad_2a9[0x2b0 - 0x2a9];
        // The ctrl or beat music's data.
        const data::CtrlBgmData* m_CtrlData;  // 0x2b0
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
        // The beats left until the old part fades out and until the new part starts.
        s32 m_FadeOutWait;  // 0x2d8
        s32 m_ChangeWait;   // 0x2dc
        f32 m_ChangeTime;  // 0x2e0: restarted by ChangeCtrlBGM
        s32 m_Time;        // 0x2e4: GetTimeCtrlBGM (4 without music)
        bool m_NoBridge;   // 0x2e8: ChangeCtrlBGM's noBridge
        // PlayCtrlBGM's sync: music started in sync is not changed.
        s32 m_Sync;  // 0x2ec
        Handle m_Unk2F0;  // 0x2f0
    };

    // (0x710006ec60)
    BGM();
    virtual ~BGM();

    // Plays the music `id` under control of the "ctrl" data: `no` picks the part to start with,
    // `sync` starts it in time with the playing one (0x710006fc94).
    void PlayCtrlBGM(const char* id, s32 sync, s32 no, s32 skip_time);
    // Loads the music of the list for a later Start; `ch` is the channel or -1 (0x710006fe70).
    void Prepare(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    bool IsPrepared();
    // True if the music already plays (nothing new started). `resume` resumes music that is
    // muted or paused instead of comparing it (0x7100070d14).
    bool Play(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    // Plays the music `flag_name` unless the timer's music plays; false if it did not start
    // (0x7100070c90).
    bool Play(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    // Whether the top of the stack is the timer's music (0x710006fe4c).
    bool IsActiveTimer();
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

    // Whether channel 0, or channel `ch`, of the top music plays (0x7100072c78, 0x7100072cd8),
    // and the play time of channel 0 (0x710007224c).
    bool IsActive();
    bool IsActive(s32 ch);
    f32 GetPlayTime();

    // Stops and removes every piece of music on the stack (0x710006ece8).
    void Clear(f32 fade);

    // The per-frame update (0x710006ee24, not decompiled yet).
    virtual void Update();
    // The volumes of one channel of the current music, through the voice's
    // Param::SetVolumeEx (0x710007357c, not decompiled yet) and Param::SetVolumeExEx
    // (0x7100073690); the music under the timer's only takes them while muted or paused.
    virtual void SetTrackVolume(s32 ch, f32 vol, f32 fade);
    virtual void SetVolumeEx(s32 ch, f32 vol, f32 fade);
    // Slots 5-7: empty hooks (0x71000757c0, 0x71000767c8, 0x71000767cc). UpdateTrain is called
    // each frame for the top entry while its train music is on (CustomBGM overrides it).
    virtual void UpdateTrain(Entry& entry);
    // Called with each voice the music prepares, and each one it starts, with its flag name.
    virtual void OnPrepare(Voice* voice, const char* flag_name);
    virtual void OnPlay(Voice* voice, const char* flag_name);

    // The ctrl music's update, called by Update (0x710006f280).
    void UpdateCtrlBGM();
    // The beat of the voice's play position at `bpm` beats a minute, within `beats` (-1 before it
    // plays) (0x710006fbe0).
    s32 CalcBeat(Handle& voice, s32 bpm, s32 beats);
    // Pushes a new entry for the list, or loads the list into the top one (0x71000700a4,
    // 0x710007058c).
    void PrepareNew(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    void PrepareReplace(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 ch);
    // Stops one channel of the top music; channel 0 stops it all (0x710007193c).
    void StopChannel(s32 ch, f32 fade);
    // The parts of PlayAdd, PlaySync and PlayAddSync that start the voices (0x7100071a28,
    // 0x7100071cd0, 0x71000722bc).
    void PlayAddNew(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void PlaySyncNew(const bgm::NameList& list, s32 skip_time, f32 fade, f32 dly, f32 vol);
    void PlayAddSyncNew(s32 ch, const char* flag_name, s32 skip_time, f32 fade, f32 dly, f32 vol);
    void SetMuteVolume(f32 vol, f32 fade);
    // Whether a channel of the top music plays unmuted and unpaused, and that channel's stop time
    // (0x7100073ebc, 0x71000740ec).
    bool IsPlaying();
    f32 GetStopTime();
    // The flag name of the top music while it plays (0x710007433c).
    const char* GetCurrentBGM();
    // Pushes the timer's music (0x7100074fbc).
    void PlayTimer(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
    void SetVolumeExTimer(f32 vol, f32 fade);

    std::vector<Entry> m_Stack;
    // Where the ctrl music is (1: waiting to start, 3: ChangeCtrlBGM waits for its beat,
    // 4: bridging to the next part, 2: done).
    s32 m_ChangeState;
    // Cleared when Stop pops an entry.
    s32 m_StopCount;
};
static_assert(sizeof(BGM::Channel) == 0x70, "BGM::Channel layout");
static_assert(offsetof(BGM::Channel, m_LpfBase) == 0x50, "BGM::Channel layout");
static_assert(offsetof(BGM::Channel, m_PlayTime) == 0x6c, "BGM::Channel layout");
static_assert(sizeof(BGM::Entry) == 0x300, "BGM::Entry layout");
static_assert(offsetof(BGM::Entry, m_IsTrain) == 0x2a7, "BGM::Entry layout");
static_assert(offsetof(BGM::Entry, m_MeasureEx) == 0x2cc, "BGM::Entry layout");
static_assert(offsetof(BGM::Entry, m_Sync) == 0x2ec, "BGM::Entry layout");

namespace bgm {

// The library's BGM: set (0x710006eda0), created (0x710006edac), destroyed (0x710006ede4), read
// (0x710006ee18).
void SetInstance(BGM* bgm);
BGM* Create();
void Destroy();
BGM* GetInstance();

}  // namespace bgm

}  // namespace snd
