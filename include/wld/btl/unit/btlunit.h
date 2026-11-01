#pragma once

// A battle unit (RTTI wld::btl::unit::BTLUNIT, derived from wld::HandlePtr): Mario, his partner,
// each enemy and the system units. The battle keeps them in BattleWork::m_Units, indexed by m_Id.
// Members are named after the btl::unit natives that read and write them.

#include <string>

#include "math/vector.h"
#include "script/game.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"

namespace wld {
namespace btl {
namespace unit {

// BTLUNIT::m_KindId of the player's units.
const s32 KIND_ID_MARIO = 4;
const s32 KIND_ID_PARTY = 6;

// A status change the unit announces (BTLUNIT::m_StatusChangeInfo).
struct StatusChangeInfo {
    s32 m_Status;  // -1: none
    u8 pad_4[0x20 - 0x4];
};

class BTLUNIT : public HandlePtr {
public:
    virtual ~BTLUNIT();

    // The part with id `id`: the first part when `id` is negative or the unit has one part,
    // null when no part has that id.
    UNITPARTS* getParts(s32 id) {
        UNITPARTS* parts = m_Parts;
        if (id < 0 || parts->m_Next == nullptr) {
            return parts;
        }
        for (; parts != nullptr; parts = parts->m_Next) {
            if (parts->getId() == id) {
                return parts;
            }
        }
        return nullptr;
    }

    // True unless a status keeps the unit from acting this turn.
    bool canAct() const {
        return m_SleepTurn == 0 && m_StopTurn == 0 && m_FreezeTurn == 0 && m_KoTurn == 0 &&
               !(m_StatusFlags & STATUSFLAG_TURN);
    }

    // Sets the HP, and starts the HP gauge there.
    void setHp(s16 hp) {
        m_Hp = hp;
        m_HpGaugeFrom = hp;
        m_HpGaugeTo = hp;
        f32 rate = static_cast<f32>(hp) / m_MaxHp;
        m_HpGaugeRateFrom = rate;
        m_HpGaugeRateTo = rate;
    }

    // Gives the unit a status for `turn` turns at `power`; a zero turn count clears it
    // (0x710071a98c).
    void setStatus(s32 type, s32 turn, s32 power);
    // The turns and power left of a status (0x710071a500).
    void getStatus(s32 type, s32* turn, s32* power);
    void clearAllStatus();          // 0x7100719be0
    void phaseEventStartDeclare();  // 0x710071fb60

    // Its index in BattleWork::m_Units.
    s32 m_Id;
    u8 pad_14[0x18 - 0x14];
    std::string m_KindBase;
    u8 pad_30[0x38 - 0x30];
    std::string m_KindMonosiri;
    // A UNITKIND_* name.
    std::string m_Kind;
    // KIND_ID_*
    s32 m_KindId;
    // BTL_BELONG_*
    s32 m_Belong;
    s32 m_Rank;
    s32 m_PartyNumber;
    u8 pad_78[0x80 - 0x78];
    data::UNITDATA* m_UnitData;
    // The first part; the others follow UNITPARTS::m_Next.
    UNITPARTS* m_Parts;
    u8 pad_90[0x290 - 0x90];
    // UNITFLAG_*
    u32 m_UnitFlags;
    s32 m_MultiItemState;
    s32 m_MaxMoveCount;
    s32 m_MoveCount;
    s32 m_ThisTurnMaxMoveCount;
    u8 pad_2a4[0x2a8 - 0x2a4];
    s32 m_SwallowParam;
    // SWALLOWATTR_*
    s32 m_SwallowAttribute;
    u8 pad_2b0[0x2c0 - 0x2b0];
    math::Vec3 m_HomePosition;
    math::Vec3 m_Position;
    u8 pad_2e0[0x2f0 - 0x2e0];
    math::Vec3 m_DispOffset;
    math::Vec3 m_BaseRotate;
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_RotateOffsetCenter;
    math::Vec3 m_Scale;
    math::Vec3 m_BaseScale;
    math::Vec3 m_MsgOffset;
    math::Vec3 m_TogeOffset;
    math::Vec3 m_PositionItemBaseOffset;
    math::Vec3 m_PositionItemOffset;
    math::Vec3 m_StatusEffectOffset;
    math::Vec3 m_SleepEffectOffset;
    math::Vec3 m_FreezeEffectOffset;
    math::Vec3 m_FreezeEffectScale;
    math::Vec3 m_BiribiriEffectOffset;
    math::Vec3 m_ConfuseBikkuriOffset;
    s32 m_Width;
    s32 m_Height;
    s32 m_StatusIconOffsetX;
    s32 m_StatusIconOffsetY;
    s32 m_HPGaugeOffsetX;
    s32 m_HPGaugeOffsetY;
    u8 pad_418[0x420 - 0x418];
    math::Vec3 m_CutBaseOffset;
    f32 m_CutWidth;
    f32 m_CutHeight;
    u8 pad_438[0x440 - 0x438];
    math::Vec3 m_BintaHitOffset;
    math::Vec3 m_KissHitOffset;
    // UNITATTR_*
    u32 m_Attribute;
    s32 m_MaxHp;
    u8 pad_468[0x46c - 0x468];
    s32 m_Hp;
    s32 m_MaxFp;
    u8 pad_474[0x47c - 0x474];
    s32 m_Fp;
    u8 pad_480[0x484 - 0x480];
    f32 m_StatusMg;
    u8 pad_488[0x48c - 0x488];
    s32 m_SleepTurn;
    u8 pad_490[0x494 - 0x490];
    s32 m_StopTurn;
    u8 pad_498[0x4b4 - 0x498];
    s32 m_FreezeTurn;
    u8 pad_4b8[0x4d8 - 0x4b8];
    s32 m_OverTurnCount;
    u8 pad_4dc[0x500 - 0x4dc];
    s32 m_KoTurn;
    u8 pad_504[0x624 - 0x504];
    // STATUSFLAG_*
    u32 m_StatusFlags;
    // The unit guarding this one.
    s32 m_ProtectId;
    u8 pad_62c[0x640 - 0x62c];
    data::REGISTSTATUS* m_Regist;
    u8 pad_648[0x680 - 0x648];
    f32 m_JumpFrame;
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    u8 pad_690[0x69c - 0x690];
    s32 m_MoveDirection;
    s32 m_FaceDirection;
    u8 pad_6a4[0x774 - 0x6a4];
    // HPGAUGEFLAG_*
    u32 m_HpGaugeFlags;
    u8 pad_778[0x788 - 0x778];
    // The HP gauge animation: from and to HP, and the matching rates.
    s32 m_HpGaugeFrom;
    s32 m_HpGaugeTo;
    f32 m_HpGaugeRateTo;
    f32 m_HpGaugeRateFrom;
    u8 pad_798[0x106c - 0x798];
    s32 m_HpDamageCount;
    s32 m_TotalHpDamage;
    s32 m_TotalFpDamage;
    u8 pad_1078[0x107c - 0x1078];
    s32 m_HpDamage;
    s32 m_FpDamage;
    s32 m_FpRealDamage;
    u8 pad_1088[0x108c - 0x1088];
    s32 m_DamagePattern;
    u32 m_DamageCode;
    // UNITTOKEN_*
    u32 m_Token;
    u8 pad_1098[0x109c - 0x1098];
    s32 m_SuitoruPoint;
    u8 pad_10a0[0x10a8 - 0x10a0];
    std::string m_AttackWeaponId;
    std::string m_DamageWeaponId;
    s32 m_DamageUnitId;
    u8 pad_10dc[0x1508 - 0x10dc];
    s32 m_TalkBodyId;
    u8 pad_150c[0x1510 - 0x150c];
    const char* m_TalkPose;
    char m_TalkPoseName[0x40];
    const char* m_StayPose;
    char m_StayPoseName[0x40];
    u8 pad_15a0[0x15a4 - 0x15a0];
    f32 m_AnimeAutoBlendFrame;
    u8 pad_15a8[0x1610 - 0x15a8];
    s32 m_BadgeIchikaBachika;
    u8 pad_1614[0x165c - 0x1614];
    s32 m_HeartSuitoruPoint;
    s32 m_FlowerSuitoruPoint;
    u8 pad_1664[0x1690 - 0x1664];
    std::string m_PossessionItem;
    u8 pad_16a8[0x16e0 - 0x16a8];
    std::string m_StolenItem;
    u8 pad_16f8[0x1718 - 0x16f8];
    void* m_ItemList;
    s32 m_StolenCoin;
    f32 m_MoveColorLvTarget;
    u8 pad_1728[0x1928 - 0x1728];
    StatusChangeInfo m_StatusChangeInfo[6];
    u8 pad_19e8[0x19f4 - 0x19e8];
    s32 m_AttackCount;
    std::string m_SoundSignalAddName;
    u8 pad_1a10[0x25c8 - 0x1a10];
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
