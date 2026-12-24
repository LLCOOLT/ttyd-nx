// The script namespace `btl`: natives that read and change the battle in progress
// (wld::btl::BattleWork).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>
#include <new>
#include <random>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "snd/battle.h"
#include "snd/fade.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "math/random.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/btl/effect.h"
#include "wld/btl/handle.h"
#include "wld/btl/item/item.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/unit/model.h"
#include "wld/chr/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/unit_fix_data.h"

using namespace wld::btl;
using wld::btl::unit::BTLUNIT;

// BTLUNIT::m_MoveColorLvTarget: the full brightness of a unit, and that of a unit without a move left.
static const f32 MOVE_COLOR_LV_FULL = 255.0f;
static const f32 MOVE_COLOR_LV_DIM = 96.0f;

/** Whether the last battle's rule was kept. */
static s32 GetBattleRuleKeepResult() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    as::Context::current()->done();
    return pouch->encount.battleInfo.m_RuleKeepResult;
}

/** How the last battle began. */
static s32 GetEncountType() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    as::Context::current()->done();
    return pouch->encount.entry.type;
}

/** Keeps Merlee's charm from giving more coins after the next battle. */
static void DisableMajinaiCoinUp() {
    pouch::g_PouchData->encount.flags.majinaiCoinUpDisabled = true;
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void GuardMoveEnd() {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void WaitGuardMove() {
    as::Context::current()->done();
}

/** Waits until the attack in progress has ended. */
static void WaitAttackEnd() {
    BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    if (unit != nullptr) {
        as::Context* context = unit->m_AttackEventContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::Context::running()->wait();
            return;
        }
        unit->m_AttackEventContext.reset();
    }
    as::Context::current()->done();
}

/** Whether the attack in progress has ended. */
static bool WaitAttackEndCheck() {
    BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    bool ended = true;
    if (unit != nullptr) {
        as::Context* context = unit->m_AttackEventContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            ended = false;
        } else {
            unit->m_AttackEventContext.reset();
        }
    }
    as::Context::current()->done();
    return ended;
}

/** The index of the unit that attacks, or BTLID_INVALID. */
static s32 GetAttackUnit() {
    s32 id = g_BattleWork->m_AttackUnitId;
    as::Context::current()->done();
    return g_BattleWork->getUnit(id) != nullptr ? id : unit::BTLID_INVALID;
}

/** The index of the unit that gives the lecture (the battle tutorial). */
static s32 GetLectureUnit() {
    s32 id = g_BattleWork->m_LectureUnitId;
    as::Context::current()->done();
    return id;
}

/** Frames as whole milliseconds. */
static f32 FtoMsec(f32 frame) {
    as::Context::current()->done();
    return static_cast<s32>(frame * 1000.0f / 60.0f);
}

/** Frames as whole milliseconds, like FtoMsec. */
static f32 FrameToMsec(f32 frame) {
    as::Context::current()->done();
    return static_cast<s32>(frame * 1000.0f / 60.0f);
}

/** Milliseconds as frames. */
static f32 MsecToFrame(f32 msec) {
    as::Context::current()->done();
    return msec / (1000.0f / 60.0f);
}

/** Frames rounded to whole milliseconds and back. */
static f32 FtoF(f32 frame) {
    as::Context::current()->done();
    return static_cast<s32>(frame * 1000.0f / 60.0f) * 60 / 1000;
}

/** Takes all HP and conditions from unit `id`. */
static void KillUnit(s32 id, s32 flag) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_Hp = 0;
        unit->clearAllStatus();
        if (flag & UNITKILL_SET_UNDEAD) {
            unit->m_Attribute |= unit::UNITATTR_Corpse;
        } else {
            unit->m_Status.m_KoTurn = 1;
            if (!(flag & UNITKILL_SET_DEADFLAG_ONLY)) {
                unit->m_UnitFlags |= unit::UNITFLAG_Broken;
            }
        }
    }
    as::Context::current()->done();
}

/** Adds to the coins won in this battle. */
static void StoreCoin(s32 coin) {
    g_BattleWork->m_FieldBattleInfo->m_StoredCoin += coin;
    as::Context::current()->done();
}

/** Adds to the Star Points won in this battle. */
static void StoreExp(s32 exp) {
    g_BattleWork->m_StoredExp += exp;
    as::Context::current()->done();
}

/** Whether one of the battle flags `flag` is set. */
static bool CheckBattleFlag(s32 flag) {
    u32 flags = g_BattleWork->m_BattleFlags;
    as::Context::current()->done();
    return (flags & flag) != 0;
}

/** Sets the battle flags `flag`. */
static void OnBattleFlag(s32 flag) {
    g_BattleWork->m_BattleFlags |= flag;
    as::Context::current()->done();
}

/** Clears the battle flags `flag`. */
static void OffBattleFlag(s32 flag) {
    g_BattleWork->m_BattleFlags &= ~flag;
    as::Context::current()->done();
}

/** Sorts the order in which the units act. */
static void SortPhaseMoveTable() {
    g_BattleWork->m_Command->sortPhaseMoveTable(-1);
    as::Context::current()->done();
}

/** The number of the turn. */
static s32 GetTurn() {
    as::Context::current()->done();
    return g_BattleWork->m_Turn;
}

/** Asks for the turn to start again. */
static void ResetTurn() {
    g_BattleWork->m_BattleFlags |= BATTLEFLAG_TURN_RESET;
    as::Context::current()->done();
}

/** Whether the turn was asked to start again. */
static bool IsResetTurn() {
    as::Context::current()->done();
    return (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) != 0;
}

/** Asks for the enemy to be chosen again. */
static void RestartEnemySelect() {
    g_BattleWork->m_BattleFlags |= BATTLE_FLAG_RESTART_TARGET_SELECT;
    as::Context::current()->done();
}

/** Gives every unit its full brightness. */
static void ResetMoveColorLvAll() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr) {
            unit->m_MoveColorLvTarget = MOVE_COLOR_LV_FULL;
        }
    }
    as::Context::current()->done();
}

/** Changes the partner and gives the new unit, or BTLID_INVALID. */
static s32 ChangeParty() {
    BTLUNIT* party = g_BattleWork->changeParty();
    s32 id;
    if (party != nullptr) {
        id = party->m_Id;
    } else {
        id = unit::BTLID_INVALID;
    }
    as::Context::current()->done();
    return id;
}

/**
 * True when the unit the script runs for keeps its stay pose: never Mario; the others always unless the
 * Quick Change badge is on, and then only after acting in confusion.
 */
static bool _check_pose_stay() {
    u32 id = as::Context::running()->m_BattleUnitId;
    unit::BTLUNIT* u = g_BattleWork->m_Units[id];
    bool stay;
    if (u->m_KindId == UNITKIND_MARIO) {
        stay = false;
    } else if (!(g_BattleWork->m_BadgeEquippedFlags & BATTLE_BADGE_QUICK_CHANGE)) {
        stay = true;
    } else {
        stay = (u->m_Token & unit::UNITTOKEN_CONFUSE_ACT) != 0;
    }
    as::Context::current()->done();
    return stay;
}

/** Gives Mario and the partner their full brightness, after the escape. */
static void _btl_escape_reset_move_color_lv_player_unit_all() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* mario = wp->getMario();
    if (mario != nullptr) {
        mario->m_MoveColorLvTarget = MOVE_COLOR_LV_FULL;
    }
    BTLUNIT* party = wp->getParty();
    if (party != nullptr) {
        party->m_MoveColorLvTarget = MOVE_COLOR_LV_FULL;
    }
    as::Context::current()->done();
}

/** Darkens Mario and the partner, for Goombella's Tattle. */
static void _btl_monosiri_set_move_color_lv_player_unit_all() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* mario = wp->getMario();
    if (mario != nullptr) {
        mario->m_MoveColorLvTarget = MOVE_COLOR_LV_DIM;
    }
    BTLUNIT* party = wp->getParty();
    if (party != nullptr) {
        party->m_MoveColorLvTarget = MOVE_COLOR_LV_DIM;
    }
    as::Context::current()->done();
}

/** After Goombella's Tattle: Mario and the partner are bright again if they have a move left, else dimmed. */
static void _btl_monosiri_reset_move_color_lv_player_unit_all() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* mario = wp->getMario();
    if (mario != nullptr) {
        mario->m_MoveColorLvTarget = mario->m_MoveCount == 0 ? MOVE_COLOR_LV_DIM : MOVE_COLOR_LV_FULL;
    }
    BTLUNIT* party = wp->getParty();
    if (party != nullptr) {
        party->m_MoveColorLvTarget = party->m_MoveCount == 0 ? MOVE_COLOR_LV_DIM : MOVE_COLOR_LV_FULL;
    }
    as::Context::current()->done();
}

/** Dims Mario or the partner if he has no move left while the other one has; otherwise both are bright. */
static void _btl_reset_move_color_lv_player_unit_all() {
    BattleWork* wp = g_BattleWork;
    BTLUNIT* mario = wp->getMario();
    BTLUNIT* party = wp->getParty();
    if (mario != nullptr) {
        if (mario->m_MoveCount == 0 && party != nullptr && party->m_MoveCount != 0) {
            mario->m_MoveColorLvTarget = MOVE_COLOR_LV_DIM;
        } else {
            mario->m_MoveColorLvTarget = MOVE_COLOR_LV_FULL;
        }
    }
    if (party != nullptr) {
        if (party->m_MoveCount != 0) {
            party->m_MoveColorLvTarget = MOVE_COLOR_LV_FULL;
        } else if (mario != nullptr && mario->m_MoveCount != 0) {
            party->m_MoveColorLvTarget = MOVE_COLOR_LV_DIM;
        } else {
            // The level itself, not the target, in this case.
            party->m_MoveColorLv = MOVE_COLOR_LV_FULL;
        }
    }
    as::Context::current()->done();
}

/** Sets the unit that gives the lecture. */
static void SetLectureUnitId(s32 id) {
    g_BattleWork->m_LectureUnitId = id;
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void PadAutoPlaySetButton(s32 key) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void PadAutoPlaySetStickX(s32 val) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void PadAutoPlaySetStickY(s32 val) {
    as::Context::current()->done();
}

/** The battle setting `id` as a whole number. */
static s32 GetParameterInt(const as::string& id, s32 offset) {
    as::Context::current()->done();
    return data::GetParamData(id.c_str(), offset)->m_Value;
}

/** The battle setting `id` as a number. */
static f32 GetParameterFloat(const as::string& id, s32 offset) {
    as::Context::current()->done();
    return data::GetParamData(id.c_str(), offset)->m_Value;
}

/** The battle setting `id` as a text. */
static as::string GetParameterString(const as::string& id, s32 offset) {
    as::Context::current()->done();
    return as::string(data::GetParamData(id.c_str(), offset)->m_String);
}

/** Lets the player guard, and clears the last guard. */
static void GuardOn() {
    BattleWork* wp = g_BattleWork;
    wp->m_BattleFlags |= BATTLE_FLAG_GUARD;
    ACWork* ac = wp->m_AC;
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    as::Context::current()->done();
}

/** Keeps the player from guarding, and clears the last guard. */
static void GuardOff() {
    BattleWork* wp = g_BattleWork;
    wp->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
    ACWork* ac = wp->m_AC;
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    as::Context::current()->done();
}

/** Whether the battle began with a first strike. */
static bool IsFirstAttack() {
    s32 first = g_BattleWork->m_FieldBattleInfo->m_FirstAttack;
    as::Context::current()->done();
    return first != 0;
}

/** Whether this battle is the practice of action commands. */
static bool IsACMasterMode() {
    u32 flags = g_BattleWork->m_BattleFlags;
    as::Context::current()->done();
    return (flags & BATTLE_FLAG_AC_MASTER) != 0;
}

/** Whether this is a battle against a boss. */
static bool IsBossBattle() {
    u32 flags = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags;
    as::Context::current()->done();
    return (flags & BATTLESET_FLAG_BOSS) != 0;
}

/** Whether items are used from a place of their own in this battle. */
static bool IsUseItemOffsetPosition() {
    u32 flags = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags;
    as::Context::current()->done();
    return (flags & BATTLESET_FLAG_USE_ITEM_OFFSET_POSITION) != 0;
}

/** The speed of the battle. */
static f32 GetGameSpeed() {
    as::Context::current()->done();
    return g_BattleWork->m_GameSpeed;
}

/** Sets the speed of the battle. */
static void SetGameSpeed(f32 speed) {
    g_BattleWork->m_GameSpeed = speed;
    as::Context::current()->done();
}

/** Whether the stage's floor shakes; never in this version. */
static bool IsStageQuakeFloot() {
    as::Context::current()->done();
    return false;
}

/** The level of the hammer. */
static s32 GetHammerLv() {
    as::Context::current()->done();
    return pouch::g_PouchData->getHammerLv();
}

/** The level of the boots. */
static s32 GetBootsLv() {
    as::Context::current()->done();
    return pouch::g_PouchData->getBootsLv();
}

/** Whether Merlee's charm makes this attack stronger. */
static bool MajinaiPowerupCheck() {
    bool powerup;
    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
        powerup = false;
    } else {
        powerup = pouch::g_PouchData->majinaiEffect == 1;
    }
    as::Context::current()->done();
    return powerup;
}

/** How many action commands worked in this battle. */
static s32 GetSuccessCountAC() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_SuccessCountAC;
}

/** How many action commands failed in this battle. */
static s32 GetFailedCountAC() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_FailedCountAC;
}

/** How often Mario used an item that attacks. */
static u32 GetMarioAtItemUseCount() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_MarioAtItemUseCount;
}

/** How often Mario used a special item. */
static u32 GetMarioSpItemUseCount() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_MarioSpItemUseCount;
}

/** Sets how often Mario used an item that attacks. */
static void SetMarioAtItemUseCount(u32 count) {
    g_BattleWork->m_MarioAtItemUseCount = count;
    as::Context::current()->done();
}

/** Sets how often Mario used a special item. */
static void SetMarioSpItemUseCount(u32 count) {
    g_BattleWork->m_MarioSpItemUseCount = count;
    as::Context::current()->done();
}

/** How often the partner used an item that attacks. */
static u32 GetPartyAtItemUseCount() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_PartyAtItemUseCount;
}

/** How often the partner used a special item. */
static u32 GetPartySpItemUseCount() {
    BattleWork* wp = g_BattleWork;
    as::Context::current()->done();
    return wp->m_PartySpItemUseCount;
}

/** Sets how often the partner used an item that attacks. */
static void SetPartyAtItemUseCount(u32 count) {
    g_BattleWork->m_PartyAtItemUseCount = count;
    as::Context::current()->done();
}

/** Sets how often the partner used a special item. */
static void SetPartySpItemUseCount(u32 count) {
    g_BattleWork->m_PartySpItemUseCount = count;
    as::Context::current()->done();
}

/** Takes away the item enemy `party_no` carries and the one it has stolen. */
static void ClearPossessionItemAndStolenItem(s32 party_no) {
    BattleSetData* data = g_BattleWork->m_FieldBattleInfo->m_SetData;
    data->m_PossessionItem[party_no] = "ITEM_NULL";
    data->m_StolenItem[party_no] = "ITEM_NULL";
    as::Context::current()->done();
}

/** Takes away the item enemy `party_no` carries. */
static void ClearPossessionItem(s32 party_no) {
    g_BattleWork->m_FieldBattleInfo->m_SetData->m_PossessionItem[party_no] = "ITEM_NULL";
    as::Context::current()->done();
}

/** Sets the lecture flags `flag`. */
static void OnLectureFlag(s32 flag) {
    g_BattleWork->m_LectureFlags |= flag;
    as::Context::current()->done();
}

/** Clears the lecture flags `flag`. */
static void OffLectureFlag(s32 flag) {
    g_BattleWork->m_LectureFlags &= ~flag;
    as::Context::current()->done();
}

/** Whether the field's music goes on in the battle. */
static bool IsContinueFieldBGM() {
    as::Context::current()->done();
    return g_BattleWork->m_ContinueFieldBGM;
}

/** Sets whether the field's music goes on in the battle. */
static void SetContinueFieldBGM(bool v) {
    g_BattleWork->m_ContinueFieldBGM = v;
    as::Context::current()->done();
}

/** Lets the battle be broken off again. */
static void DisableBattleNoInterrupt() {
    g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_NO_INTERRUPT;
    as::Context::current()->done();
}

// The script constructors and destructors of the battle's handle types.

namespace wld {
namespace btl {
inline item::ItemHandle::ItemHandle(item::Item* object) : Handle<item::Item>(object) {}
inline mobj::MobjHandle::MobjHandle(mobj::Mobj* object) : Handle<mobj::Mobj>(object) {}
inline effect::EffectHandle::EffectHandle(effect::Effect* object) : Handle<effect::Effect>(object) {}
}  // namespace btl
}  // namespace wld

/** Whether a character is set up and not being removed. */
template <class T>
static bool IsLive(const T& object) {
    return object.m_ExistState != wld::chr::EXIST_STATE_REMOVED && object.m_StateReady;
}

/** The character of kind T called `name` among those of `manager`, or null. */
template <class T>
static T* FindNamedChr(wld::chr::Manager* manager, const char* name) {
    for (wld::chr::Chr& chr : manager->m_ChrList) {
        T* object = wld::chr::DynamicCast<T>(&chr);
        if (IsLive(*object) &&
            std::strcmp(object->m_Name, name) == 0) {
            return object;
        }
    }
    return nullptr;
}

/** What scripts run to make, copy and destroy an item handle; made from a name, it is that item's. */
static void ConstructItemHandle(item::ItemHandle* self) {
    new (self) item::ItemHandle();
}

static void CopyConstructItemHandle(const item::ItemHandle& other, item::ItemHandle* self) {
    new (self) item::ItemHandle(other);
}

static void ConstructItemHandle(const as::string& name, item::ItemHandle* self) {
    item::Item* found = FindNamedChr<item::Item>(g_BattleWork->m_ItemManager, name.c_str());
    new (self) item::ItemHandle(found);
}

static void DestructItemHandle(item::ItemHandle* self) {
    self->~ItemHandle();
}

/** What scripts run to make, copy and destroy a map object handle; made from a name, it is that object's. */
static void ConstructMobjHandle(mobj::MobjHandle* self) {
    new (self) mobj::MobjHandle();
}

static void CopyConstructMobjHandle(const mobj::MobjHandle& other, mobj::MobjHandle* self) {
    new (self) mobj::MobjHandle(other);
}

static void ConstructMobjHandle(const as::string& name, mobj::MobjHandle* self) {
    mobj::Mobj* found = FindNamedChr<mobj::Mobj>(g_BattleWork->m_MobjManager, name.c_str());
    new (self) mobj::MobjHandle(found);
}

static void DestructMobjHandle(mobj::MobjHandle* self) {
    self->~MobjHandle();
}

/** What scripts run to make, copy and destroy an effect handle; made from a name, it is that effect's. */
static void ConstructEffectHandle(effect::EffectHandle* self) {
    new (self) effect::EffectHandle();
}

static void CopyConstructEffectHandle(const effect::EffectHandle& other, effect::EffectHandle* self) {
    new (self) effect::EffectHandle(other);
}

static void ConstructEffectHandle(const as::string& name, effect::EffectHandle* self) {
    effect::EffectManager* effects = g_BattleWork->m_EffectManager;
    effect::Effect* found = effects->find(name.c_str());
    new (self) effect::EffectHandle(found);
}

static void DestructEffectHandle(effect::EffectHandle* self) {
    self->~EffectHandle();
}

static void ConstructModelHandle(unit::ModelHandle* self) {
    new (self) unit::ModelHandle();
}

static void CopyConstructModelHandle(const unit::ModelHandle& other, unit::ModelHandle* self) {
    new (self) unit::ModelHandle(other);
}

static void ConstructModelHandle(const as::string& name, unit::ModelHandle* self) {
    unit::ModelManager* manager = g_BattleWork->m_UnitModelManager;
    unit::Model* found = manager->find(name.c_str());
    new (self) unit::ModelHandle(found);
}

static void DestructModelHandle(unit::ModelHandle* self) {
    self->~ModelHandle();
}

wld::btl::unit::ModelHandle& wld::btl::unit::ModelHandle::operator=(const ModelHandle& other) {
    m_Serial = other.m_Serial;
    m_Index = other.m_Index;
    m_Type = other.m_Type;
    m_Object = other.m_Object;
    return *this;
}

static void ConstructUIHandle(wld::btl::ui::UIHandle* self) {
    new (self) wld::btl::ui::UIHandle();
}

static void CopyConstructUIHandle(const wld::btl::ui::UIHandle& other, wld::btl::ui::UIHandle* self) {
    new (self) wld::btl::ui::UIHandle(other);
}

static void DestructUIHandle(wld::btl::ui::UIHandle* self) {
    self->~UIHandle();
}

using wld::fld::npc::Npc;
using wld::fld::npc::NpcHandle;
using wld::fld::party::PartyHandle;

/** Sets the special rule of the battle with an NPC and its two numbers. */
static void SetBattleRule(NpcHandle handle, s32 type, s32 value, s32 value2) {
    Npc* npc = handle.operator->();
    npc->m_BattleSetData.m_RuleType = type;
    npc->m_BattleSetData.m_RuleParam0 = value;
    npc->m_BattleSetData.m_RuleParam1 = value2;
    as::Context::current()->done();
}

/**
 * The battle of `npc` declared to the field: the NPC manager and the pouch keep the NPC. The handle was just
 * looked up by the caller, so its slot still holds the NPC.
 */
static void SetBattleNpc(const NpcHandle& handle) {
    wld::fld::npc::Manager* npcs = wld::fld::g_Manager->m_NpcManager;
    Npc* npc = static_cast<Npc*>(util::g_HandleSlots[handle.m_Type][handle.m_Index].object);
    // FAKE: the assume says that `npc` is not null, so clang drops the test for it.
    FAKE_ASSUME_NOT_NULL(npc);
    npcs->m_BattleNpc = NpcHandle(npc);
    npc->m_BattleStarted = true;
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->encount.entry.handle = NpcHandle(npc);
}

/** Starts the battle with an NPC. Without `is_dead` the NPC is not taken away after a won battle. */
static void Start(NpcHandle handle, bool is_dead, bool disable_majina_coin_up) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 flag = is_dead ? ENCOUNTFLAG_NO_NULL : ENCOUNTFLAG_NO_DEAD;
    pouch->encount.flags.majinaiCoinUpDisabled = disable_majina_coin_up;
    wld::fld::g_Manager->m_NpcManager->entryBattle(handle.get(), ENCOUNTTYPE_NULL, FIRSTATTACK_NOTHING, flag);
    wld::fld::Manager* field = wld::fld::g_Manager;
    SetBattleNpc(handle);
    pouch->encount.battleInfo.m_Result = BATTLERESULT_NO_RESULT;
    field->m_BattleStarting = true;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/**
 * Starts the battle with an NPC, as Start does. `encount_type`, `attack_mode` and `attack_flag` (ENCOUNTTYPE_*,
 * FIRSTATTACK_*, ENCOUNTFLAG_*) say how it begins; 0 leaves each as it is.
 */
static void StartEx(NpcHandle handle, bool is_dead, s32 encount_type, s32 attack_mode, s32 attack_flag,
                    bool disable_majina_coin_up) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 flag = is_dead ? ENCOUNTFLAG_NO_NULL : ENCOUNTFLAG_NO_DEAD;
    pouch->encount.flags.majinaiCoinUpDisabled = disable_majina_coin_up;
    wld::fld::g_Manager->m_NpcManager->entryBattle(handle.get(), ENCOUNTTYPE_NULL, FIRSTATTACK_NOTHING, flag);
    if (encount_type != ENCOUNTTYPE_NULL) {
        wld::fld::g_Manager->m_NpcManager->m_BattleEncountType = encount_type;
    }
    if (attack_mode != FIRSTATTACK_NOTHING) {
        wld::fld::g_Manager->m_NpcManager->m_BattleAttackMode = attack_mode;
    }
    if (attack_flag != ENCOUNTFLAG_NO_NULL) {
        wld::fld::g_Manager->m_NpcManager->m_BattleAttackFlag = attack_flag;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    SetBattleNpc(handle);
    pouch->encount.battleInfo.m_Result = BATTLERESULT_NO_RESULT;
    field->m_BattleStarting = true;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/** Waits until the battle is over and gives the partner that follows then. */
static void Wait(PartyHandle& handle) {
    if (wld::fld::g_Manager->isBattle()) {
        as::Context::running()->wait();
        return;
    }
    handle = PartyHandle(wld::fld::g_Manager->m_PartyManager->m_Following);
    as::Context::current()->done();
}

/** Whether a battle runs. */
static bool IsBattleNow() {
    as::Context::current()->done();
    return wld::fld::g_Manager->isBattle();
}

/** Whether a battle of `encount_type` (ENCOUNTTYPE_*) begins with a hit by Mario or his partner. */
static bool IsFirstStrikeEncount(s32 encount_type) {
    switch (encount_type) {
    case ENCOUNTTYPE_HAMMER_TOGE:
    case ENCOUNTTYPE_KAITEN_HAMMER_TOGE:
    case ENCOUNTTYPE_ULTRA_HAMMER_TOGE:
    case ENCOUNTTYPE_BOMB_TOGE:
    case ENCOUNTTYPE_STAMP:
    case ENCOUNTTYPE_STAMP_TOGE:
    case ENCOUNTTYPE_KURURIN_STAMP:
    case ENCOUNTTYPE_HAMMER:
    case ENCOUNTTYPE_KAITEN_HAMMER:
    case ENCOUNTTYPE_ULTRA_HAMMER:
    case ENCOUNTTYPE_KOURA:
    case ENCOUNTTYPE_BOMB:
        return true;
    default:
        return false;
    }
}

/**
 * Starts the battle with an NPC. True when a badge beats the NPC without a battle, because Mario's level is
 * high enough.
 */
static bool CallBattle(NpcHandle handle, s32 encount_type, s32 attack_type, s32 encount_flag) {
    bool won = false;
    Npc* npc = handle.operator->();
    if ((npc->m_BattleSetData.m_Flags & wld::fld::npc::NPC_ENCOUNT_NO_FIRST_STRIKE_SKIP) == 0 &&
        pouch::g_PouchData->level >= npc->m_FirstStrikeLevel &&
        ((pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_YATTUKE_ATTACK") != 0 &&
          IsFirstStrikeEncount(encount_type)) ||
         (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_YATTUKE_TOUCH") != 0 &&
          IsFirstStrikeEncount(encount_type)))) {
        won = true;
    } else {
        Npc* target = handle.get();
        // FAKE: the index lives beside an empty handle passed to GetHandleObject, so it stays in
        // memory until the link inlines that call. It is raised before the match test.
        struct {
            NpcHandle none;
            s64 index;
        } search;
        util::GetHandleObject(search.none);
        s32 count = static_cast<s32>(wld::fld::npc::g_Manager->m_BattleEntries.size());
        search.index = 0;
        for (;;) {
            if (static_cast<s32>(search.index) >= count) {
                break;
            }
            Npc* p = util::GetRegistered(static_cast<Npc*>(
                util::GetHandleObject(wld::fld::npc::g_Manager->m_BattleEntries.at(search.index))));
            search.index++;
            if (p == target) {
                search.index--;
                break;
            }
        }
        if (search.index >= count) {
            wld::fld::g_Manager->m_NpcManager->entryBattle(handle.get(), encount_type, attack_type, encount_flag);
            // The same as SetBattleNpc, written out.
            wld::fld::npc::Manager* npcs = wld::fld::g_Manager->m_NpcManager;
            u32 index = handle.m_Index;
            Npc* npc = static_cast<Npc*>(util::g_HandleSlots[handle.m_Type][index].object);
            // FAKE: the assume says that `npc` is not null, so clang drops the test for it.
            FAKE_ASSUME_NOT_NULL(npc);
            npcs->m_BattleNpc = NpcHandle(npc);
            npc->m_BattleStarted = true;
            pouch::PouchData* pouch = pouch::g_PouchData;
            pouch->encount.entry.handle = NpcHandle(npc);
        }
    }
    as::Context::current()->done();
    return won;
}

/** Takes an NPC away that CallBattle beat. */
static void ExitCallBattle(NpcHandle handle) {
    handle.operator->()->changeStateExit(wld::fld::npc::EXIT_REASON_FIRST_ATTACK);
    as::Context::current()->done();
}

// The steps of the coin charm in Drop. Names invented.
static const s32 COIN_BONUS_START = 0;
static const s32 COIN_BONUS_GIVE = 1;
static const s32 COIN_BONUS_WAIT = 2;
static const s32 COIN_BONUS_OVER = 10;

/**
 * The drops of the battle with `handle`'s NPC. After a won battle under Merlee's coin charm, the charm's event
 * runs first (m_NativeWork holds the COIN_BONUS_* step, m_NativeWork2 the event).
 */
static void Drop(NpcHandle handle) {
    as::Context* context = as::Context::current();
    s32& step = context->m_NativeWork.refInt();
    as::ContextHandle& event = context->m_NativeWork2.refHandle();
    if (!as::Context::running()->isFirstCall()) {
        if (step == COIN_BONUS_START) {
            // The coin bonus only for a won battle with Merlee's coin charm used.
            s32 result = pouch::g_PouchData->encount.battleInfo.m_Result;
            s32 used = pouch::g_PouchData->majinaiEffect;
            bool won = result == BATTLERESULT_WIN;
            bool lucky = used == MAJINAI_COIN_UP;
            step = lucky && won ? COIN_BONUS_GIVE : COIN_BONUS_OVER;
        }
        if (step != COIN_BONUS_WAIT) {
            if (step == COIN_BONUS_GIVE) {
                pouch::g_PouchData->majinaiCount--;
                pouch::g_PouchData->majinaiLeft = -1;
                pouch::g_PouchData->majinaiEffect = 0;
                if (pouch::g_PouchData->majinaiCount == 0) {
                    g_BattleWork->m_BattleFlags |= BATTLEFLAG_MAJINAI_EFFECT_END;
                }
                event = wld::btl::unit::RunEvent("marioAttackEvent_MajinaiCoinUp", "marioAttackEvent_MajinaiCoinUp", 0);
                step++;
            }
            if (step != COIN_BONUS_OVER) {
                goto wait;
            }
        } else {
            as::Context* running = event.get();
            if (running != nullptr && running->m_State == as::Context::STATE_RUNNING) {
                goto wait;
            }
            pouch::g_PouchData->majinaiCount--;
            pouch::g_PouchData->majinaiLeft = -1;
            pouch::g_PouchData->majinaiEffect = 0;
            step = COIN_BONUS_OVER;
        }
    } else {
        step = COIN_BONUS_OVER;
    }
    g_BattleWork->drop(handle);
    as::Context::current()->done();
    return;
wait:
    // The charm's event still runs, or has only just been started.
    as::Context::running()->wait();
}

/** Mario's level. */
static s32 GetMarioLv() {
    as::Context::current()->done();
    return pouch::g_PouchData->level;
}

/** The number of screen refreshes counted so far. */
static u32 GetVCount() {
    as::Context::current()->done();
    return pouch::g_PouchData->vCount;
}

/** Whether the usual battle music plays. */
static bool IsNormalBGM() {
    as::Context::current()->done();
    return snd::g_GogoS->m_Battle->m_NormalBGM;
}

/** Sets the volume of the battle music. */
static void SetVolumeBGM(f32 vol, f32 fade) {
    snd::g_GogoS->m_Battle->SetVolume(vol, fade);
    as::Context::current()->done();
}

/** Stops the battle music. */
static void StopBGM(f32 fade) {
    snd::g_GogoS->m_Battle->Stop(fade);
    as::Context::current()->done();
}

/** The group of enemies in this battle. */
static as::string GetBattleSetGroupId() {
    BattleSetData* set = g_BattleWork->m_FieldBattleInfo->m_SetData;
    as::Context::current()->done();
    return as::string(set->m_Group->m_Id);
}

/** The stage of this battle. */
static as::string GetBattleSetStageName() {
    BattleSetData* set = g_BattleWork->m_FieldBattleInfo->m_SetData;
    as::Context::current()->done();
    return as::string(set->m_BgSetAttack->m_StageName);
}

/** Keeps the battle from being broken off. */
static void EnableBattleNoInterrupt() {
    u32 flags = g_BattleWork->m_BattleFlags;
    if (!(flags & BATTLE_FLAG_TIME_UP)) {
        g_BattleWork->m_BattleFlags = flags | BATTLEFLAG_NO_INTERRUPT;
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}

/** Notes the most jumps in a row, for this battle and for the pouch. */
static void RecordRenzokuJumpCount(s32 count) {
    BattleWork* work = g_BattleWork;
    if (work->m_RenzokuJumpCount < (u32)count) {
        if (pouch::g_PouchData->renzokuJumpRecord < count) {
            pouch::g_PouchData->renzokuJumpRecord = count;
        }
        if (count > 99) {
            count = 100;
        }
        work->m_RenzokuJumpCount = count;
    }
    as::Context::current()->done();
}

/** Sets the low-pass filter of the battle music. */
static void SetLpfBGM(f32 lpf, f32 fade) {
    snd::Battle* battle = snd::g_GogoS->m_Battle;
    if (battle->m_CommandVoice.isValid()) {
        battle->m_CommandVoice.Get<snd::Voice>()->SetLpfEx(lpf, fade);
    }
    if (battle->m_MainVoice.isValid()) {
        battle->m_MainVoice.Get<snd::Voice>()->SetLpfEx(lpf, fade);
    }
    as::Context::current()->done();
}

/** Plays the sound `flag` at a point of the stage. */
static snd::VoiceHandle PlaySE(const as::string& flag, f32 x, f32 y, f32 z) {
    snd::VoiceHandle handle;
    handle = snd::se::PlayPos("", flag.c_str(), x, y, z, snd::Fade(0.0f), 0.0f, 1.0f);
    as::Context::current()->done();
    return handle;
}

/** Plays the sound `flag`. */
static snd::VoiceHandle PlaySE(const as::string& flag) {
    snd::VoiceHandle handle;
    handle = snd::se::Play("", flag.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    as::Context::current()->done();
    return handle;
}

/** How the last battle ended. */
static s32 GetResult() {
    s32 result = pouch::g_PouchData->encount.battleInfo.m_Result;
    as::Context::current()->done();
    return result;
}

/** Breaks the battle off: 0 as an escape, 1 as an interruption. */
static void InterruptStop(s32 kind) {
    if (as::Context::running()->isFirstCall()) {
        if (kind == 0) {
            g_BattleWork->m_BattleFlags |= BATTLEFLAG_ESCAPE;
        } else if (kind == 1) {
            g_BattleWork->m_BattleFlags |= BATTLEFLAG_INTERRUPT;
        }
    }
    as::Context::current()->done();
}

/** Lets the last attack bring in an audience, and clears its report. */
static void InviteApInfoReport() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->inviteApInfoReport(&audience->m_ApInfoReport);
    audience->m_ApInfoReport.m_Count = 0;
    audience->m_ApInfoReport.m_BingoRate = 0;
    audience->m_ApInfoReport.m_AcSuccessWork = 0;
    audience->m_ApInfoReport.m_AcrobatBonus = 0.0f;
    audience->m_ApInfoReport.m_AcSuccessBonus = 0.0f;
    audience->m_ApInfoReport.m_AcrobatRate = 0.0f;
    audience->m_ApInfoReport.m_AcSuccessRate = 0.0f;
    audience->m_ApInfoReport.m_Weapon = nullptr;
    as::Context::current()->done();
}

/** The unit and part that the first strike hits, -1 for none. */
static void GetFirstAttackTarget(s32& unit_id, s32& parts_id) {
    unit_id = -1;
    parts_id = -1;
    BTLUNIT* attacker;
    BTLUNIT* target;
    GetFirstAttackUnit(&attacker, &target);
    if (target != nullptr) {
        unit_id = target->m_Id;
        s32 id = -1;
        for (unit::UNITPARTS* parts = target->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & unit::PARTSATTR_Body) {
                id = parts->getId();
                break;
            }
        }
        parts_id = id;
    }
    as::Context::current()->done();
}

/** The HP, FP and Star Power that `item` gives back. */
static void GetItemRecoverParam(const as::string& item, s32& hp, s32& fp, s32& sp) {
    const char* id = item.c_str();
    u32 hash = snd::fnd::CalcCrc32(id, 0);
    const wld::fld::item::ItemData* data =
        (*wld::fld::data::g_ItemFind.Search(wld::fld::data::g_ItemFind.m_Sorted, wld::fld::data::g_ItemFind.m_Count,
                                            hash, id, 0))
            ->m_Data;
    hp = data->hpGain;
    fp = data->fpGain;
    sp = data->spGain;
    as::Context::current()->done();
}

/** The index of one of the lots p0 to p6, drawn by weight (a negative weight leaves its lot out). */
static s32 DrawLots(s32 num, s32 p0, s32 p1, s32 p2, s32 p3, s32 p4, s32 p5, s32 p6) {
    s32* lots = static_cast<s32*>(g_BattleAllocator.Allocate(num * sizeof(s32), 0x20));
    s32 total = 0;
    s32 count = 0;
    const s32 weights[] = {p0, p1, p2, p3, p4, p5, p6};
    for (s32 weight : weights) {
        if (weight >= 0) {
            total += weight;
            lots[count++] = weight;
        }
    }
    s32 lot = 0;
    if (total != 0) {
        std::uniform_int_distribution<s32> dist(0, total - 1);
        lot = dist(math::g_RandomEngine);
    }
    s32 result = 0;
    s32 sum = 0;
    for (s32 i = 0; i < num; i++) {
        sum += lots[i];
        if (lot < sum) {
            result = i;
            break;
        }
    }
    if (lots != nullptr) {
        g_BattleAllocator.Free(lots);
    }
    as::Context::current()->done();
    return result;
}

/** Counts the badges of the partner, unit `id`, again from the ones worn in the pouch. */
static void UpdateBadgeParty(s32 id) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->equipItems(unit::EQUIP_CLEAR | unit::EQUIP_PARTY, "ITEM_NULL", false);
        unit->unequipItem(unit::EQUIP_PARTY, "ITEM_NONE");
    }
    as::Context::current()->done();
}

/** Whether `pos` (truncated to whole units) is nearer than `range` to `value`. */
static inline bool IsNear(f32 pos, f32 value, f32 range) {
    return std::fabs(static_cast<f32>(static_cast<s32>(pos)) - value) < range;
}

/**
 * The first enemy unit whose home position is near (x, y, z), or -1. Being nearer than the distance rx, ry or
 * rz along one axis is enough; an axis with a distance of 0 is not looked at.
 */
static s32 CheckSpace(f32 x, f32 y, f32 z, f32 rx, f32 ry, f32 rz, s32 unused) {
    (void)unused;
    s32 found = -1;
    if (rx != 0.0f) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
                continue;
            }
            // FAKE: keep the tests of ry and rz inside the loop.
            FAKE_VALUE_FP(ry);
            FAKE_VALUE_FP(rz);
            const math::Vec3& pos = unit->m_HomePosition;
            if (ry != 0.0f && IsNear(pos.get_y(), y, ry)) {
                goto found_rx;
            }
            {
                bool nearX = IsNear(pos.get_x(), x, rx);
                if (rz != 0.0f) {
                    // FAKE: keeps the compiler from rounding without the way through a whole number.
                    s32 pz = static_cast<s32>(pos.get_z());
                    FAKE_VALUE(pz);
                    if (std::fabs(static_cast<f32>(pz) - z) < rz) {
                        goto found_rx;
                    }
                    if (nearX) {
                        goto found_rx;
                    }
                } else if (nearX) {
                    goto found_rx;
                }
            }
            continue;
        found_rx:
            // FAKE: keeps one copy of this assignment for all exits.
            found = __builtin_annotation(i, "fake");
            break;
        }
    } else if (ry != 0.0f) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
                continue;
            }
            const math::Vec3& pos = unit->m_HomePosition;
            bool nearY = IsNear(pos.get_y(), y, ry);
            // FAKE: keeps the test of rz inside the loop.
            FAKE_VALUE_FP(rz);
            if (rz != 0.0f) {
                if (IsNear(pos.get_z(), z, rz) | nearY) {
                    found = i;
                    break;
                }
            } else if (nearY) {
                found = i;
                break;
            }
        }
    } else if (rz != 0.0f) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && unit->m_Belong == unit::BTL_BELONG_MONSTER &&
                IsNear(unit->m_HomePosition.get_z(), z, rz)) {
                found = i;
                break;
            }
        }
    }
    as::Context::current()->done();
    return found;
}

/**
 * Enters the unit `kind` (an entry of data::g_EntryUnitTable); with bit 1 of `flags` it moves first in the
 * phase order, with bit 0 last. The unit's index, or -1.
 */
static s32 SpawnUnit(const as::string& kind, s32 flags) {
    const data::ENTRYUNIT* entry = data::g_EntryUnitTable.Find(kind.c_str());
    BTLUNIT* unit = unit::BattleUnitEntry(const_cast<data::ENTRYUNIT*>(entry));
    if (unit != nullptr) {
        if (flags & 2) {
            unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
            // Pushes the unit in at the front of the order.
            s32 id = unit->m_Id;
            if (id != -1) {
                for (s32 i = 0; i < UNIT_MAX; i++) {
                    s32 next = g_BattleWork->m_UnitOrder[i];
                    g_BattleWork->m_UnitOrder[i] = id;
                    if (next == -1) {
                        break;
                    }
                    id = next;
                }
            }
        } else if (flags & 1) {
            unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
            // Pushes the unit in at the back of the order.
            s32 id = unit->m_Id;
            if (id != -1) {
                for (s32 i = UNIT_MAX - 1; i >= 0; i--) {
                    s32 next = g_BattleWork->m_UnitOrder[i];
                    g_BattleWork->m_UnitOrder[i] = id;
                    if (next == -1) {
                        break;
                    }
                    id = next;
                }
            }
        }
    }
    as::Context::current()->done();
    // FAKE: a value barrier, so that unit is tested again after done().
    FAKE_VALUE(unit);
    return unit != nullptr ? unit->m_Id : -1;
}

/** Whether one of the buttons `key` was just pressed. */
static bool PadCHeckTrigger(s32 pad, s32 key) {
    u32 keys = g_BtlPads[pad].m_Trigger[0];
    as::Context::current()->done();
    return (keys & key) != 0;
}

/** Whether one of the buttons `key` is held. */
static bool PadCHeckNow(s32 pad, s32 key) {
    u32 keys = g_BtlPads[pad].m_Hold[0];
    as::Context::current()->done();
    return (keys & key) != 0;
}

/** The unit data of the battle group's first unit, whose escape rate the escape natives use. */
static inline const data::UNITDATA* GetEscapeUnitData() {
    const char* kind = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_Units->m_Kind;
    const data::UNITFIXDATA* fix =
        (*data::g_UnitFixDataTable.SearchHash(kind, snd::fnd::CalcCrc32(kind, 0)))->m_Data;
    const char* param = fix->m_BasicParam;
    return (*data::g_UnitDataTable.SearchHash(param, snd::fnd::CalcCrc32(param, 0)))->m_Data;
}

/** The escape rate, halved (rounding up) for each escape in a row (pouch::PouchData::escapeRate below 0). */
static s32 _get_escape_rate() {
    s32 rate = GetEscapeUnitData()->m_EscapeRate;
    if (rate < 100) {
        for (s32 i = pouch::g_PouchData->escapeRate; i < 0; i++) {
            rate = (rate + 1) / 2;
        }
    }
    as::Context::current()->done();
    return rate;
}

/** Makes the next escape easier after one that failed. */
static void MissEscape() {
    if (GetEscapeUnitData()->m_EscapeRate < 100) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        s16 rate = pouch->escapeRate + 1;
        pouch->escapeRate = rate < 0 ? rate : 0;
    }
    as::Context::current()->done();
}

/** Makes the next escape harder again after one that worked. */
static void SuccessEscape() {
    if (GetEscapeUnitData()->m_EscapeRate < 100) {
        s32 max = static_cast<s32>(sac::GetParam("ESCAPE_RATE_HALF_MAX_COUNT"));
        pouch::g_PouchData->escapeRate--;
        if (pouch::g_PouchData->escapeRate < -max) {
            pouch::g_PouchData->escapeRate = -max;
        }
    }
    as::Context::current()->done();
}

/** The unit's body part, or its first part when none is marked as the body. */
// FAKE: always_inline; a copy of BTLUNIT::findBodyParts, which is inlined here.
__attribute__((always_inline)) static inline unit::UNITPARTS* FindBodyPartsInline(BTLUNIT* unit) {
    s32 id = -1;
    for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
        if (parts->m_Attribute & unit::PARTSATTR_Body) {
            id = parts->getId();
            break;
        }
    }
    unit::UNITPARTS* parts = unit->m_Parts;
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

/** The battle's system unit (UNITKIND_NPC_SYSTEM), which acts for the game itself, or null. */
static inline BTLUNIT* FindSystemUnit() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_Kind == "UNITKIND_NPC_SYSTEM") {
            return unit;
        }
    }
    return nullptr;
}

/**
 * Uses Merlee's charm: the system unit hits Mario with the charm's weapon `weapon`, which gives him the status,
 * and one use of the charm is gone. `done` is kept for the damage: 1 for the attack charm, 2 for the defence one.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void MajinaiDone(s32 done, const char* weapon) {
    g_BattleWork->m_MajinaiDone = done;
    BTLUNIT* system = FindSystemUnit();
    BTLUNIT** it = g_BattleWork->m_Units;
    while (*it == nullptr || (*it)->m_KindId != UNITKIND_MARIO || (*it)->m_Belong != unit::BTL_BELONG_PLAYER) {
        it++;
    }
    BTLUNIT* mario = *it;
    unit::UNITPARTS* parts = FindBodyPartsInline(mario);
    BattleCheckDamage(system, mario, parts, data::g_WeaponTable.Find(weapon), BTL_CODE_FLAG_LASTATTACK);
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->majinaiCount--;
    pouch->majinaiLeft = -1;
    pouch->majinaiEffect = 0;
    if (pouch->majinaiCount == 0) {
        g_BattleWork->m_BattleFlags |= BATTLEFLAG_MAJINAI_EFFECT_END;
    }
    as::Context::current()->done();
}

/** Uses up Merlee's charm for a stronger attack. */
static void MajinaiPowerupDone() {
    MajinaiDone(1, "OTHER_WEAPON_MAJINAI_POWERUP");
}

/** Uses up Merlee's charm for a stronger defence. */
static void MajinaiDefenseupDone() {
    MajinaiDone(2, "OTHER_WEAPON_MAJINAI_DEFENSEUP");
}

/** Puts the item `id` into the pouch; false when there is no room. */
static bool GetItem(const as::string& id) {
    as::Context::current()->done();
    bool got = pouch::g_PouchData->getItem(id.c_str());
    if (got) {
        wld::fld::item::SetCollected(as::string(id.c_str()));
    }
    return got;
}

/** The area and the stage of this battle as one name. */
static as::string GetBattleSetStageID() {
    BattleSetData* set = g_BattleWork->m_FieldBattleInfo->m_SetData;
    as::Context::current()->done();
    return as::string(as::string(data::g_DisposArea.c_str()) + as::string("-") +
                      as::string(set->m_BgSetAttack->m_StageName));
}

/**
 * Drops `coin` coins around (x, y, z) as field items, one each call; the coins that no longer fit among the
 * field's items go into the pouch at once. m_NativeWork counts the coins dropped, m_NativeWork2 is the angle
 * of the next and m_NativeWorks[0] the room left.
 */
static void DropCoin(s32 coin, f32 x, f32 y, f32 z) {
    as::Context* context = as::Context::current();
    s32& dropped = context->m_NativeWork.refInt();
    f32& angle = context->m_NativeWork2.refFloat();
    s32& room = context->m_NativeWorks[0].refInt();
    if (as::Context::running()->isFirstCall()) {
        dropped = 0;
        angle = 0.0f;
        room = coin;
        // The room is 100 minus the items on the field that are shown and not being picked up.
        std::list<wld::fld::item::Item*> items;
        for (wld::chr::Chr& chr : wld::fld::g_Manager->m_ItemManager->m_ChrList) {
            bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
            if (active) {
                items.push_back(wld::chr::DynamicCast<wld::fld::item::Item>(&chr));
            }
        }
        s32 counted = 0;
        for (wld::fld::item::Item* item : items) {
            if (!item->m_GetItem) {
                counted += item->isVisible();
            }
        }
        room = 100 - counted;
    }
    f32 step = 360.0f / coin;
    wld::fld::item::SetupParam param;
    param.itemId = room > 0 ? "ITEM_USE_COIN" : "ITEM_IMM_COIN";
    param.name = "dropitem";
    param.pos = math::Vec3(x, y, z);
    param.dir = angle;
    param.moveSpeed = 0.1f;
    param.vanishType = wld::fld::item::VANISH_TYPE_TIME;
    param.entryType = wld::fld::item::ENTRY_TYPE_DROP;
    param.fromType = wld::fld::item::FROM_TYPE_ENEMY;
    wld::fld::g_Manager->m_ItemManager->entry(&param);
    dropped++;
    angle += step;
    if (room-- <= 0) {
        // The rest go into the pouch.
        s32 rest = coin - dropped;
        dropped = coin;
        pouch::PouchData* pouch = pouch::g_PouchData;
        if (pouch->coin == pouch::COIN_MAX && rest > 0) {
            pouch::g_CoinOverflow = true;
        }
        pouch->coin = std::min<s16>(std::max<s16>(pouch->coin + rest, 0), pouch::COIN_MAX);
    }
    s32 d = dropped;
    as::Context* ctx = as::Context::current();
    if (d < coin) {
        ctx->wait();
    } else {
        ctx->done();
    }
}

/** Plays the sound `flag` for unit `id`, at a point of the stage. */
static snd::VoiceHandle PlaySE(s32 id, const as::string& flag, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    snd::VoiceHandle handle;
    if (unit != nullptr) {
        handle = snd::se::PlayPos("", unit::GetSoundSignalName(unit, flag.c_str()).c_str(), x, y, z, snd::Fade(0.0f),
                                  0.0f, 1.0f);
    }
    as::Context::current()->done();
    return handle;
}

/** Plays the sound `flag` at unit `id`. */
static snd::VoiceHandle PlaySE(s32 id, const as::string& flag) {
    BTLUNIT* unit = GetUnit(id);
    snd::VoiceHandle handle;
    if (unit != nullptr) {
        const char* name = flag.c_str();
        handle = unit->getBodyParts()->playSePos(name, 0.0f, 1.0f, 0.0f);
    }
    as::Context::current()->done();
    return handle;
}

/** Plays the sound `flag` at a part of unit `id`. */
static snd::VoiceHandle PlaySE(s32 id, s32 parts_id, const as::string& flag) {
    BTLUNIT* unit = GetUnit(id);
    unit::UNITPARTS* parts = unit != nullptr ? unit->getParts(parts_id) : nullptr;
    snd::VoiceHandle handle;
    if (parts != nullptr) {
        // FAKE: counts as a use of the handle, so that clearing its serial number before the sound starts is
        // not dropped, as in the other PlaySE forms.
        FAKE_USE_VOLATILE(&handle);
        handle = parts->playSePos(flag.c_str(), 0.0f, 1.0f, 0.0f);
    }
    as::Context::current()->done();
    return handle;
}

static as::RegisterNamespace s_Namespace("btl");
static as::RegisterGlobalProperty s_ENCOUNTTYPE_NULL("btl", "const as_s32 ENCOUNTTYPE_NULL", &wld::btl::ENCOUNTTYPE_NULL);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_NORMAL("btl", "const as_s32 ENCOUNTTYPE_NORMAL", &wld::btl::ENCOUNTTYPE_NORMAL);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_STAMP("btl", "const as_s32 ENCOUNTTYPE_STAMP", &wld::btl::ENCOUNTTYPE_STAMP);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_STAMP_TOGE("btl", "const as_s32 ENCOUNTTYPE_STAMP_TOGE", &wld::btl::ENCOUNTTYPE_STAMP_TOGE);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_KURURIN_STAMP("btl", "const as_s32 ENCOUNTTYPE_KURURIN_STAMP", &wld::btl::ENCOUNTTYPE_KURURIN_STAMP);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_JYABARA_STAMP("btl", "const as_s32 ENCOUNTTYPE_JYABARA_STAMP", &wld::btl::ENCOUNTTYPE_JYABARA_STAMP);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_HAMMER("btl", "const as_s32 ENCOUNTTYPE_HAMMER", &wld::btl::ENCOUNTTYPE_HAMMER);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_KAITEN_HAMMER("btl", "const as_s32 ENCOUNTTYPE_KAITEN_HAMMER", &wld::btl::ENCOUNTTYPE_KAITEN_HAMMER);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_ULTRA_HAMMER("btl", "const as_s32 ENCOUNTTYPE_ULTRA_HAMMER", &wld::btl::ENCOUNTTYPE_ULTRA_HAMMER);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_HAMMER_TOGE("btl", "const as_s32 ENCOUNTTYPE_HAMMER_TOGE", &wld::btl::ENCOUNTTYPE_HAMMER_TOGE);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_KAITEN_HAMMER_TOGE("btl", "const as_s32 ENCOUNTTYPE_KAITEN_HAMMER_TOGE", &wld::btl::ENCOUNTTYPE_KAITEN_HAMMER_TOGE);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_ULTRA_HAMMER_TOGE("btl", "const as_s32 ENCOUNTTYPE_ULTRA_HAMMER_TOGE", &wld::btl::ENCOUNTTYPE_ULTRA_HAMMER_TOGE);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_KOURA("btl", "const as_s32 ENCOUNTTYPE_KOURA", &wld::btl::ENCOUNTTYPE_KOURA);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_BOMB("btl", "const as_s32 ENCOUNTTYPE_BOMB", &wld::btl::ENCOUNTTYPE_BOMB);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_BOMB_TOGE("btl", "const as_s32 ENCOUNTTYPE_BOMB_TOGE", &wld::btl::ENCOUNTTYPE_BOMB_TOGE);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_MONSTER_ATTACK("btl", "const as_s32 ENCOUNTTYPE_MONSTER_ATTACK", &wld::btl::ENCOUNTTYPE_MONSTER_ATTACK);
static as::RegisterGlobalProperty s_ENCOUNTTYPE_EPILOGUE("btl", "const as_s32 ENCOUNTTYPE_EPILOGUE", &wld::btl::ENCOUNTTYPE_EPILOGUE);
static as::RegisterGlobalProperty s_FIRSTATTACK_NOTHING("btl", "const as_s32 FIRSTATTACK_NOTHING", &wld::btl::FIRSTATTACK_NOTHING);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_NORMAL_JUMP("btl", "const as_s32 FIRSTATTACK_MARIO_NORMAL_JUMP", &wld::btl::FIRSTATTACK_MARIO_NORMAL_JUMP);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_KURURIN_JUMP("btl", "const as_s32 FIRSTATTACK_MARIO_KURURIN_JUMP", &wld::btl::FIRSTATTACK_MARIO_KURURIN_JUMP);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_JYABARA_JUMP("btl", "const as_s32 FIRSTATTACK_MARIO_JYABARA_JUMP", &wld::btl::FIRSTATTACK_MARIO_JYABARA_JUMP);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_NORMAL_HAMMER("btl", "const as_s32 FIRSTATTACK_MARIO_NORMAL_HAMMER", &wld::btl::FIRSTATTACK_MARIO_NORMAL_HAMMER);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_KAITEN_HAMMER("btl", "const as_s32 FIRSTATTACK_MARIO_KAITEN_HAMMER", &wld::btl::FIRSTATTACK_MARIO_KAITEN_HAMMER);
static as::RegisterGlobalProperty s_FIRSTATTACK_MARIO_ULTRA_HAMMER("btl", "const as_s32 FIRSTATTACK_MARIO_ULTRA_HAMMER", &wld::btl::FIRSTATTACK_MARIO_ULTRA_HAMMER);
static as::RegisterGlobalProperty s_FIRSTATTACK_PARTY_KOURA_ATTACK("btl", "const as_s32 FIRSTATTACK_PARTY_KOURA_ATTACK", &wld::btl::FIRSTATTACK_PARTY_KOURA_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_PARTY_BOMB_ATTACK("btl", "const as_s32 FIRSTATTACK_PARTY_BOMB_ATTACK", &wld::btl::FIRSTATTACK_PARTY_BOMB_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_MONSTER_ATTACK("btl", "const as_s32 FIRSTATTACK_MONSTER_ATTACK", &wld::btl::FIRSTATTACK_MONSTER_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_PATAPATA_ATTACK("btl", "const as_s32 FIRSTATTACK_PATAPATA_ATTACK", &wld::btl::FIRSTATTACK_PATAPATA_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_NOKONOKO_ATTACK("btl", "const as_s32 FIRSTATTACK_NOKONOKO_ATTACK", &wld::btl::FIRSTATTACK_NOKONOKO_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_HONENOKO_HONEHONE_STRIKE("btl", "const as_s32 FIRSTATTACK_HONENOKO_HONEHONE_STRIKE", &wld::btl::FIRSTATTACK_HONENOKO_HONEHONE_STRIKE);
static as::RegisterGlobalProperty s_FIRSTATTACK_SINNOSUKE_ATTACK("btl", "const as_s32 FIRSTATTACK_SINNOSUKE_ATTACK", &wld::btl::FIRSTATTACK_SINNOSUKE_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_SINEMON_ATTACK("btl", "const as_s32 FIRSTATTACK_SINEMON_ATTACK", &wld::btl::FIRSTATTACK_SINEMON_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_TOGEDARUMA_ATTACK("btl", "const as_s32 FIRSTATTACK_TOGEDARUMA_ATTACK", &wld::btl::FIRSTATTACK_TOGEDARUMA_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_KURIBOO_ZUTSUKI("btl", "const as_s32 FIRSTATTACK_KURIBOO_ZUTSUKI", &wld::btl::FIRSTATTACK_KURIBOO_ZUTSUKI);
static as::RegisterGlobalProperty s_FIRSTATTACK_BARRIERN_BEAM("btl", "const as_s32 FIRSTATTACK_BARRIERN_BEAM", &wld::btl::FIRSTATTACK_BARRIERN_BEAM);
static as::RegisterGlobalProperty s_FIRSTATTACK_PAKKUN_ATTACK("btl", "const as_s32 FIRSTATTACK_PAKKUN_ATTACK", &wld::btl::FIRSTATTACK_PAKKUN_ATTACK);
static as::RegisterGlobalProperty s_FIRSTATTACK_EPILOGUE("btl", "const as_s32 FIRSTATTACK_EPILOGUE", &wld::btl::FIRSTATTACK_EPILOGUE);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_HIT("btl", "const as_s32 BTL_CODE_PROPHECY_HIT", &wld::btl::BTL_CODE_PROPHECY_HIT);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_MISS("btl", "const as_s32 BTL_CODE_PROPHECY_MISS", &wld::btl::BTL_CODE_PROPHECY_MISS);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_LUCKY("btl", "const as_s32 BTL_CODE_PROPHECY_LUCKY", &wld::btl::BTL_CODE_PROPHECY_LUCKY);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_TRANS("btl", "const as_s32 BTL_CODE_PROPHECY_TRANS", &wld::btl::BTL_CODE_PROPHECY_TRANS);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_COUNTER_THORN_FRONT("btl", "const as_s32 BTL_CODE_PROPHECY_COUNTER_THORN_FRONT", &wld::btl::BTL_CODE_PROPHECY_COUNTER_THORN_FRONT);
static as::RegisterGlobalProperty s_BTL_CODE_PROPHECY_DODGE("btl", "const as_s32 BTL_CODE_PROPHECY_DODGE", &wld::btl::BTL_CODE_PROPHECY_DODGE);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_THORN_FRONT("btl", "const as_s32 BTL_CODE_PRECOUNTER_THORN_FRONT", &wld::btl::BTL_CODE_PRECOUNTER_THORN_FRONT);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_THORN_HEAD("btl", "const as_s32 BTL_CODE_PRECOUNTER_THORN_HEAD", &wld::btl::BTL_CODE_PRECOUNTER_THORN_HEAD);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_THORN_SIDE("btl", "const as_s32 BTL_CODE_PRECOUNTER_THORN_SIDE", &wld::btl::BTL_CODE_PRECOUNTER_THORN_SIDE);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_FIRE("btl", "const as_s32 BTL_CODE_PRECOUNTER_FIRE", &wld::btl::BTL_CODE_PRECOUNTER_FIRE);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_ICE("btl", "const as_s32 BTL_CODE_PRECOUNTER_ICE", &wld::btl::BTL_CODE_PRECOUNTER_ICE);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_MINE("btl", "const as_s32 BTL_CODE_PRECOUNTER_MINE", &wld::btl::BTL_CODE_PRECOUNTER_MINE);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_BOMB("btl", "const as_s32 BTL_CODE_PRECOUNTER_BOMB", &wld::btl::BTL_CODE_PRECOUNTER_BOMB);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_BIRIBIRI("btl", "const as_s32 BTL_CODE_PRECOUNTER_BIRIBIRI", &wld::btl::BTL_CODE_PRECOUNTER_BIRIBIRI);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_POISON("btl", "const as_s32 BTL_CODE_PRECOUNTER_POISON", &wld::btl::BTL_CODE_PRECOUNTER_POISON);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_COUNTER("btl", "const as_s32 BTL_CODE_PRECOUNTER_COUNTER", &wld::btl::BTL_CODE_PRECOUNTER_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_PRECOUNTER_BOMB_COUNTER("btl", "const as_s32 BTL_CODE_PRECOUNTER_BOMB_COUNTER", &wld::btl::BTL_CODE_PRECOUNTER_BOMB_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_HIT("btl", "const as_s32 BTL_CODE_HIT", &wld::btl::BTL_CODE_HIT);
static as::RegisterGlobalProperty s_BTL_CODE_NOTHING("btl", "const as_s32 BTL_CODE_NOTHING", &wld::btl::BTL_CODE_NOTHING);
static as::RegisterGlobalProperty s_BTL_CODE_AC_DODGE("btl", "const as_s32 BTL_CODE_AC_DODGE", &wld::btl::BTL_CODE_AC_DODGE);
static as::RegisterGlobalProperty s_BTL_CODE_AC_COUNTER("btl", "const as_s32 BTL_CODE_AC_COUNTER", &wld::btl::BTL_CODE_AC_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_SUPPORT("btl", "const as_s32 BTL_CODE_DMG_SUPPORT", &wld::btl::BTL_CODE_DMG_SUPPORT);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_NORMAL("btl", "const as_s32 BTL_CODE_DMG_NORMAL", &wld::btl::BTL_CODE_DMG_NORMAL);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_FIRE("btl", "const as_s32 BTL_CODE_DMG_FIRE", &wld::btl::BTL_CODE_DMG_FIRE);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_EXPLOSION("btl", "const as_s32 BTL_CODE_DMG_EXPLOSION", &wld::btl::BTL_CODE_DMG_EXPLOSION);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_COLD("btl", "const as_s32 BTL_CODE_DMG_COLD", &wld::btl::BTL_CODE_DMG_COLD);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_THUNDER("btl", "const as_s32 BTL_CODE_DMG_THUNDER", &wld::btl::BTL_CODE_DMG_THUNDER);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_TERROR("btl", "const as_s32 BTL_CODE_DMG_TERROR", &wld::btl::BTL_CODE_DMG_TERROR);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_BLOW("btl", "const as_s32 BTL_CODE_DMG_BLOW", &wld::btl::BTL_CODE_DMG_BLOW);
static as::RegisterGlobalProperty s_BTL_CODE_DMG_NOTHING("btl", "const as_s32 BTL_CODE_DMG_NOTHING", &wld::btl::BTL_CODE_DMG_NOTHING);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_THORN_HEAD("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_THORN_HEAD", &wld::btl::BTL_CODE_AVOID_COUNTER_THORN_HEAD);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_THORN_FRONT("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_THORN_FRONT", &wld::btl::BTL_CODE_AVOID_COUNTER_THORN_FRONT);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_THORN_SIDE("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_THORN_SIDE", &wld::btl::BTL_CODE_AVOID_COUNTER_THORN_SIDE);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_FIRE("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_FIRE", &wld::btl::BTL_CODE_AVOID_COUNTER_FIRE);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_ICE("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_ICE", &wld::btl::BTL_CODE_AVOID_COUNTER_ICE);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_THUNDER("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_THUNDER", &wld::btl::BTL_CODE_AVOID_COUNTER_THUNDER);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_POISON("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_POISON", &wld::btl::BTL_CODE_AVOID_COUNTER_POISON);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_LUCKY("btl", "const as_s32 BTL_CODE_AVOID_LUCKY", &wld::btl::BTL_CODE_AVOID_LUCKY);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_DODGE("btl", "const as_s32 BTL_CODE_AVOID_DODGE", &wld::btl::BTL_CODE_AVOID_DODGE);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_MISS("btl", "const as_s32 BTL_CODE_AVOID_MISS", &wld::btl::BTL_CODE_AVOID_MISS);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_GUARD("btl", "const as_s32 BTL_CODE_AVOID_GUARD", &wld::btl::BTL_CODE_AVOID_GUARD);
static as::RegisterGlobalProperty s_BTL_CODE_AVOID_COUNTER_AC("btl", "const as_s32 BTL_CODE_AVOID_COUNTER_AC", &wld::btl::BTL_CODE_AVOID_COUNTER_AC);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_THORN_HEAD("btl", "const as_s32 BTL_CODE_COUNTERDMG_THORN_HEAD", &wld::btl::BTL_CODE_COUNTERDMG_THORN_HEAD);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_THORN_FRONT("btl", "const as_s32 BTL_CODE_COUNTERDMG_THORN_FRONT", &wld::btl::BTL_CODE_COUNTERDMG_THORN_FRONT);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_THORN_SIDE("btl", "const as_s32 BTL_CODE_COUNTERDMG_THORN_SIDE", &wld::btl::BTL_CODE_COUNTERDMG_THORN_SIDE);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_FIRE("btl", "const as_s32 BTL_CODE_COUNTERDMG_FIRE", &wld::btl::BTL_CODE_COUNTERDMG_FIRE);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_ICE("btl", "const as_s32 BTL_CODE_COUNTERDMG_ICE", &wld::btl::BTL_CODE_COUNTERDMG_ICE);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_THUNDER("btl", "const as_s32 BTL_CODE_COUNTERDMG_THUNDER", &wld::btl::BTL_CODE_COUNTERDMG_THUNDER);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_MINE("btl", "const as_s32 BTL_CODE_COUNTERDMG_MINE", &wld::btl::BTL_CODE_COUNTERDMG_MINE);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_BOMB("btl", "const as_s32 BTL_CODE_COUNTERDMG_BOMB", &wld::btl::BTL_CODE_COUNTERDMG_BOMB);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_POISON("btl", "const as_s32 BTL_CODE_COUNTERDMG_POISON", &wld::btl::BTL_CODE_COUNTERDMG_POISON);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_BIRIBIRI("btl", "const as_s32 BTL_CODE_COUNTERDMG_BIRIBIRI", &wld::btl::BTL_CODE_COUNTERDMG_BIRIBIRI);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_COUNTER("btl", "const as_s32 BTL_CODE_COUNTERDMG_COUNTER", &wld::btl::BTL_CODE_COUNTERDMG_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_BOMB_COUNTER("btl", "const as_s32 BTL_CODE_COUNTERDMG_BOMB_COUNTER", &wld::btl::BTL_CODE_COUNTERDMG_BOMB_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_COUNTER_AC("btl", "const as_s32 BTL_CODE_COUNTERDMG_COUNTER_AC", &wld::btl::BTL_CODE_COUNTERDMG_COUNTER_AC);
static as::RegisterGlobalProperty s_BTL_CODE_GUARD("btl", "const as_s32 BTL_CODE_GUARD", &wld::btl::BTL_CODE_GUARD);
static as::RegisterGlobalProperty s_BTL_CODE_FIRST_ATTACK_POSITION("btl", "const as_s32 BTL_CODE_FIRST_ATTACK_POSITION", &wld::btl::BTL_CODE_FIRST_ATTACK_POSITION);
static as::RegisterGlobalProperty s_BTL_CODE_COUNTERDMG_AVOID_COUNTER("btl", "const as_s32 BTL_CODE_COUNTERDMG_AVOID_COUNTER", &wld::btl::BTL_CODE_COUNTERDMG_AVOID_COUNTER);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_LASTATTACK("btl", "as_s32 BTL_CODE_FLAG_LASTATTACK", &wld::btl::BTL_CODE_FLAG_LASTATTACK);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_FATAL("btl", "as_s32 BTL_CODE_FLAG_FATAL", &wld::btl::BTL_CODE_FLAG_FATAL);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_FATAL_UNDEAD("btl", "as_s32 BTL_CODE_FLAG_FATAL_UNDEAD", &wld::btl::BTL_CODE_FLAG_FATAL_UNDEAD);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_EMERGENCY_REVIVAL("btl", "as_s32 BTL_CODE_FLAG_EMERGENCY_REVIVAL", &wld::btl::BTL_CODE_FLAG_EMERGENCY_REVIVAL);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_SINGLE("btl", "as_s32 BTL_CODE_FLAG_SINGLE", &wld::btl::BTL_CODE_FLAG_SINGLE);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_ABSORB("btl", "as_s32 BTL_CODE_FLAG_ABSORB", &wld::btl::BTL_CODE_FLAG_ABSORB);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_INVALID_ATTACK("btl", "as_s32 BTL_CODE_FLAG_INVALID_ATTACK", &wld::btl::BTL_CODE_FLAG_INVALID_ATTACK);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_CRUSH_ICE_DEAD("btl", "as_s32 BTL_CODE_FLAG_CRUSH_ICE_DEAD", &wld::btl::BTL_CODE_FLAG_CRUSH_ICE_DEAD);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_ATTACK_AC_SUCCESS("btl", "as_s32 BTL_CODE_FLAG_ATTACK_AC_SUCCESS", &wld::btl::BTL_CODE_FLAG_ATTACK_AC_SUCCESS);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_DEFENCE_AC_SUCCESS("btl", "as_s32 BTL_CODE_FLAG_DEFENCE_AC_SUCCESS", &wld::btl::BTL_CODE_FLAG_DEFENCE_AC_SUCCESS);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_COUNTER_AC_SUCCESS("btl", "as_s32 BTL_CODE_FLAG_COUNTER_AC_SUCCESS", &wld::btl::BTL_CODE_FLAG_COUNTER_AC_SUCCESS);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_ALWAYS_HIT("btl", "as_s32 BTL_CODE_FLAG_ALWAYS_HIT", &wld::btl::BTL_CODE_FLAG_ALWAYS_HIT);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_TURN("btl", "as_s32 BTL_CODE_FLAG_TURN", &wld::btl::BTL_CODE_FLAG_TURN);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_LOST_FEATHER("btl", "as_s32 BTL_CODE_FLAG_LOST_FEATHER", &wld::btl::BTL_CODE_FLAG_LOST_FEATHER);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_FIRSTATTACK("btl", "as_s32 BTL_CODE_FLAG_FIRSTATTACK", &wld::btl::BTL_CODE_FLAG_FIRSTATTACK);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_PIKKYORO_A("btl", "as_s32 BTL_CODE_FLAG_PIKKYORO_A", &wld::btl::BTL_CODE_FLAG_PIKKYORO_A);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_PIKKYORO_B("btl", "as_s32 BTL_CODE_FLAG_PIKKYORO_B", &wld::btl::BTL_CODE_FLAG_PIKKYORO_B);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_PIKKYORO_C("btl", "as_s32 BTL_CODE_FLAG_PIKKYORO_C", &wld::btl::BTL_CODE_FLAG_PIKKYORO_C);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_PIKKYORO_D("btl", "as_s32 BTL_CODE_FLAG_PIKKYORO_D", &wld::btl::BTL_CODE_FLAG_PIKKYORO_D);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_PIKKYORO_E("btl", "as_s32 BTL_CODE_FLAG_PIKKYORO_E", &wld::btl::BTL_CODE_FLAG_PIKKYORO_E);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_ACFAIL_NO_EFFECT("btl", "as_s32 BTL_CODE_FLAG_ACFAIL_NO_EFFECT", &wld::btl::BTL_CODE_FLAG_ACFAIL_NO_EFFECT);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_EVERY_TIMING_EFFECT("btl", "as_s32 BTL_CODE_FLAG_EVERY_TIMING_EFFECT", &wld::btl::BTL_CODE_FLAG_EVERY_TIMING_EFFECT);
static as::RegisterGlobalProperty s_BTL_CODE_FLAG_IRON_BREAK("btl", "as_s32 BTL_CODE_FLAG_IRON_BREAK", &wld::btl::BTL_CODE_FLAG_IRON_BREAK);
static as::RegisterGlobalProperty s_STATUS_ALLERGY("btl", "const as_s32 STATUS_ALLERGY", &wld::btl::STATUS_ALLERGY);
static as::RegisterGlobalProperty s_STATUS_SLEEP("btl", "const as_s32 STATUS_SLEEP", &wld::btl::STATUS_SLEEP);
static as::RegisterGlobalProperty s_STATUS_STAN("btl", "const as_s32 STATUS_STAN", &wld::btl::STATUS_STAN);
static as::RegisterGlobalProperty s_STATUS_GURUGURU("btl", "const as_s32 STATUS_GURUGURU", &wld::btl::STATUS_GURUGURU);
static as::RegisterGlobalProperty s_STATUS_POISON("btl", "const as_s32 STATUS_POISON", &wld::btl::STATUS_POISON);
static as::RegisterGlobalProperty s_STATUS_CONFUSION("btl", "const as_s32 STATUS_CONFUSION", &wld::btl::STATUS_CONFUSION);
static as::RegisterGlobalProperty s_STATUS_BIRIBIRI("btl", "const as_s32 STATUS_BIRIBIRI", &wld::btl::STATUS_BIRIBIRI);
static as::RegisterGlobalProperty s_STATUS_DODGE("btl", "const as_s32 STATUS_DODGE", &wld::btl::STATUS_DODGE);
static as::RegisterGlobalProperty s_STATUS_FIRE("btl", "const as_s32 STATUS_FIRE", &wld::btl::STATUS_FIRE);
static as::RegisterGlobalProperty s_STATUS_FREEZE("btl", "const as_s32 STATUS_FREEZE", &wld::btl::STATUS_FREEZE);
static as::RegisterGlobalProperty s_STATUS_BIG("btl", "const as_s32 STATUS_BIG", &wld::btl::STATUS_BIG);
static as::RegisterGlobalProperty s_STATUS_SMALL("btl", "const as_s32 STATUS_SMALL", &wld::btl::STATUS_SMALL);
static as::RegisterGlobalProperty s_STATUS_TUYOTUYO("btl", "const as_s32 STATUS_TUYOTUYO", &wld::btl::STATUS_TUYOTUYO);
static as::RegisterGlobalProperty s_STATUS_YOWAYOWA("btl", "const as_s32 STATUS_YOWAYOWA", &wld::btl::STATUS_YOWAYOWA);
static as::RegisterGlobalProperty s_STATUS_HARD("btl", "const as_s32 STATUS_HARD", &wld::btl::STATUS_HARD);
static as::RegisterGlobalProperty s_STATUS_SOFT("btl", "const as_s32 STATUS_SOFT", &wld::btl::STATUS_SOFT);
static as::RegisterGlobalProperty s_STATUS_CHARGE("btl", "const as_s32 STATUS_CHARGE", &wld::btl::STATUS_CHARGE);
static as::RegisterGlobalProperty s_STATUS_OVERTURN("btl", "const as_s32 STATUS_OVERTURN", &wld::btl::STATUS_OVERTURN);
static as::RegisterGlobalProperty s_STATUS_TRANS("btl", "const as_s32 STATUS_TRANS", &wld::btl::STATUS_TRANS);
static as::RegisterGlobalProperty s_STATUS_QUICK("btl", "const as_s32 STATUS_QUICK", &wld::btl::STATUS_QUICK);
static as::RegisterGlobalProperty s_STATUS_SLOW("btl", "const as_s32 STATUS_SLOW", &wld::btl::STATUS_SLOW);
static as::RegisterGlobalProperty s_STATUS_COUNTER("btl", "const as_s32 STATUS_COUNTER", &wld::btl::STATUS_COUNTER);
static as::RegisterGlobalProperty s_STATUS_BOMB_COUNTER("btl", "const as_s32 STATUS_BOMB_COUNTER", &wld::btl::STATUS_BOMB_COUNTER);
static as::RegisterGlobalProperty s_STATUS_REGENERATION_HP("btl", "const as_s32 STATUS_REGENERATION_HP", &wld::btl::STATUS_REGENERATION_HP);
static as::RegisterGlobalProperty s_STATUS_REGENERATION_FP("btl", "const as_s32 STATUS_REGENERATION_FP", &wld::btl::STATUS_REGENERATION_FP);
static as::RegisterGlobalProperty s_STATUS_TERROR("btl", "const as_s32 STATUS_TERROR", &wld::btl::STATUS_TERROR);
static as::RegisterGlobalProperty s_STATUS_BLOW("btl", "const as_s32 STATUS_BLOW", &wld::btl::STATUS_BLOW);
static as::RegisterGlobalProperty s_STATUS_DEAD("btl", "const as_s32 STATUS_DEAD", &wld::btl::STATUS_DEAD);
static as::RegisterGlobalProperty s_STATUS_NO_JUMP("btl", "const as_s32 STATUS_NO_JUMP", &wld::btl::STATUS_NO_JUMP);
static as::RegisterGlobalProperty s_STATUS_NO_HAMMER("btl", "const as_s32 STATUS_NO_HAMMER", &wld::btl::STATUS_NO_HAMMER);
static as::RegisterGlobalProperty s_STATUS_NO_WAZA("btl", "const as_s32 STATUS_NO_WAZA", &wld::btl::STATUS_NO_WAZA);
static as::RegisterGlobalProperty s_STATUS_MAJINAI_POWERUP("btl", "const as_s32 STATUS_MAJINAI_POWERUP", &wld::btl::STATUS_MAJINAI_POWERUP);
static as::RegisterGlobalProperty s_STATUS_MAJINAI_DEFENSEUP("btl", "const as_s32 STATUS_MAJINAI_DEFENSEUP", &wld::btl::STATUS_MAJINAI_DEFENSEUP);
static as::RegisterGlobalProperty s_STATUS_NORMAL("btl", "const as_s32 STATUS_NORMAL", &wld::btl::STATUS_NORMAL);
static as::RegisterGlobalProperty s_POSETYPE_NOTHING("btl", "const as_s32 POSETYPE_NOTHING", &wld::btl::POSETYPE_NOTHING);
static as::RegisterGlobalProperty s_POSETYPE_DMG_START("btl", "const as_s32 POSETYPE_DMG_START", &wld::btl::POSETYPE_DMG_START);
static as::RegisterGlobalProperty s_POSETYPE_DMG_FIRE_1("btl", "const as_s32 POSETYPE_DMG_FIRE_1", &wld::btl::POSETYPE_DMG_FIRE_1);
static as::RegisterGlobalProperty s_POSETYPE_DMG_FIRE_2("btl", "const as_s32 POSETYPE_DMG_FIRE_2", &wld::btl::POSETYPE_DMG_FIRE_2);
static as::RegisterGlobalProperty s_POSETYPE_DMG_AC_DEFENCE_SUCCESS("btl", "const as_s32 POSETYPE_DMG_AC_DEFENCE_SUCCESS", &wld::btl::POSETYPE_DMG_AC_DEFENCE_SUCCESS);
static as::RegisterGlobalProperty s_POSETYPE_DMG_AC_DEFENCE_DODGE("btl", "const as_s32 POSETYPE_DMG_AC_DEFENCE_DODGE", &wld::btl::POSETYPE_DMG_AC_DEFENCE_DODGE);
static as::RegisterGlobalProperty s_POSETYPE_DMG_ICE("btl", "const as_s32 POSETYPE_DMG_ICE", &wld::btl::POSETYPE_DMG_ICE);
static as::RegisterGlobalProperty s_POSETYPE_DMG_BIRIBIRI("btl", "const as_s32 POSETYPE_DMG_BIRIBIRI", &wld::btl::POSETYPE_DMG_BIRIBIRI);
static as::RegisterGlobalProperty s_POSETYPE_DMG_SUPPORT("btl", "const as_s32 POSETYPE_DMG_SUPPORT", &wld::btl::POSETYPE_DMG_SUPPORT);
static as::RegisterGlobalProperty s_POSETYPE_DMG_THORN_HEAD("btl", "const as_s32 POSETYPE_DMG_THORN_HEAD", &wld::btl::POSETYPE_DMG_THORN_HEAD);
static as::RegisterGlobalProperty s_POSETYPE_DMG_DRAIN("btl", "const as_s32 POSETYPE_DMG_DRAIN", &wld::btl::POSETYPE_DMG_DRAIN);
static as::RegisterGlobalProperty s_POSETYPE_DMG_SURPRISE("btl", "const as_s32 POSETYPE_DMG_SURPRISE", &wld::btl::POSETYPE_DMG_SURPRISE);
static as::RegisterGlobalProperty s_POSETYPE_DMG_DEFAULT("btl", "const as_s32 POSETYPE_DMG_DEFAULT", &wld::btl::POSETYPE_DMG_DEFAULT);
static as::RegisterGlobalProperty s_POSETYPE_WALK("btl", "const as_s32 POSETYPE_WALK", &wld::btl::POSETYPE_WALK);
static as::RegisterGlobalProperty s_POSETYPE_BACK("btl", "const as_s32 POSETYPE_BACK", &wld::btl::POSETYPE_BACK);
static as::RegisterGlobalProperty s_POSETYPE_RUN("btl", "const as_s32 POSETYPE_RUN", &wld::btl::POSETYPE_RUN);
static as::RegisterGlobalProperty s_POSETYPE_STAY("btl", "const as_s32 POSETYPE_STAY", &wld::btl::POSETYPE_STAY);
static as::RegisterGlobalProperty s_POSETYPE_JUMP("btl", "const as_s32 POSETYPE_JUMP", &wld::btl::POSETYPE_JUMP);
static as::RegisterGlobalProperty s_POSETYPE_GUARD("btl", "const as_s32 POSETYPE_GUARD", &wld::btl::POSETYPE_GUARD);
static as::RegisterGlobalProperty s_POSETYPE_AVOID_GUARD("btl", "const as_s32 POSETYPE_AVOID_GUARD", &wld::btl::POSETYPE_AVOID_GUARD);
static as::RegisterGlobalProperty s_POSETYPE_AVOID_THORN_SIDE("btl", "const as_s32 POSETYPE_AVOID_THORN_SIDE", &wld::btl::POSETYPE_AVOID_THORN_SIDE);
static as::RegisterGlobalProperty s_POSETYPE_AVOID_DODGE("btl", "const as_s32 POSETYPE_AVOID_DODGE", &wld::btl::POSETYPE_AVOID_DODGE);
static as::RegisterGlobalProperty s_POSETYPE_AVOID_COUNTER_AC("btl", "const as_s32 POSETYPE_AVOID_COUNTER_AC", &wld::btl::POSETYPE_AVOID_COUNTER_AC);
static as::RegisterGlobalProperty s_POSETYPE_ATTACK("btl", "const as_s32 POSETYPE_ATTACK", &wld::btl::POSETYPE_ATTACK);
static as::RegisterGlobalProperty s_POSETYPE_ATTACK_2("btl", "const as_s32 POSETYPE_ATTACK_2", &wld::btl::POSETYPE_ATTACK_2);
static as::RegisterGlobalProperty s_POSETYPE_ITEM_USE("btl", "const as_s32 POSETYPE_ITEM_USE", &wld::btl::POSETYPE_ITEM_USE);
static as::RegisterGlobalProperty s_POSETYPE_ITEM_DRINK("btl", "const as_s32 POSETYPE_ITEM_DRINK", &wld::btl::POSETYPE_ITEM_DRINK);
static as::RegisterGlobalProperty s_POSETYPE_ITEM_EAT("btl", "const as_s32 POSETYPE_ITEM_EAT", &wld::btl::POSETYPE_ITEM_EAT);
static as::RegisterGlobalProperty s_POSETYPE_ITEM_THROW("btl", "const as_s32 POSETYPE_ITEM_THROW", &wld::btl::POSETYPE_ITEM_THROW);
static as::RegisterGlobalProperty s_POSETYPE_PINCH("btl", "const as_s32 POSETYPE_PINCH", &wld::btl::POSETYPE_PINCH);
static as::RegisterGlobalProperty s_POSETYPE_DANGER("btl", "const as_s32 POSETYPE_DANGER", &wld::btl::POSETYPE_DANGER);
static as::RegisterGlobalProperty s_POSETYPE_CHRISTINE_KISS("btl", "const as_s32 POSETYPE_CHRISTINE_KISS", &wld::btl::POSETYPE_CHRISTINE_KISS);
static as::RegisterGlobalProperty s_POSETYPE_CHUCHURINA_KISS("btl", "const as_s32 POSETYPE_CHUCHURINA_KISS", &wld::btl::POSETYPE_CHUCHURINA_KISS);
static as::RegisterGlobalProperty s_POSETYPE_ESCAPE_1("btl", "const as_s32 POSETYPE_ESCAPE_1", &wld::btl::POSETYPE_ESCAPE_1);
static as::RegisterGlobalProperty s_POSETYPE_ESCAPE_2("btl", "const as_s32 POSETYPE_ESCAPE_2", &wld::btl::POSETYPE_ESCAPE_2);
static as::RegisterGlobalProperty s_POSETYPE_HAPPY_HEART("btl", "const as_s32 POSETYPE_HAPPY_HEART", &wld::btl::POSETYPE_HAPPY_HEART);
static as::RegisterGlobalProperty s_POSETYPE_HAPPY_FLOWER("btl", "const as_s32 POSETYPE_HAPPY_FLOWER", &wld::btl::POSETYPE_HAPPY_FLOWER);
static as::RegisterGlobalProperty s_POSETYPE_ZERO_GRAVITY("btl", "const as_s32 POSETYPE_ZERO_GRAVITY", &wld::btl::POSETYPE_ZERO_GRAVITY);
static as::RegisterGlobalProperty s_POSETYPE_TALK("btl", "const as_s32 POSETYPE_TALK", &wld::btl::POSETYPE_TALK);
static as::RegisterGlobalProperty s_POSETYPE_APPEAL("btl", "const as_s32 POSETYPE_APPEAL", &wld::btl::POSETYPE_APPEAL);
static as::RegisterGlobalProperty s_POSETYPE_COMMAND("btl", "const as_s32 POSETYPE_COMMAND", &wld::btl::POSETYPE_COMMAND);
static as::RegisterGlobalProperty s_POSETYPE_STOP("btl", "const as_s32 POSETYPE_STOP", &wld::btl::POSETYPE_STOP);
static as::RegisterGlobalProperty s_POSETYPE_DEFAULT("btl", "const as_s32 POSETYPE_DEFAULT", &wld::btl::POSETYPE_DEFAULT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_NULL("btl", "const as_s32 BATTLEDATAINDEX_NULL", &wld::btl::BATTLEDATAINDEX_NULL);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC("btl", "const as_s32 BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC", &wld::btl::BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_WAKEUP_EVENT("btl", "const as_s32 BATTLEDATAINDEX_WAKEUP_EVENT", &wld::btl::BATTLEDATAINDEX_WAKEUP_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_HIDE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_HIDE_EVENT", &wld::btl::BATTLEDATAINDEX_HIDE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_CHANGE_PARTY_SPAWN_INIT_EVENT("btl", "const as_s32 BATTLEDATAINDEX_CHANGE_PARTY_SPAWN_INIT_EVENT", &wld::btl::BATTLEDATAINDEX_CHANGE_PARTY_SPAWN_INIT_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_APPEAL_EVENT("btl", "const as_s32 BATTLEDATAINDEX_APPEAL_EVENT", &wld::btl::BATTLEDATAINDEX_APPEAL_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT", &wld::btl::BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_ATTACK_READY_EVENT("btl", "const as_s32 BATTLEDATAINDEX_ATTACK_READY_EVENT", &wld::btl::BATTLEDATAINDEX_ATTACK_READY_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_RECOVERY_EVENT("btl", "const as_s32 BATTLEDATAINDEX_RECOVERY_EVENT", &wld::btl::BATTLEDATAINDEX_RECOVERY_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_ATTACK_DECLARE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_ATTACK_DECLARE_EVENT", &wld::btl::BATTLEDATAINDEX_ATTACK_DECLARE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_ATTACK_END_EVENT("btl", "const as_s32 BATTLEDATAINDEX_ATTACK_END_EVENT", &wld::btl::BATTLEDATAINDEX_ATTACK_END_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_DEFAULT_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_DEFAULT_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_DEFAULT_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE("btl", "const as_s32 BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE", &wld::btl::BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_FIRE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_FIRE_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_FIRE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_EXPLOSION_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_EXPLOSION_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_EXPLOSION_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_TURN_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_TURN_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_TURN_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_LOST_FEATHER("btl", "const as_s32 BATTLEDATAINDEX_DMG_LOST_FEATHER", &wld::btl::BATTLEDATAINDEX_DMG_LOST_FEATHER);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_FAKE_DEAD_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_FAKE_DEAD_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_FAKE_DEAD_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SHELL_ATTACK("btl", "const as_s32 BATTLEDATAINDEX_DMG_SHELL_ATTACK", &wld::btl::BATTLEDATAINDEX_DMG_SHELL_ATTACK);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_ROTATE_SHELL_ATTACK("btl", "const as_s32 BATTLEDATAINDEX_DMG_ROTATE_SHELL_ATTACK", &wld::btl::BATTLEDATAINDEX_DMG_ROTATE_SHELL_ATTACK);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_KAITEN_HAMMER("btl", "const as_s32 BATTLEDATAINDEX_DMG_KAITEN_HAMMER", &wld::btl::BATTLEDATAINDEX_DMG_KAITEN_HAMMER);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_KAITEN_HAMMER_INVOLVED("btl", "const as_s32 BATTLEDATAINDEX_DMG_KAITEN_HAMMER_INVOLVED", &wld::btl::BATTLEDATAINDEX_DMG_KAITEN_HAMMER_INVOLVED);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L("btl", "const as_s32 BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L", &wld::btl::BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R("btl", "const as_s32 BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R", &wld::btl::BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L_LAST("btl", "const as_s32 BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L_LAST", &wld::btl::BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_L_LAST);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R_LAST("btl", "const as_s32 BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R_LAST", &wld::btl::BATTLEDATAINDEX_DMG_CHUCHURINA_BINTA_R_LAST);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_FRONT("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_FRONT", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_FRONT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_FIRE("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_FIRE", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_FIRE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_ICE("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_ICE", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_ICE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_THUNDER("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_THUNDER", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_THUNDER);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_POISON("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_POISON", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_POISON);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_DODGE("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_DODGE", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_DODGE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_LUCKY("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_LUCKY", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_LUCKY);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_MISS("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_MISS", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_MISS);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC("btl", "const as_s32 BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC", &wld::btl::BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_PREDEAD_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_PREDEAD_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_PREDEAD_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_DEAD_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_DEAD_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_DEAD_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE("btl", "const as_s32 BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE", &wld::btl::BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_EMERGENCY_REVIVAL_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_EMERGENCY_REVIVAL_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_EMERGENCY_REVIVAL_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_HEAVY_BOMB_EXPLOSION_EVENT("btl", "const as_s32 BATTLEDATAINDEX_HEAVY_BOMB_EXPLOSION_EVENT", &wld::btl::BATTLEDATAINDEX_HEAVY_BOMB_EXPLOSION_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_BOMZOU_EXPLOSION_EVENT("btl", "const as_s32 BATTLEDATAINDEX_BOMZOU_EXPLOSION_EVENT", &wld::btl::BATTLEDATAINDEX_BOMZOU_EXPLOSION_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SWALLOW_SAMBO_BODY("btl", "const as_s32 BATTLEDATAINDEX_DMG_SWALLOW_SAMBO_BODY", &wld::btl::BATTLEDATAINDEX_DMG_SWALLOW_SAMBO_BODY);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SWALLOW_FAILED("btl", "const as_s32 BATTLEDATAINDEX_DMG_SWALLOW_FAILED", &wld::btl::BATTLEDATAINDEX_DMG_SWALLOW_FAILED);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SWALLOW_SPEW("btl", "const as_s32 BATTLEDATAINDEX_DMG_SWALLOW_SPEW", &wld::btl::BATTLEDATAINDEX_DMG_SWALLOW_SPEW);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_SWALLOW_SHOT("btl", "const as_s32 BATTLEDATAINDEX_DMG_SWALLOW_SHOT", &wld::btl::BATTLEDATAINDEX_DMG_SWALLOW_SHOT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT("btl", "const as_s32 BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT", &wld::btl::BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_KOURA_OPEN("btl", "const as_s32 BATTLEDATAINDEX_EVT_KOURA_OPEN", &wld::btl::BATTLEDATAINDEX_EVT_KOURA_OPEN);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_KOURA_CLOSE("btl", "const as_s32 BATTLEDATAINDEX_EVT_KOURA_CLOSE", &wld::btl::BATTLEDATAINDEX_EVT_KOURA_CLOSE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_KOURA_HP_CHECK("btl", "const as_s32 BATTLEDATAINDEX_EVT_KOURA_HP_CHECK", &wld::btl::BATTLEDATAINDEX_EVT_KOURA_HP_CHECK);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_KOURA_DESTROY("btl", "const as_s32 BATTLEDATAINDEX_EVT_KOURA_DESTROY", &wld::btl::BATTLEDATAINDEX_EVT_KOURA_DESTROY);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_BATTLE_END("btl", "const as_s32 BATTLEDATAINDEX_EVT_BATTLE_END", &wld::btl::BATTLEDATAINDEX_EVT_BATTLE_END);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_WIN_REACTION("btl", "const as_s32 BATTLEDATAINDEX_EVT_WIN_REACTION", &wld::btl::BATTLEDATAINDEX_EVT_WIN_REACTION);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER("btl", "const as_s32 BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER", &wld::btl::BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_LVUP_DELETE("btl", "const as_s32 BATTLEDATAINDEX_EVT_LVUP_DELETE", &wld::btl::BATTLEDATAINDEX_EVT_LVUP_DELETE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_EMERGENCY_RECOVERY_BEFORE("btl", "const as_s32 BATTLEDATAINDEX_EVT_EMERGENCY_RECOVERY_BEFORE", &wld::btl::BATTLEDATAINDEX_EVT_EMERGENCY_RECOVERY_BEFORE);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_LECTURE_WEAPON_JUMP("btl", "const as_s32 BATTLEDATAINDEX_LECTURE_WEAPON_JUMP", &wld::btl::BATTLEDATAINDEX_LECTURE_WEAPON_JUMP);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_LECTURE_WEAPON_HAMMER("btl", "const as_s32 BATTLEDATAINDEX_LECTURE_WEAPON_HAMMER", &wld::btl::BATTLEDATAINDEX_LECTURE_WEAPON_HAMMER);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_EVT_LECTURE_END("btl", "const as_s32 BATTLEDATAINDEX_EVT_LECTURE_END", &wld::btl::BATTLEDATAINDEX_EVT_LECTURE_END);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_LECTURE_STAR_POINT("btl", "const as_s32 BATTLEDATAINDEX_LECTURE_STAR_POINT", &wld::btl::BATTLEDATAINDEX_LECTURE_STAR_POINT);
static as::RegisterGlobalProperty s_BATTLEDATAINDEX_ORIGINAL("btl", "const as_s32 BATTLEDATAINDEX_ORIGINAL", &wld::btl::BATTLEDATAINDEX_ORIGINAL);
static as::RegisterGlobalProperty s_UNITKIND_NULL("btl", "const as_s32 UNITKIND_NULL", &wld::btl::UNITKIND_NULL);
static as::RegisterGlobalProperty s_UNITKIND_MARIO("btl", "const as_s32 UNITKIND_MARIO", &wld::btl::UNITKIND_MARIO);
static as::RegisterGlobalProperty s_UNITKIND_MARIO_ETC("btl", "const as_s32 UNITKIND_MARIO_ETC", &wld::btl::UNITKIND_MARIO_ETC);
static as::RegisterGlobalProperty s_UNITKIND_ENEMY("btl", "const as_s32 UNITKIND_ENEMY", &wld::btl::UNITKIND_ENEMY);
static as::RegisterGlobalProperty s_UNITKIND_MAPOBJ("btl", "const as_s32 UNITKIND_MAPOBJ", &wld::btl::UNITKIND_MAPOBJ);
static as::RegisterGlobalProperty s_UNITKIND_NPC("btl", "const as_s32 UNITKIND_NPC", &wld::btl::UNITKIND_NPC);
static as::RegisterGlobalProperty s_UNITKIND_PARTY("btl", "const as_s32 UNITKIND_PARTY", &wld::btl::UNITKIND_PARTY);
static as::RegisterGlobalProperty s_UNITKIND_ENEMY_MAX("btl", "const as_s32 UNITKIND_ENEMY_MAX", &wld::btl::UNITKIND_ENEMY_MAX);
static as::RegisterGlobalProperty s_UNITKIND_PARTY_MAX("btl", "const as_s32 UNITKIND_PARTY_MAX", &wld::btl::UNITKIND_PARTY_MAX);
static as::RegisterGlobalProperty s_UNITKIND_MAX("btl", "const as_s32 UNITKIND_MAX", &wld::btl::UNITKIND_MAX);
static as::RegisterGlobalProperty s_UNITKILL_SET_DEADFLAG_ONLY("btl", "as_s32 UNITKILL_SET_DEADFLAG_ONLY", &wld::btl::UNITKILL_SET_DEADFLAG_ONLY);
static as::RegisterGlobalProperty s_UNITKILL_SET_UNDEAD("btl", "as_s32 UNITKILL_SET_UNDEAD", &wld::btl::UNITKILL_SET_UNDEAD);
static as::RegisterGlobalProperty s_UNITKILL_MONSTER_DEFAULT("btl", "as_s32 UNITKILL_MONSTER_DEFAULT", &wld::btl::UNITKILL_MONSTER_DEFAULT);
static as::RegisterGlobalProperty s_UNITKILL_MONSTER_UNDEAD("btl", "as_s32 UNITKILL_MONSTER_UNDEAD", &wld::btl::UNITKILL_MONSTER_UNDEAD);
static as::RegisterGlobalProperty s_UNITKILL_MONSTER_EVENT_DEAD("btl", "as_s32 UNITKILL_MONSTER_EVENT_DEAD", &wld::btl::UNITKILL_MONSTER_EVENT_DEAD);
static as::RegisterGlobalProperty s_UNITKILL_MARIO_DEFAULT("btl", "as_s32 UNITKILL_MARIO_DEFAULT", &wld::btl::UNITKILL_MARIO_DEFAULT);
static as::RegisterGlobalProperty s_UNITKILL_PARTY_DEFAULT("btl", "as_s32 UNITKILL_PARTY_DEFAULT", &wld::btl::UNITKILL_PARTY_DEFAULT);
static as::RegisterGlobalProperty s_FACE_TYPE_LOOK_POSITION("btl", "as_s32 FACE_TYPE_LOOK_POSITION", &wld::btl::FACE_TYPE_LOOK_POSITION);
static as::RegisterGlobalProperty s_FACE_TYPE_LOOK_DIRECTION("btl", "as_s32 FACE_TYPE_LOOK_DIRECTION", &wld::btl::FACE_TYPE_LOOK_DIRECTION);
static as::RegisterGlobalProperty s_FACE_TYPE_LOOK_ENEMY("btl", "as_s32 FACE_TYPE_LOOK_ENEMY", &wld::btl::FACE_TYPE_LOOK_ENEMY);
static as::RegisterGlobalProperty s_FACE_TYPE_MOVE_DIRECTION("btl", "as_s32 FACE_TYPE_MOVE_DIRECTION", &wld::btl::FACE_TYPE_MOVE_DIRECTION);
static as::RegisterGlobalProperty s_FACE_TYPE_TARGET("btl", "as_s32 FACE_TYPE_TARGET", &wld::btl::FACE_TYPE_TARGET);
static as::RegisterGlobalProperty s_FACE_TYPE_REVERSE("btl", "as_s32 FACE_TYPE_REVERSE", &wld::btl::FACE_TYPE_REVERSE);
static as::RegisterGlobalProperty s_BATTLEFLAG_FIRST_ATTACK("btl", "as_s32 BATTLEFLAG_FIRST_ATTACK", &wld::btl::BATTLEFLAG_FIRST_ATTACK);
static as::RegisterGlobalProperty s_BATTLEFLAG_ESCAPE("btl", "as_s32 BATTLEFLAG_ESCAPE", &wld::btl::BATTLEFLAG_ESCAPE);
static as::RegisterGlobalProperty s_BATTLEFLAG_INTERRUPT("btl", "as_s32 BATTLEFLAG_INTERRUPT", &wld::btl::BATTLEFLAG_INTERRUPT);
static as::RegisterGlobalProperty s_BATTLEFLAG_INTERRUPT_DEBUG("btl", "as_s32 BATTLEFLAG_INTERRUPT_DEBUG", &wld::btl::BATTLEFLAG_INTERRUPT_DEBUG);
static as::RegisterGlobalProperty s_BATTLEFLAG_COMMAND("btl", "as_s32 BATTLEFLAG_COMMAND", &wld::btl::BATTLEFLAG_COMMAND);
static as::RegisterGlobalProperty s_BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA("btl", "as_s32 BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA", &wld::btl::BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA);
static as::RegisterGlobalProperty s_BATTLEFLAG_COMMAND_SHORTCUT_JUMP("btl", "as_s32 BATTLEFLAG_COMMAND_SHORTCUT_JUMP", &wld::btl::BATTLEFLAG_COMMAND_SHORTCUT_JUMP);
static as::RegisterGlobalProperty s_BATTLEFLAG_COMMAND_SHORTCUT_HAMMER("btl", "as_s32 BATTLEFLAG_COMMAND_SHORTCUT_HAMMER", &wld::btl::BATTLEFLAG_COMMAND_SHORTCUT_HAMMER);
static as::RegisterGlobalProperty s_BATTLEFLAG_NO_FALL_OBJECT("btl", "as_s32 BATTLEFLAG_NO_FALL_OBJECT", &wld::btl::BATTLEFLAG_NO_FALL_OBJECT);
static as::RegisterGlobalProperty s_BATTLEFLAG_TURN_RESET("btl", "as_s32 BATTLEFLAG_TURN_RESET", &wld::btl::BATTLEFLAG_TURN_RESET);
static as::RegisterGlobalProperty s_BATTLEFLAG_MAJINAI_EFFECT_END("btl", "as_s32 BATTLEFLAG_MAJINAI_EFFECT_END", &wld::btl::BATTLEFLAG_MAJINAI_EFFECT_END);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_ATTACK_AUDIENCE("btl", "as_s32 BATTLEFLAG_LECTURE_ATTACK_AUDIENCE", &wld::btl::BATTLEFLAG_LECTURE_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_JUMP("btl", "as_s32 BATTLEFLAG_LECTURE_JUMP", &wld::btl::BATTLEFLAG_LECTURE_JUMP);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_HAMMER("btl", "as_s32 BATTLEFLAG_LECTURE_HAMMER", &wld::btl::BATTLEFLAG_LECTURE_HAMMER);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_SAC("btl", "as_s32 BATTLEFLAG_LECTURE_SAC", &wld::btl::BATTLEFLAG_LECTURE_SAC);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_FREE("btl", "as_s32 BATTLEFLAG_LECTURE_FREE", &wld::btl::BATTLEFLAG_LECTURE_FREE);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_ETERNAL("btl", "as_s32 BATTLEFLAG_LECTURE_ETERNAL", &wld::btl::BATTLEFLAG_LECTURE_ETERNAL);
static as::RegisterGlobalProperty s_BATTLEFLAG_END("btl", "as_s32 BATTLEFLAG_END", &wld::btl::BATTLEFLAG_END);
static as::RegisterGlobalProperty s_BATTLEFLAG_FIRST_ACT_CURTAIN_OPEN_END("btl", "as_s32 BATTLEFLAG_FIRST_ACT_CURTAIN_OPEN_END", &wld::btl::BATTLEFLAG_FIRST_ACT_CURTAIN_OPEN_END);
static as::RegisterGlobalProperty s_BATTLEFLAG_FIGHTING_POSE_END("btl", "as_s32 BATTLEFLAG_FIGHTING_POSE_END", &wld::btl::BATTLEFLAG_FIGHTING_POSE_END);
static as::RegisterGlobalProperty s_BATTLEFLAG_REACTION_POSE_START("btl", "as_s32 BATTLEFLAG_REACTION_POSE_START", &wld::btl::BATTLEFLAG_REACTION_POSE_START);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_WALL_FALL_A1("btl", "as_s32 BATTLEFLAG_LECTURE_WALL_FALL_A1", &wld::btl::BATTLEFLAG_LECTURE_WALL_FALL_A1);
static as::RegisterGlobalProperty s_BATTLEFLAG_LECTURE_NORMAL_HAMMER("btl", "as_s32 BATTLEFLAG_LECTURE_NORMAL_HAMMER", &wld::btl::BATTLEFLAG_LECTURE_NORMAL_HAMMER);
static as::RegisterGlobalProperty s_BATTLEFLAG_REACTION_STAR_POINT("btl", "as_s32 BATTLEFLAG_REACTION_STAR_POINT", &wld::btl::BATTLEFLAG_REACTION_STAR_POINT);
static as::RegisterGlobalProperty s_BATTLEFLAG_NO_INTERRUPT("btl", "as_s32 BATTLEFLAG_NO_INTERRUPT", &wld::btl::BATTLEFLAG_NO_INTERRUPT);
static as::RegisterGlobalProperty s_ENCOUNTFLAG_NO_NULL("btl", "as_s32 ENCOUNTFLAG_NO_NULL", &wld::btl::ENCOUNTFLAG_NO_NULL);
static as::RegisterGlobalProperty s_ENCOUNTFLAG_NO_FASTATTACK("btl", "as_s32 ENCOUNTFLAG_NO_FASTATTACK", &wld::btl::ENCOUNTFLAG_NO_FASTATTACK);
static as::RegisterGlobalProperty s_ENCOUNTFLAG_NO_DEAD("btl", "as_s32 ENCOUNTFLAG_NO_DEAD", &wld::btl::ENCOUNTFLAG_NO_DEAD);
static as::RegisterGlobalProperty s_BATTLERESULT_NO_RESULT("btl", "const as_s32 BATTLERESULT_NO_RESULT", &wld::btl::BATTLERESULT_NO_RESULT);
static as::RegisterGlobalProperty s_BATTLERESULT_WIN("btl", "const as_s32 BATTLERESULT_WIN", &wld::btl::BATTLERESULT_WIN);
static as::RegisterGlobalProperty s_BATTLERESULT_WIN_WITHOUT_BATTLE("btl", "const as_s32 BATTLERESULT_WIN_WITHOUT_BATTLE", &wld::btl::BATTLERESULT_WIN_WITHOUT_BATTLE);
static as::RegisterGlobalProperty s_BATTLERESULT_LOSE("btl", "const as_s32 BATTLERESULT_LOSE", &wld::btl::BATTLERESULT_LOSE);
static as::RegisterGlobalProperty s_BATTLERESULT_ESCAPE("btl", "const as_s32 BATTLERESULT_ESCAPE", &wld::btl::BATTLERESULT_ESCAPE);
static as::RegisterGlobalProperty s_BATTLERESULT_INTERRUPT("btl", "const as_s32 BATTLERESULT_INTERRUPT", &wld::btl::BATTLERESULT_INTERRUPT);
static as::RegisterGlobalProperty s_BTL_MARIO_HAMMER_LV_1("btl", "as_s32 BTL_MARIO_HAMMER_LV_1", &wld::btl::BTL_MARIO_HAMMER_LV_1);
static as::RegisterGlobalProperty s_BTL_MARIO_HAMMER_LV_2("btl", "as_s32 BTL_MARIO_HAMMER_LV_2", &wld::btl::BTL_MARIO_HAMMER_LV_2);
static as::RegisterGlobalProperty s_BTL_MARIO_HAMMER_LV_3("btl", "as_s32 BTL_MARIO_HAMMER_LV_3", &wld::btl::BTL_MARIO_HAMMER_LV_3);
static as::RegisterGlobalProperty s_BTL_MARIO_JUMP_LV_1("btl", "as_s32 BTL_MARIO_JUMP_LV_1", &wld::btl::BTL_MARIO_JUMP_LV_1);
static as::RegisterGlobalProperty s_BTL_MARIO_JUMP_LV_2("btl", "as_s32 BTL_MARIO_JUMP_LV_2", &wld::btl::BTL_MARIO_JUMP_LV_2);
static as::RegisterGlobalProperty s_BTL_MARIO_JUMP_LV_3("btl", "as_s32 BTL_MARIO_JUMP_LV_3", &wld::btl::BTL_MARIO_JUMP_LV_3);
static as::RegisterGlobalProperty s_BTL_PARTY_LV_1("btl", "as_s32 BTL_PARTY_LV_1", &wld::btl::BTL_PARTY_LV_1);
static as::RegisterGlobalProperty s_BTL_PARTY_LV_2("btl", "as_s32 BTL_PARTY_LV_2", &wld::btl::BTL_PARTY_LV_2);
static as::RegisterGlobalProperty s_BTL_PARTY_LV_3("btl", "as_s32 BTL_PARTY_LV_3", &wld::btl::BTL_PARTY_LV_3);
static as::RegisterGlobalProperty s_BTL_PRIZELV_AC_FAILED("btl", "const as_s32 BTL_PRIZELV_AC_FAILED", &wld::btl::BTL_PRIZELV_AC_FAILED);
static as::RegisterGlobalProperty s_BTL_PRIZELV_MIN("btl", "const as_s32 BTL_PRIZELV_MIN", &wld::btl::BTL_PRIZELV_MIN);
static as::RegisterGlobalProperty s_BTL_PRIZELV_QUARTER_NICE("btl", "const as_s32 BTL_PRIZELV_QUARTER_NICE", &wld::btl::BTL_PRIZELV_QUARTER_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_HALF_NICE("btl", "const as_s32 BTL_PRIZELV_HALF_NICE", &wld::btl::BTL_PRIZELV_HALF_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_NICE("btl", "const as_s32 BTL_PRIZELV_NICE", &wld::btl::BTL_PRIZELV_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GOOD("btl", "const as_s32 BTL_PRIZELV_GOOD", &wld::btl::BTL_PRIZELV_GOOD);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GREAT("btl", "const as_s32 BTL_PRIZELV_GREAT", &wld::btl::BTL_PRIZELV_GREAT);
static as::RegisterGlobalProperty s_BTL_PRIZELV_WONDERFUL("btl", "const as_s32 BTL_PRIZELV_WONDERFUL", &wld::btl::BTL_PRIZELV_WONDERFUL);
static as::RegisterGlobalProperty s_BTL_PRIZELV_EXCELLENT("btl", "const as_s32 BTL_PRIZELV_EXCELLENT", &wld::btl::BTL_PRIZELV_EXCELLENT);
static as::RegisterGlobalProperty s_BTL_PRIZELV_MAX("btl", "const as_s32 BTL_PRIZELV_MAX", &wld::btl::BTL_PRIZELV_MAX);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GUARD("btl", "const as_s32 BTL_PRIZELV_GUARD", &wld::btl::BTL_PRIZELV_GUARD);
static as::RegisterGlobalProperty s_BTL_PRIZELV_COUNTER("btl", "const as_s32 BTL_PRIZELV_COUNTER", &wld::btl::BTL_PRIZELV_COUNTER);
static as::RegisterGlobalProperty s_BTL_PRIZELV_ACROBAT("btl", "const as_s32 BTL_PRIZELV_ACROBAT", &wld::btl::BTL_PRIZELV_ACROBAT);
static as::RegisterGlobalProperty s_BTL_PRIZELV_LUCKY("btl", "const as_s32 BTL_PRIZELV_LUCKY", &wld::btl::BTL_PRIZELV_LUCKY);
static as::RegisterGlobalProperty s_BTLSEMODE_NULL("btl", "as_s32 BTLSEMODE_NULL", &wld::btl::BTLSEMODE_NULL);
static as::RegisterGlobalProperty s_BTLSEMODE_DEFAULT("btl", "as_s32 BTLSEMODE_DEFAULT", &wld::btl::BTLSEMODE_DEFAULT);
static as::RegisterGlobalProperty s_BTLSEMODE_CURRENT("btl", "as_s32 BTLSEMODE_CURRENT", &wld::btl::BTLSEMODE_CURRENT);
static as::RegisterGlobalProperty s_BTLSEMODE_AUTO("btl", "as_s32 BTLSEMODE_AUTO", &wld::btl::BTLSEMODE_AUTO);
static as::RegisterGlobalProperty s_BTLSETYPE_RUN("btl", "as_s32 BTLSETYPE_RUN", &wld::btl::BTLSETYPE_RUN);
static as::RegisterGlobalProperty s_BTLSETYPE_WALK("btl", "as_s32 BTLSETYPE_WALK", &wld::btl::BTLSETYPE_WALK);
static as::RegisterGlobalProperty s_BTLSETYPE_JUMP("btl", "as_s32 BTLSETYPE_JUMP", &wld::btl::BTLSETYPE_JUMP);
static as::RegisterGlobalProperty s_BTLSETYPE_DIVE("btl", "as_s32 BTLSETYPE_DIVE", &wld::btl::BTLSETYPE_DIVE);
static as::RegisterGlobalProperty s_BATTLEINTERRUPT_ESCAPE("btl", "as_s32 BATTLEINTERRUPT_ESCAPE", &wld::btl::BATTLEINTERRUPT_ESCAPE);
static as::RegisterGlobalProperty s_BATTLEINTERRUPT_EVENT("btl", "as_s32 BATTLEINTERRUPT_EVENT", &wld::btl::BATTLEINTERRUPT_EVENT);
static as::RegisterGlobalProperty s_UNITSPAWN_MOVE_THIS_TURN("btl", "as_s32 UNITSPAWN_MOVE_THIS_TURN", &wld::btl::UNITSPAWN_MOVE_THIS_TURN);
static as::RegisterGlobalProperty s_UNITSPAWN_MOVE_IMMEDIATELY("btl", "as_s32 UNITSPAWN_MOVE_IMMEDIATELY", &wld::btl::UNITSPAWN_MOVE_IMMEDIATELY);
static as::RegisterGlobalProperty s_BTLPAD_STICK_UP("btl", "as_s32 BTLPAD_STICK_UP", &wld::btl::BTLPAD_STICK_UP);
static as::RegisterGlobalProperty s_BTLPAD_STICK_DOWN("btl", "as_s32 BTLPAD_STICK_DOWN", &wld::btl::BTLPAD_STICK_DOWN);
static as::RegisterGlobalProperty s_BTLPAD_STICK_LEFT("btl", "as_s32 BTLPAD_STICK_LEFT", &wld::btl::BTLPAD_STICK_LEFT);
static as::RegisterGlobalProperty s_BTLPAD_STICK_RIGHT("btl", "as_s32 BTLPAD_STICK_RIGHT", &wld::btl::BTLPAD_STICK_RIGHT);
static as::RegisterGlobalProperty s_BTLPAD_PAD_UP("btl", "as_s32 BTLPAD_PAD_UP", &wld::btl::BTLPAD_PAD_UP);
static as::RegisterGlobalProperty s_BTLPAD_PAD_DOWN("btl", "as_s32 BTLPAD_PAD_DOWN", &wld::btl::BTLPAD_PAD_DOWN);
static as::RegisterGlobalProperty s_BTLPAD_PAD_LEFT("btl", "as_s32 BTLPAD_PAD_LEFT", &wld::btl::BTLPAD_PAD_LEFT);
static as::RegisterGlobalProperty s_BTLPAD_PAD_RIGHT("btl", "as_s32 BTLPAD_PAD_RIGHT", &wld::btl::BTLPAD_PAD_RIGHT);
static as::RegisterGlobalProperty s_BTLPAD_A("btl", "as_s32 BTLPAD_A", &wld::btl::BTLPAD_A);
static as::RegisterGlobalProperty s_BTLPAD_B("btl", "as_s32 BTLPAD_B", &wld::btl::BTLPAD_B);
static as::RegisterGlobalProperty s_BTLPAD_X("btl", "as_s32 BTLPAD_X", &wld::btl::BTLPAD_X);
static as::RegisterGlobalProperty s_BTLPAD_Y("btl", "as_s32 BTLPAD_Y", &wld::btl::BTLPAD_Y);
static as::RegisterGlobalProperty s_BTLPAD_TRIGGERLEFT("btl", "as_s32 BTLPAD_TRIGGERLEFT", &wld::btl::BTLPAD_TRIGGERLEFT);
static as::RegisterGlobalProperty s_BTLPAD_TRIGGERRIGHT("btl", "as_s32 BTLPAD_TRIGGERRIGHT", &wld::btl::BTLPAD_TRIGGERRIGHT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_NO_RULE("btl", "const as_s32 BATTLERULETYPE_NO_RULE", &wld::btl::BATTLERULETYPE_NO_RULE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_USE_JUMP("btl", "const as_s32 BATTLERULETYPE_DONT_USE_JUMP", &wld::btl::BATTLERULETYPE_DONT_USE_JUMP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_USE_JUMP("btl", "const as_s32 BATTLERULETYPE_USE_JUMP", &wld::btl::BATTLERULETYPE_USE_JUMP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_USE_HAMMER("btl", "const as_s32 BATTLERULETYPE_DONT_USE_HAMMER", &wld::btl::BATTLERULETYPE_DONT_USE_HAMMER);
static as::RegisterGlobalProperty s_BATTLERULETYPE_USE_HAMMER("btl", "const as_s32 BATTLERULETYPE_USE_HAMMER", &wld::btl::BATTLERULETYPE_USE_HAMMER);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_USE_SAC("btl", "const as_s32 BATTLERULETYPE_DONT_USE_SAC", &wld::btl::BATTLERULETYPE_DONT_USE_SAC);
static as::RegisterGlobalProperty s_BATTLERULETYPE_USE_SAC("btl", "const as_s32 BATTLERULETYPE_USE_SAC", &wld::btl::BATTLERULETYPE_USE_SAC);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_GET_DAMAGE", &wld::btl::BATTLERULETYPE_MARIO_DONT_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_MARIO_GET_DAMAGE", &wld::btl::BATTLERULETYPE_MARIO_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_GET_DAMAGE", &wld::btl::BATTLERULETYPE_PARTY_DONT_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_PARTY_GET_DAMAGE", &wld::btl::BATTLERULETYPE_PARTY_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_GET_DAMAGE", &wld::btl::BATTLERULETYPE_ALL_DONT_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_GET_DAMAGE("btl", "const as_s32 BATTLERULETYPE_ALL_GET_DAMAGE", &wld::btl::BATTLERULETYPE_ALL_GET_DAMAGE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_MARIO_DONT_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_MARIO_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_MARIO_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_PARTY_DONT_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_PARTY_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_PARTY_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_ALL_DONT_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_GET_DAMAGE_COUNT("btl", "const as_s32 BATTLERULETYPE_ALL_GET_DAMAGE_COUNT", &wld::btl::BATTLERULETYPE_ALL_GET_DAMAGE_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_HP_MORE("btl", "const as_s32 BATTLERULETYPE_MARIO_HP_MORE", &wld::btl::BATTLERULETYPE_MARIO_HP_MORE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_HP_LESS("btl", "const as_s32 BATTLERULETYPE_MARIO_HP_LESS", &wld::btl::BATTLERULETYPE_MARIO_HP_LESS);
static as::RegisterGlobalProperty s_BATTLERULETYPE_RENZOKU_JUMP_SUCCESS_RECORD("btl", "const as_s32 BATTLERULETYPE_RENZOKU_JUMP_SUCCESS_RECORD", &wld::btl::BATTLERULETYPE_RENZOKU_JUMP_SUCCESS_RECORD);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_USE_ITEM", &wld::btl::BATTLERULETYPE_MARIO_DONT_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_MARIO_USE_ITEM", &wld::btl::BATTLERULETYPE_MARIO_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_USE_ITEM", &wld::btl::BATTLERULETYPE_PARTY_DONT_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_PARTY_USE_ITEM", &wld::btl::BATTLERULETYPE_PARTY_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_USE_ITEM", &wld::btl::BATTLERULETYPE_ALL_DONT_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_USE_ITEM("btl", "const as_s32 BATTLERULETYPE_ALL_USE_ITEM", &wld::btl::BATTLERULETYPE_ALL_USE_ITEM);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_MARIO_DONT_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_MARIO_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_MARIO_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_PARTY_DONT_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_PARTY_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_PARTY_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_ALL_DONT_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_CHANGE_PARTY("btl", "const as_s32 BATTLERULETYPE_ALL_CHANGE_PARTY", &wld::btl::BATTLERULETYPE_ALL_CHANGE_PARTY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_ATTACK_AUDIENCE("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_ATTACK_AUDIENCE", &wld::btl::BATTLERULETYPE_MARIO_DONT_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_ATTACK_AUDIENCE("btl", "const as_s32 BATTLERULETYPE_MARIO_ATTACK_AUDIENCE", &wld::btl::BATTLERULETYPE_MARIO_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_ATTACK_AUDIENCE("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_ATTACK_AUDIENCE", &wld::btl::BATTLERULETYPE_PARTY_DONT_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_ATTACK_AUDIENCE("btl", "const as_s32 BATTLERULETYPE_PARTY_ATTACK_AUDIENCE", &wld::btl::BATTLERULETYPE_PARTY_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_APPEAL("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_APPEAL", &wld::btl::BATTLERULETYPE_MARIO_DONT_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_APPEAL("btl", "const as_s32 BATTLERULETYPE_MARIO_APPEAL", &wld::btl::BATTLERULETYPE_MARIO_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_APPEAL("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_APPEAL", &wld::btl::BATTLERULETYPE_PARTY_DONT_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_APPEAL("btl", "const as_s32 BATTLERULETYPE_PARTY_APPEAL", &wld::btl::BATTLERULETYPE_PARTY_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_APPEAL("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_APPEAL", &wld::btl::BATTLERULETYPE_ALL_DONT_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_APPEAL("btl", "const as_s32 BATTLERULETYPE_ALL_APPEAL", &wld::btl::BATTLERULETYPE_ALL_APPEAL);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_USE_FP("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_USE_FP", &wld::btl::BATTLERULETYPE_MARIO_DONT_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_USE_FP("btl", "const as_s32 BATTLERULETYPE_MARIO_USE_FP", &wld::btl::BATTLERULETYPE_MARIO_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_USE_FP("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_USE_FP", &wld::btl::BATTLERULETYPE_PARTY_DONT_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_USE_FP("btl", "const as_s32 BATTLERULETYPE_PARTY_USE_FP", &wld::btl::BATTLERULETYPE_PARTY_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_USE_FP("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_USE_FP", &wld::btl::BATTLERULETYPE_ALL_DONT_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_USE_FP("btl", "const as_s32 BATTLERULETYPE_ALL_USE_FP", &wld::btl::BATTLERULETYPE_ALL_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_MARIO_DONT_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_MARIO_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_MARIO_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_PARTY_DONT_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_PARTY_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_PARTY_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_USE_FP("btl", "const as_s32 BATTLERULETYPE_DONT_USE_FP", &wld::btl::BATTLERULETYPE_DONT_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_USE_FP("btl", "const as_s32 BATTLERULETYPE_USE_FP", &wld::btl::BATTLERULETYPE_USE_FP);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_DONT_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_DONT_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_USE_FP_COUNT("btl", "const as_s32 BATTLERULETYPE_USE_FP_COUNT", &wld::btl::BATTLERULETYPE_USE_FP_COUNT);
static as::RegisterGlobalProperty s_BATTLERULETYPE_DONT_WIN_AT_TURN("btl", "const as_s32 BATTLERULETYPE_DONT_WIN_AT_TURN", &wld::btl::BATTLERULETYPE_DONT_WIN_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_WIN_AT_TURN("btl", "const as_s32 BATTLERULETYPE_WIN_AT_TURN", &wld::btl::BATTLERULETYPE_WIN_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN("btl", "const as_s32 BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN", &wld::btl::BATTLERULETYPE_MARIO_APPEAL_ONLY_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN("btl", "const as_s32 BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN", &wld::btl::BATTLERULETYPE_PARTY_APPEAL_ONLY_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN("btl", "const as_s32 BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN", &wld::btl::BATTLERULETYPE_ALL_APPEAL_ONLY_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN("btl", "const as_s32 BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN", &wld::btl::BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN("btl", "const as_s32 BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN", &wld::btl::BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN("btl", "const as_s32 BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN", &wld::btl::BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN);
static as::RegisterGlobalProperty s_BATTLERULETYPE_JUMP_ONLY("btl", "const as_s32 BATTLERULETYPE_JUMP_ONLY", &wld::btl::BATTLERULETYPE_JUMP_ONLY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_HAMMER_ONLY("btl", "const as_s32 BATTLERULETYPE_HAMMER_ONLY", &wld::btl::BATTLERULETYPE_HAMMER_ONLY);
static as::RegisterGlobalProperty s_BATTLERULETYPE_PARTY_ABILITY_COUNT("btl", "const as_s32 BATTLERULETYPE_PARTY_ABILITY_COUNT", &wld::btl::BATTLERULETYPE_PARTY_ABILITY_COUNT);
static as::RegisterGlobalProperty s_BATTLERULE_NO_JUDGE("btl", "const as_s32 BATTLERULE_NO_JUDGE", &wld::btl::BATTLERULE_NO_JUDGE);
static as::RegisterGlobalProperty s_BATTLERULE_BREAK("btl", "const as_s32 BATTLERULE_BREAK", &wld::btl::BATTLERULE_BREAK);
static as::RegisterGlobalProperty s_BATTLERULE_KEEP("btl", "const as_s32 BATTLERULE_KEEP", &wld::btl::BATTLERULE_KEEP);
static as::RegisterGlobalProperty s_BATTLERULE_PERFECT_KEEP("btl", "const as_s32 BATTLERULE_PERFECT_KEEP", &wld::btl::BATTLERULE_PERFECT_KEEP);
static as::RegisterGlobalProperty s_BTLDEFPOS_1_1_Y_CEIL("btl", "as_s32 BTLDEFPOS_1_1_Y_CEIL", &wld::btl::BTLDEFPOS_1_1_Y_CEIL);
static as::RegisterGlobalProperty s_BTLLECTUREFLAG_ATTACK_AUD_CONTINUE_MSG("btl", "as_s32 BTLLECTUREFLAG_ATTACK_AUD_CONTINUE_MSG", &wld::btl::BTLLECTUREFLAG_ATTACK_AUD_CONTINUE_MSG);
static as::RegisterGlobalProperty s_Same("btl", "as_s32 Same", &wld::btl::Same);
static as::RegisterGlobalProperty s_BTLUNIT_MAX("btl", "as_s32 BTLUNIT_MAX", &wld::btl::BTLUNIT_MAX);
static as::RegisterGlobalProperty s_BTLOBJECT_MAX("btl", "as_s32 BTLOBJECT_MAX", &wld::btl::BTLOBJECT_MAX);
static as::RegisterObjectType s_TypeItemHandle("btl", "ItemHandle", sizeof(item::ItemHandle), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_ItemHandleConstruct("btl", "ItemHandle", asFUNCTIONPR(ConstructItemHandle, (item::ItemHandle*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ItemHandleConstruct2("btl", "ItemHandle", asFUNCTION(CopyConstructItemHandle), "void f(const ItemHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ItemHandleConstruct3("btl", "ItemHandle", asFUNCTIONPR(ConstructItemHandle, (const as::string&, item::ItemHandle*), void), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ItemHandleDestruct("btl", "ItemHandle", asFUNCTION(DestructItemHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_ItemHandle_opAssign("btl", "ItemHandle", asMETHOD(item::ItemHandle, operator=), "ItemHandle &opAssign(const ItemHandle&)", asCALL_THISCALL);
static as::RegisterObjectType s_TypeMobjHandle("btl", "MobjHandle", sizeof(mobj::MobjHandle), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_MobjHandleConstruct("btl", "MobjHandle", asFUNCTIONPR(ConstructMobjHandle, (mobj::MobjHandle*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_MobjHandleConstruct2("btl", "MobjHandle", asFUNCTION(CopyConstructMobjHandle), "void f(const MobjHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_MobjHandleConstruct3("btl", "MobjHandle", asFUNCTIONPR(ConstructMobjHandle, (const as::string&, mobj::MobjHandle*), void), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_MobjHandleDestruct("btl", "MobjHandle", asFUNCTION(DestructMobjHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_MobjHandle_opAssign("btl", "MobjHandle", asMETHOD(mobj::MobjHandle, operator=), "MobjHandle &opAssign(const MobjHandle&)", asCALL_THISCALL);
static as::RegisterObjectType s_TypeEffectHandle("btl", "EffectHandle", sizeof(effect::EffectHandle), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_EffectHandleConstruct("btl", "EffectHandle", asFUNCTIONPR(ConstructEffectHandle, (effect::EffectHandle*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EffectHandleConstruct2("btl", "EffectHandle", asFUNCTION(CopyConstructEffectHandle), "void f(const EffectHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EffectHandleConstruct3("btl", "EffectHandle", asFUNCTIONPR(ConstructEffectHandle, (const as::string&, effect::EffectHandle*), void), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EffectHandleDestruct("btl", "EffectHandle", asFUNCTION(DestructEffectHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_EffectHandle_opAssign("btl", "EffectHandle", asMETHOD(effect::EffectHandle, operator=), "EffectHandle &opAssign(const EffectHandle&)", asCALL_THISCALL);
static as::RegisterObjectType s_TypeModelHandle("btl", "ModelHandle", sizeof(unit::ModelHandle), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_ModelHandleConstruct("btl", "ModelHandle", asFUNCTIONPR(ConstructModelHandle, (unit::ModelHandle*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ModelHandleConstruct2("btl", "ModelHandle", asFUNCTION(CopyConstructModelHandle), "void f(const ModelHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ModelHandleConstruct3("btl", "ModelHandle", asFUNCTIONPR(ConstructModelHandle, (const as::string&, unit::ModelHandle*), void), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ModelHandleDestruct("btl", "ModelHandle", asFUNCTION(DestructModelHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_ModelHandle_opAssign("btl", "ModelHandle", asMETHOD(unit::ModelHandle, operator=), "ModelHandle &opAssign(const ModelHandle&)", asCALL_THISCALL);
static as::RegisterObjectType s_TypeUIHandle("btl", "UIHandle", sizeof(wld::btl::ui::UIHandle), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_UIHandleConstruct("btl", "UIHandle", asFUNCTIONPR(ConstructUIHandle, (wld::btl::ui::UIHandle*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_UIHandleConstruct2("btl", "UIHandle", asFUNCTION(CopyConstructUIHandle), "void f(const UIHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_UIHandleDestruct("btl", "UIHandle", asFUNCTION(DestructUIHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_UIHandle_opAssign("btl", "UIHandle", asMETHOD(wld::btl::ui::UIHandle, operator=), "UIHandle &opAssign(const UIHandle&)", asCALL_THISCALL);
static as::RegisterGlobalFunction s_SetBattleRule("btl", asFUNCTION(SetBattleRule), "void SetBattleRule(npc::Handle handle, int type, int param0, int param1)");
static as::RegisterGlobalFunction s_GetBattleRuleKeepResult("btl", asFUNCTION(GetBattleRuleKeepResult), "as_s32 GetBattleRuleKeepResult()");
static as::RegisterGlobalFunction s_Start("btl", asFUNCTION(Start), "void Start(npc::Handle handle, bool is_dead, bool disable_majina_coin_up)");
static as::RegisterGlobalFunction s_StartEx("btl", asFUNCTION(StartEx), "void StartEx(npc::Handle handle, bool is_dead, as_s32 encount_type, as_s32 attack_mode, as_s32 attack_flag, bool disable_majina_coin_up)");
static as::RegisterGlobalFunction s_Wait("btl", asFUNCTION(Wait), "void Wait(party::Handle& handle)");
static as::RegisterGlobalFunction s_IsBattleNow("btl", asFUNCTION(IsBattleNow), "bool IsBattleNow()");
static as::RegisterGlobalFunction s_CallBattle("btl", asFUNCTION(CallBattle), "bool CallBattle(npc::Handle handle, int encount_type = 0, int attack_type = 0, int encoutn_flag = 0)");
static as::RegisterGlobalFunction s_ExitCallBattle("btl", asFUNCTION(ExitCallBattle), "void ExitCallBattle(npc::Handle handle)");
static as::RegisterGlobalFunction s_Drop("btl", asFUNCTION(Drop), "void Drop(npc::Handle handle)");
static as::RegisterGlobalFunction s_GetResult("btl", asFUNCTION(GetResult), "as_s32 GetResult()");
static as::RegisterGlobalFunction s_GetEncountType("btl", asFUNCTION(GetEncountType), "as_s32 GetEncountType()");
static as::RegisterGlobalFunction s_DisableMajinaiCoinUp("btl", asFUNCTION(DisableMajinaiCoinUp), "void DisableMajinaiCoinUp()");
static as::RegisterGlobalFunction s_GuardMoveEnd("btl", asFUNCTION(GuardMoveEnd), "void GuardMoveEnd()");
static as::RegisterGlobalFunction s_WaitGuardMove("btl", asFUNCTION(WaitGuardMove), "void WaitGuardMove()");
static as::RegisterGlobalFunction s_WaitAttackEnd("btl", asFUNCTION(WaitAttackEnd), "void WaitAttackEnd()");
static as::RegisterGlobalFunction s_WaitAttackEndCheck("btl", asFUNCTION(WaitAttackEndCheck), "bool WaitAttackEndCheck()");
static as::RegisterGlobalFunction s_GetAttackUnit("btl", asFUNCTION(GetAttackUnit), "as_s32 GetAttackUnit()");
static as::RegisterGlobalFunction s_GetLectureUnit("btl", asFUNCTION(GetLectureUnit), "as_s32 GetLectureUnit()");
static as::RegisterGlobalFunction s_FtoMsec("btl", asFUNCTION(FtoMsec), "as_f32 FtoMsec(as_f32 frame)");
static as::RegisterGlobalFunction s_FrameToMsec("btl", asFUNCTION(FrameToMsec), "as_f32 FrameToMsec(as_f32 frame)");
static as::RegisterGlobalFunction s_MsecToFrame("btl", asFUNCTION(MsecToFrame), "as_f32 MsecToFrame(as_f32 msec)");
static as::RegisterGlobalFunction s_FtoF("btl", asFUNCTION(FtoF), "as_f32 FtoF(as_f32 frame)");
static as::RegisterGlobalFunction s_KillUnit("btl", asFUNCTION(KillUnit), "void KillUnit(as_s32 id, as_s32 flag)");
static as::RegisterGlobalFunction s_StoreCoin("btl", asFUNCTION(StoreCoin), "void StoreCoin(as_s32 coin)");
static as::RegisterGlobalFunction s_StoreExp("btl", asFUNCTION(StoreExp), "void StoreExp(as_s32 exp)");
static as::RegisterGlobalFunction s_CheckBattleFlag("btl", asFUNCTION(CheckBattleFlag), "bool CheckBattleFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_OnBattleFlag("btl", asFUNCTION(OnBattleFlag), "void OnBattleFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_OffBattleFlag("btl", asFUNCTION(OffBattleFlag), "void OffBattleFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_SortPhaseMoveTable("btl", asFUNCTION(SortPhaseMoveTable), "void SortPhaseMoveTable()");
static as::RegisterGlobalFunction s_InviteApInfoReport("btl", asFUNCTION(InviteApInfoReport), "void InviteApInfoReport()");
static as::RegisterGlobalFunction s_GetFirstAttackTarget("btl", asFUNCTION(GetFirstAttackTarget), "void GetFirstAttackTarget(as_s32& unit, as_s32& parts)");
static as::RegisterGlobalFunction s_GetItemRecoverParam("btl", asFUNCTION(GetItemRecoverParam), "void GetItemRecoverParam(const string& item, as_s32& hp, as_s32& fp, as_s32& ap)");
static as::RegisterGlobalFunction s_GetTurn("btl", asFUNCTION(GetTurn), "as_s32 GetTurn()");
static as::RegisterGlobalFunction s_ResetTurn("btl", asFUNCTION(ResetTurn), "void ResetTurn()");
static as::RegisterGlobalFunction s_IsResetTurn("btl", asFUNCTION(IsResetTurn), "bool IsResetTurn()");
static as::RegisterGlobalFunction s_RestartEnemySelect("btl", asFUNCTION(RestartEnemySelect), "void RestartEnemySelect()");
static as::RegisterGlobalFunction s_ResetMoveColorLvAll("btl", asFUNCTION(ResetMoveColorLvAll), "void ResetMoveColorLvAll()");
static as::RegisterGlobalFunction s_DrawLots("btl", asFUNCTION(DrawLots), "as_s32 DrawLots(as_s32 num, as_s32 rate0=-1, as_s32 rate1=-1, as_s32 rate2=-1, as_s32 rate3=-1, as_s32 rate4=-1, as_s32 rate5=-1, as_s32 rate6=-1)");
static as::RegisterGlobalFunction s_ChangeParty("btl", asFUNCTION(ChangeParty), "as_s32 ChangeParty()");
static as::RegisterGlobalFunction s_UpdateBadgeParty("btl", asFUNCTION(UpdateBadgeParty), "void UpdateBadgeParty(as_s32 partyId)");
static as::RegisterGlobalFunction s__check_pose_stay("btl", asFUNCTION(_check_pose_stay), "bool _check_pose_stay()");
static as::RegisterGlobalFunction s__btl_escape_reset_move_color_lv_player_unit_all("btl", asFUNCTION(_btl_escape_reset_move_color_lv_player_unit_all), "void _btl_escape_reset_move_color_lv_player_unit_all()");
static as::RegisterGlobalFunction s__btl_monosiri_set_move_color_lv_player_unit_all("btl", asFUNCTION(_btl_monosiri_set_move_color_lv_player_unit_all), "void _btl_monosiri_set_move_color_lv_player_unit_all()");
static as::RegisterGlobalFunction s__btl_monosiri_reset_move_color_lv_player_unit_all("btl", asFUNCTION(_btl_monosiri_reset_move_color_lv_player_unit_all), "void _btl_monosiri_reset_move_color_lv_player_unit_all()");
static as::RegisterGlobalFunction s__btl_reset_move_color_lv_player_unit_all("btl", asFUNCTION(_btl_reset_move_color_lv_player_unit_all), "void _btl_reset_move_color_lv_player_unit_all()");
static as::RegisterGlobalFunction s_InterruptStop("btl", asFUNCTION(InterruptStop), "void InterruptStop(as_s32 code)");
static as::RegisterGlobalFunction s_CheckSpace("btl", asFUNCTION(CheckSpace), "as_s32 CheckSpace(as_f32 x, as_f32 y, as_f32 z, as_f32 rx, as_f32 ry, as_f32 rz, as_s32 flag)");
static as::RegisterGlobalFunction s_SpawnUnit("btl", asFUNCTION(SpawnUnit), "as_s32 SpawnUnit(const string& entry, as_s32 flag)");
static as::RegisterGlobalFunction s_SetLectureUnitId("btl", asFUNCTION(SetLectureUnitId), "void SetLectureUnitId(as_s32 id)");
static as::RegisterGlobalFunction s_PadCHeckTrigger("btl", asFUNCTION(PadCHeckTrigger), "bool PadCHeckTrigger(as_s32 id, as_s32 key)");
static as::RegisterGlobalFunction s_PadCHeckNow("btl", asFUNCTION(PadCHeckNow), "bool PadCHeckNow(as_s32 id, as_s32 key)");
static as::RegisterGlobalFunction s_PadAutoPlaySetButton("btl", asFUNCTION(PadAutoPlaySetButton), "void PadAutoPlaySetButton(as_s32 key)");
static as::RegisterGlobalFunction s_PadAutoPlaySetStickX("btl", asFUNCTION(PadAutoPlaySetStickX), "void PadAutoPlaySetStickX(as_s32 val)");
static as::RegisterGlobalFunction s_PadAutoPlaySetStickY("btl", asFUNCTION(PadAutoPlaySetStickY), "void PadAutoPlaySetStickY(as_s32 val)");
static as::RegisterGlobalFunction s_GetParameterInt("btl", asFUNCTION(GetParameterInt), "as_s32 GetParameterInt(const string& id, as_s32 offset)");
static as::RegisterGlobalFunction s_GetParameterFloat("btl", asFUNCTION(GetParameterFloat), "as_f32 GetParameterFloat(const string& id, as_s32 offset)");
static as::RegisterGlobalFunction s_GetParameterString("btl", asFUNCTION(GetParameterString), "string GetParameterString(const string& id, as_s32 offset)");
static as::RegisterGlobalFunction s_GuardOn("btl", asFUNCTION(GuardOn), "void GuardOn()");
static as::RegisterGlobalFunction s_GuardOff("btl", asFUNCTION(GuardOff), "void GuardOff()");
static as::RegisterGlobalFunction s__get_escape_rate("btl", asFUNCTION(_get_escape_rate), "as_s32 _get_escape_rate()");
static as::RegisterGlobalFunction s_MissEscape("btl", asFUNCTION(MissEscape), "void MissEscape()");
static as::RegisterGlobalFunction s_SuccessEscape("btl", asFUNCTION(SuccessEscape), "void SuccessEscape()");
static as::RegisterGlobalFunction s_IsFirstAttack("btl", asFUNCTION(IsFirstAttack), "bool IsFirstAttack()");
static as::RegisterGlobalFunction s_IsACMasterMode("btl", asFUNCTION(IsACMasterMode), "bool IsACMasterMode()");
static as::RegisterGlobalFunction s_IsBossBattle("btl", asFUNCTION(IsBossBattle), "bool IsBossBattle()");
static as::RegisterGlobalFunction s_IsUseItemOffsetPosition("btl", asFUNCTION(IsUseItemOffsetPosition), "bool IsUseItemOffsetPosition()");
static as::RegisterGlobalFunction s_GetGameSpeed("btl", asFUNCTION(GetGameSpeed), "as_f32 GetGameSpeed()");
static as::RegisterGlobalFunction s_SetGameSpeed("btl", asFUNCTION(SetGameSpeed), "void SetGameSpeed(as_f32 speed)");
static as::RegisterGlobalFunction s_IsStageQuakeFloot("btl", asFUNCTION(IsStageQuakeFloot), "bool IsStageQuakeFloot()");
static as::RegisterGlobalFunction s_GetHammerLv("btl", asFUNCTION(GetHammerLv), "int GetHammerLv(void)");
static as::RegisterGlobalFunction s_GetBootsLv("btl", asFUNCTION(GetBootsLv), "int GetBootsLv(void)");
static as::RegisterGlobalFunction s_GetMarioLv("btl", asFUNCTION(GetMarioLv), "int GetMarioLv(void)");
static as::RegisterGlobalFunction s_RecordRenzokuJumpCount("btl", asFUNCTION(RecordRenzokuJumpCount), "void RecordRenzokuJumpCount(as_s32 count)");
static as::RegisterGlobalFunction s_MajinaiPowerupCheck("btl", asFUNCTION(MajinaiPowerupCheck), "bool MajinaiPowerupCheck()");
static as::RegisterGlobalFunction s_MajinaiPowerupDone("btl", asFUNCTION(MajinaiPowerupDone), "void MajinaiPowerupDone()");
static as::RegisterGlobalFunction s_MajinaiDefenseupDone("btl", asFUNCTION(MajinaiDefenseupDone), "void MajinaiDefenseupDone()");
static as::RegisterGlobalFunction s_GetSuccessCountAC("btl", asFUNCTION(GetSuccessCountAC), "int GetSuccessCountAC()");
static as::RegisterGlobalFunction s_GetFailedCountAC("btl", asFUNCTION(GetFailedCountAC), "int GetFailedCountAC()");
static as::RegisterGlobalFunction s_GetMarioAtItemUseCount("btl", asFUNCTION(GetMarioAtItemUseCount), "as_u32 GetMarioAtItemUseCount()");
static as::RegisterGlobalFunction s_GetMarioSpItemUseCount("btl", asFUNCTION(GetMarioSpItemUseCount), "as_u32 GetMarioSpItemUseCount()");
static as::RegisterGlobalFunction s_SetMarioAtItemUseCount("btl", asFUNCTION(SetMarioAtItemUseCount), "void SetMarioAtItemUseCount(as_u32 count)");
static as::RegisterGlobalFunction s_SetMarioSpItemUseCount("btl", asFUNCTION(SetMarioSpItemUseCount), "void SetMarioSpItemUseCount(as_u32 count)");
static as::RegisterGlobalFunction s_GetPartyAtItemUseCount("btl", asFUNCTION(GetPartyAtItemUseCount), "as_u32 GetPartyAtItemUseCount()");
static as::RegisterGlobalFunction s_GetPartySpItemUseCount("btl", asFUNCTION(GetPartySpItemUseCount), "as_u32 GetPartySpItemUseCount()");
static as::RegisterGlobalFunction s_SetPartyAtItemUseCount("btl", asFUNCTION(SetPartyAtItemUseCount), "void SetPartyAtItemUseCount(as_u32 count)");
static as::RegisterGlobalFunction s_SetPartySpItemUseCount("btl", asFUNCTION(SetPartySpItemUseCount), "void SetPartySpItemUseCount(as_u32 count)");
static as::RegisterGlobalFunction s_GetItem("btl", asFUNCTION(GetItem), "bool GetItem(const string& id)");
static as::RegisterGlobalFunction s_ClearPossessionItemAndStolenItem("btl", asFUNCTION(ClearPossessionItemAndStolenItem), "void ClearPossessionItemAndStolenItem(as_s32 party_no)");
static as::RegisterGlobalFunction s_ClearPossessionItem("btl", asFUNCTION(ClearPossessionItem), "void ClearPossessionItem(as_s32 party_no)");
static as::RegisterGlobalFunction s_OnLectureFlag("btl", asFUNCTION(OnLectureFlag), "void OnLectureFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_OffLectureFlag("btl", asFUNCTION(OffLectureFlag), "void OffLectureFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_GetVCount("btl", asFUNCTION(GetVCount), "as_u32 GetVCount()");
static as::RegisterGlobalFunction s_IsContinueFieldBGM("btl", asFUNCTION(IsContinueFieldBGM), "bool IsContinueFieldBGM()");
static as::RegisterGlobalFunction s_SetContinueFieldBGM("btl", asFUNCTION(SetContinueFieldBGM), "void SetContinueFieldBGM(bool v)");
static as::RegisterGlobalFunction s_SetVolumeBGM("btl", asFUNCTION(SetVolumeBGM), "void SetVolumeBGM(as_f32 vol, as_f32 fade)");
static as::RegisterGlobalFunction s_SetLpfBGM("btl", asFUNCTION(SetLpfBGM), "void SetLpfBGM(as_f32 lpf, as_f32 fade)");
static as::RegisterGlobalFunction s_IsNormalBGM("btl", asFUNCTION(IsNormalBGM), "bool IsNormalBGM()");
static as::RegisterGlobalFunction s_GetBattleSetGroupId("btl", asFUNCTION(GetBattleSetGroupId), "string GetBattleSetGroupId()");
static as::RegisterGlobalFunction s_StopBGM("btl", asFUNCTION(StopBGM), "void StopBGM(as_f32 fade)");
static as::RegisterGlobalFunction s_GetBattleSetStageName("btl", asFUNCTION(GetBattleSetStageName), "string GetBattleSetStageName()");
static as::RegisterGlobalFunction s_GetBattleSetStageID("btl", asFUNCTION(GetBattleSetStageID), "string GetBattleSetStageID()");
static as::RegisterGlobalFunction s_DropCoin("btl", asFUNCTION(DropCoin), "void DropCoin(int num, float x, float y, float z)");
static as::RegisterGlobalFunction s_EnableBattleNoInterrupt("btl", asFUNCTION(EnableBattleNoInterrupt), "void EnableBattleNoInterrupt()");
static as::RegisterGlobalFunction s_DisableBattleNoInterrupt("btl", asFUNCTION(DisableBattleNoInterrupt), "void DisableBattleNoInterrupt()");
static as::RegisterGlobalFunction s_PlaySE("btl", asFUNCTIONPR(PlaySE, (s32, const as::string&, f32, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(as_s32 id, const string& flag, float x, float y, float z)");
static as::RegisterGlobalFunction s_PlaySE2("btl", asFUNCTIONPR(PlaySE, (s32, const as::string&), snd::VoiceHandle), "snd::VoiceHandle PlaySE(as_s32 id, const string& flag)");
static as::RegisterGlobalFunction s_PlaySE3("btl", asFUNCTIONPR(PlaySE, (s32, s32, const as::string&), snd::VoiceHandle), "snd::VoiceHandle PlaySE(as_s32 id, as_s32 parts, const string& flag)");
static as::RegisterGlobalFunction s_PlaySE4("btl", asFUNCTIONPR(PlaySE, (const as::string&, f32, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(const string& flag, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_PlaySE5("btl", asFUNCTIONPR(PlaySE, (const as::string&), snd::VoiceHandle), "snd::VoiceHandle PlaySE(const string& flag)");
