#pragma once

// The battle's audience (no RTTI): the work object behind BattleWork::m_Audience, with a seat for
// each audience member and the items they throw. Members are named after the btl::audience
// natives that read and write them.

#include <stddef.h>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "gfx/handle.h"
#include "math/vector.h"
#include "nn/util/util_Color.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "wld/res/res.h"

namespace gfx {
class SceneObj;
}  // namespace gfx

namespace wld {
namespace base {
class Model;
}  // namespace base
namespace btl {

namespace unit {
class BTLUNIT;
}
namespace data {
struct WEAPON;
}

const s32 AUDIENCE_MAX = 200;
const s32 AUDIENCE_ITEM_MAX = 100;
// The members after the AUDIENCE_MAX seats that DispMain also runs (the room before m_Items).
const s32 AUDIENCE_GUEST_MAX = 4;
// The number of member statuses mainMemberStatus runs an event for.
const s32 AUDIENCE_STATUS_NUM = 28;
// The bit of AudienceWork::m_BaseFlags that stops the audience's items and AP sources.
const u32 AUDIENCE_BASE_FLAG_STOP = 0x20000;
const s32 AUDIENCE_EVENT_MAX = 16;
// The events whose chance grows each turn (AudienceWork::m_TurnEventRates, requestTurnEvents).
const s32 AUDIENCE_TURN_EVENT_NUM = 16;
// The bit of AudienceWork::m_BaseFlags requestTurnEvents sets instead when the battle's turn
// was reset (BATTLEFLAG_TURN_RESET).
const u32 AUDIENCE_BASE_FLAG_TURN_RESET = 0x200000;
// The event requestLeaveEvent adds (AudienceWork::m_EventKinds).
const s32 AUDIENCE_EVENT_LEAVE = 5;
// The event declareACBad adds when the attack was a hammer's.
const s32 AUDIENCE_EVENT_HAMMER = 7;
// The seats of a row of the audience.
const s32 AUDIENCE_COLUMNS = 20;
// The flags tested to find a member that can be picked: in the audience (ENABLE) and neither
// useless (YAKUTATAZU), under a script (EVTCTRL) nor the second seat of a large member
// (NO_EMPTY_L_SIZED).
const u32 AUDIENCE_FLAG_FREE_MASK = 0x113;
// The same without EVTCTRL: the flags tested to count the members in the audience.
const u32 AUDIENCE_FLAG_SEATED_MASK = 0x103;
// The number of audience kinds (AUDIENCE_KIND_*).
const s32 AUDIENCE_KIND_NUM = 19;
// The rows of the audience (AUDIENCE_MAX / AUDIENCE_COLUMNS).
const s32 AUDIENCE_ROW_NUM = 10;

struct AudienceKindData;
struct AudienceItemKind;

// What the battle keeps for each audience kind (g_AudienceKindParams), copied from the kind's
// AudienceData by SetupAudienceKindParams.
struct AudienceKindParam {
    union {
        u32 m_Flags;
        struct {
            // A large member, which takes two seats (an even one and the one after it).
            bool m_Large : 1;
        };
    };
    // PROVISIONAL: a pointer of the kind's data, not traced (the model, after the GameCube
    // game's animation table).
    const char* m_Model;                 // 0x08
    const AudienceItemKind* m_Items;     // 0x10
    f32 m_ItemOffsetX;                   // 0x18
    f32 m_ItemOffsetY;                   // 0x1c
    f32 m_SpWeight;                      // 0x20
    const char* const* m_Anims;          // 0x28
    const AudienceKindData* m_KindData;  // 0x30
};
static_assert(sizeof(AudienceKindParam) == 0x38, "AudienceKindParam layout");
// One per audience kind (0x7100ece6d0).
extern AudienceKindParam g_AudienceKindParams[AUDIENCE_KIND_NUM];
// Fills g_AudienceKindParams from the audience module (data::g_AudienceDataRes): each kind by
// its Japanese name with the stage set's size suffix ("_小", "_中", "_大"), or without it when
// that has no entry or `baseOnly` is set (0x71004e1de0).
void SetupAudienceKindParams(bool baseOnly);
// The number of groups the members' voices are sorted into by where they sit.
const s32 AUDIENCE_VOICE_GROUP_NUM = 10;
// The rows at the front of the audience whose members' voices play.
const s32 AUDIENCE_VOICE_ROW_NUM = 3;

// The number of the audience's sound types (AUDIENCE_SOUND_TYPE_*).
const s32 AUDIENCE_SOUND_TYPE_NUM = 13;

// The data of an audience kind that its members' voices use.
struct AudienceKindData {
    // The base name of the kind's voice for each sound type (AUDIENCE_SOUND_TYPE_*); the stage
    // set's suffix is added.
    const char* m_Voices[AUDIENCE_SOUND_TYPE_NUM];
};

// An item an audience kind can throw, and its chance (after the GameCube game's
// BattleAudienceItemKind).
struct AudienceItemKind {
    const char* m_Item;
    s32 m_Chance;
};

// The number of items and of animations of an AudienceData.
const s32 AUDIENCE_ITEM_KIND_NUM = 19;
const s32 AUDIENCE_ANIM_NUM = 20;

// One audience kind of the audience module (wld::btl::data::s_data, ended by the name "NULL";
// 0x260 bytes).
struct AudienceData {
    const char* m_Name;
    u32 m_Flags;
    const char* m_Model;  // 0x10, see AudienceKindParam::m_Model
    f32 m_ItemOffsetX;
    f32 m_ItemOffsetY;
    f32 m_SpWeight;
    AudienceItemKind m_Items[AUDIENCE_ITEM_KIND_NUM];  // 0x28
    const char* m_Anims[AUDIENCE_ANIM_NUM];            // 0x158
    AudienceKindData m_KindData;                       // 0x1f8
};
static_assert(sizeof(AudienceData) == 0x260, "AudienceData layout");

// Where a scripted move of a member started, where it is and where it ends. A struct of its own: its
// constructor clears it before the members after it (BattleWork::init).
struct AudienceMoveTrack {
    math::Vec3 m_Start;     // 0x00
    math::Vec3 m_Position;  // 0x10
    math::Vec3 m_Target;    // 0x20
};
static_assert(sizeof(AudienceMoveTrack) == 0x30, "AudienceMoveTrack layout");
static_assert(offsetof(AudienceMoveTrack, m_Target) == 0x20, "AudienceMoveTrack layout");

// One audience member.
struct AudienceMember {
    // Clears every member (out of line in main, 0x710044ea78). The member itself has only its
    // members' constructors: `new AudienceWork()` runs them for every seat.
    void clear();

    // AUDIENCE_FLAG_* (script namespace btl::audience)
    u32 m_Flags;
    s32 m_Seq;
    // Set when the status changes (changeStatus).
    bool m_StatusChanged;
    u8 pad_9[0xc - 0x9];
    f32 m_Count;
    f32 m_Params[4];
    s32 m_Status;
    s32 m_Kind;
    s32 m_ItemOnIndex;
    // The model file of the member's kind (AudienceKindParam::m_Model; setupMember loads
    // "contents:/<it>.bfres").
    const char* m_ModelName;  // 0x30
    // The animations of the member's kind (AudienceKindParam::m_Anims).
    const char* const* m_Anims;  // 0x38
    // The data of the member's kind.
    const AudienceKindData* m_KindData;
    // The index in m_Anims of the animation playing on m_Model.
    s32 m_Anime;  // 0x48
    // A timer DispMain runs down while the member is seated and awake (flags 1 and 4).
    f32 m_Timer;  // 0x4c
    f32 m_PolyAnimCount;
    // Cleared with the two counts above when an animation starts (meaning not traced).
    f32 m_AnimeWork[4];  // 0x54
    // The colour added to the member's own; black after a status change.
    nn::util::Color4u8 m_AddColor;
    math::Vec3 m_Position;
    // 1 on each axis when the member is set up.
    math::Vec3 m_Scale;  // 0x80
    math::Vec3 m_Stretch;
    math::Vec3 m_Skew;
    math::Vec3 m_Move;
    // The script's `_Move`.
    math::Vec3 m_SubMove;
    // The way the member faces (mainMemberStatus compares it with the camera's direction).
    math::Vec3 m_Front;  // 0xd0
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_HomePosition;
    // Where the member is drawn (checkMemberOutOfScreen projects it to the screen).
    math::Vec3 m_DispPosition;  // 0x110
    math::Vec3 m_OffsetPosition;
    // The script's `_OffsetPosition`.
    math::Vec3 m_SubOffsetPosition;
    f32 m_Gravity;
    f32 m_Dir;
    unit::BTLUNIT* m_Target;
    s32 m_TargetAud;
    s32 m_SleepTurn;
    // Cleared when the member's own great cheers start (soundGreatCheers).
    bool m_GreatCheersStop;
    bool m_SoundSignal;
    // Set while the member is out of the screen and hidden (checkMemberOutOfScreen).
    bool m_OutOfScreen;
    bool m_OutOfScreenCtrl;
    bool m_EventShow;  // 0x15c
    u8 pad_15d[0x160 - 0x15d];
    f32 m_EventShowTimer;  // 0x160
    struct {
        f32 m_WorkCount;
        f32 m_WorkFrame;
        // The scripted moves (the GameCube release's interp members): the start and end of each
        // axis, the step of the speed and jump moves, the gravity of the jumps and the easing.
        f32 m_MoveStartX;  // 0x178
        f32 m_MoveEndX;
        f32 m_MoveStartY;
        f32 m_MoveEndY;
        f32 m_MoveStartZ;
        f32 m_MoveEndZ;
        math::Vec3 m_MoveDelta;  // 0x190
        f32 m_MoveGravity;       // 0x1a0
        s32 m_MoveType;          // 0x1a4
    };
    s32 m_ShellTurn;
    f32 m_Unk1B4;  // 0x1b4: float phase for m_Kind == 4
    f32 m_Unk1B8;  // 0x1b8: extra Y offset for m_Kind == 4 in dispAudience
    as::ContextHandle m_SubEvent{nullptr};  // 0x1c0
    // The phases a lit Bulky Bob-omb waits before it goes off (checkReactionPerPhase; GameCube
    // TTYD's statusTimer).
    s32 m_StatusTimer;  // 0x1d8
    s32 m_PakkunDstNo;
    // The script the member runs.
    as::ContextHandle m_Event;
    // A move of the script (JumpPosition, MovePosition, FallPosition, DivePosition; laid out as
    // the battle units' moves): where it started, the position it has reached, where it ends,
    // the frames left, the speeds, the direction on the XZ plane (degrees) and the length there,
    // the facing, and the kind of move (BTLUNIT::m_MoveMode's values).
    struct {
        AudienceMoveTrack m_MoveTrack;    // 0x200
        f32 m_MoveFrame;                  // 0x230
        f32 m_MoveSpeed;
        f32 m_FallAccel;
        f32 m_JumpSpeed;
        f32 m_MoveAngle;     // 0x240
        f32 m_MoveDistance;  // 0x244
        // DivePosition's depth below the line (provisional).
        f32 m_DiveDepth;     // 0x248
        s32 m_MoveDirection;  // 0x24c
        u64 pad_250;
        math::Vec3 m_WorkVec;  // 0x260
        u64 pad_270[2];
    };
    s32 m_MoveMode;  // 0x280
    // The sound actor the member's voices play at.
    alignas(16) snd::Handle m_SoundHandle;
    // A second sound handle, constructed with the others (no use traced).
    snd::Handle m_SubSoundHandle;  // 0x2a0
    // The member's own great cheers (soundGreatCheersEx).
    snd::VoiceHandle m_GreatCheers;
    // The member's own voice in a crisis (soundCrisis).
    snd::VoiceHandle m_CrisisVoice;
    // The model file of the member's kind, loaded by setupMember.
    res::ResHandle m_ModelRes;  // 0x2d0
    // A second file of the member (resetMember releases it with m_ModelRes; not traced).
    res::ResHandle m_SubRes;  // 0x2f0
    // The member's model.
    gfx::Handle<base::Model> m_Model;  // 0x310
    // PROVISIONAL: what mainEvent creates m_Model on, entry m_SceneIndex (5) of an array at
    // g_Wld->m_GfxObj + 0x20 (0x20 bytes an entry); the type is not traced.
    gfx::SceneObj* m_Scene = nullptr;  // 0x330
    s32 m_SceneIndex = 5;              // 0x338
};
// From the btl::audience move natives (JumpPositionFirstSp 0x710076ecd0, MovePositionFrame
// 0x710076f330): a 0x340 stride and these members.
static_assert(sizeof(AudienceMember) == 0x340, "AudienceMember layout");
static_assert(offsetof(AudienceMember, m_WorkCount) == 0x170, "AudienceMember layout");
static_assert(offsetof(AudienceMember, m_MoveStartX) == 0x178, "AudienceMember layout");
static_assert(offsetof(AudienceMember, m_MoveDelta) == 0x190, "AudienceMember layout");
static_assert(offsetof(AudienceMember, m_MoveGravity) == 0x1a0, "AudienceMember layout");
static_assert(offsetof(AudienceMember, m_MoveType) == 0x1a4, "AudienceMember layout");

// The voices of the audience that keep playing (AudienceWork::m_Sound).
struct AudienceSound {
    // Stops and releases the voices (0x71006d6674; AudienceWork::end deletes the sound).
    ~AudienceSound();

    // PROVISIONAL: cleared by initSound, not traced further.
    u64 m_Work[5];
    s32 m_WorkState;  // 0x28
    snd::VoiceHandle m_ReactionVoice;
    // The great cheers or the surprise, which do not overlap.
    snd::VoiceHandle m_BurstVoice;
    // The fever loop (soundFever, soundFeverStop).
    snd::VoiceHandle m_FeverVoice;
    // The bingo voice (soundBingoStop).
    snd::VoiceHandle m_BingoVoice;
    // Stopped with a long fade by soundNoizeStop.
    snd::VoiceHandle m_SubVoice;
    snd::VoiceHandle m_Enter;
    // The members whose crisis voices play, by group (index 0 is not used).
    std::vector<AudienceMember*> m_CrisisGroups[AUDIENCE_VOICE_GROUP_NUM];
    // Set when the audience's crisis voices start (soundCrisis, soundBingoOut); m_CrisisType is
    // the sound type (AUDIENCE_SOUND_TYPE_*) they play.
    bool m_Crisis;
    s32 m_CrisisType;
    snd::VoiceHandle m_NoizeVoice;
    // The name of the noise loop playing in m_NoizeVoice.
    const char* m_NoizeName;
    // Cleared with m_NoizeCount when the noise stops (soundNoizeStop).
    bool m_Noize;
    u8 pad_1a1[0x1a4 - 0x1a1];
    // mainSound fades m_NoizeVolume from m_NoizeFrom to m_NoizeTo over m_NoizeCount (the
    // field clock's steps), m_NoizeTime being the time so far; 0 when no fade runs.
    f32 m_NoizeTime;   // 0x1a4
    f32 m_NoizeCount;  // 0x1a8
    f32 m_NoizeFrom;
    f32 m_NoizeTo;
    u8 pad_1b4[0x1b8 - 0x1b4];
    // The name of the fever loop last started (soundFever).
    const char* m_FeverName;
    // The volume of the noise loop (refreshVoiceLoops sets 0.5).
    f32 m_NoizeVolume;
    // The level of the sound effect (bus 0's parameter 0) for how full the stage is (mainSound).
    f32 m_EffectLevel;  // 0x1c4
    // Whether the fever loop's slot was at full volume when it started (soundFever).
    bool m_FeverFullVolume;
};
static_assert(sizeof(AudienceSound) == 0x1d0, "AudienceSound layout");
static_assert(offsetof(AudienceSound, m_EffectLevel) == 0x1c4, "AudienceSound layout");

// Stops the crisis voices at once and the reaction voices with a long fade (0x71006d7540).
void StopCrisisVoices();
// Stops the voice of the audience's entrance with a long fade.
void StopEnterVoice();

// An item thrown by the audience.
struct AudienceItem {
    // Clears the item (0x71006d2e88; AudienceWork::itemOn reuses a slot with it). The item itself
    // has only its members' constructors.
    void clear();

    u32 m_Flags;
    s32 m_Seq;
    f32 m_Count;
    // The seat of the member that throws it (itemOn).
    s32 m_MemberNo;  // 0xc
    const char* m_ItemNo;
    u8 pad_18[0x20 - 0x18];
    // The positions of the throw (the constructor zeroes them; meaning not traced).
    math::Vec3 m_Position;  // 0x20
    f32 m_Scale;            // 0x30
    f32 m_RotateZ;          // 0x34
    u8 pad_38[0x40 - 0x38];
    math::Vec3 m_Velocity;  // 0x40
    math::Vec3 m_Target;  // 0x50
    // The unit the item lands on (-1 for none).
    s32 m_TargetUnit;  // 0x60
    s32 m_TargetPart;  // 0x64
    // The thing thrown, by its kind (the types from the vtables BattleWork::init stores).
    // FIXME: the names of the last two date from before the types were known, and work.cpp reads
    // m_Effect as an item::ItemHandle.
    item::ItemHandle m_Model;     // 0x68
    mobj::MobjHandle m_Shadow;    // 0x88
    unit::ModelHandle m_Effect;   // 0xa8
    // itemOn's `force` argument.
    bool m_Force;  // 0xc8
    u8 pad_c9[0xd0 - 0xc9];
    // The sound the item makes in flight.
    snd::Handle m_Sound;  // 0xd0
};
static_assert(sizeof(AudienceItem) == 0xe0, "AudienceItem layout");
static_assert(offsetof(AudienceItem, m_TargetUnit) == 0x60, "AudienceItem layout");
static_assert(offsetof(AudienceItem, m_Sound) == 0xd0, "AudienceItem layout");

// AudienceWork::m_BaseFlags: the audience is not drawn (btl::sac::aud_set_draw).
const u32 AUDIENCE_BASE_FLAG_NO_DRAW = 1u << 17;
// AudienceWork::m_BaseFlags: BATTLEFLAG_COMMAND as it was on the last frame (AudienceWork::main).
const u32 AUDIENCE_BASE_FLAG_COMMAND = 1u << 16;
// AudienceWork::m_BaseFlags: the reactions of the act (cleared when an act starts), the Punies'
// escape to show at the end of the phase, and a Double or Triple Dip under way.
const u32 AUDIENCE_BASE_FLAG_ACT_MASK = 0x1ff0;
const u32 AUDIENCE_BASE_FLAG_PUNI_ALL_ESCAPE = 0x8000;
// The reactions of an act in AUDIENCE_BASE_FLAG_ACT_MASK (GameCube TTYD's AUDIENCE_FLAG_*; set
// by the declare natives, read by perAct): the action command, the guard and the stylish moves
// good or bad, the enemy damaged or not, an enemy defeated.
const u32 AUDIENCE_BASE_FLAG_AC_GOOD = 0x10;
const u32 AUDIENCE_BASE_FLAG_AC_BAD = 0x20;
const u32 AUDIENCE_BASE_FLAG_GUARD_GOOD = 0x40;
const u32 AUDIENCE_BASE_FLAG_GUARD_BAD = 0x80;
const u32 AUDIENCE_BASE_FLAG_ACROBAT_GOOD = 0x100;
const u32 AUDIENCE_BASE_FLAG_ACROBAT_BAD = 0x200;
const u32 AUDIENCE_BASE_FLAG_ENEMY_DAMAGE = 0x400;
const u32 AUDIENCE_BASE_FLAG_ENEMY_NO_DAMAGE = 0x800;
const u32 AUDIENCE_BASE_FLAG_KILL_ENEMY = 0x1000;
// Star power was gained this act (perAct).
const u32 AUDIENCE_BASE_FLAG_SP_GAINED = 0x2;
const u32 AUDIENCE_BASE_FLAG_MULTI_ITEM = 0x800000;

// The AP report of the audience (0x28 bytes; GameCube TTYD's StarPowerInfo): what an act earns
// in star power (AudienceWork::inviteApInfoReport reads the rates and the bingo chance).
struct AudienceApInfoReport {
    // The weapon of the last successful action command (BattleActionCommandDeclareACResult).
    data::WEAPON* m_Weapon;  // 0x0
    f32 m_AcSuccessRate;  // 0x8: the action command's
    f32 m_AcrobatRate;    // 0xc: the stylish moves'
    f32 m_AcSuccessBonus;  // 0x10 (WEAPON::m_AcSuccessBonus by the result)
    // The stylish move's second value (WEAPON::m_AcrobatBonus; provisional).
    f32 m_AcrobatBonus;  // 0x14
    s32 m_AcSuccessWork;  // 0x18 (WEAPON::m_AcSuccessWork)
    // The chance in a hundred that the break slot turns.
    s32 m_BingoRate;  // 0x1c
    s32 m_Count;      // 0x20
};
static_assert(sizeof(AudienceApInfoReport) == 0x28, "AudienceApInfoReport layout");
static_assert(offsetof(AudienceApInfoReport, m_Count) == 0x20, "AudienceApInfoReport layout");

class AudienceWork {
public:
    // Clears the audience (0x71004495d4): BattleWork::init calls it on the new work, BattleInit
    // again.
    void clear();

    // The audience's sound effects (0x71006d76cc and on); the natives' frame arguments are not
    // passed on.
    // Moves the audience count towards `num` more members, `exNum` of them extra (0x71006d03cc).
    void addTargetNum(f32 num, f32 exNum);
    // The audience's frame (0x71006cfadc): shows the audience window (and the Glitz Pit's UI)
    // when the command menu opens, then runs the events, the members and the sound.
    void main();
    // The three parts of main (0x71006e36a0, 0x71006e4960, 0x71006d6830).
    void mainEvent();
    void mainMember();
    void mainSound();
    // The two parts DispMain runs unless AUDIENCE_BASE_FLAG_STOP is set (0x71006e6f08,
    // 0x71006e785c; GameCube TTYD's BattleAudienceDispAudience and DispItem): the members'
    // models and the thrown items' models.
    void dispAudience();
    void dispItem();
    // Hides member `no` once it leaves the screen and shows it again inside it, while its
    // out-of-screen control is on (0x7100454a0c).
    void checkMemberOutOfScreen(s32 no);
    // Runs the script function `func` (`void func(int no, int front)`) of the audience's script
    // as member `no`'s event "aud_<no>_<name>", turned to the back when `back` (0x71006d413c).
    as::ContextHandle runMemberEvent(s32 no, bool back, const char* name, const char* func);
    // At a turn's end: the events' chances grow (TURN_EVENT_ADD_RATE*), the audience starts to
    // leave once the turn passes the enemies' levels over Mario's, and members come or go
    // towards the target count (0x71006d48f8).
    void requestTurnEvents();
    // The audience's reaction to `unit`'s appeal: star power by the members taking part or by
    // their kinds' weight, and a few more members (0x71006d584c).
    void caseAppeal(unit::BTLUNIT* unit);
    // Creates m_Sound once and clears it (0x71006d64d0).
    void initSound();
    // Stops the fever loop and brings its slot back to full volume (0x71006df6f0).
    void soundFeverStop();
    // Stops the bingo voice with a long fade, then the crisis voices (0x71006ddc60).
    void soundBingoStop();
    // The members seated whose status is in [`low`, `high`] (AUDIENCE_STATUS_*).
    s32 countStatus(s32 low, s32 high);
    // Starts the noise loop and the members' noise for the members awake (0x71006df780).
    void soundNoize();
    // The members taking part in the left (`offset` 0) or right (10) ten columns (0x71006e1264).
    s32 getPPAudienceNumHalf(s32 offset);
    // Works out the audience's counts and seats its members when the battle starts
    // (0x71006e1510).
    void settingAudience();
    // Runs the event of member `no`'s status ("audience_wait", "audience_joy", ...), facing the
    // camera's side (0x7100454c80; mainEvent calls it for each member).
    void mainMemberStatus(s32 no);
    // Makes the audience cheer (0x71006e0fcc; the arguments are not mapped yet): Joy passes
    // (100, 0, 0, 0), JoySacLecture (70, 30, 0, 2).
    void joy(s32 rate, s32 subRate, s32 param, s32 kind);
    // The cheer that ends a battle (0x71006e0ebc); JoyEnding passes 3.
    void joyEnding(s32 kind);
    // The bingo voice for `num` members, as many as the stage holds (0x71006dc824).
    void soundBingoIn(f32 num);
    // The bingo slot sound for `num` (0x71006dca44).
    void soundBingoOut(f32 num, bool onlyPuni);
    // Seats `num` newcomers of kinds weighed by m_EntryKindRates, or sends -`num` members away
    // (0x71006d3d84); how many came (negative: left).
    s32 addNum(s32 num);
    // Plays the voice of `member`'s kind for sound type `type` (AUDIENCE_SOUND_TYPE_*) after
    // `wait` (0x71006d722c), or the voice `name`, both with the stage set's suffix (0x71006d73b8).
    snd::VoiceHandle playVoice(AudienceMember* member, s32 type, f32 wait);
    snd::VoiceHandle playVoice(AudienceMember* member, const char* name, f32 wait);
    // The same for member `no` (the script's SoundPlay/SoundPlayAddAttr; inlined there).
    snd::VoiceHandle playMemberVoice(s32 no, s32 type, f32 wait);
    snd::VoiceHandle playMemberVoice(s32 no, const char* name, f32 wait);
    // Plays the sound `name` at `member` as it is, without the stage set's suffix.
    snd::VoiceHandle playSound(AudienceMember* member, const char* name, f32 wait);
    // Seats a new member of kind `kind` (AUDIENCE_KIND_*) at seat `no`, a large one at the even
    // seat and the one after it, and starts it in status `status` (0x71006d3040); false when the
    // seat is taken.
    bool entry(s32 no, s32 kind, s32 status);
    // Sets up the member just seated at `no` (0x71006e6a18).
    void setupMember(s32 no, s32 kind, s32 status);
    // An empty seat for a newcomer, picked at random with the front rows and the middle columns
    // weighing most (0x71006d36ec); -1 when the stage is full.
    s32 pickEmptySeat();
    // Gives audience member `no` the status `status` (0x71006d0688).
    void changeStatus(s32 no, s32 status);
    // Clears what audience member `no` is doing after it left (0x71006d2b08).
    void resetMember(s32 no);
    // Takes member `no` (and the seat after it, for a large member) out of the audience.
    void removeMember(s32 no) {
        AudienceMember* member = &m_Members[no];
        if (member->m_Flags & 0x80) {
            member[1].m_Flags = 0;
        }
        member->m_Flags = 0;
        resetMember(no);
    }
    // Tells the audience that phase `phase` (BTLSEQ_PHASE_*) starts (0x71006d055c): members put
    // away the items they hold for the player's phase, and the items to throw are chosen for the
    // enemies'.
    void changePhase(s32 phase);
    // Chooses the items the audience throws from the THROW_ITEM_* rates of the battle data
    // (0x71006e46dc).
    void decideThrowItem();
    // Moves the target count by `num`, one member at a time: the further the target is over
    // the base count, the less each one adds; under it, the less each one takes (0x71006e6868).
    void stepTargetNum(f32 num);
    // Seats up to `num` Punies coming in from the side, each adding to the extra count, once a
    // crystal star is held and outside a battle on the audience's area (0x71006e694c).
    void entryPuni(s32 num);
    // Adds event `kind` with `param`; if it is already there, only a negative `param` replaces
    // its value (0x71006e11e0).
    void requestEvent(s32 kind, s32 param);
    // An action command of `weapon` failed (0x71006d4784; the DeclareACResult native's -1): the
    // members free and waiting cheer anyway, and a hammer adds AUDIENCE_EVENT_HAMMER.
    void declareACBad(data::WEAPON* weapon);
    // A quarter of the base count leaves, booing (0x71006d48bc).
    void leaveBooing();
    // A fiftieth of the base count comes in (0x71006d64ac).
    void enterFew();
    // A tenth of the base count leaves, and the audience reacts to it (0x71006d5b74).
    void leaveWithEvent();
    // How far the target count is over the base count, in quarters of the base count.
    s32 getOverRate() const { return static_cast<s32>((m_TargetNum / m_BaseNum - 1.0f) * 4.0f); }
    // Makes member `no` cheer if it is free and waiting: it raises its arms for `time`, jumps or
    // jumps higher, by the three rates.
    void joyMember(s32 no, s32 raiseRate, s32 jumpRate, s32 jump2Rate, f32 time);
    // Member `no` (audience_status.cpp; inlined at link time).
    AudienceMember* getMember(s32 no);
    // `no` if it is a member that can be picked, or -1.
    s32 getFreeMember(s32 no) {
        if (no < 0 || no >= AUDIENCE_MAX) {
            return -1;
        }
        return (m_Members[no].m_Flags & AUDIENCE_FLAG_FREE_MASK) == 1 ? no : -1;
    }
    // Makes member `no` drop an object of kind `type` (0x71006d5c30).
    void fallObject(s32 no, s32 type);
    // A player unit (0x71006ce880; the natives pass 0) or an enemy (0x71006ceb18) for a member to
    // target.
    unit::BTLUNIT* findTargetPlayer(s32 kind);
    unit::BTLUNIT* findTargetEnemy();
    // The member a Piranha Plant member `no` eats (0x71006d2448).
    s32 detectPakkunEatTarget(s32 no);
    void soundEnter();
    void soundCheer();
    void soundBooing();
    void soundEscape();
    void soundSurprise();
    void soundGreatCheers();
    void soundGreatCheersEx();
    void soundSpecial();
    void soundCrisis();
    void soundNoizeStop(f32 fade);
    // Starts the fever loop for the members awake and their great cheers; `keepVolume` starts
    // from the fever slot's current volume and lowers it again (0x71006dedb8).
    void soundFever(bool keepVolume);
    // Restarts the fever loop, or else the noise loop, for the number of members awake when that
    // changed the loop's name (0x71006e0488).
    void refreshVoiceLoops();
    // Hands the AP report `report` on (0x71006d3890; GameCube TTYD's
    // BattleAudience_ApRecoveryBuild): keeps a copy, adds the star power the act earns and may
    // turn the break slot.
    void inviteApInfoReport(AudienceApInfoReport* report);
    // Sets the audience up when the battle starts and ends it (0x71006cf60c, 0x71006d294c).
    void init();
    void end();
    // The audience's reaction after an act (0x71006cfba8) and after a phase (0x71006d07ac; true
    // while it runs).
    void perAct();
    bool checkReactionPerPhase();
    // Puts item `item` on member `no`, up to `max` items (0x71006d2588; the ItemOn native).
    bool itemOn(s32 no, const char* item, s32 max, bool force);
    // A player unit or an enemy for member `no`'s attack (0x71006cec4c, 0x71006ceee4; the
    // DetectTarget*Ex natives).
    unit::BTLUNIT* findTargetPlayerEx(s32 no);
    unit::BTLUNIT* findTargetEnemyEx(s32 no);
    // An empty seat in the middle of the rows the stage set has, or -1 (0x71006d3288).
    s32 pickEmptyCenterSeat();

    u32 m_BaseFlags;
    u8 pad_4[0x8 - 0x4];
    // The audience's event that the sequence waits for (the Punies' escape, the reaction after
    // an act).
    as::ContextHandle m_Event{nullptr};  // 0x8
    // Cleared by clear with the kind parameters below; nothing else reads it.
    u64 m_Spare;  // 0x20
    // A copy of the kinds' parameters per audience kind (clear zeroes it; the battle reads
    // g_AudienceKindParams).
    AudienceKindParam m_KindParams[AUDIENCE_KIND_NUM];  // 0x28
    // The seats, then the guests' benches (from AUDIENCE_MAX, 0x28e50): one array, constructed by
    // one loop.
    AudienceMember m_Members[AUDIENCE_MAX + AUDIENCE_GUEST_MAX];
    AudienceItem m_Items[AUDIENCE_ITEM_MAX];
    // The audience's voices.
    AudienceSound* m_Sound;
    // The AP report btl::InviteApInfoReport hands on and clears.
    AudienceApInfoReport m_ApInfoReport;  // 0x2f2d8 (0x28 bytes)
    f32 m_BaseNum;  // 0x2f300
    f32 m_TargetNum;
    f32 m_TargetExtraNum;
    s32 m_Num;
    // The members in the audience in the right (columns 10-19) and left halves; m_Num is their
    // sum (mainEvent).
    s32 m_RightNum;  // 0x2f310
    s32 m_LeftNum;
    s32 m_Max;
    union {
        // The weight of each kind among the newcomers addNum seats (AUDIENCE_ENTRY_KIND_NUM).
        s32 m_EntryKindRates[14];  // 0x2f31c
        struct {
            u8 pad_2f31c[0x2f340 - 0x2f31c];
            // How many Punies may still come in from the side (entryPuni needs at least one).
            // FIXME: also the tenth entry of m_EntryKindRates.
            s32 m_PuniNum;
            u8 pad_2f344[0x2f354 - 0x2f344];
        };
    };
    s32 m_UpDownPP;
    // The star power the last act's cheer gave (ActCheer: m_UpDownPP, at most 800).
    s32 m_CheerPP;       // 0x2f358
    s32 m_UpDownPPTotal; // 0x2f35c
    // The last AP report inviteApInfoReport took.
    AudienceApInfoReport m_LastApInfoReport;  // 0x2f360 (0x28 bytes)
    // The good acts in a row (up to 2) and the bad ones (up to 5) perAct counts (GameCube
    // TTYD's crowdPleasedStreak and crowdDispleasedStreak).
    s32 m_PleasedStreak;     // 0x2f388
    s32 m_DispleasedStreak;  // 0x2f38c
    // Cleared when a unit's act starts (CommandWork::seqAct).
    s32 m_ActReactionNum;  // 0x2f390
    // Cleared with the count above; not read.
    s32 m_ActReactionWork;  // 0x2f394
    // Cleared when the enemies' phase starts (changePhase).
    // FIXME: the step of checkReactionPerPhase (GameCube TTYD's checkPhaseReactionState).
    union {
        s32 m_MonsterPhaseCount;
        s32 m_PhaseReactionState;
    };
    s32 m_PhaseReactionStep;  // 0x2f39c: the step of the event the phase reaction runs (checkReactionPerPhase)
    // The item thrown to m_PresentTargetId, "ITEM_NULL" once taken (_get_present_item,
    // _delete_present_item).
    const char* m_PresentItem;  // 0x2f3a0
    // 1 when the present hurts its target (CommandWork::setAttackEvent runs
    // btlataudevtPresentItem_Damage, else _Get).
    s32 m_PresentResult;  // 0x2f3a8
    s32 m_PresentTargetId;
    // The items thrown this battle, how many may be (decideThrowItem) and how many hit.
    s32 m_ItemThrowCount;  // 0x2f3b0
    s32 m_ItemThrowMax;
    s32 m_PresentHitCount;
    u8 pad_2f3bc[0x2f3c0 - 0x2f3bc];
    // The weapon the thrown present hits its target with (_damage passes it to
    // BattleCheckDamage).
    data::WEAPON m_PresentWeapon;  // 0x2f3c0
    // The audience member attacking, and where.
    s32 m_AttackAudienceNo;
    f32 m_AttackAudienceX;
    f32 m_AttackAudienceY;
    f32 m_AttackAudienceZ;
    // What happened on stage for the audience to react to: the kinds, a value for each (negative
    // once it must not be changed) and how many there are.
    s32 m_EventKinds[AUDIENCE_EVENT_MAX];
    s32 m_EventParams[AUDIENCE_EVENT_MAX];
    s32 m_EventNum;
    // The chance of each event, grown every turn up to 100 (requestTurnEvents).
    s32 m_TurnEventRates[AUDIENCE_TURN_EVENT_NUM];  // 0x2f6dc
    // How many times the ending cheer ran, up to 4 (joyEnding).
    s32 m_JoyEndingCount;
    bool m_LevelUpFever;
    u8 pad_2f721[0x2f724 - 0x2f721];
    // PROVISIONAL: a count mainEvent takes and clears each frame, and a position it clears
    // (the members hit by an attack and where, not traced).
    s32 m_AttackedNum;  // 0x2f724
    u8 pad_2f728[0x2f730 - 0x2f728];
    math::Vec3 m_AttackedPosition;  // 0x2f730
    // A sound of the audience end stops at once (meaning not traced).
    snd::Handle m_LoopSound;  // 0x2f740
    // A frame count: the members' events run on every other frame by their seats' parity
    // (checkMemberOutOfScreen, mainMemberStatus).
    u32 m_FrameCount;  // 0x2f750
};
// The members' array, as the audience natives index it (0x710076ecd0).
static_assert(offsetof(AudienceWork, m_KindParams) == 0x28, "AudienceWork layout");
static_assert(offsetof(AudienceWork, m_Members) == 0x450, "AudienceWork layout");
static_assert(offsetof(AudienceWork, m_ActReactionWork) == 0x2f394, "AudienceWork layout");
static_assert(offsetof(AudienceMember, m_Position) == 0x70, "AudienceMember layout");

}  // namespace btl
}  // namespace wld
