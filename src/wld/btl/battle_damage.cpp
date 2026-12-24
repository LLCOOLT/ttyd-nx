// The battle's damage (after the GameCube release's battle_damage.c): the direct damage, the status damage,
// the hit checks, the counters and the attack declarations, and the helpers these call.

#include <new>
#include <cstring>
#include <random>
#include <string>

#include "fake.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "version.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/stage.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/weapon/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/system.h"

static void StatusMissEffectSet(wld::btl::unit::BTLUNIT* unit, s32 status);
static s32 GetRegistStatus(const s32* regist, s32 status);

namespace wld {
namespace btl {
namespace ui {

template <>
UIDamage* Manager::getUI<UIDamage>() {
    return DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get());
}

template <>
UIAC* Manager::getUI<UIAC>() {
    return DynamicCast<UIAC>(m_UIs[UI_INDEX_AC].get());
}

}  // namespace ui

namespace {

// The result of the attack worked out last (its low byte is the BTL_CODE_DMG_* of its element), kept by
// BattleCalculateDamage before the defence: a hit without damage still shows the element's effect.
static u32 s_DamageElement;

// A bit of a damage result, next to the BTL_CODE_FLAG_* ones: the attack had power before the defence was
// taken off. A blocked hit then still shows its effect.
const u32 RESULT_FLAG_HAD_POWER = 1 << 28;
// The code of a death without damage. The game does not register it for the scripts.
const u32 BTL_CODE_DMG_DEATH = 31;

// What BattleSetStatusDamage did, added up over an attack's statuses.
const u32 STATUS_RESULT_BAD = 0x1;   // gave a harmful status
const u32 STATUS_RESULT_GOOD = 0x2;  // gave a helpful status, or took one off
const u32 STATUS_RESULT_TERROR = 0x4;
const u32 STATUS_RESULT_BLOW = 0x8;
const u32 STATUS_RESULT_DEAD = 0x10;
const u32 STATUS_RESULT_SLEEP = 0x20;
// Nothing: no status is given in the action command practice.
const u32 STATUS_RESULT_NONE_AC_MASTER = 0x40;

/** A hundred-sided die: 0 to 99. */
inline s32 Rand100() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

/** The value of the battle parameter `name`. */
inline f32 ParamValue(const char* name) {
    return data::GetParamData(name, 0)->m_Value;
}

/** Whether `unit` has status `status`. */
inline bool HasStatus(unit::BTLUNIT* unit, s32 status) {
    s32 turn;
    s32 strength;
    unit->getStatus(status, &turn, &strength);
    return turn != 0;
}

/** Whether `name` is the weapon `weapon` names. */
inline bool IsWeapon(const data::WEAPON* weapon, const char* name) {
    return weapon->m_Name != nullptr && strcmp(weapon->m_Name, name) == 0;
}

/** The unit with index `id`, or null. */
inline unit::BTLUNIT* GetUnit(u32 id) {
    return g_BattleWork->getUnit(id);
}

/** The value of entry `index` (BATTLEDATAINDEX_*) of `unit`'s data table, or the number 0 without one. */
// FAKE: a copy of unit::FindUnitData with empty asm statements, which keep the search and the not-found path
// as they are in the original.
static inline unit::UnitWork FindUnitDataLocal(unit::BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        s32 idx = entry->m_Index;
        FAKE_VALUE(idx);
        if (idx != 0) {
            do {
                // FAKE: an empty asm hides `idx` from the optimiser.
                FAKE_VALUE(idx);
                if (idx == index) {
                    return entry->m_Data;
                }
                idx = (++entry)->m_Index;
            } while (idx != 0);
        }
    }
    unit::UnitWork work;
    work.m_Type = unit::UNITWORK_INT;
    s64 zero = 0;
    // FAKE: an empty asm hides `zero` from the optimiser.
    FAKE_VALUE(zero);
    work.m_Value.i = zero;
    return work;
}

/** The value in `work` as a number, to test whether it is set. */
static inline u64 GetUnitWorkValue(const unit::UnitWork& work) {
    switch (work.m_Type) {
    case unit::UNITWORK_INT:
        return static_cast<u32>(work.m_Value.i);
    case unit::UNITWORK_FLOAT:
        return static_cast<u32>(static_cast<s32>(work.m_Value.f));
    case unit::UNITWORK_STRING:
        return reinterpret_cast<uintptr_t>(work.m_Value.str);
    case unit::UNITWORK_POINTER:
        return reinterpret_cast<uintptr_t>(work.m_Value.pointer);
    default:
        return 0;
    }
}

/** Runs the attack declaration event of `unit`, unless its attack event still runs. */
static inline void RunAttackDeclare(unit::BTLUNIT* unit, const char* func) {
    const data::UNITDATA* unitData = unit->m_UnitData;
    as::ContextHandle handle =
        unit::RunUnitEvent(unit->m_ScriptRes, unitData->m_ScriptName, unit->m_Id, "attackDeclare", func, 0);
    if (handle.get() == nullptr) {
        return;
    }
    handle->m_BattleUnitId = unit->m_Id;
    as::ContextHandle running(unit->m_AttackEventContext.get());
    as::Context* context = running.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    unit->m_AttackEventContext = handle;
}

}  // namespace

static inline math::Vec3 GetPartHitPos(unit::BTLUNIT* target, unit::UNITPARTS* part);
static inline void RunTargetDamageEvent(unit::BTLUNIT* target, s32 code);

/** The unit whose FP `unit` pays with: Mario for a party member (GetFpPayer of btlunit.cpp). */
static inline unit::BTLUNIT* FpPayer(unit::BTLUNIT* unit) {
    if (unit->m_KindId != UNITKIND_PARTY) {
        return unit;
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* mario = g_BattleWork->m_Units[i];
        if (mario != nullptr && mario->m_KindId == UNITKIND_MARIO && mario->m_Belong == unit::BTL_BELONG_PLAYER) {
            return mario;
        }
    }
    unit::BTLUNIT* none = nullptr;
    // FAKE: keeps the not-found path, as in BTLUNIT::getFp.
    FAKE_VALUE(none);
    return none;
}

/** Sets the FP `unit` pays with. */
static inline void SetPayerFp(unit::BTLUNIT* unit, s16 fp) {
    FpPayer(unit)->m_Fp = fp;
}

/**
 * The position of `parts` in battle units (UNITPARTS::getPosition); `unit` is the part's own unit,
 * `independent` its PARTSATTR_Independence.
 */
static inline void LoadPartPosition(bool independent, unit::BTLUNIT* unit, unit::UNITPARTS* parts, f32* x, f32* y,
                                    f32* z) {
    if (independent) {
        *x = parts->m_Position.get_x();
        *y = parts->m_Position.get_y();
        *z = parts->m_Position.get_z();
        return;
    }
    f32 ux = unit->m_Position.get_x();
    f32 uy = unit->m_Position.get_y();
    f32 uz = unit->m_Position.get_z();
    f32 ox = parts->m_OffsetPos.get_x();
    f32 oy = parts->m_OffsetPos.get_y();
    f32 oz = parts->m_OffsetPos.get_z();
    *x = ux + ox * unit->m_FaceDirection;
    *y = uy + oy;
    *z = uz + oz;
}

/** Whether `unit` holds a Life Shroom. */
static inline bool HoldsLifeShroom(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    u32 hash = snd::fnd::CalcCrc32(itemName, 0);
    const fld::item::ItemData* item = (*fld::data::g_ItemFind.SearchHash(itemName, hash))->m_Data;
    return strcmp(item->id, "ITEM_USE_KINKYUU_KINOKO") == 0;
}

/** RunTargetDamageEvent for BattleDamageDirect. */
static inline void RunDirectDamageEvent(unit::BTLUNIT* target, s32 code) {
    if (target->m_DamageEvent.m_Func.getInt() != 0) {
        as::ContextHandle handle = target->runDamageEvent(code, unit::UnitWork(target->m_DamageEvent.m_Func));
    }
}

/**
 * Damages part `part` of `target` by `damage` HP and `fpDamage` FP from the unit `attackerId` (BTLID_SYSTEM
 * for none):
 * the hit effects by the element of `result`, the numbers, the sounds (BattleDamageSound), the HP and FP,
 * waking a sleeping target and the audience.
 */
void BattleDamageDirect(s32 attackerId, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage, s32 fpDamage,
                        s32 statusResult, u32 result, u32 pattern, s32 unused, u32 soundKind, bool canWake, s32 sourceId,
                        u32 soundFlags) {
    (void)unused;
    unit::BTLUNIT* attacker = GetUnit(static_cast<u32>(attackerId));
    unit::BTLUNIT* source = GetUnit(static_cast<u32>(sourceId));
    s32 maxDamage = static_cast<s32>(ParamValue("MAX_DAMAGE"));
    if (damage > maxDamage) {
        damage = maxDamage;
    } else if (damage < -maxDamage) {
        damage = -maxDamage;
    }
    if (attacker != nullptr) {
        attacker->m_SuitoruPoint += damage;
    }
    if (part == nullptr) {
        // FAKE: __builtin_assume_aligned with the alignment the part has anyway; it keeps the search a branch
        // of its own.
        part = static_cast<unit::UNITPARTS*>(__builtin_assume_aligned(target->findBodyParts(), 16));
    }
    target->m_DamageParts = part;
    if ((target->m_Attribute & unit::UNITATTR_NoSpin) && pattern - weapon::ATTACKPATTERN_CHUCHURINA_BINTA_L < 4) {
        target->m_DamagePattern = 0;
    } else {
        target->m_DamagePattern = pattern;
    }

    // The hit offset, scaled by the unit's size and mirrored by its side's facing.
    s32 dir = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
    unit::BTLUNIT* owner = part->m_Unit;
    bool independent = part->m_Attribute & unit::PARTSATTR_Independence;
    f32 bx = part->m_HitBaseOffset.get_x() * target->m_StatusMg * dir;
    f32 by = part->m_HitBaseOffset.get_y() * target->m_StatusMg;
    f32 bz = part->m_HitBaseOffset.get_z() * target->m_StatusMg;
    f32 ox = target->m_StatusMg * part->m_HitOffset.get_x() * dir;
    f32 oy = target->m_StatusMg * part->m_HitOffset.get_y();
    f32 oz = target->m_StatusMg * part->m_HitOffset.get_z();
    f32 scale = ui::g_DispScale;

    bool tookDamage;
    if (!(result & BTL_CODE_FLAG_ABSORB) && (damage != 0 || fpDamage != 0)) {
        f32 px, py, pz;
        f32 hx, hy, hz;
        LoadPartPosition(independent, owner, part, &hx, &hy, &hz);
        hx += bx;
        hy += by;
        hz += bz;
        hx += ox;
        hy += oy;
        hz += oz;
        px = scale * hx;
        py = scale * hy;
        pz = scale * hz;
        switch (result & 0xff) {
        case BTL_CODE_DMG_FIRE:
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Fire", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case BTL_CODE_DMG_EXPLOSION:
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_chNACY_FLD_Smoke", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Explosion", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case BTL_CODE_DMG_THUNDER:
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Thunder", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case BTL_CODE_DMG_COLD:
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice_Add", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice", math::Vec3(px, py, pz), 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        default:
            if (target->m_DamagePattern != weapon::ATTACKPATTERN_BG_FALL_DOWN) {
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou", math::Vec3(px, py, pz), 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
            }
            break;
        }
        if (target->m_Belong == unit::BTL_BELONG_PLAYER) {
            if (damage > 0 && !(target->m_Attribute & unit::UNITATTR_NoDispDamage)) {
                if (pattern == DAMAGE_PATTERN_HEAL_NUMBER) {
                    target->playSe("SE_EFF_Heart_Damage", 0.0f, 1.0f, 0.0f);
                    g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->healHP(px, py, pz, damage, true);
                } else {
                    g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, damage, true);
                }
            }
            if (fpDamage > 0) {
                if (pattern == DAMAGE_PATTERN_HEAL_NUMBER) {
                    target->getBodyParts()->playSe("SE_EFF_Flower_Damage", 0.0f, 1.0f, 0.0f);
                    ui::UIDamage* disp = g_BattleWork->m_UIManager->getUI<ui::UIDamage>();
                    if (damage > 0) {
                        disp->healFP(px, py + 2.0f, pz, fpDamage, true);
                    } else {
                        disp->healFP(px, py, pz, fpDamage, true);
                    }
                } else {
                    ui::UIDamage* disp = g_BattleWork->m_UIManager->getUI<ui::UIDamage>();
                    if (damage > 0) {
                        disp->damageFP(px, py + 2.0f, pz, fpDamage, true);
                    } else {
                        disp->damageFP(px, py, pz, fpDamage, true);
                    }
                }
            }
        } else {
            if (damage > 0 && !(target->m_Attribute & unit::UNITATTR_NoDispDamage)) {
                g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, damage, false);
            }
            if (fpDamage > 0) {
                if (damage > 0) {
                    g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageFP(px, py + 2.0f, pz, fpDamage, false);
                } else {
                    g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageFP(px, py, pz, fpDamage, false);
                }
            }
        }
        if (attackerId != unit::BTLID_SYSTEM && attacker != nullptr && attacker->m_BadgeKikenDePower != 0 &&
            attacker->m_Hp <= attacker->m_UnitData->m_PinchHp) {
            math::Vec3 pos = GetPartHitPos(target, part) * ui::g_DispScale;
            effect::Entry(g_BattleWork->m_EffectManager, "bikkuri", "Eff_CMN_FLD_Fukidashi_Surprised", pos, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
        }
        tookDamage = damage > 0;
        if (tookDamage) {
            s32 recoverFp = 0;
            for (s32 i = target->m_BadgeDamageFlower; i > 0; i--) {
                s32 rate = static_cast<s32>(ParamValue("DAMAGE_FLOWER_EXEC_RATE"));
                if (Rand100() < rate) {
                    recoverFp++;
                }
            }
            if (recoverFp != 0) {
                unit::RunRecoverFpEvent(target, recoverFp);
            }
        }
    } else {
        if (!(result & BTL_CODE_FLAG_ABSORB)) {
            f32 px, py, pz;
            f32 hx, hy, hz;
            LoadPartPosition(independent, owner, part, &hx, &hy, &hz);
            hx += bx;
            hy += by;
            hz += bz;
            hx += ox;
            hy += oy;
            hz += oz;
            px = scale * hx;
            py = scale * hy;
            pz = scale * hz;
            switch (result & 0xff) {
            case BTL_CODE_DMG_NORMAL:
                if (result & RESULT_FLAG_HAD_POWER) {
                    switch (static_cast<u8>(s_DamageElement)) {
                    case BTL_CODE_DMG_FIRE:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Fire", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_EXPLOSION:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_chNACY_FLD_Smoke", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Explosion", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_THUNDER:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Thunder", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_COLD:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice_Add", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    default:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    }
                    if (!(result & BTL_CODE_FLAG_INVALID_ATTACK)) {
                        if (target->m_Belong == unit::BTL_BELONG_PLAYER) {
                            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, 0, true);
                        } else {
                            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, 0, false);
                        }
                    }
                }
                break;
            case BTL_CODE_NOTHING:
            case BTL_CODE_DMG_NOTHING:
                if (result & RESULT_FLAG_HAD_POWER) {
                    switch (static_cast<u8>(s_DamageElement)) {
                    case BTL_CODE_DMG_FIRE:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Fire", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_EXPLOSION:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_chNACY_FLD_Smoke", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Explosion", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_THUNDER:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Thunder", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    case BTL_CODE_DMG_COLD:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice_Add", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    default:
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou", math::Vec3(px, py, pz), 1.0f,
                                      math::Vec3(0.0f, 0.0f, 0.0f));
                        break;
                    }
                    if (!(result & BTL_CODE_FLAG_INVALID_ATTACK)) {
                        if (target->m_Belong == unit::BTL_BELONG_PLAYER) {
                            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, 0, true);
                        } else {
                            g_BattleWork->m_UIManager->getUI<ui::UIDamage>()->damageHP(px, py, pz, 0, false);
                        }
                    }
                }
                break;
            }
        } else {
            unit::RunRecoverHpEvent(target, damage < 0 ? -damage : damage);
        }
        tookDamage = damage > 0;
    }

    BattleDamageSound(attacker != nullptr ? attacker : source, target, part, damage, fpDamage, statusResult, result, pattern,
                      soundKind, soundFlags);

    target->m_HpDamage = damage;
    target->m_FpDamage = fpDamage;
    target->m_FpRealDamage = fpDamage;
    target->m_TotalHpDamage += damage;
    target->m_TotalFpDamage += fpDamage;

    if (!(target->m_Attribute & unit::UNITATTR_HPInfinity) && !(part->m_Attribute & unit::PARTSATTR_HPInfinity)) {
        target->m_HpGaugeFrom = target->m_Hp;
        if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
            target->m_Hp -= damage;
        }
        if (target->m_Hp > target->m_MaxHp) {
            target->m_Hp = target->m_MaxHp;
        }
        if (target->m_Hp < 0) {
            target->m_Hp = 0;
        }
        target->m_HpGaugeTo = target->m_Hp;
        if (damage != 0) {
            target->m_HpGaugeTimer = static_cast<f32>(target->m_HpGaugeTime);
            target->m_HpGaugeDelayTimer = static_cast<f32>(target->m_HpGaugeDelayTime);
        }
        target->m_HpGaugeFlags = (target->m_HpGaugeFlags & ~unit::HPGAUGEFLAG_LAST_ATTACK) | ((result >> 8) & 1);
    }

    if (fpDamage != 0) {
        s32 curFp = FpPayer(target)->m_Fp;
        s32 newFp = curFp - fpDamage;
        target->m_FpRealDamage = curFp < fpDamage ? curFp : fpDamage;
        if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
            if (newFp < 0) {
                newFp = 0;
            }
            SetPayerFp(target, newFp);
        }
        target->m_TotalFpRealDamage += target->m_FpRealDamage;
    }

    if (tookDamage) {
        u32* total = nullptr;
        if (target->m_KindId == UNITKIND_MARIO) {
            if (g_BattleWork->m_MarioHitsTaken <= 99) {
                g_BattleWork->m_MarioHitsTaken++;
            }
            total = &g_BattleWork->m_MarioDamageTaken;
        } else if (target->m_KindId == UNITKIND_PARTY) {
            if (g_BattleWork->m_PartyHitsTaken <= 99) {
                g_BattleWork->m_PartyHitsTaken++;
            }
            total = &g_BattleWork->m_PartyDamageTaken;
        }
        if (total != nullptr) {
            u32 sum = *total + damage;
            *total = sum < 100 ? sum : 100;
        }
    }

    // 1.0.1 leaves DAMAGE_PATTERN_HEAL_NUMBER out of Mario's count.
    s32* count = nullptr;
    if (attacker != nullptr) {
        if (tookDamage || fpDamage > 0) {
            if (attacker->m_KindId == UNITKIND_MARIO) {
#if TTYD_VERSION >= 101
                if (pattern != DAMAGE_PATTERN_HEAL_NUMBER)
#endif
                {
                    count = &g_BattleWork->m_MarioFireDamageCount;
                }
            } else if (attacker->m_KindId == UNITKIND_PARTY) {
                count = &g_BattleWork->m_PartyFireDamageCount;
            }
        }
    } else if (source != nullptr) {
        if (tookDamage || fpDamage > 0) {
            if (source->m_KindId == UNITKIND_MARIO) {
                count = &g_BattleWork->m_MarioFireDamageCount;
            } else if (source->m_KindId == UNITKIND_PARTY) {
                count = &g_BattleWork->m_PartyFireDamageCount;
            }
        }
    }
    if (count != nullptr && static_cast<u32>(*count) <= 99) {
        (*count)++;
    }

    if (canWake && (tookDamage || fpDamage > 0)) {
        if (HasStatus(target, STATUS_SLEEP)) {
            f32 wakeRate = ParamValue("DAMAGE_WAKEUP_RATE");
            if (attacker != nullptr && HasStatus(attacker, STATUS_CHARGE)) {
                wakeRate = ParamValue("CHARGE_DAMAGE_WAKEUP_RATE");
            }
            s32 rate = static_cast<s32>(wakeRate);
            if (Rand100() < rate) {
                target->m_Status.m_SleepTurn = 1;
                target->m_Status.m_SleepPower = 100;
                if (target->m_Status.m_KoTurn == 0 && target->m_Hp > 0) {
                    s32 turn;
                    s32 power;
                    target->getStatus(STATUS_SLEEP, &turn, &power);
                    if (turn != 0) {
                        target->m_Status.m_SleepTurn = turn > 1 ? turn - 1 : 0;
                    }
                }
                effect::Entry(g_BattleWork->m_EffectManager, "bikkuri", "Eff_CMN_FLD_Fukidashi_Surprised",
                              math::Vec3(target->m_Position.get_x(),
                                         target->m_Position.get_y() + static_cast<f32>(target->m_Height) * 0.5f,
                                         target->m_Position.get_z()) *
                                  ui::g_DispScale,
                              1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
            }
        }
    }

    u32 damageFlags = result;
    if (target->m_Hp <= 0) {
        s32 kindId = target->m_KindId;
        target->m_Hp = 0;
        if (result & BTL_CODE_FLAG_LASTATTACK) {
            if (target->m_Attribute & unit::UNITATTR_Undead) {
                damageFlags = result | BTL_CODE_FLAG_FATAL;
                switch (static_cast<u8>(result)) {
                case BTL_CODE_DMG_FIRE:
                case BTL_CODE_DMG_EXPLOSION:
                case BTL_CODE_COUNTERDMG_FIRE:
                case BTL_CODE_COUNTERDMG_MINE:
                case BTL_CODE_COUNTERDMG_BOMB:
                case BTL_CODE_COUNTERDMG_BOMB_COUNTER:
                    damageFlags = result | BTL_CODE_FLAG_FATAL | BTL_CODE_FLAG_FATAL_UNDEAD;
                    break;
                }
            } else {
                damageFlags = result | BTL_CODE_FLAG_FATAL | BTL_CODE_FLAG_FATAL_UNDEAD;
                // FAKE: Mario's and the partner's arm are the same; written apart so that the kinds are
                // compared one after the other.
                if (kindId == UNITKIND_MARIO   ? pouch::g_PouchData->checkItem("ITEM_USE_KINKYUU_KINOKO") > 0
                    : kindId == UNITKIND_PARTY ? pouch::g_PouchData->checkItem("ITEM_USE_KINKYUU_KINOKO") > 0
                                               : HoldsLifeShroom(target)) {
                    damageFlags = result | BTL_CODE_FLAG_FATAL | BTL_CODE_FLAG_FATAL_UNDEAD |
                                  BTL_CODE_FLAG_EMERGENCY_REVIVAL;
                }
            }
            if (target->m_DamagePattern == weapon::ATTACKPATTERN_BLOW &&
                ((damageFlags & (BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_FATAL_UNDEAD |
                                 BTL_CODE_FLAG_EMERGENCY_REVIVAL)) !=
                     (BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_FATAL_UNDEAD) ||
                 target->m_Regist->m_Values[data::REGIST_BLOW] == 0)) {
                target->m_DamagePattern = 0;
            }
            if (damageFlags & BTL_CODE_FLAG_FATAL_UNDEAD) {
                if (target->m_KindId == UNITKIND_PARTY) {
                    g_BattleWork->m_Audience->leaveBooing();
                }
                if (target->m_KindId == UNITKIND_ENEMY) {
                    g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_KILL_ENEMY;
                }
            }
        }
    } else if (target->m_DamagePattern == weapon::ATTACKPATTERN_BLOW) {
        target->m_DamagePattern = 0;
    }

    target->m_Token |= unit::UNITTOKEN_DAMAGE;
    if (pattern == DAMAGE_PATTERN_NO_EVENT) {
        return;
    }
    if (pattern == weapon::ATTACKPATTERN_NO_DAMAGE_FINISH && target->m_Hp > 0) {
        if (target->m_Kind == "UNITKIND_ENEMY_KAMEC_OBABA" || target->m_Kind == "UNITKIND_ENEMY_BOMHEI") {
            RunDirectDamageEvent(target, damageFlags);
        }
    } else {
        RunDirectDamageEvent(target, damageFlags);
    }
}

namespace {

/** The rank of the partner `unit` is, an enemy by the name of its kind too; -1 for any other unit. */
inline s32 PartyLv(unit::BTLUNIT* unit) {
    if (unit->m_KindId == UNITKIND_PARTY) {
        s32 id = g_BattleWork->getPartyId(unit->m_Kind);
        return pouch::g_PouchData->party[id].lv;
    }
    if (unit->m_KindId == UNITKIND_ENEMY) {
        s32 id = g_BattleWork->getPartyId(unit->m_Kind);
        return pouch::g_PouchData->party[id].lv;
    }
    return -1;
}

}  // namespace

/**
 * The sound name of a hit in `out`: `name`, then the hammer's, the boots' or the partner's level
 * (WEAPON_ELEMENT_HAMMER, _JUMP, _PARTY), and "_IceOutside" on a frozen target.
 */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) static void MakeDamageSoundName(std::string* out, unit::BTLUNIT* attacker,
                                                          unit::BTLUNIT* target, const char* name, s32 kind,
                                                          s32 pattern) {
    new (out) std::string(name);
    if (kind == data::WEAPON_ELEMENT_HAMMER) {
        switch (pouch::g_PouchData->getHammerLv()) {
        case 3:
            out->append("_Hammer_Lv3");
            break;
        case 2:
            out->append("_Hammer_Lv2");
            break;
        case 1:
            out->append("_Hammer_Lv1");
            break;
        }
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    } else if (kind == data::WEAPON_ELEMENT_JUMP) {
        switch (pouch::g_PouchData->getBootsLv()) {
        case 3:
            out->append("_Jump_Lv3");
            break;
        case 2:
            out->append("_Jump_Lv2");
            break;
        case 1:
            out->append("_Jump_Lv1");
            break;
        }
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    } else if (kind == data::WEAPON_ELEMENT_PARTY) {
        // Kept (possibly original): the look-up written out, not through PartyLv: the stack is then laid out alike.
        s32 id;
        if (attacker->m_KindId == UNITKIND_PARTY) {
            id = g_BattleWork->getPartyId(attacker->m_Kind);
        } else if (attacker->m_KindId == UNITKIND_ENEMY) {
            id = g_BattleWork->getPartyId(attacker->m_Kind);
        } else {
            goto ice;
        }
        const char* suffix;
        switch (pouch::g_PouchData->party[id].lv) {
        case 0:
            suffix = "_Party_Lv1";
            break;
        case 1:
            suffix = "_Party_Lv2";
            break;
        case 2:
            suffix = "_Party_Lv3";
            break;
        default:
            goto ice;
        }
        out->append(suffix);
    ice:
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    }
    if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
        out->append("_IceOutside");
    }
}

/** The vibration of a hit in `out`, by the hammer's, the boots' or the partner's level; empty without
 * WEAPON_SPECIAL_FLAG_VIBRATE in `flags`. */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) static void MakeDamageSoundExtra(std::string* out, unit::BTLUNIT* attacker,
                                                           s32 kind, u32 flags) {
    new (out) std::string("");
    if (!(flags & data::WEAPON_SPECIAL_FLAG_VIBRATE)) {
        return;
    }
    if (kind == data::WEAPON_ELEMENT_HAMMER) {
        switch (pouch::g_PouchData->getHammerLv()) {
        case 3:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv3";
            break;
        case 2:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv2";
            break;
        case 1:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv1";
            break;
        }
    } else if (kind == data::WEAPON_ELEMENT_PARTY) {
        s32 lv = PartyLv(attacker);
        if (lv == 0) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv1";
        } else if (lv == 1) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv2";
        } else if (lv == 2) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv3";
        }
    } else if (kind == data::WEAPON_ELEMENT_JUMP) {
        switch (pouch::g_PouchData->getBootsLv()) {
        case 3:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv3";
            break;
        case 2:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv2";
            break;
        case 1:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv1";
            break;
        }
    }
}

/** The sound name of a hit without damage in `out`. */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) static void MakeNoDamageSoundName(std::string* out, unit::BTLUNIT* target,
                                                            const char* name, s32 kind, s32 pattern) {
    new (out) std::string(name);
    // MakeDamageSoundName's branches without the suffixes.
    // FAKE: four times the same test; it keeps the original's comparisons of the kind.
    if (kind == data::WEAPON_ELEMENT_HAMMER) {
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    } else if (kind == data::WEAPON_ELEMENT_JUMP) {
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    } else if (kind == data::WEAPON_ELEMENT_PARTY) {
        if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
            out->append("_IceOutside");
        }
        return;
    }
    if (pattern != DAMAGE_PATTERN_STATUS && target->checkStatus(STATUS_FREEZE)) {
        out->append("_IceOutside");
    }
}

/** The storage of a sound name that one of the functions above constructs in place. */
struct SoundNameBuffer {
    union {
        std::string m_Name;
    };
    SoundNameBuffer() {}
    ~SoundNameBuffer() { m_Name.~basic_string(); }
};

/** Where `part` of `target` is hit (BTLUNIT::getHitPos): the part's position with its hit offsets. */
static inline math::Vec3 PartHitPos(unit::BTLUNIT* target, unit::UNITPARTS* part) {
    s32 dir = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
    f32 x, y, z;
    part->getPosition(&x, &y, &z);
    x += part->m_HitBaseOffset.get_x() * target->m_StatusMg * dir;
    y += part->m_HitBaseOffset.get_y() * target->m_StatusMg;
    z += part->m_HitBaseOffset.get_z() * target->m_StatusMg;
    x += target->m_StatusMg * part->m_HitOffset.get_x() * dir;
    y += target->m_StatusMg * part->m_HitOffset.get_y();
    z += target->m_StatusMg * part->m_HitOffset.get_z();
    return math::Vec3(x, y, z);
}

/**
 * The sounds of a hit: the Pikkyoron badge's (SE_MAR_Badge_PikkyoronA to E), the element's
 * (SE_CMN_Enemy_Damage_Fire, _Ice, _Thunder, _Death and the SE_CMN_Party_ ones, _Toge) or the target's own,
 * named by MakeDamageSoundName and MakeDamageSoundExtra.
 */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void BattleDamageSound(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage,
                                                 s32 fpDamage, s32 statusResult, u32 result, u32 pattern, u32 soundKind, u32 soundFlags) {
    math::Vec3 pos = PartHitPos(target, part) * ui::g_DispScale;
    if (pattern == weapon::ATTACKPATTERN_ULTRA_HAMMER_FINISH || pattern == weapon::ATTACKPATTERN_NO_DAMAGE_FINISH) {
        return;
    }

    // The three bits of the BTL_CODE_FLAG_PIKKYORO_* values.
    switch (result & (7 << 24)) {
    case BTL_CODE_FLAG_PIKKYORO_A:
        snd::se::PlayPos("", "SE_MAR_Badge_PikkyoronA", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case BTL_CODE_FLAG_PIKKYORO_B:
        snd::se::PlayPos("", "SE_MAR_Badge_PikkyoronB", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case BTL_CODE_FLAG_PIKKYORO_C:
        snd::se::PlayPos("", "SE_MAR_Badge_PikkyoronC", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case BTL_CODE_FLAG_PIKKYORO_D:
        snd::se::PlayPos("", "SE_MAR_Badge_PikkyoronD", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case BTL_CODE_FLAG_PIKKYORO_E:
        snd::se::PlayPos("", "SE_MAR_Badge_PikkyoronE", pos.get_x(), pos.get_y(), pos.get_z(),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    default:
        break;
    }

    if (damage >= 1) {
        switch (target->m_KindId) {
        case UNITKIND_MARIO: {
            u32 code = result & 0xff;
            switch (code) {
            case BTL_CODE_DMG_FIRE:
            case BTL_CODE_COUNTERDMG_FIRE:
                snd::se::PlayPos("", "SE_MAR_Damage_Fire", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_COLD:
            case BTL_CODE_COUNTERDMG_ICE:
                snd::se::PlayPos("", "SE_MAR_Damage_Ice", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_THUNDER:
            case BTL_CODE_COUNTERDMG_THUNDER:
            case BTL_CODE_COUNTERDMG_BIRIBIRI:
                snd::se::PlayPos("", "SE_MAR_Damage_Thunder", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_COUNTERDMG_THORN_HEAD:
            case BTL_CODE_COUNTERDMG_THORN_FRONT:
            case BTL_CODE_COUNTERDMG_THORN_SIDE:
                snd::se::PlayPos("", "SE_MAR_Damage_Toge", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_DEATH:
                snd::se::PlayPos("", "SE_MAR_Damage_Death", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            default: {
                {
                    SoundNameBuffer name;
                    MakeDamageSoundName(&name.m_Name, attacker, target, target->m_UnitData->m_DamageSound,
                                        soundKind, pattern);
                    snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                {
                    SoundNameBuffer extra;
                    MakeDamageSoundExtra(&extra.m_Name, attacker, soundKind, soundFlags);
                    if (extra.m_Name != "") {
                        snd::se::PlayPos("", extra.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            }
            }
            if (code >= BTL_CODE_COUNTERDMG_THORN_HEAD && code <= BTL_CODE_COUNTERDMG_COUNTER) {
                if (target->m_UnitData->m_TogeSound != nullptr && target->m_UnitData->m_TogeSound[0] != '\0') {
                    snd::se::PlayPos("", target->m_UnitData->m_TogeSound, pos.get_x(), pos.get_y(),
                                     pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            break;
        }
        case UNITKIND_PARTY: {
            u32 code = result & 0xff;
            switch (code) {
            case BTL_CODE_DMG_FIRE:
            case BTL_CODE_COUNTERDMG_FIRE:
                snd::se::PlayPos("", "SE_CMN_Party_Damage_Fire", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_COLD:
            case BTL_CODE_COUNTERDMG_ICE:
                snd::se::PlayPos("", "SE_CMN_Party_Damage_Ice", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_THUNDER:
            case BTL_CODE_COUNTERDMG_THUNDER:
            case BTL_CODE_COUNTERDMG_BIRIBIRI:
                snd::se::PlayPos("", "SE_CMN_Party_Damage_Thunder", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_COUNTERDMG_THORN_HEAD:
            case BTL_CODE_COUNTERDMG_THORN_FRONT:
            case BTL_CODE_COUNTERDMG_THORN_SIDE:
                snd::se::PlayPos("", "SE_CMN_Party_Damage_Toge", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_DEATH:
                snd::se::PlayPos("", "SE_CMN_Party_Damage_Death", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            default: {
                {
                    SoundNameBuffer name;
                    MakeDamageSoundName(&name.m_Name, attacker, target, target->m_UnitData->m_DamageSound,
                                        soundKind, pattern);
                    snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                {
                    SoundNameBuffer extra;
                    MakeDamageSoundExtra(&extra.m_Name, attacker, soundKind, soundFlags);
                    if (extra.m_Name != "") {
                        snd::se::PlayPos("", extra.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            }
            }
            if (code >= BTL_CODE_COUNTERDMG_THORN_HEAD && code <= BTL_CODE_COUNTERDMG_COUNTER) {
                if (target->m_UnitData->m_TogeSound != nullptr && target->m_UnitData->m_TogeSound[0] != '\0') {
                    snd::se::PlayPos("", target->m_UnitData->m_TogeSound, pos.get_x(), pos.get_y(),
                                     pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            break;
        }
        case UNITKIND_ENEMY: {
            u32 code = result & 0xff;
            switch (code) {
            case BTL_CODE_DMG_FIRE:
            case BTL_CODE_COUNTERDMG_FIRE:
                snd::se::PlayPos("", "SE_CMN_Enemy_Damage_Fire", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_COLD:
            case BTL_CODE_COUNTERDMG_ICE:
                snd::se::PlayPos("", "SE_CMN_Enemy_Damage_Ice", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_THUNDER:
            case BTL_CODE_COUNTERDMG_THUNDER:
            case BTL_CODE_COUNTERDMG_BIRIBIRI:
                snd::se::PlayPos("", "SE_CMN_Enemy_Damage_Thunder", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case BTL_CODE_DMG_DEATH:
                snd::se::PlayPos("", "SE_CMN_Enemy_Damage_Death", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            default: {
                {
                    SoundNameBuffer name;
                    MakeDamageSoundName(&name.m_Name, attacker, target, target->m_UnitData->m_DamageSound,
                                        soundKind, pattern);
                    snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                {
                    SoundNameBuffer extra;
                    MakeDamageSoundExtra(&extra.m_Name, attacker, soundKind, soundFlags);
                    if (extra.m_Name != "") {
                        snd::se::PlayPos("", extra.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            }
            }
            if (code >= BTL_CODE_COUNTERDMG_THORN_HEAD && code <= BTL_CODE_COUNTERDMG_COUNTER) {
                if (target->m_UnitData->m_TogeSound != nullptr && target->m_UnitData->m_TogeSound[0] != '\0') {
                    snd::se::PlayPos("", target->m_UnitData->m_TogeSound, pos.get_x(), pos.get_y(),
                                     pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            break;
        }
        default:
            break;
        }
    }
    if (fpDamage >= 1) {
        if (target->m_Belong == unit::BTL_BELONG_PLAYER) {
            snd::se::PlayPos("", "SE_MAR_Damage_Normal", pos.get_x(), pos.get_y(), pos.get_z(),
                             snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (damage == 0 && fpDamage == 0 && statusResult == 0) {
        if (pattern != weapon::ATTACKPATTERN_DAMAGE_MOTION && pattern != weapon::ATTACKPATTERN_DAMAGE_MOTION_BLOW &&
            pattern != weapon::ATTACKPATTERN_CHUCHURINA_ITEMSTEAL &&
            pattern != weapon::ATTACKPATTERN_CHUCHURINA_BINTA_L &&
            pattern != weapon::ATTACKPATTERN_CHUCHURINA_BINTA_R) {
            switch (target->m_KindId) {
            case UNITKIND_MARIO: {
                SoundNameBuffer name;
                MakeNoDamageSoundName(&name.m_Name, target, target->m_UnitData->m_NoDamageSound, soundKind,
                                      pattern);
                snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            case UNITKIND_PARTY: {
                SoundNameBuffer name;
                MakeNoDamageSoundName(&name.m_Name, target, target->m_UnitData->m_NoDamageSound, soundKind,
                                      pattern);
                snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            case UNITKIND_ENEMY: {
                SoundNameBuffer name;
                MakeNoDamageSoundName(&name.m_Name, target, target->m_UnitData->m_NoDamageSound, soundKind,
                                      pattern);
                snd::se::PlayPos("", name.m_Name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            default:
                break;
            }
        }
    }
}

/**
 * Sets BTL_CODE_FLAG_EMERGENCY_REVIVAL in `flags` when `unit` has a Life Shroom to get up with: Mario and his
 * partner when the pouch has one, any other unit when it holds one.
 */
// FAKE: inline: the original has one of BattleCheckDamage's two uses inlined and calls it for the other.
inline void CheckDamageCodeEmergencyRevival(unit::BTLUNIT* unit, u32* flags) {
    if (unit->m_KindId == UNITKIND_MARIO) {
        if (pouch::g_PouchData->checkItem("ITEM_USE_KINKYUU_KINOKO") > 0) {
            *flags |= BTL_CODE_FLAG_EMERGENCY_REVIVAL;
        }
    } else if (unit->m_KindId == UNITKIND_PARTY) {
        if (pouch::g_PouchData->checkItem("ITEM_USE_KINKYUU_KINOKO") > 0) {
            *flags |= BTL_CODE_FLAG_EMERGENCY_REVIVAL;
        }
    } else {
        const char* itemName = unit->m_PossessionItem.c_str();
        u32 hash = snd::fnd::CalcCrc32(itemName, 0);
        const fld::item::ItemData* item = (*fld::data::g_ItemFind.SearchHash(itemName, hash))->m_Data;
        if (strcmp(item->id, "ITEM_USE_KINKYUU_KINOKO") == 0) {
            *flags |= BTL_CODE_FLAG_EMERGENCY_REVIVAL;
        }
    }
}

/** The value of the battle parameter `name`, straight from the parameter table. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) f32 FindParamValue(const char* name) {
    data::ParamData* param = static_cast<data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/**
 * Gives `target` every status that `weapon` sets, through BattleSetStatusDamage with the weapon's turns, strength
 * and chance. More than one of the badge the attack comes from (Tiny Stomp, Sleepy Stomp, Soft Stomp, Head Rattle,
 * Ice Smash) makes the status last longer; more than one Charge badge makes the charge stronger, up to 9. None with
 * BTL_CODE_FLAG_ACFAIL_NO_EFFECT in `flags`. Returns STATUS_RESULT_*.
 */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) u32 BattleSetStatusDamageFromWeapon(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                                                              data::WEAPON* weapon, u32 flags) {
    u32 result = 0;
    if ((flags & BTL_CODE_FLAG_ACFAIL_NO_EFFECT) != 0) {
        return 0;
    }

    for (u32 type = 0; type < STATUS_NORMAL; type++) {
        s32 turn = 0;
        s32 strength = 0;

        switch (type) {
        case STATUS_ALLERGY:
            turn = weapon->m_AllergyTurn;
            strength = turn;
            break;
        case STATUS_SLEEP:
            turn = weapon->m_SleepTurn;
            strength = turn;
            break;
        case STATUS_STAN:
            turn = weapon->m_StopTurn;
            strength = turn;
            break;
        case STATUS_GURUGURU:
            turn = weapon->m_GuruguruTurn;
            strength = turn;
            break;
        case STATUS_POISON: {
            s32 minTurn = weapon->m_PoisonTurnMin;
            turn = Irand(weapon->m_PoisonTurn - minTurn + 1) + minTurn;
            strength = weapon->m_PoisonStrength;
            break;
        }
        case STATUS_CONFUSION:
            turn = weapon->m_KonranTurn;
            strength = turn;
            break;
        case STATUS_BIRIBIRI:
            turn = weapon->m_BiribiriTurn;
            strength = turn;
            break;
        case STATUS_DODGE:
            turn = weapon->m_YokeyokeTurn;
            strength = turn;
            break;
        case STATUS_FIRE:
            turn = weapon->m_FireTurn;
            strength = turn;
            break;
        case STATUS_FREEZE:
            turn = weapon->m_FreezeTurn;
            strength = turn;
            break;
        case STATUS_BIG:
            if (weapon->m_SizeChangeStrength > 0) {
                turn = weapon->m_SizeChangeTurn;
                strength = weapon->m_SizeChangeStrength;
            }
            break;
        case STATUS_SMALL:
            if (weapon->m_SizeChangeStrength < 0) {
                turn = weapon->m_SizeChangeTurn;
                strength = weapon->m_SizeChangeStrength;
            }
            break;
        case STATUS_TUYOTUYO:
            if (weapon->m_AttackChangeStrength > 0) {
                turn = weapon->m_AttackChangeTurn;
                strength = weapon->m_AttackChangeStrength;
            }
            break;
        case STATUS_YOWAYOWA:
            if (weapon->m_AttackChangeStrength < 0) {
                turn = weapon->m_AttackChangeTurn;
                strength = weapon->m_AttackChangeStrength;
            }
            break;
        case STATUS_HARD:
            if (weapon->m_DefenceChangeStrength > 0) {
                turn = weapon->m_DefenceChangeTurn;
                strength = weapon->m_DefenceChangeStrength;
            }
            break;
        case STATUS_SOFT:
            if (weapon->m_DefenceChangeStrength < 0) {
                turn = weapon->m_DefenceChangeTurn;
                strength = weapon->m_DefenceChangeStrength;
            }
            break;
        case STATUS_CHARGE:
            turn = weapon->m_ChargeTurn;
            strength = turn;
            break;
        case STATUS_TRANS:
            turn = weapon->m_TransTurn;
            strength = turn;
            break;
        case STATUS_QUICK:
            turn = weapon->m_QuickTurn;
            strength = turn;
            break;
        case STATUS_SLOW:
            turn = weapon->m_SlowTurn;
            strength = turn;
            break;
        case STATUS_COUNTER:
            turn = weapon->m_CounterTurn;
            strength = turn;
            break;
        case STATUS_BOMB_COUNTER:
            turn = weapon->m_BombCounterTurn;
            strength = turn;
            break;
        case STATUS_REGENERATION_HP:
            turn = weapon->m_RegenerationHpTurn;
            strength = weapon->m_RegenerationHpStrength;
            break;
        case STATUS_REGENERATION_FP:
            turn = weapon->m_RegenerationFpTurn;
            strength = weapon->m_RegenerationFpStrength;
            break;
        case STATUS_DEAD:
            turn = weapon->m_KillRate;
            strength = turn;
            break;
        case STATUS_MAJINAI_POWERUP:
            turn = weapon->m_MajinaiPowerUpRate;
            strength = static_cast<s32>(FindParamValue("MAJINAI_UP_POWER"));
            break;
        case STATUS_MAJINAI_DEFENSEUP:
            turn = weapon->m_MajinaiDefenseUpRate;
            strength = static_cast<s32>(FindParamValue("MAJINAI_UP_DEFENCE"));
            break;
        default:
            break;
        }

        const char* itemId = weapon->m_ItemId;
        u32 hash = snd::fnd::CalcCrc32(itemId, 0);
        const fld::item::ItemData* itemData = (*fld::data::g_ItemFind.SearchHash(itemId, hash))->m_Data;
        if (itemData->kind >= fld::item::ITEM_KIND_BADGE_JUMP &&
            itemData->kind <= fld::item::ITEM_KIND_BADGE_OTHER) {
            const char* badgeName = itemData->id;
            s32 count = pouch::g_PouchData->equipCheckBadge(badgeName);
            if (count >= 1) {
                if (strcmp(badgeName, "ITEM_BADGE_MINIMINI_FUMI") == 0) {
                    if (type == STATUS_SMALL) {
                        turn += count * 2 - 2;
                    }
                } else if (strcmp(badgeName, "ITEM_BADGE_NEMURASE_FUMI") == 0) {
                    if (type == STATUS_SLEEP) {
                        turn += count * 2 - 2;
                    }
                } else if (strcmp(badgeName, "ITEM_BADGE_FUNYAFUNYA_JUMP") == 0) {
                    if (type == STATUS_SOFT) {
                        turn += count * 2 - 2;
                    }
                } else if (strcmp(badgeName, "ITEM_BADGE_CONFUSE_HAMMER") == 0) {
                    if (type == STATUS_CONFUSION) {
                        turn += count * 2 - 2;
                    }
                } else if (strcmp(badgeName, "ITEM_BADGE_ICE_NAGURI") == 0) {
                    if (type == STATUS_FREEZE) {
                        turn += count * 2 - 2;
                    }
                }
            }
        }

        if (type == STATUS_CHARGE) {
            s32 count;
            if (data::GetWeapon(g_WeaponNormalCharge) == weapon || data::GetWeapon(g_WeaponNormalChargeP) == weapon) {
                count = pouch::g_PouchData->equipCheckBadge(
                    attacker->m_KindId == UNITKIND_MARIO ? "ITEM_BADGE_CHARGE" : "ITEM_BADGE_CHARGE_P");
                if (count >= 2) {
                    strength = strength + count - 1;
                }
            } else if (data::GetWeapon(g_WeaponSuperCharge) == weapon ||
                       data::GetWeapon(g_WeaponSuperChargeP) == weapon) {
                count = pouch::g_PouchData->equipCheckBadge(
                    attacker->m_KindId == UNITKIND_MARIO ? "ITEM_BADGE_SUPER_CHARGE" : "ITEM_BADGE_SUPER_CHARGE_P");
                if (count >= 2) {
                    strength = strength + count * 2 - 2;
                }
            }
            if (strength > 9) {
                strength = 9;
            }
        }

        s32 rate = 0;
        switch (type) {
        case STATUS_ALLERGY:
            rate = weapon->m_AllergyRate;
            break;
        case STATUS_SLEEP:
            rate = weapon->m_SleepRate;
            break;
        case STATUS_STAN:
            rate = weapon->m_StopRate;
            break;
        case STATUS_GURUGURU:
            rate = weapon->m_GuruguruRate;
            break;
        case STATUS_POISON:
            rate = weapon->m_PoisonRate;
            break;
        case STATUS_CONFUSION:
            rate = weapon->m_KonranRate;
            break;
        case STATUS_BIRIBIRI:
            rate = weapon->m_BiribiriRate;
            break;
        case STATUS_DODGE:
            rate = weapon->m_YokeyokeRate;
            break;
        case STATUS_FIRE:
            rate = weapon->m_FireRate;
            break;
        case STATUS_FREEZE:
            rate = weapon->m_FreezeRate;
            break;
        case STATUS_BIG:
            if (weapon->m_SizeChangeStrength >= 1) {
                rate = weapon->m_SizeChangeRate;
            }
            break;
        case STATUS_SMALL:
            if (weapon->m_SizeChangeStrength <= 0) {
                rate = weapon->m_SizeChangeRate;
            }
            break;
        case STATUS_TUYOTUYO:
            if (weapon->m_AttackChangeStrength >= 1) {
                rate = weapon->m_AttackChangeRate;
            }
            break;
        case STATUS_YOWAYOWA:
            if (weapon->m_AttackChangeStrength <= 0) {
                rate = weapon->m_AttackChangeRate;
            }
            break;
        case STATUS_HARD:
            if (weapon->m_DefenceChangeStrength >= 1) {
                rate = weapon->m_DefenceChangeRate;
            }
            break;
        case STATUS_SOFT:
            if (weapon->m_DefenceChangeStrength <= 0) {
                rate = weapon->m_DefenceChangeRate;
            }
            break;
        case STATUS_CHARGE:
            rate = weapon->m_ChargeTurn != 0 ? 100 : 0;
            break;
        case STATUS_TRANS:
            rate = weapon->m_TransRate;
            break;
        case STATUS_QUICK:
            rate = weapon->m_QuickRate;
            break;
        case STATUS_SLOW:
            rate = weapon->m_SlowRate;
            break;
        case STATUS_COUNTER:
            rate = weapon->m_CounterTurn != 0 ? 100 : 0;
            break;
        case STATUS_BOMB_COUNTER:
            rate = weapon->m_BombCounterTurn > 0 ? 100 : 0;
            break;
        case STATUS_REGENERATION_HP:
            rate = weapon->m_RegenerationHpTurn > 0 ? 100 : 0;
            break;
        case STATUS_REGENERATION_FP:
            rate = weapon->m_RegenerationFpTurn > 0 ? 100 : 0;
            break;
        case STATUS_TERROR:
            rate = weapon->m_BikkuriRate;
            break;
        case STATUS_BLOW:
            rate = weapon->m_BlowRate;
            break;
        case STATUS_DEAD:
            rate = weapon->m_KillRate;
            break;
        case STATUS_MAJINAI_POWERUP:
        case STATUS_MAJINAI_DEFENSEUP:
            rate = 100;
            break;
        default:
            break;
        }

        s32 levelDiff = 0;
        switch (type) {
        case STATUS_BIG:
            if (turn == 0 && strength == 0) {
                continue;
            }
            break;
        case STATUS_TUYOTUYO:
            if (turn == 0 && strength == 0) {
                continue;
            }
            break;
        case STATUS_HARD:
            if (turn == 0 && strength == 0) {
                continue;
            }
            break;
        case STATUS_BLOW:
            if (rate > 0) {
                levelDiff = attacker->m_Rank - target->m_Rank;
            }
            break;
        }
        if (BattleSetStatusDamage(&result, attacker, target, part, weapon->m_SpecialFlags, type, rate, levelDiff, turn,
                                  strength) &&
            type == STATUS_TRANS) {
            part->m_AnimeFlags = (part->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) | disp::BTL_ANMFLG_CHANGE_TRG;
            part->m_MotionSpeed = 1.0f;
        }
    }
    return result;
}

/**
 * Gives `unit` the status `type` for `turn` turns at `strength`, with a chance of `rate` in a hundred times its
 * resistance plus `levelDiff`: the effect (Eff_CMN_BTL_Condition_*), the sound and the announcement, or the miss
 * effect. Adds STATUS_RESULT_* to `result`. False when the unit is safe from the status or the chance failed.
 */
bool BattleSetStatusDamage(u32* result, unit::BTLUNIT* attacker, unit::BTLUNIT* unit, unit::UNITPARTS* part,
                           u32 special, u32 type, s32 rate, s32 levelDiff, s32 turn, u32 strength) {
    // Statuses a part with PARTSATTR_Immunity is safe from.
    auto isImmuneStatus = [](u32 t) -> bool {
        switch (t) {
        case STATUS_ALLERGY:
        case STATUS_SLEEP:
        case STATUS_STAN:
        case STATUS_GURUGURU:
        case STATUS_POISON:
        case STATUS_CONFUSION:
        case STATUS_FIRE:
        case STATUS_FREEZE:
        case STATUS_SMALL:
        case STATUS_YOWAYOWA:
        case STATUS_SOFT:
        case STATUS_SLOW:
        case STATUS_TERROR:
        case STATUS_BLOW:
        case STATUS_DEAD:
            return true;
        default:
            return false;
        }
    };
    // Statuses the Itumo Genki badge (m_BadgeItumoGenki) keeps off.
    auto isBadStatus = [](u32 t) -> bool {
        switch (t) {
        case STATUS_SLEEP:
        case STATUS_STAN:
        case STATUS_GURUGURU:
        case STATUS_POISON:
        case STATUS_CONFUSION:
        case STATUS_FIRE:
        case STATUS_FREEZE:
        case STATUS_SMALL:
        case STATUS_YOWAYOWA:
        case STATUS_SOFT:
        case STATUS_DEAD:
            return true;
        default:
            return false;
        }
    };
    bool isCure = (turn == 0);
    if (isCure && type != STATUS_TERROR && type != STATUS_BLOW) {
        return false;
    }
    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
        *result |= STATUS_RESULT_NONE_AC_MASTER;
        return false;
    }

    s32 oldCharge;
    unit->getStatus(STATUS_CHARGE, nullptr, &oldCharge);

    switch (type) {
    case STATUS_ALLERGY:
    case STATUS_QUICK:
    case STATUS_SLOW:
    case STATUS_COUNTER:
        isCure = (turn <= 0);
        break;
    case STATUS_SLEEP:
    case STATUS_STAN:
    case STATUS_GURUGURU:
    case STATUS_POISON:
    case STATUS_CONFUSION:
    case STATUS_BIRIBIRI:
    case STATUS_DODGE:
    case STATUS_FIRE:
    case STATUS_FREEZE:
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
    case STATUS_TUYOTUYO:
    case STATUS_YOWAYOWA:
    case STATUS_HARD:
    case STATUS_SOFT:
        isCure = (strength == 0);
        break;
    case STATUS_CHARGE:
        isCure = (static_cast<s32>(strength) < 0);
        break;
    default:
        isCure = false;
        break;
    }

    if ((part->m_Attribute & unit::PARTSATTR_Invincible) && rate > 0) {
        if (isCure) {
            return false;
        }
        StatusMissEffectSet(unit, type);
        return false;
    }
    if ((part->m_Attribute & unit::PARTSATTR_Allergy) && rate > 0) {
        if (isCure) {
            return false;
        }
        StatusMissEffectSet(unit, type);
        return false;
    }

    {
        s32 allergyTurn;
        s32 allergyPower;
        unit->getStatus(STATUS_ALLERGY, &allergyTurn, &allergyPower);
        if (allergyTurn != 0 && !isCure && rate > 0) {
            StatusMissEffectSet(unit, type);
            return false;
        }
    }

    if ((part->m_Attribute & unit::PARTSATTR_Immunity) &&
        isImmuneStatus(type)) {
        if (!(isCure || rate == 0)) {
            StatusMissEffectSet(unit, type);
            return false;
        }
    }

    if (unit->m_BadgeItumoGenki != 0 &&
        isBadStatus(type)) {
        if (rate > 0) {
            StatusMissEffectSet(unit, type);
        }
        return false;
    }

    if (type == STATUS_FIRE && unit->m_BadgeIcenoChikara != 0) {
        if (rate > 0) {
            StatusMissEffectSet(unit, STATUS_FIRE);
        }
        return false;
    }

    if (rate < 1) {
        return false;
    }

    s32 resist;
    if (type == STATUS_CONFUSION) {
        if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0 &&
            (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY)) {
            rate = 0;
        }
        resist = unit->m_Regist->m_Values[data::REGIST_CONFUSION];
    } else {
        resist = GetRegistStatus(unit->m_Regist->m_Values, type);
    }

    if (!(special & data::WEAPON_SPECIAL_FLAG_IGNORE_RESIST) || resist == 0) {
        rate = (rate * resist) / 100;
        if (!(special & data::WEAPON_SPECIAL_FLAG_IGNORE_RESIST) && resist > 0) {
            rate += levelDiff;
        }
    }

    if (Rand100() >= rate) {
        StatusMissEffectSet(unit, type);
        return false;
    }

    auto isBuffStatus = [](u32 t) {
        return t == STATUS_BIRIBIRI || t == STATUS_DODGE || t == STATUS_BIG || t == STATUS_TUYOTUYO ||
               t == STATUS_HARD || t == STATUS_CHARGE || t == STATUS_TRANS || t == STATUS_QUICK ||
               t == STATUS_COUNTER || t == STATUS_BOMB_COUNTER || t == STATUS_REGENERATION_HP ||
               t == STATUS_REGENERATION_FP || t == STATUS_MAJINAI_POWERUP || t == STATUS_MAJINAI_DEFENSEUP;
    };

    bool playSeAndVib;
    {
        s32 curTurn;
        s32 curStrength;

        switch (type) {
        case STATUS_SLEEP:
            *result |= STATUS_RESULT_SLEEP;
            break;
        case STATUS_TERROR:
            *result |= STATUS_RESULT_TERROR;
            goto applied_set_result;
        case STATUS_BLOW:
            if (turn <= 0) {
                *result |= STATUS_RESULT_BLOW | STATUS_RESULT_GOOD;
            } else {
                *result |= STATUS_RESULT_BLOW | STATUS_RESULT_BAD;
            }
            goto canceled_status;
        case STATUS_DEAD:
            *result |= STATUS_RESULT_DEAD;
            break;
        default:
            break;
        }

        if (unit->setStatus(type, turn, strength)) {
            if (type == STATUS_FIRE) {
                unit->m_Status.m_KindId = 0;
                if (attacker != nullptr) {
                    unit->m_Status.m_KindId = attacker->m_KindId;
                }
            } else if (isBuffStatus(type)) {
                *result |= STATUS_RESULT_GOOD;
                goto applied_status;
            } else if (type == STATUS_FREEZE) {
                unit->m_Status.m_FreezeKindId = 0;
                if (attacker != nullptr) {
                    unit->m_Status.m_FreezeKindId = attacker->m_KindId;
                }
            }
        applied_set_result:
            if (turn <= 0) {
                *result |= STATUS_RESULT_GOOD;
            } else {
                *result |= STATUS_RESULT_BAD;
            }
            goto applied_status;
        } else {
            if (isBuffStatus(type)) {
                *result |= STATUS_RESULT_GOOD;
            } else if (turn > 0) {
                *result |= STATUS_RESULT_BAD;
            } else {
                *result |= STATUS_RESULT_GOOD;
            }
            goto canceled_status;
        }

    applied_status:
        {
            f32 ex = unit->m_Position.get_x();
            f32 ey = unit->m_Position.get_y();
            f32 ez = unit->m_Position.get_z();
            ex += unit->m_StatusEffectOffset.get_x() * unit->m_StatusMg;
            if (unit->m_Attribute & unit::UNITATTR_Ceil) {
                if (unit->m_Kind == "UNITKIND_ENEMY_BASABASA" || unit->m_Kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
                    unit->m_Kind == "UNITKIND_ENEMY_BASABASA_GREEN") {
                    ey -= unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
                } else {
                    ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
                }
            } else {
                ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
            }
            ez += unit->m_StatusMg * unit->m_StatusEffectOffset.get_z();

            s32 markKind;

            switch (type) {
            case STATUS_SLEEP:
                effect::Entry(g_BattleWork->m_EffectManager, "sleep", "Eff_CMN_BTL_Condition_Sleep",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_CONFUSION:
                effect::Entry(g_BattleWork->m_EffectManager, "confusion", "Eff_CMN_BTL_Condition_Confusion",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_STAN:
                effect::Entry(g_BattleWork->m_EffectManager, "stan", "Eff_CMN_BTL_Condition_Stop",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_GURUGURU:
                effect::Entry(g_BattleWork->m_EffectManager, "guruguru", "Eff_CMN_BTL_Condition_Round",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_POISON:
                effect::Entry(g_BattleWork->m_EffectManager, "poison", "Eff_CMN_BTL_Condition_Poison",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_BIRIBIRI:
                effect::Entry(g_BattleWork->m_EffectManager, "sleep", "Eff_CMN_BTL_Condition_Spark_Wave",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_CHARGE:
                effect::Entry(g_BattleWork->m_EffectManager, "charge", "Eff_CMN_BTL_Condition_Charge",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                unit->getStatus(STATUS_CHARGE, &curTurn, &curStrength);
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(
                    ui::UIUpDown::UP_DOWN_KIND_ATTACK_UP, curStrength, ex, ey + 40.0f, ez);
                break;
            case STATUS_BOMB_COUNTER:
                effect::Entry(g_BattleWork->m_EffectManager, "counter", "Eff_CMN_BTL_Condition_Bomb",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_COUNTER:
                effect::Entry(g_BattleWork->m_EffectManager, "counter", "Eff_CMN_BTL_Condition_Revenge",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_BIG:
                effect::Entry(g_BattleWork->m_EffectManager, "counter", "Eff_CMN_BTL_Condition_Big",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                markKind = ui::UIUpDown::UP_DOWN_KIND_ATTACK_UP;
                goto ui_updown_size_pow;
            case STATUS_SMALL:
                effect::Entry(g_BattleWork->m_EffectManager, "small", "Eff_CMN_BTL_Condition_Minimini",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                markKind = ui::UIUpDown::UP_DOWN_KIND_ATTACK_DOWN;
                goto ui_updown_size_pow;
            case STATUS_TUYOTUYO:
                effect::Entry(g_BattleWork->m_EffectManager, "tuyotuyo", "Eff_CMN_BTL_Condition_Strong",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                markKind = ui::UIUpDown::UP_DOWN_KIND_ATTACK_UP;
                goto ui_updown_size_pow;
            case STATUS_YOWAYOWA:
                effect::Entry(g_BattleWork->m_EffectManager, "small", "Eff_CMN_BTL_Condition_Yowayowa",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                markKind = ui::UIUpDown::UP_DOWN_KIND_ATTACK_DOWN;
            ui_updown_size_pow:
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(markKind, strength, ex, ey + 40.0f, ez);
                break;
            case STATUS_HARD:
                effect::Entry(g_BattleWork->m_EffectManager, "hard", "Eff_CMN_BTL_Condition_Curing",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(
                    ui::UIUpDown::UP_DOWN_KIND_DEFENSE_UP, strength, ex, ey + 40.0f, ez);
                break;
            case STATUS_SOFT:
                effect::Entry(g_BattleWork->m_EffectManager, "soft", "Eff_CMN_BTL_Condition_Soft",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(
                    ui::UIUpDown::UP_DOWN_KIND_DEFENSE_DOWN, strength, ex, ey + 40.0f, ez);
                break;
            case STATUS_QUICK:
                effect::Entry(g_BattleWork->m_EffectManager, "quick", "Eff_CMN_BTL_Condition_Fast",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_SLOW:
                effect::Entry(g_BattleWork->m_EffectManager, "slow", "Eff_CMN_BTL_Condition_Curse",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_FIRE:
                effect::Entry(g_BattleWork->m_EffectManager, "fire", "Eff_CMN_BTL_Condition_Fire",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_FREEZE:
                effect::Entry(g_BattleWork->m_EffectManager, "freeze", "Eff_CMN_BTL_Condition_Ice",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_ALLERGY:
                effect::Entry(g_BattleWork->m_EffectManager, "allergy", "Eff_CMN_BTL_Condition_Invalid",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_TRANS:
                effect::Entry(g_BattleWork->m_EffectManager, "trans", "Eff_CMN_BTL_Condition_Transparent",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_REGENERATION_HP:
                effect::Entry(g_BattleWork->m_EffectManager, "hp", "Eff_CMN_BTL_Condition_Hpup",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_REGENERATION_FP:
                effect::Entry(g_BattleWork->m_EffectManager, "fp", "Eff_CMN_BTL_Condition_Fpup",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_DODGE:
                effect::Entry(g_BattleWork->m_EffectManager, "dodge", "Eff_CMN_BTL_Condition_Avoid",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_TERROR:
                effect::Entry(g_BattleWork->m_EffectManager, "dead", "Eff_CMN_BTL_Condition_Fear",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_DEAD:
                effect::Entry(g_BattleWork->m_EffectManager, "dead", "Eff_CMN_BTL_Condition_Black",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_MAJINAI_POWERUP:
                effect::Entry(g_BattleWork->m_EffectManager, "tuyotuyo", "Eff_CMN_BTL_Condition_Strong",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(
                    ui::UIUpDown::UP_DOWN_KIND_ATTACK_UP, strength, ex, ey + 40.0f, ez);
                break;
            case STATUS_MAJINAI_DEFENSEUP:
                effect::Entry(g_BattleWork->m_EffectManager, "hard", "Eff_CMN_BTL_Condition_Curing",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                g_BattleWork->m_UIManager->getUI<ui::UIUpDown>()->entryMark(
                    ui::UIUpDown::UP_DOWN_KIND_DEFENSE_UP, strength, ex, ey + 40.0f, ez);
                break;
            default:
                break;
            }

            goto check_status;
        }

    canceled_status:
        {
            f32 ex = unit->m_Position.get_x();
            f32 ey = unit->m_Position.get_y();
            f32 ez = unit->m_Position.get_z();
            ex += unit->m_StatusEffectOffset.get_x() * unit->m_StatusMg;
            if (unit->m_Attribute & unit::UNITATTR_Ceil) {
                if (unit->m_Kind == "UNITKIND_ENEMY_BASABASA" || unit->m_Kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
                    unit->m_Kind == "UNITKIND_ENEMY_BASABASA_GREEN") {
                    ey -= unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
                } else {
                    ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
                }
            } else {
                ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
            }
            ez += unit->m_StatusMg * unit->m_StatusEffectOffset.get_z();
            switch (type) {
            case STATUS_FIRE:
                effect::Entry(g_BattleWork->m_EffectManager, "fire", "Eff_CMN_BTL_Condition_Fire",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_FREEZE: {
                f32 px, py, pz;
                unit::Model* model = part->m_Model.get();
                if (model != nullptr && model->m_Placement != nullptr) {
                    const math::Vec3& pos = model->m_Placement->m_Position;
                    f32 x = pos.get_x();
                    f32 y = pos.get_y();
                    f32 z = pos.get_z();
                    px = x / ui::g_DispScale;
                    py = y / ui::g_DispScale;
                    pz = z / ui::g_DispScale;
                } else {
                    part->getPosition(&px, &py, &pz);
                }
                f32 mg = unit->m_StatusMg;
                const math::Vec3& fireOff = unit->m_UnitData->m_FireEffectOffset;
                px += mg * fireOff.get_x();
                py += mg * fireOff.get_y() + unit->getBodyParts()->m_EffectOffsetY;
                pz += mg * fireOff.get_z();
                effect::Entry(g_BattleWork->m_EffectManager, "freeze", "Eff_CMN_BTL_Condition_Ice",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                effect::Entry(g_BattleWork->m_EffectManager, "steam", "Eff_CMN_BTL_Steam",
                              math::Vec3(px, py, pz) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                snd::se::PlayPos("", "SE_EFF_Fire_Vanish", ex * ui::g_DispScale, ey * ui::g_DispScale, ez * ui::g_DispScale,
                                 snd::Fade(0.0f), 0.0f, 1.0f);
                if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
                    snd::se::PlayPos("", "VIB_EFF_Fire_Vanish", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                     ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            }
            case STATUS_HARD:
                effect::Entry(g_BattleWork->m_EffectManager, "hard", "Eff_CMN_BTL_Condition_Curing",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                snd::se::PlayPos("", "SE_EFF_Funyafunya_to_Kachikachi", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                 ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
                    snd::se::PlayPos("", "VIB_EFF_Funyafunya_to_Normal", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                     ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            case STATUS_SOFT:
                effect::Entry(g_BattleWork->m_EffectManager, "soft", "Eff_CMN_BTL_Condition_Soft",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                snd::se::PlayPos("", "SE_EFF_Kachikachi_to_Funyafunya", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                 ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
                    snd::se::PlayPos("", "VIB_EFF_Kachikachi_to_Normal", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                     ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            case STATUS_QUICK:
                effect::Entry(g_BattleWork->m_EffectManager, "quick", "Eff_CMN_BTL_Condition_Fast",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_SLOW:
                effect::Entry(g_BattleWork->m_EffectManager, "slow", "Eff_CMN_BTL_Condition_Curse",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_BIG:
                effect::Entry(g_BattleWork->m_EffectManager, "counter", "Eff_CMN_BTL_Condition_Big",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
                    snd::se::PlayPos("", "VIB_EFF_Minimini_to_Normal", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                     ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            case STATUS_SMALL:
                effect::Entry(g_BattleWork->m_EffectManager, "small", "Eff_CMN_BTL_Condition_Minimini",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
                    snd::se::PlayPos("", "VIB_EFF_Dekadeka_to_Normal", ex * ui::g_DispScale, ey * ui::g_DispScale,
                                     ez * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            case STATUS_TUYOTUYO:
                effect::Entry(g_BattleWork->m_EffectManager, "tuyotuyo", "Eff_CMN_BTL_Condition_Strong",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case STATUS_YOWAYOWA:
                effect::Entry(g_BattleWork->m_EffectManager, "small", "Eff_CMN_BTL_Condition_Yowayowa",
                              math::Vec3(ex, ey, ez + 10.0f) * ui::g_DispScale, 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            default:
                break;
            }
            playSeAndVib = false;
            goto after_effect;
        }

    check_status:
        {
            unit->getStatus(type, &curTurn, &curStrength);
            playSeAndVib = false;
            switch (type) {
            case STATUS_ALLERGY:
            case STATUS_SLEEP:
            case STATUS_STAN:
            case STATUS_GURUGURU:
            case STATUS_CONFUSION:
            case STATUS_BIRIBIRI:
            case STATUS_DODGE:
            case STATUS_FIRE:
            case STATUS_FREEZE:
            case STATUS_BIG:
            case STATUS_SMALL:
            case STATUS_TUYOTUYO:
            case STATUS_YOWAYOWA:
            case STATUS_HARD:
            case STATUS_SOFT:
            case STATUS_TRANS:
            case STATUS_QUICK:
            case STATUS_SLOW:
            case STATUS_COUNTER:
            case STATUS_BOMB_COUNTER:
            case STATUS_REGENERATION_HP:
            case STATUS_REGENERATION_FP:
                if (curTurn > 0) {
                    BattleStatusChangeInfoSetAnnouce(unit, type, curTurn, 1);
                    BattleStatusChangeMsgSetAnnouce(unit, type, 1, curTurn, unit->m_StatusChangeSerial);
                    playSeAndVib = true;
                }
                break;
            case STATUS_POISON:
                if (curStrength > 0) {
                    BattleStatusChangeInfoSetAnnouce(unit, STATUS_POISON, curStrength, 1);
                    BattleStatusChangeMsgSetAnnouce(unit, STATUS_POISON, 1, curStrength, unit->m_StatusChangeSerial);
                    playSeAndVib = true;
                }
                break;
            case STATUS_CHARGE:
                if (curStrength >= 1) {
                    if (oldCharge == curStrength) {
                        BattleStatusChangeInfoSetAnnouce(unit, STATUS_CHARGE, curStrength, 0);
                        BattleStatusChangeMsgSetAnnouce(unit, STATUS_CHARGE, 0, 0, unit->m_StatusChangeSerial);
                    } else {
                        BattleStatusChangeInfoSetAnnouce(unit, STATUS_CHARGE, curStrength, 1);
                        BattleStatusChangeMsgSetAnnouce(unit, STATUS_CHARGE, 1, curStrength, unit->m_StatusChangeSerial);
                    }
                    playSeAndVib = true;
                }
                break;
            case STATUS_MAJINAI_POWERUP:
            case STATUS_MAJINAI_DEFENSEUP:
                playSeAndVib = true;
                break;
            default:
                break;
            }
        }
    }

after_effect:
    math::Vec3 hitPos;
    unit->getHitPos(part, &hitPos);
    hitPos *= ui::g_DispScale;
    f32 hx = hitPos.get_x();
    f32 hy = hitPos.get_y();
    f32 hz = hitPos.get_z();

    if (playSeAndVib) {
        switch (type) {
        case STATUS_SLEEP:
            snd::se::PlayPos("", "SE_EFF_Sleep", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_STAN:
            snd::se::PlayPos("", "SE_EFF_Stop", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_GURUGURU:
            snd::se::PlayPos("", "SE_EFF_Guruguru", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_CONFUSION:
            snd::se::PlayPos("", "SE_EFF_Confusion", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_POISON:
            snd::se::PlayPos("", "SE_EFF_Poison", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_DODGE:
            snd::se::PlayPos("", "SE_EFF_Yokeyoke", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_BIRIBIRI:
            snd::se::PlayPos("", "SE_EFF_Electric", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_BIG:
            snd::se::PlayPos("", "SE_EFF_Dekadeka", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_SMALL:
            snd::se::PlayPos("", "SE_EFF_Minimini", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_HARD:
            snd::se::PlayPos("", "SE_EFF_Kachikachi", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_SOFT:
            snd::se::PlayPos("", "SE_EFF_Funyafunya", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_SLOW:
            snd::se::PlayPos("", "SE_EFF_Slow", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_FIRE:
            snd::se::PlayPos("", "SE_EFF_Fire", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_FREEZE:
            snd::se::PlayPos("", "SE_EFF_Ice", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_QUICK:
            snd::se::PlayPos("", "SE_EFF_Fast", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_REGENERATION_HP:
            snd::se::PlayPos("", "SE_EFF_RegenerateHP", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_REGENERATION_FP:
            snd::se::PlayPos("", "SE_EFF_RegenerateFP", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_ALLERGY:
            snd::se::PlayPos("", "SE_EFF_Invalid", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_TUYOTUYO:
            snd::se::PlayPos("", "SE_EFF_Tsuyotsuyo", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_YOWAYOWA:
            snd::se::PlayPos("", "SE_EFF_Yowayowa", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_CHARGE:
            snd::se::PlayPos("", "SE_EFF_Charge", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_TRANS:
            snd::se::PlayPos("", "SE_EFF_Invisible", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_COUNTER:
            snd::se::PlayPos("", "SE_EFF_Counter", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_TERROR:
            snd::se::PlayPos("", "SE_EFF_Fear", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_BOMB_COUNTER:
            snd::se::PlayPos("", "SE_EFF_Counter", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_MAJINAI_POWERUP:
            snd::se::PlayPos("", "SE_EFF_Tsuyotsuyo", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case STATUS_MAJINAI_DEFENSEUP:
            snd::se::PlayPos("", "SE_EFF_Kachikachi", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        default:
            break;
        }

        if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
            switch (type) {
            case STATUS_SLEEP:
                snd::se::PlayPos("", "VIB_EFF_Sleep", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_CONFUSION:
                snd::se::PlayPos("", "VIB_EFF_Confusion", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_STAN:
                snd::se::PlayPos("", "VIB_EFF_Stop", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_GURUGURU:
                snd::se::PlayPos("", "VIB_EFF_Guruguru", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_POISON:
                snd::se::PlayPos("", "VIB_EFF_Poison", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_BIRIBIRI:
                snd::se::PlayPos("", "VIB_EFF_Electric", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_CHARGE:
                snd::se::PlayPos("", "VIB_EFF_Charge", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_BOMB_COUNTER:
                snd::se::PlayPos("", "VIB_EFF_Counter", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_COUNTER:
                snd::se::PlayPos("", "VIB_EFF_Counter", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_BIG:
                snd::se::PlayPos("", "VIB_EFF_Dekadeka", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_SMALL:
                snd::se::PlayPos("", "VIB_EFF_Minimini", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_TUYOTUYO:
                snd::se::PlayPos("", "VIB_EFF_Tsuyotsuyo", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_YOWAYOWA:
                snd::se::PlayPos("", "VIB_EFF_Yowayowa", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_HARD:
                snd::se::PlayPos("", "VIB_EFF_Kachikachi", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_SOFT:
                snd::se::PlayPos("", "VIB_EFF_Funyafunya", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_QUICK:
                snd::se::PlayPos("", "VIB_EFF_Fast", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_SLOW:
                snd::se::PlayPos("", "VIB_EFF_Slow", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_FIRE:
                snd::se::PlayPos("", "VIB_EFF_Fire", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_FREEZE:
                snd::se::PlayPos("", "VIB_EFF_Ice", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_ALLERGY:
                snd::se::PlayPos("", "VIB_EFF_Sleep", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_TRANS:
                snd::se::PlayPos("", "VIB_EFF_Invisible", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_REGENERATION_HP:
                snd::se::PlayPos("", "VIB_EFF_RegenerateHP", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_REGENERATION_FP:
                snd::se::PlayPos("", "VIB_EFF_RegenerateFP", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            case STATUS_DODGE:
                snd::se::PlayPos("", "VIB_EFF_Yokeyoke", hx, hy, hz, snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            default:
                break;
            }
        }
    }
    return 1;
}

/**
 * Whether `weapon` would hit part `part` of `target`, as BTL_CODE_PROPHECY_*: a hit, a miss, the lucky
 * badges, a unit that is transparent or hidden, spikes in front, or a dodge. A hit without a target or part.
 */
s32 BattlePreCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                         data::WEAPON* weapon, u32 flags) {
    if (target == nullptr || part == nullptr) {
        return BTL_CODE_PROPHECY_HIT;
    }
    u32 special = weapon->m_SpecialFlags;
    if (special & data::WEAPON_SPECIAL_FLAG_CHARGEABLE) {
        attacker->m_Token |= unit::UNITTOKEN_CHARGE_USED;
        special = weapon->m_SpecialFlags;
    }
    if ((part->m_Attribute & unit::PARTSATTR_MirageBody) && !(special & data::WEAPON_SPECIAL_FLAG_HIT_MIRAGE)) {
        return BTL_CODE_PROPHECY_MISS;
    }
    if (special & data::WEAPON_SPECIAL_FLAG_CANNOT_MISS) {
        // An attack that cannot miss.
        if ((special & data::WEAPON_SPECIAL_FLAG_MISS_HIDDEN) && (target->m_Attribute & unit::UNITATTR_Hide)) {
            return BTL_CODE_PROPHECY_TRANS;
        }
        return BTL_CODE_PROPHECY_HIT;
    }
    if (HasStatus(target, STATUS_TRANS) || (target->m_Attribute & unit::UNITATTR_Trans)) {
        return BTL_CODE_PROPHECY_TRANS;
    }
    u32 attr = target->m_Attribute;
    if (((attr & unit::UNITATTR_Dodge_All) && !(weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_MULTIPLE)) ||
        ((attr & unit::UNITATTR_Dodge_Jump) &&
         ((weapon->m_AttackFlags & data::WEAPON_ATTACK_FLAG_JUMP) || IsWeapon(weapon, "PARTY_WEAPON_PWD_NORMAL"))) ||
        ((attr & unit::UNITATTR_Dodge_Hammer) &&
         ((weapon->m_AttackFlags & data::WEAPON_ATTACK_FLAG_HAMMER) || IsWeapon(weapon, "MARIO_WEAPON_JISHIN_HAMMER") ||
          IsWeapon(weapon, "MARIO_WEAPON_HAMMER_NAGERU") || IsWeapon(weapon, "MARIO_WEAPON_HAMMER_NAGERU_FAILED") ||
          IsWeapon(weapon, "MARIO_WEAPON_FIRE_NAGURI") || IsWeapon(weapon, "MARIO_WEAPON_FIRE_NAGURI_FAILED") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_NORMAL_ATTACK") || IsWeapon(weapon, "PARTY_WEAPON_PNK_SYUBIBIN_KOURA") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_LV3_TSURANUKI") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_LV3_TSURANUKI_MISS") || IsWeapon(weapon, "PARTY_WEAPON_PWD_LV2") ||
          IsWeapon(weapon, "PARTY_WEAPON_PTR_NORMAL")))) {
        return BTL_CODE_PROPHECY_DODGE;
    }
    if (attr & unit::UNITATTR_Hide) {
        return BTL_CODE_PROPHECY_TRANS;
    }
    if ((part->m_CounterAttribute & unit::PARTSATTRCOUNTER_ThornFront) &&
        !(weapon->m_CounterResistFlags & data::WEAPON_COUNTER_RESIST_THORN_FRONT) &&
        attacker->m_BadgeTogeWoGuard == 0) {
        return BTL_CODE_PROPHECY_COUNTER_THORN_FRONT;
    }
    if (flags & BTL_CODE_FLAG_ALWAYS_HIT) {
        return BTL_CODE_PROPHECY_HIT;
    }
    // The lucky badges: each worn one dodges by its rate.
    if (target->m_BadgeTamaNiLucky > 0) {
        for (s32 i = target->m_BadgeTamaNiLucky; i > 0; i--) {
            s32 rate = static_cast<s32>(FindParamValue("AVOID_RATE_TAMANI_LUCKY"));
            if (Rand100() >= 100 - rate) {
                return BTL_CODE_PROPHECY_LUCKY;
            }
        }
    }
    if (target->m_BadgeKekkouLucky > 0) {
        for (s32 i = target->m_BadgeKekkouLucky; i > 0; i--) {
            s32 rate = static_cast<s32>(ParamValue("AVOID_RATE_KEKKOU_LUCKY"));
            if (Rand100() >= 100 - rate) {
                return BTL_CODE_PROPHECY_LUCKY;
            }
        }
    }
    if (target->m_Hp <= target->m_UnitData->m_DangerHp && target->m_BadgePinchDeLucky != 0) {
        f32 rate = ParamValue("AVOID_RATE_PINCH_LUCKY");
        for (s32 i = target->m_BadgePinchDeLucky; i > 0; i--) {
            if (Rand100() >= 100 - (s32)rate) {
                return BTL_CODE_PROPHECY_LUCKY;
            }
        }
    }
    if (HasStatus(target, STATUS_DODGE) && !HasStatus(target, STATUS_SLEEP) && !HasStatus(target, STATUS_STAN) &&
        !HasStatus(target, STATUS_FREEZE)) {
        s32 rate = (s32)ParamValue("YOKEYOKE_AVOID_RATE");
        if (Rand100() >= 100 - rate) {
            return BTL_CODE_PROPHECY_DODGE;
        }
    }
    // The weapon's accuracy, lowered by the attacker's dizziness and the fog.
    s32 accuracy = weapon->m_Accuracy;
    if (HasStatus(attacker, STATUS_GURUGURU)) {
        accuracy = accuracy * (s32)ParamValue("GURUGURU_DOWN_RATE") / 100;
    }
    StageWork* stage = g_BattleWork->m_StageWork;
    if (stage->m_FogTurnCountP > 0 && (target->m_KindId == UNITKIND_PARTY || target->m_KindId == UNITKIND_MARIO)) {
        accuracy = accuracy * (s32)ParamValue("FOG_HIT_RATE") / 100;
    }
    if (stage->m_FogTurnCountE > 0 && target->m_KindId == UNITKIND_ENEMY) {
        accuracy = accuracy * (s32)ParamValue("FOG_HIT_RATE") / 100;
    }
    if (Rand100() >= accuracy) {
        return BTL_CODE_PROPHECY_MISS;
    }
    return BTL_CODE_PROPHECY_HIT;
}

/** Whether `target` can guard against `weapon` with the action command. */
static inline bool CanGuardAttack(unit::BTLUNIT* target, data::WEAPON* weapon) {
    return target->m_Belong == unit::BTL_BELONG_PLAYER && target->m_Kind != "UNITKIND_MARIO_KOURA" &&
           target->m_Status.m_SleepTurn == 0 && target->m_Status.m_StopTurn == 0 &&
           target->m_Status.m_FreezeTurn == 0 && target->m_Status.m_KoTurn == 0 &&
           !(target->m_StatusFlags & unit::STATUSFLAG_TURN) && target->m_Hp > 0 &&
           !(target->m_Attribute & unit::UNITATTR_KouraGuardEnable) &&
           weapon->m_DamagePattern != weapon::ATTACKPATTERN_NO_DAMAGE_FINISH;
}

/** Where the "nice" of a guard shows, higher for the one of the two who stands behind. */
static inline math::Vec3 GetGuardSuccessPos(unit::BTLUNIT* target) {
    math::Vec3 pos;
    pos = target->m_Position;
    pos.set_y(pos.get_y() + 40.0f);
    if ((static_cast<u32>(target->m_KindId) & ~2U) == UNITKIND_MARIO) {
        unit::BTLUNIT* other = (target->m_KindId == UNITKIND_PARTY) ? g_BattleWork->getMario() : GetParty();
        if (other != nullptr && target->m_Position.get_x() <= other->m_Position.get_x()) {
            pos.set_y(pos.get_y() + 20.0f);
        }
    }
    return pos;
}

/** Opens the guard windows that are still open to their full length again. */
static inline void ResetGuardWindowTimes(ACWork* ac, unit::BTLUNIT* target) {
    if (target->m_KindId == UNITKIND_MARIO) {
        if (ac->m_MarioGuardTime > 0.0f) {
            ac->m_MarioGuardTime = ac->m_MarioGuardFrames;
        }
        if (ac->m_MarioCounterTime > 0.0f) {
            ac->m_MarioCounterTime = ac->m_MarioCounterFrames;
        }
    } else if (target->m_KindId == UNITKIND_PARTY) {
        if (ac->m_PartyGuardTime > 0.0f) {
            ac->m_PartyGuardTime = ac->m_PartyGuardFrames;
        }
        if (ac->m_PartyCounterTime > 0.0f) {
            ac->m_PartyCounterTime = ac->m_PartyCounterFrames;
        }
    }
}

/** Notes in the result whether the guard failed because a button was pressed too early, or for want of one. */
static inline void CheckSuperguardMash(unit::BTLUNIT* target) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ResultACDefence = ac::DFACRESULT_FAILED_LATE;
    if (target->m_KindId == UNITKIND_MARIO) {
        if (ac->m_MarioGuardMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_MarioGuardMashTime = 1.0f;
        }
        if (ac->m_MarioCounterMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_MarioCounterMashTime = 1.0f;
        }
    } else if (target->m_KindId == UNITKIND_PARTY) {
        if (ac->m_PartyGuardMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_PartyGuardMashTime = 1.0f;
        }
        if (ac->m_PartyCounterMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_PartyCounterMashTime = 1.0f;
        }
    }
}

/** Takes status `status` out of the changes the unit still has to show. */
// FAKE: always_inline: the original has it inlined in BattleCheckDamage.
static inline __attribute__((always_inline)) void ClearStatusChangeInfo(unit::BTLUNIT* unit, s32 status) {
    for (s32 i = 0; i < 6; i++) {
        if (unit->m_StatusChangeInfo[i].m_Status == status) {
            unit->m_StatusChangeInfo[i].m_Status = -1;
        }
    }
}

/** Counts the status down by a turn, unless the target is knocked out. */
static inline void StepStatusTurn(unit::BTLUNIT* target, s32 status) {
    s32 turn;
    s32 power;
    if (target->m_Status.m_KoTurn != 0) {
        return;
    }
    if (target->m_Hp < 1) {
        return;
    }
    target->getStatus(status, &turn, &power);
    if (turn == 0) {
        return;
    }
    switch (status) {
    case STATUS_SLEEP:
        target->m_Status.m_SleepTurn = turn > 1 ? turn - 1 : 0;
        if (target->m_Status.m_SleepTurn == 0) {
            ClearStatusChangeInfo(target, status);
        }
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
        turn += (turn >= 1) ? -1 : 1;
        target->m_Status.m_SizeTurn = turn;
        target->m_Status.m_SizePower = (turn == 0) ? 0 : power;
        if (turn == 0) {
            ClearStatusChangeInfo(target, status);
        }
        break;
    case STATUS_TUYOTUYO:
    case STATUS_YOWAYOWA:
        turn += (turn >= 1) ? -1 : 1;
        target->m_Status.m_AttackTurn = turn;
        target->m_Status.m_AttackPower = (turn == 0) ? 0 : power;
        if (turn == 0) {
            ClearStatusChangeInfo(target, status);
        }
        break;
    case STATUS_POISON:
    case STATUS_HARD:
    case STATUS_SOFT:
        turn += (turn < 0) ? 1 : -1;
        if (turn == 0) {
            power = 0;
        }
        target->setStatus(status, turn, power);
        if (turn == 0) {
            ClearStatusChangeInfo(target, status);
        }
        break;
    default:
        turn += (turn < 0) ? 1 : -1;
        if (turn == 0) {
            power = 0;
        } else {
            power += (power < 0) ? 1 : -1;
        }
        target->setStatus(status, turn, power);
        if (turn == 0) {
            ClearStatusChangeInfo(target, status);
        }
        break;
    }
}

/**
 * Takes a turn off status `status` of `target` with a chance of `rate` in a hundred; `turnField` is the turns the
 * status has left, set to 1 first, so that it ends.
 */
// FAKE: always_inline: the original has it inlined in BattleCheckDamage.
static inline __attribute__((always_inline)) void TryCureStatus(unit::BTLUNIT* target, s32 status, s32 rate, s32& turnField) {
    if (HasStatus(target, status) && Rand100() < rate) {
        turnField = 1;
        StepStatusTurn(target, status);
    }
}

/**
 * Where `part` of `target` is hit, as PartHitPos and BTLUNIT::getHitPos, with the part's position worked out here
 * instead of by UNITPARTS::getPosition. (LoadPartPosition above gives that position alone, without the hit's offset.)
 */
static inline math::Vec3 GetPartHitPos(unit::BTLUNIT* target, unit::UNITPARTS* part) {
    s32 dir = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
    f32 x, y, z;
    if (part->m_Attribute & unit::PARTSATTR_Independence) {
        x = part->m_Position.get_x();
        y = part->m_Position.get_y();
        z = part->m_Position.get_z();
    } else {
        unit::BTLUNIT* u = part->m_Unit;
        f32 ux = u->m_Position.get_x();
        f32 uy = u->m_Position.get_y();
        f32 uz = u->m_Position.get_z();
        f32 ox = part->m_OffsetPos.get_x();
        f32 oy = part->m_OffsetPos.get_y();
        f32 oz = part->m_OffsetPos.get_z();
        x = ux + ox * static_cast<f32>(u->m_FaceDirection);
        y = uy + oy;
        z = uz + oz;
    }
    x += part->m_HitBaseOffset.get_x() * target->m_StatusMg * static_cast<f32>(dir);
    y += part->m_HitBaseOffset.get_y() * target->m_StatusMg;
    z += part->m_HitBaseOffset.get_z() * target->m_StatusMg;
    x += part->m_HitOffset.get_x() * target->m_StatusMg * static_cast<f32>(dir);
    y += part->m_HitOffset.get_y() * target->m_StatusMg;
    z += part->m_HitOffset.get_z() * target->m_StatusMg;
    return math::Vec3(x, y, z);
}

/** Runs the damage event of `unit` with `work`. */
// FAKE: the work is taken by value, which gives the counter's work a stack slot of its own.
static inline void RunDamageEventWith(unit::BTLUNIT* unit, s32 code, unit::UnitWork work) {
    unit->runDamageEvent(code, work);
}

/** Runs the damage event of `target`, if it has one, with `code`. */
static inline void RunTargetDamageEvent(unit::BTLUNIT* target, s32 code) {
    unit::UnitWork func;
    if (target->m_DamageEvent.m_Func.getInt() != 0) {
        func.m_Type = target->m_DamageEvent.m_Func.m_Type;
        func.m_Value = target->m_DamageEvent.m_Func.m_Value;
        target->runDamageEvent(code, func);
    }
}

/** Starts the ring of ten sparks of a cured status. */
// FAKE: always_inline: the original has it inlined in BattleCheckDamage.
static inline __attribute__((always_inline)) void SpawnCureRotateEffects(const math::Vec3& pos) {
    for (s32 i = 0; i < 10; i++) {
        effect::EffectHandle eff = effect::Entry(g_BattleWork->m_EffectManager, "recovery_rotate",
                                                 "Eff_CMN_BTL_Recovery_Status", pos * ui::g_DispScale, 1.0f,
                                                 math::Vec3(0.0f, 0.0f, 0.0f));
        eff.get()->m_Rot.set_y(static_cast<f32>(i) * 36.0f);
    }
}

/** True for the bat enemies, whose status effects sit below the unit (as in status_effect.cpp). */
static inline bool IsBasabasa(const std::string& kind) {
    return kind == "UNITKIND_ENEMY_BASABASA" || kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
           kind == "UNITKIND_ENEMY_BASABASA_GREEN";
}

/**
 * Hits part `part` of `target` with `weapon`: the Superguard, the counters (BattleCheckCounter), the guard, the damage
 * (BattleCalculateDamage), the statuses (BattleSetStatusDamageFromWeapon) and the blow itself (BattleDamageDirect),
 * then the statuses the weapon cures and the damage of the counter. Whether the attack misses is not decided here: the
 * scripts ask BattlePreCheckDamage first.
 * Returns BTL_CODE_HIT when the attack hit, BTL_CODE_NOTHING when it had no effect, BTL_CODE_AC_COUNTER when it was
 * Superguarded without a counter, and -1 when the attacker was countered.
 */
s32 BattleCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                      u32 flags) {
    u32 result;
    u32 calcResult = 0;
    s32 statusRes;
    s32 ret;
    s32 damage;
    s32 fpDamage;
    // The attack flips the target, or brings it down from the air.
    bool flipsTarget = false;

    s_DamageElement = 0;
    CounterWork counter = {};
    counter.m_AttackHits = true;

    if (target == nullptr) {
        return BTL_CODE_HIT;
    }

    if (part != nullptr) {
        target->m_DamageParts = part;
    }
    if (attacker != nullptr) {
        attacker->m_AttackWeaponId = weapon->m_Name;
        target->m_DamageUnitId = attacker->m_Id;
    }
    target->m_DamageWeaponId = weapon->m_Name;
    target->m_PrevStatus = target->m_Status;
    if (attacker != nullptr && attacker->m_Belong != target->m_Belong) {
        target->m_TurnAttackedCount++;
    }

    u32 hitFlags;
    if (CanGuardAttack(target, weapon)) {
        s32 acDefence = g_BattleWork->m_AC->m_ResultACDefence;
        if (!(weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_UNGUARDABLE)) {
            if (acDefence == ac::DFACRESULT_COUNTER) {
                math::Vec3 pos = GetGuardSuccessPos(target);
                g_BattleWork->m_UIManager->getUI<ui::UIAC>()->showSuccess(BTL_PRIZELV_COUNTER, pos.get_x(), pos.get_y(),
                                                                          pos.get_z());
                snd::se::PlayPos("", target->m_UnitData->m_SuperGuardSound, pos.get_x() * ui::g_DispScale,
                                 pos.get_y() * ui::g_DispScale, pos.get_z() * ui::g_DispScale, snd::Fade(0.0f), 0.0f,
                                 1.0f);
                ResetGuardWindowTimes(g_BattleWork->m_AC, target);
                flags |= BTL_CODE_FLAG_COUNTER_AC_SUCCESS;
                g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD;
                ResetGuardWindowTimes(g_BattleWork->m_AC, target);
                attacker->m_AttackHitCount++;
                target->m_LastAttackHitCount = attacker->m_AttackHitCount;
                switch (weapon->m_CounterAllowed) {
                case data::WEAPON_SUPERGUARD_BLOCK: {
                    result = flags | BTL_CODE_AVOID_COUNTER_AC;
                    BattleDamageDirect(attacker->m_Id, target, part, 0, 0, 0, result, weapon->m_DamagePattern, 0,
                                       weapon->m_Element, false, attacker->m_Id, weapon->m_SpecialFlags);
                    return BTL_CODE_AC_COUNTER;
                }
                case data::WEAPON_SUPERGUARD_BLOCK_ALL: {
                    flags |= BTL_CODE_FLAG_LASTATTACK;
                    result = flags | BTL_CODE_AVOID_COUNTER_AC;
                    BattleDamageDirect(attacker->m_Id, target, part, 0, 0, 0, result, weapon->m_DamagePattern, 0,
                                       weapon->m_Element, false, attacker->m_Id, weapon->m_SpecialFlags);
                    return BTL_CODE_AC_COUNTER;
                }
                case data::WEAPON_SUPERGUARD_EVENT: {
                    flags |= BTL_CODE_FLAG_LASTATTACK;
                    result = flags | BTL_CODE_AVOID_COUNTER_AC;
                    BattleDamageDirect(attacker->m_Id, target, part, 0, 0, 0, result, weapon->m_DamagePattern, 0,
                                       weapon->m_Element, false, attacker->m_Id, weapon->m_SpecialFlags);
                    if (attacker->m_CounteredEvent != 0) {
                        RunDamageEventWith(attacker, BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_COUNTER_AC,
                                           unit::UnitWork(reinterpret_cast<void*>(attacker->m_CounteredEvent)));
                    } else {
                        BattleDamageDirect(unit::BTLID_SYSTEM, attacker, nullptr, 1, 0, 0,
                                           BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_COUNTER_AC, 0, 0, 0, true,
                                           target->m_Id, weapon->m_SpecialFlags);
                    }
                    return -1;
                }
                default:
                    flags |= BTL_CODE_FLAG_LASTATTACK;
                    result = flags | BTL_CODE_AVOID_COUNTER_AC;
                    BattleDamageDirect(attacker->m_Id, target, part, 0, 0, 0, result, weapon->m_DamagePattern, 0,
                                       weapon->m_Element, false, attacker->m_Id, weapon->m_SpecialFlags);
                    BattleDamageDirect(unit::BTLID_SYSTEM, attacker, nullptr, 1, 0, 0,
                                       BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_COUNTER_AC, 0, 0, 0, true,
                                       target->m_Id, weapon->m_SpecialFlags);
                    return -1;
                }
            }
            if (acDefence < ac::DFACRESULT_SUCCESS || acDefence > ac::DFACRESULT_COUNTER) {
                CheckSuperguardMash(target);
            }
        } else if (acDefence == ac::DFACRESULT_COUNTER) {
            math::Vec3 pos = GetGuardSuccessPos(target);
            g_BattleWork->m_UIManager->getUI<ui::UIAC>()->showSuccess(ui::AC_JUDGE_SUPER_GUARD_MISS, pos.get_x(), pos.get_y(), pos.get_z());
            CheckSuperguardMash(target);
        }
    }

    BattleCheckCounter(&counter, attacker, target, part, weapon, &flags);
    if (!counter.m_AttackHits) {
        damage = 0;
        fpDamage = 0;
        statusRes = 0;
        ret = -1;
        goto after_damage;
    }

    if (flags & BTL_CODE_FLAG_LASTATTACK) {
        bool explode = false;
        if (part->m_CounterAttribute & unit::PARTSATTRCOUNTER_Bomb) {
            damage = BattleCalculateDamage(attacker, target, part, weapon, &result, flags);
            math::Vec3 hitPos = GetPartHitPos(target, part);
            f32 scale = ui::g_DispScale;
            f32 ex = hitPos.get_x() * scale;
            f32 ey = hitPos.get_y() * scale;
            f32 ez = hitPos.get_z() * scale;
            u32 code = result & 0xff;
            switch (code) {
            case BTL_CODE_DMG_FIRE:
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Fire", math::Vec3(ex, ey, ez), 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case BTL_CODE_DMG_EXPLOSION:
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_chNACY_FLD_Smoke", math::Vec3(ex, ey, ez), 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Explosion", math::Vec3(ex, ey, ez),
                              1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case BTL_CODE_DMG_THUNDER:
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Thunder", math::Vec3(ex, ey, ez),
                              1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            case BTL_CODE_DMG_COLD:
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice_Add", math::Vec3(ex, ey, ez),
                              1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Ice", math::Vec3(ex, ey, ez), 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            default:
                effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou", math::Vec3(ex, ey, ez), 1.0f,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                break;
            }
            BattleDamageSound(attacker, target, part, 999, 0, 0, result, weapon->m_DamagePattern, 0, 0);
            explode = true;
        } else if (part->m_CounterAttribute & unit::PARTSATTRCOUNTER_Mine) {
            if (weapon->m_Element == data::WEAPON_ELEMENT_FIRE ||
                weapon->m_Element == data::WEAPON_ELEMENT_EXPLOSION ||
                weapon->m_Element == data::WEAPON_ELEMENT_THUNDER ||
                ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_IGNITABLE) &&
                 HasStatus(attacker, STATUS_FIRE))) {
                explode = true;
            }
        }
        if (explode) {
            RunTargetDamageEvent(target, BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_FATAL |
                                             BTL_CODE_FLAG_FATAL_UNDEAD | BTL_CODE_DMG_EXPLOSION);
            damage = 0;
            fpDamage = 0;
            statusRes = 0;
            ret = BTL_CODE_HIT;
            goto after_damage;
        }
    }

    if (CanGuardAttack(target, weapon)) {
        s32 acDefence = g_BattleWork->m_AC->m_ResultACDefence;
        if (!(weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_UNGUARDABLE)) {
            if (acDefence >= ac::DFACRESULT_SUCCESS) {
                math::Vec3 pos = GetGuardSuccessPos(target);
                g_BattleWork->m_UIManager->getUI<ui::UIAC>()->showSuccess(BTL_PRIZELV_GUARD, pos.get_x(), pos.get_y(),
                                                                          pos.get_z());
                flags |= BTL_CODE_FLAG_DEFENCE_AC_SUCCESS;
                g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD;
                BattleACResetGuardWait(g_BattleWork->m_AC, target);
            } else {
                g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_BAD;
                BattleACCheckGuardMash(g_BattleWork->m_AC, target);
            }
        } else if (acDefence >= ac::DFACRESULT_SUCCESS) {
            math::Vec3 pos = GetGuardSuccessPos(target);
            g_BattleWork->m_UIManager->getUI<ui::UIAC>()->showSuccess(ui::AC_JUDGE_GUARD_MISS, pos.get_x(), pos.get_y(), pos.get_z());
            BattleACResetGuardResult(g_BattleWork->m_AC, target);
        }
    }

    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_TURN) && (part->m_Attribute & unit::PARTSATTR_Turn)) {
        flags |= BTL_CODE_FLAG_TURN;
        flipsTarget = true;
    } else {
        flipsTarget = false;
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_TURN_ROCK) &&
        (part->m_Attribute & unit::PARTSATTR_Rock)) {
        flags |= BTL_CODE_FLAG_TURN;
        flipsTarget = true;
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_LOSE_FEATHER) &&
        (part->m_Attribute & unit::PARTSATTR_Feather)) {
        flags |= BTL_CODE_FLAG_LOST_FEATHER;
        flipsTarget = true;
    }
    hitFlags = flags;
    if (weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE) {
        hitFlags |= BTL_CODE_FLAG_SINGLE;
        flags = hitFlags;
    }
    if (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_PIKKYORO) {
        u32 badges = g_BattleWork->m_BadgeEquippedFlags;
        s32 num = (badges & BATTLE_BADGE_PIKKYORO_R) ? 1 : 0;
        bool hasB = (badges & BATTLE_BADGE_PIKKYORO_Y) != 0;
        if (hasB) {
            num++;
        }
        s32 stepC = 0;
        if (badges & BATTLE_BADGE_PIKKYORO_B) {
            num++;
            stepC = -1;
        }
        s32 stepD = 0;
        if (badges & BATTLE_BADGE_PIKKYORO_G) {
            num++;
            stepD = -1;
        }
        s32 kind;
        s32 stepE;
        if (!(badges & BATTLE_BADGE_PIKKYORO_P)) {
            kind = (badges & BATTLE_BADGE_PIKKYORO_B) ? 2 : static_cast<s32>(hasB);
            kind = (badges & BATTLE_BADGE_PIKKYORO_G) ? 3 : kind;
            stepE = 0;
            if (num == 0) {
                goto pikkyoro_done;
            }
        } else {
            num++;
            kind = 4;
            stepE = -1;
        }
        if (num == 1) {
            switch (kind) {
            case 0:
            pik_a:
                hitFlags |= BTL_CODE_FLAG_PIKKYORO_A;
                break;
            case 1:
            pik_b:
                hitFlags |= BTL_CODE_FLAG_PIKKYORO_B;
                break;
            case 2:
            pik_c:
                hitFlags |= BTL_CODE_FLAG_PIKKYORO_C;
                break;
            case 3:
            pik_d:
                hitFlags |= BTL_CODE_FLAG_PIKKYORO_D;
                break;
            case 4:
            pik_e:
                hitFlags |= BTL_CODE_FLAG_PIKKYORO_E;
                break;
            }
        } else {
            s32 r = math::Randi(num - 1);
            r += stepE;
            if (r < 0) {
                goto pik_e;
            }
            r += stepD;
            if (r < 0) {
                goto pik_d;
            }
            r += stepC;
            if (r < 0) {
                goto pik_c;
            }
            if (r >= hasB) {
                goto pik_a;
            }
            goto pik_b;
        }
    pikkyoro_done:;
    }
    flags = hitFlags;

    damage = BattleCalculateDamage(attacker, target, part, weapon, &result, hitFlags);
    calcResult = result;
    fpDamage = 0;
    if (!(result & BTL_CODE_FLAG_ABSORB) && weapon->m_FPDamageFunction != nullptr &&
        !(part->m_Attribute & unit::PARTSATTR_Invincible)) {
        u32 curFlags = flags;
        if (attacker == nullptr || !(weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_BADGE_POWER) ||
            attacker->m_BadgeIchikaBachika == 0 ||
            (g_BattleWork->m_AC->m_Result & ac::ACSTATUS_SUCCESS)) {
            weapon::DamageFunction fn = data::GetDamageFunction(weapon->m_FPDamageFunction);
            s32 fp = 0;
            if (fn != nullptr) {
                fp = fn(attacker, weapon, target, part);
            }
            fpDamage = fp + ((curFlags & BTL_CODE_FLAG_DEFENCE_AC_SUCCESS) ? -1 : 0);
            calcResult = result;
            if (fpDamage >= 1) {
                if ((result & 0xff) == BTL_CODE_DMG_NOTHING) {
                    result = (result & ~0xffu) | BTL_CODE_DMG_NORMAL;
                    calcResult = result;
                }
            } else {
                fpDamage = 0;
            }
        }
    }
    target->m_HpDamageCount++;

    statusRes = 0;
    if (!(flags & BTL_CODE_FLAG_DEFENCE_AC_SUCCESS)) {
        if (flags & (BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_EVERY_TIMING_EFFECT)) {
            statusRes = BattleSetStatusDamageFromWeapon(attacker, target, part, weapon, flags);
        }
        if (weapon->m_CureSleepRate > 99 || weapon->m_CureStopRate > 99 || weapon->m_CureGuruguruRate > 99 ||
            weapon->m_CurePoisonRate > 99 || weapon->m_CureKonranRate > 99 || weapon->m_CureFireRate > 99 ||
            weapon->m_CureFreezeRate > 99 || weapon->m_CureBigRate > 99 || weapon->m_CureSmallRate > 99 ||
            weapon->m_CureTuyotuyoRate > 99 || weapon->m_CureYowayowaRate > 99 || weapon->m_CureHardRate > 99 ||
            weapon->m_CureSoftRate > 99 || weapon->m_CureAllergyRate > 99 || weapon->m_CureSlowRate > 99 ||
            weapon->m_CureBiribiriRate > 99 || weapon->m_MajinaiPowerUpRate > 0 ||
            weapon->m_MajinaiDefenseUpRate > 0) {
            statusRes = STATUS_RESULT_GOOD;
        }
    }

    {
        u32 hadPower = calcResult & RESULT_FLAG_HAD_POWER;
        if (flipsTarget & ((result & 0xff) == BTL_CODE_DMG_NOTHING)) {
            result = hadPower | flags | BTL_CODE_DMG_NORMAL;
        }
        if ((result & 0xff) == BTL_CODE_DMG_NOTHING &&
            (weapon->m_DamagePattern == weapon::ATTACKPATTERN_ULTRA_HAMMER_FINISH ||
             weapon->m_DamagePattern == weapon::ATTACKPATTERN_NO_DAMAGE_FINISH)) {
            result = flags | BTL_CODE_DMG_NORMAL;
        }
        if ((result & 0xff) == BTL_CODE_DMG_NOTHING && statusRes != 0) {
            if (statusRes & STATUS_RESULT_NONE_AC_MASTER) {
                if (strcmp(weapon->m_Name, "MARIO_WEAPON_BAKUGAME") != 0) {
                    result = flags | BTL_CODE_DMG_SUPPORT;
                }
            } else if (statusRes & STATUS_RESULT_BAD) {
                result = hadPower | flags | BTL_CODE_DMG_NORMAL;
            } else {
                result = flags | BTL_CODE_DMG_SUPPORT;
            }
        }
    }
    if (statusRes & STATUS_RESULT_TERROR) {
        result = flags | BTL_CODE_DMG_TERROR;
    }
    if (statusRes & STATUS_RESULT_BLOW) {
        result = flags | BTL_CODE_DMG_BLOW;
    }

    if ((flags & BTL_CODE_FLAG_LASTATTACK) && (statusRes & STATUS_RESULT_DEAD)) {
        target->m_DamagePattern = 0;
        BattleDamageSound(attacker, target, part, 999, 0, statusRes, BTL_CODE_DMG_DEATH, 0, 0, 0);
        u32 localDmgCode = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_FATAL | BTL_CODE_FLAG_FATAL_UNDEAD |
                           BTL_CODE_DMG_NORMAL;
        CheckDamageCodeEmergencyRevival(target, &localDmgCode);
        RunTargetDamageEvent(target, static_cast<s32>(localDmgCode));
        ret = BTL_CODE_HIT;
        goto after_damage;
    }

    if ((flags & BTL_CODE_FLAG_LASTATTACK) && (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_CRUSH_ICE)) {
        // BUG: a roll of 0 to 99 is never below 0, so an attack with WEAPON_SPECIAL_FLAG_CRUSH_ICE never breaks the
        // ice and defeats the frozen target at once.
        if (HasStatus(target, STATUS_FREEZE) && Rand100() < 0) {
            u32 dmgCode = BTL_CODE_FLAG_CRUSH_ICE_DEAD | BTL_CODE_FLAG_LASTATTACK | BTL_CODE_FLAG_FATAL |
                          BTL_CODE_FLAG_FATAL_UNDEAD | BTL_CODE_DMG_NORMAL;
            CheckDamageCodeEmergencyRevival(target, &dmgCode);
            target->startDamageEvent(static_cast<s32>(dmgCode));
            ret = BTL_CODE_HIT;
            goto after_damage;
        }
    }

    if (!(statusRes != 0 || damage != 0 || fpDamage != 0 || flipsTarget)) {
        ret = BTL_CODE_NOTHING;
        if (target->m_KindId == UNITKIND_ENEMY && weapon->m_DamagePattern != weapon::ATTACKPATTERN_NO_DAMAGE_FINISH) {
            g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE;
        }
    } else {
        ret = BTL_CODE_HIT;
        if (target->m_KindId == UNITKIND_ENEMY && (damage > 0 || statusRes != 0)) {
            g_BattleWork->m_Audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_DAMAGE;
        }
    }

    {
        s32 pattern = weapon->m_DamagePattern;
        if (pattern == weapon::ATTACKPATTERN_CHUCHURINA_ITEMSTEAL) {
            pattern = (counter.m_Result == 0) ? weapon::ATTACKPATTERN_CHUCHURINA_ITEMSTEAL : 0;
        }
        if (pattern == weapon::ATTACKPATTERN_ULTRA_HAMMER || pattern == weapon::ATTACKPATTERN_KAITEN_HAMMER) {
            u32 targetAttr = target->m_Attribute;
            s32 blowRand = Rand100();
            s32 blowRate = target->m_UnitData->m_BlowRate;
            if (blowRand >= blowRate || (targetAttr & unit::UNITATTR_DontBlow)) {
                pattern = 0;
            }
            if (!(flags & BTL_CODE_FLAG_ATTACK_AC_SUCCESS)) {
                pattern = 0;
            }
        }
        BattleDamageDirect(attacker->m_Id, target, part, damage, fpDamage, statusRes, result, pattern, 0,
                           weapon->m_Element, false, attacker->m_Id, weapon->m_SpecialFlags);
    }

after_damage:
    if (damage >= 1 || fpDamage >= 1) {
        if (HasStatus(target, STATUS_SLEEP)) {
            s32 rate = weapon->m_WakeupRate;
            if (attacker != nullptr && HasStatus(attacker, STATUS_CHARGE)) {
                rate = static_cast<s32>(FindParamValue("CHARGE_DAMAGE_WAKEUP_RATE"));
            }
            if (Rand100() < rate) {
                target->m_Status.m_SleepTurn = 1;
                target->m_Status.m_SleepPower = 100;
                StepStatusTurn(target, STATUS_SLEEP);
            }
        }
    }

    if (!(flags & BTL_CODE_FLAG_DEFENCE_AC_SUCCESS)) {
        s32 cureSleep = weapon->m_CureSleepRate;
        TryCureStatus(target, STATUS_SLEEP, cureSleep, target->m_Status.m_SleepTurn);
        s32 cureStop = weapon->m_CureStopRate;
        TryCureStatus(target, STATUS_STAN, cureStop, target->m_Status.m_StopTurn);
        s32 cureGuruguru = weapon->m_CureGuruguruRate;
        TryCureStatus(target, STATUS_GURUGURU, cureGuruguru, target->m_Status.m_GuruguruTurn);
        s32 curePoison = weapon->m_CurePoisonRate;
        TryCureStatus(target, STATUS_POISON, curePoison, target->m_Status.m_PoisonTurn);
        s32 cureFire = weapon->m_CureFireRate;
        TryCureStatus(target, STATUS_FIRE, cureFire, target->m_Status.m_FireTurn);
        s32 cureFreeze = weapon->m_CureFreezeRate;
        TryCureStatus(target, STATUS_FREEZE, cureFreeze, target->m_Status.m_FreezeTurn);
        s32 cureBig = weapon->m_CureBigRate;
        TryCureStatus(target, STATUS_BIG, cureBig, target->m_Status.m_SizeTurn);
        s32 cureSmall = weapon->m_CureSmallRate;
        TryCureStatus(target, STATUS_SMALL, cureSmall, target->m_Status.m_SizeTurn);
        s32 cureTuyotuyo = weapon->m_CureTuyotuyoRate;
        TryCureStatus(target, STATUS_TUYOTUYO, cureTuyotuyo, target->m_Status.m_AttackTurn);
        s32 cureYowayowa = weapon->m_CureYowayowaRate;
        TryCureStatus(target, STATUS_YOWAYOWA, cureYowayowa, target->m_Status.m_AttackTurn);
        s32 cureHard = weapon->m_CureHardRate;
        TryCureStatus(target, STATUS_HARD, cureHard, target->m_Status.m_DefenceTurn);
        s32 cureSoft = weapon->m_CureSoftRate;
        TryCureStatus(target, STATUS_SOFT, cureSoft, target->m_Status.m_DefenceTurn);
        s32 cureAllergy = weapon->m_CureAllergyRate;
        TryCureStatus(target, STATUS_ALLERGY, cureAllergy, target->m_Status.m_AllergyTurn);
        s32 cureSlow = weapon->m_CureSlowRate;
        TryCureStatus(target, STATUS_SLOW, cureSlow, target->m_Status.m_SlowTurn);

        s32 cureBiribiri = weapon->m_CureBiribiriRate;
        if ((HasStatus(target, STATUS_BIRIBIRI) || target->m_BadgeBiribiri != 0) && Rand100() < cureBiribiri) {
            target->m_Status.m_BiribiriTurn = 1;
            StepStatusTurn(target, STATUS_BIRIBIRI);
        }

        bool anyCure = cureBiribiri > 0 || cureSlow > 0 || cureAllergy > 0 || cureSoft > 0 || cureHard > 0 ||
                       cureYowayowa > 0 || cureTuyotuyo > 0 || cureSmall > 0 || cureBig > 0 || cureFreeze > 0 ||
                       cureFire > 0 || curePoison > 0 || cureGuruguru > 0 || cureStop > 0 || cureSleep > 0;
        s32 cureKonran = weapon->m_CureKonranRate;
        anyCure = cureKonran > 0 || anyCure;

        TryCureStatus(target, STATUS_CONFUSION, cureKonran, target->m_Status.m_ConfusionTurn);

        if (anyCure) {
            f32 posX = target->m_Position.get_x();
            f32 posY = target->m_Position.get_y();
            f32 posZ = target->m_Position.get_z();
            f32 ex = posX + target->m_StatusEffectOffset.get_x() * target->m_StatusMg;
            f32 ey = posY;
            if (target->m_Attribute & unit::UNITATTR_Ceil) {
                if (IsBasabasa(target->m_Kind)) {
                    ey -= target->m_StatusEffectOffset.get_y() * target->m_StatusMg;
                } else {
                    ey += target->m_StatusEffectOffset.get_y() * target->m_StatusMg;
                }
            } else {
                ey += target->m_StatusEffectOffset.get_y() * target->m_StatusMg;
            }
            f32 ez = posZ + target->m_StatusEffectOffset.get_z() * target->m_StatusMg;
            math::Vec3 pos(ex, ey - 25.0f, ez + 10.0f);
            SpawnCureRotateEffects(pos);
            target->getBodyParts()->playSe("SE_EFF_Status_Cure", 0.0f, 1.0f, 0.0f);
        }
    }

    attacker->m_AttackHitCount++;
    target->m_LastAttackHitCount = attacker->m_AttackHitCount;
    if (counter.m_Result == 0) {
        return ret;
    }

    if (counter.m_Payback) {
        s32 rate = static_cast<s32>(FindParamValue("COUNTER_DAMAGE_RATE"));
        counter.m_Count += (damage * rate) / 100;
    }
    if (counter.m_HoldFast) {
        counter.m_Count += damage / 2;
    }
    if (counter.m_ReturnPostage) {
        counter.m_Count += damage / 2;
    }
    if (counter.m_PrinceMash) {
        counter.m_Count = 0;
    }

    u32 counterElement = data::WEAPON_ELEMENT_NONE;

    if (counter.m_Poison) {
        u32 counterStatusOut = 0;
        BattleSetStatusDamage(&counterStatusOut, target, attacker, part, 0, STATUS_POISON, 100,
                              0, 3, 1);
    }
    if (counter.m_Freeze) {
        u32 counterStatusOut = 0;
        BattleSetStatusDamage(&counterStatusOut, target, attacker, part, 0, STATUS_FREEZE, 100,
                              0, 3, 1);
        counterElement = data::WEAPON_ELEMENT_COLD;
    }
    if (counter.m_Burn) {
        u32 counterStatusOut = 0;
        BattleSetStatusDamage(&counterStatusOut, target, attacker, part, 0, STATUS_FIRE, 100,
                              0, 3, 1);
        counterElement = data::WEAPON_ELEMENT_FIRE;
    }
    if (counter.m_Electric) {
        u32 counterStatusOut = 0;
        BattleSetStatusDamage(&counterStatusOut, target, attacker, part, 0, STATUS_BIRIBIRI,
                              100, 0, 3, 1);
        counterElement = data::WEAPON_ELEMENT_THUNDER;
    }

    if (!counter.m_PrinceMash && counter.m_Count == 0) {
        counter.m_Count = 1;
    }
    if (attacker->m_Belong == unit::BTL_BELONG_PLAYER) {
        g_BattleWork->m_Audience->leaveWithEvent();
    }
    if (counter.m_HoldFast) {
        math::Vec3 pos;
        pos = GetPartHitPos(target, part);
        pos *= ui::g_DispScale;
        effect::Entry(g_BattleWork->m_EffectManager, "counter_bomb", "Eff_enBOMHY_BTL_Smoke", pos, 1.0f,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        snd::se::PlayPos("", "SE_BTL_BOMB_Fure_Explosion", pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f,
                         1.0f);
        math::Vec3 fogPos;
        fogPos = attacker->m_Position;
        g_BattleWork->m_StageWork->dispellFogFromBomb(fogPos);
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "quake_stage_big", 0, "btl_stage_quake_stage_big", 0);
        data::WEAPON* holdFastWeapon = data::g_WeaponTable.Find("PARTY_WEAPON_PBM_LV2_COUNTER");
        g_BattleWork->m_StageWork->aftereffect(holdFastWeapon);
        counterElement = data::WEAPON_ELEMENT_EXPLOSION;
    }

    if (g_BattleWork->m_AC->m_StopFunc != nullptr) {
        g_BattleWork->m_AC->m_StopFunc();
    }
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    BattleDamageDirect(unit::BTLID_SYSTEM, attacker, nullptr, counter.m_Count, 0, statusRes, counter.m_Result, 0, 0,
                       counterElement, true, target->m_Id, 0);
    if (counter.m_HitEvent != 0) {
        target->m_DamagePattern = 0;
        RunTargetDamageEvent(target, counter.m_HitEvent);
    }
    return -1;
}

/**
 * Fills `work` with the counter part `part` of `target` gives `attacker`'s attack with `weapon` (the spikes,
 * fire, ice, electricity, poison, the payback statuses and badges); sets BTL_CODE_FLAG_LASTATTACK in `flags`
 * for one. Returns BTL_CODE_PRECOUNTER_*, 0 for no counter (and for electricity that stops the attack).
 */
// FAKE: noinline: BattleCheckDamage calls it out of line in the original, and clang would inline it.
__attribute__((noinline)) s32 BattleCheckCounter(CounterWork* work, unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                                                 data::WEAPON* weapon, u32* flags) {
    if (attacker == nullptr) {
        return 0;
    }
    work->m_Count = 0;
    const u32& counter = part->m_CounterAttribute;
    const u32& resist = weapon->m_CounterResistFlags;

    // The contact hazards stop the attack: the first that applies.
    if ((counter & unit::PARTSATTRCOUNTER_ThornHead) && attacker->m_BadgeTogeWoGuard == 0 &&
        !(resist & data::WEAPON_COUNTER_RESIST_THORN_HEAD)) {
        work->m_Type = BTL_CODE_COUNTERDMG_THORN_HEAD;
        work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_THORN_HEAD;
        work->m_Count = 1;
        work->m_HitEvent = BTL_CODE_AVOID_COUNTER_THORN_HEAD;
        *flags |= BTL_CODE_FLAG_LASTATTACK;
        work->m_AttackHits = false;
    } else if ((counter & unit::PARTSATTRCOUNTER_ThornFront) && attacker->m_BadgeTogeWoGuard == 0 &&
               !(resist & data::WEAPON_COUNTER_RESIST_THORN_FRONT)) {
        work->m_Type = BTL_CODE_COUNTERDMG_THORN_FRONT;
        work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_THORN_FRONT;
        work->m_Count = 1;
        work->m_HitEvent = BTL_CODE_AVOID_COUNTER_THORN_FRONT;
        *flags |= BTL_CODE_FLAG_LASTATTACK;
        work->m_AttackHits = false;
    } else if ((counter & unit::PARTSATTRCOUNTER_ThornSide) && attacker->m_BadgeTogeWoGuard == 0 &&
               !(resist & data::WEAPON_COUNTER_RESIST_THORN_SIDE)) {
        work->m_Type = BTL_CODE_COUNTERDMG_THORN_SIDE;
        work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_THORN_SIDE;
        work->m_Count = 1;
        work->m_HitEvent = BTL_CODE_AVOID_COUNTER_THORN_SIDE;
        *flags |= BTL_CODE_FLAG_LASTATTACK;
        work->m_AttackHits = false;
    } else if ((counter & (unit::PARTSATTRCOUNTER_Fire | unit::PARTSATTRCOUNTER_Spread_Fire)) &&
               attacker->m_BadgeIcenoChikara == 0 && !(resist & data::WEAPON_COUNTER_RESIST_FIRE)) {
        work->m_Type = BTL_CODE_COUNTERDMG_FIRE;
        work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_FIRE;
        work->m_Count = 1;
        work->m_HitEvent = BTL_CODE_AVOID_COUNTER_FIRE;
        *flags |= BTL_CODE_FLAG_LASTATTACK;
        work->m_AttackHits = false;
        if (counter & unit::PARTSATTRCOUNTER_Spread_Fire) {
            work->m_Burn = true;
        }
    } else if ((counter & (unit::PARTSATTRCOUNTER_Ice | unit::PARTSATTRCOUNTER_Spread_Ice)) &&
               !(resist & data::WEAPON_COUNTER_RESIST_ICE)) {
        work->m_Type = BTL_CODE_COUNTERDMG_ICE;
        work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_ICE;
        work->m_Count = 1;
        work->m_HitEvent = BTL_CODE_AVOID_COUNTER_ICE;
        *flags |= BTL_CODE_FLAG_LASTATTACK;
        work->m_AttackHits = false;
        if (counter & unit::PARTSATTRCOUNTER_Spread_Ice) {
            work->m_Freeze = true;
        }
    } else {
        if ((counter & (unit::PARTSATTRCOUNTER_Thunder | unit::PARTSATTRCOUNTER_Spread_Thunder)) &&
            !(resist & data::WEAPON_COUNTER_RESIST_THUNDER)) {
            s32 turn;
            s32 strength;
            attacker->getStatus(STATUS_BIRIBIRI, &turn, &strength);
            if (turn == 0 && attacker->m_BadgeBiribiri == 0) {
                work->m_Type = BTL_CODE_COUNTERDMG_THUNDER;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_THUNDER;
                work->m_Count++;
                work->m_HitEvent = BTL_CODE_AVOID_COUNTER_THUNDER;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                work->m_AttackHits = false;
                if (counter & unit::PARTSATTRCOUNTER_Spread_Thunder) {
                    work->m_Electric = true;
                }
                goto done;
            }
        }
        s32 turn;
        s32 strength;
        if ((counter & unit::PARTSATTRCOUNTER_Mine) && !(resist & data::WEAPON_COUNTER_RESIST_MINE)) {
            // The elements that set a mine off, and the fire of a burning attacker.
            bool setsOff = false;
            switch (weapon->m_Element) {
            case data::WEAPON_ELEMENT_FIRE:
            case data::WEAPON_ELEMENT_EXPLOSION:
            case data::WEAPON_ELEMENT_THUNDER:
                setsOff = true;
                break;
            }
            if (!setsOff && (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_IGNITABLE)) {
                attacker->getStatus(STATUS_FIRE, &turn, &strength);
                setsOff = turn != 0;
            }
            if (setsOff) {
                work->m_Type = BTL_CODE_COUNTERDMG_MINE;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_MINE;
                work->m_Count++;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
            }
        }
        if ((counter & unit::PARTSATTRCOUNTER_Bomb) && !(resist & data::WEAPON_COUNTER_RESIST_BOMB)) {
            work->m_Type = BTL_CODE_COUNTERDMG_BOMB;
            work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_BOMB;
            work->m_Count++;
            *flags |= BTL_CODE_FLAG_LASTATTACK;
        }
        target->getStatus(STATUS_BIRIBIRI, &turn, &strength);
        if ((turn != 0 || target->m_BadgeBiribiri != 0 ||
             (counter & (unit::PARTSATTRCOUNTER_Thunder | unit::PARTSATTRCOUNTER_Spread_Thunder)) != 0) &&
            !(resist & data::WEAPON_COUNTER_RESIST_THUNDER)) {
            attacker->getStatus(STATUS_BIRIBIRI, &turn, &strength);
            if (turn == 0 && attacker->m_BadgeBiribiri == 0) {
                work->m_Type = BTL_CODE_COUNTERDMG_BIRIBIRI;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_BIRIBIRI;
                work->m_Count++;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                if (counter & unit::PARTSATTRCOUNTER_Spread_Thunder) {
                    work->m_Electric = true;
                }
            }
        }
        target->getStatus(STATUS_COUNTER, &turn, &strength);
        if (turn != 0 && !(resist & data::WEAPON_COUNTER_RESIST_COUNTER)) {
            if (attacker->m_Kind == "UNITKIND_ENEMY_PRINCE_MASH" ||
                attacker->m_Kind == "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN") {
                work->m_Type = BTL_CODE_COUNTERDMG_AVOID_COUNTER;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_AVOID_COUNTER;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                work->m_PrinceMash = true;
            } else {
                work->m_Type = BTL_CODE_COUNTERDMG_COUNTER;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_COUNTER;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                work->m_Payback = true;
            }
        }
        if ((counter & (unit::PARTSATTRCOUNTER_Poison | unit::PARTSATTRCOUNTER_Spread_Poison)) &&
            !(resist & data::WEAPON_COUNTER_RESIST_POISON)) {
            work->m_Type = BTL_CODE_COUNTERDMG_POISON;
            work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_POISON;
            *flags |= BTL_CODE_FLAG_LASTATTACK;
            work->m_Payback = true;
            if (counter & unit::PARTSATTRCOUNTER_Spread_Poison) {
                work->m_Poison = true;
            }
        }
        target->getStatus(STATUS_BOMB_COUNTER, &turn, &strength);
        if (turn != 0 && !(resist & data::WEAPON_COUNTER_RESIST_BOMB_COUNTER)) {
            work->m_Type = BTL_CODE_COUNTERDMG_BOMB_COUNTER;
            work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_BOMB_COUNTER;
            *flags |= BTL_CODE_FLAG_LASTATTACK;
            work->m_HoldFast = true;
        }
        if (target->m_BadgeDamageGaeshi != 0 && !(resist & data::WEAPON_COUNTER_RESIST_COUNTER)) {
            if (attacker->m_Kind == "UNITKIND_ENEMY_PRINCE_MASH" ||
                attacker->m_Kind == "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN") {
                work->m_Type = BTL_CODE_COUNTERDMG_AVOID_COUNTER;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_AVOID_COUNTER;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                work->m_PrinceMash = true;
            } else {
                work->m_Type = BTL_CODE_COUNTERDMG_COUNTER;
                work->m_Result = BTL_CODE_FLAG_LASTATTACK | BTL_CODE_COUNTERDMG_COUNTER;
                *flags |= BTL_CODE_FLAG_LASTATTACK;
                work->m_ReturnPostage = true;
            }
        }
    }

done:
    // The counter's number for the scripts, by type (BTL_CODE_COUNTERDMG_THUNDER and _COUNTER_AC give 0,
    // Prince Mush's dodge of the payback the 18 that has no name among the script constants).
    switch (work->m_Type) {
    case BTL_CODE_COUNTERDMG_THORN_HEAD:
        return BTL_CODE_PRECOUNTER_THORN_HEAD;
    case BTL_CODE_COUNTERDMG_THORN_FRONT:
        return BTL_CODE_PRECOUNTER_THORN_FRONT;
    case BTL_CODE_COUNTERDMG_THORN_SIDE:
        return BTL_CODE_PRECOUNTER_THORN_SIDE;
    case BTL_CODE_COUNTERDMG_FIRE:
        return BTL_CODE_PRECOUNTER_FIRE;
    case BTL_CODE_COUNTERDMG_ICE:
        return BTL_CODE_PRECOUNTER_ICE;
    case BTL_CODE_COUNTERDMG_MINE:
        return BTL_CODE_PRECOUNTER_MINE;
    case BTL_CODE_COUNTERDMG_BOMB:
        return BTL_CODE_PRECOUNTER_BOMB;
    case BTL_CODE_COUNTERDMG_POISON:
        return BTL_CODE_PRECOUNTER_POISON;
    case BTL_CODE_COUNTERDMG_BIRIBIRI:
        return BTL_CODE_PRECOUNTER_BIRIBIRI;
    case BTL_CODE_COUNTERDMG_COUNTER:
        return BTL_CODE_PRECOUNTER_COUNTER;
    case BTL_CODE_COUNTERDMG_BOMB_COUNTER:
        return BTL_CODE_PRECOUNTER_BOMB_COUNTER;
    case BTL_CODE_COUNTERDMG_AVOID_COUNTER:
        return 18;
    default:
        return 0;
    }
}

/** Shows the effect of a part that takes no damage from `element` (WEAPON_ELEMENT_*), over `unit`. */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) static void RegistEffectEntry(unit::BTLUNIT* unit, unit::UNITPARTS* part, s32 element) {
    math::Vec3 unitPos = unit->m_Position;
    f32 partZ;
    if (part->m_Attribute & unit::PARTSATTR_Independence) {
        partZ = part->m_Position.get_z();
    } else {
        partZ = part->m_Unit->m_Position.get_z() + part->m_OffsetPos.get_z();
    }

    math::Vec3 hitBase = part->m_HitBaseOffset;
    f32 y = unitPos.get_y();
    f32 scale = unit->m_StatusMg;
    f32 hitOffsetZ = hitBase.get_z();
    f32 hitCursorOffsetZ = part->m_HitOffset.get_z();
    math::Vec3 offset = unit->m_StatusEffectOffset;
    if (unit->m_Attribute & unit::UNITATTR_Ceil) {
        if (unit->m_Kind == "UNITKIND_ENEMY_BASABASA" || unit->m_Kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
            unit->m_Kind == "UNITKIND_ENEMY_BASABASA_GREEN") {
            y -= unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
        } else {
            y += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
        }
    } else {
        y += offset.get_y() * scale;
    }
    f32 zh = partZ + hitOffsetZ * scale + scale * hitCursorOffsetZ;
    f32 x = unitPos.get_x() + offset.get_x() * scale;
    f32 z = zh + (unit->m_StatusEffectOffset.get_z() * unit->m_StatusMg + 20.0f);

    switch (element) {
    case data::WEAPON_ELEMENT_FIRE:
        effect::Entry(g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Fire",
                      math::Vec3(x, y, z + 10.0f) * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    case data::WEAPON_ELEMENT_COLD:
        effect::Entry(g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Ice",
                      math::Vec3(x, y, z + 10.0f) * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    case data::WEAPON_ELEMENT_THUNDER:
        effect::Entry(g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Thunder",
                      math::Vec3(x, y, z + 10.0f) * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    case data::WEAPON_ELEMENT_EXPLOSION:
        effect::Entry(g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Explosion",
                      math::Vec3(x, y, z + 10.0f) * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    }
}

/**
 * The damage `weapon` of `attacker` does to `part` of `target`, below 0 when the part absorbs it: the
 * weapon's damage function, then the badges, the charges, the statuses and the part's defence (GameCube
 * TTYD's BattleCalculateDamage).
 */
s32 BattleCalculateDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                          u32* result, u32 flags) {
    s32 turn, power;
    s32 element = weapon->m_Element;
    s_DamageElement = 0;
    if (attacker != nullptr && (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_IGNITABLE) != 0) {
        attacker->getStatus(STATUS_FIRE, &turn, &power);
        if (turn != 0) {
            element = data::WEAPON_ELEMENT_FIRE;
        }
    }
    *result = flags | BTL_CODE_DMG_NOTHING;
    weapon::DamageFunction dmgFn = data::GetDamageFunction(weapon->m_DamageFunction);
    if (dmgFn == nullptr) {
        return 0;
    }
    if (attacker != nullptr && (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_BADGE_POWER) != 0 &&
        attacker->m_BadgeIchikaBachika != 0 &&
        (g_BattleWork->m_AC->m_Result & ac::ACSTATUS_SUCCESS) == 0 && (flags & BTL_CODE_FLAG_ATTACK_AC_SUCCESS) == 0) {
        return 0;
    }

    s32 dmg = dmgFn(attacker, weapon, target, part);
    if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) == 0 && g_BattleWork->m_MajinaiDone == MAJINAI_POWER_UP &&
        (weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_STATUS_POWER) != 0 &&
        attacker->m_KindId == UNITKIND_MARIO) {
        dmg += static_cast<s32>(ParamValue("MAJINAI_UP_POWER"));
    }

    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_BADGE_POWER) != 0) {
        dmg += attacker->m_BadgePowerPlus + attacker->m_BadgeMorohaNoYaiba;
        if (attacker->m_BadgeIchikaBachika != 0) {
            if ((g_BattleWork->m_AC->m_Result & ac::ACSTATUS_SUCCESS) == 0 &&
                (flags & BTL_CODE_FLAG_ATTACK_AC_SUCCESS) == 0) {
                return 0;
            }
            dmg += attacker->m_BadgeIchikaBachika;
        }
        if (attacker->m_Hp <= attacker->m_UnitData->m_PinchHp && attacker->m_BadgeKikenDePower != 0) {
            s32 rate = static_cast<s32>(ParamValue("KIKEN_POWER"));
            dmg += attacker->m_BadgeKikenDePower * rate;
        }
        if (attacker->m_Hp <= attacker->m_UnitData->m_DangerHp && attacker->m_BadgePinchDeGanbaru != 0) {
            s32 rate = static_cast<s32>(ParamValue("PINCH_POWER"));
            dmg += attacker->m_BadgePinchDeGanbaru * rate;
        }
        if (attacker->m_BadgeIcenoChikara != 0 && (part->m_Attribute & unit::PARTSATTR_Fire) != 0) {
            s32 rate = static_cast<s32>(ParamValue("ICEBADGE_POWER_VALUE"));
            dmg += attacker->m_BadgeIcenoChikara * rate;
        }
    }

    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_CHARGEABLE) != 0) {
        attacker->getStatus(STATUS_CHARGE, &turn, &power);
        if (turn != 0) {
            attacker->getStatus(STATUS_CHARGE, &turn, &power);
            dmg = std::max(0, dmg + power);
        }
        attacker->m_Token |= unit::UNITTOKEN_CHARGE_USED;
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_STATUS_POWER) != 0) {
        attacker->getStatus(STATUS_BIG, &turn, &power);
        if (turn != 0) {
            attacker->getStatus(STATUS_BIG, &turn, &power);
            dmg = std::max(0, dmg + power);
        }
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_STATUS_POWER) != 0) {
        attacker->getStatus(STATUS_TUYOTUYO, &turn, &power);
        if (turn != 0) {
            attacker->getStatus(STATUS_TUYOTUYO, &turn, &power);
            dmg = std::max(0, dmg + power);
        }
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_BADGE_POWER) != 0) {
        dmg -= attacker->m_BadgeNamakuraYaiba + attacker->m_HeartSuitoruPoint + attacker->m_FlowerSuitoruPoint;
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_STATUS_POWER) != 0) {
        attacker->getStatus(STATUS_SMALL, &turn, &power);
        if (turn != 0) {
            attacker->getStatus(STATUS_SMALL, &turn, &power);
            dmg = std::max(0, dmg + power);
        }
    }
    if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_STATUS_POWER) != 0) {
        attacker->getStatus(STATUS_YOWAYOWA, &turn, &power);
        if (turn != 0) {
            attacker->getStatus(STATUS_YOWAYOWA, &turn, &power);
            dmg = std::max(0, dmg + power);
        }
    }

    u32 outFlags = dmg > 0 ? (flags | RESULT_FLAG_HAD_POWER) : flags;
    // FAKE: reads that do nothing; they decide which of the variables stays at hand and which goes to memory.
    FAKE_USE_VOLATILE(result);
    FAKE_USE_VOLATILE(element);
    FAKE_USE_VOLATILE(element);
    s32 partDef;
    s32 defAttr;
    u32 elemFlag;
    switch (element) {
    case data::WEAPON_ELEMENT_FIRE:
        partDef = part->m_Defence[unit::DEFENCE_FIRE];
        defAttr = part->m_DefenceAttr[unit::DEFENCE_FIRE];
        elemFlag = BTL_CODE_DMG_FIRE;
        break;
    case data::WEAPON_ELEMENT_COLD:
        partDef = part->m_Defence[unit::DEFENCE_ICE];
        defAttr = part->m_DefenceAttr[unit::DEFENCE_ICE];
        elemFlag = BTL_CODE_DMG_COLD;
        break;
    case data::WEAPON_ELEMENT_EXPLOSION:
        partDef = part->m_Defence[unit::DEFENCE_EXP];
        defAttr = part->m_DefenceAttr[unit::DEFENCE_EXP];
        elemFlag = BTL_CODE_DMG_EXPLOSION;
        break;
    case data::WEAPON_ELEMENT_THUNDER:
        partDef = part->m_Defence[unit::DEFENCE_THUNDER];
        defAttr = part->m_DefenceAttr[unit::DEFENCE_THUNDER];
        elemFlag = BTL_CODE_DMG_THUNDER;
        break;
    default:
        partDef = part->m_Defence[unit::DEFENCE_NORMAL];
        defAttr = part->m_DefenceAttr[unit::DEFENCE_NORMAL];
        elemFlag = BTL_CODE_DMG_NORMAL;
        break;
    }

    *result = elemFlag | outFlags;
    s_DamageElement = *result;
    if ((part->m_Attribute & unit::PARTSATTR_Invincible) != 0) {
        RegistEffectEntry(target, part, element);
        *result = outFlags | BTL_CODE_FLAG_INVALID_ATTACK | BTL_CODE_DMG_NOTHING;
        return 0;
    }

    dmg = std::max(0, dmg);
    s32 def = 0;
    if (defAttr != unit::DEFENCE_ATTR_ABSORB) {
        s32 totalDef = target->m_BadgeBougyoPlus + partDef;
        if (target->m_BadgeNiceDeBougyo != 0 && (outFlags & BTL_CODE_FLAG_DEFENCE_AC_SUCCESS) != 0) {
            totalDef += target->m_BadgeNiceDeBougyo;
        }
        if ((target->m_StatusFlags & unit::STATUSFLAG_DEFEND) != 0) {
            totalDef += static_cast<s32>(ParamValue("DEFEND_COMMAND_DF_VALUE"));
        }
        target->getStatus(STATUS_HARD, &turn, &power);
        if (turn != 0) {
            target->getStatus(STATUS_HARD, &turn, &power);
            totalDef += power;
        }
        target->getStatus(STATUS_SOFT, &turn, &power);
        if (turn != 0) {
            target->getStatus(STATUS_SOFT, &turn, &power);
            totalDef = std::max(0, totalDef + power);
        }
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) == 0 && g_BattleWork->m_MajinaiDone == MAJINAI_DEFENCE_UP &&
            target->m_KindId == UNITKIND_MARIO) {
            totalDef += static_cast<s32>(data::GetParamData("MAJINAI_UP_DEFENCE", 0)->m_Value);
        }
        if ((part->m_Attribute & unit::PARTSATTR_DfReviseUnitwork1) != 0) {
            s32 workVal = 0;
            s32 type = target->m_UnitWork[1].m_Type;
            if (type == unit::UNITWORK_INT || type == unit::UNITWORK_STRING || type == unit::UNITWORK_POINTER) {
                workVal = static_cast<s32>(target->m_UnitWork[1].m_Value.i);
            } else if (type == unit::UNITWORK_FLOAT) {
                workVal = static_cast<s32>(target->m_UnitWork[1].m_Value.f);
            }
            totalDef = std::max(0, totalDef + workVal);
        }
        if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_PIERCE_DEFENCE) != 0 && totalDef > 0) {
            totalDef = 0;
        }
        def = totalDef;
    }

    s32 finalDmg = dmg - def;
    bool notDokuKinoko = strcmp(weapon->m_Name, "OTHER_WEAPON_BREAKSLOT_DOKU_KINOKO") != 0;
    if (notDokuKinoko) {
        finalDmg += target->m_BadgeMorohaNoYaiba;
    }
    if (finalDmg > 0) {
        if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_DIMINISH_BY_HIT) != 0) {
            finalDmg -= target->m_HpDamageCount;
            if (finalDmg < 2) {
                finalDmg = 1;
            }
        }
        if ((weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_DIMINISH_BY_TARGET) != 0) {
            finalDmg -= attacker->m_AttackHitCount;
            if (finalDmg < 2) {
                finalDmg = 1;
            }
        }
    }
    if ((outFlags & BTL_CODE_FLAG_DEFENCE_AC_SUCCESS) != 0) {
        finalDmg -= 1;
    }
    if (element == data::WEAPON_ELEMENT_FIRE) {
        finalDmg -= target->m_BadgeIcenoChikara;
    }
    if (notDokuKinoko) {
        s32 reduced = finalDmg - target->m_BadgeNamakuraYaiba;
        finalDmg = (target->m_Badge2baiDamage + 1) * reduced;
        s32 pinchDef = target->m_BadgePinchDeMamoru;
        if (pinchDef != 0 && target->m_Hp <= target->m_UnitData->m_DangerHp) {
            s32 divisor = pinchDef + 1;
            finalDmg = (finalDmg + pinchDef) / divisor;
        }
    }

    u32 extraFlag = 0;
    switch (defAttr) {
    case unit::DEFENCE_ATTR_WEAK:
        finalDmg += static_cast<s32>(ParamValue("ADD_DAMAGE_VALUE_WEAK"));
        break;
    case unit::DEFENCE_ATTR_IMMUNE_EXCEPT_GULP:
        if (outFlags & BTL_CODE_FLAG_IRON_BREAK) {
            break;
        }
        // fallthrough
    case unit::DEFENCE_ATTR_IMMUNE:
        RegistEffectEntry(target, part, element);
        finalDmg = 0;
        extraFlag = BTL_CODE_FLAG_INVALID_ATTACK;
        break;
    }
    finalDmg = std::max(0, finalDmg);

    // FAKE: an empty asm: the compiler must not know the 0 of the case above in the two tests below.
    FAKE_VALUE(finalDmg);
    if (defAttr == unit::DEFENCE_ATTR_ABSORB) {
        finalDmg = -finalDmg;
        *result |= BTL_CODE_FLAG_ABSORB;
    } else if (finalDmg == 0) {
        *result = outFlags | extraFlag | BTL_CODE_DMG_NOTHING;
    }
    return finalDmg;
}

/**
 * Runs the attack declaration of the unit `*unitId`: its event "attackDeclare", the function of
 * BATTLEDATAINDEX_ATTACK_DECLARE_EVENT in its data.
 */
void BattleAttackDeclare(s32* unitId, s32* parts) {
    (void)parts;
    unit::BTLUNIT* unit = g_BattleWork->getUnit(*unitId);
    if (unit == nullptr) {
        return;
    }
    unit::UnitWork work = FindUnitDataLocal(unit, BATTLEDATAINDEX_ATTACK_DECLARE_EVENT);
    const char* func = nullptr;
    switch (work.m_Type) {
    case unit::UNITWORK_INT:
        func = work.m_Value.str;
        if ((s32)work.m_Value.i == 0) {
            return;
        }
        break;
    case unit::UNITWORK_FLOAT:
        if ((s32)work.m_Value.f == 0) {
            return;
        }
        goto def_label;
    case unit::UNITWORK_STRING:
    case unit::UNITWORK_POINTER:
        func = work.m_Value.str;
        if (func == nullptr) {
            return;
        }
        break;
    default:
    def_label:
        // FAKE: an empty asm that keeps the null of this path here.
        FAKE_VALUE(func);
        break;
    }
    RunAttackDeclare(unit, func);
}

/** Whether the event `handle` names runs. */
static inline bool IsEventRunningLocal(const as::ContextHandle& handle, as::HandleEntry* handleTable) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           handleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == as::Context::STATE_RUNNING;
}

/** Runs the attack declaration (BattleAttackDeclare) of every unit the weapon targets. */
// FAKE: local copies of FindUnitData and the test for a running event; the probability and annotation
// builtins keep the cases of the event's name apart.
void BattleAttackDeclareAll(s32 index) {
    (void)index;
    WeaponTargetWork& targets = g_WeaponTargetWork;
    for (s32 i = 0; i < targets.m_TargetCount; i++) {
        unit::BTLUNIT* unit = g_BattleWork->getUnit(targets.m_Targets[targets.m_Order[i]].m_UnitId);
        unit::UnitWork work = FindUnitDataLocal(unit, BATTLEDATAINDEX_ATTACK_DECLARE_EVENT);
        s64 raw = work.m_Value.i;
        switch (work.m_Type) {
        case unit::UNITWORK_INT:
            if (static_cast<s32>(raw) == 0) {
                continue;
            }
            break;
        case unit::UNITWORK_FLOAT: {
            union {
                s32 i;
                f32 f;
            } u = {static_cast<s32>(raw)};
            if (static_cast<s32>(u.f) == 0) {
                continue;
            }
            break;
        }
        case unit::UNITWORK_STRING:
            if (raw == 0) {
                continue;
            }
            break;
        case unit::UNITWORK_POINTER:
            if (raw == 0) {
                continue;
            }
            break;
        default:
            break;
        }
        res::ResHandle& script = unit->m_ScriptRes;
        if (IsEventRunningLocal(unit->m_AttackEventContext, as::g_HandleTable)) {
            continue;
        }
        const char* func = nullptr;
        // FAKE: branch weight: it decides the order of the blocks.
        if (__builtin_expect_with_probability(work.m_Type == unit::UNITWORK_POINTER, 0, 0.50)) {
            func = reinterpret_cast<const char*>(raw);
        } else if (__builtin_expect_with_probability(work.m_Type == unit::UNITWORK_INT, 0, 0.50)) {
            func = reinterpret_cast<const char*>(raw);
        } else if (__builtin_expect_with_probability(work.m_Type == unit::UNITWORK_STRING, 0, 0.99)) {
            // FAKE: hides the value from the optimizer.
            func = reinterpret_cast<const char*>(__builtin_annotation(raw, "fake"));
        }
        as::ContextHandle handle =
            unit::RunUnitEvent(script, unit->m_UnitData->m_ScriptName, unit->m_Id, "attackDeclare", func, 0);
        handle->m_BattleUnitId = unit->m_Id;
        if (!IsEventRunningLocal(unit->m_AttackEventContext, as::g_HandleTable)) {
            unit->m_AttackEventContext = handle;
        }
    }
    if (!(targets.m_Weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE)) {
        targets.m_Current = 0;
    }
}

}  // namespace btl
}  // namespace wld

/**
 * Shows that status `status` failed on `unit`: the miss effect over it (Eff_CMN_BTL_Condition_*_Miss, the _L ones for
 * Mario and partners; under a bat on the ceiling) with its sound, and a vibration for Mario and partners. Nothing for
 * a status without a miss effect.
 */
// FAKE: noinline: BattleSetStatusDamage calls it out of line.
__attribute__((noinline)) static void StatusMissEffectSet(wld::btl::unit::BTLUNIT* unit, s32 status) {
    using namespace wld::btl;
    f32 ex = unit->m_Position.get_x();
    f32 ey = unit->m_Position.get_y();
    f32 ez = unit->m_Position.get_z();
    ex += unit->m_StatusEffectOffset.get_x() * unit->m_StatusMg;
    if (unit->m_Attribute & unit::UNITATTR_Ceil) {
        if (unit->m_Kind == "UNITKIND_ENEMY_BASABASA" || unit->m_Kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
            unit->m_Kind == "UNITKIND_ENEMY_BASABASA_GREEN") {
            ey -= unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
        } else {
            ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
        }
    } else {
        ey += unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
    }
    ez += unit->m_StatusMg * unit->m_StatusEffectOffset.get_z();

    if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
        switch (status) {
        case STATUS_SLEEP:
            effect::Entry(g_BattleWork->m_EffectManager, "sleep",
                          "Eff_CMN_BTL_Condition_Sleep_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_CONFUSION:
            effect::Entry(g_BattleWork->m_EffectManager, "confusion",
                          "Eff_CMN_BTL_Condition_Confusion_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_STAN:
            effect::Entry(g_BattleWork->m_EffectManager, "stan",
                          "Eff_CMN_BTL_Condition_Stop_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_GURUGURU:
            effect::Entry(g_BattleWork->m_EffectManager, "guruguru",
                          "Eff_CMN_BTL_Condition_Round_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_POISON:
            effect::Entry(g_BattleWork->m_EffectManager, "poison",
                          "Eff_CMN_BTL_Condition_Poison_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BIRIBIRI:
            effect::Entry(g_BattleWork->m_EffectManager, "sleep",
                          "Eff_CMN_BTL_Condition_Spark_Wave_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BOMB_COUNTER:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Bomb_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_COUNTER:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Revenge_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BIG:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Big_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SMALL:
            effect::Entry(g_BattleWork->m_EffectManager, "small",
                          "Eff_CMN_BTL_Condition_Minimini_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TUYOTUYO:
            effect::Entry(g_BattleWork->m_EffectManager, "tuyotuyo",
                          "Eff_CMN_BTL_Condition_Strong_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_YOWAYOWA:
            effect::Entry(g_BattleWork->m_EffectManager, "small",
                          "Eff_CMN_BTL_Condition_Yowayowa_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_HARD:
            effect::Entry(g_BattleWork->m_EffectManager, "hard",
                          "Eff_CMN_BTL_Condition_Curing_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SOFT:
            effect::Entry(g_BattleWork->m_EffectManager, "soft",
                          "Eff_CMN_BTL_Condition_Soft_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_QUICK:
            effect::Entry(g_BattleWork->m_EffectManager, "quick",
                          "Eff_CMN_BTL_Condition_Fast_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SLOW:
            effect::Entry(g_BattleWork->m_EffectManager, "slow",
                          "Eff_CMN_BTL_Condition_Curse_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_FIRE:
            effect::Entry(g_BattleWork->m_EffectManager, "fire",
                          "Eff_CMN_BTL_Condition_Fire_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_FREEZE:
            effect::Entry(g_BattleWork->m_EffectManager, "freeze",
                          "Eff_CMN_BTL_Condition_Ice_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_ALLERGY:
            effect::Entry(g_BattleWork->m_EffectManager, "allergy",
                          "Eff_CMN_BTL_Condition_Invalid_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TRANS:
            effect::Entry(g_BattleWork->m_EffectManager, "trans",
                          "Eff_CMN_BTL_Condition_Transparent_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_REGENERATION_HP:
            effect::Entry(g_BattleWork->m_EffectManager, "hp",
                          "Eff_CMN_BTL_Condition_Hpup_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_REGENERATION_FP:
            effect::Entry(g_BattleWork->m_EffectManager, "fp",
                          "Eff_CMN_BTL_Condition_Fpup_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_DODGE:
            effect::Entry(g_BattleWork->m_EffectManager, "dodge",
                          "Eff_CMN_BTL_Condition_Avoid_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TERROR:
            effect::Entry(g_BattleWork->m_EffectManager, "dead",
                          "Eff_CMN_BTL_Condition_Fear_Miss_L",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        default:
            return;
        }
    } else {
        switch (status) {
        case STATUS_SLEEP:
            effect::Entry(g_BattleWork->m_EffectManager, "sleep",
                          "Eff_CMN_BTL_Condition_Sleep_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_CONFUSION:
            effect::Entry(g_BattleWork->m_EffectManager, "confusion",
                          "Eff_CMN_BTL_Condition_Confusion_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_STAN:
            effect::Entry(g_BattleWork->m_EffectManager, "stan",
                          "Eff_CMN_BTL_Condition_Stop_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_GURUGURU:
            effect::Entry(g_BattleWork->m_EffectManager, "guruguru",
                          "Eff_CMN_BTL_Condition_Round_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_POISON:
            effect::Entry(g_BattleWork->m_EffectManager, "poison",
                          "Eff_CMN_BTL_Condition_Poison_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BIRIBIRI:
            effect::Entry(g_BattleWork->m_EffectManager, "sleep",
                          "Eff_CMN_BTL_Condition_Spark_Wave_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BOMB_COUNTER:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Bomb_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_COUNTER:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Revenge_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_BIG:
            effect::Entry(g_BattleWork->m_EffectManager, "counter",
                          "Eff_CMN_BTL_Condition_Big_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SMALL:
            effect::Entry(g_BattleWork->m_EffectManager, "small",
                          "Eff_CMN_BTL_Condition_Minimini_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TUYOTUYO:
            effect::Entry(g_BattleWork->m_EffectManager, "tuyotuyo",
                          "Eff_CMN_BTL_Condition_Strong_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_YOWAYOWA:
            effect::Entry(g_BattleWork->m_EffectManager, "small",
                          "Eff_CMN_BTL_Condition_Yowayowa_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_HARD:
            effect::Entry(g_BattleWork->m_EffectManager, "hard",
                          "Eff_CMN_BTL_Condition_Curing_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SOFT:
            effect::Entry(g_BattleWork->m_EffectManager, "soft",
                          "Eff_CMN_BTL_Condition_Soft_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_QUICK:
            effect::Entry(g_BattleWork->m_EffectManager, "quick",
                          "Eff_CMN_BTL_Condition_Fast_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_SLOW:
            effect::Entry(g_BattleWork->m_EffectManager, "slow",
                          "Eff_CMN_BTL_Condition_Curse_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_FIRE:
            effect::Entry(g_BattleWork->m_EffectManager, "fire",
                          "Eff_CMN_BTL_Condition_Fire_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_FREEZE:
            effect::Entry(g_BattleWork->m_EffectManager, "freeze",
                          "Eff_CMN_BTL_Condition_Ice_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_ALLERGY:
            effect::Entry(g_BattleWork->m_EffectManager, "allergy",
                          "Eff_CMN_BTL_Condition_Invalid_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TRANS:
            effect::Entry(g_BattleWork->m_EffectManager, "trans",
                          "Eff_CMN_BTL_Condition_Transparent_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_REGENERATION_HP:
            effect::Entry(g_BattleWork->m_EffectManager, "hp",
                          "Eff_CMN_BTL_Condition_Hpup_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_REGENERATION_FP:
            effect::Entry(g_BattleWork->m_EffectManager, "fp",
                          "Eff_CMN_BTL_Condition_Fpup_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_DODGE:
            effect::Entry(g_BattleWork->m_EffectManager, "dodge",
                          "Eff_CMN_BTL_Condition_Avoid_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        case STATUS_TERROR:
            effect::Entry(g_BattleWork->m_EffectManager, "dead",
                          "Eff_CMN_BTL_Condition_Fear_Miss",
                          math::Vec3(ex, ey, ez + 10.0f) * wld::btl::ui::g_DispScale, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            break;
        default:
            return;
        }
    }
    snd::se::PlayPos("miss", "SE_EFF_StatusEffect_Miss", ex * wld::btl::ui::g_DispScale, ey * wld::btl::ui::g_DispScale,
                     ez * wld::btl::ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
    if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
        snd::se::PlayPos("", "VIB_EFF_StatusEffect_Miss", ex * wld::btl::ui::g_DispScale, ey * wld::btl::ui::g_DispScale,
                         ez * wld::btl::ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/**
 * The resistance of a regist table (REGISTSTATUS, by its values) to status `status`, 100 for a status it has
 * no value for.
 */
// FAKE: noinline: BattleSetStatusDamage calls it out of line.
__attribute__((noinline)) static s32 GetRegistStatus(const s32* regist, s32 status) {
    switch (status) {
    case wld::btl::STATUS_ALLERGY:
        return regist[wld::btl::data::REGIST_ALLERGY];
    case wld::btl::STATUS_SLEEP:
        return regist[wld::btl::data::REGIST_SLEEP];
    case wld::btl::STATUS_STAN:
        return regist[wld::btl::data::REGIST_STAN];
    case wld::btl::STATUS_GURUGURU:
        return regist[wld::btl::data::REGIST_GURUGURU];
    case wld::btl::STATUS_POISON:
        return regist[wld::btl::data::REGIST_POISON];
    case wld::btl::STATUS_CONFUSION:
        return regist[wld::btl::data::REGIST_CONFUSION];
    case wld::btl::STATUS_BIRIBIRI:
        return regist[wld::btl::data::REGIST_BIRIBIRI];
    case wld::btl::STATUS_DODGE:
        return regist[wld::btl::data::REGIST_DODGE];
    case wld::btl::STATUS_FIRE:
        return regist[wld::btl::data::REGIST_FIRE];
    case wld::btl::STATUS_FREEZE:
        return regist[wld::btl::data::REGIST_FREEZE];
    case wld::btl::STATUS_BIG:
        return regist[wld::btl::data::REGIST_BIG];
    case wld::btl::STATUS_SMALL:
        return regist[wld::btl::data::REGIST_SMALL];
    case wld::btl::STATUS_TUYOTUYO:
        return regist[wld::btl::data::REGIST_TUYOTUYO];
    case wld::btl::STATUS_YOWAYOWA:
        return regist[wld::btl::data::REGIST_YOWAYOWA];
    case wld::btl::STATUS_HARD:
        return regist[wld::btl::data::REGIST_HARD];
    case wld::btl::STATUS_SOFT:
        return regist[wld::btl::data::REGIST_SOFT];
    case wld::btl::STATUS_TRANS:
        return regist[wld::btl::data::REGIST_TRANS];
    case wld::btl::STATUS_QUICK:
        return regist[wld::btl::data::REGIST_QUICK];
    case wld::btl::STATUS_SLOW:
        return regist[wld::btl::data::REGIST_SLOW];
    case wld::btl::STATUS_TERROR:
        return regist[wld::btl::data::REGIST_TERROR];
    case wld::btl::STATUS_BLOW:
        return regist[wld::btl::data::REGIST_BLOW];
    case wld::btl::STATUS_DEAD:
        return regist[wld::btl::data::REGIST_DEAD];
    default:
        return 100;
    }
}

namespace wld {
namespace btl {

namespace ui {

template <>
UIUpDown* Manager::getUI<UIUpDown>() {
    return DynamicCast<UIUpDown>(m_UIs[UI_INDEX_UP_DOWN].get());
}

}  // namespace ui

namespace {

/** Whether the script `handle` names runs. */
static inline bool IsContextRunning(const as::ContextHandle& handle) {
    as::ContextHandle running(handle.get());
    as::Context* context = running.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

}  // namespace

/**
 * Tells every unit the weapon targets that the attack is over: starts its event "attackEnd", the function of
 * BATTLEDATAINDEX_ATTACK_END_EVENT in its data. Not for a unit without one, a defeated one, or one whose attack or
 * damage event still runs. BattleAttackDeclareAll is the counterpart for the start of an attack.
 */
// FAKE: noinline: the original calls it out of line, and clang would inline it;
// `__builtin_expect_with_probability` and `__builtin_annotation` preserve branch layout and empty-check
// values.
__attribute__((noinline)) void BattleAttackEndAll(s32 index) {
    (void)index;
    WeaponTargetWork& work = g_WeaponTargetWork;
    for (s32 i = 0; i < work.m_TargetCount; i++) {
        unit::BTLUNIT* unit = g_BattleWork->getUnit(work.m_Targets[work.m_Order[i]].m_UnitId);
        if (unit == nullptr) {
            continue;
        }
        unit::UnitWork data = unit::FindUnitData(unit, BATTLEDATAINDEX_ATTACK_END_EVENT);
        s64 raw = data.m_Value.i;
        bool empty = false;
        // FAKE: branch weight: it decides the order of the blocks.
        if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_POINTER, 0, 0.75)) {
            // FAKE: the odds keep the original's layout.
            empty = __builtin_annotation(raw, "fake") == 0;
        } else if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_STRING, 0, 0.667)) {
            // FAKE: the odds keep the original's layout.
            empty = __builtin_annotation(raw, "fake") == 0;
        } else if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_FLOAT, 0, 0.54)) {
            union {
                s32 i;
                f32 f;
            } u = {static_cast<s32>(raw)};
            empty = static_cast<s32>(u.f) == 0;
        } else if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_INT, 0, 0.185)) {
            // FAKE: hides the value from the optimizer.
            empty = static_cast<s32>(__builtin_annotation(raw, "fake")) == 0;
        }
        if (empty) {
            continue;
        }
        res::ResHandle& script = unit->m_ScriptRes;
        if (IsContextRunning(unit->m_AttackEventContext)) {
            continue;
        }
        if (IsContextRunning(unit->m_DamageEventContext)) {
            continue;
        }
        // FAKE: branch weight: it decides the order of the blocks.
        if (__builtin_expect_with_probability(unit->m_Hp < 1, 1, 0.45)) {
            continue;
        }
        const char* func = nullptr;
        // FAKE: the odds keep the original's layout.
        if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_POINTER, 0, 0.50)) {
            // FAKE: the odds keep the original's layout.
            func = reinterpret_cast<const char*>(raw);
        } else if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_INT, 0, 0.50)) {
            func = reinterpret_cast<const char*>(raw);
        } else if (__builtin_expect_with_probability(data.m_Type == unit::UNITWORK_STRING, 0, 0.99)) {
            // FAKE: hides the value from the optimizer.
            func = reinterpret_cast<const char*>(__builtin_annotation(raw, "fake"));
        }
        as::ContextHandle handle =
            unit::RunUnitEvent(script, unit->m_UnitData->m_ScriptName, unit->m_Id, "attackEnd", func, 0);
        handle->m_BattleUnitId = unit->m_Id;
        unit->m_AttackEventContext = handle;
    }
}

}  // namespace btl
}  // namespace wld
