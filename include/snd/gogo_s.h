#pragma once

// snd::GogoS: the game's sound manager (RTTI: derived from snd::Game, the library's game
// interface). It owns the background music player and the volume controls the script natives
// set: the master volume, the silencing while talking, in cinematics and in houses, and the
// badge that switches the battle music. Only the parts the natives use are declared.

#include <string>
#include <vector>

#include "nn/os/os_Mutex.h"
#include "snd/coef/bi_quad_coef.h"
#include "snd/fx/fx_base.h"
#include "snd/fx/fx_ms.h"
#include "snd/custom_bgm.h"
#include "snd/ff.h"
#include "snd/fx/fx_mseq.h"
#include "snd/fx/fx_sample.h"
#include "snd/game.h"
#include "snd/group_ctrl.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Battle;
class CustomBGM;
class Gobj;
class VoiceBase;

class Actor;
class Voice;

// The occlusion of voices by the map (RTTI snd::RayVoice; 0x1230 bytes, constructor 0x710083a8b0,
// vtable 0x7100ee4588; the sound manager keeps it at 0x250 and snd::g_GogoSWork holds it too):
// up to sixteen voices, each with a few points around its actor; each frame segments from the
// camera to the points are tested against the collision, and the share of them blocked lowers the
// voice and closes its low-pass filter. Member names are invented.
class RayVoice {
public:
    // The points of an entry.
    static const s32 POINT_MAX = 5;
    static const s32 ENTRY_MAX = 16;

    // A point around the actor, before its turn by the camera's angle (0x20 bytes).
    struct Point {
        math::Vec3 m_Offset;  // 0x00
        s32 m_Enabled = 0;     // 0x10: 1 to test it
        u8 pad_14[0x20 - 0x14];
    };

    // One voice (0x120 bytes).
    struct Entry {
        Point m_Points[POINT_MAX];  // 0x00
        math::Vec3 m_Unk_a0[4];     // 0xa0: only cleared, by the constructor
        Handle m_Voice;             // 0xe0
        Handle m_Actor;             // 0xf0
        f32 m_Height = 0.0f;        // 0x100
        f32 m_Width = 0.0f;         // 0x104
        s32 m_PointCount = 0;       // 0x108
        // The occlusion when every point is blocked (times 0.8).
        f32 m_Strength = 0.0f;      // 0x10c
        s32 m_State = 0;            // 0x110: 1 while in use; cleared by GogoS::Reset
        u8 pad_114[0x120 - 0x114];
    };

    RayVoice();           // 0x710083a8b0
    virtual ~RayVoice();  // 0x710083b028
    // Tests every entry in use, within this frame's budget of segment length (0x710083b054).
    void Update();
    // Tests the points of `entry`, and sets its voice's volume and filter (`immediate`: at once,
    // else over 300 ms) (0x710083b250).
    void Trace(Entry& entry, bool immediate);
    // Adds `voice` played by `actor` (`width` and `height` place the points, `strength` scales
    // the occlusion, `count` points are tested), replacing the oldest entry when all are in use
    // (0x710083bf7c).
    void Add(Handle& voice, Handle& actor, f32 width, f32 height, f32 strength, s32 count);

    u8 pad_08[0x10 - 0x08];
    Entry m_Entries[ENTRY_MAX];  // 0x10
    bool m_Enabled = true;  // 0x1210
    bool m_Unk1211 = false;  // only cleared, by the constructor
    u8 pad_1212[0x1214 - 0x1212];
    s32 m_Count = 0;  // 0x1214: cleared by Reset
    s32 m_Max = 5;    // 0x1218: 5
    // The length of the segments tested this frame, the last frame's, and the budget (1000).
    f32 m_Length = 0.0f;      // 0x121c
    f32 m_LastLength = 0.0f;  // 0x1220
    f32 m_LengthMax = 1000.0f;  // 0x1224
    bool m_Unk1228 = false;  // only cleared, by the constructor
    u8 pad_1229[0x1230 - 0x1229];
};
static_assert(sizeof(RayVoice) == 0x1230, "RayVoice layout");
static_assert(offsetof(RayVoice, m_LengthMax) == 0x1224, "RayVoice layout");
static_assert(sizeof(RayVoice::Point) == 0x20, "RayVoice::Point layout");
static_assert(offsetof(RayVoice::Point, m_Enabled) == 0x10, "RayVoice::Point layout");
static_assert(sizeof(RayVoice::Entry) == 0x120, "RayVoice::Entry layout");
static_assert(offsetof(RayVoice::Entry, m_State) == 0x110, "RayVoice::Entry layout");

// FIXME: the name GogoS's code knew the object by before its RTTI was matched.
typedef RayVoice GogoSWork;

// The game's fanfare player (RTTI: derived from snd::FF; methods from 0x710086b864, its constructor
// inlined into GogoS::Initialize).
class CustomFF : public FF {
public:
    // Out of line for the vtable's sake (see snd::Gobj), inlined by the link.
    CustomFF();
    ~CustomFF() override;
    // Sets the game flag `flag_name` (0x710086b8ac).
    void OnPlay(Voice* voice, const char* flag_name) override;
};

// The game's object sounds (snd::Gobj, 0xb0 bytes) are declared in snd/gobj.h.

// The two objects (0x71025e13a8, 0x71025e1478).
extern Gobj* g_Gobj;
extern GogoSWork* g_GogoSWork;

class GogoS : public Game {
public:
    // A volume moving to a target by a fixed step per frame.
    struct Ramp {
        f32 m_Value;
        f32 m_Target;
        f32 m_Step;
    };

    // Lowers the music, ambience and sound effects to the targets over `fade` milliseconds.
    struct Silent {
        void Start(f32 fade) {
            if (fade == 0.0f) {
                m_BGM.m_Value = m_BGM.m_Target;
                m_BGM.m_Step = 0.0f;
                m_Amb.m_Value = m_Amb.m_Target;
                m_Amb.m_Step = 0.0f;
                m_SE.m_Value = m_SE.m_Target;
                m_SE.m_Step = 0.0f;
            } else {
                m_BGM.m_Step = (m_BGM.m_Target - m_BGM.m_Value) / (fade / FRAME_MSEC);
                m_Amb.m_Step = (m_Amb.m_Target - m_Amb.m_Value) / (fade / FRAME_MSEC);
                m_SE.m_Step = (m_SE.m_Target - m_SE.m_Value) / (fade / FRAME_MSEC);
            }
            m_Active = true;
        }

        // Sets every target to `volume` (1.0f: back to normal).
        void SetTargets(f32 volume) {
            m_BGM.m_Target = volume;
            m_Amb.m_Target = volume;
            m_SE.m_Target = volume;
        }

        bool m_Active;
        Ramp m_BGM;
        Ramp m_Amb;
        Ramp m_SE;
    };

    // The length of a frame in milliseconds at 60 frames per second.
    static constexpr f32 FRAME_MSEC = 1000.0f / 60.0f;

    // The cross-fade volume of music channel `ch` (0x71003c5270, 0x71003c5544).
    void SetVolumeForCrossFade(s32 ch, f32 vol, f32 fade);
    f32 GetVolumeForCrossFade(s32 ch);
    // Switches the equaliser of the effect buses to the data `id` (0x71003c4db4).
    void ChangeFxEQ(const char* id);
    // The mono effect on the music: its rate and the low-pass filter at its maximum, over `fade`
    // milliseconds (0x71003c4f80).
    void SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade);
    // The same for the paper modes (0x71003c50f8; the player enters the roll mode with 0.5, 0).
    void SetMonoPeraEffectParam(f32 rate, f32 lpf_max, f32 fade);
    // The music around a skipped scene, the pause menu and the world pause (0x71003c5f58,
    // 0x71003c5ac0, 0x71003c3444, 0x71003c5c68, 0x71003c35e4).
    void StopAfterSkip(f32 fade);
    void PauseMenuIn(f32 fade, f32 bgm_vol);
    void ResumeMenuOut(f32 fade);
    void PauseWorldIn(f32 fade, f32 bgm_vol, f32 bgm_fade);
    void ResumeWorldOut(f32 fade);
    // Updates the voices of the music channels (0x71003c6160) and switches the music to the
    // badge's set over "SND_FADE_CHANGE_BADGE_BGM" (0x71003c6828); the badge natives call both.
    void RefreshBGMChannels();
    void ChangeBadgeBGM();
    // The equaliser effect a handle names, or null (0x71003c2490).
    static fx::FxMSEQ* GetFxMSEQ(Handle& handle);
    // The mid-side effect a handle names, or null (0x71003c2384).
    static fx::FxMS* GetFxMS(Handle& handle);

    GogoS();  // 0x71003c18f4
    ~GogoS() override;  // 0x71003c1b1c
    // Makes the game's players (the custom music, the fanfares, the battle music and the two
    // objects below) on top of the library's (0x71003c1cc4), and destroys them (0x71003c1edc).
    void Initialize() override;
    void Finalize() override;
    // The base update, then the effects: the limiter, the mid-side and equaliser switches and the
    // mono ramps (0x71003c1fec).
    void Update() override;
    // The silences of the talks, cinematics, houses and the pause, applied to the voices of every
    // slot (0x71003c259c).
    void UpdateEnv() override;
    // The game's speed: the rate of the time manager's second timer (0x71003c30a8).
    f32 GetPlaySpeed() override;
    // Leaving the field: the music, unless the next map plays the same (0x71003c38c0); the rest,
    // over "SND_FADE_CHANGEMAP_SAME_AMB" within the same course in that mode (0x71003c39d4).
    void ExitField(f32 fade) override;
    void ExitFieldSE(f32 fade) override;
    // Pauses every voice that is not paused already and does not ignore pauses (option 0xf),
    // stops the field's and the battle's (flag 4) voices, and resumes them (0x71003c3b2c,
    // 0x71003c3cf8, 0x71003c3ef4, 0x71003c40f0).
    void PauseFieldSE(f32 fade) override;
    void StopFieldSE(f32 fade) override;
    void StopBattleSE(f32 fade) override;
    void ResumeFieldSE(f32 fade) override;
    // The camera's listener: Game::SetListener and the player position at Mario, while the field
    // is not in or entering a battle (0x71003c4280; wld::cam::Manager::update).
    void SetFieldListener(f32 x, f32 y, f32 z, f32 dir);
    // Creates the effects and their bridges, the final mix and the surround (0x71003c434c).
    void Setup() override;
    // A map is entered: the library's set-up, the object sounds', Mario's sound trigger and
    // action set from the map's disposition, and the slot the world pause leaves playing
    // ("SE_Special") (0x71003c30bc; wld::fld::Manager::setupViewerMap, StateEnterField::update).
    void PrepareField();
    // The map is released: the effects are cleared with the music's and ambience's slot volumes
    // and filters kept (0x71003c31b8; wld::fld::Manager::releaseMap).
    void ReleaseMap();
    // Puts the volumes, the silences and the pause back (0x71003c3304).
    void Reset();
    // Folds the channels of a music entry into its first one, when the first two play the same
    // music (the Paper Mario 2 badge's set) (0x71003c560c).
    void MergeChannels(BGM::Entry& entry, f32 fade);
    // The track volume of channel `ch`, through the merged first channel in the badge's set
    // (0x71003c5868).
    void SetTrackVolume(s32 ch, f32 vol, f32 fade);
    // Puts the music back from the Paper Mario 2 badge's set, if it is on (0x71003c6b08).
    void ResetBadgeBGM();
    // Stops, pauses and resumes the music box voice of the music player (0x71003c6b5c,
    // 0x71003c6bdc, 0x71003c6c48).
    void StopMusicBox(f32 fade);
    void PauseMusicBox(f32 fade);
    void ResumeMusicBox(f32 fade);

    // The music player GogoS makes is the game's (Game::m_BGM).
    CustomBGM* GetBGM() const { return static_cast<CustomBGM*>(m_BGM); }

    // The mono effects' rate: the value, where it moves to (for the music the larger of the
    // music's and the paper mode's), its step per frame and the low-pass filter's maximum.
    struct Mono {
        f32 m_Value;
        f32 m_Target;
        f32 m_BgmTarget;
        f32 m_PeraTarget;
        f32 m_Step;
        f32 m_LpfMax;
    };

    // A channel of a piece of music as RefreshBGMChannels keeps it for ChangeBadgeBGM.
    struct SavedChannel {
        char m_FlagName[0x40];
        f32 m_Volume;       // BGM::Channel::m_Volume
        f32 m_TrackVolume;  // BGM::Channel::m_TrackVolume
        f32 m_Lpf;          // the voice's low-pass filter
        bool m_Active;      // the channel had a voice
    };
    struct SavedEntry {
        SavedChannel m_Channels[BGM::CHANNEL_COUNT];
        // The entry was muted (either mute) or paused (either pause).
        bool m_Muted;
        bool m_Paused;
    };

    u8 pad_224[0x228 - 0x224];
    // Emptied by Reset (provisional name).
    std::string m_DisposName = "";  // 0x228
    // The battle music player (the object snd::g_Battle points to).
    Battle* m_Battle = nullptr;  // 0x240
    // The game's other two sound objects (snd::g_Gobj and snd::g_GogoSWork point to them too).
    Gobj* m_Gobj = nullptr;  // 0x248
    GogoSWork* m_Work = nullptr;  // 0x250
    // The course is "win" or "mri" (Update).
    bool m_IsWinCourse = false;  // 0x258
    u8 pad_259[0x25c - 0x259];
    Silent m_SilentTalkField;  // 0x25c
    u8 m_Unk284[2];  // zeroed by the constructor
    // Talking leaves the music alone.
    bool m_SilentTalkDisableBGM;  // 0x286
    u8 pad_287[0x288 - 0x287];
    Silent m_SilentTalkBattle;  // 0x288
    u8 m_Unk2b0[3];  // zeroed by the constructor
    u8 pad_2b3;
    Silent m_SilentCinema;  // 0x2b4
    // SilentCinemaIn does nothing.
    bool m_DisableSilentCinemaIn;  // 0x2dc
    // SilentCinemaOut does nothing.
    bool m_DisableSilentCinemaOut;  // 0x2dd
    u8 m_Unk2de;  // zeroed by the constructor
    u8 pad_2df;
    Silent m_SilentHouse;  // 0x2e0
    u8 m_Unk308[3];  // zeroed by the constructor
    u8 pad_30b;
    // The pause menu's and the world pause's lowering of the music (only m_BGM is used).
    Silent m_SilentPause;  // 0x30c
    u8 m_Unk334[3];  // zeroed by the constructor
    u8 pad_337;
    // The music's volume UpdateEnv last gave the voices: the lowest of the silences.
    f32 m_BGMVolume;  // 0x338
    Mono m_Mono;     // 0x33c: "mono"
    Mono m_MonoBGM;  // 0x354: "mono_bgm" and "mono_bgm2"
    u8 pad_36c[0x370 - 0x36c];
    // The effects Setup makes, on their buses.
    Handle m_FxEQ;      // 0x370
    Handle m_FxEQ2;     // 0x380
    Handle m_FxFFT;     // 0x390
    Handle m_FxMS;      // 0x3a0
    Handle m_FxMSCtrl;  // 0x3b0
    // The equaliser effect of the music.
    Handle m_FxMSEQ;    // 0x3c0
    // FIXME: handles no code of this unit makes; Setup adds the third to the bridge of aux bus E.
    Handle m_OtherFx3d0[3];  // 0x3d0
    Handle m_OtherFx400[3];  // 0x400
    Handle m_FinalMixLimiter;  // 0x430
    Handle m_OtherFx440;       // 0x440
    Handle m_FxMuteAuxE;       // 0x450
    Handle m_OtherFx460;       // 0x460
    Handle m_FxSpeaker;        // 0x470
    // The bridges of the final mix, of aux buses E, D and C and of the main bus.
    Handle m_FinalMixBridge;  // 0x480
    Handle m_BridgeAuxE;      // 0x490
    Handle m_BridgeAuxD;      // 0x4a0
    Handle m_BridgeAuxC;      // 0x4b0
    Handle m_BridgeMain;      // 0x4c0
    Handle m_OtherFx4d0;      // 0x4d0
    Handle m_FxMono;          // 0x4e0
    Handle m_OtherFx4f0;      // 0x4f0
    Handle m_FxMonoBGM;       // 0x500
    Handle m_FxMonoBGM2;      // 0x510
    // The limiter of the final mix, the mid-side split and its equaliser are on.
    bool m_LimiterEnabled;  // 0x520
    bool m_FxMSEnabled;     // 0x521
    bool m_FxMSEQEnabled;   // 0x522
    // The battle music follows the Paper Mario 2 (original) badge.
    bool m_BadgeBGMPM2;  // 0x523
    // Set to true and 1.0f by the constructor. While the flag is set, Sound3DEngineGogoS scales
    // an actor's distance to the listener by its rate times the value.
    bool m_Flag524;    // 0x524
    f32 m_Value528;    // 0x528
    // The slot the world pause leaves playing.
    Handle m_PauseSlot;  // 0x530
    bool m_MapChangeFadeSameCourceMode;  // 0x540
};
static_assert(sizeof(GogoS) == 0x548, "GogoS layout");
static_assert(offsetof(GogoS, m_DisposName) == 0x228, "GogoS layout");
static_assert(offsetof(GogoS, m_DisableSilentCinemaIn) == 0x2dc, "GogoS layout");
static_assert(offsetof(GogoS, m_FxFFT) == 0x390, "GogoS layout");
static_assert(offsetof(GogoS, m_FxSpeaker) == 0x470, "GogoS layout");
static_assert(offsetof(GogoS, m_FxMonoBGM) == 0x500, "GogoS layout");
static_assert(offsetof(GogoS, m_MapChangeFadeSameCourceMode) == 0x540, "GogoS layout");

// The music channels RefreshBGMChannels saved (0x7102546128).
extern std::vector<GogoS::SavedEntry> g_SavedBGMEntries;

// Lowers the volumes for a cinematic (0x71003c6cb0) and inside a house (0x71003c6da0) over
// `fade` milliseconds.
void SilentCinemaIn(f32 fade);
void SilentHouseIn(f32 fade);

// The sound manager, created at start-up (0x7102525030).
extern GogoS* g_GogoS;

}  // namespace snd
