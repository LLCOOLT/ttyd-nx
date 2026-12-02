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
#include <string_view>

#include "collision/dynamic_tuple.h"
#include "gfx/script_targets.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/sound_signal.h"
#include "sys/time/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res_script.h"
#include "ui/hud/hud.h"
#include "wld/fld/player/handle.h"
#include "collision/dbg/debug_flag.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/col/manager.h"
#include <random>
#include <vector>
#include "math/random.h"
#include "snd/snd.h"
#include "wld/chr/manager.h"
#include "wld/fld/mobj/mobj.h"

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

// 0x7100538498
void Player::setPeachSizeNormal() {
    SetStyleSize(this, "Peach");
}

// 0x7100538654
void Player::setPeachSizeBig() {
    SetStyleSize(this, "PeachBig");
}

// 0x7100538810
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

// 0x7100532edc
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

// 0x7100531a58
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
    hit->m_Rising = false;
    hit->m_Airborne = false;
}

namespace {

// One pair of shapes that met this frame, as HitShape lists them at 0x60.
struct HitContact {
    // What owns the other shape.
    struct Owner {
        std::string name;  // 0x0
        u8 pad_18[0x100 - 0x18];
        u16 flags;         // 0x100
    };
    // The other shape.
    struct Other {
        u8 pad_0[0x18];
        Owner* owner;  // 0x18
        u8 pad_20[0x80 - 0x20];
        s32 kind;      // 0x80: 0 for the meshes of the map
    };

    chr::HitShape::Part* part;                      // 0x0: the shape of this set
    Other* other;                                   // 0x8
    s32 type;                                       // 0x10
    ::util::DynamicTuple::DynamicTupleBase* results;  // 0x18
};

// HitShape as the hammer reads it.
struct HitShapeContacts {
    u8 pad_0[0x60];
    std::vector<HitContact*> contacts;  // 0x60
};

// HitShape::Part as the hammer reads it.
struct HammerPart {
    u8 pad_0[0x58];
    bool swingPassed;  // 0x58
};

const u16 HIT_OWNER_OBJECT_FLAGS = 0xc002;
const s32 HIT_CONTACT_TYPE_END = 3;

collision::result::ResultMeshHit* GetMeshHit(::util::DynamicTuple::DynamicTupleBase* results) {
    if (results == nullptr) {
        return nullptr;
    }
    return static_cast<::collision::result::ResultMeshHit*>(results->Get(typeid(::collision::result::ResultMeshHit)));
}

}  // namespace

// 0x7100519ca0
// Draft: the scan of the contacts of the hammer and the first steps of the swing. The sweep of
// the head between the two frames (from +0x4a8), the animation of the hammer level (+0x700), the
// shake, impact and damage shapes (+0x1170) and the hit effects (+0x1410) are not written yet.
void Player::updateHammerHit() {
    Hammer* hammer = m_Hammer;
    if (hammer->m_Silent && !hammer->m_SilentStarted) {
        hammer->m_SilentStarted = true;
    }
    chr::HitShape::Part* hammerPart = m_HitShape->findPart("hammer");
    HitShapeContacts* shape = reinterpret_cast<HitShapeContacts*>(m_HitShape);
    bool hit = false;
    bool passed = false;
    u8 attribute = 0;
    for (std::vector<HitContact*>::iterator it = shape->contacts.begin(); it != shape->contacts.end(); ++it) {
        HitContact* contact = *it;
        if (contact->part != hammerPart || contact->type == HIT_CONTACT_TYPE_END || contact->results == nullptr) {
            continue;
        }
        ::wld::col::hammerHitResult* result =
            static_cast<::wld::col::hammerHitResult*>(contact->results->Get(typeid(::wld::col::hammerHitResult)));
        ::collision::result::ResultMeshHit* mesh = GetMeshHit(contact->results);
        if (result == nullptr) {
            continue;
        }
        hammerPart->getRadius();
        hammer->m_HitPos.set_x(result->pos[0]);
        hammer->m_HitPos.set_y(result->pos[1]);
        hammer->m_HitPos.set_z(result->pos[2]);
        hammer->m_HitNormal.set_x(result->normal[0]);
        hammer->m_HitNormal.set_y(result->normal[1]);
        hammer->m_HitNormal.set_z(result->normal[2]);
        hammer->m_HitFrom.set_x(result->from[0]);
        hammer->m_HitFrom.set_y(result->from[1]);
        hammer->m_HitFrom.set_z(result->from[2]);
        hammer->m_HitTo.set_x(result->to[0]);
        hammer->m_HitTo.set_y(result->to[1]);
        hammer->m_HitTo.set_z(result->to[2]);
        hammer->m_HitFrame = result->frame;
        if (mesh != nullptr) {
            hammer->m_HitNode = mesh->node;
        }
        if (contact->other->owner != nullptr && (contact->other->owner->flags & HIT_OWNER_OBJECT_FLAGS)) {
            hammer->m_HitKind = HAMMER_HIT_KIND_OBJECT;
            hammer->m_HitOwner = (*it)->other->owner->name;
        }
        if (contact->other->kind == 0) {
            hammer->m_HitKind = HAMMER_HIT_KIND_MESH;
            ::collision::result::ResultMeshHit* meshHit = GetMeshHit(contact->results);
            attribute = meshHit != nullptr ? meshHit->attribute : 0;
        }
        // An earlier pass of this swing already reached this frame. The original subtracts the
        // frame step (the f32 at 0x71025027b0 + 0x100, not mapped) from the hit frame first.
        bool reached = false;
        if (!hit && hammer->m_SwingTime != 0.0f) {
            reached = hammer->m_HitFrame <= hammer->m_SwingTime;
        }
        if (!result->passes || reached) {
            hammer->m_HitFlags |= HAMMER_HIT;
            hammer->m_HitStep = 2;
            m_HitShape->findPart("hammer")->enabled = false;
        } else {
            reinterpret_cast<HammerPart*>(hammerPart)->swingPassed = true;
            hammer->m_SwingTime = hammer->m_SwingTime < result->frame ? result->frame : hammer->m_SwingTime;
            ::collision::result::ResultMeshHit* meshHit = GetMeshHit(contact->results);
            u64 flags = meshHit != nullptr ? meshHit->flags : 0;
            hammer->m_HitThrough = (flags >> 31) & 1;
            passed = true;
        }
        hit = true;
    }
    if (hit) {
        m_SystemCtrl->hammerHitAttribute = attribute;
        if (m_ModelLoads.m_Model->m_SoundSignal.isValid()) {
            snd::SoundSignal::Stop(m_ModelLoads.m_Model->m_SoundSignal.Get<snd::SoundSignal>(), 0.0f);
        }
    } else {
        chr::HitShape::Part* shake = m_HitShape->findPart("hammer_shake");
        if (shake->reactionActive) {
            shake->enabled = false;
        }
        chr::HitShape::Part* impact = m_HitShape->findPart("hammer_impact");
        if (impact->reactionActive) {
            impact->enabled = false;
        }
    }
    if (hammer->m_State == HAMMER_STATE_NONE) {
        return;
    }
    math::Vec3 headPos;
    getHammerHeadPos((m_Hammer->m_HitFlags & HAMMER_HIT) ? m_Hammer->m_HitFrame : m_Hammer->m_Frame, &headPos);
    m_SystemCtrl->hammerHeadPos = headPos;

    f32 frame = hammer->m_Frame;
    f32 endFrame = hammer->m_EndFrame;
    u32 hitFlags = hammer->m_HitFlags;
    if ((hitFlags & HAMMER_HIT) && static_cast<u32>(hammer->m_HitKind) < 5 && ((1 << hammer->m_HitKind) & 0x16)) {
        if (hammer->m_State < HAMMER_STATE_STOP) {
            hammer->m_State = HAMMER_STATE_STOP;
        }
        if (frame < hammer->m_HitFrame) {
            Hammer* current = m_Hammer;
            if ((current->m_State < HAMMER_STATE_STOP || (current->m_HitFlags & HAMMER_HIT)) &&
                current->m_HitFrame >= 0.0f && current->m_HitFrame <= current->m_Frame) {
                if (current->m_State < HAMMER_STATE_STOP) {
                    setAnimeFrame(current->m_HitFrame, 0);
                }
                m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 1);
            }
        }
    }
    if (hit || passed) {
        setSlideVec(math::Vec3Static::Zero());
        setSlideVec(math::Vec3Static::Zero());
    }
    switch (hammer->m_State) {
    case HAMMER_STATE_STOP:
        hammer->m_State = HAMMER_STATE_END;
        break;
    case HAMMER_STATE_SWING:
        if (hammer->m_HitThrough) {
            hammer->m_HitThrough = false;
            hammer->m_HitThroughDone = true;
            break;
        }
        if (passed) {
            break;
        }
        if (!(hitFlags & HAMMER_HIT)) {
            if (frame < endFrame) {
                break;
            }
            hammer->m_HitFrame = endFrame * 0.5f;
        }
        hammer->m_State = HAMMER_STATE_HIT;
        // fallthrough
    case HAMMER_STATE_HIT:
        if (!(hammer->m_Frame < hammer->m_HitFrame)) {
            hammer->m_State = HAMMER_STATE_STOP;
        }
        break;
    default:
        break;
    }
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

// 0x7100532cfc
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



// The names of the states, one function per PlayerStateId in a table the debug print of the
// player (0x7100521dd4) indexes by the current state's id.
// 0x710053ea44
std::string_view StateNameIdle() {
    return "Idle";
}

// 0x710053ea54
std::string_view StateNameInit() {
    return "Init";
}

// 0x710053ea64
std::string_view StateNameStay() {
    return "Stay";
}

// 0x710053ea74
std::string_view StateNameWalk() {
    return "Walk";
}

// 0x710053ea84
std::string_view StateNameRun() {
    return "Run";
}

// 0x710053ea94
std::string_view StateNameJump() {
    return "Jump";
}

// 0x710053eaa4
std::string_view StateNameFall() {
    return "Fall";
}

// 0x710053eab4
std::string_view StateNameAirUp() {
    return "AirUp";
}

// 0x710053eac4
std::string_view StateNameAirDown() {
    return "AirDown";
}

// 0x710053ead4
std::string_view StateNameHammer() {
    return "Hammer";
}

// 0x710053eae4
std::string_view StateNameDamage() {
    return "Damage";
}

// 0x710053eaf4
std::string_view StateNameStop() {
    return "Stop";
}

// 0x710053eb04
std::string_view StateNameOtoto() {
    return "Ototo";
}

// 0x710053eb14
std::string_view StateNameKnockBack() {
    return "KnockBack";
}

// 0x710053eb24
std::string_view StateNamePlaneMode() {
    return "PlaneMode";
}

// 0x710053eb34
std::string_view StateNameStyleChange() {
    return "StyleChange";
}

// 0x710053eb44
std::string_view StateNameHipAttack() {
    return "HipAttack";
}

// 0x710053eb54
std::string_view StateNamePartyAbility() {
    return "PartyAbility";
}

// 0x710053eb64
std::string_view StateNameHammerKaiten() {
    return "HammerKaiten";
}

// 0x710053eb74
std::string_view StateNameYoshiFlying() {
    return "YoshiFlying";
}

// 0x710053eb84
std::string_view StateNameKoopaBreath() {
    return "KoopaBreath";
}

// 0x710053eb94
std::string_view StateNameJabaraJump() {
    return "JabaraJump";
}

// 0x710053eba4
std::string_view StateNameJabaraHitFall() {
    return "JabaraHitFall";
}

// 0x710053ebb4
std::string_view StateNameJabaraGrab() {
    return "JabaraGrab";
}

// 0x710053ebc4
std::string_view StateNameBeginShipMode() {
    return "BeginShipMode";
}

// 0x710053ebd4
std::string_view StateNameEndShipMode() {
    return "EndShipMode";
}

// 0x710053ebe4
std::string_view StateNameBeginSlitMode() {
    return "BeginSlitMode";
}

// 0x710053ebf4
std::string_view StateNameEndSlitMode() {
    return "EndSlitMode";
}

// 0x710053ec04
std::string_view StateNameBeginRollMode() {
    return "BeginRollMode";
}

// 0x710053ec14
std::string_view StateNameEndRollMode() {
    return "EndRollMode";
}

// 0x710053ec24
std::string_view StateNameWaterUp() {
    return "WaterUp";
}

// 0x710053ec34
std::string_view StateNameWaterDown() {
    return "WaterDown";
}

// 0x710053ec44
std::string_view StateNameHammerKaitenSwing() {
    return "HammerKaitenSwing";
}

__attribute__((used)) std::string_view (*const sStateNames[STATE_NUM])() = {
    StateNameIdle,
    StateNameInit,
    StateNameStay,
    StateNameWalk,
    StateNameRun,
    StateNameJump,
    StateNameFall,
    StateNameAirUp,
    StateNameAirDown,
    StateNameHammer,
    StateNameDamage,
    StateNameStop,
    StateNameOtoto,
    StateNameKnockBack,
    StateNamePlaneMode,
    StateNameStyleChange,
    StateNameHipAttack,
    StateNamePartyAbility,
    StateNameHammerKaiten,
    StateNameYoshiFlying,
    StateNameKoopaBreath,
    StateNameJabaraJump,
    StateNameJabaraHitFall,
    StateNameJabaraGrab,
    StateNameBeginShipMode,
    StateNameEndShipMode,
    StateNameBeginSlitMode,
    StateNameEndSlitMode,
    StateNameBeginRollMode,
    StateNameEndRollMode,
    StateNameWaterUp,
    StateNameWaterDown,
    StateNameHammerKaitenSwing,
};

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// Bits of Flags::event the encounter's stop sets.
const u32 EVENT_ENCOUNT_STOP = 0x400;
const u32 EVENT_ENCOUNT = 0x800000;

// The state ids whose changes the encounter's stop waits for (the style and paper mode changes
// and the starts of the spin hammer and the jabara jump).
const u32 ENCOUNT_WAIT_STATES = (1u << STATE_STYLE_CHANGE) | (1u << STATE_KAITEN_HAMMER_START) |
                                (1u << STATE_JABARA_JUMP) | (1u << STATE_SHIP_MODE_START) |
                                (1u << STATE_SHIP_MODE_END) | (1u << STATE_SLIT_MODE_START) |
                                (1u << STATE_SLIT_MODE_END) | (1u << STATE_ROLL_MODE_START) |
                                (1u << STATE_ROLL_MODE_END);

// The constructor is inline in create (0x7100521938).
inline Manager::Manager(cam::RoadData* road) : m_Road(road), m_Param(nullptr) {
    m_EncountPos = math::Vec3::Zero();
    m_Pool.Initialize(1, 0x20);
    // TODO: the settings at 0x6c-0x110 (bools set to true at 0x6d-0x71, 0x48 and 0x90; the
    // floats 4.0, 0.0125, 40.0 (0x84), 20.0, -1.0, 6.0, 0.45, 0.4, 1.0, 0.875, 300.0, 480.0, 18.0
    // and m_SleepMsec = 150000.0; the int 2 at 0x108) are not mapped.
    m_HammerPeraMargin = 40.0f;
    m_SleepMsec = 150000.0f;
}

// 0x7100521938
Manager* Manager::create(cam::RoadData* road) {
    Manager* manager = new Manager(road);
    g_Manager = manager;
    return manager;
}

// 0x7100521710
Manager::~Manager() {
    m_Pool.Finalize();
    // FIXME: main resets m_Param through std::unique_ptr (0x71005231c0).
    delete m_Param;
    m_Param = nullptr;
}

// 0x7100521c58
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Player* player = chr::DynamicCast<Player>(chr);
    player->~Player();
    m_Pool.Free(player);
}

// 0x7100522abc
PlayerHandle Manager::getPlayer() {
    return PlayerHandle(chr::DynamicCast<Player>(&m_ChrList.front()));
}

// 0x7100522c20
bool Manager::encountStop(bool restart, const char* name) {
    Player* player = find(name);
    if (player == nullptr) {
        return false;
    }
    bool taken;
    if (restart) {
        if ((player->m_Flags->event & EVENT_ENCOUNT_STOP) == 0) {
            player->m_Position = m_EncountPos;
        }
        player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
        player->m_StopWait->restart(player, "Encount Stop", false);
        player->m_Flags->event &= ~EVENT_ENCOUNT_STOP;
        player->m_Flags->event &= ~EVENT_ENCOUNT;
        player->m_StatusFlags &= ~chr::STATUS_NO_HIT_MAP;
        player->m_HitShape->enabled = true;
        player->setCheckToHitMap(true);
        player->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
        player->m_SystemCtrl->dispOffsetTime = 0.0f;
        player->m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
        // FIXME: the original returns what setCheckToHitMap left in w0 (the guards' results).
        taken = true;
    } else {
        m_EncountPos = player->m_Position;
        StopWait* stopWait = player->m_StopWait;
        if ((stopWait->isStop() || stopWait->request) && stopWait->keepFlags < STOP_KEEP_HAMMER) {
            player->m_Flags->event |= EVENT_ENCOUNT_STOP;
            player->m_Flags->event |= EVENT_ENCOUNT;
        }
        State* state = player->m_StateManager->m_Current;
        as::ContextHandle context;
        if (state == nullptr || state->m_Id >= STATE_WATER_UP ||
            ((1u << state->m_Id) & ENCOUNT_WAIT_STATES) == 0) {
            stopWait->requestStop(player, "Encount Stop", context, false, false, 0x400, false, true,
                                  false, false);
            player->m_StatusFlags |= chr::STATUS_NO_HIT_MAP;
            player->m_HitShape->enabled = false;
            player->setCheckToHitMap(false);
            taken = true;  // FIXME: as above
        } else {
            taken = stopWait->requestStop(player, "Encount Stop", context, false, false, 0x400, true,
                                          true, false, false);
        }
        player->m_SystemCtrl->type = SYSTEM_CTRL_ENCOUNT;
    }
    return taken;
}

// 0x7100522f20
const char* Manager::DebugInfo::GetName() const {
    return "";
}

// 0x7100522f2c
const char* Manager::DebugInfo::GetGroup() const {
    return "";
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// FIXME: two words of the system's key lock (0x7102520818, 0x710252081c; not mapped). Bit 1 of
// what is locked and not released stops the player's keys.
extern u32 g_KeyLockRelease;
extern u32 g_KeyLock;

// The keys of the actions the player stops while it is not free.
const u32 KEY_MASK_ACTIONS = 0xf1e0;

// 0x7100521304
void PlayerKey::update(Player* player) {
    if ((player->m_StatusFlags & chr::STATUS_NO_CTRL) != 0 || ((g_KeyLock & ~g_KeyLockRelease) & 2) != 0) {
        keys.mask = 0xffffffff;
        keys.keep = 0x20000;
    } else {
        keys.keep = 0;
        keys.mask = modeMask | player->m_Style->m_KeyMask;
        bool jump = player->m_StateManager->isJumpTrigger();
        if ((player->m_StatusFlags & chr::STATUS_GROUND) == 0 || jump) {
            u32 mask = keys.mask | 0x1ffec;
            keys.mask = mask;
            if (player->isPeraType(chr::PERA_SLIT) && jump) {
                mask &= ~0x400u;
                keys.mask = mask;
            }
            bool planeMode = player->isState(STATE_PLANE_MODE);
            if ((player->m_MinigameMode && planeMode) || player->m_Koopa2D) {
                keys.mask = mask & ~0x40u;
            } else if (planeMode &&
                       static_cast<state::PlaneMode*>(player->m_StateManager->m_States[STATE_PLANE_MODE].get())
                               ->m_Step == 7) {
                keys.mask = mask & 0xffff0ebf;
            }
        } else if (!player->isFree() || (player->m_Flags->event & 0x209e) != 0 ||
                   (player->m_Flags->action & 0x7a) != 0 || (g_KeyLock & ~g_KeyLockRelease) != 0) {
            u32 mask = keys.mask | KEY_MASK_ACTIONS;
            keys.mask = mask;
            if (player->m_LectureMode) {
                keys.mask = mask & ~0x80u;
            }
        }
        u32 mask = keys.mask;
        if ((player->m_Flags->action & 2) != 0) {
            mask |= 0x1ed;
            keys.mask = mask;
        }
        PlayerParam* param = g_Manager->m_Param;
        u32 access = (param->m_YAccess != 0 && (param->m_YAccessFlags & 8) != 0) ? 1 : 8;
        keys.mask = access | mask;
        if (player->m_LectureMode) {
            keys.mask = player->m_LectureMask | access | mask;
        }
    }
    control->update(&keys);

    u32 trigger = keys.trigger;
    u32 off = 0;
    disabled = 0;
    if ((trigger & KEY_JUMP) != 0 && player->m_DisableJump) {
        off = KEY_JUMP;
        disabled = off;
    }
    u32 hold = keys.hold;
    if ((hold & KEY_ACCESS) != 0 && player->m_DisableAccess) {
        off |= hold & KEY_ACCESS;
        disabled = off;
    }
    if ((hold & KEY_WALK) != 0 && player->m_DisableWalk) {
        off |= KEY_WALK;
        disabled = off;
    }
    if ((trigger & KEY_HAMMER) != 0 && player->m_DisableHammer) {
        off |= trigger & KEY_HAMMER;
        disabled = off;
    }
    if ((off & 0xaaaaaaaa) == 0 && (trigger & KEY_ACCESS) != 0) {
        PlayerParam* param = g_Manager->m_Param;
        u32 walk = (param->m_YAccess != 0 && (param->m_YAccessFlags & 8) != 0) ? (off | KEY_WALK) : off;
        off = (walk & 0x55555555) | KEY_MASK_ACTIONS;
        disabled = off;
    }
    // An action pressed but not turned off turns the others off.
    bool hammerFree = (trigger & KEY_HAMMER) == 0 || (off & KEY_HAMMER) != 0;
    u32 afterHammer = hammerFree ? off : ((off & 0xffff0e10) | 0xf1eb);
    bool jumpOn = (afterHammer & KEY_JUMP) == 0 && (trigger & KEY_JUMP) != 0;
    u32 afterJump = jumpOn ? ((off & 0xffff0e10) | 0xf1ee) : afterHammer;
    bool on80 = (trigger & 0x80) != 0 && (afterJump & 0x80) == 0;
    u32 after80 = on80 ? ((afterJump & 0xffff0e10) | 0xf16f) : afterJump;
    bool on20 = (trigger & 0x20) != 0 && (after80 & 0x20) == 0;
    if (on20) {
        after80 = (afterJump & 0xffff0e10) | 0xf1cf;
    }
    bool on100 = (trigger & 0x100) != 0 && (after80 & 0x100) == 0;
    u32 result = on100 ? ((after80 & 0xffff0e10) | 0xf0ef) : after80;
    bool onF040 = (result & 0xf040) == 0 && (trigger & 0xf040) != 0;
    if (onF040) {
        result = (after80 & 0xffff0e10) | 0x1af;
    }
    if (!hammerFree || jumpOn || on80 || on20 || on100 || onF040) {
        disabled = result;
    }
    if (forceTimer < 1) {
        forceMask = 0;
    } else {
        disabled = forceMask | result;
        forceTimer--;
    }
}

// 0x710053026c
void Player::notifyEvent(const std::function<void(chr::ModelLoads&)>& func) {
    Chr::notifyEvent(func);
    SubModel* sub = m_SubModel;
    if (sub == nullptr) {
        return;
    }
    func(sub->m_Loads);
    func(sub->m_Loads2);
    func(sub->m_Loads3);
    func(sub->m_Loads4);
}

// 0x710052ebf8
void Player::onUpdateEnd() {
    // TODO: the event pair in x1 (see the declaration): when its type is
    // chr::color::OnSetBadgeColor (0x7100ecd688) and its data is set, m_SubModel (when there is
    // one) takes it (0x7100a869a8, a tail call).
}

}  // namespace player
}  // namespace fld
}  // namespace wld

// More of Player and PlayerStateManager.

namespace wld {
namespace fld {
namespace player {

namespace {

// The HUD's window is being opened (it is not hidden, and its opening runs or was asked for).
bool IsWinOpening() {
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if (win.flags & ui::hud::WIN_HIDDEN) {
        return false;
    }
    return (win.openTimer != 0 && win.openTimer < 200) || win.openRequested;
}

// The animations of the approach to a gap in the slit mode, by MoveWork::slitDepth + 4
// (0x7100ed40d0; the middle entry is not played).
const char* const s_SlitEnterAnimes[9] = {
    "隙間入る手前3", "隙間入る手前3", "隙間入る手前2", "隙間入る手前1", "隙間入る手前1",
    "隙間入る奥1",   "隙間入る奥2",   "隙間入る奥3",   "隙間入る奥3",
};

// Bowser's splash out of and into the water in the 2D stages, by level.
const char* KoopaWaterEffect(s32 level) {
    switch (level) {
    case 0:
        return "Eff_chKPA_FLD_Ingress_Out_Water_Lv0";
    case 1:
        return "Eff_chKPA_FLD_Ingress_Out_Water_Lv1";
    case 2:
        return "Eff_chKPA_FLD_Ingress_Out_Water_Lv2";
    case 3:
        return "Eff_chKPA_FLD_Ingress_Out_Water_Lv3";
    default:
        return nullptr;
    }
}

}  // namespace

// 0x71005396dc
bool Player::isCulled() {
    State* state = m_StateManager->m_Current;
    if (state != nullptr && (state->m_Id == STATE_FALL || state->m_Id == STATE_AIR_DOWN)) {
        return true;
    }
    return isOnGround();
}

// 0x7100539698
bool Player::isDrawn() {
    State* state = m_StateManager->m_Current;
    if (state != nullptr) {
        switch (state->m_Id) {
        case STATE_STAY:
        case STATE_WALK:
        case STATE_RUN:
        case STATE_STOP:
            return true;
        case STATE_JUMP:
        case STATE_AIR_UP:
        case STATE_AIR_DOWN:
            return false;
        default:
            break;
        }
    }
    return isOnGround();
}

// 0x7100539044
void Player::setSlitEnterAnime() {
    u32 index = g_MoveWork.slitDepth + 4;
    if (index < 9 && index != 4) {
        changeAnime(s_SlitEnterAnimes[index], 0.0f, 0, false, false);
    }
}

// 0x7100532580
bool Player::isEnableStatusShow() {
    if (m_SystemCtrl->type != SYSTEM_CTRL_NONE || !canAct() || m_DisableMenu || m_DisableMenuBy[0] ||
        m_DisableMenuBy[1] || m_DisableMenuForParty) {
        return false;
    }
    return (m_Buttons & BUTTON_STATUS) && !(m_DisabledButtons & BUTTON_STATUS);
}

// 0x710053170c
bool Player::isLowPriorityStop() {
    StopWait* stop = m_StopWait;
    if (!stop->isStop() && !isState(STATE_STOP)) {
        return false;
    }
    s32 type = m_SystemCtrl->type;
    if (type == SYSTEM_CTRL_DAMAGE || (stop->flags & STOP_WAIT_NO_INTERRUPT)) {
        return false;
    }
    return (type == SYSTEM_CTRL_NONE || stop->priority < 200) && stop->priority != 200;
}

// 0x7100538fa8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Player::isJabaraJumpAll() {
    State* state = m_StateManager->m_Current;
    if (state == nullptr) {
        return false;
    }
    switch (state->m_Id) {
    case STATE_JABARA_JUMP:
    case STATE_JABARA_GRAB:
        return true;
    case STATE_STYLE_CHANGE:
        if (static_cast<StyleChangeState*>(state)->getNextId() == STATE_JABARA_GRAB) {
            return true;
        }
        break;
    case STATE_STOP:
        if (isPrevState(STATE_JABARA_GRAB)) {
            return true;
        }
        break;
    default:
        break;
    }
    switch (state->m_Id) {
    case STATE_JUMP:
    case STATE_FALL:
    case STATE_AIR_UP:
    case STATE_AIR_DOWN:
        return m_SystemCtrl->shipModeEnded;
    case STATE_JABARA_HIT_FALL:
        return true;
    default:
        return false;
    }
}

// 0x710053b244
chr::ChrHandle PlayerHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

// 0x7100531448
f32 Player::getFaceAngle() {
    bool front;
    if (chr::PeraCalculator* pera = m_Direction.m_Pera.get()) {
        switch (pera->m_TargetSide) {
        case 0:
        case 1:
        case 4:
            front = true;
            break;
        default:
            front = false;
            break;
        }
    } else {
        f32 sign = m_Direction.isTargetTurned() ? -1.0f : 1.0f;
        front = sign > 0.0f;
    }
    if (front) {
        return m_Direction.isTargetLeft() ? 270.0f : 90.0f;
    }
    return m_Direction.isTargetLeft() ? 315.0f : 45.0f;
}

// 0x7100536bf8
void Player::playInSE() {
    chr::Chr::playInSE();
    if (m_Koopa2D && m_GroundHitIndex == chr::SURFACE_WATER) {
        if (const char* effect = KoopaWaterEffect(getKoopa2DLevel())) {
            playMaterialEffect(effect, nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        }
    }
}

// 0x7100536cb4
void Player::playOutSE() {
    chr::Chr::playOutSE();
    if (m_Koopa2D && m_GroundHitIndex == chr::SURFACE_WATER) {
        if (const char* effect = KoopaWaterEffect(getKoopa2DLevel())) {
            playMaterialEffect(effect, nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        }
    }
}

// 0x71005390d8
bool IsMoonGravity() {
    if (g_MoveWork.moonGravity) {
        return true;
    }
    std::string_view map = pouch::g_PouchData->mapName.c_str();
    return map == "moo_00" || map == "moo_01" || map == "moo_02" || map == "moo_05" || map == "moo_06" ||
           map == "moo_07";
}

// 0x710053f714
bool PlayerStateManager::isStartJump() {
    if (m_Changed) {
        return false;
    }
    Player* player = m_Player;
    bool opening = IsWinOpening();
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent)) {
        return false;
    }
    bool systemCtrl = Player::isRunning(player->m_SystemCtrlEvent);
    PlayerParam* param = g_Manager->m_Param;
    if (((param->m_YAccessFlags & 1) && param->m_YAccess != 0) || (player->m_Flags->event & EVENT_NO_JUMP) ||
        opening || systemCtrl) {
        return false;
    }
    return (player->m_Buttons & BUTTON_JUMP) && !(player->m_DisabledButtons & BUTTON_JUMP);
}

// 0x710053f854
bool PlayerStateManager::isStartHammer() {
    if (m_Changed) {
        return false;
    }
    bool opening = IsWinOpening();
    Player* player = m_Player;
    bool busy = player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
                Player::isRunning(player->m_SystemCtrlEvent);
    return !(!(player->m_Buttons & BUTTON_HAMMER) || (player->m_DisabledButtons & BUTTON_HAMMER) || opening ||
             busy);
}

// 0x710053f96c
bool PlayerStateManager::isStartHipAttack() {
    if (m_Changed) {
        return false;
    }
    Player* player = m_Player;
    bool boots = pouch::g_PouchData->getBootsLv() >= 2 || player->m_Koopa2D;
    if ((player->m_StatusFlags & (chr::STATUS_AIRBORNE | chr::STATUS_NO_HIP_ATTACK)) != chr::STATUS_AIRBORNE) {
        return false;
    }
    f32 speed = player->m_JumpParams[0];
    if (!(g_MoveWork.hipAttackSpeedMin < speed && speed < g_MoveWork.hipAttackSpeedMax)) {
        return false;
    }
    return !(player->m_DisabledButtons & BUTTON_HIP_ATTACK) && (player->m_Buttons & BUTTON_HIP_ATTACK) && boots;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

// An entry of the field's parameter table and its lookup (src/script/field.cpp).
struct FieldData {
    const char* m_Id;
    f32 m_Float;           // 0x8
    const char* m_String;  // 0x10
};
const FieldData* GetParameter(const char* id, s32 offset);

namespace wld {
namespace fld {
namespace player {

// 0x7100504ebc (not named): moves the height `y` of `chr` toward the ground, setting `landed`;
// `water` holds it at the water's surface.
f32 MoveToGround(f32 y, bool* landed, chr::Chr* chr, s32 mode, bool water);

namespace {

// The rates of Bowser's speeds by level in the 2D stages: walking and running (0x7100ed4118), and
// swimming.
const char* const s_KoopaWalkSpeedRates[4] = {
    "KOOPA2D_WALK_SPEED_RATE_LV0",
    "KOOPA2D_WALK_SPEED_RATE_LV1",
    "KOOPA2D_WALK_SPEED_RATE_LV2",
    "KOOPA2D_WALK_SPEED_RATE_LV3",
};
const char* const s_KoopaSwimSpeedRates[4] = {
    "KOOPA2D_SWIM_SPEED_RATE_LV0",
    "KOOPA2D_SWIM_SPEED_RATE_LV1",
    "KOOPA2D_SWIM_SPEED_RATE_LV2",
    "KOOPA2D_SWIM_SPEED_RATE_LV3",
};

// Bowser stands in the water of a 2D stage ("BB_Water"), looked for at his height scaled by
// MoveWork::koopaWaterCheckScale, then at 0.7 of it.
bool IsKoopaInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    PlayerStyle* style = player->m_Style;
    f32 height = style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y();
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
    if (!fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty()) {
        return true;
    }
    if (!player->m_Koopa2D) {
        return false;
    }
    height = style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y();
    pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
    return !fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty();
}

// The rate of Bowser's level from `table`, 1 without a level.
f32 KoopaSpeedRate(Player* player, const char* const* table) {
    u32 level = player->getKoopa2DLevel();
    return level < 4 ? GetParameter(table[level], 0)->m_Float : 1.0f;
}

}  // namespace

// 0x7100535eec
f32 Player::getWalkSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaSpeedRate(this, s_KoopaWalkSpeedRates) * m_Style->m_WalkSpeed;
    }
    f32 speed = m_Style->m_WalkSpeed;
    if (!IsMoonGravity()) {
        return speed;
    }
    return speed * g_MoveWork.moonSpeedScale;
}

// 0x71005391f8
f32 Player::getRunSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaSpeedRate(this, s_KoopaWalkSpeedRates) * m_Style->m_RunSpeed;
    }
    f32 speed = m_Style->m_RunSpeed;
    if (!IsMoonGravity()) {
        return speed;
    }
    return speed * g_MoveWork.moonSpeedScale;
}

// 0x7100539360
f32 Player::getMoveSpeedMax() {
    if (IsKoopaInWater(this)) {
        return KoopaSpeedRate(this, s_KoopaSwimSpeedRates) * m_Style->m_SpeedMax;
    }
    if (IsMoonGravity()) {
        return m_Style->m_SpeedMax * g_MoveWork.moonSpeedScale;
    }
    // Riding Yoshi with the standing jump, the speed is plain Mario's.
    if (std::string_view(m_Style->m_Name) == "MarioYoshiRide" &&
        std::string_view(m_JumpData->name) == "mario_jumpstand") {
        return FindPlayerData("NormalMario")->m_SpeedMax;
    }
    return m_Style->m_SpeedMax;
}

// 0x71005407ec
bool PlayerStateManager::updateHeight() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return false;
    }
    Player* player = m_Player;
    f32 y = player->m_Position.get_y();
    bool water = !player->m_Culled && g_MoveWork.waterRange > 0.0f &&
                 y - g_MoveWork.waterBaseY < g_MoveWork.waterRange;
    f32 height = MoveToGround(y, &player->m_Culled, player, 0, water);
    player = m_Player;
    if (g_MoveWork.heightDamping > 0.0f) {
        f32 now = player->m_Position.get_y();
        height = now + (g_MoveWork.heightDamping * -0.9f + 1.0f) * (height - now);
    }
    f32 power = player->m_MovePowerY;
    if (player->m_MovePowerForPaperModeGame && player->isPeraType(chr::PERA_SLIT)) {
        power = 0.0f;
    }
    player->m_Position.set_y(height + player->m_Owner->m_Clock->m_Frames * 0.5f * power);
    return m_Player->m_Culled;
}

// 0x7100531504
bool Player::isEnableEncount() {
    StopWait* stop = m_StopWait;
    if (stop->isStop() || stop->request) {
        return false;
    }
    Flags* flags = m_Flags;
    u32 action = flags->action;
    if (action & ACTION_STOP) {
        return false;
    }
    if (IsWinOpening()) {
        return false;
    }
    if (m_SystemCtrl->type != SYSTEM_CTRL_NONE) {
        return false;
    }
    if (sys::GetActiveSystemFlags() != 0 && !m_LectureMode) {
        return false;
    }
    if (pouch::g_PouchData->hp <= 0 || isDamageEvent(true) || isPeraType(chr::PERA_SHIP)) {
        return false;
    }
    if (isState(STATE_JABARA_GRAB) || (action & ACTION_NO_ACT)) {
        return false;
    }
    if (flags->outside & OUTSIDE_NO_ENCOUNT) {
        return false;
    }
    if ((flags->event & EVENT_LECTURE_ONLY) && !m_LectureMode) {
        return false;
    }
    return !(flags->event & EVENT_PARTY_CHANGE);
}

// 0x710053d4a0
void PlayerStateManager::setStyleChange(std::string_view anime, std::string_view startStyle,
                                        std::string_view endStyle, std::function<void()> onEnd) {
    state::StyleChange* change = static_cast<state::StyleChange*>(m_States[STATE_STYLE_CHANGE].get());
    change->m_NextId = m_Current->m_Id;
    change->m_Anime.assign(anime.data(), anime.size());
    change->m_StartStyle.assign(startStyle.data(), startStyle.size());
    change->m_EndStyle.assign(endStyle.data(), endStyle.size());
    change->m_OnEnd = onEnd;
}

// 0x710053d3a8
bool PlayerStateManager::canHammerHitEffect() {
    gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
    Player* player = m_Player;
    if (player->m_LectureMode) {
        return false;
    }
    if (gmap == nullptr) {
        return true;
    }
    std::string_view name = gmap->m_Data->m_MapId;
    if ((player->m_Koopa2D || player->isPeraType(chr::PERA_BACKGROUND)) && name == "pik_02") {
        return false;
    }
    return !(name == "gra_05" && player->m_Position.get_y() < -5.0f);
}

// 0x7100539ef8
// The collide mask of the player's hit shape.
u64 Player::getCollisionMask() {
    u64 mask = g_MoveWork.collideSilhouette ? 0x210b6f080110b1dull : 0x210b6e080110b1dull;
    State* state = m_StateManager->m_Current;
    if (state != nullptr && state->m_Id == STATE_PLANE_MODE) {
        mask = (mask & 0x210b6f08011031dull) | 0x20000000;
    }
    s32 type = m_Pera->m_Type;
    if (type == chr::PERA_SLIT) {
        if (state == nullptr || (state->m_Id & ~1) != STATE_SLIT_MODE_START) {
            mask = (mask & ~0x100ull) | 0x4000000000000ull;
        }
    } else if (type == chr::PERA_SHIP) {
        mask = (mask & 0x3fffdff3fffffffull) | 0x40000000;
    } else if (type == chr::PERA_ROLL) {
        mask = (mask & ~0x200ull) | 0x8000000000000ull;
    }
    if (isJabaraJumpAll() && !(state != nullptr && (state->m_Id | 2) == STATE_JABARA_GRAB)) {
        mask = (mask & ~0x40000000000ull) | 0x80000000000000ull;
    }
    if (state != nullptr) {
        if (state->m_Id == STATE_JABARA_GRAB) {
            mask = (mask & ~0x10000000000000ull) | 0x1000000;
        }
        if (state->m_Id == STATE_KAITEN_HAMMER_SWING) {
            mask |= 0x1000;
        }
    }
    if (m_Koopa2D && getKoopa2DLevel() >= 1) {
        mask |= 0x200000;
    }
    if (pouch::g_PouchData->side == pouch::SIDE_KOOPA) {
        mask = (mask & ~1ull) | 0x10000000;
    }
    if (g_MoveWork.silhouetteFade > 0.0f) {
        mask &= ~0x8000000000ull;
    }
    return mask;
}

// 0x710053d6d8
void PlayerStateManager::endSlitModeImmediate() {
    const snd::data::DefineData* fade = snd::data::GetDefineData("SND_FADE_PERAMODE_OUT");
    snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade->value.f);
    Player* player = m_Player;
    player->m_ModelLoads.setMotion("通常", true);
    m_Player->m_StyleFlags &= ~chr::STYLE_SLIT_MODE;
    m_Player->m_StyleFlags &= ~chr::STYLE_SLIT_NARROW;
    player = m_Player;
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
        player = m_Player;
    }
    player->changeAnime("静止", 0.0f, 0, false, false);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

namespace {

// The model back to its plain motion ("通常") and its paper type, as the immediate ends leave it.
void ResetMotion(Player* player) {
    if (player->m_ModelLoads.m_MotionSource != nullptr && player->m_ModelLoads.m_MotionName != "通常") {
        player->m_ModelLoads.m_MotionName.assign("通常");
        player->m_ModelLoads.reload();
    }
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
    }
    chr::ModelLoads& loads = player->m_ModelLoads;
    player->m_Direction.setPeraType(player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel() ? 2 : 1);
    player->m_Direction.m_CheckFront = loads.hasBackModel();
    player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
}

// The entry `name` of wld::chr::s_jumpData, null when there is none.
const chr::JumpData* FindJumpData(const char* name) {
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

}  // namespace

// 0x710053f5a8
s32 PlayerStateManager::updateStick(bool noX, bool noY) {
    SystemCtrl* ctrl = m_Player->m_SystemCtrl;
    ctrl->stickOnPrev = ctrl->stickOn;
    ctrl->stickAnglePrev = ctrl->stickAngle;
    updateStickDir(false);
    Player* player = m_Player;
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (!player->m_DisableMoveStickX && !player->m_DisableMoveStickXSys) {
        x = player->m_SystemCtrl->stickX;
    }
    if (!player->m_DisableMoveStickY && !player->m_DisableMoveStickYSys) {
        y = player->m_SystemCtrl->stickY;
    }
    if (noX) {
        x = 0.0f;
    }
    if (noY) {
        y = 0.0f;
    }
    s32 level = getStickLevel(x, y);
    ctrl = m_Player->m_SystemCtrl;
    if (level == 0) {
        if (ctrl->stopTime > 0.0f) {
            ctrl->stopTime -= m_Player->m_Owner->m_Clock->m_Frames;
            ctrl = m_Player->m_SystemCtrl;
            ctrl->stopTime = ctrl->stopTime <= 0.0f ? 0.0f : ctrl->stopTime;
        }
    } else {
        ctrl->lastStickX = x;
        m_Player->m_SystemCtrl->lastStickY = y;
        m_Player->m_SystemCtrl->stopTime = g_ActionParam.stopTime;
    }
    m_Player->m_SystemCtrl->stickOn = level != 0;
    return level;
}

// 0x710053f29c
void PlayerStateManager::updateMoveLevel() {
    Player* player = m_Player;
    f32 speed = player->m_MoveSpeed;
    s32 move;
    if (speed <= 0.0f) {
        move = 0;
    } else if (speed <= player->getWalkSpeed()) {
        move = 1;
    } else {
        move = speed <= m_Player->getRunSpeed() ? 2 : 3;
    }
    player = m_Player;
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (!player->m_DisableMoveStickX && !player->m_DisableMoveStickXSys) {
        x = player->m_HitOffsetY;
    }
    if (!player->m_DisableMoveStickY && !player->m_DisableMoveStickYSys) {
        y = player->m_HitOffsetZ;
    }
    if (player->m_Koopa2D || player->isPeraType(chr::PERA_BACKGROUND)) {
        y = 0.0f;
    }
    s32 stick = getStickLevel(x, y);
    f32 noStick = m_Player->m_NoStickUpAngle;
    if (noStick > 0.0f) {
        m_Player->m_NoStickUpAngle = stick == 0 ? noStick - sys::time::g_TimeManager->m_Timers[1].m_Rate : 0.0f;
    }
    PlayerStateId next;
    if (move == 1) {
        next = stick > 1 ? STATE_RUN : STATE_WALK;
    } else if (move == 0) {
        next = stick == 0 ? STATE_STAY : (stick == 1 ? STATE_WALK : STATE_RUN);
    } else {
        next = STATE_RUN;
    }
    change(next);
}

// 0x710053de68
void PlayerStateManager::endHammerKaitenImmediate() {
    ResetMotion(m_Player);
    m_Player->m_StateManager->change(STATE_STAY);
}

// 0x710053dd14
void PlayerStateManager::endJabaraJumpImmediate() {
    ResetMotion(m_Player);
    m_Player->m_SystemCtrl->shipModeEnded = true;
    m_Player->m_StateManager->change(STATE_STAY);
}

// 0x710053d5a0
void PlayerStateManager::endJabaraGrabImmediate() {
    Player* player = m_Player;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        const snd::data::DefineData* fade = snd::data::GetDefineData("SND_FADE_BELLOWSMODE_OUT");
        snd::slot::SetVolume("BGM", 1.0f, fade->value.f);
        player = m_Player;
    }
    player->m_SystemCtrl->shipModeEnded = true;
    m_Player->m_StateManager->change(STATE_FALL);
    player = m_Player;
    player->m_JumpData = FindJumpData(player->m_Style->m_JumpDataName);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053d99c
void PlayerStateManager::endPlaneModeImmediate() {
    Player* player = m_Player;
    if (!player->m_LectureMode) {
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        snd::slot::SetVolume("AMB_Master", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        player = m_Player;
    }
    // The plain size of the style again.
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 width = size.get_x() + size.get_x();
    player->setHitSize(math::Vec3(width, player->m_Style->m_HitOffsetY + size.get_y() + size.get_y(), width));
    chr::HitObj* hit = m_Player->m_HitObj;
    hit->offsetY = m_Player->m_Style->m_HitOffsetY;
    size = m_Player->m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->baseSize = size;
    hit->size = size;
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    m_Player->m_SystemCtrl->shipModeEnded = true;
    m_Player->changeAnime("静止", 0.0f, 0, false, false);
    change(STATE_FALL);
}

// 0x710053d784
void PlayerStateManager::endRollModeImmediate() {
    m_Roll.finish(m_Player);
    m_Player->m_StyleFlags &= ~chr::STYLE_SLIT_MODE;
    m_Player->m_StyleFlags &= ~chr::STYLE_SLIT_NARROW;
    Player* player = m_Player;
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
    }
    if (!player->m_DisablePaperModeBgmControl) {
        snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, snd::data::GetDefineData("SND_FADE_PERAMODE_OUT")->value.f);
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
        snd::slot::SetLPFEx("AMB_Master", 0.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
    }
    // TODO: sets the pair of floats at 0xa0 of the object at (g_Wld + 0x30) + 0x228 to (0.018, 0)
    // and moves a non-zero first one to 0x98 (with 0xa4 to 0x9c); that object is not mapped.
    m_Player->m_SystemCtrl->shipModeEnded = true;
    player = m_Player;
    for (u32 i = 0; i < static_cast<u32>(player->m_ModelLoads.m_AnimeNames.size()); i++) {
        std::string& name = player->m_ModelLoads.m_AnimeNames[i];
        if (!name.empty()) {
            name.assign("");
            player->m_ModelLoads.m_Model.get()->destroyAnime(i);
        }
    }
    player->m_ModelLoads.setMotion("通常", true);
    m_Player->changeAnime("静止", 0.0f, 0, false, false);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

// The player's states from AirDown to Stay and the helpers between them (0x7100515fc0-0x710051f88c).

namespace wld {
namespace chr {

// 0x710051b720
HitShape::Part* HitShape::addCylinder(std::string_view name, const collision::shape::AACylinder& cylinder,
                                      u32 group, u32 mask) {
    std::string partName(name);
    // FAKE: HitShape::Part and BoundingShape are one class mapped twice (see col/manager.h).
    std::unique_ptr<fld::col::BoundingShape> shape(new fld::col::BoundingShape());
    shape->m_Enabled = true;
    shape->m_Active = true;
    shape->m_Cylinder = cylinder;
    shape->m_Type = fld::col::BOUNDING_SHAPE_CYLINDER;
    // TODO: m_Kind is the cylinder kind's static object (GOT 0x7100f0bfd8), and the part's other
    // members get the constructor's defaults (0xff at 0x98-0xa7), as in addSphere.
    fld::col::BoundingShape& part = *reinterpret_cast<fld::col::BoundingShape*>(
        parts.emplace_back(reinterpret_cast<Part*>(shape.release())));
    sizeRead = true;
    part.m_Name.assign(partName.c_str());
    part.m_Owner = this;
    dirty = true;
    part.m_Group = group;
    if (part.m_Owner != nullptr) {
        part.m_Owner->dirty = true;
    }
    part.m_Mask = mask;
    return reinterpret_cast<Part*>(&part);
}

}  // namespace chr

namespace fld {
namespace player {

// 0x7100518cc0
void Hammer::reset() {
    m_State = HAMMER_STATE_NONE;
    m_Frame = 0.0f;
    m_PrevFrame = 0.0f;
    m_EndFrame = 0.0f;
    m_HitFrame = 0.0f;
    m_HitKind = -1;
    m_HitOwner.assign("");
    m_HitFlags = 0;
    m_HitNormal = math::Vec3::Zero();
    m_HitPos = math::Vec3::Zero();
    m_HitFrom = math::Vec3::Zero();
    m_HitTo = math::Vec3::Zero();
    m_Silent = false;
    m_SilentStarted = false;
    m_HitStep = 0;
    m_SwingTime = 0.0f;
    m_HitThrough = false;
    m_HitThroughDone = false;
    m_Kept = false;
    // TODO: the unmapped words: 0x10 (0), 0x14 (true), 0x20 (-1.0f), 0x48 (u16 0), 0x90-0xa8
    // (0xa4 = -1), the vectors at 0xb0 and 0xc0, and 0x100.
}

// 0x710051bcc0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Player::endHammer() {
    m_HitShape->findPart("hammer")->enabled = false;
    m_HitShape->findPart("hammer_shake")->enabled = false;
    m_HitShape->findPart("hammer_impact")->enabled = false;
    m_HitShape->findPart("hammer_damage")->enabled = false;
    m_Hammer->m_State = HAMMER_STATE_NONE;
    m_Hammer->m_HitFlags = 0;
    m_Flags->action &= ~0x2u;
    // TODO: 0x710051bd78-0x710051bfdc: SystemCtrl 0x10c cleared; the paper side reset to the
    // model's (Direction::setType 2 with a back model, else 1), Chr 0x8e8/0x8e9 from
    // ModelLoads::hasBackModel/hasNoBackModel, the turn angle 180 or 540 while the style turns
    // (style kinds 4 and 5), the swing's saved stick cleared while positive, and the animation of
    // channel 0 set again (base::Model 0x71003c8950) when one is playing.
}

// 0x7100518f80
void Player::updateHammerDir(f32* angle, bool start) {
    (void)angle;
    (void)start;
    // TODO (1.7 KB): the direction of the swing: from the stick (getMoveStickAngle) when the
    // stick is held and the hammer direction is not locked (m_LockHammerDir/m_HammerDir), else
    // from the camera's angle (math::AngleABf of the view) and the paper side; the result is
    // taken modulo 360 (fmodf) and handed to the Direction.
}

// 0x710051c040
f32 Player::getMoveStickAngle(bool raw) {
    (void)raw;
    // TODO (1.2 KB): the stick vector (SystemCtrl::stickX/stickY) scaled by the stick limit
    // (m_StickLimitDir) with the disabled axes (m_DisableMoveStickX/Y and their Sys forms)
    // zeroed; its angle from the camera (math::AngleABf, fmodf 360).
    return 0.0f;
}

// 0x710051d620
bool Player::checkEdgeGround(math::Vec3* pos) {
    (void)pos;
    // TODO: a segment from ahead of the player (math::MoveDir by the facing angle) down to below
    // its feet, checked against the map (CollisionWorld::checkSegment).
    return false;
}

// 0x710051d870
s32 Player::checkEdge() {
    if (isCountedFall()) {
        return 0;
    }
    math::Vec3 ground;
    if (!checkEdgeGround(&ground)) {
        return 0;
    }
    // TODO: 0x710051d910-0x710051dbb0: the slope of the ground (Vec3::Cross of its edges), two
    // further segment checks to each side, and math::MoveDir along the edge: 1 at an edge, 2
    // while leaving it.
    return 0;
}

// 0x710051dc20
bool Player::isOtotoEdge() {
    s32 edge = checkEdge();
    if (edge == 1) {
        return true;
    }
    return edge == 2 && m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount;
}

// 0x710051b960
// Rolls a hidden item out of the object hit at `pos`: the chance is the current gobj item's
// (100 once its "GF_GOBJ_ITEM_EMISSION_<n>" flag is clear), the item a "gobjitem" thrown from
// `pos`, and the flag set after.
static void EmitGobjItem(const math::Vec3& pos) {
    (void)pos;
    // TODO: 0x710051b9a4-0x710051bcbc: the table at fld::Manager 0x218 (chance, flag, limit),
    // std::uniform_int_distribution over 0-99, the item's entry (0x7100558e7c, not named) and
    // pouch::Switch::setGswf.
}

namespace state {

// 0x7100515fc0
void AirDown::enter(Player* player) {
    (void)player;
    // TODO (0.7 KB): the falling half of the jump: the jump's animation, the landing checks
    // turned on and the speed taken from AirUp.
}

// 0x710051625c
void AirDown::update(Player* player) {
    (void)player;
    // TODO (2 KB): the fall: the stick move in the air (PlayerStateManager::updateAirStick), the
    // height towards the ground, and the change to Fall, Stay or the landing.
}

// 0x7100516ac4
void AirDown::postCollision(Player* player) {
    (void)player;
    // TODO (0.75 KB): the landing: on the ground the state changes to Stay (or Run with the stick
    // held), the landing sound and effect, then PlayerStateManager::postCollisionCommon.
}

// 0x7100516f64
void AirUp::update(Player* player) {
    (void)player;
    // TODO (0.75 KB): the rising half of the jump: the air stick, the jump's height curve and the
    // change to AirDown at its top.
}

// 0x7100517258
void AirUp::postCollision(Player* player) {
    (void)player;
    // TODO (4 KB): the ceiling and object hits of the rising jump; the two lambdas ($_0, $_1)
    // passed as std::function run nothing. The hit's animation name is copied into the model's
    // state (PlayerStateManager's state 0xb8 + 0x50) and SystemCtrl 0x8d4 cleared.
}

// 0x7100518548
void Fall::enter(Player* player) {
    player->m_StatusFlags = (player->m_StatusFlags & ~0x7u) | 0x4;
    // TODO (1 KB): the fall speed from PlayerStateManager (0x710053e708), the ground lookups
    // "BB_HIT_FALL" and "BB_Water" (0x71003dcc1c) above the player for m_FallFromWalk and the
    // HitObj flag 0x17f66, the change to state 8 unless it is locked, and Bowser's 2D fall.
}

// 0x7100518960
void Hammer::enter(Player* player) {
    player->m_Hammer->reset();
    f32 angle = 0.0f;
    player->updateHammerDir(&angle, true);
    // TODO (0.85 KB): the swing's animation by the style, the hammer's shapes enabled and
    // m_Hammer->m_State set to HAMMER_STATE_SWING.
}

// 0x710051964c
void Hammer::update(Player* player) {
    f32 angle = 0.0f;
    player->updateHammerDir(&angle, false);
    // TODO (1.6 KB): the swing's frames, getMoveStickAngle for the turn while it swings, and the
    // change back to Stay once the animation ends (endHammer).
}

// 0x710051c580
void Jump::enter(Player* player) {
    (void)player;
    // TODO (3.4 KB): the jump's start: the jump data of the style (wld::chr::s_jumpData), the
    // jump's speed and height from the stick and the boots, the jump sound and effect, and the
    // spring and the partner's ride cases.
}

// 0x710051dc74
void Ototo::enter(Player* player) {
    (void)player;
    // TODO (0.7 KB): the teeter at an edge: its animation, the edge's ground (checkEdgeGround)
    // and the sound kept in m_Se.
}

// 0x710051df48
void Ototo::update(Player* player) {
    (void)player;
    // TODO (1.5 KB): leaves the state for Run or Stay once the stick moves away from the edge or
    // checkEdge reports none.
}

// 0x710051e690
void Run::enter(Player* player) {
    (void)player;
    // TODO (0.9 KB): the run's animation by the speed, the footstep sound switched on.
}

// 0x710051ea40
void Run::update(Player* player) {
    (void)player;
    // TODO (1.7 KB): the stick move (PlayerStateManager::updateStickMove), the change to Walk,
    // Stay, Ototo (checkEdge) or Jump.
}

// 0x710051f24c
void Stay::enter(Player* player) {
    (void)player;
    // TODO (1.6 KB): the idle animation by the style and the waiting time, the stop wait cleared.
}

// 0x710051f88c
void Stay::update(Player* player) {
    (void)player;
    // TODO (2 KB): the idle: the bellows (PlayerStateManager::m_StickSpin), the change to Walk or
    // Run with the stick, Jump, Hammer and the partner's actions.
}

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053e4dc
void PlayerStateManager::setSwimJumpData(bool swim) {
    Player* player = m_Player;
    if (!swim) {
        player->m_JumpDataOnce = false;
        player->m_JumpData = FindJumpData(player->m_Style->m_JumpDataName);
        return;
    }
    const char* name;
    switch (player->getKoopa2DLevel()) {
    case 0:
        name = "koopa_swim_lv0";
        break;
    case 1:
        name = "koopa_swim_lv1";
        break;
    case 2:
        name = "koopa_swim_lv2";
        break;
    case 3:
        name = "koopa_swim_lv3";
        break;
    default:
        return;
    }
    player->m_JumpData = FindJumpData(name);
    player->m_JumpDataOnce = true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "global/c_collision_scene.h"

namespace wld {
namespace fld {
namespace player {

// What applyEntryMode reads in PouchData::entryMode.
const u8 ENTRY_MODE_PAPER = 1;
const u8 ENTRY_MODE_ROLL = 2;
const u8 ENTRY_MODE_SHIP = 3;
const u8 ENTRY_MODE_YOSHI = 4;

// The kinds of collision the recover position is cast against.
const u64 RECOVER_COLLISION_MASK = 0x0210b6e080110b1d;
// The attribute bits and the kinds (less 0x18) of the floors the player is not put back on.
const u64 RECOVER_UNSAFE_ATTRIBUTES = 0x20011080a00080;
const u64 RECOVER_UNSAFE_KINDS = 0x20000020011;

// Whether `pos` is no place to put the player back: nothing under it within 1.2, too steep a
// floor, an unsafe floor or a map object partners do not stand on. `ground` gets the floor's
// position when it is a good place.
// 0x7100523420
static bool IsBadRecoverPos(const math::Vec3& pos, math::Vec3* ground) {
    CollisionSegment segment(pos + math::Vec3(0.0f, 1.2f, 0.0f), pos + math::Vec3(0.0f, -1.2f, 0.0f));
    CollisionResult result;
    {
        // FIXME: main copies the shared pointer at CollisionMap + 0x20 and calls on it; the faces
        // found come back in a list it frees.
        CollisionWorld* scene = reinterpret_cast<CollisionWorld*>(g_CollisionScene->m_Scene->m_Tree.get());
        u64 filter = 0;
        scene->checkSegmentScene(segment, &result, &filter, nullptr, RECOVER_COLLISION_MASK, 0);
    }
    if (result.m_Object == nullptr || result.m_Normal.get_y() <= g_CollisionParam.m_FloorNormalY) {
        return true;
    }
    // The object hit is named by the name of the character it belongs to.
    std::string name(static_cast<const char*>(result.m_Object));
    chr::Chr* owner = nullptr;
    for (chr::Chr& chr : chr::g_Manager->m_ChrList) {
        if (std::strcmp(chr.m_Name, name.c_str()) == 0) {
            owner = &chr;
            break;
        }
    }
    mobj::Mobj* mobj = owner != nullptr ? chr::DynamicCast<mobj::Mobj>(owner) : nullptr;
    if (mobj != nullptr && mobj->m_Dispos != nullptr && mobj->m_Dispos->noPartyStand) {
        return true;
    }
    u32 kind = static_cast<u8>(result.m_Word28) - 0x18u;
    if ((kind <= 0x29 && ((RECOVER_UNSAFE_KINDS >> kind) & 1) != 0) ||
        (result.m_Attribute & RECOVER_UNSAFE_ATTRIBUTES) != 0) {
        return true;
    }
    if (ground != nullptr) {
        *ground = result.m_Pos;
    }
    return false;
}

// 0x710053014c
void Player::toRollModeImmediate() {
    changeMotion("ロールモード");
    m_StyleFlags |= chr::STYLE_ROLL_MODE;
    if (m_Pera != nullptr) {
        m_Pera->update();
    }
    if (m_DisablePaperModeBgmControl) {
        return;
    }
    snd::g_GogoS->SetMonoPeraEffectParam(0.5f, 0.0f, snd::data::GetDefineData("SND_FADE_PERAMODE_IN")->value.f);
    snd::slot::SetVolume("BGM", 0.7f, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
    f32 lpf = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
    snd::slot::SetLPFEx("AMB_Master", lpf, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
}

// The model faces as its set allows after a change of motion (Chr::onAnimeEvent's, inline in
// applyEntryMode).
static void ApplyPeraType(Player* player) {
    s32 type = (player->m_ModelLoads.m_ModelKind == 1 && player->m_ModelLoads.hasBackModel()) ? chr::PeraType_HaveBackModel
                                                                                  : chr::PeraType_Normal;
    player->m_Direction.setPeraType(type);
    player->m_Direction.m_CheckFront = player->m_ModelLoads.hasBackModel();
    player->m_Direction.m_FrontOnly = player->m_ModelLoads.hasNoBackModel();
}

// 0x710052fc90
void Player::applyEntryMode() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (pouch->entryMode == ENTRY_MODE_PAPER) {
        changeMotion("ペーパーモード");
        m_StyleFlags |= chr::STYLE_SLIT_MODE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        if (!m_DisablePaperModeBgmControl) {
            snd::g_GogoS->SetMonoPeraEffectParam(0.5f, 0.0f,
                                                 snd::data::GetDefineData("SND_FADE_PERAMODE_IN")->value.f);
        }
    }
    bool bye = pouch->entryMode == ENTRY_MODE_ROLL;
    if (bye) {
        toRollModeImmediate();
    }
    if (pouch->entryMode == ENTRY_MODE_SHIP) {
        changeMotion("ボートモード");
        m_StyleFlags |= chr::STYLE_SHIP_MODE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        ApplyPeraType(this);
        // TODO: while the player's handle is valid, notifyEvent with the lambda of vtable
        // 0x7100ef1488 (not identified).
        if (!m_DisablePaperModeBgmControl) {
            snd::slot::SetVolume("BGM", 0.7f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
            f32 lpf = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
            snd::slot::SetLPF("BGM", lpf, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
        }
        bye = true;
    }
    if (pouch->entryMode == ENTRY_MODE_YOSHI) {
        changeMotion("チビヨッシー");
        m_StyleFlags |= chr::STYLE_YOSHI_RIDE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        ApplyPeraType(this);
    }
    // The partner leaves while the player is in a paper mode, and comes back otherwise.
    if (bye) {
        m_PartyByeEvent = as::g_Manager->createNamedContext("updatePartyIsBye", as::ScriptHandle(),
                                                            "void party::updatePartyIsBye()", 0, 0x40, 2);
    } else {
        m_PartyByeEvent = as::g_Manager->createNamedContext("updatePartyIsHello", as::ScriptHandle(),
                                                            "void party::updatePartyIsHello()", 0, 0x40, 2);
    }
    if (isRunning(m_PartyByeEvent)) {
        as::g_Manager->executeContext(m_PartyByeEvent);
    }
    as::g_Manager->executeInherited();
}

// 0x7100530318
void Player::playStampSE() {
    static const char* const s_StampSE[] = {
        "SE_MAR_Badge_PikkyoronA", "SE_MAR_Badge_PikkyoronB", "SE_MAR_Badge_PikkyoronC",
        "SE_MAR_Badge_PikkyoronD", "SE_MAR_Badge_PikkyoronE",
    };
    pouch::PouchData* pouch = pouch::g_PouchData;
    auto isEquipped = [pouch](const char* id) {
        s32 count = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch->equipBadges[i] == id) {
                count++;
            }
        }
        return count != 0;
    };
    std::vector<s32> kinds;
    if (isEquipped("ITEM_BADGE_PIKKYORO_R")) {
        kinds.push_back(0);
    }
    if (isEquipped("ITEM_BADGE_PIKKYORO_Y")) {
        kinds.push_back(1);
    }
    if (isEquipped("ITEM_BADGE_PIKKYORO_B")) {
        kinds.push_back(2);
    }
    if (isEquipped("ITEM_BADGE_PIKKYORO_G")) {
        kinds.push_back(3);
    }
    if (isEquipped("ITEM_BADGE_PIKKYORO_P")) {
        kinds.push_back(4);
    }
    if (kinds.empty()) {
        // FIXME: the last block pushes 1; check whether it runs only for an empty list.
        kinds.push_back(1);
    }
    size_t index = 0;
    if (kinds.size() > 1) {
        std::uniform_int_distribution<s32> dist(0, static_cast<s32>(kinds.size()) - 1);
        index = dist(math::g_RandomEngine);
    }
    std::string name;
    if (static_cast<u32>(kinds[index]) <= 4) {
        name = s_StampSE[kinds[index]];
    }
    if (!name.empty()) {
        playSE(name.c_str(), 1.0f, 0.0f);
    }
}

// 0x7100528038
void Player::updateChildren() {
    if (!m_UpdateEnabled) {
        return;
    }
    // TODO: while the model is a paper one (m_ModelKind 1), every gfx::models::PeraChara of the
    // model's current scene object takes a game flag into its byte 0x936 (clearing 0x938 and
    // setting 0x94e when it changes); the flag's global and the model's lists are not mapped.
    Chr::updateChildren();
}

// 0x7100527c70
void Player::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    m_DispOffsetPos = m_SystemCtrl->dispOffsetPos;
    if (m_DisablePartyAbility) {
        // FIXME: m_Dir takes the word at 0x12f4 first (not mapped).
        applyDir(true, false);
    }
    Chr::updateBefore();
    // TODO: the sub model follows the player: its mode word (0x428) is 2 in the hammer state and
    // 1 otherwise, when it drops its animation of channel 1 (base::Model::destroyAnime); its
    // animation follows the model's (0x7100a86d18, 0x7100a86190); the system flags go to its four
    // models (Chr::applySystemFlag on each); 0x7100a86f38 places it in the slit mode. In the roll
    // mode, while stopped outside the roll's end and no menu or event runs, the roll's turning is
    // worked out again (0x71008e6d64 on m_StateManager->m_Roll); with m_LockHammerDir the
    // direction is the word at 0xf60; the model's joints follow the paper mode (0x2a0-0x3c8).
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100531780
bool Player::isFree() {
    StopWait* stop = m_StopWait;
    if (stop->isStop() || stop->request || m_InDamageEvent || isRunning(m_DamageEvent) ||
        isRunning(m_SystemCtrlEvent) || pouch::g_PouchData->hp <= 0) {
        return false;
    }
    if (IsWinOpening()) {
        return false;
    }
    if (m_Flags->event & (EVENT_PARTY_CHANGE | EVENT_LECTURE_ONLY)) {
        return false;
    }
    // TODO: and bit 1 of the byte at 0xc of fld::g_Manager->m_MaplinkManager is clear (the map
    // link's busy flag; maplink::Manager is not mapped there).
    return true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "wld/base/model.h"

namespace wld {
namespace fld {
namespace player {

extern std::string_view (*const sStateNames[STATE_NUM])();

// 0x710052292c
PlayerHandle Manager::entry() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->side = pouch->requestSide;
    Player* player = new (m_Pool.Alloc()) Player(this);
    player->setupStyle();
    const char* model = pouch->side == pouch::SIDE_KOOPA ? "P_KPA" : "P_MAR";
    if (pouch->side == pouch::SIDE_PEACH) {
        model = "P_PCH";
    }
    player->init("mario", model);
    m_ChrList.push_back(*player);
    // FIXME: m_Param is a std::unique_ptr in main (reset 0x71005231c0).
    PlayerParam* param = new PlayerParam(player);
    PlayerParam* old = m_Param;
    m_Param = param;
    delete old;
    return PlayerHandle(player);
}

// 0x7100521dd4
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::DrawManager::Style* style = dbg::g_DrawManager->m_Style2D.get();
    style->m_Mode = 0;
    style->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    std::list<chr::Chr*> chrs = getChrList();
    std::list<std::list<chr::Chr*>> groups;
    for (chr::Chr* chr : chrs) {
        if (!isDebugDrawRange(chr->m_Position) || !isDebugDrawTarget(chr)) {
            continue;
        }
        bool joined = false;
        for (std::list<chr::Chr*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - chr->m_Position;
            if (d.LengthSquared() <= 1.0f) {
                group.push_back(chr);
                joined = true;
                break;
            }
        }
        if (!joined) {
            std::list<chr::Chr*> group;
            group.push_back(chr);
            groups.push_front(group);
        }
    }
    for (std::list<chr::Chr*>& group : groups) {
        math::Vec3 screen;
        group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(
            &screen, group.front()->m_Position);
        for (chr::Chr* chr : group) {
            Player* player = static_cast<Player*>(chr);
            std::string state;
            if (!player->isOnGround()) {
                state += "Fly";
            }
            if (!player->m_ModelLoads.m_Model->m_Visible) {
                if (!state.empty()) {
                    state += ", ";
                }
                state += "Hide";
            }
            if (!state.empty()) {
                state = " - " + state;
            }
            std::string stateName = "State[";
            s32 id = player->getStateId();
            if (id >= 0) {
                stateName += std::string(sStateNames[id]());
            }
            stateName += "]";
            std::string text = std::string(player->m_Name) + "  [" + player->getId() + "]" + state + "- " + stateName;
            (void)text;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "gfx/lct/locator.h"
#include "wld/fld/col/manager.h"

namespace wld {
namespace fld {
namespace player {

// Slot 34: the footstep sound the model's sound signal asked for this frame (as the base's).
// 0x7100536170
void Player::updateModelSrt() {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_FootstepEvent' in 'snd::SoundSignal').
}

// Slot 35: the base's footstep effect; in Bowser's 2D stages, out of the water, the effect is
// placed at the effect locator (or the model) without the base's turns.
// 0x7100536334
void Player::updateModelAnime() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ModelName').
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "math/angle.h"
#include "wld/res/manager.h"

namespace wld {
namespace fld {
namespace player {

// 0x710052373c
Player::Player(Manager* manager) : chr::Chr(reinterpret_cast<chr::Owner*>(manager), nullptr) {
    // TODO: the members' first values (0xf20-0x1348): the flags at 0xf27-0xf64 cleared, the two
    // script resource handles and the event handles empty, m_GameOverFunc
    // "void player_gameover()", the scales at 0x1144 and 0x1168 at 1.0, the deques of the
    // run and position histories; the shared chr::KeyField made on first use (its pointer at
    // 0x7100f0db48).
    m_StateManager = new PlayerStateManager(this);
    m_Style = new PlayerStyle();
    m_SystemCtrl = new SystemCtrl();
    m_SystemCtrl->fallLimitY = __builtin_inff();
    // TODO: the 8-byte object at 0x1010 ({0.15, 0.75}) is not mapped.
    m_Flags = new Flags();
    m_Hammer = new Hammer();
    m_Hammer->reset();
    m_StopWait = new StopWait();
    // TODO: the rest of the function (0x1a0-0x6f8): the blink, the damage handles, the sub model
    // and the state's starting values.
}

// 0x7100523e34
Player::~Player() {
    if (m_ScriptRes.get() != nullptr) {
        res::g_ResManager->release(m_ScriptRes);
    }
    if (m_PartyScriptRes.get() != nullptr) {
        res::g_ResManager->release(m_PartyScriptRes);
    }
    // TODO: the owned objects are freed in reverse order (the sub model's four model loads, the
    // position and run histories, m_GameOverFunc, the damage event's context, m_StopWait,
    // m_Hammer, m_Flags, the object at 0x1010, m_SystemCtrl, m_Style and m_StateManager); most
    // of it follows from the members' types once they are mapped.
    delete m_StopWait;
    delete m_Hammer;
    delete m_Flags;
    delete m_SystemCtrl;
    delete m_Style;
    delete m_StateManager;
}

// 0x71005246b8
void Player::setupStyle() {
    if (m_UpdateEnabled) {
        return;
    }
    u8 side = pouch::g_PouchData->side;
    if (side == pouch::SIDE_KOOPA) {
        *m_Style = *FindPlayerData("Koopa");
        // Bowser's breath: two boxes, both off until the breath state turns them on.
        chr::HitShape::Box box;
        box.halfSize = math::Vec3(12.5f, 6.5f, 3.0f);
        box.rows[0] = math::Vec3(1.0f, 0.0f, 0.0f);
        box.rows[1] = math::Vec3(0.0f, 1.0f, 0.0f);
        box.rows[2] = math::Vec3(0.0f, 0.0f, 1.0f);
        box.offset = math::Vec3::Zero();
        m_HitShape->addBox("breath_hit", box, 0x10000, 0x411a);
        m_HitShape->findPart("breath_hit")->reaction = 0;
        m_HitShape->findPart("breath_hit")->enabled = false;
        m_HitShape->addBox("breath_hit_nemoto", box, 0x10000, 0x411a);
        m_HitShape->findPart("breath_hit_nemoto")->reaction = 0;
        m_HitShape->findPart("breath_hit_nemoto")->enabled = false;
    } else if (side == pouch::SIDE_PEACH) {
        *m_Style = *FindPlayerData("Peach");
    } else {
        *m_Style = *FindPlayerData("NormalMario");
    }
    m_JumpData = FindJumpData(m_Style->m_JumpDataName);
    delete m_GroundInfo;
    m_GroundInfo = nullptr;
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    setupHitObj();
    m_HitObjMode = 0;
    m_StateManager->change(STATE_IDLE);
    m_UpdateEnabled = true;
}

// 0x710052e66c
math::Vec3 Player::getRecoverPos() {
    math::Vec3 push = math::Vec3::Zero();
    s32 count = 0;
    // Sixteen directions around the recover position: the free ones whose ground is good push
    // the position away from the walls.
    for (u32 i = 0; i < 16; i++) {
        f32 angle = static_cast<f32>(i) * 0.0625f * 360.0f * (math::PI / 180.0f);
        f32 s = std::sin(angle);
        f32 c = std::cos(angle);
        math::Vec3 offset(c * 0.0f - s * 1.3f, 0.0f, s * 0.0f + c * 1.3f);
        math::Vec3 start = m_RecoverPos + math::Vec3(0.0f, 1.5f, 0.0f);
        CollisionSegment segment(start, start + offset);
        CollisionResult result;
        if (g_CollisionScene->checkSegment(&result, segment, nullptr, getCollisionMask())) {
            continue;
        }
        math::Vec3 end = m_RecoverPos + offset;
        math::Vec3 groundPos;
        if (!IsBadRecoverPos(end, &groundPos) &&
            !IsBadRecoverPos(end + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
            !IsBadRecoverPos(end + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
            !IsBadRecoverPos(end + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
            !IsBadRecoverPos(end + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
            count++;
            push += offset;
        }
    }
    if (count > 0) {
        push *= 1.0f / static_cast<f32>(count);
        push = push.XZ();
        if (push.LengthSquared() > 1.0f) {
            push.Normalize();
        }
        math::Vec3 offset = push * 1.3f;
        math::Vec3 start = m_RecoverPos + math::Vec3(0.0f, 1.5f, 0.0f);
        CollisionSegment segment(start, start + offset);
        CollisionResult result;
        if (!g_CollisionScene->checkSegment(&result, segment, nullptr, getCollisionMask())) {
            math::Vec3 end = m_RecoverPos + offset;
            math::Vec3 groundPos;
            if (!IsBadRecoverPos(end, &groundPos) &&
                !IsBadRecoverPos(end + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(end + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(end + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
                !IsBadRecoverPos(end + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
                return groundPos;
            }
        }
    }
    return m_RecoverPos;
}

// 0x710052824c
void Player::updateMove() {
    // TODO (1.8 KB): Chr::updateMove, then the breath boxes of Bowser ("breath_hit",
    // "breath_hit_nemoto") placed by the direction (Direction::isLeft, math::AngleABf,
    // intplGetValue and Mtx43::MakeRotation) and by the level of the 2D stage
    // (getKoopa2DLevel), and the "access_hit" part in front of the player.
    Chr::updateMove();
}

// 0x710052ec20
void Player::init(const char* id, const char* model) {
    // TODO (4.2 KB): the model from data::FindModelPlayer(model) set up in m_ModelLoads (with
    // "_Back" and "_Dot" variants, and Yoshi's "YOSB"/"YOSB_Back" for the sub model), the
    // direction's paper type, the badge colour (chr::color::SetBadgeColor,
    // "ITEM_BADGE_SUPER_EMBLEM_GOLD"), the map's light colour ("/data/map/%s/MapParam.elf",
    // "globalLightColor"), chr::SetupAfterReflection, the scripts below, the hit shapes
    // (refreshHitShape), the sound actor "player" and the labels: "SE_MAR_LND", "SE_MAR_Jump",
    // "SE_MAR_In", "SE_MAR_Out", "SE_MAR_Loop", "SE_MAR_Hammer_Hit", "MAR_FLD_Walk",
    // "Eff_MAR_FLD_Landing", "Eff_MAR_FLD_Ingress_In/Out/Loop/LoopStop",
    // "Eff_MAR_FLD_Hummer_Smoke", "Eff_MAR_FLD_Hummer_Wall".
    std::strncpy(m_Name, id, sizeof(m_Name) - 1);
    (void)model;
    m_ScriptRes = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/player/player_default.bin");
    m_PartyScriptRes = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/party/party_api.bin");
}

// 0x7100524b9c
void Player::updateVisibility() {
    // TODO (12.5 KB, too large for this pass): the frame's input and the actions it starts. What
    // is drafted: the key mask while the game is paused, the keys (PlayerKey::update), the stop
    // requests (0x7100543128 on m_StopWait), the menu (isEnableMenu), the damage
    // (damage, 0x7100532edc) and the state machine's update.
    if (pouch::g_PouchData == nullptr) {
        return;
    }
    getKey().update(this);
    // The collision kinds the edge probes test (set up by the part not drafted).
    u64 mask = 0;
    // Probes for an edge in front of the player, facing `dirVec.x` (radians): straight ahead, and
    // with `sides` also turned by MoveWork::edgeSideAngle either way. Each probe casts a segment
    // from the player's chest outwards, then two down from its near and far ends; an edge is
    // where the ground drops by more than MoveWork::edgeDropHeight (or is missing), unless a
    // wall is hit first. The angle of the probe that found it is written back. Returns 0 for
    // none, 1 for an edge, 2 for an edge when `stopAtNear` is set.
    // FIXME: the mangled name takes a math::Vec3&, of which only x is read and written.
    // 0x7100539a08
    auto probeEdge = [this, &mask](math::Vec3& dirVec, bool stopAtNear, bool sides) -> s32 {
        f32 dir = dirVec.get_x();
        s32 probes = sides ? 3 : 1;
        bool found = false;
        bool noEdge = false;
        bool ignore = false;
        for (s32 i = 0;; i++) {
            math::Vec3 eye(m_Position.get_x() + 0.0f, m_Position.get_y() + 1.2f, m_Position.get_z() + 0.0f);
            s32 probe = probes - 1 - i;
            math::Vec3 out = math::Vec3Static::Zero();
            f32 angle;
            f32 offset;
            if (probe == 0) {
                math::MoveDir(out, g_MoveWork.edgeFrontNear, dir);
                offset = g_MoveWork.edgeFrontOffset;
                angle = dir;
            } else {
                angle = probe == 1 ? dir + g_MoveWork.edgeSideAngle
                                   : probe == 2 ? dir - g_MoveWork.edgeSideAngle : dir;
                math::MoveDir(out, g_MoveWork.edgeSideNear, angle);
                offset = g_MoveWork.edgeSideOffset;
            }
            math::MoveDir(eye, offset, dir);
            // The segment outwards: a wall stops the probe.
            CollisionResult wall;
            bool hitWall = g_CollisionScene->checkSegment(&wall, CollisionSegment(eye, eye + out), nullptr, mask);
            if (hitWall) {
                noEdge |= ((wall.m_Attribute >> 44) & 1) != 0;
                ignore |= ((wall.m_Attribute >> 47) & 1) != 0;
            }
            bool skip = g_MoveWork.collideSilhouette || ignore;
            for (s32 pass = 0; pass < 2; pass++) {
                bool nearEnd = pass == 0;
                f32 length = probe == 0 ? (nearEnd ? g_MoveWork.edgeFrontNear : g_MoveWork.edgeFrontFar)
                                        : (nearEnd ? g_MoveWork.edgeSideNear : g_MoveWork.edgeSideFar);
                math::Vec3 step = math::Vec3Static::Zero();
                math::MoveDir(step, length, angle);
                math::Vec3 start = eye + step;
                math::Vec3 end = start + math::Vec3(-0.0f, -100.0f, -0.0f);
                CollisionResult floor;
                bool edge;
                if (!g_CollisionScene->checkSegment(&floor, CollisionSegment(start, end), nullptr, mask)) {
                    edge = 0.0f < g_MoveWork.edgeDropHeight;
                } else if (static_cast<s32>(floor.m_Attribute) < 0 && floor.m_Word28 == 99) {
                    // A floor marked as an edge.
                    edge = true;
                } else {
                    edge = g_MoveWork.edgeDropHeight < start.get_y() - floor.m_Pos.get_y();
                }
                if (!skip && (noEdge || (!hitWall && edge))) {
                    if (!nearEnd) {
                        g_MoveWork.edgeWait = static_cast<s32>(1.0f / g_MoveWork.edgeWaitRate + 1.0f);
                    }
                    dirVec.set_x(angle);
                    found = true;
                }
                // TODO: with collision::dbg::g_DebugFlag's 0x2d0 the probes are drawn (the draw
                // manager at 0x7100f0c3f0: green for an edge, red for a wall).
            }
            if (i + 1 == probes) {
                return found && stopAtNear ? 2 : static_cast<s32>(found);
            }
        }
    };
    (void)probeEdge;
}

// 0x7100528984
void Player::updateHit() {
    // TODO (9.6 KB, too large for this pass): Chr::updateHit, the hits of Bowser's 2D stages
    // (updateKoopa2DHit, while m_Koopa2D and the stage's switch), the recover position kept on
    // good ground (IsBadRecoverPos over five points, getRecoverPos) and the party's and map
    // objects' reactions.
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_Koopa2D) {
        updateKoopa2DHit();
    }
    Chr::updateHit();
}

// 0x710052af00
void Player::updateKoopa2DHit() {
    // TODO (13.9 KB, too large for this pass): the hits of Bowser's 2D stages: the blocks hit
    // from below and stamped from above, the coins, the enemies, by the stage's level
    // (getKoopa2DLevel); the shapes are found by name (HitShape::findPart) and tested with
    // collision segments.
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "wld/cam/manager.h"

namespace wld {
namespace fld {
namespace player {

// The offset Bowser's landing smoke is started at.
static inline const math::Vec3& LandingSmokeOffset() {
    static const math::Vec3 s_Offset = math::Vec3::Zero();
    return s_Offset;
}

// Bowser's big landing shakes the screen for six frames (the camera's first channel).
static inline void ShakeLanding() {
    gfx::cam::Shake::Channel& shake = cam::GetCamera()->m_Shake->m_Channels[0];
    shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
    shake.m_Count = 6.0f;
    shake.m_Frames = 6.0f;
    shake.m_Width = 0.1f;
    shake.m_Height = 0.1f;
}

// Slot 36: the base's landing sound and effect (with the spin jump's splash on water); Bowser's
// landing sound, and in his 2D stages his landing by its level: its sound and smoke, and from
// level 2 on the screen shakes. Not on the water of the 2D stages.
// 0x710053669c
void Player::updateDispModel(bool on) {
    if (!m_Koopa2D) {
        if (m_LandingSE && m_SurfaceFound && isState(STATE_HIP_ATTACK) &&
            (m_StatusFlags & chr::STATUS_FALL) != 0) {
            const char* label = nullptr;
            if (m_SurfaceMaterial == chr::SURFACE_WATER_SORP) {
                label = "SE_MAR_KururinJump_Landing_WaterSoap";
            } else if (m_SurfaceMaterial == chr::SURFACE_WATER) {
                label = "SE_MAR_KururinJump_Landing_Water";
            }
            if (label != nullptr) {
                playSE(label, 1.0f, 0.0f);
            }
        }
        Chr::updateDispModel(on);
    }
    if (pouch::g_PouchData->side != pouch::SIDE_KOOPA) {
        return;
    }
    if (m_Koopa2D) {
        math::Vec3 pos = m_Position;
        if (!fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty()) {
            return;
        }
    }
    StopWait* stop = m_StopWait;
    bool stopped = (stop->stopped && !stop->restarting) ? true : stop->request;
    if (m_Koopa2D) {
        if (!stopped && m_FallStartY - m_Position.get_y() < 4.8f) {
            return;
        }
        switch (getKoopa2DLevel()) {
        case 0:
            playSE("SE_KPA_Landing_Small", 1.0f, 0.0f);
            entryEffect("Eff_chKPA_FLD_Landing_Smoke_Lv0", LandingSmokeOffset());
            break;
        case 1:
            playSE("SE_KPA_Landing", 1.0f, 0.0f);
            entryEffect("Eff_chKPA_FLD_Landing_Smoke_Lv1", LandingSmokeOffset());
            break;
        case 2:
            playSE("SE_KPA_Landing_Large1", 1.0f, 0.0f);
            entryEffect("Eff_chKPA_FLD_Landing_Smoke_Lv2", LandingSmokeOffset());
            ShakeLanding();
            break;
        case 3:
            playSE("SE_KPA_Landing_Large2", 1.0f, 0.0f);
            entryEffect("Eff_chKPA_FLD_Landing_Smoke_Lv3", LandingSmokeOffset());
            ShakeLanding();
            break;
        default:
            break;
        }
        if (m_Koopa2D) {
            return;
        }
    }
    // Bowser off the 2D stages: the base's landing again with his landing sound and no effect.
    bool landingSE = m_LandingSE;
    bool landingEffect = m_LandingEffect;
    m_LandingSE = true;
    m_LandingEffect = false;
    std::strcpy(m_LandingSELabel, "SE_KPA_LND");
    Chr::updateDispModel(on);
    m_LandingSE = landingSE;
    m_LandingEffect = landingEffect;
    m_LandingSELabel[0] = '\0';
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// Sizes the collision object and the character from the style in use (SetStyleSize without
// taking a style).
// FAKE: always_inline; main has each copy whole.
__attribute__((always_inline)) static inline void ApplyStyleSize(Player* player) {
    chr::HitObj* hit = player->m_HitObj;
    f32 width = player->m_Style->m_HitSize.get_x() * 2.0f;
    f32 height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
    player->m_HitWidth = width;
    player->m_HitDepth = width;
    player->m_RenderWidth = width;
    player->m_RenderDepth = width;
    player->m_HitHeight = height;
    player->m_RenderHeight = height;
    player->setHitSize(math::Vec3(width, height, width));
    hit->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    hit->baseSize = size;
    hit->size = size;
}

// The scale the background takes the player back from.
static inline const math::Vec3& PlainScale() {
    static const math::Vec3 s_Scale = math::Vec3Static::One();
    return s_Scale;
}

// Slot 75: the paper mode changed to `event` (chr::STYLE_MODE_*-like numbers: 0 plain, 1 duct,
// 2 background, 3 slit, 4 roll, 5 ship, 6 Yoshi, 7 barrel, 8 dot). Takes the mode's style and jump,
// sizes the player for it, and records the pouch's entry mode.
// 0x7100536ec0
void Player::onAnimeEvent(s32 event) {
    switch (event) {
    case 0: {
        // The base's: turns as the model set allows.
        m_Direction.setPeraType(m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel() ? 2 : 1);
        m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
        m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
        m_Direction.m_Flags = (m_Direction.m_Flags & ~chr::DIRECTION_KEEP_SIDE) | chr::DIRECTION_RESET_PERA;
        if (m_Pera->m_Type == chr::PERA_BACKGROUND) {
            m_Scale = PlainScale();
        }
        if (m_Pera->m_Type != chr::PERA_BACKGROUND) {
            m_Direction.m_Flags &= ~chr::DIRECTION_RESET_PERA;
        }
        u8 side = pouch::g_PouchData->side;
        if (side == pouch::SIDE_KOOPA) {
            *m_Style = *FindPlayerData("Koopa");
        } else if (side == pouch::SIDE_PEACH) {
            *m_Style = *FindPlayerData("Peach");
        } else {
            *m_Style = *FindPlayerData("NormalMario");
        }
        m_JumpData = FindJumpData(m_Style->m_JumpDataName);
        // Back from the background, the slit, the roll or the ship.
        if (static_cast<u32>(m_Pera->m_Type - chr::PERA_BACKGROUND) < 4) {
            ApplyStyleSize(this);
            m_HitObj->slitMode = false;
            m_HitObj->rollMode = false;
            m_HitObj->shipMode = false;
            std::strcpy(m_LandingSELabel, "SE_MAR_LND");
            std::strcpy(m_JumpSELabel, "SE_MAR_Jump");
        }
        pouch::g_PouchData->entryMode = 0;
        break;
    }
    case 1:
        *m_Style = *FindPlayerData("DuctMario");
        m_JumpData = FindJumpData(m_Style->m_JumpDataName);
        break;
    case 2:
        *m_Style = *FindPlayerData("MarioBackGround");
        m_Scale = PlainScale() * 0.6f;
        ApplyStyleSize(this);
        break;
    case 3:
        *m_Style = *FindPlayerData("MarioSlitMode");
        m_Direction.setPeraType(9);
        ApplyStyleSize(this);
        m_HitObj->slitMode = true;
        m_HitObj->rollMode = false;
        pouch::g_PouchData->entryMode = 1;
        break;
    case 4:
        *m_Style = *FindPlayerData("MarioRollMode");
        m_JumpData = FindJumpData(m_Style->m_JumpDataName);
        m_Direction.setPeraType(0);
        ApplyStyleSize(this);
        m_HitObj->slitMode = false;
        m_HitObj->rollMode = true;
        pouch::g_PouchData->entryMode = 2;
        std::strcpy(m_LandingSELabel, "SE_MAR_Roll_LND");
        std::strcpy(m_JumpSELabel, "SE_MAR_Roll_Jump");
        break;
    case 5:
        *m_Style = *FindPlayerData("MarioShipMode");
        ApplyStyleSize(this);
        m_HitObj->shipMode = true;
        pouch::g_PouchData->entryMode = 3;
        break;
    case 6:
        *m_Style = *FindPlayerData("MarioYoshiRide");
        m_JumpData = FindJumpData(m_Style->m_JumpDataName);
        pouch::g_PouchData->entryMode = 4;
        break;
    case 7:
        *m_Style = *FindPlayerData("MarioBarrelLift");
        break;
    case 8:
        *m_Style = *FindPlayerData("DotMario");
        m_JumpData = FindJumpData(m_Style->m_JumpDataName);
        m_Direction.setPeraType(0xb);
        changeMotion("ドットモード");  // inline in main
        break;
    default:
        break;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053a510
gfx::lct::Locator* FindLocator(chr::Chr* chr, const char* name) {
    gfx::lct::Manager* locators = chr->m_ModelLoads.m_Model->getCurrentObj()->m_Locators;
    s32 bone = locators->findBoneIndex(name);
    if (bone == -1) {
        return nullptr;
    }
    if (gfx::lct::Locator* locator = locators->findLocator(bone)) {
        return locator;
    }
    return locators->add(bone);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053db68
void PlayerStateManager::endShipModeImmediate() {
    Player* player = m_Player;
    if (!player->m_DisablePaperModeBgmControl) {
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        player = m_Player;
    }
    if (player->m_ModelLoads.m_MotionSource != nullptr && player->m_ModelLoads.m_MotionName != "通常") {
        player->m_ModelLoads.m_MotionName.assign("通常");
        player->m_ModelLoads.reload();
        player = m_Player;
    }
    player->m_StyleFlags &= ~chr::STYLE_SHIP_MODE;
    player = m_Player;
    if (player->m_Pera != nullptr) {
        player->m_Pera->update();
        player = m_Player;
    }
    chr::ModelLoads& loads = player->m_ModelLoads;
    player->m_Direction.setPeraType(player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel() ? 2 : 1);
    player->m_Direction.m_CheckFront = loads.hasBackModel();
    player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
    m_Player->m_SystemCtrl->shipModeEnded = true;
    change(STATE_FALL);
}

// 0x7100542f34
bool StopWait::restart(Player* player, std::string_view name, bool returnStatus) {
    (void)returnStatus;
    for (StopRestart& entry : restarts) {
        if (std::string_view(entry.name) == name) {
            entry.restart = true;
            entry.mode = 0;
        }
    }
    if (std::string_view(this->name) != name || !((stopped && !restarting) || request)) {
        return false;
    }
    sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_STOP;
    // TODO: the talk fade of snd::g_Manager (three {value, target, step} channels from 0x260 and
    // their switch at 0x25c; not mapped) goes back to 1 over SND_FADE_TALKING's milliseconds:
    // target 1 each, step (1 - value) / (ms / 16.666666), or value 1 and step 0 when it is 0.
    (void)snd::data::GetDefineData("SND_FADE_TALKING");
    request = false;
    restarting = true;
    if (player != nullptr) {
        player->m_SystemCtrl->type = SYSTEM_CTRL_NONE;
    }
    if (!nextNoWaitAccess) {
        g_Manager->m_Param->m_ShellTime = g_MoveWork.shellTime;
    }
    nextNoWaitAccess = false;
    return true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

// The table the field's octant arctangent scales by (0x7100d18094).
extern "C" const f32 g_AtanOctantTable[];

namespace wld {
namespace fld {
namespace player {

// The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field
// uses (inline wherever the stick is read; wld::base has the same).
static inline f32 StickAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax <= az) {
        if (z == 0.0f) {
            return 0.0f;
        }
        f32 angle = (ax / az) * 45.0f;
        f32 t = angle + angle;
        s32 index = t < 0.0f ? -static_cast<s32>(0.5f - t) : static_cast<s32>(t + 0.5f);
        angle *= g_AtanOctantTable[index];
        if (z < 0.0f) {
            return x >= 0.0f ? angle : 360.0f - angle;
        }
        return x < 0.0f ? angle + 180.0f : 180.0f - angle;
    }
    f32 angle = (az / ax) * 45.0f;
    f32 t = angle + angle;
    s32 index = t < 0.0f ? -static_cast<s32>(0.5f - t) : static_cast<s32>(t + 0.5f);
    angle *= g_AtanOctantTable[index];
    if (x >= 0.0f) {
        return z < 0.0f ? 90.0f - angle : angle + 90.0f;
    }
    return z < 0.0f ? angle + 270.0f : 270.0f - angle;
}

// `angle` brought into [0, 360).
static inline f32 WrapAngle(f32 angle) {
    return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

// 0x710053ccc0
s32 PlayerStateManager::getStickLevel(f32 x, f32 y) {
    const StickParam* param = m_Player->m_StickParam;
    f32 length = std::sqrt(y * y + x * x + 0.0f);
    s32 level;
    bool none;
    if (length >= param->runLevel) {
        if (pouch::g_PouchData->isSlowGo() || m_Player->getWalkSpeed() > m_Player->getRunSpeed()) {
            level = 1;
        } else {
            level = 2;
        }
        none = false;
    } else if (length >= param->walkLevel) {
        none = false;
        level = 1;
    } else {
        level = 0;
        none = true;
    }
    if (m_Player->m_NoStickUpAngle <= 0.0f) {
        return level;
    }
    // The stick held within 30 degrees of straight up does not move the player.
    f32 angle = WrapAngle(StickAngle(x, y));
    f32 up = 180.0f;
    if (std::fabs(180.0f - angle) >= 180.0f) {
        up = angle <= 180.0f ? -180.0f : 540.0f;
    }
    if (none || std::fabs(up - angle) < 30.0f) {
        level = 0;
    }
    return level;
}

// 0x710053e274
f32 StickSpin::update(f32 x, f32 y) {
    if (std::sqrt(x * x + y * y) <= 0.5f) {
        active = false;
    } else {
        f32 now = StickAngle(x, y);
        if (!active) {
            angle = now;
            active = true;
        } else {
            frames += 1.0f;
            f32 prev = WrapAngle(angle);
            f32 cur = WrapAngle(now);
            if (std::fabs(cur - prev) >= 180.0f) {
                cur += prev <= cur ? -360.0f : 360.0f;
            }
            if (std::fabs(cur - prev) <= 30.0f) {
                if (frames > 5.0f) {
                    done = true;
                }
                return turned / 360.0f;
            }
            angle = now;
            turned = std::fabs(cur - prev) + turned;
        }
    }
    done = false;
    frames = 0.0f;
    return turned / 360.0f;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100530a48
void Player::playHammerHitEffect(const math::Mtx43& mtx, bool alt) {
    std::string model = chr::FindModelName(std::string(m_SystemCtrl->hammerHitModel));
    if (m_HammerSE) {
        math::Vec3 pos = mtx.get_axis_w();
        snd::VoiceHandle voice = playMaterialSE(m_HammerSELabel, model.c_str(), m_SystemCtrl->hammerHitAttribute,
                                                false, 1.0f, 0.0f);
        PlayAttackFxSE(voice.isValid(), pos);
    }
    if (!m_HammerEffect) {
        return;
    }
    std::string label(alt ? m_HammerHitEffectLabel2 : m_HammerHitEffectLabel);
    if (m_Pera->m_Type == chr::PERA_BACKGROUND) {
        label.append("_BG");
    }
    math::Vec3 pos = mtx.get_axis_w();
    const char* attr = fld::g_Manager->m_ColManager->findAttribute(pos);
    playMaterialEffect(label.c_str(), model.c_str(), m_SystemCtrl->hammerHitAttribute, &mtx, attr, nullptr, false);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053dfb0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void PlayerStateManager::updateAirStick() {
    // With the bellows the stick's turns count in the air (the spring jump).
    if (pouch::g_PouchData->getBootsLv() == 3) {
        // FIXME: the words at 0xfcc and 0xfd0 are read as the stick's x and y here; the header
        // names them the hit offsets (getHitOffsetY, getHitOffsetZ).
        m_StickSpin.update(m_Player->m_HitOffsetY, m_Player->m_HitOffsetZ);
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053971c
void Player::updatePosHistory(f32 speed, const math::Vec3& move) {
    // The move of one frame.
    math::Vec3 step = move;
    if (speed > 0.01f) {
        step = move * (1.0f / speed);
    }
    f32 inertia = collision::dbg::g_DebugFlag.m_SlideInertia;
    if (inertia >= 1.0f) {
        m_SlideVecPrev = step.XZ();
    } else {
        // The slide keeps `inertia` of itself and takes at least the rest of the step.
        math::Vec3 dir = step.XZ();
        f32 length = dir.Length();
        dir.Normalize();
        f32 add = (inertia / (1.0f - inertia)) * length;
        f32 rest = length / (1.0f - inertia) - m_SlideVec.Length();
        if (add <= rest) {
            add = rest;
        }
        math::Vec3 slide = m_SlideVecPrev + dir * add;
        slide = slide - slide * inertia;
        if (slide.Length() > getRunSpeed()) {
            math::Vec3 unit = slide;
            unit.Normalize();
            slide = unit * getRunSpeed();
        }
        m_SlideVecPrev = slide;
    }
    m_SlideVec = step.XZ();
    for (s32 i = static_cast<s32>(speed); i > 0; i--) {
        m_MoveHistory.push_back(step.XZ());
    }
    while (m_MoveHistory.size() > static_cast<u64>(collision::dbg::g_DebugFlag.m_MoveHistoryMax)) {
        m_MoveHistory.pop_front();
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100534d7c
void Player::startWaterFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    // Not while a damage event or another fall runs.
    if (m_InDamageEvent || isRunning(m_DamageEvent) || isRunning(m_SystemCtrlEvent)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::water::callback_func").c_str(), 0, 0x10, 2);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

// 0x71005350f8
void Player::startAbyssFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::abyss::callback_func").c_str(), 0, 0x10, 2);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

// 0x71005353fc
void Player::startLavaFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::lava::callback_func").c_str(), 0, 0x10, 2);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053e708
void PlayerStateManager::updateJumpData() {
    Player* player = m_Player;
    if (player->m_Koopa2D) {
        // Bowser swims when the water reaches up his body (or seven tenths of it).
        f32 height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
        math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
        bool swim = !fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty();
        if (!swim && player->m_Koopa2D) {
            height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
            pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
            swim = !fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty();
        }
        if (swim) {
            setSwimJumpData(true);
        }
    }
    player = m_Player;
    if (IsMoonGravity()) {
        if (player->m_JumpData == FindJumpData("mario")) {
            player = m_Player;
            player->m_JumpData = FindJumpData("mario_moon");
            player->m_JumpDataOnce = true;
        }
        if (m_Player->m_JumpData == FindJumpData("mario_rollmode")) {
            player = m_Player;
            player->m_JumpData = FindJumpData("mario_moon_rollmode");
            player->m_JumpDataOnce = true;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// `length` along the camera's side (`front` false) or its depth (`front` true), on the ground.
static inline math::Vec3 CameraAxis(Player* player, bool front, f32 length) {
    f32 angle = player->m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 s = std::sin(angle);
    f32 c = std::cos(angle);
    if (front) {
        return math::Vec3(c * 0.0f - s * length, 0.0f, s * 0.0f + c * length);
    }
    return math::Vec3(c * length - s * 0.0f, 0.0f, s * length + c * 0.0f);
}

// Whether a segment from `from` to `to` hits the map (skipping what `mask` leaves out).
static inline bool HitsMap(const math::Vec3& from, const math::Vec3& to, u64 mask) {
    CollisionResult result;
    return g_CollisionScene->checkSegment(&result, CollisionSegment(from, to), nullptr, mask);
}

// 0x71005400ec
bool PlayerStateManager::canEndSlitMode() {
    Player* player = m_Player;
    if (player->m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    // Walls on both sides along the camera, or on both sides across it, keep the slit mode.
    math::Vec3 center = player->m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
    math::Vec3 side = CameraAxis(player, false, 1.2f);
    math::Vec3 front = CameraAxis(m_Player, true, 1.2f);
    u64 mask = m_Player->getCollisionMask() & ~0x000c000000000300ull;
    bool right = HitsMap(center, center + side, mask);
    bool left = HitsMap(center, center - side, mask);
    bool ahead = HitsMap(center, center + front, mask);
    bool behind = HitsMap(center, center - front, mask);
    return !((right && left) || (ahead && behind));
}

// 0x710054042c
bool PlayerStateManager::canEndRollMode() {
    Player* player = m_Player;
    if (player->m_MinigameRollMode || player->m_Pera->m_Type != chr::PERA_ROLL) {
        return false;
    }
    // As canEndSlitMode two units up, and the room above the head.
    math::Vec3 center = player->m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
    math::Vec3 side = CameraAxis(player, false, 1.2f);
    math::Vec3 front = CameraAxis(m_Player, true, 1.2f);
    math::Vec3 foot = m_Player->m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
    u64 mask = m_Player->getCollisionMask() & ~0x0008000000000200ull;
    bool right = HitsMap(center, center + side, mask);
    bool left = HitsMap(center, center - side, mask);
    bool ahead = HitsMap(center, center + front, mask);
    bool behind = HitsMap(center, center - front, mask);
    bool above = HitsMap(foot, foot + math::Vec3(0.0f, 3.0f, 0.0f), mask);
    return !((right && left) || (ahead && behind) || above);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100538c34
bool Player::isSlitNarrowArea() {
    // Walls on both sides along the camera, in front of the player and behind, two units up; or
    // the player is already in a gap.
    math::Vec3 base = m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
    math::Vec3 side = CameraAxis(this, false, 1.2f);
    math::Vec3 front = CameraAxis(this, true, 1.2f);
    math::Vec3 ahead = base + front;
    math::Vec3 behind = base - front;
    bool aheadRight = HitsMap(ahead, ahead + side, getCollisionMask());
    bool aheadLeft = HitsMap(ahead, ahead - side, getCollisionMask());
    bool behindRight = HitsMap(behind, behind + side, getCollisionMask());
    bool behindLeft = HitsMap(behind, behind - side, getCollisionMask());
    bool narrow = (aheadRight && aheadLeft) || (behindRight && behindLeft);
    return narrow | (g_MoveWork.slitDepth > 0);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100542410
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void PlayerStateManager::postCollisionCommon() {
    Player* player = m_Player;
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (!player->m_DisableMoveStickX && !player->m_DisableMoveStickXSys) {
        x = player->m_HitOffsetY;  // FIXME: read as the stick's x (see updateAirStick)
    }
    if (!player->m_DisableMoveStickY && !player->m_DisableMoveStickYSys) {
        y = player->m_HitOffsetZ;  // FIXME: and its y
    }
    s32 level = getStickLevel(x, y);
    math::Vec3 stick(x, 0.0f, y);
    stick.Normalize();
    // The slide loses what runs into a wall of normal `normal`: against the stick, as much as the
    // stick points along the slide.
    auto blockSlide = [&](math::Vec3 normal) {
        Player* owner = m_Player;
        math::Vec3 slide = owner->m_SlideVecPrev;
        normal.Normalize();
        f32 into = slide.Dot(normal);
        if (level != 0) {
            math::Vec3 dir = slide;
            dir.Normalize();
            into *= std::fabs(stick.Dot(dir));
        }
        if (into < 0.0f) {
            math::Vec3 rest = slide - normal * into;
            owner->m_SlideVecPrev = rest.XZ();
            owner->m_SlideVec = rest.XZ();
        }
    };
    // TODO: blockSlide runs for each contact of m_HitShape (the pointer vector at 0x60) of kind 2
    // (its word at 0x14), not of state 3 (its word at 0x10), whose shape (at 0x18) casts (slot 2)
    // to the type at 0x7100eb9410 with a first word of 2, or to the type at 0x7100eb9400; the
    // normal is that cast's vector at 0x30 (zero without it). The contact's classes are not mapped.
    (void)blockSlide;
    player = m_Player;
    // The slippery grounds (materials 11, 26 and 67), or any ground when the setting says so.
    u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - 11;
    bool ice = material < 57 && ((0x100000000008001ull >> material) & 1) != 0;
    collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
    if ((ice || flags.m_SlideAlways) && !flags.m_NoSlide && (player->m_SlideWithStick || level == 0) &&
        !player->m_HitObj->m_Airborne && !player->m_HitObj->m_Rising) {
        player->m_MoveSpeed = 0.0f;
        f32 speed = m_Player->m_SlideVecPrev.Length();
        flags.m_Friction = speed >= flags.m_SlideFastSpeed ? flags.m_SlideFrictionFast : flags.m_SlideFriction;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// Bits of Player::m_Buttons and m_DisabledButtons that the mode changes test.
const u32 BUTTON_PLANE_MODE = 0x200;
const u32 BUTTON_ROLL_END = 0x80000;
const u32 BUTTON_KOOPA_BREATH_DISABLED = 0x100000;
// Bit of Player::m_PartyAbilityButtons that starts Bowser's breath.
const u8 PARTY_ABILITY_BUTTON_BREATH = 0x10;

// 0x710053ee70
void PlayerStateManager::checkModeChange() {
    bool jump = isStartJump();
    Player* player = m_Player;
    s32 next = STATE_NUM;
    if (!jump && !player->m_SystemCtrl->jumpQueued) {
        if (isStartHammer()) {
            next = STATE_HAMMER;
        } else if (!m_Changed && pouch::g_PouchData->checkItem("ITEM_KEY_PLANE") > 0) {
            player = m_Player;
            if ((player->m_Buttons & BUTTON_PLANE_MODE) != 0 &&
                (player->m_DisabledButtons & BUTTON_PLANE_MODE) == 0) {
                // TODO: the ground eight units below is looked for and its result dropped; the
                // plane mode's start is not decided here.
                CollisionResult result;
                CollisionSegment segment(player->m_Position + math::Vec3(0.0f, 0.1f, 0.0f),
                                         player->m_Position + math::Vec3(0.0f, -8.0f, 0.0f));
                g_CollisionScene->checkSegment(&result, segment, nullptr, 0x210b6e080110b1dull);
            }
        }
    } else if (((player->m_ModeMask | player->m_HintFlags) & 1) == 0) {
        player->m_StatusFlags |= 0x80;
        if (g_Manager->m_Param->m_ShellTime > 0.0f) {
            m_Player->m_StatusFlags |= 0x400;
        }
        next = STATE_JUMP;
    }
    player = m_Player;
    if (pouch::g_PouchData->side == pouch::SIDE_KOOPA &&
        (player->m_DisabledButtons & BUTTON_KOOPA_BREATH_DISABLED) == 0 &&
        (player->m_PartyAbilityButtons & PARTY_ABILITY_BUTTON_BREATH) != 0) {
        next = STATE_KOOPA_BREATH;
    }
    if (player->m_Pera->m_Type != chr::PERA_ROLL) {
        bool slit = canBeginSlitMode();
        bool inSlit = m_Player->m_Pera->m_Type == chr::PERA_SLIT;
        if (slit) {
            if (!inSlit) {
                next = STATE_SLIT_MODE_START;
            }
        } else if (inSlit) {
            next = STATE_SLIT_MODE_END;
        }
        // In the slit mode, turning the stick round three times starts the roll mode.
        if (inSlit && pouch::g_PouchData->checkItem("ITEM_KEY_ROLL") > 0 && !m_Player->m_MinigameSlitMode) {
            player = m_Player;
            if (!m_RollSpin.active || m_RollSpin.done) {
                m_RollSpin.turned = 0.0f;
                m_RollSpin.active = false;
                m_RollSpin.done = false;
                m_RollSpin.frames = 0.0f;
            }
            // FIXME: the stick read from the words the header calls the hit offsets.
            if (m_RollSpin.update(player->m_HitOffsetY, player->m_HitOffsetZ) > 3.0f && canEndSlitMode()) {
                next = STATE_ROLL_MODE_START;
            }
        }
    }
    State* current = m_Player->m_StateManager->m_Current;
    if ((m_Player->m_Pera->m_Type == chr::PERA_SLIT ||
         (current != nullptr && (current->m_Id & ~1) == STATE_SLIT_MODE_START)) &&
        pouch::g_PouchData->checkItem("ITEM_KEY_ROLL") > 0 && g_MoveWork.rollByButton &&
        (hid::g_Manager->m_PadHold & hid::PAD_B) != 0) {
        next = STATE_ROLL_MODE_START;
    }
    player = m_Player;
    if (player->m_Pera->m_Type == chr::PERA_ROLL && (player->m_Buttons & BUTTON_ROLL_END) != 0 &&
        (player->m_DisabledButtons & BUTTON_ROLL_END) == 0) {
        if (canEndRollMode()) {
            next = STATE_ROLL_MODE_END;
        } else if (!m_Player->m_SystemCtrl->staying) {
            // No room to stand up: the roll jumps instead.
            player = m_Player;
            if (!IsMoonGravity()) {
                player->m_JumpData = FindJumpData("mario_rollmode_b");
                player->m_JumpDataOnce = true;
            }
            next = STATE_JUMP;
        }
    }
    m_Player->m_SystemCtrl->jumpQueued = false;
    SystemCtrl* ctrl = m_Player->m_SystemCtrl;
    if (ctrl->staying && next == STATE_JUMP) {
        ctrl->jumpQueued = true;
    } else if (next != STATE_NUM) {
        change(static_cast<PlayerStateId>(next));
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100538020
void Player::setKoopa2DMode(s32 mode) {
    m_Koopa2D = true;
    // The level's motion and style.
    switch (mode) {
    case 0:
        changeMotion("2DLv0");  // inline in main
        *m_Style = *FindPlayerData("KoopaActionLv0");
        break;
    case 1:
        changeMotion("2DLv1");
        *m_Style = *FindPlayerData("KoopaActionLv1");
        break;
    case 2:
        changeMotion("2DLv2");
        *m_Style = *FindPlayerData("KoopaActionLv2");
        break;
    case 3:
        changeMotion("2DLv3");
        *m_Style = *FindPlayerData("KoopaActionLv3");
        break;
    default:
        break;
    }
    m_JumpData = FindJumpData(m_Style->m_JumpDataName);
    ApplyStyleSize(this);
    m_HitObj->koopa2D = true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053a090
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Player::applyYoshiColor() {
    // TODO: for each render object of the model (base::Model's objects, 0x100-0x108) whose model
    // name (the res model's name at obj + 0x5f0, + 0x20, past its two-byte length) starts with
    // "YOSB" and is not the name of the pouch's Yoshi colour (the byte at PouchData + 0x47ba
    // picks an entry of three pointers at 0x7100ed6518, its first the model name):
    //   - opens "contents:/character/pera/<name>.bfres" (fs::Manager::openNow<fs::ResFile>) into
    //     the std::unique_ptr<fs::ResFile, std::function<void(fs::ResFile*)>> at 0x1350, whose
    //     deleter (0x1360) becomes the lambda $_10 (0x710053b1d0, the old file freed by the old
    //     deleter);
    //   - finds the texture "<name>.bntx" in the file's nn::g3d::ResFile (ResCast of the file's
    //     data at + 0x340; its texture dictionary at + 0xc0, the textures at + 0xb8);
    //   - rebinds every sampler of the object's materials (0x632 of them at 0x648, 0x80 bytes
    //     each) to the file's texture views, calling the material's change callback (+0x78) when
    //     one changed, and hands the texture to the object (0x710026d0b8). Only the first such
    //     object is changed.
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x710053cf24
void PlayerStateManager::updateStickDir(bool keep) {
    Player* player = m_Player;
    bool noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
    // FIXME: the stick is read from the words the header calls the hit offsets.
    f32 x = 0.0f;
    if (!noX) {
        x = player->m_HitOffsetY;
    }
    bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
    f32 y = 0.0f;
    if (!noY) {
        y = player->m_HitOffsetZ;
    }
    SystemCtrl* ctrl = player->m_SystemCtrl;
    bool releasing = false;
    f32 dx;
    f32 dy;
    if (!keep) {
        // A stick coming back to the centre keeps its last direction, shortened.
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(ctrl->stickX, ctrl->stickY).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                player = m_Player;
                noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
                noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
                x = noX ? 0.0f : (length / prev) * player->m_SystemCtrl->stickX;
                y = noY ? 0.0f : (length / prev) * player->m_SystemCtrl->stickY;
                releasing = true;
            }
        }
        // A small stick along one axis keeps the last one read (no flicking between axes).
        bool oneAxis = y == 0.0f || x == 0.0f;
        ctrl = m_Player->m_SystemCtrl;
        if (!oneAxis || x == y || std::fabs(y) + std::fabs(x) >= 0.5f) {
            ctrl->stickX = x;
            ctrl->stickY = y;
        } else if (ctrl->stickX == 0.0f && ctrl->stickY == 0.0f) {
            ctrl->stickX = x;
            ctrl->stickY = y;
        } else {
            ctrl->stickX = ctrl->rawStickX;
            ctrl->stickY = ctrl->rawStickY;
        }
        m_Player->m_SystemCtrl->rawStickX = x;
        m_Player->m_SystemCtrl->rawStickY = y;
        player = m_Player;
        noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
        noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
        dx = noX ? 0.0f : player->m_SystemCtrl->stickX;
        dy = noY ? 0.0f : player->m_SystemCtrl->stickY;
    } else {
        dx = noX ? 0.0f : ctrl->lastStickX;
        dy = noY ? 0.0f : ctrl->lastStickY;
    }
    // Bowser's 2D stages and the background move along x only.
    if (player->m_Koopa2D || player->m_Pera->m_Type == chr::PERA_BACKGROUND) {
        dy = 0.0f;
    }
    // A stick held almost sideways counts as sideways.
    if (!releasing && std::fabs(dy) < std::fabs(dx) && std::fabs(dy) < 0.375f) {
        dy = std::fabs(dy) >= 0.1875f ? dy * 0.5f : 0.0f;
    }
    f32 angle = (dx == 0.0f && dy == 0.0f) ? 0.0f : StickAngle(dx, -dy);
    m_Player->m_SystemCtrl->stickAngle = WrapAngle(angle + player->m_ModelLoads.m_Model->getCameraAngle());
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "collision/hit/relay_point.h"
#include "math/interp.h"

namespace wld {
namespace fld {
namespace player {

// The slippery mesh attributes (11, 26 and 67).
static inline bool IsIceAttribute(u32 attribute) {
    u32 index = (attribute & 0xff) - 11;
    return index < 57 && ((1ull << index) & 0x100000000008001ull) != 0;
}

// 0x710053c7a8
void PlayerStateManager::updateMoveSpeed() {
    if ((m_Player->m_StatusFlags & chr::STATUS_NO_CTRL) != 0) {
        m_Player->m_SystemCtrl->stopTime = 0.0f;
        return;
    }
    u32 attribute = collision::hit::GetRelayMeshAttribute(7);
    collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
    bool noSlide = flags.m_NoSlide;
    bool slideAlways = flags.m_SlideAlways;
    Player* player = m_Player;
    PlayerKey& key = player->getKey();
    bool walkOnly = (key.keys.hold & KEY_WALK) == 0 || (key.disabled & KEY_WALK) != 0;
    s32 level = updateStick(walkOnly, player->m_Pera->m_Type == chr::PERA_BACKGROUND || player->m_Koopa2D || walkOnly);
    player = m_Player;
    const PlayerStyle* style = player->m_Style;
    u32 stopFrames = style->m_SpeedFrames[2];
    u32 frames;
    f32 target;
    if (level == 2) {
        frames = style->m_SpeedFrames[1];
        target = player->getRunSpeed();
    } else if (level == 1) {
        frames = style->m_SpeedFrames[0];
        target = player->getWalkSpeed();
    } else {
        frames = 0;
        target = 0.0f;
    }
    // On ice the speed takes longer to change, by its own curve.
    u32 accelFrames = frames;
    if ((IsIceAttribute(attribute) || slideAlways) && !noSlide) {
        accelFrames = static_cast<u32>(flags.m_IceSpeedFrameScale * static_cast<f32>(frames));
    }
    f32 runSpeed = m_Player->m_Style->m_RunSpeed;
    s32 curve = IsIceAttribute(collision::hit::GetRelayMeshAttribute(7)) ? flags.m_IceSpeedCurve : 0;
    player = m_Player;
    if (player->m_Pera->m_Type == chr::PERA_SHIP) {
        curve = 16;
    }
    f32 speed = player->m_MoveSpeed;
    if (speed > target && stopFrames != 0) {
        speed -= (runSpeed - target) / static_cast<f32>(stopFrames);
        if (speed <= target) {
            speed = target;
        }
    } else {
        // The first step of the curve past the current speed.
        f32 next = 0.0f;
        if (speed >= 0.0f && accelFrames != 0) {
            u32 i = 1;
            bool more;
            do {
                next = ::intplGetValue(curve, 0.0f, target, static_cast<f32>(i),
                                           static_cast<f32>(accelFrames));
                speed = m_Player->m_MoveSpeed;
                more = i < accelFrames;
                i++;
            } while (next <= speed && more);
        }
        if (next <= speed) {
            next = speed;
        }
        speed = std::fmin(next, target);
    }
    m_Player->m_MoveSpeed = speed;
    player = m_Player;
    f32 moveSpeed = player->m_MoveSpeed;
    if (moveSpeed > 0.0f && level != 0) {
        player->m_Dir = player->m_SystemCtrl->stickAngle;
        player = m_Player;
    }
    // The side of the camera the stick points to.
    s32 side = 0;
    if (player->m_MoveSpeed > 0.0f) {
        f32 angle = WrapAngle(player->m_SystemCtrl->stickAngle - player->m_ModelLoads.m_Model->getCameraAngle()) *
                    (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 c = std::cos(angle);
        f32 limit = std::cos((nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * 45.0f);
        if (c > limit) {
            side = -1;
        } else if (c < -limit) {
            side = 1;
        }
    }
    m_Player->m_SystemCtrl->stickSide = side;
    // Walking sideways leans the model toward the camera.
    f32 correct = 0.0f;
    if (moveSpeed > 0.0f) {
        player = m_Player;
        bool lean = g_Manager->m_DebugInfo.m_CorrectAngle && player->m_SystemCtrl->stickSide != 0;
        s32 pera = player->m_Pera->m_Type;
        if (g_MoveWork.outerMoveX == 0.0f && g_MoveWork.outerMoveZ == 0.0f && pera != chr::PERA_DOT &&
            pera != chr::PERA_BACKGROUND && !player->m_Koopa2D && lean) {
            player->m_Direction.m_Flags |= chr::DIRECTION_CORRECT_ANGLE;
            correct = g_Manager->m_CorrectAngle;
        }
    }
    m_Player->m_Direction.m_CorrectAngle = correct;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// The badges of the Attack FX sounds and the sound each plays (0x7100ed40a8).
static const char* const sAttackFxBadges[] = {
    "ITEM_BADGE_PIKKYORO_R", "ITEM_BADGE_PIKKYORO_Y", "ITEM_BADGE_PIKKYORO_B",
    "ITEM_BADGE_PIKKYORO_G", "ITEM_BADGE_PIKKYORO_P",
};
static const char* const sAttackFxSE[] = {
    "SE_MAR_Badge_PikkyoronA", "SE_MAR_Badge_PikkyoronB", "SE_MAR_Badge_PikkyoronC",
    "SE_MAR_Badge_PikkyoronD", "SE_MAR_Badge_PikkyoronE",
};

// How many of the badge `id` are equipped (the pouch's equipCheckBadge, inline).
static inline s32 CountEquippedBadge(const char* id) {
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

// 0x7100530cc4
void PlayAttackFxSE(bool played, const math::Vec3& pos) {
    (void)played;
    std::vector<u32> sounds;
    for (u32 i = 0; i < 5; i++) {
        if (CountEquippedBadge(sAttackFxBadges[i]) != 0) {
            sounds.push_back(i);
        }
    }
    if (sounds.empty()) {
        return;
    }
    const u32* sound = &sounds[0];
    if (sounds.size() > 1) {
        s32 count = static_cast<s32>(sounds.size());
        s32 index = 0;
        if (count != 0) {
            std::uniform_int_distribution<s32> pick(0, std::abs(count) - 1);
            index = pick(math::g_RandomEngine);
        }
        sound = &sounds[index];
    }
    std::string label;
    if (*sound < 5) {
        label.assign(sAttackFxSE[*sound]);
    }
    if (!label.empty()) {
        snd::se::PlayPos("", label.c_str(), pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100543128
void StopWait::update(Player* player) {
    StopWait* stop = player->m_StopWait;
    PlayerStateManager* states = player->m_StateManager;
    // A requested stop starts once the player may stop.
    if (stop->request && !stop->stopped && (stop->flags & STOP_WAIT_DEFER) == 0) {
        bool wait = false;
        if ((stop->flags & STOP_WAIT_STATE) != 0) {
            if (State* current = states->m_Current) {
                s32 id = current->m_Id;
                wait = static_cast<u32>(id - STATE_SHIP_MODE_START) < 6 || id == STATE_STYLE_CHANGE ||
                       id == STATE_KAITEN_HAMMER_START || id == STATE_JABARA_JUMP;
            }
            if (!wait && (player->m_Flags->action & 6) != 0) {
                wait = true;
            }
        }
        if (!wait && ((stop->flags & STOP_WAIT_LANDING) == 0 || (player->m_StatusFlags & chr::STATUS_GROUND) != 0)) {
            if ((stop->flags & STOP_WAIT_STATE) == 0) {
                states->m_Current->m_Locked = false;
            }
            stop->partyAbilityStop = states->m_Current->m_Id == STATE_PARTY_ABILITY;
            player->m_StateManager->change(STATE_STOP);
            player->m_MoveSpeed = 0.0f;
            player->m_StatusFlags |= (stop->flags & STOP_WAIT_NO_HIT) != 0 ? 0x50000 : 0x40000;
            stop->stopped = true;
            if (stop->priority <= 300) {
                player->m_Flags->event |= EVENT_STOP_WAIT;
            }
        }
    }
    // The stops whose script ended restart; the restarted ones leave the list.
    for (StopRestart& entry : restarts) {
        if (entry.restart) {
            continue;
        }
        if (entry.mode == STOP_RESTART_AUTO) {
            as::Context* context = entry.context.get();
            if (context == nullptr || context->m_State == as::Context::STATE_RUNNING) {
                continue;
            }
            restart(player, entry.name, false);
        }
        if (entry.mode == 2) {
            as::Context* context = entry.context.get();
            if (context != nullptr && context->m_State != as::Context::STATE_RUNNING) {
                entry.mode = 3;
                if (!stopped || restarting) {
                    entry.restart = true;
                }
            }
        }
    }
    restarts.erase(std::remove_if(restarts.begin(), restarts.end(),
                                  [](const StopRestart& entry) { return entry.restart; }),
                   restarts.end());
    if (!stop->restarting) {
        return;
    }
    if (!stop->stopped) {
        // Restarted before the stop began: back to standing once the stop state is left.
        if (stop->keepFlags != 0) {
            return;
        }
        State* current = player->m_StateManager->m_Current;
        if (current == nullptr || current->m_Id != STATE_STOP) {
            return;
        }
        player->m_StatusFlags &= 0xeff87fff;
        player->m_SystemCtrl->stopHold = false;
        stop->nextNoWaitAccess = false;
        stop->priority = 0;
        stop->flags = 0;
        stop->keepFlags = 0;
        stop->request = false;
        stop->stopped = false;
        stop->restarting = false;
        stop->partyAbilityStop = false;
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    if (stop->keepFlags != 0) {
        return;
    }
    // In the air, the first frame only lets the player fall.
    if ((player->m_HitResultFlags & 0x10000) == 0 && (stop->flags & STOP_WAIT_AIR) == 0) {
        player->m_StatusFlags &= ~0x20000u;
        stop->flags |= STOP_WAIT_AIR;
        return;
    }
    if (stop->partyAbilityStop) {
        player->m_StateManager->change(STATE_PARTY_ABILITY);
    } else if ((player->m_StatusFlags & chr::STATUS_GROUND) != 0) {
        player->m_StateManager->change(STATE_STAY);
    } else {
        PlayerStateManager* manager = player->m_StateManager;
        bool water = false;
        if (player->m_Koopa2D) {
            math::Vec3 pos = player->m_Position;
            water = !fld::g_Manager->m_ColManager->findHitShape("BB_Water", pos, 0.0f).empty();
        }
        if (water) {
            manager->change(STATE_WATER_DOWN, false);
        } else if (manager->m_Current == nullptr || manager->m_Current->m_Id != STATE_PLANE_MODE) {
            manager->change(STATE_AIR_DOWN, false);
        }
    }
    player->m_MoveSpeed = 0.0f;
    player->m_StatusFlags &= 0xeff87fff;
    player->m_SystemCtrl->stopHold = false;
    stop->nextNoWaitAccess = false;
    stop->priority = 0;
    stop->flags = 0;
    stop->keepFlags = 0;
    stop->request = false;
    stop->stopped = false;
    stop->restarting = false;
    stop->partyAbilityStop = false;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100542788
bool StopWait::requestStop(Player* player, std::string_view name, const as::ContextHandle& context,
                           bool waitGround, bool noMove, s32 priority, bool waitState, bool noHit,
                           bool autoFall, bool rideOff) {
    (void)rideOff;
    // The script restarts the stop when it ends.
    restarts.emplace_back();
    StopRestart& entry = restarts.back();
    entry.name.assign(name.data(), name.size());
    entry.context = context;
    entry.mode = 2;
    bool take;
    if ((!stopped || restarting) && !request) {
        nextNoWaitAccess = false;
        this->priority = 0;
        flags = 0;
        keepFlags = 0;
        request = false;
        stopped = false;
        restarting = false;
        partyAbilityStop = false;
        take = true;
    } else if (priority < this->priority) {
        take = true;
    } else {
        take = (flags & STOP_WAIT_DEFER) != 0 && std::string_view(this->name) == name;
    }
    // Another script's stop: the player is put in the stop state at once.
    if (as::Context* own = context.get()) {
        for (StopRestart& other : restarts) {
            as::Context* script = other.context.get();
            if (script != nullptr && script != own) {
                player->m_StateManager->change(STATE_STOP);
                break;
            }
        }
    }
    if (!take) {
        return false;
    }
    stopFrames = 0;
    sys::SetSystemFlag(sys::SYSTEM_FLAG_STOP, true);
    restarting = false;
    this->name.assign(name.data(), name.size());
    this->priority = priority;
    if (noMove) {
        flags |= STOP_WAIT_NO_MOVE;
    }
    if (waitGround) {
        flags |= STOP_WAIT_LANDING;
    }
    if (waitState) {
        flags |= STOP_WAIT_STATE;
    }
    if (noHit) {
        flags |= STOP_WAIT_NO_HIT;
        player->m_StatusFlags |= 0x10000;
    } else {
        player->m_StatusFlags &= ~0x10000u;
    }
    if (autoFall) {
        flags |= STOP_WAIT_NO_INTERRUPT;
    }
    // Talking turns the sound down, but not for the encounters' stops.
    u32 action = player->m_Flags->action;
    if ((action & 6) == 0 && priority != 800 && name != "Encount Stop" && name != "npc_encount") {
        // TODO: snd::g_Manager's talk fade (see restart) goes to SND_VOLUME_TALKING_BGM, _AMB and
        // _SE over SND_FADE_TALKING's milliseconds.
        (void)snd::data::GetDefineData("SND_FADE_TALKING");
    }
    player->m_StatusFlags &= ~static_cast<u32>(chr::STATUS_NO_CTRL);
    request = true;
    // Waiting for the ground in the stop state: fall to it.
    PlayerStateManager* states = player->m_StateManager;
    State* current = states->m_Current;
    if (current != nullptr && current->m_Id == STATE_STOP && waitGround &&
        (player->m_StatusFlags & chr::STATUS_GROUND) == 0) {
        states->change(STATE_AIR_DOWN);
    }
    return true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// The slit mode's button (Player::m_Buttons, PlayerKey::keys.hold and disabled).
const u32 BUTTON_SLIT_MODE = 0x400;

// 0x710053fa60
bool PlayerStateManager::canBeginSlitMode() {
    bool can = false;
    bool decided = false;
    if (!m_Changed && pouch::g_PouchData->checkItem("ITEM_KEY_SLIT") > 0) {
        Player* player = m_Player;
        if (!g_MoveWork.slitToggle) {
            PlayerKey& key = player->getKey();
            if ((key.keys.hold & BUTTON_SLIT_MODE) != 0 && (key.disabled & BUTTON_SLIT_MODE) == 0) {
                can = decided = true;
            }
        } else {
            bool on = g_MoveWork.slitToggleOn;
            if ((player->m_Buttons & BUTTON_SLIT_MODE) != 0) {
                on = !on;
                g_MoveWork.slitToggleOn = on;
            }
            if (on) {
                can = decided = true;
            }
        }
    }
    if (!decided && m_Player->m_Pera->m_Type == chr::PERA_SLIT) {
        // In the slit mode: kept while the gap is narrow ahead of the player or behind.
        Player* player = m_Player;
        math::Vec3 center = player->m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
        math::Vec3 side = CameraAxis(player, false, 2.4f);
        math::Vec3 front = CameraAxis(m_Player, true, 1.1f);
        u64 mask = m_Player->getCollisionMask() & ~0x0004000000000100ull;
        math::Vec3 ahead = center + front;
        math::Vec3 behind = center - front;
        CollisionResult results[4];
        bool hits[4];
        hits[0] = g_CollisionScene->checkSegment(&results[0], CollisionSegment(ahead, ahead + side), nullptr, mask);
        hits[1] = g_CollisionScene->checkSegment(&results[1], CollisionSegment(ahead, ahead - side), nullptr, mask);
        hits[2] = g_CollisionScene->checkSegment(&results[2], CollisionSegment(behind, behind + side), nullptr, mask);
        hits[3] = g_CollisionScene->checkSegment(&results[3], CollisionSegment(behind, behind - side), nullptr, mask);
        f32 dist[4];
        for (s32 i = 0; i < 4; i++) {
            dist[i] = hits[i] ? results[i].m_Distance : 100.0f;
        }
        bool open = true;
        if (dist[2] + dist[3] < 2.4f) {
            open = false;
            // gra_00: walls across the camera do not count.
            if (pouch::g_PouchData->mapName == "gra_00") {
                f32 angle = m_Player->m_ModelLoads.m_Model->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(angle);
                f32 c = std::cos(angle);
                math::Vec3 n2 = results[2].m_Normal;
                math::Vec3 n3 = results[3].m_Normal;
                if (std::fabs(c * n2.get_x() - s * n2.get_z()) <= 0.5f ||
                    std::fabs(c * n3.get_x() - s * n3.get_z()) <= 0.5f) {
                    open = true;
                }
            }
        }
        can = true;
        if (open && dist[0] + dist[1] >= 2.4f) {
            // Out in the open: kept only as fixed, or for the counted stops.
            if (m_Player->m_Pera->m_Type != chr::PERA_SLIT) {
                can = false;
            } else if (!g_MoveWork.fixedSlitMode) {
                if (m_Prev == nullptr || m_Prev->m_Id != STATE_STOP || g_MoveWork.slitStopCount < 1) {
                    can = false;
                } else {
                    g_MoveWork.slitStopCount--;
                }
            }
        }
    }
    Player* player = m_Player;
    bool free = !player->m_InDamageEvent && !Player::isRunning(player->m_DamageEvent) &&
                !Player::isRunning(player->m_SystemCtrlEvent);
    return can && free;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "wld/fld/player/hammer.h"

namespace wld {
namespace fld {
namespace player {

// Whether the down pipe `link` still owns its handle slot (inlined handle test).
static inline bool IsLinkAlive(const maplink::LinkNode* link) {
    return link != nullptr && link->m_Index != util::HANDLE_INDEX_NONE &&
           util::g_HandleSlots[link->m_Type][link->m_Index].object == link;
}

// Whether the player rides Yoshi (the style "MarioYoshiRide").
static inline bool IsYoshiRide(const Player* player) {
    return strcmp(player->m_Style->m_Name, "MarioYoshiRide") == 0;
}

// Moves the player by the stick: the stick's level sets the target speed (walk or the most the
// style allows), the move speed turns towards the stick's direction (a sharp turn on Yoshi or a
// quick stop otherwise), and the move is taken in m_Dir; a push from SystemCtrl is added.
// Bowser's 2D stages swim under water instead.
// 0x71005408f4
void PlayerStateManager::updateStickMove() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return;
    }
    Player* player = m_Player;
    // The stick's vertical axis is ignored on Yoshi (but for his stand jump in the air), in the
    // background and in Bowser's 2D stages.
    bool noY;
    bool noFloat;
    if (IsYoshiRide(player) &&
        !(player->m_JumpData != nullptr && strcmp(player->m_JumpData->name, "mario_jumpstand") == 0)) {
        noFloat = player->m_Culled != true;
        noY = noFloat;
    } else {
        noY = false;
        noFloat = true;
    }
    noY = noY || player->m_Pera->m_Type == chr::PERA_BACKGROUND || player->m_Koopa2D;
    s32 level = updateStick(false, noY);
    player = m_Player;
    SystemCtrl* ctrl = player->m_SystemCtrl;
    f32 dir = player->m_Dir;
    PlayerStyle* style = player->m_Style;
    f32 stickAngle = ctrl->stickAngle;
    f32 moveDir = dir;
    if (noY) {
        // Only left and right of the camera: the facing is turned to the nearer side.
        // TODO: the camera's angle (the model's camera when it has one, else
        // math::AngleABf of the scene camera's eye and target), then both sides are taken
        // with fmodf as below.
        f32 camera = 0.0f;
        f32 side = std::fmod(std::fmod(camera + 180.0f, 360.0f) + 360.0f, 360.0f) + 0.0f;
        f32 facing = std::fmod(std::fmod(dir, 360.0f) + 360.0f, 360.0f) + 0.0f;
        f32 to = std::fmod(std::fmod(side, 360.0f) + 360.0f, 360.0f) + 0.0f;
        if (std::fabs(to - facing) >= 180.0f) {
            to += facing <= to ? -360.0f : 360.0f;
        }
        moveDir = to - facing >= 0.0f ? side - 90.0f : side + 90.0f;
        if (ctrl->stickOn) {
            f32 stick = std::fmod(std::fmod(stickAngle, 360.0f) + 360.0f, 360.0f) + 0.0f;
            f32 s = std::fmod(std::fmod(side, 360.0f) + 360.0f, 360.0f) + 0.0f;
            f32 d2 = s;
            if (std::fabs(s - stick) >= 180.0f) {
                d2 = s < stick ? s + 360.0f : s - 360.0f;
            }
            moveDir = d2 - stick >= 0.0f ? side - 90.0f : side + 90.0f;
        }
        ctrl->stickAngle = moveDir;
    }
    f32 target = stickAngle;
    if (!noFloat && ctrl->stickOn) {
        target = moveDir;
    }
    f32 speedMax = m_Player->getMoveSpeedMax();
    f32 speed = 0.0f;
    if (level == 2) {
        speed = speedMax * style->m_StickSpeedScale;
    } else if (level == 1) {
        speed = m_Player->getWalkSpeed() * style->m_StickSpeedScale;
    }
    player = m_Player;
    f32 moveX = 0.0f;
    f32 moveZ = 0.0f;
    f32 startX = player->m_Position.get_x();
    f32 startZ = player->m_Position.get_z();
    f32 frames = player->m_Owner->m_Clock->m_Frames * 0.5f;
    if (player->m_Koopa2D) {
        // TODO (about 1.5 KB): Bowser under water ("Water" found by col::Manager::findHitShape
        // at his height scaled by MoveWork::koopaWaterCheckScale): the swim's accel and speed
        // from GetParameter("KOOPA2D_SWIM_ACCEL_RATE_LV<n>") and the speed tables by
        // getKoopa2DLevel, the move limited to getMoveSpeedMax * m_StickSpeedScale.
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        math::MoveDir(moveX, moveZ, frames * player->m_MoveSpeed, dir);
    } else if (speed <= 0.0f) {
        // No stick: the move speed runs down.
        f32 slow = player->m_MoveSpeed - 0.02f;
        player->m_MoveSpeed = slow <= 0.0f ? 0.0f : slow;
    } else {
        // How far the stick turns from the facing.
        f32 turn = (target - dir) * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        turn -= nn::util::detail::Float2Pi * static_cast<f32>(static_cast<s32>(nn::util::detail::Float1Divided2Pi * turn +
                                                                   (turn < 0.0f ? -0.5f : 0.5f)));
        if (std::cos(turn) <= 0.0f) {
            // Turned back: the move goes the new way at once.
            math::MoveDir(moveX, moveZ, speed, target);
        } else if (IsYoshiRide(player) && g_MoveWork.yoshiTurnKeepsSpeed) {
            f32 yoshi = m_Player->getMoveSpeedMax();
            if (pouch::g_PouchData->isSlowGo()) {
                yoshi = m_Player->getWalkSpeed();
            }
            m_Player->m_MoveSpeed = yoshi;
        } else {
            // The side part of the stick turns the move; the front part speeds it up.
            math::MoveDir(moveX, moveZ, speed * std::sin(turn), dir + 90.0f);
            if (m_Player->m_MoveSpeed < speed) {
                math::MoveDir(moveX, moveZ, (speed - m_Player->m_MoveSpeed) * std::cos(turn), dir);
            }
        }
        player = m_Player;
        if (IsYoshiRide(player) && player->m_Dir != target) {
            player->m_Dir = target;
        }
    }
    if (m_Player->m_MoveSpeed > 0.0f) {
        math::MoveDir(moveX, moveZ, frames * m_Player->m_MoveSpeed, dir);
    }
    if (ctrl->pushSpeed > 0.0f) {
        math::MoveDir(moveX, moveZ, (frames + frames) * ctrl->pushSpeed, ctrl->pushDir);
    }
    // TODO (about 1 KB): the move is recorded (updatePosHistory), replaced by the slide on
    // slippery ground, the status bit 8 cleared while moving, held by SystemCtrl::shipModeEnded,
    // the roll mode's move (m_Roll.move twice, measured from startX/startZ), Bowser's water test
    // again, and the move added to the position with the outside powers as in updateGroundMove.
    (void)startX;
    (void)startZ;
    player = m_Player;
    player->m_Position.set_x(player->m_Position.get_x() + moveX);
    player->m_Position.set_z(player->m_Position.get_z() + moveZ);
}

// Moves the player along the ground for this frame: by the move speed in the player's
// direction (along the slope of a mesh the relay table reports), or by the slide on slippery
// ground; then the outside powers, the blocked axes and the run speed's limit.
// 0x71005417c8
void PlayerStateManager::updateGroundMove() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return;
    }
    Player* player = m_Player;
    SystemCtrl* ctrl = player->m_SystemCtrl;
    // The mesh of relay group 7 the player stands on, if any.
    collision::hit::RelayPoint* relay = collision::hit::GetRelayTable().findKind(7, collision::hit::RELAY_PLACE_MESH);
    math::Vec3 normal(0.0f, 0.0f, 0.0f);
    if (relay != nullptr) {
        if (const collision::result::ResultMeshHit* hit =
                relay->m_Info->GetResult<collision::result::ResultMeshHit>()) {
            normal = hit->normal;
        }
    }
    f32 speed = m_Player->m_MoveSpeed;
    f32 frames = m_Player->m_Owner->m_Clock->m_Frames;
    f32 scale = g_MoveWork.groundMoveScale;
    if (g_MoveWork.silhouetteFade > 0.0f && speed < m_Player->getWalkSpeed()) {
        speed = m_Player->getWalkSpeed();
    }
    f32 move = scale * speed;
    if (m_Player->m_SystemCtrl->onDownDokan && !m_Player->m_StopWait->isStop()) {
        // Held over a down pipe until its wait is over.
        move = 0.0f;
        if (ctrl->downDokanWait <= 0.0f) {
            move = scale * speed * g_CollisionParam.m_DownDokanMoveScale;
        }
    }
    static const math::Vec3 s_Zero = math::Vec3Static::Zero();
    f32 halfFrames = frames * 0.5f;
    math::Vec3 vec = s_Zero;
    f32 len = move * g_MoveWork.groundSpeedScale;
    if (len > 0.0f) {
        len = halfFrames * len;
    }
    if (len > 0.0f) {
        f32 dir = m_Player->m_Dir;
        if (relay != nullptr && normal.get_y() != 0.0f) {
            // Along the slope: the direction projected onto the mesh's plane.
            math::MoveDir(vec, 1.0f, dir);
            // FIXME: the first operand is the constant at 0x7100c372c0 (read as the up axis).
            math::Vec3 side = math::Vec3(0.0f, 1.0f, 0.0f).Cross(vec);
            vec = side.Cross(normal);
            vec.Normalize();
            vec = vec * len;
        } else {
            math::MoveDir(vec, len, dir);
        }
    }
    m_Player->updatePosHistory(halfFrames, vec);
    player = m_Player;
    // Slippery ground (the foot materials 11, 26 and 67) or the debug switch: the slide instead.
    u32 material = player->m_HitFootMaterials[0] - 0xb;
    bool slippery = material < 0x39 && ((0x100000000008001ull >> material) & 1) != 0;
    if ((slippery || collision::dbg::g_DebugFlag.m_SlideAlways) && !collision::dbg::g_DebugFlag.m_NoSlide) {
        math::Vec3 slide = player->m_SlideVecPrev * halfFrames;
        vec = math::Vec3(slide.get_x(), vec.get_y(), slide.get_z());
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        m_Roll.move(player);
        m_Roll.move(m_Player);
        player = m_Player;
        vec = s_Zero;
    }
    if (player->m_DisableMoveX[0] && vec.get_x() > 0.0f) {
        vec.set_x(0.0f);
    }
    if (vec.get_x() < 0.0f && player->m_DisableMoveX[1]) {
        vec.set_x(0.0f);
    }
    f32 stickScale = player->m_StickMoveScale;
    f32 stepFrames = player->m_Owner->m_Clock->m_Frames * 0.5f;
    f32 x = vec.get_x() * stickScale;
    f32 z = vec.get_z() * stickScale;
    // The outside power, but not along x in the slit mode of the paper mode game.
    bool slitGame = player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == chr::PERA_SLIT;
    x += stepFrames * (slitGame ? 0.0f : player->m_MovePower.get_x());
    z += stepFrames * (slitGame ? 0.0f : player->m_MovePower.get_z());
    vec = math::Vec3(x, vec.get_y(), z);
    if (g_MoveWork.groundMoveLimit < 1.0f) {
        f32 limit = stepFrames * player->getRunSpeed() * g_MoveWork.groundMoveLimit;
        if (vec.Length() > limit) {
            vec.Normalize();
            vec = vec * limit;
        }
    }
    player = m_Player;
    player->m_Position = player->m_Position + vec;
}

// Finds the down pipe the player stands over: the area box of each down pipe's locate name in
// the map's bounding shapes ("parent/child/box" names are searched through every child); a pipe
// is found when the player is no more than 5 units above the box's centre and within
// CollisionParam::m_DownDokanRadius of it, and left beyond m_DownDokanLeaveRadius.
// 0x7100541e28
void PlayerStateManager::checkArea(Player* player) {
    SystemCtrl* ctrl = player->m_SystemCtrl;
    if (ctrl->downDokanName.empty() && ctrl->downDokanName.compare("") == 0) {
        if (player->m_StopWait->isStop()) {
            return;
        }
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
        s32 count = static_cast<s32>(links->m_DownDokanCount);
        if (count < 1) {
            return;
        }
        CCollisionSceneWiiU* scene = tree->m_MeshData->m_Scene.get();
        const CBShapeData& shapes = scene->m_ShapeData;
        for (u32 i = 0; static_cast<s32>(i) < count; i++) {
            maplink::LinkNode* link = i < wld::fld::g_Manager->m_MaplinkManager->m_DownDokanCount
                                          ? wld::fld::g_Manager->m_MaplinkManager->m_DownDokans[i]
                                          : nullptr;
            if (!IsLinkAlive(link)) {
                continue;
            }
            const char* locate = link->locateOrNull();
            s32 index = -1;
            if (strchr(locate, '/') == nullptr) {
                index = shapes.FindAabb(locate);
            } else {
                // A full name: compare it with each box's name.
                for (u64 j = 0; j < shapes.CountAabbs(); j++) {
                    std::string name = shapes.GetAabb(j).m_Name;
                    if (strlen(locate) == name.size() && name.compare(locate) == 0) {
                        index = static_cast<s32>(j);
                        break;
                    }
                }
            }
            if (index == -1) {
                continue;
            }
            CBShapeData::Shape shape = shapes.GetAabb(index);
            std::string name = shape.m_Name;
            const CBShapeData::Aabb* box = shape.m_Aabb;
            if (*shape.m_Mark != 0xff) {
                continue;
            }
            f32 y = player->m_Position.get_y();
            f32 boxY = box->m_Center.y;
            if (!(boxY <= y - 0.5f && boxY > y - 5.0f)) {
                continue;
            }
            // Only the horizontal distance counts.
            math::Vec3 center(box->m_Center.x, y, box->m_Center.z);
            if ((player->m_Position - center).Length() < g_CollisionParam.m_DownDokanRadius) {
                ctrl->downDokanName.assign(locate);
                ctrl->onDownDokan = true;
                ctrl->downDokanEntered = true;
                ctrl->downDokanPos = math::Vec3(box->m_Center.x, box->m_Center.y, box->m_Center.z);
                ctrl->downDokanWait = g_CollisionParam.m_DownDokanWait;
                return;
            }
        }
        return;
    }
    // A pipe was found: is the player still on it?
    math::Vec3 diff = player->m_Position - ctrl->downDokanPos;
    diff.set_y(0.0f);
    f32 dist = diff.Length();
    f32 radius = g_CollisionParam.m_DownDokanRadius;
    f32 leave = g_CollisionParam.m_DownDokanLeaveRadius;
    if (ctrl->downDokanEntered && dist >= leave) {
        // Still where it was found: kept while the player stands still.
        if (player->m_MoveSpeed != 0.0f) {
            ctrl->downDokanEntered = false;
            ctrl->onDownDokan = false;
        }
    } else if (dist < leave) {
        ctrl->downDokanEntered = false;
        ctrl->onDownDokan = true;
    } else {
        ctrl->onDownDokan = false;
    }
    if (radius <= dist || player->m_StopWait->isStop()) {
        ctrl->downDokanName.assign("");
        ctrl->onDownDokan = false;
        ctrl->downDokanEntered = false;
        ctrl->downDokanWait = 0.0f;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
