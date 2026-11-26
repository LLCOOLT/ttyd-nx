#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "gfx/script_targets.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res_script.h"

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

// The entry `name` of the player's style table (wld::fld::player::s_playerData), null when there is
// none.
static const PlayerStyle* FindPlayerData(const char* name) {
    const PlayerStyle* data = static_cast<const PlayerStyle*>(
        g_Wld->m_PlayerData.getAs<res::ResElf>()->getSymbol("wld::fld::player::s_playerData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->m_Name != nullptr; data++) {
        if (std::strcmp(data->m_Name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

// Takes the style `name` and sizes the collision object and the character from it.
// FAKE: always_inline; main has the three copies whole (setPeachSizeNormal, Big, Small).
__attribute__((always_inline)) static inline void SetStyleSize(Player* player, const char* name) {
    *player->m_Style = *FindPlayerData(name);
    chr::HitObj* hit = player->m_HitObj;
    hit->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    hit->baseSize = size;
    hit->size = size;
    f32 width = player->m_Style->m_HitSize.get_x() * 2.0f;
    f32 height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
    player->m_HitWidth = width;
    player->m_HitDepth = width;
    player->m_RenderWidth = width;
    player->m_RenderDepth = width;
    player->m_HitHeight = height;
    player->m_RenderHeight = height;
    player->setHitSize(math::Vec3(width, height, width));
}

void Player::setPeachSizeNormal() {
    SetStyleSize(this, "Peach");
}

void Player::setPeachSizeBig() {
    SetStyleSize(this, "PeachBig");
}

void Player::setPeachSizeSmall() {
    SetStyleSize(this, "PeachSmall");
}

s32 Player::getKoopa2DLevel() {
    if (!m_Koopa2D) {
        return -1;
    }
    std::string_view style = m_Style->m_Name;
    if (style == "KoopaActionLv0") {
        return 0;
    }
    if (style == "KoopaActionLv1") {
        return 1;
    }
    if (style == "KoopaActionLv2") {
        return 2;
    }
    if (style == "KoopaActionLv3") {
        return 3;
    }
    return 0;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

template class wld::base::StateManager<wld::fld::player::Player, wld::fld::player::PlayerStateId>;

// Player overrides of wld::chr::Chr.

namespace wld {
namespace fld {
namespace player {

PlayerStateManager::PlayerStateManager(Player* player) : StateManager(player, STATE_NUM), m_Player(player) {
    m_States[STATE_IDLE] = std::make_unique<state::Idle>("Idle", STATE_IDLE);
    m_States[STATE_INIT] = std::make_unique<state::Init>("Init", STATE_INIT);
    m_States[STATE_STAY] = std::make_unique<state::Stay>("Stay", STATE_STAY);
    m_States[STATE_WALK] = std::make_unique<state::Walk>("Walk", STATE_WALK);
    m_States[STATE_RUN] = std::make_unique<state::Run>("Run", STATE_RUN);
    m_States[STATE_JUMP] = std::make_unique<state::Jump>("Jump", STATE_JUMP);
    m_States[STATE_FALL] = std::make_unique<state::Fall>("Fall", STATE_FALL);
    m_States[STATE_AIR_UP] = std::make_unique<state::AirUp>("AirUp", STATE_AIR_UP);
    m_States[STATE_AIR_DOWN] = std::make_unique<state::AirDown>("AirDown", STATE_AIR_DOWN);
    m_States[STATE_HAMMER] = std::make_unique<state::Hammer>("Hammer", STATE_HAMMER);
    m_States[STATE_DAMAGE] = std::make_unique<state::Damage>("Damage", STATE_DAMAGE);
    m_States[STATE_STOP] = std::make_unique<state::Stop>("Stop", STATE_STOP);
    m_States[STATE_OTOTO] = std::make_unique<state::Ototo>("Ototo", STATE_OTOTO);
    m_States[STATE_KNOCK_BACK] = std::make_unique<state::KnockBack>("KnockBack", STATE_KNOCK_BACK);
    m_States[STATE_PLANE_MODE] = std::make_unique<state::PlaneMode>("PlaneMode", STATE_PLANE_MODE);
    m_States[STATE_STYLE_CHANGE] = std::make_unique<state::StyleChange>("StyleChange", STATE_STYLE_CHANGE);
    m_States[STATE_HIP_ATTACK] = std::make_unique<state::HipAttack>("HipAttack", STATE_HIP_ATTACK);
    m_States[STATE_PARTY_ABILITY] = std::make_unique<state::PartyAbility>("PartyAbility", STATE_PARTY_ABILITY);
    m_States[STATE_KAITEN_HAMMER_START] = std::make_unique<state::HammerKaiten>("HammerKaiten", STATE_KAITEN_HAMMER_START);
    m_States[STATE_YOSHI_FLYING] = std::make_unique<state::YoshiFlying>("YoshiFlying", STATE_YOSHI_FLYING);
    m_States[STATE_KOOPA_BREATH] = std::make_unique<state::KoopaBreath>("KoopaBreath", STATE_KOOPA_BREATH);
    m_States[STATE_JABARA_JUMP] = std::make_unique<state::JabaraJump>("JabaraJump", STATE_JABARA_JUMP);
    m_States[STATE_JABARA_HIT_FALL] = std::make_unique<state::JabaraHitFall>("JabaraHitFall", STATE_JABARA_HIT_FALL);
    m_States[STATE_JABARA_GRAB] = std::make_unique<state::JabaraGrab>("JabaraGrab", STATE_JABARA_GRAB);
    m_States[STATE_SHIP_MODE_START] = std::make_unique<state::BeginShipMode>("BeginShipMode", STATE_SHIP_MODE_START);
    m_States[STATE_SHIP_MODE_END] = std::make_unique<state::EndShipMode>("EndShipMode", STATE_SHIP_MODE_END);
    m_States[STATE_SLIT_MODE_START] = std::make_unique<state::BeginSlitMode>("BeginSlitMode", STATE_SLIT_MODE_START);
    m_States[STATE_SLIT_MODE_END] = std::make_unique<state::EndSlitMode>("EndSlitMode", STATE_SLIT_MODE_END);
    m_States[STATE_ROLL_MODE_START] = std::make_unique<state::BeginRollMode>("BeginRollMode", STATE_ROLL_MODE_START);
    m_States[STATE_ROLL_MODE_END] = std::make_unique<state::EndRollMode>("EndRollMode", STATE_ROLL_MODE_END);
    m_States[STATE_WATER_UP] = std::make_unique<state::WaterUp>("WaterUp", STATE_WATER_UP);
    m_States[STATE_WATER_DOWN] = std::make_unique<state::WaterDown>("WaterDown", STATE_WATER_DOWN);
    m_States[STATE_KAITEN_HAMMER_SWING] = std::make_unique<state::HammerKaitenSwing>("HammerKaitenSwing", STATE_KAITEN_HAMMER_SWING);
    change(STATE_IDLE);
    m_Roll.lctAngleX = 0.0f;
    m_Roll.lctAngleZ = 0.0f;
    m_Roll.dirLeft = false;
    m_Roll.dir = player->m_Dir;
    m_Roll.reset(player);
}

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

// The name of the context running `func` for the character called `name`.
static inline as::string ContextName(const char* name, const char* func) {
    char buf[256];
    sprintf(buf, "%s_%s", name, func);
    return as::string(buf);
}

// The declaration of the script function `func` taking and returning nothing.
static inline std::string FunctionDecl(const char* func) {
    char buf[256];
    sprintf(buf, "void %s(void)", func);
    return std::string(buf);
}

s32 Player::damage(s32 damage, s32 type, s32 frame, f32 influence, const chr::ChrHandle& chr,
                   const char* func, const as::ScriptHandle* script, bool direct, bool hpLimit1,
                   const math::Vec3& pos, f32 recoverHeight, f32 knockBackDir) {
    if (direct) {
        if (m_DamageEvent.get() != nullptr) {
            exitDamageEvent();
        }
        if (m_StatusFlags & chr::STATUS_MUTEKI) {
            endBlink();
        }
    } else {
        switch (type) {
        case 2:
        case 3:
        case 4:
        case 5:
        case 8:
        case 9:
        case 10:
            if (m_DamageEvent.get() != nullptr) {
                exitDamageEvent();
            }
            endBlink();
            break;
        default:
            bool invincible = (m_StatusFlags & chr::STATUS_MUTEKI) || m_InDamageEvent;
            if (type != 7 && type != 8 && invincible) {
                return pouch::g_PouchData->hp;
            }
            break;
        }
    }
    if (damage > 0 && type != 7 && type != 8) {
        damageOnlyHP(damage, hpLimit1);
    }
    m_DamageType = type;
    m_DamageChr = chr;
    m_InDamageEvent = true;
    if (frame > 0) {
        startBlink(frame);
    }
    if (type == 1) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                (m_Party->m_PartyMemberType == 4 && !m_Party->canBeCalled()) ||
                (m_Party->m_PartyMemberType == 5 && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_NO_PARTY_ABILITY))) {
                m_Party->forceCancelAction();
                m_Party->damageKnockBack(knockBackDir);
            } else if (m_Party->m_PartyMemberType == 2 && !m_Party->canBeCalled()) {
                m_Party->cancelAction();
            }
        }
    } else if (type == 4 || type == 5) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                (m_Party->m_PartyMemberType == 4 && !m_Party->canBeCalled()) ||
                (std::string_view(m_Style->m_Name) != "MarioBarrelLift" && m_Party->m_PartyMemberType == 3 &&
                 !m_Party->canBeCalled()) ||
                (m_Party->m_PartyMemberType == 5 && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_NO_PARTY_ABILITY)) ||
                (m_Party->m_PartyMemberType == 6 && !m_Party->canBeCalled() && (m_Flags->action & ACTION_NO_ACT))) {
                m_Party->forceCancelAction();
                m_Party->damageToge();
            } else if (m_Pera->m_Type == chr::PERA_ROLL || isState(STATE_ROLL_MODE_START) ||
                       isState(STATE_ROLL_MODE_END)) {
                startPartyHelloImmediate();
                m_Party->damageToge();
            } else {
                m_Party->forceCancelAction();
            }
        }
    } else if (type == 6) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                (m_Party->m_PartyMemberType == 4 && !m_Party->canBeCalled()) ||
                (std::string_view(m_Style->m_Name) != "MarioBarrelLift" && m_Party->m_PartyMemberType == 3 &&
                 !m_Party->canBeCalled()) ||
                (m_Party->m_PartyMemberType == 5 && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_NO_PARTY_ABILITY))) {
                m_Party->forceCancelAction();
                m_Party->damageFire();
            } else if (m_Pera->m_Type == chr::PERA_ROLL || isState(STATE_ROLL_MODE_START) ||
                       isState(STATE_ROLL_MODE_END)) {
                bool visible = m_Party->isVisible();
                startPartyHelloImmediate();
                if (!visible) {
                    m_Party->hide();
                }
                m_Party->damageFire();
            } else {
                m_Party->forceCancelAction();
            }
        }
    }
    if (func == nullptr || func[0] == '\0') {
        func = "player_damage_event";
    }
    m_DamageEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "field_damage").c_str(),
        script != nullptr ? as::ScriptHandle(script->get()) : m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl(func).c_str(), 0, 0x10, 2);
    if (m_DamageEvent.get() != nullptr) {
        m_DamageEvent.get()->m_Player = util::Handle<Player>(this);
        m_DamageEvent.get()->m_LocalWork[0].setInt(m_DamageType);
        m_DamageEvent.get()->m_LocalWork[1].setInt(0);
        m_DamageEvent.get()->m_LocalWork[2].setFloat(influence);
        m_DamageEvent.get()->m_LocalWork[3].setFloat(influence);
        m_DamageEvent.get()->m_LocalWork[4].setInt(damage);
        m_DamageEvent.get()->m_LocalWork[5].setFloat(pos.get_x());
        m_DamageEvent.get()->m_LocalWork[6].setFloat(pos.get_y());
        m_DamageEvent.get()->m_LocalWork[7].setFloat(pos.get_z());
        m_DamageEvent.get()->m_LocalWork[8].setFloat(recoverHeight);
        m_DamageEvent.get()->m_LocalWork[9].setFloat(knockBackDir);
        as::g_Manager->executeContext(m_DamageEvent);
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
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
        return m_StateManager->m_Roll.dirLeft;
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
    if (isState(STATE_STOP)) {
        return isPrevState(STATE_JABARA_GRAB);
    }
    if (isState(STATE_STYLE_CHANGE)) {
        return static_cast<StyleChangeState*>(m_StateManager->m_Current)->getNextId() == STATE_JABARA_GRAB;
    }
    return isState(STATE_JABARA_GRAB);
}

bool Player::canAct() {
    if (m_StopWait->isStop() || m_StopWait->request) {
        return false;
    }
    if (m_Flags->action & ACTION_STOP) {
        return false;
    }
    if (m_SystemCtrl->type != SYSTEM_CTRL_NONE) {
        return false;
    }
    if (sys::GetActiveSystemFlags() != 0 && !m_LectureMode) {
        return false;
    }
    if (pouch::g_PouchData->hp <= 0) {
        return false;
    }
    if (isModeChange()) {
        return false;
    }
    if (m_Flags->action & ACTION_NO_ACT) {
        return false;
    }
    if (m_Flags->outside & OUTSIDE_NO_TOUCH_ITEM) {
        return false;
    }
    if (fld::g_Manager->isBattle()) {
        return false;
    }
    // FAKE: the flags pointer is read again after isBattle (a volatile read; see FAKES.md).
    Flags* flags = *const_cast<Flags* const volatile*>(&m_Flags);
    u32 event = flags->event;
    if ((event & EVENT_LECTURE_ONLY) && !m_LectureMode) {
        return false;
    }
    return !(event & EVENT_PARTY_CHANGE);
}

// FAKE: always_inline; main has the four copies whole, which a plain `inline` of this size is
// called for.
__attribute__((always_inline)) inline bool Player::isEnableShortcut(bool force, u32 button, bool withKoopa2D, bool quick) {
    if (force) {
        return true;
    }
    if (m_SystemCtrl->type == SYSTEM_CTRL_NONE && canAct() && !m_InDamageEvent &&
        !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent)) {
        if ((isState(STATE_PLANE_MODE) &&
             static_cast<state::PlaneMode*>(m_StateManager->m_States[STATE_PLANE_MODE].get())->m_Step ==
                 state::PLANE_STEP_SHORTCUT) ||
            isJabaraGrabAll() || (withKoopa2D && m_Koopa2D) || isOnGround()) {
            bool disabled;
            if (quick) {
                disabled = m_DisableShortcut || m_DisableMenuBy[0] || m_DisableShortcutBy || m_DisableMenu ||
                           m_DisableMenuBy[1] || m_DisableMenuForParty;
            } else {
                disabled = m_DisableMenu || m_DisableMenuBy[0] || m_DisableMenuBy[1] || m_DisableMenuForParty;
            }
            if (!disabled) {
                fade::Fade* fade = fade::g_Manager->m_Fades[0];
                if (fade == nullptr || fade->isEnd()) {
                    fade = fade::g_Manager->m_Fades[1];
                    if (fade == nullptr || fade->isEnd()) {
                        return (m_Buttons & BUTTONS_SHORTCUT_MASK) == button && !(m_DisabledButtons & button);
                    }
                }
            }
        }
    }
    return false;
}

bool Player::isEnableShortcut1() {
    return isEnableShortcut(m_ForceShortcut[0], 0x1000, false, false);
}

bool Player::isEnableShortcut2() {
    return isEnableShortcut(m_ForceShortcut[1], 0x2000, false, false);
}

bool Player::isEnableShortcut3() {
    return isEnableShortcut(m_ForceShortcut[2], 0x4000, false, false);
}

bool Player::isEnableMenu() {
    return isEnableShortcut(m_ForceMenu, 0x40, true, false);
}

bool Player::isEnableShortcut4() {
    return isEnableShortcut(m_ForceShortcut[3], 0x8000, false, false);
}

bool Player::isEnablePartyAbility() {
    Player* mario = GetMario();
    if (m_SystemCtrl->type == SYSTEM_CTRL_NONE && canAct() && !m_InDamageEvent &&
        !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent) && isOnGround() && !m_DisableCallParty) {
        if (!(m_DisableMenu || m_DisableMenuBy[0] || m_DisableMenuBy[1] || m_DisableMenuForParty) ||
            (m_Party != nullptr && m_Party->m_PartyMemberType == 5 &&
             !(mario->m_Flags->action & ACTION_NO_PARTY_ABILITY))) {
            if (party::g_Manager->canStartAbility() || isYoshiRide()) {
                if (!m_DisablePartyAbility && !isState(STATE_OTOTO)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool Player::isEnableCallPartyHint() {
    if (!(m_HintFlags & 0x20) && m_SystemCtrl->type == SYSTEM_CTRL_NONE) {
        if (m_ForceCallPartyHint) {
            return true;
        }
        if (canAct() && !m_InDamageEvent && !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent) &&
            isOnGround() &&
            !(m_DisableMenu || m_DisableMenuBy[0] || m_DisableMenuBy[1] || m_DisableMenuForParty)) {
            if (m_Party == nullptr || (m_Party->canBeCalled() && !isRunning(m_Party->m_DamageEvent))) {
                if (!m_DisablePartyAbility && !isState(STATE_OTOTO)) {
                    return !m_DisableCallPartyHint;
                }
            }
        }
    }
    return false;
}

bool Player::isStartPartyAbility() {
    if (m_ForcePartyAbility) {
        return true;
    }
    if (!isEnablePartyAbility()) {
        return false;
    }
    if (m_Party != nullptr) {
        switch (m_Party->m_PartyMemberType) {
        case 1:
            if (g_Manager->m_Param->m_ShellTime > 0.0f) {
                return false;
            }
            [[fallthrough]];
        case 7:
            if (!isEnableCallPartyHint()) {
                return false;
            }
            break;
        default:
            break;
        }
        if (isRunning(m_Party->m_DamageEvent)) {
            return false;
        }
    }
    u32 buttons = m_Buttons;
    u32 disabled = m_DisabledButtons;
    if ((buttons & BUTTONS_SHORTCUT_MASK) == 0x80 && !(disabled & 0x80)) {
        return true;
    }
    if (std::string_view(m_Style->m_Name) != "MarioYoshiRide") {
        return false;
    }
    return (buttons & 0x80000) && !(disabled & 0x80000);
}

bool Player::isEnableQuickMenu() {
    return isEnableShortcut(m_ForceQuickMenu, 0x100, false, true);
}

bool Player::isCountedFall() {
    if (!isPlainStage()) {
        return false;
    }
    if (isState(STATE_PLANE_MODE) || isPeraType(chr::PERA_SLIT) || isPeraType(chr::PERA_ROLL) ||
        isPeraType(chr::PERA_SHIP)) {
        return false;
    }
    std::string_view style = m_Style->m_Name;
    if (style == "MarioYoshiRide" || style == "MarioBarrelLift") {
        return false;
    }
    if (isJabaraGrabAll()) {
        return false;
    }
    if (isPeraType(chr::PERA_DOT)) {
        return false;
    }
    if (isModeChange()) {
        return false;
    }
    return pouch::g_PouchData->side == 0;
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

void Player::setupHitObj() {
    chr::HitObj* hit = m_HitObj;
    if (hit == nullptr) {
        return;
    }
    hit->offsetY = m_Style->m_HitOffsetY;
    hit->probeRate = 0.110000007f / m_Style->m_HitSize.get_x();
    hit->probeRateWide = 0.77f / m_Style->m_HitSize.get_x();
    hit->jumpParam = m_JumpData->hitObjParam;
    math::Vec3 size;
    size = m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->baseSize = size;
    hit->size = size;
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    hit->matrix = math::Mtx43::Identity();
    math::Vec3 pos;
    pos = m_Position;
    hit->startPos = pos;
    hit->pos = pos;
    hit->nextPos = pos;
    hit->updateProbes();
    hit->isResolved = false;
    hit->pushCount = 0;
    for (math::Vec3& push : hit->pushes) {
        push = math::Vec3();
    }
    hit->prevPos = hit->pos;
    for (s32 i = 0; i < hit->contactCount; i++) {
        hit->contacts[i].reset();
    }
    hit->groundContact.reset();
    hit->stayPushed = false;
    hit->stayPushedPrev = false;
}

// The hammer head's offset over the swing, two keys a frame (frames 0 to 6), before the player's
// scale and direction.
static const nn::util::Vector3fType s_HammerHeadPos[13] = {
    {{-2.9114127f, 2.630854f, -0.2f, 0.0f}},
    {{-2.6412816f, 3.362545f, -0.2f, 0.0f}},
    {{-2.1953244f, 4.0118995f, -0.2f, 0.0f}},
    {{-0.6248166f, 4.8304477f, -0.2f, 0.0f}},
    {{1.1744603f, 4.12921f, -0.2f, 0.0f}},
    {{2.081867f, 3.4792879f, -0.2f, 0.0f}},
    {{2.7548246f, 2.5990214f, -0.2f, 0.0f}},
    {{2.91914f, 1.3203874f, -0.2f, 0.0f}},
    {{2.4433851f, 0.003063662f, -0.2f, 0.0f}},
    {{2.1604376f, -0.506808f, -0.2f, 0.0f}},
    {{1.7830324f, -0.93946713f, -0.2f, 0.0f}},
    {{1.5245513f, -1.0525122f, -0.2f, 0.0f}},
    {{1.2393693f, -1.1217959f, -0.2f, 0.0f}},
};

bool Player::getHammerHeadPos(f32 frame, math::Vec3* pos) {
    if (frame > 6.0f) {
        frame = 6.0f;
    }
    f32 key = frame * 2.0f;
    s32 index = static_cast<s32>(key);
    f32 t = key - static_cast<f32>(static_cast<s32>(key));
    s32 next = index < 12 ? index + 1 : 12;
    math::Vec3 offset = math::Vec3(s_HammerHeadPos[index]._v) * (1.0f - t) + math::Vec3(s_HammerHeadPos[next]._v) * t;
    math::Vec3 scaled = math::Mtx43::MakeScale(m_Scale).Transform(offset);
    f32 angle = -nn::util::DegreeToRadian(m_Dir - 90.0f);
    math::Mtx43 rotation = math::Mtx43::Identity();
    rotation.SetRotate(math::Vec3(0.0f, angle, 0.0f));
    math::Vec3 turned;
    turned = rotation.Transform(scaled);
    *pos = m_Position + turned;
    return true;
}

void Player::exitDamageEvent() {
    if (m_InDamageEvent) {
        m_InDamageEvent = false;
        if (m_DamageEvent.get() != nullptr) {
            m_DamageType = 0;
            as::g_Manager->stopContext(m_DamageEvent, true);
        }
        m_InDamageEvent = false;
        m_DamageType = 0;
        m_DamageEvent.reset();
        m_DamageChr.reset();
        m_Flags->event &= ~EVENT_DAMAGE_PARAM;
        // A damage parameter requested meanwhile takes effect now.
        if (m_Flags->event & EVENT_DAMAGE_PARAM_REQUEST) {
            m_Flags->event &= ~EVENT_DAMAGE_PARAM_REQUEST;
            m_Flags->event |= EVENT_DAMAGE_PARAM;
        }
    }
}

void Player::startTogeFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::toge::callback_func").c_str(), 0, 0x10, 2);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

void Player::startStayEvent() {
    if (isRunning(m_StayEvent)) {
        return;
    }
    m_StayEvent = as::g_Manager->createNamedContext(
        "player_stay", m_ScriptRes.getAs<res::ResScript>()->getScript(), "void player_stay()", 0, 0x8000, 2);
    as::g_Manager->executeContext(m_StayEvent);
}

void Player::startPartyHello() {
    if (m_LectureMode || isRunning(m_PartyEvent)) {
        return;
    }
    if (isRunning(m_PartyByeEvent)) {
        as::g_Manager->stopContext(m_PartyByeEvent, true);
        m_PartyByeEvent.reset();
    }
    m_PartyEvent = as::g_Manager->createNamedContext("system_party_hello", as::ScriptHandle(),
                                                     "void party::system_party_hello()", 0, 0x20, 2);
    as::g_Manager->executeContext(m_PartyEvent);
}

void Player::startPartyHelloImmediate() {
    if (m_LectureMode || isRunning(m_PartyEvent)) {
        return;
    }
    if (isRunning(m_PartyByeEvent)) {
        as::g_Manager->stopContext(m_PartyByeEvent, true);
        m_PartyByeEvent.reset();
    }
    m_PartyEvent = as::g_Manager->createNamedContext("system_party_hello", as::ScriptHandle(),
                                                     "void party::system_party_hello_immediate()", 0, 0x20, 2);
    as::g_Manager->executeContext(m_PartyEvent);
}

void Player::startPartyBye() {
    if (m_LectureMode || isRunning(m_PartyByeEvent)) {
        return;
    }
    if (isRunning(m_PartyEvent)) {
        as::g_Manager->stopContext(m_PartyEvent, true);
        m_PartyEvent.reset();
    }
    m_PartyByeEvent = as::g_Manager->createNamedContext("system_party_bye", as::ScriptHandle(),
                                                        "void party::system_party_bye()", 0, 0x20, 2);
    as::g_Manager->executeContext(m_PartyByeEvent);
}

void Player::startPartyByeImmediate() {
    if (m_LectureMode || isRunning(m_PartyByeEvent)) {
        return;
    }
    if (isRunning(m_PartyEvent)) {
        as::g_Manager->stopContext(m_PartyEvent, true);
        m_PartyEvent.reset();
    }
    m_PartyByeEvent = as::g_Manager->createNamedContext("system_party_bye", as::ScriptHandle(),
                                                        "void party::system_party_bye_immediate()", 0, 0x20, 2);
    as::g_Manager->executeContext(m_PartyByeEvent);
}

void Player::setSubModelAnime(std::string_view name, bool restart) {
    m_SubModel->setMode(0);
    m_SubModel->setAnime(name, restart);
}


}  // namespace player
}  // namespace fld
}  // namespace wld
