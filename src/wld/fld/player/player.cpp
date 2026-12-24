#include "wld/chr/kind_cast.h"
#include "fake.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>

#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/grass/grass_model.h"
#include "gfx/model_reflection_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/pera_chara.h"
#include "gfx/script_targets.h"
#include "wld/chr/color.h"
#include "wld/chr/hit_part.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/slit_model_ctrl.h"
#include "math/math.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/sound_signal.h"
#include "snd/effect_signal.h"
#include "sys/time/manager.h"
#include "wld/gfx_obj.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"
#include "wld/res/res_script.h"
#include "ui/hud/hud.h"
#include "wld/fld/player/handle.h"
#include "pouch/switch.h"
#include "wld/fld/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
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
#include "snd/actor.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/chr/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "wld/fld/player/activate_shape.h"
#include "gfx/anim/anim_set.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/models/batch_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "snd/gobj.h"
#include "sys/system.h"
#include "wld/col/hammer_hit.h"
#include "eft/manager.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "snd/voice.h"

#include "player_local.h"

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

bool Player::isDisableJump() const {
    return m_DisableJump;
}

bool Player::isDisableAccess() const {
    return m_DisableAccess;
}

bool Player::isDisableWalk() const {
    return m_DisableWalk;
}

bool Player::isDisableHammer() const {
    return m_DisableHammer;
}

/** Whether Mario has a star, or is about to have one. */
bool Player::isStar() const {
    return m_Star || m_StarRequest;
}

/** Forbids the menu, with `withShortcut` also the partner wheel. */
void Player::setDisableMenu(bool disable, bool withShortcut) {
    m_DisableMenu = disable;
    if (withShortcut) {
        m_DisableShortcut = disable;
    }
}

math::Vec3 Player::getMovePower() const {
    return m_MovePowerForPaperModeGame && m_Pera->m_Type == chr::PERA_SLIT ? math::Vec3(0.0f, 0.0f, 0.0f) : m_MovePower;
}

/** Forbids the stick to the left and to the right. */
void Player::setDisableMoveX(bool negative, bool positive) {
    m_DisableMoveX[0] = negative;
    m_DisableMoveX[1] = positive;
}

/**
 * The entry `name` of the player's style table (wld::fld::player::s_playerData), null when there is
 * none.
 */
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

/** Takes the style `name` and sizes the collision object and the character from it. */
// FAKE: always_inline: the game has it written out in setPeachSizeNormal, setPeachSizeBig and
// setPeachSizeSmall.
__attribute__((always_inline)) static inline void SetStyleSize(Player* player, const char* name) {
    *player->m_Style = *FindPlayerData(name);
    f32& offsetY = player->m_HitObj->offsetY;
    offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    chr::HitObj* hit = player->m_HitObj;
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

/** Princess Peach at her normal size. */
void Player::setPeachSizeNormal() {
    SetStyleSize(this, "Peach");
}

/** Princess Peach made big. */
void Player::setPeachSizeBig() {
    SetStyleSize(this, "PeachBig");
}

/** Princess Peach made small. */
void Player::setPeachSizeSmall() {
    SetStyleSize(this, "PeachSmall");
}

/** How big Bowser is in his side scrolling stages (0 to 3), -1 outside them. */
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

namespace wld {
namespace fld {
namespace player {

void* Player::getChrType() {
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

/** Mario was put somewhere: his system positions follow. */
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
    m_SystemCtrl->cameraSlack = 0.0f;
}

/**
 * How far the camera looks ahead to the side, by the stick. Not while Mario teeters or a script holds the
 * camera.
 */
f32 Player::getHitOffsetY() {
    if ((m_Flags->action & ACTION_OTOTO) || (m_Flags->event & EVENT_CAMERA_NO_SHIFT)) {
        return 0.0f;
    }
    return m_Key.keys.stickX;
}

/** How far the camera looks ahead in depth, by the stick. Not while Mario teeters or a script holds the camera. */
f32 Player::getHitOffsetZ() {
    if ((m_Flags->action & ACTION_OTOTO) || (m_Flags->event & EVENT_CAMERA_NO_SHIFT)) {
        return 0.0f;
    }
    return m_Key.keys.stickY;
}

/** Whether Mario is no faster than when he walks. */
bool Player::isWalkSpeed() {
    return m_MoveSpeed <= getWalkSpeed();
}

/** Turns all tests against the map on or off. */
void Player::setCheckToHitMap(bool enable) {
    setCheckToHitMapUpper(enable);
    setCheckToHitMapLower(enable);
    setCheckToHitMapSide(enable);
}

/** Turns the ceiling test on or off. */
void Player::setCheckToHitMapUpper(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkUpper = enable;
    }
}

/** Turns the floor test on or off. */
void Player::setCheckToHitMapLower(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkLower = enable;
    }
}

/** Turns the wall test on or off. */
void Player::setCheckToHitMapSide(bool enable) {
    if (m_HitObj != nullptr) {
        m_HitObj->checkSide = enable;
    }
}

/** Whether Mario is stopped by ceilings. */
bool Player::isCheckToHitMapUpper() {
    bool check = checksHitMap();
    if (m_HitObj != nullptr) {
        check &= m_HitObj->checkUpper;
    }
    return check;
}

/** Whether Mario stands on floors. */
bool Player::isCheckToHitMapLower() {
    bool check = checksHitMap();
    if (m_HitObj != nullptr) {
        check &= m_HitObj->checkLower;
    }
    return check;
}

/** Whether Mario is stopped by walls. */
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
            if (pouch->inBattle) {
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

/** The name of the context running `func` for the character called `name`. */
static inline as::string ContextName(const char* name, const char* func) {
    char buf[256];
    sprintf(buf, "%s_%s", name, func);
    return as::string(buf);
}

/** The declaration of the script function `func` taking and returning nothing. */
static inline std::string FunctionDecl(const char* func) {
    char buf[256];
    sprintf(buf, "void %s(void)", func);
    return std::string(buf);
}

// FAKE: Party::canBeCalled declared with a u32 result, so that the call below stays a call.
u32 PartyCanBeCalled(party::Party* party) __asm__("_ZN3wld3fld5party5Party11canBeCalledEv");

/** The partner's PARTY_* number, read again. */
// FAKE: the clobber makes the member type read again at the join of two tests.
static inline s32 ReloadPartyMemberType(const party::Party* party) {
    FAKE_CLOBBER();
    return party->m_PartyMemberType;
}

s32 Player::damage(s32 damage, s32 type, s32 frame, f32 influence, const chr::ChrHandle& chr,
                   const char* func, const as::ScriptHandle* script, bool direct, bool hpLimit1,
                   const math::Vec3& pos, f32 recoverHeight, f32 knockBackDir) {
    // A direct hit or a strong type ends the event and the blinking that still run; any other hit is
    // ignored while Mario is invincible.
    bool force = direct;
    if (direct) {
        if (m_DamageEvent.get() != nullptr) {
            exitDamageEvent();
        }
        if (m_StatusFlags & chr::STATUS_MUTEKI) {
            endBlink();
        }
    } else {
        switch (type) {
        case DAMAGE_TYPE_ENEMY_TOGE:
        case DAMAGE_TYPE_ENEMY_YOKO_TOGE:
        case DAMAGE_TYPE_TOGE:
        case DAMAGE_TYPE_YOKO_TOGE:
        case DAMAGE_TYPE_FALL:
        case DAMAGE_TYPE_ELECTRIC:
        case DAMAGE_TYPE_ENEMY_FIRE:
            if (m_DamageEvent.get() != nullptr) {
                exitDamageEvent();
            }
            endBlink();
            force = true;
            break;
        default:
            break;
        }
    }
    bool hurts;  // water and a fall take no HP
    if (force) {
        hurts = type != DAMAGE_TYPE_WATER && type != DAMAGE_TYPE_FALL;
    } else {
        bool inEvent = m_InDamageEvent;
        bool invincible = (m_StatusFlags & chr::STATUS_MUTEKI) || inEvent;
        hurts = type != DAMAGE_TYPE_WATER && type != DAMAGE_TYPE_FALL;
        if (hurts & invincible) {
            return pouch::g_PouchData->hp;
        }
    }
    if (damage > 0 && hurts) {
        damageOnlyHP(damage, hpLimit1);
    }
    m_DamageType = type;
    m_DamageChr = chr;
    m_InDamageEvent = true;
    if (frame > 0) {
        startBlink(frame);
    }
    if (type == DAMAGE_TYPE_YOKO) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            party::Party* partner;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                (m_Party->m_PartyMemberType == pouch::PARTY_YOSHI && !m_Party->canBeCalled()) ||
                ((partner = m_Party, ReloadPartyMemberType(partner) == pouch::PARTY_CLOUD) && !partner->canBeCalled() &&
                 (m_Flags->action & ACTION_CLOUDA_WIND))) {
                m_Party->forceCancelAction();
                m_Party->damageKnockBack(knockBackDir);
            } else if (m_Party->m_PartyMemberType == pouch::PARTY_NOKOTARO && !m_Party->canBeCalled()) {
                m_Party->cancelAction();
            }
        }
    } else if (type == DAMAGE_TYPE_TOGE || type == DAMAGE_TYPE_YOKO_TOGE) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                (m_Party->m_PartyMemberType == pouch::PARTY_YOSHI && !m_Party->canBeCalled()) ||
                (std::string_view(m_Style->m_Name) != "MarioBarrelLift" &&
                 m_Party->m_PartyMemberType == pouch::PARTY_BARREL &&
                 !m_Party->canBeCalled()) ||
                (m_Party->m_PartyMemberType == pouch::PARTY_CLOUD && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_CLOUDA_WIND)) ||
                (m_Party->m_PartyMemberType == pouch::PARTY_VIVIAN && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_VIVIAN_HIDE))) {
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
    } else if (type == DAMAGE_TYPE_FIRE) {
        if (m_Party != nullptr) {
            std::string_view style = m_Style->m_Name;
            if (style == "MarioBarrelLift" || style == "MarioYoshiRide" ||
                // FAKE: PartyCanBeCalled is Party::canBeCalled, kept a call.
                (m_Party->m_PartyMemberType == pouch::PARTY_YOSHI && (PartyCanBeCalled(m_Party) & 1) == 0) ||
                (std::string_view(m_Style->m_Name) != "MarioBarrelLift" &&
                 m_Party->m_PartyMemberType == pouch::PARTY_BARREL &&
                 !m_Party->canBeCalled()) ||
                (m_Party->m_PartyMemberType == pouch::PARTY_CLOUD && !m_Party->canBeCalled() &&
                 (m_Flags->action & ACTION_CLOUDA_WIND))) {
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
        FunctionDecl(func).c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (m_DamageEvent.get() != nullptr) {
        m_DamageEvent.get()->m_Player = PlayerHandle(this);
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

/** Mario turns into the paper plane, flying to the side `dir` lies on. */
void Player::toPlaneMode(f32 dir) {
    state::PlaneMode* plane =
        static_cast<state::PlaneMode*>(m_StateManager->m_States[STATE_PLANE_MODE].get());
    // The direction in [0, 360) (the added 0 is the lower bound of the game's range helper).
    f32 angle = 0.0f + std::fmod(std::fmod(dir, 360.0f) + 360.0f, 360.0f);
    plane->m_Side = angle < 180.0f ? state::PLANE_SIDE_FRONT : state::PLANE_SIDE_BACK;
    m_StateManager->change(STATE_PLANE_MODE);
}

// FAKE: noinline keeps the call in player::BeginVivianHide, as in the game.
__attribute__((noinline)) void Player::beginVivianHide() {
    setCheckToHitMapSide(false);
    setCheckToHitMapUpper(false);
    chr::FindPart(m_HitShape, ".")->SetGroupMarked(VIVIAN_HIDE_GROUP);
    chr::FindPart(m_HitShape, ".")->SetCollideMask(VIVIAN_HIDE_COLLIDE_MASK);
}

// FAKE: noinline keeps the call in player::EndVivianHide, as beginVivianHide.
__attribute__((noinline)) void Player::endVivianHide() {
    setCheckToHitMapSide(true);
    setCheckToHitMapUpper(true);
    chr::FindPart(m_HitShape, ".")->SetGroupMarked(PLAYER_GROUP);
    chr::FindPart(m_HitShape, ".")->SetCollideMask(PLAYER_COLLIDE_MASK);
}

/** Whether Mario is the paper plane, or still falls while he turns back. */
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

/** Whether Mario turns sideways into Paper Mode right now. */
bool Player::isBeginSlitMode() {
    if (m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    return isState(STATE_SLIT_MODE_START);
}

/** Whether Mario turns back from Paper Mode right now. */
bool Player::isEndSlitMode() {
    if (m_Pera->m_Type == chr::PERA_SLIT) {
        State* state = m_StateManager->m_Current;
        if (state != nullptr && state->m_Id == STATE_SLIT_MODE_END) {
            return true;
        }
    }
    return false;
}

/** Whether Mario is in Paper Mode, and not changing. */
bool Player::isSlitMode() {
    if (m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    return !isState(STATE_SLIT_MODE_START) && !isState(STATE_SLIT_MODE_END);
}

bool Player::isPeraSlit() const {
    return m_Pera->m_Type == chr::PERA_SLIT;
}

bool Player::isRollModeAll() const {
    return m_Pera->m_Type == chr::PERA_ROLL || isState(STATE_ROLL_MODE_START) || isState(STATE_ROLL_MODE_END);
}

/** Whether Mario is the paper plane. */
bool Player::isPlaneMode() const {
    return isState(STATE_PLANE_MODE);
}

/** Whether Mario is the paper tube. */
bool Player::isRollMode() {
    return m_Pera->m_Type == chr::PERA_ROLL;
}

/** Whether Mario faces left; only in Paper Mode and as the tube, else false. */
bool Player::isModeDirLeft() {
    if (isSlitMode() || isBeginSlitMode() || isEndSlitMode()) {
        return m_Direction.isLeft();
    }
    if (isRollMode()) {
        return getStateManager()->m_Roll.dirLeft;
    }
    return false;
}

/** Where the partner follows Mario to. */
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
        return static_cast<state::StyleChange*>(m_StateManager->m_Current)->getNextId() == STATE_JABARA_GRAB;
    }
    return isState(STATE_JABARA_GRAB);
}

bool Player::canAct() {
    if (m_StopWait->isStop() || m_StopWait->request) {
        return false;
    }
    if (m_Flags->action & ACTION_MENU) {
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
    if (m_Flags->action & ACTION_VIVIAN_HIDE) {
        return false;
    }
    if (m_Flags->outside & OUTSIDE_NO_TOUCH_ITEM) {
        return false;
    }
    if (fld::g_Manager->isBattle()) {
        return false;
    }
    // FAKE: the flags pointer is read again after isBattle (a volatile read).
    Flags* flags = *reinterpret_cast<Flags* const volatile*>(&m_Flags);
    u32 event = flags->event;
    if ((event & EVENT_EVENT) && !m_LectureMode) {
        return false;
    }
    return !(event & EVENT_PARTY_CHANGE);
}

// FAKE: always_inline: the game has it written out for each of the four shortcuts.
__attribute__((always_inline)) inline bool Player::isEnableShortcut(bool force, u32 button, bool withKoopa2D, bool quick) {
    if (force) {
        return true;
    }
    if (m_SystemCtrl->type == SYSTEM_CTRL_NONE && canAct() && !m_InDamageEvent &&
        !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent)) {
        if ((isState(STATE_PLANE_MODE) &&
             static_cast<state::PlaneMode*>(m_StateManager->m_States[STATE_PLANE_MODE].get())->m_Step ==
                 state::PLANE_STEP_FLY) ||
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
                        return (m_Key.keys.trigger & KEYS_MENU_ALONE) == button && !(m_Key.disabled & button);
                    }
                }
            }
        }
    }
    return false;
}

bool Player::isEnableShortcut1() {
    return isEnableShortcut(m_ForceShortcut[0], KEY_SHORTCUT_1, false, false);
}

/** Whether the item menu's shortcut works. */
bool Player::isEnableShortcut2() {
    return isEnableShortcut(m_ForceShortcut[1], KEY_SHORTCUT_2, false, false);
}

/** Whether the badge menu's shortcut works. */
bool Player::isEnableShortcut3() {
    return isEnableShortcut(m_ForceShortcut[2], KEY_SHORTCUT_3, false, false);
}

bool Player::isEnableMenu() {
    return isEnableShortcut(m_ForceMenu, KEY_MENU, true, false);
}

/** Whether the journal's shortcut works. */
bool Player::isEnableShortcut4() {
    return isEnableShortcut(m_ForceShortcut[3], KEY_SHORTCUT_4, false, false);
}

bool Player::isEnablePartyAbility() {
    Player* mario = GetMario();
    if (m_SystemCtrl->type == SYSTEM_CTRL_NONE && canAct() && !m_InDamageEvent &&
        !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent) && isOnGround() && !m_DisableCallParty) {
        if (!(m_DisableMenu || m_DisableMenuBy[0] || m_DisableMenuBy[1] || m_DisableMenuForParty) ||
            (m_Party != nullptr && m_Party->m_PartyMemberType == pouch::PARTY_CLOUD &&
             !(mario->m_Flags->action & ACTION_CLOUDA_WIND))) {
            if (party::g_Manager->canStartAbility() || isYoshiRide()) {
                if (!m_DisablePartyAbility && !isState(STATE_OTOTO)) {
                    return true;
                }
            }
        }
    }
    return false;
}

/** Whether Mario may ask the partner for a hint: he stands free, nothing is running and no script forbids it. */
bool Player::isEnableCallPartyHint() {
    if (!(m_Key.keys.mask & KEY_PARTY_HINT) && m_SystemCtrl->type == SYSTEM_CTRL_NONE) {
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
        case pouch::PARTY_CHRISTINE:
            if (g_Manager->m_Param->m_ShellTime > 0.0f) {
                return false;
            }
            [[fallthrough]];
        case pouch::PARTY_CHUCHULINA:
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
    u32 buttons = m_Key.keys.trigger;
    u32 disabled = m_Key.disabled;
    if ((buttons & KEYS_MENU_ALONE) == KEY_PARTY_ABILITY && !(disabled & KEY_PARTY_ABILITY)) {
        return true;
    }
    std::string_view name(m_Style->m_Name);
    if (name.size() != 14 || __builtin_expect(std::memcmp(name.data(), "MarioYoshiRide", 14) != 0, 1)) {
        return false;
    }
    if (__builtin_expect((buttons & KEY_MODE_END) != 0, 0)) {
        // FAKE: `buttons` is read here, so that the two tests stay branches.
        FAKE_USE_VOLATILE(buttons);
        if (!(disabled & KEY_MODE_END)) {
            return true;
        }
    }
    return false;
}

bool Player::isEnableQuickMenu() {
    return isEnableShortcut(m_ForceQuickMenu, KEY_QUICK_MENU, false, true);
}

bool Player::isPlainStage() const {
    s32 type = m_Pera->m_Type;
    bool koopa = m_Koopa2D;
    return type != chr::PERA_BACKGROUND && !koopa;
}

/** Whether Bowser is in the water of a 2D stage. */
bool IsKoopaSwimming(Player* player) {
    return IsKoopaInWater(player);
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
    return pouch::g_PouchData->side == pouch::SIDE_MARIO;
}

void Player::setupHitObj() {
    chr::HitObj* hit = m_HitObj;
    if (hit == nullptr) {
        return;
    }
    hit->offsetY = m_Style->m_HitOffsetY;
    hit->probeRate = 0.110000007f / m_Style->m_HitSize.get_x();
    hit->probeRateWide = 0.77f / m_Style->m_HitSize.get_x();
    hit->jumpParam = m_Jump.data->hitObjParam;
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
    hit->clearPushes();
    hit->prevPos = hit->pos;
    for (s32 i = 0; i < hit->contactCount; i++) {
        hit->contacts[i].reset();
    }
    hit->groundContact.reset();
    hit->m_Rising = false;
    hit->m_Airborne = false;
}

namespace {

/** The groups the NPCs' shapes are in. */
const u32 HIT_OWNER_OBJECT_FLAGS =
    collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT | collision::hit::SHAPE_GROUP_NPC_BODY;

/** The part of a hit's results that belongs to the map mesh, or null. */
collision::result::ResultMeshHit* GetMeshHit(::util::DynamicTuple::DynamicTupleBase* results) {
    if (results == nullptr) {
        return nullptr;
    }
    return static_cast<::collision::result::ResultMeshHit*>(results->Get(typeid(::collision::result::ResultMeshHit)));
}

/** Whether batch instance `groupIdx` of `entry` is visible and not marked uncrushable. */
static inline bool CanCrushGobjInstance(const gfx::GobjManager::ModelEntry& entry, const gfx::models::BatchObj* batch,
                                        s32 groupIdx) {
    if (batch->isHidden()) {
        return false;
    }
    gfx::ModelObj* source = batch->m_Source;
    if (source == nullptr || source->isHidden()) {
        return false;
    }
    const gfx::models::BatchObj::Group& batchGroup = batch->m_Groups[groupIdx];
    if (!source->isShapeVisible(batchGroup.m_Shape)) {
        return false;
    }
    if (batchGroup.m_IsUncrushable) {
        return false;
    }
    const gfx::grass::GrassModel* groupData = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
    if (groupData == nullptr) {
        return false;
    }
    return (groupData->m_Behavior & gfx::grass::GrassModel::BEHAVIOR_NO_CRUSH) == 0;
}

/** Computes the world-space position of `inst` using its source model's shape matrix when present. */
static inline math::Vec3 GetBatchInstanceWorldPos(const gfx::models::BatchObj* batch,
                                                  const gfx::models::BatchObj::Instance& inst) {
    float32x4x4_t bone = batch->m_Source != nullptr
                             ? batch->m_Source->getShapeMatrix(batch->m_Groups[inst.m_Group].m_Shape)._m
                             : nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
    return math::Vec3(nn::util::neon::VectorTransform(inst.m_Matrix._m.val[3], bone));
}

}  // namespace

/**
 * The hammer head's offset over the swing, two keys a frame (frames 0 to 6), before the player's
 * scale and direction.
 */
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
    s32 next = index < 12 ? index + 1 : 12;
    math::Vec3 from(s_HammerHeadPos[index]._v);
    math::Vec3 to(s_HammerHeadPos[next]._v);
    f32 t = key - static_cast<f32>(static_cast<s32>(key));
    f32 rest = 1.0f - t;
    math::Vec3 offset = from * rest + to * t;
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
        m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM;
        // A damage parameter requested meanwhile takes effect now.
        if (m_Flags->event & EVENT_SET_DAMAGE_PARAM_REQUEST) {
            m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM_REQUEST;
            m_Flags->event |= EVENT_SET_DAMAGE_PARAM;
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
        FunctionDecl("damage::toge::callback_func").c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

void Player::startStayEvent() {
    if (isRunning(m_StayEvent)) {
        return;
    }
    m_StayEvent = as::g_Manager->createNamedContext(
        "player_stay", m_ScriptRes.getAs<res::ResScript>()->getScript(), "void player_stay()",
        0, RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(m_StayEvent);
}

/** The partner comes out, with the animation. */
void Player::startPartyHello() {
    if (m_LectureMode || isRunning(m_PartyEvent)) {
        return;
    }
    if (isRunning(m_PartyByeEvent)) {
        as::g_Manager->stopContext(m_PartyByeEvent, true);
        m_PartyByeEvent.reset();
    }
    m_PartyEvent = as::g_Manager->createNamedContext("system_party_hello", as::ScriptHandle(),
                                                     "void party::system_party_hello()",
                                                     0, RUN_CTRL_PARTY, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(m_PartyEvent);
}

/** The partner comes out at once. */
void Player::startPartyHelloImmediate() {
    if (m_LectureMode || isRunning(m_PartyEvent)) {
        return;
    }
    if (isRunning(m_PartyByeEvent)) {
        as::g_Manager->stopContext(m_PartyByeEvent, true);
        m_PartyByeEvent.reset();
    }
    m_PartyEvent = as::g_Manager->createNamedContext("system_party_hello", as::ScriptHandle(),
                                                     "void party::system_party_hello_immediate()", 0, RUN_CTRL_PARTY,
                                                     as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(m_PartyEvent);
}

/** The partner goes away, with the animation. */
void Player::startPartyBye() {
    if (m_LectureMode || isRunning(m_PartyByeEvent)) {
        return;
    }
    if (isRunning(m_PartyEvent)) {
        as::g_Manager->stopContext(m_PartyEvent, true);
        m_PartyEvent.reset();
    }
    m_PartyByeEvent = as::g_Manager->createNamedContext("system_party_bye", as::ScriptHandle(),
                                                        "void party::system_party_bye()",
                                                        0, RUN_CTRL_PARTY, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(m_PartyByeEvent);
}

/** The partner goes away at once. */
void Player::startPartyByeImmediate() {
    if (m_LectureMode || isRunning(m_PartyByeEvent)) {
        return;
    }
    if (isRunning(m_PartyEvent)) {
        as::g_Manager->stopContext(m_PartyEvent, true);
        m_PartyEvent.reset();
    }
    m_PartyByeEvent = as::g_Manager->createNamedContext("system_party_bye", as::ScriptHandle(),
                                                        "void party::system_party_bye_immediate()", 0, RUN_CTRL_PARTY,
                                                        as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(m_PartyByeEvent);
}

void Player::setSubModelAnime(std::string_view name, bool restart) {
    m_SubModel->setMode(SubModel::MODE_SLIT);
    m_SubModel->setAnime(name, restart);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// The states an encounter's stop waits for the end of: the changes of style and paper mode and the charges of the spin
// hammer and the spring jump.
const u32 ENCOUNT_WAIT_STATES = (1u << STATE_STYLE_CHANGE) | (1u << STATE_KAITEN_HAMMER_START) |
                                (1u << STATE_JABARA_JUMP) | (1u << STATE_SHIP_MODE_START) |
                                (1u << STATE_SHIP_MODE_END) | (1u << STATE_SLIT_MODE_START) |
                                (1u << STATE_SLIT_MODE_END) | (1u << STATE_ROLL_MODE_START) |
                                (1u << STATE_ROLL_MODE_END);

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

void Player::forEachModelLoads(const std::function<void(chr::ModelCtrl&)>& func) {
    func(m_ModelLoads);
    SubModel* sub = m_SubModel.get();
    if (sub == nullptr) {
        return;
    }
    func(sub->m_Loads);
    func(sub->m_Loads2);
    func(sub->m_Loads3);
    func(sub->m_Loads4);
}

void Player::onEvent(const chr::ChrEvent& event) {
    if (event.get<chr::color::OnSetBadgeColor>() != nullptr && m_SubModel != nullptr) {
        m_SubModel->replayAnime();
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

namespace {

/** Bowser's splash out of and into the water in the 2D stages, by level. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static inline __attribute__((always_inline)) void PlayKoopaWaterEffect(Player* player) {
    // One call per case: the strings stay in the code (no lookup table of pointers).
    switch (player->getKoopa2DLevel()) {
    case 0:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv0", nullptr, chr::COL_MATERIAL_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 1:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv1", nullptr, chr::COL_MATERIAL_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 2:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv2", nullptr, chr::COL_MATERIAL_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 3:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv3", nullptr, chr::COL_MATERIAL_WATER, nullptr, nullptr, nullptr, false);
        break;
    }
}
}  // namespace

/** Whether Mario is on the ground or falls. */
bool Player::isFalling() {
    State* state = m_StateManager->m_Current;
    if (state != nullptr && (state->m_Id == STATE_FALL || state->m_Id == STATE_AIR_DOWN)) {
        return true;
    }
    return isOnGround();
}

/** Whether Mario counts as standing: always in the states on the ground, never in a jump, else by the floor. */
bool Player::isGrounded() {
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

/**
 * Plays the animation of the approach to a gap in Paper Mode, by MoveWork::slitDepth (none at 0).
 */
void Player::setSlitEnterAnime() {
    const char* anime;
    switch (g_MoveWork.slitDepth) {
    case -1:
        anime = "隙間入る手前1";
        break;
    case -2:
        anime = "隙間入る手前2";
        break;
    case -3:
    case -4:
        anime = "隙間入る手前3";
        break;
    case 1:
        anime = "隙間入る奥1";
        break;
    case 2:
        anime = "隙間入る奥2";
        break;
    case 3:
    case 4:
        anime = "隙間入る奥3";
        break;
    default:
        return;
    }
    changeAnime(anime, 0, 0.0f, false, false);
}

bool Player::isEnableStatusShow() {
    if (m_SystemCtrl->type != SYSTEM_CTRL_NONE || !canAct() || m_DisableMenu || m_DisableMenuBy[0] ||
        m_DisableMenuBy[1] || m_DisableMenuForParty) {
        return false;
    }
    return (m_Key.keys.trigger & KEY_STATUS) && !(m_Key.disabled & KEY_STATUS);
}

bool Player::isLowPriorityStop() {
    StopWait* stop = m_StopWait.get();
    if (!stop->isStop() && !isState(STATE_STOP)) {
        return false;
    }
    s32 type = m_SystemCtrl->type;
    if (type == SYSTEM_CTRL_DAMAGE || (stop->flags & STOP_WAIT_NO_INTERRUPT)) {
        return false;
    }
    return (type == SYSTEM_CTRL_NONE || stop->priority < 200) && stop->priority != 200;
}

/** Whether Mario is in any part of the spring jump. */
bool Player::isJabaraJumpAll() {
    State* state = m_StateManager->m_Current;
    if (state == nullptr) {
        return false;
    }
    switch (state->m_Id) {
    case STATE_JABARA_JUMP:
    case STATE_JABARA_GRAB:
        return true;
    case STATE_STOP:
        if (isPrevState(STATE_JABARA_GRAB)) {
            return true;
        }
        break;
    case STATE_STYLE_CHANGE:
        if (static_cast<state::StyleChange*>(state)->getNextId() == STATE_JABARA_GRAB) {
            return true;
        }
        break;
    default:
        break;
    }
    switch (state->m_Id) {
    case STATE_JUMP:
        if (m_SystemCtrl->partyHelloPending) {
            return true;
        }
        break;
    case STATE_FALL:
        if (m_SystemCtrl->partyHelloPending) {
            return true;
        }
        break;
    case STATE_AIR_UP:
        if (m_SystemCtrl->partyHelloPending) {
            return true;
        }
        break;
    case STATE_AIR_DOWN:
        if (m_SystemCtrl->partyHelloPending) {
            return true;
        }
        break;
    case STATE_JABARA_HIT_FALL:
        return true;
    default:
        break;
    }
    return false;
}

chr::ChrHandle PlayerHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

/**
 * The angle Mario faces against the camera: to the side when seen from the front, turned by 45 degrees from
 * behind.
 */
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

void Player::playInSE() {
    chr::Chr::playInSE();
    if (m_Koopa2D && m_GroundHitIndex == chr::COL_MATERIAL_WATER) {
        PlayKoopaWaterEffect(this);
    }
}

/** Plays the sound of coming out of the water; Bowser also makes a splash. */
void Player::playOutSE() {
    chr::Chr::playOutSE();
    if (m_Koopa2D && m_GroundHitIndex == chr::COL_MATERIAL_WATER) {
        PlayKoopaWaterEffect(this);
    }
}

bool Player::isMoonGravity() {
    if (g_MoveWork.moonGravity) {
        return true;
    }
    std::string_view map = pouch::g_PouchData->mapName.c_str();
    return map == "moo_00" || map == "moo_01" || map == "moo_02" || map == "moo_05" || map == "moo_06" ||
           map == "moo_07";
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

namespace {

/** The rate of Bowser's walking (and running) speed at his level, 1 without a level. */
f32 KoopaWalkSpeedRate(Player* player) {
    const char* name;
    switch (player->getKoopa2DLevel()) {
    case 0:
        name = "KOOPA2D_WALK_SPEED_RATE_LV0";
        break;
    case 1:
        name = "KOOPA2D_WALK_SPEED_RATE_LV1";
        break;
    case 2:
        name = "KOOPA2D_WALK_SPEED_RATE_LV2";
        break;
    case 3:
        name = "KOOPA2D_WALK_SPEED_RATE_LV3";
        break;
    default:
        return 1.0f;
    }
    return GetParameter(name, 0)->m_Float;
}

/** The rate of Bowser's swimming speed at his level, 1 without a level. */
f32 KoopaSwimSpeedRate(Player* player) {
    const char* name;
    switch (player->getKoopa2DLevel()) {
    case 0:
        name = "KOOPA2D_SWIM_SPEED_RATE_LV0";
        break;
    case 1:
        name = "KOOPA2D_SWIM_SPEED_RATE_LV1";
        break;
    case 2:
        name = "KOOPA2D_SWIM_SPEED_RATE_LV2";
        break;
    case 3:
        name = "KOOPA2D_SWIM_SPEED_RATE_LV3";
        break;
    default:
        return 1.0f;
    }
    return GetParameter(name, 0)->m_Float;
}

}  // namespace

/** The walking speed, changed by the moon's gravity and, for Bowser, the water. */
f32 Player::getWalkSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaWalkSpeedRate(this) * m_Style->m_WalkSpeed;
    }
    if (isMoonGravity()) {
        return m_Style->m_WalkSpeed * g_MoveWork.moonSpeedScale;
    }
    return m_Style->m_WalkSpeed;
}

/** The running speed, changed by the moon's gravity and, for Bowser, the water. */
f32 Player::getRunSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaWalkSpeedRate(this) * m_Style->m_RunSpeed;
    }
    if (isMoonGravity()) {
        return m_Style->m_RunSpeed * g_MoveWork.moonSpeedScale;
    }
    return m_Style->m_RunSpeed;
}

f32 Player::getMoveSpeedMax() {
    if (IsKoopaInWater(this)) {
        return KoopaSwimSpeedRate(this) * m_Style->m_SpeedMax;
    }
    if (isMoonGravity()) {
        return m_Style->m_SpeedMax * g_MoveWork.moonSpeedScale;
    }
    // Riding Yoshi with the standing jump, the speed is plain Mario's.
    if (std::string_view(m_Style->m_Name) == "MarioYoshiRide" &&
        std::string_view(m_Jump.data->name) == "mario_jumpstand") {
        return FindPlayerData("NormalMario")->m_SpeedMax;
    }
    return m_Style->m_SpeedMax;
}

bool Player::isEnableEncount() {
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return false;
    }
    Flags* flags = m_Flags.get();
    u32 action = flags->action;
    if (action & ACTION_MENU) {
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
    State* state = m_StateManager->m_Current;
    if (state != nullptr && state->m_Id == STATE_JABARA_GRAB) {
        return false;
    }
    if (action & ACTION_VIVIAN_HIDE) {
        return false;
    }
    if (flags->outside & OUTSIDE_NO_ENCOUNT) {
        return false;
    }
    if ((flags->event & EVENT_EVENT) && !m_LectureMode) {
        return false;
    }
    return !(flags->event & EVENT_PARTY_CHANGE);
}

/** The attributes of the map's faces the player's hit shape goes through, by his form, state and side. */
u64 Player::getCollisionMask() {
    u64 mask = g_MoveWork.fallProof ? COL_FLAG_IGNORE_PLAYER_MASK | COL_FLAG_IGNORE_OUTLINE : COL_FLAG_IGNORE_PLAYER_MASK;
    State* state = m_StateManager->m_Current;
    if (state != nullptr && state->m_Id == STATE_PLANE_MODE) {
        mask = (mask & ((COL_FLAG_IGNORE_PLAYER_MASK | COL_FLAG_IGNORE_OUTLINE) & ~ATTRIBUTE_PLANE_SOLID)) |
               ATTRIBUTE_PLANE_THROUGH;
    }
    s32 type = m_Pera->m_Type;
    if (type == chr::PERA_SLIT) {
        if (state == nullptr || (state->m_Id & ~1) != STATE_SLIT_MODE_START) {
            mask = (mask & ~ATTRIBUTE_SLIT_SOLID) | ATTRIBUTE_SLIT_THROUGH;
        }
    }
    if (type == chr::PERA_ROLL) {
        mask = (mask & ~ATTRIBUTE_ROLL_SOLID) | ATTRIBUTE_ROLL_THROUGH;
    }
    if (type == chr::PERA_SHIP) {
        // Without the attribute of what stops only the ship (bit 41) and the water's surface (bit 31), which it floats
        // on; bit 30 is set right after, and those from 58 up are never set.
        mask = (mask & 0x3fffdff3fffffffull) | ATTRIBUTE_SHIP_THROUGH;
    }
    if (isJabaraJumpAll() &&
        (state == nullptr || (state->m_Id != STATE_JABARA_JUMP && state->m_Id != STATE_JABARA_GRAB))) {
        mask = (mask & ~ATTRIBUTE_JABARA_JUMP_SOLID) | ATTRIBUTE_JABARA_JUMP_THROUGH;
    }
    if (state != nullptr) {
        if (state->m_Id == STATE_JABARA_GRAB) {
            mask = (mask & ~ATTRIBUTE_JABARA_GRAB_SOLID) | ATTRIBUTE_JABARA_GRAB_THROUGH;
        }
        if (state->m_Id == STATE_KAITEN_HAMMER_SWING) {
            mask |= ATTRIBUTE_KAITEN_HAMMER_THROUGH;
        }
    }
    if (m_Koopa2D && getKoopa2DLevel() >= 1) {
        mask |= COL_FLAG_IGNORE_KAKURE;
    }
    if (pouch::g_PouchData->side == pouch::SIDE_KOOPA) {
        mask = (mask & ~ATTRIBUTE_KOOPA_SOLID) | ATTRIBUTE_KOOPA_THROUGH;
    }
    if (g_MoveWork.slitOutTime > 0.0f) {
        mask &= ~ATTRIBUTE_SLIT_OUT_SOLID;
    }
    return mask;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

namespace {

}  // namespace

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "global/c_collision_scene.h"

namespace wld {
namespace fld {
namespace player {

// The faces the search for a recover position goes through.
const u64 RECOVER_COLLISION_MASK = COL_FLAG_IGNORE_PLAYER_MASK;
// The kinds of the floors the player is not put back on.
// Unknown: what the kinds of the bits 23 and 40 are.
const u64 RECOVER_UNSAFE_ATTRIBUTES = COL_FLAG_TOGE_FALL | COL_FLAG_IGNORE_KAKURE | 1ull << 23 |
                                      COL_FLAG_IGNORE_WATERSURFACE | COL_FLAG_IGNORE_OUTLINE | 1ull << 40 |
                                      collision::hit::COL_FLAG_ABYSS;

/**
 * Whether `pos` is no place to put the player back: nothing under it within 1.2, too steep a
 * floor, an unsafe floor or a map object partners do not stand on. `ground` gets the floor's
 * position when it is a good place.
 */
bool IsBadRecoverPos(const math::Vec3& pos, math::Vec3* ground) {
    CollisionSegment segment;
    segment.m_Start = pos + math::Vec3(0.0f, 1.2f, 0.0f);
    segment.m_End = pos + math::Vec3(0.0f, -1.2f, 0.0f);
    CollisionResult result;
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
        tree->checkSegmentScene(
            segment, &result, ListOf(filter), nullptr, RECOVER_COLLISION_MASK, 0);
    }
    if (result.m_Object == nullptr) {
        return true;
    }
    f32 normalY = result.m_Hit.m_Normal.get_y();
    if (collision::dbg::g_DebugFlag.m_FloorNormalY >= normalY) {
        return true;
    }
    // The object hit is named by the name of the character it belongs to.
    mobj::Mobj* mobj = nullptr;
    {
        std::string name(static_cast<const char*>(result.m_Object));
        auto& list = mobj::g_Manager->m_ChrList;
        const char* key = name.c_str();
        for (chr::Chr& chr : list) {
            if (std::strcmp(chr.m_Name, key) == 0) {
                mobj = chr::DynamicCast<mobj::Mobj>(&chr);
                break;
            }
        }
    }
    if (mobj != nullptr && mobj->m_Dispos != nullptr && mobj->m_Dispos->noPartyStand) {
        return true;
    }
    // The low byte is the floor's material.
    switch (static_cast<u8>(result.m_Hit.m_PartWord)) {
    case COL_MATERIAL_LAVA:
    case COL_MATERIAL_OIL:
    case COL_MATERIAL_THORN:
    case COL_MATERIAL_REALOIL:
        return true;
    default:
        break;
    }
    if (result.m_Hit.m_Attribute & RECOVER_UNSAFE_ATTRIBUTES) {
        return true;
    }
    if (ground != nullptr) {
        *ground = result.m_Hit.m_Pos;
    }
    return false;
}

// FAKE: always_inline: the game has Chr::changeMotion inlined in onAnimeEvent, setKoopa2DMode and
// toRollModeImmediate.
__attribute__((always_inline)) static inline void ChangeMotionInline(chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource != nullptr &&
        std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) != 0) {
        chr->m_ModelLoads.m_MotionName.assign(name);
        chr->m_ModelLoads.reload();
    }
}

/** Mario is the paper tube at once, with the muffled music of the mode. */
void Player::toRollModeImmediate() {
    ChangeMotionInline(this, "ロールモード");
    m_StyleFlags |= chr::STYLE_ROLL_MODE;
    if (m_Pera != nullptr) {
        m_Pera->update();
    }
    if (m_DisablePaperModeBgmControl) {
        return;
    }
    f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_IN")->value.f;
    snd::g_GogoS->SetMonoPeraEffectParam(0.5f, 0.0f, fade);
    snd::slot::SetVolume("BGM", 0.7f, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
    f32 lpf = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
    snd::slot::SetLPFEx("AMB_Master", lpf, snd::data::GetDefineData("SND_FADE_ROLLMODE_IN")->value.f);
}

/** The model faces as its set allows after a change of motion (as Chr::onAnimeEvent). */
static void ApplyPeraType(Player* player) {
    if (player->m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && player->m_ModelLoads.hasBackModel()) {
        player->m_Direction.setPeraType(chr::PeraType_HaveBackModel);
    } else {
        player->m_Direction.setPeraType(chr::PeraType_Normal);
    }
    player->m_Direction.m_CheckFront = player->m_ModelLoads.hasBackModel();
    player->m_Direction.m_FrontOnly = player->m_ModelLoads.hasNoBackModel();
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Player::applyEntryMode() {
    if (pouch::g_PouchData->entryMode == ENTRY_MODE_PAPER) {
        ChangeMotionInline(this, "ペーパーモード");
        m_StyleFlags |= chr::STYLE_SLIT_MODE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        if (!m_DisablePaperModeBgmControl) {
            f32 fadeIn = snd::data::GetDefineData("SND_FADE_PERAMODE_IN")->value.f;
            snd::g_GogoS->SetMonoPeraEffectParam(0.5f, 0.0f, fadeIn);
        }
    }
    bool bye = pouch::g_PouchData->entryMode == ENTRY_MODE_ROLL;
    if (bye) {
        toRollModeImmediate();
    }
    if (pouch::g_PouchData->entryMode == ENTRY_MODE_SHIP) {
        ChangeMotionInline(this, "ボートモード");
        m_StyleFlags |= chr::STYLE_SHIP_MODE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        ApplyPeraType(this);
        SetGoldTextureInline(this);
        if (!m_DisablePaperModeBgmControl) {
            snd::slot::SetVolume("BGM", 0.7f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
            f32 lpf = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
            snd::slot::SetLPF("BGM", lpf, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
        }
        bye = true;
    }
    if (pouch::g_PouchData->entryMode == ENTRY_MODE_YOSHI) {
        ChangeMotionInline(this, "チビヨッシー");
        m_StyleFlags |= chr::STYLE_YOSHI_RIDE;
        if (m_Pera != nullptr) {
            m_Pera->update();
        }
        ApplyPeraType(this);
    }
    // The partner leaves while the player is in a paper mode, and comes back otherwise.
    if (bye) {
        m_PartyByeEvent = as::g_Manager->createNamedContext("updatePartyIsBye", as::ScriptHandle(),
                                                            "void party::updatePartyIsBye()",
                                                            0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
    } else {
        m_PartyByeEvent = as::g_Manager->createNamedContext("updatePartyIsHello", as::ScriptHandle(),
                                                            "void party::updatePartyIsHello()",
                                                            0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
    }
    as::g_Manager->executeContext(m_PartyByeEvent);
}

/** Helper for Player::playStampSE() so update()'s lambda stays $_0. */
static inline bool IsBadgeEquipped(const pouch::PouchData* pouch, const char* id) {
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == id) {
            count++;
        }
    }
    return count != 0;
}

/** The sound of the Attack FX badge `kind` (R, Y, B, G, P); `name` is left as it is for any other kind. */
static inline void SetPikkyoronSE(std::string& name, s32 kind) {
    switch (kind) {
    case 0:
        name = "SE_MAR_Badge_PikkyoronA";
        break;
    case 1:
        name = "SE_MAR_Badge_PikkyoronB";
        break;
    case 2:
        name = "SE_MAR_Badge_PikkyoronC";
        break;
    case 3:
        name = "SE_MAR_Badge_PikkyoronD";
        break;
    case 4:
        name = "SE_MAR_Badge_PikkyoronE";
        break;
    }
}

/** The step sound of a worn Attack FX badge, one of them at random when there are more. */
void Player::playStampSE() {
    std::vector<s32> kinds;
    if (IsBadgeEquipped(pouch::g_PouchData, "ITEM_BADGE_PIKKYORO_R")) {
        kinds.push_back(0);
    }
    if (IsBadgeEquipped(pouch::g_PouchData, "ITEM_BADGE_PIKKYORO_Y")) {
        kinds.push_back(1);
    }
    if (IsBadgeEquipped(pouch::g_PouchData, "ITEM_BADGE_PIKKYORO_B")) {
        kinds.push_back(2);
    }
    if (IsBadgeEquipped(pouch::g_PouchData, "ITEM_BADGE_PIKKYORO_G")) {
        kinds.push_back(3);
    }
    if (IsBadgeEquipped(pouch::g_PouchData, "ITEM_BADGE_PIKKYORO_P")) {
        kinds.push_back(4);
    }
    if (kinds.size() == 0) {
        return;
    }
    std::string name;
    const s32* kind = &kinds[0];
    if (kinds.size() >= 2) {
        s32 index = 0;
        s32 count = static_cast<s32>(kinds.size());
        if (count != 0) {
            std::uniform_int_distribution<s32> dist(0, std::abs(count) - 1);
            index = dist(math::g_RandomEngine);
        }
        kind = &kinds[index];
    }
    SetPikkyoronSE(name, *kind);
    if (!name.empty()) {
        playSE(name.c_str(), 1.0f, 0.0f);
    }
}

/** The object of a model as a paper character, or null when it is none. */
static inline gfx::models::PeraChara* CastPeraChara(base::ModelUnit* unit) {
    const std::type_info& type = GetTypeInfo(unit);
    void* obj = unit->obj;
    return type == typeid(gfx::models::PeraChara)
               ? static_cast<gfx::models::PeraChara*>(obj)
               : nullptr;
}

/** Turns the white back of the paper on or off for all of the model's objects. */
static inline void SetWhiteBackValue(base::Model* model, bool enable) {
    u32 prevObj = model->m_CurrentObj;
    for (s32 i = 0; i < static_cast<s32>(model->m_Objs.size()); i++) {
        model->m_CurrentObj = static_cast<u32>(i);
        if (model->m_Objs.empty()) {
            continue;
        }
        gfx::models::PeraChara* p = CastPeraChara(model->m_Objs[i]);
        if (p != nullptr && !p->m_KeepsYFlipBits) {
            if (p->m_UsesWhiteBackValue != enable) {
                p->m_FirstCalcFlags[2] = true;
            }
            p->m_UsesWhiteBackValue = enable;
            p->m_WhiteBackValue = 0.0f;
        }
    }
    model->m_CurrentObj = prevObj;
}

/** The star effect with the key it has in ModelObj::m_Components. */
struct StarEffectKey : gfx::StarEffectComponent {
    static const u16 KIND = 0x1a;
};

/** The pera object shown now (the model's current object as a PeraChara, or null). */
static inline gfx::models::PeraChara* CurrentPeraChara(Player* player) {
    base::Model* model = player->m_ModelLoads.m_Model.operator->();
    base::ModelUnit* const* objs = model->m_Objs.data();
    u32 idx = model->m_CurrentObj;
    // FAKE: the annotation keeps the cast's result a value of its own.
    return reinterpret_cast<gfx::models::PeraChara*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(CastPeraChara(objs[idx])), "fake"));
}

/** Shows the paper's back in white while Mario is a shadow, then the character's steps. */
void Player::updateModel() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (pouch::g_PouchData->kagemarioMode) {
        if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && !CurrentPeraChara(this)->m_UsesWhiteBackValue) {
            SetWhiteBackValue(m_ModelLoads.m_Model.get(), true);
        }
    } else if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && CurrentPeraChara(this)->m_UsesWhiteBackValue) {
        SetWhiteBackValue(m_ModelLoads.m_Model.get(), false);
    }
    Chr::updateModel();
}

/** The component T of a model, or null. */
// FAKE: a function of this file for gfx::FindComponent, which also passes on a null model.
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

/** The steps before the drawing: the offset, the paper models and what they play. */
void Player::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    m_DispOffsetPos = m_SystemCtrl->dispOffsetPos;
    if (m_DisablePartyAbility) {
        m_Dir = m_DisablePartyAbilityDir;
        applyDir(true, false);
    }
    Chr::updateBefore();

    SubModel* sub = m_SubModel.get();
    if (m_StateManager->m_Current != nullptr && m_StateManager->m_Current->m_Id == STATE_HAMMER) {
        sub->m_AnimeChannels = 2;
    } else {
        sub->m_AnimeChannels = 1;
        if (!sub->m_Loads4.m_AnimeNames[1].empty()) {
            sub->m_Loads4.m_AnimeNames[1] = "";
            sub->m_Loads4.m_Model.get()->destroyAnime(1);
        }
    }

    auto current = m_ModelLoads.m_Model.get()->m_CurrentObj;
    const char* modelName = m_ModelLoads.m_MotionSource->m_Files[current].m_Name;
    std::string_view name(modelName);
    bool hasAnime = m_SubModel->hasAnime(name);
    m_SubModel->setAnimeEnabled(hasAnime);
    sub = m_SubModel.get();
    applySystemFlag(&sub->m_Loads);
    applySystemFlag(&sub->m_Loads2);
    applySystemFlag(&sub->m_Loads3);
    applySystemFlag(&m_SubModel->m_Loads4);
    m_SubModel->update(m_ModelLoads, m_Pera->m_Type == chr::PERA_SLIT);

    if (m_Pera->m_Type == chr::PERA_ROLL) {
        if ((m_StateManager->m_Current == nullptr || m_StateManager->m_Current->m_Id != STATE_ROLL_MODE_END) &&
            m_StopWait->stopped && !m_StopWait->restarting && !fld::g_Manager->isBattle()) {
            getStateManager()->m_Roll.follow(this);
        }
    }

    chr::StyleMode* pera = m_Pera.get();
    if (m_LockHammerDir) {
        m_Dir = m_LockHammerDirValue;
    }

    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 type = pera->m_Type;
    if (gfx::AfterReflectionComponent* reflect = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        gfx::AfterReflectionCore* setting = reflect->m_Setting.get();
        setting->m_Enable = type != chr::PERA_ROLL;
        if (setting->m_Link != nullptr) {
            setting->m_Link->m_Target->m_Enable = type != chr::PERA_ROLL;
        }
    }

    obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 peraType = m_Pera->m_Type;
    if (gfx::AfterReflectionComponent* reflect = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        if (reflect->m_Link != nullptr) {
            reflect->m_Link->m_Target->m_Show = peraType != chr::PERA_SLIT;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// FAKE: weak, so that cases::Obj::checkPlayer reads its flags again after the call.
__attribute__((weak)) bool Player::isFree() {
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request || m_InDamageEvent || isRunning(m_DamageEvent) ||
        isRunning(m_SystemCtrlEvent) || pouch::g_PouchData->hp <= 0) {
        return false;
    }
    if (IsWinOpening()) {
        return false;
    }
    if (m_Flags->event & (EVENT_PARTY_CHANGE | EVENT_EVENT)) {
        return false;
    }
    // Not while the player leaves by a map link.
    return (fld::g_Manager->m_MaplinkManager->m_Flags & maplink::Manager::FLAG_EXIT) == 0;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "dbg/draw_manager.h"
#include "nn/util/util_Color.h"

#include "gfx/lct/locator.h"

namespace wld {
namespace fld {
namespace player {

/** The footstep sound the model's animation asked for this frame. */
void Player::updateFootstepSE() {
    snd::Handle soundSignal = m_ModelLoads.m_Model.get()->m_SoundSignal;
    if (!soundSignal.isValid()) {
        return;
    }
    snd::SoundSignal* signal = static_cast<snd::SoundSignal*>(soundSignal.GetPtr());
    if (signal->m_LastFrame == 1) {
        u32 material = getFootMaterial();
        std::string modelName = chr::FindModelName(std::string(m_ModelName));
        if (m_FootstepSESub) {
            signal = static_cast<snd::SoundSignal*>(soundSignal.GetPtr());
            playMaterialSE(signal->m_LastLabel, modelName.c_str(), material, false,
                           m_FootstepSEVolume, m_FootstepSELpf);
        }
    }
    signal = static_cast<snd::SoundSignal*>(soundSignal.GetPtr());
    signal->m_LastFrame = 0;
    signal->m_LastLabel[0] = '\0';
    signal->m_LastName[0] = '\0';
}

/**
 * The footstep effect the model's animation asked for. For Bowser in his 2D stages, out of the water, it is placed at
 * the effect locator (or the model) as it is, not turned as other characters' effects are.
 */
void Player::updateSignalEffect() {
    if (!m_Koopa2D) {
        Chr::updateSignalEffect();
    }
    if (!m_Koopa2D) {
        return;
    }
    {
        math::Vec3 pos = m_Position;
        if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return;
        }
    }
    snd::Handle signal = m_ModelLoads.m_Model->m_EffectSignal;
    if (!signal.isValid()) {
        return;
    }
    u32 material = getFootMaterial();
    const std::string& footModel = m_ModelName;
    std::string model = chr::FindModelName(std::string(footModel));
    if (signal.Get<snd::EffectSignal>()->m_DebugState == 1 && m_FootstepEffect) {
        if (!m_EffectLctName.empty()) {
            gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
            s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, m_EffectLctName.c_str());
            if (bone >= 0) {
                m_EffectMtx = math::Mtx43(locators->m_Skeleton->GetWorldMtxArray()[bone]._m);
            } else {
                m_EffectMtx = math::Mtx43(m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m);
            }
        } else {
            m_EffectMtx = math::Mtx43(m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m);
        }
        std::string name;
        signal.GetPtr();
        name.assign(signal.Get<snd::EffectSignal>()->m_DebugName);
        playMaterialEffect(name.c_str(), model.c_str(), material, &m_EffectMtx, nullptr, nullptr, false);
    }
    snd::EffectSignal* sig = signal.Get<snd::EffectSignal>();
    sig->m_DebugState = 0;
    sig->m_DebugName[0] = '\0';
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "wld/res/manager.h"

namespace wld {
namespace fld {
namespace player {

namespace {

/** The key state all characters share, made at the first use. */
chr::KeyControl* GetSharedKeys() {
    chr::KeyField** holder = chr::g_KeyFieldHolder;
    if (holder == nullptr) {
        holder = new chr::KeyField*;
        *holder = nullptr;
        chr::g_KeyFieldHolder = holder;
    }
    if (*holder == nullptr) {
        *holder = new chr::KeyField();
    }
    return *chr::g_KeyFieldHolder;
}

/** The state machine is the first object the constructor makes, after the shared keys. */
PlayerStateManager* NewStateManager(Player* player) {
    player->m_Key.shared.control = GetSharedKeys();
    return new PlayerStateManager(player);
}

/** New stick levels: 0.15 for walking, 0.75 for running. */
StickParam* NewStickParam() {
    StickParam* param = new StickParam();
    param->walkLevel = 0.15f;
    param->runLevel = 0.75f;
    return param;
}

/** A new hammer, not swinging. */
Hammer* NewHammer() {
    Hammer* hammer = new Hammer;
    hammer->reset();
    return hammer;
}

/** A new T, owned by a pointer returned in the member's own storage. */
template <class T>
std::unique_ptr<T> NewUnique() {
    return std::unique_ptr<T>(new T);
}

/** Zeroes the members from `first` up to `last` (not included). */
// FAKE: the original clears each of these runs with one memset.
template <class T, class U>
inline void ClearMembers(T* first, U* last) {
    __builtin_memset(static_cast<void*>(first), 0, reinterpret_cast<char*>(last) - reinterpret_cast<char*>(first));
}

/** The work of the player's system control, cleared. */
// FAKE: SystemCtrl's first values are set in two steps, for the order of the stores.
SystemCtrl* NewSystemCtrl() {
    SystemCtrl* ctrl = static_cast<SystemCtrl*>(::operator new(sizeof(SystemCtrl)));
    ctrl->stickOnPrev = false;
    ctrl->stickAnglePrev = 0.0f;
    ctrl->pushBoost = 0.0f;
    ClearMembers(&ctrl->downDokanName, &ctrl->onDownDokan);
    ctrl->stickOn = false;
    ClearMembers(&ctrl->stickAngle, &ctrl->fallLimitY);
    ctrl->fallLimitY = __builtin_inff();
    // FAKE: cleared again with the members after it; only its address is computed here.
    ctrl->downDokanWait = 0.0f;
    // FAKE: the annotation keeps this store out of the clear of the members before it.
    ctrl->type = __builtin_annotation(0, "fake");
    ctrl->blinkCount = 0;
    ctrl->blinkBusy = false;
    ClearMembers(&ctrl->reserved_150, &ctrl->pad_158);
    ClearMembers(&ctrl->reserved_1e4, &ctrl->pad_1e6);
    ClearMembers(&ctrl->reserved_204, &ctrl->reserved_20c);
    ctrl->onDownDokan = false;
    ctrl->downDokanEntered = false;
    ClearMembers(&ctrl->floorOffset, &ctrl->cameraSlack);
    return ctrl;
}

/** The rest, a range at a time; the pointer is returned in the member's own storage (see NewUnique). */
std::unique_ptr<SystemCtrl> ClearSystemCtrl(SystemCtrl* ctrl) {
    ClearMembers(&ctrl->moveVec, &ctrl->type);
    ClearMembers(&ctrl->reserved_90, &ctrl->pushBoost);
    ClearMembers(&ctrl->dispOffsetPos, &ctrl->pad_145);
    ClearMembers(&ctrl->reserved_160, &ctrl->pad_181);
    ClearMembers(&ctrl->pos, &ctrl->pad_1c2);
    ClearMembers(&ctrl->reserved_1e8, &ctrl->pad_201);
    ctrl->reserved_20c = true;
    ctrl->hammerPrevStick = false;
    ClearMembers(&ctrl->downDokanWait, ctrl + 1);
    return std::unique_ptr<SystemCtrl>(ctrl);
}

/** Forgets the last damage. Always returns false. */
// FAKE: the damage event's members are set again right after they are constructed, for the order of the stores.
bool ClearDamageEvent(Player* player) {
    player->m_InDamageEvent = false;
    player->m_DamageType = 0;
    player->m_DamageEvent.m_Index = as::HandlePtr::INVALID_INDEX;
    player->m_DamageEvent.m_Serial = 0;
    player->m_DamageEvent.m_Ptr = nullptr;
    player->m_DamageChr.m_Index = ::util::HANDLE_INDEX_NONE;
    player->m_DamageChr.m_Type = ::util::HANDLE_TYPE_NONE;
    player->m_DamageChr.m_Serial = 0;
    player->m_DamageChr.m_Object = nullptr;
    return false;
}

}  // namespace

Player::Player(Manager* manager)
    : chr::Chr(GetOwner(manager), nullptr),
      m_DisableJump(SwitchOff()),
      m_DisableSysAnime(SwitchOff()),
      m_StateManager(NewStateManager(this)),
      m_Style(NewUnique<PlayerStyle>()),
      m_SystemCtrl(ClearSystemCtrl(NewSystemCtrl())),
      m_StickParam(NewStickParam()),
      m_Flags(new Flags),
      m_Hammer(NewHammer()),
      m_StopWait(new StopWait),
      m_Star(ClearDamageEvent(this)),
      m_SubModel(new SubModel) {
    setWorkCount(16);
}

Player::~Player() {
    if (m_ScriptRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_ScriptRes.get()));
    }
    if (m_PartyScriptRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_PartyScriptRes.get()));
    }
}

/** The part `name` of `shape`. */
static collision::hit::ShapeObj* FindHitPart(collision::object::ObjRoot* shape, std::string_view name) {
    return shape->FindShape(name);
}

// The group of Bowser's fire breath and the groups it meets.
const u32 BREATH_GROUP = collision::hit::SHAPE_GROUP_ATTACK;
const u32 BREATH_COLLIDE_MASK = collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_MOBJ_MESH |
                                collision::hit::SHAPE_GROUP_ITEM | collision::hit::SHAPE_GROUP_MAP |
                                collision::hit::SHAPE_GROUP_NPC_HAMMER_HIT;

void Player::setupStyle() {
    if (m_UpdateEnabled) {
        return;
    }
    u8 side = pouch::g_PouchData->side;
    if (side == pouch::SIDE_PEACH) {
        *m_Style = *FindPlayerData("Peach");
    } else if (side == pouch::SIDE_KOOPA) {
        *m_Style = *FindPlayerData("Koopa");
        // Bowser's breath: two boxes, both off until the breath state turns them on.
        // FAKE: the box is built as a collision::shape::OBB and not as an ObjRoot::Box, whose constructor
        // clears it first.
        collision::shape::OBB obb;
        obb.extent = math::Vec3(12.5f, 6.5f, 3.0f);
        obb.matrix = math::Mtx43::Identity();
        const collision::object::ObjRoot::Box& box = reinterpret_cast<const collision::object::ObjRoot::Box&>(obb);
        m_HitShape->addBox("breath_hit", box, BREATH_GROUP, BREATH_COLLIDE_MASK);
        FindHitPart(m_HitShape, "breath_hit")->m_BlocksMask = 0;
        FindHitPart(m_HitShape, "breath_hit")->m_Enabled = false;
        m_HitShape->addBox("breath_hit_nemoto", box, BREATH_GROUP, BREATH_COLLIDE_MASK);
        FindHitPart(m_HitShape, "breath_hit_nemoto")->m_BlocksMask = 0;
        FindHitPart(m_HitShape, "breath_hit_nemoto")->m_Enabled = false;
    } else {
        *m_Style = *FindPlayerData("NormalMario");
    }
    m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
    if (m_GroundInfo != nullptr) {
        delete m_GroundInfo;
        m_GroundInfo = nullptr;
    }
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    setupHitObj();
    m_HitObjMode = 0;
    m_StateManager->change(STATE_IDLE);
    m_UpdateEnabled = true;
}

/**
 * Whether `target` is good ground to put the player back on: the point and the four points half a unit around
 * it are all good (`out` gets where the point stands).
 */
static bool IsGoodRecoverPos(const math::Vec3& target, math::Vec3* out) {
    math::Vec3 ground;
    math::Vec3 pos = target;
    if (IsBadRecoverPos(pos, &ground) ||
        IsBadRecoverPos(pos + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) ||
        IsBadRecoverPos(pos + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) ||
        IsBadRecoverPos(pos + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) ||
        IsBadRecoverPos(pos + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
        return false;
    }
    if (out != nullptr) {
        *out = ground;
    }
    return true;
}

/**
 * Where Mario comes back to after a fall: the last safe place, moved up to 1.3 units away from walls and
 * edges.
 */
math::Vec3 Player::getRecoverPos() {
    math::Vec3 push = fld::item::SetupZeroPos();
    math::Vec3 result = fld::item::SetupZeroPos();
    s32 count = 0;
    math::Vec3 pos = m_RecoverPos;
    math::Vec3 up(0.0f, 1.5f, 0.0f);
    math::Vec3 start;
    start = pos + up;
    // Sixteen directions around the recover position: the free ones whose ground is good push
    // the position away from the walls.
    for (u32 i = 0; i < 16; i++) {
        // The step of 1.3 units turned to the i-th direction.
        math::Vec3 dir(0.0f, 0.0f, 1.3f);
        math::RotateDir(dir, static_cast<f32>(i) * 0.0625f * 360.0f);
        math::Vec3 offset = fld::item::SetupZeroPos();
        offset = dir;
        math::Vec3 end = pos + offset;
        CollisionSegment segment;
        segment.m_Start = start;
        segment.m_End = end + up;
        CollisionResult hit;
        if (g_CollisionScene->checkSegment(&hit, segment, nullptr, getCollisionMask())) {
            continue;
        }
        if (IsGoodRecoverPos(end, nullptr)) {
            count++;
            push += offset;
        }
    }
    if (count > 0) {
        push = push / static_cast<f32>(count);
        if (push.LengthSquared() > 1.0f) {
            push.Normalize();
        }
        math::Vec3 offset = push * 1.3f;
        math::Vec3 end;
        end = pos + offset;
        CollisionSegment segment;
        segment.m_Start = start;
        segment.m_End = end + up;
        CollisionResult hit;
        if (!g_CollisionScene->checkSegment(&hit, segment, nullptr, getCollisionMask()) &&
            IsGoodRecoverPos(end, &result)) {
            return result;
        }
    }
    return m_RecoverPos;
}

/** The character's paper shows its front face. */
static inline bool IsFrontFace(const chr::Chr& chr) {
    const chr::Direction& d = chr.m_Direction;
    if (chr::PeraCalculator* pera = d.m_Pera.get()) {
        return pera->getSide() == 1 || pera->getSide() == 0 || pera->getSide() == 4;
    }
    if (d.m_PeraType != chr::PeraType_FixFront) {
        return d.m_FlipDir > 0.0f;
    }
    return (d.m_Flags & chr::DIRECTION_FRONT) != 0;
}

/**
 * Moves Mario, and the offset he is drawn with; then the hit shapes of the fire breath and the others turn
 * with him.
 */
void Player::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    g_Manager->m_Param->update();
    Chr::updateMove();
    m_SystemCtrl->moveDiff = m_Position - m_SetPos;
    if (m_SystemCtrl->dispOffsetTime > 0.0f) {
        f32 t = 2.0f / m_SystemCtrl->dispOffsetTime;
        if (t >= 1.0f) {
            m_SystemCtrl->dispOffsetPos = m_SystemCtrl->dispOffsetMove;
            m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
            m_SystemCtrl->dispOffsetTime = 0.0f;
        } else {
            math::Vec3 pos = m_SystemCtrl->dispOffsetPos;
            m_SystemCtrl->dispOffsetPos = pos + (m_SystemCtrl->dispOffsetMove - pos) * t;
            m_SystemCtrl->dispOffsetTime -= 2.0f;
        }
    }
    if (auto* hitObj = m_HitObj) {
        std::memset(&hitObj->ringChecked, 0, 8);
        hitObj->noStepPass = false;
        hitObj->groundRingRadius = m_Style->m_GroundRingRadius;
        hitObj->noStepPass =
            (m_SystemCtrl->moveDiff.get_x() != 0.0f || m_SystemCtrl->moveDiff.get_z() != 0.0f);
    }
    if (collision::dbg::g_DebugFlag.m_EllipseTest && m_Pera->m_Type != chr::PERA_ROLL &&
        !isState(STATE_ROLL_MODE_END)) {
        m_HitObj->slopeTime = -m_ModelLoads.m_Model->getCamAngle();
        m_HitObj->slopeSet = false;
    }

    f32 breathTime =
        static_cast<state::KoopaBreath*>(m_StateManager->m_States[STATE_KOOPA_BREATH].get())->m_Time;
    f32 breathLen = math::intplGetValue(math::MOVE_TYPE_LINEAR, g_MoveWork.breathLen, 1.0f, breathTime,
                                        g_MoveWork.breathTime);
    f32 breathHeight = math::intplGetValue(math::MOVE_TYPE_LINEAR, g_MoveWork.breathHeight, 1.0f, breathTime,
                                           g_MoveWork.breathTime);
    s32 dir = m_Direction.isLeft() ? -1 : 1;
    f32 koopaScale = 1.0f;
    if (m_Koopa2D) {
        switch (getKoopa2DLevel()) {
        case 0:
            koopaScale = 0.3f;
            break;
        case 1:
            koopaScale = 1.0f;
            break;
        case 2:
            koopaScale = 1.4f;
            break;
        case 3:
            koopaScale = 3.1f;
            break;
        }
    }
    math::Vec3 baseSize = math::Vec3(12.5f, 6.7f, 3.0f) * koopaScale;

    collision::hit::ShapeObj* breathShape = m_HitShape->FindShape("breath_hit");
    if (breathShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        breathShape->MarkChanged();
        collision::shape::YAOBB& box = breathShape->GetShape<collision::shape::YAOBB>();
        f32 t = math::intplGetValue(math::MOVE_TYPE_LINEAR, 0.0f, 1.0f,
                                    std::fmin(std::fmax(breathLen - 0.5f, 0.0f), 0.5f), 0.5f);
        f32 hx = t * baseSize.get_x() * 0.5f;
        math::Vec3 size = baseSize;
        size.set_x(hx);
        size.set_y(breathHeight * baseSize.get_y());
        math::Vec3 pos = math::Vec3(baseSize.get_x() * 0.5f + hx * 0.5f, size.get_y() * 0.5f, 0.0f) +
                         math::Vec3(2.5f, 0.1f, 0.0f) * koopaScale;
        pos.set_x(static_cast<f32>(dir) * pos.get_x());
        if (breathLen < 0.5f) {
            size *= 0.0f;
            pos = math::Vec3(static_cast<f32>(dir) * 2.5f, 0.1f, 0.0f);
        }
        math::Vec3 extent = size / 2.0f;
        box.extent = extent;
        box.matrix.Set(math::Vec3(1.0f, 0.0f, 0.0f), math::Vec3(0.0f, 1.0f, 0.0f), math::Vec3(0.0f, 0.0f, 1.0f),
                       pos);
    }

    collision::hit::ShapeObj* nemotoShape = m_HitShape->FindShape("breath_hit_nemoto");
    if (nemotoShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        nemotoShape->MarkChanged();
        collision::shape::YAOBB& box = nemotoShape->GetShape<collision::shape::YAOBB>();
        f32 t = math::intplGetValue(math::MOVE_TYPE_LINEAR, 0.0f, 1.0f, std::fmin(std::fmax(breathLen, 0.0f), 0.5f),
                                    0.5f);
        f32 hx = t * baseSize.get_x() * 0.5f;
        f32 hy = std::fmin(std::fmax(breathHeight, 0.0f), 0.6f) * baseSize.get_y();
        math::Vec3 size = baseSize;
        size.set_x(hx);
        size.set_y(hy);
        math::Vec3 pos = math::Vec3(hx * 0.5f, hy * 0.5f, 0.0f) + math::Vec3(2.5f, 0.1f, 0.0f) * koopaScale;
        pos.set_x(static_cast<f32>(dir) * pos.get_x());
        math::Vec3 extent = size / 2.0f;
        box.extent = extent;
        box.matrix.Set(math::Vec3(1.0f, 0.0f, 0.0f), math::Vec3(0.0f, 1.0f, 0.0f), math::Vec3(0.0f, 0.0f, 1.0f),
                       pos);
    }

    collision::hit::ShapeObj* accessShape = m_HitShape->FindShape("access_hit");
    if (accessShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        accessShape->MarkChanged();
        collision::shape::YAOBB& box = accessShape->GetShape<collision::shape::YAOBB>();
        math::Vec3 hitSize;
        hitSize = m_Style->m_HitSize;
        f32 width = hitSize.get_x() * 2.0f;
        f32 height = m_Style->m_HitOffsetY + hitSize.get_y() * 2.0f;
        f32 depth = hitSize.get_z() * 2.0f;
        math::Vec3 half = math::Vec3(width * 0.5f, height, depth * 0.5f) * 0.5f;
        math::Vec3 offset;
        offset.set_x((m_Direction.isLeft() ? -1.0f : 1.0f) * half.get_x());
        offset.set_y(half.get_y());
        offset.set_z((IsFrontFace(*this) ? 1.0f : -1.0f) * half.get_z());
        box.extent = half;
        f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
        math::Mtx43 rot = math::Mtx43::MakeRotation(math::Vec3(0.0f, camAngle * -0.017453292f, 0.0f));
        box.matrix.Set(rot.TransformNormal(math::Vec3(1.0f, 0.0f, 0.0f)), rot.TransformNormal(math::Vec3(0.0f, 1.0f, 0.0f)),
                       rot.TransformNormal(math::Vec3(0.0f, 0.0f, 1.0f)), rot.Transform(offset));
    }
}

/** The names of Yoshi's model files by his colour: the model, its back and the 8-bit one. */
const char* g_YoshiModels[7][3] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},
    {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

/** Sets `out` to `pos`, its fourth number to 0. */
static inline void LoadPosition(math::Vec3* out, const math::Vec3& pos) {
    out->_v = vsetq_lane_f32(pos.get_x(), out->_v, 0);
    out->_v = vsetq_lane_f32(pos.get_y(), out->_v, 1);
    out->_v = vsetq_lane_f32(pos.get_z(), out->_v, 2);
    out->_v = vsetq_lane_f32(0.0f, out->_v, 3);
}

/** The number of elements. */
// FAKE: element count from the raw byte span, as in script_func.cpp: the division is not
// exact, so the loop guard compares with 0x100000000.
template <typename T>
static inline s32 RawCount(const std::vector<T>& v) {
    return static_cast<s32>((reinterpret_cast<uintptr_t>(v.data() + v.size()) -
                             reinterpret_cast<uintptr_t>(v.data())) /
                            sizeof(T));
}

/** The model in the handle's slot, or null when it is gone. */
// FAKE: HandleBase::get with the serial passed in (as in chr.cpp), so that the second lookup does not test it
// again.
static inline base::Model* SelectHandleModel(::util::HandleSlot* slots, u32 idx, u64 slotSerial,
                                             const u64* serialPtr) {
    if (idx == ::util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    base::Model* slotObj = reinterpret_cast<base::Model*>(slots[idx].object);
    if (slotObj == nullptr) {
        return nullptr;
    }
    return (slotSerial == *serialPtr) ? slotObj : nullptr;
}

void Player::init(const char* id, const char* model) {
    std::strcpy(m_Name, id);
    const data::ModelSet* modelData = data::FindModelPlayer(model);
    s32 fileCount = static_cast<s32>(modelData->m_FileCount);
    if (fileCount > 0) {
        u8 yoshiColor = pouch::g_PouchData->party[pouch::PARTY_YOSHI].color;
        const char* const* yoshi = g_YoshiModels[yoshiColor];
        for (s32 i = 0; i < fileCount; i++) {
            data::ModelFile& file = const_cast<data::ModelFile&>(modelData->m_Files[i]);
            if (std::strncmp(file.m_Name, "YOSB", 4) == 0) {
                if (std::strstr(file.m_Name, "_Back") != nullptr) {
                    file.m_Name = yoshi[1];
                } else if (std::strstr(file.m_Name, "_Dot") != nullptr) {
                    file.m_Name = yoshi[2];
                } else {
                    file.m_Name = yoshi[0];
                }
            }
        }
    }

    m_ModelLoads.setup(modelData, true, nullptr, false, nullptr);
    m_ModelLoads.m_ModelKind = MODEL_KIND_PAPER;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), id, 1);

    if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && m_ModelLoads.hasBackModel()) {
        m_Direction.setPeraType(chr::PeraType_HaveBackModel);
    } else {
        m_Direction.setPeraType(chr::PeraType_Normal);
    }
    m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
    m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();

    f32 hitX = m_Style->m_HitSize.get_x();
    f32 hitY = m_Style->m_HitSize.get_y();
    f32 hitWidth = hitX * 2.0f;
    f32 hitHeight = m_Style->m_HitOffsetY + hitY * 2.0f;
    m_HitWidth = hitWidth;
    m_HitDepth = hitWidth;
    m_RenderWidth = hitWidth;
    m_RenderDepth = hitWidth;
    m_HitHeight = hitHeight;
    m_RenderHeight = hitHeight;

    m_SubModel->initialize(modelData, id);

    chr::color::SetBadgeColor(chr::ChrHandle(this));

    bool hasEmblem = pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_GOLD") > 0;
    chr::pera_model::SetEffectEnable(&m_ModelLoads, static_cast<gfx::models::PeraChara::EffectType>(6), hasEmblem);

    base::Model* baseModel = m_ModelLoads.m_Model.operator->();
    gfx::ModelTranslucentComponent* firstTranslucent = nullptr;
    gfx::ModelReflectionComponent* firstReflection = nullptr;
    for (s64 i = 0;; i++) {
        // FAKE: the annotations keep the reads of the loop's test and of the bounds check apart.
        base::Model* model =
            reinterpret_cast<base::Model*>(__builtin_annotation(reinterpret_cast<uintptr_t>(baseModel), "fake"));
        if (i >= RawCount(model->m_Objs)) {
            break;
        }
        uintptr_t begin = __builtin_annotation(reinterpret_cast<uintptr_t>(model->m_Objs.data()), "fake");
        uintptr_t end = reinterpret_cast<uintptr_t>(model->m_Objs.end().base());
        u64 count = static_cast<u64>(static_cast<s64>(end - begin) >> 3);
        base::ModelUnit* unit = static_cast<u64>(i) < count ? model->m_Objs[i] : nullptr;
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

        auto found = pera->m_Components.find(gfx::ModelTranslucentComponent::KIND);
        if (found == pera->m_Components.end() || found->second == nullptr) {
            gfx::ModelTranslucentCtrl::InitArg arg;
            gfx::ModelTranslucentComponent* translucent = pera->addComponent<gfx::ModelTranslucentComponent>();
            translucent->attach(pera, firstTranslucent, arg);
            firstTranslucent = translucent;
        }

        gfx::ModelReflectionComponent* reflection = unit->obj->addComponent<gfx::ModelReflectionComponent>();
        {
            gfx::ModelReflectionCtrl::InitArg reflArg;
            reflArg.m_Counts[0] = 1;
            reflArg.m_Counts[1] = 1;
            reflArg.m_Scale[0] = 1.0f;
            reflArg.m_Scale[1] = 1.0f;
            reflArg.m_Target = nullptr;
            // FAKE: the slit model's reflection component is the source; the source declares the two types apart.
            reflArg.m_Source = reinterpret_cast<const gfx::ModelReflectionSource*>(m_SubModel->m_ReflectionAlbedo);
            reflection->attach(pera, firstReflection, reflArg);
        }
        if (firstReflection == nullptr) {
            firstReflection = reflection;
        }
        reflection->m_Ctrl->m_Enable = true;

        pera->postAddComponent();
    }

    chr::SetupAfterReflection(this, "player", 6, 0x100, -2);
    m_ScriptRes = res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/fld/player/player_default.bin");
    m_PartyScriptRes = res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/fld/party/party_api.bin");

    m_HitShapeKind = collision::hit::SHAPE_KIND_AABB;
    m_HitObject = GetHitObject(g_Wld->m_ShapeObjManager->m_Ctrls[collision::hit::SHAPE_KIND_AABB]);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();

    collision::object::ObjRoot* root = m_HitShape;
    m_HitCorrect = 1;
    for (const std::unique_ptr<collision::hit::ShapeObj>& owned : root->m_Shapes) {
        collision::hit::ShapeObj* shape = owned.get();
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_Group = PLAYER_GROUP;
    }
    root->m_Group = PLAYER_GROUP;
    collision::object::ObjRoot* maskRoot = m_HitShape;
    for (const std::unique_ptr<collision::hit::ShapeObj>& owned : maskRoot->m_Shapes) {
        collision::hit::ShapeObj* shape = owned.get();
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_CollideMask = PLAYER_COLLIDE_MASK;
    }
    maskRoot->m_CollideMask = PLAYER_COLLIDE_MASK;
    root->m_Name = std::string_view(id);

    if (m_GroundInfo != nullptr) {
        delete m_GroundInfo;
        m_GroundInfo = nullptr;
    }
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    setupHitObj();
    m_HitObjMode = 0;
    setCheckMapWaterSurface(true);
    m_SystemFlag = sys::SYSTEM_FLAG_MENU;

    LoadPosition(&m_SystemCtrl->pos, m_Position);
    LoadPosition(&m_SystemCtrl->prevPos, m_Position);
    LoadPosition(&m_SystemCtrl->centerPos, m_Position);
    m_SystemCtrl->cameraSlack = 0.0f;
    reserved_1174 = true;

    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
    if (m_SoundActor.isValid()) {
        snd::Actor* actor = static_cast<snd::Actor*>(m_SoundActor.GetPtr());
        actor->SetUserParam(1);
    }

    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        std::strcpy(m_LandingSELabel, "SE_MAR_LND");
        std::strcpy(m_JumpSELabel, "SE_MAR_Jump");
        std::strcpy(m_HammerSELabel, "SE_MAR_Hammer_Hit");
        m_InSELabel = "SE_MAR_In";
        m_OutSELabel = "SE_MAR_Out";
        m_LoopSELabel = "SE_MAR_Loop";
    }
    std::strcpy(m_HammerEffectLabel, "MAR_FLD_Walk");
    reserved_4fc = 1.0f;
    std::strcpy(m_LandingEffectLabel, "Eff_MAR_FLD_Landing");
    reserved_560 = 1.0f;
    std::strcpy(m_HammerHitEffectLabel, "Eff_MAR_FLD_Hummer_Smoke");
    std::strcpy(m_HammerHitEffectLabel2, "Eff_MAR_FLD_Hummer_Wall");
    m_InEffectLabel = "Eff_MAR_FLD_Ingress_In";
    m_OutEffectLabel = "Eff_MAR_FLD_Ingress_Out";
    m_LoopEffectLabel = "Eff_MAR_FLD_Ingress_Loop";
    m_LoopStopEffectLabel = "Eff_MAR_FLD_Ingress_LoopStop";

    if (pouch::g_PouchData->side == pouch::SIDE_KOOPA) {
        m_LoopEffectLabel = "";
        m_LoopStopEffectLabel = "";
        m_InEffectLabel = "";
        m_OutEffectLabel = "";
        if (m_Koopa2D) {
            m_HammerEffectLabel[0] = '\0';
            m_LandingEffectLabel[0] = '\0';
        }
    }

    m_MainLoopEffect = true;
    m_AccessAngle = 80.0f;
    m_StateReady = true;

    // The keys start released (all but KeyState::raw).
    PlayerKey& key = getKey();
    key.shared.control = *chr::g_KeyFieldHolder;
    key.keys.hold = 0;
    key.keys.trigger = 0;
    key.keys.release = 0;
    key.keys.mask = 0;
    key.keys.prevMask = 0;
    key.keys.stickX = 0.0f;
    key.keys.keep = 0;
    key.keys.stickY = 0.0f;

    base::Model* current;
    for (s32 i = 0;; i++) {
        s32 count;
        {
            base::Model* sizeModel = m_ModelLoads.m_Model.operator->();
            count = static_cast<s32>(sizeModel->m_Objs.size());
            u32 idx = m_ModelLoads.m_Model.m_Index;
            ::util::HandleSlot* slots = ::util::g_HandleSlots[m_ModelLoads.m_Model.m_Type];
            current = SelectHandleModel(slots, idx, slots[idx].serial, &m_ModelLoads.m_Model.m_Serial);
        }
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
        unit->obj->m_PlayerSilhouette = 0xff;
        gfx::models::DefaultObj* obj = unit->obj;
        obj->m_SilhouetteVisibilitySource = true;
        nn::util::VectorSet(&obj->m_SilhouetteSize, 2.0f, 4.0f, 2.0f);
        for (size_t j = 0; j < obj->m_Shapes.size(); j++) {
            gfx::models::ShapeDraw* shapeDraw = obj->m_ShapeDraws[j].get();
            if (!shapeDraw->m_CountsSamples) {
                shapeDraw->initializeQuery(obj->m_BufferMemory.get());
            }
        }
        nn::g3d::Aabb bounds;
        nn::util::VectorSet(&bounds.min, modelData->m_HitWidth * -0.5f, 0.0f, modelData->m_HitDepth * -0.5f);
        nn::util::VectorSet(&bounds.max, modelData->m_HitWidth * 0.5f, modelData->m_HitHeight, modelData->m_HitDepth * 0.5f);
        obj = unit->obj;
        obj->m_HasViewBounds = true;
        obj->m_ViewBounds = bounds;
        obj = unit->obj;
        gfx::StarEffectComponent* star = new gfx::StarEffectComponent;
        star->m_Model = nullptr;
        star->m_State = 0;
        star->m_Time = 0.0f;
        star->m_Duration = 0.0f;
        star->m_Cycles = 0.0f;
        star->m_Phase = 0.0f;
        star->m_IsPaused = false;
        star->m_IsOff = false;
        obj->m_Components.insert({StarEffectKey::KIND, star});
        star->m_Model = unit->obj;
    }
    current->m_CurrentObj = 0;

    m_Pera.reset(new chr::StyleMode{this, 0});
    m_Footprints->init(0);
    g_MoveWork.fixedSlitMode = false;

    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "bom") == 0) {
        m_BomBreath = true;
    }
}

/** Moves the camera's character blend by `step` a frame towards `target`. */
static inline void setCameraBlend(cam::CharacterBlend* blend, f32 target, f32 step) {
    blend->m_Target = target;
    blend->m_Step = step;
}

/** Whether the paper boat makes waves: it is on the water and moves. */
static inline bool showsBoatWave(const Player* player, bool moving) {
    if (player->m_Pera->m_Type != chr::PERA_SHIP) {
        return false;
    }
    // FAKE: only the low byte of the flags is read.
    bool grounded = (*reinterpret_cast<const u8*>(&player->m_StatusFlags) & chr::STATUS_GROUND) != 0;
    bool wave = grounded & moving;
    return !player->isModeChange() && wave;
}

/** Whether the player goes on into the gap he is in, or is through it. */
static inline bool IsSlitAdvancing(const MoveWork& work) {
    if (work.slitDepth > 0 && work.slitFrontMove > 0.0f) {
        return true;
    }
    if (work.slitDepth < 0 && work.slitBackMove > 0.0f) {
        return true;
    }
    return work.slitDepth == 4 || work.slitDepth == -4;
}

/** Replaces the wave that follows the ship by one left at its place. */
static inline void ReplaceShipWave(Player* player) {
    eft::Manager* manager = eft::g_Manager;
    if (player->m_ShipEffect.isValid()) {
        manager->killEffect(player->m_ShipEffect.m_Effect);
    }
    eft::Handle wave = player->entryEffectAtPos("Eff_MAR_FLD_Boat_Wave", math::Vec3::Zero());
    if (wave.isValid()) {
        eft::g_Manager->fadeEffect(wave.m_Effect);
    }
}

/** Whether the stick points away from where the ship moves, by 60 degrees or more. */
static inline bool IsReverse(const Player* player, s32 stickLv, f32 moveDir) {
    if (stickLv != 0) {
        f32 stickA = WrapAngle(player->m_SystemCtrl->stickAngle);
        f32 moveA = WrapAngle(moveDir);
        if (std::fabs(moveA - stickA) >= 180.0f) {
            if (moveA < stickA) {
                moveA += 360.0f;
            } else {
                moveA -= 360.0f;
            }
        }
        if (std::fabs(moveA - stickA) >= 60.0f) {
            return true;
        }
    }
    return false;
}

// FAKE: sets MoveWork::slitDepth; in another file (style.cpp), so that it is a function of its own.
void SetSlitDepth(s32 depth);
bool IsNot(bool value);

/** Counts `time` on by this frame's milliseconds. */
static inline void AddFrameTime(f32& time) {
    time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f);
}

/** The slit mode's way through a gap: how deep the player is in the walls in front and behind. */
static void UpdateSlitDepth(Player* player) {
    if (player->m_Pera->m_Type == chr::PERA_SLIT &&
        (player->m_StateManager->m_Current == nullptr ||
         (player->m_StateManager->m_Current->m_Id & ~1) != STATE_SLIT_MODE_START)) {
        g_MoveWork.slitDeepDepth = 0.8f;
        bool front;
        bool back;
        f32 frontPos;
        f32 backPos;
        math::Vec3 axis(0.0f, 0.0f, 1.0f);
        f32 segLen = axis.Length() * 2.0f;
        base::Model* model = player->m_ModelLoads.m_Model.operator->();
        f32 camAngle;
        if (cam::Manager* camMgr = model->m_CamManager) {
            camAngle = -camMgr->current()->m_ViewAngleY;
        } else {
            const gfx::cam::View* view = model->m_Scene->m_Camera->m_View;
            camAngle = math::AngleABf(view->m_Eye._v[0], view->m_Eye._v[2], view->m_At._v[0], view->m_At._v[2]);
        }
        f32 rad = camAngle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        math::Vec3 offset(0.0f, 0.0f, 0.0f);
        offset.set_x(c * 0.0f - s * 1.0f);
        offset.set_z(s * 0.0f + c * 1.0f);
        math::Vec3 headCenter = player->m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
        math::Vec3 headA = headCenter - offset;
        math::Vec3 headB = headCenter + offset;
        CollisionSegment seg0(headA, headB);
        math::Vec3 footCenter = player->m_Position + math::Vec3(0.0f, 0.1f, 0.0f);
        math::Vec3 footA = footCenter - offset;
        math::Vec3 footB = footCenter + offset;
        CollisionSegment seg1(footA, footB);
        CollisionResult res0;
        CollisionResult res1;

        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            tree->checkSegmentScene(
                seg0, &res0, ListOf(filter), nullptr, 0, COL_FLAG_SLIT_GAP);
        }
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            tree->checkSegmentScene(
                seg1, &res1, ListOf(filter), nullptr, 0, COL_FLAG_SLIT_GAP);
        }
        front = res0.m_Object != nullptr || res1.m_Object != nullptr;
        frontPos = std::fmin(res0.m_Distance, res1.m_Distance) / segLen * 2.0f - 1.0f;
        if (!front) {
            frontPos = 2.0f;
        }
        front = front && !(frontPos < 0.0f);

        CollisionSegment seg2(headB, headA);
        CollisionSegment seg3(footB, footA);
        CollisionResult res2;
        CollisionResult res3;
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            tree->checkSegmentScene(
                seg2, &res2, ListOf(filter), nullptr, 0, COL_FLAG_SLIT_GAP);
        }
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            tree->checkSegmentScene(
                seg3, &res3, ListOf(filter), nullptr, 0, COL_FLAG_SLIT_GAP);
        }
        back = res2.m_Object != nullptr || res3.m_Object != nullptr;
        backPos = std::fmin(res2.m_Distance, res3.m_Distance) / segLen * 2.0f - 1.0f;
        if (!back) {
            backPos = 2.0f;
        }
        back = back && !(backPos < 0.0f);

        g_MoveWork.reserved_130 = 200.0f;
        if (front) {
            AddFrameTime(g_MoveWork.slitFrontTime);
        } else {
            g_MoveWork.slitFrontTime = 0.0f;
        }
        if (back) {
            AddFrameTime(g_MoveWork.slitBackTime);
        } else {
            g_MoveWork.slitBackTime = 0.0f;
        }

        // FAKE: `!back` kept as a value of its own: IsNot is in another unit (style.cpp).
        bool noBack = IsNot(back);
        bool playIn = true;
        if (front && !back) {
            f32 depth = std::fmin(std::fmax(1.0f - frontPos, 0.0f), 1.0f);
            f32 diff = g_MoveWork.slitFrontDepth - depth;
            if (diff != 0.0f) {
                g_MoveWork.slitFrontMove = diff;
            }
            g_MoveWork.slitFrontDepth = depth;
            g_MoveWork.slitBackMove = 0.0f;
            g_MoveWork.slitBackDepth = 0.0f;
            if (g_MoveWork.slitDepth == -4) {
                g_MoveWork.slitDepth = 0;
                playIn = false;
            }
        } else if (!front && !back) {
            if (g_MoveWork.slitFrontMove < 0.0f && g_MoveWork.slitDepth <= -2) {
                g_MoveWork.slitFrontDepth = 0.5f;
                g_MoveWork.slitBackDepth = 0.0f;
                g_MoveWork.slitFrontMove = -2.0f;
                g_MoveWork.slitBackMove = 0.0f;
                SetSlitDepth(-3);
            } else if (g_MoveWork.slitBackMove < 0.0f && g_MoveWork.slitDepth >= 2) {
                g_MoveWork.slitFrontDepth = 0.0f;
                g_MoveWork.slitBackDepth = 0.5f;
                g_MoveWork.slitFrontMove = 0.0f;
                g_MoveWork.slitBackMove = -2.0f;
                SetSlitDepth(3);
            } else {
                g_MoveWork.slitFrontDepth = 0.0f;
                g_MoveWork.slitBackDepth = 0.0f;
                g_MoveWork.slitFrontMove = 0.0f;
                g_MoveWork.slitBackMove = 0.0f;
                if (g_MoveWork.slitDepth != 0) {
                    player->playSE("SE_MAR_Slit_Get_Out", 1.0f, 0.0f);
                }
                g_MoveWork.reserved_104 = 0;
                g_MoveWork.slitFrontTime = 0.0f;
                g_MoveWork.slitBackTime = 0.0f;
                SetSlitDepth(0);
            }
        } else if (!front && back) {
            f32 depth = std::fmin(std::fmax(1.0f - backPos, 0.0f), 1.0f);
            f32 diff = g_MoveWork.slitBackDepth - depth;
            if (diff != 0.0f) {
                g_MoveWork.slitBackMove = diff;
            }
            g_MoveWork.slitBackDepth = depth;
            g_MoveWork.slitFrontMove = 0.0f;
            g_MoveWork.slitFrontDepth = 0.0f;
            if (g_MoveWork.slitDepth == 4) {
                g_MoveWork.slitDepth = 1;
            }
        }

        if (!front && g_MoveWork.slitDepth < 0 && back && g_MoveWork.slitDepth != -4) {
            g_MoveWork.slitDepth = -4;
        } else if (g_MoveWork.slitDepth > 0 && !back && front && g_MoveWork.slitDepth != 4) {
            g_MoveWork.slitDepth = 4;
        }
        if (!front) {
            if (back && g_MoveWork.slitDepth == 3) {
                g_MoveWork.slitDepth = 4;
            } else if (back && g_MoveWork.slitDepth == -3) {
                // FAKE: keeps this case apart from the others.
                FAKE_CLOBBER();
                g_MoveWork.slitDepth = -4;
            }
        } else {
            if (g_MoveWork.slitDepth == -3) {
                g_MoveWork.slitDepth = -4;
            } else if (g_MoveWork.slitDepth == 3) {
                g_MoveWork.slitDepth = 4;
            }
        }
        if (g_MoveWork.slitDepth != -4 && g_MoveWork.slitDepth != 4) {
            if (g_MoveWork.slitDepth == 0) {
                if (front && !back) {
                    if (playIn) {
                        player->playSE("SE_MAR_Slit_Get_In", 1.0f, 0.0f);
                    }
                    g_MoveWork.slitDepth = -1;
                } else if (!noBack && !front) {
                    if (playIn) {
                        player->playSE("SE_MAR_Slit_Get_In", 1.0f, 0.0f);
                    }
                    g_MoveWork.slitDepth = 1;
                }
            }
            if (g_MoveWork.slitDepth < 0 && front && !back) {
                f32 depth = std::fmin(std::fmax(1.0f - frontPos, 0.0f), 1.0f);
                g_MoveWork.slitDepth = depth > g_MoveWork.slitDeepDepth ? -2 : -1;
            } else if (!noBack && g_MoveWork.slitDepth > 0 && !front) {
                f32 depth = std::fmin(std::fmax(1.0f - backPos, 0.0f), 1.0f);
                g_MoveWork.slitDepth = depth > g_MoveWork.slitDeepDepth ? 2 : 1;
            }
        }
    } else {
        if (g_MoveWork.slitDepth != 0) {
            player->playSE("SE_MAR_Slit_Get_Out", 1.0f, 0.0f);
        }
        g_MoveWork.slitFrontMove = 0.0f;
        g_MoveWork.slitBackMove = 0.0f;
        g_MoveWork.slitFrontDepth = 0.0f;
        g_MoveWork.slitBackDepth = 0.0f;
        g_MoveWork.reserved_104 = 0;
        g_MoveWork.slitDepth = 0;
        g_MoveWork.slitFrontTime = 0.0f;
        g_MoveWork.slitBackTime = 0.0f;
    }
}

/**
 * The sounds and effects of what the player stands on and of the ship mode: the map object's vibration, the
 * ship's loop and turn, its wave, and the splashes.
 */
static void UpdateRideEffects(Player* player) {
    const char* mapName = pouch::g_PouchData->mapName.c_str();
    s32 isNotYuu01 = std::strcmp(mapName, "yuu_01");
    s32 isNotDou11 = std::strcmp(mapName, "dou_11");

    {
        chr::Chr* stand = player->m_StandMobj.get();
        bool vibrate = false;
        if (stand == nullptr) {
            player->m_StandVibChr.reset();
            player->m_StandVibPos = math::Vec3Static::Zero();
            player->m_StandVibRot = math::Vec3Static::Zero();
            player->m_StandVibBonePos = math::Vec3Static::Zero();
        } else if (player->m_StandVibChr.get() != stand) {
            player->m_StandVibChr.assign(stand);
            player->m_StandVibPos = math::Vec3(vsetq_lane_f32(0.0f, player->m_StandVibChr.get()->m_Position._v, 3));
            player->m_StandVibRot = math::Vec3(vsetq_lane_f32(0.0f, player->m_StandVibChr.get()->m_Rot._v, 3));
            gfx::models::DefaultObj* obj = player->m_StandVibChr.get()->m_ModelLoads.m_Model->getCurrentObj();
            if (obj != nullptr) {
                gfx::lct::Manager* locs = obj->m_Locators;
                s32 boneIdx = gfx::lct::FindBoneIndex(locs->m_Skeleton, "Evt_Vibration");
                if (boneIdx >= 0) {
                    const nn::util::MatrixRowMajor4x3fType& mtx = locs->m_Skeleton->GetWorldMtxArray()[boneIdx];
                    player->m_StandVibBonePos = math::Vec3(vsetq_lane_f32(0.0f, mtx._m.val[3], 3));
                }
            }
        } else {
            const math::Vec3& curPos = stand->m_Position;
            const math::Vec3& curRot = stand->m_Rot;
            math::Vec3 posMove = curPos - player->m_StandVibPos;
            math::Vec3 rotMove = curRot - player->m_StandVibRot;
            f32 posDiff = posMove.Length();
            f32 rotDiff = rotMove.Length();
            player->m_StandVibPos = math::Vec3(vsetq_lane_f32(0.0f, curPos._v, 3));
            player->m_StandVibRot = math::Vec3(vsetq_lane_f32(0.0f, player->m_StandVibChr.get()->m_Rot._v, 3));
            if (posDiff > 0.05f || rotDiff > 0.1f) {
                vibrate = true;
            } else {
                math::Vec3 prevBone = player->m_StandVibBonePos;
                gfx::models::DefaultObj* obj = player->m_StandVibChr.get()->m_ModelLoads.m_Model->getCurrentObj();
                if (obj != nullptr) {
                    gfx::lct::Manager* locs = obj->m_Locators;
                    s32 boneIdx = gfx::lct::FindBoneIndex(locs->m_Skeleton, "Evt_Vibration");
                    if (boneIdx >= 0) {
                        math::Vec3 curBone(vsetq_lane_f32(
                            0.0f, locs->m_Skeleton->GetWorldMtxArray()[boneIdx]._m.val[3], 3));
                        player->m_StandVibBonePos = curBone;
                    }
                }
                vibrate = (player->m_StandVibBonePos - prevBone).Length() > 0.05f;
            }
        }

        bool free = !(player->m_Ride != nullptr && player->m_Ride->chr.isValid());
        vibrate = free && vibrate;
        bool vibPlaying = player->m_StandVibSe.isValid();
        if (vibrate) {
            if (!vibPlaying) {
                player->m_StandVibSe = player->playSE("VIB_MOBJ_MoveStep", 1.0f, 0.0f);
            }
        } else if (vibPlaying) {
            snd::se::Stop(player->m_StandVibSe, snd::Fade(0.0f));
            player->m_StandVibSe = snd::Handle();
        }
        player->m_StandMobj.reset();
    }

    {
        if (player->m_Pera->m_Type == chr::PERA_SHIP && player->m_MoveSpeed > 0.0f &&
            !player->m_StopShipModeLoopSound) {
            bool stopped = player->m_StopWait->isStop() || player->m_StopWait->request;
            if (!(stopped && player->m_MoveVec.XZ_Length() < 0.1f) && !player->m_ShipSe.isValid()) {
                player->m_ShipSe = player->playSE("SE_MAR_PaperShip_Move_lp", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
        } else if (player->m_ShipSe.isValid()) {
            snd::Voice* voice = static_cast<snd::Voice*>(player->m_ShipSe.GetPtr());
            voice->Stop(snd::Fade(snd::data::GetDefineData("SND_FADE_SHIPMODE_OUT")->value.f), false);
            player->m_ShipSe = snd::Handle();
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SHIP) {
        const chr::Direction& direction = player->m_Direction;
        bool flipped =
            direction.m_Pera != nullptr ? direction.m_SideChanged : ((direction.m_Flags & 0xf) != 0);
        if (flipped && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) == 0) {
            player->playSE(player->m_MinigameMode ? "SE_EVT_yuu_Ship_Turn" : "SE_MAR_PaperShip_Turn",
                           isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
        }
    }

    bool inWater = (static_cast<s32>(player->m_HitFootFlag) < 0);
    bool onGround = (player->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0;
    bool standsInWater = inWater && onGround;
    if (!inWater && onGround) {
        player->m_LastShipY = player->m_Position.get_y();
    }

    if (isNotYuu01 != 0) {
        bool moveCheck = player->m_MoveSpeed >= player->m_Style->m_WalkSpeed;
        if (player->m_StopWait->isStop() || player->m_StopWait->request) {
            if (player->m_MoveVec.XZ_Length() >= 0.1f && std::fabs(player->m_MoveVec.get_y()) < 0.1f) {
                moveCheck = true;
            }
        }
        if (showsBoatWave(player, moveCheck)) {
            if (!player->m_ShipEffect.isValid() && !player->m_EraseEffectForPlaceShip) {
                player->m_ShipEffect = player->entryEffect("Eff_MAR_FLD_Boat_Wave", math::Vec3Static::Zero());
            }
        } else if (player->m_ShipEffect.isValid()) {
            if (player->m_MoveSpeed == 0.0f && player->m_StopWait->name == "PlaceShip_action") {
                ReplaceShipWave(player);
            } else if (player->m_ShipEffect.isValid()) {
                eft::g_Manager->fadeEffect(player->m_ShipEffect.m_Effect);
            }
            player->m_ShipEffect = eft::Handle();
            player->m_ShipEffectShown = false;
        }
    } else {
        math::Vec3 move = player->m_MoveVec;
        move.set_y(0.0f);
        bool moving = move.Length() >= 0.1f;
        if (!player->m_StopWait->isStop()) {
            math::Vec3 mp = (player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == chr::PERA_SLIT)
                                ? math::Vec3(0.0f, 0.0f, 0.0f)
                                : player->m_MovePower;
            const math::Vec3& zero = math::Vec3Static::Zero();
            bool pushed = (mp.get_x() != zero.get_x() || mp.get_y() != zero.get_y() || mp.get_z() != zero.get_z());
            moving = pushed || moving;
        }
        const hid::Manager* pad = hid::g_Manager;
        s32 stickLv = player->getStateManager()->getStickLevel(pad->m_Sticks[0], pad->m_Sticks[1]);
        f32 moveDir = StickAngle(player->m_MoveVec.get_x(), player->m_MoveVec.get_z());
        bool reverse = IsReverse(player, stickLv, moveDir);
        if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0) {
            if (player->m_Pera->m_Type == chr::PERA_SHIP && !player->isModeChange() && moving) {
                if (reverse) {
                    if (!player->m_ShipEffectShown) {
                        if (player->m_ShipEffect.isValid()) {
                            eft::g_Manager->fadeEffect(player->m_ShipEffect.m_Effect);
                            player->m_ShipEffect = eft::Handle();
                        }
                    }
                    if (!player->m_ShipEffect.isValid()) {
                        player->m_ShipEffect =
                            player->entryEffect("Eff_MAR_FLD_Boat_Wave_Reverse", math::Vec3::Zero());
                        player->m_ShipEffectShown = true;
                    }
                } else {
                    if (player->m_ShipEffectShown) {
                        if (player->m_ShipEffect.isValid()) {
                            eft::g_Manager->fadeEffect(player->m_ShipEffect.m_Effect);
                            player->m_ShipEffect = eft::Handle();
                        }
                    }
                    if (!player->m_ShipEffect.isValid()) {
                        player->m_ShipEffect = player->entryEffect("Eff_MAR_FLD_Boat_Wave", math::Vec3::Zero());
                        player->m_ShipEffectShown = false;
                    }
                }
            } else if (player->m_ShipEffect.isValid()) {
                eft::g_Manager->fadeEffect(player->m_ShipEffect.m_Effect);
                player->m_ShipEffect = eft::Handle();
                player->m_ShipEffectShown = false;
            }
        }
    }

    {
        if (!player->m_InWaterSe && standsInWater) {
            if (player->m_Pera->m_Type == chr::PERA_SHIP && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) == 0 &&
                player->m_LastShipY != player->m_Position.get_y()) {
                player->playSE("SE_MAR_PaperShip_Water_In", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
            player->m_InWaterSe = true;
            player->m_LastShipY = player->m_Position.get_y();
        }
        if (player->m_InWaterSe && !standsInWater) {
            if (player->m_Pera->m_Type == chr::PERA_SHIP && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) == 0) {
                player->playSE("SE_MAR_PaperShip_Water_Out", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
            player->m_InWaterSe = false;
        }
    }
}

void Player::update() {
    if (!m_UpdateEnabled) {
        return;
    }
    chr::StyleMode* pera = m_Pera.get();
    bool koopa2d = m_Koopa2D;
    if (pera->m_Type == chr::PERA_BACKGROUND || koopa2d) {
        m_KeepPosZ = m_Position.get_z();
    }
    Chr::update();
    {
        auto* sub = m_SubModel.get();
        applySystemFlag(&sub->m_Loads);
        applySystemFlag(&sub->m_Loads2);
        applySystemFlag(&sub->m_Loads3);
    }
    if (pouch::g_PouchData->hp <= 0) {
        m_StatusFlags |= chr::STATUS_NO_CTRL;
    }
    getKey().update(this);
    m_StopWait->update(this);

    if (m_StatusFlags & chr::STATUS_MUTEKI) {
        if (m_SystemCtrl->blinkCount != 0) {
            if (sys::GetActiveSystemFlags() == 0) {
                m_SystemCtrl->blinkCount--;
            }
            if (m_Blink.enabled && m_Blink.frame == 0) {
                s32 on = m_SystemCtrl->blinkCount > 60 ? 3 : 1;
                s32 off = on << 1;
                if (m_Blink.mode == BLINK_MODE_SCRIPT) {
                    m_Blink.interval = on;
                    m_Blink.period = off;
                }
            }
        } else {
            endBlink();
        }
    }
    if (m_Blink.enabled) {
        s32 c = m_Blink.frame++;
        if (c == 0) {
            if (m_Blink.timer == 0) {
                m_StyleFlags |= chr::STYLE_BLINK;
                m_HouseOut = false;
            }
        } else if (c == m_Blink.interval) {
            if (m_Blink.timer == 0) {
                m_StyleFlags &= ~chr::STYLE_BLINK;
                m_HouseOut = true;
            }
            if (m_Blink.mode == BLINK_MODE_END &&
                static_cast<u32>(m_Blink.period) <= static_cast<u32>(c)) {
                m_StyleFlags &= ~chr::STYLE_BLINK;
                m_HouseOut = true;
                m_Blink.mode = BLINK_MODE_END;
                m_Blink.timer = 0;
                m_Blink.enabled = false;
                m_Blink.frame = 0;
                m_Blink.interval = 0;
                m_Blink.period = 0;
                goto blink_done;
            }
        } else if (c == m_Blink.period) {
            m_Blink.frame = 0;
            if (m_Blink.mode == BLINK_MODE_END) {
                m_StyleFlags &= ~chr::STYLE_BLINK;
                m_HouseOut = true;
                m_Blink.mode = BLINK_MODE_END;
                m_Blink.timer = 0;
                m_Blink.enabled = false;
                m_Blink.frame = 0;
                m_Blink.interval = 0;
                m_Blink.period = 0;
                goto blink_done;
            } else if (m_Blink.mode == BLINK_MODE_SCRIPT) {
                if (!(m_StatusFlags & chr::STATUS_MUTEKI)) {
                    m_StyleFlags &= ~chr::STYLE_BLINK;
                    m_HouseOut = true;
                    m_Blink.mode = BLINK_MODE_END;
                    m_Blink.timer = 0;
                    m_Blink.enabled = false;
                    m_Blink.frame = 0;
                    m_Blink.interval = 0;
                    m_Blink.period = 0;
                    goto blink_done;
                }
            }
        }
        if ((m_Flags->event & EVENT_EVENT) != 0) {
            m_HouseOut = true;
        }
        if ((sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_ITEMGET | sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_PAUSE)) != 0) {
            m_HouseOut = true;
        }
    }
blink_done:
    {
        gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
        s32& type = obj->m_DisplayType;
        if (m_HitShape->FindShape(".")->m_Group == VIVIAN_HIDE_GROUP) {
            if (type != DISPLAY_TYPE_VIVIAN_HIDE) {
                type = DISPLAY_TYPE_VIVIAN_HIDE;
            }
        } else {
            bool star = m_Star || m_StarRequest;
            if (!star && static_cast<u32>(type - DISPLAY_TYPE_VIVIAN_HIDE) <= 1) {
                type = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
            }
        }
    }

    UpdateSlitDepth(this);

    if (m_Pera->m_Type == chr::PERA_SLIT) {
        f32 halfHeight = m_HitHeight * 0.5f;
        CollisionSegment seg(m_Position + math::Vec3(0.0f, halfHeight, 0.0f), m_Position);
        CollisionResult result;
        bool hit;
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            hit = tree->checkSegmentScene(
                seg, &result, ListOf(filter), nullptr, 0, COL_FLAG_SLIT_GAP);
        }
        g_MoveWork.heightDamping = hit ? (1.0f - result.m_Distance / halfHeight) : 0.0f;
    } else {
        g_MoveWork.heightDamping = 0.0f;
    }

    if (m_Pera->m_Type == chr::PERA_SLIT && g_MoveWork.slitOutTime > 0.0f) {
        g_MoveWork.slitOutTime +=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (-1000.0f / 60.0f);
    } else {
        g_MoveWork.slitOutTime = 0.0f;
    }

    g_MoveWork.slitInMoveScale = 0.02f;
    g_MoveWork.reserved_dc = 1.0f;
    g_MoveWork.slitOutMoveScale = 8.0f;
    g_MoveWork.slitOutDuration = 250.0f;
    g_MoveWork.slitCameraBlend = 0.3f;
    g_MoveWork.slitCameraRate = 0.04f;
    g_MoveWork.slitCameraOutRate = 0.3f;

    f32 maxDepth = std::fmin(std::fmax(std::fmax(g_MoveWork.slitFrontDepth, g_MoveWork.slitBackDepth), 0.0f), 1.0f);
    f32 moveScale = 1.0f;
    if (maxDepth > 0.0f) {
        if (g_MoveWork.slitFrontMove > 0.0f || g_MoveWork.slitBackMove > 0.0f) {
            if (g_MoveWork.slitCameraOn == 1) {
                g_MoveWork.slitCameraOn = 0;
                if (IsSlitAdvancing(g_MoveWork)) {
                    setCameraBlend(g_Wld->m_CamManager->m_CharacterBlend, 0.0f, -g_MoveWork.slitCameraBlend * g_MoveWork.slitCameraOutRate);
                    if (g_MoveWork.slitOutTime <= 0.0f) {
                        g_MoveWork.slitOutTime = g_MoveWork.slitOutDuration;
                        g_MoveWork.slitOutRate = ::intplGetValue(math::MOVE_TYPE_ACCEL, 0.0f, 1.0f, maxDepth, 0.95f);
                    }
                } else {
                    setCameraBlend(g_Wld->m_CamManager->m_CharacterBlend, 0.0f, -g_MoveWork.slitCameraBlend * g_MoveWork.slitCameraRate);
                }
            }
        } else if (g_MoveWork.slitFrontMove != -2.0f && g_MoveWork.slitBackMove != -2.0f &&
                   (g_MoveWork.slitFrontMove < 0.0f || g_MoveWork.slitBackMove < 0.0f)) {
            moveScale = ::intplGetValue(math::MOVE_TYPE_LINEAR, 1.0f, g_MoveWork.slitInMoveScale, maxDepth, 1.0f);
            if (g_MoveWork.slitCameraOn == 0) {
                g_MoveWork.slitCameraOn = 1;
                cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
                f32 target = g_MoveWork.slitCameraBlend;
                f32 rate = g_MoveWork.slitCameraRate;
                blend->m_Target = target;
                blend->m_Step = target * rate;
            }
        }
    }
    if (g_MoveWork.slitOutTime > 0.0f) {
        moveScale *= ::intplGetValue(math::MOVE_TYPE_DECEL, g_MoveWork.slitOutRate * g_MoveWork.slitOutMoveScale, 1.0f,
                                     g_MoveWork.slitOutDuration - g_MoveWork.slitOutTime,
                                     g_MoveWork.slitOutDuration);
    } else if (g_MoveWork.slitCameraOn == 1 && g_MoveWork.slitDepth == 0) {
        g_MoveWork.slitCameraOn = 0;
        setCameraBlend(g_Wld->m_CamManager->m_CharacterBlend, 0.0f, -g_MoveWork.slitCameraBlend * g_MoveWork.slitCameraRate);
    }
    g_MoveWork.reserved_124 = maxDepth;
    g_MoveWork.groundMoveScale = moveScale;

    // The edges in front of the player (the probe's captures end with this scope).
    {
        bool ototoBlocked = false;
        if (m_Pera->m_Type != chr::PERA_BACKGROUND && !m_Koopa2D) {
            ototoBlocked = !isCountedFall();
        }
        if (State* state = m_StateManager->m_Current) {
            if (state->m_Id < STATE_STAY || state->m_Id > STATE_RUN) {
                ototoBlocked = true;
            }
        } else {
            ototoBlocked = true;
        }
        // The probes also meet the water's surface, the abyss and the two kinds of wall made for them.
        u64 mask =
            getCollisionMask() &
            ~(COL_FLAG_IGNORE_WATERSURFACE | COL_FLAG_OTOTO | COL_FLAG_NO_OTOTO | collision::hit::COL_FLAG_ABYSS);
        // Probes for an edge in front of the player, facing `dirVec.x` (radians): straight ahead, and
        // with `sides` also turned by MoveWork::edgeSideAngle either way. Each probe casts a segment
        // from the player's chest outwards, then two down from its near and far ends; an edge is
        // where the ground drops by more than MoveWork::edgeDropHeight (or is missing), unless a
        // wall is hit first. The angle of the probe that found it is written back. Returns 0 for
        // none, 1 for an edge, 2 for an edge when `stopAtNear` is set.
        // FAKE: it takes a math::Vec3& of which only x is read and written: its callers pass a lone f32.
        auto probeEdge = [this, &mask](math::Vec3& dirVec, bool stopAtNear, bool sides) -> s32 {
            f32 dir = dirVec.get_x();
            bool noEdge = false;
            bool ignore = false;
            bool found = false;
            s32 probes = sides ? 3 : 1;
            for (s32 i = 0; i < probes; i++) {
                math::Vec3 eye = m_Position + math::Vec3(0.0f, 1.2f, 0.0f);
                s32 probe = probes - 1 - i;
                math::Vec3 out = math::Vec3Static::Zero();
                f32 angle;
                f32 offset;
                if (probe == 0) {
                    math::MoveDir(out, g_MoveWork.edgeFrontNear, dir);
                    offset = g_MoveWork.edgeFrontOffset;
                    angle = dir;
                } else {
                    angle = dir;
                    if (probe == 1) {
                        angle += g_MoveWork.edgeSideAngle;
                    }
                    if (probe == 2) {
                        angle -= g_MoveWork.edgeSideAngle;
                    }
                    math::MoveDir(out, g_MoveWork.edgeSideNear, angle);
                    offset = g_MoveWork.edgeSideOffset;
                }
                math::MoveDir(eye, offset, dir);
                // The segment outwards: a wall stops the probe.
                CollisionResult wall;
                CollisionSegment wallSeg;
                // FAKE: the ends are set one by one through the base class (a whole copy, not Vec3's lane-wise
                // operator=); the constructor would compute `eye + out` before it copies `eye`.
                static_cast<nn::util::Vector3f&>(wallSeg.m_Start) = eye;
                static_cast<nn::util::Vector3f&>(wallSeg.m_End) = eye + out;
                bool hitWall = g_CollisionScene->checkSegment(&wall, wallSeg, nullptr, mask);
                math::Vec4 wallColor = hitWall ? math::Vec4(1.0f, 0.0f, 0.0f, 1.0f)
                                               : math::Vec4(0.0f, 1.0f, 0.0f, 1.0f);
                if (hitWall) {
                    if ((wall.m_Hit.m_Attribute & COL_FLAG_OTOTO) != 0) {
                        noEdge = true;
                    }
                    if ((wall.m_Hit.m_Attribute & COL_FLAG_NO_OTOTO) != 0) {
                        ignore = true;
                    }
                }
                if (g_MoveWork.fallProof || ignore) {
                    ignore = true;
                }
                bool open = !hitWall;
                bool probing = !ignore;
                wallColor = (noEdge || ignore)
                                ? (noEdge ? math::Vec4(0.0f, 0.0f, 1.0f, 1.0f) : math::Vec4(1.0f, 0.0f, 1.0f, 1.0f))
                                : wallColor;
                bool nearEnd = true;
                // Kept (possibly original): the pragma keeps the loop over the two probes a loop, as in the
                // game.
#pragma clang loop unroll(disable)
                while (true) {
                    math::Vec3 step = math::Vec3Static::Zero();
                    // FAKE: picks the member's byte offset and not its value, so that one indexed load is left.
                    u32 frontOff = nearEnd ? offsetof(MoveWork, edgeFrontNear) : offsetof(MoveWork, edgeFrontFar);
                    u32 sideOff = nearEnd ? offsetof(MoveWork, edgeSideNear) : offsetof(MoveWork, edgeSideFar);
                    f32 distance = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_MoveWork) +
                                                                 (probe == 0 ? frontOff : sideOff));
                    math::MoveDir(step, distance, angle);
                    math::Vec3 start = eye + step;
                    math::Vec3 end = start - math::Vec3(0.0f, 100.0f, 0.0f);
                    CollisionResult floor;
                    CollisionSegment floorSeg(start, end);
                    bool hitFloor = g_CollisionScene->checkSegment(&floor, floorSeg, nullptr, mask);
                    f32 dropHeight = g_MoveWork.edgeDropHeight;
                    bool dropTooFar = !hitFloor || (floorSeg.m_Start.get_y() - floor.m_Hit.m_Pos.get_y() > dropHeight);
                    bool attrEdge = hitFloor && static_cast<s32>(floor.m_Hit.m_Attribute) < 0 &&
                                    floor.m_Hit.m_PartWord == COL_MATERIAL_WATERDEEP;
                    bool edge = attrEdge || (dropHeight > 0.0f && dropTooFar);
                    bool reach = noEdge | (open && edge);
                    bool canEdge = probing && reach;
                    if (nearEnd) {
                        if (canEdge) {
                            dirVec.set_x(angle);
                            found = true;
                        }
                    } else {
                        if (canEdge) {
                            g_MoveWork.edgeWait = static_cast<s32>(1.0f / g_MoveWork.edgeWaitRate + 1.0f);
                            dirVec.set_x(angle);
                            found = true;
                        }
                    }
                    if (collision::dbg::g_DebugFlag.m_DrawWallEdge) {
                        dbg::g_DrawManager->m_Style->m_Width = 0.5f;
                        dbg::g_DrawManager->m_Style->m_Mode = 2;
                        dbg::g_DrawManager->m_Style->m_Enabled = true;
                        dbg::g_DrawManager->m_Style->m_Color = wallColor;
                        dbg::g_DrawManager->m_Style->m_Enabled = false;
                        dbg::g_DrawManager->m_Style->m_Enabled = true;
                        math::Vec4 floorColor;
                        if (attrEdge) {
                            floorColor = math::Vec4(0.0f, 0.0f, 1.0f, 1.0f);
                        } else if (dropTooFar) {
                            floorColor = math::Vec4(1.0f, 0.0f, 1.0f, 1.0f);
                        } else if (hitFloor) {
                            floorColor = math::Vec4(1.0f, 0.0f, 0.0f, 1.0f);
                        } else {
                            floorColor = math::Vec4(0.0f, 1.0f, 0.0f, 1.0f);
                        }
                        dbg::g_DrawManager->m_Style->m_Color = floorColor;
                        dbg::g_DrawManager->m_Style->m_Enabled = false;
                    }
                    if (!nearEnd) {
                        break;
                    }
                    nearEnd = false;
                }
            }
            return found && stopAtNear ? 2 : static_cast<s32>(found);
        };
        f32 sx = isDisableMoveStickX() ? 0.0f : m_Key.keys.stickX;
        f32 sy = isDisableMoveStickY() ? 0.0f : -m_Key.keys.stickY;
        f32 stickAngle = StickAngle(sx, sy);
        f32 rawStickSum = std::fabs(m_Key.keys.stickX) + std::fabs(m_Key.keys.stickY);
        f32 angle2 = m_Dir;
        f32 camAngle = 0.0f;
        {
            base::Model* model = m_ModelLoads.m_Model.operator->();
            if (cam::Manager* camMgr = model->m_CamManager) {
                camAngle = -camMgr->current()->m_ViewAngleY;
            } else {
                const gfx::cam::View* view = model->m_Scene->m_Camera->m_View;
                camAngle = math::AngleABf(view->m_Eye._v[0], view->m_Eye._v[2], view->m_At._v[0], view->m_At._v[2]);
            }
        }
        f32 dir1 = stickAngle + camAngle;
        if (sx == 0.0f && sy == 0.0f) {
            dir1 = m_Dir;
        }
        // FAKE: probeEdge takes the angle as the x of a vector.
        s32 edge1 = probeEdge(reinterpret_cast<math::Vec3&>(dir1), !(rawStickSum < 0.1f), true);
        f32 probeAngle1 = dir1;

        s32 edge2 = 0;
        if (!(m_MovePowerForPaperModeGame && m_Pera->m_Type == chr::PERA_SLIT)) {
            math::Vec3 mp = m_MovePower;
            if (mp.get_x() != 0.0f || mp.get_z() != 0.0f) {
                f32 dir2 = StickAngle(mp.get_x(), mp.get_z());
                // FAKE: probeEdge takes the angle as the x of a vector.
                edge2 = probeEdge(reinterpret_cast<math::Vec3&>(dir2), true, false);
                if (edge2 > 0) {
                    angle2 = dir2;
                }
            }
        }
        if (collision::dbg::g_DebugFlag.m_DrawWallEdge) {
            dbg::g_DrawManager->m_Style->m_Width = 0.5f;
            dbg::g_DrawManager->m_Style->m_Mode = 2;
            dbg::g_DrawManager->m_Style->m_Enabled = true;
            dbg::g_DrawManager->m_Style->m_Color = math::Vec4(0.0f, 1.0f, 1.0f, 1.0f);
            math::Vec3 lineDir(0.0f, 0.0f, 0.0f);
            math::MoveDir(lineDir, 2.0f, angle2);
        }

        s32 activeEdge1 = ototoBlocked ? 0 : edge1;
        bool nearEdge2 = !ototoBlocked && edge2 > 0;
        g_MoveWork.groundMoveLimit = nearEdge2 ? 0.0f : 1.0f;
        s32 edgeCount = (nearEdge2 | (activeEdge1 == 2)) ? (g_MoveWork.edgeCount + 1) : 0;
        g_MoveWork.edgeCount = edgeCount;
        f32 speedScale = 1.0f;
        if (activeEdge1 >= 1) {
            s32 c = g_MoveWork.edgeWait + 1;
            g_MoveWork.edgeWait = c;
            speedScale = std::fmax(1.0f - g_MoveWork.edgeWaitRate * static_cast<f32>(c), 0.0f);
        } else {
            g_MoveWork.edgeWait = 0;
        }
        g_MoveWork.groundSpeedScale = speedScale;

        bool stagger = false;
        if (edgeCount >= g_MoveWork.edgeStaggerEnd) {
            g_MoveWork.groundSpeedScale = 1.0f;
            g_MoveWork.groundMoveLimit = 1.0f;
        } else if (edgeCount > g_MoveWork.edgeStaggerStart && m_Pera->m_Type != chr::PERA_ROLL) {
            changeAnime("おっとっと弱め", 0, 0.0f, false, false);
            if (!m_DisablePartyAbility) {
                playSE("V_MAR_StaggerB", 1.0f, 0.0f);
                m_DisablePartyAbilityDir = probeAngle1;
                m_DisablePartyAbility = true;
            }
            stagger = true;
        }
        if (!stagger) {
            if (m_DisablePartyAbility) {
                State* cur = m_StateManager->m_Current;
                if (cur != nullptr && cur->m_Id == STATE_STAY) {
                    changeAnime("静止", 0, 0.0f, false, false);
                }
            }
            m_DisablePartyAbility = false;
        }
    }

    // The star: it starts, lasts 720 frames, and blinks faster in the last 180.
    if (m_StarRequest) {
        m_StarTimer = 0;
        m_Star = true;
        m_StarRequest = false;
        endBlink();
        m_ModelLoads.m_Model->getObj()->m_DisplayType = DISPLAY_TYPE_STAR;
        gfx::StarEffectComponent* star =
            FindModelComponent<StarEffectKey>(m_ModelLoads.m_Model->getCurrentObj());
        star->m_Model->m_DisplayType = DISPLAY_TYPE_STAR;
        star->m_State = gfx::StarEffectComponent::STATE_RUN;
        star->m_Time = 0.0f;
        star->m_Duration = 0.5f;
        star->m_Cycles = 0.5f;
        star->m_Phase = 0.0f;
        star->m_IsPaused = false;
        star->m_IsOff = false;
    }
    if (m_Star) {
        if (m_StarRequest) {
            m_StarTimer = 0;
            m_StarRequest = false;
        }
        if (sys::GetActiveSystemFlags() == 0) {
            m_StarTimer +=
                static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate);
            gfx::StarEffectComponent* star =
                FindModelComponent<StarEffectKey>(m_ModelLoads.m_Model->getCurrentObj());
            star->m_IsPaused = false;
            star->m_IsOff = false;
        } else {
            gfx::StarEffectComponent* star =
                FindModelComponent<StarEffectKey>(m_ModelLoads.m_Model->getCurrentObj());
            star->m_IsPaused = true;
            star->m_IsOff = true;
        }
        if (m_StarTimer >= 720) {
            if (m_Star || m_StarRequest) {
                m_Star = false;
                m_StarRequest = false;
                m_StarTimer = 0;
                m_ModelLoads.m_Model->getObj()->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
            }
        }
        if (m_StarTimer >= 540) {
            gfx::StarEffectComponent* star =
                FindModelComponent<StarEffectKey>(m_ModelLoads.m_Model->getCurrentObj());
            if (star->m_State == gfx::StarEffectComponent::STATE_NONE) {
                star->m_State = gfx::StarEffectComponent::STATE_RUN_RESET;
                star->m_Time = 0.0f;
                star->m_Duration = 3.0f;
                star->m_Cycles = 5.5f;
                star->m_Phase = nn::util::FloatPi;
                star->m_IsPaused = false;
                star->m_IsOff = false;
            }
        }
    }

    if (m_InDamageEvent) {
        if (!isRunning(m_DamageEvent)) {
            m_InDamageEvent = false;
            m_DamageType = 0;
            m_DamageEvent.reset();
            m_DamageChr.reset();
            m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM;
            m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM_REQUEST;
        }
    } else if (!m_Star && !m_StarRequest && !m_Blink.enabled &&
               !m_StopWait->isStop() && !isEnableMenu() &&
               !IsWinOpening()) {
        u32 mat = 0;
        if (m_SurfaceFound) {
            mat = m_SurfaceMaterial;
        } else if (isCheckToHitMapLower()) {
            mat = m_HitFootMaterials[1];
        } else if ((m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_FLOAT)) == 0) {
            mat = m_HitFootMaterials[0];
        }
        if (mat == COL_MATERIAL_THORN) {
            bool left = m_Direction.isLeft();
            f32 knockDir = getCameraAngle() + (left ? 90.0f : 270.0f);
            damage(5, DAMAGE_TYPE_TOGE, 60, 1.0f, chr::ChrHandle(), nullptr, nullptr, false, false,
                   math::Vec3(math::Vec3::Zero()), -1.0f, knockDir);
        }
        for (collision::hit::HitInfoUnit* contact : m_HitShape->m_HitInfos.m_Units) {
            if (contact->m_Result == nullptr) {
                continue;
            }
            s32 place = contact->m_Place;
            collision::result::ResultMeshHit* hit = static_cast<collision::result::ResultMeshHit*>(
                contact->m_Result->Get(typeid(collision::result::ResultMeshHit)));
            if (hit != nullptr && (hit->flags & COL_FLAG_TOGE_FALL) != 0 &&
                (place == collision::hit::HIT_PLACE_ONGROUND || place == collision::hit::HIT_PLACE_ONWALL)) {
                bool canAct = (m_Flags->action & ACTION_VIVIAN_HIDE) == 0;
                bool side = isCheckToHitMapSide();
                bool partyChange = (m_Flags->event & EVENT_PARTY_CHANGE) != 0;
                if ((canAct || side) && !partyChange) {
                    startTogeFall();
                }
                break;
            }
        }
    }

    bool prevFixAnime = m_FixAnime;
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = true;
    }
    if (!m_Koopa2D || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0) {
        m_StateManager->update();
    }
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = false;
    }

    if (m_LockHammerDir) {
        f32 dir = m_Dir;
        m_LockHammerDirValue = dir;
        f32 target = WrapAngle(m_HammerDir);
        f32 cur = WrapAngle(dir);
        if (std::fabs(cur - target) >= 180.0f) {
            if (cur < target) {
                cur += 360.0f;
            } else {
                cur -= 360.0f;
            }
        }
        m_Dir = (cur - target) * 0.5f;
    }

    g_Manager->m_Param->updateBalloon();

    {
        StopWait* stopWait = m_StopWait.get();
        if (stopWait->request && !stopWait->stopped && !(m_Flags->action & (ACTION_OTOTO | ACTION_HAMMER)) &&
            (stopWait->flags & (STOP_WAIT_LANDING | STOP_WAIT_NO_MOVE)) == (STOP_WAIT_LANDING | STOP_WAIT_NO_MOVE)) {
            m_Position.set_x(m_SetPos.get_x());
            m_Position.set_z(m_SetPos.get_z());
        }

        if (stopWait->stopped) {
            bool hasKeyWaitMsg = false;
            if (msg::Manager* msgMgr = msg::g_Manager) {
                for (const msg::Message& msg : msgMgr->m_Messages) {
                    if (msg.isKeyWait()) {
                        hasKeyWaitMsg = true;
                        break;
                    }
                }
            }
            if (!hasKeyWaitMsg) {
                stopWait->stopFrames +=
                    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
            }
        }
    }

    {
        f32 sx = isDisableMoveStickX() ? 0.0f : m_Key.keys.stickX;
        f32 sy = isDisableMoveStickY() ? 0.0f : m_Key.keys.stickY;
        m_StickHistory.push_back(math::Vec3(sx, 0.0f, sy));
        f32 dot = m_StickHistory.front().Dot(m_StickHistory.back());
        m_SlideWithStick = dot < 0.0f;
        u64 maxHistory = static_cast<u64>(collision::dbg::g_DebugFlag.m_SlideHistoryMax);
        while (m_StickHistory.size() > maxHistory) {
            m_StickHistory.pop_front();
        }
    }

    UpdateRideEffects(this);

    if (m_MovePowerForPaperModeGame && m_Pera->m_Type != chr::PERA_SLIT && !(m_MovePower.LengthSquared() == 0.0f)) {
        chr::Wind* wind = getWind();
        if (!wind->m_Enabled) {
            wind->m_FadeMsec = 0.0f;
            wind->m_FadeTime = 0.0f;
            wind->m_Enabled = true;
            wind->m_State = chr::Wind::STATE_ON;
            if (wind->m_Table.size != 0) {
                std::uniform_int_distribution<s32> dist(0, wind->m_Table.size - 1);
                wind->m_Phase = static_cast<f32>(dist(math::g_RandomEngine));
            } else {
                wind->m_Phase = 0.0f;
            }
            wind->updateOffset();
        }
    } else if (chr::Wind* wind = m_Wind.get()) {
        if (wind->m_Enabled) {
            wind->m_Enabled = false;
            wind->m_State = chr::Wind::STATE_ON;
            // FAKE: the offset and the phase cleared in one piece.
            __builtin_memset(static_cast<void*>(&wind->m_Offset), 0,
                             offsetof(chr::Wind, m_RotScale) - offsetof(chr::Wind, m_Offset));
            wind->m_FadeTime = 0.0f;
            wind->m_FadeMsec = 0.0f;
        }
    }

    {
        State* st = m_StateManager->m_Current;
        if (st == nullptr || st->m_Id != STATE_YOSHI_FLYING) {
            if (m_YoshiFlyEndTime > 0.0f) {
                m_YoshiFlyEndTime -= m_Owner->m_Clock->m_Frames;
            }
        }
    }
}

/** `offset` turned into the axes of `box`. */
static inline math::Vec3 ToBoxLocal(const collision::shape::OBB& box, const math::Vec3& offset) {
    math::Mtx43 rotation = box.matrix;
    rotation.SetTranslate(math::Vec3Static::Zero());
    return math::Mtx43::MakeTranspose(rotation).TransformNormal(offset);
}

/**
 * The next standing contact at `place` (HIT_PLACE_*) after `prev`, or the first when `prev` is null (as
 * cases::NextOfGroup in cases/obj_check.cpp).
 */
static inline collision::hit::RelayPoint* NextRelayPoint(collision::hit::RelayTable& table,
                                                         const collision::hit::RelayPoint* prev, u32 place) {
    collision::hit::RelayPoint* const* first = prev != nullptr ? &prev->m_Next : &table.m_Lists[place];
    collision::hit::RelayPoint* found = nullptr;
    for (collision::hit::RelayPoint* point = *first; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == place) {
            found = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

/** Whether `pos`, or `pos` moved by `move`, lies past the end of `extent` it goes to on one axis of a box. */
static inline bool IsBeside(f32 pos, f32 move, f32 extent) {
    return extent < pos || pos + move < -extent;
}

/** Whether the camera follows the player's height: `updateY`, or Bowser swims. */
static inline bool FollowsY(Player* player, bool updateY) {
    if (IsKoopaInWater(player)) {
        return true;
    }
    return updateY;
}

/** The position of `chr`. */
static inline math::Vec3 GetPosition(const chr::Chr* chr) {
    return chr->m_Position;
}

/** A test without an effect. */
// FAKE: a test of the string's first byte around a promise to the compiler. It makes no code; the string's end stays
// apart from what comes before it.
static inline void FakeFlagTest(const std::string& name) {
    if ((*reinterpret_cast<const u8*>(&name) & 2) != 0) {
        __builtin_assume(fld::g_Manager != nullptr);
    }
}

/**
 * In a "BB_NoRecover" box: takes the recover position named after the box, and returns false. Else returns
 * whether the player touches none of them.
 */
static inline bool SearchRecoverPos(Player* player) {
    bool found = false;
    std::string noRecoverPosName;
    math::Vec3 pos = GetPosition(player);
    for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
        collision::hit::ShapeObj* shape = entry.m_Shape;
        if (shape == nullptr || shape->m_Name.find("BB_NoRecover") == std::string::npos) {
            continue;
        }
        if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
            const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
            math::Vec3 local = ToBoxLocal(box, pos - box.GetCenter());
            const math::Vec3& ext = box.extent;
            if (-ext.get_x() < local.get_x() && local.get_x() < ext.get_x() &&
                -ext.get_y() < local.get_y() && local.get_y() < ext.get_y() &&
                -ext.get_z() < local.get_z() && local.get_z() < ext.get_z()) {
                noRecoverPosName = entry.m_Label;
                found = true;
                break;
            }
        } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
            const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
            if ((pos - sphere.center).LengthSquared() < sphere.radius * sphere.radius) {
                noRecoverPosName = entry.m_Label;
                found = true;
                break;
            }
        }
    }
    if (found) {
        if (!noRecoverPosName.empty()) {
            player->m_RecoverPos = fld::g_Manager->m_ColManager->getBoundingShapePos(noRecoverPosName);
            FakeFlagTest(noRecoverPosName);
        } else {
            FakeFlagTest(noRecoverPosName);
        }
        return false;
    }
    return col::FindHitShape("BB_NoRecover", GetPosition(player), 0.0f).empty();
}

/** Hands the player's position to what the world draws by it. */
static inline void SetScenePlayerPosition(GfxObj* gfxObj, const math::Vec3& position) {
    math::Vec3 pos = position;
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    static_cast<nn::util::Vector3f&>(renderer->m_PlayerPosition) = pos;
    if (renderer->m_LightCastShadowMode == gfx::Renderer::LIGHT_CAST_SHADOW_FIX_NEXT) {
        static_cast<nn::util::Vector3f&>(renderer->m_LightCastShadowPos) = renderer->m_PlayerPosition;
        renderer->m_LightCastShadowMode = gfx::Renderer::LIGHT_CAST_SHADOW_FIXED;
    }
    gfxObj->m_DistortionFilter->m_Center._v = pos._v;
    renderer = gfx::g_Manager->m_Renderer;
    if (renderer->m_ProbeFollowMode == gfx::Renderer::PROBE_FOLLOW_PLAYER) {
        renderer->m_ProbeFollowPosition._v = pos._v;
    } else if (renderer->m_ProbeFollowMode == gfx::Renderer::PROBE_FOLLOW_NOTHING) {
        renderer->m_ProbeFollowPosition = nn::util::Vector3f::ConstantZero;
    }
}

/** Sets SystemCtrl::floorOffset to how far the middle of the highest of the `floorCount` floors is from the player. */
static inline void UpdateFloorOffset(Player* player, const chr::MapContact* floor, s32 floorCount) {
    f32 maxY = -std::numeric_limits<f32>::max();
    math::Vec3 sum(0.0f, 0.0f, 0.0f);
    s32 count = 0;
    for (const chr::MapContact* floorEnd = floor + floorCount; floor != floorEnd;) {
        const chr::MapContact& f = *floor++;
        if (f.info.m_Mesh < -1) {
            continue;
        }
        f32 y = f.pos.get_y();
        if (maxY < y) {
            maxY = y;
            sum = math::Vec3(0.0f, 0.0f, 0.0f);
            count = 0;
        }
        if (maxY == y) {
            sum += f.pos;
            count++;
        }
    }
    if (count > 0) {
        math::Vec3 avg = sum / static_cast<f32>(count);
        player->m_SystemCtrl->floorOffset = avg - player->m_Position;
    }
}

/** The position of the lowest floor; `lowest` stays when there is none. */
static inline void GetLowestFloor(const chr::MapContact* floor, s32 floorCount, math::Vec3* lowest) {
    f32 minY = std::numeric_limits<f32>::max();
    for (const chr::MapContact* floorEnd = floor + floorCount; floor != floorEnd;) {
        const chr::MapContact& f = *floor++;
        if (f.info.m_Mesh >= -1 && minY > f.pos.get_y()) {
            minY = f.pos.get_y();
            *lowest = f.pos;
        }
    }
}

/**
 * Mario's collision step: what the hammer, the boots and the body touch, the floor, the walls and the
 * state's step.
 */
void Player::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_Koopa2D && g_MoveWork.koopa2DHits) {
        updateKoopa2DHit();
    }
    m_DispOffsetPos = m_SystemCtrl->dispOffsetPos;
    Chr::updateHit();

    m_SystemCtrl->hammerHitModel.assign("");
    collision::object::ObjRoot* hitRoot = m_HitShape;
    for (collision::hit::HitInfoUnit* info : hitRoot->m_HitInfos.m_Units) {
        if (info->m_State != collision::hit::HIT_STATE_LEAVE && info->m_Self != nullptr &&
            info->m_Self->m_Group == collision::hit::SHAPE_GROUP_HAMMER && info->m_Other != nullptr &&
            info->m_Other->m_Owner != nullptr) {
            m_SystemCtrl->hammerHitModel = info->m_Other->m_Owner->m_Name;
        }
    }

    bool prevFixAnime = m_FixAnime;
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = true;
    }
    if (!m_Koopa2D || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0) {
        m_StateManager->postCollision();
    }
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = false;
    }

    if (canAct()) {
        bool inPartyArea = false;
        math::Vec3 pos = m_Position;
        math::Vec3 followPos = pos;
        math::Vec3 out(0.0f, 0.0f, 0.0f);
        for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
            if (entry.m_Shape == nullptr || entry.m_Label != "Party") {
                continue;
            }
            const collision::hit::ShapeObj* shape = entry.m_Shape;
            if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                math::Vec3 local = ToBoxLocal(box, pos - box.GetCenter());
                const math::Vec3& ext = box.extent;
                if (-ext.get_x() < local.get_x() && local.get_x() < ext.get_x() &&
                    -ext.get_y() < local.get_y() && local.get_y() < ext.get_y() &&
                    -ext.get_z() < local.get_z() && local.get_z() < ext.get_z()) {
                    math::Vec3 center(0.0f, 0.0f, 0.0f);
                    if (!IsBeside(local.get_x(), center.get_x(), ext.get_x()) && !IsBeside(local.get_z(), center.get_z(), ext.get_z()) && !IsBeside(local.get_y(), center.get_y(), ext.get_y())) {
                        f32 dx = std::fmin(ext.get_x() - local.get_x(), local.get_x() + ext.get_x());
                        f32 dy = std::fmin(ext.get_y() - local.get_y(), local.get_y() + ext.get_y());
                        f32 dz = std::fmin(ext.get_z() - local.get_z(), local.get_z() + ext.get_z());
                        if (dx <= dy && dx <= dz) {
                            math::Vec3 face(0.0f, 0.0f, 0.0f);
                            if (local.get_x() > 0.0f) {
                                face.set_x(ext.get_x());
                            } else {
                                face.set_x(-ext.get_x());
                            }
                            face = math::Vec3(face.get_x(), local.get_y(), local.get_z());
                            out = face;
                        } else if (dy <= dx && dy <= dz) {
                            if (local.get_y() > 0.0f) {
                                out.set_y(ext.get_y());
                            } else {
                                out.set_y(-ext.get_y());
                            }
                            out = math::Vec3(local.get_x(), out.get_y(), local.get_z());
                        } else {
                            if (local.get_z() > 0.0f) {
                                out.set_z(ext.get_z());
                            } else {
                                out.set_z(-ext.get_z());
                            }
                            out.set_x(local.get_x());
                            out.set_y(local.get_y());
                        }
                    }
                    followPos = box.matrix.Transform(out);
                    inPartyArea = true;
                    break;
                }
            } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
                math::Vec3 d = pos - sphere.center;
                f32 radius = sphere.radius;
                if (d.LengthSquared() < radius * radius) {
                    d.Normalize();
                    followPos = sphere.center + d * sphere.radius;
                    inPartyArea = true;
                    break;
                }
            }
        }
        if (inPartyArea) {
            if (!m_InPartyArea) {
                m_FollowPos = followPos;
            }
            m_InPartyArea = true;
        } else {
            m_InPartyArea = false;
            m_FollowPos = m_Position;
        }
    }

    if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
        m_SystemCtrl->floorOffset = math::Vec3(0.0f, 0.0f, 0.0f);
        if (m_HitObj != nullptr) {
            UpdateFloorOffset(this, m_HitObj->floors.begin(), static_cast<s32>(m_HitObj->floors.count));
        }
    }
    if (collision::dbg::g_DebugFlag.m_NoFloorOffset) {
        m_SystemCtrl->floorOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    }

    math::Vec3 position = GetPosition(this);
    math::Vec3 offset = m_SystemCtrl->floorOffset;
    bool allowPartyY = true;
    if ((m_Flags->event & EVENT_PARTY_COMMAND) != 0 && m_Party != nullptr) {
        allowPartyY = (m_Party->m_PartyMemberType != pouch::PARTY_NOKOTARO &&
                       m_Party->m_PartyMemberType != pouch::PARTY_YOSHI);
    }

    math::Vec3 setPos = m_SetPos;
    math::Vec3 setPosPrev = m_SetPosPrev;
    math::Vec3 effPos = position + offset;
    if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
        m_SystemCtrl->setPosY = effPos.get_y();
    }
    if (g_MoveWork.waterRange > 0.0f) {
        m_SystemCtrl->setPosY = effPos.get_y();
    }
    if (IsKoopaInWater(this)) {
        m_SystemCtrl->setPosY = effPos.get_y();
    }

    if ((m_Flags->event & EVENT_CAMERA_NO_FOLLOW) == 0) {
        math::Vec3 setNow = offset + setPos;
        math::Vec3 setPrev = offset + setPosPrev;
        math::Vec3 deltaEff = effPos - setNow;
        math::Vec3 deltaSet = setNow - setPrev;
        deltaEff.set_y(0.0f);
        deltaSet.set_y(0.0f);
        f32 distXZ = deltaEff.Length();
        f32 moveXZ = deltaSet.Length();
        f32 rate = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (distXZ > moveXZ) {
            m_SystemCtrl->cameraSlack += distXZ - moveXZ;
            m_SystemCtrl->cameraSlack = std::min(m_SystemCtrl->cameraSlack, g_MoveWork.moveLimitXZ);
        }
        m_SystemCtrl->cameraSlack += rate * -0.08f;
        m_SystemCtrl->cameraSlack =
            std::max(m_SystemCtrl->cameraSlack, 0.0f);
        f32 limit = g_MoveWork.moveLimitXZ + m_SystemCtrl->cameraSlack;
        math::Vec3 diff = effPos - m_SystemCtrl->prevPos;
        diff.set_y(0.0f);
        f32 len = diff.Length();
        if (len - limit > 0.0f) {
            m_SystemCtrl->prevPos += diff * ((len - limit) / len);
        }
        math::Vec3 target = m_SystemCtrl->prevPos;
        math::Vec3 now = m_SystemCtrl->pos;
        if (m_SystemCtrl->followSlowly) {
            m_SystemCtrl->pos.set_x(now.get_x() + 0.2f * (target - now).get_x());
            f32 nowZ = m_SystemCtrl->pos.get_z();
            m_SystemCtrl->pos.set_z(nowZ + (m_SystemCtrl->prevPos.get_z() - nowZ) * 0.2f);
        } else {
            m_SystemCtrl->pos.set_x(target.get_x());
            m_SystemCtrl->pos.set_z(m_SystemCtrl->prevPos.get_z());
        }

        u32 status = m_StatusFlags;
        bool updateCenterXZ = true;
        if ((status & chr::STATUS_GROUND) == 0) {
            if (!(m_SystemCtrl->riseSpeed <= 0.0f) || !(m_SystemCtrl->setPosY - 2.0f > effPos.get_y())) {
                updateCenterXZ = false;
            }
        }
        const char* mapName = pouch::g_PouchData->mapName.c_str();
        s32 notYuu02 = std::strcmp(mapName, "yuu_02");
        if (updateCenterXZ || notYuu02 == 0) {
            math::Vec3 centerTarget = effPos;
            if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
                if (std::strcmp(mapName, "las_10") == 0) {
                    if (m_HitObj != nullptr) {
                        GetLowestFloor(m_HitObj->floors.begin(), static_cast<s32>(m_HitObj->floors.count), &centerTarget);
                    }
                } else if (std::strcmp(mapName, "gor_00") == 0) {
                    if (m_HitObj != nullptr) {
                        const chr::MapContact* floor = m_HitObj->floors.begin();
                        s32 floorCount = static_cast<s32>(m_HitObj->floors.count);
                        if (floorCount != 0) {
                            const chr::MapContact* floorEnd = floor + floorCount;
                            do {
                                if (floor->info.m_Mesh >= -1) {
                                    centerTarget = floor->pos;
                                    break;
                                }
                            } while (++floor != floorEnd);
                        }
                    }
                } else {
                    (void)fld::g_Manager->m_PlayerManager->find("mario");
                    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
                    collision::hit::RelayPoint* point =
                        NextRelayPoint(table, nullptr, collision::hit::HIT_PLACE_ONGROUND);
                    while (point != nullptr) {
                        if (point->m_Info->m_State != collision::hit::HIT_STATE_LEAVE) {
                            math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
                            if (const collision::result::ResultMeshHit* mesh =
                                    point->m_Info->GetResult<collision::result::ResultMeshHit>()) {
                                static_cast<nn::util::Vector3f&>(hitPos) = mesh->pos;
                            }
                            if (hitPos.get_x() != 0.0f || hitPos.get_y() != 0.0f || hitPos.get_z() != 0.0f) {
                                centerTarget = hitPos;
                                break;
                            }
                        }
                        point = NextRelayPoint(table, point, collision::hit::HIT_PLACE_ONGROUND);
                    }
                }
            }
            m_SystemCtrl->centerPos.set_x(centerTarget.get_x());
            m_SystemCtrl->centerPos.set_z(centerTarget.get_z());
        }

        if ((m_Flags->outside & OUTSIDE_CAMERA_KEEP_Y) == 0) {
            bool hold = (m_SystemCtrl->stopHold | (m_StatusFlags & chr::STATUS_GROUND)) != 0;
            bool updateY = allowPartyY && hold;
            if ((m_StatusFlags & chr::STATUS_GROUND) == 0 && m_SystemCtrl->riseSpeed <= 0.0f &&
                m_SystemCtrl->setPosY - 2.0f > effPos.get_y()) {
                updateY = true;
            }
            updateY = g_MoveWork.waterRange > 0.0f || updateY;
            if (FollowsY(this, updateY)) {
                m_SystemCtrl->prevPos.set_y(effPos.get_y());
            }
            f32 curY = m_SystemCtrl->pos.get_y();
            f32 targetY = m_SystemCtrl->prevPos.get_y();
            f32 nextY = curY + (targetY - curY) * 0.2f;
            m_SystemCtrl->pos.set_y(curY == nextY ? targetY : nextY);
            m_SystemCtrl->centerPos.set_y(m_SystemCtrl->prevPos.get_y());
        }
    }

    if (!m_InDamageEvent && !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent) &&
        m_SystemCtrl->type != SYSTEM_CTRL_DAMAGE) {
        if (SearchRecoverPos(this) && isOnGround()) {
            math::Vec3 ground(0.0f, 0.0f, 0.0f);
            math::Vec3 base(m_Position._v);
            if (!IsBadRecoverPos(base, &ground) &&
                !IsBadRecoverPos(base + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(base + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(base + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
                !IsBadRecoverPos(base + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
                m_RecoverPos = m_Position;
            }
        }
    }

    bool running = m_StateManager->m_Current != nullptr && m_StateManager->m_Current->m_Id == STATE_RUN;
    if (m_RunHistory.size() > 15) {
        m_RunHistory.pop_front();
    }
    m_RunHistory.push_back(running);
    // FAKE: not used; the start of the history is read before the test, as in the game.
    const math::Vec3& oldest = m_PosHistory.front();
    static_cast<void>(oldest);
    if (m_PosHistory.size() >= 16) {
        m_PosHistory.pop_front();
    }
    m_PosHistory.emplace_back(GetPosition(this));

    SetScenePlayerPosition(g_Wld->m_GfxObj, m_Position);

    {
        CollisionResult result;
        CollisionSegment segment;
        segment.m_Start = m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
        segment.m_End = m_Position + math::Vec3(0.0f, -20.0f, 0.0f);
        g_CollisionScene->checkSegment(&result, segment, nullptr, getCollisionMask());
    }

    if ((m_StatusFlags & chr::STATUS_GROUND) != 0 && isOnGround()) {
        gfx::GobjManager* gobj = gfx::g_Manager->m_GobjManager;
        math::Vec3 pos(m_Position);
        f32 radius = gobj->m_MapParams[0];
        if (gfx::GrassDrawObj* grass = gobj->m_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(AsFloat3(pos), radius, 1);
        }
    }

    if (m_ShowRecoverPos) {
        static_cast<void>(math::Mtx43::Identity());
        math::Vec3 recoverPos = getRecoverPos();
        static_cast<void>(recoverPos);
        static_cast<void>(math::Mtx43::Identity());
    }
    if (m_ShowAccessAngle) {
        f32 worldAngle = Player::getFaceAngle() + m_ModelLoads.m_Model->getCamAngle();
        f32 rad = nn::util::DegreeToRadian(worldAngle);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        static_cast<void>(s);
        static_cast<void>(c);
        // FAKE: the style's Vec4 is copied as the SDK's colour, in two words.
        reinterpret_cast<nn::util::Color4f&>(dbg::g_DrawManager->m_Style->m_Color) = nn::util::Color4f::ConstantBlue;
        dbg::g_DrawManager->m_Style->m_Segments = 10;
        f32 radMin = nn::util::DegreeToRadian(worldAngle - m_AccessAngle);
        f32 sMin = std::sin(radMin);
        f32 cMin = std::cos(radMin);
        static_cast<void>(sMin);
        static_cast<void>(cMin);
        f32 radMax = nn::util::DegreeToRadian(worldAngle + m_AccessAngle);
        f32 sMax = std::sin(radMax);
        f32 cMax = std::cos(radMax);
        static_cast<void>(sMax);
        static_cast<void>(cMax);
    }

    g_Manager->m_Param->updateAccessWait();

    bool koopa2d = m_Koopa2D;
    if (m_Pera->m_Type == chr::PERA_BACKGROUND || koopa2d) {
        m_Position.set_z(m_KeepPosZ);
    }

    if (isOnGround() && getFootMaterial() == COL_MATERIAL_SNOW) {
        State* state = m_StateManager->m_Current;
        bool stateOk = true;
        if (state != nullptr) {
            s32 id = state->m_Id;
            if (id == STATE_PLANE_MODE || (static_cast<u32>(m_Pera->m_Type - chr::PERA_SLIT) < 3) ||
                (static_cast<u32>(id - STATE_JABARA_GRAB) < 7) || id == STATE_STYLE_CHANGE ||
                (id == STATE_STOP && m_StateManager->m_Prev != nullptr &&
                 m_StateManager->m_Prev->m_Id == STATE_JABARA_GRAB)) {
                stateOk = false;
            }
        } else if (static_cast<u32>(m_Pera->m_Type - chr::PERA_SLIT) < 3) {
            stateOk = false;
        }
        if (stateOk && !m_Koopa2D && !(m_MoveSpeed <= 0.0f)) {
            chr::Footprints* footprints = m_Footprints.get();
            footprints->m_Type = std::string_view(m_Style->m_Name) == "MarioYoshiRide" ? 6 : 0;
            m_Footprints->updateHit(math::Vec3(m_Position), m_Dir, m_MoveSpeed);
        }
    }

    m_PartyNoFollowArea = false;
    m_PartyForceRecoverArea = false;
    m_PartyNoFollowWarpPos = m_Position;
    m_PartyForceRecoverWarpPos = m_Position;
    if (m_Party != nullptr) {
        // The map's boxes in which a big partner does not follow Mario, and the places it waits at.
        static const char* const s_NoFollowBigNames[16] = {
            "BB_NoFollowPartyBig1",
            "BB_NoFollowPartyBig2",
            "BB_NoFollowPartyBig3",
            "BB_NoFollowPartyBig4",
            "BB_NoFollowPartyBig5",
            "BB_NoFollowPartyBig6",
            "BB_NoFollowPartyBig7",
            "BB_NoFollowPartyBig8",
            "BB_NoFollowPartyBig9",
            "BB_NoFollowPartyBig10",
            "BB_NoFollowPartyBig11",
            "BB_NoFollowPartyBig12",
            "BB_NoFollowPartyBig13",
            "BB_NoFollowPartyBig14",
            "BB_NoFollowPartyBig15",
            "BB_NoFollowPartyBig16",
        };
        static const char* const s_NoFollowBigPosNames[16] = {
            "BB_NoFollowPartyBig_Pos1",
            "BB_NoFollowPartyBig_Pos2",
            "BB_NoFollowPartyBig_Pos3",
            "BB_NoFollowPartyBig_Pos4",
            "BB_NoFollowPartyBig_Pos5",
            "BB_NoFollowPartyBig_Pos6",
            "BB_NoFollowPartyBig_Pos7",
            "BB_NoFollowPartyBig_Pos8",
            "BB_NoFollowPartyBig_Pos9",
            "BB_NoFollowPartyBig_Pos10",
            "BB_NoFollowPartyBig_Pos11",
            "BB_NoFollowPartyBig_Pos12",
            "BB_NoFollowPartyBig_Pos13",
            "BB_NoFollowPartyBig_Pos14",
            "BB_NoFollowPartyBig_Pos15",
            "BB_NoFollowPartyBig_Pos16",
        };
        // The same for every partner.
        static const char* const s_NoFollowNames[16] = {
            "BB_NoFollowParty1",
            "BB_NoFollowParty2",
            "BB_NoFollowParty3",
            "BB_NoFollowParty4",
            "BB_NoFollowParty5",
            "BB_NoFollowParty6",
            "BB_NoFollowParty7",
            "BB_NoFollowParty8",
            "BB_NoFollowParty9",
            "BB_NoFollowParty10",
            "BB_NoFollowParty11",
            "BB_NoFollowParty12",
            "BB_NoFollowParty13",
            "BB_NoFollowParty14",
            "BB_NoFollowParty15",
            "BB_NoFollowParty16",
        };
        static const char* const s_NoFollowPosNames[16] = {
            "BB_NoFollowParty_Pos1",
            "BB_NoFollowParty_Pos2",
            "BB_NoFollowParty_Pos3",
            "BB_NoFollowParty_Pos4",
            "BB_NoFollowParty_Pos5",
            "BB_NoFollowParty_Pos6",
            "BB_NoFollowParty_Pos7",
            "BB_NoFollowParty_Pos8",
            "BB_NoFollowParty_Pos9",
            "BB_NoFollowParty_Pos10",
            "BB_NoFollowParty_Pos11",
            "BB_NoFollowParty_Pos12",
            "BB_NoFollowParty_Pos13",
            "BB_NoFollowParty_Pos14",
            "BB_NoFollowParty_Pos15",
            "BB_NoFollowParty_Pos16",
        };
        // The places a partner is put at where it must not come back by itself.
        static const char* const s_ForceRecoverPosNames[4] = {
            "BB_ForceRecoverPosParty_Pos1",
            "BB_ForceRecoverPosParty_Pos2",
            "BB_ForceRecoverPosParty_Pos3",
            "BB_ForceRecoverPosParty_Pos4",
        };
        if (!m_NoFollowAreasChecked) {
            m_NoFollowAreasChecked = true;
            for (s32 i = 0; i < 16; i++) {
                bool big = fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowBigNames[i]);
                m_NoFollowBigExists[i] = big;
                bool small = fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowNames[i]);
                m_NoFollowExists[i] = small;
            }
        }
        if (m_Party->m_PartyMemberType == pouch::PARTY_CLOUD) {
            for (s32 i = 0; i < 16; i++) {
                if (!m_NoFollowBigExists[i]) {
                    continue;
                }
                bool inArea = !col::FindHitShape(s_NoFollowBigNames[i], math::Vec3(m_Position), 0.0f).empty();
                if (inArea) {
                    m_PartyNoFollowArea = true;
                    if (fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowBigPosNames[i])) {
                        m_PartyNoFollowWarpPos =
                            fld::g_Manager->m_ColManager->getBoundingShapePos(s_NoFollowBigPosNames[i]);
                    }
                    break;
                }
            }
        }
        if (!m_PartyNoFollowArea) {
            for (s32 i = 0; i < 16; i++) {
                if (!m_NoFollowExists[i]) {
                    continue;
                }
                bool inArea = !col::FindHitShape(s_NoFollowNames[i], math::Vec3(m_Position), 0.0f).empty();
                if (inArea) {
                    m_PartyNoFollowArea = true;
                    if (fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowPosNames[i])) {
                        m_PartyNoFollowWarpPos =
                            fld::g_Manager->m_ColManager->getBoundingShapePos(s_NoFollowPosNames[i]);
                    }
                    break;
                }
            }
        }
        if (!m_PartyNoFollowArea) {
            s32 hitIdx = -1;
            if (!col::FindHitShape("BB_ForceRecoverPosParty1", math::Vec3(m_Position), 0.0f).empty()) {
                hitIdx = 0;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty2", math::Vec3(m_Position), 0.0f).empty()) {
                hitIdx = 1;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty3", math::Vec3(m_Position), 0.0f).empty()) {
                hitIdx = 2;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty4", math::Vec3(m_Position), 0.0f).empty()) {
                hitIdx = 3;
            }
            if (hitIdx >= 0) {
                m_PartyForceRecoverArea = true;
                if (fld::g_Manager->m_ColManager->isExistBoundingShape(s_ForceRecoverPosNames[hitIdx])) {
                    m_PartyForceRecoverWarpPos =
                        fld::g_Manager->m_ColManager->getBoundingShapePos(s_ForceRecoverPosNames[hitIdx]);
                }
            }
        }
    }
}

/**
 * A point of Bowser's head in a 2D stage, from where he was (x by his facing): a segment from it
 * up by the frame's rise finds the map objects he butts. Kind 1 tests only while he jumps.
 */
struct Koopa2DHeadProbe {
    math::Vec3 offset;
    s32 kind;
};

/**
 * A sphere of Bowser's body in a 2D stage (centre from where he was, x by his facing) that finds
 * the map objects he touches. Kind 1 is off while he is on the ground, 2 while he jumps, 3 while
 * he jumps or falls; kind 0 always tests.
 */
struct Koopa2DBodyProbe {
    math::Vec3 offset;
    f32 radius;
    s32 kind;
};

/** Whether a body probe of `kind` is off with Bowser's status flags. */
static inline bool IsKoopa2DBodyProbeOff(s32 kind, const Player* player) {
    bool off = false;
    if (kind == 1) {
        off = (player->m_StatusFlags & chr::STATUS_JUMP) == 0;
    } else if (kind == 2) {
        off = (player->m_StatusFlags & chr::STATUS_JUMP) != 0;
    } else if (kind == 3) {
        off = (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0;
    }
    return off;
}

/** Whether the object is switched on. */
static inline bool IsKoopa2DOwnerOn(const collision::object::ObjRoot& owner) {
    return owner.m_Enabled && owner.m_Active;
}

/** Whether the shape is switched on, with its owner. */
static inline bool IsKoopa2DShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsKoopa2DOwnerOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

/** Bowser in the water at his height scaled by `scale`. */
static inline bool IsKoopaInWaterAt(Player* player, f32 scale) {
    if (!player->m_Koopa2D) {
        return false;
    }
    f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * scale, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

/** The map objects that are set up and not being removed. */
static inline std::list<mobj::Mobj*> GetMobjList() {
    auto& chrList = fld::g_Manager->m_MobjManager->m_ChrList;
    std::list<mobj::Mobj*> list;
    for (chr::Chr& chr : chrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getChrType());
            list.push_back(type->isKindOf(mobj::Mobj::GetStaticType()) ? static_cast<mobj::Mobj*>(&chr) : nullptr);
        }
    }
    return list;
}

/** The pointer itself, as a value the optimizer knows nothing about. */
// FAKE: __builtin_annotation: makes no code; what is worked out from the pointer stays where it is used.
template <class T>
static inline T* KeepPointer(T* pointer) {
    return reinterpret_cast<T*>(__builtin_annotation(reinterpret_cast<uintptr_t>(pointer), "fake"));
}

/**
 * The head probes: the map objects whose name is that of the part a segment hits from below
 * (and not from above), in up to the frame's steps; a hit (but at level 3) ends the jump as a
 * fall. Each object hit is marked with HIT_PLACE_FLAG_KOOPA2D_HEADHIT.
 */
// FAKE: always_inline: so that it is written out at each use, as in the game.
template <s32 N>
__attribute__((always_inline)) static inline std::vector<mobj::Mobj*> HitKoopa2DHead(Player* player, const Koopa2DHeadProbe (&probes)[N],
                                                                                     s32 steps, f32 rise, f32 dir) {
    std::vector<mobj::Mobj*> hits;
    // FAKE: KeepPointer for `self`, `jump` and `params`, so that the addresses of the members are formed inside
    // this loop.
    Player* jumper = KeepPointer(player);
    for (s32 i = 0; i < steps; i++) {
        bool hit = false;
        math::Vec3 from = player->m_SetPos;
        math::Vec3 up(0.0f, rise * ((i + 1.0f) / static_cast<f32>(steps)), 0.0f);
        Player* self = KeepPointer(player);
        Player* jump = KeepPointer(jumper);
        for (const Koopa2DHeadProbe& probe : probes) {
            s32 kind = probe.kind;
            u32 status = player->m_StatusFlags;
            math::Vec3 offset = probe.offset;
            offset.set_x(dir * offset.get_x());
            math::Vec3 start = from + offset;
            math::Vec3 end = start + up;
            CollisionSegment upSegment(start, end);
            CollisionResult up;
            CollisionResult down;
            CollisionSegment downSegment(upSegment.m_End, upSegment.m_Start);
            u64 mask = player->getCollisionMask() | COL_FLAG_IGNORE_KAKURE;
            g_CollisionScene->checkSegment(&up, upSegment, nullptr, mask);
            g_CollisionScene->checkSegment(&down, downSegment, nullptr, mask);
            if (kind != 1 || (status & chr::STATUS_JUMP) != 0) {
                const char* name = static_cast<const char*>(up.m_Object);
                if (name != nullptr && down.m_Object == nullptr) {
                    std::string_view part(name);
                    std::list<mobj::Mobj*> chrs = GetMobjList();
                    for (mobj::Mobj* chr : chrs) {
                        if (std::string_view(chr->m_Name) == part) {
                            hits.push_back(chr);
                            if (self->getKoopa2DLevel() != 3) {
                                hit = true;
                            }
                        }
                    }
                    if (hit) {
                        // The jump's parameters become those of its fall.
                        // FAKE: through two locals, the second pair first, so that the copy ends after
                        // m_Jump.step is set.
                        u64 fall[2];
                        std::memcpy(&fall[1], &player->m_Jump.data->fallParams[2], sizeof(fall[1]));
                        std::memcpy(&fall[0], player->m_Jump.data->fallParams, sizeof(fall[0]));
                        player->m_Jump.step = 0.0f;
                        u8* params = reinterpret_cast<u8*>(KeepPointer(jump->m_Jump.params));
                        std::memcpy(params, &fall[0], sizeof(fall[0]));
                        std::memcpy(params + sizeof(fall[0]), &fall[1], sizeof(fall[1]));
                        player->m_Jump.falling = true;
                    }
                }
            }
        }
        if (hit) {
            break;
        }
    }
    for (mobj::Mobj* chr : hits) {
        chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_KOOPA2D_HEADHIT;
    }
    hits.clear();
    return std::move(hits);
}

/** The map objects whose shape "." the sphere `probe` touches. `nameLength`: the length of that name. */
// FAKE: always_inline: so that it is written out at each use, as in the game.
__attribute__((always_inline)) static inline void HitKoopa2DSphere(const collision::hit::ShapeObj& probe, bool off, size_t nameLength,
                                                                   std::vector<mobj::Mobj*>& hits) {
    std::list<mobj::Mobj*> chrs = GetMobjList();
    for (mobj::Mobj* chr : chrs) {
        collision::object::ObjRoot* root = chr->m_HitShape;
        if (root == nullptr) {
            continue;
        }
        // FAKE: __builtin_annotation: makes the name here, in the loop, and not before it.
        collision::hit::ShapeObj* body = root->FindShape(std::string_view(".", __builtin_annotation(nameLength, "fake")));
        if (!off && IsKoopa2DShapeOn(body) &&
            collision::hit::HitShapeObj(probe, *body, math::Mtx43::Identity(), root->m_Matrix, nullptr)) {
            hits.push_back(chr);
        }
    }
}

/** ShapeObj::SetShape for a sphere. */
// FAKE: always_inline: so that it is written out at each use, as in the game.
__attribute__((always_inline)) static inline void SetSphere(collision::hit::ShapeObj& obj, const collision::shape::Sphere& value) {
    collision::shape::Sphere* shape = reinterpret_cast<collision::shape::Sphere*>(obj.m_Shape);
    obj.MarkChanged();
    obj.ClearShape();
    shape->radius = value.radius;
    obj.m_ShapeKind = collision::hit::ShapeKindOf<collision::shape::Sphere>::value;
    shape->center._v = value.center._v;
    obj.m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::Sphere>::s_Instance;
    obj.MarkChanged();
}

/**
 * The shape entry of a body probe: a sphere that meets the map's areas and objects. `groups`: its group (low word) and
 * the mask of the groups it meets.
 */
static inline collision::hit::ShapeObj MakeBodyProbe(const Koopa2DBodyProbe& probe, const math::Vec3& from, f32 dir, u64 groups) {
    collision::hit::ShapeObj sphere;
    static_assert(offsetof(collision::hit::ShapeObj, m_CollideMask) == offsetof(collision::hit::ShapeObj, m_Group) + 4,
                  "ShapeObj layout");
    std::memcpy(&sphere.m_Group, &groups, sizeof(groups));
    math::Vec3 offset = probe.offset;
    offset.set_x(dir * offset.get_x());
    collision::shape::Sphere shape;
    shape.center._v = (from + offset)._v;
    shape.radius = probe.radius;
    SetSphere(sphere, shape);
    sphere.m_BlockedMask = 0;
    return sphere;
}

/** The shape entry of level 0's one body probe: a small sphere in front of him. */
static inline collision::hit::ShapeObj MakeSmallProbe(const math::Vec3& from, f32 dir) {
    collision::shape::Sphere shape;
    shape.center._v = (from + math::Vec3(dir, 1.5f, 0.0f))._v;
    shape.radius = 0.6f;
    collision::hit::ShapeObj sphere(PLAYER_GROUP, PLAYER_COLLIDE_MASK);
    SetSphere(sphere, shape);
    sphere.m_BlockedMask = 0;
    return sphere;
}

/**
 * One level's probes: the head's, then the body's; each object the body touches is marked with
 * HIT_PLACE_FLAG_KOOPA2D_BODYHIT.
 */
// FAKE: always_inline: so that it is written out at each use, as in the game.
template <s32 N, s32 M>
__attribute__((always_inline)) static inline void HitKoopa2DLevel(Player* player, const Koopa2DHeadProbe (&head)[N],
                                                                  const Koopa2DBodyProbe (&probes)[M],
                                                                  f32 rise, std::vector<mobj::Mobj*>& hits) {
    dbg::g_DrawManager->m_Style->m_Enabled = false;
    math::Vec3 from = player->m_SetPos;
    bool left = player->m_Direction.isLeft();
    s32 steps = static_cast<s32>(std::ceil(player->m_Owner->m_Clock->m_Frames));
    f32 dir = left ? -1.0f : 1.0f;
    hits = HitKoopa2DHead(player, head, steps, rise, dir);
    const Koopa2DBodyProbe* probe = probes;
    // FAKE: the annotations keep the two constants values of their own, made before the loop.
    u64 groups = __builtin_annotation(static_cast<u64>(PLAYER_COLLIDE_MASK) << 32 | PLAYER_GROUP, "fake");
    size_t nameLength = __builtin_annotation(static_cast<size_t>(1), "fake");
    for (const Koopa2DBodyProbe* end = probes + M; probe != end; probe++) {
        bool off = IsKoopa2DBodyProbeOff(probe->kind, player);
        collision::hit::ShapeObj sphere = MakeBodyProbe(*probe, from, dir, groups);
        HitKoopa2DSphere(sphere, off, nameLength, hits);
    }
    for (mobj::Mobj* chr : hits) {
        chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_KOOPA2D_BODYHIT;
    }
}

/** Level 0's probes: the head's, then one sphere in front. */
// FAKE: always_inline: so that it is written out at each use, as in the game.
__attribute__((always_inline)) static inline void HitKoopa2DSmall(Player* player, const Koopa2DHeadProbe (&head0)[3], f32 rise,
                                                                  std::vector<mobj::Mobj*>& hits) {
    dbg::g_DrawManager->m_Style->m_Enabled = false;
    math::Vec3 from = player->m_SetPos;
    bool left = player->m_Direction.isLeft();
    s32 steps = static_cast<s32>(std::ceil(player->m_Owner->m_Clock->m_Frames));
    f32 dir = left ? -1.0f : 1.0f;
    hits = HitKoopa2DHead(player, head0, steps, rise, dir);
    {
        collision::hit::ShapeObj sphere = MakeSmallProbe(from, dir);
        HitKoopa2DSphere(sphere, false, 1, hits);
    }
    for (mobj::Mobj* chr : hits) {
        chr->m_HitPlaceFlags |= collision::hit::HIT_PLACE_FLAG_KOOPA2D_BODYHIT;
    }
}

/**
 * Bowser's hits on the map objects of his 2D stages, by his level: the blocks his head butts (the jump turns into a
 * fall) and those his body touches.
 */
void Player::updateKoopa2DHit() {
    // The spheres of Bowser's body, by his level.
    const Koopa2DBodyProbe body1[] = {
        {math::Vec3(3.2f, 5.5f, 0.0f), 2.4f, 0},
        {math::Vec3(2.6f, 3.0f, 0.0f), 1.6f, 2},
        {math::Vec3(-1.0f, 4.4f, -0.0f), 2.5f, 1},
    };
    const Koopa2DBodyProbe body2[] = {
        {math::Vec3(4.5f, 7.5f, 0.0f), 3.4f, 0},
        {math::Vec3(3.6f, 3.0f, 0.0f), 1.6f, 2},
        {math::Vec3(-1.5f, 5.9f, -0.0f), 3.6f, 1},
    };
    const Koopa2DBodyProbe body3[] = {
        {math::Vec3(10.0f, 16.2f, 0.0f), 8.0f, 0},
        {math::Vec3(9.0f, 7.5f, 0.0f), 3.0f, 2},
        {math::Vec3(5.0f, 4.0f, 0.0f), 3.0f, 3},
        {math::Vec3(-4.3f, 14.2f, -0.0f), 7.4f, 1},
    };
    // The points of his head, by his level.
    const Koopa2DHeadProbe head0[] = {
        {math::Vec3(1.2f, 1.6f, 0.0f), 1},
        {math::Vec3(0.0f, 1.6f, 0.0f), 0},
        {math::Vec3(-0.9f, 1.6f, -0.0f), 0},
    };
    const Koopa2DHeadProbe head1[] = {
        {math::Vec3(2.5f, 7.4f, 0.0f), 0},
        {math::Vec3(5.0f, 6.5f, 0.0f), 1},
        {math::Vec3(0.0f, 6.7f, 0.0f), 0},
        {math::Vec3(-2.5f, 6.2f, -0.0f), 0},
    };
    const Koopa2DHeadProbe head2[] = {
        {math::Vec3(5.0f, 10.2f, 0.0f), 0},
        {math::Vec3(7.6f, 9.0f, 0.0f), 1},
        {math::Vec3(2.5f, 10.0f, 0.0f), 0},
        {math::Vec3(0.0f, 9.4f, 0.0f), 0},
        {math::Vec3(-2.5f, 9.0f, -0.0f), 0},
        {math::Vec3(-4.5f, 6.8f, -0.0f), 0},
    };
    const Koopa2DHeadProbe head3[] = {
        {math::Vec3(17.0f, 19.4f, 0.0f), 1},
        {math::Vec3(14.5f, 20.4f, 0.0f), 0},
        {math::Vec3(12.0f, 23.2f, 0.0f), 0},
        {math::Vec3(9.5f, 22.7f, 0.0f), 0},
        {math::Vec3(7.0f, 23.2f, 0.0f), 0},
        {math::Vec3(5.5f, 23.2f, 0.0f), 0},
        {math::Vec3(3.0f, 19.4f, 0.0f), 0},
        {math::Vec3(0.5f, 18.7f, 0.0f), 0},
        {math::Vec3(-2.0f, 21.0f, -0.0f), 0},
        {math::Vec3(-4.5f, 20.1f, -0.0f), 0},
        {math::Vec3(-7.0f, 18.1f, -0.0f), 0},
        {math::Vec3(-9.5f, 15.3f, -0.0f), 0},
        {math::Vec3(-12.0f, 5.6f, -0.0f), 0},
    };

    // How far up the head probes reach this frame.
    f32 moved = m_Position.get_y() - m_SetPos.get_y();
    u32 status = m_StatusFlags;
    s32 level = getKoopa2DLevel();
    f32 rise;
    if ((status & chr::STATUS_JUMP) == 0) {
        rise = level == 0 ? 0.2f : (level == 3 ? 3.5f : 0.0f);
    } else {
        rise = moved;
        if (level == 0 && (IsKoopaInWaterAt(this, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWaterAt(this, 0.7f))) {
            rise = 1.0f;
        }
        rise += 0.5f;
    }

    std::vector<mobj::Mobj*> hits;
    switch (getKoopa2DLevel()) {
    case 0:
        HitKoopa2DSmall(this, head0, rise, hits);
        break;
    case 1:
        HitKoopa2DLevel(this, head1, body1, rise, hits);
        break;
    case 2:
        HitKoopa2DLevel(this, head2, body2, rise, hits);
        break;
    case 3:
        HitKoopa2DLevel(this, head3, body3, rise, hits);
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

/** The offset Bowser's landing smoke is started at. */
static inline const math::Vec3& LandingSmokeOffset() {
    static const math::Vec3 s_Offset(nn::util::Vector3f::ConstantZero);
    return s_Offset;
}

/** Bowser's big landing shakes the screen for six frames (the camera's first channel). */
static inline void ShakeLanding() {
    gfx::cam::Shake::Channel& shake = cam::GetCamera()->m_Shake->m_Channels[0];
    shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
    shake.m_Width = 0.1f;
    shake.m_Height = 0.1f;
    shake.m_Count = 6.0f;
    shake.m_Frames = 6.0f;
}

/**
 * The landing's sound and effect, with the ground pound's splash on water. Bowser has a sound of his own, and in his 2D
 * stages one for each of his sizes with smoke; from level 2 on the screen shakes. Nothing in the water there.
 */
void Player::playLanding(bool checkGround) {
    if (!m_Koopa2D) {
        if (m_LandingSE && m_SurfaceFound && isState(STATE_HIP_ATTACK) &&
            (m_StatusFlags & chr::STATUS_FALL) != 0) {
            const char* label = nullptr;
            if (m_SurfaceMaterial == chr::COL_MATERIAL_WATERSOAP) {
                label = "SE_MAR_KururinJump_Landing_WaterSoap";
            } else if (m_SurfaceMaterial == chr::COL_MATERIAL_WATER) {
                label = "SE_MAR_KururinJump_Landing_Water";
            }
            if (label != nullptr) {
                playSE(label, 1.0f, 0.0f);
            }
        }
        Chr::playLanding(checkGround);
    }
    if (pouch::g_PouchData->side != pouch::SIDE_KOOPA) {
        return;
    }
    if (m_Koopa2D) {
        math::Vec3 pos = m_Position;
        if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return;
        }
    }
    StopWait* stop = m_StopWait.get();
    // FAKE: branch weight: it decides the order of the blocks.
    bool stopped = (stop->stopped && __builtin_expect_with_probability(!stop->restarting, 1, 0.7))
                       ? true
                       : (*reinterpret_cast<const u8*>(&stop->request) != 0);
    if (m_Koopa2D) {
        bool highFall = (m_FallStartY - m_Position.get_y()) >= 4.8f;
        if ((stopped | highFall) != 1) {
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
    std::strcpy(m_LandingSELabel, "SE_KPA_LND");
    bool landingSE = m_LandingSE;
    bool landingEffect = m_LandingEffect;
    m_LandingSE = true;
    m_LandingEffect = false;
    Chr::playLanding(checkGround);
    if (!landingSE) {
        m_LandingSE = false;
    }
    if (landingEffect) {
        m_LandingEffect = true;
    }
    m_LandingSELabel[0] = '\0';
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

/**
 * Sizes the collision object and the character from the style in use (SetStyleSize without
 * taking a style).
 */
// FAKE: always_inline: the game has it written out at each use.
__attribute__((always_inline)) static inline void ApplyStyleSize(Player* player) {
    f32 width = player->m_Style->m_HitSize.get_x() * 2.0f;
    f32 height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
    player->m_HitWidth = width;
    player->m_HitDepth = width;
    player->m_RenderWidth = width;
    player->m_RenderDepth = width;
    player->m_HitHeight = height;
    player->m_RenderHeight = height;
    player->setHitSize(math::Vec3(width, height, width));
    chr::HitObj* hit = player->m_HitObj;
    hit->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    hit = player->m_HitObj;
    hit->baseSize = size;
    hit->size = size;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
}

// The modes that have no chr::PERA_* name.
const s32 STYLE_MODE_NONE = 0;
const s32 STYLE_MODE_YOSHI = 6;   // Mario rides Yoshi
const s32 STYLE_MODE_BARREL = 7;  // Bobbery's place in a barrel, lifted by Mario

/** Mario's scale outside the background. */
static inline const math::Vec3& PlainScale() {
    static const math::Vec3 s_Scale(nn::util::Vector3f::ConstantOne);
    return s_Scale;
}

/**
 * The paper mode changed to `event` (chr::PERA_* and the STYLE_MODE_* here): takes the mode's style and jump, sizes
 * the player for it, and records the pouch's entry mode.
 */
void Player::onAnimeEvent(s32 event) {
    switch (event) {
    case STYLE_MODE_NONE: {
        // The base's: turns as the model set allows.
        if (m_ModelLoads.m_ModelKind == MODEL_KIND_PAPER && m_ModelLoads.hasBackModel()) {
            m_Direction.setPeraType(chr::PeraType_HaveBackModel);
        } else {
            m_Direction.setPeraType(chr::PeraType_Normal);
        }
        m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
        m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
        m_Direction.m_Flags = (m_Direction.m_Flags & ~chr::DIRECTION_KEEP_SIDE) | chr::DIRECTION_RESET_PERA;
        if (m_Pera->m_Type == chr::PERA_BACKGROUND) {
            m_Scale = PlainScale();
        }
        if (m_Pera->m_Type != chr::PERA_BACKGROUND) {
            m_Direction.m_Flags &= ~chr::DIRECTION_RESET_PERA;
        }
        switch (pouch::g_PouchData->side) {
        case pouch::SIDE_PEACH:
            *m_Style = *FindPlayerData("Peach");
            break;
        case pouch::SIDE_KOOPA:
            *m_Style = *FindPlayerData("Koopa");
            break;
        default:
            *m_Style = *FindPlayerData("NormalMario");
            break;
        }
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        // Back from the background, the slit, the roll or the ship.
        if (static_cast<u32>(m_Pera->m_Type - chr::PERA_BACKGROUND) < 4) {
            ApplyStyleSize(this);
            m_HitObj->slitMode = false;
            m_HitObj->rollMode = false;
            m_HitObj->shipMode = false;
            std::strcpy(m_LandingSELabel, "SE_MAR_LND");
            std::strcpy(m_JumpSELabel, "SE_MAR_Jump");
        }
        pouch::g_PouchData->entryMode = ENTRY_MODE_NONE;
        break;
    }
    case chr::PERA_DUCT:
        *m_Style = *FindPlayerData("DuctMario");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        break;
    case chr::PERA_BACKGROUND:
        *m_Style = *FindPlayerData("MarioBackGround");
        m_Scale = PlainScale() * 0.6f;
        ApplyStyleSize(this);
        break;
    case chr::PERA_SLIT:
        *m_Style = *FindPlayerData("MarioSlitMode");
        m_Direction.setPeraType(chr::PeraType_PaperMode);
        ApplyStyleSize(this);
        m_HitObj->slitMode = true;
        m_HitObj->rollMode = false;
        pouch::g_PouchData->entryMode = ENTRY_MODE_PAPER;
        break;
    case chr::PERA_ROLL:
        *m_Style = *FindPlayerData("MarioRollMode");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        m_Direction.setPeraType(chr::PeraType_Nothing);
        ApplyStyleSize(this);
        m_HitObj->slitMode = false;
        m_HitObj->rollMode = true;
        pouch::g_PouchData->entryMode = ENTRY_MODE_ROLL;
        std::strcpy(m_LandingSELabel, "SE_MAR_Roll_LND");
        std::strcpy(m_JumpSELabel, "SE_MAR_Roll_Jump");
        break;
    case chr::PERA_SHIP:
        *m_Style = *FindPlayerData("MarioShipMode");
        ApplyStyleSize(this);
        m_HitObj->shipMode = true;
        pouch::g_PouchData->entryMode = ENTRY_MODE_SHIP;
        break;
    case STYLE_MODE_YOSHI:
        *m_Style = *FindPlayerData("MarioYoshiRide");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        pouch::g_PouchData->entryMode = ENTRY_MODE_YOSHI;
        break;
    case STYLE_MODE_BARREL:
        *m_Style = *FindPlayerData("MarioBarrelLift");
        break;
    case chr::PERA_DOT:
        *m_Style = *FindPlayerData("DotMario");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        m_Direction.setPeraType(chr::PeraType_DotMode);
        ChangeMotionInline(this, "ドットモード");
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

/** The locator `name` of a render object, or null. */
template <class Obj>
static gfx::lct::Locator* FindLocatorIn(Obj* obj, const char* name) {
    s32 bone = obj->m_Locators->findBoneIndex(name);
    if (bone == -1) {
        return nullptr;
    }
    gfx::lct::Manager* locators = obj->m_Locators;
    if (gfx::lct::Locator* locator = locators->findLocator(bone)) {
        return locator;
    }
    return locators->add(bone);
}

gfx::lct::Locator* FindLocator(chr::Chr* chr, const char* name) {
    return FindLocatorIn(chr->m_ModelLoads.m_Model->getCurrentObj(), name);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

void Player::playHammerHitEffect(const math::Mtx43& mtx, bool alt) {
    std::string model = chr::FindModelName(std::string(m_SystemCtrl->hammerHitModel));
    if (m_HammerSE) {
        math::Vec3 pos = mtx.get_axis_w();
        playMaterialSE(m_HammerSELabel, model.c_str(), m_SystemCtrl->hammerHitMaterial, false, 1.0f, 0.0f);
        PlayAttackFxSE(this, pos);
    }
    if (!m_HammerEffect) {
        return;
    }
    std::string label(alt ? m_HammerHitEffectLabel2 : m_HammerHitEffectLabel);
    if (m_Pera->m_Type == chr::PERA_BACKGROUND) {
        label.append("_BG");
    }
    const char* attr;
    {
        col::Manager* collision = fld::g_Manager->m_ColManager;
        math::Vec3 pos = mtx.get_axis_w();
        attr = collision->findAttribute(pos);
    }
    playMaterialEffect(label.c_str(), model.c_str(), m_SystemCtrl->hammerHitMaterial, &mtx, attr, nullptr, false);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

void Player::updatePosHistory(f32 speed, const math::Vec3& move) {
    // The move of one frame.
    math::Vec3 step = move;
    if (speed > 0.01f) {
        step /= speed;
    }
    math::Vec3 xz = step;
    xz.set_y(0.0f);
    f32 inertia = collision::dbg::g_DebugFlag.m_SlideInertia;
    if (inertia >= 1.0f) {
        m_SlideVecPrev = step.XZ();
    } else {
        // The slide keeps `inertia` of itself and takes at least the rest of the step.
        math::Vec3 dir = xz;
        f32 length = dir.Length();
        f32 keep = inertia / (1.0f - inertia);
        f32 whole = length / (1.0f - inertia);
        f32 add = keep * length;
        if (!dir.Normalize()) {
            dir = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        f32 rest = whole - m_SlideVec.Length();
        // FAKE: a use of `length` that makes no code.
        FAKE_VALUE_FP_DEP(rest, length);
        math::Vec3 slide = m_SlideVecPrev + dir * std::max(rest, add);
        slide -= slide * inertia;
        if (slide.Length() > getRunSpeed()) {
            slide.Normalize();
            slide *= getRunSpeed();
        }
        m_SlideVecPrev = slide;
    }
    m_SlideVec = step.XZ();
    s32 count = static_cast<s32>(std::roundf(speed));
    for (s32 i = 0; i < count; i++) {
        m_MoveHistory.push_back(xz);
    }
    u64 maxHistory = static_cast<u64>(collision::dbg::g_DebugFlag.m_MoveHistoryMax);
    while (m_MoveHistory.size() > maxHistory) {
        m_MoveHistory.pop_front();
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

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
        FunctionDecl("damage::water::callback_func").c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

/** Mario fell into the abyss: runs the event that brings him back. */
void Player::startAbyssFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::abyss::callback_func").c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (m_SystemCtrlEvent.get() != nullptr) {
        as::g_Manager->executeContext(m_SystemCtrlEvent);
    }
}

/** Mario fell into lava: runs the event that brings him back. */
void Player::startLavaFall() {
    if (m_SystemCtrl->type == SYSTEM_CTRL_DAMAGE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        return;
    }
    m_SystemCtrl->type = SYSTEM_CTRL_DAMAGE;
    m_SystemCtrlEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "fall").c_str(), m_ScriptRes.getAs<res::ResScript>()->getScript(),
        FunctionDecl("damage::lava::callback_func").c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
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

bool Player::isSlitNarrowArea() {
    // Walls on both sides along the camera, in front of the player and behind, two units up; or
    // the player is already in a gap.
    math::Vec3 base = m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
    f32 sideAngle = m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sideSin = std::sin(sideAngle);
    f32 sideCos = std::cos(sideAngle);
    math::Vec3 side(0.0f, 0.0f, 0.0f);
    side.set_x(sideCos * 1.2f - sideSin * 0.0f);
    side.set_z(sideSin * 1.2f + sideCos * 0.0f);
    f32 frontAngle = m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 frontSin = std::sin(frontAngle);
    f32 frontCos = std::cos(frontAngle);
    math::Vec3 front(0.0f, 0.0f, 0.0f);
    front.set_x(frontCos * 0.0f - frontSin * 1.2f);
    front.set_z(frontSin * 0.0f + frontCos * 1.2f);
    math::Vec3 ahead = base + front;
    CollisionResult resAheadRight;
    CollisionResult resAheadLeft;
    CollisionResult resBehindRight;
    CollisionResult resBehindLeft;
    CollisionSegment segAheadRight(ahead, ahead + side);
    CollisionSegment segAheadLeft(ahead, ahead - side);
    math::Vec3 behind = base - front;
    CollisionSegment segBehindRight(behind, behind + side);
    CollisionSegment segBehindLeft(behind, behind - side);
    bool aheadRight = g_CollisionScene->checkSegment(&resAheadRight, segAheadRight, nullptr, getCollisionMask());
    bool aheadLeft = g_CollisionScene->checkSegment(&resAheadLeft, segAheadLeft, nullptr, getCollisionMask());
    bool behindRight = g_CollisionScene->checkSegment(&resBehindRight, segBehindRight, nullptr, getCollisionMask());
    bool behindLeft = g_CollisionScene->checkSegment(&resBehindLeft, segBehindLeft, nullptr, getCollisionMask());
    bool narrow = false;
    if ((aheadRight && aheadLeft) || (behindRight && behindLeft)) {
        narrow = true;
    }
    return narrow | (g_MoveWork.slitDepth > 0);
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

/** Mario is Bowser in a side scrolling stage, in the size `mode` (0 to 3). */
void Player::setKoopa2DMode(s32 mode) {
    m_Koopa2D = true;
    // The level's motion and style.
    switch (mode) {
    case 0:
        ChangeMotionInline(this, "2DLv0");
        *m_Style = *FindPlayerData("KoopaActionLv0");
        break;
    case 1:
        ChangeMotionInline(this, "2DLv1");
        *m_Style = *FindPlayerData("KoopaActionLv1");
        break;
    case 2:
        ChangeMotionInline(this, "2DLv2");
        *m_Style = *FindPlayerData("KoopaActionLv2");
        break;
    case 3:
        ChangeMotionInline(this, "2DLv3");
        *m_Style = *FindPlayerData("KoopaActionLv3");
        break;
    default:
        break;
    }
    m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
    ApplyStyleSize(this);
    m_HitObj->koopa2D = true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

/** Gives Yoshi's models the textures of his colour. */
void Player::applyYoshiColor() {
    base::Model* model = m_ModelLoads.m_Model.get();
    s32 count = static_cast<s32>(model->m_Objs.size());
    const char* const* names = g_YoshiModels[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color];
    for (s32 i = 0; i < count; i++) {
        // The name of the object's model file.
        const char* name = model->m_Objs[i]->obj->m_G3dFile->GetName();
        if (std::strncmp(name, "YOSB", 4) != 0) {
            continue;
        }
        if (std::strcmp(name, names[0]) == 0) {
            continue;
        }
        char path[0x100];
        std::snprintf(path, sizeof(path), "contents:/character/pera/%s.bfres", names[0]);
        fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
        // The file is set first (the old one goes with the old deleter), then the deleter.
        m_YoshiColorFile.reset(file);
        m_YoshiColorFile.get_deleter() = [](fs::ResFile* f) { f->m_Manager->release(f); };
        char bntxName[0x100];
        std::snprintf(bntxName, sizeof(bntxName), "%s.bntx", names[0]);
        nn::g3d::ResFile* resFile = nn::g3d::ResFile::ResCast(m_YoshiColorFile->getData());
        const nn::g3d::ResDic* dic = resFile->GetExternalFileDic();
        if (dic == nullptr) {
            continue;
        }
        s32 texIdx = dic->FindIndex(bntxName);
        if (texIdx == -1) {
            continue;
        }
        nn::g3d::ResExternalFile* external = resFile->GetExternalFile(texIdx);
        if (external == nullptr) {
            continue;
        }
        nn::gfx::ResTextureFile* texFile = nn::gfx::ResTextureFile::ResCast(external->pData);
        // FAKE: obj is read through a cast of the node, so that it is read again for each use.
        gfx::models::DefaultObj* obj = *reinterpret_cast<gfx::models::DefaultObj**>(model->m_Objs[i]);
        s32 materialCount = obj->m_G3dModel.GetMaterialCount();
        for (s32 j = 0; j < materialCount; j++) {
            nn::g3d::MaterialObj* material = obj->m_G3dModel.GetMaterial(j);
            s32 textureCount = material->GetResource()->GetTextureCount();
            for (s32 k = 0; k < textureCount; k++) {
                material->SetTexture(k, material->GetResource()->GetTexture(k));
            }
        }
        model->m_Objs[i]->obj->setTextureFile(0, texFile);
        return;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

/** The badges of the Attack FX sounds (the sound each plays: SetPikkyoronSE). */
static const char* const sAttackFxBadges[] = {
    "ITEM_BADGE_PIKKYORO_R",
    "ITEM_BADGE_PIKKYORO_Y",
    "ITEM_BADGE_PIKKYORO_B",
    "ITEM_BADGE_PIKKYORO_G",
    "ITEM_BADGE_PIKKYORO_P",
};

/** How many of the badge `id` are equipped. */
static inline s32 CountEquippedBadge(const char* id) {
    s32 count = 0;
    pouch::PouchData* data = pouch::g_PouchData;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (data->equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

void PlayAttackFxSE(Player* player, const math::Vec3& pos) {
    (void)player;
    std::vector<s32> sounds;
    if (CountEquippedBadge(sAttackFxBadges[0]) != 0) {
        sounds.push_back(0);
    }
    if (CountEquippedBadge(sAttackFxBadges[1]) != 0) {
        sounds.push_back(1);
    }
    if (CountEquippedBadge(sAttackFxBadges[2]) != 0) {
        sounds.push_back(2);
    }
    if (CountEquippedBadge(sAttackFxBadges[3]) != 0) {
        sounds.push_back(3);
    }
    if (CountEquippedBadge(sAttackFxBadges[4]) != 0) {
        sounds.push_back(4);
    }
    if (sounds.size() == 0) {
        return;
    }
    std::string label;
    const s32* sound = &sounds[0];
    if (sounds.size() > 1) {
        s32 count = static_cast<s32>(sounds.size());
        s32 index = 0;
        if (count != 0) {
            std::uniform_int_distribution<s32> pick(0, std::abs(count) - 1);
            index = pick(math::g_RandomEngine);
        }
        sound = &sounds[index];
    }
    SetPikkyoronSE(label, *sound);
    if (!label.empty()) {
        snd::se::PlayPos("", label.c_str(), pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "collision/mesh/mesh_data.h"
#include "wld/fld/player/hammer.h"
#include <limits>

namespace wld {
namespace fld {
namespace player {
RollWork::RollWork() : soundTurn(0.0f), dustTurn(0.0f), lastStep(0.0f) {}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

}  // namespace

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld

// Kept (possibly original): explicit instantiations of the destructor of PlaneMode's s_Touched and
// s_TouchedPrev, which the game has here four times.
template class std::__vector_base<void*, std::allocator<void*>>;
template class std::__vector_base<u32, std::allocator<u32>>;
template class std::__vector_base<s32, std::allocator<s32>>;
