// wld::fld::npc::Npc, with the setters the scripts call.

#include "wld/fld/npc/npc.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <typeinfo>

#include "as/context.h"
#include "as/manager.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "fake.h"
#include "wld/col/hammer_hit.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "nn/util/util_Color.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/cam/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "wld/system.h"
#include "fs/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/pera_chara.h"
#include "math/angle.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/fld/data.h"

namespace collision {
namespace hit {
template <>
struct ShapeKindOf<SMesh> {
    static const s32 value = SHAPE_KIND_SMESH;
};
}  // namespace hit
}  // namespace collision

namespace as {
// FAKE: ScriptHandle::get() as a function of its own (src/as/handle/handle.cpp), for switchAll.
Script* GetScriptAtLink(const ScriptHandle& handle);
}  // namespace as

namespace wld {
namespace fld {
namespace npc {

void Npc::setEnemyItem(bool set) {
    m_IsEnemyItem = set;
}

void Npc::setDeleteOnEscaped(bool isDelete) {
    m_DeleteOnEscaped = isDelete;
}

void Npc::setDeleteOnDefeat(bool isDelete) {
    m_DeleteOnDefeat = isDelete;
}

void Npc::setNoAttentionTalking(bool noAttention) {
    m_NoAttentionTalking = noAttention;
}

void Npc::setDisableEventWait(bool disable) {
    m_DisableEventWait = disable;
}

void Npc::setUrouroMoving(bool flg) {
    m_UrouroMoving = flg;
}

void Npc::setTraceProwlEnd(bool inProwlEnd) {
    m_TraceProwlContinue = !inProwlEnd;
}

/** Keeps the animation, motion and direction before the talk or the event; what is already kept stays. */
void Npc::pushActionPrev() {
    if (!m_PrevAnime.empty()) {
        return;
    }
    m_PrevAnime = m_ModelLoads.m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
    m_PrevDir = m_Dir;
}

/**
 * Keeps the current animation and motion ("静止"/"通常", standing/normal, when there is no
 * animation) and the first direction.
 */
// FAKE: noinline keeps the call in npc::PushActionFirst, as in the game; the two default branches
// are written out separately.
__attribute__((noinline)) void Npc::pushActionFirst() {
    const char* anime = m_ModelLoads.m_AnimeNames[0].c_str();
    if (anime == nullptr) {
        m_PrevAnime = "静止";
        m_PrevMotion = "通常";
    } else if (anime[0] == '\0') {
        m_PrevAnime = "静止";
        m_PrevMotion = "通常";
    } else {
        m_PrevAnime = anime;
        m_PrevMotion = getMotionName();
    }
    m_PrevDir = m_FirstDir;
}

/**
 * Goes back to what pushActionPrev kept: the motion (`state`), the animation, the direction. `prevClear`
 * forgets it.
 */
void Npc::popActionPrev(bool state, bool anime, bool dir, bool prevClear) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (state && !m_PrevMotion.empty()) {
        auto& loads = m_ModelLoads;
        const char* motion = m_PrevMotion.c_str();
        if (loads.m_MotionSource != nullptr &&
            std::strcmp(m_ModelLoads.m_MotionName.c_str(), motion) != 0) {
            m_ModelLoads.m_MotionName.assign(motion);
            m_ModelLoads.reload();
        }
    }
    if (anime) {
        changeAnime(m_PrevAnime.c_str(), 0, 0.0f, false, false);
    }
    if (dir && m_Direction.isPeraEnd()) {
        m_Dir = m_PrevDir;
    }
    if (prevClear) {
        m_PrevAnime = "";
        m_PrevMotion = "";
        m_PrevDir = 0.0f;
    }
}

/** Renews the kept animation and motion, unless the NPC now plays `except`. */
void Npc::periodActionPrevAnim(const char* except) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (except != nullptr && std::strcmp(m_ModelLoads.m_AnimeNames[0].c_str(), except) == 0) {
        return;
    }
    m_PrevAnime = m_ModelLoads.m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
}

// FAKE: noinline keeps the call in npc::ResetSwitch, as in the game.
__attribute__((noinline)) void Npc::resetSwitch() {
    // The script's action types and ACTION_TYPE_EVENT_WAIT after them.
    for (s32 type = 0; type <= ACTION_TYPE_NUM; type++) {
        resetSwitch(type);
    }
}

/**
 * A flag of the NPC's pre-entry: map id, NPC id, `suffix` ("_FIN_FLAG": the entry is over; "_FLAG": isPreEntry only
 * reads it).
 */
static std::string PreEntryFlag(Npc* npc, const char* suffix) {
    std::string flag;
    flag += npc->m_Dispos.dataName;
    flag += npc->m_Dispos.npcId;
    flag += suffix;
    return flag;
}

/** Whether the NPC has an id and its "_FLAG" flag is not set: its entry script is still to run. */
bool Npc::isPreEntry() {
    if (m_Dispos.npcId == nullptr) {
        return false;
    }
    return !pouch::g_Switch->getGswf(PreEntryFlag(this, "_FLAG").c_str());
}

/** The NPC's entry counts as not over. */
void Npc::clearPreEntry() {
    if (m_Dispos.npcId != nullptr) {
        pouch::g_Switch->setGswf(PreEntryFlag(this, "_FIN_FLAG").c_str(), false);
    }
}

/** The NPC's entry counts as over. */
void Npc::setPreEntry() {
    if (m_Dispos.npcId != nullptr) {
        pouch::g_Switch->setGswf(PreEntryFlag(this, "_FIN_FLAG").c_str(), true);
    }
}

void Npc::changeState(NpcStateId id, bool force) {
    base::StateManager<Npc, NpcStateId>* states = m_StateMachine;
    base::State<Npc>* current = states->m_Current;
    if (force) {
        if (current == nullptr) {
            states->change(id);
            return;
        }
    } else if (current != nullptr && current->m_Id == NPC_STATE_DEAD) {
        return;
    }
    if (current != nullptr && current->m_Id != id) {
        m_PrevStateId = current->m_Id;
    }
    if (force || m_StateReady) {
        states->change(id);
        return;
    }
    m_ReservedStateId = id;
}

// FAKE: noinline keeps the call in Npc::access, as in the game.
__attribute__((noinline)) void Npc::changeStateExit(s32 reason) {
    m_ExitReason = reason;
    if (reason == EXIT_REASON_FIRST_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_FIRST_ATTACK, false);
    } else if (reason == EXIT_REASON_DASH_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_DASH_ATTACK, false);
    } else {
        changeState(NPC_STATE_EXIT, false);
    }
}

/** Makes all children leave the field. */
void Npc::exitChild() {
    for (Npc* child : m_Children) {
        child->m_ExitReason = EXIT_REASON_NONE;
        child->changeState(NPC_STATE_EXIT, false);
    }
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace npc {

void* Npc::getChrType() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

void Npc::onUpdateBegin() {}

/** The character's steps while the NPC is updated. */
void Npc::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

/** The character's steps while the NPC is updated. */
void Npc::updateModel() {
    if (m_UpdateEnabled) {
        Chr::updateModel();
    }
}

const char* Npc::getId() {
    return m_Data->id;
}

/** Shows the NPC: it can be touched, and it looks for Mario and walks about again. */
void Npc::show() {
    m_Visible = true;
    m_HitShape->m_Enabled = true;
    setCheckToHitMap(true);
    m_FindDisabled = false;
    m_ProwlDisabled = false;
}

/** Hides the NPC: it can't be touched and neither looks for Mario nor walks about. */
void Npc::hide() {
    m_Visible = false;
    m_HitShape->m_Enabled = false;
    setCheckToHitMap(false);
    m_FindDisabled = true;
    m_ProwlDisabled = true;
}

void* Npc::getKeyControl() {
    return m_Data->keyControl;
}

/** Turns the ceiling test on or off. */
void Npc::setCheckToHitMapUpper(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_UPPER) | (enable ? MAP_CHECK_UPPER : 0);
}

/** Turns the floor test on or off. */
void Npc::setCheckToHitMapLower(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_LOWER) | (enable ? MAP_CHECK_LOWER : 0);
}

/** Turns the wall test on or off. */
void Npc::setCheckToHitMapSide(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_SIDE) | (enable ? MAP_CHECK_SIDE : 0);
}

/** Whether the NPC is stopped by ceilings. One that rides something is not, unless the ride keeps the test. */
bool Npc::isCheckToHitMapUpper() {
    if (m_HitMapDisabled) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_UPPER) != 0;
}

/** Whether the NPC stands on floors. One that rides something does not, unless the ride keeps the test. */
bool Npc::isCheckToHitMapLower() {
    if (m_HitMapDisabled) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_LOWER) != 0;
}

/** Whether the NPC is stopped by walls. One that rides something is not, unless the ride keeps the test. */
bool Npc::isCheckToHitMapSide() {
    if (m_HitMapDisabled || m_NoHitMapSide) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_SIDE) != 0;
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace npc {

namespace {

/** The script functions of an action type. */
struct ActionTypeName {
    const char* category;     // the function's name in a script of the NPC's own
    const char* defaultFunc;  // the same name as `suffix`; only `suffix` is read
    const char* suffix;       // the function of npc_default that runs without one
};
/** The script functions by ACTION_TYPE_*. The draw takes the one of the find. */
static const ActionTypeName s_ActionTypeNames[ACTION_TYPE_COUNT] = {
    {"npc_init", "npc_default_init", "npc_default_init"},
    {"npc_main", "npc_default_main", "npc_default_main"},
    {"npc_entry", "npc_default_entry", "npc_default_entry"},
    {"npc_action", "npc_default_action", "npc_default_action"},
    {"npc_find", "npc_default_find", "npc_default_find"},
    {"npc_lost", "npc_default_lost", "npc_default_lost"},
    {"npc_return", "npc_default_return", "npc_default_return"},
    {"npc_escaped", "npc_default_escaped", "npc_default_escaped"},
    {"npc_battle_guest", "npc_default_battle_guest", "npc_default_battle_guest"},
    {"npc_exit", "npc_default_exit", "npc_default_exit"},
    {"npc_exit_star", "npc_default_exit_by_star", "npc_default_exit_by_star"},
    {"npc_exit_first_attack", "npc_default_exit_by_first_attack", "npc_default_exit_by_first_attack"},
    {"npc_exit_dash_attack", "npc_default_exit_by_dash_attack", "npc_default_exit_by_dash_attack"},
    {"npc_exit_gimmick", "npc_default_exit_by_gimmick", "npc_default_exit_by_gimmick"},
    {"npc_draw", "npc_default_find", "npc_default_find"},
    {"npc_talk", nullptr, nullptr},
    {"npc_fall", "npc_default_fall", "npc_default_fall"},
    {"npc_damage", "npc_default_damage", "npc_default_damage"},
    {"npc_encount", "npc_default_encount", "npc_default_encount"},
    {"npc_event_wait", "npc_default_event_wait", "npc_default_event_wait"},
};

/** Stops the action `type` if its script runs, keeping its context as the one stopped last. */
inline void StopAction(chr::ActionScripts& scripts, s32 type) {
    as::ContextHandle& handle = scripts.m_Funcs[type].m_Context;
    as::Context* context = handle.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        scripts.m_Stopped = handle;
        as::g_Manager->stopContext(handle, true);
    }
    scripts.m_Funcs[type].m_Context.reset();
    scripts.m_Funcs[type].m_Started = false;
    scripts.m_RunFlags &= ~(1u << type);
}

}  // namespace

/** Sets a script function of the NPC. */
static inline void SetFunc(chr::ScriptFunc* func, const char* funcName, const char* name, as::ScriptHandle target) {
    func->set(funcName, name, target, true, false, nullptr);
}

/**
 * Points `func` at "void <funcName>(void)" of `script` when the script has it, else at
 * `defaultFuncName` of the shared default script; `name` keeps the name used.
 */
// FAKE: noinline keeps it a call, as in the game.
__attribute__((noinline)) static void SetScriptFunc(chr::ScriptFunc* func, as::string& name, const char* funcName,
                                                    const char* defaultFuncName, const as::ScriptHandle& script) {
    as::ScriptHandle target(script.get());
    if (funcName != nullptr) {
        as::Manager* mgr = as::g_Manager;
        char decl[0x100];
        std::sprintf(decl, "void %s(void)", funcName);
        bool found;
        {
            std::string declStr(decl);
            const char* cstr = declStr.c_str();
            found = mgr->findFunction(target.get(), cstr, nullptr, false) != nullptr;
        }
        if (found) {
            name = funcName;
            SetFunc(func, funcName, name.c_str(), as::ScriptHandle(script.get()));
            return;
        }
    }
    if (defaultFuncName == nullptr) {
        return;
    }
    name = defaultFuncName;
    SetFunc(func, defaultFuncName, name.c_str(),
            as::ScriptHandle(
                res::ResHandle(fld::g_Manager->m_NpcDefaultScript.get()).getAs<res::ResScript>()->m_Script.get()));
}

// What an NPC's shapes collide with. The body gives up the hammer's groups to its part "hammerhit" when it has one
// (setSeparateHammerHit); the *_TRACE masks, for DisposNpc::traceHitOff, add the other NPCs.
const u32 NPC_HAMMER_HIT_COLLIDE_MASK =
    collision::hit::SHAPE_GROUP_HAMMER | collision::hit::SHAPE_GROUP_HAMMER_RANGE | collision::hit::SHAPE_GROUP_ATTACK;
const u32 NPC_BODY_COLLIDE_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_PARTY |
                                  collision::hit::SHAPE_GROUP_EX_PARTY | collision::hit::SHAPE_GROUP_ATTACK;
const u32 NPC_BODY_COLLIDE_MASK_TRACE =
    NPC_BODY_COLLIDE_MASK | collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_NPC_BODY;
const u32 NPC_COLLIDE_MASK = NPC_BODY_COLLIDE_MASK | NPC_HAMMER_HIT_COLLIDE_MASK;
const u32 NPC_COLLIDE_MASK_TRACE = NPC_BODY_COLLIDE_MASK_TRACE | NPC_HAMMER_HIT_COLLIDE_MASK;

// The view of an NPC until npc::SetViewParam: it sees nothing.
static constexpr f32 VIEW_ANGLE_NONE = 0.0f;
static constexpr f32 VIEW_DIST_NONE = 0.0f;

Npc::Npc(Manager* manager)
    : Chr(GetOwner(manager), nullptr),
      m_PrevAnime(""),
      m_PrevMotion(""),
      m_PrevDir(0.0f),
      m_StateLocked(false),
      m_TalkCanceled(false),
      m_IsEnemy(false),
      m_IsEnemyItem(false),
      m_Undead(false),
      m_Floating(false),
      m_Chasing(false),
      m_ReturnEnabled(true),
      m_ForceReturn(false),
      m_FoundReturn(false),
      m_FindManually(false),
      m_FixDirOnTalk(false),
      m_NoAttentionTalking(false),
      m_PauseMainByTalkable(false),
      m_DeleteOnEscaped(true),
      m_DeleteOnDefeat(true),
      reserved_f74(0),
      m_FreeFallDisabled(false),
      m_EncountAnimDisabled(false),
      m_LowerCheckDisabled(false),
      m_EntryHitMap(false),
      m_Dead(false),
      m_InitActionRun(false),
      m_ActionBusy(false),
      m_ViewLine(false),
      m_ViewLineDisabled(false),
      m_DrawDebugArea(false),
      m_BattleStarted(false),
      m_EventWaitKeep(false),
      m_RangeAction(false),
      m_BlockDisabled(false),
      m_TalkStarted(false),
      m_AnimeOnTalk(""),
      m_DamageAnim(""),
      m_RangeActionEnterFunc(""),
      m_RangeActionLeaveFunc(""),
      m_StumpSE(""),
      m_FloorOffset(0.0f),
      m_ProwlState(),
      m_ProwlInterval(1000.0f),
      m_TraceRecord(false),
      m_TraceProwlContinue(false),
      m_NoHitMapSide(false),
      m_PrevStateId(NPC_STATE_NORMAL),
      m_ReservedStateId(NPC_STATE_NUM),
      m_Parent(nullptr),
      m_IsChild(false),
      // Clears m_Data and everything after it, up to the battle set's name.
      m_Data((std::memset(&m_Data, 0, 0x290), nullptr)),
      m_BattleSetId(""),
      m_BattleSetData{.m_Name = {},
                      .m_AudienceSetting = btl::BattleSetData::AudienceSetting(
                          btl::BattleSetData::AudienceSetting::Empty())},
      m_BattleCoinBase(0),
      m_FirstStrikeLevel(100),
      m_ActionRunCtrl(0),
      m_ExitReason(EXIT_REASON_NONE),
      m_EventStateType(EVENT_STATE_NONE),
      m_TalkablePhase(0),
      reserved_22b8(-1),
      reserved_22bc(-1),
      m_WalkMoveSpeed(0.0f),
      m_ChaseMoveSpeed(0.0f),
      m_FallSpeed(0.0f),
      reserved_22cc(-1),
      m_ActionFlags(0),
      reserved_22d4(0x120fc3f),
      m_MapCheckFlags(0),
      m_Gmap(nullptr),
      reserved_22e8(0),
      m_StateMachine(new NpcStateManager(this)),
      m_FindDisabled(false),
      m_FindPaused(false),
      m_ProwlDisabled(false),
      m_AreaEncountDisabled(false),
      m_VehicleHornFindDisabled(false),
      m_ChaseEnded(false),
      m_DisableEventWait(false),
      m_UrouroMoving(false),
      m_GrassInfluence(false),
      m_ChaseWaitFrames(0),
      m_View{VIEW_ANGLE_NONE, VIEW_DIST_NONE, 0.0f, 0.0f, false},
      m_ProwlArea(),
      m_TraceArea(),
      reserved_23b4(),
      reserved_23c4(false),
      reserved_23c5(false) {
    setWorkCount(16);
    m_AnimeOnTalk = "静止";
    m_ReactionCooldown = 0.0f;
}

Npc::~Npc() {
    if (res::Res* scriptRes = static_cast<res::Res*>(m_Script.get())) {
        res::g_ResManager->release(res::ResHandle(scriptRes));
    }
    base::StateManager<Npc, NpcStateId>* machine = m_StateMachine;
    m_StateMachine = nullptr;
    delete machine;
}

/** Tells the fade's owner that a fade-out starts. A function of its own, as in DefaultObj::startFade. */
static void NotifyFadeOutStart(gfx::ModelFadeComponent* fade) {
    if (fade->m_OnFadeOutStart) {
        fade->m_OnFadeOutStart(fade->m_Model);
    }
}

/** DefaultObj::startFade with the step given; `type` is FADE_OUT with `hide`, else FADE_IN. */
static inline void StartModelFade(gfx::models::DefaultObj* obj, bool hide, s32 type, f32 step) {
    s32 prev = obj->m_FadeType;
    if (prev == gfx::models::DefaultObj::FADE_LOCKED) {
        return;
    }
    gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(obj);
    if (fade == nullptr) {
        return;
    }
    obj->m_PrevFadeType = prev;
    obj->m_FadeType = type;
    fade->m_Length = step;
    if (!hide) {
        if (prev == gfx::models::DefaultObj::FADE_NONE) {
            fade->m_Time = 0.0f;
        }
    } else if (prev == gfx::models::DefaultObj::FADE_NONE) {
        NotifyFadeOutStart(fade);
        fade->m_Time = fade->m_Length;
        fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
    }
}

/**
 * Fades the NPC out while the camera is near it, or while Mario is inside the map object it belongs to
 * (m_DistEraseParent), and back in after that.
 */
void UpdateDistErase(Npc* npc) {
    if (!npc->m_Dispos.useCameraFade || npc->m_DisableUseDistErase) {
        return;
    }
    if (npc->m_ModelLoads.m_Model->getObj()->m_FadeType == gfx::models::DefaultObj::FADE_LOCKED) {
        return;
    }
    cam::Manager* camMgr = cam::GetManager();
    math::Vec3 camPos =
        static_cast<const math::Vec3&>(camMgr->m_States[camMgr->m_Level]->m_View->m_Eye);
    player::Player* mario = player::g_Manager->find("mario");
    bool hide = false;
    mobj::Mobj* parentMobj = nullptr;
    {
        std::string parentName = npc->m_DistEraseParent;
        if (parentName.empty()) {
            if (npc->isVisible()) {
                f32 nearSq = npc->m_CameraFadeNear * npc->m_CameraFadeNear;
                hide = math::Vec3Static::DistanceSquared(
                           math::Vec3(camPos.get_x(), 0.0f, camPos.get_z()),
                           math::Vec3(npc->m_Position.get_x(), 0.0f, npc->m_Position.get_z())) < nearSq;
            }
        } else {
            auto& list = fld::g_Manager->m_MobjManager->m_ChrList;
            const char* name = parentName.c_str();
            for (chr::Chr& c : list) {
                if (std::strcmp(c.m_Name, name) == 0) {
                    if (mobj::Mobj* mobj = chr::DynamicCast<mobj::Mobj>(&c)) {
                        gfx::models::DefaultObj* parentObj = mobj->m_ModelLoads.m_Model->getObj();
                        if (parentObj->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE) {
                            parentMobj = mobj;
                            hide = parentObj->m_FadeType != gfx::models::DefaultObj::FADE_IN;
                        }
                        goto after_house_check;
                    }
                    break;
                }
            }
            hide = fld::g_Manager->m_ColManager->isContainBoundingBox(parentName.c_str(),
                                                                      math::Vec3(mario->m_Position), 0.0f);
        }
    }
after_house_check:
    if (npc->m_DistErased != hide) {
        s32 type = hide ? gfx::models::DefaultObj::FADE_OUT : gfx::models::DefaultObj::FADE_IN;
        if (parentMobj == nullptr) {
            StartModelFade(npc->m_ModelLoads.m_Model->getObj(), hide, type, 0.12f);
        } else {
            f32 step = 0.0f;
            gfx::ModelFadeComponent* parentFade =
                gfx::FindComponent<gfx::ModelFadeComponent>(parentMobj->m_ModelLoads.m_Model->getObj());
            if (parentFade != nullptr) {
                step = parentFade->m_Length;
            }
            StartModelFade(npc->m_ModelLoads.m_Model->getObj(), hide, type, step);
        }
        npc->m_DistErased = hide;
    }
}

void Npc::update() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::update();
    if (npc::g_Manager->m_HideDisabled) {
        m_DistanceHidden = false;
    } else {
        bool disabled = m_DisableDistanceHide;
        m_DistanceHidden = false;
        if (!disabled && m_DistanceHideLength > 0.0f) {
            // FAKE: the camera keeps its position as three floats.
            const math::Vec3& camPos =
                *reinterpret_cast<const math::Vec3*>(&m_ModelLoads.m_Model->m_Scene->m_Camera->m_View->m_Eye);
            f32 distSq = math::Vec3Static::DistanceSquared(camPos, m_Position);
            if (m_DistanceHideLength * m_DistanceHideLength < distSq) {
                m_DistanceHidden = true;
            }
        }
    }

    UpdateDistErase(this);

    s32 actionType = m_ActionWork.m_ActionType;
    u32 actionFlags = m_ActionFlags;
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    bool free = mario->isFree();
    bool hasTalk = !m_ActionWork.m_Actions[ACTION_TYPE_TALK].m_FuncName.empty();
    chr::Access* access = m_Access;
    if ((m_HitCheckFlags & chr::CHECK_FLG_PLAYER_ACCESS) != 0 && hasTalk && free &&
        (actionFlags & NPC_ACTION_TALK) != 0 &&
        actionType != ACTION_TYPE_REACTION) {
        if (access != nullptr) {
            access->disabledTypes &= ~(1 << ACCESS_TYPE_TALK);
        }
    } else {
        if (access != nullptr) {
            access->disabledTypes |= 1 << ACCESS_TYPE_TALK;
        }
    }
    player::g_Manager->find("mario");
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->update(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate, this);
    }
    m_ActionScripts.releaseEnded(m_ActionRunCtrl);
    m_ActionBusy = m_ActionScripts.isBusy();
    if (m_ReactionCooldown > 0.0f) {
        m_ReactionCooldown -= m_Owner->m_Clock->m_Frames;
    }
    if (!m_StateReady && m_ReservedStateId != NPC_STATE_NUM) {
        if (m_StateMachine->m_Current != nullptr) {
            s32 id = m_StateMachine->m_Current->m_Id;
            if (id != NPC_STATE_DEAD && id != m_ReservedStateId) {
                m_PrevStateId = id;
            }
        }
        m_ReservedStateId = NPC_STATE_NUM;
    }
    m_StateMachine->update();
}

void Npc::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateMove();
    collision::hit::ShapeObj* body = m_HitShape->FindShape(".");
    if (body->m_ShapeKind != collision::hit::SHAPE_KIND_YAOBB) {
        return;
    }
    body->MarkChanged();
    const f32 degToRad = -0.017453292f;
    {
        math::Vec3 pos = m_HitOffsetPos + math::Vec3(0.0f, m_HitHeight * 0.5f, 0.0f);
        f32 angle = m_ModelLoads.m_Model->getCamAngle() * degToRad;
        body->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeTranslation(pos) * math::Mtx43::MakeRotation(math::Vec3(0.0f, angle, 0.0f));
    }
    collision::hit::ShapeObj* hammerHit =
        m_HitShape->FindShape("hammerhit");
    if (hammerHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        hammerHit->MarkChanged();
        math::Vec3 pos = m_HammerHitOffsetPos + math::Vec3(0.0f, m_HammerHitSize.get_y() * 0.5f, 0.0f);
        f32 angle = m_ModelLoads.m_Model->getCamAngle() * degToRad;
        hammerHit->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeTranslation(pos) * math::Mtx43::MakeRotation(math::Vec3(0.0f, angle, 0.0f));
    }
    collision::hit::ShapeObj* access = m_HitShape->FindShape("access");
    if (!access->m_Active) {
        return;
    }
    if (access->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        access->MarkChanged();
        math::Vec3 pos = m_AccessOffsetPos + math::Vec3(0.0f, m_AccessSize.get_y() * 0.5f, 0.0f);
        f32 angle = m_ModelLoads.m_Model->getCamAngle() * degToRad;
        access->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeTranslation(pos) * math::Mtx43::MakeRotation(math::Vec3(0.0f, angle, 0.0f));
    } else if (access->m_ShapeKind == collision::hit::SHAPE_KIND_ELLIPSE) {
        access->MarkChanged();
        math::Vec3 pos = m_AccessOffsetPos;
        f32 angle = m_ModelLoads.m_Model->getCamAngle() * degToRad;
        access->GetShape<collision::shape::Ellipse>().matrix =
            math::Mtx43::MakeTranslation(pos) * math::Mtx43::MakeRotation(math::Vec3(0.0f, angle, 0.0f));
    }
}

/** Whether the map lies between two points; the line goes through the faces with an attribute of `mask`. */
static inline bool CheckMapLine(const math::Vec3& from, const math::Vec3& to, u64 mask) {
    CollisionSegment segment;
    segment.m_Start = from;
    segment.m_End = to;
    CollisionResult result;
    return g_CollisionScene->checkSegment(&result, segment, nullptr, mask);
}

/** Adds where the NPC is to its trace, unless it has hardly moved since the last point. */
static inline void RecordTracePoint(std::vector<math::Vec3>& points, const math::Vec3& position) {
    bool isFirst = points.empty();
    math::Vec3 pos = position;
    if (isFirst) {
        points.push_back(math::Vec3(pos));
    } else if (math::Vec3Static::DistanceSquared(points.back(), pos) >= 1e-5f) {
        points.push_back(math::Vec3(pos));
    }
}

/** The colour of the debug lines. */
static inline void SetDrawColor(const nn::util::Color4f& color) {
    // FAKE: the style declares its colour as a math::Vec4; copied as the SDK's colour it goes over in two words.
    reinterpret_cast<nn::util::Color4f&>(dbg::g_DrawManager->m_Style->m_Color) = color;
}

/** How bright an area is drawn, from 0 to 2 by where the NPC stands (above 1 it goes back down). */
static inline f32 AreaBlink(const math::Vec3& pos) {
    return static_cast<f32>(static_cast<s32>(fabsf(pos.get_x() + pos.get_y() + pos.get_z())) % 100) / 50.0f;
}

void Npc::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }
    s32 actionType = m_ActionWork.m_ActionType;
    u32 actionFlags = m_ActionFlags;
    bool free = fld::g_Manager->m_PlayerManager->find("mario")->isFree();
    bool hasTalk = !m_ActionWork.m_Actions[ACTION_TYPE_TALK].m_FuncName.empty();
    chr::Access* access = m_Access;
    if ((m_HitCheckFlags & chr::CHECK_FLG_PLAYER_ACCESS) != 0 && hasTalk && free &&
        (actionFlags & NPC_ACTION_TALK) != 0 &&
        actionType != ACTION_TYPE_REACTION) {
        if (access != nullptr) {
            access->disabledTypes &= ~(1 << ACCESS_TYPE_TALK);
        }
    } else {
        if (access != nullptr) {
            access->disabledTypes |= 1 << ACCESS_TYPE_TALK;
        }
    }
    if (m_CorrectOverlapPlayer) {
        correctOverlap(player::g_Manager->find("mario"), 0.4f, 1.2f, false, true, true);
    }
    if (m_CorrectOverlapParty) {
        correctOverlapParty(false, 0.8f, 1.2f, false, true, true);
    }
    Chr::updateHit();
    if (m_HitMapDisabled) {
        return;
    }
    m_NoHitMapSide = false;
    player::Player* player = player::g_Manager->find("mario");
    if (m_ViewLineDisabled) {
        m_ViewLine = false;
    } else {
        math::Vec3 from = m_Position + math::Vec3(0.0f, m_HitHeight * 0.75f, 0.0f);
        math::Vec3 to = player->m_Position + math::Vec3(0.0f, player->m_HitHeight * 0.5f, 0.0f);
        f32 viewDistSq = m_View.dist * m_View.dist;
        if (math::Vec3Static::XZ_DistanceSquared(from, to) < viewDistSq) {
            m_ViewLine = CheckMapLine(from, to, COL_FLAG_IGNORE_NPC_MASK);
        } else {
            m_ViewLine = true;
        }
    }
    m_StateMachine->postCollision();
    if (m_TraceRecord && m_ActionScripts.isBusy()) {
        RecordTracePoint(m_TracePoints, m_Position);
    }
    if (m_GrassInfluence && !m_IsEnemy && !isHidden()) {
        auto* manager = gfx::g_Manager;
        f32 radius = m_HitWidth;
        math::Vec3 pos;
        gfx::CopyInfluencerPos(pos, m_Position);
        auto* renderer = manager->m_GobjManager->m_Manager->m_Renderer;
        if (gfx::GrassDrawObj* grass = renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(AsFloat3(pos), radius * 0.5f, 1);
        }
    }
    if (!m_DrawDebugArea) {
        return;
    }
    {
        math::Mtx43 mtx = math::Mtx43::Identity();
        mtx.set_axis_w(m_FirstPos);
        mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(m_FirstDir), 0.0f));
    }
    dbg::g_DrawManager->m_Style->m_Enabled = true;
    dbg::g_DrawManager->m_Style->m_Segments = 5;
    SetDrawColor(nn::util::Color4f::ConstantWhite);
    if (m_Dispos.npcId != nullptr) {
        math::Vec3 pos = m_Position;
        dbg::g_DrawManager->m_Style->m_Mode = 2;
        f32 a = AreaBlink(pos);
        DrawArea(0.0f, a > 1.0f ? 2.0f - a : a, 0.0f, NpcArea(m_ProwlArea));
        dbg::g_DrawManager->m_Style->m_Mode = 1;
        DrawView(NpcView(m_View), this, 1.0f, 1.0f, 0.0f);
        if (m_Dispos.npcId != nullptr) {
            math::Vec3 pos = m_Position;
            // FAKE: keeps the position one value here, instead of three numbers read one by one.
            FAKE_KEEP_VECTOR(pos._v);
            f32 a = AreaBlink(pos);
            dbg::g_DrawManager->m_Style->m_Mode = 2;
            f32 blink = a > 1.0f ? 2.0f - a : a;
            DrawArea(blink, 0.0f, blink, NpcArea(m_TraceArea));
        }
    }
    dbg::g_DrawManager->m_Style->m_Mode = 1;
    player::g_Manager->find("mario");
    SetDrawColor(m_ViewLine ? nn::util::Color4f::ConstantRed : nn::util::Color4f::ConstantBlue);
    if (m_ProwlState.m_Type == PROWL_TYPE_LINE) {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        dbg::g_DrawManager->m_Style->m_Segments = 10;
        dbg::g_DrawManager->m_Style->m_Reserved[0] = 1;
        math::Vec3 prev = m_ProwlState.m_Points[0];
        nn::util::Vector3f screen;
        math::Vec3 point;
        // The corners in turn, then back to the first one.
        s32 index = 0;
        for (s32 i = 0; i < PROWL_POINT_MAX; i++) {
            static_cast<nn::util::Vector3f&>(point) = m_ProwlState.m_Points[index];
            m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), point);
            if (!(prev == point)) {
                SetDrawColor(m_ProwlState.m_Order == index ? nn::util::Color4f::ConstantRed
                                                           : nn::util::Color4f::ConstantGreen);
                prev = point;
            }
            if (++index >= PROWL_POINT_MAX) {
                index = 0;
            }
        }
        static_cast<nn::util::Vector3f&>(point) = m_ProwlState.m_Points[index];
        if (!(prev == point)) {
            SetDrawColor(m_ProwlState.m_Order == index ? nn::util::Color4f::ConstantRed : nn::util::Color4f::ConstantGreen);
        }
    }
    if (!m_TracePoints.empty()) {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        dbg::g_DrawManager->m_Style->m_Segments = 10;
        dbg::g_DrawManager->m_Style->m_Reserved[0] = 1;
        for (const math::Vec3& p : m_TracePoints) {
            static_cast<void>(p);
            static_cast<void>(math::Mtx43::Identity());
        }
    }
}

/** Points `scripts` at the `num` action functions of `owner` and forgets what ran. */
static inline void SetupActionScripts(chr::ActionScripts* scripts, chr::Chr* owner, chr::ScriptFunc* funcs, u32 num) {
    scripts->m_Owner.assign(owner);
    scripts->m_Funcs = funcs;
    scripts->m_Num = num;
    scripts->m_Last = nullptr;
    scripts->m_LastType = 0;
    scripts->m_Stopped.reset();
    scripts->m_Current.reset();
    funcs[0].m_Context.reset();
    funcs[0].m_Started = false;
    for (u32 i = 1; i < scripts->m_Num; i++) {
        scripts->m_Funcs[i].m_Context.reset();
        scripts->m_Funcs[i].m_Started = false;
    }
    for (u32 i = 0; i < 16; i++) {
        scripts->m_RunWords[i] = 0;
    }
}

/**
 * Sets `func` to the map script's function `funcName`, if the placement names one. The handle is taken by value.
 */
static inline void SetDisposFunc(chr::ScriptFunc* func, const char* category, const char* funcName,
                                 as::ScriptHandle script) {
    func->set(category, funcName, script, true, true, nullptr);
}

/** Sets the action functions the map script gives the npc. */
static inline void SetDisposFuncs(Npc* npc) {
    as::ScriptHandle script = npc->m_Gmap != nullptr
                                  ? npc->m_Gmap->m_ScriptRes.getAs<res::ResScript>()->getScript()
                                  : as::ScriptHandle();
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_INIT], "npc_init",
                  npc->m_Dispos.funcInit, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_MAIN], "npc_main",
                  npc->m_Dispos.funcMain, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_ENTRY], "npc_entry",
                  npc->m_Dispos.funcEntry, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_REACTION], "npc_action",
                  npc->m_Dispos.funcAction, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_ESCAPED], "npc_escaped",
                  npc->m_Dispos.funcEscape, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_EXIT], "npc_exit",
                  npc->m_Dispos.funcExit, as::ScriptHandle(script.get()));
    SetDisposFunc(&npc->m_ActionWork.m_Actions[ACTION_TYPE_TALK], "npc_talk",
                  npc->m_Dispos.funcTalk, as::ScriptHandle(script.get()));
    if (npc->m_Dispos.funcTalk != nullptr) {
        s32 type;
        if (npc->m_Access == nullptr || (type = npc->m_Access->balloonType) == 0) {
            type = ACTION_BALLOON_TYPE_TALK;
        }
        npc->setAccessBalloonType(type, 0);
    }
}

/** The script function of `category`: "<prefix>::<category>", or the category alone. */
static inline as::string GetActionFuncName(const char* prefix, const char* category) {
    return prefix != nullptr ? as::string(as::string(prefix) + "::" + category) : as::string(category);
}

/** SetScriptFunc with `name` by reference. */
static inline void CallSetScriptFunc(chr::ScriptFunc* func, as::string& name, const char* funcName,
                                     const char* defaultFuncName, as::ScriptHandle script) {
    SetScriptFunc(func, name, funcName, defaultFuncName, script);
}

/** Looks for the npc's own function of each action type in its script. */
// FAKE: Handle::lookup() instead of get(), which has one more cast; with it the handle table's address is read twice.
static inline void SetActionFuncs(Npc* npc) {
    as::ScriptHandle script = npc->m_Script.getAs<res::ResScript>()->getScript();
    for (s32 i = 0; i < ACTION_TYPE_COUNT; i++) {
        as::string funcName = GetActionFuncName(npc->m_Data->scriptPrefix, s_ActionTypeNames[i].category);
        CallSetScriptFunc(&npc->m_ActionWork.m_Actions[i], npc->m_ActionWork.m_ActionNames[i], funcName.c_str(),
                          s_ActionTypeNames[i].suffix, as::ScriptHandle(script.lookup()));
    }
}

/** Names the npc. */
static inline void SetName(Npc* npc, const char* name) {
    std::strcpy(npc->m_Name, name);
}

/** The unit's object as a paper model, or null. */
static inline gfx::models::PeraChara* CastPeraChara(base::ModelUnit* unit) {
    const std::type_info& type = GetTypeInfo(unit);
    bool isPera = type == typeid(gfx::models::PeraChara);
    gfx::models::PeraChara* pera = static_cast<gfx::models::PeraChara*>(unit->obj);
    return isPera ? pera : nullptr;
}

void Npc::entry(const EntryData* data) {
    const DisposNpc* dispos = data->dispos;
    m_AttributeFlags |= 1 << 6 | 1 << 7;  // Unknown: what these two bits are
    SetName(this, data->name);
    m_Data = const_cast<NpcData*>(data::FindNpcData(dispos->npcId));
    const data::ModelSet* modelData = data::FindModelNpc(m_Data->model);
    if (std::strcmp(m_Data->model, "チビヨッシー") == 0 || std::strcmp(m_Data->model, "T_チビヨッシー") == 0) {
        s32 fileCount = static_cast<s32>(modelData->m_FileCount);
        if (fileCount >= 1) {
            u8 color = pouch::g_PouchData->party[pouch::PARTY_YOSHI].color;
            const char* const* yoshi = player::g_YoshiModels[color];
            for (s32 i = 0; i < fileCount; i++) {
                const data::ModelFile& file = modelData->m_Files[i];
                if (std::strncmp(file.m_Name, "YOSB", 4) == 0) {
                    if (std::strstr(file.m_Name, "_Back") != nullptr) {
                        const_cast<data::ModelFile&>(file).m_Name = yoshi[1];
                    } else if (std::strstr(file.m_Name, "_Dot") != nullptr) {
                        const_cast<data::ModelFile&>(file).m_Name = yoshi[2];
                    } else {
                        const_cast<data::ModelFile&>(file).m_Name = yoshi[0];
                    }
                }
            }
        }
    }

    std::memcpy(&m_Dispos, dispos, sizeof(DisposNpc));
    m_DisposStrings[0] = '\0';
    m_DisposStringPos = m_DisposStrings;
    auto copyDisposStr = [this](const char* src) -> const char* {
        if (src == nullptr) {
            return nullptr;
        }
        char* start = m_DisposStringPos;
        char c = *src;
        if (c != '\0') {
            const char* p = src + 1;
            do {
                *m_DisposStringPos++ = c;
                c = *p++;
            } while (c != '\0');
        }
        *m_DisposStringPos++ = '\0';
        return start;
    };
    m_Dispos.dataName = copyDisposStr(dispos->dataName);
    m_Dispos.name = copyDisposStr(dispos->name);
    m_Dispos.npcId = copyDisposStr(dispos->npcId);
    m_Dispos.btlSetId = copyDisposStr(dispos->btlSetId);
    m_Dispos.funcInit = copyDisposStr(dispos->funcInit);
    m_Dispos.funcEntry = copyDisposStr(dispos->funcEntry);
    m_Dispos.funcMain = copyDisposStr(dispos->funcMain);
    m_Dispos.funcTalk = copyDisposStr(dispos->funcTalk);
    m_Dispos.funcAction = copyDisposStr(dispos->funcAction);
    m_Dispos.funcExit = copyDisposStr(dispos->funcExit);
    m_Dispos.funcEscape = copyDisposStr(dispos->funcEscape);

    if (dispos->btlSetId != nullptr) {
        m_BattleSetId = dispos->btlSetId;
        const char* btlSetId = m_BattleSetId.c_str();
        if (btlSetId != nullptr) {
            if (btlSetId[0] == '/') {
                selectBattleSet();
            } else {
                fs::ElfFile* file =
                    btl::data::g_DisposRes.get() != nullptr ? btl::data::g_DisposRes.getAs<res::ResElf>()->m_File : nullptr;
                const btl::data::BattleGroupData* group =
                    static_cast<const btl::data::BattleGroupData*>(
                        file->getSymbol("wld::btl::data::btlgrp_tbl"));
                for (; group->name != nullptr; group++) {
                    if (std::strcmp(group->name, btlSetId) == 0) {
                        setBattleGroup(group);
                        break;
                    }
                }
            }
        }
    } else {
        m_BattleSetId = "";
        selectBattleSet();
    }

    const char* trigger = dispos->soundTrigger != nullptr ? dispos->soundTrigger : m_Data->soundTrigger;
    if (trigger != nullptr) {
        m_SoundTrigger = snd::CreateSoundTrigger(trigger);
    }
    const char* action = dispos->soundAction != nullptr ? dispos->soundAction : m_Data->soundAction;
    if (action != nullptr) {
        m_SoundAction = snd::CreateSoundAction(action);
    }
    if (dispos->houseId != nullptr) {
        setHouseId(dispos->houseId);
    }
    if (dispos->helpLabel != nullptr) {
        setHelpLabel(dispos->helpLabel);
    }

    m_HitShapeKind = collision::hit::SHAPE_KIND_AABB;
    m_HitObject = GetHitObject(g_Wld->m_ShapeObjManager->m_Ctrls[collision::hit::SHAPE_KIND_AABB]);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();

    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetGroupMarked(collision::hit::SHAPE_GROUP_NPC);
        }
        hitShape->m_Group = collision::hit::SHAPE_GROUP_NPC;
    }

    u32 mask = m_Dispos.traceHitOff ? NPC_COLLIDE_MASK_TRACE : NPC_COLLIDE_MASK;
    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetCollideMask(mask);
        }
        hitShape->m_CollideMask = mask;
    }

    m_Weight = static_cast<f32>(modelData->m_Weight);
    m_HitCorrect = modelData->m_HitCorrect;
    f32 hitWidth = modelData->m_HitWidth;
    f32 hitHeight = modelData->m_HitHeight;
    f32 hitDepth = modelData->m_HitDepth;
    m_HitHeight = hitHeight;
    m_HitWidth = hitWidth;
    m_HitDepth = hitDepth;
    refreshHitShape();
    const bool noHit = hitWidth * hitHeight == 0.0f;
    m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (noHit ? chr::STATUS_NO_HIT_SIZE : 0u);

    m_HitOffsetPos = math::Vec3(modelData->m_HitOffset.x, modelData->m_HitOffset.y, modelData->m_HitOffset.z);
    m_HitShapeKind = modelData->m_HitShapeKind;
    m_HitObject = GetHitObject(
        m_HitShapeKind != collision::hit::SHAPE_KIND_NONE ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                                                          : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();

    m_RenderWidth = modelData->m_RenderWidth;
    m_RenderHeight = modelData->m_RenderHeight;
    m_RenderDepth = modelData->m_RenderDepth;
    refreshHitShape();

    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        hitShape->m_Name = std::string_view(data->name);
    }

    if (!modelData->m_HasAccess) {
        collision::object::ObjRoot* root = m_HitShape;
        if (root->m_Shapes.RemoveShape("access")) {
            root->m_Changed = true;
        }
    } else {
        const chr::AccessShape* access = GetAccessShape(modelData);
        if (static_cast<u8>(modelData->m_AccessType) == 0) {
            chr::AccessShape accessShape;
            f32 size = m_HitWidth < m_HitDepth ? m_HitDepth : m_HitWidth;
            f32 r = size > 0.0f ? size + 1.5f : 0.0f;
            accessShape.size[0] = r;
            accessShape.size[1] = m_HitHeight;
            accessShape.size[2] = r;
            accessShape.offset[0] = m_HitOffsetPos.get_x();
            accessShape.offset[1] = m_HitOffsetPos.get_y();
            accessShape.offset[2] = m_HitOffsetPos.get_z();
            setupAccessShape(accessShape, false);
        } else {
            setupAccessShape(*access, false);
        }
    }

    if (modelData->m_HasHammerHit) {
        setSeparateHammerHit(true);
        setHammerHitSize(math::Vec3(modelData->m_HammerHitSize.x, modelData->m_HammerHitSize.y,
                                    modelData->m_HammerHitSize.z));
        setHammerHitOffsetPos(math::Vec3(modelData->m_HammerHitOffset.x, modelData->m_HammerHitOffset.y,
                                         modelData->m_HammerHitOffset.z));
    } else {
        f32 hammerMargin = collision::dbg::g_DebugFlag.m_HammerHitMargin;
        setSeparateHammerHit(true);
        math::Vec3 baseSize(modelData->m_HitWidth, modelData->m_HitHeight, modelData->m_HitDepth);
        setHammerHitSize(baseSize + math::Vec3(1.0f, 0.0f, 1.0f) * hammerMargin);
        setHammerHitOffsetPos(math::Vec3(modelData->m_HitOffset.x, modelData->m_HitOffset.y,
                                         modelData->m_HitOffset.z));
        if (collision::dbg::g_DebugFlag.m_EnemyHammerCollide && dispos->enemy) {
            collision::hit::ShapeObj* hh = m_HitShape->FindShape("hammerhit");
            if (hh->m_Active) {
                u32 mask = hh->m_CollideMask | collision::hit::SHAPE_GROUP_HAMMER_DAMAGE;
                if (hh->m_Owner != nullptr) {
                    hh->m_Owner->m_Dirty = true;
                }
                hh->m_CollideMask = mask;
            }
        }
    }

    if (data->forceInvisible) {
        m_Dispos.invisible = true;
    }
    if (m_GroundInfo == nullptr) {
        chr::GroundInfo* groundInfo = new chr::GroundInfo();
        std::memset(groundInfo, 0, sizeof(chr::GroundInfo));
        m_GroundInfo = groundInfo;
    }
    if (m_HitObj != nullptr) {
        delete m_HitObj;
        m_HitObj = nullptr;
    }
    setupHitObj();
    m_HitObjMode = 2;

    if (data->forcePos) {
        setPos(data->pos.x, data->pos.y, data->pos.z);
    } else {
        setPos(dispos->pos.x, dispos->pos.y, dispos->pos.z);
    }
    f32 dir = !data->forceDir ? dispos->rot : data->dir;
    m_Dir = dir;
    m_FirstDir = dir;
    m_FirstPos = math::Vec3(dispos->pos.x, dispos->pos.y, dispos->pos.z);
    m_FirstDir = dispos->rot;
    m_SetPosPrev = m_SetPos;
    m_SetPos = m_Position;
    if (m_HitObj != nullptr) {
        m_HitObj->setPos(m_Position);
    }
    if (m_GroundInfo != nullptr) {
        m_GroundInfo->isResolved = false;
    }
    applyDir(true, false);

    m_ActionWork.m_AdditionalEntry = data->fromDispos;
    m_Position = math::Vec3(data->forcePos ? data->pos.x : dispos->pos.x, data->forcePos ? data->pos.y : dispos->pos.y,
                            data->forcePos ? data->pos.z : dispos->pos.z);
    m_Rot = math::Vec3(0.0f, data->forceDir ? data->dir : dispos->rot, 0.0f);
    s32 prowlStep = m_ProwlState.m_Step;
    NpcArea area = m_Dispos.prowlArea;

    m_WalkMoveSpeed = m_Data->walkSpeed > 0.0f ? m_Data->walkSpeed : 0.065f;
    m_ChaseMoveSpeed = m_Data->chaseSpeed > 0.0f ? m_Data->chaseSpeed : 0.2f;
    m_View.angle = *(m_Dispos.viewAngle != 0.0f ? &m_Dispos.viewAngle : &m_Data->viewAngle);
    m_View.dist = *(m_Dispos.viewDist != 0.0f ? &m_Dispos.viewDist : &m_Data->viewDist);
    m_View.top = *(m_Dispos.viewTop != 0.0f ? &m_Dispos.viewTop : &m_Data->viewTop);
    m_View.bottom = *(m_Dispos.viewBottom != 0.0f ? &m_Dispos.viewBottom : &m_Data->viewBottom);

    m_ProwlState.m_Type = m_Dispos.prowlType;
    m_TraceArea.center.x = m_Dispos.traceArea.center.x;
    m_TraceArea.center.y = m_Dispos.traceArea.center.y;
    m_TraceArea.center.z = m_Dispos.traceArea.center.z;
    m_TraceArea.size.x = m_Dispos.traceArea.size.x;
    m_TraceArea.size.y = m_Dispos.traceArea.size.y;
    m_TraceArea.size.z = m_Dispos.traceArea.size.z;
    m_TraceArea.rot = m_Dispos.traceArea.rot;
    m_ProwlArea = area;

    {
        math::Mtx43 rot = math::Mtx43::Identity();
        rot.SetRotate(math::Vec3(
            0.0f, static_cast<f32>(prowlStep) * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180),
            0.0f));
        math::Vec3 center(area.center.x, area.center.y, area.center.z);
        m_ProwlState.m_Points[0] = center + rot.TransformNormal(math::Vec3(-area.size.x, 0.0f, -area.size.z));
        m_ProwlState.m_Points[1] = center + rot.TransformNormal(math::Vec3(area.size.x, 0.0f, -area.size.z));
        m_ProwlState.m_Points[2] = center + rot.TransformNormal(math::Vec3(area.size.x, 0.0f, area.size.z));
        m_ProwlState.m_Points[3] = center + rot.TransformNormal(math::Vec3(-area.size.x, 0.0f, area.size.z));
    }

    m_ViewLineDisabled = dispos->viewLineDisabled;

    if (m_Data->landingSE != nullptr) {
        std::strcpy(m_LandingSELabel, m_Data->landingSE);
    }
    if (m_Data->jumpSE != nullptr) {
        std::strcpy(m_JumpSELabel, m_Data->jumpSE);
    }
    if (m_Data->hammerEffect != nullptr) {
        std::strcpy(m_HammerEffectLabel, m_Data->hammerEffect);
    }
    std::strcpy(m_LandingEffectLabel,
                m_Data->landingEffect != nullptr ? m_Data->landingEffect : "NPC_FLD_Landing");
    if (m_Data->inSELabel != nullptr) {
        m_InSELabel = m_Data->inSELabel;
    }
    if (m_Data->outSELabel != nullptr) {
        m_OutSELabel = m_Data->outSELabel;
    }
    if (m_Data->loopSELabel != nullptr) {
        m_LoopSELabel = m_Data->loopSELabel;
    }
    if (m_Data->inEffectLabel != nullptr) {
        m_InEffectLabel = m_Data->inEffectLabel;
    }
    if (m_Data->outEffectLabel != nullptr) {
        m_OutEffectLabel = m_Data->outEffectLabel;
    }
    if (m_Data->loopEffectLabel != nullptr) {
        m_LoopEffectLabel = m_Data->loopEffectLabel;
    }
    if (m_Data->loopStopEffectLabel != nullptr) {
        m_LoopStopEffectLabel = m_Data->loopStopEffectLabel;
    }
    if (m_Data->hammerSE != nullptr) {
        std::strcpy(m_HammerSELabel, m_Data->hammerSE);
    }
    m_MainLoopEffect = true;
    if (m_Data->stampSE != nullptr) {
        m_StumpSE = m_Data->stampSE;
    }
    m_Gmap = static_cast<gmap::Gmap*>(data->script);
    bool enemy = dispos->enemy;
    m_DeleteOnEscaped = true;
    m_ScreenCull = false;
    m_IsEnemy = enemy;
    if ((dispos->mapCheck & MAP_CHECK_LOWER) != 0) {
        m_MapCheckFlags |= MAP_CHECK_LOWER;
    } else if (dispos->enemy) {
        m_MapCheckFlags = MAP_CHECK_LOWER;
    }
    if ((dispos->mapCheck & MAP_CHECK_SIDE) != 0) {
        m_MapCheckFlags |= MAP_CHECK_SIDE;
    }
    if ((dispos->mapCheck & MAP_CHECK_UPPER) != 0) {
        m_MapCheckFlags |= MAP_CHECK_UPPER;
    }
    setupHitObj();

    if (m_IsEnemy) {
        m_ReactionFlags |= collision::hit::HIT_PLACE_FLAG_HEAD | collision::hit::HIT_PLACE_FLAG_FRONT |
                           collision::hit::HIT_PLACE_FLAG_BACK | collision::hit::HIT_PLACE_FLAG_STAMP |
                           collision::hit::HIT_PLACE_FLAG_HAMMER | collision::hit::HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE |
                           collision::hit::HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE | collision::hit::HIT_PLACE_FLAG_HAMMER_KAITEN |
                           collision::hit::HIT_PLACE_FLAG_HIPATTACK | collision::hit::HIT_PLACE_FLAG_KOURAHIT |
                           collision::hit::HIT_PLACE_FLAG_BLASTHIT |
                           0x30;  // two places without a HIT_PLACE_* name
        m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_BODY | chr::CHECK_FLG_PLAYER_JUMP | chr::CHECK_FLG_HAMMER |
                           chr::CHECK_FLG_SOFT_ENCOUNT | chr::CHECK_FLG_PLAYER_JUMP_ADVANTAGE;
        m_ActionFlags |= NPC_ACTION_SEARCH;
        m_ActionRunCtrl = ACTION_RUN_CTRL_ENEMY;
        if (m_Data->stampTolerance) {
            m_ActionFlags |= NPC_ACTION_STAMP_TOLERANCE;
        }
        if (m_Data->hammerTolerance) {
            m_ActionFlags |= NPC_ACTION_HAMMER_TOLERANCE;
        }
    } else {
        m_ReactionFlags |= collision::hit::HIT_PLACE_FLAG_HAMMER | collision::hit::HIT_PLACE_FLAG_KOOPABREATH |
                           collision::hit::HIT_PLACE_FLAG_KOURAHIT | collision::hit::HIT_PLACE_FLAG_BLASTHIT;
        m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_BODY | chr::CHECK_FLG_PLAYER_ACCESS | chr::CHECK_FLG_HAMMER;
        m_ActionRunCtrl = ACTION_RUN_CTRL_NPC;
        m_ActionFlags |= NPC_ACTION_TALK;
    }
    m_SystemFlag = sys::SYSTEM_FLAG_MENU;
    reserved_22b8 = m_Data->reserved_50;
    reserved_22bc = m_Data->reserved_54;
    m_Floating = m_Data->floating;

    if (m_Data->texture != nullptr) {
        if (static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) {
            m_ModelLoads.setup(modelData, true, m_Data->texture, false,
                               chr::ModelFilter());
        } else {
            m_ModelLoads.setup(modelData, true, nullptr, false,
                               chr::ModelFilter());
        }
    } else {
        m_ModelLoads.setup(modelData, true, nullptr, false,
                           chr::ModelFilter());
    }

    s32 noLight = modelData->m_Files->m_Kind == 0 ? 1 : 0;
    std::string objName(m_Name);
    if (m_Dispos.npcId != nullptr && std::strcmp(m_Dispos.name, objName.c_str()) != 0) {
        objName = std::string(m_Dispos.name);
    }
    m_ModelLoads.m_ModelKind = noLight;
    const char* objNameStr = objName.c_str();
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), objNameStr, noLight);

    if (m_Data->texture != nullptr && static_cast<u32>(m_Direction.m_PeraType - 1) >= 4) {
        m_ModelLoads.m_Model->getObj()->replaceTexture("Main_Albedo", m_Data->texture);
    }

    if (modelData->m_Files->m_Kind == 0) {
        if (m_Data->fixPera) {
            m_Direction.setPeraType(chr::PeraType_Normal);
        } else {
            if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && m_ModelLoads.hasBackModel()) {
                m_Direction.setPeraType(chr::PeraType_HaveBackModel);
            } else {
                m_Direction.setPeraType(chr::PeraType_Normal);
            }
            m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
            m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
        }
    } else if (modelData->m_Files->m_Kind == 1) {
        m_Direction.setPeraType(chr::PeraType_3D);
    }

    {
        char scriptPath[0x80] = {};
        std::sprintf(scriptPath, "contents:/script/wld/fld/npc/%s.bin", m_Data->script);
        if (!fs::g_Manager->exists(scriptPath)) {
            std::strcpy(scriptPath, "contents:/script/wld/fld/npc/npc_default.bin");
        }
        m_Script = res::g_ResManager->loadNow<res::ResScript>(scriptPath);

        SetActionFuncs(this);
    }

    SetupActionScripts(&m_ActionScripts, this, m_ActionWork.m_Actions, ACTION_TYPE_COUNT);
    SetDisposFuncs(this);

    if (data->defeated) {
        // FAKE: the record's address is formed as a number, so that it is worked out again here and not kept
        // from the copy above.
        reinterpret_cast<DisposNpc*>(reinterpret_cast<uintptr_t>(this) + offsetof(Npc, m_Dispos))
            ->setDefeat(true);
    }
    changeState(NPC_STATE_DISPOS_PREPARE, true);
    if (dispos->invisible || data->forceInvisible || data->defeated) {
        hide();
        m_HitShape->m_Enabled = false;
        setCheckToHitMap(false);
    }
    m_DistanceHideLength = dispos->distanceHideLength;
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }

    if (changeAnime("静止", 0, 0.0f, false, false) != 2) {
        f32 endFrame = 0.0f;
        if (gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            if (anim->m_FrameCtrl != nullptr) {
                endFrame = anim->m_FrameCtrl->m_EndFrame;
            }
        }
        std::uniform_int_distribution<s32> dist(0, static_cast<s32>(endFrame) / 2);
        f32 frame = static_cast<f32>(dist(math::g_RandomEngine));
        m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }

    base::Model* model;
    for (s32 i = 0;; i++) {
        s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
        model = static_cast<base::Model*>(m_ModelLoads.m_Model.HandleBase::get());
        if (i >= count) {
            break;
        }
        model->m_CurrentObj = i;
        base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                    ? nullptr
                                    : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
        if (unit != nullptr) {
            unit->obj->m_CastOmniShadow = true;
        }
    }
    model->m_CurrentObj = 0;

    if (static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) {
        for (s32 i = 0;; i++) {
            s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
            model = static_cast<base::Model*>(m_ModelLoads.m_Model.HandleBase::get());
            if (i >= count) {
                break;
            }
            model->m_CurrentObj = i;
            base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                        ? nullptr
                                        : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
            if (unit != nullptr) {
                gfx::models::PeraChara* pera = CastPeraChara(unit);
                for (size_t j = 0; j < static_cast<u16>(pera->m_G3dModel.GetShapeCount()); j++) {
                    pera->m_Shapes[j]->m_UsesSceneShader = false;
                }
                CastPeraChara(unit)->enablePeraShadow(false);
            }
        }
        model->m_CurrentObj = 0;
        chr::SetupAfterReflection(this, "npc", 3, 0x80, 10);
    }

    if (m_Dispos.useCameraFade) {
        m_ModelLoads.m_Model->getCurrentObj()->getComponent<gfx::ModelFadeComponent>();
        m_CameraFadeNear = m_Dispos.cameraFadeNear;
        if (m_Dispos.distEraseParent != nullptr) {
            m_DistEraseParent = m_Dispos.distEraseParent;
        }
    }

    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "bom") == 0) {
        m_BomBreath = true;
    }
    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "end") == 0) {
        chr::SetupMapTextures(this);
    }
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "mri_01") == 0) {
        chr::SetupMapTextures(this);
    }
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "tou_07") == 0) {
        m_GrassInfluence = true;
    }

    updateAttached();
    m_UpdateEnabled = true;
}

/** Finds `id` in the battle group table and applies it; a "/" id picks one of the listed sets. */
static void ApplyBattleGroup(Npc* npc, const char* id) {
    // The file is taken through the handle's test so that the lookup is not assumed to have one.
    fs::ElfFile* file =
        btl::data::g_DisposRes.get() != nullptr ? btl::data::g_DisposRes.getAs<res::ResElf>()->m_File : nullptr;
    const btl::data::BattleGroupData* group =
        static_cast<const btl::data::BattleGroupData*>(file->getSymbol("wld::btl::data::btlgrp_tbl"));
    while (group->name != nullptr) {
        if (std::strcmp(group->name, id) == 0) {
            npc->setBattleGroup(group);
            return;
        }
        group++;
    }
}

void Npc::selectBattleSet() {
    m_BattleSetData.clear();
    const char* flagName = m_Dispos.battleSetFlag;
    bool flag = flagName != nullptr ? pouch::g_Switch->getGswf(flagName) : false;

    s32 count = 0;
    std::string names[10];
    s32 weights[10];

    // A local class and not a lambda: the lambdas of Npc::access are numbered from $_1.
    struct AddCandidate {
        bool flag;
        std::string* names;
        s32* weights;
        s32& count;
        void operator()(const char* name, const s32& weight, bool cond) const {
            // FAKE: branch hints for this test.
            if (__builtin_expect_with_probability(name != nullptr, 1, 0.6) && __builtin_expect(weight >= 1, 1) &&
                (flag ? cond : !cond)) {
                names[count] = name;
                weights[count] = weight;
                count++;
            }
        }
    } addCandidate = {flag, names, weights, count};
    if (m_Dispos.battleSetName0 != nullptr && m_Dispos.battleSetWeight0 >= 1 && (flag ? m_Dispos.battleSetCond0 : !m_Dispos.battleSetCond0)) {
        names[0] = m_Dispos.battleSetName0;
        weights[0] = m_Dispos.battleSetWeight0;
        count = 1;
    }
    addCandidate(m_Dispos.battleSetName1, m_Dispos.battleSetWeight1, m_Dispos.battleSetCond1);
    addCandidate(m_Dispos.battleSetName2, m_Dispos.battleSetWeight2, m_Dispos.battleSetCond2);
    addCandidate(m_Dispos.battleSetName3, m_Dispos.battleSetWeight3, m_Dispos.battleSetCond3);
    addCandidate(m_Dispos.battleSetName4, m_Dispos.battleSetWeight4, m_Dispos.battleSetCond4);

    if (count == 0) {
        return;
    }
    s32 total = 0;
    for (s32 i = 0; i < count; i++) {
        total += weights[i];
    }
    std::uniform_int_distribution<s32> dist(0, total - 1);
    s32 r = dist(math::g_RandomEngine);
    s32 acc = 0;
    for (s32 idx = 0; idx < count; idx++) {
        acc += weights[idx];
        if (r < acc) {
            m_BattleSetId = names[idx].c_str();
            const char* id = names[idx].c_str();
            if (id == nullptr) {
                return;
            }
            if (id[0] == '/') {
                selectBattleSet();
                return;
            }
            ApplyBattleGroup(this, id);
            return;
        }
    }
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::setBattleSetId(std::string battleSetId) {
    m_BattleSetId = battleSetId;
    const char* id = m_BattleSetId.c_str();
    if (id == nullptr) {
        return;
    }
    if (id[0] == '/') {
        selectBattleSet();
        return;
    }
    ApplyBattleGroup(this, id);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::setBattleSetIdDirect(std::string battleSetId) {
    // The same as setBattleSetId.
    m_BattleSetId = battleSetId;
    const char* id = m_BattleSetId.c_str();
    if (id == nullptr) {
        return;
    }
    if (id[0] == '/') {
        selectBattleSet();
        return;
    }
    ApplyBattleGroup(this, id);
}

namespace {

/** The table `name` of the items an enemy may hold, or null. */
inline const btl::data::BtlUnitItemList* FindUnitItemList(const char* name) {
    if (name == nullptr || btl::data::g_UnitItemListTable.m_Sorted == nullptr) {
        return nullptr;
    }
    auto* found = btl::data::g_UnitItemListTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0));
    return found != nullptr ? (*found)->m_Data : nullptr;
}

/** The battle data of the unit `name`. It must be there. */
inline const btl::data::UNITFIXDATA* FindUnitFixData(const char* name) {
    return (*btl::data::g_UnitFixDataTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0)))->m_Data;
}

/** The battle data of the unit `name`, which must exist. */
inline const btl::data::UNITDATA* FindUnitData(const char* name) {
    return (*btl::data::g_UnitDataTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0)))->m_Data;
}

/** Draws one entry of an item table by weight. */
inline const char* PickUnitItem(const btl::data::BtlUnitItemList* entry, s32 totalWeight) {
    s32 roll = Irand(totalWeight);
    while ((roll -= entry->weight) >= 0) {
        entry++;
    }
    return entry->itemName;
}

}  // namespace

void Npc::setBattleGroup(const btl::data::BattleGroupData* group) {
    m_BattleSetData.clear();
    if (group == nullptr || group->name == nullptr) {
        return;
    }
    std::strcpy(m_BattleSetData.m_Name, group->name);
    const char* setupName = group->setupName;
    fs::ElfFile* file =
        btl::data::g_DisposRes.get() != nullptr ? btl::data::g_DisposRes.getAs<res::ResElf>()->m_File : nullptr;
    // An entry of the battle set-ups: its name, the audience's setting and ranges.
    struct BattleSetupData {
        const char* name;
        const char* audienceSetting;
        s32 ranges[14][2];
    };
    const BattleSetupData* setup =
        static_cast<const BattleSetupData*>(file->getSymbol("wld::btl::data::btlsetup_tbl"));
    while (std::strcmp(setup->name, setupName) != 0) {
        setup++;
    }
    m_BattleSetData.m_AudienceMode = btl::data::GetAudienceSetting(setup->audienceSetting);
    if (static_cast<u32>(m_BattleSetData.m_AudienceMode - 1) > 1) {
        s32* kindNums = &m_BattleSetData.m_AudienceMode + 1;
// Kept (possibly original): the loop is unrolled.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 14; i++) {
            s32 minVal = setup->ranges[i][0];
            s32 maxVal = setup->ranges[i][1];
            kindNums[i] = static_cast<s8>(minVal + Irand(maxVal - minVal + 1));
        }
    }
    m_BattleSetData.m_Flags = group->flags;
    m_BattleSetData.m_SetItem0 = group->setItem;
    m_BattleSetData.m_SetItem1 = "ITEM_NULL";
    m_BattleSetData.m_SetWork = 0;
    m_BattleSetData.m_Bgm = group->bgm;
    // FAKE: the battle set declares the group and the attack data of the stage under names of its own.
    m_BattleSetData.m_Group = reinterpret_cast<const btl::BattleSetGroup*>(group);
    m_BattleSetData.m_BgSetAttack =
        reinterpret_cast<const btl::BgSetAttackData*>(btl::data::GetBattleStageData(group->stageName));

    const btl::data::BattleGroupData* storedGroup =
        reinterpret_cast<const btl::data::BattleGroupData*>(m_BattleSetData.m_Group);
    if (storedGroup == nullptr) {
        m_BattleCoinBase = 0;
        return;
    }
    {
        // Gives the units their items in a random order.
        s32 unitNum = storedGroup->unitNum;
        const btl::data::BattleGroupData::Unit* units = storedGroup->units;
        std::vector<const btl::data::BattleGroupData::Unit*> shuffledUnits;
        std::vector<s32> indices;
        shuffledUnits.resize(unitNum);
        indices.resize(unitNum);
        for (s32 i = 0; i < unitNum; i++, units++) {
            shuffledUnits[i] = units;
            indices[i] = i;
        }
        for (s32 i = 0; i < 100; i++) {
            s32 a = Irand(unitNum);
            s32 b = Irand(unitNum);
            const btl::data::BattleGroupData::Unit* unit = shuffledUnits[a];
            shuffledUnits[a] = shuffledUnits[b];
            shuffledUnits[b] = unit;
            s32 index = indices[a];
            indices[a] = indices[b];
            indices[b] = index;
        }

        s32 consecutiveItems = 0;
        for (s32 i = 0; i < unitNum; i++) {
            const btl::data::BattleGroupData::Unit* unit = shuffledUnits[i];
            const btl::data::BtlUnitItemList* itemList = FindUnitItemList(unit->itemTable);
            if (itemList == nullptr) {
                continue;
            }
            s32 totalWeight = 0;
            for (const btl::data::BtlUnitItemList* entry = itemList;
                 entry->weight > 0 || entry->itemName != nullptr; entry++) {
                totalWeight += entry->weight;
            }
            if (totalWeight <= 0) {
                continue;
            }
            const char* itemName;
            if (consecutiveItems <= 0) {
                itemName = PickUnitItem(itemList, totalWeight);
                if (std::strcmp(itemName, "ITEM_NULL") == 0) {
                    consecutiveItems = 0;
                    goto drawn;
                }
            } else {
                // The unit before got an item: draws a second time if this one would too.
                itemName = PickUnitItem(itemList, totalWeight);
                if (std::strcmp(itemName, "ITEM_NULL") == 0) {
                    consecutiveItems = 0;
                    goto drawn;
                }
                itemName = PickUnitItem(itemList, totalWeight);
                if (std::strcmp(itemName, "ITEM_NULL") == 0) {
                    consecutiveItems = 0;
                    goto drawn;
                }
            }
            consecutiveItems++;
        drawn:
            m_BattleSetData.m_PossessionItem[indices[i]] = itemName;
            // FAKE: the pointer to the unit's item list is kept as a word.
            m_BattleSetData.m_PartyWork[indices[i]] = reinterpret_cast<u64>(FindUnitItemList(unit->itemTable));
        }
    }

    m_BattleCoinBase = 0;
    if (m_BattleSetData.m_Group != nullptr) {
        m_BattleCoinBase =
            FindUnitData(FindUnitFixData(m_BattleSetData.m_Group->m_Units[0].m_Kind)->m_BasicParam)->m_CoinBase;
        if (m_BattleSetData.m_Group != nullptr) {
            m_FirstStrikeLevel =
                FindUnitData(FindUnitFixData(m_BattleSetData.m_Group->m_Units[0].m_Kind)->m_BasicParam)
                    ->m_FirstStrikeLevel;
        }
    }
}

/** Puts the NPC under the control of an event; its running action is paused or stopped, or goes on (EVENT_STATE_*). */
void Npc::beginEvent(s32 eventStateType) {
    if (isState(NPC_STATE_EVENT)) {
        return;
    }
    if (m_EventStateType != EVENT_STATE_NONE) {
        return;
    }
    m_EventStateType = eventStateType;
    m_StateMachine->m_Current->m_Locked = false;
    changeState(NPC_STATE_EVENT, false);
    if (eventStateType == EVENT_STATE_PAUSE) {
        // Pauses the main action.
        as::Context* context = m_ActionScripts.m_Current.get();
        if (context != nullptr) {
            // FAKE: the handle's test written out with its pointer compared as a number, so that the count below is
            // raised through the table's pointer and not through `context`.
            u32 index = context->m_HandleIndex;
            if (index != as::HandlePtr::INVALID_INDEX &&
                *reinterpret_cast<const u64*>(&as::g_HandleTable[index].ptr) == reinterpret_cast<u64>(context)) {
                as::Context* current = static_cast<as::Context*>(as::g_HandleTable[index].ptr);
                if (context->m_State == as::Context::STATE_RUNNING) {
                    current->m_PauseCount++;
                }
            }
        }
    } else if (eventStateType == EVENT_STATE_STOP) {
        // Stops the main action.
        as::Context* context = m_ActionScripts.m_Current.get();
        // FAKE: keeps get()'s result one value that is tested for null on its own.
        FAKE_VALUE(context);
        if (context != nullptr) {
            u32 index = context->m_HandleIndex;
            if (index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == context) {
                as::ContextHandle handle;
                handle.m_Index = index;
                handle.m_Ptr = context;
                handle.m_Serial = as::g_HandleTable[index].serial;
                if (context->m_State == as::Context::STATE_RUNNING) {
                    as::g_Manager->stopContext(handle, true);
                }
            }
        }
    }
}

/** Ends the event: back to the state before it (EVENT_STATE_PAUSE), and the main script goes on. */
void Npc::endEvent() {
    if (m_EventStateType == EVENT_STATE_PAUSE) {
        // Back to the state before the event, and the main action goes on.
        changeState(static_cast<NpcStateId>(m_PrevStateId), false);
        as::Context* context = m_ActionScripts.m_Current.get();
        if (context != nullptr) {
            u32 index = context->m_HandleIndex;
            if (index != as::HandlePtr::INVALID_INDEX) {
                as::Context* current = static_cast<as::Context*>(as::g_HandleTable[index].ptr);
                as::Context* currentKeep = current;
                // FAKE: keeps `currentKeep` apart from `current`.
                FAKE_VALUE(currentKeep);
                if (current == context && context->m_State == as::Context::STATE_RUNNING &&
                    currentKeep->m_PauseCount != 0) {
                    currentKeep->m_PauseCount--;
                }
            }
        }
    } else {
        changeState(NPC_STATE_NORMAL, false);
        // FAKE: the annotation keeps the looked-up pointer a value of its own.
        as::Context* raw = reinterpret_cast<as::Context*>(__builtin_annotation(
            reinterpret_cast<uintptr_t>(m_ActionScripts.m_Current.get()), "fake"));
        if (raw != nullptr) {
            u32 index = raw->m_HandleIndex;
            if (index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == raw) {
                as::ContextHandle handle;
                handle.m_Index = index;
                handle.m_Serial = as::g_HandleTable[index].serial;
                handle.m_Ptr = raw;
                if (raw->m_State == as::Context::STATE_RUNNING) {
                    as::g_Manager->stopContext(handle, true);
                }
            }
        }
    }
    m_EventStateType = EVENT_STATE_NONE;
}

void Npc::stopActionsForTalk() {
    StopAction(m_ActionScripts, ACTION_TYPE_INIT);
    StopAction(m_ActionScripts, ACTION_TYPE_ENTRY);
    StopAction(m_ActionScripts, ACTION_TYPE_REACTION);
    StopAction(m_ActionScripts, ACTION_TYPE_FIND);
    StopAction(m_ActionScripts, ACTION_TYPE_LOST);
}

// FAKE: always_inline, so that it is inlined at every use, as in the game.
static __attribute__((always_inline)) inline as::string RangeActionName(const Npc* npc, const char* suffix) {
    char name[0x100];
    std::sprintf(name, "%s_%s", npc->m_Name, suffix);
    return as::string(name);
}

/** The declaration "void <func>(void)". */
static inline std::string RangeActionDecl(const std::string& func) {
    std::string s = "void " + func + "(void)";
    return std::move(s);
}

/** Runs "<name>_<suffix>" of the range action's owner (m_Gmap) or the NPC's own range action function. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static __attribute__((always_inline)) inline void RunRangeAction(Npc* npc, const char* suffix,
                                                                 const std::string& func) {
    as::ScriptHandle script =
        npc->m_Gmap != nullptr ? npc->m_Gmap->m_ScriptRes.getAs<res::ResScript>()->getScript() : as::ScriptHandle();
    as::string ctxName = RangeActionName(npc, suffix);
    std::string decl = func.empty() ? std::string() : RangeActionDecl(func);
    as::ContextHandle ctx = as::g_Manager->createNamedContext(ctxName.c_str(), script, decl.c_str(),
                                                              0, ACTION_RUN_CTRL_NPC, as::CONTEXT_MAIN_THREAD);
    if (as::Context* context = ctx.get()) {
        context->m_Npc = NpcHandle(npc);
    }
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::runRangeActionEnter() {
    RunRangeAction(this, "rangeaction_enter", m_RangeActionEnterFunc);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::runRangeActionLeave() {
    RunRangeAction(this, "rangeaction_leave", m_RangeActionLeaveFunc);
}

void Npc::getActionPrevInfo(bool* exists, std::string* info) {
    *exists = !m_PrevAnime.empty();
    if (m_PrevAnime.empty()) {
        return;
    }
    char dirText[0x100];
    std::sprintf(dirText, "%.1f", m_PrevDir);
    f32 camDir = 0.0f;
    if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
        gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
        if (camera != nullptr && camera->m_View != nullptr) {
            camDir = -camera->m_View->m_RotDeg.GetY();
        }
    }
    f32 rel = std::fmod(m_PrevDir - camDir + 22.5f, 360.0f);
    rel = std::fmod(rel + 360.0f, 360.0f);
    s32 index = static_cast<s32>((rel + 0.0f) / 45.0f);
    if (static_cast<u32>(index) > 7) {
        index = 8;
    }
    // The direction relative to the camera, in eighths: back, back right, right, front right, front and so on.
    std::string dirNames[9] = {"後", "右後", "右", "右前", "前", "左前", "左", "左後", "？"};
    *info = (!m_PrevMotion.empty() ? (std::string("") + m_PrevMotion + std::string(":")) : std::string("")) +
            m_PrevAnime + std::string("(") + dirText + std::string(":") + dirNames[index] + std::string(")");
}

/** The name of a script function in the namespace `prefix`, if there is one. */
static inline as::string MakeSwitchFuncName(const char* prefix, const char* category) {
    if (prefix == nullptr) {
        return category;
    }
    return as::string(prefix) + "::" + category;
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::resetSwitch(s32 actionType) {
    as::ScriptHandle npcScript = m_Script.getAs<res::ResScript>()->getScript();
    const char* category = s_ActionTypeNames[actionType].category;
    CallSetScriptFunc(&m_ActionWork.m_Actions[actionType], m_ActionWork.m_ActionNames[actionType],
                      MakeSwitchFuncName(m_Data->scriptPrefix, category).c_str(),
                      s_ActionTypeNames[actionType].suffix, as::ScriptHandle(npcScript.get()));
}

/** Npc::setTalkEvent; the balloon for talking shows unless the NPC has one already. */
template <class HandleType>
static inline void SetTalkEvent(Npc* npc, const char* name, as::Script* script) {
    HandleType handle(script);
    npc->m_ActionWork.m_Actions[ACTION_TYPE_TALK].set("npc_talk", name, handle, true, false, nullptr);
    s32 type;
    if (npc->m_Access == nullptr || (type = npc->m_Access->balloonType) == 0) {
        type = ACTION_BALLOON_TYPE_TALK;
    }
    npc->setAccessBalloonType(type, 0);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::setTalkEvent(const char* name, const as::ScriptHandle& script) {
    SetTalkEvent<as::ScriptHandle>(this, name, script.get());
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::switchAll() {
    // The innermost npc_init of a namespace on the running context's call stack.
    asIScriptContext* context = as::Context::running()->m_ScriptContext;
    const char* nameSpace = nullptr;
    for (s32 i = context->GetCallstackSize() - 1; i >= 0; i--) {
        asIScriptFunction* func = context->GetFunction(i);
        if (func->GetReturnTypeId() == 0 && func->GetParamCount() == 0 &&
            strcmp(func->GetName(), "npc_init") == 0 && func->GetNamespace()[0] != '\0') {
            nameSpace = func->GetNamespace();
            break;
        }
    }
    if (nameSpace == nullptr) {
        nameSpace = context->GetFunction(0)->GetNamespace();
    }
    switchAll(nameSpace);
}

/** `object` if it is registered, else null. */
static inline as::HandlePtr* Registered(as::HandlePtr* object) {
    if (object != nullptr) {
        u32 index = object->m_HandleIndex;
        if (index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == object) {
            return object;
        }
    }
    return nullptr;
}

// FAKE: switchAll's handle to its script, made as a handle to the base class, so that the pointer from the table is
// stored without a cast.
class RegisteredScript {
public:
    explicit RegisteredScript(as::Script* script) : m_Handle(Registered(script)) {}
    operator const as::ScriptHandle&() const { return reinterpret_cast<const as::ScriptHandle&>(m_Handle); }

private:
    as::Handle<as::HandlePtr> m_Handle;
};

/**
 * For every action type but init, looks for "void <nameSpace>::<category>(void)" in the running script: a missing one
 * gets its default (switchDefault), a found one is set by type. The main action starts at once if the states are ready,
 * the talk action also sets the balloon.
 */
// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Npc::switchAll(const char* nameSpace) {
    // A namespace given with its "::" is used as it is.
    const char* separator = "::";
    size_t length = strlen(nameSpace);
    if (length > 1 && nameSpace[length - 1] == ':') {
        separator = "";
    }
    as::ScriptHandle script(as::g_Manager->getCurrentContext()->m_Script.get());
    for (s32 type = 0; type < ACTION_TYPE_COUNT; type++) {
        if (type == ACTION_TYPE_INIT) {
            continue;
        }
        char name[256];
        char decl[256];
        sprintf(name, "%s%s%s", nameSpace, separator, s_ActionTypeNames[type].category);
        sprintf(decl, "void %s(void)", name);
        if (as::g_Manager->findFunction(as::GetScriptAtLink(script), decl, nullptr, false) == nullptr) {
            switchDefault(type);
            continue;
        }
        switch (type) {
        case ACTION_TYPE_MAIN: {
            as::ScriptHandle handle(static_cast<as::Script*>(Registered(as::GetScriptAtLink(script))));
            m_ActionWork.m_Actions[ACTION_TYPE_MAIN].m_FuncName = name;
            if (handle.get() != nullptr) {
                m_ActionWork.m_Actions[ACTION_TYPE_MAIN].m_Script = handle;
            }
            if (m_StateReady) {
                m_ActionWork.m_ActionType = ACTION_TYPE_MAIN;
                m_ActionScripts.run(ACTION_TYPE_MAIN, m_ActionRunCtrl);
            }
            break;
        }
        case ACTION_TYPE_REACTION:
            m_ActionWork.m_Actions[ACTION_TYPE_REACTION].set("npc_action", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                             true, false, nullptr);
            break;
        case ACTION_TYPE_FIND:
            m_ActionWork.m_Actions[ACTION_TYPE_FIND].set("npc_find", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                         true, false, nullptr);
            break;
        case ACTION_TYPE_LOST:
            m_ActionWork.m_Actions[ACTION_TYPE_LOST].set("npc_lost", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                         true, false, nullptr);
            break;
        case ACTION_TYPE_RETURN:
            m_ActionWork.m_Actions[ACTION_TYPE_RETURN].set("npc_return", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                           true, false, nullptr);
            break;
        case ACTION_TYPE_ESCAPED:
            m_ActionWork.m_Actions[ACTION_TYPE_ESCAPED].set("npc_escaped", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                            true, false, nullptr);
            break;
        case ACTION_TYPE_EXIT:
            m_ActionWork.m_Actions[ACTION_TYPE_EXIT].set("npc_exit", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                         true, false, nullptr);
            break;
        case ACTION_TYPE_EXIT_BY_STAR:
            m_ActionWork.m_Actions[ACTION_TYPE_EXIT_BY_STAR].set("npc_exit_star", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                                 true, false, nullptr);
            break;
        case ACTION_TYPE_EXIT_BY_FIRST_ATTACK:
            m_ActionWork.m_Actions[ACTION_TYPE_EXIT_BY_FIRST_ATTACK].set("npc_exit_first_attack", name,
                                                                         RegisteredScript(as::GetScriptAtLink(script)), true, false,
                                                                         nullptr);
            break;
        case ACTION_TYPE_EXIT_BY_DASH_ATTACK:
            m_ActionWork.m_Actions[ACTION_TYPE_EXIT_BY_DASH_ATTACK].set("npc_exit_dash_attack", name,
                                                                        RegisteredScript(as::GetScriptAtLink(script)), true, false,
                                                                        nullptr);
            break;
        case ACTION_TYPE_EXIT_BY_GIMMICK:
            m_ActionWork.m_Actions[ACTION_TYPE_EXIT_BY_GIMMICK].set("npc_exit_gimmick", name,
                                                                    RegisteredScript(as::GetScriptAtLink(script)), true, false,
                                                                    nullptr);
            break;
        case ACTION_TYPE_TALK:
            SetTalkEvent<RegisteredScript>(this, name, as::GetScriptAtLink(script));
            break;
        case ACTION_TYPE_ENCOUNT:
            m_ActionWork.m_Actions[ACTION_TYPE_ENCOUNT].set("npc_encount", name, RegisteredScript(as::GetScriptAtLink(script)),
                                                            true, false, nullptr);
            break;
        default:
            switchDefault(type);
            break;
        }
    }
}

void Npc::switchDefault(s32 type) {
    s64 i = type;
    if (type == ACTION_TYPE_TALK) {
        return;
    }
    m_Script.getAs<res::ResScript>();
    const char* suffix = s_ActionTypeNames[i].suffix;
    as::string& actionName = m_ActionWork.m_ActionNames[i];
    chr::ScriptFunc* func = &m_ActionWork.m_Actions[i];
    actionName = suffix;
    const char* name = actionName.c_str();
    func->set(
        suffix, name,
        as::ScriptHandle(
            res::ResHandle(fld::g_Manager->m_NpcDefaultScript.get()).getAs<res::ResScript>()->m_Script.get()),
        true, false, nullptr);
}

/** chr::DynamicCast<T> written out. */
// FAKE: always_inline, so that both casts of Npc::access are inlined, as in the game.
template <class T>
__attribute__((always_inline)) inline T* CastInline(chr::Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getChrType());
    const chr::ChrType* target = T::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
    }
    return static_cast<T*>(chr);
}

namespace {

// Sets of the places a character can be touched at, for Npc::access. The first two of
// collision::hit::HIT_PLACE_FLAG_* after the back have no name.
using namespace collision::hit;
const u64 PLACES_BODY = HIT_PLACE_FLAG_FOOT | HIT_PLACE_FLAG_HEAD | HIT_PLACE_FLAG_FRONT | HIT_PLACE_FLAG_BACK | 0x30;
const u64 PLACES_SIDE = HIT_PLACE_FLAG_FRONT | HIT_PLACE_FLAG_BACK;
// Mario's jumps from above, his spinning hammer and his ground pound.
const u64 PLACES_STRONG_ATTACK = HIT_PLACE_FLAG_STAMP | HIT_PLACE_FLAG_HAMMER | HIT_PLACE_FLAG_HAMMER_KAITEN |
                                 HIT_PLACE_FLAG_HIPATTACK | HIT_PLACE_FLAG_JABARAJUMP_HEAD;
const u64 PLACES_KOOPA_ATTACK =
    HIT_PLACE_FLAG_KOOPABREATH | HIT_PLACE_FLAG_KOOPA2D_BODYHIT | HIT_PLACE_FLAG_KOOPA2D_HEADHIT;
const u64 PLACES_PARTY_ATTACK = HIT_PLACE_FLAG_KOURAHIT | HIT_PLACE_FLAG_BLASTHIT;  // the shell and the explosion
// The touches that count as running into the enemy, for the badge that beats weak enemies by a touch.
const u64 PLACES_TOUCH = PLACES_BODY | HIT_PLACE_FLAG_STAMP | HIT_PLACE_FLAG_KNOCKUP | HIT_PLACE_FLAG_BUTTON |
                         HIT_PLACE_FLAG_BUTTON_FRONT | HIT_PLACE_FLAG_HIPATTACK | HIT_PLACE_FLAG_JABARAJUMP_HEAD;
const u32 PLACES_HAMMER_RANGE = HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE | HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE;

}  // namespace

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) bool Npc::access(u32 flags, Npc* other) {
    player::Player* mario = player::g_Manager->find("mario");
    bool isYoshiRideFall = mario->isYoshiRideFall();
    // What the NPC met at one of the places: Mario himself, an attack, or Yoshi while Mario falls on him.
    const collision::hit::HitInfo* playerHit =
        m_HitShape->m_HitInfos.find([flags](const collision::hit::HitInfo& info) {
            // FAKE: only the low byte of the group is read.
            bool match = info.m_Other != nullptr && info.m_Other->m_Owner != nullptr &&
                         (*reinterpret_cast<const u8*>(&info.m_Other->m_Owner->m_Group) &
                          collision::hit::SHAPE_GROUP_PLAYER) != 0;
            // FAKE: an empty barrier: the place is read after the tests of the owner.
            FAKE_CLOBBER();
            bool hit = ((flags >> info.m_Place) & 1) != 0;
            return hit & match;
        });
    const collision::hit::HitInfo* attackHit =
        m_HitShape->m_HitInfos.find([flags](const collision::hit::HitInfo& info) {
            u32 place = info.m_Place;
            bool match = info.m_Other != nullptr && info.m_Other->m_Group == collision::hit::SHAPE_GROUP_ATTACK;
            bool hit = ((flags >> place) & 1) != 0;
            return hit && match;
        });
    const collision::hit::HitInfo* yoshiHit =
        m_HitShape->m_HitInfos.find([flags, isYoshiRideFall](const collision::hit::HitInfo& info) {
            if (info.m_Other == nullptr) {
                return false;
            }
            u32 place = info.m_Place;
            u32 kind = info.m_Other->m_Group;
            u32 hit = flags & (1u << place);
            if (kind == collision::hit::SHAPE_GROUP_PARTY && hit != 0) {
                return isYoshiRideFall;
            }
            return false;
        });

    if (!m_IsEnemy) {
        if (!mario->canAct()) {
            return false;
        }
    } else {
        if (!mario->isEnableEncount()) {
            return false;
        }
        if (m_ReactionCooldown > 0.0f) {
            return false;
        }
        if (m_IsChild && attackHit != nullptr) {
            return false;
        }
    }

    if ((mario->m_StatusFlags & chr::STATUS_MUTEKI) != 0 && (m_ActionFlags & NPC_ACTION_MUTEKI_FORCE_NOTIFY) == 0) {
        if ((m_ActionFlags & NPC_ACTION_MUTEKI_NO_HIT) != 0) {
            return false;
        }
        if (playerHit == nullptr) {
            if ((attackHit == nullptr || (flags & PLACES_PARTY_ATTACK) == 0) &&
                (yoshiHit == nullptr || (flags & PLACES_BODY) == 0)) {
                if (attackHit == nullptr || (flags & static_cast<u64>(HIT_PLACE_FLAG_WINDHIT)) == 0) {
                    return false;
                }
            }
        } else {
            if ((flags & static_cast<u64>(HIT_PLACE_FLAG_STAMP)) != 0 && (flags & PLACES_SIDE) != 0) {
                return false;
            }
            if (((flags & static_cast<u64>(HIT_PLACE_FLAG_HAMMER)) == 0 ||
                 (m_ActionFlags & NPC_ACTION_HAMMER_TOLERANCE) != 0) &&
                (flags & PLACES_STRONG_ATTACK) == 0 && (flags & PLACES_KOOPA_ATTACK) == 0) {
                return false;
            }
        }
    }

    if (m_IsEnemy && !(m_BattleSetData.m_Flags & NPC_ENCOUNT_NO_FIRST_STRIKE_SKIP) &&
        pouch::g_PouchData->level >= m_FirstStrikeLevel && !m_IsEnemyItem) {
        if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_YATTUKE_TOUCH") == 0) {
            pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_YATTUKE_ATTACK");
        } else if ((playerHit == nullptr || (flags & PLACES_STRONG_ATTACK) == 0) &&
                   (attackHit == nullptr || (flags & PLACES_PARTY_ATTACK) == 0) && (flags & PLACES_TOUCH) != 0) {
            std::vector<chr::ChrHandle> hitChrs = m_HitChrs;
            for (chr::ChrHandle handle : hitChrs) {
                chr::Chr* c = handle.get();
                if (c == nullptr) {
                    continue;
                }
                if (CastInline<player::Player>(c) == nullptr &&
                    (CastInline<party::Party>(c) == nullptr ||
                     (mario->m_Flags->action & (player::ACTION_KOURA_ATTACK | player::ACTION_KOURA_ATTACK_HOLD)) == 0)) {
                    continue;
                }
                m_HitPlaceFlags = flags;
                changeStateExit(EXIT_REASON_DASH_ATTACK);
                return true;
            }
            return false;
        }
    }

    if ((flags & static_cast<u64>(PLACES_HAMMER_RANGE)) != 0) {
        // FAKE: `self` is `this`, written as a value that might be null.
        const Npc* self = __builtin_constant_p(reinterpret_cast<uintptr_t>(this)) ? nullptr : this;
        bool inEntries = false;
        for (const NpcHandle& entry : npc::g_Manager->m_BattleEntries) {
            if (entry.get() == self) {
                inEntries = true;
                break;
            }
        }
        if (!inEntries) {
            flags &= ~PLACES_HAMMER_RANGE;
            if (flags == 0) {
                return false;
            }
        }
    }

    base::State<Npc>* current = m_StateMachine->m_Current;
    if (current != nullptr && current->m_Id == NPC_STATE_REACTION) {
        return false;
    }
    if ((m_ReactionFlags & flags) == 0) {
        return false;
    }
    if (playerHit != nullptr || attackHit != nullptr) {
        changeState(NPC_STATE_REACTION, false);
        if (other != nullptr) {
            npc::g_Manager->m_ReactionNpc = this;
        }
        return true;
    }
    return false;
}

void Npc::pauseMainAction() {
    as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING) {
        main->m_PauseCount++;
    }
}

/** Takes back one pause of the main script. */
void Npc::resumeMainAction() {
    as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING && main->m_PauseCount != 0) {
        main->m_PauseCount--;
    }
}

/** Runs the entry script of an NPC that still waits for it, and marks the entry as over. */
void Npc::forceRunPreEntry() {
    std::string flag = PreEntryFlag(this, "_FIN_FLAG");
    if (!isState(NPC_STATE_ENTRY_WAIT)) {
        return;
    }
    if (pouch::g_Switch->getGswf(flag.c_str())) {
        return;
    }
    pouch::g_Switch->setGswf(flag.c_str(), true);
    changeState(NPC_STATE_ENTRY, false);
    runAction(ACTION_TYPE_ENTRY);
}

/** The point `index` of the way the NPC walks; the index goes round. */
static inline const math::Vec3& ProwlPoint(const Npc* npc, s32 index) {
    while (index < 0) {
        index += PROWL_POINT_MAX;
    }
    while (index >= PROWL_POINT_MAX) {
        index -= PROWL_POINT_MAX;
    }
    return npc->m_ProwlState.m_Points[static_cast<u32>(index)];
}

/** The point `index` of the way in `points`; the index goes round. */
static inline const math::Vec3& ProwlPointIn(const math::Vec3* points, s32 index) {
    while (index < 0) {
        index += PROWL_POINT_MAX;
    }
    while (index >= PROWL_POINT_MAX) {
        index -= PROWL_POINT_MAX;
    }
    return points[static_cast<u32>(index)];
}

void Npc::nextProwlPoint() {
    if (m_ProwlState.m_OrderSet) {
        m_ProwlState.m_OrderSet = false;
        return;
    }
    if (m_ProwlState.m_Type == PROWL_TYPE_LINE) {
        // FAKE: the points are reached through the first one's vector, so that their address is formed once.
        const math::Vec3* points = reinterpret_cast<const math::Vec3*>(&m_ProwlState.m_Points[0]._v);
        math::Vec3 from = ProwlPointIn(points, m_ProwlState.m_Order);
        s32 next = m_ProwlState.m_Order;
        for (s32 i = 0; i < PROWL_POINT_MAX; i++) {
            next += m_ProwlState.m_Step;
            if (next >= PROWL_POINT_MAX) {
                next = 0;
            }
            if (math::Vec3Static::DistanceSquared(from, ProwlPoint(this, next)) > FLT_EPSILON) {
                m_ProwlState.m_Order = next;
                return;
            }
        }
        m_ProwlState.m_Order = next + m_ProwlState.m_Step;
    } else if (m_ProwlState.m_Type == PROWL_TYPE_BACK_AND_FORTH) {
        const float32x4_t& fromv = ProwlPoint(this, m_ProwlState.m_Order)._v;
        s32 step = m_ProwlState.m_Step;
        math::Vec3 from(fromv);
        s32 next = m_ProwlState.m_Order;
        s32 i = 0;
        do {
            next += step;
            if (step > 0) {
                if (next >= PROWL_POINT_MAX) {
                    next = 2;
                    step = -step;
                    m_ProwlState.m_Step = step;
                }
            } else if (step != 0 && next < 0) {
                next = 1;
                step = -step;
                m_ProwlState.m_Step = step;
            }
            if (math::Vec3Static::DistanceSquared(from, ProwlPoint(this, next)) > FLT_EPSILON) {
                m_ProwlState.m_Order = next;
                return;
            }
        } while (++i < PROWL_POINT_MAX);
        m_ProwlState.m_Order = next + step;
    }
}

/**
 * How many bytes of a plain shape are copied into a part: up to the end of its last member. A mesh is moved
 * instead.
 */
template <typename T>
struct ShapeCopySize {
    static const size_t value = sizeof(T);
};
template <>
struct ShapeCopySize<collision::shape::Ellipse> {
    static const size_t value = offsetof(collision::shape::Ellipse, height) + sizeof(f32);
};
template <>
struct ShapeCopySize<user::HammerShape> {
    static const size_t value = offsetof(user::HammerShape, m_PassThrough) + sizeof(bool);
};
template <>
struct ShapeCopySize<user::HammerKaitenShape> {
    static const size_t value = offsetof(user::HammerKaitenShape, m_Level) + sizeof(s32);
};

/** The first part of a shape that goes over in two parts: its position or extent, the ellipse's matrix. */
template <typename T>
struct ShapeHeadSize {
    static const size_t value = sizeof(math::Vec3);
};
template <>
struct ShapeHeadSize<collision::shape::Ellipse> {
    static const size_t value = sizeof(math::Mtx43);
};

/** Copies a shape in its two parts. */
template <typename T>
static inline void CopyShapeParts(void* dst, const void* src) {
    const size_t head = ShapeHeadSize<T>::value;
    std::memcpy(dst, src, head);
    std::memcpy(static_cast<u8*>(dst) + head, static_cast<const u8*>(src) + head, ShapeCopySize<T>::value - head);
}

/** Copies a shape into a part. */
template <typename T>
static inline void PlaceShape(T* dst, T& desc) {
    std::memcpy(static_cast<void*>(dst), &desc, ShapeCopySize<T>::value);
}

/** A map mesh is moved into the part. */
static inline void PlaceShape(collision::SMesh* dst, collision::SMesh& desc) {
    new (dst) collision::SMesh(std::move(desc));
}

/** Adds the part `name` with the shape `desc` to a character's collision, as what a hammer can hit. */
template <typename T>
static inline void AddHammerHitPartImpl(collision::object::ObjRoot* root, std::string_view name, T desc) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
    PlaceShape(&raw->GetShape<T>(), desc);
    raw->m_ShapeKind = collision::hit::ShapeKindOf<T>::value;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name.assign(sv.data(), sv.size());
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT);
    added->m_CollideMask = NPC_HAMMER_HIT_COLLIDE_MASK;
}

template <typename T>
void AddHammerHitPart(const T& src, Npc* const* npc);

// FAKE: the shape and the NPC are each passed in a struct of one pointer, so that both are read before the name
// is.
struct HammerHitOwner {
    Npc* const* m_Npc;
};

template <typename T>
struct HammerHitSrc {
    const T* m_Shape;
};

/** Adds the part "hammerhit" with the shape to the NPC. */
template <typename T>
void AddHammerHitPart(HammerHitSrc<T> src, HammerHitOwner owner) {
    AddHammerHitPartImpl<T>((*owner.m_Npc)->m_HitShape, "hammerhit", *src.m_Shape);
}

/** Adds the part `name` with a map mesh to a character's collision, from the pieces of the mesh's record. */
static inline void AddHammerHitPartSMesh(collision::object::ObjRoot* root, std::string_view name,
                                         std::weak_ptr<collision::mesh::MeshData> data, math::Vec3 offset,
                                         const u8* rad, const u8* ctr) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new (::operator new(sizeof(collision::hit::ShapeObj))) collision::hit::ShapeObj();
    collision::SMesh& mesh = raw->GetShape<collision::SMesh>();
    new (&mesh.data) std::weak_ptr<collision::mesh::MeshData>(std::move(data));
    new (&mesh.m_Offset) math::Vec3(offset);
    std::memcpy(&mesh.m_Radius, rad, 5);
    std::memcpy(static_cast<void*>(&mesh.m_Center), ctr + 0x0f, 0x10);
    raw->m_ShapeKind = collision::hit::ShapeKindOf<collision::SMesh>::value;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::SMesh>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name.assign(sv.data(), sv.size());
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT);
    added->m_CollideMask = NPC_HAMMER_HIT_COLLIDE_MASK;
}
template <>
void AddHammerHitPart<collision::SMesh>(const collision::SMesh& src, Npc* const* npc) {
    collision::object::ObjRoot* root = (*npc)->m_HitShape;
    std::weak_ptr<collision::mesh::MeshData> data(src.data);
    math::Vec3 offset(src.m_Offset);
    alignas(4) u8 rad[5];
    u8 ctr[0x20];
    std::memcpy(rad, &src.m_Radius, 5);
    std::memcpy(ctr + 0x0f, &src.m_Center, 0x10);
    AddHammerHitPartSMesh(root, "hammerhit", std::move(data), offset, rad, ctr);
}
/**
 * Adds the part `name` with the shape in the bytes `desc`. The shape goes from the caller's into those bytes and
 * from there into the new part, each time in two parts (CopyShapeParts).
 */
// FAKE: the copy is held as bytes and the part allocated by a plain call of the global operator new; otherwise the
// copy in between is left out.
template <typename T>
static inline void AddHammerHitPartBytes(collision::object::ObjRoot* root, std::string_view name, const u8* desc) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new (::operator new(sizeof(collision::hit::ShapeObj))) collision::hit::ShapeObj();
    CopyShapeParts<T>(&raw->GetShape<T>(), desc);
    raw->m_ShapeKind = collision::hit::ShapeKindOf<T>::value;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name.assign(sv.data(), sv.size());
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT);
    added->m_CollideMask = NPC_HAMMER_HIT_COLLIDE_MASK;
}
template <>
void AddHammerHitPart<user::HammerKaitenShape>(const user::HammerKaitenShape& src, Npc* const* npc) {
    collision::object::ObjRoot* root = (*npc)->m_HitShape;
    alignas(16) u8 desc[0x30];
    CopyShapeParts<user::HammerKaitenShape>(desc, &src);
    AddHammerHitPartBytes<user::HammerKaitenShape>(root, "hammerhit", desc);
}
template <>
void AddHammerHitPart<user::HammerShape>(HammerHitSrc<user::HammerShape> src, HammerHitOwner owner) {
    collision::object::ObjRoot* root = (*owner.m_Npc)->m_HitShape;
    alignas(16) u8 desc[0x30];
    CopyShapeParts<user::HammerShape>(desc, src.m_Shape);
    AddHammerHitPartBytes<user::HammerShape>(root, "hammerhit", desc);
}
template <>
void AddHammerHitPart<collision::shape::YAOBB>(const collision::shape::YAOBB& src, Npc* const* npc) {
    alignas(16) u8 desc[sizeof(collision::shape::YAOBB)];
    CopyShapeParts<collision::shape::YAOBB>(desc, &src);
    AddHammerHitPartBytes<collision::shape::YAOBB>((*npc)->m_HitShape, "hammerhit", desc);
}
template <>
void AddHammerHitPart<collision::shape::OBB>(const collision::shape::OBB& src, Npc* const* npc) {
    alignas(16) u8 desc[sizeof(collision::shape::OBB)];
    CopyShapeParts<collision::shape::OBB>(desc, &src);
    AddHammerHitPartBytes<collision::shape::OBB>((*npc)->m_HitShape, "hammerhit", desc);
}
template <>
void AddHammerHitPart<collision::shape::Ellipse>(const collision::shape::Ellipse& src, Npc* const* npc) {
    alignas(16) u8 desc[sizeof(collision::shape::Ellipse)];
    CopyShapeParts<collision::shape::Ellipse>(desc, &src);
    AddHammerHitPartBytes<collision::shape::Ellipse>((*npc)->m_HitShape, "hammerhit", desc);
}

void Npc::setSeparateHammerHit(bool enable) {
    // Adds a copy of the shape given as the part "hammerhit", by the shape's kind.
    // FAKE: the entries take the shape by its own type, or both arguments as one-pointer structs (HammerHitSrc).
    typedef void (*AddPartFunc)(const void*, Npc* const*);
    static const AddPartFunc s_AddHammerHitParts[] = {
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(const collision::SMesh&, Npc* const*)>(AddHammerHitPart<collision::SMesh>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<collision::shape::Segment>, HammerHitOwner)>(AddHammerHitPart<collision::shape::Segment>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<collision::shape::Sphere>, HammerHitOwner)>(AddHammerHitPart<collision::shape::Sphere>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<collision::shape::AABB>, HammerHitOwner)>(AddHammerHitPart<collision::shape::AABB>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<collision::shape::AACylinder>, HammerHitOwner)>(AddHammerHitPart<collision::shape::AACylinder>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(const collision::shape::YAOBB&, Npc* const*)>(AddHammerHitPart<collision::shape::YAOBB>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(const collision::shape::OBB&, Npc* const*)>(AddHammerHitPart<collision::shape::OBB>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(const collision::shape::Ellipse&, Npc* const*)>(AddHammerHitPart<collision::shape::Ellipse>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<collision::shape::Point>, HammerHitOwner)>(AddHammerHitPart<collision::shape::Point>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(HammerHitSrc<user::HammerShape>, HammerHitOwner)>(AddHammerHitPart<user::HammerShape>)),
        reinterpret_cast<AddPartFunc>(
            static_cast<void (*)(const user::HammerKaitenShape&, Npc* const*)>(AddHammerHitPart<user::HammerKaitenShape>)),
    };
    if (!m_SeparateHammerHit && enable) {
        collision::object::ObjRoot* root = m_HitShape;
        collision::hit::ShapeObj* shape = root->FindShape(".");
        Npc* self = this;
        const AddPartFunc* table = s_AddHammerHitParts;
        const void* s = shape->m_Shape;
        table[shape->m_ShapeKind](s, &self);
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_Group = collision::hit::SHAPE_GROUP_NPC_BODY;
        u32 mask = m_Dispos.traceHitOff ? NPC_BODY_COLLIDE_MASK_TRACE : NPC_BODY_COLLIDE_MASK;
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_CollideMask = mask;
    } else if (m_SeparateHammerHit && !enable) {
        collision::hit::ShapeObj* shape = m_HitShape->FindShape(".");
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_Group = collision::hit::SHAPE_GROUP_NPC;
        u32 mask = m_Dispos.traceHitOff ? NPC_COLLIDE_MASK_TRACE : NPC_COLLIDE_MASK;
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_CollideMask = mask;
        collision::object::ObjRoot* root = m_HitShape;
        if (root->m_Shapes.RemoveShape("hammerhit")) {
            root->m_Changed = true;
        }
    }
    m_SeparateHammerHit = enable;
}

void Npc::setHitSize(const math::Vec3& size) {
    Chr::setHitSize(size);
    setHammerHitSize(size + math::Vec3(1.0f, 0.0f, 1.0f) * collision::dbg::g_DebugFlag.m_HammerHitMargin);
}

void Npc::addChild(Npc* child) {
    child->m_Parent = this;
    child->m_IsChild = true;
    m_Children.push_back(child);
}

void Npc::removeChild(Npc* child) {
    std::vector<Npc*>::iterator it = std::remove(m_Children.begin(), m_Children.end(), child);
    if (it == m_Children.end()) {
        return;
    }
    m_Children.erase(it, m_Children.end());
    m_Children.shrink_to_fit();
    child->m_Parent = nullptr;
}

}  // namespace npc
}  // namespace fld
}  // namespace wld
