#pragma once

// wld::btl::BattleSetData (0x458 bytes): the setup of a battle, which the pouch keeps for the
// encounter being entered and each NPC for its own. Split out of battle.h so that the pouch can
// hold one.

#include <string>

#include "types.h"

namespace wld {
namespace btl {

struct BgSetAttackData;
struct BattleSetGroup;

// The setup of the battle being fought (FieldBattleInfo::m_SetData).
struct BattleSetData {
    ~BattleSetData();  // 0x71002aea5c
    BattleSetData& operator=(const BattleSetData& other);  // 0x71002afbec

    // Empties the setup: no group, and "ITEM_NULL" in every item string (0x71002af190).
    void clear();

    union {
        bool m_IsSet;
        char m_Name[0x40];
    };
    const BgSetAttackData* m_BgSetAttack;
    // BATTLESET_FLAG_*
    u32 m_Flags;
    // Two more item strings of the setup (what they hold is not known).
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
    // The items each party member holds and had stolen ("ITEM_NULL" for none), by party number,
    // with a second item string and a word of each member.
    std::string m_PossessionItem[8];
    std::string m_PossessionItemSub[8];
    u64 m_PartyWork[8];
    std::string m_StolenItem[8];
    s32 m_StolenWork[8];
    std::string m_StolenItemSub[8];
    // FIXME: clear empties the work as nine words; from 0x400 it is how the audience is made up
    // (AudienceWork::settingAudience: modes 0 and 1 the pouch's count, 4 half again as many, 2,
    // 3 and 5 to 8 a full stage; GameCube TTYD's NpcBattleRandom mode) and the members of each
    // kind it takes for "jon_100_02_off_1".
    // The fourteen kind counts run on into the word clear calls m_WorkCount: settingAudience reads and
    // writes all fourteen straight off the set data (0x404-0x438). The audience view comes first because
    // clang gives the union the type of its first member: with m_Work first, the count addresses are built
    // off a rebased setData+0x3f0 register that main does not have.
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
    };
    // clear empties these as two words and one; an NPC's setup keeps its battle's BGM and rule
    // there (npc::Npc::setBattleSet, btl::SetBattleRule).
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

}  // namespace btl
}  // namespace wld
