#pragma once

// wld::btl::BattleSetData (0x458 bytes): the setup of a battle, which the pouch keeps for the
// encounter being entered and each NPC for its own. Split out of battle.h so that the pouch can
// hold one, with FieldBattleInfo, which the pouch holds too.

#include <string>

#include "types.h"

namespace wld {
namespace btl {

struct BgSetAttackData;
struct BattleSetGroup;

/** The setup of the battle being fought (FieldBattleInfo::m_SetData). */
struct BattleSetData {
    /**
     * Declared, so that a list-initialised setup (npc::Npc's) is emptied member by member and not with
     * one memset of the whole object.
     */
    BattleSetData() = default;
    ~BattleSetData();
    BattleSetData& operator=(const BattleSetData& other);

    /** Empties the setup: no group, and "ITEM_NULL" in every item string. */
    void clear();

    /** The words from 0x3f0 to 0x43c, for the setup emptied by npc::Npc's constructor. */
    struct AudienceSetting {
        /** Picks the constructor that empties the words. */
        struct Empty {};
        AudienceSetting() = default;
        explicit AudienceSetting(Empty) : m_Words() {}

        s32 m_Words[19];
    };

    union {
        bool m_IsSet;
        char m_Name[0x40];
    };
    const BgSetAttackData* m_BgSetAttack;
    // BATTLESET_FLAG_*
    u32 m_Flags;
    // The item of the battle group's record (BattleGroupData::setItem), and the item the battle drops
    // (DecideBattleRewards).
    std::string m_SetItem0;
    std::string m_SetItem1;
    union {
        u64 m_SetWork;
        // The coins the battle drops for Mario's HP and FP (DecideBattleRewards).
        struct {
            s32 m_HpCoin;  // 0x80
            s32 m_FpCoin;  // 0x84
        };
    };
    const BattleSetGroup* m_Group;
    // The items each enemy of the group holds, by its number (BTLUNIT::m_PartyNumber), and the item taken
    // from it ("ITEM_NULL" for none), with a word of each enemy.
    std::string m_PossessionItem[8];
    std::string m_PossessionItemSub[8];
    u64 m_PartyWork[8];
    std::string m_StolenItem[8];
    s32 m_StolenWork[8];
    std::string m_StolenItemSub[8];
    // From 0x400 on: how the audience is made up (AudienceWork::settingAudience: modes 0 and 1 the
    // pouch's count, 4 half again as many, 2, 3 and 5 to 8 a full stage; GameCube TTYD's NpcBattleRandom
    // mode) and the members of each kind it takes for "jon_100_02_off_1". clear empties the same bytes as
    // nine words and m_WorkCount.
    // FAKE: the audience view comes first: clang gives the union the type of its first member, and
    // settingAudience's addresses follow from that.
    union {
        struct {
            u64 m_AudienceWork[2];
            s32 m_AudienceMode;         // 0x400
            s32 m_AudienceKindNum[14];  // 0x404
        };
        struct {
            u64 m_Work[9];
            s32 m_WorkCount;  // 0x438
        };
        // The whole of it, emptied by npc::Npc's constructor.
        AudienceSetting m_AudienceSetting;
    };
    // clear empties these as two words and one; an NPC's setup keeps its battle's BGM and rule
    // there (npc::Npc::setBattleGroup, btl::SetBattleRule).
    union {
        u64 m_Work2[2];
        struct {
            const char* m_Bgm;   // 0x440
            s32 m_RuleType;      // 0x448
            s32 m_RuleParam0;    // 0x44c
        };
    };
    union {
        s32 m_WorkFlags;
        s32 m_RuleParam1;  // 0x450
    };
};
static_assert(sizeof(BattleSetData) == 0x458, "BattleSetData layout");

/**
 * What the field passed to the battle (BattleWork::m_FieldBattleInfo, pouch::PouchData::battleInfo).
 * Only the members the natives use are mapped.
 */
struct FieldBattleInfo {
    s32 reserved_0;
    std::string m_PartyKind;  // 0x8
    s32 m_FirstAttack;  // nonzero: the battle starts with a first strike
    u8 pad_24[0x28 - 0x24];
    BattleSetData* m_SetData;
    BattleSetData m_BattleSetData;  // 0x30
    // How the battle ended (btl::GetResult; BATTLERESULT_*).
    s32 m_Result;                   // 0x488
    s32 m_StoredCoin;
    // The rule of a Glitz Pit match (BATTLERULETYPE_*), 0 outside one: the status window natives show and
    // hide the arena's UI with the status window.
    s32 m_ArenaMatch;
    // How the match's condition (m_ArenaMatch is its rule type) was kept, and its bounds (the
    // judged count against m_RuleParam and m_RuleParam2; 0xff and up for none).
    s32 m_RuleKeepResult;  // 0x494
    u32 m_RuleParam;       // 0x498
    u32 m_RuleParam2;      // 0x49c
    std::string m_StageModelName;  // 0x4a0
    // A second model shown with the stage's, "" for none (BgSetAttackData::m_SubStageModelName).
    std::string m_SubStageModelName;  // 0x4b8
    // The party member (as fld::party's m_PartyMemberType) with Mario when the battle ended, 0 for
    // none: the field makes it the one that follows him.
    s32 m_EndPartyKind;  // 0x4d0
};
static_assert(sizeof(FieldBattleInfo) == 0x4d8, "FieldBattleInfo layout");

}  // namespace btl
}  // namespace wld
