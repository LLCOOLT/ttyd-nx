// The field's partners (wld::fld::party::Party) and their manager (wld::fld::party::Manager).

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <string_view>

#include "as/manager.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/cam/manager.h"
#include "wld/chr/manager.h"
#include "wld/chr/script_func.h"
#include "wld/chr/slit_model_ctrl.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/party/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "wld/fld/party/party.h"
#include "wld/fld/party/trace.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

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
    m_ActionFunc = std::string(decl);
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
    return !(player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) &&
           !running;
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

// The segment test against the map's mesh. TODO: main calls it on the map's octree (the
// CollisionMap's m_Tree, tested for null first); game.h declares it on CollisionWorld.
static inline bool CheckMapSegment(const CollisionSegment& segment, CollisionResult* result) {
    CollisionMap* map = g_CollisionScene->m_Scene;
    if (map->m_Tree == nullptr) {
        return false;
    }
    u64 filter = 0;
    g_CollisionScene->checkSegmentScene(segment, result, &filter, nullptr, 0, 0);
    return result->m_Object != nullptr;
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
    CollisionResult above;
    if (g_CollisionScene->checkSegment(&above,
                                       CollisionSegment(pos + math::Vec3(0.0f, 0.1f, 0.0f),
                                                        pos + math::Vec3(0.0f, 4.0f, 0.0f)),
                                       nullptr, getCollisionMask())) {
        return false;
    }
    CollisionResult floor;
    CollisionResult wall;
    bool blocked = CheckMapSegment(CollisionSegment(pos + math::Vec3(0.0f, 1.0f, 0.0f),
                                                    dest + math::Vec3(0.0f, 1.0f, 0.0f)),
                                   &wall);
    if (!blocked) {
        blocked = g_CollisionScene->checkFloor(
            CollisionSegment(pos + math::Vec3(0.0f, m_HitHeight, 0.0f), dest + math::Vec3(0.0f, m_HitHeight, 0.0f)),
            &floor);
    }
    if (!blocked) {
        m_StateTime = 0;
        f32 rise = dest.get_y() - pos.get_y();
        if (rise <= 0.0f) {
            return false;
        }
        if (rise / (dest - pos).Length() <= 10.0f) {
            return false;
        }
        m_FollowDest = m_FollowPath.back().pos;
        return true;
    }
    // Blocked: a jump only helps when the way is clear higher up.
    CollisionResult low;
    if (g_CollisionScene->checkSegment(
            &low,
            CollisionSegment(math::Vec3(pos.get_x(), pos.get_y() + 1.2f, pos.get_z()),
                             math::Vec3(dest.get_x(), pos.get_y() + 1.2f, dest.get_z())),
            nullptr, getCollisionMask())) {
        CollisionResult high;
        if (!g_CollisionScene->checkSegment(
                &high,
                CollisionSegment(math::Vec3(pos.get_x(), pos.get_y() + 3.75f, pos.get_z()),
                                 math::Vec3(dest.get_x(), pos.get_y() + 3.75f, dest.get_z())),
                nullptr, getCollisionMask())) {
            return static_cast<u32>(m_FollowJumpCount) < 4;
        }
        m_StateTime = 0;
        return false;
    }
    m_StateTime = 0;
    f32 rise = dest.get_y() - pos.get_y();
    if (rise > 0.0f && 10.0f < rise / (dest - pos).Length()) {
        return true;
    }
    return false;
}

// Tests the way from `from` to `to` against the map at one and two and a half units up; what it
// finds is not used (0x710042e120).
// 0x710042e120
static void CheckWallBetween(const math::Vec3& from, const math::Vec3& to) {
    CollisionResult low;
    if (CheckMapSegment(CollisionSegment(from + math::Vec3(0.0f, 1.0f, 0.0f), to + math::Vec3(0.0f, 1.0f, 0.0f)),
                        &low)) {
        return;
    }
    CollisionResult high;
    CheckMapSegment(CollisionSegment(from + math::Vec3(0.0f, 2.5f, 0.0f), to + math::Vec3(0.0f, 2.5f, 0.0f)), &high);
}

// 0x710042e24c
bool Party::isHiddenFollowing() {
    if (isDrawn() || !m_Following) {
        return false;
    }
    if (m_FloatState != nullptr && m_FloatState->floating) {
        return false;
    }
    return m_Culled;
}

// Whether `pos` projects outside the screen (a margin of 0.2 past its edges).
static inline bool IsOffScreen(const math::Vec3& pos) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&screen, pos);
    return 1.2f <= screen.get_x() || screen.get_x() <= -1.2f || screen.get_y() <= -1.2f || 1.2f <= screen.get_y();
}

// 0x710042e2a8
bool Party::isOutOfScreen() {
    f32 half = m_HitWidth * 0.5f;
    f32 x = m_Position.get_x();
    f32 y = m_Position.get_y();
    f32 z = m_Position.get_z();
    math::Vec3 rightBottom(x + half, y, z);
    math::Vec3 leftBottom(x - half, y, z);
    math::Vec3 rightTop(x + half, y + m_HitHeight, z);
    math::Vec3 leftTop(x - half, y + m_HitHeight, z);
    return IsOffScreen(rightBottom) && IsOffScreen(leftBottom) && IsOffScreen(rightTop) && IsOffScreen(leftTop);
}

// 0x710042e550
bool Party::isFarFromTarget() {
    chr::Chr* target = m_Target.get();
    math::Vec3 pos = m_Position;
    f32 radius;
    if (target == nullptr) {
        radius = m_HitWidth * 0.5f;
    } else {
        pos = target->m_Position;
        radius = (m_HitWidth + target->m_HitWidth) * 0.5f + 0.5f;
    }
    f32 range = radius + 10.0f;
    return range * range < (pos - m_Position).LengthSquared();
}

// 0x710042ed8c
void Party::resetFollow(bool reset) {
    m_FollowReset.m_Current = reset;
    if (!reset) {
        return;
    }
    while (!m_FollowPath.empty()) {
        m_FollowPath.erase(m_FollowPath.begin());
    }
    while (!m_FollowFree.empty()) {
        m_FollowFree.erase(m_FollowFree.begin());
    }
    for (s32 i = 0; i < FOLLOW_POINT_COUNT; i++) {
        m_FollowFree.push_back(m_FollowPoints[i]);
    }
    m_FollowPointCount = 0;
    m_FollowPathFull = false;
    FollowPoint& point = m_FollowFree.front();
    m_FollowFree.erase(point);
    point.pos = m_Position;
    if (isDrawn()) {
        point.mode = 0;
    } else {
        point.mode = isCulled() ? 2 : 1;
    }
    m_FollowPath.push_back(point);
    m_FollowDest = m_Position;
}

// 0x710042e7dc
void Party::restart(std::string stopName) {
    m_StopNames.erase(std::remove(m_StopNames.begin(), m_StopNames.end(), stopName), m_StopNames.end());
    m_StopNames.shrink_to_fit();
    if (!m_StopNames.empty()) {
        return;
    }
    m_StopRequest.m_Request = false;
    m_StopWaitGround.m_Request = false;
    if (m_FollowReset.get()) {
        if (chr::Chr* target = m_Target.get()) {
            m_FollowDest = target->m_Position;
        }
        if (!m_FollowPath.empty()) {
            s32 count = 0;
            for (FollowPointList::iterator it = m_FollowPath.begin(); it != m_FollowPath.end(); ++it) {
                count++;
            }
            do {
                FollowPoint& point = m_FollowPath.back();
                m_FollowPath.erase(point);
                m_FollowFree.push_front(point);
            } while (--count != 0);
            m_StopNames.clear();
        }
    }
    m_StopNoMove = false;
}

// 0x710042fbb8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Party::resetAction(bool forceResetFollow) {
    as::Context* damage = m_DamageEvent.get();
    if (damage == nullptr || damage->m_State != as::Context::STATE_RUNNING) {
        return;
    }
    as::g_Manager->stopContext(m_DamageEvent, true);
    m_DamageEventStarted = false;
    m_DamageEvent.reset();
    // TODO: the word at 0x9cc is cleared, and the handle at 0x9e8 reset, with it.
    if (forceResetFollow) {
        runAction("void force_reset_follow()");
        if (as::Context* action = m_ActionContext.get()) {
            action->m_Party = util::Handle<Party>(this);
            as::Manager* manager = as::g_Manager;
            if (m_ActionContext.get()->m_State == as::Context::STATE_RUNNING) {
                manager->executeContext(m_ActionContext.get(), false, std::function<void(as::Context*)>(), false);
            }
            manager->executeInherited();
            as::g_Manager->stopContext(m_ActionContext, true);
            m_ActionContext.reset();
            m_Action.m_Current = false;
            m_ActionWait.m_Current = false;
            m_ActionId = -1;
        }
    }
    // TODO: for each model of the partner (the model's object list at 0x100, made current in turn
    // through its index at 0xf8 and restored after): when its animation map (0x5c0, keyed by u16)
    // holds an animation of kind 6 and the object's mode (0x910) is 2, the mode becomes {1, 2}
    // and the animation's rate (0x144) 0.12.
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
        m_FollowDest = m_Target.get()->m_Position;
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

// Sets the hit object of the partner's kind up on its hit shape; a partner without a hit area
// gets status bit 0x2000. TODO: the hit objects are the table behind GOT 0x7100f0bf10 (its +0x38,
// at +0x30 by kind, +0x80 for -1), and the object's slot 2 takes the shape and the owner.
static void SetupHitObject(Party* party, const data::PartyData* data, f32 area) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_HitObjType' in 'wld::fld::party::Party').
}

// 0x7100436a50
void Party::onAnimeEvent(s32 event) {
    // TODO: the event numbers, the pera types and the model calls are not named; this follows
    // main's order.
    if (event == 8) {
        if (m_ModelLoads.m_MotionSource != nullptr && strcmp(m_ModelLoads.m_MotionName.c_str(), "") != 0) {
            m_ModelLoads.m_MotionName.assign("");
            m_ModelLoads.reload();
        }
        m_Direction.setPeraType(0xb);
        return;
    }
    if (event == 3) {
        m_Direction.setPeraType(9);
        const data::PartyData* data = data::FindPartyData(m_FloatState->dataName);
        f32 height = data->hitHeight;
        m_HitWidth = 0.6f;
        m_HitDepth = 0.6f;
        m_HitHeight = height;
        refreshHitShape();
        SetupHitObject(this, data, height * 0.6f);
        return;
    }
    if (event != 0) {
        return;
    }
    m_Direction.setPeraType(m_ModelLoads.m_ModelKind == 1 &&m_ModelLoads.hasBackModel() ? 2 : 1);
    m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
    m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
    m_Direction.m_Flags = (m_Direction.m_Flags & ~chr::DIRECTION_KEEP_SIDE) | chr::DIRECTION_RESET_PERA;
    if (static_cast<u32>(m_Direction.m_PeraType - 1) < 4) {
        if (m_FloatState->fixedPera) {
            m_Direction.setPeraType(1);
        } else {
            m_Direction.setPeraType(m_ModelLoads.m_ModelKind == 1 &&m_ModelLoads.hasBackModel() ? 2 : 1);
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
    // TODO: the model's bone "Export" (found by name in its skeleton, its bone animation made on
    // first use, 0x180 bytes) is put back at the origin, and the model marked changed (+0x6c0).
    if (m_Pera->m_Type != chr::PERA_SLIT) {
        return;
    }
    m_Direction.m_Flags &= ~chr::DIRECTION_RESET_PERA;
    const data::PartyData* data = data::FindPartyData(m_FloatState->dataName);
    m_HitHeight = data->hitHeight;
    m_HitWidth = data->hitWidth;
    m_HitDepth = data->hitDepth;
    refreshHitShape();
    SetupHitObject(this, data, data->hitWidth * data->hitHeight);
}

// 0x7100436fb0
void Party::startTalk(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        m_SlitModel->setAnime(name, true);
        return;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->start(this, name);
        return;
    }
    changeAnime(name, 0.0f, 0, false, false);
}

// 0x7100437030
void Party::startTalkLoop(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        m_SlitModel->setAnime(name, true);
        return;
    }
    if (m_TalkAnim != nullptr) {
        m_TalkAnim->startLoop(this, name);
        return;
    }
    changeAnime(name, 0.0f, 0, false, true);
}

// 0x71004370b0
bool Party::hasTalkAnime(const char* name) {
    if (m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return m_SlitModel->m_Loads.hasAnime(name, m_SlitModel->m_Loads.m_ModelStyle, true);
    }
    return m_ModelLoads.hasAnime(name, m_ModelLoads.m_ModelStyle, true);
}

// The model the partner shows: the slit model's in the slit mode.
static inline gfx::Handle<base::Model>& ShownModel(Party* party) {
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        return party->m_SlitModel->m_Loads.m_Model;
    }
    return party->m_ModelLoads.m_Model;
}

// 0x71004370dc
f32 Party::getModelAlpha() {
    gfx::ModelAnim* anim = ShownModel(this)->getObj()->m_AnimSet->m_Anims[0];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_EndFrame;
    }
    return 0.0f;
}

// 0x710043716c
f32 Party::getModelFrame() {
    gfx::ModelAnim* anim = ShownModel(this)->getObj()->m_AnimSet->m_Anims[0];
    if (anim == nullptr) {
        return 1.0f;
    }
    return anim->m_IsLooped ? 1.0f : 0.0f;
}

// 0x710043720c
void Party::updateAbility() {}

// Whether `script` has the function "void <name>(void)" (0x7100437820).
// 0x7100437820
static bool HasVoidFunction(as::ScriptHandle script, const char* name) {
    if (name == nullptr) {
        return false;
    }
    as::Manager* manager = as::g_Manager;
    char decl[256];
    sprintf(decl, "void %s(void)", name);
    std::string declaration(decl);
    return manager->findFunction(script.get(), declaration.c_str(), nullptr, false) != nullptr;
}

// Sets `func` to the first of `name` and `altName` that `script` has, else to `defaultName`; the
// slot is named `name` (0x7100437210; the partner's setup).
// 0x7100437210
static void SetScriptFunc(chr::ScriptFunc* func, const char* name, const char* altName, const char* defaultName,
                          as::ScriptHandle script) {
    const char* chosen = name;
    if (!HasVoidFunction(as::ScriptHandle(script.get()), name)) {
        chosen = HasVoidFunction(as::ScriptHandle(script.get()), altName) ? altName : defaultName;
    }
    func->set(name, chosen, as::ScriptHandle(script.get()), true, false, nullptr);
}

// 0x7100437460
void* Party::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

// The steepest floor normal a partner stands on (TODO: the float at 0x84 of the object behind GOT
// 0x7100f0bec8; not traced).
f32 GetFloorNormalLimit();

// Whether the ground below `pos` is no place to stand (0x7100437500): nothing within 1.2 units,
// too steep a floor, a map object that says so, or a floor of a kind a partner
// cannot stand on. Else `groundPos` gets the hit position.
// 0x7100437500
static bool IsUnsafeGround(math::Vec3 pos, math::Vec3* groundPos) {
    CollisionResult result;
    CollisionSegment segment(pos + math::Vec3(0.0f, 1.2f, 0.0f), pos + math::Vec3(0.0f, -1.2f, 0.0f));
    {
        // The octree is held for the test (TODO: the receiver, as in CheckMapSegment).
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        u64 filter = 0;
        g_CollisionScene->checkSegmentScene(segment, &result, &filter, nullptr, PARTY_COLLISION_MASK, 0);
    }
    if (result.m_Object == nullptr) {
        return true;
    }
    // TODO: the limit is the float at 0x84 of the object behind GOT 0x7100f0bec8 (not traced).
    if (result.m_Normal.get_y() <= GetFloorNormalLimit()) {
        return true;
    }
    // The map object the floor belongs to, by its name.
    std::string name(static_cast<const char*>(result.m_Object));
    mobj::Mobj* owner = nullptr;
    for (chr::Chr& chr : chr::g_Manager->m_ChrList) {
        if (strcmp(chr.m_Name, name.c_str()) == 0) {
            owner = chr::DynamicCast<mobj::Mobj>(&chr);
            break;
        }
    }
    if (owner != nullptr && owner->m_Dispos != nullptr && owner->m_Dispos->noPartyStand) {
        return true;
    }
    // The floor types 0x18, 0x1c, 0x2d and 0x41 and the kinds 0x20011080800080 (not named).
    u32 type = static_cast<u8>(result.m_Word28) - 0x18;
    if ((type <= 0x29 && ((0x20000020011ULL >> type) & 1)) || (result.m_Attribute & 0x20011080800080ULL)) {
        return true;
    }
    if (groundPos != nullptr) {
        *groundPos = result.m_Pos;
    }
    return false;
}

// 0x7100423090
Party::Party(Manager* manager) : chr::Chr(reinterpret_cast<chr::Owner*>(manager), nullptr) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'setKind').
}

// Only the members' destructors (the state manager, the scripts' contexts and functions, the
// stop names and the slit model).
// 0x71004236fc
Party::~Party() {}

// 0x7100423e90
void Party::init(const EntryParam& param) {
    // TODO: 8400 bytes. It reads the partner's record and script, sets the hit sizes, then adds
    // the partner's hit parts: "thin_hammerhit" (group 0x40000, mask 0x1020) with its reaction
    // cleared, and for the partners that have them "koura_hit", "wind_hit" and "blast_hit"
    // (group 0x10000, mask 0x411a).
    chr::HitShape::Box box;
    f32 halfDepth = m_HitDepth * 0.5f;
    box.halfSize = math::Vec3(m_HitWidth * 0.5f, halfDepth, 0.5f);
    box.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
    box.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
    box.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
    box.offset = math::Vec3(0.0f, halfDepth, 0.0f);
    m_HitShape->addBox("thin_hammerhit", box, 0x40000, 0x1020);
    m_HitShape->findPart("thin_hammerhit")->reaction = 0;
    (void)param;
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
    m_JumpData = data;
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
    // TODO: 14736 bytes, drafted to its frame only: when the partner is set up it follows its
    // target (the follow points, the far and hidden checks, the warp back to the target), runs
    // its state machine and its action scripts (startAction), and keeps its visibility in step
    // with Mario's ($_0 tests a point, 0x7100430dc0).
    if (!m_UpdateEnabled) {
        return;
    }
    m_StateManager->update();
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
    m_SlitModel->setAnimeEnabled(m_SlitModel->hasAnime(std::string_view(modelName, std::strlen(modelName))));
    s32 mode = m_Pera->m_Type;
    applySystemFlag(&m_SlitModel->m_Loads);
    applySystemFlag(&m_SlitModel->m_Loads2);
    applySystemFlag(&m_SlitModel->m_Loads3);
    bool isSlit = (mode == 3);
    applySystemFlag(&m_SlitModel->m_Loads4);
    m_SlitModel->update(m_ModelLoads, isSlit);
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model.get()->getCurrentObj();
    auto it = obj->m_Components.find(gfx::AfterReflectionComponent::KIND);
    if (it != obj->m_Components.end()) {
        gfx::AfterReflectionComponent* comp = static_cast<gfx::AfterReflectionComponent*>(it->second);
        if (comp != nullptr && comp->m_Link != nullptr) {
            comp->m_Link->m_Target->m_Show = (mode != 3);
        }
    }
}

// 0x7100429f68
void Party::updateMove() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_HoldPlace').
}

// 0x710042b5c0
void Party::separateFrom(f32 range, f32 rate, chr::Chr* chr, bool keepCount) {
    if (!chr->m_HitShape->isEnabled()) {
        return;
    }

    f32 pushRate = m_StrongStopResolve ? 1.0f : rate;
    f32 distRadius = (m_HitWidth + chr->m_HitWidth) * range;
    math::Vec3 delta = m_Position - chr->m_Position;
    f32 distSq = delta.LengthSquared();

    if (distSq >= distRadius * distRadius) {
        if (!keepCount) {
            m_SeparateTime = 0;
        }
        m_SeparateDistance = 0.0f;
        m_Separating = false;
        return;
    }

    math::Vec3 dir;
    if (distSq < 0.001f) {
        f32 rad = nn::util::DegreeToRadian(chr->m_Dir);
        f32 s = sinf(rad);
        f32 c = cosf(rad);
        math::Vec3 base(0.0f, 0.0f, -1.0f);
        dir = math::Vec3(base.get_x() * c - base.get_z() * s, 0.0f, base.get_x() * s + base.get_z() * c);
    } else {
        delta.set_y(0.0f);
        dir = delta;
        dir.Normalize();
    }

    math::Vec3 chrVel = chr->m_Velocity;
    chrVel.set_y(0.0f);
    if (chrVel.LengthSquared() >= 0.001f) {
        chrVel.Normalize();
        if (dir.Dot(chrVel) > 0.99f) {
            f32 rad = nn::util::DegreeToRadian(30.0f);
            f32 s = sinf(rad);
            f32 c = cosf(rad);
            dir = math::Vec3(c * dir.get_x() - s * dir.get_z(), 0.0f, s * dir.get_x() + c * dir.get_z());
        }
    }

    if (pushRate > 0.0f) {
        f32 dist = (chr->m_Position - m_Position).Length();
        math::Vec3 v1 = chr->m_Velocity;
        v1.set_y(0.0f);
        bool moving = false;
        if (v1.LengthSquared() >= 0.001f) {
            moving = true;
        } else {
            math::Vec3 v2 = m_Velocity;
            v2.set_y(0.0f);
            if (v2.LengthSquared() >= 0.001f) {
                moving = true;
            }
        }
        if (!moving) {
            if (m_SeparateDistance > dist) {
                m_Separating = true;
            }
        } else {
            m_SeparateDistance = dist;
            if (m_Separating) {
                if (chr->m_MoveSpeed > 0.0f) {
                    m_Separating = false;
                    m_SeparateDistance = 0.0f;
                } else {
                    distRadius = (m_Position - chr->m_Position).Length() + 0.1f;
                }
            }
        }

        math::Vec3 offset = dir * (distRadius + 0.01f);
        math::Vec3 targetPos = chr->m_Position + offset;
        math::Vec3 d = targetPos - m_Position;
        m_Position.set_x(m_Position.get_x() + d.get_x() * (1.0f - pushRate));
        m_Position.set_z(m_Position.get_z() + d.get_z() * (1.0f - pushRate));
        math::Vec3 chrTarget = m_Position - offset;
        math::Vec3 cd = chrTarget - chr->m_Position;
        chr->m_Position.set_x(chr->m_Position.get_x() + cd.get_x() * pushRate);
        chr->m_Position.set_z(chr->m_Position.get_z() + cd.get_z() * pushRate);
    } else {
        math::Vec3 targetPos = chr->m_Position + dir * (distRadius + 0.01f);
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

    if (isDrawn()) {
        if (m_Command.get() == nullptr) {
            bool running = m_Action.m_Current;
            if (!running) {
                running = m_SubCommand.get() != nullptr;
            } else if (m_SubCommand.get() != nullptr) {
                running = true;
            }
            player::Player* mario = player::g_Manager->find("mario");
            if ((mario->m_Flags->action & 0xa00) == 0 && !running &&
                (m_DrawFlags & 0x8000) != 0) {
                player::Player* mario2 = fld::g_Manager->m_PlayerManager->find("mario");
                if (mario2 == nullptr || mario2->m_StateManager->m_Current == nullptr ||
                    mario2->m_StateManager->m_Current->m_Id != 0x20) {
                    startAction(1, false, false);
                    if (m_ActionId != -1 && m_ActionContext.get() != nullptr) {
                        as::g_Manager->executeContext(m_ActionContext);
                        if (m_ActionContext.get() == nullptr) {
                            m_Action.m_Current = false;
                            m_ActionWait.m_Current = false;
                            m_ActionId = -1;
                        }
                    }
                }
            }
        }
    }

    bool resetPath = false;
    if (!m_Target.isSecond) {
        chr::Chr* target = m_Target.first;
        if (target != nullptr) {
            m_FollowPathFull = *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(target) + 0x13a0);
            if (reinterpret_cast<const as::ContextHandle*>(reinterpret_cast<const u8*>(target) + 0x9d0)->get() !=
                nullptr) {
                resetPath = true;
            }
        }
    } else {
        player::Player* target = static_cast<player::Player*>(m_Target.second);
        if (target != nullptr) {
            m_FollowPathFull = *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(target) + 0x10a8);
            if (target->m_InDamageEvent || target->m_DamageEvent.get() != nullptr ||
                target->m_SystemCtrlEvent.get() != nullptr) {
                resetPath = true;
            }
        }
    }

    if (resetPath || m_FollowPathFull) {
        m_FollowPathFull = true;
        m_FollowPath.clear();
        m_FollowFree.clear();
        for (s32 i = 0; i < FOLLOW_POINT_COUNT; i++) {
            m_FollowFree.push_back(m_FollowPoints[i]);
        }
        m_FollowPointCount = 0;
        *reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x2418) = false;
    } else {
        chr::Chr* target = m_Target.get();
        if (target != nullptr) {
            Trace* trace = reinterpret_cast<Trace*>(&m_FollowFree);
            trace->add(target, this, m_Command.get() != nullptr);
        }
    }

    if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x698)) {
        bool hitRunning = m_Action.m_Current;
        if (!hitRunning) {
            hitRunning = m_SubCommand.get() != nullptr;
        } else if (m_SubCommand.get() != nullptr) {
            hitRunning = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        hitRunning = ((mario->m_Flags->action & 0xa00) != 0) || hitRunning;

        chr::Chr* overlapTarget = nullptr;
        f32 range = 0.8f;
        bool half = false;
        if (m_PartyMemberType < 8) {
            if (m_PartyMemberType == 3) {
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
        } else {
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
        }
        correctOverlap(overlapTarget, range, 1.2f, hitRunning, half, false);
    }

    chr::Chr::updateHit();

    if (m_GroundInfo != nullptr && m_GroundInfo->isResolved) {
        bool skipSnap = false;
        if (m_Action.m_Current || m_SubCommand.get() != nullptr) {
            skipSnap = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        if ((mario->m_Flags->action & 0xa00) == 0 && !skipSnap && !m_NoFollowMove &&
            (m_StatusFlags & 6) == 0 && m_PartyMemberType == 5) {
            CollisionResult res;
            CollisionSegment seg(math::Vec3(m_Position.get_x(), m_Position.get_y() + 1.0f, m_Position.get_z()),
                                 math::Vec3(m_Position.get_x(), m_Position.get_y() + 0.0f, m_Position.get_z()));
            if (g_CollisionScene->checkSegment(&res, seg, nullptr, getCollisionMask()) &&
                static_cast<s16>(res.m_Material) >= 0) {
                m_Position.set_y(res.m_Pos.get_y());
            }
        }
    }

    std::deque<math::Vec3>* trail = reinterpret_cast<std::deque<math::Vec3>*>(reinterpret_cast<u8*>(this) + 0x13c0);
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
        if (pair->m_Other != nullptr && pair->m_Other->m_Name == "koura_hit" && pair->m_Self != nullptr &&
            pair->m_Self->m_Owner != nullptr) {
            reinterpret_cast<chr::ChrHandle*>(reinterpret_cast<u8*>(this) + 0x2760)
                ->set(static_cast<chr::Chr*>(pair->m_Self->m_Owner->m_User));
        }
        if (pair->m_Self != nullptr && pair->m_Self->m_Name == "koura_hit" && pair->m_Other != nullptr &&
            pair->m_Other->m_Owner != nullptr) {
            reinterpret_cast<chr::ChrHandle*>(reinterpret_cast<u8*>(this) + 0x2760)
                ->set(static_cast<chr::Chr*>(pair->m_Other->m_Owner->m_User));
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
void Party::onUpdateEnd() {
    // TODO: the slot's argument (see the declaration): a non-null color::OnSetBadgeColor event
    // goes to the slit model (0x7100a869a8), when there is one.
}

// 0x710042cd90
void Party::notifyEvent(const std::function<void(chr::ModelLoads&)>& func) {
    func(m_ModelLoads);
    if (player::SubModel* slit = m_SlitModel) {
        func(slit->m_Loads);
        func(slit->m_Loads2);
        func(slit->m_Loads3);
        func(slit->m_Loads4);
    }
}

// 0x710042ce3c
as::ContextHandle Party::startAction(s32 action, bool wait, bool flag) {
    m_ActionId = action;
    m_StopWaitGround.m_Current = flag;
    const std::string* decls =
        reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(this) + 0x25b8);
    runAction(decls[static_cast<u32>(action)].c_str());
    if (as::Context* ctx = m_ActionContext.get()) {
        as::string name(m_Name);
        ctx->m_ScriptContext->SetArgObject(0, &name);
    }
    if (wait && m_ActionId != -1) {
        if (as::Context* ctx = m_ActionContext.get()) {
            as::Manager* manager = as::g_Manager;
            if (ctx->m_State == as::Context::STATE_RUNNING) {
                manager->executeContext(ctx, false, nullptr, false);
            }
            manager->executeInherited();
            if (m_Access != nullptr && m_Access->balloonType != 0) {
                m_HitCheckFlags &= ~4;
            }
            if (m_ActionContext.get() == nullptr ||
                m_ActionContext.get()->m_State != as::Context::STATE_RUNNING) {
                m_Action.m_Current = false;
                m_ActionWait.m_Current = false;
                m_ActionId = -1;
            }
        }
    }
    return as::ContextHandle(m_ActionContext.get());
}

}  // namespace party
}  // namespace fld
}  // namespace wld

namespace wld {
namespace chr {

// Adds a part holding the box shape (shape kind 5) to the set.
// 0x7100425f60
HitShape::Part* HitShape::addBox(std::string_view name, const Box& box, u32 group, u32 collideMask) {
    std::string partName(name);
    std::unique_ptr<collision::hit::ShapeObj> shape(new collision::hit::ShapeObj());
    shape->GetShape<Box>() = box;
    shape->m_ShapeKind = collision::hit::SHAPE_KIND_YAOBB;
    shape->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::YAOBB>::s_Instance;
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(this);
    collision::hit::ShapeObj* part = root->AddShape(std::move(shape));
    root->m_Changed = true;
    part->m_Name.assign(partName.c_str(), partName.size());
    part->m_Owner = root;
    root->m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = collideMask;
    return reinterpret_cast<Part*>(part);
}

}  // namespace chr
}  // namespace wld
