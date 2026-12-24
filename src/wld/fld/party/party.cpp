// The field's partners (wld::fld::party::Party) and their manager (wld::fld::party::Manager).

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <numeric>
#include <string>
#include <string_view>
#include <typeinfo>

#include "fake.h"
#include "as/manager.h"
#include "as/string.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "dbg/draw_manager.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_reflection_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/pera_chara.h"
#include "math/angle.h"
#include "nn/util/util_Color.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/hud.h"
#include "wld/cam/manager.h"
#include "wld/chr/color.h"
#include "wld/chr/manager.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/script_func.h"
#include "wld/chr/slit_model_ctrl.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "wld/fld/party/party.h"
#include "wld/fld/party/trace.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

/** Whether `script` has a function `name` without arguments and result. */
static bool HasVoidFunction(as::ScriptHandle script, const char* name);
/** Fills `func` with the first of the functions `altName` and `defaultName` that `script` has. */
static void SetScriptFunc(wld::chr::ScriptFunc* func, const char* name, const char* altName, const char* defaultName,
                          as::ScriptHandle script);

namespace wld {
namespace fld {
namespace party {

// FAKE: getPartyList() from another unit (party/manager.cpp), for Party::updateMove.
std::list<Party*> GetPartyListCopy(const Manager* manager);

// FAKE: func->m_Context.reset() from another unit (party/manager.cpp), for Party::init.
void ResetFuncAtLink(chr::ScriptFunc* func);

std::list<Party*> Manager::getPartyList() const {
    return m_PartyList;
}

void Party::onUpdateBegin() {}

/** The character's steps while the partner is updated. */
void Party::updateModel() {
    if (m_UpdateEnabled) {
        Chr::updateModel();
    }
}

/** Shows the partner; it can't be touched while Mario rides Yoshi. */
void Party::show() {
    m_Visible = true;
    if (player::GetMario()->isYoshiRide()) {
        return;
    }
    m_HitShape->m_Enabled = true;
    setCheckToHitMap(true);
}

/** Hides the partner. */
void Party::hide() {
    m_Visible = false;
    if (player::GetMario()->isYoshiRide()) {
        return;
    }
    m_HitShape->m_Enabled = false;
    setCheckToHitMap(false);
}

/** The landing's smoke and sound, which a partner in the 8-bit look does not make. */
void Party::playLanding(bool checkGround) {
    if (!(m_StyleFlags & chr::STYLE_DOT)) {
        Chr::playLanding(checkGround);
    }
}

/** Whether the partner counts as standing on the ground: always in the Init and Stay states, else by the floor. */
bool Party::isGrounded() {
    base::State<Party>* current = m_StateManager->m_Current;
    if (current != nullptr && (current->m_Id == STATE_INIT || current->m_Id == STATE_STAY)) {
        return true;
    }
    return Chr::isGrounded();
}

math::Vec3 Party::getPos() {
    return player::GetMario()->getPos();
}

/** The partner's voice. */
void* Party::getKeyControl() {
    return const_cast<char*>(m_Data->voiceSE);
}

/** Turns all tests against the map on or off. */
void Party::setCheckToHitMap(bool enable) {
    setCheckToHitMapUpper(enable);
    setCheckToHitMapLower(enable);
    setCheckToHitMapSide(enable);
}

void Party::setCheckToHitMapUpper(bool enable) {
    m_CheckToHitMapUpper = enable;
}

void Party::setCheckToHitMapLower(bool enable) {
    m_CheckToHitMapLower = enable;
}

void Party::setCheckToHitMapSide(bool enable) {
    m_CheckToHitMapSide = enable;
}

bool Party::isCheckToHitMapUpper() {
    return m_CheckToHitMapUpper;
}

bool Party::isCheckToHitMapLower() {
    return m_CheckToHitMapLower;
}

bool Party::isCheckToHitMapSide() {
    return m_CheckToHitMapSide;
}

/** Whether the partner turns into paper right now. */
bool Party::isBeginSlitMode() {
    State* state = m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_BEGIN_SLIT_MODE;
}

/** Whether the partner turns back from paper right now. */
bool Party::isEndSlitMode() {
    State* state = m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_END_SLIT_MODE;
}

/** Whether the partner is in Paper Mode, and not changing. */
bool Party::isSlitMode() {
    if (!(m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        return false;
    }
    return !isBeginSlitMode() && !isEndSlitMode();
}

void Party::switchAction(std::string funcName) {
    char decl[0x80];
    sprintf(decl, "void %s(string)", funcName.c_str());
    m_ActionDecls[ACTION_HAMMER_HIT] = std::string(decl);
}

void Party::stop(bool waitGround, bool noMove, std::string stopName) {
    if (m_StopNames.empty()) {
        m_StopRequest.m_Request = true;
        m_StopWaitGround.m_Request = waitGround;
        m_StopNoMove = noMove;
        m_StopTime = 0;
    }
    m_StopNames.emplace_back(stopName);
}

/** The name of the context that runs function `func` of the partner called `name`. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline as::string ActionContextName(const char* name, const char* func) {
    char buf[256];
    sprintf(buf, "%s_%s", name, func);
    return as::string(buf);
}

/** The loaded script called `name`, or an empty handle. */
// FAKE: the body of as::Manager::findScript, written out for runAction.
static inline as::ScriptHandle FindScript(as::Manager* manager, const char* name) {
    if (name != nullptr && name[0] != '\0') {
        manager->m_ScriptMutex.Lock();
        for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                manager->m_ScriptMutex.Unlock();
                return as::ScriptHandle(script);
            }
        }
        manager->m_ScriptMutex.Unlock();
    }
    return as::ScriptHandle();
}

/** Stops the running context named `name`, if a script of that name is loaded. */
static inline void StopNamedContext(const char* name) {
    if (FindScript(as::g_Manager, name).get() != nullptr) {
        as::Manager* manager = as::g_Manager;
        as::ContextHandle running = manager->findContext(name);
        if (running.get() != nullptr) {
            manager->stopContext(running, true);
        }
    }
}

as::ContextHandle Party::runAction(const char* decl) {
    as::Context* action = m_ActionContext.get();
    if (action != nullptr && action->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_ActionContext, true);
    }
    m_ActionContext.reset();
    char name[256];
    sprintf(name, "%s_action", m_Name);
    StopNamedContext(name);
    m_Action.m_Current = true;
    as::ScriptHandle mapScript =
        gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    if (as::g_Manager->findFunction(m_Script, decl) != nullptr) {
        m_ActionContext = as::g_Manager->createNamedContext(name, m_Script, decl,
                                                            0, RUN_CTRL_PARTY, as::CONTEXT_MAIN_THREAD);
    } else if (as::g_Manager->findFunction(m_ScriptRes.getAs<res::ResScript>()->getScript(), decl) !=
               nullptr) {
        m_ActionContext = as::g_Manager->createNamedContext(
            name, m_ScriptRes.getAs<res::ResScript>()->getScript(), decl, 0, RUN_CTRL_PARTY, as::CONTEXT_MAIN_THREAD);
    } else if (as::g_Manager->findFunction(mapScript, decl) != nullptr) {
        m_ActionContext = as::g_Manager->createNamedContext(name, mapScript, decl,
                                                            0, RUN_CTRL_PARTY, as::CONTEXT_MAIN_THREAD);
    }
    return as::ContextHandle(m_ActionContext.get());
}

void Party::callParty() {
    if (m_Data->script == nullptr) {
        return;
    }
    resetAction(false);
    std::string decl;
    decl = "void " + std::string(m_Data->scriptNamespace) + "::" + "call_party(void)";
    as::string name = ActionContextName(m_Name, "command");
    if (as::g_Manager->findFunction(m_EventFuncs[1].m_Script, decl.c_str()) != nullptr) {
        m_Command =
            as::g_Manager->createNamedContext(name.c_str(), m_EventFuncs[1].m_Script, decl.c_str(), 0, RUN_CTRL_PARTY,
                                              as::CONTEXT_MAIN_THREAD);
        if (m_Command.get() != nullptr) {
            as::g_Manager->executeContext(m_Command);
        }
    }
}

void Party::cancelAction() {
    if (m_Data->script == nullptr) {
        return;
    }
    if (m_Command.get() != nullptr) {
        as::g_Manager->stopContext(m_Command, true);
    }
    if (m_CancelAction.get() != nullptr) {
        return;
    }
    std::string decl;
    decl = "void " + std::string(m_Data->scriptNamespace) + "::" + "cancel_action(void)";
    as::string name = ActionContextName(m_Name, "cancel_action");
    if (as::g_Manager->findFunction(m_EventFuncs[2].m_Script, decl.c_str()) != nullptr) {
        m_CancelAction =
            as::g_Manager->createNamedContext(name.c_str(), m_EventFuncs[2].m_Script, decl.c_str(), 0, RUN_CTRL_PARTY,
                                              as::CONTEXT_MAIN_THREAD);
        if (m_CancelAction.get() != nullptr) {
            as::g_Manager->executeContext(m_CancelAction);
        }
    }
}

void Party::startStayEvent() {
    if (m_Data->script == nullptr) {
        return;
    }
    as::Context* event = m_StayEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    std::string decl;
    decl = "void " + std::string(m_Data->scriptNamespace) + "::" + "stay_event(void)";
    as::string name = ActionContextName(m_Name, "stay_event");
    if (as::g_Manager->findFunction(m_EventFuncs[3].m_Script, decl.c_str()) != nullptr) {
        m_StayEvent =
            as::g_Manager->createNamedContext(name.c_str(), m_EventFuncs[3].m_Script, decl.c_str(), 0,
                                              RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    }
}

/** Stops the ability's script and runs the one that cleans up after it. */
void Party::forceCancelAction() {
    if (m_Data->script == nullptr) {
        return;
    }
    if (m_Command.get() != nullptr) {
        as::g_Manager->stopContext(m_Command, true);
    }
    if (m_CancelAction.get() != nullptr) {
        as::g_Manager->stopContext(m_CancelAction, true);
    }
    std::string decl;
    decl = "void " + std::string(m_Data->scriptNamespace) + "::" + "force_cancel_action(void)";
    as::string name = ActionContextName(m_Name, "force_cancel_action");
    if (as::g_Manager->findFunction(m_EventFuncs[2].m_Script, decl.c_str()) != nullptr) {
        m_CancelAction =
            as::g_Manager->createNamedContext(name.c_str(), m_EventFuncs[2].m_Script, decl.c_str(), 0, RUN_CTRL_PARTY,
                                              as::CONTEXT_MAIN_THREAD);
        if (m_CancelAction.get() != nullptr) {
            as::g_Manager->executeContext(m_CancelAction);
        }
    }
}

#define RUN_DAMAGE_EVENT(nameFormat, utilDecl, func, preAction, setup)                                        \
    if (m_DamageEventStarted) {                                                                               \
        return;                                                                                               \
    }                                                                                                         \
    m_DamageEventStarted = true;                                                                              \
    preAction;                                                                                                \
    forceCancelAction();                                                                                      \
    if (m_Data->script != nullptr && m_SubCommand.get() != nullptr) {                                         \
        as::g_Manager->stopContext(m_SubCommand, true);                                                       \
    }                                                                                                         \
    if (m_PartyMemberType < pouch::PARTY_COUNT) {                                                             \
        player::Player* mario = player::GetMario();                                                           \
        as::Context* event = mario->m_PartyEvent.get();                                                       \
        if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {                               \
            as::g_Manager->stopContext(mario->m_PartyEvent, true);                                            \
            mario->m_PartyEvent.reset();                                                                      \
        }                                                                                                     \
    }                                                                                                         \
    char name[256];                                                                                           \
    sprintf(name, nameFormat, m_Name);                                                                        \
    std::string decl;                                                                                         \
    const char* ns = m_Data->scriptNamespace;                                                                 \
    if (ns == nullptr) {                                                                                      \
        decl = utilDecl;                                                                                      \
    } else {                                                                                                  \
        decl = "void " + std::string(ns) + "::" + func;                                                       \
    }                                                                                                         \
    if (m_Script.get() != nullptr && as::g_Manager->findFunction(m_Script, decl.c_str()) != nullptr) {        \
        m_DamageEvent = as::g_Manager->createNamedContext(name, m_Script, decl.c_str(), 0,                    \
                                                          RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);       \
    } else if (m_ScriptRes.get() != nullptr &&                                                                \
               as::g_Manager->findFunction(m_ScriptRes.getAs<res::ResScript>()->getScript(), decl.c_str()) != \
                   nullptr) {                                                                                 \
        m_DamageEvent = as::g_Manager->createNamedContext(                                                    \
            name, m_ScriptRes.getAs<res::ResScript>()->getScript(), decl.c_str(), 0, RUN_CTRL_FIELD_ENV,      \
            as::CONTEXT_MAIN_THREAD);                                                                         \
    } else if (as::g_Manager->findFunction(                                                                   \
                   res::ResHandle(fld::g_Manager->m_ScriptRes.get()).getAs<res::ResScript>()->getScript(),    \
                   decl.c_str()) != nullptr) {                                                                \
        m_DamageEvent = as::g_Manager->createNamedContext(                                                    \
            name, res::ResHandle(fld::g_Manager->m_ScriptRes.get()).getAs<res::ResScript>()->getScript(),     \
            decl.c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);                                    \
    }                                                                                                         \
    if (as::Context* context = m_DamageEvent.get()) {                                                         \
        context->m_Party = PartyHandle(this);                                                                 \
        setup;                                                                                                \
        as::g_Manager->executeContext(m_DamageEvent);                                                         \
    }

/** The partner touched spikes: runs its damage event. */
void Party::damageToge() {
    RUN_DAMAGE_EVENT("%s_damageToge", "void party::util::damage_toge(void)", "damage_toge(void)", {}, {});
}

/** The partner fell into deep water: runs its damage event. */
void Party::damageWaterDeep() {
    RUN_DAMAGE_EVENT("%s_damageWaterDeep", "void party::util::damage_water_deep(void)", "damage_water_deep(void)", {},
                     {});
}

void Party::damageKnockBack(f32 dir) {
    RUN_DAMAGE_EVENT("%s_damageKnockBack", "void party::util::damage_knockback(float dir)",
                     "damage_knockback(float dir)", {},
                     { m_DamageEvent.get()->m_ScriptContext->SetArgFloat(0, dir); });
}

/** The partner was hit from the side: runs its damage event. */
void Party::damageYoko() {
    RUN_DAMAGE_EVENT("%s_damageYoko", "void party::util::damage_yoko(void)", "damage_yoko(void)", {}, {});
}

/** The partner touched spikes: runs its damage event, which brings it back to `returnPos`. */
void Party::damageToge(const math::Vec3& returnPos) {
    RUN_DAMAGE_EVENT("%s_damageToge", "void party::util::damage_toge(float x, float y, float z)",
                     "damage_toge(float x, float y, float z)", {}, {
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(0, returnPos.get_x());
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(1, returnPos.get_y());
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(2, returnPos.get_z());
                     });
}

/** The partner got an electric shock: runs its damage event. One that is away comes out first. */
void Party::damageElectric() {
    RUN_DAMAGE_EVENT(
        "%s_damageElectric", "void party::util::damage_electric(void)", "damage_electric(void)",
        {
            if (!isVisible() && m_PartyMemberType < pouch::PARTY_COUNT) {
                player::GetMario()->startPartyHelloImmediate();
            }
        },
        {});
}

/**
 * The partner got an electric shock: runs its damage event with two places to come back to. One that is
 * away comes out first.
 */
void Party::damageElectric(const math::Vec3& returnPos0, const math::Vec3& returnPos1) {
    RUN_DAMAGE_EVENT(
        "%s_damageElectric",
        "void party::util::damage_electric(float x0, float y0, float z0, float x1, float y1, float z1)",
        "damage_electric(float x0, float y0, float z0, float x1, float y1, float z1)",
        {
            if (!isVisible() && m_PartyMemberType < pouch::PARTY_COUNT) {
                player::GetMario()->startPartyHelloImmediate();
            }
        },
        {
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(0, returnPos0.get_x());
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(1, returnPos0.get_y());
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(2, returnPos0.get_z());
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(3, returnPos1.get_x());
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(4, returnPos1.get_y());
            m_DamageEvent.get()->m_ScriptContext->SetArgFloat(5, returnPos1.get_z());
        });
}

/** The partner burns itself: runs its damage event. */
void Party::damageFire() {
    RUN_DAMAGE_EVENT("%s_damageFire", "void party::util::damage_fire(void)", "damage_fire(void)", {}, {});
}

#undef RUN_DAMAGE_EVENT

/** Whether the partner faces left; only in Paper Mode, else false. */
bool Party::isModeDirLeft() {
    if (isSlitMode() || isBeginSlitMode() || isEndSlitMode()) {
        return m_Direction.isLeft();
    }
    return false;
}

bool Party::canBeCalled() {
    bool running = player::Player::isRunning(m_Command);
    if (player::Player::isRunning(m_CancelAction)) {
        running = true;
    }
    return !((player::GetMario()->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) != 0 ||
             running);
}

// The attributes of the faces a partner passes through (getCollisionMask), beside COL_FLAG_IGNORE_*: a SOLID one
// stops the partner in that state only, a THROUGH one lets it pass in that state only.
static const u64 ATTRIBUTE_CLOUD_SOLID = 1ULL << 38;
static const u64 ATTRIBUTE_CLOUD_THROUGH = 1ULL << 32;
static const u64 ATTRIBUTE_SLIT_SOLID = 1ULL << 8;
static const u64 ATTRIBUTE_SLIT_THROUGH = 1ULL << 50;

// Koops while his shell is out, and while it is held out before it comes back.
static const u64 KOOPS_HOLD_COLLISION_MASK =
    (COL_FLAG_IGNORE_PARTY_MASK & ~COL_FLAG_IGNORE_KAKURE) | ATTRIBUTE_KOURA_THROUGH;
static const u64 KOOPS_COLLISION_MASK = KOOPS_HOLD_COLLISION_MASK | COL_FLAG_IGNORE_OUTLINE;
// Every bit the masks above can have, less the one that Flurrie or the slit mode takes away.
static const u64 FLURRIE_COLLISION_KEEP =
    (COL_FLAG_IGNORE_PARTY_MASK | KOOPS_COLLISION_MASK) & ~ATTRIBUTE_CLOUD_SOLID;
static const u64 SLIT_COLLISION_KEEP =
    (COL_FLAG_IGNORE_PARTY_MASK | KOOPS_COLLISION_MASK | ATTRIBUTE_CLOUD_THROUGH) & ~ATTRIBUTE_SLIT_SOLID;

// What the partners' shell, wind and blast touch.
static const u32 PARTY_ATTACK_COLLIDE_MASK = collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_MOBJ_MESH |
                                             collision::hit::SHAPE_GROUP_ITEM | collision::hit::SHAPE_GROUP_MAP |
                                             collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT;

// The states in which a partner is not taken for stuck, as bits.
static const u32 NO_STUCK_STATES =
    1u << STATE_JUMP_DIR | 1u << STATE_FALL_DIR | 1u << STATE_COMMAND | 1u << STATE_COMMAND_HINT;

// The attributes of the ground a partner does not stand on: the water's surface, outlines, spikes to fall into and
// three others that have no name in the scripts.
static const u64 UNSAFE_GROUND_ATTRIBUTES =
    COL_FLAG_IGNORE_WATERSURFACE | COL_FLAG_IGNORE_OUTLINE | COL_FLAG_TOGE_FALL | 1ull << 23 | 1ull << 40 | 1ull << 53;
// The two of them that also rule out a place to come home to.
static const u64 UNSAFE_HOME_ATTRIBUTES = COL_FLAG_TOGE_FALL | 1ull << 40;

/** The segment test against the map's mesh. */
static inline bool CheckMapSegment(const CollisionSegment& segment, CollisionResult* result) {
    CollisionMap* map = g_CollisionScene->m_Scene;
    if (map->m_Tree == nullptr) {
        return false;
    }
    const FaceHitList* filter = nullptr;
    map->m_Tree->checkSegmentScene(segment, result, &filter, nullptr, 0, 0);
    return result->m_Object != nullptr;
}

/** A segment whose ends are assigned after it is made. */
static inline CollisionSegment AssignedSegment(const math::Vec3& start, const math::Vec3& end) {
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    return segment;
}

/** The same segment, its ends assigned again. */
static inline CollisionSegment Reassigned(const CollisionSegment& in) {
    return AssignedSegment(in.m_Start, in.m_End);
}

bool Party::checkFollowJump() {
    if (m_Data != nullptr && m_Data->floating) {
        return false;
    }
    if (m_NoFollowMove || m_StopRequest.get() || m_Action.get()) {
        return false;
    }
    math::Vec3 pos = m_Position;
    math::Vec3 dest = m_FollowDest;
    // Something just above the feet: no room to jump.
    {
        CollisionResult above;
        math::Vec3 top = pos + math::Vec3(0.0f, 4.0f, 0.0f);
        math::Vec3 feet = pos + math::Vec3(0.0f, 0.1f, 0.0f);
        if (g_CollisionScene->checkSegment(&above,
                                           AssignedSegment(feet, top),
                                           nullptr, getCollisionMask())) {
            return false;
        }
    }
    bool blocked;
    {
        f32 height = m_HitHeight;
        // FAKE: the wall result's storage is declared before the floor result and built after it, so its slot comes
        // first and it stays live over the floor test.
        alignas(CollisionResult) u8 wallStore[sizeof(CollisionResult)];
        CollisionResult floor;
        CollisionResult* wall = new (wallStore) CollisionResult;
        blocked = CheckMapSegment(AssignedSegment(pos + math::Vec3(0.0f, 1.0f, 0.0f),
                                                  dest + math::Vec3(0.0f, 1.0f, 0.0f)),
                                  wall);
        if (!blocked) {
            blocked = g_CollisionScene->checkFloor(
                AssignedSegment(pos + math::Vec3(0.0f, height, 0.0f), dest + math::Vec3(0.0f, height, 0.0f)),
                &floor);
        }
    }
    if (!blocked) {
        m_StateTime = 0;
        math::Vec3 diff = dest - pos;
        if (diff.get_y() > 0.0f && diff.get_y() / diff.Length() > 10.0f) {
            // FAKE: a true that the compiler does not know, so that this return stays apart from the last one.
            bool jump = __builtin_annotation(1u, "fake") != 0;
            m_FollowDest = math::Vec3(m_Trace.m_Path.back().pos);
            return jump;
        }
        return false;
    }
    // Blocked: a jump only helps when the way is clear higher up.
    bool lowHit;
    {
        CollisionResult low;
        lowHit = g_CollisionScene->checkSegment(
            &low,
            Reassigned(CollisionSegment(math::Vec3(pos.get_x(), pos.get_y() + 1.2f, pos.get_z()),
                                        math::Vec3(dest.get_x(), pos.get_y() + 1.2f, dest.get_z()))),
            nullptr, getCollisionMask());
    }
    if (lowHit) {
        CollisionResult high;
        if (!g_CollisionScene->checkSegment(
                &high,
                Reassigned(CollisionSegment(math::Vec3(pos.get_x(), pos.get_y() + 3.75f, pos.get_z()),
                                            math::Vec3(dest.get_x(), pos.get_y() + 3.75f, dest.get_z()))),
                nullptr, getCollisionMask())) {
            return static_cast<u32>(m_FollowJumpCount) < 4;
        }
        m_StateTime = 0;
        return false;
    }
    m_StateTime = 0;
    math::Vec3 diff = dest - pos;
    // Kept (possibly original): branch hint.
    if (__builtin_expect(!(diff.get_y() > 0.0f) || !(diff.get_y() / diff.Length() > 10.0f), 0)) {
        return false;
    }
    FAKE_BARRIER();
    return true;
}

/** The colour of the debug lines. */
static inline void SetDrawColor(const nn::util::Color4f& color) {
    // FAKE: the style declares its colour as a math::Vec4; copied as the SDK's colour it goes over in two words.
    reinterpret_cast<nn::util::Color4f&>(dbg::g_DrawManager->m_Style->m_Color) = color;
}

/** The map segment test with a result of its own, the scene passed in. */
// FAKE: __builtin_annotation, so that the scene's pointer is read before the result is built and its map after.
static inline bool CheckSceneSegment(const CollisionSegment& segment, CollisionWorld* scene) {
    CollisionResult result;
    scene = reinterpret_cast<CollisionWorld*>(__builtin_annotation(reinterpret_cast<uintptr_t>(scene), "fake"));
    CollisionMap* map = scene->m_Scene;
    if (map->m_Tree == nullptr) {
        return false;
    }
    const FaceHitList* filter = nullptr;
    map->m_Tree->checkSegmentScene(segment, &result, &filter, nullptr, 0, 0);
    return result.m_Object != nullptr;
}

/**
 * Tests the way from `from` to `to` against the map at one and two and a half units up; what it
 * finds is not used.
 */
static void CheckWallBetween(const math::Vec3& from, const math::Vec3& to) {
    {
        if (CheckSceneSegment(AssignedSegment(from + math::Vec3(0.0f, 1.0f, 0.0f), to + math::Vec3(0.0f, 1.0f, 0.0f)), g_CollisionScene)) {
            return;
        }
    }
    CollisionResult high;
    CheckMapSegment(AssignedSegment(from + math::Vec3(0.0f, 2.5f, 0.0f), to + math::Vec3(0.0f, 2.5f, 0.0f)), &high);
}

bool Party::isFallingWhileFollowing() {
    if (isGrounded() || !m_Following) {
        return false;
    }
    if (m_Data != nullptr && m_Data->floating) {
        return false;
    }
    return m_Jump.falling;
}

bool Party::isOutOfScreen() {
    math::Vec3 pos;
    pos = m_Position;
    f32 half = m_HitWidth * 0.5f;
    math::Vec3 corners[4] = {pos, pos, pos, pos};
    corners[0].set_x(pos.get_x() + half);
    corners[1].set_x(pos.get_x() - half);
    corners[2].set_x(pos.get_x() + half);
    corners[2].set_y(pos.get_y() + m_HitHeight);
    corners[3].set_x(pos.get_x() - half);
    corners[3].set_y(pos.get_y() + m_HitHeight);
    for (s32 i = 0; i < 4; i++) {
        math::Vec3 screen(0.0f, 0.0f, 0.0f);
        g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&screen, corners[i]);
        if (screen.get_x() < 1.2f && screen.get_x() > -1.2f && screen.get_y() > -1.2f && screen.get_y() < 1.2f) {
            return false;
        }
    }
    return true;
}

bool Party::isFarFromTarget() {
    chr::Chr* target = m_Target.get();
    math::Vec3 self = m_Position;
    math::Vec3 pos = self;
    f32 radius;
    if (target == nullptr) {
        radius = m_HitWidth * 0.5f;
    } else {
        pos = target->m_Position;
        radius = (m_HitWidth + target->m_HitWidth) * 0.5f + 0.5f;
    }
    math::Vec3 diff = pos - self;
    f32 range = std::max(radius, 2.5f) + 10.0f;
    return range * range < diff.LengthSquared();
}

void Party::resetFollow(bool reset) {
    m_FollowReset.m_Current = reset;
    if (!reset) {
        return;
    }
    Trace::PointList& free = m_Trace.m_Free;
    while (!m_Trace.m_Path.empty()) {
        m_Trace.m_Path.erase(m_Trace.m_Path.begin());
    }
    while (!free.empty()) {
        free.erase(free.begin());
    }
    for (s32 i = 0; i < Trace::POINT_COUNT; i++) {
        free.push_back(m_Trace.m_Points[i]);
    }
    m_Trace.m_Count = 0;
    m_Trace.m_Restarted = false;
    Trace::TracePoint& point = free.front();
    point.Unlink();
    point.pos._v = m_Position._v;
    if (isGrounded()) {
        point.mode = Trace::TracePoint::MODE_GROUND;
    } else if (isFalling()) {
        point.mode = Trace::TracePoint::MODE_FALL;
    } else {
        point.mode = Trace::TracePoint::MODE_JUMP;
    }
    // FAKE: keeps only the point over the calls; its place in the list is worked out again for push_front.
    Trace::TracePoint* head = &point;
    FAKE_VALUE(head);
    m_Trace.m_Path.push_front(*head);
    m_FollowDest = math::Vec3(m_Position.get_x(), m_Position.get_y(), m_Position.get_z());
}

/** The three words of a std::vector<std::string> (libc++). */
struct StringVectorWords {
    std::string* m_Begin;
    std::string* m_End;
    std::string* m_Cap;
};

void Party::restart(std::string stopName) {
    std::vector<std::string>& names = m_StopNames;
    std::vector<std::string>::iterator it = std::remove(names.begin(), names.end(), stopName);
    if (it != names.end()) {
        names.erase(it, names.end());
        names.shrink_to_fit();
    }
    if (!names.empty()) {
        return;
    }
    // FAKE: names.clear() written out at the end, on the list's begin and end words.
    StringVectorWords& words = reinterpret_cast<StringVectorWords&>(names);
    std::string* first = words.m_Begin;
    std::string* last = words.m_End;
    m_StopRequest.m_Request = false;
    m_StopWaitGround.m_Request = false;
    if (m_FollowReset.get()) {
        if (chr::Chr* target = m_Target.get()) {
            m_FollowDest = math::Vec3(target->m_Position.get_x(), target->m_Position.get_y(), target->m_Position.get_z());
        }
        if (!m_Trace.m_Path.empty()) {
            s32 count = 0;
            for (Trace::PointList::iterator it = m_Trace.m_Path.begin(); it != m_Trace.m_Path.end(); ++it) {
                count++;
            }
            for (s32 i = 0; i < count; i++) {
                Trace::TracePoint& point = m_Trace.m_Path.back();
                point.Unlink();
                m_Trace.m_Free.push_front(point);
            }
            first = words.m_Begin;
            last = words.m_End;
            // FAKE: hides both ends of the list, so that the end is stored when the list is empty here.
            FAKE_VALUE2(last, first);
        }
    }
    while (last != first) {
        --last;
        last->~basic_string();
    }
    words.m_End = first;
    m_StopNoMove = false;
}

/** The object in the handle's slot, as a word. */
// FAKE: the object's pointer is read as a number and without the test of the serial, so that each pass of the
// loop reads it once.
template <class T>
static inline u64 LooseRaw(const gfx::Handle<T>& handle) {
    return *reinterpret_cast<const u64*>(&::util::g_HandleSlots[handle.m_Type][handle.m_Index].object);
}

// FAKE: an empty std::function that is never destroyed, for a call of as::Manager::executeContext that the game
// has inlined here.
struct EmptyReturnCallback {
    union {
        std::function<void(as::Context*)> func;
    };
    EmptyReturnCallback() : func() {}
    ~EmptyReturnCallback() {}
};

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Party::resetAction(bool forceResetFollow) {
    as::Context* damage = m_DamageEvent.get();
    if (damage == nullptr || damage->m_State != as::Context::STATE_RUNNING) {
        return;
    }
    as::g_Manager->stopContext(m_DamageEvent, true);
    m_DamageEventStarted = false;
    m_DamageEventCount = 0;
    m_DamageEvent.reset();
    m_DamageHitChr.reset();
    if (forceResetFollow) {
        runAction("void force_reset_follow()");
        if (as::Context* action = m_ActionContext.get()) {
            action->m_Party = PartyHandle(this);
            // FAKE: executeContext(m_ActionContext) by hand with an undestroyed empty callback; see
            // EmptyReturnCallback.
            as::Manager* manager = as::g_Manager;
            if (m_ActionContext->m_State == as::Context::STATE_RUNNING) {
                manager->executeContext(m_ActionContext.operator->(), false, EmptyReturnCallback().func, false);
            }
            manager->executeInherited();
            as::g_Manager->stopContext(m_ActionContext, true);
            m_ActionContext.reset();
            m_Action.m_Current = false;
            m_ActionWait.m_Current = false;
            m_ActionId = -1;
        }
    }
    u32 prevObj = m_ModelLoads.m_Model->m_CurrentObj;
    s32 i = 0;
    base::Model* model;
    while (true) {
        u64 raw = LooseRaw(m_ModelLoads.m_Model);
        s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
        model = (m_ModelLoads.m_Model.m_Index == ::util::HANDLE_INDEX_NONE || raw == 0)
                    ? nullptr
                    : reinterpret_cast<base::Model*>(raw);
        if (i >= count) {
            break;
        }
        model->m_CurrentObj = i;
        base::Model* current = m_ModelLoads.m_Model.operator->();
        base::ModelUnit* unit = current->m_Objs.empty() ? nullptr : current->m_Objs[current->m_CurrentObj];
        if (unit != nullptr) {
            gfx::models::DefaultObj* obj = unit->obj;
            if (gfx::FindComponent<gfx::ModelFadeComponent>(obj) != nullptr &&
                obj->m_FadeType == gfx::models::DefaultObj::FADE_OUT) {
                obj->startFade(gfx::models::DefaultObj::FADE_IN);
            }
        }
        i++;
    }
    model->m_CurrentObj = prevObj;
}

/** Stops the ability's script; the partner follows again and can be accessed. */
void Party::stopActionScript() {
    as::Context* action = m_ActionContext.get();
    if (action != nullptr && action->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_ActionContext, true);
        restart(std::string("reset_follow"));
    }
    m_Action.m_Current = false;
    m_ActionWait.m_Current = false;
    m_ActionId = -1;
    m_Affect.stop(this);
    if (m_Access != nullptr && m_Access->balloonType != 0) {
        m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_ACCESS;
    }
}

// FAKE: noinline keeps the calls in Fall::update and FallDir::update, as in the game.
__attribute__((noinline)) void Party::returnToTarget() {
    if (m_NoFollowMove || m_StopRequest.get() || m_Action.get()) {
        return;
    }
    if (m_Target.get() != nullptr) {
        startAction(ACTION_RESET_FOLLOW, true, false);
        const math::Vec3& pos = m_Target.get()->m_Position;
        m_FollowDest = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
    }
}

u64 Party::getCollisionMask() {
    player::Player* mario = player::GetMario();
    u64 mask = COL_FLAG_IGNORE_PARTY_MASK;
    if (m_PartyMemberType == pouch::PARTY_NOKOTARO) {
        bool running = player::Player::isRunning(m_Command);
        if (player::Player::isRunning(m_CancelAction)) {
            running = true;
        }
        if ((player::GetMario()->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) ||
            running) {
            mask = (mario->m_Flags->action & player::ACTION_KOURA_ATTACK_RET) ? KOOPS_HOLD_COLLISION_MASK
                                                                              : KOOPS_COLLISION_MASK;
        }
    }
    if (m_PartyMemberType == pouch::PARTY_CLOUD) {
        mask = (mask & FLURRIE_COLLISION_KEEP) | ATTRIBUTE_CLOUD_THROUGH;
    }
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        State* state = m_StateManager->m_Current;
        if (state == nullptr ||
            (state->m_Id != STATE_BEGIN_SLIT_MODE && state->m_Id != STATE_END_SLIT_MODE)) {
            mask = (mask & SLIT_COLLISION_KEEP) | ATTRIBUTE_SLIT_THROUGH;
        }
    }
    return mask;
}

std::shared_ptr<void> Party::getExtension() {
    return std::shared_ptr<void>();
}

/**
 * Gives the partner the hit object of the kind `data` names and builds its hit shape; a partner
 * without a hit area (`area` is zero) gets STATUS_NO_HIT_SIZE.
 */
static void SetupHitObject(Party* party, const data::ModelSet* data, f32 area) {
    party->m_StatusFlags = (party->m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) |
                           (area == 0.0f ? chr::STATUS_NO_HIT_SIZE : 0u);
    party->m_HitShapeKind = data->m_HitShapeKind;
    party->m_HitObject = GetHitObject(
        party->m_HitShapeKind != collision::hit::SHAPE_KIND_NONE
            ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(party->m_HitShapeKind)]
            : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    party->m_HitObject->setupShape(party->m_HitShape, party);
    party->refreshHitShape();
}

void Party::onAnimeEvent(s32 event) {
    // 0: back from the paper modes, or a new motion or model.
    if (event == 0) {
        if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && m_ModelLoads.hasBackModel()) {
            m_Direction.setPeraType(chr::PeraType_HaveBackModel);
        } else {
            m_Direction.setPeraType(chr::PeraType_Normal);
        }
        m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
        m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
        m_Direction.m_Flags = (m_Direction.m_Flags & ~chr::DIRECTION_KEEP_SIDE) | chr::DIRECTION_RESET_PERA;
        if (static_cast<u32>(m_Direction.m_PeraType - 1) < 4) {
            if (m_Data->fixedPera) {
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
        } else {
            m_Direction.setPeraType(chr::PeraType_3D);
        }
        m_Direction.m_Flags &= ~chr::DIRECTION_KEEP_SIDE;
        bool left = m_Direction.isLeft();
        f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
        m_Direction.m_Flags |= chr::DIRECTION_RESET_PERA;
        m_Dir = (left ? 270.0f : 90.0f) + camAngle;
        if (m_JumpDisabled) {
            m_JumpDisabled = false;
        }
        // The model's "Export" bone is put back at the origin.
        if (gfx::models::DefaultObj* model = m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 bone = locators->findBoneIndex("Export");
            if (bone >= 0) {
                gfx::lct::Locator* locator = locators->findLocator(bone);
                if (locator == nullptr) {
                    locator = locators->add(bone);
                }
                locator->m_IsEnabled = true;
                locator->m_Translate->set(math::Vec3(0.0f, 0.0f, 0.0f));
                if (gfx::models::DefaultObj* current = m_ModelLoads.m_Model->getCurrentObj()) {
                    current->m_LocatorChanged = true;
                }
            }
        }
        if (m_Pera->m_Type != chr::PERA_SLIT) {
            return;
        }
        m_Direction.m_Flags &= ~chr::DIRECTION_RESET_PERA;
        const data::ModelSet* data = data::FindModelNpc(m_Data->model);
        f32 width = data->m_HitWidth;
        f32 height = data->m_HitHeight;
        f32 depth = data->m_HitDepth;
        m_HitHeight = height;
        m_HitWidth = width;
        m_HitDepth = depth;
        refreshHitShape();
        SetupHitObject(this, data, width * height);
        return;
    }
    if (event == chr::PERA_SLIT) {
        m_Direction.setPeraType(chr::PeraType_PaperMode);
        const data::ModelSet* data = data::FindModelNpc(m_Data->model);
        f32 height = data->m_HitHeight;
        m_HitWidth = 0.6f;
        m_HitDepth = 0.6f;
        m_HitHeight = height;
        refreshHitShape();
        SetupHitObject(this, data, height * 0.6f);
        return;
    }
    if (event == chr::PERA_DOT) {
        if (m_ModelLoads.m_MotionSource != nullptr && strcmp(m_ModelLoads.m_MotionName.c_str(), "ドットモード") != 0) {
            m_ModelLoads.m_MotionName.assign("ドットモード");
            m_ModelLoads.reload();
        }
        m_Direction.setPeraType(chr::PeraType_DotMode);
        return;
    }
}

void Party::startTalk(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        std::string_view anime = name;
        m_SlitModel->setAnime(anime, true);
        return;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->start(this, name);
        return;
    }
    changeAnime(name, 0, 0.0f, false, false);
}

/** Starts the talk animation `name`, on the paper model in Paper Mode. */
void Party::startTalkLoop(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        std::string_view anime = name;
        m_SlitModel->setAnime(anime, true);
        return;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->startLoop(this, name);
        return;
    }
    changeAnime(name, 0, 0.0f, false, true);
}

bool Party::hasTalkAnime(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return m_SlitModel->m_Loads.hasAnime(name, m_SlitModel->m_Loads.m_ModelStyle, true);
    }
    return m_ModelLoads.hasAnime(name, m_ModelLoads.m_ModelStyle, true);
}

/** The first animation of a partner model's render object. */
static inline gfx::ModelAnim* FirstAnim(gfx::models::DefaultObj* obj) {
    return obj->m_AnimSet->m_Anims[0].get();
}

/** The end frame of an animation, or 0 without one. */
static inline f32 AnimEndFrame(gfx::ModelAnim* anim) {
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

/** 1 when the animation has just come round or ended, or there is none; else 0. */
static inline f32 AnimLoopFrame(gfx::ModelAnim* anim) {
    if (anim == nullptr) {
        return 1.0f;
    }
    return static_cast<f32>(anim->m_IsLooped);
}

/** The last frame of the animation (of the paper model in Paper Mode). */
f32 Party::getMainAnimeEndFrame() {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return AnimEndFrame(FirstAnim(m_SlitModel->m_Loads.m_Model->getObj()));
    }
    return AnimEndFrame(FirstAnim(m_ModelLoads.m_Model->getObj()));
}

/** 1 when the animation (of the paper model in Paper Mode) has just come round or ended, or there is none; else 0. */
f32 Party::getMainAnimeLooped() {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return AnimLoopFrame(FirstAnim(m_SlitModel->m_Loads.m_Model->getObj()));
    }
    return AnimLoopFrame(FirstAnim(m_ModelLoads.m_Model->getObj()));
}

void Party::updateAbility() {}

}  // namespace party
}  // namespace fld
}  // namespace wld

/** Whether `script` has the function "void <name>(void)". */
// FAKE: noinline: the game calls it; SetScriptFunc would inline it otherwise.
__attribute__((noinline)) static bool HasVoidFunction(as::ScriptHandle script, const char* name) {
    if (name == nullptr) {
        return false;
    }
    as::Manager* manager = as::g_Manager;
    char decl[256];
    sprintf(decl, "void %s(void)", name);
    std::string declaration(decl);
    return manager->findFunction(script, declaration.c_str()) != nullptr;
}

/**
 * Sets `func` to the first of `name` and `altName` that `script` has, else to `defaultName`; the slot is
 * named `name` (the partner's setup).
 */
static void SetScriptFunc(wld::chr::ScriptFunc* func, const char* name, const char* altName, const char* defaultName,
                          as::ScriptHandle script) {
    // FAKE: Retake makes the handle again, so that all the ways in which no script is found end in one place.
    as::ScriptHandle module = as::Retake(script);
    const char* chosen = name;
    if (!HasVoidFunction(as::ScriptHandle(module.get()), name)) {
        chosen = HasVoidFunction(as::ScriptHandle(module.get()), altName) ? altName : defaultName;
    }
    func->set(name, chosen, as::ScriptHandle(script.get()), true, false, nullptr);
}

namespace wld {
namespace fld {
namespace party {

void* Party::getChrType() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

/**
 * Whether the ground below `pos` is no place to stand: nothing within 1.2 units, too steep a floor, a map
 * object that says so, or a floor of a kind a partner cannot stand on. Else `groundPos` gets the hit
 * position.
 */
static bool IsUnsafeGround(math::Vec3 pos, math::Vec3* groundPos) {
    CollisionSegment segment;
    segment.m_Start = pos + math::Vec3(0.0f, 1.2f, 0.0f);
    segment.m_End = pos + math::Vec3(0.0f, -1.2f, 0.0f);
    CollisionResult result;
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        std::unique_ptr<FaceHitList, FaceHitListDeleter> work;
        tree->checkSegmentScene(segment, &result, ListOf(work), nullptr, COL_FLAG_IGNORE_PARTY_MASK, 0);
    }
    if (result.m_Object == nullptr) {
        return true;
    }
    f32 normalY = result.m_Hit.m_Normal.get_y();
    if (collision::dbg::g_DebugFlag.m_FloorNormalY >= normalY) {
        return true;
    }
    // The map object the floor belongs to, by its name.
    mobj::Mobj* owner = nullptr;
    {
        std::string name(static_cast<const char*>(result.m_Object));
        auto& list = mobj::g_Manager->m_ChrList;
        const char* key = name.c_str();
        for (chr::Chr& chr : list) {
            if (strcmp(chr.m_Name, key) == 0) {
                owner = chr::DynamicCast<mobj::Mobj>(&chr);
                break;
            }
        }
    }
    if (owner != nullptr && owner->m_Dispos != nullptr && owner->m_Dispos->noPartyStand) {
        return true;
    }
    switch (static_cast<u8>(result.m_Hit.m_PartWord)) {
    case COL_MATERIAL_LAVA:
    case COL_MATERIAL_OIL:
    case COL_MATERIAL_THORN:
    case COL_MATERIAL_REALOIL:
        return true;
    default:
        break;
    }
    if (result.m_Hit.m_Attribute & UNSAFE_GROUND_ATTRIBUTES) {
        return true;
    }
    if (groundPos != nullptr) {
        *groundPos = result.m_Hit.m_Pos;
    }
    return false;
}

/** The kinds of ground a partner cannot come home to. */
static inline bool IsBadHomeFloor(u32 type) {
    switch (static_cast<u8>(type)) {
    case COL_MATERIAL_LAVA:
    case COL_MATERIAL_OIL:
    case COL_MATERIAL_THORN:
    case COL_MATERIAL_REALOIL:
        return true;
    default:
        return false;
    }
}

Party::Party(Manager* manager)
    : chr::Chr(GetOwner(manager), nullptr), m_StateManager(nullptr), m_Script(), m_ScriptRes(), m_ActionFuncs(), m_ActionScript(), m_EventFuncs{chr::ScriptFunc(chr::ScriptFunc::ClearBoth()), chr::ScriptFunc(), chr::ScriptFunc(), chr::ScriptFunc()}, m_Command(), m_SubCommand(), m_CancelAction(), m_StayEvent(), m_Tired(false), m_Data(nullptr), m_TargetGroundPos(), m_NextFollower(nullptr), m_TargetDistance(0.0f), m_FollowDest(), m_HomePosCandidate(), m_ValidHomePos(), m_GroundY(0.0f), m_StepDistance(0.0f), m_FollowHeight(0.0f), m_NowDir(0.0f), m_FollowOffsetPosition(), m_DirectFollow(false), m_JumpDisabled(false), m_FollowPointJump(false), m_SlimTimer(0.0f), m_FollowHistory(), m_Trace(1), m_PrevStateId(0), m_StateTime(0), m_FollowJumpCount(0), m_StayCount(0), m_StepJump(false), m_StepJumpUp(false), m_BaseSpeed(0.0f), m_JumpWait(0), m_StepCount(0), m_StepCheckRecursive(false), m_Affect(), m_ActionContext(), m_ActionId(-1), m_ActionRunning(false), m_ActionDecls(), reserved_2600{}, m_PartyMemberType(0), reserved_2614(true), m_Returned(true), reserved_2616(true), m_FollowReset{true, true, true}, m_StopRequest{}, m_StopWaitGround{}, m_Action{}, m_ActionWait{}, m_StopNoMove(false), m_NoFollowMove(false), m_Following(false), m_FollowJump(false), reserved_262c(0), m_LostLevel(0), m_StepEffectWhileStop(false), reserved_2635(false), m_NoStuckAction(false), reserved_2637(false), m_StopFall(false), m_StopResolve(false), m_StrongStopResolve(false), m_NearFollow(false), m_FollowMinDistance(0.0f), m_FollowTakingPlayer(false), m_CheckToHitMapUpper(true), m_CheckToHitMapLower(true), m_CheckToHitMapSide(true), m_SeparateTime(0), m_SeparateDistance(0.0f), m_Separating(false), m_StuckCount(0), m_StuckTargetPos(), m_AirTime(0), m_StopNames(),
      // FAKE: a read between the members, so that their clears are not joined too early
      m_StopTime((__builtin_assume(*reinterpret_cast<const u64*>(&m_SeparateTime) == 0), 0)),
      m_FollowWait(0),
      m_LostCount(0),
      m_DebugDraw(false),
      m_DebugDrawFollowPath(false),
      m_IsFollower(false),
      m_DebugDrawFollowRays(false),
      reserved_26a0(0),
      m_ReturnPos(),
      m_StayTime(0),
      m_ReturnLimit(10),
      reserved_26d0(),
      m_MoveVoicePhase(0.0f),
      m_MoveVoiceFadeTime(0.0f),
      m_MoveSound(true),
      m_SlitModel(new chr::SlitModelCtrl()),
      m_KouraHitChr(),
      m_ReleaseAbilityKeep(false) {
    setWorkCount(16);
    m_ActionDecls[ACTION_RETURN_HOME] = std::string("void return_home(string)");
    m_ActionDecls[ACTION_HAMMER_HIT] = std::string("void hammer_hit(string)");
    m_ActionDecls[ACTION_RESET_FOLLOW] = std::string("void reset_follow(string)");
    m_StateManager = new PartyStateManager(this);
    m_StopNames.clear();
}

/**
 * Releases what the partner holds: the state manager, the action script's context, the script
 * resource and the functions' script, the moving sound and the slit model; then the members.
 */
Party::~Party() {
    if (m_StateManager != nullptr) {
        delete m_StateManager;
        m_StateManager = nullptr;
    }
    as::g_Manager->stopContext(m_ActionContext, true);
    if (res::Res* scriptRes = static_cast<res::Res*>(m_ScriptRes.get())) {
        res::g_ResManager->release(res::ResHandle(scriptRes));
    }
    as::g_Manager->stopScript(m_ActionScript, true);
    as::g_Manager->releaseScript(m_ActionScript);
    if (m_MoveVoice.isValid()) {
        snd::se::Stop(m_MoveVoice, snd::Fade(0.0f));
        m_MoveVoice.clear();
    }
    chr::SlitModelCtrl* slit = m_SlitModel;
    m_SlitModel = nullptr;
    delete slit;
}

/** Yoshi's model files by his colour (pouch PartyInfo::color): the body, the back and the dots. */
static const char* const s_YoshiColorFiles[7][3] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},
    {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

/** The shape `name` of `root`. */
static inline collision::hit::ShapeObj* FindPart(collision::object::ObjRoot* root, std::string_view name) {
    return root->FindShape(name);
}

// The parts of `shape` all go to the group, or collide with the groups, given.
static inline void SetGroup(collision::object::ObjRoot* shape, u32 group) {
    for (auto& entry : shape->m_Shapes) {
        collision::hit::ShapeObj* part = entry.get();
        part->SetGroupMarked(group);
    }
    shape->m_Group = group;
}

/** Sets what all parts of the shape collide with. */
static inline void SetCollideMask(collision::object::ObjRoot* shape, u32 mask) {
    for (auto& entry : shape->m_Shapes) {
        collision::hit::ShapeObj* part = entry.get();
        part->SetCollideMask(mask);
    }
    shape->m_CollideMask = mask;
}

/** Names the shape. */
static inline void SetShapeName(collision::object::ObjRoot* shape, std::string_view name) {
    shape->m_Name = name;
}

/** Points the character's action scripts at `funcs` (`num` of them) with nothing running. */
static inline void ResetActionScripts(Party* party, chr::ScriptFunc* funcs, u32 num) {
    chr::ActionScripts& scripts = party->m_ActionScripts;
    scripts.m_Owner.assign(party);
    scripts.m_Funcs = funcs;
    scripts.m_Num = num;
    scripts.m_Last = nullptr;
    scripts.m_LastType = 0;
    scripts.m_Stopped.reset();
    scripts.m_Current.reset();
    funcs[0].m_Context.reset();
    funcs[0].m_Started = false;
    for (u32 i = 1; i < scripts.m_Num; i++) {
        ResetFuncAtLink(&scripts.m_Funcs[i]);
        scripts.m_Funcs[i].m_Started = false;
    }
    for (u32 i = 0; i < 16; i++) {
        scripts.m_RunWords[i] = 0;
    }
}

/** The functions of the partners' shared script, then the partner's own. */
static inline void SetupScripts(Party* party) {
    as::ScriptHandle script = FindScript(as::g_Manager, "party_action");
    FAKE_BARRIER();  // FAKE: the handle is tested again after both ends of the search.
    party->m_Script = script;
    chr::ScriptFunc* actionFuncs = party->m_ActionFuncs;
    SetScriptFunc(&actionFuncs[0], "party_return", "void return_home(string)", "void return_home(string)",
                  as::ScriptHandle(script.get()));
    SetScriptFunc(&actionFuncs[1], "party_hammer", "void hammer_hit(string)", "void hammer_hit(string)",
                  as::ScriptHandle(script.get()));
    SetScriptFunc(&actionFuncs[2], "party_resetFollow", "void reset_follow(string)", "void reset_follow(string)",
                  as::ScriptHandle(script.get()));
    ResetActionScripts(party, actionFuncs, 3);
    if (party->m_Data->script != nullptr) {
        char path[0x80] = {};
        sprintf(path, "contents:/script/wld/fld/party/%s.bin", party->m_Data->script);
        party->m_ScriptRes = res::g_ResManager->loadNow<res::ResScript>(path);
        SetScriptFunc(&party->m_EventFuncs[0], "InitializeParty", "void init_party(void)", "void init_party(void)",
                      party->m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&party->m_EventFuncs[1], "CallParty", "void call_party(void)", "void call_party(void)",
                      party->m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&party->m_EventFuncs[2], "CancelAction", "void cancel_action(void)", "void cancel_action(void)",
                      party->m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&party->m_EventFuncs[3], "StayEvent", "void stay_event(void)", "void stay_event(void)",
                      party->m_ScriptRes.getAs<res::ResScript>()->getScript());
        ResetActionScripts(party, party->m_EventFuncs, 4);
    }
}

void Party::init(const EntryParam& param) {
    m_AttributeFlags |= 0xc0;  // what these two bits do is not known
    strcpy(m_Name, param.name);
    m_Data = param.data;
    s32 partyId = pouch::GetPartyId(param.name);
    bool exParty = partyId == 0;
    if (partyId == 0) {
        partyId = pouch::GetExPartyId(param.name);
    }
    if (partyId != 0) {
        m_PartyMemberType = partyId;
    } else {
        exParty = false;
    }
    const data::ModelSet* model = data::FindModelNpc(m_Data->model);
    // Yoshi's files follow his colour.
    if (partyId == pouch::PARTY_YOSHI) {
        const char* const* colour = s_YoshiColorFiles[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color];
        s32 fileCount = static_cast<s32>(model->m_FileCount);
        for (s32 i = 0; i < fileCount; i++) {
            data::ModelFile& file = const_cast<data::ModelFile&>(model->m_Files[i]);
            const char* name = file.m_Name;
            if (strncmp(name, "YOSB", 4) == 0) {
                const char* const* to = &colour[1];
                if (strstr(name, "_Back") == nullptr) {
                    to = strstr(name, "_Dot") != nullptr ? &colour[2] : &colour[0];
                }
                file.m_Name = *to;
            }
        }
    }

    // The hit shape: a box along the axes first, then the kind the model's record names.
    m_HitShapeKind = collision::hit::SHAPE_KIND_AABB;
    m_HitObject = GetHitObject(g_Wld->m_ShapeObjManager->m_Ctrls[collision::hit::SHAPE_KIND_AABB]);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    SetGroup(m_HitShape, exParty ? collision::hit::SHAPE_GROUP_EX_PARTY : collision::hit::SHAPE_GROUP_PARTY);
    SetCollideMask(m_HitShape, collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_HAMMER |
                                   collision::hit::SHAPE_GROUP_PARTY | collision::hit::SHAPE_GROUP_EX_PARTY);
    m_Weight = static_cast<f32>(model->m_Weight);
    m_HitCorrect = model->m_HitCorrect;
    f32 hitWidth = model->m_HitWidth;
    f32 hitHeight = model->m_HitHeight;
    f32 hitDepth = model->m_HitDepth;
    m_HitWidth = hitWidth;
    m_HitHeight = hitHeight;
    m_HitDepth = hitDepth;
    refreshHitShape();
    bool flat = hitWidth * hitHeight == 0.0f;
    m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (static_cast<u32>(flat) << 13);
    m_HitOffsetPos = math::Vec3(model->m_HitOffset.x, model->m_HitOffset.y, model->m_HitOffset.z);
    m_HitShapeKind = model->m_HitShapeKind;
    m_HitObject = GetHitObject(
        m_HitShapeKind != collision::hit::SHAPE_KIND_NONE
            ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
            : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    m_RenderWidth = model->m_RenderWidth;
    m_RenderHeight = model->m_RenderHeight;
    m_RenderDepth = model->m_RenderDepth;
    refreshHitShape();
    SetShapeName(m_HitShape, param.name);
    FindPart(m_HitShape, ".")->m_BlocksMask = 0;
    // The access box: the record's, or a square around the hit box.
    {
        const chr::AccessShape* access = GetAccessShape(model);
        if (static_cast<u8>(model->m_AccessType) == 0) {
            chr::AccessShape accessBox;
            f32 size = std::max(m_HitWidth, m_HitDepth);
            size = size > 0.0f ? size + 1.5f : 0.0f;
            accessBox.size[0] = size;
            accessBox.size[1] = m_HitHeight;
            accessBox.size[2] = size;
            accessBox.offset[0] = m_HitOffsetPos.get_x();
            accessBox.offset[1] = m_HitOffsetPos.get_y();
            accessBox.offset[2] = m_HitOffsetPos.get_z();
            setupAccessShape(accessBox, false);
        } else {
            setupAccessShape(*access, false);
        }
    }

    // The hammer's hit box and the partners' own boxes.
    collision::object::ObjRoot::Box box;
    f32 halfHeight = m_HitHeight * 0.5f;
    box.halfSize.set_x(m_HitWidth * 0.5f);
    box.halfSize.set_y(halfHeight);
    box.halfSize.set_z(0.5f);
    box.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
    box.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
    box.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
    box.offset = math::Vec3(0.0f, halfHeight, 0.0f);
    m_HitShape->addBox("thin_hammerhit", box, collision::hit::SHAPE_GROUP_PARTY_HAMMER_HIT,
                       collision::hit::SHAPE_GROUP_HAMMER | collision::hit::SHAPE_GROUP_HAMMER_RANGE);
    FindPart(m_HitShape, "thin_hammerhit")->m_BlocksMask = 0;

    if (std::string_view(param.name) == "ノコタロウ") {
        collision::object::ObjRoot::Box kouraBox;
        f32 r = m_HitWidth * 0.5f * 0.9f;
        kouraBox.halfSize = math::Vec3(r, 1.0f, r);
        kouraBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        kouraBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        kouraBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        kouraBox.offset = math::Vec3(0.0f, 1.0f, 0.0f);
        m_HitShape->addBox("koura_hit", kouraBox, collision::hit::SHAPE_GROUP_ATTACK, PARTY_ATTACK_COLLIDE_MASK);
        FindPart(m_HitShape, "koura_hit")->m_BlocksMask = 0;
        FindPart(m_HitShape, "koura_hit")->m_Enabled = false;
    }
    if (std::string_view(param.name) == "クラウダ") {
        collision::object::ObjRoot::Box windBox;
        windBox.halfSize = math::Vec3(6.0f, 2.25f, 3.0f);
        windBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        windBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        windBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        windBox.offset = math::Vec3(6.5f, 1.25f, 0.0f);
        m_HitShape->addBox("wind_hit", windBox, collision::hit::SHAPE_GROUP_ATTACK, PARTY_ATTACK_COLLIDE_MASK);
        FindPart(m_HitShape, "wind_hit")->m_BlocksMask = 0;
        FindPart(m_HitShape, "wind_hit")->m_Enabled = false;
    }
    if (std::string_view(param.name) == "バレル") {
        collision::object::ObjRoot::Box blastBox;
        blastBox.halfSize = math::Vec3(4.0f, 4.0f, 4.0f);
        blastBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        blastBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        blastBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        blastBox.offset = math::Vec3(0.0f, 0.0f, 0.0f);
        m_HitShape->addBox("blast_hit", blastBox, collision::hit::SHAPE_GROUP_ATTACK, PARTY_ATTACK_COLLIDE_MASK);
        FindPart(m_HitShape, "blast_hit")->m_BlocksMask = 0;
        FindPart(m_HitShape, "blast_hit")->m_Enabled = false;
    }
    if (m_GroundInfo == nullptr) {
        m_GroundInfo = new chr::GroundInfo();
    }
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    setupHitObj();
    m_HitObjMode = 1;
    setCheckMapWaterSurface(true);
    setPos(0.0f, 0.0f, 0.0f);
    m_Dir = 0.0f;
    m_FirstDir = 0.0f;
    m_SetPosPrev = m_SetPos;
    m_SetPos = m_Position;
    if (m_HitObj != nullptr) {
        m_HitObj->setPos(m_Position);
    }
    if (m_GroundInfo != nullptr) {
        m_GroundInfo->isResolved = false;
    }

    // The partner's sound and effect labels.
    const data::PartyData* data = m_Data;
    if (data->landingSE != nullptr) {
        strcpy(m_LandingSELabel, data->landingSE);
        data = m_Data;
    }
    if (data->jumpSE != nullptr) {
        strcpy(m_JumpSELabel, data->jumpSE);
        data = m_Data;
    }
    if (data->hammerEffect != nullptr) {
        strcpy(m_HammerEffectLabel, data->hammerEffect);
        data = m_Data;
    }
    if (data->landingEffect != nullptr) {
        strcpy(m_LandingEffectLabel, data->landingEffect);
        data = m_Data;
    }
    if (data->hammerSE != nullptr) {
        strcpy(m_HammerSELabel, data->hammerSE);
        data = m_Data;
    }
    m_LandingSE = false;
    if (data->inSE != nullptr) {
        m_InSELabel = data->inSE;
        data = m_Data;
    }
    if (data->outSE != nullptr) {
        m_OutSELabel = data->outSE;
        data = m_Data;
    }
    if (data->loopSE != nullptr) {
        m_LoopSELabel = data->loopSE;
        data = m_Data;
    }
    if (data->inEffect != nullptr) {
        m_InEffectLabel = data->inEffect;
        data = m_Data;
    }
    if (data->outEffect != nullptr) {
        m_OutEffectLabel = data->outEffect;
        data = m_Data;
    }
    if (data->loopEffect != nullptr) {
        m_LoopEffectLabel = data->loopEffect;
        data = m_Data;
    }
    if (data->loopStopEffect != nullptr) {
        m_LoopStopEffectLabel = data->loopStopEffect;
    }
    m_MainLoopEffect = true;
    setupHitObj();
    m_CorrectOverlapPlayer = true;
    m_SystemFlag = sys::SYSTEM_FLAG_MENU;
    m_ReactionFlags |= collision::hit::HIT_PLACE_FLAG_HAMMER;
    m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_BODY | chr::CHECK_FLG_PLAYER_ACCESS | chr::CHECK_FLG_HAMMER;
    // The model: the record's texture variant goes to the files of a paper partner, else it
    // replaces the albedo once the set is built.
    const char* texture = m_Data->texture;
    if (texture != nullptr) {
        if (static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) {
            m_ModelLoads.setup(model, true, texture, false,
                               chr::ModelFilter());
        } else {
            m_ModelLoads.setup(model, true, nullptr, false,
                               chr::ModelFilter());
        }
    } else {
        m_ModelLoads.setup(model, true, nullptr, false,
                           chr::ModelFilter());
    }
    m_ModelLoads.m_ModelKind = static_cast<u32>(m_Direction.m_PeraType - 1) < 4;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, m_ModelLoads.m_ModelKind);
    texture = m_Data->texture;
    if (texture != nullptr && static_cast<u32>(m_Direction.m_PeraType - 1) >= 4) {
        m_ModelLoads.m_Model->getObj()->replaceTexture("Main_Albedo", texture);
    }
    if (model->m_Files->m_Kind == 0) {
        if (m_Data->fixedPera) {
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
    } else if (model->m_Files->m_Kind == 1) {
        m_Direction.setPeraType(chr::PeraType_3D);
    }
    m_SlitModel->initialize(model, m_Name);
    chr::color::SetBadgeColor(chr::ChrHandle(this));

    // The components of each paper model: a fade, a translucent pass shared by the models, a
    // reflection shared the same way, and the alpha the paper model adds.
    if (static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) {
        gfx::ModelTranslucentComponent* firstTranslucent = nullptr;
        gfx::ModelReflectionComponent* firstReflection = nullptr;
        base::Model* current;
        for (s32 i = 0;; i++) {
            s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
            current = static_cast<base::Model*>(m_ModelLoads.m_Model.HandleBase::get());
            if (i >= count) {
                break;
            }
            current->m_CurrentObj = i;
            base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                        ? nullptr
                                        : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
            if (unit == nullptr) {
                continue;
            }
            const std::type_info& type = GetTypeInfo(unit);
            gfx::models::DefaultObj* unitObj = unit->obj;
            gfx::models::PeraChara* pera =
                type == typeid(gfx::models::PeraChara) ? static_cast<gfx::models::PeraChara*>(unitObj) : nullptr;
            for (size_t j = 0; j < static_cast<u16>(pera->m_G3dModel.GetShapeCount()); j++) {
                pera->m_Shapes[j]->m_UsesSceneShader = false;
            }
            pera->getComponent<gfx::ModelFadeComponent>();
            auto it = pera->m_Components.find(gfx::ModelTranslucentComponent::KIND);
            if (it == pera->m_Components.end() || it->second == nullptr) {
                gfx::ModelTranslucentCtrl::InitArg translucentArg;
                gfx::ModelTranslucentComponent* translucent = new gfx::ModelTranslucentComponent();
                pera->m_Components.emplace(gfx::ModelTranslucentComponent::KIND, translucent);
                translucent->attach(pera, firstTranslucent, translucentArg);
                firstTranslucent = translucent;
            }
            gfx::models::DefaultObj* obj = unit->obj;
            gfx::ModelReflectionComponent* reflection = new gfx::ModelReflectionComponent();
            obj->m_Components.emplace(gfx::ModelReflectionComponent::KIND, reflection);
            {
                gfx::ModelReflectionCtrl::InitArg arg;
                arg.m_Counts[0] = 1;
                arg.m_Counts[1] = 1;
                arg.m_Scale[0] = 1.0f;
                arg.m_Scale[1] = 1.0f;
                arg.m_Target = nullptr;
                // FAKE: the slit model's reflection component is the source; the source declares the two types apart.
                arg.m_Source = reinterpret_cast<const gfx::ModelReflectionSource*>(m_SlitModel->m_ReflectionAlbedo);
                reflection->attach(pera, firstReflection, arg);
            }
            if (firstReflection == nullptr) {
                firstReflection = reflection;
            }
            reflection->m_Ctrl->m_Enable = true;
            pera->postAddComponent();
        }
        current->m_CurrentObj = 0;
        chr::SetupAfterReflection(this, "player", 6, 0x100, -1);
    }

    SetupScripts(this);
    changeState(STATE_INIT, false);
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }

    // Every model casts the shadows and has the view bounds of the record's hit box.
    base::Model* current;
    for (s32 i = 0;; i++) {
        s32 count = static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size());
        current = static_cast<base::Model*>(m_ModelLoads.m_Model.HandleBase::get());
        if (i >= count) {
            break;
        }
        current->m_CurrentObj = i;
        base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                    ? nullptr
                                    : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
        if (unit == nullptr) {
            continue;
        }
        unit->obj->enablePeraShadow(true);
        unit->obj->m_CastOmniShadow = true;
        unit->obj->m_PlayerSilhouette = gfx::models::DefaultObj::SILHOUETTE_PLAYER;
        f32 width = model->m_HitWidth;
        f32 depth = model->m_HitDepth;
        math::Vec3 min(width * -0.5f, 0.0f, depth * -0.5f);
        math::Vec3 max(width * 0.5f, model->m_HitHeight, depth * 0.5f);
        gfx::models::DefaultObj* obj = unit->obj;
        obj->m_HasViewBounds = true;
        obj->m_ViewBounds.min._v = min._v;
        obj->m_ViewBounds.max._v = max._v;
    }
    current->m_CurrentObj = 0;
    updateAttached();
    m_StateReady = true;
    m_IsFollower = param.follower;
    m_NextFollower = nullptr;
    changeAnime("静止", 0, 0.0f, false, false);
    m_FollowHeight = m_HitWidth * 0.5f + 1.0f;

    // The partner's own "void <namespace>::init_party(void)" runs at once.
    if (m_Data->script != nullptr) {
        std::string decl;
        decl = "void " + std::string(m_Data->scriptNamespace) + "::" + "init_party(void)";
        as::string name = ActionContextName(m_Name, "init");
        chr::ScriptFunc* eventFuncs = m_EventFuncs;
        if (as::g_Manager->findFunction(eventFuncs[0].m_Script, decl.c_str()) != nullptr) {
            m_Command = as::g_Manager->createNamedContext(name.c_str(), eventFuncs[0].m_Script, decl.c_str(), 0,
                                                          RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
        }
    }

    m_Pera.reset(new chr::StyleMode{this, 0});
    switch (partyId) {
    case pouch::PARTY_NOKOTARO:
        m_Footprints->init(1);
        break;
    case pouch::PARTY_YOSHI:
        m_Footprints->init(2);
        break;
    case pouch::PARTY_CHRISTINE:
        m_Footprints->init(3);
        break;
    case pouch::PARTY_BARREL:
        m_Footprints->init(4);
        break;
    case pouch::PARTY_CHUCHULINA:
        m_Footprints->init(5);
        break;
    }
    if (strcmp(pouch::g_PouchData->courseName.c_str(), "bom") == 0) {
        m_BomBreath = true;
    }
}

void Party::changeState(PartyStateId id, bool force) {
    PartyStateManager* manager = m_StateManager;
    State* current = manager->m_Current;
    if (current->m_Id == id && force) {
        manager->m_Request = -1;
        if (current->m_Locked) {
            return;
        }
    } else {
        m_PrevStateId = current->m_Id;
        current = manager->m_Current;
        manager->m_Request = -1;
        if (current != nullptr && (current->m_Locked || current->m_Id == id)) {
            return;
        }
    }
    if (current != nullptr) {
        manager->m_Request = id;
        current->exit(manager->m_Owner);
        manager->m_Prev = manager->m_Current;
    }
    manager->m_Current = manager->m_States[id].get();
    manager->m_Current->enter(manager->m_Owner);
    manager->m_Changed = true;
}

void Party::setup() {
    if (m_UpdateEnabled) {
        return;
    }
    const char* name;
    if (strcmp(m_Data->id, "P_LUG") == 0) {
        name = "luigi";
    } else if (strcmp(pouch::g_PouchData->courseName.c_str(), "moo") == 0) {
        name = "party_moon";
    } else {
        name = "party";
    }
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        while (data->name != nullptr) {
            if (strcmp(data->name, name) == 0) {
                break;
            }
            data++;
        }
        if (data->name == nullptr) {
            data = nullptr;
        }
    }
    m_Jump.data = data;
    if (m_GroundInfo == nullptr) {
        m_GroundInfo = new chr::GroundInfo();
    }
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    setupHitObj();
    m_HitObjMode = 1;
    m_UpdateEnabled = true;
}

bool Party::isStateReady() {
    return m_StateReady;
}

/** How far the character went along the ground in the last step. */
// FAKE: the helpers below take the character and copy the whole position, so that its address is not formed
// once for all of them.
static inline f32 StepLength(const chr::Chr* chr) {
    math::Vec3 flat;
    flat._v = chr->m_Position._v;
    flat.set_y(chr->m_SetPos.get_y());
    return math::Vec3Static::Distance(flat, chr->m_SetPos);
}

/** The distance between two places seen from above. */
static inline f32 FlatDistance(const math::Vec3& pos, const math::Vec3& to) {
    math::Vec3 flat;
    flat._v = to._v;
    flat.set_y(pos.get_y());
    return math::Vec3Static::Distance(flat, pos);
}

/** The position of `chr`, one number at a time. */
static inline f32 PosX(const chr::Chr* chr) {
    return chr->m_Position.get_x();
}
static inline f32 PosY(const chr::Chr* chr) {
    return chr->m_Position.get_y();
}
static inline f32 PosZ(const chr::Chr* chr) {
    return chr->m_Position.get_z();
}

/** Mario cannot be followed: in a pipe or a door, stopped, in an event of his own or not shown. */
static inline bool IsPlayerAway(player::Player* player) {
    return player->m_SystemCtrl->type != player::SYSTEM_CTRL_NONE || !player->canAct() || player->m_InDamageEvent ||
           player::Player::isRunning(player->m_DamageEvent) ||
           player::Player::isRunning(player->m_SystemCtrlEvent) || !player->chr::Chr::isGrounded();
}

/** The partner is being called or its action cancelled. */
static inline bool IsCommandRunning(const Party* party) {
    bool running = player::Player::isRunning(party->m_Command);
    if (as::Context* context = party->m_CancelAction.get()) {
        if (context->m_State == as::Context::STATE_RUNNING) {
            running = true;
        }
    }
    return running;
}

/** Ends the move loop at once. */
static inline void StopMoveVoice(Party* party) {
    party->m_MoveVoice.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    party->m_MoveVoice.clear();
}

/** The floor test of a segment built beforehand. */
static inline bool HitsScene(CollisionResult* result, const CollisionSegment& segment) {
    return g_CollisionScene->checkSegment(result, segment, nullptr);
}

/**
 * A stop is due unless the partner still waits for the ground (up to 300 frames, not while it floats) or
 * for the action command it is stopped for.
 */
static inline bool IsStopDue(Party* party, bool actionCmd) {
    const Flag& waitGround = party->m_StopWaitGround;
    if (party->m_HitShape->isEnabled()) {
        if (!waitGround.get()) {
            return true;
        }
        if (party->isGrounded() && !actionCmd) {
            return true;
        }
        if (party->m_StopTime > 300.0f) {
            return true;
        }
        return party->m_Data != nullptr && party->m_Data->floating;
    }
    bool prev = waitGround.m_Prev;
    bool timeout = party->m_StopTime > 300.0f;
    if (!(prev ? (waitGround.m_Current && waitGround.m_Request) : (waitGround.m_Current || waitGround.m_Request))) {
        return true;
    }
    if (!actionCmd) {
        return true;
    }
    return timeout;
}

/** Whether a floating partner follows the height of its target. */
// FAKE: always_inline: the game has it inlined in update.
__attribute__((always_inline)) static inline bool CanFloatFollow(Party* party, bool targetGrounded) {
    bool canFloatFollow = targetGrounded;
    if (!party->m_Target.isSecond) {
        if (party->m_Target.first != nullptr) {
            if (!party->m_Target.first->isGrounded()) {
                // use the saved m_TargetGroundPos
            } else {
                party->m_TargetGroundPos = math::Vec3(party->m_Target.first->m_Position);
            }
            if (party->m_TargetGroundPos.get_y() > party->m_Target.first->m_Position.get_y()) {
                canFloatFollow = true;
            }
            if (party->m_Target.first->m_Position.get_y() < party->m_Position.get_y()) {
                canFloatFollow = true;
            }
        }
    } else if (party->m_Target.second != nullptr) {
        if (!party->m_Target.second->isGrounded()) {
            // use the saved m_TargetGroundPos
        } else {
            party->m_TargetGroundPos = math::Vec3(party->m_Target.second->m_Position);
        }
        player::Player* p = static_cast<player::Player*>(party->m_Target.second);
        if (party->m_TargetGroundPos.get_y() > p->m_SetPos.get_y()) {
            canFloatFollow = true;
        }
        if (p->isState(player::STATE_AIR_DOWN) && p->isPrevState(player::STATE_FALL)) {
            canFloatFollow = true;
        }
        if (p->m_Position.get_y() < party->m_Position.get_y() - 2.0f) {
            return true;
        }
    }
    return canFloatFollow;
}

/** Player::isJabaraGrabAll written out. */
// FAKE: written out, so that the state's id is read once.
static inline bool IsJabaraGrab(player::Player* player) {
    if (player->isState(player::STATE_STOP)) {
        return player->isPrevState(player::STATE_JABARA_GRAB);
    }
    if (player->isState(player::STATE_STYLE_CHANGE)) {
        return static_cast<player::state::StyleChange*>(player->m_StateManager->m_Current)->getNextId() == player::STATE_JABARA_GRAB;
    }
    return player->isState(player::STATE_JABARA_GRAB);
}

/**
 * The partner's main update: stops and abilities, following Mario, the way back when it is lost, its state,
 * and what is seen of it.
 */
void Party::update() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::update();
    chr::SlitModelCtrl* slit = m_SlitModel;
    applySystemFlag(&slit->m_Loads);
    applySystemFlag(&slit->m_Loads2);
    applySystemFlag(&slit->m_Loads3);
    player::Player* mario = fld::g_Instance->m_PlayerManager->find("mario");

    if (!m_NoFollowMove && (m_StopRequest.get() || m_Action.get())) {
        f32 dt = m_Owner->m_Clock->m_Frames;
        m_StopTime += dt;
        // The reaction to the hammer or the way back to the target runs.
        bool actionCmd = false;
        if (m_StopRequest.get() && static_cast<u32>(m_ActionId - 1) <= 1 &&
            player::Player::isRunning(m_ActionContext)) {
            actionCmd = true;
        }
        if (IsStopDue(this, actionCmd)) {
            changeState(STATE_STOP, false);
        }
    }

    m_StepDistance = StepLength(this);
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->update(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate, this);
    }

    if (chr::Chr* target = m_Target.get()) {
        math::Vec3 pos;
        pos._v = m_Position._v;
        if (m_DirectFollow) {
            math::Vec3 destVec;
            destVec = m_FollowDest;
            m_TargetDistance = FlatDistance(pos, destVec) + 1.0f;
        } else {
            m_TargetDistance = FlatDistance(pos, target->m_Position);
        }
        if (isGrounded()) {
            m_GroundY = PosY(this);
        }
    }

    if (!m_NoFollowMove && m_FollowReset.get()) {
        if (m_Target.get() != nullptr) {
            chr::Chr* target;
            if (!m_Target.isSecond) {
                target = m_Target.first;
            } else {
                target = m_Target.second;
                if (target != nullptr &&
                    static_cast<player::Player*>(target)->isDamageEvent(true)) {
                    goto after_follow_reset;
                }
            }
            if ((m_LostLevel != LOST_LEVEL_TRACE || isGrounded()) && !(m_TargetDistance > 20.0f) &&
                !(target->m_Position.get_y() - PosY(this) > 3.0f)) {
                if (chr::Chr* t = m_Target.get()) {
                    math::Vec3 to = t->m_Position;
                    math::Vec3 from = m_Position;
                    CheckWallBetween(from, to);
                }
            }
            switch (m_LostLevel) {
            case LOST_LEVEL_NONE:
                m_LostLevel = LOST_LEVEL_TRACE;
                m_FollowWait = 4;
                m_LostCount = 0;
                break;
            case LOST_LEVEL_TRACE:
                if (!m_Trace.m_Path.empty()) {
                    Trace::TracePoint& pt = m_Trace.m_Path.back();
                    m_FollowDest = math::Vec3(pt.pos);
                    m_FollowPointJump = (pt.mode == Trace::TracePoint::MODE_JUMP);
                    m_Trace.pop();
                    if (!m_Trace.m_Restarted) {
                        if (m_FollowWait >= 1) {
                            m_FollowWait = 0;
                            m_LostCount = 0;
                        } else {
                            bool isStay = m_StateManager->m_Current->m_Id == STATE_STAY;
                            if ((isStay && m_TargetDistance < 4.5f) || (!isStay && m_TargetDistance < 3.0f)) {
                                m_LostCount = 0;
                                break;
                            }
                            if (m_LostCount++ >= 50) {
                                m_LostCount = 0;
                                m_LostLevel = LOST_LEVEL_LOST;
                            }
                        }
                    }
                }
                break;
            }
        }
    }
after_follow_reset:;

    u32 sysFlags = sys::GetActiveSystemFlags();
    if (!m_DamageEventStarted) {
        // Mario is busy: his mode or state, or his goodbye event to a partner, rules the checks out.
        auto isPlayerBusy = [&]() -> bool {
            player::Player* pMario = player::g_Manager->find("mario");
            if (pMario == nullptr) {
                return false;
            }
            bool modeBusy = false;
            if (pMario->isPeraType(chr::PERA_SHIP) || pMario->isState(player::STATE_PLANE_MODE) ||
                pMario->isPeraType(chr::PERA_ROLL) || IsJabaraGrab(pMario)) {
                modeBusy = true;
            }
            if (player::Player::isRunning(pMario->m_PartyByeEvent)) {
                modeBusy = true;
            }
            return modeBusy;
        };
        bool playerBusy = isPlayerBusy();

        bool canCheck = true;
        if (m_NoFollowMove || !m_HitShape->isEnabled() || !isVisible() ||
            playerBusy || (sysFlags & sys::SYSTEM_FLAG_BERO) != 0 ||
            (sysFlags & sys::SYSTEM_FLAG_ITEMGET) != 0 ||
            (!(ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) &&
             ((ui::hud::g_WinWork.openStep != 0 && ui::hud::g_WinWork.openStep < 200) ||
              ui::hud::g_WinWork.openRequested))) {
            canCheck = false;
        }
        if (!canCheck) {
            if (!m_HitShape->isEnabled()) {
                m_HitMapFlag = 0;
                m_HitFootFlag = 0;
                m_HitFootMaterials[0] = 0;
                m_HitFootMaterials[1] = 0;
            }
        } else {
            if (isCheckToHitMapLower()) {
                s32 mat = 0;
                if (m_SurfaceFound) {
                    mat = m_SurfaceMaterial;
                } else if (isCheckToHitMapLower()) {
                    mat = m_HitFootMaterials[1];
                } else if (!(m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_FLOAT))) {
                    mat = m_HitFootMaterials[0];
                }
                if (mat == COL_MATERIAL_THORN) {
                    damageToge();
                    goto after_damage_check;
                }
                s32 mat2 = 0;
                if (m_SurfaceFound) {
                    mat2 = m_SurfaceMaterial;
                } else if (isCheckToHitMapLower()) {
                    mat2 = m_HitFootMaterials[1];
                } else if (!(m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_FLOAT))) {
                    mat2 = m_HitFootMaterials[0];
                }
                if (mat2 == COL_MATERIAL_WATERDEEP) {
                    damageWaterDeep();
                    goto after_damage_check;
                }
                if (static_cast<s8>(m_HitFootFlag) < 0) {
                    damageToge();
                    goto after_damage_check;
                }
            } else {
                m_HitFootFlag = 0;
                m_HitFootMaterials[0] = 0;
                m_HitFootMaterials[1] = 0;
            }
            if (!isCheckToHitMapSide()) {
                m_HitMapFlag = 0;
            } else if (static_cast<s8>(m_HitMapFlag) < 0) {
                damageToge();
            } else {
                f32 halfW = m_HitWidth * 0.5f;
                f32 negHalfW = -halfW;
                f32 h = m_HitHeight;
                math::Vec3 left = m_Position + math::Vec3(negHalfW, h, 0.0f);
                f32 fullW = halfW + halfW;
                math::Vec3 right = m_Position + math::Vec3(fullW, h, 0.0f);
                math::Vec3 back = m_Position + math::Vec3(0.0f, h, negHalfW);
                math::Vec3 front = m_Position + math::Vec3(0.0f, h, fullW);
                CollisionResult res;
                bool hit = g_CollisionScene->checkSegment(&res, AssignedSegment(left, right), nullptr, getCollisionMask());
                if (hit && static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                    damageToge();
                } else {
                    hit = g_CollisionScene->checkSegment(&res, AssignedSegment(right, left), nullptr, getCollisionMask());
                    if (hit && static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                        damageToge();
                    } else {
                        hit = g_CollisionScene->checkSegment(&res, AssignedSegment(back, front), nullptr, getCollisionMask());
                        if (hit && static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                            damageToge();
                        } else {
                            hit = g_CollisionScene->checkSegment(&res, AssignedSegment(front, back), nullptr, getCollisionMask());
                            if (hit && static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                                damageToge();
                            }
                        }
                    }
                }
            }
        }
    } else {
        if (!player::Player::isRunning(m_DamageEvent)) {
            m_DamageEventStarted = false;
            m_DamageEventCount = 0;
            m_DamageEvent.reset();
            m_DamageHitChr.reset();
        }
        if (!isCheckToHitMapLower()) {
            m_HitFootFlag = 0;
            m_HitFootMaterials[0] = 0;
            m_HitFootMaterials[1] = 0;
        }
        if (!isCheckToHitMapSide()) {
            m_HitMapFlag = 0;
        }
    }

after_damage_check:
    m_StateManager->update();
    if ((m_HitCheckFlags & chr::CHECK_FLG_PLAYER_ACCESS) != 0) {
        m_HitCheckFlags =
            (m_HitCheckFlags & ~7u) | (m_HitCheckFlags & 3u) | ((m_StatusFlags & chr::STATUS_GROUND) << 2);
    }

    if ((m_SystemFlag & sys::GetActiveSystemFlags()) == 0) {
        f32 moveX = PosX(this);
        f32 moveZ = PosZ(this);
        f32 moveDir = 0.0f;
        auto updateDir = [&](const math::Vec3& targetPos) {
            moveDir = math::CalcDir(targetPos.get_x() - moveX, targetPos.get_z() - moveZ);
            // FAKE: a use of the position's address, so that it is passed as a reference and not by value.
            FAKE_USE_VOLATILE(&targetPos);
            f32 diff = std::fmin(std::fmax(math::CompareAngle(m_NowDir, moveDir), -40.0f), 40.0f);
            m_NowDir += diff * 0.5f;
            m_NowDir = math::CorrectDeg(m_NowDir);
            m_Dir = m_NowDir;
        };

        if (m_Data != nullptr && m_Data->floating && m_PartyMemberType == pouch::PARTY_CLOUD) {
            bool busy = IsCommandRunning(this);
            player::Player* pMario = player::g_Manager->find("mario");
            bool still = (pMario->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) != 0;
            if ((m_StatusFlags & chr::STATUS_GROUND) == 0) {
                still = true;
            }
            f32 targetAlpha = (still || busy) ? 0.0f : 0.2f;
            if ((m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0) {
                targetAlpha = 0.0f;
            }
            f32 curAlpha = m_DispOffsetPos.get_y();
            m_DispOffsetPos.set_y(curAlpha + (targetAlpha - curAlpha) / 3.0f);
            if ((m_StyleFlags & chr::STYLE_SLIT_MODE) == 0) {
                if (!col::FindHitShape("BB_PartyBigSlim", math::Vec3(m_Position), 0.0f).empty()) {
                    const data::ModelSet* npcData = data::FindModelNpc(m_Data->model);
                    f32 width = m_HitWidth;
                    f32 w = npcData->m_HitWidth * 0.5f;
                    f32 h = npcData->m_HitHeight;
                    f32 d = npcData->m_HitDepth * 0.5f;
                    w = width + (w - width) * 0.2f;
                    d = m_HitDepth + (d - m_HitDepth) * 0.2f;
                    m_HitWidth = w;
                    m_HitHeight = h;
                    m_HitDepth = d;
                    refreshHitShape();
                    bool flat = h * w == 0.0f;
                    m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (static_cast<u32>(flat) << 13);
                    m_SlimTimer = 10.0f;
                } else {
                    m_SlimTimer -= m_Owner->m_Clock->m_Frames;
                    if (m_SlimTimer <= 0.0f) {
                        const data::ModelSet* npcData = data::FindModelNpc(m_Data->model);
                        f32 w = npcData->m_HitWidth;
                        w = m_HitWidth + (w - m_HitWidth) * 0.2f;
                        f32 d = npcData->m_HitDepth;
                        d = m_HitDepth + (d - m_HitDepth) * 0.2f;
                        f32 h = npcData->m_HitHeight;
                        m_HitWidth = w;
                        m_HitHeight = h;
                        m_HitDepth = d;
                        refreshHitShape();
                        bool flat = w * h == 0.0f;
                        m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (static_cast<u32>(flat) << 13);
                    }
                }
            } else {
                m_SlimTimer = 0.0f;
            }
        }

        // FAKE: the flag as a byte, here and where it is stored.
        u8 prevTaking = reinterpret_cast<const u8&>(m_FollowTakingPlayer);
        m_FollowTakingPlayer = false;
        if (!m_NoFollowMove) {
            if (m_FollowReset.get()) {
                chr::Chr* target = m_Target.get();
                if (target != nullptr && m_LostLevel != LOST_LEVEL_LOST && !fld::g_Manager->m_InBattle &&
                    static_cast<s32>(fld::g_Manager->m_NpcManager->m_BattleEntries.size()) <= 0 &&
                    !fld::g_Manager->m_BattleStarting && !pouch::g_PouchData->inBattle) {
                    f32 savedPrevDir = m_PrevMoveDir;
                    m_PrevMoveDir = moveDir;
                    if (m_DirectFollow) {
                        m_FollowDest = target->getPos();
                        updateDir(math::Vec3(m_Target.get()->m_Position));
                    }

                    u8 takingPlayer = prevTaking != 0;
                    f32 dt = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
                    // FAKE: keeps the flag worked out before the target's test.
                    FAKE_VALUE(takingPlayer);
                    if (m_Target.isSecond) {
                        if (m_Target.second != nullptr) {
                            if (static_cast<player::Player*>(m_Target.second)->isDamageEvent(true)) {
                                goto after_follow_move;
                            }
                            // FAKE: the target is read again after isDamageEvent.
                            FAKE_CLOBBER();
                            player::Player* p = static_cast<player::Player*>(m_Target.second);
                            if (!p->m_StopWait->stopped || p->m_StopWait->restarting) {
                                takingPlayer = p->m_StopWait->request && prevTaking;
                            }
                        }
                        reinterpret_cast<u8&>(m_FollowTakingPlayer) = takingPlayer;
                    } else {
                        reinterpret_cast<u8&>(m_FollowTakingPlayer) = prevTaking;
                    }
                    bool targetGrounded;
                    if (!m_Target.isSecond) {
                        targetGrounded = m_Target.first->isGrounded();
                    } else {
                        targetGrounded = m_Target.second->isGrounded();
                    }
                    f32 halfDt = dt * 0.5f;
                    if (m_MoveSpeed > 0.0001f) {
                        updateDir(m_FollowDest);
                        f32 step = halfDt * m_MoveSpeed;
                        bool arrived = false;
                        if (targetGrounded) {
                            math::Vec3 dest;
                            dest._v = m_FollowDest._v;
                            f32 distSq = math::Vec3Static::DistanceSquared(m_Position, dest);
                            if (distSq < step * step) {
                                moveX = m_FollowDest.get_x();
                                moveZ = m_FollowDest.get_z();
                                arrived = true;
                            }
                        }
                        if (!arrived) {
                            f32 hspd = math::Vec3(m_MoveVec.get_x(), 0.0f, m_MoveVec.get_z()).Length();
                            if (hspd < 0.5f && m_MoveVec.get_y() < -1.0f) {
                                bool onGround = (m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0;
                                bool floating = m_Data != nullptr ? m_Data->floating : false;
                                bool supported = floating ? true : onGround;
                                if (!supported) {
                                    if (fabsf(math::CompareAngle(savedPrevDir, moveDir)) > 20.0f) {
                                        step = 0.0f;
                                    }
                                }
                            }
                            math::MoveDir(moveX, moveZ, step, moveDir);
                        }
                        if (!m_StopNoMove) {
                            math::Vec3 pos = m_Position;
                            pos.set_x(moveX);
                            pos.set_z(moveZ);
                            m_Position = pos;
                        }
                    }

                    if (m_Data != nullptr && m_Data->floating) {
                        bool canFloatFollow = CanFloatFollow(this, targetGrounded);
                        bool shown = (m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0;
                        bool follow = false;
                        if (canBeCalled()) {
                            follow = isVisible() && shown;
                            follow = follow && canFloatFollow;
                        }
                        if (follow) {
                            math::Vec3 dest = m_FollowDest;
                            if (m_Target.isSecond) {
                                dest.set_y(m_Target.second->m_Position.get_y());
                            }
                            f32 maxStep = halfDt * m_MoveSpeed;
                            if (maxStep <
                                ((player::g_Manager->find("mario") != nullptr) ? 0.25f : 0.0f)) {
                                maxStep =
                                    (player::g_Manager->find("mario") != nullptr) ? 0.25f : 0.0f;
                            }
                            f32 frames = m_Owner->m_Clock->m_Frames;
                            f32 lastDy = 0.0f;
                            while (frames > 0.0f) {
                                f32 stepF = std::fmin(frames, 1.0f);
                                f32 dy = stepF * ((dest - m_Position).get_y() / 3.0f);
                                if (dy < -maxStep) {
                                    dy = -maxStep;
                                } else if (dy > maxStep) {
                                    dy = maxStep;
                                }
                                lastDy = dy;
                                m_Position.set_y(m_Position.get_y() + dy);
                                frames -= stepF;
                            }
                            if (!m_FollowPointJump || m_JumpDisabled) {
                                if (--m_JumpWait == 0 && lastDy >= 0.1f) {
                                    if (m_JumpSE && m_JumpSELabel[0] != '\0') {
                                        playSE(m_JumpSELabel, 1.0f, 0.0f);
                                    }
                                    if (m_PartyMemberType == pouch::PARTY_CLOUD) {
                                        m_JumpVoice = playSE("SE_CLDA_Jump", 1.0f, 0.0f);
                                    } else if (m_PartyMemberType == pouch::PARTY_VIVIAN) {
                                        m_JumpVoice = playSE("SE_VVA_Jump", 1.0f, 0.0f);
                                    }
                                }
                            } else {
                                m_FollowPointJump = false;
                                m_JumpWait = 1;
                            }
                        }
                    }
                }
            }
        } else {
            m_NowDir = m_Dir;
        }
    }

after_follow_move:
    if (!player::Player::isRunning(m_DamageEvent)) {
        f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
        chr::Chr* target = m_Target.get();
        if (target == nullptr) {
            math::Vec3 p = m_Position;
            math::Vec3 groundPos(0.0f, 0.0f, 0.0f);
            if (!IsUnsafeGround(p, &groundPos) &&
                !IsUnsafeGround(p + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
                m_HomePosCandidate = math::Vec3(m_Position);
            }
        } else {
            // Beside the target (on the side it faces from, then behind, in front, ...), turned
            // with the camera: the first place reached from the target with safe ground under it.
            bool targetLeft = target->m_Direction.isLeft();
            f32 width = m_HitWidth + target->m_HitWidth;
            f32 signedWidth = targetLeft ? width : -width;
            math::Vec3 tPos = target->m_Position;
            math::Vec3 start = tPos;
            start.set_y(start.get_y() + 1.21f);
            math::Vec3 foundPos = tPos;

            // FAKE: always_inline: the game has the five tries written out (the fourth repeats the first).
            auto tryHomeOffset = [&](f32 offX, f32 offZ, bool last = false) __attribute__((always_inline)) -> bool {
                math::Vec3 off(offX, 0.0f, offZ);
                math::RotateDir(off, camAngle);
                math::Vec3 cand = start + off;
                {
                    CollisionResult wallRes;
                    if (g_CollisionScene->checkSegment(&wallRes, AssignedSegment(start, cand), nullptr,
                                                       getCollisionMask())) {
                        return false;
                    }
                }
                math::Vec3 top = cand + math::Vec3(0.0f, 2.0f, 0.0f);
                math::Vec3 bottom = cand + math::Vec3(0.0f, -4.0f, 0.0f);
                // FAKE: the floor's type is kept past its result for the second test; testing `res` twice says
                // the same.
                u32 floorType;
                {
                    CollisionResult res;
                    if (!HitsScene(&res, AssignedSegment(top, bottom))) {
                        return false;
                    }
                    u64 attribute = res.m_Hit.m_Attribute;
                    if (((getCollisionMask() | UNSAFE_HOME_ATTRIBUTES) & attribute) != 0) {
                        return false;
                    }
                    floorType = res.m_Hit.m_PartWord;
                    if (!IsBadHomeFloor(floorType)) {
                        foundPos = res.m_Hit.m_Pos;
                    }
                    // FAKE: `last` (the fifth try) answers inside the scope, as if it were written apart.
                    if (last) {
                        return !IsBadHomeFloor(floorType);
                    }
                }
                return !IsBadHomeFloor(floorType);
            };

            bool found = tryHomeOffset(signedWidth * 0.5f, 0.0f) || tryHomeOffset(0.0f, signedWidth * -0.5f) ||
                         tryHomeOffset(0.0f, signedWidth * 0.5f) || tryHomeOffset(signedWidth * 0.5f, 0.0f) ||
                         tryHomeOffset(signedWidth * -0.5f, 0.0f, true);
            m_HomePosCandidate = found ? foundPos : tPos;
        }
    }

    // Where the partner returns to: beside Mario while it or its target cannot act, a place the area
    // gives, or the place found above.
    bool inDamage = player::Player::isRunning(m_DamageEvent);
    bool hasPlayer = m_Target.isSecond;
    if (inDamage) {
        if (!hasPlayer) {
            chr::Chr* t = m_Target.first;
            if (t != nullptr && (player::Player::isRunning(t->m_DamageEvent) || !t->isGrounded())) {
                m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
            }
        } else {
            player::Player* p = static_cast<player::Player*>(m_Target.second);
            if (p != nullptr && IsPlayerAway(p)) {
                m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
            }
        }
    } else if (hasPlayer) {
        player::Player* p = static_cast<player::Player*>(m_Target.second);
        if (p != nullptr && IsPlayerAway(p)) {
            m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
        } else if (p != nullptr && static_cast<player::Player*>(m_Target.second)->m_PartyNoFollowArea) {
            m_ValidHomePos = math::Vec3(static_cast<player::Player*>(m_Target.second)->m_PartyNoFollowWarpPos);
        } else if (p != nullptr && static_cast<player::Player*>(m_Target.second)->m_PartyForceRecoverArea) {
            m_ValidHomePos = math::Vec3(static_cast<player::Player*>(m_Target.second)->m_PartyForceRecoverWarpPos);
        } else {
            m_ValidHomePos = math::Vec3(m_HomePosCandidate);
        }
    } else {
        chr::Chr* t = m_Target.first;
        if (t != nullptr && player::Player::isRunning(t->m_DamageEvent)) {
            m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
        } else {
            if (t != nullptr) {
                t->isGrounded();
            }
            m_ValidHomePos = math::Vec3(m_HomePosCandidate);
        }
    }

    if ((m_Data == nullptr || !m_Data->floating) && !(m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        (m_SystemFlag & sys::GetActiveSystemFlags()) == 0) {
        if (!m_Following) {
            if (!m_StepJumpUp) {
                m_StepJump = false;
            }
            if (!m_JumpDisabled) {
                bool skip = false;
                if (m_PartyMemberType >= EXPARTY_EGG) {
                    player::Player* pMario = player::g_Manager->find("mario");
                    if (pMario->m_StateManager->m_Current->m_Id == player::STATE_PARTY_ABILITY) {
                        skip = true;
                    }
                }
                if (!skip) {
                    f32 dt = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
                    if (!m_Target.isSecond) {
                        if (m_Target.first != nullptr) {
                            if (m_JumpWait != 0) {
                                if (--m_JumpWait == 0) {
                                    m_StepJump = true;
                                }
                            } else if (static_cast<Party*>(m_Target.first)->isFallingWhileFollowing() &&
                                       static_cast<Party*>(m_Target.first)->m_PrevStateId == STATE_JUMP) {
                                u32 wait = static_cast<u32>(3.0f / dt);
                                m_JumpWait = (wait == 0) ? 3 : wait;
                            }
                        }
                    } else if (m_Target.second != nullptr) {
                        if (m_JumpWait != 0) {
                            if (--m_JumpWait == 0) {
                                m_StepJump = true;
                            }
                        } else if (m_FollowPointJump && !m_JumpDisabled) {
                            m_JumpWait = static_cast<u32>(3.0f / dt);
                            m_FollowPointJump = false;
                            if (m_JumpWait == 0) {
                                m_JumpWait = 1;
                            }
                        }
                    }
                }
            }
        } else {
            m_JumpWait = 0;
            m_Position.set_y((&m_Jump)->calcHeight(
                m_Position.get_y(), this, false, false));
        }
    }

    // Stuck detection: a partner that keeps failing to reach its target starts
    // ACTION_RESET_FOLLOW.
    if (player::g_Manager->find("mario") != nullptr) {
        chr::Chr* target = m_Target.get();
        player::Player* targetPlayer = static_cast<player::Player*>(m_Target.second);
        if (target != nullptr && !m_DirectFollow &&
            (!m_Target.isSecond || targetPlayer == nullptr ||
             (!targetPlayer->isDamageEvent(true) && targetPlayer->canAct())) &&
            m_ActionId == -1) {
            // Blocked by a wall: two of the three rays toward the target (at the feet, the middle
            // and the head) hit something for a second.
            auto isWallBlocked = [&]() -> bool {
                player::Player* pM = player::g_Manager->find("mario");
                // FAKE: a branch hint.
                if (__builtin_expect_with_probability(pM->isYoshiRide(), 1, 0.5) || pM->isBarrelLift()) {
                    return false;
                }
                chr::Chr* t = m_Target.get();
                math::Vec3 targetPos = m_Position;
                if (t != nullptr) {
                    targetPos = t->m_Position;
                }
                math::Vec3 delta = targetPos - m_Position;
                f32 dist = delta.Length();
                if (dist < 1.0f) {
                    return false;
                }
                delta.XZ_Normalize();
                f32 maxDist = (m_PartyMemberType == pouch::PARTY_CLOUD) ? 4.0f : 3.0f;
                dist = maxDist > dist ? dist : maxDist;
                math::Vec3 pos = m_Position;
                f32 height = m_HitHeight;
                math::Vec3 probe;
                probe = pos + delta * dist;
                CollisionResult res;
                bool h1 = g_CollisionScene->checkSegment(
                    &res, AssignedSegment(pos + math::Vec3(0.0f, 1.0f, 0.0f), probe + math::Vec3(0.0f, 1.0f, 0.0f)), nullptr,
                    getCollisionMask());
                bool h2 = g_CollisionScene->checkSegment(
                    &res, AssignedSegment(pos + math::Vec3(0.0f, height * 0.5f, 0.0f), probe + math::Vec3(0.0f, height * 0.5f, 0.0f)), nullptr,
                    getCollisionMask());
                u32 hits = static_cast<u32>(h1) | (h2 ? 2u : 0u);
                bool h3 = g_CollisionScene->checkSegment(
                    &res, AssignedSegment(pos + math::Vec3(0.0f, height, 0.0f), probe + math::Vec3(0.0f, height, 0.0f)), nullptr,
                    getCollisionMask());
                if (hits + static_cast<u32>(h3) > 1) {
                    m_AirTime += m_Owner->m_Clock->m_Frames;
                    return m_AirTime > 60.0f;
                }
                return false;
            };
            auto isLowBlocked = [&]() -> bool {
                player::Player* pM = player::g_Manager->find("mario");
                if (pM->isYoshiRide() || pM->isBarrelLift()) {
                    return false;
                }
                chr::Chr* t = m_Target.get();
                math::Vec3 targetPos = m_Position;
                if (t != nullptr) {
                    targetPos = t->m_Position;
                }
                if ((targetPos - m_Position).Length() < 1.0f) {
                    return false;
                }
                f32 rayY = (m_PartyMemberType == pouch::PARTY_CLOUD) ? 4.0f : 3.0f;
                math::Vec3 probe;
                probe = m_Position + math::Vec3(0.0f, 1.0f, 0.0f) * rayY;
                CollisionResult res;
                if (g_CollisionScene->checkSegment(
                        &res,
                        Reassigned(CollisionSegment(m_Position + math::Vec3(0.0f, 0.1f, 0.0f), probe)),
                        nullptr, getCollisionMask())) {
                    m_AirTime += m_Owner->m_Clock->m_Frames;
                    return m_AirTime > 30.0f;
                }
                return false;
            };
            bool wallBlocked = isWallBlocked();
            bool lowBlocked = isLowBlocked();
            // Its places of the last frames are all near where it stands.
            bool stuckInHistory;
            if ((m_StateManager->m_Current->m_Id & ~1u) == STATE_WALK &&  // walks or dashes
                m_FollowHistory.size() > 20) {
                auto first = m_FollowHistory.begin();
                auto last = m_FollowHistory.end();
                math::Vec3 avg = std::accumulate(first, last, math::Vec3::Zero());
                avg /= static_cast<f32>(m_FollowHistory.size());
                if (math::Vec3Static::DistanceSquared(avg, m_Position) < 2.0f) {
                    stuckInHistory = true;
                    goto history_checked;
                }
            }
            stuckInHistory = false;
        history_checked:

            if (!m_NoFollowMove && !m_StopRequest.get() && !m_Action.get()) {
                u32 sid = static_cast<u32>(m_StateManager->m_Current->m_Id);
                if ((sid > STATE_COMMAND_HINT || ((1u << sid) & NO_STUCK_STATES) == 0) &&
                    !player::Player::isRunning(m_DamageEvent)) {
                    math::Vec3 targetPos;
                    targetPos._v = m_Target.get()->m_Position._v;
                    f32 moved = math::Vec3Static::XZ_Distance(targetPos, m_StuckTargetPos);
                    bool blocked = true;
                    if (moved < 0.5f) {
                        // FAKE: keeps the flags' ORs in this arm, so the two tests
                        // become one ccmp at the end.
                        __builtin_assume(moved >= 0.0f);
                        blocked = wallBlocked | (lowBlocked | stuckInHistory);
                    }
                    // FAKE: branch hints here and in the next test.
                    if (__builtin_expect_with_probability(blocked, 0, 0.846)) {
                        if (__builtin_expect_with_probability(!m_NoStuckAction, 0, 0.863) && m_FollowReset.get()) {
                            if (stuckInHistory || isFarFromTarget() ||
                                targetPos.get_y() - m_Position.get_y() > 10.0f ||
                                wallBlocked || lowBlocked ||
                                (m_LostLevel == LOST_LEVEL_LOST && isOutOfScreen())) {
                                m_StuckCount++;
                                m_StuckTargetPos = math::Vec3(m_Target.get()->m_Position);
                                if (m_StuckCount > 15) {
                                    if (!m_Target.isSecond) {
                                        startAction(ACTION_RESET_FOLLOW, true, false);
                                    } else if (m_Target.second != nullptr &&
                                               m_Target.second->isGrounded()) {
                                        startAction(ACTION_RESET_FOLLOW, true, false);
                                    }
                                }
                                goto after_stuck;
                            }
                        }
                        m_StuckCount = 0;
                    }
                }
            }
        }
    }

after_stuck:
    bool actionRunning = m_ActionContext.get() != nullptr;
    if (!actionRunning) {
        if (m_ActionRunning) {
            m_ActionContext.reset();
            m_Action.m_Current = false;
            m_ActionWait.m_Current = false;
            m_ActionId = -1;
            m_Affect.stop(this);
            if (m_Access != nullptr && m_Access->balloonType != 0) {
                m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_ACCESS;
            }
        }
    }
    m_ActionRunning = actionRunning;

    m_Affect.update(this);
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }

    if (mario->isYoshiRide()) {
        s32 count = 0;
        const std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                count++;
            }
        }
        if (count < 1) {
            chr::pera_model::SetEffectEnable(&m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, false);
        } else {
            chr::pera_model::SetEffectEnable(&m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, true);
        }
    } else {
        chr::pera_model::SetEffectEnable(&m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, false);
    }

    // The move loop of a floating partner (Vivian, Flurrie): it plays while the partner moves and
    // fades out over 250 ms once it stops.
    player::Player* pMario = player::g_Manager->find("mario");
    auto canPlayMoveSe = [&]() -> bool {
        auto isRiding = [&]() { return m_Ride != nullptr && m_Ride->chr.get() != nullptr; };
        bool blocked = false;
        if (!m_MoveSound ||
            (pMario != nullptr &&
             ((pMario->m_StateManager->m_Current != nullptr && pMario->m_StateManager->m_Current->m_Id == player::STATE_PLANE_MODE) ||
              pMario->isPeraType(chr::PERA_SHIP) ||
              pMario->isYoshiRide())) ||
            isRiding()) {
            blocked = true;
        }
        if (m_Ride != nullptr) {
            blocked |= m_Ride->chr.get() != nullptr;
        }
        return !blocked;
    };
    bool moveSeAllowed = canPlayMoveSe();

    // FAKE: always_inline: the game has the loop written out for each partner.
    auto updateMoveSe = [&](const char* name, f32 baseDiv, f32 slowDiv,
                            f32 pitchScale) __attribute__((always_inline)) {
        bool playing = false;
        if (isVisible() && !m_JumpVoice.isValid()) {
            auto* state = m_StateManager->m_Current;
            s32 sid = state != nullptr ? state->m_Id : -1;
            bool moving = true;
            if (sid == STATE_WALK) {
                m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / slowDiv;
            } else if (sid == STATE_DASH) {
                m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv;
            } else if (sid == STATE_STOP) {
                f32 hspd = math::Vec3(m_MoveVec.get_x(), 0.0f, m_MoveVec.get_z()).Length();
                if (hspd > 0.05f) {
                    f32 minSpd = (player::g_Manager->find("mario") != nullptr) ? 0.25f : 0.0f;
                    if (hspd <= minSpd) {
                        m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / slowDiv;
                    } else {
                        m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv;
                    }
                } else {
                    m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv;
                    moving = false;
                }
            } else {
                if (m_MoveVoice.isValid()) {
                    m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv;
                }
                moving = false;
            }
            if (moving && moveSeAllowed) {
                if (!m_MoveVoice.isValid()) {
                    m_MoveVoice = playSE(name, 1.0f, 0.0f);
                }
                m_MoveVoiceFadeTime = 0.0f;
                playing = true;
            }
        }
        if (!playing && m_MoveVoice.isValid()) {
            m_MoveVoiceFadeTime += m_Owner->m_Clock->m_Frames * 16.666666f;
            if (m_MoveVoiceFadeTime > 250.0f) {
                m_MoveVoice.Get<snd::Voice>()->Stop(snd::Fade(0), false);
                m_MoveVoice.clear();
            }
        }
        if (m_MoveVoice.isValid()) {
            f32 pitch = (nn::util::SinEst(nn::util::DegreeToRadian(m_MoveVoicePhase * 180.0f - 90.0f)) * 0.5f +
                         0.5f) *
                        pitchScale;
            m_MoveVoice.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
            f32 volume = m_MoveVoiceFadeTime / -250.0f + 1.0f;
            m_MoveVoice.Get<snd::Voice>()->SetVolume(volume, snd::Fade(0.0f));
        }
    };
    if (m_PartyMemberType == pouch::PARTY_CLOUD) {
        updateMoveSe("SE_CLDA_Move_lp", 300.0f, 500.0f, 1.0f);
    } else if (m_PartyMemberType == pouch::PARTY_VIVIAN) {
        updateMoveSe("SE_VVA_Move_lp", 250.0f, 400.0f, 0.2f);
    } else if (m_MoveVoice.isValid()) {
        StopMoveVoice(this);
    }
    if (m_DebugDraw) {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
    }
    if (m_DebugDrawFollowPath) {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        s32 i = 0;
        for (const Trace::TracePoint& pt : m_Trace.m_Path) {
            (void)pt;
            if (i++ >= 4) {
                SetDrawColor(nn::util::Color4f::ConstantRed);
            }
        }
    }
    if (!m_DebugDrawFollowRays) {
        return;
    }

    math::Vec3 dest = m_FollowDest;
    math::Vec3 pos = m_Position;
    CollisionSegment low(math::Vec3(pos.get_x(), pos.get_y() + 1.2f, pos.get_z()),
                         math::Vec3(dest.get_x(), pos.get_y() + 1.2f, dest.get_z()));
    CollisionSegment high(math::Vec3(pos.get_x(), pos.get_y() + 3.75f, pos.get_z()),
                          math::Vec3(dest.get_x(), pos.get_y() + 3.75f, dest.get_z()));

    f32 height = m_HitHeight;
    const nn::util::Color4f* wallColor = &nn::util::Color4f::ConstantWhite;
    if (!CheckSceneSegment(AssignedSegment(pos + math::Vec3(0.0f, 1.0f, 0.0f),
                                           dest + math::Vec3(0.0f, 1.0f, 0.0f)),
                           g_CollisionScene)) {
        wallColor = &nn::util::Color4f::ConstantRed;
        if (CheckSceneSegment(AssignedSegment(pos + math::Vec3(0.0f, height, 0.0f),
                                              dest + math::Vec3(0.0f, height, 0.0f)),
                              g_CollisionScene)) {
            wallColor = &nn::util::Color4f::ConstantWhite;
        }
    }

    bool lowHit;
    {
        CollisionResult res;
        lowHit = g_CollisionScene->checkSegment(&res, Reassigned(low), nullptr, getCollisionMask());
    }
    bool highHit;
    {
        CollisionResult res;
        highHit = g_CollisionScene->checkSegment(&res, Reassigned(high), nullptr, getCollisionMask());
    }

    dbg::g_DrawManager->m_Style->m_Enabled = false;
    SetDrawColor(*wallColor);
    SetDrawColor(lowHit ? nn::util::Color4f::ConstantWhite : nn::util::Color4f::ConstantBlue);
    SetDrawColor(highHit ? nn::util::Color4f::ConstantWhite : nn::util::Color4f::ConstantGreen);
}

/** The component T of a model, or null. */
// FAKE: a function of this file for gfx::FindComponent, which also passes on a null model.
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

/** Updates the paper model before the drawing; in the 8-bit look it takes over the animation's texture. */
void Party::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateBefore();
    if ((m_StyleFlags & chr::STYLE_DOT) != 0) {
        m_SlitModel->useDotTexture(m_ModelLoads);
    }
    base::Model* model = m_ModelLoads.m_Model.get();
    const char* modelName = m_ModelLoads.m_MotionSource->m_Files[model->m_CurrentObj].m_Name;
    std::string_view name(modelName, std::strlen(modelName));
    bool hasAnime = m_SlitModel->hasAnime(name);
    m_SlitModel->setAnimeEnabled(hasAnime);
    chr::SlitModelCtrl* slit = m_SlitModel;
    s32 mode = m_Pera->m_Type;
    applySystemFlag(&slit->m_Loads);
    applySystemFlag(&slit->m_Loads2);
    applySystemFlag(&slit->m_Loads3);
    bool showAfter = (mode != chr::PERA_SLIT);
    bool isSlit = (mode == chr::PERA_SLIT);
    applySystemFlag(&m_SlitModel->m_Loads4);
    m_SlitModel->update(m_ModelLoads, isSlit);
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::AfterReflectionComponent* comp = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        if (comp->m_Link != nullptr) {
            comp->m_Link->m_Target->m_Show = showAfter;
        }
    }
}

static const f32 DEG_TO_RAD = 0.017453292f;

/** An edge of a box: a corner and the vector to the other end. */
struct BoxEdge {
    math::Vec3 start;
    math::Vec3 dir;
};

/** Moves the partner and `chr` out of each other: `rate` of the way by moving `chr`. */
static inline void PushApart(Party* party, f32 range, f32 rate, chr::Chr* chr) {
    if (party->m_StrongStopResolve) {
        return;
    }
    math::Vec3 chrPos = chr->m_Position;
    math::Vec3 delta = party->m_Position - chrPos;
    f32 distRadius = (chr->m_HitWidth + party->m_HitWidth) * range;
    f32 distSq = delta.LengthSquared();
    if (!(distSq < distRadius * distRadius)) {
        return;
    }

    math::Vec3 dir = delta;
    if (distSq < 0.001f) {
        dir = math::Vec3(0.0f, 0.0f, -1.0f);
        math::RotateDir(dir, chr->m_Dir);
    } else {
        dir.set_y(0.0f);
        dir.Normalize();
    }

    math::Vec3 chrVel = chr->m_MoveVec;
    chrVel.set_y(0.0f);
    if (!(chrVel.LengthSquared() < 0.001f)) {
        chrVel.Normalize();
        if (dir.Dot(chrVel) > 0.99f) {
            math::RotateDir(dir, 30.0f);
        }
    }

    math::Vec3 offset = dir * (distRadius + 0.01f);
    if (rate > 0.0f) {
        math::Vec3 d = chrPos + offset - party->m_Position;
        party->m_Position.set_x(party->m_Position.get_x() + d.get_x() * (1.0f - rate));
        party->m_Position.set_z(party->m_Position.get_z() + d.get_z() * (1.0f - rate));
        math::Vec3 cd = party->m_Position - offset - chr->m_Position;
        chr->m_Position.set_x(chr->m_Position.get_x() + cd.get_x() * rate);
        chr->m_Position.set_z(chr->m_Position.get_z() + cd.get_z() * rate);
    } else {
        math::Vec3 from = party->m_Position;
        math::Vec3 d = chrPos + offset - from;
        party->m_Position.set_x(from.get_x() + d.get_x());
        party->m_Position.set_z(from.get_z() + d.get_z());
    }
}

/** npc::Manager::getNpcList's body. */
static inline std::list<npc::Npc*> ListNpcs(npc::Manager* manager) {
    std::list<npc::Npc*> list;
    for (chr::Chr& chr : manager->m_ChrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getChrType());
            list.push_back(type->isKindOf(npc::Npc::GetStaticType()) ? static_cast<npc::Npc*>(&chr) : nullptr);
        }
    }
    return list;
}

/**
 * The point of a box's surface nearest to `local` (in the box's space, `extent` its half size) and the way out
 * to it; false when `local` is farther than `radius`.
 */
static inline bool FindBoxSurface(const math::Vec3& local, f32 radius, const math::Vec3& extent,
                                  math::Vec3* point, math::Vec3* normal) {
    if (local.get_x() + radius < -extent.get_x() || extent.get_x() < local.get_x() - radius ||
        local.get_z() + radius < -extent.get_z() || extent.get_z() < local.get_z() - radius ||
        local.get_y() + radius < -extent.get_y() || extent.get_y() < local.get_y() - radius) {
        return false;
    }
    // FAKE: a branch hint, for the order of the cases (the edges, then the inside, then the front and back).
    if (__builtin_expect_with_probability(local.get_x() > -extent.get_x() && local.get_x() < extent.get_x() &&
                                              local.get_y() > -extent.get_y() && local.get_y() < extent.get_y() &&
                                              local.get_z() > -extent.get_z() && local.get_z() < extent.get_z(),
                                          1, 0.7)) {
        // Inside: out through the nearest side.
        f32 dx = std::fmin(extent.get_x() - local.get_x(), extent.get_x() + local.get_x());
        f32 dy = std::fmin(extent.get_y() - local.get_y(), extent.get_y() + local.get_y());
        f32 dz = std::fmin(extent.get_z() - local.get_z(), extent.get_z() + local.get_z());
        if (dx <= dy && dx <= dz) {
            if (local.get_x() > 0.0f) {
                point->set_x(extent.get_x());
                *normal = math::Vec3(1.0f, 0.0f, 0.0f);
            } else {
                point->set_x(-extent.get_x());
                *normal = math::Vec3(-1.0f, 0.0f, 0.0f);
            }
            point->set_y(local.get_y());
            point->set_z(local.get_z());
        } else if (dy <= dx && dy <= dz) {
            if (local.get_y() > 0.0f) {
                point->set_y(extent.get_y());
                *normal = math::Vec3(0.0f, 1.0f, 0.0f);
            } else {
                point->set_y(-extent.get_y());
                *normal = math::Vec3(0.0f, -1.0f, 0.0f);
            }
            point->set_x(local.get_x());
            point->set_z(local.get_z());
        } else {
            if (local.get_z() > 0.0f) {
                point->set_z(extent.get_z());
                *normal = math::Vec3(0.0f, 0.0f, 1.0f);
            } else {
                point->set_z(-extent.get_z());
                *normal = math::Vec3(0.0f, 0.0f, -1.0f);
            }
            point->set_x(local.get_x());
            point->set_y(local.get_y());
        }
    } else if (local.get_y() >= -extent.get_y() && local.get_y() <= extent.get_y() &&
               local.get_z() >= -extent.get_z() && local.get_z() <= extent.get_z()) {
        if (local.get_x() >= 0.0f) {
            *point = math::Vec3(extent.get_x(), local.get_y(), local.get_z());
            *normal = math::Vec3(1.0f, 0.0f, 0.0f);
        } else {
            *point = math::Vec3(-extent.get_x(), local.get_y(), local.get_z());
            *normal = math::Vec3(-1.0f, 0.0f, 0.0f);
        }
    } else if (local.get_x() >= -extent.get_x() && local.get_x() <= extent.get_x() &&
               local.get_z() >= -extent.get_z() && local.get_z() <= extent.get_z()) {
        if (local.get_y() >= 0.0f) {
            *point = math::Vec3(local.get_x(), extent.get_y(), local.get_z());
            *normal = math::Vec3(0.0f, 1.0f, 0.0f);
        } else {
            *point = math::Vec3(local.get_x(), -extent.get_y(), local.get_z());
            *normal = math::Vec3(0.0f, -1.0f, 0.0f);
        }
    } else if (local.get_x() >= -extent.get_x() && local.get_x() <= extent.get_x() &&
               local.get_y() >= -extent.get_y() && local.get_y() <= extent.get_y()) {
        if (local.get_z() >= 0.0f) {
            *point = math::Vec3(local.get_x(), local.get_y(), extent.get_z());
            *normal = math::Vec3(0.0f, 0.0f, 1.0f);
        } else {
            *point = math::Vec3(local.get_x(), local.get_y(), -extent.get_z());
            *normal = math::Vec3(0.0f, 0.0f, -1.0f);
        }
    } else {
        // Beside an edge: the nearest one within the partner's radius.
        f32 radiusSq = radius * radius;
        f32 ex = extent.get_x();
        f32 ey = extent.get_y();
        f32 ez = extent.get_z();
        math::Vec3 size = extent + extent;
        math::Vec3 rightTopFront(ex, ey, ez);
        math::Vec3 rightTopBack(ex, ey, -ez);
        math::Vec3 leftTopFront(-ex, ey, ez);
        math::Vec3 leftTopBack(-ex, ey, -ez);
        math::Vec3 rightBottomFront(ex, -ey, ez);
        math::Vec3 rightBottomBack(ex, -ey, -ez);
        math::Vec3 leftBottomFront(-ex, -ey, ez);
        math::Vec3 leftBottomBack(-ex, -ey, -ez);
        // The box's twelve edges: a corner and the way to the next.
        const BoxEdge edges[12] = {
            {leftTopFront, math::Vec3(size.get_x(), 0.0f, 0.0f)},
            {leftTopBack, math::Vec3(size.get_x(), 0.0f, 0.0f)},
            {leftBottomFront, math::Vec3(size.get_x(), 0.0f, 0.0f)},
            {leftBottomBack, math::Vec3(size.get_x(), 0.0f, 0.0f)},
            {rightBottomFront, math::Vec3(0.0f, size.get_y(), 0.0f)},
            {rightBottomBack, math::Vec3(0.0f, size.get_y(), 0.0f)},
            {leftBottomFront, math::Vec3(0.0f, size.get_y(), 0.0f)},
            {leftBottomBack, math::Vec3(0.0f, size.get_y(), 0.0f)},
            {rightTopBack, math::Vec3(0.0f, 0.0f, size.get_z())},
            {leftTopBack, math::Vec3(0.0f, 0.0f, size.get_z())},
            {rightBottomBack, math::Vec3(0.0f, 0.0f, size.get_z())},
            {leftBottomBack, math::Vec3(0.0f, 0.0f, size.get_z())},
        };
        f32 best = std::numeric_limits<f32>::max();
        bool near = false;
        for (u64 i = 0; i < 12; i++) {
            // BUG: the point is projected on the corner's vector, not on the way along the edge, and divided by the
            // length of `toPos`, so `nearest` is not the nearest point of the edge.
            math::Vec3 toPos = local - edges[i].start;
            f32 t = edges[i].start.Dot(toPos) / toPos.LengthSquared();
            t = std::fmin(std::fmax(t, 0.0f), 1.0f);
            math::Vec3 nearest = edges[i].start + edges[i].dir * t;
            if (math::Vec3Static::DistanceSquared(nearest, local) < radiusSq) {
                math::Vec3 out = local - nearest;
                f32 distSq = math::Vec3Static::DistanceSquared(local, nearest);
                if (distSq < best) {
                    best = distSq;
                    *point = nearest;
                    *normal = out;
                    near = true;
                }
            }
        }
        return near;
    }
    return true;
}

/**
 * Moves the partner. It is pushed away from NPCs, the other partners and Mario, and out of the boxes labelled
 * "Party"; then its hit shapes turn with it.
 */
void Party::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateMove();
    m_KouraHitChr = chr::ChrHandle();
    player::Player* mario = player::g_Manager->find("mario");
    bool resolve = false;
    if (!m_NoFollowMove) {
        bool busy = IsCommandRunning(this);
        if ((player::g_Manager->find("mario")->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) == 0 && !busy && mario->canAct() &&
            m_HitShape->isEnabled()) {
            resolve = true;
        }
    }
    if (resolve || m_StopResolve || m_StrongStopResolve) {
        for (npc::Npc*& npc : ListNpcs(npc::g_Manager)) {
            collision::hit::ShapeObj* npcShape =
                npc->m_HitShape->FindShape(".");
            if ((npcShape->m_BlocksMask & collision::hit::SHAPE_GROUP_PARTY) != 0 && npc->m_HitShape->isEnabled()) {
                PushApart(this, 0.4f, m_StrongStopResolve ? 1.0f : 0.0f, npc);
            }
        }
        if ((mario->m_Flags->action & (player::ACTION_KOURA_ATTACK_HOLD | player::ACTION_BARREL_MOVE)) == 0) {
            for (Party* party : GetPartyListCopy(party::g_Manager)) {
                if (party != this && party->m_HitShape->isEnabled()) {
                    PushApart(this, 0.45f, m_StrongStopResolve ? 1.0f : 0.5f, party);
                }
            }
        } else if (m_PartyMemberType <= pouch::PARTY_CHUCHULINA) {
            for (Party* party : GetPartyListCopy(party::g_Manager)) {
                if (party != this) {
                    separateFrom(0.45f, 0.5f, party, false);
                }
            }
        }
        separateFrom(0.4f, 0.0f, mario, true);
    }

    // Out of the "Party" boxes: to the nearest point of their surfaces.
    if (!m_NoFollowMove && mario->canAct()) {
        f32 bestDist = std::numeric_limits<f32>::max();
        bool found = false;
        math::Vec3 pos = m_Position;
        math::Vec3 bestPos(0.0f, 0.0f, 0.0f);
        math::Vec3 bestNormal(0.0f, 0.0f, 0.0f);
        for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
            if (entry.m_Shape == nullptr || entry.m_Label != "Party" ||
                entry.m_Shape->m_ShapeKind != collision::hit::SHAPE_KIND_OBB) {
                continue;
            }
            const collision::shape::OBB& box = entry.m_Shape->GetShape<collision::shape::OBB>();
            math::Mtx43 toLocal = math::Mtx43::Identity();
            toLocal = math::Mtx43::MakeTranspose(box.matrix);
            math::Vec3 center(0.0f, m_HitHeight * 0.5f, 0.0f);
            math::Vec3 local;
            local = toLocal.TransformNormal(pos - box.GetCenter() + center);
            math::Vec3 point(0.0f, 0.0f, 0.0f);
            math::Vec3 normal(0.0f, 0.0f, 0.0f);
            f32 radius = m_HitWidth * 0.5f;
            const math::Vec3& extent = box.extent;
            if (!FindBoxSurface(local, radius, extent, &point, &normal)) {
                continue;
            }
            math::Vec3 worldPoint;
            // FAKE: `point` and `normal` are passed as copies.
            worldPoint = box.matrix.Transform(math::Vec3(point));
            f32 dist = math::Vec3Static::DistanceSquared(pos, worldPoint);
            if (dist < bestDist) {
                bestDist = dist;
                bestNormal = box.matrix.TransformNormal(math::Vec3(normal));
                bestPos = worldPoint - center;
                found = true;
            }
        }
        if (found) {
            bestNormal.Normalize();
            m_Position = bestPos + bestNormal * m_HitWidth * 0.501f;
        }
    }

    // The hit shapes turn with the partner.
    collision::hit::ShapeObj* thinHammer =
        m_HitShape->FindShape("thin_hammerhit");
    if (thinHammer->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        thinHammer->MarkChanged();
        thinHammer->GetShape<collision::shape::YAOBB>().matrix.SetRotate(
            math::Vec3(0.0f, m_Direction.m_Dir * DEG_TO_RAD, 0.0f));
    }

    // The wind reaches past the "Lct_EF" bone.
    f32 windDist = 6.5f;
    base::Model* model = m_ModelLoads.m_Model.operator->();
    gfx::lct::Manager* locators = model->m_Objs.data()[model->m_CurrentObj]->obj->m_Locators.get();
    s32 boneIdx = gfx::lct::FindBoneIndex(locators->m_Skeleton, "Lct_EF");
    if (boneIdx >= 0) {
        math::Vec3 bonePos(locators->m_Skeleton->GetWorldMtxArray()[boneIdx]._m.val[3]);
        windDist = math::Vec3Static::XZ_Distance(bonePos, m_Position) * 0.9f + 6.5f;
    }
    collision::hit::ShapeObj* windHit =
        m_HitShape->FindShape("wind_hit");
    if (windHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        windHit->MarkChanged();
        math::Vec3 offset(m_Direction.isLeft() ? -windDist : windDist, 1.25f, 0.0f);
        math::RotateDir(offset, m_ModelLoads.m_Model->getCamAngle());
        windHit->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeRotation(math::Vec3(0.0f, m_Direction.m_Dir * DEG_TO_RAD, 0.0f)) *
            math::Mtx43::MakeTranslation(offset);
    }

    collision::hit::ShapeObj* kouraHit =
        m_HitShape->FindShape("koura_hit");
    if (kouraHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        kouraHit->MarkChanged();
        kouraHit->GetShape<collision::shape::YAOBB>().matrix.SetRotate(
            math::Vec3(0.0f, m_Direction.m_Dir * DEG_TO_RAD, 0.0f));
    }

    collision::hit::ShapeObj* blastHit =
        m_HitShape->FindShape("blast_hit");
    if (blastHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        blastHit->MarkChanged();
        blastHit->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeRotation(math::Vec3(0.0f, m_Direction.m_Dir * DEG_TO_RAD, 0.0f)) *
            math::Mtx43::MakeTranslation(math::Vec3(0.0f, 0.0f, 0.0f));
    }
}

void Party::separateFrom(f32 range, f32 rate, chr::Chr* chr, bool keepCount) {
    if (!chr->m_HitShape->isEnabled()) {
        return;
    }

    math::Vec3 chrPos = chr->m_Position;
    math::Vec3 delta = m_Position - chrPos;
    f32 pushRate = m_StrongStopResolve ? 1.0f : rate;
    f32 distRadius = (chr->m_HitWidth + m_HitWidth) * range;
    f32 distSq = delta.LengthSquared();

    if (!(distSq < distRadius * distRadius)) {
        if (keepCount) {
            m_SeparateTime = 0;
        }
        m_SeparateDistance = 0.0f;
        m_Separating = false;
        return;
    }

    math::Vec3 dir = delta;
    if (distSq < 0.001f) {
        f32 rad = nn::util::DegreeToRadian(chr->m_Dir);
        f32 s = sinf(rad);
        f32 c = cosf(rad);
        math::Vec3 base(0.0f, 0.0f, -1.0f);
        dir = math::Vec3(base.get_x() * c - base.get_z() * s, 0.0f, base.get_x() * s + base.get_z() * c);
    } else {
        dir.set_y(0.0f);
        dir.Normalize();
    }

    math::Vec3 chrVel = chr->m_MoveVec;
    chrVel.set_y(0.0f);
    if (!(chrVel.LengthSquared() < 0.001f)) {
        chrVel.Normalize();
        if (dir.Dot(chrVel) > 0.99f) {
            f32 rad = nn::util::DegreeToRadian(30.0f);
            f32 s = sinf(rad);
            f32 c = cosf(rad);
            f32 nx = c * dir.get_x() - s * dir.get_z();
            f32 nz = s * dir.get_x() + c * dir.get_z();
            dir.set_x(nx);
            dir.set_z(nz);
        }
    }

    if (pushRate > 0.0f) {
        math::Vec3 v1 = chr->m_MoveVec;
        v1.set_y(0.0f);
        f32 dist = (chr->m_Position - m_Position).Length();
        // both the partner and the leader must be moving
        bool still = v1.LengthSquared() < 0.001f;
        if (!still) {
            math::Vec3 v2 = m_MoveVec;
            v2.set_y(0.0f);
            still = v2.LengthSquared() < 0.001f;
        }
        if (still) {
            m_Separating |= m_SeparateDistance > dist;
        }
        m_SeparateDistance = dist;
        if (m_Separating) {
            if (chr->m_MoveSpeed > 0.0f) {
                m_Separating = false;
                m_SeparateDistance = 0.0f;
            } else {
                distRadius = (m_Position - chr->m_Position).Length() + 0.1f;
            }
        }

        math::Vec3 offset = dir * (distRadius + 0.01f);
        math::Vec3 targetPos = chrPos + offset;
        math::Vec3 d = targetPos - m_Position;
        m_Position.set_x(m_Position.get_x() + d.get_x() * (1.0f - pushRate));
        m_Position.set_z(m_Position.get_z() + d.get_z() * (1.0f - pushRate));
        math::Vec3 chrTarget = m_Position - offset;
        math::Vec3 cd = chrTarget - chr->m_Position;
        chr->m_Position.set_x(chr->m_Position.get_x() + cd.get_x() * pushRate);
        chr->m_Position.set_z(chr->m_Position.get_z() + cd.get_z() * pushRate);
    } else {
        math::Vec3 targetPos = chrPos + dir * (distRadius + 0.01f);
        if (keepCount) {
            if (m_SeparateTime <= 29) {
                m_SeparateTime++;
                math::Vec3 d = targetPos - m_Position;
                m_Position.set_x(m_Position.get_x() + d.get_x() * 0.2f);
                m_Position.set_z(m_Position.get_z() + d.get_z() * 0.2f);
            }
        } else {
            math::Vec3 d = targetPos - m_Position;
            m_Position.set_x(m_Position.get_x() + d.get_x());
            m_Position.set_z(m_Position.get_z() + d.get_z());
        }
    }
}

/** The shape called `name` of the partner's hit shape. */
static inline collision::hit::ShapeObj* FindShape(Party* party, std::string_view name) {
    return party->m_HitShape->FindShape(name);
}

/** Sets how the map's small objects (grass, scraps) answer to what touches them. */
static inline void SetInfluenceMode(gfx::GobjManager* gobj, s32 mode) {
    gobj->m_InfluenceMode = mode;
}

/** Empties the path of `trace` and frees all its points. */
static inline void ResetTrace(Trace& trace) {
    trace.m_Path.clear();
    trace.m_Free.clear();
    for (s32 i = 0; i < Trace::POINT_COUNT; i++) {
        trace.m_Free.push_back(trace.m_Points[i]);
    }
    trace.m_Count = 0;
    trace.m_Restarted = false;
}

/** Whether `player` has stopped to wait and is not starting again. */
static inline bool IsStopWaiting(const player::Player* player) {
    return player != nullptr && player->m_StopWait->stopped && !player->m_StopWait->restarting;
}

/** Whether `shape` and the object it belongs to take part in the hits. */
static inline bool IsShapeEnabled(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || (shape->m_Owner->m_Enabled && shape->m_Owner->m_Active)) && shape->m_Enabled;
}

/** Bends the grass within `radius` of `pos` for `frames` frames. */
static inline void InfluenceGrass(gfx::GobjManager* gobj, const math::Vec3& pos, f32 radius, s32 frames) {
    if (gfx::GrassDrawObj* grass = gobj->m_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
        grass->addInfluencer(AsFloat3(pos), radius, frames);
    }
}

/** How far from itself the partner `partyId` bends the grass; 1.5 for the extra partners. */
static inline f32 GetGrassRadius(const gfx::GobjManager* gobj, s32 partyId) {
    return partyId < pouch::PARTY_COUNT ? gobj->m_MapParams[partyId + 1] : 1.5f;
}

/**
 * The partner's collision step: the idle action, the way it follows, keeping off Mario, the floor of a floating
 * partner, the shell's hits, the state's step, then the grass and the footprints.
 */
void Party::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }

    // FAKE: branch hints, for the order of the two ends.
    if (!isGrounded() ||
        (m_Target.isSecond &&
         __builtin_expect_with_probability(IsStopWaiting(static_cast<player::Player*>(m_Target.second)), 1, 0.51))) {
        m_StateTime = 0;
    } else if (!m_Target.isSecond &&
               __builtin_expect_with_probability(IsStopWaiting(static_cast<player::Player*>(m_Target.second)), 1, 0.51)) {
        m_StateTime = 0;
    } else {
        m_StateTime++;
    }

    // A partner that may be called reacts to the hammer, but not to the spinning one.
    if (isGrounded() && !player::Player::isRunning(m_ActionContext) && canBeCalled() &&
        (m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_HAMMER) != 0) {
        player::Player* mario = fld::g_Instance->m_PlayerManager->find("mario");
        if (mario == nullptr || mario->m_StateManager->m_Current == nullptr ||
            mario->m_StateManager->m_Current->m_Id != player::STATE_KAITEN_HAMMER_SWING) {
            startAction(ACTION_HAMMER_HIT, false, false);
            if (m_ActionId != -1 && m_ActionContext.get() != nullptr) {
                as::g_Manager->executeContext(m_ActionContext);
                if (m_Access != nullptr && m_Access->balloonType != 0) {
                    m_HitCheckFlags &= ~chr::CHECK_FLG_PLAYER_ACCESS;
                }
                if (!player::Player::isRunning(m_ActionContext)) {
                    m_Action.m_Current = false;
                    m_ActionWait.m_Current = false;
                    m_ActionId = -1;
                }
            }
        }
    }

    // The partner goes straight for its target, and its path is emptied, while the target does so itself, stands in a
    // "Party" area or is in its damage event.
    bool resetPath = false;
    const bool isSecond = m_Target.isSecond;
    if (!isSecond) {
        if (Party* target = static_cast<Party*>(m_Target.first)) {
            m_DirectFollow = target->m_DirectFollow;
            resetPath = player::Player::isRunning(target->m_DamageEvent);
        }
    } else {
        if (player::Player* target = static_cast<player::Player*>(m_Target.second)) {
            m_DirectFollow = target->m_InPartyArea;
            resetPath = target->m_InDamageEvent || player::Player::isRunning(target->m_DamageEvent) ||
                        player::Player::isRunning(target->m_SystemCtrlEvent);
        }
    }

    if (resetPath) {
        m_DirectFollow = true;
        ResetTrace(m_Trace);
    } else {
        // FAKE: keeps the loads of the target and of m_DirectFollow apart from those above.
        FAKE_BARRIER();
        if (m_DirectFollow) {
            ResetTrace(m_Trace);
        } else if (isSecond) {
            if (m_Target.second != nullptr) {
                m_Trace.add(m_Target.second, this, player::Player::isRunning(m_ActionContext));
            }
        } else {
            if (m_Target.first != nullptr) {
                m_Trace.add(m_Target.first, this, player::Player::isRunning(m_ActionContext));
            }
        }
    }

    if (m_CorrectOverlapPlayer) {
        bool busy = !canBeCalled();
        if (m_PartyMemberType <= pouch::PARTY_CHUCHULINA) {
            switch (m_PartyMemberType) {
            case pouch::PARTY_CLOUD: {
                player::Player* mario = player::GetMario();
                if (!busy) {
                    correctOverlap(mario, 0.8f, 1.2f, false, true, false);
                } else {
                    correctOverlap(mario, 0.1f, 1.2f, false, true, false);
                }
                break;
            }
            case pouch::PARTY_BARREL:
                correctOverlap(player::GetMario(), 0.8f, 1.2f, false, true, false);
                break;
            default:
                correctOverlap(player::GetMario(), 0.4f, 1.2f, busy, false, false);
                break;
            }
        } else {
            player::Player* mario = player::GetMario();
            Party* followed = party::g_Manager->m_Following;
            if (followed == nullptr || math::Vec3Static::XZ_Distance(m_Position, mario->m_Position) <
                                           math::Vec3Static::XZ_Distance(m_Position, followed->m_Position)) {
                correctOverlap(player::GetMario(), 0.8f, 1.2f, busy, false, false);
            } else {
                correctOverlap(followed, 0.8f, 1.2f, busy, false, false);
            }
        }
    }

    chr::Chr::updateHit();

    if (m_Data != nullptr && m_Data->floating) {
        bool running = IsCommandRunning(this);
        bool damaged = (m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0;
        if ((player::GetMario()->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) == 0 &&
            !running && !m_NoFollowMove && !damaged && m_PartyMemberType == pouch::PARTY_CLOUD) {
            CollisionSegment seg;
            CollisionResult res;
            seg.m_Start = m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
            seg.m_End = m_Position;
            if (g_CollisionScene->checkSegment(&res, seg, nullptr, getCollisionMask()) &&
                static_cast<s16>(res.m_Hit.m_Mesh) >= 0) {
                m_Position.set_y(res.m_Hit.m_Pos.get_y());
            }
        }
    }

    if ((m_StateManager->m_Current->m_Id & ~1) == STATE_WALK) {  // walks or dashes
        if (m_FollowHistory.size() > 30) {
            m_FollowHistory.pop_front();
        }
        m_FollowHistory.push_back(math::Vec3(m_Position._v));
    } else {
        m_FollowHistory.clear();
    }

    collision::object::ObjRoot* hitRoot = m_HitShape;
    const std::string_view KOURA_HIT = "koura_hit";
    for (collision::hit::HitInfoUnit* pair : hitRoot->m_HitInfos.m_Units) {
        if (pair->m_Other != nullptr && pair->m_Other->m_Name == KOURA_HIT && pair->m_Self != nullptr &&
            pair->m_Self->m_Owner != nullptr) {
            m_KouraHitChr.assign(pair->m_Self->m_Owner->m_Chr);
        }
        if (pair->m_Self != nullptr && pair->m_Self->m_Name == KOURA_HIT && pair->m_Other != nullptr &&
            pair->m_Other->m_Owner != nullptr) {
            m_KouraHitChr.assign(pair->m_Other->m_Owner->m_Chr);
        }
    }

    m_StateManager->postCollision();

    if ((m_StatusFlags & chr::STATUS_GROUND) != 0 && isVisible()) {
        s32 partyId = pouch::GetPartyId(m_Name);
        gfx::GobjManager* gobj = gfx::g_Manager->m_GobjManager;
        f32 radius = GetGrassRadius(gobj, partyId);
        math::Vec3 pos;
        gfx::CopyInfluencerPos(pos, m_Position);
        InfluenceGrass(gobj, pos, radius, 1);
    }

    collision::hit::ShapeObj* koura = FindShape(this, "koura_hit");
    if (koura->m_Active && IsShapeEnabled(koura)) {
        s32 partyId = pouch::GetPartyId(m_Name);
        gfx::GobjManager* gobj = gfx::g_Manager->m_GobjManager;
        f32 radius = GetGrassRadius(gobj, partyId);
        math::Vec3 pos;
        gfx::CopyInfluencerPos(pos, m_Position);
        InfluenceGrass(gobj, pos, radius, 16);
    }

    collision::hit::ShapeObj* wind = FindShape(this, "wind_hit");
    if (wind->m_Active) {
        if (IsShapeEnabled(wind) && (sys::g_Counter & 1) != 0) {
            math::Vec3 offset = wind->m_BoundsCenter;
            offset.set_y(0.0f);
            InfluenceGrass(gfx::g_Manager->m_GobjManager, offset + m_Position, wind->m_BoundsRadius, 1);
        }
        SetInfluenceMode(gfx::g_Manager->m_GobjManager, !canBeCalled());
    }

    collision::hit::ShapeObj* blast = FindShape(this, "blast_hit");
    if (blast->m_Active && IsShapeEnabled(blast)) {
        InfluenceGrass(gfx::g_Manager->m_GobjManager, m_Position + blast->m_BoundsCenter, blast->m_BoundsRadius, 16);
    }

    if ((m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0) {
        const u32* material;
        if (m_SurfaceFound) {
            // FAKE: m_SurfaceMaterial is signed, the materials of the feet are not.
            material = reinterpret_cast<const u32*>(&m_SurfaceMaterial);
        } else if (isCheckToHitMapLower()) {
            material = &m_HitFootMaterials[1];
        } else {
            if ((m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_FLOAT)) != 0) {
                return;
            }
            material = &m_HitFootMaterials[0];
        }
        if (*material == COL_MATERIAL_SNOW && (m_StyleFlags & chr::STYLE_SLIT_MODE) == 0 && isVisible() &&
            !(m_MoveSpeed <= 0.0f)) {
            math::Vec3 pos = m_Position;
            m_Footprints->updateHit(pos, m_Dir, m_MoveSpeed);
        }
    }
}

void Party::onEvent(const chr::ChrEvent& event) {
    if (event.get<chr::color::OnSetBadgeColor>() != nullptr && m_SlitModel != nullptr) {
        m_SlitModel->replayAnime();
    }
}

/** Calls `func` for each of the partner's models. */
void Party::forEachModelLoads(const std::function<void(chr::ModelCtrl&)>& func) {
    func(m_ModelLoads);
    if (player::SubModel* slit = m_SlitModel) {
        func(slit->m_Loads);
        func(slit->m_Loads2);
        func(slit->m_Loads3);
        func(slit->m_Loads4);
    }
}

void Party::startWarpFollow() {
    if (m_FollowReset.get()) {
        startAction(ACTION_RESET_FOLLOW, true, false);
    }
}

/** Runs the action's script with the partner's name as its argument. */
static inline void RunActionScript(Party* party, const char* decl) {
    as::ContextHandle handle = party->runAction(decl);
    if (as::Context* ctx = party->m_ActionContext.get()) {
        as::string name(party->m_Name);
        ctx->m_ScriptContext->SetArgObject(0, &name);
    }
}

/** m_ActionContext.get() for startAction's result. */
// FAKE: hides the handle table's entry, so that it is read again here.
static inline as::Context* GetActionContext(const as::ContextHandle& handle) {
    u32 index = handle.m_Index;
    if (index == as::HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    FAKE_VALUE(index);
    as::HandleEntry& entry = as::g_HandleTable[index];
    if (entry.ptr == nullptr) {
        return nullptr;
    }
    return entry.serial == handle.m_Serial ? static_cast<as::Context*>(entry.ptr) : nullptr;
}

as::ContextHandle Party::startAction(s32 action, bool wait, bool flag) {
    m_ActionId = action;
    m_StopWaitGround.m_Current = flag;
    const std::string* decls = m_ActionDecls;
    RunActionScript(this, decls[static_cast<u32>(action)].c_str());
    if (wait && m_ActionId != -1 && m_ActionContext.get() != nullptr) {
        as::ContextHandle context = m_ActionContext;
        as::g_Manager->executeContext(context);
        if (m_Access != nullptr && m_Access->balloonType != 0) {
            m_HitCheckFlags &= ~chr::CHECK_FLG_PLAYER_ACCESS;
        }
        if (!player::Player::isRunning(m_ActionContext)) {
            m_Action.m_Current = false;
            m_ActionWait.m_Current = false;
            m_ActionId = -1;
        }
    }
    return as::ContextHandle(GetActionContext(m_ActionContext));
}

namespace state {

/** Ends the partner's jump, its hop up a step and its count of time in the air, as a state starts. */
void StopJump(Party* party) {
    {
        chr::HitObj hitObj(*party->m_HitObj);
        party->m_Jump.step = 0;
    }
    std::memset(party->m_Jump.params, 0, sizeof(party->m_Jump.params));
    party->m_Jump.falling = false;
    party->m_Jump.started = false;
    party->m_Following = false;
    party->m_StepJump = false;
    party->m_StepJumpUp = false;
    party->m_AirTime = 0;
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld

namespace collision {
namespace object {

/** Adds a part called `name` with a copy of `box`, in the group `group` and touching the groups `mask`. */
hit::ShapeObj* ObjRoot::addBox(std::string_view name, const Box& box, u32 group, u32 mask) {
    std::string partName(name);
    std::string_view sv(partName);
    hit::ShapeObj* raw = new hit::ShapeObj();
    // FAKE: the box is copied as the shape's own type (its matrix copy).
    new (&raw->GetShape<shape::YAOBB>())
        shape::YAOBB(*reinterpret_cast<const shape::YAOBB*>(&box));
    raw->m_ShapeKind = hit::SHAPE_KIND_YAOBB;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<shape::YAOBB>::s_Instance;
    std::unique_ptr<hit::ShapeObj> shape(raw);
    hit::ShapeObj* part = m_Shapes.AddShape(std::move(shape));
    m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = this;
    m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return part;
}

}  // namespace object
}  // namespace collision
