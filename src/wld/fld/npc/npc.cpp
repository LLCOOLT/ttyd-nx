// wld::fld::npc::Npc: the setters the npc natives call (inlined into them at link time).

#include "wld/fld/npc/npc.h"

#include <cstring>
#include <string>

#include "pouch/switch.h"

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

void Npc::pushActionPrev() {
    if (!m_PrevAnime.empty()) {
        return;
    }
    m_PrevAnime = m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
    m_PrevDir = m_Dir;
}

// Keeps the current animation and motion ("静止"/"通常", standing/normal, when there is no
// animation) and the first direction.
// FAKE: noinline keeps the call in npc::PushActionFirst, as in the game; the two default
// branches are written out separately (see FAKES.md).
__attribute__((noinline)) void Npc::pushActionFirst() {
    const char* anime = m_AnimeNames[0].c_str();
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

void Npc::popActionPrev(bool state, bool anime, bool dir, bool prevClear) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (state && !m_PrevMotion.empty()) {
        changeMotion(m_PrevMotion.c_str());
    }
    if (anime) {
        changeAnime(m_PrevAnime.c_str(), 0.0f, 0, false, false);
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

void Npc::periodActionPrevAnim(const char* except) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (except != nullptr && std::strcmp(m_AnimeNames[0].c_str(), except) == 0) {
        return;
    }
    m_PrevAnime = m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
}

void Npc::resetSwitch() {
    // Every action type, and the number itself.
    for (s32 type = 0; type <= ACTION_TYPE_NUM; type++) {
        resetSwitch(type);
    }
}

// A flag of the NPC's pre-entry: prefix, prowl route, `suffix` ("_FLAG" while it may run,
// "_FIN_FLAG" once it ran).
static std::string PreEntryFlag(Npc* npc, const char* suffix) {
    std::string flag;
    flag += npc->m_StateManager.m_EntryFlagPrefix;
    flag += npc->m_Prowl;
    flag += suffix;
    return flag;
}

bool Npc::isPreEntry() {
    if (m_Prowl == nullptr) {
        return false;
    }
    return !pouch::g_Switch->getGswf(PreEntryFlag(this, "_FLAG").c_str());
}

void Npc::clearPreEntry() {
    if (m_Prowl != nullptr) {
        pouch::g_Switch->setGswf(PreEntryFlag(this, "_FIN_FLAG").c_str(), false);
    }
}

void Npc::setPreEntry() {
    if (m_Prowl != nullptr) {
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
    if (!force && !m_StateReady) {
        m_ReservedStateId = id;
        return;
    }
    states->change(id);
}

void Npc::changeStateExit(s32 reason) {
    m_ExitReason = reason;
    if (reason == EXIT_REASON_FIRST_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_FIRST_ATTACK, false);
    } else if (reason == EXIT_REASON_DASH_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_DASH_ATTACK, false);
    } else {
        changeState(NPC_STATE_EXIT, false);
    }
}

void Npc::exitChild() {
    for (Npc* child : m_Children) {
        child->m_ExitReason = 0;
        child->changeState(NPC_STATE_EXIT, false);
    }
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

// Npc overrides of wld::chr::Chr.

namespace wld {
namespace fld {
namespace npc {

void* Npc::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

void Npc::onUpdateBegin() {}

void Npc::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

void Npc::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

const char* Npc::getId() {
    return m_Data->id;
}

void Npc::show() {
    m_Visible = true;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
    m_FindDisabled = false;
    m_ProwlDisabled = false;
}

void Npc::hide() {
    m_Visible = false;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
    m_FindDisabled = true;
    m_ProwlDisabled = true;
}

void* Npc::getKeyControl() {
    return m_Data->keyControl;
}

void Npc::setCheckToHitMapUpper(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_UPPER) | (enable ? MAP_CHECK_UPPER : 0);
}

void Npc::setCheckToHitMapLower(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_LOWER) | (enable ? MAP_CHECK_LOWER : 0);
}

void Npc::setCheckToHitMapSide(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_SIDE) | (enable ? MAP_CHECK_SIDE : 0);
}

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
