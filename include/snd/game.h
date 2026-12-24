#pragma once

// snd::Game: the sound library's game interface (class name from RTTI). It owns the library's
// players (the music, the environment music, the wind, the fanfares, the environment sounds and the
// group control stack), the field's sound set-up from the dispositions (snd::data::DisposData: the
// music, effects, aux buses, surround, events, sound triggers and action sets), the volumes and
// pitch of the four master slots, the listener and the scene skips. The game derives snd::GogoS
// from it (include/snd/gogo_s.h). The free functions of include/snd/snd.h reach the instance
// through s_Instance.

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

    Game();
    /** Finalizes the players if Initialize ran. */
    virtual ~Game();

    /** Creates the players and starts the audio device notification, once; resets and destroys them. */
    virtual void Initialize();
    virtual void Finalize();
    /** The work of a frame: the output device, the master volume, the players and the master slots. */
    virtual void Update();
    /** Updates the environment music, the environment sounds and the wind. */
    virtual void UpdateEnv();
    /** The speed the voices of the master slots play at (1.0f). */
    virtual f32 GetPlaySpeed();
    /**
     * Leaving the field: the music and the rest, the sound effects but the persistent ones and
     * those whose data keeps them.
     */
    virtual void ExitField(f32 fade);
    virtual void ExitFieldSE(f32 fade);
    /**
     * The field's sound effects around a battle: pausing them, stopping those of the field and of
     * the battle that are not paused, resuming them.
     */
    virtual void PauseFieldSE(f32 fade);
    virtual void StopFieldSE(f32 fade);
    virtual void StopBattleSE(f32 fade);
    virtual void ResumeFieldSE(f32 fade);
    /**
     * Creates the final mix, sets the default surround and the vibration surround and switches the
     * effects off.
     */
    virtual void Setup();
    /**
     * Moves the listener to (x, y, z) facing `dir` (degrees); a jump of the listener ducks the
     * ambience. SetSurroundCenter moves the point the surround pan is measured from, whose angle turns
     * the other way.
     */
    virtual void SetListener(f32 x, f32 y, f32 z, f32 dir);
    virtual void SetSurroundCenter(f32 x, f32 y, f32 z, f32 dir);
    /** The names of the four master slots: "BGM_Master", "FF_Master", "SE_Master" and "AMB_Master". */
    virtual const char* GetBGMSlotName();
    virtual const char* GetFFSlotName();
    virtual const char* GetSESlotName();
    virtual const char* GetAmbSlotName();

    /** Points s_Instance at `game`; GogoS's constructor passes itself, its destructor null. */
    void SetInstance(Game* game);
    /** Stops everything, waits for the group loads and switches the effects and buses to "None". */
    void Reset();
    /** The volumes and pitches of the master slots. */
    void UpdateMasterSlots();
    /** Kills the field's sounds and stops the battle's. */
    void KillFieldSounds();
    void StopAllBattleSE(f32 fade);
    /** Stops every player and every voice over `fade`. */
    void StopAll(f32 fade);
    /** Leaves the field's set-up: its sounds, its groups, its events and the slot volumes. */
    void ResetField();
    /** Switches the effects to the effect data `id`, back to the one before. */
    void SetupEffect(const char* id);
    void RestoreEffect();
    /** The surround for a battle and back. */
    void ChangeSurround(const char* surround, const char* vibration);
    void RestoreSurround();
    /** The parts of the disposition `name`: its music over `fade`, its aux bus, surround and events. */
    void PlayBGM(const char* name, f32 fade);
    void SetupAuxBus(const char* name);
    void SetupSurround(const char* name);
    void SetupEvent(const char* name);
    /** Stops the voices started during the skipped part of a scene. */
    void DoneSkip(f32 fade);

    // The library's game.
    static Game* s_Instance;

    BGM* m_BGM;                    // 0x08
    EnvBGM* m_EnvBGM;              // 0x10
    Wind* m_Wind;                  // 0x18
    FF* m_FF;                      // 0x20
    Env* m_Env;                    // 0x28
    GroupCtrl* m_GroupCtrl;        // 0x30
    void* reserved_38;             // 0x38
    void* reserved_40;             // 0x40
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
    // In handheld mode: the filter for the console's speaker runs, unless headphones are plugged in.
    bool m_FinalMixEnabled;        // 0x74
    // The output is the headphone jack ("AudioStereoJackOutput").
    bool m_Headphone;              // 0x75
    // Whether the play speed sets the pitch of the music, the fanfares and the sound effects.
    bool m_PitchCtrlBGM;           // 0x76
    bool m_PitchCtrlFF;            // 0x77
    bool m_PitchCtrlSE;            // 0x78
    // Whether the sound archives come with the game, and are not user files (BaseNX::AddArchive).
    bool m_ContentArchive;         // 0x79
    u8 pad_7a[0x80 - 0x7a];
    // The set-ups in use (the entries of "snd::data::s_effectDataList", "s_auxBusDataList",
    // "s_surroundDataList" and "s_groupDataList") and the ones before them.
    const data::EffectData* m_Effect;              // 0x80
    void* reserved_88;                            // 0x88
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

// The number of voices started so far; each voice keeps its own.
extern u64 g_VoicePlayCount;

}  // namespace snd
