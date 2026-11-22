// The field's partners (wld::fld::party::Party) and their manager (wld::fld::party::Manager).

#include <stdio.h>

#include <list>
#include <string>

#include "wld/fld/party/manager.h"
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

bool Party::isModeDirLeft() {
    if (isSlitMode() || isBeginSlitMode() || isEndSlitMode()) {
        return m_Direction.isLeft();
    }
    return false;
}

}  // namespace party
}  // namespace fld
}  // namespace wld
