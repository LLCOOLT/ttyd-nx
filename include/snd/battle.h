#pragma once

// snd::Battle: the battle music. An intro leads into the main music; the music of the command menu
// plays beside it and is faded in while the menu is open.

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

/** An entry of "snd::data::s_battleDataList" (0x68 bytes): the music of a battle by name. */
struct BattleData {
    const char* name;
    // The volume of the music.
    f32 volume;
    s32 continueFieldBgm;  // 0x0c
    // The intro of a normal start, of a first strike by Mario and of one by the enemy.
    const char* intro;
    const char* introFirstAttack;
    const char* introEnemyFirstAttack;
    const char* main;
    const char* command;
    // The fanfare of a won battle, and the one played instead when Mario's partner is down.
    const char* fanfare;
    const char* fanfarePartyDown;
    // The suffixes of the four stage sizes (pouch::PouchData::batStageSet), "_S", "_M", "_L"
    // and "_Max" when null.
    const char* stageSuffix[4];
};
static_assert(sizeof(BattleData) == 0x68, "BattleData layout");
static_assert(offsetof(BattleData, continueFieldBgm) == 0xc, "BattleData layout");

namespace data {
/** The battle data entry called `name`, or null. */
const BattleData* GetBattleData(const char* name);
}  // namespace data

class Battle {
public:
    /**
     * The steps of Update: prepare the tracks, start them, the intro, the main music, the switch
     * to the command music and back.
     */
    enum State {
        STATE_NONE,
        STATE_PREPARE,
        STATE_START,
        STATE_INTRO,
        STATE_COMMAND,
        STATE_TO_MAIN,
        STATE_MAIN,
        STATE_TO_COMMAND,
    };

    /** How the battle began (m_Start), which picks the intro. */
    enum Start {
        START_NORMAL = 0,
        // Mario struck first.
        START_FIRST_ATTACK = 1,
        // The enemy struck first.
        START_ENEMY_FIRST_ATTACK = 2,
    };

    virtual ~Battle();

    /** The battle music with nothing playing; Update runs it each frame. */
    Battle();
    void Update();
    /** The parts of Update: the state machine, the start of the three tracks and the cross-fades between them. */
    void UpdateState(s32 state);
    void StartTracks();
    void CrossFadeToMain();
    void CrossFadeToCommand();

    /**
     * Plays the battle music `flag_name`, or the stage's when null. `start` (a
     * Start) picks the intro.
     */
    void Play(const char* flag_name, s32 start);
    /** Stops it over `fade` milliseconds. */
    void Stop(f32 fade);
    /** Stops the music and the fanfare that is playing at once (the destructor's body). */
    void StopAll();
    /** Sets the volume of the battle music. */
    void SetVolume(f32 vol, f32 fade);
    /**
     * Play or prepare the voice `name` in slot `slot`, with the suffix of the battle's stage set when the
     * sound data has that variant.
     */
    Handle PlayVariant(const char* slot, const char* name);
    Handle PrepareVariant(const char* slot, const char* name);

    /** Plays the fanfare `name`, or stops the music and plays one of the battle's two fanfares. */
    static void PlayFanfare(const char* name);
    static void PlayWinFanfare();
    static void PlayWinFanfarePartyDown();
    /** Keeps the field's music and ambience settings and silences them for the battle. */
    static void EnterBattle(f32 fade);

    s32 m_State;  // 0x08
    u8 pad_0c[0x10 - 0x0c];
    const BattleData* m_Data;  // 0x10
    s32 m_Start;  // 0x18: a Start
    char m_Intro[0x40];    // 0x1c
    char m_Main[0x40];     // 0x5c
    char m_Command[0x40];  // 0x9c
    char m_FanfareWin[0x40];  // 0xdc
    char m_FanfareWinPartyDown[0x40];  // 0x11c
    char m_StageSuffix[4][0x40];  // 0x15c
    u8 pad_25c[0x260 - 0x25c];
    Handle m_IntroVoice;  // 0x260
    Handle m_CommandVoice;  // 0x270
    Handle m_MainVoice;  // 0x280
    f32 m_Volume;  // 0x290: the data's volume
    // The volume and the low-pass filter of the tracks, and what they move to.
    f32 m_VolumeEx;  // 0x294
    f32 m_VolumeExTarget;  // 0x298
    f32 m_Lpf;  // 0x29c
    f32 m_LpfTarget;  // 0x2a0
    // "BTL_BGM_CROSSFADE_TIME".
    f32 m_CrossFadeTime;  // 0x2a4
    s32 m_StateTime;  // 0x2a8
    // The requests to switch to the command music and back to the main music.
    bool m_RequestCommand;  // 0x2ac
    bool m_RequestMain;  // 0x2ad
    bool reserved_2ae;  // 0x2ae
    // Whether the normal battle music plays (the script function btl::IsNormalBGM).
    bool m_NormalBGM;  // 0x2af
    // The battle fanfare ("btlFF"); GogoS::Finalize stops it if it still plays.
    Handle m_Fanfare;  // 0x2b0
    // What EnterBattle keeps: the music slot's volume, the music's and the paper mode's mono rate
    // and filter, and the ambience's low-pass filter.
    f32 m_SavedBgmVolume;  // 0x2c0
    f32 m_SavedMonoBgmRate;  // 0x2c4
    f32 m_SavedMonoBgmLpf;  // 0x2c8
    f32 m_SavedMonoPeraRate;  // 0x2cc
    f32 m_SavedMonoPeraLpf;  // 0x2d0
    f32 m_SavedAmbLpf;  // 0x2d4
};
static_assert(sizeof(Battle) == 0x2d8, "Battle layout");
static_assert(offsetof(Battle, m_IntroVoice) == 0x260, "Battle layout");
static_assert(offsetof(Battle, m_RequestCommand) == 0x2ac, "Battle layout");
static_assert(offsetof(Battle, m_SavedAmbLpf) == 0x2d4, "Battle layout");

// The battle music, created with the sound manager.
// Kept (possibly original): hidden visibility: other files reach it directly.
extern __attribute__((visibility("hidden"))) Battle* g_Battle;

// The battle sound data module, "data/data_sndBattle.elf" (opened by snd::SetupThread, its
// "snd::data::s_battleDataList" read by the battle music).
extern Handle g_BattleElf;

}  // namespace snd
