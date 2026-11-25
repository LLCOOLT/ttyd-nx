#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/manager.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/time/manager.h"

namespace wld {
namespace fld {
namespace player {

void Player::setDisableJump(bool disable) {
    m_DisableJump = disable;
}

void Player::setDisableMoveStickX(bool disable) {
    m_DisableMoveStickX = disable;
}

void Player::setDisableMoveStickY(bool disable) {
    m_DisableMoveStickY = disable;
}

void Player::setDisableAccess(bool disable) {
    m_DisableAccess = disable;
}

void Player::setDisableWalk(bool disable) {
    m_DisableWalk = disable;
}

void Player::setDisableHammer(bool disable) {
    m_DisableHammer = disable;
}

void Player::setDisableMenuForParty(bool disable) {
    m_DisableMenuForParty = disable;
}

void Player::setForceEnableHelp(bool enabled) {
    m_ForceEnableHelp = enabled;
}

void Player::setMenuStopSE(bool enabled) {
    m_MenuStopSE = enabled;
}

void Player::setShortcutStopSE(bool enabled) {
    m_ShortcutStopSE = enabled;
}

void Player::setDisableCallParty(bool disable) {
    m_DisableCallParty = disable;
}

void Player::setDisableSysAnime(bool disable) {
    m_DisableSysAnime = disable;
}

void Player::setUsePushAnime(bool pushanime) {
    m_UsePushAnime = pushanime;
}

bool Player::isDisableMoveStickX() const {
    return m_DisableMoveStickX || m_DisableMoveStickXSys;
}

bool Player::isDisableMoveStickY() const {
    return m_DisableMoveStickY || m_DisableMoveStickYSys;
}

bool Player::isStar() const {
    return m_Star || m_StarRequest;
}

void Player::setDisableMenu(bool disable, bool withShortcut) {
    m_DisableMenu = disable;
    if (withShortcut) {
        m_DisableShortcut = disable;
    }
}

void Player::setDisableMoveX(bool negative, bool positive) {
    m_DisableMoveX[0] = negative;
    m_DisableMoveX[1] = positive;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

template class wld::base::StateManager<wld::fld::player::Player, wld::fld::player::PlayerStateId>;

// Player overrides of wld::chr::Chr.

namespace wld {
namespace fld {
namespace player {

PlayerStateManager::~PlayerStateManager() {}

Player* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            // The character's type node, then its bases, until Player's.
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = Player::GetStaticType();
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
            }
            return type != nullptr ? static_cast<Player*>(&chr) : nullptr;
        }
    }
    return nullptr;
}

void* Player::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

void Player::onUpdateBegin() {}

f32 Player::getPosX() {
    return m_SystemCtrl->pos.get_x();
}

f32 Player::getPosY() {
    return m_SystemCtrl->pos.get_y();
}

f32 Player::getPosZ() {
    return m_SystemCtrl->pos.get_z();
}

f32 Player::getCenterX() {
    return m_SystemCtrl->centerPos.get_x();
}

f32 Player::getCenterY() {
    return m_SystemCtrl->centerPos.get_y() + 0.1f;
}

f32 Player::getCenterZ() {
    return m_SystemCtrl->centerPos.get_z();
}

void Player::onPosSet() {
    // FAKE: the x and z temporaries order the first store before the address of z.
    f32 x = m_Position.get_x();
    m_SystemCtrl->pos.set_x(x);
    f32 z = m_Position.get_z();
    m_SystemCtrl->pos.set_z(z);
    m_SystemCtrl->pos.set_y(m_Position.get_y());
    m_SystemCtrl->prevPos = m_SystemCtrl->pos;
    m_SystemCtrl->centerPos = m_SystemCtrl->pos + math::Vec3(0.0f, 1.0f, 0.0f);
    m_SystemCtrl->setPosY = m_Position.get_y();
    m_SystemCtrl->setPosCounter = 0;
}

f32 Player::getHitOffsetY() {
    if ((m_Flags->action & ACTION_OTOTO) || (m_Flags->event & EVENT_FLAG_CAMERA_NO_SHIFT)) {
        return 0.0f;
    }
    return m_HitOffsetY;
}

f32 Player::getHitOffsetZ() {
    if ((m_Flags->action & ACTION_OTOTO) || (m_Flags->event & EVENT_FLAG_CAMERA_NO_SHIFT)) {
        return 0.0f;
    }
    return m_HitOffsetZ;
}

bool Player::isWalkSpeed() {
    return m_MoveSpeed <= getWalkSpeed();
}

void Player::setCheckToHitMap(bool enable) {
    setCheckToHitMapUpper(enable);
    setCheckToHitMapLower(enable);
    setCheckToHitMapSide(enable);
}

void Player::setCheckToHitMapUpper(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkUpper = enable;
    }
}

void Player::setCheckToHitMapLower(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkLower = enable;
    }
}

void Player::setCheckToHitMapSide(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkSide = enable;
    }
}

bool Player::isCheckToHitMapUpper() {
    bool check = checksHitMap();
    if (m_HitObj != nullptr) {
        check &= m_HitObj->checkUpper;
    }
    return check;
}

bool Player::isCheckToHitMapLower() {
    bool check = checksHitMap();
    if (m_HitObj != nullptr) {
        check &= m_HitObj->checkLower;
    }
    return check;
}

bool Player::isCheckToHitMapSide() {
    bool check = checksHitMap();
    if (m_HitObj != nullptr) {
        check &= m_HitObj->checkSide;
    }
    return check;
}

s32 Player::damageOnlyHP(s32 damage, bool hpLimit1) {
    if (damage > 0) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        s16 old = pouch->hp;
        pouch->hp = std::max(static_cast<s16>(old - damage), static_cast<s16>(0));
        if (old > 0 && pouch->hp <= 0) {
            // Which way Mario faced, for the game over scene.
            if (pouch->gameoverNoCheck) {
                pouch->gameoverIsLeft = false;
            } else if (g_Manager != nullptr && g_Manager->find("mario") != nullptr) {
                pouch->gameoverIsLeft = g_Manager->find("mario")->m_Direction.isLeft();
            } else {
                pouch->gameoverIsLeft = false;
            }
        }
        if (pouch->hp > pouch->maxHp) {
            pouch->hp = pouch->maxHp;
        }
    }
    return pouch::g_PouchData->hp;
}

void Player::toPlaneMode(f32 dir) {
    state::PlaneMode* plane =
        static_cast<state::PlaneMode*>(m_StateManager->m_States[STATE_PLANE_MODE].get());
    // The direction in [0, 360) (the added 0 is the lower bound of the game's range helper).
    f32 angle = 0.0f + std::fmod(std::fmod(dir, 360.0f) + 360.0f, 360.0f);
    plane->m_Side = angle < 180.0f ? state::PLANE_SIDE_FRONT : state::PLANE_SIDE_BACK;
    m_StateManager->change(STATE_PLANE_MODE);
}

// FAKE: noinline keeps the call in player::BeginVivianHide, as in the game (see FAKES.md).
__attribute__((noinline)) void Player::beginVivianHide() {
    setCheckToHitMapSide(false);
    setCheckToHitMapUpper(false);
    m_HitShape->findPart(".")->setGroup(VIVIAN_HIDE_GROUP);
    m_HitShape->findPart(".")->setCollideMask(VIVIAN_HIDE_COLLIDE_MASK);
}

// FAKE: noinline, as beginVivianHide.
__attribute__((noinline)) void Player::endVivianHide() {
    setCheckToHitMapSide(true);
    setCheckToHitMapUpper(true);
    m_HitShape->findPart(".")->setGroup(PLAYER_GROUP);
    m_HitShape->findPart(".")->setCollideMask(PLAYER_COLLIDE_MASK);
}

bool Player::isPlaneModeAll() {
    if (isState(STATE_PLANE_MODE)) {
        return true;
    }
    State* prev = m_StateManager->m_Prev;
    if (prev != nullptr && prev->m_Id == STATE_FALL) {
        if (isAnime("紙解除")) {
            return true;
        }
    }
    return false;
}

bool Player::isBeginSlitMode() {
    if (m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    return isState(STATE_SLIT_MODE_START);
}

bool Player::isEndSlitMode() {
    if (m_Pera->m_Type == chr::PERA_SLIT) {
        State* state = m_StateManager->m_Current;
        if (state != nullptr && state->m_Id == STATE_SLIT_MODE_END) {
            return true;
        }
    }
    return false;
}

bool Player::isSlitMode() {
    if (m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    return !isState(STATE_SLIT_MODE_START) && !isState(STATE_SLIT_MODE_END);
}

bool Player::isRollMode() {
    return m_Pera->m_Type == chr::PERA_ROLL;
}

bool Player::isModeDirLeft() {
    if (isSlitMode() || isBeginSlitMode() || isEndSlitMode()) {
        return m_Direction.isLeft();
    }
    if (isRollMode()) {
        return m_StateManager->m_RollDirLeft;
    }
    return false;
}

math::Vec3 Player::getPos() {
    return m_FollowPos;
}

bool Player::isDamageEvent(bool withSystemCtrl) {
    const as::ContextHandle* handle;
    if (withSystemCtrl) {
        if (m_InDamageEvent) {
            return true;
        }
        as::Context* context = m_DamageEvent.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            return true;
        }
        handle = &m_SystemCtrlEvent;
    } else {
        if (m_InDamageEvent) {
            return true;
        }
        handle = &m_DamageEvent;
    }
    as::Context* context = handle->get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

as::ContextHandle Player::getDamageEvent() {
    return as::ContextHandle(m_DamageEvent.get());
}

bool Player::isJabaraGrabAll() {
    if (isState(STATE_JABARA_GRAB)) {
        return true;
    }
    if (isState(STATE_STYLE_CHANGE)) {
        return static_cast<StyleChangeState*>(m_StateManager->m_Current)->m_NextId == STATE_JABARA_GRAB;
    }
    if (isState(STATE_STOP)) {
        State* prev = m_StateManager->m_Prev;
        return prev != nullptr && prev->m_Id == STATE_JABARA_GRAB;
    }
    return false;
}

void PlayerStateManager::checkGroundChange() {
    Player* player = m_Player;
    if (player->isPlainStage() && pouch::g_PouchData->side == 0 &&
        player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount) {
        change(STATE_OTOTO);
    }
    player = m_Player;
    if (player->m_Pera->m_Type == chr::PERA_SHIP && (player->m_StatusFlags & chr::STATUS_GROUND) &&
        (player->getHitFootFlag() & 0x2000000000000000)) {
        math::Vec3 pos = player->m_Position;
        f32 dir = player->m_Dir;
        static_cast<state::EndShipMode*>(m_States[STATE_SHIP_MODE_END].get())->setLanding(pos, dir);
        change(STATE_SHIP_MODE_END);
    }
}

void Player::setSubModelAnime(std::string_view name, bool restart) {
    m_SubModel->setMode(0);
    m_SubModel->setAnime(name, restart);
}

namespace state {

void AirUp::enter(Player* player) {
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    if (!player->isAnime("紙解除")) {
        player->changeAnime("ジャンプ", 0.0f, 0, false, false);
    }
    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->setSubModelAnime("ジャンプ", true);
    }
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    player->m_SystemCtrl->jumpCount = 0;
}

void AirUp::exit(Player* player) {
    g_MoveWork.waterRange = 0.0f;
    m_JabaraTime = -1.0f;
}

void Stop::postCollision(Player* player) {
    if (player->isOnGround()) {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
    }
    if (m_EndHammer) {
        player->updateHammerHit();
    }
    if (m_Anime != player->m_AnimeNames[0].c_str()) {
        m_Anime = player->m_AnimeNames[0].c_str();
        player->setSubModelAnime(player->m_AnimeNames[0].c_str(), false);
    }
}

void Damage::enter(Player* player) {
    player->changeAnime("ダメージ", 0.0f, 0, false, false);
    chr::Bound& bound = player->getBound();
    bound.damping = 0.7f;
    bound.start(player->m_Dir, 4.0f / bound.chr->m_Weight);
}

void Damage::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

void Jump::update(Player* player) {
    player->m_StateManager->updateHeight();
    player->m_StateManager->updateStickMove();
    player->m_StateManager->updateAirStick();
    if (player->isJabaraJumpData()) {
        static_cast<AirUp*>(player->m_StateManager->m_States[STATE_AIR_UP].get())->m_JabaraTime = 0.0f;
        player->m_JabaraJumping = true;
    }
    player->m_StateManager->change(STATE_AIR_UP);
}

void Stay::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | 0x2)) &&
        !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
        if (player->isCountedFall()) {
            g_MoveWork.fallCount++;
        }
    }
    player->m_StateManager->postCollisionCommon();
}

void KnockBack::enter(Player* player) {
    player->setSlideVec(math::Vec3Static::Zero());
    player->setSlideVec(math::Vec3Static::Zero());
}

void KnockBack::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

void Run::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

void Walk::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

void Fall::update(Player* player) {}

void Fall::postCollision(Player* player) {}

void Fall::exit(Player* player) {}

void Hammer::postCollision(Player* player) {
    player->updateHammerHit();
}

void Hammer::exit(Player* player) {
    if (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) {
        player->m_Hammer->m_Kept = true;
    } else {
        player->endHammer();
    }
}

void Stop::update(Player* player) {
    if (m_EndHammer && !(player->m_StopWait->keepFlags & STOP_KEEP_HAMMER)) {
        player->endHammer();
        m_EndHammer = false;
    }
    if (!player->m_StopWait->restarting) {
        chr::HitObj* hit = player->m_HitObj;
        hit->stayTime = std::min(
            hit->stayTime + sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate, 1000.0f);
    }
}

void Idle::enter(Player* player) {
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
}

void Idle::update(Player* player) {}

void Idle::postCollision(Player* player) {}

void Idle::exit(Player* player) {}

void Init::enter(Player* player) {}

void Init::update(Player* player) {}

void Init::postCollision(Player* player) {}

void Init::exit(Player* player) {}

void Damage::postCollision(Player* player) {}

void Damage::exit(Player* player) {}

void Jump::postCollision(Player* player) {}

void Jump::exit(Player* player) {}

void KnockBack::postCollision(Player* player) {}

void KnockBack::exit(Player* player) {}

void Run::exit(Player* player) {}

void Walk::exit(Player* player) {}

void Ototo::postCollision(Player* player) {
    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
    } else if (player->m_Position.get_y() < player->m_SetPos.get_y()) {
        player->m_StatusFlags =
            (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | chr::STATUS_FALL;
    } else {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    }
}

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld
