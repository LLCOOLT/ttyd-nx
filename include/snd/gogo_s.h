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

/**
 * The occlusion of voices by the map (GogoS::m_RayVoice, snd::g_RayVoice):
 * up to sixteen voices, each with a few points around its actor; each frame segments from the
 * camera to the points are tested against the collision, and the share of them blocked lowers the
 * voice and closes its low-pass filter.
 */
class RayVoice {
public:
    // The points of an entry.
    static const s32 POINT_MAX = 5;
    static const s32 ENTRY_MAX = 16;

    /** A point around the actor, before its turn by the camera's angle (0x20 bytes). */
    struct Point {
        math::Vec3 m_Offset;  // 0x00
        s32 m_Enabled = 0;     // 0x10: 1 to test it
        u8 pad_14[0x20 - 0x14];
    };

    /** One voice (0x120 bytes). */
    struct Entry {
        Point m_Points[POINT_MAX];  // 0x00
        math::Vec3 reserved_a0[4];     // 0xa0: only cleared, by the constructor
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

    RayVoice();
    virtual ~RayVoice();
    /** Tests every entry in use, within this frame's budget of segment length. */
    void Update();
    /**
     * Tests the points of `entry`, and sets its voice's volume and filter (`immediate`: at once,
     * else over 300 ms).
     */
    void Trace(Entry& entry, bool immediate);
    /**
     * Adds `voice` played by `actor` (`width` and `height` place the points, `strength` scales the
     * occlusion, `count` points are tested), replacing the oldest entry when all are in use.
     */
    void Add(Handle& voice, Handle& actor, f32 width, f32 height, f32 strength, s32 count);

    u8 pad_08[0x10 - 0x08];
    Entry m_Entries[ENTRY_MAX];  // 0x10
    bool m_Enabled = true;  // 0x1210
    bool reserved_1211 = false;  // only cleared, by the constructor
    u8 pad_1212[0x1214 - 0x1212];
    s32 m_Count = 0;  // 0x1214: cleared by Reset
    s32 m_Max = 5;    // 0x1218: 5
    // The length of the segments tested this frame, the last frame's, and the budget (1000).
    f32 m_Length = 0.0f;      // 0x121c
    f32 m_LastLength = 0.0f;  // 0x1220
    f32 m_LengthMax = 1000.0f;  // 0x1224
    bool reserved_1228 = false;  // only cleared, by the constructor
    u8 pad_1229[0x1230 - 0x1229];
};
static_assert(sizeof(RayVoice) == 0x1230, "RayVoice layout");
static_assert(offsetof(RayVoice, m_LengthMax) == 0x1224, "RayVoice layout");
static_assert(sizeof(RayVoice::Point) == 0x20, "RayVoice::Point layout");
static_assert(offsetof(RayVoice::Point, m_Enabled) == 0x10, "RayVoice::Point layout");
static_assert(sizeof(RayVoice::Entry) == 0x120, "RayVoice::Entry layout");
static_assert(offsetof(RayVoice::Entry, m_State) == 0x110, "RayVoice::Entry layout");

/**
 * The game's fanfare player (GogoS::m_FF).
 */
class CustomFF : public FF {
public:
    /** Out of line for the vtable's sake (see snd::Gobj), inlined by the link. */
    CustomFF();
    ~CustomFF() override;
    /** Sets the game flag `flag_name`. */
    void OnPlay(Voice* voice, const char* flag_name) override;
};

// The game's object sounds (snd::Gobj, 0xb0 bytes) are declared in snd/gobj.h.

// The two objects.
extern Gobj* g_Gobj;
extern RayVoice* g_RayVoice;

class GogoS : public Game {
public:
    /** A volume moving to a target by a fixed step per frame. */
    struct Ramp {
        f32 m_Value;
        f32 m_Target;
        f32 m_Step;
    };

    /** Lowers the music, ambience and sound effects to the targets over `fade` milliseconds. */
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

        /** Sets every target to `volume` (1.0f: back to normal). */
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

    /** The cross-fade volume of music channel `ch`. */
    void SetVolumeForCrossFade(s32 ch, f32 vol, f32 fade);
    f32 GetVolumeForCrossFade(s32 ch);
    /** Switches the equaliser of the effect buses to the data `id`. */
    void ChangeFxEQ(const char* id);
    /**
     * The mono effect on the music: its rate and the low-pass filter at its maximum, over `fade`
     * milliseconds.
     */
    void SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade);
    /** The same for the paper modes (the player enters the roll mode with 0.5, 0). */
    void SetMonoPeraEffectParam(f32 rate, f32 lpf_max, f32 fade);
    /** The music around a skipped scene, the pause menu and the world pause. */
    void StopAfterSkip(f32 fade);
    void PauseMenuIn(f32 fade, f32 bgm_vol);
    void ResumeMenuOut(f32 fade);
    void PauseWorldIn(f32 fade, f32 bgm_vol, f32 bgm_fade);
    void ResumeWorldOut(f32 fade);
    /**
     * Updates the voices of the music channels and switches the music to the badge's set over
     * "SND_FADE_CHANGE_BADGE_BGM"; the badge natives call both.
     */
    void RefreshBGMChannels();
    void ChangeBadgeBGM();
    /** The equaliser effect a handle names, or null. */
    static fx::FxMSEQ* GetFxMSEQ(Handle& handle);
    /** The mid-side effect a handle names, or null. */
    static fx::FxMS* GetFxMS(Handle& handle);

    GogoS();
    ~GogoS() override;
    /**
     * Makes the game's players (the custom music, the fanfares, the battle music and the two
     * objects below) on top of the library's, and destroys them.
     */
    void Initialize() override;
    void Finalize() override;
    /**
     * The base update, then the effects: the limiter, the mid-side and equaliser switches and the
     * mono ramps.
     */
    void Update() override;
    /**
     * The silences of the talks, cinematics, houses and the pause, applied to the voices of every
     * slot.
     */
    void UpdateEnv() override;
    /** The game's speed: the rate of the time manager's second timer. */
    f32 GetPlaySpeed() override;
    /**
     * Leaving the field: the music, unless the next map plays the same; the rest, over
     * "SND_FADE_CHANGEMAP_SAME_AMB" within the same course in that mode.
     */
    void ExitField(f32 fade) override;
    void ExitFieldSE(f32 fade) override;
    /**
     * Pauses every voice that is not paused already and does not ignore pauses (option 0xf), stops
     * the field's and the battle's (flag 4) voices, and resumes them.
     */
    void PauseFieldSE(f32 fade) override;
    void StopFieldSE(f32 fade) override;
    void StopBattleSE(f32 fade) override;
    void ResumeFieldSE(f32 fade) override;
    /**
     * The camera's listener: Game::SetListener and the player position at Mario, while the field is
     * not in or entering a battle (wld::cam::Manager::update).
     */
    void SetFieldListener(f32 x, f32 y, f32 z, f32 dir);
    /** Creates the effects and their bridges, the final mix and the surround. */
    void Setup() override;
    /**
     * A map is entered: the library's set-up, the object sounds', Mario's sound trigger and action
     * set from the map's disposition, and the slot the world pause leaves playing ("SE_Special")
     * (wld::fld::Manager::setupViewerMap, StateEnterField::update).
     */
    void PrepareField();
    /**
     * The map is released: the effects are cleared with the music's and ambience's slot volumes and
     * filters kept (wld::fld::Manager::releaseMap).
     */
    void ReleaseMap();
    /** Puts the volumes, the silences and the pause back. */
    void Reset();
    /**
     * Folds the channels of a music entry into its first one, when the first two play the same
     * music (the Paper Mario 2 badge's set).
     */
    void MergeChannels(BGM::Entry& entry, f32 fade);
    /** The track volume of channel `ch`, through the merged first channel in the badge's set. */
    void SetTrackVolume(s32 ch, f32 vol, f32 fade);
    /** Puts the music back from the Paper Mario 2 badge's set, if it is on. */
    void ResetBadgeBGM();
    /** Stops, pauses and resumes the music box voice of the music player. */
    void StopMusicBox(f32 fade);
    void PauseMusicBox(f32 fade);
    void ResumeMusicBox(f32 fade);

    /** The music player GogoS makes is the game's (Game::m_BGM). */
    CustomBGM* GetBGM() const { return static_cast<CustomBGM*>(m_BGM); }

    /**
     * The mono effects' rate: the value, where it moves to (for the music the larger of the
     * music's and the paper mode's), its step per frame and the low-pass filter's maximum.
     */
    struct Mono {
        f32 m_Value;
        f32 m_Target;
        f32 m_BgmTarget;
        f32 m_PeraTarget;
        f32 m_Step;
        f32 m_LpfMax;
    };

    /** A channel of a piece of music as RefreshBGMChannels keeps it for ChangeBadgeBGM. */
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
    // The game's other two sound objects (snd::g_Gobj and snd::g_RayVoice point to them too).
    Gobj* m_Gobj = nullptr;  // 0x248
    RayVoice* m_RayVoice = nullptr;  // 0x250
    // The course is "win" or "mri" (Update).
    bool m_IsWinCourse = false;  // 0x258
    u8 pad_259[0x25c - 0x259];
    Silent m_SilentTalkField;  // 0x25c
    u8 reserved_284[2];  // zeroed by the constructor
    // Talking leaves the music alone.
    bool m_SilentTalkDisableBGM;  // 0x286
    u8 pad_287[0x288 - 0x287];
    Silent m_SilentTalkBattle;  // 0x288
    u8 reserved_2b0[3];  // zeroed by the constructor
    u8 pad_2b3;
    Silent m_SilentCinema;  // 0x2b4
    // SilentCinemaIn does nothing.
    bool m_DisableSilentCinemaIn;  // 0x2dc
    // SilentCinemaOut does nothing.
    bool m_DisableSilentCinemaOut;  // 0x2dd
    u8 reserved_2de;  // zeroed by the constructor
    u8 pad_2df;
    Silent m_SilentHouse;  // 0x2e0
    u8 reserved_308[3];  // zeroed by the constructor
    u8 pad_30b;
    // The pause menu's and the world pause's lowering of the music (only m_BGM is used).
    Silent m_SilentPause;  // 0x30c
    u8 reserved_334[3];  // zeroed by the constructor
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
    // Unknown: nothing makes the effects of these handles, nor those of the reserved ones below; Setup adds
    // the third one to the bridge of aux bus E.
    Handle m_OtherFx[3];  // 0x3d0
    Handle reserved_400[3];  // 0x400
    Handle m_FinalMixLimiter;  // 0x430
    Handle reserved_440;       // 0x440
    Handle m_FxMuteAuxE;       // 0x450
    Handle reserved_460;       // 0x460
    Handle m_FxSpeaker;        // 0x470
    // The bridges of the final mix, of aux buses E, D and C and of the main bus.
    Handle m_FinalMixBridge;  // 0x480
    Handle m_BridgeAuxE;      // 0x490
    Handle m_BridgeAuxD;      // 0x4a0
    Handle m_BridgeAuxC;      // 0x4b0
    Handle m_BridgeMain;      // 0x4c0
    Handle reserved_4d0;      // 0x4d0
    Handle m_FxMono;          // 0x4e0
    Handle reserved_4f0;      // 0x4f0
    Handle m_FxMonoBGM;       // 0x500
    Handle m_FxMonoBGM2;      // 0x510
    // The limiter of the final mix, the mid-side split and its equaliser are on.
    bool m_LimiterEnabled;  // 0x520
    bool m_FxMSEnabled;     // 0x521
    bool m_FxMSEQEnabled;   // 0x522
    // The battle music follows the Paper Mario 2 (original) badge.
    bool m_BadgeBGMPM2;  // 0x523
    // Set to true and 1.0f by the constructor. While m_ScalesDistance is set, Sound3DEngineGogoS scales
    // an actor's distance to the listener by its rate times m_DistanceScale.
    bool m_ScalesDistance;  // 0x524
    f32 m_DistanceScale;    // 0x528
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

// The music channels RefreshBGMChannels saved.
extern std::vector<GogoS::SavedEntry> g_SavedBGMEntries;

/** Lowers the volumes for a cinematic and inside a house over `fade` milliseconds. */
void SilentCinemaIn(f32 fade);
void SilentHouseIn(f32 fade);

// The sound manager, created at start-up.
extern GogoS* g_GogoS;

}  // namespace snd
