#pragma once

// snd::Battle: the battle music (RTTI class name). It plays the battle's music and keeps handles
// to the two voices of the current track. Only the parts the script natives use are declared.

#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

// An entry of "snd::data::s_battleDataList" (0x68 bytes): the music of a battle by name.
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
    // The fanfares of the end of the battle: a win and the other outcome.
    const char* fanfare;
    const char* fanfare2;
    // The suffixes of the four stage sizes (pouch::PouchData::batStageSet), "_S", "_M", "_L"
    // and "_Max" when null.
    const char* stageSuffix[4];
};
static_assert(sizeof(BattleData) == 0x68, "BattleData layout");
static_assert(offsetof(BattleData, continueFieldBgm) == 0xc, "BattleData layout");

namespace data {
// The battle data entry called `name`, or null (0x71007ea110).
const BattleData* GetBattleData(const char* name);
}  // namespace data

class Battle {
public:
    // The steps of Update: prepare the tracks, start them, the intro, the main music, the switch
    // to the command music and back.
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

    virtual ~Battle();  // 0x71007ea2a0

    // Built inline by GogoS::Initialize (0x2d8 bytes); updated each frame by GogoS::Update
    // (0x71007ea3e8).
    // Out of line (battle.cpp) for the vtable's sake (see snd::Gobj), inlined by the link.
    Battle();
    void Update();
    // The parts of Update, inlined by the link: the state machine, the start of the three tracks and the
    // cross-fades between the main and the command music.
    void UpdateState(s32 state);
    void StartTracks();
    void CrossFadeToMain();
    void CrossFadeToCommand();

    // Plays the battle music `flag_name` (0x71007eac44), or the stage's when null. `start` picks
    // the intro: 0 a normal start, 1 Mario's first strike, 2 the enemy's.
    void Play(const char* flag_name, s32 start);
    // Stops it over `fade` milliseconds (0x71007eaaf8).
    void Stop(f32 fade);
    // Stops the music and the fanfare that is playing at once (the destructor's body).
    void StopAll();
    // Sets the volume of the battle music (0x71007eaee0).
    void SetVolume(f32 vol, f32 fade);
    // Plays or prepares the voice `name` in slot `slot`, with the stage size's suffix when the
    // sound data has that variant (0x71007eafac, 0x71007eb0e8).
    Handle PlayVariant(const char* slot, const char* name);
    Handle PrepareVariant(const char* slot, const char* name);

    // Plays the fanfare `name`, and the battle's two fanfares after stopping the music
    // (0x71007eb280, 0x71007eb310, 0x71007eb3c0).
    static void PlayFanfare(const char* name);
    static void PlayWinFanfare();
    static void PlayFanfare2();
    // Keeps the field's music and ambience settings and silences them for the battle
    // (0x71007eb470).
    static void EnterBattle(f32 fade);

    s32 m_State;  // 0x08
    u8 pad_0c[0x10 - 0x0c];
    const BattleData* m_Data;  // 0x10
    s32 m_Start;  // 0x18
    char m_Intro[0x40];    // 0x1c
    char m_Main[0x40];     // 0x5c
    char m_Command[0x40];  // 0x9c
    char m_FanfareWin[0x40];  // 0xdc
    char m_Fanfare2[0x40];  // 0x11c
    char m_StageSuffix[4][0x40];  // 0x15c
    u8 pad_25c[0x260 - 0x25c];
    Handle m_IntroVoice;  // 0x260
    // The voices of the playing tracks: the command music and the main music.
    Handle m_Voice;  // 0x270
    Handle m_SubVoice;  // 0x280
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
    bool m_Unknown2ae;  // 0x2ae
    // Whether the normal battle music plays (the btl native IsNormalBGM).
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

// The battle music, created with the sound manager (0x71025dbb90). Defined with snd::GogoS, whose
// unit and the natives' reach it directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Battle* g_Battle;

// The battle sound data module, "data/data_sndBattle.elf" (0x7100ee30d8; opened by
// snd::SetupThread, its "snd::data::s_battleDataList" read by the battle music). Main reaches it
// directly only from snd::data::GetBattleData's unit, through the GOT everywhere else.
extern Handle g_BattleElf;

}  // namespace snd
