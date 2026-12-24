// The script namespace `party`: the partners on the field (members, following, stops, actions).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/manager.h"
#include "as/string.h"
#include "fake.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/danger_material.h"
#include "script/game.h"
#include "wld/chr/hit_part.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

using wld::fld::party::Party;
using wld::fld::party::PartyHandle;

namespace wld {
namespace fld {
namespace party {
/** The label of the hint the game gives now (src/wld/fld/party/party_hint.cpp). */
std::string SelectHint();
}  // namespace party
}  // namespace fld
}  // namespace wld

// The collision masks of the shell's hit part while Koops's shell hits, and after.
static const u32 NOKOTARO_HIT_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_NPC |
                                     collision::hit::SHAPE_GROUP_NPC_BODY;
static const u32 NOKOTARO_NO_HIT_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_HAMMER |
                                        collision::hit::SHAPE_GROUP_PARTY | collision::hit::SHAPE_GROUP_EX_PARTY;
// The collision mask of the partner's parts while its body's hit shape is on, and of the shell's
// hit part while the ability's is.
static const u32 BODY_HIT_MASK =
    collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_ITEM | collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT;
static const u32 ABILITY_HIT_MASK =
    BODY_HIT_MASK | collision::hit::SHAPE_GROUP_MOBJ_MESH | collision::hit::SHAPE_GROUP_MAP;

// Constants that the scripts read.
static const s32 PARTY_NONE = 0;
static const s32 PARTY_CHRISTINE = 1;
static const s32 PARTY_NOKOTARO = 2;
static const s32 PARTY_BARREL = 3;
static const s32 PARTY_YOSHI = 4;
static const s32 PARTY_CLOUD = 5;
static const s32 PARTY_VIVIAN = 6;
static const s32 PARTY_CHUCHULINA = 7;
static const s32 PARTY_MAX = 8;
static const s32 EXPARTY_NONE = 8;
static const s32 EXPARTY_EGG = 9;
static const s32 EXPARTY_MARCO = 10;
static const s32 EXPARTY_GUIDE = 11;
static const s32 EXPARTY_FRANKLI = 12;
static const s32 EXPARTY_TOUZOKUDAN_KOBUN = 13;
static const s32 EXPARTY_CHRISTINE = 14;
static const s32 EXPARTY_NOKOTARO = 15;
static const s32 EXPARTY_BARREL = 16;
static const s32 EXPARTY_YOSHI = 17;
static const s32 EXPARTY_CLOUD = 18;
static const s32 EXPARTY_VIVIAN = 19;
static const s32 EXPARTY_CHUCHULINA = 20;
static const s32 EXPARTY_MAX = 21;

// Mario's actions while a partner acts on its own: player::ACTION_KOURA_ATTACK, _HOLD, _RET and
// ACTION_BARREL_MOVE (IsUsingIndependentlyAction).
static const u32 INDEPENDENT_ACTIONS =
    wld::fld::player::ACTION_KOURA_ATTACK | wld::fld::player::ACTION_KOURA_ATTACK_HOLD |
    wld::fld::player::ACTION_KOURA_ATTACK_RET | wld::fld::player::ACTION_BARREL_MOVE;

/** Lets the partner fall even while it is stopped. */
static void EnableStopFall(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StopFall = true;
}

/** Keeps the partner from falling while it is stopped. */
static void DisableStopFall(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StopFall = false;
}

/** Lets the partner be pushed out of walls even while it is stopped. */
static void EnableStopResolve(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StopResolve = true;
}

/** Ends EnableStopResolve. */
static void DisableStopResolve(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StopResolve = false;
}

/** EnableStopResolve in a stronger way. */
static void EnableStrongStopResolve(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StrongStopResolve = true;
}

/** Ends EnableStrongStopResolve. */
static void DisableStrongStopResolve(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_StrongStopResolve = false;
}

/** Whether the partner follows close behind. */
static bool IsNearFollow(PartyHandle handle) {
    as::Context::current()->done();
    return handle->m_NearFollow;
}

/** Keeps the partner from jumping. */
static void DisableJump(PartyHandle handle) {
    handle->m_JumpDisabled = true;
    as::Context::current()->done();
}

/** Lets the partner jump again. */
static void EnableJump(PartyHandle handle) {
    handle->m_JumpDisabled = false;
    as::Context::current()->done();
}

/** Lets the button go that a script holds for the partner's ability. */
static void ReleaseAbilityKeep(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_ReleaseAbilityKeep = false;
}

/** Changes the partner's own script to the function `func_name`. */
static void SwitchAction(PartyHandle handle, const as::string& func_name) {
    handle.get()->switchAction(func_name.c_str());
    as::Context::current()->done();
}

/** Stops the partner's own script. */
static void StopActionScript(PartyHandle handle) {
    handle->stopActionScript();
    as::Context::current()->done();
}

/** Whether a partner called `name` is on the map. */
static bool CheckInParty(as::string name) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    as::Context::current()->done();
    const char* id = name.c_str_or_null();
    for (Party* party : manager->m_PartyList) {
        if (std::strcmp(party->m_Name, id) == 0) {
            return true;
        }
    }
    return false;
}

/** The last good place of the partner beside Mario. */
static math::Vec3 CalcHomePos(PartyHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_ValidHomePos;
}

/** The same as CalcHomePos. */
static math::Vec3 GetValidHomePos(PartyHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_ValidHomePos;
}

/** Sets the last good place of the partner beside Mario. */
static void SetValidHomePos(PartyHandle handle, const math::Vec3& pos) {
    handle->m_ValidHomePos = pos;
    as::Context::current()->done();
}

/** Forgets how long the partner has not found Mario. */
static void ResetLostLevel(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_LostLevel = 0;
    handle->m_FollowMinDistance = 0;
}

/** Sets whether the partner's steps raise dust while it is stopped. */
static void EnableStepEffectWhileStop(PartyHandle handle, bool enable) {
    handle->setStepEffectWhileStop(enable);
    as::Context::current()->done();
}

/** Gives the partner's script its usual function for the hammer. */
static void ResetAction(PartyHandle handle) {
    handle.get()->m_ActionDecls[1] = "void hammer_hit(string)";
    as::Context::current()->done();
}

/** Whether the partner's own script runs. */
static bool IsActioinBusy(PartyHandle handle) {
    as::Context::current()->done();
    as::Context* context = handle->m_ActionContext.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Whether the partner has stood still for more than two frames. */
static bool IsStay(PartyHandle handle) {
    as::Context::current()->done();
    return handle->m_StayCount > 2;
}

/** Sets whether the partner looks for the ground. */
static void SetCheckToHitMapLower(PartyHandle handle, bool enable) {
    handle->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

/** Sets whether the partner looks for ceilings. */
static void SetCheckToHitMapUpper(PartyHandle handle, bool enable) {
    handle->setCheckToHitMapUpper(enable);
    as::Context::current()->done();
}

/** Sets whether the partner looks for walls. */
static void SetCheckToHitMapSide(PartyHandle handle, bool enable) {
    handle->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

/** Sets whether the partner follows close behind. */
static void SetNearFollow(PartyHandle handle, bool near) {
    handle->setNearFollow(near);
    as::Context::current()->done();
}

/** What kind of partner it is, 0 for none. */
static s32 GetPartyMemberType(PartyHandle handle) {
    as::Context::current()->done();
    Party* party = handle.get();
    if (party == nullptr) {
        return 0;
    }
    return party->m_PartyMemberType;
}

/** The number of the partner called `name`. */
static s32 GetPartyId(as::string name) {
    return pouch::GetPartyId(name.c_str());
}

/** The message label of the name of partner `id`. */
static as::string GetPartyNameLabel(s32 id) {
    return as::string(pouch::g_PouchData->getPartyName(id));
}

/** The number of the extra partner called `name`. */
static s32 GetExPartyId(as::string name) {
    return pouch::GetExPartyId(name.c_str());
}

/** The partner that follows Mario. */
static PartyHandle GetFollowingPartyHandle() {
    as::Context::current()->done();
    return PartyHandle(wld::fld::party::g_Manager->m_Following);
}

/** The character that Koops's shell hit. */
static wld::chr::ChrHandle GetKouraHitChr(PartyHandle handle) {
    as::Context::current()->done();
    return handle->m_KouraHitChr;
}

/** Ends Flurrie's wind. */
static void StopCloudWind() {
    as::Context::current()->done();
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    manager->m_CloudWindTime = 0.0f;
    manager->m_CloudWindPowerMax = 0.0f;
}

/** How long Flurrie's wind still blows. */
static f32 GetCloudWindTime() {
    as::Context::current()->done();
    return wld::fld::party::g_Manager->m_CloudWindTime;
}

/** Sets how long Flurrie's wind still blows. */
static void SetCloudWindTime(f32 time) {
    as::Context::current()->done();
    wld::fld::party::g_Manager->m_CloudWindTime = time;
}

/** How strong Flurrie's wind is. */
static f32 GetCloudWindPower() {
    as::Context::current()->done();
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    f32 power = manager->m_CloudWindTime / manager->m_CloudWindTimeMax * 0.8f + 0.2f;
    if (power > manager->m_CloudWindPowerMax) {
        power = manager->m_CloudWindPowerMax;
    }
    return power;
}

/** Knocks the partner back in the direction `dir`. */
static void DamageKnockBack(f32 dir) {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageKnockBack(dir);
    }
    as::Context::current()->done();
}

/** Hits the partner from the side. */
static void DamageYoko() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageYoko();
    }
    as::Context::current()->done();
}

/** Lets spikes hit the partner. */
static void DamageToge() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageToge();
    }
    as::Context::current()->done();
}

/** Lets spikes hit the partner, who then goes back to `return_pos`. */
static void DamageToge(math::Vec3 return_pos) {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageToge(return_pos);
    }
    as::Context::current()->done();
}

/** Gives the partner an electric shock. */
static void DamageElectric() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageElectric();
    }
    as::Context::current()->done();
}

/** Gives the partner an electric shock; he goes back to one of two places. */
static void DamageElectric(math::Vec3 return_pos0, math::Vec3 return_pos1) {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageElectric(return_pos0, return_pos1);
    }
    as::Context::current()->done();
}

/** Lets the partner fall into deep water. */
static void DamageWaterDeep() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageWaterDeep();
    }
    as::Context::current()->done();
}

/** Lets the partner of a handle fall into deep water. */
static void DamageWaterDeep(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->damageWaterDeep();
    }
    as::Context::current()->done();
}

/** Burns the partner. */
static void DamageFire() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->damageFire();
    }
    as::Context::current()->done();
}

/** Ends what a hit made the partner do. */
static void CancelDamage() {
    if (Party* party = wld::fld::party::g_Manager->m_Following) {
        party->resetAction(false);
    }
    as::Context::current()->done();
}

/** Shows the shadow tail of the partner that follows. */
static void VivianTailOn() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    if (party != nullptr && party->m_Tail != nullptr) {
        party->m_Tail->enabled = true;
        party->m_Tail->points.clear();
    }
    as::Context::current()->done();
}

/** Shows Vivian's shadow tail on any character. */
static void VivianTailOn(wld::chr::ChrHandle handle) {
    wld::chr::Chr* chr = handle.get();
    if (chr->m_Tail != nullptr) {
        chr->m_Tail->enabled = true;
        chr->m_Tail->points.clear();
    }
    as::Context::current()->done();
}

/** Hides the shadow tail of the partner that follows. */
static void VivianTailOff() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    if (party != nullptr && party->m_Tail != nullptr) {
        party->m_Tail->enabled = false;
        party->m_Tail->points.clear();
    }
    as::Context::current()->done();
}

/** Hides Vivian's shadow tail on any character. */
static void VivianTailOff(wld::chr::ChrHandle handle) {
    wld::chr::Chr* chr = handle.get();
    if (chr->m_Tail != nullptr) {
        chr->m_Tail->enabled = false;
        chr->m_Tail->points.clear();
    }
    as::Context::current()->done();
}

/** Whether the partner that follows is paper-thin. */
static bool IsSlitModeStyle() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    bool slit = party != nullptr && (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) != 0;
    as::Context::current()->done();
    return slit;
}

/** Lets the partner's steps be heard. */
static void EnableMoveSound(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_MoveSound = true;
    }
    as::Context::current()->done();
}

/** Makes the partner's steps silent. */
static void DisableMoveSound(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_MoveSound = false;
    }
    as::Context::current()->done();
}

/** Whether the partner is not paper-thin. */
static bool IsNormalMode(PartyHandle handle) {
    Party* party = handle.get();
    bool normal = party == nullptr || (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) == 0;
    as::Context::current()->done();
    return normal;
}

/** Sets the place beside Mario that the partner goes for. */
static void SetFollowOffsetPosition(PartyHandle handle, const math::Vec3& pos) {
    if (Party* party = handle.get()) {
        party->m_FollowOffsetPosition = pos;
    }
    as::Context::current()->done();
}

/** Lets the partner follow while it carries Mario. */
static void EnableFollowTakingPlayer(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_FollowTakingPlayer = true;
    }
    as::Context::current()->done();
}

/** Ends EnableFollowTakingPlayer. */
static void DisableFollowTakingPlayer(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_FollowTakingPlayer = false;
    }
    as::Context::current()->done();
}

/** Whether the partner floats in the air. */
static bool IsFloating(PartyHandle handle) {
    Party* party = handle.get();
    bool floating = party != nullptr && party->m_Data != nullptr && party->m_Data->floating;
    as::Context::current()->done();
    return floating;
}

/** Forgets the ground under the partner. */
static void ResetFootCollision(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_HitFootFlag = 0;
        party->m_HitFootMaterials[0] = 0;
        party->m_HitFootMaterials[1] = 0;
    }
    as::Context::current()->done();
}

/** Turns the partner to its new direction at once. */
static void Update_m_nowDir(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->m_NowDir = party->m_Dir;
    }
    as::Context::current()->done();
}

/** Whether Mario does something that the partner takes part in without its ability. */
static bool IsUsingIndependentlyAction() {
    as::Context::current()->done();
    return (wld::fld::player::GetMario()->m_Flags->action & INDEPENDENT_ACTIONS) != 0;
}

/** Starts Flurrie's wind. */
static void StartCloudWind() {
    as::Context::current()->done();
    wld::fld::party::g_Manager->startCloudWind();
}

/** Lets Flurrie's wind blow longer. */
static void AddCloudWindTime(f32 time) {
    as::Context::current()->done();
    wld::fld::party::g_Manager->addCloudWindTime(time);
}

/** Whether the debug areas are drawn; never in the release build. */
static bool IsDispDebugArea() {
    as::Context::current()->done();
    return false;
}

/** Whether the partner that follows is being hurt. */
static bool IsDamageEvent() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    as::Context* context = party != nullptr ? party->m_DamageEvent.get() : nullptr;
    bool busy = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    as::Context::current()->done();
    return busy;
}

/** Whether the partner of a handle is being hurt. */
static bool IsDamageEvent(PartyHandle handle) {
    Party* party = handle.get();
    as::Context* context = party != nullptr ? party->m_DamageEvent.get() : nullptr;
    bool busy = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    as::Context::current()->done();
    return busy;
}

/** Puts the effect `affect_type` on the partner for `msec` milliseconds; below 0 it stays. */
static void SetAffect(PartyHandle handle, s32 affect_type, s32 msec) {
    Party* party = handle.get();
    party->m_Affect.start(party, affect_type, msec < 0 ? -1 : static_cast<s32>(msec / (1000.0f / 60.0f)));
    as::Context::current()->done();
}

// The most partners the field holds.
static const u32 PARTY_ENTRY_MAX = 7;

/** Makes the partner `party_id`, hidden, and waits until every partner is ready. */
static PartyHandle Entry(const as::string& party_id) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    if (manager->getPartyList().size() > PARTY_ENTRY_MAX) {
        return PartyHandle();
    }
    PartyHandle party;
    if (as::Context::running()->isFirstCall()) {
        manager->m_ScriptEntry = true;
        const char* name = party_id.c_str();
        const wld::fld::data::PartyData* data = wld::fld::data::FindPartyData(name);
        wld::fld::party::EntryParam param;
        param.name = name;
        param.data = data;
        param.first = false;
        param.follower = false;
        param.pos = math::Vec3(0.0f, 0.0f, 0.0f);
        party = manager->create(param);
        party.get()->hide();
    }
    bool ready = true;
    for (Party* member : manager->getPartyList()) {
        ready = member->isStateReady();
        if (!ready) {
            break;
        }
    }
    as::Context* ctx = as::Context::current();
    if (ready) {
        ctx->done();
    } else {
        ctx->wait();
    }
    return PartyHandle(party.get());
}

/**
 * Keeps the pouch's partners in step with the field's: the one following Mario, and the first extra partner.
 */
static inline void UpdatePouchParty(wld::fld::party::Manager* manager) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->followingParty = 0;
    pouch->exParty = 0;
    for (Party* party : manager->m_PartyList) {
        if (party == nullptr) {
            continue;
        }
        if (party == manager->m_Following) {
            s32 id = pouch::GetPartyId(party->m_Name);
            if (pouch->followingParty == 0) {
                pouch->followingParty = id;
                pouch->followerPartyId = id;
            }
        } else {
            s32 id = pouch::GetExPartyId(party->m_Name);
            if (pouch->exParty == 0) {
                pouch->exParty = id;
            }
        }
    }
}

/** Lets a partner follow Mario. */
static void AddParty(PartyHandle handle) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    manager->addParty(handle.get(), false);
    handle.get()->resetFollow(true);
    UpdatePouchParty(manager);
    as::Context::current()->done();
}

/** Lets an extra partner follow Mario. */
static void AddExParty(PartyHandle handle) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    manager->addParty(handle.get(), true);
    handle.get()->resetFollow(true);
    UpdatePouchParty(manager);
    as::Context::current()->done();
}

/** Ends the partner's following. */
static void RemoveParty(PartyHandle handle) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    manager->removeParty(handle.get());
    UpdatePouchParty(manager);
    as::Context::current()->done();
}

/** Ends the partner's following and takes it off the map. */
static void Delete(PartyHandle handle) {
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    manager->removeParty(handle.get());
    UpdatePouchParty(manager);
    manager->remove(handle.get());
    as::Context::current()->done();
}

/** The character the partner follows. */
static wld::chr::ChrHandle GetTargetChr(PartyHandle handle) {
    as::Context::current()->done();
    Party* party = handle.operator->();
    return wld::chr::ChrHandle(party->m_Target.get());
}

/** Sends the partner straight to its target again: the follow path goes back to the free points. */
static inline void ResetDestinationParty(Party* party) {
    if (!party->m_FollowReset.get()) {
        return;
    }
    wld::chr::Chr* target = party->m_Target.get();
    if (target != nullptr) {
        party->m_FollowDest =
            math::Vec3(target->m_Position.get_x(), target->m_Position.get_y(), target->m_Position.get_z());
    }
    if (!party->m_Trace.m_Path.empty()) {
        s32 count = 0;
        for (wld::fld::party::Trace::PointList::iterator it = party->m_Trace.m_Path.begin();
             it != party->m_Trace.m_Path.end(); ++it) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            wld::fld::party::Trace::TracePoint& point = party->m_Trace.m_Path.back();
            point.Unlink();
            party->m_Trace.m_Free.push_front(point);
        }
    }
}

/** Starts the partner's way to its target anew. */
static void ResetDestination(PartyHandle handle) {
    as::Context::current()->done();
    ResetDestinationParty(handle.operator->());
}

/** Stops every partner; `wait_ground` lets it land first. */
static void Stop(bool wait_ground) {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    for (Party* party : list) {
        if (!party->m_StopRequest.get()) {
            party->stop(wait_ground, false, "#no_name");
        }
    }
    as::Context::current()->done();
}

/** Stops every partner under a name, which Restart must give; `wait_ground` lets it land first. */
static void Stop(as::string name, bool wait_ground) {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    for (Party* party : list) {
        if (!party->m_StopRequest.get()) {
            party->stop(wait_ground, false, name.c_str());
        }
    }
    as::Context::current()->done();
}

/** Stops one partner. */
static void Stop(PartyHandle handle, bool wait_ground) {
    if (Party* party = handle.get()) {
        if (!party->m_StopRequest.get()) {
            party->stop(wait_ground, false, "#no_name");
        }
    }
    as::Context::current()->done();
}

/** Stops one partner under a name, which Restart must give; `wait_ground` lets it land first. */
static void Stop(PartyHandle handle, as::string name, bool wait_ground) {
    if (Party* party = handle.get()) {
        if (!party->m_StopRequest.get()) {
            party->stop(wait_ground, false, name.c_str());
        }
    }
    as::Context::current()->done();
}

/** Stops the partner's scripts under `name` and drops its action. */
static inline void StopParty(Party* party, bool wait_ground, bool no_move, bool force_reset_follow,
                             const char* name) {
    party->stop(wait_ground, no_move, name);
    party->resetAction(force_reset_follow);
    party->stopActionScript();
}

/** The partner has stopped: no action runs and it no longer follows. */
static inline bool IsStopped(Party* party) {
    return !party->m_Action.get() && party->m_NoFollowMove;
}

/** The text of a name, for the templates that take either kind. */
static inline const char* NameOf(const char* name) {
    return name;
}

/** The text of a script string, for the templates that take either kind of name. */
static inline const char* NameOf(const as::string& name) {
    return name.c_str();
}

/**
 * Stops the partner and waits until it has stopped; it then stands still. `name` is the stop's name, as a C
 * string or a script string (read only on the first call).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
template <class Name>
static __attribute__((always_inline)) inline void StopWaitOne(PartyHandle& handle, bool wait_ground, bool no_move,
                                                              bool force_reset_follow, const Name& name) {
    Party* party = handle.get();
    as::Context* context = as::Context::current();
    if (party == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        StopParty(party, wait_ground, no_move, force_reset_follow, NameOf(name));
    }
        // FAKE: the address of m_Action is worked out here, and m_Request and m_NoFollowMove are read from
        // the party.
    const wld::fld::party::Flag* action = &party->m_Action;
    FAKE_VALUE(action);
    bool active = action->m_Prev ? (action->m_Current && party->m_Action.m_Request)
                                 : (action->m_Current || party->m_Action.m_Request);
    bool stopped = false;
    if (!active) {
        // FAKE: no code; from here on the compiler may not use what it knew about `party`.
        FAKE_VALUE(party);
        stopped = party->m_NoFollowMove;
    }
    if (!stopped) {
        as::Context::current()->wait();
        return;
    }
    if (!party->m_FixAnime) {
        party->changeAnime("静止", 0, 4.0f, false, false);
    }
    as::Context::current()->done();
}

/** Stops every partner and waits until they stand. */
static void StopWait(bool wait_ground, bool no_move, bool force_reset_follow) {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    if (as::Context::running()->isFirstCall()) {
        for (Party*& party : list) {
            party->stop(wait_ground, no_move, "#no_name");
            party->resetAction(force_reset_follow);
            party->stopActionScript();
        }
    }
    for (Party* party : list) {
        if (!IsStopped(party)) {
            as::Context::running()->wait();
            return;
        }
    }
    for (Party* party : list) {
        if (!party->m_FixAnime) {
            party->changeAnime("静止", 0, 4.0f, false, false);
        }
    }
    as::Context::current()->done();
}

/** Stops every partner under a name, which Restart must give, and waits until they stand. */
static void StopWait(as::string name, bool wait_ground, bool no_move, bool force_reset_follow) {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    if (as::Context::running()->isFirstCall()) {
        for (Party*& party : list) {
            party->stop(wait_ground, no_move, name.c_str());
            party->resetAction(force_reset_follow);
            party->stopActionScript();
        }
    }
    for (Party* party : list) {
        if (!IsStopped(party)) {
            as::Context::running()->wait();
            return;
        }
    }
    for (Party* party : list) {
        if (!party->m_FixAnime) {
            party->changeAnime("静止", 0, 4.0f, false, false);
        }
    }
    as::Context::current()->done();
}

/** Stops one partner and waits until it stands. */
static void StopWait(PartyHandle handle, bool wait_ground, bool no_move, bool force_reset_follow) {
    StopWaitOne(handle, wait_ground, no_move, force_reset_follow, "#no_name");
}

/** Stops one partner under a name, which Restart must give, and waits until it stands. */
static void StopWait(PartyHandle handle, as::string name, bool wait_ground, bool no_move,
                     bool force_reset_follow) {
    StopWaitOne(handle, wait_ground, no_move, force_reset_follow, name);
}

/** Lets every partner go on. */
static void Restart() {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    for (Party* party : list) {
        party->restart("#no_name");
    }
    as::Context::current()->done();
}

/** Ends the stops made under `name`. */
static void Restart(as::string name) {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    for (Party* party : list) {
        party->restart(name.c_str());
    }
    as::Context::current()->done();
}

/** Lets one partner go on. */
static void Restart(PartyHandle handle) {
    if (Party* party = handle.get()) {
        party->restart("#no_name");
    }
    as::Context::current()->done();
}

/** Ends the partner's stop made under `name`. */
static void Restart(PartyHandle handle, as::string name) {
    if (Party* party = handle.get()) {
        party->restart(name.c_str());
    }
    as::Context::current()->done();
}

/** The partner stands still, is asked to stop or acts. */
static inline bool IsStopParty(Party* party) {
    return party->m_NoFollowMove || party->m_StopRequest.get() || party->m_Action.get();
}

/** The last partner of the list, or null when there is none. */
static inline Party* GetLastParty() {
    Party* last = nullptr;
    std::list<Party*> list = wld::fld::party::g_Manager->getPartyList();
    if (!list.empty()) {
        last = list.back();
    }
    return last;
}

/** Whether the last partner of the list is stopped. */
static bool IsStop() {
    as::Context::current()->done();
    Party* last = nullptr;
    {
        std::list<Party*> list = wld::fld::party::g_Manager->getPartyList();
        if (!list.empty()) {
            last = list.back();
        }
    }
    if (last == nullptr) {
        return false;
    }
    Party* party = GetLastParty();
    const Party& p = *party;
    return p.m_NoFollowMove || p.m_StopRequest.get() || p.m_Action.get();
}

/** Whether the partner is stopped. */
static bool IsStop(PartyHandle handle) {
    as::Context::current()->done();
    return IsStopParty(handle.operator->());
}

/** Whether the partner was asked to stop. */
static bool IsStopRequest(PartyHandle handle) {
    Party* party = handle.get();
    bool request = party != nullptr && party->m_StopRequest.get();
    as::Context::current()->done();
    return request;
}

/** Partner `index` of those that follow, or an empty handle. */
static PartyHandle GetAllFollowingPartyFromIndex(s32 index) {
    std::list<Party*> list = wld::fld::party::g_Manager->getPartyList();
    if (list.empty()) {
        return PartyHandle();
    }
    auto it = list.begin();
    for (s32 i = 0; i < index; i++) {
        if (list.end() != it) {
            ++it;
        }
    }
    return PartyHandle(*it);
}

/** The same as GetAllFollowingPartyFromIndex. */
static PartyHandle GetParty(s32 index) {
    return GetAllFollowingPartyFromIndex(index);
}

/** How many partners follow. */
static s32 GetPartyNum() {
    as::Context::current()->done();
    return wld::fld::party::g_Manager->getPartyList().size();
}

/** The same as GetPartyNum. */
static s32 GetAllFollowingPartyNum() {
    as::Context::current()->done();
    return wld::fld::party::g_Manager->getPartyList().size();
}

// The action startAction runs for a hammer hit, and the one that warps the partner to its target.
static const s32 ACTION_HAMMER_HIT = 1;
static const s32 ACTION_WARP_FOLLOW = 2;

/** Stops the partner's script for being hit by the hammer. */
static void StopHammerHitScript(PartyHandle handle) {
    Party* party = handle.get();
    if (party->m_ActionId == ACTION_HAMMER_HIT) {
        as::Context* context = party->m_ActionContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(party->m_ActionContext, true);
        }
        party->m_ActionId = -1;
    }
    as::Context::current()->done();
}

/** Puts the partner back beside Mario. */
static void WarpFollow(PartyHandle handle) {
    handle.get()->startWarpFollow();
    as::Context::current()->done();
}

/** Puts the partner beside its target, on the side behind it, when the floor is found there. */
static void MoveBehind(PartyHandle handle) {
    Party* party = handle.get();
    wld::chr::Chr* target = party->m_Target.get();
    math::Vec3 pos = target->m_Position;
    f32 targetWidth = target->m_HitWidth;
    f32 partyWidth = party->m_HitWidth;
    f32 offset = targetWidth * 0.5f + partyWidth * 0.5f;
    if (!target->m_Direction.isLeft()) {
        offset = -offset;
    }
    pos.set_x(pos.get_x() + offset);
    Party* self = handle.get();
    CollisionSegment segment(math::Vec3(pos.get_x(), pos.get_y() + 1.2f, pos.get_z()),
                             math::Vec3(pos.get_x(), pos.get_y() - 1.2f, pos.get_z()));
    // FAKE: the ends are assigned to themselves, which sets z and clears the fourth component again, as in
    // the game.
    segment.m_Start = segment.m_Start;
    segment.m_End = segment.m_End;
    CollisionResult result;
    CollisionResult* resultPtr = &result;
    CollisionWorld* scene = g_CollisionScene;
    u64 mask = self->getCollisionMask();
    // FAKE: the result is passed through a pointer that counts as used elsewhere, so that it is set up after
    // the partner is looked up.
    if (scene->checkSegment(resultPtr, segment, nullptr, mask)) {
        FAKE_VALUE(resultPtr);
        handle.get()->m_Position = pos;
    }
    as::Context::current()->done();
}

/** Lets the partner jump in the direction `dir`. */
static void JumpDir(PartyHandle handle, f32 dir) {
    handle->m_Dir = dir;
    handle->changeState(wld::fld::party::STATE_JUMP_DIR);
    as::Context::current()->done();
}

/** Gives the partner the sound and effect labels of the partner `party_id`. */
static void ChangeEffectSESet(PartyHandle handle, as::string party_id) {
    const wld::fld::data::PartyData* data = wld::fld::data::FindPartyData(party_id.c_str());
    if (data != nullptr) {
        if (data->hammerEffect != nullptr) {
            std::strcpy(handle.get()->m_HammerEffectLabel, data->hammerEffect);
        }
        if (data->landingEffect != nullptr) {
            std::strcpy(handle.get()->m_LandingEffectLabel, data->landingEffect);
        }
        if (data->inEffect != nullptr) {
            handle.get()->m_InEffectLabel = data->inEffect;
        }
        if (data->outEffect != nullptr) {
            handle.get()->m_OutEffectLabel = data->outEffect;
        }
        if (data->loopEffect != nullptr) {
            handle.get()->m_LoopEffectLabel = data->loopEffect;
        }
        if (data->loopStopEffect != nullptr) {
            handle.get()->m_LoopStopEffectLabel = data->loopStopEffect;
        }
        if (data->landingSE != nullptr) {
            std::strcpy(handle.get()->m_LandingSELabel, data->landingSE);
        }
        if (data->jumpSE != nullptr) {
            std::strcpy(handle.get()->m_JumpSELabel, data->jumpSE);
        }
        if (data->inSE != nullptr) {
            handle.get()->m_InSELabel = data->inSE;
        }
        if (data->outSE != nullptr) {
            handle.get()->m_OutSELabel = data->outSE;
        }
        if (data->loopSE != nullptr) {
            handle.get()->m_LoopSELabel = data->loopSE;
        }
    }
    as::Context::current()->done();
}

/** The name of partner `id` as the scripts use it; "不明" (unknown) for a wrong number. */
static as::string GetPartyName(s32 id) {
    if (static_cast<u32>(id) >= pouch::PARTY_COUNT) {
        return as::string("不明");
    }
    return as::string(wld::fld::party::g_PartyNames[id]);
}

/** The name of the extra partner `id` as the scripts use it. */
static as::string GetExPartyName(s32 id) {
    if (static_cast<u32>(id - EXPARTY_NONE) >= wld::fld::party::EX_PARTY_NAME_COUNT) {
        return as::string("不明");
    }
    return as::string(wld::fld::party::g_ExPartyNames[id - EXPARTY_NONE]);
}

/** Partner `index` of those that follow besides the first one. */
static PartyHandle GetExPartyHandle(s32 index) {
    as::Context::current()->done();
    std::list<Party*> list = wld::fld::party::g_Manager->getPartyList();
    if (list.empty()) {
        return PartyHandle();
    }
    // The extra partners: every partner but the one following Mario.
    Party* following = wld::fld::party::g_Manager->m_Following;
    auto it = list.begin();
    if (*it == following && list.end() != it) {
        ++it;
    }
    for (s32 i = 0; i < index; i++) {
        if (list.end() != it) {
            ++it;
            if (*it == following && list.end() != it) {
                ++it;
            }
        }
    }
    if (list.end() == it) {
        return PartyHandle();
    }
    return PartyHandle(*it);
}

/** The first extra partner, if there is one. */
static PartyHandle GetExPartyHandle() {
    as::Context::current()->done();
    return GetExPartyHandle(0);
}

/** Lets the shell of Koops hit characters. */
static void EnableBodyHitShape(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        if (wld::chr::FindPart(party->m_HitShape, "koura_hit")->m_Active) {
            handle->m_HitShape->setCollideMask(BODY_HIT_MASK);
        }
    }
}

/** Keeps the shell of Koops from hitting characters. */
static void DisableBodyHitShape(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        if (wld::chr::FindPart(party->m_HitShape, "koura_hit")->m_Active) {
            handle->m_HitShape->setCollideMask(NOKOTARO_NO_HIT_MASK);
        }
    }
}

/** Turns the shape on that Koops's shell hits with. */
static void EnableAbilityHitShape(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        collision::hit::ShapeObj* koura = wld::chr::FindPart(party->m_HitShape, "koura_hit");
        if (koura->m_Active) {
            handle->m_HitShape->setCollideMask(BODY_HIT_MASK);
            koura->m_Enabled = true;
            koura->SetCollideMask(ABILITY_HIT_MASK);
        }
        collision::hit::ShapeObj* wind = wld::chr::FindPart(handle->m_HitShape, "wind_hit");
        if (wind->m_Active) {
            wind->m_Enabled = true;
        }
        collision::hit::ShapeObj* blast = wld::chr::FindPart(handle->m_HitShape, "blast_hit");
        if (blast->m_Active) {
            blast->m_Enabled = true;
        }
    }
}

/** Turns the shape off that Koops's shell hits with. */
static void DisableAbilityHitShape(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        collision::hit::ShapeObj* koura = wld::chr::FindPart(party->m_HitShape, "koura_hit");
        if (koura->m_Active) {
            handle->m_HitShape->setCollideMask(NOKOTARO_NO_HIT_MASK);
            koura->m_Enabled = false;
        }
        collision::hit::ShapeObj* wind = wld::chr::FindPart(handle->m_HitShape, "wind_hit");
        if (wind->m_Active) {
            wind->m_Enabled = false;
        }
        collision::hit::ShapeObj* blast = wld::chr::FindPart(handle->m_HitShape, "blast_hit");
        if (blast->m_Active) {
            blast->m_Enabled = false;
        }
    }
}

/** Lets Koops's own shape hit others. */
static void SetNokotaroHit(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        collision::hit::ShapeObj* part = wld::chr::FindPart(party->m_HitShape, ".");
        if (part->m_Active) {
            part->m_BlocksMask = ~0u;
            part->SetCollideMask(NOKOTARO_HIT_MASK);
        }
    }
}

/** Ends SetNokotaroHit. */
static void UnsetNokotaroHit(PartyHandle handle) {
    as::Context::current()->done();
    if (Party* party = handle.get()) {
        collision::hit::ShapeObj* part = wld::chr::FindPart(party->m_HitShape, ".");
        if (part->m_Active) {
            part->m_BlocksMask = 0;
            part->SetCollideMask(NOKOTARO_NO_HIT_MASK);
        }
    }
}

/** The item that Koops's shell caught. */
static wld::fld::item::ItemHandle GetKouraHitItem(PartyHandle handle) {
    as::Context::current()->done();
    wld::chr::Chr* chr = handle.get()->m_KouraHitChr.get();
    return wld::fld::item::ItemHandle(wld::chr::DynamicCast<wld::fld::item::Item>(chr));
}

/** Registered as returning a Handle, but returns nothing. */
static void ResetKouraHitChr(PartyHandle handle) {
    as::Context::current()->done();
    handle->m_KouraHitChr.reset();
}

/** Lets the partner use its ability; `buttonKeep` holds the button. */
static void UseAbility(PartyHandle handle, bool buttonKeep) {
    as::Context::current()->done();
    handle->m_StateManager->change(wld::fld::party::STATE_COMMAND);
    handle->m_ReleaseAbilityKeep = buttonKeep;
}

/** Whether the script `handle` names is running. */
static bool IsEventRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

// Mario's actions while a partner uses its ability.
static const u32 ABILITY_ACTIONS =
    wld::fld::player::ACTION_VIVIAN_HIDE | wld::fld::player::ACTION_KOURA_ATTACK;
/** Whether the partner's ability runs: its command or cancel script, or Mario's ability actions. */
static bool IsUsing(Party* party) {
    bool running = IsEventRunning(party->m_Command);
    if (as::Context* context = party->m_CancelAction.get()) {
        running = (context->m_State == as::Context::STATE_RUNNING) || running;
    }
    return ((wld::fld::player::GetMario()->m_Flags->action & ABILITY_ACTIONS) != 0) || running;
}

/** Whether the partner uses its ability. */
static bool IsUsingAbility(PartyHandle handle) {
    as::Context::current()->done();
    return IsUsing(handle.operator->());
}

/** Whether the partner that follows uses its ability. */
static bool IsUsingAbility() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    as::Context::current()->done();
    return party != nullptr && IsUsing(party);
}

/** Whether the partner uses its ability, or Mario does something the partner takes part in. */
static bool IsUsingAbilityWithIndependentlyAction(PartyHandle handle) {
    as::Context::current()->done();
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    // The shell actions and the barrel move are tested apart, the action word read for each.
    return IsUsing(handle.operator->()) || (mario->m_Flags->action & (INDEPENDENT_ACTIONS & ~wld::fld::player::ACTION_BARREL_MOVE)) != 0 ||
           (mario->m_Flags->action & wld::fld::player::ACTION_BARREL_MOVE) != 0;
}

/** Whether the partner uses its ability with the button held by the script. */
static bool IsAbilityKeep(PartyHandle handle) {
    as::Context::current()->done();
    return IsUsing(handle.operator->()) && handle->m_ReleaseAbilityKeep;
}

/** The hint Goombella gives now. */
static as::string GetCurrentHint() {
    as::Context::current()->done();
    std::string hint = wld::fld::party::SelectHint();
    return as::string(hint.c_str());
}

/**
 * How strongly Flurrie's gust reaches `pos`: from 1 at her to 0 three gust radii away (shrinking with the
 * time left), by the distance along x.
 */
static f32 GetCloudaWindPower(const math::Vec3& pos) {
    as::Context::current()->done();
    wld::fld::party::Manager* manager = wld::fld::party::g_Manager;
    math::Vec3 followingPos = manager->m_Following->m_Position;
    math::Vec3 at = pos;
    f32 x = followingPos.get_x();
    f32 power = (manager->m_CloudWindTime / manager->m_CloudWindTimeMax) * 0.8f + 0.2f;
    f32 powerMax = manager->m_CloudWindPowerMax;
    collision::hit::ShapeObj* part = wld::chr::FindPart(manager->m_Following->m_HitShape, "wind_hit");
    f32 dist = std::fabs(x - at.get_x());
    if (power > powerMax) {
        power = powerMax;
    }
    part->MarkChanged();
    f32 radius = part->GetShape<collision::shape::YAOBB>().extent.get_x();
    f32 result = dist / (power * (radius * -3.0f)) + 1.0f;
    if (result > 1.0f) {
        result = 1.0f;
    }
    if (result < 0.0f) {
        result = 0.0f;
    }
    return result;
}

/** How strongly Flurrie's fixed gust reaches `pos`: from 1 at her to 0 at the gust's diameter. */
static f32 GetCloudaWindPowerFix(const math::Vec3& pos) {
    as::Context::current()->done();
    math::Vec3 at = pos;
    f32 result = 0.0f;
    if (wld::fld::party::g_Manager->isInCloudWindFix(at)) {
        f32 posX = pos.get_x();
        f32 x = wld::fld::party::g_Manager->m_Following->m_Position.get_x();
        f32 dist = std::fabs(x - posX);
        collision::hit::ShapeObj* part =
            wld::chr::FindPart(wld::fld::party::g_Manager->m_Following->m_HitShape, "wind_hit");
        part->MarkChanged();
        // FAKE: the x is read as a single number; get_x would read the whole vector.
        f32 radius = *reinterpret_cast<const f32*>(&part->GetShape<collision::shape::YAOBB>().extent);
        result = 1.0f - dist / (radius + radius);
        if (result > 1.0f) {
            result = 1.0f;
        }
        if (result < 0.0f) {
            result = 0.0f;
        }
    }
    return result;
}

/** How far Flurrie's wind reaches. */
static f32 GetCloudaWindDist() {
    as::Context::current()->done();
    collision::hit::ShapeObj* part =
        wld::chr::FindPart(wld::fld::party::g_Manager->m_Following->m_HitShape, "wind_hit");
    part->MarkChanged();
    return part->GetShape<collision::shape::YAOBB>().extent.get_x() * 2.0f;
}

/** A context handle refers to a running context. */
static inline bool IsRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Whether the partner's sub command runs. It is read through its base handle. */
static inline bool IsSubCommandRunning(Party* party) {
    const as::Handle<as::Context>& handle = party->m_SubCommand;
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** The steps of the CancelAction natives (kept in the native's work variable). */
enum CancelStep {
    CANCEL_STEP_START = 0,
    CANCEL_STEP_WAIT = 1,
};

static bool s_SavedDisableMoveStickXSys;
static bool s_SavedDisableMoveStickYSys;
static bool s_SavedDisableMenuBy1;
static bool s_SavedDisableShortcutBy;

/**
 * Cancels the following partner's action, then waits until its scripts and Mario allow going on. `force`
 * cancels the running action first.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void CancelFollowingAction(bool force) {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    as::ContextHandle& waited = as::Context::current()->m_NativeWork2.refHandle();
    if (as::Context::running()->isFirstCall()) {
        step = CANCEL_STEP_START;
        waited = as::ContextHandle();
    }
    if (step == CANCEL_STEP_START) {
        wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
        Party* party = wld::fld::party::g_Manager->m_Following;
        if (party == nullptr) {
            as::Context::current()->done();
            return;
        }
        if (!party->canBeCalled() || mario->isYoshiRide()) {
            if (force) {
                party->forceCancelAction();
            } else {
                party->cancelAction();
            }
        } else if (!force && IsSubCommandRunning(party)) {
            if (party->m_Data->script != nullptr) {
                as::g_Manager->stopContext(party->m_SubCommand, true);
            }
        } else {
            as::Context::current()->done();
            return;
        }
        step = CANCEL_STEP_WAIT;
    } else if (step != CANCEL_STEP_WAIT) {
        // One wait for both reasons.
        goto wait;
    }
    {
        Party* party = wld::fld::party::g_Manager->m_Following;
        if (party->canBeCalled()) {
            as::Context::current()->done();
            return;
        }
    }
wait:
    as::Context::current()->wait();
}

/** Ends the partner's ability and waits for it. */
static void CancelAction() {
    CancelFollowingAction(false);
}

/** Ends the partner's ability, and also what Mario does together with the partner, and waits for it. */
static void CancelActionWithIndependentlyAction() {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    as::ContextHandle& handle = as::Context::current()->m_NativeWork2.refHandle();
    if (as::Context::running()->isFirstCall()) {
        step = CANCEL_STEP_START;
        handle = as::ContextHandle();
    }
    if (step == CANCEL_STEP_START) {
        wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
        Party* party = wld::fld::party::g_Manager->m_Following;
        if (party == nullptr) {
            as::Context::current()->done();
            return;
        }
        if (IsRunning(party->m_CancelAction) ||
            mario->isYoshiRide() ||
            (mario->m_Flags->action & (wld::fld::player::ACTION_KOURA_ATTACK |
                                       wld::fld::player::ACTION_KOURA_ATTACK_HOLD |
                                       wld::fld::player::ACTION_KOURA_ATTACK_RET |
                                       wld::fld::player::ACTION_BARREL_MOVE)) != 0) {
            s_SavedDisableMoveStickXSys = mario->m_DisableMoveStickXSys;
            s_SavedDisableMoveStickYSys = mario->m_DisableMoveStickYSys;
            s_SavedDisableMenuBy1 = mario->m_DisableMenuBy[1];
            s_SavedDisableShortcutBy = mario->m_DisableShortcutBy;
            mario->m_DisableMoveStickXSys = true;
            mario->m_DisableMoveStickYSys = true;
            mario->m_DisableMenuBy[1] = true;
            // A stopped script puts the switches back (the menu switch twice). The handler copy is
            // gone before cancelAction runs.
            {
                as::Context* context = as::Context::current();
                std::function<void()> onAbort = [mario]() {
                    bool& stickX = mario->m_DisableMoveStickXSys;
                    stickX = s_SavedDisableMoveStickXSys;
                    bool& stickY = mario->m_DisableMoveStickYSys;
                    stickY = s_SavedDisableMoveStickYSys;
                    bool& menu = mario->m_DisableMenuBy[1];
                    menu = s_SavedDisableMenuBy1;
                    bool& menu2 = mario->m_DisableMenuBy[1];
                    menu2 = s_SavedDisableShortcutBy;
                };
                context->m_AbortHandler = onAbort;
            }
            party->cancelAction();
            step = CANCEL_STEP_WAIT;
        } else {
            as::Context::current()->done();
            return;
        }
    } else if (step != CANCEL_STEP_WAIT) {
        // One wait for both reasons.
        goto wait;
    }
    {
        wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
        if (!IsRunning(wld::fld::party::g_Manager->m_Following->m_CancelAction)) {
            mario->m_DisableMoveStickXSys = s_SavedDisableMoveStickXSys;
            mario->m_DisableMoveStickYSys = s_SavedDisableMoveStickYSys;
            mario->m_DisableMenuBy[1] = s_SavedDisableShortcutBy;
            as::Context::current()->done();
            return;
        }
    }
wait:
    as::Context::current()->wait();
}

/** CancelAction even when the partner cannot stop now. */
static void ForceCancelAction() {
    CancelFollowingAction(true);
}

/** Starts every partner's way to its target anew. */
static void ResetDestination() {
    std::list<Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    for (Party* party : list) {
        if (!party->m_FollowReset.get()) {
            continue;
        }
        wld::chr::Chr* target = party->m_Target.get();
        if (target != nullptr) {
            party->m_FollowDest =
                math::Vec3(target->m_Position.get_x(), target->m_Position.get_y(), target->m_Position.get_z());
        }
        if (!party->m_Trace.m_Path.empty()) {
            s32 count = 0;
            for (wld::fld::party::Trace::PointList::iterator it = party->m_Trace.m_Path.begin();
                 it != party->m_Trace.m_Path.end(); ++it) {
                count++;
            }
            for (s32 i = 0; i < count; i++) {
                wld::fld::party::Trace::TracePoint& point = party->m_Trace.m_Path.back();
                point.Unlink();
                party->m_Trace.m_Free.push_front(point);
            }
        }
    }
    as::Context::current()->done();
}

/** Whether ground of the material `kind` hurts a partner left on it. */
static inline bool IsDangerKind(u8 kind) {
    switch (kind) {
    case DANGER_MATERIAL_LAVA:
    case DANGER_MATERIAL_OIL:
    case DANGER_MATERIAL_THORN:
    case DANGER_MATERIAL_REALOIL:
    case DANGER_MATERIAL_WATERDEEP:
        return true;
    default:
        return false;
    }
}

/** Tests the segment from `pos` + (0, top, 0) to `pos` + (0, bottom, 0). */
static inline bool CheckPosSegment(CollisionResult& result, const math::Vec3& pos, f32 top,
                                   f32 bottom) {
    CollisionSegment segment;
    segment.m_Start = pos + math::Vec3(0.0f, top, 0.0f);
    segment.m_End = pos + math::Vec3(0.0f, bottom, 0.0f);
    return g_CollisionScene->checkSegment(&result, segment, nullptr);
}

// The attribute bits that make a hit dangerous on their own.
static const u64 DANGER_ATTRIBUTE = 0x80;
static const u64 NO_RECOVER_ATTRIBUTE = 0x80 | 0x10000000000ull;

/** Whether there is dangerous ground between `top` above and `bottom` below a point. */
static inline bool CheckDangerSegment(const math::Vec3& pos, f32 top, f32 bottom) {
    CollisionResult result;
    if (!CheckPosSegment(result, pos, top, bottom)) {
        return false;
    }
    bool danger = (result.m_Hit.m_Attribute & DANGER_ATTRIBUTE) != 0;
    switch (static_cast<u8>(result.m_Hit.m_PartWord)) {
    case DANGER_MATERIAL_LAVA:
    case DANGER_MATERIAL_OIL:
    case DANGER_MATERIAL_THORN:
    case DANGER_MATERIAL_REALOIL:
    case DANGER_MATERIAL_WATERDEEP:
        danger = true;
        break;
    }
    return danger;
}

/** Whether `pos` lies on or over a dangerous part of the map: from above, from just above, and below. */
static bool CheckDangerPos(const math::Vec3& pos) {
    bool danger = CheckDangerSegment(pos, 3.0f, 0.1f) ||
                  CheckDangerSegment(pos, 1.5f, 0.1f) ||
                  CheckDangerSegment(pos, 0.1f, -2.0f);
    as::Context::current()->done();
    return danger;
}

/** One of CheckNoRecoverPos's segments: a dangerous kind or a no-recover attribute. */
static inline bool CheckNoRecoverSegment(const math::Vec3& pos, f32 top, f32 bottom) {
    CollisionResult result;
    if (!CheckPosSegment(result, pos, top, bottom)) {
        return false;
    }
    if (IsDangerKind(static_cast<u8>(result.m_Hit.m_PartWord))) {
        return true;
    }
    return (result.m_Hit.m_Attribute & NO_RECOVER_ATTRIBUTE) != 0;
}

/** Whether the segment just below `pos` meets a dangerous kind of ground or one without a recovery point. */
static inline bool CheckNoRecoverBelow(const math::Vec3& pos) {
    CollisionResult result;
    if (!CheckPosSegment(result, pos, 0.1f, -2.0f)) {
        return false;
    }
    bool danger = (result.m_Hit.m_Attribute & NO_RECOVER_ATTRIBUTE) != 0;
    switch (static_cast<u8>(result.m_Hit.m_PartWord)) {
    case DANGER_MATERIAL_LAVA:
    case DANGER_MATERIAL_OIL:
    case DANGER_MATERIAL_THORN:
    case DANGER_MATERIAL_REALOIL:
    case DANGER_MATERIAL_WATERDEEP:
        danger = true;
        break;
    }
    return danger;
}

/**
 * Whether Mario must not be brought back to `pos`: a segment around it or below it meets dangerous ground, or
 * it lies inside a "BB_NoRecover" hit shape.
 */
static bool CheckNoRecoverPos(const math::Vec3& pos) {
    bool danger =
        !wld::fld::col::FindHitShape("BB_NoRecover", pos + math::Vec3(0.0f, 0.1f, 0.0f), 0.0f).empty();
    if (!danger) {
        danger = CheckNoRecoverSegment(pos, 3.0f, 0.1f);
    }
    if (!danger) {
        danger = CheckNoRecoverSegment(pos, 1.5f, 0.1f);
    }
    if (!danger) {
        danger = CheckNoRecoverBelow(pos);
    }
    as::Context::current()->done();
    return danger;
}

/** Whether the following partner falls: shown, following, not floating, and past its jump's peak. */
static bool isFall() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    bool fall = false;
    if (party != nullptr) {
        if (!party->isGrounded() && party->m_Following &&
            (party->m_Data == nullptr || !party->m_Data->floating)) {
            fall = party->m_Jump.falling;
        } else {
            fall = false;
        }
    }
    as::Context::current()->done();
    return fall;
}

/**
 * Whether a partner can still be levelled up: one that has joined, is not away and is under the level the
 * power-up shop allows (2 once the Ultra Stone is found, else 1).
 */
static bool LvUpCheck() {
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (pouch::g_PouchData->party[i].joined && !pouch::g_PouchData->party[i].away) {
            if (pouch::g_Switch->getGswf("GSWF_GOR_01_POWERUPYA_USTONE")) {
                if (pouch::g_PouchData->party[i].lv < pouch::PARTY_LV_MAX) {
                    return true;
                }
            } else {
                if (pouch::g_PouchData->party[i].lv < pouch::PARTY_LV_MAX - 1) {
                    return true;
                }
            }
        }
    }
    return false;
}

// The HP under which a partner shows its pinch animation.
static const s16 PINCH_HP = 6;

/** The partner looks pinched: a member with little HP that may show it, while Mario is not stopped. */
static inline bool IsPinchParty(Party* party) {
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    bool stopped = mario->m_StopWait->isStop();
    bool pinch;
    if (party->m_PartyMemberType < pouch::PARTY_COUNT + 1 &&
        (party->m_StatusFlags & wld::chr::STATUS_NO_PINCH) == 0) {
        pinch = pouch::g_PouchData->party[party->m_PartyMemberType].hp < PINCH_HP;
    } else {
        pinch = false;
    }
    return pinch && !stopped;
}

/** Whether the partner that follows shows that it is in danger. */
static bool IsPinchAnim() {
    Party* party = wld::fld::party::g_Manager->m_Following;
    bool pinch = false;
    if (party != nullptr) {
        pinch = IsPinchParty(party);
    }
    as::Context::current()->done();
    return pinch;
}

/** Whether the partner of a handle shows that it is in danger. */
static bool IsPinchAnim(PartyHandle handle) {
    bool pinch = false;
    if (Party* party = handle.get()) {
        pinch = IsPinchParty(party);
    }
    as::Context::current()->done();
    return pinch;
}

// The partner's speed in the slit mode, of its normal one.
static const f32 SLIT_MODE_SPEED_RATE = 0.45f;

/**
 * Sets the character's motion when it has a motion source and the motion differs, as Chr::changeMotion does.
 */
// FAKE: always_inline (Chr::changeMotion is noinline for its other callers).
__attribute__((always_inline)) static inline void ChangeMotionInline(wld::chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    chr->m_ModelLoads.m_MotionName.assign(name);
    chr->m_ModelLoads.reload();
}

/** Ends the partner's slit mode at once: it stands, takes its normal motion and model style. */
static inline void EndSlitMode(Party* party) {
    party->m_FixAnime = false;
    party->changeAnime("静止", 0, 0.0f, false, false);
    ChangeMotionInline(party, "通常");
    party->m_StyleFlags &= ~wld::chr::STYLE_SLIT_MODE;
    if (wld::chr::StyleMode* pera = party->m_Pera.get()) {
        pera->update();
    }
}

/** The partner says hello again when Mario's bye event runs. */
static inline void RestartPartyHello(wld::fld::player::Player* mario) {
    as::Context* bye = mario->m_PartyByeEvent.get();
    if (bye != nullptr && bye->m_State == as::Context::STATE_RUNNING) {
        mario->startPartyHelloImmediate();
    }
}

/** Turns a paper-thin partner back at once. */
static void ToNormalModeImmediate(PartyHandle handle) {
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    if (Party* party = handle.get()) {
        if ((party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) != 0) {
            EndSlitMode(party);
            if (party->m_PartyMemberType == PARTY_VIVIAN && party->m_Tail != nullptr) {
                party->m_Tail->enabled = true;
                party->m_Tail->points.clear();
            }
        }
        RestartPartyHello(mario);
    }
    as::Context::current()->done();
}

/** Turns a paper-thin partner back at once; `force_hello` lets it come out to Mario. */
static void ToNormalModeImmediateEx(PartyHandle handle, bool force_hello) {
    wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
    if (Party* party = handle.get()) {
        if ((party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) != 0) {
            // The handle is looked up again for each step.
            party->m_FixAnime = false;
            handle->changeAnime("静止", 0, 0.0f, false, false);
            ChangeMotionInline(handle.get(), "通常");
            handle->m_StyleFlags &= ~wld::chr::STYLE_SLIT_MODE;
            if (wld::chr::StyleMode* pera = handle->m_Pera.get()) {
                pera->update();
            }
        }
        if (force_hello) {
            RestartPartyHello(mario);
        }
    }
    as::Context::current()->done();
}

/** Makes the partner paper-thin at once. */
static void ToSlitModeImmediate(PartyHandle handle) {
    if (Party* party = handle.get()) {
        if ((party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) == 0) {
            party->m_StyleFlags |= wld::chr::STYLE_SLIT_MODE;
            if (wld::chr::StyleMode* pera = party->m_Pera.get()) {
                pera->update();
            }
            f32 scale = SLIT_MODE_SPEED_RATE;
            party->m_StatusFlags |= wld::chr::STATUS_GROUND;
            f32 moveSpeed = party->m_MoveSpeed * scale;
            party->m_MoveSpeed = moveSpeed;
            f32 baseSpeed = party->m_BaseSpeed * scale;
            party->m_BaseSpeed = baseSpeed;
            ChangeMotionInline(party, "ペーパーモード");
            party->changeAnime("静止", 0, 0.0f, false, false);
        }
    }
    as::Context::current()->done();
}

/** Whether a partner is coming out or going in. */
static bool IsBusyHelloAndBye() {
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    bool busy = IsEventRunning(mario->m_PartyEvent) || IsEventRunning(mario->m_PartyByeEvent);
    as::Context::current()->done();
    return busy;
}

/** Gives the partner a second script that belongs to its ability. */
static void SetSubCommand(PartyHandle handle, const as::ContextHandle& ch) {
    if (Party* party = handle.get()) {
        party->m_SubCommand = ch;
    }
    as::Context::current()->done();
}

/** Gives the partner the damage event `ch`, unless one runs. */
static void SetDamageEvent(PartyHandle handle, const as::ContextHandle& ch) {
    if (Party* party = handle.get()) {
        as::ContextHandle event(ch.get());
        as::Context* running = party->m_DamageEvent.get();
        if (running == nullptr || running->m_State != as::Context::STATE_RUNNING) {
            party->m_DamageEventStarted = false;
            party->m_DamageEventCount = 0;
            party->m_DamageEvent.reset();
            party->m_DamageHitChr.assign(nullptr);
            party->m_DamageEvent = event;
            party->m_DamageEventStarted = true;
        }
    }
    as::Context::current()->done();
}

/** Changes the motion of the paper-thin partner. */
static void ChangeSlitAnime(PartyHandle handle, const as::string& anime) {
    if (Party* party = handle.get()) {
        std::string_view name = anime.c_str();
        party->m_SlitModel->setAnime(name, true);
    }
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_Entry("party", asFUNCTION(Entry), "Handle Entry(const string& party_id)");
static as::RegisterGlobalFunction s_AddParty("party", asFUNCTION(AddParty), "void AddParty(Handle handle)");
static as::RegisterGlobalFunction s_AddExParty("party", asFUNCTION(AddExParty), "void AddExParty(Handle handle)");
static as::RegisterGlobalFunction s_CheckInParty("party", asFUNCTION(CheckInParty), "bool CheckInParty(string name)");
static as::RegisterGlobalFunction s_RemoveParty("party", asFUNCTION(RemoveParty), "void RemoveParty(Handle handle)");
static as::RegisterGlobalFunction s_Delete("party", asFUNCTION(Delete), "void Delete(Handle handle)");
static as::RegisterGlobalFunction s_CalcHomePos("party", asFUNCTION(CalcHomePos), "math::Vec3 CalcHomePos(Handle handle)");
static as::RegisterGlobalFunction s_GetValidHomePos("party", asFUNCTION(GetValidHomePos), "math::Vec3 GetValidHomePos(Handle handle)");
static as::RegisterGlobalFunction s_SetValidHomePos("party", asFUNCTION(SetValidHomePos), "void SetValidHomePos(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetTargetChr("party", asFUNCTION(GetTargetChr), "chr::Handle GetTargetChr(Handle handle)");
static as::RegisterGlobalFunction s_ResetLostLevel("party", asFUNCTION(ResetLostLevel), "void ResetLostLevel(Handle handle)");
static as::RegisterGlobalFunction s_ResetDestination("party", asFUNCTIONPR(ResetDestination, (PartyHandle), void), "void ResetDestination(Handle handle)");
static as::RegisterGlobalFunction s_EnableStopFall("party", asFUNCTION(EnableStopFall), "void EnableStopFall(Handle handle)");
static as::RegisterGlobalFunction s_DisableStopFall("party", asFUNCTION(DisableStopFall), "void DisableStopFall(Handle handle)");
static as::RegisterGlobalFunction s_EnableStopResolve("party", asFUNCTION(EnableStopResolve), "void EnableStopResolve(Handle handle)");
static as::RegisterGlobalFunction s_DisableStopResolve("party", asFUNCTION(DisableStopResolve), "void DisableStopResolve(Handle handle)");
static as::RegisterGlobalFunction s_EnableStrongStopResolve("party", asFUNCTION(EnableStrongStopResolve), "void EnableStrongStopResolve(Handle handle)");
static as::RegisterGlobalFunction s_DisableStrongStopResolve("party", asFUNCTION(DisableStrongStopResolve), "void DisableStrongStopResolve(Handle handle)");
static as::RegisterGlobalFunction s_Stop("party", asFUNCTIONPR(Stop, (bool), void), "void Stop(bool wait_ground = false)");
static as::RegisterGlobalFunction s_Stop2("party", asFUNCTIONPR(Stop, (as::string, bool), void), "void Stop(string name, bool wait_ground = false)");
static as::RegisterGlobalFunction s_Stop3("party", asFUNCTIONPR(Stop, (PartyHandle, bool), void), "void Stop(Handle handle, bool wait_ground = false)");
static as::RegisterGlobalFunction s_Stop4("party", asFUNCTIONPR(Stop, (PartyHandle, as::string, bool), void), "void Stop(Handle handle, string name, bool wait_ground = false)");
static as::RegisterGlobalFunction s_StopWait("party", asFUNCTIONPR(StopWait, (bool, bool, bool), void), "void StopWait(bool wait_ground = true, bool no_move = false, bool force_reset_follow = false)");
static as::RegisterGlobalFunction s_StopWait2("party", asFUNCTIONPR(StopWait, (as::string, bool, bool, bool), void), "void StopWait(string name, bool wait_ground = true, bool no_move = false, bool force_reset_follow = false)");
static as::RegisterGlobalFunction s_StopWait3("party", asFUNCTIONPR(StopWait, (PartyHandle, bool, bool, bool), void), "void StopWait(Handle handle, bool wait_ground = true, bool no_move = false, bool force_reset_follow = false)");
static as::RegisterGlobalFunction s_StopWait4("party", asFUNCTIONPR(StopWait, (PartyHandle, as::string, bool, bool, bool), void), "void StopWait(Handle handle, string name, bool wait_ground = true, bool no_move = false, bool force_reset_follow = false)");
static as::RegisterGlobalFunction s_Restart("party", asFUNCTIONPR(Restart, (), void), "void Restart()");
static as::RegisterGlobalFunction s_Restart2("party", asFUNCTIONPR(Restart, (as::string), void), "void Restart(string name)");
static as::RegisterGlobalFunction s_Restart3("party", asFUNCTIONPR(Restart, (PartyHandle), void), "void Restart(Handle handle)");
static as::RegisterGlobalFunction s_Restart4("party", asFUNCTIONPR(Restart, (PartyHandle, as::string), void), "void Restart(Handle handle, string name)");
static as::RegisterGlobalFunction s_IsStop("party", asFUNCTIONPR(IsStop, (), bool), "bool IsStop()");
static as::RegisterGlobalFunction s_IsStop2("party", asFUNCTIONPR(IsStop, (PartyHandle), bool), "bool IsStop(Handle handle)");
static as::RegisterGlobalFunction s_IsStopRequest("party", asFUNCTION(IsStopRequest), "bool IsStopRequest(Handle handle)");
static as::RegisterGlobalFunction s_GetAllFollowingPartyFromIndex("party", asFUNCTION(GetAllFollowingPartyFromIndex), "Handle GetAllFollowingPartyFromIndex(int idx)");
static as::RegisterGlobalFunction s_GetParty("party", asFUNCTION(GetParty), "Handle GetParty(int idx)");
static as::RegisterGlobalFunction s_GetPartyNum("party", asFUNCTION(GetPartyNum), "s32 GetPartyNum()");
static as::RegisterGlobalFunction s_GetAllFollowingPartyNum("party", asFUNCTION(GetAllFollowingPartyNum), "s32 GetAllFollowingPartyNum()");
static as::RegisterGlobalFunction s_EnableStepEffectWhileStop("party", asFUNCTION(EnableStepEffectWhileStop), "void EnableStepEffectWhileStop(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetAffect("party", asFUNCTION(SetAffect), "void SetAffect(Handle handle, int affect_type, int msec)");
static as::RegisterGlobalFunction s_SwitchAction("party", asFUNCTION(SwitchAction), "void SwitchAction(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_ResetAction("party", asFUNCTION(ResetAction), "void ResetAction(Handle handle)");
static as::RegisterGlobalFunction s_StopActionScript("party", asFUNCTION(StopActionScript), "void StopActionScript(Handle handle)");
static as::RegisterGlobalFunction s_StopHammerHitScript("party", asFUNCTION(StopHammerHitScript), "void StopHammerHitScript(Handle handle)");
static as::RegisterGlobalFunction s_IsActioinBusy("party", asFUNCTION(IsActioinBusy), "bool IsActioinBusy(Handle handle)");
static as::RegisterGlobalFunction s_IsStay("party", asFUNCTION(IsStay), "bool IsStay(Handle handle)");
static as::RegisterGlobalFunction s_SetCheckToHitMapLower("party", asFUNCTION(SetCheckToHitMapLower), "void SetCheckToHitMapLower(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapUpper("party", asFUNCTION(SetCheckToHitMapUpper), "void SetCheckToHitMapUpper(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapSide("party", asFUNCTION(SetCheckToHitMapSide), "void SetCheckToHitMapSide(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_WarpFollow("party", asFUNCTION(WarpFollow), "void WarpFollow(Handle handle)");
static as::RegisterGlobalFunction s_MoveBehind("party", asFUNCTION(MoveBehind), "void MoveBehind(Handle handle)");
static as::RegisterGlobalFunction s_SetNearFollow("party", asFUNCTION(SetNearFollow), "void SetNearFollow(Handle handle, bool near)");
static as::RegisterGlobalFunction s_IsNearFollow("party", asFUNCTION(IsNearFollow), "bool IsNearFollow(Handle handle)");
static as::RegisterGlobalFunction s_JumpDir("party", asFUNCTION(JumpDir), "void JumpDir(Handle handle, f32 dir)");
static as::RegisterGlobalFunction s_DisableJump("party", asFUNCTION(DisableJump), "void DisableJump(Handle handle)");
static as::RegisterGlobalFunction s_EnableJump("party", asFUNCTION(EnableJump), "void EnableJump(Handle handle)");
static as::RegisterGlobalFunction s_ChangeEffectSESet("party", asFUNCTION(ChangeEffectSESet), "void ChangeEffectSESet(Handle handle, string party_id)");
static as::RegisterGlobalFunction s_GetPartyMemberType("party", asFUNCTION(GetPartyMemberType), "int GetPartyMemberType(Handle handle)");
static as::RegisterGlobalProperty s_PARTY_NONE("party", "const as_s32 PARTY_NONE", &PARTY_NONE);
static as::RegisterGlobalProperty s_PARTY_CHRISTINE("party", "const as_s32 PARTY_CHRISTINE", &PARTY_CHRISTINE);
static as::RegisterGlobalProperty s_PARTY_NOKOTARO("party", "const as_s32 PARTY_NOKOTARO", &PARTY_NOKOTARO);
static as::RegisterGlobalProperty s_PARTY_BARREL("party", "const as_s32 PARTY_BARREL", &PARTY_BARREL);
static as::RegisterGlobalProperty s_PARTY_YOSHI("party", "const as_s32 PARTY_YOSHI", &PARTY_YOSHI);
static as::RegisterGlobalProperty s_PARTY_CLOUD("party", "const as_s32 PARTY_CLOUD", &PARTY_CLOUD);
static as::RegisterGlobalProperty s_PARTY_VIVIAN("party", "const as_s32 PARTY_VIVIAN", &PARTY_VIVIAN);
static as::RegisterGlobalProperty s_PARTY_CHUCHULINA("party", "const as_s32 PARTY_CHUCHULINA", &PARTY_CHUCHULINA);
static as::RegisterGlobalProperty s_PARTY_MAX("party", "const as_s32 PARTY_MAX", &PARTY_MAX);
static as::RegisterGlobalProperty s_EXPARTY_NONE("party", "const as_s32 EXPARTY_NONE", &EXPARTY_NONE);
static as::RegisterGlobalProperty s_EXPARTY_EGG("party", "const as_s32 EXPARTY_EGG", &EXPARTY_EGG);
static as::RegisterGlobalProperty s_EXPARTY_MARCO("party", "const as_s32 EXPARTY_MARCO", &EXPARTY_MARCO);
static as::RegisterGlobalProperty s_EXPARTY_GUIDE("party", "const as_s32 EXPARTY_GUIDE", &EXPARTY_GUIDE);
static as::RegisterGlobalProperty s_EXPARTY_FRANKLI("party", "const as_s32 EXPARTY_FRANKLI", &EXPARTY_FRANKLI);
static as::RegisterGlobalProperty s_EXPARTY_TOUZOKUDAN_KOBUN("party", "const as_s32 EXPARTY_TOUZOKUDAN_KOBUN", &EXPARTY_TOUZOKUDAN_KOBUN);
static as::RegisterGlobalProperty s_EXPARTY_CHRISTINE("party", "const as_s32 EXPARTY_CHRISTINE", &EXPARTY_CHRISTINE);
static as::RegisterGlobalProperty s_EXPARTY_NOKOTARO("party", "const as_s32 EXPARTY_NOKOTARO", &EXPARTY_NOKOTARO);
static as::RegisterGlobalProperty s_EXPARTY_BARREL("party", "const as_s32 EXPARTY_BARREL", &EXPARTY_BARREL);
static as::RegisterGlobalProperty s_EXPARTY_YOSHI("party", "const as_s32 EXPARTY_YOSHI", &EXPARTY_YOSHI);
static as::RegisterGlobalProperty s_EXPARTY_CLOUD("party", "const as_s32 EXPARTY_CLOUD", &EXPARTY_CLOUD);
static as::RegisterGlobalProperty s_EXPARTY_VIVIAN("party", "const as_s32 EXPARTY_VIVIAN", &EXPARTY_VIVIAN);
static as::RegisterGlobalProperty s_EXPARTY_CHUCHULINA("party", "const as_s32 EXPARTY_CHUCHULINA", &EXPARTY_CHUCHULINA);
static as::RegisterGlobalProperty s_EXPARTY_MAX("party", "const as_s32 EXPARTY_MAX", &EXPARTY_MAX);
static as::RegisterGlobalFunction s_GetPartyId("party", asFUNCTION(GetPartyId), "as_s32 GetPartyId(string name)");
static as::RegisterGlobalFunction s_GetPartyName("party", asFUNCTION(GetPartyName), "string GetPartyName(as_s32 id)");
static as::RegisterGlobalFunction s_GetPartyNameLabel("party", asFUNCTION(GetPartyNameLabel), "string GetPartyNameLabel(as_s32 id)");
static as::RegisterGlobalFunction s_GetExPartyId("party", asFUNCTION(GetExPartyId), "as_s32 GetExPartyId(string name)");
static as::RegisterGlobalFunction s_GetExPartyName("party", asFUNCTION(GetExPartyName), "string GetExPartyName(as_s32 id)");
static as::RegisterGlobalFunction s_GetFollowingPartyHandle("party", asFUNCTION(GetFollowingPartyHandle), "Handle GetFollowingPartyHandle()");
static as::RegisterGlobalFunction s_GetExPartyHandle("party", asFUNCTIONPR(GetExPartyHandle, (s32), PartyHandle), "Handle GetExPartyHandle(int index)");
static as::RegisterGlobalFunction s_GetExPartyHandle2("party", asFUNCTIONPR(GetExPartyHandle, (), PartyHandle), "Handle GetExPartyHandle()");
static as::RegisterGlobalFunction s_EnableBodyHitShape("party", asFUNCTION(EnableBodyHitShape), "void EnableBodyHitShape(Handle handle)");
static as::RegisterGlobalFunction s_DisableBodyHitShape("party", asFUNCTION(DisableBodyHitShape), "void DisableBodyHitShape(Handle handle)");
static as::RegisterGlobalFunction s_EnableAbilityHitShape("party", asFUNCTION(EnableAbilityHitShape), "void EnableAbilityHitShape(Handle handle)");
static as::RegisterGlobalFunction s_DisableAbilityHitShape("party", asFUNCTION(DisableAbilityHitShape), "void DisableAbilityHitShape(Handle handle)");
static as::RegisterGlobalFunction s_SetNokotaroHit("party", asFUNCTION(SetNokotaroHit), "void SetNokotaroHit(Handle handle)");
static as::RegisterGlobalFunction s_UnsetNokotaroHit("party", asFUNCTION(UnsetNokotaroHit), "void UnsetNokotaroHit(Handle handle)");
static as::RegisterGlobalFunction s_GetKouraHitChr("party", asFUNCTION(GetKouraHitChr), "chr::Handle GetKouraHitChr(Handle handle)");
static as::RegisterGlobalFunction s_GetKouraHitItem("party", asFUNCTION(GetKouraHitItem), "item::Handle GetKouraHitItem(Handle handle)");
static as::RegisterGlobalFunction s_ResetKouraHitChr("party", asFUNCTION(ResetKouraHitChr), "Handle ResetKouraHitChr(Handle handle)");
static as::RegisterGlobalFunction s_UseAbility("party", asFUNCTION(UseAbility), "void UseAbility(Handle handle, bool buttonKeep)");
static as::RegisterGlobalFunction s_ReleaseAbilityKeep("party", asFUNCTION(ReleaseAbilityKeep), "void ReleaseAbilityKeep(Handle handle)");
static as::RegisterGlobalFunction s_IsUsingAbility("party", asFUNCTIONPR(IsUsingAbility, (PartyHandle), bool), "bool IsUsingAbility(Handle handle)");
static as::RegisterGlobalFunction s_IsUsingAbility2("party", asFUNCTIONPR(IsUsingAbility, (), bool), "bool IsUsingAbility()");
static as::RegisterGlobalFunction s_IsUsingAbilityWithIndependentlyAction("party", asFUNCTION(IsUsingAbilityWithIndependentlyAction), "bool IsUsingAbilityWithIndependentlyAction(Handle handle)");
static as::RegisterGlobalFunction s_IsUsingIndependentlyAction("party", asFUNCTION(IsUsingIndependentlyAction), "bool IsUsingIndependentlyAction()");
static as::RegisterGlobalFunction s_IsAbilityKeep("party", asFUNCTION(IsAbilityKeep), "bool IsAbilityKeep(Handle handle)");
static as::RegisterGlobalFunction s_GetCurrentHint("party", asFUNCTION(GetCurrentHint), "string GetCurrentHint(void)");
static as::RegisterGlobalFunction s_StartCloudWind("party", asFUNCTION(StartCloudWind), "void StartCloudWind()");
static as::RegisterGlobalFunction s_StopCloudWind("party", asFUNCTION(StopCloudWind), "void StopCloudWind()");
static as::RegisterGlobalFunction s_GetCloudWindTime("party", asFUNCTION(GetCloudWindTime), "float GetCloudWindTime(void)");
static as::RegisterGlobalFunction s_SetCloudWindTime("party", asFUNCTION(SetCloudWindTime), "void SetCloudWindTime(f32 time)");
static as::RegisterGlobalFunction s_AddCloudWindTime("party", asFUNCTION(AddCloudWindTime), "void AddCloudWindTime(f32 time)");
static as::RegisterGlobalFunction s_GetCloudWindPower("party", asFUNCTION(GetCloudWindPower), "float GetCloudWindPower(void)");
static as::RegisterGlobalFunction s_GetCloudaWindPower("party", asFUNCTION(GetCloudaWindPower), "float GetCloudaWindPower(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetCloudaWindPowerFix("party", asFUNCTION(GetCloudaWindPowerFix), "float GetCloudaWindPowerFix(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetCloudaWindDist("party", asFUNCTION(GetCloudaWindDist), "float GetCloudaWindDist()");
static as::RegisterGlobalFunction s_CancelAction("party", asFUNCTION(CancelAction), "void CancelAction()");
static as::RegisterGlobalFunction s_CancelActionWithIndependentlyAction("party", asFUNCTION(CancelActionWithIndependentlyAction), "void CancelActionWithIndependentlyAction()");
static as::RegisterGlobalFunction s_ForceCancelAction("party", asFUNCTION(ForceCancelAction), "void ForceCancelAction()");
static as::RegisterGlobalFunction s_DamageKnockBack("party", asFUNCTION(DamageKnockBack), "void DamageKnockBack(float dir)");
static as::RegisterGlobalFunction s_DamageYoko("party", asFUNCTION(DamageYoko), "void DamageYoko()");
static as::RegisterGlobalFunction s_DamageToge("party", asFUNCTIONPR(DamageToge, (), void), "void DamageToge()");
static as::RegisterGlobalFunction s_DamageToge2("party", asFUNCTIONPR(DamageToge, (math::Vec3), void), "void DamageToge(math::Vec3 return_pos)");
static as::RegisterGlobalFunction s_DamageElectric("party", asFUNCTIONPR(DamageElectric, (), void), "void DamageElectric()");
static as::RegisterGlobalFunction s_DamageElectric2("party", asFUNCTIONPR(DamageElectric, (math::Vec3, math::Vec3), void), "void DamageElectric(math::Vec3 return_pos0, math::Vec3 return_pos1)");
static as::RegisterGlobalFunction s_DamageWaterDeep("party", asFUNCTIONPR(DamageWaterDeep, (), void), "void DamageWaterDeep()");
static as::RegisterGlobalFunction s_DamageWaterDeep2("party", asFUNCTIONPR(DamageWaterDeep, (PartyHandle), void), "void DamageWaterDeep(Handle handle)");
static as::RegisterGlobalFunction s_DamageFire("party", asFUNCTION(DamageFire), "void DamageFire()");
static as::RegisterGlobalFunction s_CancelDamage("party", asFUNCTION(CancelDamage), "void CancelDamage()");
static as::RegisterGlobalFunction s_IsDispDebugArea("party", asFUNCTION(IsDispDebugArea), "bool IsDispDebugArea()");
static as::RegisterGlobalFunction s_ResetDestination2("party", asFUNCTIONPR(ResetDestination, (), void), "void ResetDestination()");
static as::RegisterGlobalFunction s_CheckDangerPos("party", asFUNCTION(CheckDangerPos), "bool CheckDangerPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_CheckNoRecoverPos("party", asFUNCTION(CheckNoRecoverPos), "bool CheckNoRecoverPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_isFall("party", asFUNCTION(isFall), "bool isFall(void)");
static as::RegisterGlobalFunction s_IsDamageEvent("party", asFUNCTIONPR(IsDamageEvent, (), bool), "bool IsDamageEvent(void)");
static as::RegisterGlobalFunction s_IsDamageEvent2("party", asFUNCTIONPR(IsDamageEvent, (PartyHandle), bool), "bool IsDamageEvent(Handle handle)");
static as::RegisterGlobalFunction s_LvUpCheck("party", asFUNCTION(LvUpCheck), "bool LvUpCheck()");
static as::RegisterGlobalFunction s_VivianTailOn("party", asFUNCTIONPR(VivianTailOn, (), void), "void VivianTailOn()");
static as::RegisterGlobalFunction s_VivianTailOn2("party", asFUNCTIONPR(VivianTailOn, (wld::chr::ChrHandle), void), "void VivianTailOn(chr::Handle handle)");
static as::RegisterGlobalFunction s_VivianTailOff("party", asFUNCTIONPR(VivianTailOff, (), void), "void VivianTailOff()");
static as::RegisterGlobalFunction s_VivianTailOff2("party", asFUNCTIONPR(VivianTailOff, (wld::chr::ChrHandle), void), "void VivianTailOff(chr::Handle handle)");
static as::RegisterGlobalFunction s_IsSlitModeStyle("party", asFUNCTION(IsSlitModeStyle), "bool IsSlitModeStyle()");
static as::RegisterGlobalFunction s_IsPinchAnim("party", asFUNCTIONPR(IsPinchAnim, (), bool), "bool IsPinchAnim()");
static as::RegisterGlobalFunction s_IsPinchAnim2("party", asFUNCTIONPR(IsPinchAnim, (PartyHandle), bool), "bool IsPinchAnim(Handle handle)");
static as::RegisterGlobalFunction s_EnableMoveSound("party", asFUNCTION(EnableMoveSound), "void EnableMoveSound(Handle handle)");
static as::RegisterGlobalFunction s_DisableMoveSound("party", asFUNCTION(DisableMoveSound), "void DisableMoveSound(Handle handle)");
static as::RegisterGlobalFunction s_ToNormalModeImmediate("party", asFUNCTION(ToNormalModeImmediate), "void ToNormalModeImmediate(Handle handle)");
static as::RegisterGlobalFunction s_ToNormalModeImmediateEx("party", asFUNCTION(ToNormalModeImmediateEx), "void ToNormalModeImmediateEx(Handle handle, bool force_hello)");
static as::RegisterGlobalFunction s_ToSlitModeImmediate("party", asFUNCTION(ToSlitModeImmediate), "void ToSlitModeImmediate(Handle handle)");
static as::RegisterGlobalFunction s_IsNormalMode("party", asFUNCTION(IsNormalMode), "bool IsNormalMode(Handle handle)");
static as::RegisterGlobalFunction s_IsBusyHelloAndBye("party", asFUNCTION(IsBusyHelloAndBye), "bool IsBusyHelloAndBye()");
static as::RegisterGlobalFunction s_SetFollowOffsetPosition("party", asFUNCTION(SetFollowOffsetPosition), "void SetFollowOffsetPosition(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetSubCommand("party", asFUNCTION(SetSubCommand), "void SetSubCommand(Handle handle, const as::ContextHandle& ch)");
static as::RegisterGlobalFunction s_SetDamageEvent("party", asFUNCTION(SetDamageEvent), "void SetDamageEvent(Handle handle, const as::ContextHandle& ch)");
static as::RegisterGlobalFunction s_EnableFollowTakingPlayer("party", asFUNCTION(EnableFollowTakingPlayer), "void EnableFollowTakingPlayer(Handle handle)");
static as::RegisterGlobalFunction s_DisableFollowTakingPlayer("party", asFUNCTION(DisableFollowTakingPlayer), "void DisableFollowTakingPlayer(Handle handle)");
static as::RegisterGlobalFunction s_IsFloating("party", asFUNCTION(IsFloating), "bool IsFloating(Handle handle)");
static as::RegisterGlobalFunction s_ResetFootCollision("party", asFUNCTION(ResetFootCollision), "void ResetFootCollision(Handle handle)");
static as::RegisterGlobalFunction s_Update_m_nowDir("party", asFUNCTION(Update_m_nowDir), "void Update_m_nowDir(Handle handle)");
static as::RegisterGlobalFunction s_ChangeSlitAnime("party", asFUNCTION(ChangeSlitAnime), "void ChangeSlitAnime(Handle handle, const string& anime)");
