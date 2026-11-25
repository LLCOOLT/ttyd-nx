// The field's partners (wld::fld::party::Party) and their manager (wld::fld::party::Manager).

#include <stdio.h>
#include <string.h>

#include <list>
#include <string>

#include "as/manager.h"
#include "as/string.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/res/res_script.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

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
    m_ActionStarted = true;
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

void Party::damageToge() {
    if (m_DamageEventStarted) {
        return;
    }
    m_DamageEventStarted = true;
    forceCancelAction();
    if (m_FloatState->actionScript != nullptr && m_SubCommand.get() != nullptr) {
        as::g_Manager->stopContext(m_SubCommand, true);
    }
    if (m_PartyMemberType < pouch::PARTY_COUNT) {
        player::Player* mario = player::GetMario();
        as::Context* event = mario->m_PartyEvent.get();
        if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(mario->m_PartyEvent, true);
            mario->m_PartyEvent.reset();
        }
    }
    char name[256];
    sprintf(name, "%s_damageToge", m_Name);
    std::string decl;
    const char* ns = m_FloatState->actionNamespace;
    if (ns == nullptr) {
        decl = "void party::util::damage_toge(void)";
    } else {
        decl = "void " + std::string(ns) + "::" + "damage_toge(void)";
    }
    if (m_Script.get() != nullptr &&
        as::g_Manager->findFunction(m_Script, decl.c_str()) != nullptr) {
        m_DamageEvent = as::g_Manager->createNamedContext(name, m_Script, decl.c_str(), 0, 0x10, 2);
    } else if (m_ScriptRes.get() != nullptr &&
               as::g_Manager->findFunction(m_ScriptRes.getAs<res::ResScript>()->getScript(),
                                           decl.c_str()) != nullptr) {
        m_DamageEvent = as::g_Manager->createNamedContext(
            name, m_ScriptRes.getAs<res::ResScript>()->getScript(), decl.c_str(), 0, 0x10, 2);
    } else if (as::g_Manager->findFunction(res::ResHandle(fld::g_Manager->m_ScriptRes.get())
                                               .getAs<res::ResScript>()
                                               ->getScript(),
                                           decl.c_str()) != nullptr) {
        m_DamageEvent = as::g_Manager->createNamedContext(
            name, res::ResHandle(fld::g_Manager->m_ScriptRes.get()).getAs<res::ResScript>()->getScript(),
            decl.c_str(), 0, 0x10, 2);
    }
    if (as::Context* context = m_DamageEvent.get()) {
        context->m_Party = util::Handle<Party>(this);
        as::g_Manager->executeContext(m_DamageEvent);
    }
}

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

}  // namespace party
}  // namespace fld
}  // namespace wld
