#pragma once

// The battle's audience (no RTTI): the work object behind BattleWork::m_Audience, with a seat for
// each audience member and the items they throw. Members are named after the btl::audience
// natives that read and write them.

#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "math/vector.h"
#include "nn/util/util_Color.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
}
namespace data {
struct WEAPON;
}

const s32 AUDIENCE_MAX = 200;
const s32 AUDIENCE_ITEM_MAX = 100;
const s32 AUDIENCE_EVENT_MAX = 16;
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

// What the battle keeps for each audience kind (g_AudienceKindParams).
struct AudienceKindParam {
    // A large member, which takes two seats (an even one and the one after it).
    bool m_Large : 1;
    u8 pad_1[0x38 - 0x1];
};
// One per audience kind (0x7100ece6d0).
extern AudienceKindParam g_AudienceKindParams[AUDIENCE_KIND_NUM];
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

// One audience member.
struct AudienceMember {
    // Clears every member (out of line in main, 0x710044ea78).
    AudienceMember();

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
    u8 pad_2c[0x40 - 0x2c];
    // The data of the member's kind.
    const AudienceKindData* m_KindData;
    u8 pad_48[0x50 - 0x48];
    f32 m_PolyAnimCount;
    u8 pad_54[0x64 - 0x54];
    // The colour added to the member's own; black after a status change.
    nn::util::Color4u8 m_AddColor;
    u8 pad_68[0x70 - 0x68];
    math::Vec3 m_Position;
    u8 pad_80[0x90 - 0x80];
    math::Vec3 m_Stretch;
    math::Vec3 m_Skew;
    math::Vec3 m_Move;
    // The script's `_Move`.
    math::Vec3 m_SubMove;
    u8 pad_d0[0xe0 - 0xd0];
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_HomePosition;
    u8 pad_110[0x120 - 0x110];
    math::Vec3 m_OffsetPosition;
    // The script's `_OffsetPosition`.
    math::Vec3 m_SubOffsetPosition;
    f32 m_Gravity;
    f32 m_Dir;
    unit::BTLUNIT* m_Target;
    s32 m_TargetAud;
    s32 m_SleepTurn;
    u8 pad_158[0x159 - 0x158];
    bool m_SoundSignal;
    bool m_PoseLock;
    bool m_OutOfScreenCtrl;
    u8 pad_15c[0x170 - 0x15c];
    f32 m_WorkCount;
    f32 m_WorkFrame;
    u8 pad_178[0x1b0 - 0x178];
    s32 m_ShellTurn;
    u8 pad_1b4[0x1dc - 0x1b4];
    s32 m_PakkunDstNo;
    // The script the member runs.
    as::ContextHandle m_Event;
    u8 pad_1f8[0x234 - 0x1f8];
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    u8 pad_240[0x290 - 0x240];
    // The sound actor the member's voices play at.
    snd::Handle m_SoundHandle;
    u8 pad_2a0[0x2b0 - 0x2a0];
    // The member's own great cheers (soundGreatCheersEx).
    snd::VoiceHandle m_GreatCheers;
    // The member's own voice in a crisis (soundCrisis).
    snd::VoiceHandle m_CrisisVoice;
    u8 pad_2d0[0x340 - 0x2d0];
};

// The voices of the audience that keep playing (AudienceWork::m_Sound).
struct AudienceSound {
    u8 pad_0[0x30 - 0x0];
    snd::VoiceHandle m_ReactionVoice;
    // The great cheers or the surprise, which do not overlap.
    snd::VoiceHandle m_BurstVoice;
    // The fever loop (soundFever, StopFeverVoice).
    snd::VoiceHandle m_FeverVoice;
    // The bingo voice (StopBingoVoice).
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
    u8 pad_1a1[0x1a8 - 0x1a1];
    s32 m_NoizeCount;
    u8 pad_1ac[0x1b8 - 0x1ac];
    // The name of the fever loop last started (soundFever).
    const char* m_FeverName;
    // The volume of the noise loop (refreshVoiceLoops sets 0.5).
    f32 m_NoizeVolume;
    u8 pad_1c4[0x1c8 - 0x1c4];
    // Whether the fever loop's slot was at full volume when it started (soundFever).
    bool m_FeverFullVolume;
};

// Stops the crisis voices at once and the reaction voices with a long fade (0x71006d7540).
void StopCrisisVoices();
// Stops the bingo voice with a long fade, then the crisis voices (0x71006dd270).
void StopBingoVoice();
// Stops the fever loop and brings its slot back to full volume (0x71006df6f0).
void StopFeverVoice();

// An item thrown by the audience.
struct AudienceItem {
    u32 m_Flags;
    s32 m_Seq;
    f32 m_Count;
    u8 pad_c[0x10 - 0xc];
    const char* m_ItemNo;
    u8 pad_18[0xe0 - 0x18];
};

// AudienceWork::m_BaseFlags: the audience is not drawn (btl::sac::aud_set_draw).
const u32 AUDIENCE_BASE_FLAG_NO_DRAW = 1u << 17;

class AudienceWork {
public:
    // The audience's sound effects (0x71006d76cc and on); the natives' frame arguments are not
    // passed on.
    // Moves the audience count towards `num` more members, `exNum` of them extra (0x71006d03cc).
    void addTargetNum(f32 num, f32 exNum);
    // Makes the audience cheer (0x71006e0fcc; the arguments are not mapped yet): Joy passes
    // (100, 0, 0, 0), JoySacLecture (70, 30, 0, 2).
    void joy(s32 rate, s32 subRate, s32 param, s32 kind);
    // The cheer that ends a battle (0x71006e0ebc); JoyEnding passes 3.
    void joyEnding(s32 kind);
    // The bingo voice for `num` members, as many as the stage holds (0x71006dc824).
    void soundBingoIn(f32 num);
    // The bingo slot sound for `num` (0x71006dca44).
    void soundBingoOut(f32 num, bool onlyPuni);
    // Adds `num` to the audience count (0x71006d3d84).
    void addNum(s32 num);
    // Plays the voice of `member`'s kind for sound type `type` (AUDIENCE_SOUND_TYPE_*) after
    // `wait` (0x71006d722c), or the voice `name`, both with the stage set's suffix (0x71006d73b8).
    snd::VoiceHandle playVoice(AudienceMember* member, s32 type, f32 wait);
    snd::VoiceHandle playVoice(AudienceMember* member, const char* name, f32 wait);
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

    u32 m_BaseFlags;
    u8 pad_4[0x450 - 0x4];
    AudienceMember m_Members[AUDIENCE_MAX];
    u8 pad_28e50[0x29b50 - 0x28e50];
    AudienceItem m_Items[AUDIENCE_ITEM_MAX];
    // The audience's voices.
    AudienceSound* m_Sound;
    u8 pad_2f2d8[0x2f300 - 0x2f2d8];
    f32 m_BaseNum;
    f32 m_TargetNum;
    f32 m_TargetExtraNum;
    s32 m_Num;
    u8 pad_2f310[0x2f318 - 0x2f310];
    s32 m_Max;
    u8 pad_2f31c[0x2f354 - 0x2f31c];
    s32 m_UpDownPP;
    u8 pad_2f358[0x2f398 - 0x2f358];
    // Cleared when the enemies' phase starts (changePhase).
    s32 m_MonsterPhaseCount;
    u8 pad_2f39c[0x2f3ac - 0x2f39c];
    s32 m_PresentTargetId;
    u8 pad_2f3b0[0x2f648 - 0x2f3b0];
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
    u8 pad_2f6dc[0x2f71c - 0x2f6dc];
    // How many times the ending cheer ran, up to 4 (joyEnding).
    s32 m_JoyEndingCount;
    bool m_LevelUpFever;
    u8 pad_2f721[0x2f728 - 0x2f721];
};

}  // namespace btl
}  // namespace wld
