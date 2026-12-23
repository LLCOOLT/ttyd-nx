#pragma once

// snd::Game: the sound library's game interface (class name from RTTI, vtable 0x7100e981f8). It
// owns the library's players (the music, the environment music, the wind, the fanfares, the
// environment sounds and the group control stack), the field's sound set-up from the
// dispositions (snd::data::DisposData: the music, effects, aux buses, surround, events, sound
// triggers and action sets), the volumes and pitch of the four master slots, the listener and the
// scene skips. The game derives snd::GogoS from it (include/snd/gogo_s.h). The free functions of
// include/snd/snd.h reach the instance through s_Instance.

#include "nn/os/os_SystemEvent.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class BGM;
class Env;
class EnvBGM;
class FF;
class GroupCtrl;
class Wind;

namespace data {
struct BusData;
struct EffectData;
struct SurroundData;
struct GroupData;
struct FinalMixData;
}  // namespace data

class Game {
public:
    // The dispositions name four events, sound triggers and action sets each.
    static const s32 DISPOS_EVENT_COUNT = 4;

    // (0x7100085bb4)
    Game();
    // Finalizes the players if Initialize ran (0x7100085cd0).
    virtual ~Game();

    // Creates the players and starts the audio device notification, once (0x7100085d8c); resets
    // and destroys them (0x7100085dfc).
    virtual void Initialize();
    virtual void Finalize();
    // The work of a frame: the output device, the master volume, the players and the master
    // slots (0x7100085f38).
    virtual void Update();
    // Updates the environment music, the environment sounds and the wind (0x7100086494).
    virtual void UpdateEnv();
    // The speed the voices of the master slots play at (1.0f) (0x7100088ea4).
    virtual f32 GetPlaySpeed();
    // Leaving the field: the music (0x71000864d8) and the rest, the sound effects but the
    // persistent ones and those whose data keeps them (0x710008653c).
    virtual void ExitField(f32 fade);
    virtual void ExitFieldSE(f32 fade);
    // The field's sound effects around a battle: pausing them, stopping those of the field and
    // of the battle that are not paused, resuming them (0x7100086ba0-0x710008710c).
    virtual void PauseFieldSE(f32 fade);
    virtual void StopFieldSE(f32 fade);
    virtual void StopBattleSE(f32 fade);
    virtual void ResumeFieldSE(f32 fade);
    // Creates the final mix, sets the default surround and the vibration surround and switches
    // the effects off (0x710008763c).
    virtual void Setup();
    // Moves the listener to (x, y, z) facing `dir` (degrees); a jump of the listener ducks the
    // ambience (0x7100087858). The second form is the listener of the sound signals, which turns
    // the other way (0x7100087a28).
    virtual void SetListener(f32 x, f32 y, f32 z, f32 dir);
    virtual void SetSubListener(f32 x, f32 y, f32 z, f32 dir);
    // The names of the four master slots: "BGM_Master", "FF_Master", "SE_Master" and
    // "AMB_Master" (0x71003c6e84-0x71003c6ea8).
    virtual const char* GetBGMSlotName();
    virtual const char* GetFFSlotName();
    virtual const char* GetSESlotName();
    virtual const char* GetAmbSlotName();

    // Points s_Instance at `game` (0x7100085d7c); GogoS's constructor passes itself, its
    // destructor null.
    void SetInstance(Game* game);
    // Stops everything, waits for the group loads and switches the effects and buses to "None"
    // (0x7100085e58).
    void Reset();
    // The volumes and pitches of the master slots (0x7100086074).
    void UpdateMasterSlots();
    // Kills the field's sounds (0x7100086760) and stops the battle's (0x71000868c4).
    void KillFieldSounds();
    void StopAllBattleSE(f32 fade);
    // Stops every player and every voice over `fade` (0x7100086a3c).
    void StopAll(f32 fade);
    // Leaves the field's set-up: its sounds, its groups, its events and the slot volumes
    // (0x7100087274).
    void ResetField();
    // Switches the effects to the effect data `id` (0x7100087730), back to the one before
    // (0x7100087c2c).
    void SetupEffect(const char* id);
    void RestoreEffect();
    // The surround for a battle and back (0x71000877d0, 0x7100087ed4).
    void ChangeSurround(const char* surround, const char* vibration);
    void RestoreSurround();
    // The parts of the disposition `name`: its music over `fade` (0x7100087a38), its aux bus
    // (0x7100087c48), surround (0x7100087d78) and events (0x7100087f44).
    void PlayBGM(const char* name, f32 fade);
    void SetupAuxBus(const char* name);
    void SetupSurround(const char* name);
    void SetupEvent(const char* name);
    // Stops the voices started during the skipped part of a scene (0x710008847c).
    void DoneSkip(f32 fade);

    // The library's game (0x71024f4d08).
    static Game* s_Instance;

    BGM* m_BGM;                    // 0x08
    EnvBGM* m_EnvBGM;              // 0x10
    Wind* m_Wind;                  // 0x18
    FF* m_FF;                      // 0x20
    Env* m_Env;                    // 0x28
    GroupCtrl* m_GroupCtrl;        // 0x30
    void* m_Reserved38;            // 0x38
    void* m_Reserved40;            // 0x40
    bool m_Initialized;            // 0x48
    // The final mix (snd::fx::FxFinalMix) and its filter: on only for the speakers.
    Handle m_FinalMix;             // 0x50
    Handle m_FinalMixFilter;       // 0x60
    // The master slots silenced: the music, the ambience, the sound effects and the fanfares;
    // the music only lowered.
    bool m_MuteBGM;                // 0x70
    bool m_MuteAmb;                // 0x71
    bool m_MuteSE;                 // 0x72
    bool m_LowerBGM;               // 0x73
    bool m_FinalMixEnabled;        // 0x74
    // The output is the headphone jack ("AudioStereoJackOutput").
    bool m_Headphone;              // 0x75
    // Whether the play speed sets the pitch of the music, the fanfares and the sound effects.
    bool m_PitchCtrlBGM;           // 0x76
    bool m_PitchCtrlFF;            // 0x77
    bool m_PitchCtrlSE;            // 0x78
    // Passed as the last argument of the sound archive's load (snd::SetupThread; provisional
    // name).
    bool m_ContentArchive;         // 0x79
    u8 pad_7a[0x80 - 0x7a];
    // The set-ups in use (the entries of "snd::data::s_effectDataList", "s_auxBusDataList",
    // "s_surroundDataList" and "s_groupDataList") and the ones before them.
    const data::EffectData* m_Effect;              // 0x80
    void* m_Reserved88;                            // 0x88
    const data::BusData* m_AuxBus;                 // 0x90
    const data::SurroundData* m_Surround;          // 0x98
    const data::SurroundData* m_VibrationSurround; // 0xa0
    const data::GroupData* m_Group;                // 0xa8
    // The equaliser data of the effect buses (GogoS::ChangeFxEQ), and the one before it (0xd8).
    const data::FinalMixData* m_FinalMixData;      // 0xb0
    const data::EffectData* m_PrevEffect;              // 0xb8
    const data::BusData* m_PrevAuxBus;                 // 0xc0
    const data::SurroundData* m_PrevSurround;          // 0xc8
    const data::SurroundData* m_PrevVibrationSurround; // 0xd0
    const data::FinalMixData* m_PrevFinalMixData;      // 0xd8
    // What SetupEvent started: events, sound triggers and action sets.
    Handle m_Events[DISPOS_EVENT_COUNT];      // 0xe0
    Handle m_Triggers[DISPOS_EVENT_COUNT];    // 0x120
    Handle m_ActionSets[DISPOS_EVENT_COUNT];  // 0x160
    // ExitField clears the music.
    bool m_CheckStopBGM;           // 0x1a0
    u8 pad_1a1[0x1a4 - 0x1a1];
    s32 m_OutputChannels;          // 0x1a4
    // Signalled when the audio output device changes.
    nn::os::SystemEvent m_AudioDeviceEvent;  // 0x1a8
    // The listener and the ducking of the ambience when it jumps: a jump of `m_JumpDist` to 1000
    // lowers the ambience to `m_JumpVolume` over 100 ms, then it comes back over `m_JumpFadeIn`.
    fnd::Vec3 m_ListenerPos;       // 0x1d8
    f32 m_ListenerDir;             // 0x1f0
    f32 m_JumpDist;                // 0x1f4
    f32 m_JumpFadeIn;              // 0x1f8
    f32 m_JumpVolume;              // 0x1fc
    bool m_Jumping;                // 0x200
    // In a cut scene the jumps duck the ambience unless DisableCutSceneChangeVolCtrl was called.
    bool m_CutScene;               // 0x201
    bool m_DisableCutSceneChangeVolCtrl;  // 0x202
    u8 pad_203[0x208 - 0x203];
    // The voice play counts when the skip started, paused and resumed (0 while none).
    u64 m_SkipStart;               // 0x208
    u64 m_SkipPause;               // 0x210
    u64 m_SkipResume;              // 0x218
    f32 m_MasterVolume;            // 0x220
};
static_assert(sizeof(Game) == 0x228, "Game layout");
static_assert(offsetof(Game, m_MuteBGM) == 0x70, "Game layout");
static_assert(offsetof(Game, m_Effect) == 0x80, "Game layout");
static_assert(offsetof(Game, m_Triggers) == 0x120, "Game layout");
static_assert(offsetof(Game, m_ListenerDir) == 0x1f0, "Game layout");
static_assert(offsetof(Game, m_MasterVolume) == 0x220, "Game layout");

// The number of voices started so far; each voice keeps its own (0x71024f48c8).
extern u64 g_VoicePlayCount;

}  // namespace snd
