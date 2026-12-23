// The script namespace `btl::unit`: natives that read and change the battle units
// (wld::btl::unit::BTLUNIT).

#include <algorithm>
#include <cmath>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/models/pera_chara.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "script/badgeshop.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/event.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/weapon/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/res/res_script.h"
#include "wld/system.h"

using namespace wld::btl;
using namespace wld::btl::unit;

// A coordinate argument that keeps the current value.
static const s32 KEEP = -250000000;
static const f32 KEEP_F = -250000000.0f;

/** Empties a context handle (the slot first, as::Handle::reset stores the serial first). */
static inline void ClearHandle(as::ContextHandle& handle) {
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    handle.m_Serial = 0;
    handle.m_Ptr = nullptr;
}

/** Sets the components of `v` that are not KEEP_F. */
static inline void SetKeep(math::Vec3& v, f32 x, f32 y, f32 z) {
    if (x != KEEP_F) {
        v.set_x(x);
    }
    if (y != KEEP_F) {
        v.set_y(y);
    }
    if (z != KEEP_F) {
        v.set_z(z);
    }
}

/** Does nothing in this version. */
static void DebugAddAttackKind(s32 id, const as::string& kind) {
    as::Context::current()->done();
}

/** Always gives an empty text in this version. */
static as::string DebugGetSelectAttackKind(s32 id) {
    as::string kind("");
    as::Context::current()->done();
    return kind;
}

/** Drops the status `status` from the list of status changes that a unit still has to announce. */
static void StatusChangeInfoResetAnnouce(s32 id, s32 status) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        for (s32 i = 0; i < 6; i++) {
            if (unit->m_StatusChangeInfo[i].m_Status == status) {
                unit->m_StatusChangeInfo[i].m_Status = -1;
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the text that is added to the names of a unit's sounds. */
static void SetSoundSignalAddName(s32 id, const as::string& name) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_SoundSignalAddName = name.c_str();
    }
    as::Context::current()->done();
}

/** Moves a point by the offset at which a unit's Star Points come out. */
static void _add_star_point_disp_offset(s32 id, f32& x, f32& y, f32& z) {
    u32 index = BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = g_BattleWork->m_Units[index];
    x += unit->m_UnitData->m_StarPointDispOffset.get_x();
    y += unit->m_UnitData->m_StarPointDispOffset.get_y();
    z += unit->m_UnitData->m_StarPointDispOffset.get_z();
    as::Context::current()->done();
}

/** Shows a unit. */
static void Show(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Attribute &= ~UNITATTR_DispOff;
    }
    as::Context::current()->done();
}

/** Hides a unit. */
static void Hide(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Attribute |= UNITATTR_DispOff;
    }
    as::Context::current()->done();
}

/** Turns a relative unit id into the real one, or BTLID_INVALID when that unit is gone. */
static s32 GetUnitId(s32 id) {
    s32 index = BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    s32 result = BTLID_INVALID;
    if (unit != nullptr) {
        result = (unit->m_UnitFlags & UNITFLAG_Broken) ? BTLID_INVALID : index;
    }
    as::Context::current()->done();
    return result;
}

/** The kind of a unit, or UNITKIND_NULL. */
static as::string GetUnitKind(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string kind("UNITKIND_NULL");
    if (unit != nullptr) {
        kind = unit->m_Kind.c_str();
    }
    as::Context::current()->done();
    return kind;
}

/** The base kind that a unit's kind was made from, or UNITKIND_NULL. */
static as::string GetUnitKindBase(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string kind("UNITKIND_NULL");
    if (unit != nullptr) {
        kind = unit->m_KindBase.c_str();
    }
    as::Context::current()->done();
    return kind;
}

/** Sets the kind under which Goombella's Tattle looks up a unit. */
static void SetUnitKindMonosiri(s32 id, const as::string& kind) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_KindMonosiri = kind.c_str();
    }
    as::Context::current()->done();
}

/** The number of a unit's kind (KIND_ID_*), or 0. */
static s32 GetUnitKindId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 kind;
    if (unit != nullptr) {
        kind = unit->m_KindId;
    } else {
        kind = 0;
    }
    as::Context::current()->done();
    return kind;
}

/** The unit that fights beside this one: the partner for Mario, and Mario for everyone else. */
static s32 GetPartnerId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 partner = BTLID_INVALID;
    if (unit != nullptr) {
        BTLUNIT* other;
        if (unit->m_KindId == UNITKIND_MARIO) {
            other = g_BattleWork->getParty();
        } else {
            other = g_BattleWork->getMario();
        }
        if (other != nullptr) {
            partner = other->m_Id;
        }
    }
    as::Context::current()->done();
    return partner;
}

/** The Mario on the same side as a unit, or BTLID_INVALID. */
static s32 GetMarioId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 mario = BTLID_INVALID;
    if (unit != nullptr) {
        s32 index = g_BattleWork->findUnit(unit->m_Belong, UNITKIND_MARIO);
        if (!(index < 0 || index >= UNIT_MAX)) {
            mario = index;
        }
    }
    as::Context::current()->done();
    return mario;
}


/** The partner on the same side as a unit, or BTLID_INVALID. */
static s32 GetPartyId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 party = BTLID_INVALID;
    if (unit != nullptr) {
        s32 index = g_BattleWork->findUnit(unit->m_Belong, UNITKIND_PARTY);
        if (!(index < 0 || index >= UNIT_MAX)) {
            party = index;
        }
    }
    as::Context::current()->done();
    return party;
}

/** Sets the level of a unit, which counts for the Star Points it gives. */
static void SetRank(s32 id, s32 rank) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Rank = rank;
    }
    as::Context::current()->done();
}

/** The level of a unit, which counts for the Star Points it gives, or 0. */
static s32 GetRank(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 rank;
    if (unit != nullptr) {
        rank = unit->m_Rank;
    } else {
        rank = 0;
    }
    as::Context::current()->done();
    return rank;
}

/** Makes the unit `target` protect a unit: it takes the hits instead. */
static void SetGuard(s32 id, s32 target) {
    as::Context* context = as::Context::current();
    BTLUNIT* unit = GetUnit(context, id);
    if (unit != nullptr) {
        unit->m_ProtectId = BattleTransID(context, target);
    }
    as::Context::current()->done();
}

/** The unit that protects this one, or BTLID_INVALID. */
static s32 GetProtectId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 protect;
    if (unit != nullptr) {
        protect = unit->m_ProtectId;
    } else {
        protect = BTLID_INVALID;
    }
    as::Context::current()->done();
    return protect;
}

/** The shell that guards a unit (Koops's Shell Shield), or BTLID_INVALID. */
static s32 GetGuardKouraId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 koura;
    BTLUNIT* guard;
    if (unit != nullptr && (guard = unit->getGuardKoura()) != nullptr) {
        koura = guard->m_Id;
    } else {
        koura = BTLID_INVALID;
    }
    as::Context::current()->done();
    return koura;
}

/** The number of a unit's body part. */
static s32 GetBodyId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 body = 0;
    if (unit != nullptr) {
        body = BTLID_INVALID;
        for (UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & PARTSATTR_Body) {
                body = parts->getId();
                break;
            }
        }
    }
    as::Context::current()->done();
    return body;
}

/** Whether any of the unit flags `flag` (UNITFLAG_*) is set. */
static bool CheckUnitFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_UnitFlags & flag) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Sets unit flags (UNITFLAG_*). */
static void OnUnitFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitFlags |= flag;
    }
    as::Context::current()->done();
}

/** Clears unit flags (UNITFLAG_*). */
static void OffUnitFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitFlags &= ~flag;
    }
    as::Context::current()->done();
}

/** Whether any of a unit's state marks `flag` (UNITTOKEN_*) is set. */
static bool CheckToken(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_Token & flag) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Sets state marks of a unit (UNITTOKEN_*). */
static void OnToken(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Token |= flag;
    }
    as::Context::current()->done();
}

/** Clears state marks of a unit (UNITTOKEN_*). */
static void OffToken(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Token &= ~flag;
    }
    as::Context::current()->done();
}

/** Whether a unit has any of the properties `attr` (UNITATTR_*). */
static bool CheckAttribute(s32 id, s32 attr) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_Attribute & attr) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Gives a unit properties (UNITATTR_*). */
static void OnAttribute(s32 id, s32 attr) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Attribute |= attr;
    }
    as::Context::current()->done();
}

/** Takes properties from a unit (UNITATTR_*). */
static void OffAttribute(s32 id, s32 attr) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Attribute &= ~attr;
    }
    as::Context::current()->done();
}

/** Changes the kind of a unit. */
static void ChangeKind(s32 id, const as::string& kind) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Kind = kind;
    }
    as::Context::current()->done();
}

/** Changes the number of a unit's kind (KIND_ID_*). */
static void ChangeKindId(s32 id, s32 kind) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_KindId = kind;
    }
    as::Context::current()->done();
}

/** The HP of a unit. */
static s32 GetHP(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 hp;
    if (unit != nullptr) {
        hp = unit->m_Hp;
    } else {
        hp = 0;
    }
    as::Context::current()->done();
    return hp;
}

/** The FP of a unit. The partner uses Mario's. */
static s32 GetFP(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 fp;
    if (unit != nullptr) {
        // The partner's FP are Mario's.
        if (unit->m_KindId == UNITKIND_PARTY) {
            unit = g_BattleWork->getMario();
        }
        fp = unit->m_Fp;
    } else {
        fp = 0;
    }
    as::Context::current()->done();
    return fp;
}

/** The highest HP of a unit. */
static s32 GetMaxHP(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 hp;
    if (unit != nullptr) {
        hp = unit->m_MaxHp;
    } else {
        hp = 0;
    }
    as::Context::current()->done();
    return hp;
}

/** The highest FP of a unit. The partner uses Mario's. */
static s32 GetMaxFP(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 fp;
    if (unit != nullptr) {
        if (unit->m_KindId == UNITKIND_PARTY) {
            unit = g_BattleWork->getMario();
        }
        fp = unit->m_MaxFp;
    } else {
        fp = 0;
    }
    as::Context::current()->done();
    return fp;
}

/** Sets the HP of a unit. */
static void SetHP(s32 id, s32 hp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setHp(hp);
    }
    as::Context::current()->done();
}

/** Sets the FP of a unit. For the partner it sets Mario's. */
static void SetFP(s32 id, s32 fp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_KindId == UNITKIND_PARTY) {
            unit = g_BattleWork->getMario();
        }
        unit->m_Fp = static_cast<s16>(fp);
    }
    as::Context::current()->done();
}

/** Sets the highest HP of a unit. */
static void SetMaxHP(s32 id, s32 hp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MaxHp = static_cast<s16>(hp);
    }
    as::Context::current()->done();
}

/** Sets the highest FP of a unit. For the partner it sets Mario's. */
static void SetMaxFP(s32 id, s32 fp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_KindId == UNITKIND_PARTY) {
            unit = g_BattleWork->getMario();
        }
        unit->m_MaxFp = fp;
    }
    as::Context::current()->done();
}


/** The part of a unit that was hit last, or 0. */
static s32 GetDamagePartsId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 parts;
    if (unit != nullptr && unit->m_DamageParts != nullptr) {
        parts = unit->m_DamageParts->getId();
    } else {
        parts = 0;
    }
    as::Context::current()->done();
    return parts;
}

/** The HP a unit lost in the last hit. */
static s32 GetHpDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_HpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** The HP a unit lost in all hits of the attack together. */
static s32 GetTotalHpDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_TotalHpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** The FP damage of the last hit on a unit. */
static s32 GetFpDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_FpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** The FP damage of all hits of the attack on a unit together. */
static s32 GetTotalFpDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_TotalFpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** The FP that the last hit really took from a unit. */
static s32 GetFpRealDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_FpRealDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** Always 2 in this version. */
static s32 GetTotalFpRealDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    return 2;
}

/** Gives a unit HP back. */
static void RecoverHP(s32 id, s32 hp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->recoverHp(hp);
    }
    as::Context::current()->done();
}

/** How many HP a unit's draining badges give back after its attack: no more than the damage it did. */
static s32 _get_heart_suitoru_point(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 point;
    if (unit != nullptr) {
        point = unit->m_HeartSuitoruPoint > unit->m_SuitoruPoint ? unit->m_SuitoruPoint : unit->m_HeartSuitoruPoint;
    } else {
        point = 0;
    }
    as::Context::current()->done();
    return point;
}

/** How many FP a unit's draining badges give back after its attack: no more than the damage it did. */
static s32 _get_flower_suitoru_point(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 point;
    if (unit != nullptr) {
        point = unit->m_FlowerSuitoruPoint > unit->m_SuitoruPoint ? unit->m_SuitoruPoint : unit->m_FlowerSuitoruPoint;
    } else {
        point = 0;
    }
    as::Context::current()->done();
    return point;
}


/** How many coins a defeated unit leaves: a fixed number, and more by chance. */
static s32 GetCoin(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 coin;
    if (unit != nullptr) {
        coin = unit->m_UnitData->m_CoinBase;
        for (u32 i = 0; i < unit->m_UnitData->m_CoinRolls; i++) {
            if (math::Randi(0, 99) < unit->m_UnitData->m_CoinRate) {
                coin++;
            }
        }
    } else {
        coin = 0;
    }
    as::Context::current()->done();
    return coin;
}

/**
 * Whether a unit can use an action command now: it is on the player's side, alive, able to act and not
 * guarding in a shell.
 */
static bool GetACPossibility(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool possible = false;
    if (unit != nullptr && unit->m_Belong == BTL_BELONG_PLAYER &&
        (unit->m_Kind != "UNITKIND_MARIO_KOURA") && unit->canAct() && unit->m_Hp >= 1 &&
        !(unit->m_Attribute & UNITATTR_KouraGuardEnable)) {
        possible = true;
    }
    as::Context::current()->done();
    return possible;
}

/** The width of a unit. */
static f32 GetWidth(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    f32 width = 0.0f;
    if (unit != nullptr) {
        width = unit->m_Width;
    }
    as::Context::current()->done();
    return width;
}

/** The height of a unit. */
static f32 GetHeight(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    f32 height = 0.0f;
    if (unit != nullptr) {
        height = unit->m_Height;
    }
    as::Context::current()->done();
    return height;
}

/** Sets the width of a unit. */
static void SetWidth(s32 id, f32 width) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Width = width;
    }
    as::Context::current()->done();
}

/** Sets the height of a unit. */
static void SetHeight(s32 id, f32 height) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Height = height;
    }
    as::Context::current()->done();
}

/** How many times its usual size a unit is, through status effects. */
static f32 GetStatusMg(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    f32 mg = 1.0f;
    if (unit != nullptr) {
        mg = unit->m_StatusMg;
    }
    as::Context::current()->done();
    return mg;
}

/** Sets where a unit's HP gauge is shown. A value of KEEP leaves that part as it is. */
static void SetHPGaugeOffset(s32 id, f32 x, f32 y) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_HPGaugeOffsetX = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_HPGaugeOffsetY = y;
        }
    }
    as::Context::current()->done();
}

/** Where a unit's HP gauge is shown. */
static void GetHPGaugeOffset(s32 id, f32& x, f32& y) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x = unit->m_HPGaugeOffsetX;
        y = unit->m_HPGaugeOffsetY;
    }
    as::Context::current()->done();
}

/** One of the numbers that a unit's scripts keep; 0 when it does not hold a whole number. */
static s32 GetUnitWorkInt(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    s32 value;
    if (unit != nullptr && unit->m_UnitWork[no].m_Type == UNITWORK_INT) {
        value = unit->m_UnitWork[no].m_Value.i;
    } else {
        value = 0;
    }
    as::Context::current()->done();
    return value;
}


/** Sets one of the numbers that a unit's scripts keep. */
static void SetUnitWork(s32 id, s32 no, s32 value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWork[no].m_Type = UNITWORK_INT;
        unit->m_UnitWork[no].m_Value.i = value;
    }
    as::Context::current()->done();
}


/** Adds to one of the numbers that a unit's scripts keep. */
static void AddUnitWork(s32 id, s32 no, s32 value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_UnitWork[no].m_Type == UNITWORK_INT) {
            unit->m_UnitWork[no].m_Value.i += value;
        } else if (unit->m_UnitWork[no].m_Type == UNITWORK_FLOAT) {
            unit->m_UnitWork[no].m_Value.f += value;
        }
    }
    as::Context::current()->done();
}


/** One of the numbers that a unit's scripts keep, with fractions. */
static f32 GetUnitWorkFloat(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    f32 value = 0.0f;
    if (unit != nullptr) {
        if (unit->m_UnitWork[no].m_Type == UNITWORK_FLOAT) {
            value = unit->m_UnitWork[no].m_Value.f;
        } else if (unit->m_UnitWork[no].m_Type == UNITWORK_INT) {
            value = unit->m_UnitWork[no].m_Value.i;
        }
    }
    as::Context::current()->done();
    return value;
}


/** Sets one of the numbers that a unit's scripts keep, with fractions. */
static void SetUnitWorkFloat(s32 id, s32 no, f32 value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWork[no].m_Type = UNITWORK_FLOAT;
        unit->m_UnitWork[no].m_Value.f = value;
    }
    as::Context::current()->done();
}


/**
 * Adds to one of the numbers that a unit's scripts keep. When it is a whole number, only the whole part is
 * added.
 */
static void AddUnitWorkFloat(s32 id, s32 no, f32 value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_UnitWork[no].m_Type == UNITWORK_INT) {
            unit->m_UnitWork[no].m_Value.i += static_cast<s32>(value);
        } else if (unit->m_UnitWork[no].m_Type == UNITWORK_FLOAT) {
            unit->m_UnitWork[no].m_Value.f += value;
        }
    }
    as::Context::current()->done();
}


/** One of the texts that a unit's scripts keep. */
static as::string GetUnitWorkString(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    as::string value;
    if (unit != nullptr) {
        UnitWork& work = unit->m_UnitWork[no];
        const char* str;
        if (work.m_Type == UNITWORK_STRING) {
            str = work.m_Value.str;
        } else if (work.m_Type == UNITWORK_POINTER) {
            str = static_cast<const char*>(work.m_Value.pointer);
        } else if (work.m_Type == UNITWORK_INT) {
            str = reinterpret_cast<const char*>(work.m_Value.i);
        } else {
            str = nullptr;
        }
        value = str;
    }
    as::Context::current()->done();
    return value;
}


/** Sets one of the texts that a unit's scripts keep. */
static void SetUnitWorkString(s32 id, s32 no, const as::string& value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        const char* str = value.c_str();
        unit->m_UnitWork[no].m_Type = UNITWORK_STRING;
        unit->m_UnitWork[no].m_Value.str = str;
    }
    as::Context::current()->done();
}


/** One of the positions that a unit's scripts keep. */
static math::Vec3 GetUnitWorkVec3(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    math::Vec3 value;
    if (unit != nullptr) {
        value = unit->m_UnitWorkVec3[no];
    }
    as::Context::current()->done();
    return value;
}


/** Sets one of the positions that a unit's scripts keep. */
static void SetUnitWorkVec3(s32 id, s32 no, const math::Vec3& value) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWorkVec3[no] = value;
    }
    as::Context::current()->done();
}

/** For how many turns a unit lies on its back. */
static s32 GetOverTurnCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 count;
    if (unit != nullptr) {
        count = unit->m_Status.m_OverTurnCount;
    } else {
        count = 0;
    }
    as::Context::current()->done();
    return count;
}

/** Sets for how many turns a unit lies on its back. */
static void SetOverTurnCount(s32 id, s32 turn) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Status.m_OverTurnCount = static_cast<s8>(turn);
    }
    as::Context::current()->done();
}

/** Adds to the turns for which a unit lies on its back. */
static void AddOverTurnCount(s32 id, s32 turn) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Status.m_OverTurnCount += static_cast<s8>(turn);
    }
    as::Context::current()->done();
}

/** Sets the script a unit runs when it is hit. */
static void SetEventDamage(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_DamageEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs while it waits. */
static void SetEventWait(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_WaitEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs when it comes onto the stage. */
static void SetEventEntry(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_EntryEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs at the change of a phase. */
static void SetEventPhase(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_PhaseEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs at the change of a phase together with the others. */
static void SetEventUnisonPhase(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnisonPhaseEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs to attack. */
static void SetEventAttack(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_AttackEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs when it is confused. */
static void SetEventConfusion(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_ConfusionEvent.set(func);
    }
    as::Context::current()->done();
}


/** Sets the script a unit runs when it falls from the ceiling. An empty name takes it away. */
static void SetEventCeilFall(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (func != "") {
            unit->m_CeilFallEvent.set(func);
        } else {
            unit->m_CeilFallEvent.m_Func.m_Type = UNITWORK_INT;
            unit->m_CeilFallEvent.m_Func.m_Value.i = 0;
        }
    }
    as::Context::current()->done();
}

/** Sets the script a unit runs after it has acted. */
static void SetEventActEnd(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_ActEndEvent.set(func);
    }
    as::Context::current()->done();
}

/** Starts the waiting script of a unit that is alive. */
static void StartWaitEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && unit->m_Hp >= 1 && !(unit->m_UnitFlags & UNITFLAG_Broken)) {
        unit->startWaitEvent();
    }
    as::Context::current()->done();
}

/** Stops the waiting script of a unit. */
static void StopWaitEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        as::Context* context = unit->m_WaitEventContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::ContextHandle handle(context);
            as::g_Manager->stopContext(handle, true);
            ClearHandle(unit->m_WaitEventContext);
        }
    }
    as::Context::current()->done();
}

/** Whether the waiting script of a unit is running. */
static bool CheckWaitEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool running = unit != nullptr && IsEventRunning(unit->m_WaitEventContext);
    as::Context::current()->done();
    return running;
}


/** Starts a second script beside the waiting script of a unit. */
static void StartWaitSubEvent(s32 id, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->startWaitSubEvent(func.c_str());
    }
    as::Context::current()->done();
}

/**
 * Stops the second script beside the waiting script of a unit. It only does so while the waiting script
 * itself is running.
 */
static void StopWaitSubEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        as::Context* context = unit->m_WaitEventContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::ContextHandle handle(unit->m_WaitSubEventContext.get());
            as::g_Manager->stopContext(handle, true);
            ClearHandle(unit->m_WaitSubEventContext);
        }
    }
    as::Context::current()->done();
}

/** Whether the second script beside the waiting script of a unit is running. */
static bool CheckWaitSubEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool running = unit != nullptr && IsEventRunning(unit->m_WaitSubEventContext);
    as::Context::current()->done();
    return running;
}


/** Waits until the second script beside the waiting script of a unit has ended. */
static void WaitWaitSubEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && IsEventRunning(unit->m_WaitSubEventContext)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Waits until a unit has come onto the stage. */
static void WaitEntryEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && IsEventRunning(unit->m_EntryEventContext)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}


/** Whether a unit is still coming onto the stage. */
static bool CheckEntryEvent(s32 id) {
    // The index is not translated (BTLID_* values give no unit).
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    bool running = unit != nullptr && IsEventRunning(unit->m_EntryEventContext);
    as::Context::current()->done();
    return running;
}

/** Waits until a unit's attack script has ended. */
static void WaitAttackEnd(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && IsEventRunning(unit->m_AttackEventContext)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Whether a unit is still reacting to a hit. */
static bool CheckDamageEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool running = unit != nullptr && IsEventRunning(unit->m_DamageEventContext);
    as::Context::current()->done();
    return running;
}


/** Waits until a unit has reacted to a hit. */
static void WaitDamageEnd(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && IsEventRunning(unit->m_DamageEventContext)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}


/** Waits until a unit has neither an attack nor a reaction to a hit running. */
static void WaitAttackDamageEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (IsEventRunning(unit->m_AttackEventContext)) {
            as::Context::running()->wait();
            return;
        }
        if (IsEventRunning(unit->m_DamageEventContext)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Whether a unit's attack script is running. */
static bool CheckAttackEvent(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool running = unit != nullptr && IsEventRunning(unit->m_AttackEventContext);
    as::Context::current()->done();
    return running;
}

/** Sets flags of a unit's HP gauge. */
static void HpGaugeFlagOn(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_HpGaugeFlags |= flag;
    }
    as::Context::current()->done();
}

/** Clears flags of a unit's HP gauge. */
static void HpGaugeFlagOff(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_HpGaugeFlags &= ~flag;
    }
    as::Context::current()->done();
}

/** Sets the position of a unit. A value of KEEP leaves that part as it is. */
static void SetWorldPosition(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 px = unit->m_Position.get_x();
        f32 py = unit->m_Position.get_y();
        f32 pz = unit->m_Position.get_z();
        if (static_cast<s32>(x) != KEEP) {
            px = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            py = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            pz = z;
        }
        unit->m_Position = math::Vec3(px, py, pz);
    }
    as::Context::current()->done();
}

/** The position of a unit, or zero. */
static void GetWorldPosition(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    if (unit != nullptr) {
        x = unit->m_Position.get_x();
        y = unit->m_Position.get_y();
        z = unit->m_Position.get_z();
    }
    as::Context::current()->done();
}

/** The position of a unit, or zero. */
static void GetPosition(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 px = 0.0f;
    f32 py = 0.0f;
    f32 pz = 0.0f;
    if (unit != nullptr) {
        px = unit->m_Position.get_x();
        py = unit->m_Position.get_y();
        pz = unit->m_Position.get_z();
    }
    x = px;
    y = py;
    z = pz;
    as::Context::current()->done();
}

/** The position of a unit, or zero; the same as GetPosition. */
static void GetPositionFloat(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 px = 0.0f;
    f32 py = 0.0f;
    f32 pz = 0.0f;
    if (unit != nullptr) {
        px = unit->m_Position.get_x();
        py = unit->m_Position.get_y();
        pz = unit->m_Position.get_z();
    }
    x = px;
    y = py;
    z = pz;
    as::Context::current()->done();
}

/** Sets the position of a unit. A value of KEEP leaves that part as it is. */
static void SetPosition(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 px = unit->m_Position.get_x();
        f32 py = unit->m_Position.get_y();
        f32 pz = unit->m_Position.get_z();
        if (static_cast<s32>(x) != KEEP) {
            px = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            py = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            pz = z;
        }
        unit->m_Position = math::Vec3(px, py, pz);
    }
    as::Context::current()->done();
}

/** Moves a unit by the given amount. */
static void AddPosition(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3& pos = unit->m_Position;
        pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
    }
    as::Context::current()->done();
}

/** The position a unit goes back to after its turn, or zero. */
static void GetHomePosition(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 px, py, pz;
    if (unit != nullptr) {
        px = unit->m_HomePosition.get_x();
        py = unit->m_HomePosition.get_y();
        pz = unit->m_HomePosition.get_z();
    } else {
        px = 0.0f;
        py = 0.0f;
        pz = 0.0f;
    }
    x = px;
    y = py;
    z = pz;
    as::Context::current()->done();
}

/** Sets the position a unit goes back to after its turn. */
static void SetHomePosition(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_HomePosition = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Moves the position a unit goes back to after its turn. */
static void AddHomePosition(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3& pos = unit->m_HomePosition;
        pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
    }
    as::Context::current()->done();
}

/** Sets the point of a unit's part that attacks aim at, as an offset. */
static void SetHitOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            p->m_HitOffset = math::Vec3(x, y, z);
        }
    }
    as::Context::current()->done();
}

/** Sets where the target cursor points at a unit's part, as an offset. */
static void SetHitCursorOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            p->m_HitCursorOffset = math::Vec3(x, y, z);
        }
    }
    as::Context::current()->done();
}

/** Shifts the place of a unit's part in the order in which targets are chosen. */
static void SetHitSortOffset(s32 id, s32 parts, s32 x) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            p->m_HitSortOffset = x;
        }
    }
    as::Context::current()->done();
}

/** Sets where the effects of status changes appear on a unit, as an offset. */
static void SetStatusEffectOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StatusEffectOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets where the effect of sleep appears on a unit, as an offset. */
static void SetSleepEffectOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_SleepEffectOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets where the ice of a frozen unit appears, as an offset. */
static void SetFreezeEffectOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_FreezeEffectOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets the size of the ice of a frozen unit. */
static void SetFreezeEffectScale(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_FreezeEffectScale = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets where the sparks of an electrified unit appear, as an offset. */
static void SetBiribiriEffectOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_BiribiriEffectOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets where the mark over a confused unit appears, as an offset. */
static void SetConfuseBikkuriOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_ConfuseBikkuriOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Where the mark over a confused unit appears, as an offset. */
static void GetConfuseBikkuriOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x = unit->m_ConfuseBikkuriOffset.get_x();
        y = unit->m_ConfuseBikkuriOffset.get_y();
        z = unit->m_ConfuseBikkuriOffset.get_z();
    }
    as::Context::current()->done();
}

/** How far from a unit's part a jump attack starts. */
static f32 GetJumpOffset(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    f32 offset = 0.0f;
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            offset = p->m_Data->m_JumpOffset;
        }
    }
    as::Context::current()->done();
    return offset;
}

/** How far from a unit's part a hammer attack stands. */
static f32 GetHammerOffset(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    f32 offset = 0.0f;
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            offset = p->m_Data->m_HammerOffset;
        }
    }
    as::Context::current()->done();
    return offset;
}

/** The base rotation of a unit, or zero. */
static void GetBaseRotate(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 rx = 0.0f;
    f32 ry = 0.0f;
    f32 rz = 0.0f;
    if (unit != nullptr) {
        rx = unit->m_BaseRotate.get_x();
        ry = unit->m_BaseRotate.get_y();
        rz = unit->m_BaseRotate.get_z();
    }
    x = rx;
    y = ry;
    z = rz;
    as::Context::current()->done();
}

/** Sets the base rotation of a unit. A value of KEEP leaves that part as it is. */
static void SetBaseRotate(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 rx = unit->m_BaseRotate.get_x();
        f32 ry = unit->m_BaseRotate.get_y();
        f32 rz = unit->m_BaseRotate.get_z();
        if (static_cast<s32>(x) != KEEP) {
            rx = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            ry = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            rz = z;
        }
        unit->m_BaseRotate.set_x(ReviseAngle(rx));
        unit->m_BaseRotate.set_y(ReviseAngle(ry));
        unit->m_BaseRotate.set_z(ReviseAngle(rz));
    }
    as::Context::current()->done();
}

/** The rotation of a unit, or zero. */
static void GetRotate(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 rx = 0.0f;
    f32 ry = 0.0f;
    f32 rz = 0.0f;
    if (unit != nullptr) {
        rx = unit->m_Rotate.get_x();
        ry = unit->m_Rotate.get_y();
        rz = unit->m_Rotate.get_z();
    }
    x = rx;
    y = ry;
    z = rz;
    as::Context::current()->done();
}

/** Sets the rotation of a unit. A value of KEEP leaves that part as it is. */
static void SetRotate(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 rx = unit->m_Rotate.get_x();
        f32 ry = unit->m_Rotate.get_y();
        f32 rz = unit->m_Rotate.get_z();
        if (static_cast<s32>(x) != KEEP) {
            rx = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            ry = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            rz = z;
        }
        unit->setRotate(rx, ry, rz);
    }
    as::Context::current()->done();
}


/** Sets the rotation of a unit about the x axis. */
static void SetRotX(s32 id, f32 x) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setRotate(x, unit->m_Rotate.get_y(), unit->m_Rotate.get_z());
    }
    as::Context::current()->done();
}


/** Sets the rotation of a unit about the y axis. */
static void SetRotY(s32 id, f32 y) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setRotate(unit->m_Rotate.get_x(), y, unit->m_Rotate.get_z());
    }
    as::Context::current()->done();
}


/** Sets the rotation of a unit about the z axis. */
static void SetRotZ(s32 id, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setRotate(unit->m_Rotate.get_x(), unit->m_Rotate.get_y(), z);
    }
    as::Context::current()->done();
}


/** Turns a unit further by the given angles. */
static void AddRotate(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3& rot = unit->m_Rotate;
        {
            f32 revised = ReviseAngle(rot.get_x() + x);
            math::Vec3 turned = rot;
            turned.set_x(revised);
            bool keep = !(revised >= 360.0f);
            math::Vec3 zeroed = turned;
            zeroed.set_x(0.0f);
            rot._v = keep ? turned._v : zeroed._v;
        }
        {
            f32 revised = ReviseAngle(rot.get_y() + y);
            math::Vec3 turned = rot;
            turned.set_y(revised);
            bool keep = !(revised >= 360.0f);
            math::Vec3 zeroed = turned;
            zeroed.set_y(0.0f);
            rot._v = keep ? turned._v : zeroed._v;
        }
        {
            f32 revised = ReviseAngle(rot.get_z() + z);
            math::Vec3 turned = rot;
            turned.set_z(revised);
            bool keep = !(revised >= 360.0f);
            math::Vec3 zeroed = turned;
            zeroed.set_z(0.0f);
            rot._v = keep ? turned._v : zeroed._v;
        }
    }
    as::Context::current()->done();
}

/** The point a unit turns about, as an offset. */
static void GetRotateOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 rx = 0.0f;
    f32 ry = 0.0f;
    f32 rz = 0.0f;
    if (unit != nullptr) {
        rx = unit->m_RotateOffset.get_x();
        ry = unit->m_RotateOffset.get_y();
        rz = unit->m_RotateOffset.get_z();
    }
    x = rx;
    y = ry;
    z = rz;
    as::Context::current()->done();
}

/**
 * Sets the point a unit turns about, as an offset. A value of KEEP takes the unit's present rotation angle
 * instead of the old offset.
 */
static void SetRotateOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        // The kept components come from the rotation, not the offset.
        f32 ox = unit->m_Rotate.get_x();
        f32 oy = unit->m_Rotate.get_y();
        f32 oz = unit->m_Rotate.get_z();
        if (static_cast<s32>(x) != KEEP) {
            ox = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            oy = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            oz = z;
        }
        SetKeep(unit->m_RotateOffset, ox, oy, oz);
    }
    as::Context::current()->done();
}

/** Moves the point a unit turns about. */
static void AddRotateOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3& offset = unit->m_RotateOffset;
        offset = math::Vec3(offset.get_x() + x, offset.get_y() + y, offset.get_z() + z);
    }
    as::Context::current()->done();
}

/** Makes a unit turn about its middle. */
static void SetRotateOffsetFromCenterOffset(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3 center = unit->m_RotateOffsetCenter;
        f32 x = center.get_x();
        f32 y = center.get_y();
        f32 z = center.get_z();
        if (x != KEEP_F) {
            unit->m_RotateOffset.set_x(x);
        }
        if (y != KEEP_F) {
            unit->m_RotateOffset.set_y(y);
        }
        if (z != KEEP_F) {
            unit->m_RotateOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Sets the middle of a unit, which it can turn about. */
static void SetRotateOffsetCenter(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_RotateOffsetCenter = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets the base size of a unit. A value of KEEP leaves that part as it is. */
static void SetBaseScale(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (x != KEEP_F) {
            unit->m_BaseScale.set_x(x);
        }
        if (y != KEEP_F) {
            unit->m_BaseScale.set_y(y);
        }
        if (z != KEEP_F) {
            unit->m_BaseScale.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** The size of a unit, or zero. */
static void GetScale(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    f32 sx = 0.0f;
    f32 sy = 0.0f;
    f32 sz = 0.0f;
    if (unit != nullptr) {
        sx = unit->m_Scale.get_x();
        sy = unit->m_Scale.get_y();
        sz = unit->m_Scale.get_z();
    }
    x = sx;
    y = sy;
    z = sz;
    as::Context::current()->done();
}


/** Sets the size of a unit. A value of KEEP leaves that part as it is. */
static void SetScale(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 sx = unit->m_Scale.get_x();
        f32 sy = unit->m_Scale.get_y();
        f32 sz = unit->m_Scale.get_z();
        if (static_cast<s32>(x) != KEEP) {
            sx = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            sy = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            sz = z;
        }
        SetKeep(unit->m_Scale, sx, sy, sz);
    }
    as::Context::current()->done();
}

/** Adds to the size of a unit. A value of KEEP leaves that part as it is. */
static void AddScale(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (x != KEEP_F) {
            unit->m_Scale.set_x(unit->m_Scale.get_x() + x);
        }
        if (y != KEEP_F) {
            unit->m_Scale.set_y(unit->m_Scale.get_y() + y);
        }
        if (z != KEEP_F) {
            unit->m_Scale.set_z(unit->m_Scale.get_z() + z);
        }
    }
    as::Context::current()->done();
}

/** Turns the paper of a unit's body further by `rot` degrees. */
static void RotDir(s32 id, f32 rot) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && unit->getBodyParts()->m_Model.get() != nullptr) {
        unit->m_RotDir = math::CorrectDeg(unit->m_RotDir + rot);
    }
    as::Context::current()->done();
}


/** Sets how far the paper of a unit's body is turned, in degrees. */
static void SetRotDir(s32 id, f32 rot) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && unit->getBodyParts()->m_Model.get() != nullptr) {
        unit->m_RotDir = math::CorrectDeg(rot);
    }
    as::Context::current()->done();
}


/** How far the paper of a unit's body is turned, in degrees. */
static f32 GetRotDir(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    f32 rot = 0.0f;
    if (unit != nullptr && unit->getBodyParts()->m_Model.get() != nullptr) {
        rot = unit->m_RotDir;
    }
    as::Context::current()->done();
    return rot;
}


/** Turns the paper of a unit's body back to the front. */
static void ResetRotDir(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && unit->getBodyParts()->m_Model.get() != nullptr) {
        unit->m_RotDir = 0.0f;
    }
    as::Context::current()->done();
}

/** Sets how far a unit is shown from its position. A value of KEEP leaves that part as it is. */
static void SetDispOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (x != KEEP_F) {
            unit->m_DispOffset.set_x(x);
        }
        if (y != KEEP_F) {
            unit->m_DispOffset.set_y(y);
        }
        if (z != KEEP_F) {
            unit->m_DispOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Where a unit holds an item, as an offset. */
static void GetPositionItemOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x = unit->m_PositionItemOffset.get_x();
        y = unit->m_PositionItemOffset.get_y();
        z = unit->m_PositionItemOffset.get_z();
    }
    as::Context::current()->done();
}

/** Sets where a unit holds an item, as an offset. A value of KEEP leaves that part as it is. */
static void SetPositionItemOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_PositionItemOffset.set_x(x);
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_PositionItemOffset.set_y(y);
        }
        if (static_cast<s32>(z) != KEEP) {
            unit->m_PositionItemOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** The base of the point where a unit holds an item. */
static void GetPositionItemBaseOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x = unit->m_PositionItemBaseOffset.get_x();
        y = unit->m_PositionItemBaseOffset.get_y();
        z = unit->m_PositionItemBaseOffset.get_z();
    }
    as::Context::current()->done();
}

/** Sets the base of the point where a unit holds an item. A value of KEEP leaves that part as it is. */
static void SetPositionItemBaseOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_PositionItemBaseOffset.set_x(x);
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_PositionItemBaseOffset.set_y(y);
        }
        if (static_cast<s32>(z) != KEEP) {
            unit->m_PositionItemBaseOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Sets where Flurrie's kiss hits a unit, as an offset. A value of KEEP leaves that part as it is. */
static void SetKissHitOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_KissHitOffset.set_x(x);
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_KissHitOffset.set_y(y);
        }
        if (static_cast<s32>(z) != KEEP) {
            unit->m_KissHitOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Where Flurrie's kiss hits a unit, as an offset. */
static void GetKissHitOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    if (unit != nullptr) {
        x = unit->m_KissHitOffset.get_x();
        y = unit->m_KissHitOffset.get_y();
        z = unit->m_KissHitOffset.get_z();
    }
    as::Context::current()->done();
}

/** Sets where the area begins in which Art Attack can cut a unit, as an offset. */
static void SetCutBaseOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_CutBaseOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Sets the width of the area in which Art Attack can cut a unit. */
static void SetCutWidth(s32 id, f32 width) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_CutWidth = width;
    }
    as::Context::current()->done();
}

/** Sets the height of the area in which Art Attack can cut a unit. */
static void SetCutHeight(s32 id, f32 height) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_CutHeight = height;
    }
    as::Context::current()->done();
}

/** Sets where a slap hits a unit, as an offset. */
static void SetBintaHitOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_BintaHitOffset = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Where a slap hits a unit, as an offset. */
static void GetBintaHitOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x = unit->m_BintaHitOffset.get_x();
        y = unit->m_BintaHitOffset.get_y();
        z = unit->m_BintaHitOffset.get_z();
    }
    as::Context::current()->done();
}

/** Sets where a unit's status icons are shown. A value of KEEP leaves that part as it is. */
static void SetStatusIconOffset(s32 id, f32 x, f32 y) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_StatusIconOffsetX = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_StatusIconOffsetY = y;
        }
    }
    as::Context::current()->done();
}

/** How far a unit is shown from its position. */
static void GetDispOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        f32 dx = unit->m_DispOffset.get_x();
        f32 dy = unit->m_DispOffset.get_y();
        f32 dz = unit->m_DispOffset.get_z();
        x = dx;
        y = dy;
        z = dz;
    }
    as::Context::current()->done();
}

/** Sets where a unit's speech bubble points, as an offset. A value of KEEP leaves that part as it is. */
static void SetMsgOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_MsgOffset.set_x(x);
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_MsgOffset.set_y(y);
        }
        if (static_cast<s32>(z) != KEEP) {
            unit->m_MsgOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Sets over how many frames a unit's animations blend into each other. */
static void SetAnimeAutoBlendFrame(s32 id, f32 frame) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_AnimeAutoBlendFrame = frame;
    }
    as::Context::current()->done();
}

/** Sets where a unit's spike is, as an offset. A value of KEEP leaves that part as it is. */
static void SetTogeOffset(s32 id, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (static_cast<s32>(x) != KEEP) {
            unit->m_TogeOffset.set_x(x);
        }
        if (static_cast<s32>(y) != KEEP) {
            unit->m_TogeOffset.set_y(y);
        }
        if (static_cast<s32>(z) != KEEP) {
            unit->m_TogeOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Hurts a part of a unit by `damage` HP, whatever its defence. */
static void DamageDirect(s32 id, s32 parts, s32 damage, s32 code, s32 pattern, bool wakeup) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            unit->m_PrevStatus = unit->m_Status;
            BattleDamageDirect(BTLID_SYSTEM, unit, p, damage, 0, 0, code, pattern, 0, 0, wakeup, BTLID_SYSTEM, 0);
        }
    }
    as::Context::current()->done();
}

/** Plays the damage motion of a part: a damage of nothing with the motion pattern. */
static void DamageMotion(s32 id, s32 parts) {
    DamageDirect(id, parts, 0, 0, wld::btl::weapon::ATTACKPATTERN_DAMAGE_MOTION, false);
    as::Context::current()->done();
}

/** The HP a unit lost in the last hit; the same as GetHpDamage. */
static s32 GetDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_HpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** The HP a unit lost in all hits of the attack together; the same as GetTotalHpDamage. */
static s32 GetTotalDamage(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_TotalHpDamage;
    } else {
        damage = 0;
    }
    as::Context::current()->done();
    return damage;
}

/** How many times a unit was hit. */
static s32 GetHpDamageCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 count;
    if (unit != nullptr) {
        count = unit->m_HpDamageCount;
    } else {
        count = 0;
    }
    as::Context::current()->done();
    return count;
}

/** What happened to a unit in the last hit (DAMAGE_CODE_*). */
static s32 GetDamageCode(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 code;
    if (unit != nullptr) {
        code = static_cast<u8>(unit->m_DamageCode);
    } else {
        code = 0;
    }
    as::Context::current()->done();
    return code;
}

/** Whether the result of the last hit on a unit has any of the bits `code`. */
static bool CheckDamageCode(s32 id, u32 code) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_DamageCode & code) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Whether the last hit on a unit was of the pattern `pattern`. */
static bool CheckDamagePattern(s32 id, s32 pattern) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = unit->m_DamagePattern == pattern;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** The unit that hit this one last, or BTLID_INVALID. */
static s32 GetDamageUnitId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 damage;
    if (unit != nullptr) {
        damage = unit->m_DamageUnitId;
    } else {
        damage = BTLID_INVALID;
    }
    as::Context::current()->done();
    return damage;
}

/** The weapon that hit a unit last. */
static as::string GetDamageWeaponId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string weapon("");
    if (unit != nullptr) {
        weapon = unit->m_DamageWeaponId.c_str();
    }
    as::Context::current()->done();
    return weapon;
}

/** The weapon a unit attacks with. */
static as::string GetAttackWeaponId(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string weapon("");
    if (unit != nullptr) {
        weapon = unit->m_AttackWeaponId.c_str();
    }
    as::Context::current()->done();
    return weapon;
}

/** How often a unit has attacked. */
static s32 GetAttackCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 count;
    if (unit != nullptr) {
        count = unit->m_AttackCount;
    } else {
        count = 0;
    }
    as::Context::current()->done();
    return count;
}

/** Sets a unit's count of attacks to 0. */
static void ResetAttackCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_AttackCount = 0;
    }
    as::Context::current()->done();
}

/** Takes one off a unit's count of attacks, down to 0. */
static void RestoreAttackCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_AttackCount = unit->m_AttackCount > 0 ? unit->m_AttackCount - 1 : 0;
    }
    as::Context::current()->done();
}

/** How a unit takes being swallowed by Yoshi's Gulp. */
static s32 GetSwallowParam(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 param;
    if (unit != nullptr) {
        param = unit->m_SwallowParam;
    } else {
        param = 0;
    }
    as::Context::current()->done();
    return param;
}

/** Sets how a unit takes being swallowed by Yoshi's Gulp. */
static void SetSwallowParam(s32 id, s32 param) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_SwallowParam = static_cast<s8>(param);
    }
    as::Context::current()->done();
}

/** A unit's properties for being swallowed (SWALLOWATTR_*). */
static s32 GetSwallowAttribute(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 attr;
    if (unit != nullptr) {
        attr = unit->m_SwallowAttribute;
    } else {
        attr = 0;
    }
    as::Context::current()->done();
    return attr;
}

/** Sets a unit's properties for being swallowed (SWALLOWATTR_*). */
static void SetSwallowAttribute(s32 id, s32 attr) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_SwallowAttribute = static_cast<u8>(attr);
    }
    as::Context::current()->done();
}

/** Whether a unit has any of the properties `attr` for being swallowed (SWALLOWATTR_*). */
static bool CheckSwallowAttribute(s32 id, s32 attr) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_SwallowAttribute & attr) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Sets how many moves a unit can have in a turn, and lowers those it has left to that number. */
static void SetMaxMoveCount(s32 id, s32 count) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MaxMoveCount = count;
        if (unit->m_MoveCount > count) {
            unit->m_MoveCount = count;
        }
    }
    as::Context::current()->done();
}

/** How many moves a unit has left in this turn. */
static s32 GetMoveCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 count;
    if (unit != nullptr) {
        count = unit->m_MoveCount;
    } else {
        count = 0;
    }
    as::Context::current()->done();
    return count;
}

/** Sets how many moves a unit has left in this turn. Without any the unit is shown dimmed. */
static void SetMoveCount(s32 id, s32 count) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MoveCount = count;
        if (count > 0) {
            unit->m_MultiItemState = 0;
            unit->m_MoveColorLvTarget = 255.0f;
        } else {
            unit->m_MultiItemState = 11;
            unit->m_MoveColorLvTarget = 96.0f;
        }
    }
    as::Context::current()->done();
}

/** How many items a unit may still use one after the other in this move (Double Dip and Triple Dip). */
static s32 GetMultiItemCount(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 count = 0;
    if (unit != nullptr) {
        switch (unit->m_MultiItemState) {
        case 6:
            count = 3;
            break;
        case 7:
            count = 2;
            break;
        case 8:
            count = 1;
            break;
        case 9:
            count = 2;
            break;
        case 10:
            count = 1;
            break;
        }
    }
    as::Context::current()->done();
    return count;
}

/** Sets how many moves a unit has in the present turn. */
static void SetThisTurnMaxMoveCount(s32 id, s32 count) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_ThisTurnMaxMoveCount = count;
    }
    as::Context::current()->done();
}

/** Whether any of a unit's status flags `flag` (STATUSFLAG_*) is set. */
static bool CheckStatusFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = (unit->m_StatusFlags & flag) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Sets status flags of a unit (STATUSFLAG_*). */
static void OnStatusFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StatusFlags |= flag;
    }
    as::Context::current()->done();
}

/** Clears status flags of a unit (STATUSFLAG_*). */
static void OffStatusFlag(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StatusFlags &= ~flag;
    }
    as::Context::current()->done();
}

/** Which way a unit looks: 1 or -1 along the stage. */
static f32 GetFaceDirection(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    f32 dir = 0.0f;
    if (unit != nullptr) {
        dir = unit->m_FaceDirection;
    }
    as::Context::current()->done();
    return dir;
}

/** Sets which way a unit looks: 1 or -1 along the stage. */
static void ChangeFaceDirection(s32 id, f32 dir) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_FaceDirection = dir;
    }
    as::Context::current()->done();
}

/** Makes a unit look the way its side does. */
static void ResetFaceDirection(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_FaceDirection = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    }
    as::Context::current()->done();
}

/** Moves `val` forwards by `param`, in the direction the unit looks. */
static void FaceDirectionAdd(s32 id, f32& val, f32 param) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        val += unit->m_FaceDirection * param;
    }
    as::Context::current()->done();
}

/** Moves `val` backwards by `param`, against the direction the unit looks. */
static void FaceDirectionSub(s32 id, f32& val, f32 param) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        val -= unit->m_FaceDirection * param;
    }
    as::Context::current()->done();
}


/** Moves `val` forwards by `param`, in the direction the unit moves, or looks when it stands. */
static void MoveDirectionAdd(s32 id, f32& val, f32 param) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_MoveDirection != 0) {
            param = unit->m_MoveDirection * param;
        } else {
            param = unit->m_FaceDirection * param;
        }
    }
    val += param;
    as::Context::current()->done();
}


/** Moves `val` backwards by `param`, against the direction the unit moves, or looks when it stands. */
static void MoveDirectionSub(s32 id, f32& val, f32 param) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (unit->m_MoveDirection != 0) {
            param = unit->m_MoveDirection * param;
        } else {
            param = unit->m_FaceDirection * param;
        }
    }
    val -= param;
    as::Context::current()->done();
}

/** Sets how fast a unit moves along the ground. */
static void SetMoveSpeed(s32 id, f32 speed) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MoveSpeed = speed;
    }
    as::Context::current()->done();
}

/** Sets the upward speed of a unit. */
static void SetJumpSpeed(s32 id, f32 speed) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_JumpSpeed = speed;
    }
    as::Context::current()->done();
}

/** Sets how fast a unit speeds up while falling. */
static void SetFallAccel(s32 id, f32 accel) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_FallAccel = accel;
    }
    as::Context::current()->done();
}

/** The side a unit fights on (BTL_BELONG_*). */
static s32 GetBelong(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 belong;
    if (unit != nullptr) {
        belong = unit->m_Belong;
    } else {
        belong = 0;
    }
    as::Context::current()->done();
    return belong;
}

/** The side that is a unit's enemy (BTL_BELONG_*). */
static s32 GetEnemyBelong(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    // No unit counts as a monster's.
    s32 belong = unit != nullptr ? unit->m_Belong : BTL_BELONG_MONSTER;
    switch (belong) {
    case BTL_BELONG_PLAYER:
        belong = BTL_BELONG_MONSTER;
        break;
    case BTL_BELONG_MONSTER:
        belong = BTL_BELONG_PLAYER;
        break;
    }
    as::Context::current()->done();
    return belong;
}

/** The side that is a unit's friend: its own. */
static s32 GetFriendBelong(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 belong;
    if (unit != nullptr) {
        belong = unit->m_Belong;
    } else {
        belong = 0;
    }
    as::Context::current()->done();
    return belong;
}

/** Moves a point by the offset at which a unit's Star Points come out. */
static void AddStarPointDispOffset(s32 id, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        x += unit->m_UnitData->m_StarPointDispOffset.get_x();
        y += unit->m_UnitData->m_StarPointDispOffset.get_y();
        z += unit->m_UnitData->m_StarPointDispOffset.get_z();
    }
    as::Context::current()->done();
}

/** The width of the zone that counts as a hit on the gauge for stealing an item from a unit. */
static s32 GetItemStealSuccessGaugeWidth(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 width;
    if (unit != nullptr) {
        width = unit->m_UnitData->m_ItemStealSuccessGaugeWidth;
    } else {
        width = 0;
    }
    as::Context::current()->done();
    return width;
}

/** Whether a unit has a list of items it may hold. */
static bool HasItemList(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool has;
    if (unit != nullptr) {
        has = unit->m_ItemList != nullptr;
    } else {
        has = false;
    }
    as::Context::current()->done();
    return has;
}

/** The item a unit holds, or ITEM_NULL. */
static as::string GetPossessionItem(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string item("ITEM_NULL");
    if (unit != nullptr) {
        item = unit->m_PossessionItem.c_str();
    }
    as::Context::current()->done();
    return item;
}

/** Sets the item a unit holds. */
static void SetPossessionItem(s32 id, const as::string& item) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_PossessionItem = item.c_str();
    }
    as::Context::current()->done();
}

/** The item a unit has stolen, or ITEM_NULL. */
static as::string GetStolenItem(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string item("ITEM_NULL");
    if (unit != nullptr) {
        item = unit->m_StolenItem.c_str();
    }
    as::Context::current()->done();
    return item;
}

/** Sets the item a unit has stolen. */
static void SetStolenItem(s32 id, const as::string& item) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StolenItem = item.c_str();
    }
    as::Context::current()->done();
}

/** Sets how many coins a unit has stolen. */
static void SetStolenCoin(s32 id, s32 coin) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StolenCoin = coin;
    }
    as::Context::current()->done();
}

/** How many coins a unit has stolen. */
static s32 GetStolenCoin(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 coin;
    if (unit != nullptr) {
        coin = unit->m_StolenCoin;
    } else {
        coin = 0;
    }
    as::Context::current()->done();
    return coin;
}

/** The place of a unit in its enemy group, or -1. */
static s32 GetPartyNumber(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 number;
    if (unit != nullptr) {
        number = unit->m_PartyNumber;
    } else {
        number = -1;
    }
    as::Context::current()->done();
    return number;
}

/** How likely a unit is to be blown away. */
static s32 GetRegistBlow(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 blow;
    if (unit != nullptr) {
        blow = unit->m_Regist->m_Blow;
    } else {
        blow = 0;
    }
    as::Context::current()->done();
    return blow;
}

/** The brightness a unit is changing to. */
static s32 GetMoveColorLvTarget(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 lv;
    if (unit != nullptr) {
        lv = unit->m_MoveColorLvTarget;
    } else {
        lv = 0;
    }
    as::Context::current()->done();
    return lv;
}

/** Sets the brightness a unit changes to. */
static void SetMoveColorLvTarget(s32 id, s32 lv) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MoveColorLvTarget = lv;
    }
    as::Context::current()->done();
}

/** How far a unit is moved when it comes out of the shadows, sideways and up. Guess: from the names. */
static void GetKageNukeOffset(s32 id, f32& x, f32& y) {
    BTLUNIT* unit = GetUnit(id);
    x = 0.0f;
    y = 0.0f;
    if (unit != nullptr) {
        x = unit->m_UnitData->m_KageNukeOffsetX;
        y = unit->m_UnitData->m_KageNukeOffsetY;
    }
    as::Context::current()->done();
}

/** Whether a unit wears the badge All or Nothing. */
static bool CheckBadgeIchikaBachika(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool on;
    if (unit != nullptr) {
        on = unit->m_BadgeIchikaBachika != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Does nothing in this version. */
static void SetRunSound(s32 id, const as::string& se1, const as::string& se2, s32 a, s32 b, s32 c) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetWalkSound(s32 id, const as::string& se1, const as::string& se2, s32 a, s32 b, s32 c) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetDiveSound(s32 id, const as::string& se1, const as::string& se2, s32 a, s32 b, s32 c) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetJumpSound(s32 id, const as::string& se1, const as::string& se2) {
    as::Context::current()->done();
}

/** Sets the sound of a unit's jump. An empty name takes it away. */
static void SetJumpSound(s32 id, const as::string& se) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        const char* name = se.c_str();
        if (name != nullptr && name[0] != '\0') {
            unit->m_JumpSound = strcpy(unit->m_JumpSoundName, name);
        } else {
            unit->m_JumpSoundName[0] = '\0';
            unit->m_JumpSound = nullptr;
        }
    }
    as::Context::current()->done();
}


/** Sets the sound of a unit's landing. An empty name takes it away. */
static void SetLandSound(s32 id, const as::string& se) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        const char* name = se.c_str();
        if (name != nullptr && name[0] != '\0') {
            unit->m_LandSound = strcpy(unit->m_LandSoundName, name);
        } else {
            unit->m_LandSoundName[0] = '\0';
            unit->m_LandSound = nullptr;
        }
    }
    as::Context::current()->done();
}


/** The sound of a unit's landing. */
static as::string GetLandSound(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string se("");
    if (unit != nullptr) {
        se = unit->getLandSound();
    }
    as::Context::current()->done();
    return se;
}


/** The sound of a unit's defeat. */
static as::string GetDeadSound(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string se("");
    if (unit != nullptr) {
        se = unit->getDeadSound();
    }
    as::Context::current()->done();
    return se;
}

/** Does nothing in this version. */
static void SetMoveSoundCurrentData(s32 id, const as::string& se1, const as::string& se2, s32 a, s32 b, s32 c,
                                    s32 d, s32 e) {
    as::Context::current()->done();
}


/** Sets the sound of a unit's voice. An empty name takes it away. */
static void SetTalkSound(s32 id, const as::string& se) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        const char* name = se.c_str();
        if (name != nullptr && name[0] != '\0') {
            strcpy(unit->m_TalkSound, name);
        } else {
            unit->m_TalkSound[0] = '\0';
        }
    }
    as::Context::current()->done();
}


/** The sound of a unit's voice. */
static as::string GetTalkSound(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string se("");
    if (unit != nullptr) {
        se = unit->getTalkSound();
    }
    as::Context::current()->done();
    return se;
}

/**
 * Moves a unit to a point in a straight line and waits until it is there. `count` is the time in frames;
 * with 0 it follows from the unit's moving speed.
 */
static void MovePosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count, s32 se_mode, s32 se_type) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    if (unit == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        unit->m_MoveFrame = count;
        unit->m_MoveMode = MOVEMODE_MOVE;
        math::Vec3 pos = unit->m_Position;
        SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
        SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        unit->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        unit->m_MoveDistance = distance;
        if (dx > 0.0f) {
            unit->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            unit->m_MoveDirection = -1;
        }
        if (unit->m_MoveFrame == 0.0f) {
            f32 speed = unit->m_MoveSpeed;
            s32 frames = static_cast<s32>(distance / speed);
            f32 frame = frames == 0 ? 1.0f : static_cast<f32>(frames);
            unit->m_MoveFrame = frame;
            unit->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        } else {
            unit->m_MoveSpeed = distance / unit->m_MoveFrame;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            MovePos(unit->m_MoveSpeed * t, unit->m_MoveAngle, unit->m_MovePosition);
            unit->m_Position = unit->m_MovePosition;
            unit->m_MoveFrame -= t;
            if (unit->m_MoveFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    if (unit->m_MoveFrame <= 0.0f) {
        unit->m_Position = unit->m_MoveTargetPosition;
        UNITPARTS* body = unit->findBodyParts();
        if (body != nullptr) {
            body->m_PoseSpeedRate = 1.0f;
        }
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    if (se_mode == -3) {
        f32 speed = unit->m_MoveSpeed;
        UNITPARTS* body = unit->findBodyParts();
        if (body != nullptr) {
            body->m_PoseSpeedRate = speed * 0.5f;
        }
    }
    as::Context::running()->wait();
}

/** Sets the time, the moving speed and the fall of a unit's next jump. */
static void JumpSetting(s32 id, f32 count, f32 speed, f32 fallacc) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_MoveFrame = count;
        unit->m_MoveSpeed = speed;
        unit->m_FallAccel = fallacc;
    }
    as::Context::current()->done();
}


/** Announces a unit's attack on one target, so that the target can prepare for it. */
static void AttackDeclare(s32 id, s32& t_unit, s32& t_parts) {
    as::Context* context = as::Context::current();
    BattleTransID(context, id);
    t_unit = BattleTransID(context, t_unit);
    BattleAttackDeclare(&t_unit, &t_parts);
    as::Context::current()->done();
}

/** Announces a unit's attack on all its targets. */
static void AttackDeclareAll(s32 id) {
    BattleAttackDeclareAll(BattleTransID(as::Context::current(), id));
    as::Context::current()->done();
}

/** Ends the announcement of a unit's attack on all its targets. */
static void AttackEndAll(s32 id) {
    BattleAttackEndAll(BattleTransID(as::Context::current(), id));
    as::Context::current()->done();
}

/** Gives a unit the status `status` (STATUS_*) for `turn` turns with the strength `power`. */
static void SetStatus(s32 id, u32 status, s32 turn, s32 power) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setStatus(static_cast<s8>(status), turn, power);
    }
    as::Context::current()->done();
}

/** For how many more turns a unit has the status `status` (STATUS_*). */
static s32 GetStatusTurn(s32 id, u32 status) {
    BTLUNIT* unit = GetUnit(id);
    s32 turn = 0;
    if (unit != nullptr) {
        s32 power = 0;
        unit->getStatus(static_cast<s8>(status), &turn, &power);
    }
    as::Context::current()->done();
    return turn;
}


/** Whether a unit has the status `status` (STATUS_*). Being electrified by a badge counts too. */
static bool CheckStatus(s32 id, u32 status) {
    BTLUNIT* unit = GetUnit(id);
    bool result = false;
    if (unit != nullptr) {
        s32 turn;
        s32 power;
        unit->getStatus(status, &turn, &power);
        if (turn != 0 || (status == STATUS_BIRIBIRI && unit->m_BadgeBiribiri != 0)) {
            result = true;
        }
    }
    as::Context::current()->done();
    return result;
}

/** Takes the status `status` (STATUS_*) from a unit. */
static void ClearStatus(s32 id, u32 status) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->setStatus(status, 0, 0);
    }
    as::Context::current()->done();
}

/** Takes all status effects from a unit. */
static void ClearAllStatus(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->clearAllStatus();
    }
    as::Context::current()->done();
}


/** Whether a unit's status effects let it act. */
static bool CheckActStatus(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool result;
    if (unit != nullptr) {
        result = unit->canAct();
    } else {
        result = false;
    }
    as::Context::current()->done();
    return result;
}


/** Whether a unit had the status `status` (STATUS_*) before the last hit. */
static bool CheckPrevStatus(s32 id, u32 status) {
    BTLUNIT* unit = GetUnit(id);
    bool result = false;
    if (unit != nullptr) {
        s32 turn;
        s32 power;
        unit->getPrevStatus(status, &turn, &power);
        if (turn != 0 || (status == STATUS_BIRIBIRI && unit->m_BadgeBiribiri != 0)) {
            result = true;
        }
    }
    as::Context::current()->done();
    return result;
}

/** Stops the script that a unit started from its data table. */
static void StopDataEventChild(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        as::ContextHandle handle(unit->m_DataEventChildContext.get());
        as::g_Manager->stopContext(handle, true);
    }
    as::Context::current()->done();
}

/** Whether a unit's data table has an entry with the number `index`. */
static bool CheckDataOfDataTable(s32 id, s32 index) {
    BTLUNIT* unit = GetUnit(id);
    bool found = false;
    if (unit != nullptr) {
        const data::BATTLEDATA* entry = unit->m_DataTable;
        if (entry != nullptr) {
            for (; entry->m_Index != 0; entry++) {
                found = entry->m_Index == index;
                if (found) {
                    break;
                }
            }
        }
    }
    as::Context::current()->done();
    return found;
}

/** Tells a unit that its script for the change of a phase starts. */
static void PhaseEventStartDeclare(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->phaseEventStartDeclare();
    }
    as::Context::current()->done();
}

/**
 * Makes a unit jump to a point and waits until it lands. `count` is the time in frames; with 0 it follows
 * from the unit's moving speed.
 */
static void JumpPosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count, s32 se_mode) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    if (unit != nullptr) {
        if (context->isFirstCall()) {
            unit->m_MoveMode = MOVEMODE_MOVE;
            if (count != 0.0f) {
                unit->m_MoveFrame = count;
            }
            SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
            math::Vec3 pos = unit->m_Position;
            SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
            f32 dx = ex - pos.get_x();
            f32 dz = ez - pos.get_z();
            unit->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx > 0.0f) {
                unit->m_MoveDirection = 1;
            } else if (dx < 0.0f) {
                unit->m_MoveDirection = -1;
            }
            f32 frame = unit->m_MoveFrame;
            f32 speed;
            f32 moved;
            if (frame != 0.0f) {
                speed = distance / frame;
                moved = frame * speed;
                unit->m_MoveSpeed = speed;
            } else {
                speed = unit->m_MoveSpeed;
                frame = static_cast<s32>(distance / speed);
                unit->m_MoveFrame = frame;
                // FAKE: main stores the frame count before the multiply below.
                FAKE_VALUE_FP(frame);
                moved = speed * frame;
            }
            f32 rest = distance - moved;
            unit->m_MoveDistance = rest;
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            unit->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * unit->m_FallAccel * 0.5f;
            unit->m_MoveSpeed = speed + rest / frame;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        if (step > 0.0f) {
            do {
                f32 t = std::fmin(step, 1.0f);
                f32 jump = unit->m_JumpSpeed;
                unit->m_MovePosition.set_y(unit->m_MovePosition.get_y() + jump * t);
                unit->m_JumpSpeed = jump - t * unit->m_FallAccel;
                if (unit->m_JumpSpeed < 0.0f &&
                    unit->m_MovePosition.get_y() < unit->m_MoveTargetPosition.get_y()) {
                    unit->m_MovePosition.set_y(unit->m_MoveTargetPosition.get_y());
                }
                MovePos(t * unit->m_MoveSpeed, unit->m_MoveAngle, unit->m_MovePosition);
                unit->m_Position = unit->m_MovePosition;
                unit->m_MoveFrame -= t;
                if (unit->m_MoveFrame <= 0.0f) {
                    break;
                }
                step -= t;
            } while (step > 0.0f);
        }
        if (!(unit->m_MoveFrame <= 0.0f)) {
            as::Context::running()->wait();
            return;
        }
        unit->m_Position = unit->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    context->done();
}

/** Whether a unit is hidden in the shadows (Vivian's Veil). */
static bool CheckShadowGuard(s32 id) {
    u32 index = BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = g_BattleWork->m_Units[index];
    bool guard = unit->isShadowGuard();
    as::Context::current()->done();
    return guard;
}

/** The target now chosen for the attack. */
static s32 GetDetectId() {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 index = work->m_Order[work->m_Current];
    as::Context::current()->done();
    return work->m_Targets[index].m_UnitId;
}

/** The body part of the target now chosen for the attack. */
static s32 GetDetectPartsId() {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 index = work->m_Order[work->m_Current];
    as::Context::current()->done();
    return work->m_Targets[index].m_PartsId;
}

/** The next target of the attack and its body part; `id` is -1 after the last one. */
static void GetDetectNext(s32& id, s32& parts) {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 current = ++work->m_Current;
    if (current < work->m_TargetCount) {
        WeaponTarget* target = &work->m_Targets[work->m_Order[current]];
        id = target->m_UnitId;
        parts = target->m_PartsId;
    } else {
        id = -1;
        parts = 0;
    }
    as::Context::current()->done();
}

/** Chooses target number `no` of the attack. */
static void SetSelectDetectTblNo(s32 no) {
    g_WeaponTargetWork.m_Current = no;
    as::Context::current()->done();
}

/** One of the sounds that a unit's scripts keep. */
static snd::VoiceHandle GetUnitWorkVoiceHandle(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    snd::VoiceHandle handle;
    if (unit != nullptr) {
        handle = unit->m_UnitWorkVoiceHandle[no];
    }
    as::Context::current()->done();
    return handle;
}

/** Sets one of the sounds that a unit's scripts keep. */
static void SetUnitWorkVoiceHandle(s32 id, s32 no, const snd::VoiceHandle& vh) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWorkVoiceHandle[no] = vh;
    }
    as::Context::current()->done();
}

/** One of the items that a unit's scripts keep. */
static item::ItemHandle GetUnitWorkItemHandle(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    item::ItemHandle handle;
    if (unit != nullptr) {
        handle = unit->m_UnitWorkItemHandle[no];
    }
    as::Context::current()->done();
    return handle;
}

/** Sets one of the items that a unit's scripts keep. */
static void SetUnitWorkItemHandle(s32 id, s32 no, const item::ItemHandle& ih) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWorkItemHandle[no] = ih;
    }
    as::Context::current()->done();
}

/** One of the battle effects that a unit's scripts keep. */
static effect::EffectHandle GetUnitWorkEffectHandle(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    effect::EffectHandle handle;
    if (unit != nullptr) {
        handle = unit->m_UnitWorkEffectHandle[no];
    }
    as::Context::current()->done();
    return handle;
}

/** Sets one of the battle effects that a unit's scripts keep. */
static void SetUnitWorkEffectHandle(s32 id, s32 no, const effect::EffectHandle& eh) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWorkEffectHandle[no] = eh;
    }
    as::Context::current()->done();
}

/**
 * The unit's fixed data `fix`'s part `parts`: its entries are consecutive, and the part is known to be among
 * them.
 */
static inline const data::UNITPARTSFIXDATA* FindFixParts(const data::UNITPARTSFIXDATA* fix, s32 parts) {
    while (fix->m_Id != parts) {
        fix++;
    }
    return fix;
}

/** Takes the offset of a unit's part from the part data called `name`. */
static void SetPosOffsetFromPartsData(s32 id, s32 parts, const as::string& name) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
                p->m_OffsetPos = fix->m_PosOffset;
            }
        }
    }
    as::Context::current()->done();
}

/** Takes the point of a unit's part that attacks aim at from the part data called `name`. */
static void SetHitOffsetFromPartsData(s32 id, s32 parts, const as::string& name) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
                p->m_HitBaseOffset = fix->m_HitOffset;
                p->m_HitCursorBaseOffset = fix->m_HitCursorOffset;
            }
        }
    }
    as::Context::current()->done();
}

/**
 * Takes the point of a unit's part that attacks aim at from part `fixParts` of the part data called `name`.
 */
static void SetHitOffsetFromPartsData(s32 id, s32 parts, const as::string& name, s32 fixParts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
                fix = FindFixParts(fix, fixParts);
                p->m_HitBaseOffset = fix->m_HitOffset;
                p->m_HitCursorBaseOffset = fix->m_HitCursorOffset;
            }
        }
    }
    as::Context::current()->done();
}

/** Gives a unit the data table called `name`. */
static void ChangeDataTable(s32 id, const as::string& name) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_DataTable = data::g_BattleDataTable.Find(name.c_str());
    }
    as::Context::current()->done();
}

/** Gives a unit the table of status resistances called `name`. */
static void ChangeRegist(s32 id, const as::string& name) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Regist = data::g_RegistTable.Find(name.c_str());
    }
    as::Context::current()->done();
}

/**
 * The frames a move to (ex, ez) takes at `speed` (the unit's move speed for 0, or 1 when that is 0 too); at
 * least one.
 */
static f32 GetMoveFrame(s32 id, f32 ex, f32 ey, f32 ez, f32 speed) {
    BTLUNIT* unit = GetUnit(id);
    f32 frame = 0.0f;
    if (unit != nullptr) {
        math::Vec3 pos = unit->m_Position;
        f32 pz = pos.get_z();
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pz;
        f32 distance = std::sqrt(dx * dx + dz * dz);
        if (speed == 0.0f) {
            speed = unit->m_MoveSpeed != 0.0f ? unit->m_MoveSpeed : 1.0f;
        }
        f32 count = distance / speed;
        if (distance - speed * count > 0.0f) {
            count += 1.0f;
        }
        frame = count == 0.0f ? 1.0f : count;
    }
    as::Context::current()->done();
    return frame;
}

/** Keeps the calling context as the unit's attack sub-event. */
static void SetSaveUnitAction(s32 id) {
    as::Context* context = as::Context::current();
    s32 index = BattleTransID(context, id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    if (unit != nullptr) {
        unit->m_AttackSubEventContext = as::ContextHandle(context);
    }
    as::Context::current()->done();
}

/**
 * How many jumps the unit's chained jump reaches: at least its kind's count; past it, each further jump
 * continues with RENZOKU_COUNT_CONTINUE_RATE percent, up to twice the count.
 */
static s32 GetRenzokuJumpCountMax(s32 id, s32 now_count) {
    BTLUNIT* unit = GetUnit(id);
    s32 max = 0;
    if (unit != nullptr) {
        s32 count = unit->m_UnitData->m_RenzokuCount;
        if (now_count < count) {
            max = count;
        } else if (now_count >= count * 2) {
            max = now_count;
        } else {
            s32 rate = static_cast<s32>(data::GetParamData("RENZOKU_COUNT_CONTINUE_RATE", 0)->m_Value);
            max = math::Randi(0, 99) < rate ? now_count + 1 : now_count;
        }
    }
    as::Context::current()->done();
    return max;
}

/**
 * Puts a unit in the list of those that react after the attack, with the entry `dataindex` of its data
 * table. A unit is entered only once.
 */
static void AfterReactionEntry(s32 id, s32 dataindex) {
    s32 index = BattleTransID(as::Context::current(), id);
    AfterReaction* entries = g_BattleWork->m_AfterReactions;
    bool entered = false;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        if (entries[i].m_UnitId != -1 && entries[i].m_UnitId == index) {
            entered = true;
            break;
        }
    }
    if (!entered) {
        s32 slot = -1;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (entries[i].m_UnitId == -1) {
                slot = i;
                break;
            }
        }
        if (slot != -1) {
            entries[slot].m_UnitId = index;
            entries[slot].m_DataIndex = dataindex;
        }
    }
    as::Context::current()->done();
}

/**
 * Gives the part `old_parts` the fixed data of part `new_parts` of the parts table `new_data` (its
 * attributes, defences and offsets, with the turns and the script offsets cleared), sets the models up
 * again, and waits until the part's model is ready.
 */
static void ReplaceParts(s32 id, s32 old_parts, const as::string& new_data, s32 new_parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(old_parts);
        if (as::Context::current()->isFirstCall()) {
            const char* name = new_data.c_str();
            const data::UNITPARTSFIXDATA* fix =
                name != nullptr ? data::g_UnitPartsFixDataTable.Find(name) : nullptr;
            if (fix != nullptr) {
                // BUG: the pointer is never moved on, so a part id other than the first one never ends
                // the loop.
                while (fix->m_Id != new_parts) {
                }
                p->m_Data = fix;
                p->m_Name = fix->m_Name;
                p->m_Attribute = fix->m_Attribute;
                p->m_CounterAttribute = fix->m_CounterAttribute;
                memcpy(p->m_Defence, data::g_DefenceTable.Find(fix->m_Defence), sizeof(p->m_Defence));
                memcpy(p->m_DefenceAttr, data::g_DefenceAttrTable.Find(p->m_Data->m_DefenceAttr),
                       sizeof(p->m_DefenceAttr));
                p->m_OffsetPos = p->m_Data->m_PosOffset;
                p->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
                p->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
                p->m_HitBaseOffset = p->m_Data->m_HitOffset;
                p->m_HitOffset = math::Vec3(0.0f, 0.0f, 0.0f);
                p->m_HitCursorBaseOffset = p->m_Data->m_HitCursorOffset;
                p->m_HitCursorOffset = math::Vec3(0.0f, 0.0f, 0.0f);
                p->m_HitSortOffset = 0;
            }
            DispEntAnime(unit);
        }
        Model* model = p->m_Model.get();
        if (model != nullptr && !model->m_StateReady) {
            as::Context::current()->wait();
            return;
        }
    }
    as::Context::current()->done();
}
/** The partner's FP are Mario's: they go to him, up to his maximum. */
static void RecoverFP(s32 id, s32 fp) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        BTLUNIT* max_owner;
        BTLUNIT* owner;
        if (unit->m_KindId == UNITKIND_PARTY) {
            BTLUNIT* mario = g_BattleWork->getMario();
            // FAKE: the annotation hides `0L` from the optimiser.
            BTLUNIT* p = mario != nullptr ? mario : reinterpret_cast<BTLUNIT*>(__builtin_annotation(0L, "fake"));
            max_owner = p->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : p;
            owner = g_BattleWork->getMario();
        } else {
            max_owner = unit;
            owner = unit;
        }
        s32 max = max_owner->m_MaxFp;
        owner->m_Fp = owner->m_Fp + fp > max ? max : owner->m_Fp + fp;
    }
    as::Context::current()->done();
}
/**
 * The star points a defeated unit gives: its kind's base, plus half its levels above Mario's scaled by the
 * battle group's rate.
 */
static s32 GetExp(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 exp = 0;
    if (unit != nullptr && pouch::g_PouchData->level <= unit->m_Rank) {
        s32 levels = unit->m_Rank - pouch::g_PouchData->level;
        f32 rate;
        switch (g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_UnitNum) {
        case 0:
            rate = 1.0f;
            break;
        case 1:
            rate = 1.0f;
            break;
        case 2:
            rate = 1.0f;
            break;
        case 3:
            rate = 1.1f;
            break;
        case 4:
            rate = 1.3f;
            break;
        default:
            rate = 1.5f;
            break;
        }
        exp = unit->m_UnitData->m_Exp + static_cast<s32>(rate * levels * 0.5f);
    }
    as::Context::current()->done();
    return exp;
}

// The item the battle makes of a returned item, and the heights they bounce to.
static const char* const BACK_ITEM_NAME = "item";
static const f32 BACK_COIN_HEIGHT = 80.0f;
static const f32 BACK_ITEM_HEIGHT = 90.0f;
// The frames between the coins.
static const f32 BACK_COIN_INTERVAL = 8.0f;

/** The battle's item manager (read at each use). */
static inline wld::btl::item::Manager* BackItems() {
    return static_cast<wld::btl::item::Manager*>(g_BattleWork->m_ItemManager);
}

/** Places the returned item `handle` at the unit. */
static inline void PlaceBackItem(const item::ItemHandle& handle, BTLUNIT* unit) {
    wld::btl::item::Item* item = handle.get();
    if (item != nullptr) {
        f32 x = unit->m_Position.get_x();
        f32 y = unit->m_Position.get_y();
        f32 z = unit->m_Position.get_z();
        item->m_Position = math::Vec3(wld::btl::ui::g_DispScale * x, wld::btl::ui::g_DispScale * y, wld::btl::ui::g_DispScale * z);
    }
}

// A copy of `handle` (the name is invented).
// FAKE: weak: inlined only at the link, so GetBackItem's loop keeps the last coin's fields twice, as
// main does.
__attribute__((weak)) item::ItemHandle CopyHandle(const item::ItemHandle& handle) {
    return handle;
}

/**
 * Gives back what was stolen from the unit: the coins (bouncing from it one after another) or the item,
 * which is lost when there is no room for it ("ITEM_NULL"; a badge that does not fit goes elsewhere). The
 * item's name.
 */
static as::string GetBackItem(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    std::string item = "ITEM_NULL";
    if (unit != nullptr && (unit->m_UnitFlags & UNITFLAG_ItemStolen) && unit->m_StolenItem != "ITEM_NULL") {
        item = unit->m_StolenItem.c_str();
        unit->m_UnitFlags &= ~UNITFLAG_ItemStolen;
        if (item == "ITEM_USE_COIN") {
            if (unit->m_StolenCoin != 0) {
                item::ItemHandle last;
                for (u32 i = 0; i < static_cast<u32>(unit->m_StolenCoin); i++) {
                    item::ItemHandle coin = BackItems()->entryBound(BACK_ITEM_NAME, item.c_str(),
                                                        static_cast<f32>(i) * BACK_COIN_INTERVAL, 1.0f,
                                                        BACK_COIN_HEIGHT);
                    if (coin.get() != nullptr) {
                        PlaceBackItem(coin, unit);
                        last = coin;
                    }
                }
                // The last coin's landing ends the coins' fall.
                if (last.get() != nullptr) {
                    CopyHandle(last)->m_Landed = true;
                }
            }
            g_BattleWork->m_StatusWindowSystem = true;
            g_BattleWork->updateStatusWindow();
            if (pouch::g_PouchData->coin >= pouch::COIN_MAX) {
                item = "ITEM_NULL";
            }
        } else {
            item::ItemHandle back = BackItems()->entryBound(BACK_ITEM_NAME, item.c_str(), 0.0f, 1.0f, BACK_ITEM_HEIGHT);
            PlaceBackItem(back, unit);
            const wld::fld::item::ItemData* data = wld::fld::item::GetData(item.c_str());
            if (data != nullptr && data->kind >= wld::fld::item::ITEM_KIND_BADGE_JUMP &&
                data->kind <= wld::fld::item::ITEM_KIND_BADGE_OTHER) {
                if (pouch::g_PouchData->getHaveBadgeCount() >= pouch::BADGE_COUNT) {
                    // A badge that does not fit goes back to the sellers' stock.
                    const char* name = item.c_str();
                    const badgeshop::ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
                    badgeshop::ThrowInc(key);
                    item = "ITEM_NULL";
                }
            } else if (!pouch::g_PouchData->canGetItem("ITEM_USE_KINOKO")) {
                item = "ITEM_NULL";
            }
        }
        unit->m_StolenItem = "ITEM_NULL";
        unit->m_StolenCoin = 0;
    }
    as::Context::current()->done();
    return as::string(item.c_str());
}
/** `src` and `dst` are unit indices here, not script ids. */
static void CopyStatus(s32 src, s32 dst) {
    BTLUNIT* from = g_BattleWork->getUnit(src);
    BTLUNIT* to = g_BattleWork->getUnit(dst);
    memcpy(&to->m_Status, &from->m_Status, sizeof(UnitStatus));
    g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIStatusIcon>()->resetIcons(from);
    g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIStatusIcon>()->resetIcons(to);
    as::Context::current()->done();
}

/** Gives the unit `dst` the same size change (Huge or Tiny) as the unit `src`. */
static void CopyDekaMiniStatus(s32 src, s32 dst) {
    as::Context* context = as::Context::current();
    s32 fromIndex = BattleTransID(context, src);
    s32 toIndex = BattleTransID(context, dst);
    BTLUNIT* from = g_BattleWork->getUnit(fromIndex);
    BTLUNIT* to = g_BattleWork->getUnit(toIndex);
    to->m_Status.m_SizeTurn = from->m_Status.m_SizeTurn;
    to->m_Status.m_SizePower = from->m_Status.m_SizePower;
    g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIStatusIcon>()->resetIcons(from);
    g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIStatusIcon>()->resetIcons(to);
    as::Context::current()->done();
}

/** The unit work `no` as a script value of its type (0 for an unknown type). */
static as::Variable GetUnitWork(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    as::Variable value;
    if (unit != nullptr) {
        const UnitWork& work = unit->m_UnitWork[no];
        switch (work.m_Type) {
        case UNITWORK_POINTER:
            value.setPointer(work.m_Value.pointer);
            break;
        case UNITWORK_STRING:
            value.setString(as::string(work.m_Value.str));
            break;
        case UNITWORK_FLOAT:
            value.refFloat() = work.m_Value.f;
            break;
        case UNITWORK_INT:
            value.setInt(static_cast<s32>(work.m_Value.i));
            break;
        default:
            value.setInt(0);
            break;
        }
    }
    as::Context::current()->done();
    return value;
}
/** One of the visual effects that a unit's scripts keep. */
static eft::Handle GetUnitWorkEftHandle(s32 id, s32 no) {
    BTLUNIT* unit = GetUnit(id);
    eft::Handle handle;
    if (unit != nullptr) {
        handle = unit->m_UnitWorkEftHandle[no];
    }
    as::Context::current()->done();
    return handle;
}
/** Sets one of the visual effects that a unit's scripts keep. */
static void SetUnitWorkEftHandle(s32 id, s32 no, const eft::Handle& eh) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_UnitWorkEftHandle[no] = eh;
    }
    as::Context::current()->done();
}
/** Whether the unit has the status `type` (any turns left). */
static inline bool HasStatusTurn(BTLUNIT* unit, s32 type) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    return turn != 0;
}

/**
 * Whether the unit can play its guard motion: not asleep, stopped, frozen, shrunk, knocked out or
 * transparent, and not done for the turn. True for no unit.
 */
static bool CheckGuardMotionEnable(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    bool enable = true;
    if (unit != nullptr) {
        enable = !HasStatusTurn(unit, STATUS_SLEEP) && !HasStatusTurn(unit, STATUS_STAN) &&
                 !HasStatusTurn(unit, STATUS_FREEZE) && !HasStatusTurn(unit, STATUS_SMALL) &&
                 !HasStatusTurn(unit, STATUS_DEAD) && !HasStatusTurn(unit, STATUS_TRANS);
        bool turn = unit->m_StatusFlags & STATUSFLAG_TURN;
        enable = enable && !turn;
    }
    as::Context::current()->done();
    return enable;
}

/**
 * The hit position of `p` from `own` (the part's own position, for an independent part) or from its offset
 * to `unit_pos`, the unit's: the hit offsets scaled by the unit's size and, along x, turned to its side's
 * facing.
 */
static inline void CalcHitPosition(BTLUNIT* unit, UNITPARTS* p, const math::Vec3& own,
                                   const math::Vec3& unit_pos, f32& x, f32& y, f32& z) {
    s32 dir = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    f32 bx, by, bz;
    if (!(p->m_Attribute & PARTSATTR_Independence)) {
        f32 ux = unit_pos.get_x();
        f32 uy = unit_pos.get_y();
        f32 uz = unit_pos.get_z();
        f32 ox = p->m_OffsetPos.get_x();
        f32 oy = p->m_OffsetPos.get_y();
        f32 oz = p->m_OffsetPos.get_z();
        BTLUNIT* owner = p->m_Unit;
        bx = ux + ox * static_cast<f32>(owner->m_FaceDirection);
        by = uy + oy;
        bz = uz + oz;
    } else {
        bx = own.get_x();
        by = own.get_y();
        bz = own.get_z();
    }
    f32 rx = bx + p->m_HitBaseOffset.get_x() * unit->m_StatusMg * dir;
    f32 ry = by + p->m_HitBaseOffset.get_y() * unit->m_StatusMg;
    f32 rz = bz + p->m_HitBaseOffset.get_z() * unit->m_StatusMg;
    rx += unit->m_StatusMg * p->m_HitOffset.get_x() * dir;
    ry += unit->m_StatusMg * p->m_HitOffset.get_y();
    rz += unit->m_StatusMg * p->m_HitOffset.get_z();
    x = rx;
    y = ry;
    z = rz;
}

/** Where an attack hits a unit's part when the unit stands at its home position. */
static void GetHitHomePosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            CalcHitPosition(unit, p, p->m_HomePosition, p->m_Unit->m_HomePosition, x, y, z);
        }
    }
    as::Context::current()->done();
}
/** Where an attack hits a unit's part now. */
static void GetHitPosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            CalcHitPosition(unit, p, p->m_Position, p->m_Unit->m_Position, x, y, z);
        }
    }
    as::Context::current()->done();
}
/** The object a handle points at, or null once it is gone. */
// FAKE: wld::Handle::get() with the handle's serial read into a local, as in
// src/script/btl/unit_2.cpp: the natives that reach the body's model load it before the slot's.
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

/** The model of the unit's body, or null. */
static Model* GetBodyModel(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (UNITPARTS* body = unit->findBodyParts()) {
            return GetObject(body->m_Model);
        }
    }
    return nullptr;
}

/** Turns the character's tail on or off, if it has one, and clears the points it trails. */
static void SetTailEnabled(wld::chr::Chr* chr, bool enable) {
    if (chr->m_Tail != nullptr) {
        chr->m_Tail->enabled = enable;
        chr->m_Tail->points.clear();
    }
}

/** Turns the movement of Vivian's tail on or off. */
static void SetVivianTailEnable(s32 id, bool enable) {
    if (Model* model = GetBodyModel(id)) {
        SetTailEnabled(model, enable);
    }
    as::Context::current()->done();
}

/** Sets the height of the floor for Vivian's tail. Guess: from the field's name. */
static void SetVivianTailPosY(s32 id, f32 y) {
    Model* model = GetBodyModel(id);
    if (model != nullptr) {
        if (wld::chr::Tail* tail = model->m_Tail) {
            tail->posY = y;
            tail->hasPosY = true;
        }
    }
    as::Context::current()->done();
}

/** Fixes Vivian's tail at a point. */
static void SetVivianTailFixPos(s32 id, const math::Vec3& pos) {
    Model* model = GetBodyModel(id);
    if (model != nullptr) {
        if (wld::chr::Tail* tail = model->m_Tail) {
            math::Vec3 fixPos = pos;
            tail->fixPos = fixPos;
            tail->hasFixPos = true;
        }
    }
    as::Context::current()->done();
}

/** Lets Vivian's tail find its height by itself again. */
static void SetVivianTailAutoPosY(s32 id) {
    Model* model = GetBodyModel(id);
    if (model != nullptr && model->m_Tail != nullptr) {
        model->m_Tail->hasPosY = false;
    }
    as::Context::current()->done();
}

/** Lets go of Vivian's tail after SetVivianTailFixPos. */
static void ResetVivianTailFixPos(s32 id) {
    Model* model = GetBodyModel(id);
    if (model != nullptr && model->m_Tail != nullptr) {
        model->m_Tail->hasFixPos = false;
    }
    as::Context::current()->done();
}

// The damage code of an attack the action command dodged.
static const s32 DAMAGE_CODE_AC_AVOID = 0x28;
// The text UIAC::showSuccess shows for it.
static const s32 AC_SUCCESS_AVOID = 10;

/**
 * The unit dodges: its damage is "AVOID" from itself, a dodge by the action command shows its text over the
 * unit (higher when the other player unit stands in front), and the unit's damage event runs for `code`.
 */
static inline BTLUNIT* GetMarioLocal(wld::btl::BattleWork* bw) {
    // FAKE: opaque annotation keeps bw->m_Units (+0x38) out of SCEV so LSR emits add x11, x8, #0x38.
    register BTLUNIT* const* units asm("x11") = reinterpret_cast<BTLUNIT* const*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(bw->m_Units), "fake1"));
    FAKE_VALUE(units);  // FAKE: binds `units` to x11
    for (s32 i = 0; i < wld::btl::UNIT_MAX; i++) {
        register BTLUNIT* unit asm("x9") = units[i];
        FAKE_VALUE(unit);  // FAKE: binds `unit` to x9, which leaves x10 to the loop's counter
        if (unit != nullptr && unit->m_KindId == UNITKIND_MARIO && unit->m_Belong == BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

/** The player's partner, or null. */
static inline BTLUNIT* GetPartyLocal(wld::btl::BattleWork* bw) {
    // FAKE: opaque annotation keeps bw->m_Units (+0x38) out of SCEV so LSR emits add x11, x8, #0x38.
    bw = reinterpret_cast<wld::btl::BattleWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(bw), "fake2"));
    register BTLUNIT* const* units asm("x11") = reinterpret_cast<BTLUNIT* const*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(bw->m_Units), "fake1"));
    FAKE_VALUE(units);  // FAKE: binds `units` to x11
    for (s32 i = 0; i < wld::btl::UNIT_MAX; i++) {
        register BTLUNIT* unit asm("x9") = units[i];
        FAKE_VALUE(unit);  // FAKE: binds `unit` to x9, which leaves x10 to the loop's counter
        if (unit != nullptr && !(unit->m_UnitFlags & UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

/**
 * Makes a unit dodge an attack: the sign for an evaded hit appears if an action command did it, and the
 * unit's script for being hit runs.
 */
static void StartAvoid(s32 id, s32 code) {
    s32 index = BattleTransID(as::Context::current(), id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    if (unit != nullptr) {
        unit->m_DamageWeaponId = "AVOID";
        unit->m_DamageUnitId = index;
        if ((code & 0xff) == DAMAGE_CODE_AC_AVOID) {
            math::Vec3 pos;
            pos = unit->m_Position;
            pos.set_y(pos.get_y() + 40.0f);
            if ((unit->m_KindId == UNITKIND_PARTY) | (unit->m_KindId == UNITKIND_MARIO)) {
                if (unit->m_KindId == UNITKIND_PARTY) {
                    BTLUNIT* mario = GetMarioLocal(g_BattleWork);
                    if (mario != nullptr && pos.get_x() <= mario->m_Position.get_x()) {
                        pos.set_y(pos.get_y() + 20.0f);
                    }
                } else {
                    BTLUNIT* party = GetPartyLocal(g_BattleWork);
                    if (party != nullptr && pos.get_x() <= party->m_Position.get_x()) {
                        pos.set_y(pos.get_y() + 20.0f);
                    }
                }
            }
            g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>()->showSuccess(AC_SUCCESS_AVOID, pos.get_x(),
                                                                               pos.get_y(), pos.get_z());
        }
        unit->m_DamagePattern = 0;
        if (unit->m_DamageEvent.m_Func.getInt() != 0) {
            // FAKE: the annotation hides the value from the optimiser.
            as::ContextHandle ret = unit->runDamageEvent(
                code | DAMAGE_EVENT_DIRECT,
                *reinterpret_cast<const UnitWork*>(__builtin_annotation(
                    reinterpret_cast<uintptr_t>(
                        &static_cast<const UnitWork&>(UnitWork(unit->m_DamageEvent.m_Func))),
                    "fake3")));
        }
    }
    as::Context::current()->done();
}
/** Runs `func` as the unit's damage event for the damage code `code`, marked direct. */
static void RunHitEventDirect(s32 id, s32 code, const as::string& func) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        code |= DAMAGE_EVENT_DIRECT;
        unit->m_DamagePattern = 0;
        UnitWork event(func.c_str());
        unit->runDamageEvent(code, event);
    }
    as::Context::current()->done();
}
// The first serial number of the data events.
static const s32 DATA_EVENT_SERIAL_MIN = 100;

/** Runs the data table entry `index` of the unit as a child event and waits for it to end. */
static void RunDataEventChild(s32 id, s32 index) {
    as::Context* context = as::Context::current();
    s32 unit_index = BattleTransID(context, id);
    BTLUNIT* unit = g_BattleWork->getUnit(unit_index);
    if (unit != nullptr) {
        if (as::Context::running()->isFirstCall()) {
            const data::BATTLEDATA* entry = unit->m_DataTable;
            for (;; entry++) {
                if (entry == nullptr || entry->m_Index == 0) {
                    as::Context::current()->done();
                    return;
                }
                if (entry->m_Index == index) {
                    break;
                }
            }
            const UnitWork& func = entry->m_Data;
            const char* name = reinterpret_cast<const char*>(func.getPointer());
            if (name == nullptr) {
                as::Context::current()->done();
                return;
            }
            s32 serial = std::max<u32>(DATA_EVENT_SERIAL_MIN, unit->m_DataEventSerial + 1);
            unit->m_DataEventSerial = serial;
            as::ContextHandle handle = RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, serial + index,
                                                    unit_index, "runDataEventChild", name,
                                                    context->m_Priority);
            as::Context* child = handle.get();
            if (child != nullptr) {
                child->m_BattleUnitId = unit->m_Id;
                // FAKE: the first copy on its own, so its target is looked up before its source is formed as in main;
                // the others name the source first.
                as::Context* target = handle.get();
                const as::Variable& firstWork = context->m_LocalWork[0];
                target->m_LocalWork[0].setVariable(firstWork);
                #pragma clang loop unroll(full)
                for (s32 i = 1; i < as::LOCAL_WORK_COUNT; i++) {
                    const as::Variable& work = context->m_LocalWork[i];
                    handle.get()->m_LocalWork[i].setVariable(work);
                }
                context->m_NativeWork.refHandle() = as::ContextHandle(handle.get());
                unit->m_DataEventChildContext = handle;
                // FAKE: keeps the last store of the handle in one block.
                FAKE_BARRIER();
            } else {
                context->m_NativeWork.setInt(0);
            }
        }
        if (context->m_NativeWork.m_Type == as::Variable::TYPE_HANDLE &&
            IsRunningEvent(as::ContextHandle(context->m_NativeWork.m_Value.handle.get()))) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}
/** Starts the data table entry `index` of the unit as an event of its own and goes on. */
static void RunDataEvent(s32 id, s32 index) {
    as::Context* context = as::Context::current();
    s32 unit_index = BattleTransID(context, id);
    BTLUNIT* unit = g_BattleWork->getUnit(unit_index);
    if (unit != nullptr && as::Context::current()->isFirstCall()) {
        const char* func = nullptr;
        for (const data::BATTLEDATA* entry = unit->m_DataTable; entry != nullptr && entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                func = reinterpret_cast<const char*>(entry->m_Data.getPointer());
                break;
            }
        }
        if (func == nullptr) {
            as::Context::current()->done();
            return;
        }
        s32 serial = std::max<u32>(DATA_EVENT_SERIAL_MIN, unit->m_DataEventSerial + 1);
        unit->m_DataEventSerial = serial;
        as::ContextHandle handle = RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, serial + index,
                                                unit_index, "runDataEvent", func, context->m_Priority);
        if (handle.get() != nullptr) {
            handle.get()->m_BattleUnitId = unit->m_Id;
            // FAKE: the first copy on its own, so its target is looked up before its source is formed as in main; the
            // others name the source first.
            as::Context* target = handle.get();
            const as::Variable& firstWork = context->m_LocalWork[0];
            target->m_LocalWork[0].setVariable(firstWork);
            #pragma clang loop unroll(full)
            for (s32 i = 1; i < as::LOCAL_WORK_COUNT; i++) {
                const as::Variable& work = context->m_LocalWork[i];
                handle.get()->m_LocalWork[i].setVariable(work);
            }
            context->m_NativeWork.refHandle() = as::ContextHandle(handle.get());
        } else {
            context->m_NativeWork.setInt(0);
        }
    }
    as::Context::current()->done();
}
/**
 * The entry `index` of the unit's data table as a script value: an int 0 when it has none, and nothing for a
 * null pointer or an unknown type.
 */
static as::Variable GetDataFromDataTable(s32 id, s32 index) {
    BTLUNIT* unit = GetUnit(id);
    as::Variable value;
    if (unit != nullptr) {
        // Not found: the integer 0.
        UnitWork work;
        for (const data::BATTLEDATA* entry = unit->m_DataTable; entry != nullptr && entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                work.m_Type = entry->m_Data.m_Type;
                work.m_Value.pointer = entry->m_Data.m_Value.pointer;
                break;
            }
        }
        void* raw = work.m_Value.pointer;
        switch (work.m_Type) {
        case UNITWORK_POINTER:
            if (raw != nullptr) {
                value.m_Value.pointer = raw;
                value.m_Type = as::Variable::TYPE_POINTER;
            }
            break;
        case UNITWORK_STRING:
            value.setString(as::string(static_cast<const char*>(raw)));
            break;
        case UNITWORK_FLOAT:
            value.refFloat() = work.m_Value.f;
            break;
        case UNITWORK_INT:
            value.setInt(static_cast<s32>(work.m_Value.i));
            break;
        }
    }
    as::Context::current()->done();
    return value;
}
// GetAndRunConfuseActEvent's steps (the native's work): choose, run the event by name, load a
// weapon's sub script and wait for it, run the weapon's event.
static const s32 CONFUSE_STEP_CHOOSE = 0;
static const s32 CONFUSE_STEP_RUN_EVENT = 10;
static const s32 CONFUSE_STEP_WEAPON = 20;
static const s32 CONFUSE_STEP_LOAD_SCRIPT = 21;
static const s32 CONFUSE_STEP_RUN_WEAPON = 30;
// The tries at choosing an act before the confused unit is just flustered.
static const u32 CONFUSE_CHOOSE_TRIES = 20;

/** Frees an owned string or `any` of `value` without marking it empty. */
static inline void DropOwnedValue(as::Variable& value) {
    if (value.m_Type == as::Variable::TYPE_STRING) {
        as::string* str = value.m_Value.str;
        str->~string();
        mem::g_Manager->GetAllocator(as::VARIABLE_STRING_HEAP)->Free(str);
        value.m_Value.str = nullptr;
    } else if (value.m_Type == as::Variable::TYPE_ANY) {
        value.m_Value.any->Release();
        value.m_Value.any = nullptr;
    }
}

/**
 * Chooses what the confused unit does (an event, or a weapon's attack event, loading the weapon's sub script
 * first when it has one) and runs it as the unit's confusion event.
 */
static void GetAndRunConfuseActEvent(s32 id) {
    as::Context* context = as::Context::current();
    // The step is kept as an int (an owned value is dropped, any other is read as one).
    DropOwnedValue(context->m_NativeWork);
    context->m_NativeWork.m_Type = as::Variable::TYPE_INT;
    s32 index = BattleTransID(context, id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    as::Context* current = as::Context::current();
    if (unit == nullptr) {
        current->done();
        return;
    }
    if (current->isFirstCall()) {
        context->m_NativeWork.m_Value.i = CONFUSE_STEP_CHOOSE;
    }
    if (context->m_NativeWork.m_Value.i == CONFUSE_STEP_CHOOSE) {
        context->m_NativeWork2.setInt(0);
        for (u32 tries = 0; context->m_NativeWork2.m_Type == as::Variable::TYPE_INT; tries++) {
            UnitWork act = g_BattleWork->m_Command->chooseConfuseAct(unit, true);
            if (act.getInt() != 0) {
                if (act.m_Type == UNITWORK_STRING) {
                    context->m_NativeWork2.setString(as::string(act.m_Value.str));
                } else {
                    context->m_NativeWork2.setPointer(reinterpret_cast<void*>(act.getPointer()));
                }
            }
            if (tries >= CONFUSE_CHOOSE_TRIES) {
                context->m_NativeWork2.setString(as::string("subsetevt_confuse_flustered"));
            }
        }
        s32 step;
        if (context->m_NativeWork2.m_Type == as::Variable::TYPE_STRING) {
            step = CONFUSE_STEP_RUN_EVENT;
        } else if (context->m_NativeWork2.m_Type == as::Variable::TYPE_POINTER) {
            step = CONFUSE_STEP_WEAPON;
        } else {
            as::Context::current()->done();
            return;
        }
        context->m_NativeWork.m_Value.i = step;
    }
    switch (context->m_NativeWork.m_Value.i) {
    case CONFUSE_STEP_RUN_EVENT:
    case CONFUSE_STEP_RUN_WEAPON: {
        as::ContextHandle handle =
            RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "ConfuseActEvent",
                         context->m_NativeWork2.getString().c_str(), 0);
        if (as::Context* event = handle.get()) {
            event->m_BattleUnitId = unit->m_Id;
            unit->m_AttackEventContext = handle;
        }
        as::Context::current()->done();
        return;
    }
    case CONFUSE_STEP_WEAPON: {
        data::WEAPON* weapon = static_cast<data::WEAPON*>(context->m_NativeWork2.getPointer());
        if (weapon == nullptr || weapon->m_SubScriptFunc == nullptr) {
            context->m_NativeWork2.setString(as::string(weapon->m_AttackEvent));
            context->m_NativeWork.m_Value.i = CONFUSE_STEP_RUN_WEAPON;
        } else {
            context->m_NativeWork2.setString(as::string(weapon->m_AttackEvent));
            LoadSubScript(weapon->m_SubScript, weapon->m_SubScriptFunc);
            context->m_NativeWork.m_Value.i = CONFUSE_STEP_LOAD_SCRIPT;
        }
        break;
    }
    case CONFUSE_STEP_LOAD_SCRIPT: {
        wld::res::Res* script = g_SubScript.get();
        // FAKE: branch weight. The coldest block's frequency scales the integer block frequencies of the
        // function, and their rounding decides whether greedy keeps as::g_Manager's address in a register
        // on the no-act path (main does not).
        if (script == nullptr || __builtin_expect_with_probability(script->isLoaded(), 1, 0.6)) {
            context->m_NativeWork.m_Value.i = CONFUSE_STEP_RUN_WEAPON;
        }
        break;
    }
    }
    as::Context::current()->wait();
}
/** The level of the partner unit `id` from the pouch (0 for a unit that is not a partner). */
static s32 GetPartyLv(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    s32 lv;
    if (unit != nullptr && unit->m_KindId == UNITKIND_PARTY) {
        s32 party = g_BattleWork->getPartyId(std::string(unit->m_Kind));
        lv = pouch::g_PouchData->party[party].lv;
    } else {
        lv = 0;
    }
    as::Context::current()->done();
    return lv;
}
// CalculateFaceDirection's `type` bits: t_unit is an x position, the side's facing, the move
// direction, and the facing toward the target unit.
static const s32 FACEDIR_TO_X = 1;
static const s32 FACEDIR_ALLIANCE = 4;
static const s32 FACEDIR_MOVE = 8;
static const s32 FACEDIR_TO_UNIT = 0x10;
static const s32 FACEDIR_REVERSE = 0x100;

/** The x position of the part `p` of `unit` (the unit's own without a part). */
static inline f32 GetPartsX(BTLUNIT* unit, UNITPARTS* p) {
    math::Vec3 pos = unit->m_Position;
    if (p == nullptr) {
        return pos.get_x();
    }
    if (p->m_Attribute & PARTSATTR_Independence) {
        return p->m_Position.get_x();
    }
    return pos.get_x() + p->m_OffsetPos.get_x();
}

/**
 * The direction (1 or -1) the unit's part faces, from the facing, the side's facing or the move direction,
 * or toward the target or an x position.
 */
static f32 CalculateFaceDirection(s32 id, s32 parts, s32 t_unit, s32 t_parts, s32 type) {
    as::Context* ctx = as::Context::current();
    BTLUNIT* unit = GetUnit(ctx, id);
    s32 target_index = t_unit;
    if ((type & (FACEDIR_TO_X | FACEDIR_MOVE)) == 0) {
        target_index = BattleTransID(ctx, t_unit);
    }
    UNITPARTS* p = parts != -1 ? unit->getParts(parts) : nullptr;
    UNITPARTS* tp = nullptr;
    BTLUNIT* target = nullptr;
    if (type & FACEDIR_TO_UNIT) {
        target = g_BattleWork->getUnit(target_index);
        tp = t_parts != -1 ? target->getParts(t_parts) : nullptr;
    }
    const s32* dir = p == nullptr ? &unit->m_FaceDirection : &p->m_FaceDirection;
    if (type & FACEDIR_ALLIANCE) {
        dir = &g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    }
    if (type & FACEDIR_MOVE) {
        dir = p == nullptr ? &unit->m_MoveDirection : &p->m_MoveDirection;
    }
    s32 face = *dir;
    if (type & FACEDIR_TO_UNIT) {
        f32 unit_x = GetPartsX(unit, p);
        f32 target_x = GetPartsX(target, tp);
        f32 diff = target_x - unit_x;
        if (diff > 0.0f) {
            face = 1;
        } else if (diff < 0.0f) {
            face = -1;
        }
    }
    if (type & FACEDIR_TO_X) {
        f32 unit_x = GetPartsX(unit, p);
        f32 diff = static_cast<f32>(t_unit) - unit_x;
        if (diff > 0.0f) {
            face = 1;
        } else if (diff < 0.0f) {
            face = -1;
        }
    }
    as::Context::current()->done();
    if (type & FACEDIR_REVERSE) {
        face = -face;
    }
    return static_cast<f32>(face);
}
/** The item id as plain text. */
static inline const char* ItemCStr(const char* item) {
    return item;
}
/** The item id as plain text. */
static inline const char* ItemCStr(const as::string& item) {
    return item.c_str();
}

/**
 * The coins the Refund badges give back for using `item`: the base rate and a rate per badge of the item's
 * price, in hundredths, up to the purse's maximum.
 */
template <typename ItemT>
static inline void RefundItemCoins(BTLUNIT* unit, const ItemT& item) {
    if (unit->m_BadgeCoinModoru == 0) {
        return;
    }
    f32 base = sac::GetParam("BADGE_CASHBACK_RATE_BASE");
    f32 rate = sac::GetParam("BADGE_CASHBACK_RATE");
    f32 cashback =
        static_cast<f32>(static_cast<s32>(base)) + rate * static_cast<f32>(static_cast<u32>(unit->m_BadgeCoinModoru));
    f32 price = wld::fld::data::GetItemData(ItemCStr(item))->tradePrice;
    s32 coins = static_cast<s32>((cashback * price) / 100.0f);
    if (coins > 0) {
        s16 coin = pouch::g_PouchData->coin;
        if (coin == pouch::COIN_MAX) {
            pouch::g_CoinOverflow = true;
        }
        s16 sum = coin + static_cast<s16>(coins);
        pouch::g_PouchData->coin = std::min<s16>(std::max<s16>(sum, 0), pouch::COIN_MAX);
    }
}

/** An enemy gives up the item it held, which the battle set forgets too. */
static inline void DropPossessionItem(BTLUNIT* unit) {
    unit->m_HeldItem = unit->m_PossessionItem;
    if (unit->m_PartyNumber >= 0) {
        g_BattleWork->m_FieldBattleInfo->m_SetData->m_PossessionItemSub[unit->m_PartyNumber] = unit->m_HeldItem;
    }
    unit->m_PossessionItem = "ITEM_NULL";
}

// Sets the item a player unit will use aside (in the first free one of the battle's reserved
// items, unless it is there already; the pouch gives it up at the end of the battle) and pays the
// Refund badges' coins for it. An enemy gives up its item only for a Life Shroom.
// FAKE: disable_tail_calls: the last call is a normal call in main.
__attribute__((disable_tail_calls)) static void ConsumeItemReserve(s32 id, const as::string& item_id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if ((unit->m_KindId == UNITKIND_PARTY) | (unit->m_KindId == UNITKIND_MARIO)) {
            if (wld::fld::data::GetItemData(item_id.c_str())->consumable) {
                s32 free_idx = -1;
                for (s32 i = 0; i < 4; i++) {
                    if (g_BattleWork->m_ReserveItems[i] == item_id.c_str()) {
                        break;
                    }
                    if (g_BattleWork->m_ReserveItems[i] == "ITEM_NULL") {
                        free_idx = i;
                        break;
                    }
                }
                if (free_idx >= 0) {
                    g_BattleWork->m_ReserveItems[free_idx] = item_id.c_str();
                }
            }
            RefundItemCoins(unit, item_id);
        } else {
            const char* item = wld::fld::data::GetItemData(unit->m_PossessionItem.c_str())->id;
            if (strcmp(item, "ITEM_USE_KINKYUU_KINOKO") == 0) {
                DropPossessionItem(unit);
            }
        }
    }
    as::Context::current()->done();
}

// Uses up the item the unit used: a player unit's leaves the pouch (and the Refund badges give
// coins back for it); an enemy gives up the item it held.
// FAKE: disable_tail_calls stands for the item search's hash escaping in main (its search is not
// known to keep the address there), so the closing done() is not a tail call. The `|` keeps the two
// kind tests one condition, as main tests them with one masked compare.
__attribute__((disable_tail_calls)) static void ConsumeItem(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if ((unit->m_KindId == UNITKIND_PARTY) | (unit->m_KindId == UNITKIND_MARIO)) {
            CommandWork* command = g_BattleWork->m_Command;
            CommandWeapon& weapon = command->m_Weapons[command->m_ItemCursor.m_Index];
            s32 slot = weapon.m_ItemIndex;
            const char* item = weapon.m_ItemId;
            if (wld::fld::data::GetItemData(item)->consumable) {
                pouch::g_PouchData->removeItemIndex(item, slot);
            }
            RefundItemCoins(unit, item);
        } else {
            DropPossessionItem(unit);
        }
    }
    as::Context::current()->done();
}
/** An item drawn from the unit's item list by weight, "ITEM_NULL" when it has none. */
static as::string PickupItem(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string item("ITEM_NULL");
    if (unit != nullptr && unit->m_ItemList != nullptr) {
        const UnitItemEntry* list = unit->m_ItemList;
        s32 total = 0;
        for (const UnitItemEntry* e = list; e->m_Rate > 0 || strcmp(e->m_Item, "ITEM_NULL") != 0; e++) {
            total += e->m_Rate;
        }
        if (total <= 0) {
            // No entry has a rate: the item stays ITEM_NULL.
        } else {
            s32 pick = math::Randi(0, total - 1);
            for (const UnitItemEntry* e = list;; e++) {
                pick -= e->m_Rate;
                if (pick < 0) {
                    item = e->m_Item;
                    break;
                }
            }
        }
    }
    as::Context::current()->done();
    return item;
}
/**
 * The badges of Mario (his own and the item badges, bit 1) or of the partner (bit 2, the _P badges); other
 * units take only the shared ones.
 */
static void EquipItem(s32 id, const as::string& item_no) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        u32 flags = unit->m_KindId == UNITKIND_MARIO ? 3 : (unit->m_KindId == UNITKIND_PARTY ? 5 : 1);
        unit->equipItems(flags, item_no.c_str(), false);
    }
    as::Context::current()->done();
}

/** Takes the badge `item_no` off a unit. */
static void UnEquipItem(s32 id, const as::string& item_no) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        u32 flags = unit->m_KindId == UNITKIND_MARIO ? 2 : (unit->m_KindId == UNITKIND_PARTY ? 4 : 0);
        unit->unequipItem(flags, item_no.c_str());
    }
    as::Context::current()->done();
}

/** The event of the item the unit uses this turn, "" for none. */
static as::string EnemyItemUseCheck(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::string event("");
    if (unit != nullptr) {
        EnemyItemEvent check = BattleEnemyUseItemCheck(unit);
        // The string tag, which is also ENEMY_ITEM_EVENT_USE.
        if (check.m_Kind == UNITWORK_STRING) {
            event = check.m_Name;
        }
    }
    as::Context::current()->done();
    return event;
}
// EnemyItemUse's steps (the native's work): load the item's script, run its event, wait.
static const s32 ENEMY_ITEM_STEP_LOAD = 0;
static const s32 ENEMY_ITEM_STEP_RUN = 1;
static const s32 ENEMY_ITEM_STEP_WAIT = 2;

/** The weapon an enemy uses the item weapon `weapon` with: `enemy` (its "_E" variant) when there is one. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) data::WEAPON* FindEnemyItemWeapon(const as::string& enemy,
                                                                            const as::string& weapon) {
    data::WEAPON* found = data::g_WeaponTable.Find(enemy.c_str());
    if (found == nullptr) {
        found = data::g_WeaponTable.Find(weapon.c_str());
    }
    return found;
}

/** Keeps the script that was started for an item. */
// FAKE: `handle = from` written out, the pointer looked up from `from` (as::Handle::operator= is
// out of line and inlined only at link time): main drops the assignment's index test together with
// the get() after it on the path where the store through get() would be undefined.
static inline void AssignItemEvent(as::ContextHandle& handle, const as::ContextHandle& from) {
    handle.m_Serial = from.m_Serial;
    handle.m_Index = from.m_Index;
    handle.m_Ptr = from.get();
}

/**
 * An enemy uses the item weapon `weapon`: loads the weapon's item script, runs its attack event as the
 * unit's and waits for it to end.
 */
static void EnemyItemUse(s32 id, const as::string& weapon) {
    as::Context* context = as::Context::current();
    s32 index = wld::btl::BattleTransID(context, id);
    BTLUNIT* unit = (static_cast<u32>(index) < 64) ? wld::btl::g_BattleWork->m_Units[index] : nullptr;
    DropOwnedValue(context->m_NativeWork);
    context->m_NativeWork.m_Type = as::Variable::TYPE_INT;
    static as::ContextHandle s_ItemEvent;
    as::Context* current = as::Context::current();
    if (unit == nullptr) {
        current->done();
        return;
    }
    if (current->isFirstCall()) {
        context->m_NativeWork.m_Value.i = ENEMY_ITEM_STEP_LOAD;
    }
    switch (context->m_NativeWork.m_Value.i) {
    case ENEMY_ITEM_STEP_LOAD: {
        as::string enemy(weapon + "_E");
        data::WEAPON* data = FindEnemyItemWeapon(enemy, weapon);
        LoadItemScript(data->m_SubScript, data->m_SubScriptFunc);
        context->m_NativeWork.m_Value.i++;
    }
    // fall through
    case ENEMY_ITEM_STEP_RUN: {
        if (!g_ItemScript.get()->isLoaded()) {
            break;
        }
        as::string enemy(weapon + "_E");
        data::WEAPON* data = FindEnemyItemWeapon(enemy, weapon);
        AssignItemEvent(s_ItemEvent, RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                  "EnemyItemUse", data->m_AttackEvent, context->m_Priority));
        s_ItemEvent.get()->m_BattleUnitId = unit->m_Id;
        context->m_NativeWork.m_Value.i++;
    }
    // fall through
    case ENEMY_ITEM_STEP_WAIT:
        if (!IsEventBusy(s_ItemEvent)) {
            as::Context::current()->done();
            return;
        }
        break;
    default:
        break;
    }
    as::Context::current()->wait();
}
/** Plays the sound `flag` from the unit's body. */
static snd::VoiceHandle PlaySE(s32 id, const as::string& flag) {
    BTLUNIT* unit = GetUnit(id);
    snd::VoiceHandle handle;
    if (unit != nullptr) {
        const char* name = flag.c_str();
        handle = unit->getBodyParts()->playSe(name, 0.0f, 1.0f, 0.0f);
    }
    as::Context::current()->done();
    return handle;
}
/** Plays the sound `flag` at the unit itself. */
static snd::VoiceHandle PlaySEInside(s32 id, const as::string& flag) {
    BTLUNIT* unit = GetUnit(id);
    snd::VoiceHandle handle;
    if (unit != nullptr) {
        handle = unit->playSePos(flag.c_str(), 0.0f, 1.0f, 0.0f);
    }
    as::Context::current()->done();
    return handle;
}
/** Fades out the sound `flag` over `fade`. The unit makes no difference. */
static void StopSE(s32 id, const as::string& flag, f32 fade) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        snd::se::Stop(flag.c_str(), snd::Fade(fade));
    }
    as::Context::current()->done();
}
/**
 * Moves the unit to (ex, ey, ez) along half an ellipse on the XZ plane: its axis is the line from where it
 * started, `width` is its half-width across, and the angle along it runs from 0 to 180 degrees by the
 * interpolation `type` over `count` frames (or at the move speed).
 */
static void EllipseMovePosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count, f32 width, s32 type) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    if (unit != nullptr) {
        if (context->isFirstCall()) {
            unit->m_MoveFrame = count;
            unit->m_MoveMode = MOVEMODE_MOVE;
            math::Vec3 pos = unit->m_Position;
            SetKeep(unit->m_MoveStartPosition, pos.get_x(), pos.get_y(), pos.get_z());
            SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
            SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
            f32 dx = pos.get_x() - ex;
            f32 dy = pos.get_y() - ey;
            f32 dz = pos.get_z() - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            unit->m_MoveDistance = distance;
            f32 frame = unit->m_MoveFrame;
            if (frame == 0.0f) {
                frame = static_cast<s32>(distance / unit->m_MoveSpeed);
                unit->m_MoveFrame = frame;
            } else {
                unit->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            unit->m_MoveElapsed = 0.0f;
            unit->m_MoveAngle = 0.0f;
            if (ex - pos.get_x() > 0.0f) {
                unit->m_MoveDirection = 1;
            } else if (ex - pos.get_x() < 0.0f) {
                unit->m_MoveDirection = -1;
            }
        }
        const math::Vec3& start = unit->m_MoveStartPosition;
        const math::Vec3& end = unit->m_MoveTargetPosition;
        f32 dx = end.get_x() - start.get_x();
        f32 dz = end.get_z() - start.get_z();
        f32 cx = (end.get_x() + start.get_x()) * 0.5f;
        f32 cz = (end.get_z() + start.get_z()) * 0.5f;
        f32 half = std::sqrt(dx * dx + dz * dz) * 0.5f;
        f32 angle = wld::AngleABf(cx, cz, start.get_x(), start.get_z());
        f32 t = IntplSub(type, 180.0f, 0.0f, static_cast<s32>(unit->m_MoveElapsed), static_cast<s32>(unit->m_MoveFrame));
        f32 x = cx - (half * math::SinDeg(angle) * math::CosDeg(t) + math::CosDeg(angle) * width * math::SinDeg(t));
        f32 y = unit->m_MovePosition.get_y();
        f32 z = (cz + math::CosDeg(t) * (half * math::CosDeg(angle))) - math::SinDeg(angle) * width * math::SinDeg(t);
        unit->m_Position = math::Vec3(x, y, z);
        unit->m_MovePosition.set_x(x);
        unit->m_MovePosition.set_z(z);
        unit->m_MoveElapsed += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(unit->m_MoveElapsed) > static_cast<s32>(unit->m_MoveFrame)) {
            unit->m_Position = unit->m_MoveTargetPosition;
            as::Context::current()->done();
            return;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}
/**
 * Keeps the unit's jump going (its speeds as JumpPosition left them) until it falls to the ground: the
 * stage's floor, or the audience's area beyond the stage's depth.
 */
static void JumpContinue(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    if (unit == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        unit->m_MoveMode = MOVEMODE_MOVE;
        math::Vec3 pos = unit->m_Position;
        SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
    }
    // The inner loop is rotated (its test at the bottom); the outer test is the guard.
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speed = unit->m_JumpSpeed;
            unit->m_JumpSpeed = speed - t * unit->m_FallAccel;
            unit->m_MovePosition.set_y(unit->m_MovePosition.get_y() + speed);
            MovePos(t * unit->m_MoveSpeed, unit->m_MoveAngle, unit->m_MovePosition);
            step -= t;
            unit->m_Position = unit->m_MovePosition;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    StageData* stage = g_BattleWork->m_StageData;
    f32 ground = 0.0f;
    if (!(stage->m_Depth >= unit->m_MovePosition.get_z())) {
        ground = stage->m_AudienceAreaHeight;
    }
    if (unit->m_MovePosition.get_y() < ground) {
        unit->m_MovePosition.set_y(ground);
        unit->m_Position = math::Vec3(unit->m_MovePosition.get_x(), ground, unit->m_MovePosition.get_z());
        as::Context::current()->end(as::NATIVE_SUSPEND);
    } else {
        as::Context::current()->wait();
    }
}
/**
 * Moves the unit to (ex, ey, ez) in `count` frames (or at its move speed) along a fall: it starts with no
 * rise and speeds up downward to land at ey.
 */
static void FallPosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    if (unit == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        unit->m_MoveFrame = count;
        unit->m_MoveMode = MOVEMODE_MOVE;
        math::Vec3 pos = unit->m_Position;
        SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
        SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        unit->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        unit->m_MoveDistance = distance;
        if (dx > 0.0f) {
            unit->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            unit->m_MoveDirection = -1;
        }
        f32 dy = ey - pos.get_y();
        f32 frame = unit->m_MoveFrame;
        if (frame == 0.0f) {
            if (unit->m_MoveSpeed == 0.0f) {
                unit->m_MoveSpeed = 1.0f;
            }
            s32 frames = static_cast<s32>(distance / unit->m_MoveSpeed);
            frame = frames != 0 ? static_cast<f32>(frames) : 1.0f;
            unit->m_MoveFrame = frame;
        } else {
            unit->m_MoveSpeed = distance / frame;
        }
        unit->m_JumpSpeed = 0.0f;
        unit->m_FallAccel = (dy / frame) / (frame * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        f32 t = std::fmin(step, 1.0f);
        f32 speed = unit->m_JumpSpeed;
        unit->m_JumpSpeed = speed - t * unit->m_FallAccel;
        unit->m_MovePosition.set_y(unit->m_MovePosition.get_y() + speed);
        MovePos(t * unit->m_MoveSpeed, unit->m_MoveAngle, unit->m_MovePosition);
        unit->m_Position = unit->m_MovePosition;
        unit->m_MoveFrame -= t;
        if (unit->m_MoveFrame <= 0.0f) {
            break;
        }
        step -= t;
    }
    if (unit->m_MoveFrame <= 0.0f) {
        unit->m_Position = unit->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::current()->wait();
}
// DivePosition's `type` from this value on also stops the move on the ground.
static const s32 DIVE_TYPE_GROUND_STOP = 100;
/**
 * The phase of the dive's arc (degrees, 0 to 180) for `rest` units still to go; a zero distance counts as 1.
 */
static inline f32 DivePhase(BTLUNIT* unit, f32 rest) {
    if (unit->m_MoveDistance == 0.0f) {
        unit->m_MoveDistance = 1.0f;
    }
    return (1.0f - rest / unit->m_MoveDistance) * 180.0f;
}

/**
 * Moves the unit to (ex, ey, ez) in `count` frames (or at the move speed) by the interpolation `type`
 * (modulo 100), with an arc of height `mode` up (linetype 0) or across the line of the move (other
 * linetypes). The ground stops it unless the end is below it. `se_mode` is not read.
 */
static void DivePosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type, s32 linetype,
                         s32 se_mode) {
    BTLUNIT* unit = GetUnit(id);
    s32 intpl = type >= DIVE_TYPE_GROUND_STOP ? type - DIVE_TYPE_GROUND_STOP : type;
    as::Context* context = as::Context::current();
    if (unit != nullptr) {
        if (context->isFirstCall()) {
            unit->m_MoveFrame = count;
            unit->m_MoveMode = MOVEMODE_MOVE;
            math::Vec3 pos = unit->m_Position;
            SetKeep(unit->m_MoveStartPosition, pos.get_x(), pos.get_y(), pos.get_z());
            SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
            SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
            f32 dx = pos.get_x() - ex;
            f32 dy = pos.get_y() - ey;
            f32 dz = pos.get_z() - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            unit->m_MoveDistance = distance;
            f32 frame = unit->m_MoveFrame;
            if (frame == 0.0f) {
                frame = static_cast<s32>(distance / unit->m_MoveSpeed);
                unit->m_MoveFrame = frame;
            } else {
                unit->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            unit->m_MoveElapsed = 0.0f;
            unit->m_MoveAngle = 0.0f;
            s32 direction = 0;
            if (ex - pos.get_x() > 0.0f) {
                direction = 1;
            } else if (ex - pos.get_x() < 0.0f) {
                direction = -1;
            }
            if (direction != 0) {
                unit->m_MoveDirection = direction;
            }
        }
        const math::Vec3& start = unit->m_MoveStartPosition;
        unit->m_MovePosition.set_x(IntplSub(intpl, start.get_x(), unit->m_MoveTargetPosition.get_x(),
                                            static_cast<s32>(unit->m_MoveElapsed), static_cast<s32>(unit->m_MoveFrame)));
        unit->m_MovePosition.set_y(IntplSub(intpl, start.get_y(), unit->m_MoveTargetPosition.get_y(),
                                            static_cast<s32>(unit->m_MoveElapsed), static_cast<s32>(unit->m_MoveFrame)));
        unit->m_MovePosition.set_z(IntplSub(intpl, start.get_z(), unit->m_MoveTargetPosition.get_z(),
                                            static_cast<s32>(unit->m_MoveElapsed), static_cast<s32>(unit->m_MoveFrame)));
        math::Vec3 cur = unit->m_MovePosition;
        if (type >= DIVE_TYPE_GROUND_STOP) {
            f32 ground = GetFloorHeightAt(unit->m_MovePosition);
            if (cur.get_y() < ground) {
                unit->m_MoveElapsed = unit->m_MoveFrame;
                SetKeep(unit->m_MoveTargetPosition, cur.get_x(), ground, cur.get_z());
            }
        }
        unit->m_MoveElapsed += pouch::g_PouchData->fieldTimeStep;
        const math::Vec3& end = unit->m_MoveTargetPosition;
        if (static_cast<s32>(unit->m_MoveElapsed) > static_cast<s32>(unit->m_MoveFrame)) {
            f32 ground = GetFloorHeightAt(end);
            math::Vec3 pos = end;
            f32 end_y;
            if (ground <= ey) {
                // FAKE: keeps the branch; clang selects the height otherwise.
                FAKE_BARRIER();
                end_y = std::max(pos.get_y(), ground);
            } else {
                end_y = pos.get_y();
            }
            unit->m_Position = math::Vec3(pos.get_x(), end_y, pos.get_z());
            as::Context::current()->done();
            return;
        }
        // The arc: its height is the sine of how far along the move is (0 to 180 degrees).
        // FAKE: the barrier keeps the load of the target out of the test above (the arrival loads it too);
        // the assume keeps that load whole.
        FAKE_BARRIER();
        math::Vec3 target = end;
        FAKE_KEEP_VECTOR(target._v);
        f32 rx = target.get_x() - cur.get_x();
        f32 ry = target.get_y() - cur.get_y();
        f32 rz = target.get_z() - cur.get_z();
        f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));
        if (linetype != 0) {
            math::Vec3 line = end - start;
            // A move to the left counts as one to the front too (the part, model and item copies of
            // this function turn it round).
            bool front;
            if (line.get_x() > 0.0f) {
                front = true;
            } else if (line.get_x() < 0.0f) {
                front = true;
            } else {
                front = !(end.get_y() - start.get_y() < 0.0f);
            }
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 wave = math::SinDeg(DivePhase(unit, rest));
            f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
            f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
            f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
            if (!front) {
                angle += 180.0f;
            }
            f32 offsetX = 0.0f;
            f32 offsetY = 0.0f;
            if (mode != 0) {
                f32 cos = math::CosDeg(angle + 180.0f);
                f32 sin = math::SinDeg(angle);
                f32 waveX = wave * cos;
                f32 waveY = wave * sin;
                offsetY = waveY * static_cast<f32>(mode);
                offsetX = waveX * static_cast<f32>(mode);
            }
            // The ground holds the unit up unless the move ends below it.
            f32 x = unit->m_MovePosition.get_x();
            f32 z = unit->m_MovePosition.get_z();
            f32 y = GetHeightOnFloor(unit->m_MovePosition, offsetY, ey);
            unit->m_Position = math::Vec3(x + offsetX, y, z);
        } else {
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 offsetY = math::SinDeg(DivePhase(unit, rest));
            if (mode == 0) {
                offsetY = 0.0f;
            }
            if (mode < 0) {
                offsetY = -offsetY * static_cast<f32>(-mode);
            }
            if (mode >= 1) {
                offsetY = offsetY * static_cast<f32>(mode);
            }
            f32 x = unit->m_MovePosition.get_x();
            f32 z = unit->m_MovePosition.get_z();
            f32 y = GetHeightOnFloor(unit->m_MovePosition, offsetY, ey);
            unit->m_Position = math::Vec3(x, y, z);
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}
/** The x of the hit position of the part `p` of `unit` (as CalcHitPosition). */
static inline f32 GetHitX(BTLUNIT* unit, UNITPARTS* p) {
    f32 x;
    s32 dir = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    if (!(p->m_Attribute & PARTSATTR_Independence)) {
        BTLUNIT* owner = p->m_Unit;
        x = owner->m_Position.get_x() + p->m_OffsetPos.get_x() * static_cast<f32>(owner->m_FaceDirection);
    } else {
        x = p->m_Position.get_x();
    }
    return x + p->m_HitBaseOffset.get_x() * unit->m_StatusMg * static_cast<f32>(dir) +
           unit->m_StatusMg * p->m_HitOffset.get_x() * static_cast<f32>(dir);
}

// The weapon flags GetTakeoffPosition samples the targets with: the other side's units, or
// (for a confused unit) its own.
static const u32 TAKEOFF_TARGET_FLAGS =
    data::WEAPON_TARGET_FLAG_SINGLE | data::WEAPON_TARGET_FLAG_NO_SELF | data::WEAPON_TARGET_FLAG_SIDE_OTHER |
    data::WEAPON_TARGET_FLAG_NO_NPC;
static const u32 TAKEOFF_TARGET_FLAGS_CONFUSED =
    data::WEAPON_TARGET_FLAG_SINGLE | data::WEAPON_TARGET_FLAG_NO_SELF | data::WEAPON_TARGET_FLAG_SIDE_OWN |
    data::WEAPON_TARGET_FLAG_NO_NPC;
static const u32 TAKEOFF_ATTACK_FLAGS = data::WEAPON_ATTACK_FLAG_ONLY_FRONT | 0x10000;

/**
 * Where the unit takes off to jump at the part `t_parts` of `t_unit`: at the target's hit position (or the
 * nearest target's, when it is nearer), stepped back from it by the target's jump offset (a confused unit's
 * step is turned round).
 */
static void GetTakeoffPosition(s32 id, s32 t_unit, s32 t_parts, f32& x, f32& y, f32& z) {
    as::Context* context = as::Context::current();
    s32 index = BattleTransID(context, id);
    BTLUNIT* unit = g_BattleWork->getUnit(index);
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    if (unit != nullptr) {
        f32 from_x = unit->m_Position.get_x();
        u32 target_index = BattleTransID(context, t_unit);
        BTLUNIT* target = g_BattleWork->m_Units[target_index];
        UNITPARTS* tp = target->getParts(t_parts);
        x = unit->m_HomePosition.get_x();
        y = unit->m_HomePosition.get_y();
        z = unit->m_HomePosition.get_z();
        s32 dir = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
        if (!(tp->m_Attribute & PARTSATTR_Independence)) {
            BTLUNIT* owner = tp->m_Unit;
            f32 pos_x = owner->m_Position.get_x() + tp->m_OffsetPos.get_x() * static_cast<f32>(owner->m_FaceDirection);
            f32 pos_z = (owner->m_Position + tp->m_OffsetPos).get_z();
            x = pos_x;
            z = pos_z;
        } else {
            x = tp->m_Position.get_x();
            z = tp->m_Position.get_z();
        }
        x += tp->m_HitBaseOffset.get_x() * target->m_StatusMg * static_cast<f32>(dir);
        {
            math::Vec3 off = tp->m_HitBaseOffset;
            f32 mg = target->m_StatusMg;
            z += off.get_z() * mg;
        }
        x += tp->m_HitOffset.get_x() * target->m_StatusMg * static_cast<f32>(dir);
        {
            math::Vec3 off = tp->m_HitOffset;
            f32 mg = target->m_StatusMg;
            z += off.get_z() * mg;
        }

        WeaponTargetWork work;
        memset(&work, 0, sizeof(work));
        s32 belong = unit->m_Belong;
        if (belong == BTL_BELONG_MONSTER) {
            belong = BTL_BELONG_PLAYER;
        } else if (belong == BTL_BELONG_PLAYER) {
            belong = BTL_BELONG_MONSTER;
        }
        s32 face = g_BattleWork->m_Alliances[belong].m_FaceDirection;
        work.m_TargetFlags = TAKEOFF_TARGET_FLAGS;
        work.m_Weapon = nullptr;
        work.m_AttackUnitId = index;
        work.m_TargetBelong = belong;
        work.m_AttackFlags = TAKEOFF_ATTACK_FLAGS;
        work.m_Dir = static_cast<s8>(-face);
        u32 token = g_BattleWork->m_Units[static_cast<u32>(index)]->m_Token;
        if (token & UNITTOKEN_CONFUSE_ACT) {
            work.m_TargetFlags = TAKEOFF_TARGET_FLAGS_CONFUSED;
        }
        SamplingEnemy(&work);
        s32 near_unit;
        s32 near_parts;
        ChoiceSamplingEnemy(&work, data::WEAPON_CHOICE_FLAG_FRONT, &near_unit, &near_parts);
        if (work.m_TargetCount > 0) {
            near_unit = BattleTransID(context, near_unit);
            BTLUNIT* nearest = g_BattleWork->m_Units[static_cast<u32>(near_unit)];
            UNITPARTS* np = nearest->getParts(near_parts);
            f32 near_x = GetHitX(nearest, np);
            if (std::fabs(from_x - x) > std::fabs(from_x - near_x)) {
                x = near_x;
            }
            if (tp == np) {
                f32 jump = static_cast<f32>(tp->m_Data->m_JumpOffset) + 60.0f;
                // FAKE: an unused getHitPos call (defined in btlunit.cpp, so opaque until the
                // ThinLTO back end inlines it to nothing) keeps the pre-link GVN from forwarding x
                // into this arm, and the assume adds one memory-dependent instruction between the
                // face read and the x read, so Reassociate ranks x above `jump * face` and puts the
                // product on the left of the add as main does.
                (void)nearest->getHitPos(np);
                s32 face = g_BattleWork->m_Alliances[belong].m_FaceDirection;
                __builtin_assume(face != 0);
                if (token & UNITTOKEN_CONFUSE_ACT) {
                    x -= jump * static_cast<f32>(face);
                } else {
                    x += jump * static_cast<f32>(face);
                }
            } else {
                s32 face = g_BattleWork->m_Alliances[belong].m_FaceDirection;
                f32 a;
                f32 b;
                if (!(token & UNITTOKEN_CONFUSE_ACT)) {
                    a = static_cast<f32>(face * 30);
                    b = (static_cast<f32>(tp->m_Data->m_JumpOffset) + 30.0f) * static_cast<f32>(face);
                } else {
                    a = static_cast<f32>(face * -30);
                    b = -((static_cast<f32>(tp->m_Data->m_JumpOffset) + 30.0f) * static_cast<f32>(face));
                }
                f32 xa = x + a;
                f32 xb = x + b;
                if (std::fabs(from_x - xa) > std::fabs(from_x - xb)) {
                    x = xb;
                } else {
                    x = xa;
                }
            }
        } else {
            x += (static_cast<f32>(tp->m_Data->m_JumpOffset) + 60.0f) *
                        static_cast<f32>(g_BattleWork->m_Alliances[belong].m_FaceDirection);
        }
    }
    as::Context::current()->done();
}
// The model kind of a paper character (chr::Chr::m_ModelKind).
static const s32 MODEL_KIND_PAPER = 1;

/** Shows every paper object of the model in silhouette (the white back value at full). */
// FAKE: a separate helper taking the looked-up model: with the loop written after get() in one
// function, clang drops the lookup's null tests; main keeps them.
static void SetModelKage(wld::base::Model* base) {
    u32 current = base->m_CurrentObj;
    for (s32 i = 0; i < static_cast<s32>(base->m_Objs.size()); i++) {
        base->m_CurrentObj = i;
        if (base->m_Objs.empty()) {
            continue;
        }
        // A PeraChara by the node's type.
        wld::base::ModelUnit* unit = base->m_Objs[base->m_CurrentObj];
        const std::type_info* type = reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
        gfx::models::DefaultObj* obj = unit->obj;
        gfx::models::PeraChara* pera =
            *type == typeid(gfx::models::PeraChara) ? static_cast<gfx::models::PeraChara*>(obj) : nullptr;
        if (pera != nullptr && !pera->m_KeepsYFlipBits) {
            if (pera->m_UsesWhiteBackValue != true) {
                pera->m_FirstCalcFlags[2] = true;
            }
            pera->m_UsesWhiteBackValue = true;
            pera->m_WhiteBackValue = 1.0f;
        }
    }
    base->m_CurrentObj = current;
}

/** Shows the part's paper objects in silhouette. */
static inline void SetPartsKage(UNITPARTS* p) {
    Model* model = p->m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_ModelKind != MODEL_KIND_PAPER) {
        return;
    }
    SetModelKage(model->m_ModelLoads.m_Model.get());
}

/** Shows a unit's body as a shadow. */
static void SetKageMode(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr && unit->m_Parts != nullptr) {
        UNITPARTS* body = unit->findBodyParts();
        if (body != nullptr) {
            SetPartsKage(body);
        }
    }
    as::Context::current()->done();
}
/** Shows one part of a unit as a shadow. */
static void SetPartsKageMode(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            SetPartsKage(p);
        }
    }
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_BTLID_INVALID("btl::unit", "as_s32 BTLID_INVALID", &wld::btl::unit::BTLID_INVALID);
static as::RegisterGlobalProperty s_BTLID_SELF("btl::unit", "as_s32 BTLID_SELF", &wld::btl::unit::BTLID_SELF);
static as::RegisterGlobalProperty s_BTLID_MARIO("btl::unit", "as_s32 BTLID_MARIO", &wld::btl::unit::BTLID_MARIO);
static as::RegisterGlobalProperty s_BTLID_PARTY("btl::unit", "as_s32 BTLID_PARTY", &wld::btl::unit::BTLID_PARTY);
static as::RegisterGlobalProperty s_BTLID_SYSTEM("btl::unit", "as_s32 BTLID_SYSTEM", &wld::btl::unit::BTLID_SYSTEM);
static as::RegisterGlobalProperty s_BTLID_LECTURE("btl::unit", "as_s32 BTLID_LECTURE", &wld::btl::unit::BTLID_LECTURE);
static as::RegisterGlobalProperty s_UNITFLAG_HPDamageGaugeDisp("btl::unit", "as_s32 UNITFLAG_HPDamageGaugeDisp", &wld::btl::unit::UNITFLAG_HPDamageGaugeDisp);
static as::RegisterGlobalProperty s_UNITFLAG_ColorLvChange("btl::unit", "as_s32 UNITFLAG_ColorLvChange", &wld::btl::unit::UNITFLAG_ColorLvChange);
static as::RegisterGlobalProperty s_UNITFLAG_UnitKindChange("btl::unit", "as_s32 UNITFLAG_UnitKindChange", &wld::btl::unit::UNITFLAG_UnitKindChange);
static as::RegisterGlobalProperty s_UNITFLAG_NoPartyCharactor("btl::unit", "as_s32 UNITFLAG_NoPartyCharactor", &wld::btl::unit::UNITFLAG_NoPartyCharactor);
static as::RegisterGlobalProperty s_UNITFLAG_BattleEscapeDisable("btl::unit", "as_s32 UNITFLAG_BattleEscapeDisable", &wld::btl::unit::UNITFLAG_BattleEscapeDisable);
static as::RegisterGlobalProperty s_UNITFLAG_HideShadow("btl::unit", "as_s32 UNITFLAG_HideShadow", &wld::btl::unit::UNITFLAG_HideShadow);
static as::RegisterGlobalProperty s_UNITFLAG_DekaBounding("btl::unit", "as_s32 UNITFLAG_DekaBounding", &wld::btl::unit::UNITFLAG_DekaBounding);
static as::RegisterGlobalProperty s_UNITFLAG_Float("btl::unit", "as_s32 UNITFLAG_Float", &wld::btl::unit::UNITFLAG_Float);
static as::RegisterGlobalProperty s_UNITFLAG_FloatControl("btl::unit", "as_s32 UNITFLAG_FloatControl", &wld::btl::unit::UNITFLAG_FloatControl);
static as::RegisterGlobalProperty s_UNITFLAG_PaperCraft("btl::unit", "as_s32 UNITFLAG_PaperCraft", &wld::btl::unit::UNITFLAG_PaperCraft);
static as::RegisterGlobalProperty s_UNITFLAG_ItemForceDisp("btl::unit", "as_s32 UNITFLAG_ItemForceDisp", &wld::btl::unit::UNITFLAG_ItemForceDisp);
static as::RegisterGlobalProperty s_UNITFLAG_Act_ItemNoDisp("btl::unit", "as_s32 UNITFLAG_Act_ItemNoDisp", &wld::btl::unit::UNITFLAG_Act_ItemNoDisp);
static as::RegisterGlobalProperty s_UNITFLAG_Dead_ItemNoDisp("btl::unit", "as_s32 UNITFLAG_Dead_ItemNoDisp", &wld::btl::unit::UNITFLAG_Dead_ItemNoDisp);
static as::RegisterGlobalProperty s_UNITFLAG_NoOutFieldBySAC("btl::unit", "as_s32 UNITFLAG_NoOutFieldBySAC", &wld::btl::unit::UNITFLAG_NoOutFieldBySAC);
static as::RegisterGlobalProperty s_UNITFLAG_ItemStolen("btl::unit", "as_s32 UNITFLAG_ItemStolen", &wld::btl::unit::UNITFLAG_ItemStolen);
static as::RegisterGlobalProperty s_UNITFLAG_Broken("btl::unit", "as_s32 UNITFLAG_Broken", &wld::btl::unit::UNITFLAG_Broken);
static as::RegisterGlobalProperty s_UNITFLAG_DAMAGE_CANCEL_GUARD("btl::unit", "as_s32 UNITFLAG_DAMAGE_CANCEL_GUARD", &wld::btl::unit::UNITFLAG_DAMAGE_CANCEL_GUARD);
static as::RegisterGlobalProperty s_UNITFLAG_LONG_DAMAGE_MOTION("btl::unit", "as_s32 UNITFLAG_LONG_DAMAGE_MOTION", &wld::btl::unit::UNITFLAG_LONG_DAMAGE_MOTION);
static as::RegisterGlobalProperty s_UNITFLAG_PreDead("btl::unit", "as_s32 UNITFLAG_PreDead", &wld::btl::unit::UNITFLAG_PreDead);
static as::RegisterGlobalProperty s_UNITFLAG_Drain_Pose("btl::unit", "as_s32 UNITFLAG_Drain_Pose", &wld::btl::unit::UNITFLAG_Drain_Pose);
static as::RegisterGlobalProperty s_UNITTOKEN_DAMAGE("btl::unit", "as_s32 UNITTOKEN_DAMAGE", &wld::btl::unit::UNITTOKEN_DAMAGE);
static as::RegisterGlobalProperty s_UNITTOKEN_CHARGE_USED("btl::unit", "as_s32 UNITTOKEN_CHARGE_USED", &wld::btl::unit::UNITTOKEN_CHARGE_USED);
static as::RegisterGlobalProperty s_UNITTOKEN_CONFUSE_ACT("btl::unit", "as_s32 UNITTOKEN_CONFUSE_ACT", &wld::btl::unit::UNITTOKEN_CONFUSE_ACT);
static as::RegisterGlobalProperty s_UNITTOKEN_HAMMER_BLOW("btl::unit", "as_s32 UNITTOKEN_HAMMER_BLOW", &wld::btl::unit::UNITTOKEN_HAMMER_BLOW);
static as::RegisterGlobalProperty s_UNITTOKEN_HAMMER_BLOW_RETURN_READY("btl::unit", "as_s32 UNITTOKEN_HAMMER_BLOW_RETURN_READY", &wld::btl::unit::UNITTOKEN_HAMMER_BLOW_RETURN_READY);
static as::RegisterGlobalProperty s_UNITTOKEN_HAMMER_BLOW_FINISH("btl::unit", "as_s32 UNITTOKEN_HAMMER_BLOW_FINISH", &wld::btl::unit::UNITTOKEN_HAMMER_BLOW_FINISH);
static as::RegisterGlobalProperty s_UNITTOKEN_ACROBAT_ATTACK("btl::unit", "as_s32 UNITTOKEN_ACROBAT_ATTACK", &wld::btl::unit::UNITTOKEN_ACROBAT_ATTACK);
static as::RegisterGlobalProperty s_UNITTOKEN_ACT("btl::unit", "as_s32 UNITTOKEN_ACT", &wld::btl::unit::UNITTOKEN_ACT);
static as::RegisterGlobalProperty s_UNITTOKEN_HASTLE_ACT("btl::unit", "as_s32 UNITTOKEN_HASTLE_ACT", &wld::btl::unit::UNITTOKEN_HASTLE_ACT);
static as::RegisterGlobalProperty s_UNITTOKEN_CLEARTOKEN("btl::unit", "as_s32 UNITTOKEN_CLEARTOKEN", &wld::btl::unit::UNITTOKEN_CLEARTOKEN);
static as::RegisterGlobalProperty s_UNITATTR_NULL("btl::unit", "as_s32 UNITATTR_NULL", &wld::btl::unit::UNITATTR_NULL);
static as::RegisterGlobalProperty s_UNITATTR_MapObj("btl::unit", "as_s32 UNITATTR_MapObj", &wld::btl::unit::UNITATTR_MapObj);
static as::RegisterGlobalProperty s_UNITATTR_Ceil("btl::unit", "as_s32 UNITATTR_Ceil", &wld::btl::unit::UNITATTR_Ceil);
static as::RegisterGlobalProperty s_UNITATTR_Fly("btl::unit", "as_s32 UNITATTR_Fly", &wld::btl::unit::UNITATTR_Fly);
static as::RegisterGlobalProperty s_UNITATTR_Trans("btl::unit", "as_s32 UNITATTR_Trans", &wld::btl::unit::UNITATTR_Trans);
static as::RegisterGlobalProperty s_UNITATTR_Hide("btl::unit", "as_s32 UNITATTR_Hide", &wld::btl::unit::UNITATTR_Hide);
static as::RegisterGlobalProperty s_UNITATTR_KouraGuard("btl::unit", "as_s32 UNITATTR_KouraGuard", &wld::btl::unit::UNITATTR_KouraGuard);
static as::RegisterGlobalProperty s_UNITATTR_KouraGuardEnable("btl::unit", "as_s32 UNITATTR_KouraGuardEnable", &wld::btl::unit::UNITATTR_KouraGuardEnable);
static as::RegisterGlobalProperty s_UNITATTR_LimitSwitch("btl::unit", "as_s32 UNITATTR_LimitSwitch", &wld::btl::unit::UNITATTR_LimitSwitch);
static as::RegisterGlobalProperty s_UNITATTR_Dodge_Jump("btl::unit", "as_s32 UNITATTR_Dodge_Jump", &wld::btl::unit::UNITATTR_Dodge_Jump);
static as::RegisterGlobalProperty s_UNITATTR_Dodge_Hammer("btl::unit", "as_s32 UNITATTR_Dodge_Hammer", &wld::btl::unit::UNITATTR_Dodge_Hammer);
static as::RegisterGlobalProperty s_UNITATTR_Dodge_All("btl::unit", "as_s32 UNITATTR_Dodge_All", &wld::btl::unit::UNITATTR_Dodge_All);
static as::RegisterGlobalProperty s_UNITATTR_NoStatusEffect("btl::unit", "as_s32 UNITATTR_NoStatusEffect", &wld::btl::unit::UNITATTR_NoStatusEffect);
static as::RegisterGlobalProperty s_UNITATTR_DontBlow("btl::unit", "as_s32 UNITATTR_DontBlow", &wld::btl::unit::UNITATTR_DontBlow);
static as::RegisterGlobalProperty s_UNITATTR_Undead("btl::unit", "as_s32 UNITATTR_Undead", &wld::btl::unit::UNITATTR_Undead);
static as::RegisterGlobalProperty s_UNITATTR_Corpse("btl::unit", "as_s32 UNITATTR_Corpse", &wld::btl::unit::UNITATTR_Corpse);
static as::RegisterGlobalProperty s_UNITATTR_Leader("btl::unit", "as_s32 UNITATTR_Leader", &wld::btl::unit::UNITATTR_Leader);
static as::RegisterGlobalProperty s_UNITATTR_RealTime("btl::unit", "as_s32 UNITATTR_RealTime", &wld::btl::unit::UNITATTR_RealTime);
static as::RegisterGlobalProperty s_UNITATTR_HpFpTransDisable("btl::unit", "as_s32 UNITATTR_HpFpTransDisable", &wld::btl::unit::UNITATTR_HpFpTransDisable);
static as::RegisterGlobalProperty s_UNITATTR_NoSpin("btl::unit", "as_s32 UNITATTR_NoSpin", &wld::btl::unit::UNITATTR_NoSpin);
static as::RegisterGlobalProperty s_UNITATTR_NoDispDamage("btl::unit", "as_s32 UNITATTR_NoDispDamage", &wld::btl::unit::UNITATTR_NoDispDamage);
static as::RegisterGlobalProperty s_UNITATTR_DispOff("btl::unit", "as_s32 UNITATTR_DispOff", &wld::btl::unit::UNITATTR_DispOff);
static as::RegisterGlobalProperty s_UNITATTR_HPGaugeOff("btl::unit", "as_s32 UNITATTR_HPGaugeOff", &wld::btl::unit::UNITATTR_HPGaugeOff);
static as::RegisterGlobalProperty s_UNITATTR_LookCamera("btl::unit", "as_s32 UNITATTR_LookCamera", &wld::btl::unit::UNITATTR_LookCamera);
static as::RegisterGlobalProperty s_UNITATTR_Noncombatant("btl::unit", "as_s32 UNITATTR_Noncombatant", &wld::btl::unit::UNITATTR_Noncombatant);
static as::RegisterGlobalProperty s_UNITATTR_NoShadow("btl::unit", "as_s32 UNITATTR_NoShadow", &wld::btl::unit::UNITATTR_NoShadow);
static as::RegisterGlobalProperty s_UNITATTR_HPInfinity("btl::unit", "as_s32 UNITATTR_HPInfinity", &wld::btl::unit::UNITATTR_HPInfinity);
static as::RegisterGlobalProperty s_PARTSATTR_Body("btl::unit", "as_s32 PARTSATTR_Body", &wld::btl::unit::PARTSATTR_Body);
static as::RegisterGlobalProperty s_PARTSATTR_SecondBody("btl::unit", "as_s32 PARTSATTR_SecondBody", &wld::btl::unit::PARTSATTR_SecondBody);
static as::RegisterGlobalProperty s_PARTSATTR_BombDamageBody("btl::unit", "as_s32 PARTSATTR_BombDamageBody", &wld::btl::unit::PARTSATTR_BombDamageBody);
static as::RegisterGlobalProperty s_PARTSATTR_GuardBody("btl::unit", "as_s32 PARTSATTR_GuardBody", &wld::btl::unit::PARTSATTR_GuardBody);
static as::RegisterGlobalProperty s_PARTSATTR_AntiBombDamageBody("btl::unit", "as_s32 PARTSATTR_AntiBombDamageBody", &wld::btl::unit::PARTSATTR_AntiBombDamageBody);
static as::RegisterGlobalProperty s_PARTSATTR_Hole("btl::unit", "as_s32 PARTSATTR_Hole", &wld::btl::unit::PARTSATTR_Hole);
static as::RegisterGlobalProperty s_PARTSATTR_DfReviseUnitwork1("btl::unit", "as_s32 PARTSATTR_DfReviseUnitwork1", &wld::btl::unit::PARTSATTR_DfReviseUnitwork1);
static as::RegisterGlobalProperty s_PARTSATTR_Fire("btl::unit", "as_s32 PARTSATTR_Fire", &wld::btl::unit::PARTSATTR_Fire);
static as::RegisterGlobalProperty s_PARTSATTR_Ice("btl::unit", "as_s32 PARTSATTR_Ice", &wld::btl::unit::PARTSATTR_Ice);
static as::RegisterGlobalProperty s_PARTSATTR_Thunder("btl::unit", "as_s32 PARTSATTR_Thunder", &wld::btl::unit::PARTSATTR_Thunder);
static as::RegisterGlobalProperty s_PARTSATTR_Feather("btl::unit", "as_s32 PARTSATTR_Feather", &wld::btl::unit::PARTSATTR_Feather);
static as::RegisterGlobalProperty s_PARTSATTR_Turn("btl::unit", "as_s32 PARTSATTR_Turn", &wld::btl::unit::PARTSATTR_Turn);
static as::RegisterGlobalProperty s_PARTSATTR_Rock("btl::unit", "as_s32 PARTSATTR_Rock", &wld::btl::unit::PARTSATTR_Rock);
static as::RegisterGlobalProperty s_PARTSATTR_MirageBody("btl::unit", "as_s32 PARTSATTR_MirageBody", &wld::btl::unit::PARTSATTR_MirageBody);
static as::RegisterGlobalProperty s_PARTSATTR_DisablePaperAnim("btl::unit", "as_s32 PARTSATTR_DisablePaperAnim", &wld::btl::unit::PARTSATTR_DisablePaperAnim);
static as::RegisterGlobalProperty s_PARTSATTR_NoSelect("btl::unit", "as_s32 PARTSATTR_NoSelect", &wld::btl::unit::PARTSATTR_NoSelect);
static as::RegisterGlobalProperty s_PARTSATTR_MapObjScopeOff("btl::unit", "as_s32 PARTSATTR_MapObjScopeOff", &wld::btl::unit::PARTSATTR_MapObjScopeOff);
static as::RegisterGlobalProperty s_PARTSATTR_BodyScopeOff("btl::unit", "as_s32 PARTSATTR_BodyScopeOff", &wld::btl::unit::PARTSATTR_BodyScopeOff);
static as::RegisterGlobalProperty s_PARTSATTR_ResearchScopeOff("btl::unit", "as_s32 PARTSATTR_ResearchScopeOff", &wld::btl::unit::PARTSATTR_ResearchScopeOff);
static as::RegisterGlobalProperty s_PARTSATTR_BootsScopeOff("btl::unit", "as_s32 PARTSATTR_BootsScopeOff", &wld::btl::unit::PARTSATTR_BootsScopeOff);
static as::RegisterGlobalProperty s_PARTSATTR_HammerScopeOff("btl::unit", "as_s32 PARTSATTR_HammerScopeOff", &wld::btl::unit::PARTSATTR_HammerScopeOff);
static as::RegisterGlobalProperty s_PARTSATTR_HighPosition("btl::unit", "as_s32 PARTSATTR_HighPosition", &wld::btl::unit::PARTSATTR_HighPosition);
static as::RegisterGlobalProperty s_PARTSATTR_HPInfinity("btl::unit", "as_s32 PARTSATTR_HPInfinity", &wld::btl::unit::PARTSATTR_HPInfinity);
static as::RegisterGlobalProperty s_PARTSATTR_DispOff("btl::unit", "as_s32 PARTSATTR_DispOff", &wld::btl::unit::PARTSATTR_DispOff);
static as::RegisterGlobalProperty s_PARTSATTR_ShadowOff("btl::unit", "as_s32 PARTSATTR_ShadowOff", &wld::btl::unit::PARTSATTR_ShadowOff);
static as::RegisterGlobalProperty s_PARTSATTR_BlurOn("btl::unit", "as_s32 PARTSATTR_BlurOn", &wld::btl::unit::PARTSATTR_BlurOn);
static as::RegisterGlobalProperty s_PARTSATTR_ScaleIndependence("btl::unit", "as_s32 PARTSATTR_ScaleIndependence", &wld::btl::unit::PARTSATTR_ScaleIndependence);
static as::RegisterGlobalProperty s_PARTSATTR_Independence("btl::unit", "as_s32 PARTSATTR_Independence", &wld::btl::unit::PARTSATTR_Independence);
static as::RegisterGlobalProperty s_PARTSATTR_Invincible("btl::unit", "as_s32 PARTSATTR_Invincible", &wld::btl::unit::PARTSATTR_Invincible);
static as::RegisterGlobalProperty s_PARTSATTR_Immunity("btl::unit", "as_s32 PARTSATTR_Immunity", &wld::btl::unit::PARTSATTR_Immunity);
static as::RegisterGlobalProperty s_PARTSATTR_Allergy("btl::unit", "as_s32 PARTSATTR_Allergy", &wld::btl::unit::PARTSATTR_Allergy);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_NULL("btl::unit", "as_s32 PARTSATTRCOUNTER_NULL", &wld::btl::unit::PARTSATTRCOUNTER_NULL);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_ThornHead("btl::unit", "as_s32 PARTSATTRCOUNTER_ThornHead", &wld::btl::unit::PARTSATTRCOUNTER_ThornHead);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_ThornFront("btl::unit", "as_s32 PARTSATTRCOUNTER_ThornFront", &wld::btl::unit::PARTSATTRCOUNTER_ThornFront);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_ThornSide("btl::unit", "as_s32 PARTSATTRCOUNTER_ThornSide", &wld::btl::unit::PARTSATTRCOUNTER_ThornSide);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Fire("btl::unit", "as_s32 PARTSATTRCOUNTER_Fire", &wld::btl::unit::PARTSATTRCOUNTER_Fire);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Spread_Fire("btl::unit", "as_s32 PARTSATTRCOUNTER_Spread_Fire", &wld::btl::unit::PARTSATTRCOUNTER_Spread_Fire);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Ice("btl::unit", "as_s32 PARTSATTRCOUNTER_Ice", &wld::btl::unit::PARTSATTRCOUNTER_Ice);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Spread_Ice("btl::unit", "as_s32 PARTSATTRCOUNTER_Spread_Ice", &wld::btl::unit::PARTSATTRCOUNTER_Spread_Ice);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Poison("btl::unit", "as_s32 PARTSATTRCOUNTER_Poison", &wld::btl::unit::PARTSATTRCOUNTER_Poison);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Spread_Poison("btl::unit", "as_s32 PARTSATTRCOUNTER_Spread_Poison", &wld::btl::unit::PARTSATTRCOUNTER_Spread_Poison);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Thunder("btl::unit", "as_s32 PARTSATTRCOUNTER_Thunder", &wld::btl::unit::PARTSATTRCOUNTER_Thunder);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Spread_Thunder("btl::unit", "as_s32 PARTSATTRCOUNTER_Spread_Thunder", &wld::btl::unit::PARTSATTRCOUNTER_Spread_Thunder);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Mine("btl::unit", "as_s32 PARTSATTRCOUNTER_Mine", &wld::btl::unit::PARTSATTRCOUNTER_Mine);
static as::RegisterGlobalProperty s_PARTSATTRCOUNTER_Bomb("btl::unit", "as_s32 PARTSATTRCOUNTER_Bomb", &wld::btl::unit::PARTSATTRCOUNTER_Bomb);
static as::RegisterGlobalProperty s_BTL_BELONG_PLAYER("btl::unit", "const as_s32 BTL_BELONG_PLAYER", &wld::btl::unit::BTL_BELONG_PLAYER);
static as::RegisterGlobalProperty s_BTL_BELONG_MONSTER("btl::unit", "const as_s32 BTL_BELONG_MONSTER", &wld::btl::unit::BTL_BELONG_MONSTER);
static as::RegisterGlobalProperty s_BTL_BELONG_NEUTRAL("btl::unit", "const as_s32 BTL_BELONG_NEUTRAL", &wld::btl::unit::BTL_BELONG_NEUTRAL);
static as::RegisterGlobalProperty s_SWALLOWATTR_NONE("btl::unit", "as_s32 SWALLOWATTR_NONE", &wld::btl::unit::SWALLOWATTR_NONE);
static as::RegisterGlobalProperty s_SWALLOWATTR_INVOLVED("btl::unit", "as_s32 SWALLOWATTR_INVOLVED", &wld::btl::unit::SWALLOWATTR_INVOLVED);
static as::RegisterGlobalProperty s_SWALLOWATTR_EXPLOSION("btl::unit", "as_s32 SWALLOWATTR_EXPLOSION", &wld::btl::unit::SWALLOWATTR_EXPLOSION);
static as::RegisterGlobalProperty s_SWALLOWATTR_FUEL("btl::unit", "as_s32 SWALLOWATTR_FUEL", &wld::btl::unit::SWALLOWATTR_FUEL);
static as::RegisterGlobalProperty s_SWALLOWATTR_SAMBO_BODY("btl::unit", "as_s32 SWALLOWATTR_SAMBO_BODY", &wld::btl::unit::SWALLOWATTR_SAMBO_BODY);
static as::RegisterGlobalProperty s_STATUSFLAG_TURN("btl::unit", "as_s32 STATUSFLAG_TURN", &wld::btl::unit::STATUSFLAG_TURN);
static as::RegisterGlobalProperty s_STATUSFLAG_PINCH("btl::unit", "as_s32 STATUSFLAG_PINCH", &wld::btl::unit::STATUSFLAG_PINCH);
static as::RegisterGlobalProperty s_STATUSFLAG_DANGER("btl::unit", "as_s32 STATUSFLAG_DANGER", &wld::btl::unit::STATUSFLAG_DANGER);
static as::RegisterGlobalProperty s_STATUSFLAG_DEFEND("btl::unit", "as_s32 STATUSFLAG_DEFEND", &wld::btl::unit::STATUSFLAG_DEFEND);
static as::RegisterGlobalProperty s_STATUSFLAG_HUSTLE("btl::unit", "as_s32 STATUSFLAG_HUSTLE", &wld::btl::unit::STATUSFLAG_HUSTLE);
static as::RegisterGlobalProperty s_HPGAUGEFLAG_LAST_ATTACK("btl::unit", "as_s32 HPGAUGEFLAG_LAST_ATTACK", &wld::btl::unit::HPGAUGEFLAG_LAST_ATTACK);
static as::RegisterGlobalProperty s_MARIO_DEF_POS_X("btl::unit", "as_f32 MARIO_DEF_POS_X", &wld::btl::unit::MARIO_DEF_POS_X);
static as::RegisterGlobalProperty s_MARIO_DEF_POS_Y("btl::unit", "as_f32 MARIO_DEF_POS_Y", &wld::btl::unit::MARIO_DEF_POS_Y);
static as::RegisterGlobalProperty s_MARIO_DEF_POS_Z("btl::unit", "as_f32 MARIO_DEF_POS_Z", &wld::btl::unit::MARIO_DEF_POS_Z);
static as::RegisterGlobalProperty s_PARTY_DEF_POS_X("btl::unit", "as_f32 PARTY_DEF_POS_X", &wld::btl::unit::PARTY_DEF_POS_X);
static as::RegisterGlobalProperty s_PARTY_DEF_POS_Y("btl::unit", "as_f32 PARTY_DEF_POS_Y", &wld::btl::unit::PARTY_DEF_POS_Y);
static as::RegisterGlobalProperty s_PARTY_DEF_POS_Z("btl::unit", "as_f32 PARTY_DEF_POS_Z", &wld::btl::unit::PARTY_DEF_POS_Z);
static as::RegisterGlobalProperty s_PARTS_BLUR_MAX("btl::unit", "as_s32 PARTS_BLUR_MAX", &wld::btl::unit::PARTS_BLUR_MAX);
static as::RegisterGlobalFunction s_SetSaveUnitAction("btl::unit", asFUNCTION(SetSaveUnitAction), "void SetSaveUnitAction(as_s32 id)");
static as::RegisterGlobalFunction s_DebugAddAttackKind("btl::unit", asFUNCTION(DebugAddAttackKind), "void DebugAddAttackKind(as_s32 id, const string& kind)");
static as::RegisterGlobalFunction s_DebugGetSelectAttackKind("btl::unit", asFUNCTION(DebugGetSelectAttackKind), "string DebugGetSelectAttackKind(as_s32 id)");
static as::RegisterGlobalFunction s_StatusChangeInfoResetAnnouce("btl::unit", asFUNCTION(StatusChangeInfoResetAnnouce), "void StatusChangeInfoResetAnnouce(as_s32 id, int status)");
static as::RegisterGlobalFunction s_SetSoundSignalAddName("btl::unit", asFUNCTION(SetSoundSignalAddName), "void SetSoundSignalAddName(as_s32 id, const string& name)");
static as::RegisterGlobalFunction s_GetRenzokuJumpCountMax("btl::unit", asFUNCTION(GetRenzokuJumpCountMax), "int GetRenzokuJumpCountMax(as_s32 id, int now_count)");
static as::RegisterGlobalFunction s__add_star_point_disp_offset("btl::unit", asFUNCTION(_add_star_point_disp_offset), "void _add_star_point_disp_offset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Show("btl::unit", asFUNCTION(Show), "void Show(as_s32 id)");
static as::RegisterGlobalFunction s_Hide("btl::unit", asFUNCTION(Hide), "void Hide(as_s32 id)");
static as::RegisterGlobalFunction s_GetUnitId("btl::unit", asFUNCTION(GetUnitId), "as_s32 GetUnitId(as_s32 id)");
static as::RegisterGlobalFunction s_GetUnitKind("btl::unit", asFUNCTION(GetUnitKind), "string GetUnitKind(as_s32 id)");
static as::RegisterGlobalFunction s_GetUnitKindBase("btl::unit", asFUNCTION(GetUnitKindBase), "string GetUnitKindBase(as_s32 id)");
static as::RegisterGlobalFunction s_SetUnitKindMonosiri("btl::unit", asFUNCTION(SetUnitKindMonosiri), "void SetUnitKindMonosiri(as_s32 id, const string& kind)");
static as::RegisterGlobalFunction s_GetUnitKindId("btl::unit", asFUNCTION(GetUnitKindId), "as_s32 GetUnitKindId(as_s32 id)");
static as::RegisterGlobalFunction s_GetPartnerId("btl::unit", asFUNCTION(GetPartnerId), "as_s32 GetPartnerId(as_s32 id)");
static as::RegisterGlobalFunction s_GetMarioId("btl::unit", asFUNCTION(GetMarioId), "as_s32 GetMarioId(as_s32 id)");
static as::RegisterGlobalFunction s_GetPartyId("btl::unit", asFUNCTION(GetPartyId), "as_s32 GetPartyId(as_s32 id)");
static as::RegisterGlobalFunction s_SetRank("btl::unit", asFUNCTION(SetRank), "void SetRank(as_s32 id, as_s32 rank)");
static as::RegisterGlobalFunction s_GetRank("btl::unit", asFUNCTION(GetRank), "as_s32 GetRank(as_s32 id)");
static as::RegisterGlobalFunction s_SetGuard("btl::unit", asFUNCTION(SetGuard), "void SetGuard(as_s32 id, as_s32 target)");
static as::RegisterGlobalFunction s_GetProtectId("btl::unit", asFUNCTION(GetProtectId), "as_s32 GetProtectId(as_s32 id)");
static as::RegisterGlobalFunction s_GetGuardKouraId("btl::unit", asFUNCTION(GetGuardKouraId), "as_s32 GetGuardKouraId(as_s32 id)");
static as::RegisterGlobalFunction s_GetBodyId("btl::unit", asFUNCTION(GetBodyId), "as_s32 GetBodyId(as_s32 id)");
static as::RegisterGlobalFunction s_CheckUnitFlag("btl::unit", asFUNCTION(CheckUnitFlag), "bool CheckUnitFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OnUnitFlag("btl::unit", asFUNCTION(OnUnitFlag), "void OnUnitFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OffUnitFlag("btl::unit", asFUNCTION(OffUnitFlag), "void OffUnitFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_AfterReactionEntry("btl::unit", asFUNCTION(AfterReactionEntry), "void AfterReactionEntry(as_s32 id, as_s32 dataindex)");
static as::RegisterGlobalFunction s_CheckToken("btl::unit", asFUNCTION(CheckToken), "bool CheckToken(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OnToken("btl::unit", asFUNCTION(OnToken), "void OnToken(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OffToken("btl::unit", asFUNCTION(OffToken), "void OffToken(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_CheckAttribute("btl::unit", asFUNCTION(CheckAttribute), "bool CheckAttribute(as_s32 id, as_s32 attr)");
static as::RegisterGlobalFunction s_OnAttribute("btl::unit", asFUNCTION(OnAttribute), "void OnAttribute(as_s32 id, as_s32 attr)");
static as::RegisterGlobalFunction s_OffAttribute("btl::unit", asFUNCTION(OffAttribute), "void OffAttribute(as_s32 id, as_s32 attr)");
static as::RegisterGlobalFunction s_ChangeDataTable("btl::unit", asFUNCTION(ChangeDataTable), "void ChangeDataTable(as_s32 id, const string& table)");
static as::RegisterGlobalFunction s_ChangeRegist("btl::unit", asFUNCTION(ChangeRegist), "void ChangeRegist(as_s32 id, const string& regist)");
static as::RegisterGlobalFunction s_ReplaceParts("btl::unit", asFUNCTION(ReplaceParts), "void ReplaceParts(as_s32 id, as_s32 old_parts, const string& new_data, as_s32 new_parts)");
static as::RegisterGlobalFunction s_ChangeKind("btl::unit", asFUNCTION(ChangeKind), "void ChangeKind(as_s32 id, const string& kind)");
static as::RegisterGlobalFunction s_ChangeKindId("btl::unit", asFUNCTION(ChangeKindId), "void ChangeKindId(as_s32 id, as_s32 kind)");
static as::RegisterGlobalFunction s_GetHP("btl::unit", asFUNCTION(GetHP), "as_s32 GetHP(as_s32 id)");
static as::RegisterGlobalFunction s_GetFP("btl::unit", asFUNCTION(GetFP), "as_s32 GetFP(as_s32 id)");
static as::RegisterGlobalFunction s_GetMaxHP("btl::unit", asFUNCTION(GetMaxHP), "as_s32 GetMaxHP(as_s32 id)");
static as::RegisterGlobalFunction s_GetMaxFP("btl::unit", asFUNCTION(GetMaxFP), "as_s32 GetMaxFP(as_s32 id)");
static as::RegisterGlobalFunction s_SetHP("btl::unit", asFUNCTION(SetHP), "void SetHP(as_s32 id, as_s32 hp)");
static as::RegisterGlobalFunction s_SetFP("btl::unit", asFUNCTION(SetFP), "void SetFP(as_s32 id, as_s32 fp)");
static as::RegisterGlobalFunction s_SetMaxHP("btl::unit", asFUNCTION(SetMaxHP), "void SetMaxHP(as_s32 id, as_s32 hp)");
static as::RegisterGlobalFunction s_SetMaxFP("btl::unit", asFUNCTION(SetMaxFP), "void SetMaxFP(as_s32 id, as_s32 fp)");
static as::RegisterGlobalFunction s_GetDamagePartsId("btl::unit", asFUNCTION(GetDamagePartsId), "as_s32 GetDamagePartsId(as_s32 id)");
static as::RegisterGlobalFunction s_GetHpDamage("btl::unit", asFUNCTION(GetHpDamage), "as_s32 GetHpDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetTotalHpDamage("btl::unit", asFUNCTION(GetTotalHpDamage), "as_s32 GetTotalHpDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetFpDamage("btl::unit", asFUNCTION(GetFpDamage), "as_s32 GetFpDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetTotalFpDamage("btl::unit", asFUNCTION(GetTotalFpDamage), "as_s32 GetTotalFpDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetFpRealDamage("btl::unit", asFUNCTION(GetFpRealDamage), "as_s32 GetFpRealDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetTotalFpRealDamage("btl::unit", asFUNCTION(GetTotalFpRealDamage), "as_s32 GetTotalFpRealDamage(as_s32 id)");
static as::RegisterGlobalFunction s_RecoverHP("btl::unit", asFUNCTION(RecoverHP), "void RecoverHP(as_s32 id, as_s32 hp)");
static as::RegisterGlobalFunction s_RecoverFP("btl::unit", asFUNCTION(RecoverFP), "void RecoverFP(as_s32 id, as_s32 fp)");
static as::RegisterGlobalFunction s__get_heart_suitoru_point("btl::unit", asFUNCTION(_get_heart_suitoru_point), "as_s32 _get_heart_suitoru_point(as_s32 id)");
static as::RegisterGlobalFunction s__get_flower_suitoru_point("btl::unit", asFUNCTION(_get_flower_suitoru_point), "as_s32 _get_flower_suitoru_point(as_s32 id)");
static as::RegisterGlobalFunction s_GetCoin("btl::unit", asFUNCTION(GetCoin), "as_s32 GetCoin(as_s32 id)");
static as::RegisterGlobalFunction s_GetExp("btl::unit", asFUNCTION(GetExp), "as_s32 GetExp(as_s32 id)");
static as::RegisterGlobalFunction s_GetBackItem("btl::unit", asFUNCTION(GetBackItem), "string GetBackItem(as_s32 id)");
static as::RegisterGlobalFunction s_GetACPossibility("btl::unit", asFUNCTION(GetACPossibility), "bool GetACPossibility(as_s32 id)");
static as::RegisterGlobalFunction s_GetWidth("btl::unit", asFUNCTION(GetWidth), "as_f32 GetWidth(as_s32 id)");
static as::RegisterGlobalFunction s_GetHeight("btl::unit", asFUNCTION(GetHeight), "as_f32 GetHeight(as_s32 id)");
static as::RegisterGlobalFunction s_SetWidth("btl::unit", asFUNCTION(SetWidth), "void SetWidth(as_s32 id, as_f32 width)");
static as::RegisterGlobalFunction s_SetHeight("btl::unit", asFUNCTION(SetHeight), "void SetHeight(as_s32 id, as_f32 height)");
static as::RegisterGlobalFunction s_CopyStatus("btl::unit", asFUNCTION(CopyStatus), "void CopyStatus(as_s32 srcId, as_s32 dstId)");
static as::RegisterGlobalFunction s_CopyDekaMiniStatus("btl::unit", asFUNCTION(CopyDekaMiniStatus), "void CopyDekaMiniStatus(as_s32 srcId, as_s32 dstId)");
static as::RegisterGlobalFunction s_GetStatusMg("btl::unit", asFUNCTION(GetStatusMg), "as_f32 GetStatusMg(as_s32 id)");
static as::RegisterGlobalFunction s_SetHPGaugeOffset("btl::unit", asFUNCTION(SetHPGaugeOffset), "void SetHPGaugeOffset(as_s32 id, as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_GetHPGaugeOffset("btl::unit", asFUNCTION(GetHPGaugeOffset), "void GetHPGaugeOffset(as_s32 id, as_f32& x, as_f32& y)");
static as::RegisterGlobalFunction s_GetUnitWork("btl::unit", asFUNCTION(GetUnitWork), "as::Variable GetUnitWork(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_GetUnitWorkInt("btl::unit", asFUNCTION(GetUnitWorkInt), "as_s32 GetUnitWorkInt(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWork("btl::unit", asFUNCTION(SetUnitWork), "void SetUnitWork(as_s32 id, as_s32 no, as_s32 val)");
static as::RegisterGlobalFunction s_AddUnitWork("btl::unit", asFUNCTION(AddUnitWork), "void AddUnitWork(as_s32 id, as_s32 no, as_s32 val)");
static as::RegisterGlobalFunction s_GetUnitWorkFloat("btl::unit", asFUNCTION(GetUnitWorkFloat), "as_f32 GetUnitWorkFloat(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkFloat("btl::unit", asFUNCTION(SetUnitWorkFloat), "void SetUnitWorkFloat(as_s32 id, as_s32 no, as_f32 val)");
static as::RegisterGlobalFunction s_AddUnitWorkFloat("btl::unit", asFUNCTION(AddUnitWorkFloat), "void AddUnitWorkFloat(as_s32 id, as_s32 no, as_f32 val)");
static as::RegisterGlobalFunction s_GetUnitWorkString("btl::unit", asFUNCTION(GetUnitWorkString), "string GetUnitWorkString(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkString("btl::unit", asFUNCTION(SetUnitWorkString), "void SetUnitWorkString(as_s32 id, as_s32 no, const string& val)");
static as::RegisterGlobalFunction s_GetUnitWorkVoiceHandle("btl::unit", asFUNCTION(GetUnitWorkVoiceHandle), "snd::VoiceHandle GetUnitWorkVoiceHandle(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkVoiceHandle("btl::unit", asFUNCTION(SetUnitWorkVoiceHandle), "void SetUnitWorkVoiceHandle(as_s32 id, as_s32 no, const snd::VoiceHandle& vh)");
static as::RegisterGlobalFunction s_GetUnitWorkItemHandle("btl::unit", asFUNCTION(GetUnitWorkItemHandle), "ItemHandle GetUnitWorkItemHandle(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkItemHandle("btl::unit", asFUNCTION(SetUnitWorkItemHandle), "void SetUnitWorkItemHandle(as_s32 id, as_s32 no, const ItemHandle& ih)");
static as::RegisterGlobalFunction s_GetUnitWorkEffectHandle("btl::unit", asFUNCTION(GetUnitWorkEffectHandle), "EffectHandle GetUnitWorkEffectHandle(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkEffectHandle("btl::unit", asFUNCTION(SetUnitWorkEffectHandle), "void SetUnitWorkEffectHandle(as_s32 id, as_s32 no, const EffectHandle& eh)");
static as::RegisterGlobalFunction s_GetUnitWorkEftHandle("btl::unit", asFUNCTION(GetUnitWorkEftHandle), "eft::Handle GetUnitWorkEftHandle(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkEftHandle("btl::unit", asFUNCTION(SetUnitWorkEftHandle), "void SetUnitWorkEftHandle(as_s32 id, as_s32 no, const eft::Handle& eh)");
static as::RegisterGlobalFunction s_GetUnitWorkVec3("btl::unit", asFUNCTION(GetUnitWorkVec3), "math::Vec3 GetUnitWorkVec3(as_s32 id, as_s32 no)");
static as::RegisterGlobalFunction s_SetUnitWorkVec3("btl::unit", asFUNCTION(SetUnitWorkVec3), "void SetUnitWorkVec3(as_s32 id, as_s32 no, const math::Vec3& val)");
static as::RegisterGlobalFunction s_GetOverTurnCount("btl::unit", asFUNCTION(GetOverTurnCount), "as_s32 GetOverTurnCount(as_s32 id)");
static as::RegisterGlobalFunction s_SetOverTurnCount("btl::unit", asFUNCTION(SetOverTurnCount), "void SetOverTurnCount(as_s32 id, as_s32 turn)");
static as::RegisterGlobalFunction s_AddOverTurnCount("btl::unit", asFUNCTION(AddOverTurnCount), "void AddOverTurnCount(as_s32 id, as_s32 turn)");
static as::RegisterGlobalFunction s_SetEventDamage("btl::unit", asFUNCTION(SetEventDamage), "void SetEventDamage(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventWait("btl::unit", asFUNCTION(SetEventWait), "void SetEventWait(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventEntry("btl::unit", asFUNCTION(SetEventEntry), "void SetEventEntry(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventPhase("btl::unit", asFUNCTION(SetEventPhase), "void SetEventPhase(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventUnisonPhase("btl::unit", asFUNCTION(SetEventUnisonPhase), "void SetEventUnisonPhase(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventAttack("btl::unit", asFUNCTION(SetEventAttack), "void SetEventAttack(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventConfusion("btl::unit", asFUNCTION(SetEventConfusion), "void SetEventConfusion(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventCeilFall("btl::unit", asFUNCTION(SetEventCeilFall), "void SetEventCeilFall(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_SetEventActEnd("btl::unit", asFUNCTION(SetEventActEnd), "void SetEventActEnd(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_StartWaitEvent("btl::unit", asFUNCTION(StartWaitEvent), "void StartWaitEvent(as_s32 id)");
static as::RegisterGlobalFunction s_StopWaitEvent("btl::unit", asFUNCTION(StopWaitEvent), "void StopWaitEvent(as_s32 id)");
static as::RegisterGlobalFunction s_CheckWaitEvent("btl::unit", asFUNCTION(CheckWaitEvent), "bool CheckWaitEvent(as_s32 id)");
static as::RegisterGlobalFunction s_StartWaitSubEvent("btl::unit", asFUNCTION(StartWaitSubEvent), "void StartWaitSubEvent(as_s32 id, const string& func)");
static as::RegisterGlobalFunction s_StopWaitSubEvent("btl::unit", asFUNCTION(StopWaitSubEvent), "void StopWaitSubEvent(as_s32 id)");
static as::RegisterGlobalFunction s_CheckWaitSubEvent("btl::unit", asFUNCTION(CheckWaitSubEvent), "bool CheckWaitSubEvent(as_s32 id)");
static as::RegisterGlobalFunction s_WaitWaitSubEvent("btl::unit", asFUNCTION(WaitWaitSubEvent), "void WaitWaitSubEvent(as_s32 id)");
static as::RegisterGlobalFunction s_WaitEntryEvent("btl::unit", asFUNCTION(WaitEntryEvent), "void WaitEntryEvent(as_s32 id)");
static as::RegisterGlobalFunction s_CheckEntryEvent("btl::unit", asFUNCTION(CheckEntryEvent), "bool CheckEntryEvent(as_s32 id)");
static as::RegisterGlobalFunction s_WaitAttackEnd("btl::unit", asFUNCTION(WaitAttackEnd), "void WaitAttackEnd(as_s32 id)");
static as::RegisterGlobalFunction s_CheckDamageEvent("btl::unit", asFUNCTION(CheckDamageEvent), "bool CheckDamageEvent(as_s32 id)");
static as::RegisterGlobalFunction s_WaitDamageEnd("btl::unit", asFUNCTION(WaitDamageEnd), "void WaitDamageEnd(as_s32 id)");
static as::RegisterGlobalFunction s_WaitAttackDamageEvent("btl::unit", asFUNCTION(WaitAttackDamageEvent), "void WaitAttackDamageEvent(as_s32 id)");
static as::RegisterGlobalFunction s_CheckAttackEvent("btl::unit", asFUNCTION(CheckAttackEvent), "bool CheckAttackEvent(as_s32 id)");
static as::RegisterGlobalFunction s_CheckGuardMotionEnable("btl::unit", asFUNCTION(CheckGuardMotionEnable), "bool CheckGuardMotionEnable(as_s32 id)");
static as::RegisterGlobalFunction s_HpGaugeFlagOn("btl::unit", asFUNCTION(HpGaugeFlagOn), "void HpGaugeFlagOn(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_HpGaugeFlagOff("btl::unit", asFUNCTION(HpGaugeFlagOff), "void HpGaugeFlagOff(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_SetWorldPosition("btl::unit", asFUNCTION(SetWorldPosition), "void SetWorldPosition(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetWorldPosition("btl::unit", asFUNCTION(GetWorldPosition), "void GetWorldPosition(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetPosition("btl::unit", asFUNCTION(GetPosition), "void GetPosition(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetPositionFloat("btl::unit", asFUNCTION(GetPositionFloat), "void GetPositionFloat(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPosition("btl::unit", asFUNCTION(SetPosition), "void SetPosition(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPosition("btl::unit", asFUNCTION(AddPosition), "void AddPosition(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPosOffsetFromPartsData("btl::unit", asFUNCTION(SetPosOffsetFromPartsData), "void SetPosOffsetFromPartsData(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_GetHomePosition("btl::unit", asFUNCTION(GetHomePosition), "void GetHomePosition(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetHomePosition("btl::unit", asFUNCTION(SetHomePosition), "void SetHomePosition(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddHomePosition("btl::unit", asFUNCTION(AddHomePosition), "void AddHomePosition(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetHitHomePosition("btl::unit", asFUNCTION(GetHitHomePosition), "void GetHitHomePosition(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetHitPosition("btl::unit", asFUNCTION(GetHitPosition), "void GetHitPosition(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetHitOffset("btl::unit", asFUNCTION(SetHitOffset), "void SetHitOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetHitCursorOffset("btl::unit", asFUNCTION(SetHitCursorOffset), "void SetHitCursorOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetHitOffsetFromPartsData("btl::unit", asFUNCTIONPR(SetHitOffsetFromPartsData, (s32, s32, const as::string&), void), "void SetHitOffsetFromPartsData(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_SetHitOffsetFromPartsData2("btl::unit", asFUNCTIONPR(SetHitOffsetFromPartsData, (s32, s32, const as::string&, s32), void), "void SetHitOffsetFromPartsData(as_s32 id, as_s32 parts, const string& name, as_s32 no)");
static as::RegisterGlobalFunction s_SetHitSortOffset("btl::unit", asFUNCTION(SetHitSortOffset), "void SetHitSortOffset(as_s32 id, as_s32 parts, as_s32 x)");
static as::RegisterGlobalFunction s_SetStatusEffectOffset("btl::unit", asFUNCTION(SetStatusEffectOffset), "void SetStatusEffectOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetSleepEffectOffset("btl::unit", asFUNCTION(SetSleepEffectOffset), "void SetSleepEffectOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetFreezeEffectOffset("btl::unit", asFUNCTION(SetFreezeEffectOffset), "void SetFreezeEffectOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetFreezeEffectScale("btl::unit", asFUNCTION(SetFreezeEffectScale), "void SetFreezeEffectScale(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetBiribiriEffectOffset("btl::unit", asFUNCTION(SetBiribiriEffectOffset), "void SetBiribiriEffectOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetConfuseBikkuriOffset("btl::unit", asFUNCTION(SetConfuseBikkuriOffset), "void SetConfuseBikkuriOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetConfuseBikkuriOffset("btl::unit", asFUNCTION(GetConfuseBikkuriOffset), "void GetConfuseBikkuriOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetJumpOffset("btl::unit", asFUNCTION(GetJumpOffset), "as_f32 GetJumpOffset(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetHammerOffset("btl::unit", asFUNCTION(GetHammerOffset), "as_f32 GetHammerOffset(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetBaseRotate("btl::unit", asFUNCTION(GetBaseRotate), "void GetBaseRotate(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetBaseRotate("btl::unit", asFUNCTION(SetBaseRotate), "void SetBaseRotate(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotate("btl::unit", asFUNCTION(GetRotate), "void GetRotate(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetRotate("btl::unit", asFUNCTION(SetRotate), "void SetRotate(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetRotX("btl::unit", asFUNCTION(SetRotX), "void SetRotX(as_s32 id, as_f32 x)");
static as::RegisterGlobalFunction s_SetRotY("btl::unit", asFUNCTION(SetRotY), "void SetRotY(as_s32 id, as_f32 y)");
static as::RegisterGlobalFunction s_SetRotZ("btl::unit", asFUNCTION(SetRotZ), "void SetRotZ(as_s32 id, as_f32 z)");
static as::RegisterGlobalFunction s_AddRotate("btl::unit", asFUNCTION(AddRotate), "void AddRotate(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotateOffset("btl::unit", asFUNCTION(GetRotateOffset), "void GetRotateOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetRotateOffset("btl::unit", asFUNCTION(SetRotateOffset), "void SetRotateOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddRotateOffset("btl::unit", asFUNCTION(AddRotateOffset), "void AddRotateOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetRotateOffsetFromCenterOffset("btl::unit", asFUNCTION(SetRotateOffsetFromCenterOffset), "void SetRotateOffsetFromCenterOffset(as_s32 id)");
static as::RegisterGlobalFunction s_SetRotateOffsetCenter("btl::unit", asFUNCTION(SetRotateOffsetCenter), "void SetRotateOffsetCenter(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetBaseScale("btl::unit", asFUNCTION(SetBaseScale), "void SetBaseScale(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetScale("btl::unit", asFUNCTION(GetScale), "void GetScale(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetScale("btl::unit", asFUNCTION(SetScale), "void SetScale(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddScale("btl::unit", asFUNCTION(AddScale), "void AddScale(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_RotDir("btl::unit", asFUNCTION(RotDir), "void RotDir(as_s32 id, as_f32 rot)");
static as::RegisterGlobalFunction s_SetRotDir("btl::unit", asFUNCTION(SetRotDir), "void SetRotDir(as_s32 id, as_f32 rot)");
static as::RegisterGlobalFunction s_GetRotDir("btl::unit", asFUNCTION(GetRotDir), "as_f32 GetRotDir(as_s32 id)");
static as::RegisterGlobalFunction s_ResetRotDir("btl::unit", asFUNCTION(ResetRotDir), "void ResetRotDir(as_s32 id)");
static as::RegisterGlobalFunction s_SetDispOffset("btl::unit", asFUNCTION(SetDispOffset), "void SetDispOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPositionItemOffset("btl::unit", asFUNCTION(GetPositionItemOffset), "void GetPositionItemOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPositionItemOffset("btl::unit", asFUNCTION(SetPositionItemOffset), "void SetPositionItemOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPositionItemBaseOffset("btl::unit", asFUNCTION(GetPositionItemBaseOffset), "void GetPositionItemBaseOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPositionItemBaseOffset("btl::unit", asFUNCTION(SetPositionItemBaseOffset), "void SetPositionItemBaseOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetKissHitOffset("btl::unit", asFUNCTION(SetKissHitOffset), "void SetKissHitOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetKissHitOffset("btl::unit", asFUNCTION(GetKissHitOffset), "void GetKissHitOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetCutBaseOffset("btl::unit", asFUNCTION(SetCutBaseOffset), "void SetCutBaseOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetCutWidth("btl::unit", asFUNCTION(SetCutWidth), "void SetCutWidth(as_s32 id, as_f32 w)");
static as::RegisterGlobalFunction s_SetCutHeight("btl::unit", asFUNCTION(SetCutHeight), "void SetCutHeight(as_s32 id, as_f32 h)");
static as::RegisterGlobalFunction s_SetBintaHitOffset("btl::unit", asFUNCTION(SetBintaHitOffset), "void SetBintaHitOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetBintaHitOffset("btl::unit", asFUNCTION(GetBintaHitOffset), "void GetBintaHitOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetStatusIconOffset("btl::unit", asFUNCTION(SetStatusIconOffset), "void SetStatusIconOffset(as_s32 id, as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_GetDispOffset("btl::unit", asFUNCTION(GetDispOffset), "void GetDispOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetVivianTailEnable("btl::unit", asFUNCTION(SetVivianTailEnable), "void SetVivianTailEnable(as_s32 id, bool v)");
static as::RegisterGlobalFunction s_SetVivianTailPosY("btl::unit", asFUNCTION(SetVivianTailPosY), "void SetVivianTailPosY(as_s32 id, as_f32 y)");
static as::RegisterGlobalFunction s_SetVivianTailFixPos("btl::unit", asFUNCTION(SetVivianTailFixPos), "void SetVivianTailFixPos(as_s32 id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetVivianTailAutoPosY("btl::unit", asFUNCTION(SetVivianTailAutoPosY), "void SetVivianTailAutoPosY(as_s32 id)");
static as::RegisterGlobalFunction s_ResetVivianTailFixPos("btl::unit", asFUNCTION(ResetVivianTailFixPos), "void ResetVivianTailFixPos(as_s32 id)");
static as::RegisterGlobalFunction s_SetMsgOffset("btl::unit", asFUNCTION(SetMsgOffset), "void SetMsgOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetAnimeAutoBlendFrame("btl::unit", asFUNCTION(SetAnimeAutoBlendFrame), "void SetAnimeAutoBlendFrame(as_s32 id, as_f32 blend)");
static as::RegisterGlobalFunction s_SetTogeOffset("btl::unit", asFUNCTION(SetTogeOffset), "void SetTogeOffset(as_s32 id, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AttackDeclare("btl::unit", asFUNCTION(AttackDeclare), "void AttackDeclare(as_s32 id, as_s32& t_unit, as_s32& t_parts)");
static as::RegisterGlobalFunction s_AttackDeclareAll("btl::unit", asFUNCTION(AttackDeclareAll), "void AttackDeclareAll(as_s32 id)");
static as::RegisterGlobalFunction s_AttackEndAll("btl::unit", asFUNCTION(AttackEndAll), "void AttackEndAll(as_s32 id)");
static as::RegisterGlobalFunction s_StartAvoid("btl::unit", asFUNCTION(StartAvoid), "void StartAvoid(as_s32 id, as_s32 code)");
static as::RegisterGlobalFunction s_RunHitEventDirect("btl::unit", asFUNCTION(RunHitEventDirect), "void RunHitEventDirect(as_s32 id, as_s32 code, const string& func)");
static as::RegisterGlobalFunction s_DamageDirect("btl::unit", asFUNCTION(DamageDirect), "void DamageDirect(as_s32 id, as_s32 parts, as_s32 damage, as_s32 code, as_s32 pattern, bool wakeup)");
static as::RegisterGlobalFunction s_DamageMotion("btl::unit", asFUNCTION(DamageMotion), "void DamageMotion(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetDamage("btl::unit", asFUNCTION(GetDamage), "as_s32 GetDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetTotalDamage("btl::unit", asFUNCTION(GetTotalDamage), "as_s32 GetTotalDamage(as_s32 id)");
static as::RegisterGlobalFunction s_GetHpDamageCount("btl::unit", asFUNCTION(GetHpDamageCount), "as_s32 GetHpDamageCount(as_s32 id)");
static as::RegisterGlobalFunction s_GetDamageCode("btl::unit", asFUNCTION(GetDamageCode), "as_u32 GetDamageCode(as_s32 id)");
static as::RegisterGlobalFunction s_CheckDamageCode("btl::unit", asFUNCTION(CheckDamageCode), "bool CheckDamageCode(as_s32 id, as_u32 flag)");
static as::RegisterGlobalFunction s_CheckDamagePattern("btl::unit", asFUNCTION(CheckDamagePattern), "bool CheckDamagePattern(as_s32 id, as_s32 pattern)");
static as::RegisterGlobalFunction s_GetDamageUnitId("btl::unit", asFUNCTION(GetDamageUnitId), "int GetDamageUnitId(as_s32 id)");
static as::RegisterGlobalFunction s_GetDamageWeaponId("btl::unit", asFUNCTION(GetDamageWeaponId), "string GetDamageWeaponId(as_s32 id)");
static as::RegisterGlobalFunction s_GetAttackWeaponId("btl::unit", asFUNCTION(GetAttackWeaponId), "string GetAttackWeaponId(as_s32 id)");
static as::RegisterGlobalFunction s_GetAttackCount("btl::unit", asFUNCTION(GetAttackCount), "int GetAttackCount(as_s32 id)");
static as::RegisterGlobalFunction s_ResetAttackCount("btl::unit", asFUNCTION(ResetAttackCount), "void ResetAttackCount(as_s32 id)");
static as::RegisterGlobalFunction s_RestoreAttackCount("btl::unit", asFUNCTION(RestoreAttackCount), "void RestoreAttackCount(as_s32 id)");
static as::RegisterGlobalFunction s_GetSwallowParam("btl::unit", asFUNCTION(GetSwallowParam), "as_s32 GetSwallowParam(as_s32 id)");
static as::RegisterGlobalFunction s_SetSwallowParam("btl::unit", asFUNCTION(SetSwallowParam), "void SetSwallowParam(as_s32 id, as_s32 param)");
static as::RegisterGlobalFunction s_GetSwallowAttribute("btl::unit", asFUNCTION(GetSwallowAttribute), "as_s32 GetSwallowAttribute(as_s32 id)");
static as::RegisterGlobalFunction s_SetSwallowAttribute("btl::unit", asFUNCTION(SetSwallowAttribute), "void SetSwallowAttribute(as_s32 id, as_s32 attr)");
static as::RegisterGlobalFunction s_CheckSwallowAttribute("btl::unit", asFUNCTION(CheckSwallowAttribute), "bool CheckSwallowAttribute(as_s32 id, as_s32 attr)");
static as::RegisterGlobalFunction s_SetMaxMoveCount("btl::unit", asFUNCTION(SetMaxMoveCount), "void SetMaxMoveCount(as_s32 id, as_s32 count)");
static as::RegisterGlobalFunction s_GetMoveCount("btl::unit", asFUNCTION(GetMoveCount), "as_s32 GetMoveCount(as_s32 id)");
static as::RegisterGlobalFunction s_SetMoveCount("btl::unit", asFUNCTION(SetMoveCount), "void SetMoveCount(as_s32 id, as_s32 count)");
static as::RegisterGlobalFunction s_GetMultiItemCount("btl::unit", asFUNCTION(GetMultiItemCount), "as_s32 GetMultiItemCount(as_s32 id)");
static as::RegisterGlobalFunction s_SetThisTurnMaxMoveCount("btl::unit", asFUNCTION(SetThisTurnMaxMoveCount), "void SetThisTurnMaxMoveCount(as_s32 id, as_s32 count)");
static as::RegisterGlobalFunction s_SetStatus("btl::unit", asFUNCTION(SetStatus), "void SetStatus(as_s32 id, as_u32 status, int turn, int power)");
static as::RegisterGlobalFunction s_GetStatusTurn("btl::unit", asFUNCTION(GetStatusTurn), "as_s32 GetStatusTurn(as_s32 id, as_u32 status)");
static as::RegisterGlobalFunction s_CheckStatus("btl::unit", asFUNCTION(CheckStatus), "bool CheckStatus(as_s32 id, as_u32 status)");
static as::RegisterGlobalFunction s_ClearStatus("btl::unit", asFUNCTION(ClearStatus), "void ClearStatus(as_s32 id, as_u32 status)");
static as::RegisterGlobalFunction s_ClearAllStatus("btl::unit", asFUNCTION(ClearAllStatus), "void ClearAllStatus(as_s32 id)");
static as::RegisterGlobalFunction s_CheckStatusFlag("btl::unit", asFUNCTION(CheckStatusFlag), "bool CheckStatusFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OnStatusFlag("btl::unit", asFUNCTION(OnStatusFlag), "void OnStatusFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_OffStatusFlag("btl::unit", asFUNCTION(OffStatusFlag), "void OffStatusFlag(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_CheckActStatus("btl::unit", asFUNCTION(CheckActStatus), "bool CheckActStatus(as_s32 id)");
static as::RegisterGlobalFunction s_CheckPrevStatus("btl::unit", asFUNCTION(CheckPrevStatus), "bool CheckPrevStatus(as_s32 id, as_u32 status)");
static as::RegisterGlobalFunction s_RunDataEventChild("btl::unit", asFUNCTION(RunDataEventChild), "void RunDataEventChild(as_s32 id, as_s32 index)");
static as::RegisterGlobalFunction s_StopDataEventChild("btl::unit", asFUNCTION(StopDataEventChild), "void StopDataEventChild(as_s32 id)");
static as::RegisterGlobalFunction s_RunDataEvent("btl::unit", asFUNCTION(RunDataEvent), "void RunDataEvent(as_s32 id, as_s32 index)");
static as::RegisterGlobalFunction s_CheckDataOfDataTable("btl::unit", asFUNCTION(CheckDataOfDataTable), "bool CheckDataOfDataTable(as_s32 id, as_s32 index)");
static as::RegisterGlobalFunction s_GetDataFromDataTable("btl::unit", asFUNCTION(GetDataFromDataTable), "as::Variable GetDataFromDataTable(as_s32 id, as_s32 index)");
static as::RegisterGlobalFunction s_PhaseEventStartDeclare("btl::unit", asFUNCTION(PhaseEventStartDeclare), "void PhaseEventStartDeclare(as_s32 id)");
static as::RegisterGlobalFunction s_GetAndRunConfuseActEvent("btl::unit", asFUNCTION(GetAndRunConfuseActEvent), "void GetAndRunConfuseActEvent(as_s32 id)");
static as::RegisterGlobalFunction s_GetPartyLv("btl::unit", asFUNCTION(GetPartyLv), "as_s32 GetPartyLv(as_s32 id)");
static as::RegisterGlobalFunction s_CalculateFaceDirection("btl::unit", asFUNCTION(CalculateFaceDirection), "as_f32 CalculateFaceDirection(as_s32 id, as_s32 parts, as_s32 t_unit, as_s32 t_parts, as_s32 type)");
static as::RegisterGlobalFunction s_GetFaceDirection("btl::unit", asFUNCTION(GetFaceDirection), "as_f32 GetFaceDirection(as_s32 id)");
static as::RegisterGlobalFunction s_ChangeFaceDirection("btl::unit", asFUNCTION(ChangeFaceDirection), "void ChangeFaceDirection(as_s32 id, as_f32 dir)");
static as::RegisterGlobalFunction s_ResetFaceDirection("btl::unit", asFUNCTION(ResetFaceDirection), "void ResetFaceDirection(as_s32 id)");
static as::RegisterGlobalFunction s_FaceDirectionAdd("btl::unit", asFUNCTION(FaceDirectionAdd), "void FaceDirectionAdd(as_s32 id, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_FaceDirectionSub("btl::unit", asFUNCTION(FaceDirectionSub), "void FaceDirectionSub(as_s32 id, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_MoveDirectionAdd("btl::unit", asFUNCTION(MoveDirectionAdd), "void MoveDirectionAdd(as_s32 id, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_MoveDirectionSub("btl::unit", asFUNCTION(MoveDirectionSub), "void MoveDirectionSub(as_s32 id, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::unit", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(as_s32 id, as_f32 speed)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::unit", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(as_s32 id, as_f32 speed)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::unit", asFUNCTION(SetFallAccel), "void SetFallAccel(as_s32 id, as_f32 acc)");
static as::RegisterGlobalFunction s_GetBelong("btl::unit", asFUNCTION(GetBelong), "as_s32 GetBelong(as_s32 id)");
static as::RegisterGlobalFunction s_GetEnemyBelong("btl::unit", asFUNCTION(GetEnemyBelong), "as_s32 GetEnemyBelong(as_s32 id)");
static as::RegisterGlobalFunction s_GetFriendBelong("btl::unit", asFUNCTION(GetFriendBelong), "as_s32 GetFriendBelong(as_s32 id)");
static as::RegisterGlobalFunction s_ConsumeItemReserve("btl::unit", asFUNCTION(ConsumeItemReserve), "void ConsumeItemReserve(as_s32 id, const string& item_id)");
static as::RegisterGlobalFunction s_ConsumeItem("btl::unit", asFUNCTION(ConsumeItem), "void ConsumeItem(as_s32 id)");
static as::RegisterGlobalFunction s_AddStarPointDispOffset("btl::unit", asFUNCTION(AddStarPointDispOffset), "void AddStarPointDispOffset(as_s32 id, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetItemStealSuccessGaugeWidth("btl::unit", asFUNCTION(GetItemStealSuccessGaugeWidth), "as_s32 GetItemStealSuccessGaugeWidth(as_s32 id)");
static as::RegisterGlobalFunction s_HasItemList("btl::unit", asFUNCTION(HasItemList), "bool HasItemList(as_s32 id)");
static as::RegisterGlobalFunction s_PickupItem("btl::unit", asFUNCTION(PickupItem), "string PickupItem(as_s32 id)");
static as::RegisterGlobalFunction s_GetPossessionItem("btl::unit", asFUNCTION(GetPossessionItem), "string GetPossessionItem(as_s32 id)");
static as::RegisterGlobalFunction s_SetPossessionItem("btl::unit", asFUNCTION(SetPossessionItem), "void SetPossessionItem(as_s32 id, const string& item_no)");
static as::RegisterGlobalFunction s_GetStolenItem("btl::unit", asFUNCTION(GetStolenItem), "string GetStolenItem(as_s32 id)");
static as::RegisterGlobalFunction s_SetStolenItem("btl::unit", asFUNCTION(SetStolenItem), "void SetStolenItem(as_s32 id, const string& item_no)");
static as::RegisterGlobalFunction s_SetStolenCoin("btl::unit", asFUNCTION(SetStolenCoin), "void SetStolenCoin(as_s32 id, const as_s32 coin)");
static as::RegisterGlobalFunction s_GetStolenCoin("btl::unit", asFUNCTION(GetStolenCoin), "int GetStolenCoin(as_s32 id)");
static as::RegisterGlobalFunction s_GetPartyNumber("btl::unit", asFUNCTION(GetPartyNumber), "int GetPartyNumber(as_s32 id)");
static as::RegisterGlobalFunction s_EquipItem("btl::unit", asFUNCTION(EquipItem), "void EquipItem(as_s32 id, const string& item_no)");
static as::RegisterGlobalFunction s_UnEquipItem("btl::unit", asFUNCTION(UnEquipItem), "void UnEquipItem(as_s32 id, const string& item_no)");
static as::RegisterGlobalFunction s_GetRegistBlow("btl::unit", asFUNCTION(GetRegistBlow), "as_s32 GetRegistBlow(as_s32 id)");
static as::RegisterGlobalFunction s_GetMoveColorLvTarget("btl::unit", asFUNCTION(GetMoveColorLvTarget), "as_s32 GetMoveColorLvTarget(as_s32 id)");
static as::RegisterGlobalFunction s_SetMoveColorLvTarget("btl::unit", asFUNCTION(SetMoveColorLvTarget), "void SetMoveColorLvTarget(as_s32 id, as_s32 lv)");
static as::RegisterGlobalFunction s_GetKageNukeOffset("btl::unit", asFUNCTION(GetKageNukeOffset), "void GetKageNukeOffset(as_s32 id, as_f32& x, as_f32& z)");
static as::RegisterGlobalFunction s_CheckBadgeIchikaBachika("btl::unit", asFUNCTION(CheckBadgeIchikaBachika), "bool CheckBadgeIchikaBachika(as_s32 id)");
static as::RegisterGlobalFunction s_EnemyItemUseCheck("btl::unit", asFUNCTION(EnemyItemUseCheck), "string EnemyItemUseCheck(as_s32 id)");
static as::RegisterGlobalFunction s_EnemyItemUse("btl::unit", asFUNCTION(EnemyItemUse), "void EnemyItemUse(as_s32 id, const string& weapon)");
static as::RegisterGlobalFunction s_PlaySE("btl::unit", asFUNCTION(PlaySE), "snd::VoiceHandle PlaySE(as_s32 id, const string& flag)");
static as::RegisterGlobalFunction s_PlaySEInside("btl::unit", asFUNCTION(PlaySEInside), "snd::VoiceHandle PlaySEInside(as_s32 id, const string& flag)");
static as::RegisterGlobalFunction s_StopSE("btl::unit", asFUNCTION(StopSE), "void StopSE(as_s32 id, const string& flag, as_f32 fade)");
static as::RegisterGlobalFunction s_SetRunSound("btl::unit", asFUNCTION(SetRunSound), "void SetRunSound(as_s32 id, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetWalkSound("btl::unit", asFUNCTION(SetWalkSound), "void SetWalkSound(as_s32 id, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetDiveSound("btl::unit", asFUNCTION(SetDiveSound), "void SetDiveSound(as_s32 id, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetJumpSound("btl::unit", asFUNCTIONPR(SetJumpSound, (s32, const as::string&, const as::string&), void), "void SetJumpSound(as_s32 id, const string& se1, const string& se2)");
static as::RegisterGlobalFunction s_SetJumpSound2("btl::unit", asFUNCTIONPR(SetJumpSound, (s32, const as::string&), void), "void SetJumpSound(as_s32 id, const string& se)");
static as::RegisterGlobalFunction s_SetLandSound("btl::unit", asFUNCTION(SetLandSound), "void SetLandSound(as_s32 id, const string& se)");
static as::RegisterGlobalFunction s_GetLandSound("btl::unit", asFUNCTION(GetLandSound), "string GetLandSound(as_s32 id)");
static as::RegisterGlobalFunction s_GetDeadSound("btl::unit", asFUNCTION(GetDeadSound), "string GetDeadSound(as_s32 id)");
static as::RegisterGlobalFunction s_SetMoveSoundCurrentData("btl::unit", asFUNCTION(SetMoveSoundCurrentData), "void SetMoveSoundCurrentData(as_s32 id, const string& se1, const string& se2, as_s32 first, as_s32 interval, as_s32 interval2, as_s32 pitch1, as_s32 pitch2)");
static as::RegisterGlobalFunction s_SetTalkSound("btl::unit", asFUNCTION(SetTalkSound), "void SetTalkSound(as_s32 id, const string& se)");
static as::RegisterGlobalFunction s_GetTalkSound("btl::unit", asFUNCTION(GetTalkSound), "string GetTalkSound(as_s32 id)");
static as::RegisterGlobalFunction s_GetMoveFrame("btl::unit", asFUNCTION(GetMoveFrame), "as_f32 GetMoveFrame(as_s32 id, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 speed)");
static as::RegisterGlobalFunction s_MovePosition("btl::unit", asFUNCTION(MovePosition), "void MovePosition(int id, float ex, float ey, float ez, float count, int se_mode=-1, int se_type=0)");
static as::RegisterGlobalFunction s_EllipseMovePosition("btl::unit", asFUNCTION(EllipseMovePosition), "void EllipseMovePosition(as_s32 id, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_f32 width, as_s32 type)");
static as::RegisterGlobalFunction s_JumpSetting("btl::unit", asFUNCTION(JumpSetting), "void JumpSetting(as_s32 id, as_f32 count, as_f32 speed, as_f32 fallacc)");
static as::RegisterGlobalFunction s_JumpPosition("btl::unit", asFUNCTION(JumpPosition), "void JumpPosition(int id, float ex, float ey, float ez, float count, int se_mode=-1)");
static as::RegisterGlobalFunction s_JumpContinue("btl::unit", asFUNCTION(JumpContinue), "void JumpContinue(as_s32 id)");
static as::RegisterGlobalFunction s_FallPosition("btl::unit", asFUNCTION(FallPosition), "void FallPosition(as_s32 id, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::unit", asFUNCTION(DivePosition), "void DivePosition(int id, float ex, float ey, float ez, float count, int mode, int type, int linetype, int se_mode=-1)");
static as::RegisterGlobalFunction s_GetTakeoffPosition("btl::unit", asFUNCTION(GetTakeoffPosition), "void GetTakeoffPosition(as_s32 id, as_s32 t_unit, as_s32 t_parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetKageMode("btl::unit", asFUNCTION(SetKageMode), "void SetKageMode(as_s32 id)");
static as::RegisterGlobalFunction s_SetPartsKageMode("btl::unit", asFUNCTION(SetPartsKageMode), "void SetPartsKageMode(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_CheckShadowGuard("btl::unit", asFUNCTION(CheckShadowGuard), "bool CheckShadowGuard(as_s32 id)");
static as::RegisterGlobalFunction s_GetDetectId("btl::unit", asFUNCTION(GetDetectId), "as_s32 GetDetectId()");
static as::RegisterGlobalFunction s_GetDetectPartsId("btl::unit", asFUNCTION(GetDetectPartsId), "as_s32 GetDetectPartsId()");
static as::RegisterGlobalFunction s_GetDetectNext("btl::unit", asFUNCTION(GetDetectNext), "void GetDetectNext(as_s32& id, as_s32& parts)");
static as::RegisterGlobalFunction s_SetSelectDetectTblNo("btl::unit", asFUNCTION(SetSelectDetectTblNo), "void SetSelectDetectTblNo(as_s32 no)");
