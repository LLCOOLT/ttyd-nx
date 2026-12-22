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
#include "wld/gfx_obj.h"
#include "wld/manager.h"

// The partner's script helpers (global statics in main; defined after Party::getModelAlpha).
static bool HasVoidFunction(as::ScriptHandle script, const char* name);
static void SetScriptFunc(wld::chr::ScriptFunc* func, const char* name, const char* altName, const char* defaultName,
                          as::ScriptHandle script);

namespace wld {
namespace fld {
namespace party {

std::list<Party*> Manager::getPartyList() const {
    return m_PartyList;
}

void Party::onUpdateBegin() {}

void Party::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

void Party::show() {
    m_Visible = true;
    if (player::GetMario()->isYoshiRide()) {
        return;
    }
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
}

void Party::hide() {
    m_Visible = false;
    if (player::GetMario()->isYoshiRide()) {
        return;
    }
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
}

void Party::updateDispModel(bool on) {
    if (!(m_StyleFlags & chr::STYLE_DOT)) {
        Chr::updateDispModel(on);
    }
}

bool Party::isDrawn() {
    base::State<Party>* current = m_StateManager->m_Current;
    if (current != nullptr && (current->m_Id == STATE_INIT || current->m_Id == STATE_STAY)) {
        return true;
    }
    return Chr::isDrawn();
}

math::Vec3 Party::getPos() {
    return player::GetMario()->getPos();
}

void* Party::getKeyControl() {
    return m_FloatState->keyControl;
}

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

bool Party::isBeginSlitMode() {
    State* state = m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_BEGIN_SLIT_MODE;
}

bool Party::isEndSlitMode() {
    State* state = m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_END_SLIT_MODE;
}

bool Party::isSlitMode() {
    if (!(m_StyleFlags & chr::STYLE_SLIT_MODE)) {
        return false;
    }
    return !isBeginSlitMode() && !isEndSlitMode();
}

void Party::switchAction(std::string funcName) {
    char decl[0x80];
    sprintf(decl, "void %s(string)", funcName.c_str());
    m_ActionDecls[1] = std::string(decl);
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

// The name of the context that runs function `func` of the partner called `name`.
static inline as::string ActionContextName(const char* name, const char* func) {
    char buf[256];
    sprintf(buf, "%s_%s", name, func);
    return as::string(buf);
}

// FAKE: the body of as::Manager::findScript, which main inlines into runAction; the manager's own
// is kept out of line for its other callers (src/as/context.cpp).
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

// Stops the running context named `name`, if a script of that name is loaded. A helper of its own:
// its handle is then the first of the caller's stack slots, as in main.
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
        m_ActionContext = as::g_Manager->createNamedContext(name, m_Script, decl, 0, 0x20, 2);
    } else if (as::g_Manager->findFunction(m_ScriptRes.getAs<res::ResScript>()->getScript(), decl) !=
               nullptr) {
        m_ActionContext = as::g_Manager->createNamedContext(
            name, m_ScriptRes.getAs<res::ResScript>()->getScript(), decl, 0, 0x20, 2);
    } else if (as::g_Manager->findFunction(mapScript, decl) != nullptr) {
        m_ActionContext = as::g_Manager->createNamedContext(name, mapScript, decl, 0, 0x20, 2);
    }
    return as::ContextHandle(m_ActionContext.get());
}

void Party::callParty() {
    if (m_FloatState->actionScript == nullptr) {
        return;
    }
    resetAction(false);
    std::string decl;
    decl = "void " + std::string(m_FloatState->actionNamespace) + "::" + "call_party(void)";
    as::string name = ActionContextName(m_Name, "command");
    if (as::g_Manager->findFunction(m_CommandFunc.m_Script, decl.c_str()) != nullptr) {
        m_Command =
            as::g_Manager->createNamedContext(name.c_str(), m_CommandFunc.m_Script, decl.c_str(), 0, 0x20, 2);
        if (m_Command.get() != nullptr) {
            as::g_Manager->executeContext(m_Command);
        }
    }
}

void Party::cancelAction() {
    if (m_FloatState->actionScript == nullptr) {
        return;
    }
    if (m_Command.get() != nullptr) {
        as::g_Manager->stopContext(m_Command, true);
    }
    if (m_CancelAction.get() != nullptr) {
        return;
    }
    std::string decl;
    decl = "void " + std::string(m_FloatState->actionNamespace) + "::" + "cancel_action(void)";
    as::string name = ActionContextName(m_Name, "cancel_action");
    if (as::g_Manager->findFunction(m_CancelFunc.m_Script, decl.c_str()) != nullptr) {
        m_CancelAction =
            as::g_Manager->createNamedContext(name.c_str(), m_CancelFunc.m_Script, decl.c_str(), 0, 0x20, 2);
        if (m_CancelAction.get() != nullptr) {
            as::g_Manager->executeContext(m_CancelAction);
        }
    }
}

void Party::startStayEvent() {
    if (m_FloatState->actionScript == nullptr) {
        return;
    }
    as::Context* event = m_StayEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    std::string decl;
    decl = "void " + std::string(m_FloatState->actionNamespace) + "::" + "stay_event(void)";
    as::string name = ActionContextName(m_Name, "stay_event");
    if (as::g_Manager->findFunction(m_StayFunc.m_Script, decl.c_str()) != nullptr) {
        m_StayEvent =
            as::g_Manager->createNamedContext(name.c_str(), m_StayFunc.m_Script, decl.c_str(), 0, 0x10, 2);
    }
}

void Party::forceCancelAction() {
    if (m_FloatState->actionScript == nullptr) {
        return;
    }
    if (m_Command.get() != nullptr) {
        as::g_Manager->stopContext(m_Command, true);
    }
    if (m_CancelAction.get() != nullptr) {
        as::g_Manager->stopContext(m_CancelAction, true);
    }
    std::string decl;
    decl = "void " + std::string(m_FloatState->actionNamespace) + "::" + "force_cancel_action(void)";
    as::string name = ActionContextName(m_Name, "force_cancel_action");
    if (as::g_Manager->findFunction(m_CancelFunc.m_Script, decl.c_str()) != nullptr) {
        m_CancelAction =
            as::g_Manager->createNamedContext(name.c_str(), m_CancelFunc.m_Script, decl.c_str(), 0, 0x20, 2);
        if (m_CancelAction.get() != nullptr) {
            as::g_Manager->executeContext(m_CancelAction);
        }
    }
}

#define RUN_DAMAGE_EVENT(nameFormat, utilDecl, func, preAction, setup)                                         \
    if (m_DamageEventStarted) {                                                                                \
        return;                                                                                                \
    }                                                                                                          \
    m_DamageEventStarted = true;                                                                               \
    preAction;                                                                                                 \
    forceCancelAction();                                                                                       \
    if (m_FloatState->actionScript != nullptr && m_SubCommand.get() != nullptr) {                              \
        as::g_Manager->stopContext(m_SubCommand, true);                                                        \
    }                                                                                                          \
    if (m_PartyMemberType < pouch::PARTY_COUNT) {                                                              \
        player::Player* mario = player::GetMario();                                                            \
        as::Context* event = mario->m_PartyEvent.get();                                                        \
        if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {                                \
            as::g_Manager->stopContext(mario->m_PartyEvent, true);                                             \
            mario->m_PartyEvent.reset();                                                                       \
        }                                                                                                      \
    }                                                                                                          \
    char name[256];                                                                                            \
    sprintf(name, nameFormat, m_Name);                                                                         \
    std::string decl;                                                                                          \
    const char* ns = m_FloatState->actionNamespace;                                                            \
    if (ns == nullptr) {                                                                                       \
        decl = utilDecl;                                                                                       \
    } else {                                                                                                   \
        decl = "void " + std::string(ns) + "::" + func;                                                        \
    }                                                                                                          \
    if (m_Script.get() != nullptr && as::g_Manager->findFunction(m_Script, decl.c_str()) != nullptr) {         \
        m_DamageEvent = as::g_Manager->createNamedContext(name, m_Script, decl.c_str(), 0, 0x10, 2);           \
    } else if (m_ScriptRes.get() != nullptr &&                                                                 \
               as::g_Manager->findFunction(m_ScriptRes.getAs<res::ResScript>()->getScript(), decl.c_str()) !=  \
                   nullptr) {                                                                                  \
        m_DamageEvent = as::g_Manager->createNamedContext(                                                     \
            name, m_ScriptRes.getAs<res::ResScript>()->getScript(), decl.c_str(), 0, 0x10, 2);                 \
    } else if (as::g_Manager->findFunction(                                                                    \
                   res::ResHandle(fld::g_Manager->m_ScriptRes.get()).getAs<res::ResScript>()->getScript(),     \
                   decl.c_str()) != nullptr) {                                                                 \
        m_DamageEvent = as::g_Manager->createNamedContext(                                                     \
            name, res::ResHandle(fld::g_Manager->m_ScriptRes.get()).getAs<res::ResScript>()->getScript(),      \
            decl.c_str(), 0, 0x10, 2);                                                                         \
    }                                                                                                          \
    if (as::Context* context = m_DamageEvent.get()) {                                                          \
        context->m_Party = util::Handle<Party>(this);                                                          \
        setup;                                                                                                 \
        as::g_Manager->executeContext(m_DamageEvent);                                                          \
    }

// 0x7100430fdc
void Party::damageToge() {
    RUN_DAMAGE_EVENT("%s_damageToge", "void party::util::damage_toge(void)", "damage_toge(void)", {}, {});
}

// 0x7100431aa8
void Party::damageWaterDeep() {
    RUN_DAMAGE_EVENT("%s_damageWaterDeep", "void party::util::damage_water_deep(void)", "damage_water_deep(void)", {},
                     {});
}

// 0x7100432574
void Party::damageKnockBack(f32 dir) {
    RUN_DAMAGE_EVENT("%s_damageKnockBack", "void party::util::damage_knockback(float dir)",
                     "damage_knockback(float dir)", {},
                     { m_DamageEvent.get()->m_ScriptContext->SetArgFloat(0, dir); });
}

// 0x710043307c
void Party::damageYoko() {
    RUN_DAMAGE_EVENT("%s_damageYoko", "void party::util::damage_yoko(void)", "damage_yoko(void)", {}, {});
}

// 0x7100433b48
void Party::damageToge(const math::Vec3& returnPos) {
    RUN_DAMAGE_EVENT("%s_damageToge", "void party::util::damage_toge(float x, float y, float z)",
                     "damage_toge(float x, float y, float z)", {}, {
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(0, returnPos.get_x());
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(1, returnPos.get_y());
                         m_DamageEvent.get()->m_ScriptContext->SetArgFloat(2, returnPos.get_z());
                     });
}

// 0x71004346a8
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

// 0x71004351ac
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

// 0x7100435dd8
void Party::damageFire() {
    RUN_DAMAGE_EVENT("%s_damageFire", "void party::util::damage_fire(void)", "damage_fire(void)", {}, {});
}

#undef RUN_DAMAGE_EVENT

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
    // Written as "not (busy or running)": callers that branch on !canBeCalled() then test `running`
    // itself (tbnz) instead of its negation (cbnz).
    return !((player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) != 0 ||
             running);
}

// The partners whose collision differs: Koops (his shell) and Flurrie.
static const s32 PARTY_KOOPS = 2;
static const s32 PARTY_FLURRIE = 5;
// Mario's action bit that keeps Koops's shell on the floor kinds (not named yet).
static const u32 ACTION_KOOPS_HOLD = 0x2000;

// The collision kinds of a partner's tests, and the variants Koops, Flurrie and the slit mode use.
static const u64 PARTY_COLLISION_MASK = 0x0212b6e080318b0dULL;
static const u64 KOOPS_COLLISION_MASK = 0x0212b6f088118b0dULL;
static const u64 KOOPS_HOLD_COLLISION_MASK = 0x0212b6e088118b0dULL;
static const u64 FLURRIE_COLLISION_KEEP = 0x0212b6b088318b0dULL;
static const u64 FLURRIE_COLLISION_ADD = 0x100000000ULL;
static const u64 SLIT_COLLISION_KEEP = 0x0212b6f188318a0dULL;
static const u64 SLIT_COLLISION_ADD = 0x4000000000000ULL;

// The segment test against the map's mesh.
static inline bool CheckMapSegment(const CollisionSegment& segment, CollisionResult* result) {
    CollisionMap* map = g_CollisionScene->m_Scene;
    if (map->m_Tree == nullptr) {
        return false;
    }
    u64 filter = 0;
    map->m_Tree->checkSegmentScene(segment, result, &filter, nullptr, 0, 0);
    return result->m_Object != nullptr;
}

// A segment whose ends are assigned (Vec3::operator= clears the w lane).
static inline CollisionSegment AssignedSegment(const math::Vec3& start, const math::Vec3& end) {
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    return segment;
}

// The same segment assigned again end by end (main keeps both the built ends and the assignment's
// lane writes).
static inline CollisionSegment Reassigned(const CollisionSegment& in) {
    return AssignedSegment(in.m_Start, in.m_End);
}


// 0x710042dd1c
bool Party::checkFollowJump() {
    if (m_FloatState != nullptr && m_FloatState->floating) {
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
        // FAKE: the wall result's storage is declared before the floor result and built after it
        // (docs/FAKES.md), so its slot comes first and it stays live over the floor test.
        alignas(CollisionResult) u8 wallStore[sizeof(CollisionResult)];
        CollisionResult floor;
        CollisionResult* wall = new (wallStore) CollisionResult;
        blocked = CheckMapSegment(AssignedSegment(pos + math::Vec3(0.0f, 1.0f, 0.0f),
                                                  dest + math::Vec3(0.0f, 1.0f, 0.0f)), wall);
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
            // FAKE: an opaque true made before the store (docs/FAKES.md), so its mov is scheduled in
            // the arm and the arm's return is not tail-merged with the last one.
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
    if (__builtin_expect(!(diff.get_y() > 0.0f) || !(diff.get_y() / diff.Length() > 10.0f), 0)) {
        return false;
    }
    FAKE_BARRIER();
    return true;
}

// Tests the way from `from` to `to` against the map at one and two and a half units up; what it
// finds is not used (0x710042e120).
// 0x710042e120
// The map segment test with a result of its own, the scene passed in (main loads the scene's
// pointer before the result is built).
static inline bool CheckSceneSegment(const CollisionSegment& segment, CollisionWorld* scene) {
    CollisionResult result;
    scene = reinterpret_cast<CollisionWorld*>(__builtin_annotation(reinterpret_cast<uintptr_t>(scene), "fake"));
    CollisionMap* map = scene->m_Scene;
    if (map->m_Tree == nullptr) {
        return false;
    }
    u64 filter = 0;
    map->m_Tree->checkSegmentScene(segment, &result, &filter, nullptr, 0, 0);
    return result.m_Object != nullptr;
}

static void CheckWallBetween(const math::Vec3& from, const math::Vec3& to) {
    {
        if (CheckSceneSegment(AssignedSegment(from + math::Vec3(0.0f, 1.0f, 0.0f), to + math::Vec3(0.0f, 1.0f, 0.0f)), g_CollisionScene)) {
            return;
        }
    }
    CollisionResult high;
    CheckMapSegment(AssignedSegment(from + math::Vec3(0.0f, 2.5f, 0.0f), to + math::Vec3(0.0f, 2.5f, 0.0f)), &high);
}

// 0x710042e24c
bool Party::isHiddenFollowing() {
    if (isDrawn() || !m_Following) {
        return false;
    }
    if (m_FloatState != nullptr && m_FloatState->floating) {
        return false;
    }
    return m_Jump.falling;
}

// 0x710042e2a8
bool Party::isOutOfScreen() {
    // Default-constructed then assigned: the copy keeps lane 3 zeroed (mov v.s[3], wzr).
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

// 0x710042e550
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

// 0x710042ed8c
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
    if (isDrawn()) {
        point.mode = 0;
    } else if (isCulled()) {
        point.mode = 2;
    } else {
        point.mode = 1;
    }
    // FAKE: a value barrier on the point (docs/FAKES.md): main keeps only the point across the virtual
    // calls and forms its list node (point + 8) again for push_front.
    Trace::TracePoint* head = &point;
    FAKE_VALUE(head);
    m_Trace.m_Path.push_front(*head);
    m_FollowDest = math::Vec3(m_Position.get_x(), m_Position.get_y(), m_Position.get_z());
}

// The three words of a std::vector<std::string> (libc++).
struct StringVectorWords {
    std::string* m_Begin;
    std::string* m_End;
    std::string* m_Cap;
};

// 0x710042e7dc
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
    // FAKE (docs/FAKES.md): names.clear() written out at the end, on the list's begin and end words.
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
            // FAKE: two new values, the end the older one. GVN then stores the end, not the begin, when
            // the list is empty here, as main does.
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

// FAKE (docs/FAKES.md): the slot's object word as a u64, with no serial test. Main's loop loads it
// once per pass, before the size read through operator->, and tests index then value
// (csel, no serial compare); a typed pointer load is merged with operator->'s and moved into the
// loop's predecessors by load PRE.
template <class T>
static inline u64 LooseRaw(const gfx::Handle<T>& handle) {
    return *reinterpret_cast<const u64*>(&::util::g_HandleSlots[handle.m_Type][handle.m_Index].object);
}

// FAKE (docs/FAKES.md): an empty std::function that is never destroyed. Main inlines
// as::Manager::executeContext(const ContextHandle&) here, whose callback temporary was already
// known empty after the call (no destructor); this unit's call site is too rare for that inline
// (cold threshold 45 < cost 115), and a plain temporary keeps its destructor.
struct EmptyReturnCallback {
    union {
        std::function<void(as::Context*)> func;
    };
    EmptyReturnCallback() : func() {}
    ~EmptyReturnCallback() {}
};

// 0x710042fdc8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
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
            action->m_Party = util::Handle<Party>(this);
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
            if (gfx::FindComponent<gfx::ModelFadeComponent>(obj) != nullptr && obj->m_FadeType == 2) {
                obj->startFade(1);
            }
        }
        i++;
    }
    model->m_CurrentObj = prevObj;
}

// 0x710042f5cc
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

// 0x710042f6d0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Fall::update and FallDir::update.
__attribute__((noinline)) void Party::returnToTarget() {
    if (m_NoFollowMove || m_StopRequest.get() || m_Action.get()) {
        return;
    }
    if (m_Target.get() != nullptr) {
        startAction(2, true, false);
        const math::Vec3& pos = m_Target.get()->m_Position;
        m_FollowDest = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
    }
}

// 0x7100430c10
u64 Party::getCollisionMask() {
    player::Player* mario = player::GetMario();
    u64 mask = PARTY_COLLISION_MASK;
    if (m_PartyMemberType == PARTY_KOOPS) {
        bool running = player::Player::isRunning(m_Command);
        if (player::Player::isRunning(m_CancelAction)) {
            running = true;
        }
        if ((player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) ||
            running) {
            mask = (mario->m_Flags->action & ACTION_KOOPS_HOLD) ? KOOPS_HOLD_COLLISION_MASK : KOOPS_COLLISION_MASK;
        }
    }
    if (m_PartyMemberType == PARTY_FLURRIE) {
        mask = (mask & FLURRIE_COLLISION_KEEP) | FLURRIE_COLLISION_ADD;
    }
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        State* state = m_StateManager->m_Current;
        if (state == nullptr ||
            (state->m_Id != STATE_BEGIN_SLIT_MODE && state->m_Id != STATE_END_SLIT_MODE)) {
            mask = (mask & SLIT_COLLISION_KEEP) | SLIT_COLLISION_ADD;
        }
    }
    return mask;
}

// 0x7100430db8
std::shared_ptr<void> Party::getExtension() {
    return std::shared_ptr<void>();
}

// Gives the partner the hit object of the kind `data` names and builds its hit shape; a partner
// without a hit area (`area` is zero) gets status bit 0x2000.
static void SetupHitObject(Party* party, const data::ModelData* data, f32 area) {
    party->m_StatusFlags = (party->m_StatusFlags & ~0x2000u) | (area == 0.0f ? 0x2000u : 0u);
    party->m_HitShapeKind = data->m_HitObjType;
    party->m_HitObject = reinterpret_cast<chr::HitObject*>(
        party->m_HitShapeKind != -1
            ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(party->m_HitShapeKind)]
            : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    party->m_HitObject->setupShape(party->m_HitShape, party);
    party->refreshHitShape();
}

// 0x7100436a50
void Party::onAnimeEvent(s32 event) {
    // TODO: the event numbers, the pera types and the model calls are not named; this follows
    // main's order.
    if (event == 0) {
        if (m_ModelLoads.m_ModelKind == 1 &&m_ModelLoads.hasBackModel()) {
            m_Direction.setPeraType(2);
        } else {
            m_Direction.setPeraType(1);
        }
        m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
        m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
        m_Direction.m_Flags = (m_Direction.m_Flags & ~chr::DIRECTION_KEEP_SIDE) | chr::DIRECTION_RESET_PERA;
        if (static_cast<u32>(m_Direction.m_PeraType - 1) < 4) {
            if (m_FloatState->fixedPera) {
                m_Direction.setPeraType(1);
            } else {
                if (m_ModelLoads.m_ModelKind == 1 &&m_ModelLoads.hasBackModel()) {
                    m_Direction.setPeraType(2);
                } else {
                    m_Direction.setPeraType(1);
                }
                m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
                m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
            }
        } else {
            m_Direction.setPeraType(5);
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
        const data::ModelData* data = data::FindModelNpc(m_FloatState->dataName);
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
    if (event == 3) {
        m_Direction.setPeraType(9);
        const data::ModelData* data = data::FindModelNpc(m_FloatState->dataName);
        f32 height = data->m_HitHeight;
        m_HitWidth = 0.6f;
        m_HitDepth = 0.6f;
        m_HitHeight = height;
        refreshHitShape();
        SetupHitObject(this, data, height * 0.6f);
        return;
    }
    if (event == 8) {
        if (m_ModelLoads.m_MotionSource != nullptr && strcmp(m_ModelLoads.m_MotionName.c_str(), "ドットモード") != 0) {
            m_ModelLoads.m_MotionName.assign("ドットモード");
            m_ModelLoads.reload();
        }
        m_Direction.setPeraType(0xb);
        return;
    }
}

// 0x7100436fb0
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

// 0x7100437030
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

// 0x71004370b0
bool Party::hasTalkAnime(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return m_SlitModel->m_Loads.hasAnime(name, m_SlitModel->m_Loads.m_ModelStyle, true);
    }
    return m_ModelLoads.hasAnime(name, m_ModelLoads.m_ModelStyle, true);
}

// The first animation of a partner model's render object.
static inline gfx::ModelAnim* FirstAnim(gfx::models::DefaultObj* obj) {
    return obj->m_AnimSet->m_Anims[0].get();
}

// The end frame of an animation, or 0 without one.
static inline f32 AnimEndFrame(gfx::ModelAnim* anim) {
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 1 for a looped animation (or none), else 0.
static inline f32 AnimLoopFrame(gfx::ModelAnim* anim) {
    if (anim == nullptr) {
        return 1.0f;
    }
    return static_cast<f32>(anim->m_IsLooped);
}

// 0x71004370dc
f32 Party::getModelAlpha() {
    // Each arm looks up its own model (main keeps both handle lookups whole).
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return AnimEndFrame(FirstAnim(m_SlitModel->m_Loads.m_Model->getObj()));
    }
    return AnimEndFrame(FirstAnim(m_ModelLoads.m_Model->getObj()));
}

// 0x710043716c
f32 Party::getModelFrame() {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return AnimLoopFrame(FirstAnim(m_SlitModel->m_Loads.m_Model->getObj()));
    }
    return AnimLoopFrame(FirstAnim(m_ModelLoads.m_Model->getObj()));
}

// 0x710043720c
void Party::updateAbility() {}

}  // namespace party
}  // namespace fld
}  // namespace wld

// Whether `script` has the function "void <name>(void)" (0x7100437820).
// 0x7100437820
// FAKE: noinline (docs/FAKES.md): with the declaration's c_str taken before the handle, as main
// has it, the function is small enough to be inlined into SetScriptFunc.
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

// Sets `func` to the first of `name` and `altName` that `script` has, else to `defaultName`; the
// slot is named `name` (0x7100437210; the partner's setup).
// 0x7100437210
static void SetScriptFunc(wld::chr::ScriptFunc* func, const char* name, const char* altName, const char* defaultName,
                          as::ScriptHandle script) {
    // FAKE: Retake keeps main's one not-found block (docs/FAKES.md).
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

// 0x7100437460
void* Party::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

// Whether the ground below `pos` is no place to stand (0x7100437500): nothing within 1.2 units,
// too steep a floor, a map object that says so, or a floor of a kind a partner
// cannot stand on. Else `groundPos` gets the hit position.
// 0x7100437500
static bool IsUnsafeGround(math::Vec3 pos, math::Vec3* groundPos) {
    CollisionSegment segment;
    segment.m_Start = pos + math::Vec3(0.0f, 1.2f, 0.0f);
    segment.m_End = pos + math::Vec3(0.0f, -1.2f, 0.0f);
    CollisionResult result;
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        std::unique_ptr<FaceHitList, FaceHitListDeleter> work;
        reinterpret_cast<CollisionWorld*>(tree.get())
            ->checkSegmentScene(segment, &result, reinterpret_cast<const u64*>(&work), nullptr, PARTY_COLLISION_MASK, 0);
    }
    if (result.m_Object == nullptr) {
        return true;
    }
    f32 normalY = result.m_Hit.m_Normal.get_y();
    if (g_CollisionParam.m_FloorNormalY >= normalY) {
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
    // The floor types 0x18, 0x1c, 0x29 and 0x41 and the kinds 0x20011080800080 (not named).
    switch (static_cast<u8>(result.m_Hit.m_Word28)) {
    case 0x18:
    case 0x1c:
    case 0x29:
    case 0x41:
        return true;
    default:
        break;
    }
    if (result.m_Hit.m_Attribute & 0x20011080800080ULL) {
        return true;
    }
    if (groundPos != nullptr) {
        *groundPos = result.m_Hit.m_Pos;
    }
    return false;
}

// 0x7100423090
Party::Party(Manager* manager)
    : chr::Chr(reinterpret_cast<chr::Owner*>(manager), nullptr), m_StateManager(nullptr), m_Script(),
      m_ScriptRes(), m_ActionFuncs(), m_ActionScript(), m_InitFunc(chr::ScriptFunc::ClearBoth()), m_CommandFunc(), m_CancelFunc(),
      m_StayFunc(), m_Command(), m_SubCommand(), m_CancelAction(), m_StayEvent(), m_Tired(false),
      m_FloatState(nullptr), m_TargetGroundPos(), m_NextFollower(nullptr), m_TargetDistance(0.0f),
      m_FollowDest(), m_HomePosCandidate(), m_ValidHomePos(), m_GroundY(0.0f), m_StepDistance(0.0f),
      m_FollowHeight(0.0f), m_NowDir(0.0f), m_FollowOffsetPosition(), m_KeepHidden(false),
      m_JumpDisabled(false), m_FollowPointJump(false), m_SlimTimer(0.0f), m_FollowHistory(),
      m_Trace(1), m_PrevStateId(0), m_StateTime(0), m_FollowJumpCount(0), m_StayCount(0),
      m_StepJump(false), m_StepJumpUp(false), m_BaseSpeed(0.0f), m_JumpWait(0), m_StepCount(0),
      m_StepCheckRecursive(false), m_Affect(), m_ActionContext(), m_ActionId(-1), m_ActionRunning(false),
      m_ActionDecls(), m_Unk2600{}, m_PartyMemberType(0), m_Unk2614(true), m_Returned(true), m_Unk2616(true),
      m_FollowReset{true, true, true}, m_StopRequest{}, m_StopWaitGround{}, m_Action{}, m_ActionWait{},
      m_StopNoMove(false), m_NoFollowMove(false), m_Following(false), m_FollowJump(false), m_Unk262c(0),
      m_LostLevel(0), m_StepEffectWhileStop(false), m_Unk2635(false), m_NoStuckAction(false), m_Unk2637(false),
      m_StopFall(false), m_StopResolve(false), m_StrongStopResolve(false), m_NearFollow(false), m_LostTime(0.0f),
      m_FollowTakingPlayer(false), m_CheckToHitMapUpper(true), m_CheckToHitMapLower(true),
      m_CheckToHitMapSide(true), m_SeparateTime(0), m_SeparateDistance(0.0f), m_Separating(false),
      m_StuckCount(0), m_StuckTargetPos(), m_AirTime(0), m_StopNames(),
      // FAKE: a load MemCpyOpt stops at; GVN folds it once the run is one memset
      m_StopTime((__builtin_assume(*reinterpret_cast<const u64*>(&m_SeparateTime) == 0), 0)), m_FollowWait(0),
      m_LostCount(0), m_DebugDraw(false), m_DebugDrawFollowPath(false), m_IsFollower(false),
      m_DebugDrawFollowRays(false), m_Unk26a0(0), m_ReturnPos(), m_StayTime(0),
      m_ReturnLimit(10), m_Unk26d0(), m_MoveVoicePhase(0.0f), m_MoveVoiceFadeTime(0.0f),
      m_MoveSound(true), m_SlitModel(new chr::SlitModelCtrl()), m_KouraHitChr(), m_ReleaseAbilityKeep(false) {
    setWorkCount(16);
    m_ActionDecls[0] = std::string("void return_home(string)");
    m_ActionDecls[1] = std::string("void hammer_hit(string)");
    m_ActionDecls[2] = std::string("void reset_follow(string)");
    m_StateManager = new PartyStateManager(this);
    m_StopNames.clear();
}

// Releases what the partner holds: the state manager, the action script's context, the script
// resource and the functions' script, the moving sound and the slit model; then the members.
// 0x71004236fc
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

// Yoshi's model files by his colour (pouch configYoshiColor): the body, the back and the dots.
static const char* const s_YoshiColorFiles[7][3] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},       {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

static inline chr::HitShape::Part* FindPart(collision::object::ObjRoot* root, std::string_view name) {
    return reinterpret_cast<chr::HitShape::Part*>(root->FindShape(name));
}

// Points the character's action scripts at `funcs` (`num` of them) with nothing running.
static inline void ResetActionScripts(Party* party, chr::ScriptFunc* funcs, u32 num) {
    chr::ActionScripts& scripts = party->m_ActionScripts;
    scripts.m_Owner = chr::ChrHandle(party);
    scripts.m_Funcs = funcs;
    scripts.m_Num = num;
    scripts.m_Last = nullptr;
    scripts.m_LastType = 0;
    scripts.m_Stopped = as::ContextHandle();
    scripts.m_Current = as::ContextHandle();
    for (u32 i = 0; i < 3; i++) {
        funcs[i].m_Context = as::ContextHandle();
        funcs[i].m_Started = false;
    }
    for (u32 i = 3; i < scripts.m_Num; i++) {
        scripts.m_Funcs[i].m_Context = as::ContextHandle();
        scripts.m_Funcs[i].m_Started = false;
    }
    for (u32 i = 0; i < 16; i++) {
        scripts.m_RunWords[i] = 0;
    }
}

// 0x7100423e90
void Party::init(const EntryParam& param) {
    m_AttributeFlags |= 0xc0;
    strcpy(m_Name, param.name);
    m_FloatState = reinterpret_cast<FloatState*>(const_cast<data::PartyData*>(param.data));
    s32 partyId = pouch::GetPartyId(param.name);
    bool exParty = partyId == 0;
    if (partyId == 0) {
        partyId = pouch::GetExPartyId(param.name);
        if (partyId == 0) {
            return;
        }
    }
    m_PartyMemberType = partyId;
    const data::ModelData* model = data::FindModelNpc(m_FloatState->dataName);
    // Yoshi's files follow his colour.
    if (partyId == 4) {
        const char* const* colour = s_YoshiColorFiles[pouch::g_PouchData->config.configYoshiColor];
        for (s32 i = 0; i < static_cast<s32>(model->m_FileCount); i++) {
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

    // The hit shape: the partner's hit object first, then the model's.
    m_HitShapeKind = 3;
    m_HitObject = reinterpret_cast<chr::HitObject*>(g_Wld->m_ShapeObjManager->m_Ctrls[3]);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    u32 group = exParty ? 0x400 : 0x40;
    for (auto* part : m_HitShape->parts) {
        part->setGroup(group);
    }
    m_HitShape->group = group;
    for (auto* part : m_HitShape->parts) {
        part->setCollideMask(0x461);
    }
    m_HitShape->collideMask = 0x461;
    m_Weight = static_cast<f32>(model->m_Weight);
    m_HitCorrect = model->m_HitCorrect;
    f32 hitWidth = model->m_HitWidth;
    f32 hitHeight = model->m_HitHeight;
    m_HitHeight = hitHeight;
    m_HitWidth = hitWidth;
    m_HitDepth = model->m_HitDepth;
    refreshHitShape();
    m_StatusFlags = (m_StatusFlags & ~0x2000u) | (hitWidth * hitHeight == 0.0f ? 0x2000u : 0u);
    m_HitOffsetPos = math::Vec3(model->m_HitOffset.x, model->m_HitOffset.y, model->m_HitOffset.z);
    m_HitShapeKind = model->m_HitObjType;
    m_HitObject = reinterpret_cast<chr::HitObject*>(
        m_HitShapeKind != -1 ? g_Wld->m_ShapeObjManager->m_Ctrls[m_HitShapeKind]
                             : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    m_RenderWidth = model->m_RenderWidth;
    m_RenderHeight = model->m_RenderHeight;
    m_RenderDepth = model->m_RenderDepth;
    refreshHitShape();
    m_HitShape->name = std::string_view(param.name);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    FindPart(root, ".")->reaction = 0;
    // The access box: the record's, or a square around the hit box.
    const chr::AccessShape* access = reinterpret_cast<const chr::AccessShape*>(&model->m_AccessType);
    chr::AccessShape accessBox;
    if (static_cast<u8>(model->m_AccessType) == 0) {
        f32 size = m_HitDepth > m_HitWidth ? m_HitDepth : m_HitWidth;
        size = size > 0.0f ? size + 1.5f : 0.0f;
        accessBox.size[0] = size;
        accessBox.size[1] = m_HitHeight;
        accessBox.size[2] = size;
        accessBox.offset[0] = m_HitOffsetPos.get_x();
        accessBox.offset[1] = m_HitOffsetPos.get_y();
        accessBox.offset[2] = m_HitOffsetPos.get_z();
        access = &accessBox;
    }
    setupAccessShape(*access, false);

    // The hammer's hit box and the partners' own boxes.
    chr::HitShape::Box box;
    f32 halfHeight = m_HitHeight * 0.5f;
    box.halfSize = math::Vec3(m_HitWidth * 0.5f, halfHeight, 0.5f);
    box.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
    box.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
    box.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
    box.offset = math::Vec3(0.0f, halfHeight, 0.0f);
    m_HitShape->addBox("thin_hammerhit", box, 0x40000, 0x1020);
    FindPart(root, "thin_hammerhit")->reaction = 0;

    if (std::string_view(param.name) == "ノコタロウ") {
        chr::HitShape::Box kouraBox;
        f32 r = m_HitWidth * 0.5f * 0.9f;
        kouraBox.halfSize = math::Vec3(r, 1.0f, r);
        kouraBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        kouraBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        kouraBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        kouraBox.offset = math::Vec3(0.0f, 0.0f, 0.0f);
        m_HitShape->addBox("koura_hit", kouraBox, 0x10000, 0x411a);
        FindPart(root, "koura_hit")->reaction = 0;
        FindPart(root, "koura_hit")->enabled = false;
    }
    if (std::string_view(param.name) == "クラウダ") {
        chr::HitShape::Box windBox;
        windBox.halfSize = math::Vec3(6.0f, 2.25f, 3.0f);
        windBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        windBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        windBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        windBox.offset = math::Vec3(6.5f, 1.25f, 0.0f);
        m_HitShape->addBox("wind_hit", windBox, 0x10000, 0x411a);
        FindPart(root, "wind_hit")->reaction = 0;
        FindPart(root, "wind_hit")->enabled = false;
    }
    if (std::string_view(param.name) == "バレル") {
        chr::HitShape::Box blastBox;
        blastBox.halfSize = math::Vec3(4.0f, 4.0f, 4.0f);
        blastBox.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        blastBox.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        blastBox.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        blastBox.offset = math::Vec3(0.0f, 0.0f, 0.0f);
        m_HitShape->addBox("blast_hit", blastBox, 0x10000, 0x411a);
        FindPart(root, "blast_hit")->reaction = 0;
        FindPart(root, "blast_hit")->enabled = false;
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
    const data::PartyData* data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    if (data->landingSE != nullptr) {
        strcpy(m_LandingSELabel, data->landingSE);
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->jumpSE != nullptr) {
        strcpy(m_JumpSELabel, data->jumpSE);
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->hammerEffect != nullptr) {
        strcpy(m_HammerEffectLabel, data->hammerEffect);
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->landingEffect != nullptr) {
        strcpy(m_LandingEffectLabel, data->landingEffect);
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->hammerSE != nullptr) {
        strcpy(m_HammerSELabel, data->hammerSE);
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    m_LandingSE = false;
    if (data->inSE != nullptr) {
        m_InSELabel = data->inSE;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->outSE != nullptr) {
        m_OutSELabel = data->outSE;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->loopSE != nullptr) {
        m_LoopSELabel = data->loopSE;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->inEffect != nullptr) {
        m_InEffectLabel = data->inEffect;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->outEffect != nullptr) {
        m_OutEffectLabel = data->outEffect;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->loopEffect != nullptr) {
        m_LoopEffectLabel = data->loopEffect;
        data = reinterpret_cast<const data::PartyData*>(m_FloatState);
    }
    if (data->loopStopEffect != nullptr) {
        m_LoopStopEffectLabel = data->loopStopEffect;
    }
    m_MainLoopEffect = true;
    setupHitObj();
    m_CorrectOverlapPlayer = true;
    m_SystemFlag = 0x10;
    m_ReactionFlags |= 0x8000;
    m_HitCheckFlags |= 0x205;
    // The model: the record's texture variant goes to the files of a paper partner, else it
    // replaces the albedo once the set is built.
    const char* texture = m_FloatState->texture;
    {
        chr::ModelFilter filter;
        const char* textureSuffix =
            (texture != nullptr && static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) ? texture : nullptr;
        m_ModelLoads.setup(reinterpret_cast<const chr::ModelData*>(model), true, textureSuffix, false,
                           filter);
    }
    m_ModelLoads.m_ModelKind = static_cast<u32>(m_Direction.m_PeraType - 1) < 4;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, m_ModelLoads.m_ModelKind);
    texture = m_FloatState->texture;
    if (texture != nullptr && static_cast<u32>(m_Direction.m_PeraType - 1) >= 4) {
        m_ModelLoads.m_Model->getObj()->replaceTexture("Main_Albedo", texture);
    }
    s32 kind = model->m_Files->m_Kind;
    if (kind == 1 || (kind == 0 && m_FloatState->fixedPera)) {
        // A 3D model, or a paper model whose type is fixed: one call with the type chosen.
        m_Direction.setPeraType(kind == 1 ? chr::PeraType_3D : chr::PeraType_Normal);
    } else if (kind == 0) {
            if (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) {
                m_Direction.setPeraType(chr::PeraType_HaveBackModel);
            } else {
                m_Direction.setPeraType(chr::PeraType_Normal);
            }
            m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
            m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
    }
    m_SlitModel->initialize(model, m_Name);
    chr::color::SetBadgeColor(chr::ChrHandle(this));

    // The components of each paper model: a fade, a translucent pass shared by the models, a
    // reflection shared the same way, and the alpha the paper model adds.
    if (static_cast<u32>(m_Direction.m_PeraType - 1) <= 3) {
        gfx::ModelTranslucentComponent* firstTranslucent = nullptr;
        gfx::ModelReflectionComponent* firstReflection = nullptr;
        for (s32 i = 0; i < static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size()); i++) {
            m_ModelLoads.m_Model->m_CurrentObj = i;
            base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                        ? nullptr
                                        : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
            if (unit == nullptr) {
                continue;
            }
            gfx::models::DefaultObj* unitObj = unit->obj;
            const std::type_info* type = reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
            gfx::models::PeraChara* pera =
                *type == typeid(gfx::models::PeraChara) ? static_cast<gfx::models::PeraChara*>(unitObj) : nullptr;
            for (size_t j = 0; j < static_cast<u16>(pera->m_G3dModel.GetShapeCount()); j++) {
                pera->m_Shapes[j]->m_UsesSceneShader = false;
            }
            pera->getComponent<gfx::ModelFadeComponent>();
            auto it = pera->m_Components.find(gfx::ModelTranslucentComponent::KIND);
            if (it == pera->m_Components.end() || it->second == nullptr) {
                gfx::ModelTranslucentComponent* translucent = new gfx::ModelTranslucentComponent();
                pera->m_Components.emplace(gfx::ModelTranslucentComponent::KIND, translucent);
                translucent->attach(pera, firstTranslucent);
                firstTranslucent = translucent;
            }
            gfx::models::DefaultObj* obj = unit->obj;
            gfx::ModelReflectionComponent* reflection = new gfx::ModelReflectionComponent();
            obj->m_Components.emplace(gfx::ModelReflectionComponent::KIND, reflection);
            gfx::ModelReflectionCtrl::InitArg arg;
            arg.m_Counts[0] = 1;
            arg.m_Counts[1] = 1;
            arg.m_Scale[0] = 1.0f;
            arg.m_Scale[1] = 1.0f;
            arg.m_Target = nullptr;
            // FIXME: the slit model's reflection component is the source (the two types are not tied).
            arg.m_Source = reinterpret_cast<const gfx::ModelReflectionSource*>(m_SlitModel->m_ReflectionAlbedo);
            reflection->attach(pera, firstReflection, arg);
            if (firstReflection == nullptr) {
                firstReflection = reflection;
            }
            reflection->m_Ctrl->m_Enable = true;
            pera->postAddComponent();
        }
        m_ModelLoads.m_Model->m_CurrentObj = 0;
        chr::SetupAfterReflection(this, "player", 6, 0x100, -1);
    }

    // The functions of the partners' shared script, then the partner's own.
    m_Script = FindScript(as::g_Manager, "party_action");
    chr::ScriptFunc* actionFuncs = m_ActionFuncs;
    SetScriptFunc(&actionFuncs[0], "party_return", "void return_home(string)", "void return_home(string)",
                  as::ScriptHandle(m_Script.get()));
    SetScriptFunc(&actionFuncs[1], "party_hammer", "void hammer_hit(string)", "void hammer_hit(string)",
                  as::ScriptHandle(m_Script.get()));
    SetScriptFunc(&actionFuncs[2], "party_resetFollow", "void reset_follow(string)", "void reset_follow(string)",
                  as::ScriptHandle(m_Script.get()));
    ResetActionScripts(this, actionFuncs, 3);
    if (m_FloatState->actionScript != nullptr) {
        {
            char path[0x80] = {};
            sprintf(path, "contents:/script/wld/fld/party/%s.bin", m_FloatState->actionScript);
            m_ScriptRes = res::g_ResManager->loadNow<res::ResScript>(path);
        }
        chr::ScriptFunc* eventFuncs = &m_InitFunc;
        SetScriptFunc(&eventFuncs[0], "InitializeParty", "void init_party(void)", "void init_party(void)",
                      m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&m_CommandFunc, "CallParty", "void call_party(void)", "void call_party(void)",
                      m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&m_CancelFunc, "CancelAction", "void cancel_action(void)", "void cancel_action(void)",
                      m_ScriptRes.getAs<res::ResScript>()->getScript());
        SetScriptFunc(&m_StayFunc, "StayEvent", "void stay_event(void)", "void stay_event(void)",
                      m_ScriptRes.getAs<res::ResScript>()->getScript());
        ResetActionScripts(this, eventFuncs, 4);
    }
    changeState(STATE_INIT, false);
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }

    // Every model casts the shadows and has the view bounds of the record's hit box.
    for (s32 i = 0; i < static_cast<s32>(m_ModelLoads.m_Model->m_Objs.size()); i++) {
        m_ModelLoads.m_Model->m_CurrentObj = i;
        base::ModelUnit* unit = m_ModelLoads.m_Model->m_Objs.empty()
                                    ? nullptr
                                    : m_ModelLoads.m_Model->m_Objs[m_ModelLoads.m_Model->m_CurrentObj];
        if (unit == nullptr) {
            continue;
        }
        unit->obj->enablePeraShadow(true);
        unit->obj->m_CastOmniShadow = true;
        unit->obj->m_PlayerSilhouette = 0xff;
        f32 width = model->m_HitWidth;
        f32 depth = model->m_HitDepth;
        gfx::models::DefaultObj* obj = unit->obj;
        obj->m_HasViewBounds = true;
        obj->m_ViewBounds.min._v = float32x4_t{width * -0.5f, 0.0f, depth * -0.5f, 0.0f};
        obj->m_ViewBounds.max._v = float32x4_t{width * 0.5f, model->m_HitHeight, depth * 0.5f, 0.0f};
    }
    m_ModelLoads.m_Model->m_CurrentObj = 0;
    updateAttached();
    m_StateReady = true;
    m_NextFollower = nullptr;
    m_IsFollower = param.follower;
    changeAnime("静止", 0, 0.0f, false, false);
    m_FollowHeight = m_HitHeight * 0.5f + 1.0f;

    // The partner's own "void <namespace>::init_party(void)" runs at once.
    if (m_FloatState->actionScript != nullptr) {
        std::string decl;
        decl = "void " + std::string(m_FloatState->actionNamespace) + "::" + "init_party(void)";
        as::string name = ActionContextName(m_Name, "init");
        chr::ScriptFunc* eventFuncs = &m_InitFunc;
        if (as::g_Manager->findFunction(eventFuncs[0].m_Script.get(), decl.c_str(), nullptr, false) != nullptr) {
            m_Command = as::g_Manager->createNamedContext(name.c_str(), eventFuncs[0].m_Script, decl.c_str(), 0,
                                                          0x10, 2);
        }
    }

    m_Pera.reset(new chr::StyleMode{this, 0});
    switch (partyId) {
    case 1:
        m_Footprints->init(3);
        break;
    case 2:
        m_Footprints->init(1);
        break;
    case 3:
        m_Footprints->init(4);
        break;
    case 4:
        m_Footprints->init(2);
        break;
    case 7:
        m_Footprints->init(5);
        break;
    }
    if (strcmp(pouch::g_PouchData->courseName.c_str(), "bom") == 0) {
        m_BomBreath = true;
    }
}

// 0x71004261c8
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

// 0x710042627c
void Party::setup() {
    if (m_UpdateEnabled) {
        return;
    }
    const char* name;
    if (strcmp(m_FloatState->modelId, "P_LUG") == 0) {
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

// 0x7100426414
bool Party::isStateReady() {
    return m_StateReady;
}

// 0x710042641c
void Party::updateVisibility() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateVisibility();
    chr::SlitModelCtrl* slit = m_SlitModel;
    applySystemFlag(&slit->m_Loads);
    applySystemFlag(&slit->m_Loads2);
    applySystemFlag(&slit->m_Loads3);
    player::Player* mario = fld::g_Instance->m_PlayerManager->find("mario");

    if (!m_NoFollowMove && m_StopRequest.get() && m_Action.get()) {
        f32 dt = m_Owner->m_Clock->m_Frames;
        m_StopTime += dt;
        bool actionCmd = false;
        if (m_StopRequest.get() && static_cast<u32>(m_ActionId - 1) <= 1 &&
            player::Player::isRunning(m_ActionContext)) {
            actionCmd = true;
        }
        bool wait = false;
        if (!m_HitShape->enabled || !m_HitShape->active) {
            if (!m_StopWaitGround.get() && actionCmd && m_StopTime <= 300.0f) {
                wait = true;
            }
        } else if (!m_StopWaitGround.get()) {
            if ((actionCmd | !isDrawn()) && m_StopTime <= 300.0f &&
                (m_FloatState == nullptr || !m_FloatState->floating)) {
                wait = true;
            }
        }
        if (!wait) {
            changeState(STATE_STOP, false);
        }
    }

    math::Vec3 stepPos = m_Position;
    stepPos.set_y(m_SetPos.get_y());
    m_StepDistance = math::Vec3Static::Distance(stepPos, m_SetPos);
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->update(sys::time::g_Manager->m_Timers[sys::time::TIMER_FIELD].m_Rate, this);
    }

    if (chr::Chr* target = m_Target.get()) {
        math::Vec3 destVec = target->m_Position;
        f32 d;
        if (m_KeepHidden) {
            destVec = m_FollowDest;
            destVec.set_y(m_Position.get_y());
            d = math::Vec3Static::Distance(destVec, m_Position) + 1.0f;
        } else {
            destVec.set_y(m_Position.get_y());
            d = math::Vec3Static::Distance(destVec, m_Position);
        }
        m_TargetDistance = d;
        if (isDrawn()) {
            m_GroundY = m_Position.get_y();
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
            if ((m_LostLevel != 1 || isDrawn()) && m_TargetDistance <= 20.0f &&
                target->m_Position.get_y() - m_Position.get_y() <= 3.0f) {
                if (chr::Chr* t = m_Target.get()) {
                    CheckWallBetween(math::Vec3(m_Position), math::Vec3(t->m_Position));
                }
            }
                if (m_LostLevel == 1) {
                    if (!m_Trace.m_Path.empty()) {
                        Trace::TracePoint& pt = m_Trace.m_Path.front();
                        m_FollowDest = pt.pos;
                        m_FollowPointJump = (pt.mode == 1);
                        m_Trace.pop();
                        if (!m_Trace.m_Restarted) {
                            if (m_FollowWait < 1) {
                                f32 distThresh =
                                    (m_StateManager->m_Current->m_Id == STATE_STAY) ? 4.5f : 3.0f;
                                if (distThresh <= m_TargetDistance) {
                                    if (m_LostCount++ > 0x31) {
                                        m_LostCount = 0;
                                        m_LostLevel = 2;
                                    }
                                } else {
                                    m_LostCount = 0;
                                }
                            } else {
                                m_FollowWait = 0;
                                m_LostCount = 0;
                            }
                        }
                    }
                } else if (m_LostLevel == 0) {
                    m_LostLevel = 1;
                    m_FollowWait = 4;
                    m_LostCount = 0;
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
            auto isModeBusy = [&]() -> bool {
                if (pMario->isPeraType(5)) {
                    return true;
                }
                auto* cur = pMario->m_StateManager->m_Current;
                if (cur == nullptr) {
                    return pMario->isPeraType(4);
                }
                if (cur->m_Id == 0xe) {
                    return true;
                }
                if (pMario->isPeraType(4)) {
                    return true;
                }
                if (cur->m_Id == 0x17) {
                    return true;
                }
                if (cur->m_Id == 0xf &&
                    *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(cur) + 0x50) == 0x17) {
                    return true;
                }
                if (cur->m_Id == 0xb && pMario->isPrevState(player::PlayerStateId(0x17))) {
                    return true;
                }
                return false;
            };
            return isModeBusy() | player::Player::isRunning(pMario->m_PartyByeEvent);
        };
        bool playerBusy = isPlayerBusy();

        bool canCheck = true;
        if (m_NoFollowMove || !m_HitShape->enabled || !m_HitShape->active || !isVisible() ||
            playerBusy || (sysFlags & sys::SYSTEM_FLAG_BERO) != 0 ||
            (sysFlags & sys::SYSTEM_FLAG_ITEMGET) != 0 ||
            (!(ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) &&
             ((ui::hud::g_WinWork.openTimer != 0 && ui::hud::g_WinWork.openTimer < 200) ||
              ui::hud::g_WinWork.openRequested))) {
            canCheck = false;
        }
        if (!canCheck) {
            if (!m_HitShape->enabled || !m_HitShape->active) {
                m_HitMapFlag = 0;
                m_HitFootFlag = 0;
                m_HitFootMaterials[0] = 0;
                m_HitFootMaterials[1] = 0;
            }
        } else {
            bool needToge = false;
            if (!isCheckToHitMapLower()) {
                m_HitFootFlag = 0;
                m_HitFootMaterials[0] = 0;
                m_HitFootMaterials[1] = 0;
            } else {
                s32 mat = 0;
                if (m_SurfaceFound) {
                    mat = m_SurfaceMaterial;
                } else if (isCheckToHitMapLower()) {
                    mat = m_HitFootMaterials[1];
                } else if (!(m_StatusFlags & 0x206)) {
                    mat = m_HitFootMaterials[0];
                }
                if (mat == 0x29) {
                    needToge = true;
                } else {
                    s32 mat2 = 0;
                    if (m_SurfaceFound) {
                        mat2 = m_SurfaceMaterial;
                    } else if (isCheckToHitMapLower()) {
                        mat2 = m_HitFootMaterials[1];
                    } else if (!(m_StatusFlags & 0x206)) {
                        mat2 = m_HitFootMaterials[0];
                    }
                    if (mat2 == 99) {
                        damageWaterDeep();
                        goto after_damage_check;
                    }
                    if (static_cast<s8>(m_HitFootFlag) < 0) {
                        needToge = true;
                    }
                }
            }
            if (!needToge) {
                if (!isCheckToHitMapSide()) {
                    m_HitMapFlag = 0;
                } else if (static_cast<s8>(m_HitMapFlag) < 0) {
                    needToge = true;
                } else {
                    f32 halfW = m_HitWidth * 0.5f;
                    f32 fullW = halfW + halfW;
                    f32 negHalfW = -halfW;
                    f32 h = m_HitHeight;
                    CollisionResult res;
                    math::Vec3 left = m_Position + math::Vec3(negHalfW, h, 0.0f);
                    math::Vec3 right = m_Position + math::Vec3(fullW, h, 0.0f);
                    math::Vec3 back = m_Position + math::Vec3(0.0f, h, negHalfW);
                    math::Vec3 front = m_Position + math::Vec3(0.0f, h, fullW);
                    if (g_CollisionScene->checkSegment(&res, CollisionSegment(left, right), nullptr, getCollisionMask()) &&
                        static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                        needToge = true;
                    } else if (g_CollisionScene->checkSegment(&res, CollisionSegment(right, left), nullptr, getCollisionMask()) &&
                               static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                        needToge = true;
                    } else if (g_CollisionScene->checkSegment(&res, CollisionSegment(back, front), nullptr, getCollisionMask()) &&
                               static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                        needToge = true;
                    } else if (g_CollisionScene->checkSegment(&res, CollisionSegment(front, back), nullptr, getCollisionMask()) &&
                               static_cast<s8>(res.m_Hit.m_Attribute) < 0) {
                        needToge = true;
                    }
                }
            }
            if (needToge) {
                damageToge();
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
    if ((m_HitCheckFlags & 4) != 0) {
        m_HitCheckFlags =
            (m_HitCheckFlags & ~7u) | (m_HitCheckFlags & 3u) | ((m_StatusFlags & 1u) << 2);
    }

    if ((sys::GetActiveSystemFlags() & m_SystemFlag) == 0) {
        f32 moveDir = 0.0f;
        f32 moveX = m_Position.get_x();
        f32 moveZ = m_Position.get_z();
        auto updateDir = [&](const math::Vec3& targetPos) {
            moveDir = math::CalcDir(targetPos.get_x() - moveX, targetPos.get_z() - moveZ);
            // FAKE: FAKE_USE_VOLATILE(&targetPos) (docs/FAKES.md): stops ThinLTO ArgumentPromotion
            // from promoting `const math::Vec3& targetPos` to `<4 x float>` in q0; main keeps
            // `ldr q0, [x1]` and leaves CalcDir's branches unconverted in EarlyIfConverter.
            FAKE_USE_VOLATILE(&targetPos);
            f32 diff = std::fmin(std::fmax(math::CompareAngle(m_NowDir, moveDir), -40.0f), 40.0f);
            m_NowDir += diff * 0.5f;
            m_NowDir = math::CorrectDeg(m_NowDir);
            m_Dir = m_NowDir;
        };

        if (m_FloatState != nullptr && m_FloatState->floating && m_PartyMemberType == 5) {
            bool busy = player::Player::isRunning(m_Command) | player::Player::isRunning(m_CancelAction);
            player::Player* pMario = player::g_Manager->find("mario");
            f32 targetAlpha = 0.0f;
            if ((m_StatusFlags & 1) != 0 && (pMario->m_Flags->action & 0xa00) == 0 && !busy) {
                targetAlpha = 0.2f;
            }
            if ((m_StatusFlags & 6) != 0) {
                targetAlpha = 0.0f;
            }
            f32 curAlpha = m_DispOffsetPos.get_y();
            m_DispOffsetPos.set_y(curAlpha + (targetAlpha - curAlpha) / 3.0f);
            if ((m_StyleFlags & chr::STYLE_SLIT_MODE) == 0) {
                if (!col::FindHitShape("BB_PartyBigSlim", math::Vec3(m_Position), 0.0f).empty()) {
                    const data::ModelData* npcData = data::FindModelNpc(m_FloatState->dataName);
                    f32 h = npcData->m_HitHeight;
                    f32 w = m_HitWidth + (npcData->m_HitWidth * 0.5f - m_HitWidth) * 0.2f;
                    m_HitHeight = h;
                    m_HitWidth = w;
                    m_HitDepth += (npcData->m_HitDepth * 0.5f - m_HitDepth) * 0.2f;
                    refreshHitShape();
                    m_SlimTimer = 10.0f;
                    m_StatusFlags = (m_StatusFlags & ~0x2000u) |
                                    (static_cast<u32>(h * w == 0.0f) << 13);
                } else {
                    m_SlimTimer -= m_Owner->m_Clock->m_Frames;
                    if (m_SlimTimer <= 0.0f) {
                        const data::ModelData* npcData = data::FindModelNpc(m_FloatState->dataName);
                        f32 h = npcData->m_HitHeight;
                        f32 w = m_HitWidth + (npcData->m_HitWidth - m_HitWidth) * 0.2f;
                        m_HitHeight = h;
                        m_HitWidth = w;
                        m_HitDepth += (npcData->m_HitDepth - m_HitDepth) * 0.2f;
                        refreshHitShape();
                        m_StatusFlags = (m_StatusFlags & ~0x2000u) |
                                        (static_cast<u32>(w * h == 0.0f) << 13);
                    }
                }
            } else {
                m_SlimTimer = 0.0f;
            }
        }

        bool prevTaking = m_FollowTakingPlayer;
        m_FollowTakingPlayer = false;
        if (!m_NoFollowMove) {
            if (m_FollowReset.get()) {
                chr::Chr* target = m_Target.get();
                if (target != nullptr && m_LostLevel != 2 && !fld::g_Manager->m_InBattle &&
                    fld::g_Manager->m_NpcManager->m_BattleEntries.empty() &&
                    !fld::g_Manager->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck) {
                    f32 savedPrevDir = m_PrevMoveDir;
                    m_PrevMoveDir = moveDir;
                    if (m_KeepHidden) {
                        m_FollowDest = target->getPos();
                        updateDir(math::Vec3(m_Target.get()->m_Position));
                    }

                    bool takingPlayer = prevTaking;
                    f32 dt = sys::time::g_Manager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
                    if (m_Target.isSecond && m_Target.second != nullptr) {
                        player::Player* p = static_cast<player::Player*>(m_Target.second);
                        if (p->isDamageEvent(true)) {
                            goto after_follow_move;
                        }
                        if (!p->m_StopWait->stopped || p->m_StopWait->restarting) {
                            takingPlayer = p->m_StopWait->request && prevTaking;
                        }
                    }

                    chr::Chr* curTarget = m_Target.get();
                    m_FollowTakingPlayer = takingPlayer;
                    bool targetDrawn = curTarget->isDrawn();
                    f32 halfDt = dt * 0.5f;
                    if (m_MoveSpeed > 0.0001f) {
                        updateDir(m_FollowDest);
                        f32 step = halfDt * m_MoveSpeed;
                        bool arrived = false;
                        if (targetDrawn) {
                            f32 distSq = (m_Position - m_FollowDest).LengthSquared();
                            if (distSq < step * step) {
                                moveX = m_FollowDest.get_x();
                                moveZ = m_FollowDest.get_z();
                                arrived = true;
                            }
                        }
                        if (!arrived) {
                            f32 hspd = math::Vec3(m_Velocity.get_x(), 0.0f, m_Velocity.get_z()).Length();
                            if (hspd < 0.5f && m_Velocity.get_y() < -1.0f) {
                                bool floating = (m_FloatState != nullptr && m_FloatState->floating);
                                if (!floating && !(m_DrawFlags & chr::DRAW_FLAG_DRAWN)) {
                                    if (fabsf(math::CompareAngle(savedPrevDir, moveDir)) > 20.0f) {
                                        step = 0.0f;
                                    }
                                }
                            }
                            math::MoveDir(moveX, moveZ, step, moveDir);
                        }
                        if (!m_StopNoMove) {
                            m_Position.set_x(moveX);
                            m_Position.set_z(moveZ);
                        }
                    }

                    if (m_FloatState != nullptr && m_FloatState->floating) {
                        bool canFloatFollow = targetDrawn;
                        if (!m_Target.isSecond) {
                            if (m_Target.first != nullptr) {
                                if (!m_Target.first->isDrawn()) {
                                    // use saved m_TargetGroundPos
                                } else {
                                    m_TargetGroundPos = m_Target.first->m_Position;
                                }
                                if (m_Target.first->m_Position.get_y() < m_Position.get_y() ||
                                    (m_TargetGroundPos.get_y() != m_Target.first->m_Position.get_y() &&
                                     m_Target.first->m_Position.get_y() <= m_TargetGroundPos.get_y())) {
                                    canFloatFollow = true;
                                }
                            }
                        } else if (m_Target.second != nullptr) {
                            player::Player* p = static_cast<player::Player*>(m_Target.second);
                            if (!p->isDrawn()) {
                                // use saved m_TargetGroundPos
                            } else {
                                m_TargetGroundPos = p->m_Position;
                            }
                            if (m_TargetGroundPos.get_y() != p->m_SetPos.get_y() &&
                                p->m_SetPos.get_y() <= m_TargetGroundPos.get_y()) {
                                canFloatFollow = true;
                            }
                            if (p->m_StateManager->m_Current != nullptr &&
                                p->m_StateManager->m_Current->m_Id == 8 &&
                                p->m_StateManager->m_Prev != nullptr &&
                                p->m_StateManager->m_Prev->m_Id == 6) {
                                canFloatFollow = true;
                            }
                            if (p->m_Position.get_y() < m_Position.get_y() - 2.0f) {
                                canFloatFollow = true;
                            }
                        }
                        u32 hidden = m_StatusFlags & 6;
                        if (canBeCalled() && (isVisible() & (hidden == 0) & canFloatFollow)) {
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
                            if (frames > 0.0f) {
                                math::Vec3 pos = m_Position;
                                while (frames > 0.0f) {
                                    f32 stepF = std::fmin(frames, 1.0f);
                                    f32 dy = stepF * ((dest - pos).get_y() / 3.0f);
                                    if (dy < -maxStep) {
                                        dy = -maxStep;
                                    } else if (dy > maxStep) {
                                        dy = maxStep;
                                    }
                                    lastDy = dy;
                                    pos.set_y(pos.get_y() + dy);
                                    frames -= stepF;
                                }
                                m_Position = pos;
                            }
                            if (!m_FollowPointJump || m_JumpDisabled) {
                                if (--m_JumpWait == 0 && lastDy >= 0.1f) {
                                    if (m_JumpSE && m_JumpSELabel[0] != '\0') {
                                        playSE(m_JumpSELabel, 1.0f, 0.0f);
                                    }
                                    if (m_PartyMemberType == 6) {
                                        m_JumpVoice = playSE("SE_VVA_Jump", 1.0f, 0.0f);
                                    } else if (m_PartyMemberType == 5) {
                                        m_JumpVoice = playSE("SE_CLDA_Jump", 1.0f, 0.0f);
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
        f32 camAngle = -m_ModelLoads.m_Model->getCamAngle();
        chr::Chr* target = m_Target.get();
        if (target == nullptr) {
            math::Vec3 p = m_Position;
            math::Vec3 groundPos(0.0f, 0.0f, 0.0f);
            if (!IsUnsafeGround(p, &groundPos) &&
                !IsUnsafeGround(p + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
                !IsUnsafeGround(p + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
                m_HomePosCandidate = m_Position;
            }
        } else {
            // Beside the target (on the side it faces from, then behind, in front, ...), turned
            // with the camera: the first place reached from the target with safe ground under it.
            f32 width = m_HitWidth + target->m_HitWidth;
            f32 signedWidth = target->m_Direction.isLeft() ? width : -width;
            f32 offset = signedWidth * 0.5f;
            math::Vec3 tPos = target->m_Position;
            math::Vec3 start(tPos.get_x(), tPos.get_y() + 1.21f, tPos.get_z());
            f32 rad = nn::util::DegreeToRadian(camAngle);
            math::Vec3 foundPos = tPos;
            // FAKE: keep foundPos on stack so switch 2 stays b.hi+tst
            FAKE_USE_VOLATILE(&foundPos);

            // FAKE: always_inline; main has the five tries written out (the fourth repeats the first).
            auto tryHomeOffset = [&](const math::Vec3& off) __attribute__((always_inline)) -> bool {
                f32 s = sinf(rad);
                f32 c = cosf(rad);
                math::Vec3 cand =
                    start + math::Vec3(off.get_x() * c - off.get_z() * s, 0.0f,
                                       off.get_x() * s + off.get_z() * c);
                {
                    CollisionResult wallRes;
                    if (g_CollisionScene->checkSegment(&wallRes, CollisionSegment(start, cand), nullptr,
                                                       getCollisionMask())) {
                        return false;
                    }
                }
                CollisionResult res;
                if (!g_CollisionScene->checkSegment(
                        &res,
                        CollisionSegment(cand + math::Vec3(0.0f, 2.0f, 0.0f), cand + math::Vec3(0.0f, -4.0f, 0.0f)),
                        nullptr)) {
                    return false;
                }
                if (((getCollisionMask() | 0x10000000080ULL) & res.m_Hit.m_Attribute) != 0) {
                    return false;
                }
                u32 mat = res.m_Hit.m_Word28 & 0xff;
                switch (mat) {
                case 0x18:
                case 0x1c:
                case 0x29:
                case 0x41:
                    break;
                default:
                    foundPos = res.m_Hit.m_Pos;
                    break;
                }
                // FAKE: prevent merging the two mat switches
                FAKE_VALUE(mat);
                switch (mat) {
                case 0x18:
                case 0x1c:
                case 0x29:
                case 0x41:
                    return false;
                default:
                    return true;
                }
            };

            if (!tryHomeOffset(math::Vec3(offset, 0.0f, 0.0f)) &&
                !tryHomeOffset(math::Vec3(0.0f, 0.0f, -offset)) &&
                !tryHomeOffset(math::Vec3(0.0f, 0.0f, offset)) &&
                !tryHomeOffset(math::Vec3(offset, 0.0f, 0.0f)) &&
                !tryHomeOffset(math::Vec3(-offset, 0.0f, 0.0f))) {
            }
            m_HomePosCandidate = foundPos;
        }
    }

    // Update m_ValidHomePos
    if (player::Player::isRunning(m_DamageEvent)) {
        if (!m_Target.isSecond) {
            chr::Chr* t = m_Target.first;
            if (t != nullptr) {
                if (player::Player::isRunning(t->m_DamageEvent) || !t->isDrawn()) {
                    m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
                }
            }
        } else {
            player::Player* p = static_cast<player::Player*>(m_Target.second);
            if (p != nullptr &&
                (p->m_SystemCtrl->type != 0 || !p->canAct() || p->m_InDamageEvent ||
                 player::Player::isRunning(p->m_DamageEvent) ||
                 player::Player::isRunning(p->m_SystemCtrlEvent) || !p->chr::Chr::isDrawn())) {
                m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
            }
        }
    } else {
        bool fallback = false;
        if (m_Target.isSecond) {
            player::Player* p = static_cast<player::Player*>(m_Target.second);
            if (p != nullptr) {
                if (p->m_SystemCtrl->type != 0 || !p->canAct() || p->m_InDamageEvent ||
                    player::Player::isRunning(p->m_DamageEvent) ||
                    player::Player::isRunning(p->m_SystemCtrlEvent) || !p->chr::Chr::isDrawn()) {
                    m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
                } else if (p->m_PartyNoFollowArea) {
                    m_ValidHomePos = p->m_PartyNoFollowWarpPos;
                } else if (p->m_PartyForceRecoverArea) {
                    m_ValidHomePos = p->m_PartyForceRecoverWarpPos;
                } else {
                    fallback = true;
                }
            } else {
                fallback = true;
            }
        } else {
            chr::Chr* t = m_Target.first;
            if (t != nullptr && player::Player::isRunning(t->m_DamageEvent)) {
                m_ValidHomePos = player::g_Manager->find("mario")->getRecoverPos();
            } else {
                if (t != nullptr) {
                    t->isDrawn();
                }
                fallback = true;
            }
        }
        if (fallback) {
            m_ValidHomePos = m_HomePosCandidate;
        }
    }

    if ((m_FloatState == nullptr || !m_FloatState->floating) && !(m_StatusFlags & chr::STATUS_NO_HIT_MAP) &&
        (sys::GetActiveSystemFlags() & m_SystemFlag) == 0) {
        if (!m_Following) {
            if (!m_StepJumpUp) {
                m_StepJump = false;
            }
            if (!m_JumpDisabled) {
                bool skip = false;
                if (m_PartyMemberType >= 9) {
                    player::Player* pMario = player::g_Manager->find("mario");
                    if (pMario->m_StateManager->m_Current->m_Id == 0x11) {
                        skip = true;
                    }
                }
                if (!skip) {
                    f32 dt = sys::time::g_Manager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
                    if (!m_Target.isSecond) {
                        if (m_Target.first != nullptr) {
                            if (m_JumpWait != 0) {
                                if (--m_JumpWait == 0) {
                                    m_StepJump = true;
                                }
                            } else if (isHiddenFollowing() &&
                                       static_cast<Party*>(m_Target.first)->m_PrevStateId == 4) {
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
                            m_FollowPointJump = false;
                            m_JumpWait = static_cast<u32>(3.0f / dt);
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

    // Stuck detection: a partner that keeps failing to reach its target starts action 2 (the
    // return to it).
    if (player::g_Manager->find("mario") != nullptr) {
        chr::Chr* target = m_Target.get();
        player::Player* targetPlayer = static_cast<player::Player*>(m_Target.second);
        if (target != nullptr && !m_KeepHidden &&
            (!m_Target.isSecond || targetPlayer == nullptr ||
             (!targetPlayer->isDamageEvent(true) && targetPlayer->canAct())) &&
            m_ActionId == -1) {
            // Blocked by a wall: two of the three rays toward the target (at the feet, the middle
            // and the head) hit something for a second.
            auto isWallBlocked = [&]() -> bool {
                player::Player* pM = player::g_Manager->find("mario");
                if (pM->isBarrelLift() || pM->isYoshiRide()) {
                    return false;
                }
                chr::Chr* t = m_Target.get();
                math::Vec3 delta = (t != nullptr ? t->m_Position : m_Position) - m_Position;
                f32 dist = delta.Length();
                if (dist < 1.0f) {
                    return false;
                }
                delta.XZ_Normalize();
                f32 maxDist = (m_PartyMemberType == 5) ? 4.0f : 3.0f;
                dist = maxDist > dist ? dist : maxDist;
                math::Vec3 probe = m_Position + delta * dist;
                CollisionResult res;
                bool h1 = g_CollisionScene->checkSegment(
                    &res,
                    CollisionSegment(m_Position + math::Vec3(0.0f, 1.0f, 0.0f),
                                     probe + math::Vec3(0.0f, 1.0f, 0.0f)),
                    nullptr, getCollisionMask());
                bool h2 = g_CollisionScene->checkSegment(
                    &res,
                    CollisionSegment(m_Position + math::Vec3(0.0f, m_HitHeight * 0.5f, 0.0f),
                                     probe + math::Vec3(0.0f, m_HitHeight * 0.5f, 0.0f)),
                    nullptr, getCollisionMask());
                bool h3 = g_CollisionScene->checkSegment(
                    &res,
                    CollisionSegment(m_Position + math::Vec3(0.0f, m_HitHeight, 0.0f),
                                     probe + math::Vec3(0.0f, m_HitHeight, 0.0f)),
                    nullptr, getCollisionMask());
                if ((static_cast<u32>(h1) | (h2 ? 2u : 0u)) + static_cast<u32>(h3) > 1) {
                    m_AirTime += m_Owner->m_Clock->m_Frames;
                    return m_AirTime > 60.0f;
                }
                return false;
            };
            auto isLowBlocked = [&]() -> bool {
                player::Player* pM = player::g_Manager->find("mario");
                if (pM->isBarrelLift() || pM->isYoshiRide()) {
                    return false;
                }
                chr::Chr* t = m_Target.get();
                if (((t != nullptr ? t->m_Position : m_Position) - m_Position).Length() < 1.0f) {
                    return false;
                }
                f32 rayY = (m_PartyMemberType == 5) ? 4.0f : 3.0f;
                CollisionResult res;
                if (g_CollisionScene->checkSegment(
                        &res,
                        CollisionSegment(m_Position + math::Vec3(0.0f, 0.5f, 0.0f),
                                         m_Position + math::Vec3(0.0f, 1.0f, 0.0f) * rayY),
                        nullptr, getCollisionMask())) {
                    m_AirTime += m_Owner->m_Clock->m_Frames;
                    return m_AirTime > 30.0f;
                }
                return false;
            };
            bool wallBlocked = isWallBlocked();
            bool lowBlocked = isLowBlocked();
            bool stuckInHistory = false;
            if ((m_StateManager->m_Current->m_Id & ~1u) == 2 && m_FollowHistory.size() > 0x14) {
                auto first = m_FollowHistory.begin();
                auto last = m_FollowHistory.end();
                math::Vec3 avg = std::accumulate(first, last, math::Vec3::Zero());
                avg *= (1.0f / static_cast<f32>(m_FollowHistory.size()));
                if ((avg - m_Position).LengthSquared() < 2.0f) {
                    stuckInHistory = true;
                }
            }

            if (!m_NoFollowMove && !m_StopRequest.get() && !m_Action.get()) {
                u32 sid = static_cast<u32>(m_StateManager->m_Current->m_Id);
                if ((sid > 0xc || ((1u << sid) & 0x18a0u) == 0) &&
                    !player::Player::isRunning(m_DamageEvent)) {
                    f32 moved = math::Vec3(target->m_Position.get_x() - m_StuckTargetPos.get_x(), 0.0f,
                                           target->m_Position.get_z() - m_StuckTargetPos.get_z())
                                    .Length();
                    if (moved >= 0.5f || wallBlocked || lowBlocked || stuckInHistory) {
                        if (!m_NoStuckAction && m_FollowReset.get()) {
                            if (stuckInHistory || isFarFromTarget() ||
                                target->m_Position.get_y() - m_Position.get_y() > 10.0f ||
                                wallBlocked || lowBlocked ||
                                (m_LostLevel == 2 && isOutOfScreen())) {
                                m_StuckCount++;
                                m_StuckTargetPos = target->m_Position;
                                if (m_StuckCount > 0xf) {
                                    if (!m_Target.isSecond) {
                                        startAction(2, true, false);
                                    } else if (m_Target.second != nullptr &&
                                               m_Target.second->isDrawn()) {
                                        startAction(2, true, false);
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
    if (m_ActionContext.get() == nullptr) {
        if (m_ActionRunning) {
            m_ActionContext.reset();
            m_Action.m_Current = false;
            m_ActionWait.m_Current = false;
            m_ActionId = -1;
            m_Affect.stop(this);
            if (m_Access != nullptr && m_Access->balloonType != 0) {
                m_HitCheckFlags |= 4;
            }
        }
        m_ActionRunning = false;
    } else {
        m_ActionRunning = true;
    }

    m_Affect.update(this);
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }

    bool goldEffect = false;
    if (mario->isYoshiRide()) {
        s32 count = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->haveBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                count++;
            }
        }
        goldEffect = (count > 0);
    }
    chr::pera_model::SetEffectEnable(&m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD,
                                     goldEffect);

    // The move loop of a floating partner (Vivian, Flurrie): it plays while the partner moves and
    // fades out over 250 ms once it stops.
    player::Player* pMario = player::g_Manager->find("mario");
    bool moveSeBlocked;
    if (!m_MoveSound) {
        moveSeBlocked = true;
    } else {
        moveSeBlocked = false;
        if (pMario != nullptr) {
            auto* marioState = pMario->m_StateManager->m_Current;
            if ((marioState != nullptr && marioState->m_Id == 0xe) ||
                *reinterpret_cast<const s32*>(
                    *reinterpret_cast<const uintptr_t*>(reinterpret_cast<const u8*>(pMario) + 0xc90) +
                    8) == 5 ||
                pMario->isYoshiRide()) {
                moveSeBlocked = true;
            }
        }
    }
    bool riding = m_Ride != nullptr && m_Ride->chr.get() != nullptr;
    bool moveSeAllowed = !(moveSeBlocked | riding);

    auto stopMoveSe = [&] {
        m_MoveVoice.Get<snd::Voice>()->Stop(snd::Fade(0), false);
        m_MoveVoice.clear();
    };
    // FAKE: always_inline; main has the loop written out once for each partner.
    auto updateMoveSe = [&](const char* name, f32 baseDiv, f32 slowDiv,
                            f32 pitchScale) __attribute__((always_inline)) {
        bool playing = false;
        if (isVisible() && !m_JumpVoice.isValid()) {
            auto* state = m_StateManager->m_Current;
            s32 sid = state != nullptr ? state->m_Id : -1;
            bool moving = true;
            if (sid == 10) {
                f32 hspd = math::Vec3(m_Velocity.get_x(), 0.0f, m_Velocity.get_z()).Length();
                if (hspd <= 0.05f) {
                    m_MoveVoicePhase += (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv;
                    moving = false;
                } else {
                    f32 minSpd = (player::g_Manager->find("mario") != nullptr) ? 0.25f : 0.0f;
                    if (hspd <= minSpd) {
                        m_MoveVoicePhase = (m_Owner->m_Clock->m_Frames * 16.666666f) / slowDiv + m_MoveVoicePhase;
                    } else {
                        m_MoveVoicePhase = (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv + m_MoveVoicePhase;
                    }
                }
            } else if (sid == 3) {
                m_MoveVoicePhase = (m_Owner->m_Clock->m_Frames * 16.666666f) / baseDiv + m_MoveVoicePhase;
            } else if (sid == 2) {
                m_MoveVoicePhase = (m_Owner->m_Clock->m_Frames * 16.666666f) / slowDiv + m_MoveVoicePhase;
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
                stopMoveSe();
            }
        }
        if (m_MoveVoice.isValid()) {
            f32 pitch = (nn::util::SinEst(nn::util::DegreeToRadian(m_MoveVoicePhase * 180.0f - 90.0f)) * 0.5f +
                         0.5f) *
                        pitchScale;
            m_MoveVoice.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
            m_MoveVoice.Get<snd::Voice>()->SetVolume(m_MoveVoiceFadeTime / -250.0f + 1.0f, snd::Fade(0.0f));
        }
    };
    if (m_PartyMemberType == 6) {
        updateMoveSe("SE_CLDA_Move_lp", 300.0f, 500.0f, 1.0f);
    } else if (m_PartyMemberType == 5) {
        updateMoveSe("SE_VVA_Move_lp", 250.0f, 400.0f, 0.2f);
    } else if (m_MoveVoice.isValid()) {
        stopMoveSe();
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
                dbg::g_DrawManager->m_Style->m_Color =
                    reinterpret_cast<const math::Vec4&>(nn::util::Color4f::ConstantRed);
            }
        }
    }
    if (!m_DebugDrawFollowRays) {
        return;
    }

    CollisionResult res;
    math::Vec3 lowStart(m_Position.get_x(), m_Position.get_y() + 1.2f, m_Position.get_z());
    math::Vec3 lowEnd(m_FollowDest.get_x(), m_Position.get_y() + 1.2f, m_FollowDest.get_z());
    math::Vec3 highStart(m_Position.get_x(), m_Position.get_y() + 3.75f, m_Position.get_z());
    math::Vec3 highEnd(m_FollowDest.get_x(), m_Position.get_y() + 3.75f, m_FollowDest.get_z());

    const nn::util::Color4f* wallColor = &nn::util::Color4f::ConstantWhite;
    if (!CheckMapSegment(CollisionSegment(m_Position + math::Vec3(0.0f, 1.0f, 0.0f),
                                          m_FollowDest + math::Vec3(0.0f, 1.0f, 0.0f)),
                         &res)) {
        wallColor = &nn::util::Color4f::ConstantRed;
        if (CheckMapSegment(CollisionSegment(m_Position + math::Vec3(0.0f, m_HitHeight, 0.0f),
                                             m_FollowDest + math::Vec3(0.0f, m_HitHeight, 0.0f)),
                            &res)) {
            wallColor = &nn::util::Color4f::ConstantWhite;
        }
    }

    bool lowHit = g_CollisionScene->checkSegment(
        &res, CollisionSegment(lowStart, lowEnd), nullptr, getCollisionMask());
    bool highHit = g_CollisionScene->checkSegment(
        &res, CollisionSegment(highStart, highEnd), nullptr, getCollisionMask());

    dbg::g_DrawManager->m_Style->m_Enabled = false;
    dbg::g_DrawManager->m_Style->m_Color = reinterpret_cast<const math::Vec4&>(*wallColor);
    dbg::g_DrawManager->m_Style->m_Color = reinterpret_cast<const math::Vec4&>(
        lowHit ? nn::util::Color4f::ConstantWhite : nn::util::Color4f::ConstantBlue);
    dbg::g_DrawManager->m_Style->m_Color = reinterpret_cast<const math::Vec4&>(
        highHit ? nn::util::Color4f::ConstantWhite : nn::util::Color4f::ConstantGreen);
}

// FAKE (docs/FAKES.md): calls gfx::FindComponent through a file-local template so SimplifyCFG
// keeps getCurrentObj()'s empty test and passes a null model into the component search.
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

// 0x7100429dac
void Party::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateBefore();
    if ((m_StyleFlags & chr::STYLE_DOT) != 0) {
        m_SlitModel->useDotTexture(m_ModelLoads);
    }
    base::Model* model = m_ModelLoads.m_Model.get();
    const char* modelName = m_ModelLoads.m_MotionSource->models[model->m_CurrentObj].name;
    std::string_view name(modelName, std::strlen(modelName));
    bool hasAnime = m_SlitModel->hasAnime(name);
    m_SlitModel->setAnimeEnabled(hasAnime);
    chr::SlitModelCtrl* slit = m_SlitModel;
    s32 mode = m_Pera->m_Type;
    applySystemFlag(&slit->m_Loads);
    applySystemFlag(&slit->m_Loads2);
    applySystemFlag(&slit->m_Loads3);
    bool showAfter = (mode != 3);
    bool isSlit = (mode == 3);
    applySystemFlag(&m_SlitModel->m_Loads4);
    m_SlitModel->update(m_ModelLoads, isSlit);
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::AfterReflectionComponent* comp = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        if (comp->m_Link != nullptr) {
            comp->m_Link->m_Target->m_Show = showAfter;
        }
    }
}

// 0x7100429f68
void Party::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateMove();
    m_KouraHitChr = chr::ChrHandle();
    player::Player* mario = player::g_Manager->find("mario");
    bool doResolve = false;
    if (!m_NoFollowMove) {
        as::Context* cmd = m_Command.get();
        as::Context* subCmd = m_SubCommand.get();
        bool stopped = (cmd != nullptr && cmd->m_State == 1) || (subCmd != nullptr && subCmd->m_State == 1);
        player::Player* p = player::g_Manager->find("mario");
        if ((p->m_Flags->action & 0xa00) == 0 && !stopped && mario->canAct() && m_HitShape->isEnabled()) {
            doResolve = true;
        }
    }
    if (doResolve || m_StopResolve || m_StrongStopResolve) {
        for (npc::Npc* npc : npc::g_Manager->getNpcList()) {
            collision::hit::ShapeObj* npcShape =
                reinterpret_cast<collision::object::ObjRoot*>(npc->m_HitShape)->FindShape(".");
            if ((npcShape->m_CollideMask & 0x40) != 0 && npc->m_HitShape->isEnabled()) {
                if (!m_StrongStopResolve) {
                    separateFrom(0.4f, 0.0f, npc, false);
                }
            }
        }
        if ((mario->m_Flags->action & 0x9000) == 0) {
            for (Party* party : party::g_Manager->getPartyList()) {
                if (party != this && party->m_HitShape->isEnabled()) {
                    if (!m_StrongStopResolve) {
                        separateFrom(0.45f, 0.5f, party, true);
                    }
                }
            }
        } else if (m_PartyMemberType <= 7) {
            for (Party* party : party::g_Manager->getPartyList()) {
                if (party != this) {
                    separateFrom(0.45f, 0.5f, party, false);
                }
            }
        }
        separateFrom(0.4f, 0.0f, mario, true);
    }

    if (!m_NoFollowMove && mario->canAct()) {
        f32 minDistSq = 3.4028235e+38f;
        math::Vec3 pos = m_Position;
        math::Vec3 bestOut(0.0f, 0.0f, 0.0f);
        math::Vec3 bestHit(0.0f, 0.0f, 0.0f);
        bool hit = false;
        f32 halfH = m_HitHeight * 0.5f;
        f32 halfW = m_HitWidth * 0.5f;
        for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
            if (entry.m_Shape == nullptr || entry.m_Label != "Party" ||
                entry.m_Shape->m_Type != col::BOUNDING_SHAPE_BOX) {
                continue;
            }
            const collision::shape::OBB& obb = entry.m_Shape->m_Box;
            math::Vec3 axisX(obb.matrix._m.val[0]);
            math::Vec3 axisY(obb.matrix._m.val[1]);
            math::Vec3 axisZ(obb.matrix._m.val[2]);
            math::Vec3 diff = (pos - obb.GetCenter()) + math::Vec3(0.0f, halfH, 0.0f);
            math::Vec3 local(axisX.Dot(diff), axisY.Dot(diff), axisZ.Dot(diff));
            const math::Vec3& ext = obb.extent;
            if (local.get_x() + halfW < -ext.get_x() || local.get_x() - halfW > ext.get_x() ||
                local.get_y() + halfW < -ext.get_y() || local.get_y() - halfW > ext.get_y() ||
                local.get_z() + halfW < -ext.get_z() || local.get_z() - halfW > ext.get_z()) {
                continue;
            }
            math::Vec3 localOut(0.0f, 0.0f, 0.0f);
            math::Vec3 localHit = local;
            bool resolved = false;
            if (local.get_x() > -ext.get_x() && local.get_x() < ext.get_x() &&
                local.get_y() > -ext.get_y() && local.get_y() < ext.get_y() &&
                local.get_z() > -ext.get_z() && local.get_z() < ext.get_z()) {
                f32 dx = fminf(ext.get_x() - local.get_x(), local.get_x() + ext.get_x());
                f32 dy = fminf(ext.get_y() - local.get_y(), local.get_y() + ext.get_y());
                f32 dz = fminf(ext.get_z() - local.get_z(), local.get_z() + ext.get_z());
                if (dx <= dy && dx <= dz) {
                    localHit.set_x(local.get_x() > 0.0f ? ext.get_x() : -ext.get_x());
                    localOut = math::Vec3(local.get_x() > 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f);
                } else if (dy <= dx && dy <= dz) {
                    localHit.set_y(local.get_y() > 0.0f ? ext.get_y() : -ext.get_y());
                    localOut = math::Vec3(0.0f, local.get_y() > 0.0f ? 1.0f : -1.0f, 0.0f);
                } else {
                    localHit.set_z(local.get_z() > 0.0f ? ext.get_z() : -ext.get_z());
                    localOut = math::Vec3(0.0f, 0.0f, local.get_z() > 0.0f ? 1.0f : -1.0f);
                }
                resolved = true;
            } else {
                math::Vec3 clamped(
                    fmaxf(-ext.get_x(), fminf(ext.get_x(), local.get_x())),
                    fmaxf(-ext.get_y(), fminf(ext.get_y(), local.get_y())),
                    fmaxf(-ext.get_z(), fminf(ext.get_z(), local.get_z())));
                math::Vec3 delta = local - clamped;
                f32 dSq = delta.LengthSquared();
                if (dSq < minDistSq) {
                    minDistSq = dSq;
                    localHit = clamped;
                    localOut = delta;
                    resolved = true;
                }
            }
            if (resolved) {
                bestOut = axisX * localOut.get_x() + axisY * localOut.get_y() + axisZ * localOut.get_z();
                bestHit = obb.GetCenter() + axisX * localHit.get_x() + axisY * localHit.get_y() +
                          axisZ * localHit.get_z() - math::Vec3(0.0f, halfH, 0.0f);
                hit = true;
            }
        }
        if (hit) {
            bestOut.Normalize();
            m_Position = bestHit + bestOut * halfW;
        }
    }

    const f32 degToRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    f32 dirRad = m_Direction.m_Dir * degToRad;
    collision::object::ObjRoot* hitRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);

    collision::hit::ShapeObj* thinHammer = hitRoot->FindShape("thin_hammerhit");
    if (thinHammer->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        thinHammer->MarkChanged();
        thinHammer->GetShape<collision::shape::YAOBB>().matrix.SetRotate(math::Vec3(0.0f, dirRad, 0.0f));
    }

    f32 windDist = 6.5f;
    if (m_ModelLoads.m_Model.get() != nullptr && m_ModelLoads.m_Model->getCurrentObj() != nullptr &&
        m_ModelLoads.m_Model->getCurrentObj()->m_Locators != nullptr) {
        const nn::g3d::SkeletonObj* skel = m_ModelLoads.m_Model->getCurrentObj()->m_Locators->m_Skeleton;
        s32 boneIdx = gfx::lct::FindBoneIndex(skel, "Lct_EF");
        if (boneIdx >= 0) {
            const f32* row = reinterpret_cast<const f32*>(&skel->GetWorldMtxArray()[boneIdx]._m.val[3]);
            f32 dx = row[0] - m_Position.get_x();
            f32 dz = row[2] - m_Position.get_z();
            windDist = math::Vec3(dx, 0.0f, dz).Length() * 0.9f + 6.5f;
        }
    }
    collision::hit::ShapeObj* windHit = hitRoot->FindShape("wind_hit");
    if (windHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        windHit->MarkChanged();
        f32 dir = m_Direction.isLeft() ? -windDist : windDist;
        f32 camRad = m_ModelLoads.m_Model->getCamAngle() * degToRad;
        f32 s = sinf(camRad);
        f32 c = cosf(camRad);
        math::Vec3 offset(dir * c, 1.25f, dir * s);
        math::Mtx43 rot = math::Mtx43::MakeRotation(math::Vec3(0.0f, dirRad, 0.0f));
        rot.SetTranslate(offset);
        windHit->GetShape<collision::shape::YAOBB>().matrix = rot;
    }

    collision::hit::ShapeObj* kouraHit = hitRoot->FindShape("koura_hit");
    if (kouraHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        kouraHit->MarkChanged();
        kouraHit->GetShape<collision::shape::YAOBB>().matrix.SetRotate(math::Vec3(0.0f, dirRad, 0.0f));
    }

    collision::hit::ShapeObj* blastHit = hitRoot->FindShape("blast_hit");
    if (blastHit->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        blastHit->MarkChanged();
        blastHit->GetShape<collision::shape::YAOBB>().matrix =
            math::Mtx43::MakeRotation(math::Vec3(0.0f, dirRad, 0.0f));
    }
}

// 0x710042b5c0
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
        // The distance is kept and the separation checked on both paths (main's still path joins here).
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

// 0x710042ba18
void Party::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }

    if (!isDrawn()) {
        m_StateTime = 0;
    } else {
        player::Player* followed = static_cast<player::Player*>(m_Target.second);
        if (followed != nullptr && followed->m_StopWait != nullptr && followed->m_StopWait->stopped &&
            !followed->m_StopWait->restarting) {
            m_StateTime = 0;
        } else {
            m_StateTime++;
        }
    }

    // An idle partner that may be called starts its idle action (1) when Mario is not in the
    // state 0x20.
    if (isDrawn() && !player::Player::isRunning(m_ActionContext) && canBeCalled() && (m_DrawFlags & 0x8000) != 0) {
        player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr || mario->m_StateManager->m_Current == nullptr ||
            mario->m_StateManager->m_Current->m_Id != 0x20) {
            startAction(1, false, false);
            if (m_ActionId != -1 && m_ActionContext.get() != nullptr) {
                as::g_Manager->executeContext(m_ActionContext);
                if (m_Access != nullptr && m_Access->balloonType != 0) {
                    m_HitCheckFlags &= ~4;
                }
                if (!player::Player::isRunning(m_ActionContext)) {
                    m_Action.m_Current = false;
                    m_ActionWait.m_Current = false;
                    m_ActionId = -1;
                }
            }
        }
    }

    bool resetPath = false;
    if (!m_Target.isSecond) {
        chr::Chr* target = m_Target.first;
        if (target != nullptr) {
            m_Trace.m_Restarted = *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(target) + 0x13a0);
            if (reinterpret_cast<const as::ContextHandle*>(reinterpret_cast<const u8*>(target) + 0x9d0)->get() !=
                nullptr) {
                resetPath = true;
            }
        }
    } else {
        player::Player* target = static_cast<player::Player*>(m_Target.second);
        if (target != nullptr) {
            m_Trace.m_Restarted = *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(target) + 0x10a8);
            if (target->m_InDamageEvent || target->m_DamageEvent.get() != nullptr ||
                target->m_SystemCtrlEvent.get() != nullptr) {
                resetPath = true;
            }
        }
    }

    if (resetPath || m_Trace.m_Restarted) {
        m_Trace.m_Restarted = true;
        m_Trace.m_Path.clear();
        m_Trace.m_Free.clear();
        for (s32 i = 0; i < Trace::POINT_COUNT; i++) {
            m_Trace.m_Free.push_back(m_Trace.m_Points[i]);
        }
        m_Trace.m_Count = 0;
        m_Trace.m_Restarted = false;
    } else {
        chr::Chr* target = m_Target.get();
        if (target != nullptr) {
            m_Trace.add(target, this, m_Command.get() != nullptr);
        }
    }

    if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x698)) {
        bool hitRunning = player::Player::isRunning(m_Command);
        if (player::Player::isRunning(m_CancelAction)) {
            hitRunning = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        hitRunning = ((mario->m_Flags->action & 0xa00) != 0) || hitRunning;

        chr::Chr* overlapTarget = nullptr;
        f32 range = 0.8f;
        bool half = false;
        if (m_PartyMemberType > 7) {
            player::Player* p = player::g_Manager->find("mario");
            Party* partner = party::g_Manager->m_Following;
            if (partner == nullptr) {
                overlapTarget = p;
            } else {
                f32 distP = math::Vec3(m_Position.get_x() - p->m_Position.get_x(), 0.0f,
                                       m_Position.get_z() - p->m_Position.get_z())
                                .Length();
                f32 distPartner = math::Vec3(m_Position.get_x() - partner->m_Position.get_x(), 0.0f,
                                             m_Position.get_z() - partner->m_Position.get_z())
                                      .Length();
                overlapTarget = (distP < distPartner) ? static_cast<chr::Chr*>(p) : static_cast<chr::Chr*>(partner);
            }
            range = 0.8f;
        } else if (m_PartyMemberType == 3) {
            overlapTarget = player::g_Manager->find("mario");
            range = 0.8f;
            hitRunning = false;
            half = true;
        } else if (m_PartyMemberType == 5) {
            overlapTarget = player::g_Manager->find("mario");
            if (hitRunning) {
                range = 0.1f;
                hitRunning = false;
                half = true;
            } else {
                range = 0.8f;
                hitRunning = false;
                half = true;
            }
        } else {
            overlapTarget = player::g_Manager->find("mario");
            range = 0.4f;
        }
        correctOverlap(overlapTarget, range, 1.2f, hitRunning, half, false);
    }

    chr::Chr::updateHit();

    if (m_GroundInfo != nullptr && m_GroundInfo->isResolved) {
        bool skipSnap = player::Player::isRunning(m_Command);
        if (player::Player::isRunning(m_CancelAction)) {
            skipSnap = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        if ((mario->m_Flags->action & 0xa00) == 0 && !skipSnap && !m_NoFollowMove &&
            (m_StatusFlags & 6) == 0 && m_PartyMemberType == 5) {
            CollisionResult res;
            CollisionSegment seg(math::Vec3(m_Position.get_x(), m_Position.get_y() + 1.0f, m_Position.get_z()),
                                 math::Vec3(m_Position.get_x(), m_Position.get_y() + 0.0f, m_Position.get_z()));
            if (g_CollisionScene->checkSegment(&res, seg, nullptr, getCollisionMask()) &&
                static_cast<s16>(res.m_Hit.m_Material) >= 0) {
                m_Position.set_y(res.m_Hit.m_Pos.get_y());
            }
        }
    }

    std::deque<math::Vec3>* trail = &m_FollowHistory;
    if ((m_StateManager->m_Current->m_Id & ~1) == 2) {
        if (trail->size() >= 31) {
            trail->pop_front();
        }
        trail->push_back(m_Position);
    } else {
        trail->clear();
    }

    collision::object::ObjRoot* hitRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    for (std::vector<collision::hit::HitInfoUnit*>::const_iterator it = hitRoot->m_HitInfos.m_Units.begin();
         it != hitRoot->m_HitInfos.m_Units.end(); ++it) {
        collision::hit::HitInfoUnit* pair = *it;
        if (pair->m_Other != nullptr && pair->m_Other->m_Name == std::string("koura_hit") && pair->m_Self != nullptr &&
            pair->m_Self->m_Owner != nullptr) {
            reinterpret_cast<chr::ChrHandle*>(reinterpret_cast<u8*>(this) + 0x2760)
                ->assign(static_cast<chr::Chr*>(pair->m_Self->m_Owner->m_User));
        }
        if (pair->m_Self != nullptr && pair->m_Self->m_Name == std::string("koura_hit") && pair->m_Other != nullptr &&
            pair->m_Other->m_Owner != nullptr) {
            reinterpret_cast<chr::ChrHandle*>(reinterpret_cast<u8*>(this) + 0x2760)
                ->assign(static_cast<chr::Chr*>(pair->m_Other->m_Owner->m_User));
        }
    }

    m_StateManager->postCollision();

    if ((m_StatusFlags & 1) != 0 && isVisible()) {
        s32 partyId = pouch::GetPartyId(m_Name);
        f32 radius = partyId < 8 ? gfx::g_Manager->m_GobjManager->m_MapParams[partyId + 1] : 1.5f;
        nn::util::Float3 pos = {m_Position.get_x(), m_Position.get_y(), m_Position.get_z()};
        if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(pos, radius, 1);
        }
    }

    collision::hit::ShapeObj* kouraShape = hitRoot->FindShape("koura_hit");
    if (kouraShape->m_Active &&
        (kouraShape->m_Owner == nullptr || (kouraShape->m_Owner->m_Enabled && kouraShape->m_Owner->m_Active)) &&
        kouraShape->m_Enabled) {
        s32 partyId = pouch::GetPartyId(m_Name);
        f32 radius = partyId < 8 ? gfx::g_Manager->m_GobjManager->m_MapParams[partyId + 1] : 1.5f;
        nn::util::Float3 pos = {m_Position.get_x(), m_Position.get_y(), m_Position.get_z()};
        if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(pos, radius, 0x10);
        }
    }

    collision::hit::ShapeObj* windShape = hitRoot->FindShape("wind_hit");
    if (windShape->m_Active) {
        if ((windShape->m_Owner == nullptr || (windShape->m_Owner->m_Enabled && windShape->m_Owner->m_Active)) &&
            windShape->m_Enabled && (sys::g_Counter & 1) != 0) {
            nn::util::Float3 pos = {m_Position.get_x() + windShape->m_HitPos.get_x(), m_Position.get_y() + 0.0f,
                                    m_Position.get_z() + windShape->m_HitPos.get_z()};
            if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
                grass->addInfluencer(pos, windShape->m_HitDistance, 1);
            }
        }
        bool stopped = m_Action.m_Current || m_SubCommand.get() != nullptr;
        player::Player* mario = player::g_Manager->find("mario");
        gfx::g_Manager->m_GobjManager->m_InfluenceMode = ((mario->m_Flags->action & 0xa00) != 0) || stopped;
    }

    collision::hit::ShapeObj* blastShape = hitRoot->FindShape("blast_hit");
    if (blastShape->m_Active &&
        (blastShape->m_Owner == nullptr || (blastShape->m_Owner->m_Enabled && blastShape->m_Owner->m_Active)) &&
        blastShape->m_Enabled) {
        nn::util::Float3 pos = {m_Position.get_x() + blastShape->m_HitPos.get_x(),
                                m_Position.get_y() + blastShape->m_HitPos.get_y(),
                                m_Position.get_z() + blastShape->m_HitPos.get_z()};
        if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(pos, blastShape->m_HitDistance, 0x10);
        }
    }

    if ((m_DrawFlags & 0x80) != 0) {
        s32 mat;
        if (!m_SurfaceFound) {
            if (!isCheckToHitMapLower()) {
                if ((m_StatusFlags & 0x206) != 0) {
                    return;
                }
                mat = m_HitFootMaterials[0];
            } else {
                mat = m_HitFootMaterials[1];
            }
        } else {
            mat = m_SurfaceMaterial;
        }
        if (mat == 0xc && (m_StatusFlags & 0x20000000000ULL) == 0 && isVisible() && m_MoveSpeed > 0.0f) {
            m_Footprints->updateHit(m_Position, m_Dir, m_MoveSpeed);
        }
    }
}

// 0x710042cc14
void Party::onEvent(const chr::ChrEvent& event) {
    if (event.get<chr::color::OnSetBadgeColor>() != nullptr && m_SlitModel != nullptr) {
        m_SlitModel->replayAnime();
    }
}

// 0x710042cd90
void Party::notifyEvent(const std::function<void(chr::ModelCtrl&)>& func) {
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
        startAction(2, true, false);
    }
}

// Runs the action's script with the partner's name as its argument.
static inline void RunActionScript(Party* party, const char* decl) {
    as::ContextHandle handle = party->runAction(decl);
    if (as::Context* ctx = party->m_ActionContext.get()) {
        as::string name(party->m_Name);
        ctx->m_ScriptContext->SetArgObject(0, &name);
    }
}

// m_ActionContext.get() for startAction's result.
// FAKE: FAKE_VALUE (docs/FAKES.md) on the slot hides the entry's address from the link-time GVN,
// so it does not reuse the wait test's slot load here (main reloads the slot on every path).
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

// 0x710042d04c
// The handle runAction returns stays in scope over the name argument, so the name keeps its own
// stack slot and the handle's slot is shared with the callback of the inlined executeContext
// (main's frame). The wait block is the idle-action caller's (update) pattern.
as::ContextHandle Party::startAction(s32 action, bool wait, bool flag) {
    m_ActionId = action;
    m_StopWaitGround.m_Current = flag;
    const std::string* decls =
        reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(this) + 0x25b8);
    RunActionScript(this, decls[static_cast<u32>(action)].c_str());
    if (wait && m_ActionId != -1 && m_ActionContext.get() != nullptr) {
        as::ContextHandle context = m_ActionContext;
        as::g_Manager->executeContext(context);
        if (m_Access != nullptr && m_Access->balloonType != 0) {
            m_HitCheckFlags &= ~4;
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

// The partner's jump and step state back to rest as a state starts (inlined into the states at
// link time). The collision object is copied and the copy dropped; its scope ends after the frame
// count is cleared, which keeps that store apart from the parameters' memset (main stores the
// frame alone).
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

namespace wld {
namespace chr {

// Adds a part holding the box shape (shape kind 5) to the set.
// 0x7100425f60
HitShape::Part* HitShape::addBox(std::string_view name, const Box& box, u32 group, u32 collideMask) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
    // The box is copied as the shape's own type (its matrix copy).
    new (&raw->GetShape<collision::shape::YAOBB>())
        collision::shape::YAOBB(*reinterpret_cast<const collision::shape::YAOBB*>(&box));
    raw->m_ShapeKind = collision::hit::SHAPE_KIND_YAOBB;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::YAOBB>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(this);
    collision::hit::ShapeObj* part = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = root;
    root->m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = collideMask;
    return reinterpret_cast<Part*>(part);
}

}  // namespace chr
}  // namespace wld
