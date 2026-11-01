#pragma once

// snd::GogoS: the game's sound manager (RTTI: derived from snd::Game, the library's game
// interface). It owns the background music player and the volume controls the script natives
// set: the master volume, the silencing while talking, in cinematics and in houses, and the
// badge that switches the battle music. Only the parts the natives use are declared.

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Battle;
class CustomBGM;

namespace fx {

// The game's mid/side equaliser effect (RTTI class snd::fx::FxMSEQ).
class FxMSEQ {
public:
    // Switches to the effect data `name` (0x710009795c).
    void SetData(const char* name);
};

}  // namespace fx

class Game {
public:
    virtual ~Game();

    // Sets up the effect buses from the effect data `id` (0x7100087730).
    void SetupEffect(const char* id);
};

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

    CustomBGM* m_BGM;
    u8 pad_10[0x220 - 0x10];
    f32 m_MasterVolume;
    u8 pad_224[0x240 - 0x224];
    // The battle music player (the object snd::g_Battle points to).
    Battle* m_Battle;
    u8 pad_248[0x25c - 0x248];
    Silent m_SilentTalkField;
    u8 pad_284[0x286 - 0x284];
    // Talking leaves the music alone.
    bool m_SilentTalkDisableBGM;
    u8 pad_287[0x288 - 0x287];
    Silent m_SilentTalkBattle;
    u8 pad_2b0[0x2b4 - 0x2b0];
    Silent m_SilentCinema;
    // SilentCinemaIn does nothing.
    bool m_DisableSilentCinemaIn;
    // SilentCinemaOut does nothing.
    bool m_DisableSilentCinemaOut;
    u8 pad_2de[0x2e0 - 0x2de];
    Silent m_SilentHouse;
    u8 pad_308[0x3c0 - 0x308];
    // The equaliser effect of the music.
    Handle m_FxMSEQ;
    u8 pad_3d0[0x523 - 0x3d0];
    // The battle music follows the Paper Mario 2 (original) badge.
    bool m_BadgeBGMPM2;
    u8 pad_524[0x540 - 0x524];
    bool m_MapChangeFadeSameCourceMode;
};

// Lowers the volumes for a cinematic (0x71003c6cb0) and inside a house (0x71003c6da0) over
// `fade` milliseconds.
void SilentCinemaIn(f32 fade);
void SilentHouseIn(f32 fade);

// The sound manager, created at start-up (0x7102525030).
extern GogoS* g_GogoS;

}  // namespace snd
