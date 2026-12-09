#include "wld/chr/kind_cast.h"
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
#include "gfx/model_reflection_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/pera_chara.h"
#include "gfx/script_targets.h"
#include "wld/chr/color.h"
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

namespace wld {
namespace fld {
namespace player {
static inline f32 WrapAngle(f32 angle);
static inline f32 StickAngle(f32 x, f32 z);
static inline void stopVibrationSe(snd::Handle& handle) {
    snd::se::Stop(handle, snd::Fade(0.0f));
}
}  // namespace player
}  // namespace fld
}  // namespace wld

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
    player->m_HitObj->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    player->m_HitObj->maxRadius = x < z ? z : x;
    player->m_HitObj->minRadius = z < x ? z : x;
    player->m_HitObj->baseSize = size;
    player->m_HitObj->size = size;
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
        return getStateManager()->m_Roll.dirLeft;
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
    Flags* flags = *reinterpret_cast<Flags* const volatile*>(&m_Flags);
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

// Reads an unmapped f32 field from `g_CollisionParam` at byte `offset`.
static inline f32 ReadCollisionParamF32(size_t offset) {
    return *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_CollisionParam) + offset);
}

// Reads an unmapped s32 field from `g_CollisionParam` at byte `offset`.
static inline s32 ReadCollisionParamS32(size_t offset) {
    return *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&g_CollisionParam) + offset);
}

static inline f32 ReadActionParamF32(size_t offset) {
    return *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_ActionParam) + offset);
}


// Whether batch instance `groupIdx` of `entry` is visible and not marked uncrushable (+0xc48 bit 0).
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
    if (batchGroup.m_Flag) {
        return false;
    }
    const gfx::GobjGroup* groupData = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
    if (groupData == nullptr) {
        return false;
    }
    return (*reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(groupData) + 0xc48) & 1) == 0;
}

// Computes the world-space position of `inst` using its source model's shape matrix when present.
static inline math::Vec3 GetBatchInstanceWorldPos(const gfx::models::BatchObj* batch,
                                                  const gfx::models::BatchObj::Instance& inst) {
    float32x4x4_t bone = batch->m_Source != nullptr
                             ? batch->m_Source->getShapeMatrix(batch->m_Groups[inst.m_Group].m_Shape)._m
                             : nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
    return math::Vec3(nn::util::neon::VectorTransform(inst.m_Matrix._m.val[3], bone));
}

}  // namespace

static void EmitGobjItem(const math::Vec3& pos);

// 0x7100519ca0
void Player::updateHammerHit() {
    Hammer* hammer = m_Hammer.get();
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
        hammer->m_HitPos.set_x(result->pos.get_x());
        hammer->m_HitPos.set_y(result->pos.get_y());
        hammer->m_HitPos.set_z(result->pos.get_z());
        hammer->m_HitNormal.set_x(result->normal.get_x());
        hammer->m_HitNormal.set_y(result->normal.get_y());
        hammer->m_HitNormal.set_z(result->normal.get_z());
        hammer->m_HitFrom.set_x(result->from.get_x());
        hammer->m_HitFrom.set_y(result->from.get_y());
        hammer->m_HitFrom.set_z(result->from.get_z());
        hammer->m_HitTo.set_x(result->to.get_x());
        hammer->m_HitTo.set_y(result->to.get_y());
        hammer->m_HitTo.set_z(result->to.get_z());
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
            attribute = mesh != nullptr ? *reinterpret_cast<const u8*>(&mesh->attribute) : 0;
        }
        bool reached = false;
        if (!hit && hammer->m_SwingTime != 0.0f) {
            reached = (hammer->m_HitFrame - ReadCollisionParamF32(0x100)) <= hammer->m_SwingTime;
        }
        if (!result->passes || reached) {
            hammer->m_HitFlags |= HAMMER_HIT;
            hammer->m_HitStep = 2;
            m_HitShape->findPart("hammer")->enabled = false;
        } else {
            reinterpret_cast<HammerPart*>(hammerPart)->swingPassed = true;
            hammer->m_SwingTime = hammer->m_SwingTime < result->frame ? result->frame : hammer->m_SwingTime;
            u64 flags = mesh != nullptr ? mesh->flags : 0;
            hammer->m_HitThrough = (flags >> 31) & 1;
            passed = true;
        }
        hit = true;
    }
    if (hit) {
        m_SystemCtrl->hammerHitAttribute = attribute;
        snd::Handle& signal = m_ModelLoads.m_Model.get()->m_SoundSignal;
        if (signal.isValid()) {
            snd::SoundSignal::Stop(signal.Get<snd::SoundSignal>(), 0.0f);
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
    {
        math::Vec3 headPos;
        getHammerHeadPos((m_Hammer->m_HitFlags & HAMMER_HIT) ? m_Hammer->m_HitFrame : m_Hammer->m_Frame, &headPos);
        m_SystemCtrl->hammerHeadPos.set_x(headPos.get_x());
        m_SystemCtrl->hammerHeadPos.set_y(headPos.get_y());
        m_SystemCtrl->hammerHeadPos.set_z(headPos.get_z());
    }

    f32 hitFrame = hammer->m_HitFrame;
    f32 curFrame = hammer->m_Frame;
    f32 toFrame = curFrame;
    if (hitFrame >= 0.0f) {
        toFrame = std::min(curFrame, hitFrame);
    }
    s32 startStep = std::max(0, static_cast<s32>(std::ceil(hammer->m_PrevFrame * 4.0f)));
    s32 endStep = std::max(0, static_cast<s32>(std::ceil(toFrame * 4.0f)));
    for (s32 step = startStep; step <= endStep && step < 25; step++) {
        f32 angle = -nn::util::DegreeToRadian(m_Dir - 90.0f);
        math::Mtx43 rotation = math::Mtx43::Identity();
        rotation.SetRotate(math::Vec3(0.0f, angle, 0.0f));
    }

    bool stopped = false;
    f32 endFrame = hammer->m_EndFrame;
    f32 frame = hammer->m_Frame;
    u32 hitFlags = hammer->m_HitFlags;
    if ((hitFlags & HAMMER_HIT) && static_cast<u32>(hammer->m_HitKind) < 5 && ((1 << hammer->m_HitKind) & 0x16)) {
        if (hammer->m_State < HAMMER_STATE_STOP) {
            hammer->m_State = HAMMER_STATE_STOP;
        }
        if (frame < hammer->m_HitFrame) {
            Hammer* current = m_Hammer.get();
            if ((current->m_State < HAMMER_STATE_STOP || (current->m_HitFlags & HAMMER_HIT)) &&
                current->m_HitFrame >= 0.0f && current->m_Frame >= current->m_HitFrame) {
                if (current->m_State < HAMMER_STATE_STOP) {
                    setAnimeFrame(current->m_HitFrame, 0);
                }
                m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 1);
            }
        }
        stopped = true;
    }
    if (hit || passed) {
        setSlideVec(math::Vec3Static::Zero());
    }
    bool triggerHit = stopped;
    switch (hammer->m_State) {
    case HAMMER_STATE_SWING:
        if (hammer->m_HitThrough) {
            hammer->m_HitThrough = false;
            hammer->m_HitThroughDone = true;
            triggerHit = true;
            break;
        }
        if (passed) {
            triggerHit = true;
            break;
        }
        if (!(hitFlags & HAMMER_HIT)) {
            if (!(frame >= endFrame)) {
                break;
            }
            hammer->m_HitFrame = endFrame * 0.5f;
        }
        hammer->m_State = HAMMER_STATE_HIT;
        // fallthrough
    case HAMMER_STATE_HIT:
        if (hammer->m_Frame >= hammer->m_HitFrame) {
            hammer->m_State = HAMMER_STATE_STOP;
            triggerHit = stopped || (hitFlags & HAMMER_HIT) != 0;
        }
        break;
    case HAMMER_STATE_STOP:
        hammer->m_State = HAMMER_STATE_END;
        triggerHit = stopped;
        break;
    default:
        break;
    }

    if (triggerHit) {
        if (!hammer->m_Silent) {
            f32 hitFrame = hammer->m_HitFrame;
            std::string stopAnime("");
            f32 threshMax;
            f32 threshMid;
            f32 threshMin;
            chr::PeraCalculator* pera = m_Direction.m_Pera.get();
            if (pera != nullptr && (pera->getSide() == 4 || pera->getSide() == 5)) {
                threshMax = 4.8f;
                threshMid = 3.8f;
                threshMin = 3.0f;
            } else {
                threshMax = 5.0f;
                threshMid = 3.1f;
                threshMin = 2.5f;
            }
            static const std::string_view s_StopAnims4[3] = {
                "ハンマーLv1停止4",
                "ハンマーLv2停止4",
                "ハンマーLv3停止4",
            };
            static const std::string_view s_StopAnims3[3] = {
                "ハンマーLv1停止3",
                "ハンマーLv2停止3",
                "ハンマーLv3停止3",
            };
            static const std::string_view s_StopAnims25[3] = {
                "ハンマーLv1停止25",
                "ハンマーLv2停止25",
                "ハンマーLv3停止25",
            };
            static const std::string_view s_StopAnims2[3] = {
                "ハンマーLv1停止2",
                "ハンマーLv2停止2",
                "ハンマーLv3停止2",
            };
            MoveWork* moveWork = &g_MoveWork;
            if (hitFrame >= threshMax) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = pouch::g_PouchData->getHammerLv();
                }
                stopAnime.assign(s_StopAnims4[lv - 1].data(), s_StopAnims4[lv - 1].size());
            } else if (hitFrame >= threshMid) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = pouch::g_PouchData->getHammerLv();
                }
                stopAnime.assign(s_StopAnims3[lv - 1].data(), s_StopAnims3[lv - 1].size());
            } else if (hitFrame >= threshMin &&
                       *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(moveWork) + 0x90)) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = pouch::g_PouchData->getHammerLv();
                }
                stopAnime.assign(s_StopAnims25[lv - 1].data(), s_StopAnims25[lv - 1].size());
            } else {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = pouch::g_PouchData->getHammerLv();
                }
                stopAnime.assign(s_StopAnims2[lv - 1].data(), s_StopAnims2[lv - 1].size());
            }
            changeAnime(stopAnime.c_str(), 0.0f, 0, false, false);
            if (m_ModelLoads.hasAnime("ハンマー停止回転", m_ModelLoads.m_ModelKind, true)) {
                changeAnime("ハンマー停止回転", 0.0f, 1, false, false);
            }
            gfx::models::DefaultObj* modelObj = m_ModelLoads.m_Model->getObj();
            if (modelObj->m_AnimSet->m_Anims[1] != nullptr) {
                modelObj->m_AnimSet->m_Anims[1]->m_Speed = 0.0f;
            }
            if (modelObj->m_AnimSet->m_Anims[0] != nullptr) {
                modelObj->m_AnimSet->m_Alphas[0] = 1.0f;
            }
            if (modelObj->m_AnimSet->m_Anims[1] != nullptr) {
                modelObj->m_AnimSet->m_Alphas[1] = 1.0f;
            }
            m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
            m_ModelLoads.m_Model->setAnimeFrame(hammer->m_HitFrame, 1);
        }
        if (!hammer->m_SilentStarted) {
            if (!stopped && getStateManager()->canHammerHitEffect()) {
                gfx::cam::Shake* shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
                shake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
                shake->m_Channels[0].m_Count = 6.0f;
                shake->m_Channels[0].m_Frames = 6.0f;
                shake->m_Channels[0].m_Width = 0.1f;
                shake->m_Channels[0].m_Height = 0.1f;
            } else {
                m_SystemCtrl->hammerHitModel = hammer->m_HitOwner;
            }
            f32 horiz = std::sqrt(hammer->m_HitNormal.get_x() * hammer->m_HitNormal.get_x() +
                                  hammer->m_HitNormal.get_z() * hammer->m_HitNormal.get_z());
            f32 slope = StickAngle(horiz, -hammer->m_HitNormal.get_y());
            bool onSlope = slope >= g_CollisionParam.m_SlopeAngleMin && slope <= g_CollisionParam.m_SlopeAngleMax;
            if (!onSlope && (m_SystemCtrl->hammerHitAttribute == 10 || m_SystemCtrl->hammerHitAttribute == 102 ||
                             m_SystemCtrl->hammerHitAttribute == 99)) {
                math::Vec3 dirVec = getDirVec();
                math::Quat rot(nn::util::neon::QuaternionMakeVectorRotation(math::Vec3(0.0f, 0.0f, 1.0f)._v, dirVec._v));
                math::Mtx43 rotMtx;
                rotMtx._m.val[3] = nn::util::neon::VectorZero();
                rotMtx.SetRotate(rot);
                math::Vec3 offset = rotMtx.Transform(math::Vec3(0.0f, 0.0f, 2.5f));
                math::Vec3 pos = m_Position + offset;
                pos.set_y(hammer->m_HitPos.get_y());
                math::Mtx43 mtx = math::Mtx43::Identity() * m_HammerEffectScale;
                mtx.set_axis_w(pos);
                playHammerHitEffect(mtx, false);
            } else {
                math::Quat rot = math::Quat::Zero();
                if (onSlope) {
                    rot = math::Quat(nn::util::neon::QuaternionMakeVectorRotation(
                        math::Vec3(0.0f, 1.0f, 0.0f)._v, (-hammer->m_HitTo)._v));
                } else {
                    math::Vec3 dirVec = getDirVec();
                    if (dirVec.get_z() > -0.99f) {
                        rot = math::Quat::SetRotationArc(math::Vec3(0.0f, 0.0f, 1.0f), dirVec);
                    }
                }
                math::Mtx43 mtx;
                mtx.SetRotate(rot);
                mtx *= m_HammerEffectScale;
                mtx.set_axis_w(hammer->m_HitFrom);
                playHammerHitEffect(mtx, onSlope);
            }
            hammer->m_SilentStarted = true;
        }
        if ((hitFlags & HAMMER_HIT) && !hammer->m_Silent) {
            m_Hammer->m_State = HAMMER_STATE_END;

            {
                collision::shape::AACylinder shake;
                shake.center = hammer->m_HitFrom - m_Position;
                shake.radius = ReadActionParamF32(0x10);
                shake.height = ReadActionParamF32(0x08);
                ActivateHammerShape(this, "hammer_shake", shake, collision::hit::SHAPE_KIND_AACYLINDER, 0x1000);
            }
            {
                collision::shape::AACylinder impact;
                impact.center = hammer->m_HitFrom - m_Position;
                impact.radius = ReadActionParamF32(0x0c);
                impact.height = ReadActionParamF32(0x04);
                ActivateHammerShape(this, "hammer_impact", impact, collision::hit::SHAPE_KIND_AACYLINDER, 0x1000);
            }
            {
                collision::shape::Sphere damage;
                damage.center = (hammer->m_HitFrom - m_Position) - (hammer->m_HitTo * 2.0f) / 2.0f;
                damage.radius = ReadCollisionParamF32(0xf8) * 0.5f;
                ActivateHammerShape(this, "hammer_damage", damage, collision::hit::SHAPE_KIND_SPHERE, 0x2000);
            }

            hammer->m_DamageTime = static_cast<f32>(ReadCollisionParamS32(0xf4));

            f32 grassRadius = ReadCollisionParamF32(0xec);
            gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass");
            if (grass != nullptr) {
                grass->addInfluencer(reinterpret_cast<const nn::util::Float3&>(hammer->m_HitFrom), grassRadius, 4);
            }

            gfx::GobjManager* gobjMgr = gfx::g_Manager->m_GobjManager;
            for (gfx::GobjManager::ModelEntry& entry : gobjMgr->m_Models) {
                gfx::GobjGroup* group = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
                if (group == nullptr) {
                    continue;
                }
                gfx::models::BatchObj* batch = reinterpret_cast<gfx::models::BatchObj*>(entry.m_Model);
                if (group->m_HasBoundingBox) {
                    math::Vec3 extent = (group->m_BoundingMin - group->m_BoundingMax) / 2.0f;
                    math::Vec3 center = (group->m_BoundingMax + group->m_BoundingMin) / 2.0f;
                    for (s32 i = 0; i < static_cast<s32>(batch->m_Instances.size()); i++) {
                        const gfx::models::BatchObj::Instance& inst = batch->m_Instances[i];
                        if (!CanCrushGobjInstance(entry, batch, inst.m_Group)) {
                            continue;
                        }
                        math::Vec3 hitFrom = hammer->m_HitFrom;
                        f32 radius = ReadCollisionParamF32(0xe8);
                        math::Vec3 instPos = GetBatchInstanceWorldPos(batch, inst);
                        if (collision::shape::HitSphereAABB(hitFrom, radius, center + instPos, extent)) {
                            if (entry.m_StateSlots[i] < 0) {
                                EmitGobjItem(instPos);
                                snd::g_Gobj->Crush(&entry, i);
                            }
                            entry.crushInstance(i);
                        }
                    }
                } else {
                    f32 shapeRadius = group->m_Shape->m_Radius;
                    for (s32 i = 0; i < static_cast<s32>(batch->m_Instances.size()); i++) {
                        const gfx::models::BatchObj::Instance& inst = batch->m_Instances[i];
                        if (!CanCrushGobjInstance(entry, batch, inst.m_Group)) {
                            continue;
                        }
                        math::Vec3 hitFrom = hammer->m_HitFrom;
                        f32 extraRadius = ReadCollisionParamF32(0xe8);
                        math::Vec3 instPos = GetBatchInstanceWorldPos(batch, inst);
                        if ((instPos - hitFrom).LengthSquared() <
                            (shapeRadius + extraRadius) * (shapeRadius + extraRadius)) {
                            if (entry.m_StateSlots[i] < 0) {
                                EmitGobjItem(instPos);
                                snd::g_Gobj->Crush(&entry, i);
                            }
                            entry.crushInstance(i);
                        }
                    }
                }
            }

            hammer->m_Silent = true;
        }
    }

    Hammer* current = m_Hammer.get();
    if ((current->m_State < HAMMER_STATE_STOP || (current->m_HitFlags & HAMMER_HIT) || hit) &&
        current->m_HitFrame >= 0.0f && current->m_Frame >= current->m_HitFrame) {
        if (current->m_State < HAMMER_STATE_STOP) {
            m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 0);
        }
        m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 1);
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
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from Hammer::update and Player::updateHammerHit.
__attribute__((noinline)) bool Player::getHammerHeadPos(f32 frame, math::Vec3* pos) {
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
inline Manager::Manager(cam::RoadData* road)
    : m_Road(road),
      m_Param(nullptr),
      m_DebugInfo(),
      unk_80(false),
      unk_81(false),
      m_HammerPeraMargin(0.0f),
      unk_88(nullptr),
      unk_90(false),
      unk_94(0.0f),
      unk_98(0.0f),
      unk_a0(),
      unk_b0(),
      m_CorrectAngle(0.0f),
      m_HammerTurnStep(0.0f),
      m_HammerTurnLimit(0.0f),
      unk_cc(0.0f),
      unk_d0(0.0f),
      unk_d4(0),
      unk_d8(0.0f),
      unk_dc(0.0f),
      unk_e0(false),
      unk_e4(0.0f),
      unk_e8(0.0f),
      unk_ec(0.0f),
      unk_f0(0.0f),
      unk_f4(0.0f),
      unk_f8(0.0f),
      unk_fc(false),
      unk_100(0.0f),
      unk_104(0.0f),
      unk_108(0),
      unk_10c(0.0f),
      m_SleepMsec(0.0f),
      unk_114(0),
      unk_118(nullptr),
      m_EncountPos(math::Vec3::Zero()) {
    m_Pool.Initialize(1, 0x20);
    m_DebugInfo.unk_8 = 0;
    m_DebugInfo.unk_c = false;
    m_DebugInfo.m_CorrectAngle = true;
    m_DebugInfo.m_HammerTurn = true;
    m_DebugInfo.m_HammerSide = true;
    m_DebugInfo.m_HammerSideClamp = true;
    m_DebugInfo.m_HammerFrontClamp = true;
    m_DebugInfo.m_HammerTurnFrame = 5.0f;
    m_DebugInfo.m_HammerPrevStick = true;
    m_DebugInfo.unk_1c = false;
    m_DebugInfo.unk_1d = false;
    m_DebugInfo.unk_1e = false;
    unk_80 = false;
    unk_81 = false;
    m_HammerPeraMargin = 40.0f;
    unk_88 = nullptr;
    unk_90 = true;
    unk_94 = 4.0f;
    unk_98 = 0.005f;
    m_CorrectAngle = 20.0f;
    m_HammerTurnStep = 20.0f;
    m_HammerTurnLimit = 20.0f;
    unk_cc = -1.0f;
    unk_d0 = -1.0f;
    unk_d4 = -1;
    unk_d8 = -1.0f;
    unk_dc = 6.0f;
    unk_e0 = true;
    unk_e4 = 4.0f;
    unk_e8 = 6.0f;
    unk_ec = 0.4f;
    unk_f0 = 0.45f;
    unk_f4 = 1.0f;
    unk_f8 = 0.875f;
    unk_fc = false;
    unk_100 = 480.0f;
    unk_104 = 300.0f;
    unk_108 = 2;
    unk_10c = 18.0f;
    m_SleepMsec = 150000.0f;
    unk_a0 = math::Vec3(0.0f, 0.0f, 0.0f);
    unk_b0 = math::Vec3(0.0f, 0.0f, 0.0f);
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
}

// 0x7100521c58
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Player* player = chr::KindCast<Player>(chr);
    player->~Player();
    m_Pool.Free(player);
}

// 0x7100522abc
PlayerHandle Manager::getPlayer() {
    chr::Chr* chr = &m_ChrList.front();
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
    const chr::ChrType* target = Player::GetStaticType();
    Player* player = static_cast<Player*>(chr);
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            player = nullptr;
        }
    }
    return PlayerHandle(player);
}

// 0x7100522c20
void Manager::encountStop(bool stop, const char* name) {
    Player* player = find(name);
    if (player == nullptr) {
        return;
    }
    if (stop) {
        m_EncountPos._v = vsetq_lane_f32(0.0f, player->m_Position._v, 3);
        StopWait* stopWait = player->m_StopWait.get();
        if ((stopWait->isStop() || stopWait->request) && stopWait->priority < 0x400) {
            player->m_Flags->event |= EVENT_ENCOUNT_STOP;
            player->m_Flags->event |= EVENT_ENCOUNT;
        }
        bool wait = false;
        if (State* state = player->m_StateManager->m_Current) {
            switch (state->m_Id) {
            case STATE_STYLE_CHANGE:
            case STATE_KAITEN_HAMMER_START:
            case STATE_JABARA_JUMP:
            case STATE_SHIP_MODE_START:
            case STATE_SHIP_MODE_END:
            case STATE_SLIT_MODE_START:
            case STATE_SLIT_MODE_END:
            case STATE_ROLL_MODE_START:
            case STATE_ROLL_MODE_END:
                wait = true;
                break;
            default:
                break;
            }
        }
        if (wait) {
            player->m_StopWait->requestStop(player, "Encount Stop", as::ContextHandle(), false, false,
                                            0x400, true, true, false, true);
        } else {
            player->m_StopWait->requestStop(player, "Encount Stop", as::ContextHandle(), false, false,
                                            0x400, false, true, false, true);
            player->m_StatusFlags |= chr::STATUS_NO_HIT_MAP;
            player->m_HitShape->enabled = false;
            player->setCheckToHitMap(false);
        }
        player->m_SystemCtrl->type = SYSTEM_CTRL_ENCOUNT;
    } else {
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
    }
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
__attribute__((visibility("hidden"))) extern u32 g_KeyLockRelease;
__attribute__((visibility("hidden"))) extern u32 g_KeyLock;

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
        bool jump = player->getStateManager()->isJumpTrigger();
        if ((player->m_StatusFlags & chr::STATUS_GROUND) == 0 || jump) {
            u32 mask = keys.mask | 0x1ffec;
            keys.mask = mask;
            if (player->isPeraType(chr::PERA_SLIT) & jump) {
                mask &= ~0x400u;
                keys.mask = mask;
            }
            if ((player->m_MinigameMode && player->isState(STATE_PLANE_MODE)) || player->m_Koopa2D) {
                keys.mask = mask & ~0x40u;
            } else if (player->isState(STATE_PLANE_MODE) &&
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
        PlayerParam* param = g_Manager->m_Param.get();
        u32 access = ((param->m_YAccess != 0) & ((param->m_YAccessFlags & 8) != 0)) ? 1 : 8;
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
        PlayerParam* param = g_Manager->m_Param.get();
        u32 walk = ((param->m_YAccess != 0) & ((param->m_YAccessFlags & 8) != 0)) ? (off | KEY_WALK) : off;
        off = (walk & 0x55555555) | KEY_MASK_ACTIONS;
        disabled = off;
    }
    // An action pressed but not turned off turns the others off.
    bool hammerFree = (trigger & KEY_HAMMER) == 0 || (off & KEY_HAMMER) != 0;
    u32 afterHammer = hammerFree ? off : ((off & 0xffff0e10) | 0xf1eb);
    bool jumpFree = (trigger & KEY_JUMP) == 0 || (afterHammer & KEY_JUMP) != 0;
    u32 afterJump = jumpFree ? afterHammer : ((off & 0xffff0e10) | 0xf1ee);
    bool free80 = (trigger & 0x80) == 0 || (afterJump & 0x80) != 0;
    u32 after80 = free80 ? afterJump : ((afterJump & 0xffff0e10) | 0xf16f);
    bool free20 = (trigger & 0x20) == 0 || (after80 & 0x20) != 0;
    if (!free20) {
        after80 = (afterJump & 0xffff0e10) | 0xf1cf;
    }
    bool free100 = (trigger & 0x100) == 0 || (after80 & 0x100) != 0;
    u32 result = free100 ? after80 : ((after80 & 0xffff0e10) | 0xf0ef);
    bool onF040 = (result & 0xf040) == 0 && (trigger & 0xf040) != 0;
    if (onF040) {
        result = (after80 & 0xffff0e10) | 0x1af;
    }
    if (!hammerFree || !jumpFree || !free80 || !free20 || !free100 || onF040) {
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
void Player::notifyEvent(const std::function<void(chr::ModelCtrl&)>& func) {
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

// 0x710052ebf8
void Player::onEvent(const chr::ChrEvent& event) {
    if (event.get<chr::color::OnSetBadgeColor>() != nullptr && m_SubModel != nullptr) {
        m_SubModel->replayAnime();
    }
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

// Bowser's splash out of and into the water in the 2D stages, by level.
static inline __attribute__((always_inline)) void PlayKoopaWaterEffect(Player* player) {
    // One call per case: the strings stay in the code (no lookup table of pointers).
    switch (player->getKoopa2DLevel()) {
    case 0:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv0", nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 1:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv1", nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 2:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv2", nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        break;
    case 3:
        player->playMaterialEffect("Eff_chKPA_FLD_Ingress_Out_Water_Lv3", nullptr, chr::SURFACE_WATER, nullptr, nullptr, nullptr, false);
        break;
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

// The animation of the approach to a gap in the slit mode by MoveWork::slitDepth (none at 0). The
// switch becomes a lookup table at 0x7100ed40d0 with a mask of the cases; the hole takes the first
// case's name.
// 0x7100539044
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
    changeAnime(anime, 0.0f, 0, false, false);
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
        PlayKoopaWaterEffect(this);
    }
}

// 0x7100536cb4
void Player::playOutSE() {
    chr::Chr::playOutSE();
    if (m_Koopa2D && m_GroundHitIndex == chr::SURFACE_WATER) {
        PlayKoopaWaterEffect(this);
    }
}

// 0x71005390d8
bool Player::isMoonGravity() {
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
    PlayerParam* param = g_Manager->m_Param.get();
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
    bool boots = pouch::g_PouchData->getBootsLv() >= 2 || m_Player->m_Koopa2D;
    if ((m_Player->m_StatusFlags & (chr::STATUS_AIRBORNE | chr::STATUS_NO_HIP_ATTACK)) != chr::STATUS_AIRBORNE) {
        return false;
    }
    f32 speed = m_Player->m_Jump.params[0];
    if (speed > g_MoveWork.hipAttackSpeedMin && speed < g_MoveWork.hipAttackSpeedMax) {
        bool btn = (m_Player->m_Buttons & BUTTON_HIP_ATTACK) != 0;
        bool dis = !(m_Player->m_DisabledButtons & BUTTON_HIP_ATTACK);
        bool ok = btn && dis;
        return ok && boots;
    }
    return false;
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

// The rates of Bowser's swimming speed by level in the 2D stages.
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
    {
        f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
        math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
        if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return true;
        }
    }
    if (!player->m_Koopa2D) {
        return false;
    }
    f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

// The rate of Bowser's walking (and running) speed at his level, 1 without a level; the names are
// picked by a switch (main reads them from a lookup table of its own, 0x7100ed4118).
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

// The rate of Bowser's swimming speed at his level, 1 without a level.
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

// 0x7100535eec
f32 Player::getWalkSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaWalkSpeedRate(this) * m_Style->m_WalkSpeed;
    }
    if (isMoonGravity()) {
        return m_Style->m_WalkSpeed * g_MoveWork.moonSpeedScale;
    }
    return m_Style->m_WalkSpeed;
}

// 0x71005391f8
f32 Player::getRunSpeed() {
    if (IsKoopaInWater(this)) {
        return KoopaWalkSpeedRate(this) * m_Style->m_RunSpeed;
    }
    if (isMoonGravity()) {
        return m_Style->m_RunSpeed * g_MoveWork.moonSpeedScale;
    }
    return m_Style->m_RunSpeed;
}

// 0x7100539360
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

// 0x71005407ec
bool PlayerStateManager::updateHeight() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return false;
    }
    Player* player = m_Player;
    f32 y = player->m_Position.get_y();
    bool water = !player->m_Jump.falling && g_MoveWork.waterRange > 0.0f &&
                 y - g_MoveWork.waterBaseY < g_MoveWork.waterRange;
    f32 height = MoveToGround(y, &player->m_Jump.falling, player, 0, water);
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
    return m_Player->m_Jump.falling;
}

// 0x7100531504
bool Player::isEnableEncount() {
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return false;
    }
    Flags* flags = m_Flags.get();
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
    State* state = m_StateManager->m_Current;
    if (state != nullptr && state->m_Id == STATE_JABARA_GRAB) {
        return false;
    }
    if (action & ACTION_NO_ACT) {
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
// FAKE: noinline (docs/FAKES.md): main calls it out of line from HipAttack::update.
__attribute__((noinline)) bool PlayerStateManager::canHammerHitEffect() {
    gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
    Player* player = m_Player;
    if (player->m_LectureMode) {
        return false;
    }
    if (gmap == nullptr) {
        return true;
    }
    if ((player->m_Koopa2D || player->isPeraType(chr::PERA_BACKGROUND)) &&
        std::string_view(gmap->m_Data->m_MapId) == "pik_02") {
        return false;
    }
    return !(std::string_view(gmap->m_Data->m_MapId) == "gra_05" && player->m_Position.get_y() < -5.0f);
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
    }
    if (type == chr::PERA_ROLL) {
        mask = (mask & ~0x200ull) | 0x8000000000000ull;
    }
    if (type == chr::PERA_SHIP) {
        mask = (mask & 0x3fffdff3fffffffull) | 0x40000000;
    }
    if (isJabaraJumpAll() &&
        (state == nullptr || (state->m_Id != STATE_JABARA_JUMP && state->m_Id != STATE_JABARA_GRAB))) {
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
    f32 fadeTime = fade->value.f;
    snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fadeTime);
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
// FAKE: always_inline (docs/FAKES.md): main has it written out in each immediate end, the player read again after each call.
__attribute__((always_inline)) inline void ResetMotion(PlayerStateManager* manager) {
    chr::ModelCtrl& motionLoads = manager->m_Player->m_ModelLoads;
    if (motionLoads.m_MotionSource != nullptr && std::strcmp(motionLoads.m_MotionName.c_str(), "通常") != 0) {
        motionLoads.m_MotionName.assign("通常");
        motionLoads.reload();
    }
    if (manager->m_Player->m_Pera != nullptr) {
        manager->m_Player->m_Pera->update();
    }
    Player* player = manager->m_Player;
    chr::ModelCtrl& loads = player->m_ModelLoads;
    if (player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel()) {
        player->m_Direction.setPeraType(2);
    } else {
        player->m_Direction.setPeraType(1);
    }
    player->m_Direction.m_CheckFront = loads.hasBackModel();
    player->m_Direction.m_FrontOnly = loads.hasNoBackModel();
}

// The entry `name` of wld::chr::s_jumpData, null when there is none.
// FAKE: always_inline (docs/FAKES.md): main has the table search written out at each use.
__attribute__((always_inline)) inline const chr::JumpData* FindJumpData(const char* name) {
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

static bool StickXOn(const Player& p) { return !p.m_DisableMoveStickX && !p.m_DisableMoveStickXSys; }
static bool StickYOn(const Player& p) { return !p.m_DisableMoveStickY && !p.m_DisableMoveStickYSys; }

// 0x710053f5a8
s32 PlayerStateManager::updateStick(bool noX, bool noY) {
    m_Player->m_SystemCtrl->stickOnPrev = m_Player->m_SystemCtrl->stickOn;
    m_Player->m_SystemCtrl->stickAnglePrev = m_Player->m_SystemCtrl->stickAngle;
    updateStickDir(false);
    Player* player = m_Player;
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (StickXOn(*player)) {
        x = player->m_SystemCtrl->stick.get_x();
    }
    if (StickYOn(*player)) {
        y = player->m_SystemCtrl->stick.get_y();
    }
    if (noX) {
        x = 0.0f;
    }
    if (noY) {
        y = 0.0f;
    }
    s32 level = getStickLevel(x, y);
    SystemCtrl* ctrl = m_Player->m_SystemCtrl.get();
    if (level == 0) {
        if (ctrl->stopTime > 0.0f) {
            ctrl->stopTime -= m_Player->m_Owner->m_Clock->m_Frames;
            ctrl = m_Player->m_SystemCtrl.get();
            ctrl->stopTime = std::fmax(ctrl->stopTime, 0.0f);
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
    ResetMotion(this);
    m_Player->m_StateManager->change(STATE_STAY);
}

// 0x710053dd14
void PlayerStateManager::endJabaraJumpImmediate() {
    ResetMotion(this);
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
    player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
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
    if (!player->m_DisablePaperModeBgmControl) {
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        snd::slot::SetVolume("AMB_Master", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        player = m_Player;
    }
    // The plain size of the style again.
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 width = size.get_x() * 2.0f;
    math::Vec3 hitSize(width, player->m_Style->m_HitOffsetY + size.get_y() * 2.0f, width);
    player->setHitSize(hitSize);
    chr::HitObj* hit = m_Player->m_HitObj;
    hit->offsetY = m_Player->m_Style->m_HitOffsetY;
    hit = m_Player->m_HitObj;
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
    if (m_Player->m_Pera != nullptr) {
        m_Player->m_Pera->update();
    }
    if (!m_Player->m_DisablePaperModeBgmControl) {
        f32 fade = snd::data::GetDefineData("SND_FADE_PERAMODE_OUT")->value.f;
        snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
        snd::slot::SetLPFEx("AMB_Master", 0.0f, snd::data::GetDefineData("SND_FADE_ROLLMODE_OUT")->value.f);
    }
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    blend->m_NextStep = 0.018f;
    blend->m_NextTarget = 0.0f;
    blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
    m_Player->m_SystemCtrl->shipModeEnded = true;
    Player* player = m_Player;
    for (size_t i = 0; player->m_ModelLoads.m_AnimeNames.size() > i; i++) {
        std::string& name = player->m_ModelLoads.m_AnimeNames[i];
        if (!name.empty()) {
            name.assign("");
            player->m_ModelLoads.m_Model.get()->destroyAnime(i);
        }
    }
    m_Player->m_ModelLoads.setMotion("通常", true);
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
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
    new (&raw->GetShape<collision::shape::AACylinder>()) collision::shape::AACylinder(cylinder);
    raw->m_ShapeKind = collision::hit::SHAPE_KIND_AACYLINDER;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::AACylinder>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(this);
    collision::hit::ShapeObj* part = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = root;
    root->m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return reinterpret_cast<Part*>(part);
}

}  // namespace chr

namespace fld {
namespace player {

// 0x7100518cc0
void Hammer::reset() {
    // The words the header does not name are written through their offsets.
    u8* raw = reinterpret_cast<u8*>(this);
    m_State = HAMMER_STATE_NONE;
    m_Frame = 0.0f;
    m_PrevFrame = 0.0f;
    m_EndFrame = 0.0f;
    *reinterpret_cast<s32*>(raw + 0x10) = 0;
    m_Swinging = true;
    m_SwingCount = 0;
    m_HitFrame = 0.0f;
    *reinterpret_cast<f32*>(raw + 0x20) = -1.0f;
    m_HitKind = -1;
    m_HitOwner.assign("");
    *reinterpret_cast<u64*>(raw + 0x40) = 0;
    *reinterpret_cast<u16*>(raw + 0x48) = 0;
    m_HitNormal = math::Vec3::Zero();
    m_HitPos = math::Vec3::Zero();
    m_HitFrom = math::Vec3::Zero();
    m_HitTo = math::Vec3::Zero();
    *reinterpret_cast<s32*>(raw + 0x90) = 0;
    *reinterpret_cast<u64*>(raw + 0x98) = 0;
    *reinterpret_cast<s32*>(raw + 0xa0) = 0;
    *reinterpret_cast<s32*>(raw + 0xa4) = -1;
    *reinterpret_cast<u16*>(raw + 0x94) = 0;
    raw[0xa8] = 0;
    *reinterpret_cast<math::Vec3*>(raw + 0xb0) = math::Vec3::Zero();
    *reinterpret_cast<math::Vec3*>(raw + 0xc0) = math::Vec3::Zero();
    m_HitStep = 0;
    m_SwingTime = 0.0f;
    *reinterpret_cast<u64*>(raw + 0xd8) = 0;
    m_DamageTime = 0.0f;
    m_HitThrough = false;
    m_HitThroughDone = false;
    m_Kept = false;
    *reinterpret_cast<s32*>(raw + 0x100) = 0;
}

// 0x710051bcc0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Player::endHammer() {
    m_HitShape->findPart("hammer")->enabled = false;
    m_HitShape->findPart("hammer_shake")->enabled = false;
    m_HitShape->findPart("hammer_impact")->enabled = false;
    m_HitShape->findPart("hammer_damage")->enabled = false;
    bool isLeft = m_Direction.isFrontFace();
    bool isTurnStyle = false;
    if (chr::PeraCalculator* pera = m_Direction.m_Pera.get()) {
        isTurnStyle = pera->getSide() == 4 || pera->getSide() == 5;
    }
    m_Hammer->m_State = HAMMER_STATE_NONE;
    m_Hammer->m_HitFlags = 0;
    m_Flags->action &= ~0x2u;
    m_SystemCtrl->stickSide = 0;
    if (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) {
        m_Direction.setPeraType(2);
    } else {
        m_Direction.setPeraType(1);
    }
    m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
    m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
    if (isTurnStyle) {
        m_Direction.m_Angle = isLeft ? 180.0f : 540.0f;
    }
    if (m_SystemCtrl->dispOffsetTime > 0.0f) {
        m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
        m_SystemCtrl->dispOffsetTime = 0.0f;
        m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
    }
    if (!m_ModelLoads.m_AnimeNames[1].empty()) {
        m_ModelLoads.m_AnimeNames[1] = "";
        m_ModelLoads.m_Model.get()->destroyAnime(1);
    }
}

// 0x7100518f80
void Player::updateHammerDir(f32* angle, bool start) {
    struct HammerDir {
        f32 angle;
        bool changed;
        f32 stickPower;
        f32 stickAngle;
    };
    HammerDir* out = reinterpret_cast<HammerDir*>(angle);
    bool usePrevStick = m_SystemCtrl->hammerPrevStick || g_Manager->m_DebugInfo.m_HammerPrevStick;
    bool hammerTurn = g_Manager->m_DebugInfo.m_HammerTurn;
    bool hammerSide = g_Manager->m_DebugInfo.m_HammerSide;
    bool front = m_Direction.isFrontFace();
    f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
    f32 dirAngle = m_Direction.m_Angle;
    f32 faceAngle = WrapAngle(camAngle + (dirAngle < 360.0f ? dirAngle : 720.0f - dirAngle));
    bool stickOn = usePrevStick ? m_SystemCtrl->stickOnPrev : ((getKey().keys.hold & KEY_WALK) != 0);
    f32 stopTime = m_SystemCtrl->stopTime;
    f32 stickAngle = m_SystemCtrl->stickAngle;
    bool hasStopTime = stopTime > 0.0f;
    bool raw = hasStopTime && !stickOn;
    f32 movePower = raw ? 0.0f : stopTime;
    f32 moveAngle = getMoveStickAngle(raw);

    if (moveAngle < 0.0f || (!hasStopTime && !stickOn)) {
        if (!m_LockHammerDir) {
            out->changed = false;
            f32 finalAngle = faceAngle;
            if (hammerTurn && start && !front) {
                f32 cam = m_ModelLoads.m_Model->getCamAngle();
                f32 diff = WrapAngle(finalAngle - cam) + 0.0f;
                finalAngle += (diff < 180.0f) ? -g_Manager->m_HammerTurnStep : g_Manager->m_HammerTurnStep;
            }
            out->angle = finalAngle;
            out->stickPower = movePower;
            out->stickAngle = stickAngle;
            return;
        }
        raw = true;
        movePower = 0.0f;
        out->changed = true;
    } else if (m_LockHammerDir) {
        raw = true;
        movePower = 0.0f;
        out->changed = true;
    } else {
        out->changed = false;
    }

    f32 relAngle = 0.0f;
    f32 finalAngle;

    f32 targetStick = m_LockHammerDir ? m_HammerDir : moveAngle;
    f32 cam2 = m_ModelLoads.m_Model->getCamAngle();
    f32 srcAngle = (!raw && usePrevStick) ? m_SystemCtrl->stickAnglePrev : targetStick;
    relAngle = WrapAngle(srcAngle - cam2) + 0.0f;
    if (start && !m_LockHammerDir) {
        if (front) {
            relAngle = std::fmin(std::fmax(relAngle, 90.0f), 270.0f);
        } else if (relAngle > 180.0f) {
            relAngle = std::fmax(relAngle, 270.0f);
        } else {
            relAngle = std::fmin(relAngle, 90.0f);
        }
    }

    f32 cosRel = nn::util::CosEst(nn::util::DegreeToRadian(relAngle));
    f32 cosMargin = nn::util::CosEst(nn::util::DegreeToRadian(g_Manager->m_HammerPeraMargin));
    f32 snapAngle;
    bool isFrontOrBack;
    bool clampFlag;
    if (cosRel < -cosMargin) {
        snapAngle = WrapAngle(cam2 + 180.0f);
        isFrontOrBack = true;
        clampFlag = g_Manager->m_DebugInfo.m_HammerFrontClamp;
    } else if (cosRel > cosMargin) {
        snapAngle = WrapAngle(cam2);
        isFrontOrBack = true;
        clampFlag = g_Manager->m_DebugInfo.m_HammerFrontClamp;
    } else {
        snapAngle = WrapAngle(cam2 + (relAngle < 180.0f ? 90.0f : 270.0f));
        isFrontOrBack = false;
        clampFlag = g_Manager->m_DebugInfo.m_HammerSideClamp;
    }

    if ((!hammerSide || isFrontOrBack) && !clampFlag) {
        finalAngle = 0.0f;
    } else {
        f32 snapRel = WrapAngle((snapAngle + 0.0f) - cam2) + 0.0f;
        if (!clampFlag) {
            f32 limit = g_Manager->m_HammerTurnLimit;
            if (relAngle <= 180.0f) {
                if (relAngle >= snapRel + limit) {
                    relAngle = snapRel + limit;
                }
            } else {
                if (snapRel - limit >= relAngle) {
                    relAngle = snapRel - limit;
                }
            }
        }
        (void)WrapAngle(relAngle - snapRel);
        finalAngle = WrapAngle(cam2 + relAngle) + 0.0f;
    }
    out->angle = finalAngle;
    out->stickPower = movePower;
    out->stickAngle = stickAngle;
}

static inline f32 StickAngle(f32 x, f32 z);
static inline f32 WrapAngle(f32 angle);

// 0x710051c040
f32 Player::getMoveStickAngle(bool raw) {
    bool releasing = false;
    f32 dx;
    f32 dy;
    if (!raw) {
        f32 x = m_HitOffsetY;
        f32 y = m_HitOffsetZ;
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(m_SystemCtrl->stick.get_x(), m_SystemCtrl->stick.get_y()).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                f32 scale = length / prev;
                bool noX = m_DisableMoveStickX | m_DisableMoveStickXSys;
                bool noY = m_DisableMoveStickY | m_DisableMoveStickYSys;
                x = noX ? 0.0f : scale * m_SystemCtrl->stick.get_x();
                y = noY ? 0.0f : scale * m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        if ((x == 0.0f || y == 0.0f) && x != y && std::fabs(y) + std::fabs(x) < 100.0f) {
            if (m_SystemCtrl->stick.get_x() == 0.0f && m_SystemCtrl->stick.get_y() == 0.0f) {
                m_SystemCtrl->stick.set_x(x);
                m_SystemCtrl->stick.set_y(y);
            } else {
                m_SystemCtrl->stick.set_x(m_SystemCtrl->rawStick.get_x());
                m_SystemCtrl->stick.set_y(m_SystemCtrl->rawStick.get_y());
            }
        } else {
            m_SystemCtrl->stick.set_x(x);
            m_SystemCtrl->stick.set_y(y);
        }
        m_SystemCtrl->rawStick.set_x(x);
        m_SystemCtrl->rawStick.set_y(y);
        dx = (m_DisableMoveStickX | m_DisableMoveStickXSys) ? 0.0f : m_SystemCtrl->stick.get_x();
        dy = (m_DisableMoveStickY | m_DisableMoveStickYSys) ? 0.0f : m_SystemCtrl->stick.get_y();
    } else {
        dx = (m_DisableMoveStickX | m_DisableMoveStickXSys) ? 0.0f : m_SystemCtrl->lastStickX;
        dy = (m_DisableMoveStickY | m_DisableMoveStickYSys) ? 0.0f : m_SystemCtrl->lastStickY;
    }
    if (!releasing && std::fabs(dy) < std::fabs(dx) && std::fabs(dy) < 0.375f) {
        dy = std::fabs(dy) >= 0.1875f ? dy * 0.5f : 0.0f;
    }
    if (m_Koopa2D || m_Pera->m_Type == chr::PERA_BACKGROUND) {
        dy = 0.0f;
    }
    f32 len = math::Vec2(dx, dy).Length();
    if (len < m_StickParam->runLevel && len < m_StickParam->walkLevel) {
        return -1.0f;
    }
    f32 angle = (dx == 0.0f && dy == 0.0f) ? 0.0f : StickAngle(dx, -dy);
    return WrapAngle(WrapAngle(angle + m_ModelLoads.m_Model->getCamAngle()));
}

// 0x710051d620
bool Player::checkEdgeGround(math::Vec3* pos) {
    math::Vec3 sum = math::Vec3::Zero();
    s32 count = 0;
    for (const collision::hit::HitInfo* info : m_HitShape->hitInfos().m_Units) {
        const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
        if (mesh != nullptr && (mesh->flags & 0x40) != 0 && (info->m_Group == 8 || info->m_Group == 2)) {
            const collision::result::ResultMeshHit* hit = info->GetResult<collision::result::ResultMeshHit>();
            sum += hit != nullptr ? hit->normal : math::Vec3(0.0f, 0.0f, 0.0f);
            count++;
        }
    }
    if (count > 0) {
        *pos = sum / static_cast<f32>(count);
        return true;
    }
    if (m_StateManager->m_Current == nullptr || m_StateManager->m_Current->m_Id != STATE_OTOTO) {
        return false;
    }
    math::Vec3 start = m_Position;
    start.set_y(start.get_y() + m_HitHeight * 0.5f);
    math::Vec3 end = start;
    math::MoveDir(end, m_HitWidth + 0.1f, m_Dir);
    CollisionSegment segment(start, end);
    CollisionResult result;
    u64 mask = getCollisionMask();
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, mask)) {
        return false;
    }
    if ((result.m_Hit.m_Attribute & 0x40) == 0) {
        return false;
    }
    *pos = result.m_Hit.m_Normal;
    return true;
}

// 0x710051d870
s32 Player::checkEdge() {
    if ((m_StatusFlags & 0x40000) != 0) {
        return 0;
    }
    if (!isCountedFall()) {
        return 0;
    }
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return 0;
    }
    if (((m_SystemFlag & g_KeyLockRelease) & ~g_KeyLock) != 0) {
        return 0;
    }
    if ((getKey().keys.hold & KEY_WALK) == 0) {
        return 0;
    }
    math::Vec3 ground(0.0f, 0.0f, 0.0f);
    if (!checkEdgeGround(&ground)) {
        return 2;
    }
    math::Vec3 side = math::Vec3(0.0f, 1.0f, 0.0f).Cross(ground);
    math::Vec3 center = m_Position + math::Vec3(0.0f, m_HitHeight * 0.5f, 0.0f);
    math::Vec3 sideOff = side * (m_HitWidth * 0.5f);
    math::Vec3 depth = -ground * g_ActionParam.ototoSideDepth;
    u64 mask = getCollisionMask();
    CollisionResult result;
    if (g_CollisionScene->checkSegment(&result, CollisionSegment(center + sideOff, center + sideOff + depth),
                                       nullptr, mask) &&
        !(result.m_Hit.m_Attribute & 0x40)) {
        return 2;
    }
    if (g_CollisionScene->checkSegment(&result, CollisionSegment(center - sideOff, center - sideOff + depth),
                                       nullptr, mask) &&
        !(result.m_Hit.m_Attribute & 0x40)) {
        return 2;
    }
    f32 dx = 0.0f;
    f32 dz = 0.0f;
    math::MoveDir(dx, dz, 1.0f, m_SystemCtrl->stickAngle);
    math::Vec3 stickDir(dx, 0.0f, dz);
    f32 cosLimit = nn::util::CosEst(nn::util::DegreeToRadian(180.0f - g_ActionParam.ototoStickAngle * 0.5f));
    if (ground.Dot(stickDir) <= cosLimit) {
        return 1;
    }
    return 2;
}

// 0x710051dc20
bool Player::isOtotoEdge() {
    s32 edge = checkEdge();
    if (edge == 1) {
        return true;
    }
    if (edge == 2 && m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount) {
        return true;
    }
    return false;
}

// 0x710051b960
// Rolls a hidden item out of the object hit at `pos`: the chance is the current gobj item's
// (100 once its "GF_GOBJ_ITEM_EMISSION_<n>" flag is clear), the item a "gobjitem" thrown from
// `pos`, and the flag set after.
// Emits an item from a crushed Gobj if allowed by `g_Manager->m_GobjItemParam`.
static void EmitGobjItem(const math::Vec3& pos) {
    data::GobjItemParam* param = fld::g_Manager->m_GobjItemParam;
    if (param == nullptr) {
        return;
    }
    const u8* rawParam = reinterpret_cast<const u8*>(param);
    std::string flagName("GF_GOBJ_ITEM_EMISSION_");
    flagName.append(pouch::g_PouchData->mapName.c_str());
    s32 rate = *reinterpret_cast<const s32*>(rawParam + 0x10);
    if (*reinterpret_cast<const bool*>(rawParam + 0x14)) {
        if (!pouch::g_Switch->getGswf(flagName.c_str())) {
            rate = 100;
        }
    }
    if (param->group == nullptr) {
        return;
    }
    s32 limit = *reinterpret_cast<const s32*>(param->group);
    if (pouch::g_PouchData->gobjItemCount >= limit) {
        return;
    }
    if (std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) >= rate) {
        return;
    }
    item::SetupParam setup = {
        {},
        nullptr,
        nullptr,
        nullptr,
        math::Vec3Static::Zero(),
    };
    setup.speed = 1.0f;
    setup.entryCount = 1;
    setup.name = "gobjitem";
    setup.itemId = *reinterpret_cast<const char* const*>(rawParam + 0x08);
    setup.pos = pos;
    setup.dir = std::uniform_real_distribution<f32>(0.0f, 360.0f)(math::g_RandomEngine);
    setup.moveSpeed = 0.2f;
    setup.entryKind = 0;
    setup.vanishState = 1;
    setup.dropKind = 1;
    fld::g_Manager->m_ItemManager->entry(&setup);
    pouch::g_PouchData->gobjItemCount++;
    pouch::g_Switch->setGswf(flagName.c_str(), true);
}

namespace state {

// 0x7100515fc0
void AirDown::enter(Player* player) {
    u32 statusFlags = player->m_StatusFlags;
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    g_MoveWork.fallStartPos = player->m_Position;

    if (!player->isAnime("下から叩く") && !player->isAnime("紙解除") && !(statusFlags & chr::STATUS_AIRBORNE)) {
        if (std::string_view(player->m_Style->m_JumpDataName) == "MarioYoshiRide" &&
            pouch::g_PouchData->isSlowGo()) {
            player->changeAnime("乗せてふんばりノロノロ", 0.0f, 0, false, false);
        } else if (!player->m_FixAnime) {
            player->changeAnime("ジャンプ下り", 0.0f, 0, false, false);
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->setSubModelAnime("ジャンプ下り", true);
    }

    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_FALL;
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = false;
    hit->isResolved = false;
    hit->m_Airborne = true;
    hit->pushCount = 0;
    for (s32 i = 0; i < 5; i++) {
        hit->pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }

    const chr::JumpData* jump = player->m_Jump.data;
    player->m_Jump.falling = true;
    player->m_Jump.step = 0.0f;
    std::memcpy(player->m_Jump.params, jump->fallParams, sizeof(player->m_Jump.params));
    m_Time = 0.0f;
    player->m_FallStartY = (statusFlags & chr::STATUS_AIRBORNE) ? player->m_Position.get_y() + 5.0f
                                                                : player->m_Position.get_y();
    m_Once = false;
}

// The two-argument change is out of line in the original (0x7100516a30).
__attribute__((noinline)) static bool ChangeForce(PlayerStateManager* manager, PlayerStateId id, bool force) {
    return manager->change(id, force);
}

// 0x710051625c
void AirDown::update(Player* player) {
    if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
        player->m_Flags->action &= ~ACTION_MOVE;
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->getStateManager()->updateAirStick();
    if (player->m_FallFromWalk) {
        if (player->isPeraType(chr::PERA_SLIT)) {
            player->m_FallFromWalk = false;
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->fallFromWalk = false;
            }
        }
        const chr::JumpData* jump = FindJumpData("mario");
        if (jump->groundFrames == 0) {
            player->m_FallFromWalk = false;
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->fallFromWalk = false;
            }
        }
        bool onGround;
        if (jump->groundFrames != 0) {
            onGround = ((player->m_HitObj->groundHistory >> (jump->groundFrames - 1)) & 1) != 0;
        } else {
            onGround = static_cast<u16>(player->m_HitObj->groundHistory) != 0;
        }
        if (!onGround) {
            player->m_FallFromWalk = false;
            player->m_HitObj->fallFromWalk = false;
        }
        if (!(player->m_Flags->event & 0x400000) && player->getStateManager()->isStartJump() &&
            !(player->m_StatusFlags & chr::STATUS_NO_HIT_MAP)) {
            bool canJump;
            if (jump->groundFrames != 0) {
                canJump = ((player->m_HitObj->groundHistory >> (jump->groundFrames - 1)) & 1) != 0;
            } else {
                canJump = static_cast<u16>(player->m_HitObj->groundHistory) != 0;
            }
            if (canJump) {
                ChangeForce(player->getStateManager(), STATE_JUMP, false);
                player->m_Flags->action |= 0x40;
            }
        }
    }
    if ((player->m_StatusFlags & chr::STATUS_JUMP) &&
        player->m_Jump.params[0] < g_MoveWork.jumpFallSpeed &&
        std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "ジャンプ") {
        player->changeAnime("ジャンプ下り", 0.0f, 0, false, false);
    }
    f32 damping = g_MoveWork.heightDamping;
    if (damping != 0.0f) {
        if (std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) != "隙間入る上") {
            player->changeAnime("隙間入る上", 0.0f, 0, false, false);
        }
    } else if (damping == 0.0f && std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "隙間入る上") {
        player->changeAnime("ジャンプ下り", 0.0f, 0, false, false);
    }
    m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    f32 y = player->m_Position.get_y();
    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    f32 bottom = tree->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
    if (m_Time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.collideSilhouette) {
        math::Vec3 setPos = player->m_SetPos;
        player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
        player->m_SetPosPrev = setPos;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->setPos(player->m_Position);
        }
        if (player->m_GroundInfo != nullptr) {
            player->m_GroundInfo->isResolved = false;
        }
        m_Time = 0.0f;
    }
    if (player->getStateManager()->isStartHipAttack()) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Buttons & BUTTON_HIP_ATTACK) && !(player->m_DisabledButtons & BUTTON_HIP_ATTACK)) {
        player->m_FailedHipAttack = true;
    }
    if (player->m_Koopa2D && !col::FindHitShape("BB_Water", player->m_Position, 0.0f).empty()) {
        if (!m_Once) {
            m_Once = true;
            switch (player->getKoopa2DLevel()) {
            case 0:
                player->playSE("SE_KPA_Small_DiveWater", 1.0f, 0.0f);
                break;
            case 1:
                player->playSE("SE_KPA_Normal_DiveWater", 1.0f, 0.0f);
                break;
            case 2:
                player->playSE("SE_KPA_Large1_DiveWater", 1.0f, 0.0f);
                break;
            case 3:
                player->playSE("SE_KPA_Large2_DiveWater", 1.0f, 0.0f);
                break;
            }
        }
        if (player->m_Koopa2D) {
            PlayerStyle* style = player->m_Style.get();
            math::Vec3 pos =
                player->m_Position +
                math::Vec3(0.0f,
                           (style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y()) *
                               g_MoveWork.koopaWaterCheckScale,
                           0.0f);
            if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
                player->m_StateManager->change(STATE_WATER_UP);
            }
        }
    }
    f32 curY = player->m_Position.get_y();
    if (curY - g_MoveWork.fallStartPos.get_y() > 0.0f || pouch::g_PouchData->side != 0) {
        g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
        g_MoveWork.fallStartPos = player->m_Position;
    } else if (g_MoveWork.waterBaseY >= curY) {
        g_MoveWork.jumpPowerNow -= player->isYoshiRide() ? g_MoveWork.jumpPowerSubYoshi : g_MoveWork.jumpPowerSub;
    }
}

// 0x7100516ac4
void AirDown::postCollision(Player* player) {
    if (player->isOnGround()) {
        player->m_Flags->action &= ~ACTION_MOVE;
        player->m_StateManager->change(STATE_STAY);
        if (player->m_Pera->m_Type != chr::PERA_DOT) {
            player->updateDispModel(false);
        }
        // The slippery grounds keep the slide of the last frames.
        u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - 11;
        bool ice = material < 57 && ((0x100000000008001ull >> material) & 1) != 0;
        collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
        if (!player->m_NoLandSlide && (ice || flags.m_SlideAlways)) {
            if (!flags.m_NoSlide) {
                math::Vec3 move = math::Vec3Static::Zero();
                if (!player->m_MoveHistory.empty()) {
                    math::Vec3 sum = math::Vec3Static::Zero();
                    for (const math::Vec3& step : player->m_MoveHistory) {
                        sum = sum + step;
                    }
                    move = sum * (1.0f / static_cast<f32>(player->m_MoveHistory.size()));
                }
                f32 speed = move.Length();
                f32 scale = 0.1f;
                if (speed > 0.1f) {
                    scale = intplGetValue(2, 0.3f, 1.0f, speed, player->getRunSpeed());
                }
                player->setSlideVec(player->m_SlideVecPrev * scale);
            }
        }
    }
    player->getStateManager()->postCollisionCommon();
}

// 0x7100516f64
void AirUp::update(Player* player) {
    player->getStateManager()->updateHeight();
    if (std::string_view(player->m_Jump.data->name) != "mario_jumpstand" &&
        !(hid::g_Manager->m_PadHold & KEY_JUMP) && !player->m_Jump.started) {
        player->m_Jump.started = true;
        player->m_Jump.params[0] = std::max(player->m_Jump.data->boundAdd + player->m_Jump.params[0], 0.0f);
    }
    if (m_JabaraTime >= 0.0f) {
        m_JabaraTime += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (m_JabaraTime > 30.0f) {
            const chr::JumpData* data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_Jump.data = data;
            player->m_Jump.step = 0;
            std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
            player->m_Jump.falling = true;
        }
    }
    player->getStateManager()->updateStickMove();
    player->getStateManager()->updateAirStick();
    if (player->getStateManager()->m_Player->m_Jump.falling) {
        if (std::strcmp(player->m_Jump.data->name, "mario_jabarajump") != 0) {
            player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
        }
        player->m_StateManager->change(STATE_AIR_DOWN);
    }
    if (player->getStateManager()->isStartHipAttack()) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Buttons & BUTTON_HIP_ATTACK) && !(player->m_DisabledButtons & BUTTON_HIP_ATTACK)) {
        player->m_FailedHipAttack = true;
    }
}

// 0x7100517258
void AirUp::postCollision(Player* player) {
    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
    collision::hit::RelayPoint* found1 = nullptr;
    for (collision::hit::RelayPoint* point = table.m_Lists[1]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == 1 && (point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
            found1 = point;
            break;
        }
    }
    if (found1 != nullptr &&
        !(std::string_view(player->m_Jump.data->name) == "mario_jumpstand" && found1->getPlace() == 6)) {
        if (!col::FindHitShape("BB_HIT_FALL", player->m_Position, 0.0f).empty()) {
            player->m_Jump.falling = true;
            player->m_Jump.step = 0.0f;
            player->m_FallFromWalk = false;
            std::memcpy(player->m_Jump.params, player->m_Jump.data->fallParams,
                        sizeof(player->m_Jump.params));
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->fallFromWalk = false;
            }
        }
    }
    if (!player->isAnime("下から叩く") && table.findKind(1, 0) != nullptr) {
        if (!player->changeAnime("下から叩く", 0.0f, 0, false, false)) {
            player->m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
        }
        player->m_StatusFlags |= 0x400;
    }
    if (player->m_Koopa2D) {
        collision::hit::RelayPoint* found11 = nullptr;
        for (collision::hit::RelayPoint* point = table.m_Lists[11]; point != nullptr; point = point->m_Next) {
            if (point->m_Info->m_Group == 11 && (point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                found11 = point;
                break;
            }
        }
        if (found11 != nullptr && player->getKoopa2DLevel() != 3) {
            player->m_Jump.step = 0.0f;
            std::memcpy(player->m_Jump.params, player->m_Jump.data->fallParams,
                        sizeof(player->m_Jump.params));
            player->m_Jump.falling = true;
        }
    }
    collision::hit::RelayPoint* found9 = nullptr;
    for (collision::hit::RelayPoint* point = table.m_Lists[9]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == 9 && (point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
            found9 = point;
            break;
        }
    }
    if (found9 != nullptr && std::string_view(player->m_Jump.data->name) == "mario_jabarajump") {
        if ((found9->m_Flags & 0x100000) == 0 && (found9->m_Flags & 0x4) == 0) {
            player->m_StateManager->change(STATE_JABARA_HIT_FALL);
        } else {
            const chr::JumpData* data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_Jump.data = data;
            player->m_Jump.falling = true;
            player->m_Jump.step = 0.0f;
            std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
            player->m_StateManager->change(STATE_AIR_DOWN);
            gfx::cam::Shake* shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
            shake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
            shake->m_Channels[0].m_Count = 6.0f;
            shake->m_Channels[0].m_Frames = 6.0f;
            shake->m_Channels[0].m_Width = 0.1f;
            shake->m_Channels[0].m_Height = 0.1f;
        }
    } else if (std::string_view(player->m_Jump.data->name) == "mario_jabarajump") {
        static constexpr float32x4_t s_Offsets[17] = {
            {0.0f, 0.0f, 0.0f, 0.0f},   {0.0f, 0.0f, -0.25f, 0.0f},
            {0.0f, 0.0f, 0.25f, 0.0f},  {0.0f, 0.0f, -0.5f, 0.0f},
            {0.0f, 0.0f, 0.5f, 0.0f},   {0.0f, 0.0f, -0.75f, 0.0f},
            {0.0f, 0.0f, 0.75f, 0.0f},  {0.0f, 0.0f, -1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f, 0.0f},   {0.0f, 0.0f, -1.25f, 0.0f},
            {0.0f, 0.0f, 1.25f, 0.0f},  {0.0f, 0.0f, -1.5f, 0.0f},
            {0.0f, 0.0f, 1.5f, 0.0f},   {0.0f, 0.0f, -1.75f, 0.0f},
            {0.0f, 0.0f, 1.75f, 0.0f},  {0.0f, 0.0f, -2.0f, 0.0f},
            {0.0f, 0.0f, 2.0f, 0.0f},
        };
        f32 height = player->m_Jump.data->fallParams[0] * 2.0f + player->m_Jump.data->params[0];
        bool hitGrab = false;
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 17; i++) {
            CollisionResult result;
            const math::Vec3& offset = *reinterpret_cast<const math::Vec3*>(&s_Offsets[i]);
            math::Vec3 start = player->m_Position + offset;
            math::Vec3 end = player->m_Position + math::Vec3(0.0f, height, 0.0f) + offset;
            if (g_CollisionScene->checkSegment(&result, CollisionSegment(start, end), nullptr)) {
                if ((result.m_Hit.m_Attribute & (1ull << 52)) != 0) {
                    hitGrab = true;
                    break;
                }
            }
        }
        if (hitGrab) {
            std::string_view shape = col::FindHitShape("BB_Grab", player->m_Position, 0.0f);
            if (!shape.empty()) {
                std::string shapeName(shape);
                math::Vec3 boundPos = fld::g_Manager->m_ColManager->getBoundingShapePos(shapeName);
                math::Vec3 boundSize = fld::g_Manager->m_ColManager->getBoundingShapeSize(shapeName);
                f32 halfX = boundSize.get_x() - 1.2f;
                f32 x = std::min(std::max(player->m_Position.get_x(), boundPos.get_x() - halfX),
                                 boundPos.get_x() + halfX);
                if (std::strcmp(player->m_ModelLoads.m_AnimeNames[0].c_str(), "バーにつかまって回転") == 0) {
                    player->getStateManager()->setStyleChange("バーにつかまって回転", "通常", "通常", []() {});
                } else {
                    player->getStateManager()->setStyleChange("バーにつかまる", "通常", "通常", []() {});
                }
                player->playSE("SE_MAR_Rod_Catch", 1.0f, 0.0f);
                player->m_Position = math::Vec3(x, boundPos.get_y() - 0.5f, boundPos.get_z());
                static_cast<JabaraGrab*>(player->m_StateManager->m_States[STATE_JABARA_GRAB].get())->m_Anime =
                    player->m_ModelLoads.m_AnimeNames[0];
                player->m_Direction.m_CorrectAngle = 0.0f;
            }
        }
    }
    player->getStateManager()->postCollisionCommon();
}

// 0x7100518548
void Fall::enter(Player* player) {
    player->getStateManager()->updateJumpData();
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    g_MoveWork.waterBaseY = player->m_Position.get_y();
    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
        player->m_SystemCtrl->moveVec = s_Zero;
    }
    player->m_StatusFlags = (player->m_StatusFlags & ~0x7u) | chr::STATUS_FALL;
    const chr::JumpData* data = player->m_Jump.data;
    std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
    player->m_Jump.step = 0.0f;
    player->m_Jump.falling = true;
    State* prev = player->m_StateManager->m_Prev;
    if (prev != nullptr && (prev->m_Id == STATE_WALK || prev->m_Id == STATE_RUN)) {
        player->m_FallFromWalk = true;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->fallFromWalk = true;
        }
        if (!col::FindHitShape("BB_HIT_FALL", player->m_Position, 0.0f).empty()) {
            collision::hit::RelayTable& table = collision::hit::GetRelayTable();
            collision::hit::RelayPoint* found = nullptr;
            for (collision::hit::RelayPoint* point = table.m_Lists[1]; point != nullptr;
                 point = point->m_Next) {
                if (point->m_Info->m_Group == 1 &&
                    (point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                    found = point;
                    break;
                }
            }
            if (found != nullptr && player->isCountedFall()) {
                player->m_FallFromWalk = false;
                if (player->m_HitObj != nullptr) {
                    player->m_HitObj->fallFromWalk = false;
                }
            }
        }
    }
    if (IsKoopaInWater(player)) {
        player->m_StateManager->change(STATE_WATER_DOWN);
    } else {
        player->m_StateManager->change(STATE_AIR_DOWN);
    }
}

struct HammerSwingAnime {
    const char* name;
    s32 frame;
};

static const HammerSwingAnime s_HammerSwingAnimes[3] = {
    {"ハンマーLv1", 15},
    {"ハンマーLv2", 15},
    {"ハンマーLv3", 15},
};

// The swing's shape on the player's hit shape.
static void AddSwingShape(Player* player, f32 hammerDir, f32 scale) {
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
    std::string name("hammer");
    // The swing is built with its angle and scale and copied in as SetShape's ReplaceShape would
    // place a default one (main stores both among the shape's other members), before the owner
    // takes it.
    collision::hit::ShapeObj* obj = new collision::hit::ShapeObj;
    user::HammerShape swing;
    swing.m_Yaw = hammerDir;
    swing.m_Scale = scale;
    obj->MarkChanged();
    obj->ClearShape();
    new (obj->m_Shape) user::HammerShape(swing);
    obj->m_ShapeKind = collision::hit::ShapeKindOf<user::HammerShape>::value;
    obj->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<user::HammerShape>::s_Instance;
    obj->MarkChanged();
    std::unique_ptr<collision::hit::ShapeObj> shape(obj);
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name.assign(name.c_str(), name.size());
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(0x20);
    added->m_CollideMask = 0x4455a;
}

// 0x7100518960
void Hammer::enter(Player* player) {
    // FAKE: the unused offset vector is declared first, without a constructor (no early zero
    // store), so its stack slot sits above the stick result's as in main.
    nn::util::Vector3f offset;
    player->m_Flags->action |= 0x2;
    wld::fld::player::Hammer* hammer = player->m_Hammer.get();
    hammer->reset();
    // The words the header does not name are written through their offsets (as in reset).
    u8* raw = reinterpret_cast<u8*>(hammer);
    *reinterpret_cast<u64*>(raw + 0x98) = 0;
    hammer->m_State = HAMMER_STATE_SWING;
    hammer->m_Frame = 0.0f;
    hammer->m_PrevFrame = 0.0f;
    hammer->m_EndFrame = 6.0f;
    hammer->m_SwingCount = 0;
    hammer->m_HitFrame = -1.0f;
    *reinterpret_cast<s32*>(raw + 0xa0) = 0;
    hammer->m_HitStep = 0;
    hammer->m_SwingTime = 0.0f;
    *reinterpret_cast<u64*>(raw + 0xd8) = 0;
    player->m_MoveSpeed = 0.0f;
    if (!g_Manager->m_DebugInfo.m_HammerTurn) {
        player->setDirFromCamera(true);
    }
    struct HammerDir {
        f32 angle;
        bool changed;
        f32 stickPower;
        f32 stickAngle;
        f32 pad[2];  // FAKE: 24 bytes, main's slot for the result (sp+8, below the offset's)
    } dir;
    player->updateHammerDir(reinterpret_cast<f32*>(&dir), true);
    player->m_SystemCtrl->stopTime = dir.stickPower;
    player->m_SystemCtrl->stickAngle = dir.stickAngle;
    player->m_Direction.setPeraType(10);
    player->m_SystemCtrl->hammerDir = dir.angle;
    player->m_Dir = dir.angle;
    s32 level = g_MoveWork.hammerLevel;
    if (level == 0) {
        level = pouch::g_PouchData->getHammerLv();
    }
    player->changeAnime(s_HammerSwingAnimes[level - 1].name, 0.0f, 0, false, false);

    // The swing's shape, in place of an old one.
    collision::object::ObjRoot* old = reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
    if (old->m_Shapes.RemoveShape("hammer")) {
        old->m_Changed = true;
    }
    f32 scale = player->m_Scale.get_x();
    f32 hammerDir = player->m_SystemCtrl->hammerDir;
    // FIXME: main moves a vector and does not use it.
    offset = math::Vec3(0.0f, 0.0f, 0.0f);
    math::MoveDir(static_cast<math::Vec3&>(offset), 2.5f, hammerDir);
    AddSwingShape(player, hammerDir, scale);
    m_Locked = true;
    m_Unused = false;
}

// 0x710051964c
void Hammer::update(Player* player) {
    f32 delta = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    wld::fld::player::Hammer* hammer = player->m_Hammer.get();
    hammer->m_Swinging = false;
    f32 prev = hammer->m_Frame;
    hammer->m_Frame = prev + delta;
    hammer->m_PrevFrame = prev;
    math::Vec3 headPos;
    player->getHammerHeadPos((hammer->m_HitFlags & HAMMER_HIT) ? hammer->m_HitFrame : prev, &headPos);
    player->m_SystemCtrl->hammerHeadPos.set_x(headPos.get_x());
    player->m_SystemCtrl->hammerHeadPos.set_y(headPos.get_y());
    player->m_SystemCtrl->hammerHeadPos.set_z(headPos.get_z());

    if (!player->m_SystemCtrl->hammerPrevStick && !g_Manager->m_DebugInfo.m_HammerPrevStick &&
        hammer->m_Frame < g_Manager->m_DebugInfo.m_HammerTurnFrame && !(hammer->m_HitFlags & HAMMER_HIT)) {
        struct HammerDir {
            f32 angle;
            bool changed;
            f32 stickPower;
            f32 stickAngle;
        } dir;
        player->updateHammerDir(reinterpret_cast<f32*>(&dir), false);
        player->m_SystemCtrl->stopTime = dir.stickPower;
        player->m_SystemCtrl->stickAngle = dir.stickAngle;
        if (dir.changed) {
            player->m_SystemCtrl->stickOnPrev = player->m_SystemCtrl->stickOn;
            player->m_SystemCtrl->stickAnglePrev = player->m_SystemCtrl->stickAngle;
            f32 stick = player->getMoveStickAngle(false);
            if (stick >= 0.0f) {
                player->m_SystemCtrl->stickAngle = stick;
            }
            SystemCtrl* ctrl = player->m_SystemCtrl.get();
            bool stickActive = !(player->m_DisabledButtons & 0x10) && (player->getKey().keys.hold & KEY_WALK);
            f32 sx = stickActive ? ctrl->stick.get_x() : 0.0f;
            f32 sy = stickActive ? ctrl->stick.get_y() : 0.0f;
            f32 len = (sx != 0.0f || sy != 0.0f) ? std::sqrt(sx * sx + sy * sy) : 0.0f;
            const StickParam* param = player->m_StickParam.get();
            if (len >= param->walkLevel || len >= param->runLevel) {
                ctrl->lastStickX = sx;
                ctrl->lastStickY = sy;
                ctrl->stopTime = g_ActionParam.stopTime;
                ctrl->stickOn = true;
            } else {
                if (ctrl->stopTime > 0.0f) {
                    ctrl->stopTime -= delta;
                    ctrl->stopTime = std::fmax(ctrl->stopTime, 0.0f);
                }
            }
            player->m_SystemCtrl->hammerDir = dir.angle;
            player->m_Dir = dir.angle;
            player->m_Hammer->m_Swinging = true;
            if (!hammer->m_AnimeStarted) {
                u32 level = g_MoveWork.hammerLevel;
                if (level == 0) {
                    level = pouch::g_PouchData->getHammerLv();
                }
                player->changeAnime(s_HammerSwingAnimes[level - 1].name, 0.0f, 0, true, true);
            }
        }
    }

    hammer->m_SwingCount++;
    math::Vec3 headPos2;
    wld::fld::player::Hammer* h2 = player->m_Hammer.get();
    player->getHammerHeadPos((h2->m_HitFlags & HAMMER_HIT) ? h2->m_HitFrame : h2->m_Frame, &headPos2);
    player->m_SystemCtrl->hammerHeadPos.set_x(headPos2.get_x());
    player->m_SystemCtrl->hammerHeadPos.set_y(headPos2.get_y());
    player->m_SystemCtrl->hammerHeadPos.set_z(headPos2.get_z());

    wld::fld::player::Hammer* h3 = player->m_Hammer.get();
    if (h3->m_State >= HAMMER_STATE_STOP ||
        ((h3->m_HitFlags & HAMMER_HIT) && h3->m_HitFrame >= 0.0f && h3->m_Frame >= h3->m_HitFrame)) {
        if (h3->m_State <= HAMMER_STATE_HIT) {
            player->m_ModelLoads.m_Model->setAnimeFrame(h3->m_HitFrame, 0);
        }
        player->m_ModelLoads.m_Model->setAnimeFrame(h3->m_HitFrame, 1);
    }

    if (hammer->m_State == HAMMER_STATE_END &&
        hammer->m_Frame >= hammer->m_HitFrame + static_cast<f32>(g_ActionParam.hammerEndFrames * 2) &&
        !(player->m_StopWait->keepFlags & STOP_KEEP_HAMMER)) {
        if (!hammer->m_Kept) {
            hammer->m_State = HAMMER_STATE_NONE;
        }
        bool hitStop = (hammer->m_HitFlags & HAMMER_HIT) &&
                       (hammer->m_HitKind == 1 || hammer->m_HitKind == 2 || hammer->m_HitKind == 4);
        if (hitStop || player->isOnGround()) {
            if (!(player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) && !hammer->m_Kept &&
                hammer->m_State == HAMMER_STATE_NONE) {
                m_Locked = false;
                player->m_StateManager->change(STATE_STAY);
            }
        } else {
            m_Locked = false;
            player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
            hammer->m_Kept = false;
            player->m_StateManager->change(STATE_FALL);
        }
    }

    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape("hammer");
    shape->MarkChanged();
    user::HammerShape& hammerShape = shape->GetShape<user::HammerShape>();
    hammerShape.m_EndFrame = hammer->m_Frame;
    if (hammerShape.pad_28 != 0) {
        hammerShape.pad_28 = 0;
    } else {
        hammerShape.m_StartFrame = hammer->m_PrevFrame;
    }
    hammerShape.m_Yaw = player->m_SystemCtrl->hammerDir;
    hammerShape.m_Scale = player->m_Scale.get_x();
    hammerShape.m_PassThrough = hammer->m_HitThroughDone;
    if (player->m_Hammer->m_Swinging) {
        hammerShape.m_ReachedFrame = 0.0f;
    }
    player->m_MoveSpeed = 0.0f;
    player->getStateManager()->updateGroundMove();
    hammer->m_DamageTime -= delta;
    if (hammer->m_DamageTime <= 0.0f) {
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape("hammer_damage")->m_Enabled =
            false;
    }
}

// 0x710051c580
void Jump::enter(Player* player) {
    if (player->m_StateManager->m_Prev == nullptr ||
        (player->m_StateManager->m_Prev->m_Id & ~1) != 0x1e) {
        player->getStateManager()->updateJumpData();
    }

    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;

    bool paperRelease = player->isAnime("紙解除");

    if (player->m_Jump.data->name == "mario_jabarajump") {
        base::Model* model = player->m_ModelLoads.m_Model.get();
        model->disableSoundSignal(true, true);
        player->changeAnime("ジャンプ", 0.0f, 0, false, false);
        model->enableSoundSignal(true, true);
    } else if (!paperRelease) {
        if (std::strcmp(player->m_Style->m_Name, "MarioYoshiRide") == 0 && pouch::g_PouchData->isSlowGo()) {
            player->changeAnime("乗せてふんばりノロノロ", 0.0f, 0, false, false);
        } else {
            player->changeAnime("ジャンプ", 0.0f, 0, false, false);
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("ジャンプ", true);
    }

    *reinterpret_cast<u32*>(player->m_Flags.get()) |= 1;

    bool stickUsed = false;
    if (player->m_Pera->m_Type != chr::PERA_BACKGROUND) {
        f32 stickX = (player->m_DisableMoveStickX || player->m_DisableMoveStickXSys) ? 0.0f : player->m_HitOffsetY;
        f32 stickY = (player->m_DisableMoveStickY || player->m_DisableMoveStickYSys) ? 0.0f : player->m_HitOffsetZ;
        u32 attr = player->m_AttributeFlags;
        bool checkStick = ((attr >= 11 && (attr - 11) < 0x39 && ((0x100000000008001ull >> (attr - 11)) & 1) != 0) ||
                           collision::dbg::g_DebugFlag.m_SlideAlways) &&
                          !collision::dbg::g_DebugFlag.m_NoSlide;
        if (player->getStateManager()->getStickLevel(stickX, stickY) == 2) {
            if (checkStick) {
                player->getStateManager()->updateMoveSpeed();
                math::Vec3 dirVec;
                math::MoveDir(dirVec, 1.0f, player->m_Dir);
                math::Vec3 slide = player->m_SlideVecPrev;
                f32 lenSq = slide.Dot(slide);
                if (lenSq != 0.0f) {
                    slide.Normalize();
                }
                f32 speed = player->getRunSpeed() * (0.5f + 0.5f * dirVec.Dot(slide));
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->m_SlideVec = moveVec.XZ();
                player->m_SlideVecPrev = moveVec.XZ();
            } else {
                player->getStateManager()->updateMoveSpeed();
                f32 speed = player->getMoveSpeedMax();
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->m_SlideVec = moveVec.XZ();
                player->m_SlideVecPrev = moveVec.XZ();
            }
            stickUsed = true;
        }
    }

    *reinterpret_cast<bool*>(reinterpret_cast<u8*>(player) + 0x1250) = stickUsed;
    g_MoveWork.waterBaseY = player->m_Position.get_y();
    player->m_Jump.falling = false;
    player->m_Jump.started = false;
    player->m_Jump.step = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        player->m_Jump.params[i] = player->m_Jump.data->params[i];
    }

    f32* sys44 = reinterpret_cast<f32*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x44);
    if (*sys44 != 0.0f) {
        player->m_Jump.params[0] = (*sys44 * 30.0f) / 60.0f;
        *sys44 = 0.0f;
    }

    u8* hitObj = reinterpret_cast<u8*>(player->m_HitObj);
    if (hitObj[0x12ce0] == 0 && hitObj[0x12ce1] == 0) {
        player->m_SystemCtrl->pushSpeed = 0.0f;
        if (hitObj[0x20] != 0) {
            math::Vec3 v = *reinterpret_cast<const math::Vec3*>(hitObj + 0x60);
            v.set_y(0.0f);
            f32 len = v.Length();
            if (len > 0.0f) {
                f32 ang = math::AngleABf(math::Vec3::Zero(), v);
                player->m_SystemCtrl->pushDir = ang;
                player->m_SystemCtrl->pushSpeed = len;
            }
            // Also check mobj at hitObj + 0x24
            s32 partId = *reinterpret_cast<const s32*>(hitObj + 0x24);
            CCollisionSceneWiiU* scene = g_CollisionScene->m_Scene->m_Tree->m_MeshData->m_Scene.get();
            CMeshWiiU* mesh = (static_cast<u32>(partId) < scene->m_Model.m_MeshCount)
                                  ? &scene->m_Model.m_Meshes[partId]
                                  : scene->m_Model.m_ExtraMeshes[partId - scene->m_Model.m_MeshCount];
            mobj::MobjHandle h = mobj::GetHandle(mesh->m_Name, mobj::MobjHandle());
            f32 flag = 0.0f;
            if (h.get() != nullptr && (h.get()->m_AttributeFlags & 0x40000000u)) {
                flag = 1.0f;
            }
            player->m_SystemCtrl->pushBoost = flag;
        }
    }

    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x50) =
            math::Vec3Static::Zero();
    }

    if (player->m_Jump.data->name == "mario_jumpstand") {
        *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x50) =
            math::Vec3Static::Zero();
        player->m_MoveSpeed = 0.0f;
    }

    hitObj[0x12ce0] = 1;
    hitObj[0x20] = 0;
    *reinterpret_cast<math::Vec3*>(hitObj + 0x60) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x70) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x80) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x90) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0xa0) = math::Vec3();
    *reinterpret_cast<u32*>(hitObj + 0xb0) = 0;
    hitObj[0x12ce1] = 0;

    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | 0x100;

    if (player->m_Pera->m_Type != chr::PERA_DOT && player->m_Jump.data->name != "mario_jabarajump") {
        player->updateHitShape();
    }

    const char* seName = nullptr;
    if (player->m_Koopa2D) {
        auto* st = player->m_StateManager->m_Prev;
        if (st != nullptr && (st->m_Id & ~1) == 0x1e) {
            static const char* const s_WaterSE[4] = {
                "SE_KPA_Jump_2D_Small_Water",
                "SE_KPA_Jump_2D_Water",
                "SE_KPA_Jump_2D_Large1_Water",
                "SE_KPA_Jump_2D_Large2_Water",
            };
            s32 lv = player->getKoopa2DLevel();
            if (static_cast<u32>(lv) <= 3) {
                seName = s_WaterSE[lv];
            }
        } else if (std::strcmp(pouch::g_PouchData->stageName.c_str(), "kpa_30") == 0) {
            static const char* const s_SeabedSE[4] = {
                "SE_KPA_Jump_2D_Small_Seabed",
                "SE_KPA_Jump_2D_Seabed",
                "SE_KPA_Jump_2D_Large1_Seabed",
                "SE_KPA_Jump_2D_Large2_Seabed",
            };
            s32 lv = player->getKoopa2DLevel();
            if (static_cast<u32>(lv) <= 3) {
                seName = s_SeabedSE[lv];
            }
        } else {
            static const char* const s_NormalSE[4] = {
                "SE_KPA_Jump_2D_Small",
                "SE_KPA_Jump_2D",
                "SE_KPA_Jump_2D_Large1",
                "SE_KPA_Jump_2D_Large2",
            };
            s32 lv = player->getKoopa2DLevel();
            if (static_cast<u32>(lv) <= 3) {
                seName = s_NormalSE[lv];
            }
        }
    } else if (pouch::g_PouchData->side == 2) {
        seName = "V_KPA_Jump";
    } else if (player->m_Pera->m_Type == chr::PERA_BACKGROUND) {
        seName = nullptr;
    } else if (player->m_Pera->m_Type == chr::PERA_DOT) {
        seName = "SE_MAR_DotMario_Jump";
    } else if (player->m_Jump.data->name != "mario_jabarajump" &&
               std::strcmp(player->m_Style->m_Name, "MarioYoshiRide") != 0) {
        seName = "V_MAR_Jump";
    }
    if (seName != nullptr) {
        player->playSE(seName, 1.0f, 0.0f);
    }

    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->m_SystemCtrl->fallLimitY = player->m_Position.get_y();
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x22c) = 0;

    u8* sm = reinterpret_cast<u8*>(player->m_StateManager.get());
    *reinterpret_cast<u32*>(sm + 0xa0) = 0;
    sm[0xa4] = 0;
    sm[0xac] = 0;
    *reinterpret_cast<u32*>(sm + 0xa8) = 0;

    if (player->m_Koopa2D) {
        math::Vec3 checkPos = player->m_Position +
                              math::Vec3(0.0f, (player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f) *
                                                   g_MoveWork.koopaWaterCheckScale,
                                         0.0f);
        if (col::FindHitShape("water_BB", checkPos, 0.0f) != nullptr) {
            player->m_StateManager->change(STATE_WATER_UP);
            return;
        }
        math::Vec3 checkPos2 = player->m_Position +
                               math::Vec3(0.0f, (player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f) * 0.7f,
                                          0.0f);
        if (col::FindHitShape("water_BB", checkPos2, 0.0f) != nullptr) {
            player->m_StateManager->change(STATE_WATER_UP);
            return;
        }
    }

    if (std::strcmp(player->m_Style->m_Name, "MarioYoshiRide") == 0 && player->m_Jump.data->name != "mario_jumpstand") {
        player->m_StateManager->change(static_cast<PlayerStateId>(0x13));
    }
}

// 0x710051dc74
void Ototo::enter(Player* player) {
    player->m_OtotoPos[0] = 0.0f;
    player->m_OtotoPos[1] = 0.0f;
    player->m_OtotoPos[2] = 0.0f;
    player->m_OtotoSide = false;
    player->changeAnime("おっとっと", 0.0f, 0, false, false);
    if (std::fabs(player->m_HitOffsetZ) > std::fabs(player->m_HitOffsetY)) {
        player->m_OtotoSide = true;
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    math::Vec3 ground(0.0f, 0.0f, 0.0f);
    f32 offset = g_ActionParam.ototoOffset;
    bool hasGround = player->checkEdgeGround(&ground);
    player->m_SystemCtrl->edgeFrame = 0;
    if (hasGround) {
        math::Vec3 side = player->getCameraSideVec();
        math::Vec3 start = player->m_Position + math::Vec3(-offset * ground.get_x(), player->m_HitHeight * 0.5f,
                                                           -offset * ground.get_z());
        CollisionSegment seg(start, start + side * 2.0f);
        CollisionResult result;
        g_CollisionScene->checkSegment(&result, seg, nullptr, player->getCollisionMask());
        player->m_SystemCtrl->edgeCount = 0;
        player->m_MoveSpeed = 0.0f;
        player->m_SystemCtrl->dispOffsetPos = math::Vec3(offset * -ground.get_x(), 0.0f, offset * -ground.get_z());
    } else {
        player->m_SystemCtrl->edgeCount = 0;
        player->m_MoveSpeed = 0.0f;
    }
    player->m_Flags->action |= ACTION_OTOTO;
    m_Locked = true;
    player->setSlideVec(math::Vec3Static::Zero());
    player->setSlideVec(math::Vec3Static::Zero());
    m_Se = player->playSE("V_MAR_StaggerA", 1.0f, 0.0f);
}

// 0x710051df48
void Ototo::update(Player* player) {
    u32 step = player->m_OtotoStep;
    f32 angle;
    {
        SystemCtrl* ctrl = player->m_SystemCtrl.get();
        bool releasing = false;
        f32 x = player->m_HitOffsetY;
        f32 y = player->m_HitOffsetZ;
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(ctrl->stick.get_x(), ctrl->stick.get_y()).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                bool noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
                bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
                x = noX ? 0.0f : (length / prev) * player->m_SystemCtrl->stick.get_x();
                y = noY ? 0.0f : (length / prev) * player->m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        bool oneAxis = y == 0.0f || x == 0.0f;
        ctrl = player->m_SystemCtrl.get();
        if (!oneAxis || x == y || std::fabs(y) + std::fabs(x) >= 100.0f) {
            ctrl->stick.set_x(x);
            ctrl->stick.set_y(y);
        } else if (ctrl->stick.get_x() == 0.0f && ctrl->stick.get_y() == 0.0f) {
            ctrl->stick.set_x(x);
            ctrl->stick.set_y(y);
        } else {
            ctrl->stick.set_x(ctrl->rawStick.get_x());
            ctrl->stick.set_y(ctrl->rawStick.get_y());
        }
        player->m_SystemCtrl->rawStick.set_x(x);
        player->m_SystemCtrl->rawStick.set_y(y);
        bool noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
        bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
        f32 dx = noX ? 0.0f : player->m_SystemCtrl->stick.get_x();
        f32 dy = noY ? 0.0f : player->m_SystemCtrl->stick.get_y();
        if (player->m_Koopa2D || player->m_Pera->m_Type == chr::PERA_BACKGROUND) {
            dy = 0.0f;
        }
        if (!releasing && std::fabs(dy) < std::fabs(dx) && std::fabs(dy) < 0.375f) {
            dy = std::fabs(dy) >= 0.1875f ? dy * 0.5f : 0.0f;
        }
        f32 len = math::Vec2(dx, dy).Length();
        if (len < player->m_StickParam->runLevel && len < player->m_StickParam->walkLevel) {
            angle = -1.0f;
        } else {
            f32 stickAngle = (dx == 0.0f && dy == 0.0f) ? 0.0f : math::Atan2Deg(dx, -dy);
            angle = WrapAngle(stickAngle + player->m_ModelLoads.m_Model->getCamAngle());
        }
    }
    player->m_SystemCtrl->stickAngle = angle;
    if (step <= 1) {
        player->m_2ndRot.set_x(0.0f);
        player->m_2ndRot.set_y(0.0f);
        f32 dir = player->m_Direction.isLeft() ? 1.0f : -1.0f;
        if (player->m_OtotoMove) {
            player->m_2ndRot.set_x(player->m_2ndRot.get_x() + dir * g_ActionParam.ototoRotX);
            if (!player->m_Direction.isFrontFace()) {
                dir = -dir;
            }
            player->m_2ndRot.set_y(
                dir * std::max(player->m_SystemCtrl->edgeSpeed, g_ActionParam.ototoRotY));
        } else if (player->m_SystemCtrl->edgeSpeed != 0.0f) {
            player->m_2ndRot.set_y(dir * player->m_SystemCtrl->edgeSpeed);
        }
    }
    player->m_OtotoStep = 1;
    player->m_OtotoFrame += 1.0f;
    s32 edge = player->checkEdge();
    if (edge == 1 || (edge == 2 && player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount)) {
        if ((player->m_StatusFlags & chr::STATUS_GROUND) &&
            !((player->m_Buttons & 0xd) != 0 && (player->m_DisabledButtons & 0xd) == 0)) {
            return;
        }
    } else if (player->m_OtotoFrame < static_cast<f32>(g_ActionParam.ototoWait)) {
        if (player->m_StatusFlags & chr::STATUS_GROUND) {
            return;
        }
    }
    m_Locked = false;
    player->changeAnime("静止", 0.0f, 0, false, false);
    player->m_StateManager->change(STATE_STAY);
    player->getStateManager()->checkModeChange();
}

// 0x710051e690
void Run::enter(Player* player) {
    if (!player->m_UsePushAnime) {
        if (IsKoopaInWater(player)) {
            player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth == 0 || static_cast<u32>(g_MoveWork.slitDepth + 4) > 8) {
                math::Vec3 move = player->getDirVec() * player->m_MoveSpeed;
                f32 angle = -player->m_ModelLoads.m_Model->getCamAngle() *
                            (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(angle);
                f32 c = std::cos(angle);
                const char* anime =
                    std::abs(c * move.get_x() - s * move.get_z()) > player->getWalkSpeed()
                        ? "走り"
                        : "走り前後";
                player->changeAnime(anime, 0.0f, 0, false, false);
            } else {
                player->setSlitEnterAnime();
            }
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("走り", true);
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0.0f, 0, false, false);
                }
            }
            player->changeAnime("走り", 0.0f, 0, false, false);
        }
    }
    player->m_StatusFlags &= ~0x186u;
    player->m_Flags->action &= ~0x40u;
    player->m_SlitFrame = 0;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
    m_TurnTime = 0.0f;
    m_Dir = player->m_Dir;
}

// 0x710051ea40
void Run::update(Player* player) {
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
        Player::isRunning(player->m_SystemCtrlEvent)) {
        return;
    }
    if (!player->m_UsePushAnime) {
        if (player->m_Koopa2D &&
            !col::FindHitShape("BB_Water",
                                          player->m_Position +
                                              math::Vec3(0.0f,
                                                         (player->m_Style->m_HitOffsetY +
                                                          player->m_Style->m_HitSize.get_y() +
                                                          player->m_Style->m_HitSize.get_y()) *
                                                             g_MoveWork.koopaWaterCheckScale,
                                                         0.0f),
                                          0.0f)
                 .empty()) {
            player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        } else if (player->m_Koopa2D &&
                   !col::FindHitShape("BB_Water",
                                                 player->m_Position +
                                                     math::Vec3(0.0f,
                                                                (player->m_Style->m_HitOffsetY +
                                                                 player->m_Style->m_HitSize.get_y() +
                                                                 player->m_Style->m_HitSize.get_y()) *
                                                                    0.7f,
                                                                0.0f),
                                                 0.0f)
                        .empty()) {
            player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
                player->setSlitEnterAnime();
            } else {
                math::Vec3 vel = player->getDirVec() * player->m_MoveSpeed;
                f32 rad = -player->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(rad);
                f32 c = std::cos(rad);
                f32 side = std::fabs(c * vel.get_x() - s * vel.get_z());
                player->changeAnime(side > player->getWalkSpeed() ? "走り" : "走り前後", 0.0f, 0, false, false);
                player->setSubModelAnime("走り", true);
            }
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0.0f, 0, false, false);
                }
                player->changeAnime("走り", 0.0f, 0, false, false);
            } else if (player->m_Direction.m_PeraType == 11 && m_TurnTime > 0.0f) {
                player->changeAnime("方向転換", 0.0f, 0, false, false);
            } else {
                player->changeAnime("走り", 0.0f, 0, false, false);
            }
        }
    }
    if (player->isMoonGravity()) {
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = g_MoveWork.moonSpeedScale;
        }
    }
    if (player->m_SystemCtrl->downDokanWait >= 0.0f) {
        player->m_SystemCtrl->downDokanWait -=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    PlayerStateManager* manager = player->getStateManager();
    manager->checkModeChange();
    manager = player->getStateManager();
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->getStateManager();
            manager->updateMoveSpeed();
            manager->updateGroundMove();
            u32 limit = g_ActionParam.ototoCount;
            switch (player->checkEdge()) {
            case 1:
                if (++player->m_SystemCtrl->edgeCount >= limit) {
                    player->m_SystemCtrl->edgeCount = limit;
                }
                break;
            case 2:
                if (player->m_SystemCtrl->edgeCount >= limit) {
                    if (++player->m_SystemCtrl->edgeCount >= limit) {
                        player->m_SystemCtrl->edgeCount = limit;
                    }
                    break;
                }
                player->m_SystemCtrl->edgeCount = 0;
                break;
            default:
                player->m_SystemCtrl->edgeCount = 0;
                break;
            }
            player->m_SlitFrame++;
        }
    }
    player->getStateManager()->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 diff = ctrl->downDokanPos - player->m_Position;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        player->m_Position += diff;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }
    if (player->m_Direction.m_PeraType == 11) {
        static math::Vec3 s_PrevDir = math::Vec3Static::Zero();
        math::Vec3 dir = s_PrevDir;
        math::MoveDir(dir, 1.0f, m_Dir);
        f32 dot = dir.get_x() * player->getDirVec().get_x();
        m_TurnTime -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (m_TurnTime < 0.0f) {
            if (m_TurnTime < -10.0f && dot < 0.0f) {
                m_TurnTime = 8.0f;
            }
        } else if (dot < 0.0f) {
            m_TurnTime = 0.0f;
        }
        m_Dir = player->m_Dir;
    }
}

// 0x710051f24c
void Stay::enter(Player* player) {
    if (player->m_SystemCtrl->shipModeEnded) {
        player->m_SystemCtrl->shipModeEnded = false;
    }
    if (player->m_SystemCtrl->immediateEnd) {
        player->m_SystemCtrl->immediateEnd = false;
        if (player->m_JabaraJumping) {
            if (!player->m_LectureMode) {
                snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_BELLOWSMODE_OUT")->value.f);
            }
            player->m_JabaraJumping = false;
        }
    } else {
        party::Party* party = fld::g_Manager->m_PartyManager->m_Following;
        if (party != nullptr && (!party->isVisible() || !Player::isRunning(player->m_PartyByeEvent))) {
            player->startPartyHello();
        }
    }

    bool countedFall = player->isCountedFall();
    s32 stickLevel = player->getStateManager()->getStickLevel(
        player->isDisableMoveStickX() ? 0.0f : hid::g_Manager->m_Sticks[0],
        player->isDisableMoveStickY() ? 0.0f : hid::g_Manager->m_Sticks[1]);
    m_AnimeWait = 0;
    bool danger = false;
    if (!(player->m_StatusFlags & chr::STATUS_NO_PINCH)) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        if (pouch->hp <= 5 && pouch->hp < pouch->maxHp && !player->m_DisablePinchAnim) {
            danger = true;
        }
    }

    s32 peraType = player->m_Pera->m_Type;
    if (peraType == chr::PERA_SLIT) {
        if (stickLevel != 0) {
            m_AnimeWait = 4;
        } else {
            player->changeAnime("静止", 0.0f, 0, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
            g_MoveWork.slitStopCount = 2;
        }
    } else if (countedFall && !player->m_LectureMode) {
        if ((player->m_StopWait->request && player->m_StateManager->m_Prev != nullptr &&
             player->m_StateManager->m_Prev->m_Id == STATE_AIR_DOWN) ||
            !Player::isRunning(player->m_StayEvent)) {
            player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 4.0f, 0, false, false);
            if (!player->m_StopWait->isStop() && danger) {
                m_DangerVoice = player->playSE("V_MAR_Danger", 1.0f, 0.0f);
            }
        }
    } else if (player->isYoshiRide()) {
        if (stickLevel != 0) {
            m_AnimeWait = 2;
        } else {
            player->changeAnime("静止", 0.0f, 0, false, false);
        }
    } else if (peraType == chr::PERA_BACKGROUND) {
        player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 4.0f, 0, false, false);
    } else {
        player->changeAnime("静止", 0.0f, 0, false, false);
    }

    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("静止", 0.0f, 0, false, false);
        }
    }

    m_DangerTime = -1.0f;
    State* prev = player->m_StateManager->m_Prev;
    if (prev != nullptr) {
        if (prev->m_Id == STATE_HAMMER && !player->m_MinigameSlitMode) {
            if (peraType != chr::PERA_BACKGROUND && !player->m_Koopa2D) {
                m_DangerTime = 0.0f;
                prev = player->m_StateManager->m_Prev;
                if (prev != nullptr && prev->m_Id == STATE_AIR_DOWN && !player->m_MinigameSlitMode &&
                    (player->m_StatusFlags & chr::STATUS_AIRBORNE) && countedFall) {
                    m_DangerTime = 0.0f;
                }
            }
        } else if (prev->m_Id == STATE_AIR_DOWN && !player->m_MinigameSlitMode &&
                   (player->m_StatusFlags & chr::STATUS_AIRBORNE) && countedFall) {
            m_DangerTime = 0.0f;
        }
    }
    if (peraType == chr::PERA_DOT) {
        m_DangerTime = -1.0f;
    }

    player->m_StatusFlags = (player->m_StatusFlags & ~0x587u) | chr::STATUS_GROUND;
    player->m_Flags->action &= ~0x40u;
    if (player->m_JumpDataOnce) {
        player->m_JumpDataOnce = false;
        player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
    }
    player->m_SystemCtrl->pushSpeed = 0.0f;

    State* prevState = player->m_StateManager->m_Prev;
    if (prevState != nullptr && player->m_BounceEnabled) {
        if (prevState->m_Id == STATE_WALK) {
            player->m_Bouncing = true;
            player->m_BounceTime = 0.0f;
            player->m_BounceScaleX = g_MoveWork.walkBounceScaleX;
            player->m_BounceLoop = g_MoveWork.walkBounceLoop;
            player->m_BounceScaleY = g_MoveWork.walkBounceScaleY;
            player->m_BounceSpeed = g_MoveWork.walkBounceSpeed;
        } else if (prevState->m_Id == STATE_RUN) {
            player->m_Bouncing = true;
            player->m_BounceFrame = 0.0f;
            player->m_BounceTime = 0.0f;
            player->m_BounceScaleX = g_MoveWork.dashBounceScaleX;
            player->m_BounceLoop = g_MoveWork.dashBounceLoop;
            player->m_BounceScaleY = g_MoveWork.dashBounceScaleY;
            player->m_BounceSpeed = g_MoveWork.dashBounceSpeed;
        } else if (prevState->m_Id == STATE_AIR_DOWN) {
            player->m_Bouncing = true;
            player->m_BounceFrame = 0.0f;
            player->m_BounceTime = 0.0f;
            player->m_BounceScaleX = g_MoveWork.landBounceScaleX;
            player->m_BounceLoop = g_MoveWork.landBounceLoop;
            player->m_BounceScaleY = g_MoveWork.landBounceScaleY;
            player->m_BounceSpeed = g_MoveWork.landBounceSpeed;
        }
    }
    player->startStayEvent();
    m_EventStarted = true;
}

// 0x710051f88c
void Stay::update(Player* player) {
    if (!m_EventStarted) {
        g_MoveWork.fallCount = 0;
    }
    if (m_DangerTime >= 0.0f && player->m_StateManager->m_Prev != nullptr &&
        player->m_StateManager->m_Prev->m_Id == STATE_HAMMER) {
        if (hid::g_Manager->m_PadHold & hid::PAD_B) {
            pouch::g_PouchData->getHammerLv();
            m_DangerTime += 2.0f;
            if (m_DangerTime > 0.0f) {
                g_MoveWork.fallCount = 0;
                player->m_StateManager->change(STATE_KAITEN_HAMMER_START);
                return;
            }
        } else {
            m_DangerTime = -1.0f;
        }
    }
    if (m_DangerTime >= 0.0f && player->m_StateManager->m_Prev != nullptr &&
        player->m_StateManager->m_Prev->m_Id == STATE_AIR_DOWN) {
        if (hid::g_Manager->m_PadHold & hid::PAD_A) {
            pouch::g_PouchData->getBootsLv();
            m_DangerTime += 2.0f;
            if (m_DangerTime >= 0.0f && (hid::g_Manager->m_PadHold & hid::PAD_A)) {
                PlayerStateManager* mgr = player->getStateManager();
                if (mgr->m_StickSpin.turned / 360.0f >= g_MoveWork.jabaraSpinMin) {
                    mgr->m_StickSpin.active = false;
                    mgr->m_StickSpin.done = false;
                    mgr->m_StickSpin.frames = 0.0f;
                    mgr->m_StickSpin.turned = g_MoveWork.jabaraSpinDefault * 360.0f;
                    mgr->change(STATE_JABARA_JUMP);
                    g_MoveWork.fallCount = 0;
                    return;
                }
            }
            if (m_DangerTime > 2.0f) {
                PlayerStateManager* mgr = player->getStateManager();
                mgr->m_StickSpin.turned = 0.0f;
                mgr->m_StickSpin.active = false;
                mgr->m_StickSpin.done = false;
                mgr->m_StickSpin.frames = 0.0f;
                mgr->change(STATE_JABARA_JUMP);
                g_MoveWork.fallCount = 0;
                return;
            }
        } else {
            m_DangerTime = -1.0f;
        }
    }

    if (player->m_DisablePinchAnim &&
        std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "静止(ヘロヘロ)") {
        player->changeAnime("静止", 0.0f, 0, false, false);
    }
    if (m_AnimeWait > 0 && --m_AnimeWait == 0) {
        if (player->m_Pera->m_Type == chr::PERA_SLIT) {
            player->changeAnime("静止", 0.0f, 0, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
        } else if (player->m_Style->m_JumpDataName == "MarioYoshiRide") {
            player->changeAnime("静止", 0.0f, 0, false, false);
        }
    }
    player->m_HitObj->stayTime = std::fmin(
        player->m_HitObj->stayTime + sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate,
        1000.0f);
    if (player->m_SystemCtrl->onDownDokan) {
        player->m_SystemCtrl->downDokanWait = collision::dbg::g_DebugFlag.m_DownDokanWait;
    }
    player->m_SystemCtrl->staying = collision::dbg::g_DebugFlag.m_StayFlag && m_EventStarted;

    PlayerStateManager* manager = player->getStateManager();
    manager->checkModeChange();
    manager = player->getStateManager();
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->getStateManager();
            manager->updateMoveSpeed();
            manager->updateGroundMove();
        }
    }
    player->getStateManager()->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 diff = ctrl->downDokanPos - player->m_Position;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        player->m_Position += diff;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }

    if (!player->m_StopWait->isStop() &&
        std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "静止(ヘロヘロ)") {
        gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim == nullptr || anim->m_IsLooped) {
            m_DangerVoice = player->playSE("V_MAR_Danger", 1.0f, 0.0f);
        }
    }
    m_EventStarted = false;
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
        player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
        return;
    }
    const chr::JumpData* data;
    switch (player->getKoopa2DLevel()) {
    case 0:
        data = FindJumpData("koopa_swim_lv0");
        break;
    case 1:
        data = FindJumpData("koopa_swim_lv1");
        break;
    case 2:
        data = FindJumpData("koopa_swim_lv2");
        break;
    case 3:
        data = FindJumpData("koopa_swim_lv3");
        break;
    default:
        return;
    }
    player->m_Jump.data = data;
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
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
        reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
            segment, &result, reinterpret_cast<const u64*>(&filter), nullptr, RECOVER_COLLISION_MASK, 0);
    }
    if (result.m_Object == nullptr || result.m_Hit.m_Normal.get_y() <= g_CollisionParam.m_FloorNormalY) {
        return true;
    }
    // The object hit is named by the name of the character it belongs to.
    mobj::Mobj* mobj = nullptr;
    {
        std::string name(static_cast<const char*>(result.m_Object));
        for (chr::Chr& chr : chr::g_Manager->m_ChrList) {
            if (std::strcmp(chr.m_Name, name.c_str()) == 0) {
                mobj = chr::DynamicCast<mobj::Mobj>(&chr);
                break;
            }
        }
    }
    if (mobj != nullptr && mobj->m_Dispos != nullptr && mobj->m_Dispos->noPartyStand) {
        return true;
    }
    u32 kind = static_cast<u8>(result.m_Hit.m_Word28) - 0x18u;
    if ((kind <= 0x29 && ((RECOVER_UNSAFE_KINDS >> kind) & 1) != 0) ||
        (result.m_Hit.m_Attribute & RECOVER_UNSAFE_ATTRIBUTES) != 0) {
        return true;
    }
    if (ground != nullptr) {
        *ground = result.m_Hit.m_Pos;
    }
    return false;
}

// FAKE: always_inline; main inlines Chr::changeMotion in onAnimeEvent, setKoopa2DMode and toRollModeImmediate.
__attribute__((always_inline)) static inline void ChangeMotionInline(chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource != nullptr &&
        std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) != 0) {
        chr->m_ModelLoads.m_MotionName.assign(name);
        chr->m_ModelLoads.reload();
    }
}

// 0x710053014c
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

// The model faces as its set allows after a change of motion (Chr::onAnimeEvent's, inline in
// applyEntryMode).
static void ApplyPeraType(Player* player) {
    if (player->m_ModelLoads.m_ModelKind == 1 && player->m_ModelLoads.hasBackModel()) {
        player->m_Direction.setPeraType(chr::PeraType_HaveBackModel);
    } else {
        player->m_Direction.setPeraType(chr::PeraType_Normal);
    }
    player->m_Direction.m_CheckFront = player->m_ModelLoads.hasBackModel();
    player->m_Direction.m_FrontOnly = player->m_ModelLoads.hasNoBackModel();
}


// 0x710052fc90
// FAKE: noinline (docs/FAKES.md): main calls it out of line; ThinLTO would inline the draft.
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
                                                            "void party::updatePartyIsBye()", 0, 0x40, 2);
    } else {
        m_PartyByeEvent = as::g_Manager->createNamedContext("updatePartyIsHello", as::ScriptHandle(),
                                                            "void party::updatePartyIsHello()", 0, 0x40, 2);
    }
    as::g_Manager->executeContext(m_PartyByeEvent);
}

// Helper for Player::playStampSE() so updateVisibility()'s lambda stays $_0.
static inline bool IsBadgeEquipped(const pouch::PouchData* pouch, const char* id) {
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == id) {
            count++;
        }
    }
    return count != 0;
}

// 0x7100530318
void Player::playStampSE() {
    static const char* const s_StampSE[] = {
        "SE_MAR_Badge_PikkyoronA", "SE_MAR_Badge_PikkyoronB", "SE_MAR_Badge_PikkyoronC",
        "SE_MAR_Badge_PikkyoronD", "SE_MAR_Badge_PikkyoronE",
    };
    pouch::PouchData* pouch = pouch::g_PouchData;
    std::vector<s32> kinds;
    if (IsBadgeEquipped(pouch, "ITEM_BADGE_PIKKYORO_R")) {
        kinds.push_back(0);
    }
    if (IsBadgeEquipped(pouch, "ITEM_BADGE_PIKKYORO_Y")) {
        kinds.push_back(1);
    }
    if (IsBadgeEquipped(pouch, "ITEM_BADGE_PIKKYORO_B")) {
        kinds.push_back(2);
    }
    if (IsBadgeEquipped(pouch, "ITEM_BADGE_PIKKYORO_G")) {
        kinds.push_back(3);
    }
    if (IsBadgeEquipped(pouch, "ITEM_BADGE_PIKKYORO_P")) {
        kinds.push_back(4);
    }
    if (kinds.empty()) {
        return;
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

static inline gfx::models::PeraChara* CastPeraChara(base::ModelUnit* unit) {
    const std::type_info* type = reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
    return *type == typeid(gfx::models::PeraChara)
               ? static_cast<gfx::models::PeraChara*>(unit->obj)
               : nullptr;
}

static inline void SetWhiteBackValue(base::Model* model, bool enable) {
    u32 prevObj = model->m_CurrentObj;
    s32 count = static_cast<s32>(model->m_Objs.size());
    for (s32 i = 0; i < count; i++) {
        model->m_CurrentObj = static_cast<u32>(i);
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

// 0x7100528038
void Player::updateChildren() {
    if (!m_UpdateEnabled) {
        return;
    }
    bool kagemario = pouch::g_PouchData->kagemarioMode;
    if (m_ModelLoads.m_ModelKind == 1) {
        base::Model* model = m_ModelLoads.m_Model.get();
        gfx::models::PeraChara* pera = CastPeraChara(model->m_Objs[model->m_CurrentObj]);
        if (kagemario) {
            if (!pera->m_UsesWhiteBackValue) {
                SetWhiteBackValue(model, true);
            }
        } else if (pera->m_UsesWhiteBackValue) {
            SetWhiteBackValue(model, false);
        }
    }
    Chr::updateChildren();
}

// FAKE (docs/FAKES.md): calls gfx::FindComponent through a file-local template so SimplifyCFG
// keeps getCurrentObj()'s empty test and passes a null model into the component search.
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

// 0x7100527c70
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

    if (m_StateManager->m_Current != nullptr && m_StateManager->m_Current->m_Id == STATE_HAMMER) {
        m_SubModel->m_AnimeChannels = 2;
    } else {
        m_SubModel->m_AnimeChannels = 1;
        if (!m_SubModel->m_Loads4.m_AnimeNames[1].empty()) {
            m_SubModel->m_Loads4.m_AnimeNames[1] = "";
            m_SubModel->m_Loads4.m_Model.get()->destroyAnime(1);
        }
    }

    const char* modelName =
        m_ModelLoads.m_MotionSource->models[m_ModelLoads.m_Model.get()->m_CurrentObj].name;
    m_SubModel->setAnimeEnabled(m_SubModel->hasAnime(modelName));
    applySystemFlag(&m_SubModel->m_Loads);
    applySystemFlag(&m_SubModel->m_Loads2);
    applySystemFlag(&m_SubModel->m_Loads3);
    applySystemFlag(&m_SubModel->m_Loads4);
    m_SubModel->update(m_ModelLoads, m_Pera->m_Type == chr::PERA_SLIT);

    if (m_Pera->m_Type == chr::PERA_ROLL) {
        if ((m_StateManager->m_Current == nullptr || m_StateManager->m_Current->m_Id != STATE_ROLL_MODE_END) &&
            m_StopWait->stopped && !m_StopWait->restarting && !fld::g_Manager->isBattle()) {
            getStateManager()->m_Roll.follow(this);
        }
    }

    if (m_LockHammerDir) {
        m_Dir = m_LockHammerDirValue;
    }

    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::AfterReflectionComponent* reflect = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        bool enabled = m_Pera->m_Type != chr::PERA_ROLL;
        reflect->m_Setting->m_Enable = enabled;
        if (reflect->m_Setting->m_Link != nullptr) {
            reflect->m_Setting->m_Link->m_Target->m_Enable = enabled;
        }
    }

    obj = m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::AfterReflectionComponent* reflect = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
        if (reflect->m_Link != nullptr) {
            reflect->m_Link->m_Target->m_Show = m_Pera->m_Type != chr::PERA_SLIT;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// 0x7100531780
bool Player::isFree() {
    StopWait* stop = m_StopWait.get();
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
    // Not while the player leaves by a map link.
    return (fld::g_Manager->m_MaplinkManager->m_Flags & maplink::Manager::FLAG_EXIT) == 0;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/grass_draw_obj.h"
#include "nn/util/util_Color.h"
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
    m_Param.reset(new PlayerParam(player));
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

// Slot 35: the base's footstep effect; in Bowser's 2D stages, out of the water, the effect is
// placed at the effect locator (or the model) without the base's turns.
// 0x7100536334
void Player::updateModelAnime() {
    if (!m_Koopa2D) {
        Chr::updateModelAnime();
    }
    if (!m_Koopa2D) {
        return;
    }
    math::Vec3 pos = m_Position;
    if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
        return;
    }
    snd::Handle signal = m_ModelLoads.m_Model->m_EffectSignal;
    if (!signal.isValid()) {
        return;
    }
    u32 material = getFootMaterial();
    const std::string& footModel = *reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(this) + 0x2e8);
    std::string model = chr::FindModelName(std::string(footModel));
    if (signal.Get<snd::EffectSignal>()->m_DebugState == 1 && m_FootstepEffect) {
        base::Model* base = m_ModelLoads.m_Model.operator->();
        const nn::util::MatrixRowMajor4x3fType* place = &base->getSrt().m_WorldMatrix;
        if (!m_EffectLctName.empty()) {
            gfx::lct::Manager* locators = base->getObj()->m_Locators;
            s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, m_EffectLctName.c_str());
            if (bone >= 0) {
                place = &locators->m_Skeleton->GetWorldMtxArray()[bone];
            } else {
                place = &m_ModelLoads.m_Model->getSrt().m_WorldMatrix;
            }
        }
        m_EffectMtx = *reinterpret_cast<const math::Mtx43*>(place);
        signal.GetPtr();
        std::string name;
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

#include "math/angle.h"
#include "wld/res/manager.h"

namespace wld {
namespace fld {
namespace player {

namespace {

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

// The state machine is the first object the constructor makes, after the shared keys.
PlayerStateManager* NewStateManager(Player* player) {
    player->m_KeyControl.control = GetSharedKeys();
    return new PlayerStateManager(player);
}

StickParam* NewStickParam() {
    StickParam* param = new StickParam();
    param->walkLevel = 0.15f;
    param->runLevel = 0.75f;
    return param;
}

Hammer* NewHammer() {
    Hammer* hammer = new Hammer;
    hammer->reset();
    return hammer;
}

}  // namespace

// 0x710052373c
Player::Player(Manager* manager)
    : chr::Chr(reinterpret_cast<chr::Owner*>(manager), nullptr),
      m_StateManager(NewStateManager(this)),
      m_Style(new PlayerStyle),
      m_SystemCtrl(new SystemCtrl),
      m_StickParam(NewStickParam()),
      m_Flags(new Flags),
      m_Hammer(NewHammer()),
      m_StopWait(new StopWait),
      m_SubModel(new SubModel) {
    setWorkCount(16);
}

// 0x7100523e34
Player::~Player() {
    if (m_ScriptRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_ScriptRes.get()));
    }
    if (m_PartyScriptRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_PartyScriptRes.get()));
    }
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
    m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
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
            m_SystemCtrl->dispOffsetPos += (m_SystemCtrl->dispOffsetMove - m_SystemCtrl->dispOffsetPos) * t;
            m_SystemCtrl->dispOffsetTime -= 2.0f;
        }
    }
    if (m_HitObj != nullptr) {
        std::memset(&m_HitObj->ringChecked, 0, 8);
        m_HitObj->noStepPass = false;
        m_HitObj->groundRingRadius = m_Style->m_GroundRingRadius;
        m_HitObj->noStepPass =
            (m_SystemCtrl->moveDiff.get_x() != 0.0f || m_SystemCtrl->moveDiff.get_z() != 0.0f);
        if (collision::dbg::g_DebugFlag.m_ResetSlopeAfterRoll && m_Pera->m_Type != chr::PERA_ROLL &&
            !isState(STATE_ROLL_MODE_END)) {
            m_HitObj->slopeTime = -m_ModelLoads.m_Model->getCamAngle();
            m_HitObj->slopeSet = false;
        }
    }

    f32 breathTime =
        static_cast<state::KoopaBreath*>(m_StateManager->m_States[STATE_KOOPA_BREATH].get())->m_Time;
    f32 breathLen = math::intplGetValue(0, g_MoveWork.breathLen, g_MoveWork.breathTime, breathTime, 1.0f);
    f32 breathHeight = math::intplGetValue(0, g_MoveWork.breathHeight, g_MoveWork.breathTime, breathTime, 1.0f);
    s32 dir = m_Direction.isLeft() ? -1 : 1;
    static const f32 s_KoopaScale[4] = {0.3f, 1.0f, 1.4f, 3.1f};
    f32 koopaScale = 1.0f;
    if (m_Koopa2D) {
        u32 lv = static_cast<u32>(getKoopa2DLevel());
        if (lv <= 3) {
            koopaScale = s_KoopaScale[lv];
        }
    }
    math::Vec3 baseSize = math::Vec3(12.5f, 6.7f, 3.0f) * koopaScale;
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);

    collision::hit::ShapeObj* breathShape = root->FindShape("breath_hit");
    if (breathShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        breathShape->MarkChanged();
        collision::shape::YAOBB& box = breathShape->GetShape<collision::shape::YAOBB>();
        f32 t = math::intplGetValue(0, 0.0f, 1.0f, std::fmin(std::fmax(breathLen - 0.5f, 0.0f), 0.5f), 0.5f);
        f32 hx = t * baseSize.get_x() * 0.5f;
        f32 hy = breathHeight * baseSize.get_y() * 0.5f;
        math::Vec3 extent =
            (breathLen < 0.5f)
                ? math::Vec3(0.0f, 0.0f, 0.0f)
                : math::Vec3(std::fabs(hx * 0.5f), std::fabs(hy * 0.5f), std::fabs(baseSize.get_z() * 0.5f));
        math::Vec3 pos =
            (breathLen < 0.5f)
                ? math::Vec3(static_cast<f32>(dir) * 2.5f, 0.1f, 0.0f)
                : math::Vec3(static_cast<f32>(dir) * (baseSize.get_x() * 0.5f + hx * 0.5f + koopaScale * 2.5f),
                             hy + koopaScale * 0.1f, 0.0f);
        box.extent = extent;
        box.matrix.Set(math::Vec3(1.0f, 0.0f, 0.0f), math::Vec3(0.0f, 1.0f, 0.0f), math::Vec3(0.0f, 0.0f, 1.0f),
                       pos);
    }

    collision::hit::ShapeObj* nemotoShape = root->FindShape("breath_hit_nemoto");
    if (nemotoShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        nemotoShape->MarkChanged();
        collision::shape::YAOBB& box = nemotoShape->GetShape<collision::shape::YAOBB>();
        f32 t = math::intplGetValue(0, 0.0f, 1.0f, std::fmin(std::fmax(breathLen, 0.0f), 0.5f), 0.5f);
        f32 hx = t * baseSize.get_x() * 0.5f;
        f32 hy = std::fmin(std::fmax(breathHeight, 0.0f), 0.6f) * baseSize.get_y() * 0.5f;
        box.extent = math::Vec3(std::fabs(hx * 0.5f), std::fabs(hy * 0.5f), std::fabs(baseSize.get_z() * 0.5f));
        box.matrix.Set(math::Vec3(1.0f, 0.0f, 0.0f), math::Vec3(0.0f, 1.0f, 0.0f), math::Vec3(0.0f, 0.0f, 1.0f),
                       math::Vec3(static_cast<f32>(dir) * (hx * 0.5f + koopaScale * 2.5f),
                                  hy + koopaScale * 0.1f, 0.0f));
    }

    collision::hit::ShapeObj* accessShape = root->FindShape("access_hit");
    if (accessShape->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        accessShape->MarkChanged();
        collision::shape::YAOBB& box = accessShape->GetShape<collision::shape::YAOBB>();
        math::Vec3 hitSize = m_Style->m_HitSize;
        math::Vec3 half(hitSize.get_x() * 2.0f * 0.5f * 0.5f,
                        (m_Style->m_HitOffsetY + hitSize.get_y() * 2.0f) * 0.5f,
                        hitSize.get_z() * 2.0f * 0.5f * 0.5f);
        math::Vec3 offset(m_Direction.isLeft() ? -half.get_x() : half.get_x(), 0.0f,
                          m_Direction.isFrontFace() ? half.get_z() : -half.get_z());
        box.extent = half;
        f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
        math::Mtx43 rot = math::Mtx43::MakeRotation(math::Vec3(0.0f, camAngle * -0.017453292f, 0.0f));
        math::Vec3 worldOffset = rot.Transform(offset);
        box.matrix.Set(rot.get_axis_x(), rot.get_axis_y(), rot.get_axis_z(), worldOffset);
    }
}

static const char* const s_YoshiModels[7][3] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},
    {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

// 0x710052ec20
void Player::init(const char* id, const char* model) {
    std::strcpy(m_Name, id);
    const data::ModelData* modelData = data::FindModelPlayer(model);
    if (modelData->m_FileCount > 0) {
        u8 yoshiColor = pouch::g_PouchData->party[pouch::PARTY_YOSHI].color;
        const char* const* yoshi = s_YoshiModels[yoshiColor];
        for (s32 i = 0; i < static_cast<s32>(modelData->m_FileCount); i++) {
            const data::ModelFile& file = modelData->m_Files[i];
            if (std::strncmp(file.m_Name, "YOSB", 4) == 0) {
                if (std::strstr(file.m_Name, "_Back") != nullptr) {
                    const_cast<data::ModelFile&>(file).m_Name = yoshi[1];
                } else if (std::strstr(file.m_Name, "_Dot") != nullptr) {
                    const_cast<data::ModelFile&>(file).m_Name = yoshi[2];
                } else {
                    const_cast<data::ModelFile&>(file).m_Name = yoshi[0];
                }
            }
        }
    }

    m_ModelLoads.setup(reinterpret_cast<const chr::ModelData*>(modelData), true, nullptr, false, nullptr);
    m_ModelLoads.m_ModelKind = 1;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), id, 1);

    s32 peraType = (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) ? 2 : 1;
    m_Direction.setPeraType(peraType);
    reinterpret_cast<u8*>(this)[0x8e8] = m_ModelLoads.hasBackModel();
    reinterpret_cast<u8*>(this)[0x8e9] = m_ModelLoads.hasNoBackModel();

    f32 hitWidth = m_Style->m_HitSize.get_x() * 2.0f;
    f32 hitDepth = m_Style->m_HitSize.get_z() * 2.0f;
    f32 hitHeight = m_Style->m_HitOffsetY + hitDepth;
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

    base::Model* baseModel = m_ModelLoads.m_Model.get();
    gfx::ModelTranslucentComponent* firstTranslucent = nullptr;
    gfx::ModelReflectionComponent* firstReflection = nullptr;
    for (size_t i = 0; i < baseModel->m_Objs.size(); i++) {
        base::ModelUnit* unit = baseModel->m_Objs[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::models::PeraChara* pera =
            *reinterpret_cast<const std::type_info*>(unit->m_TypeInfo) == typeid(gfx::models::PeraChara)
                ? static_cast<gfx::models::PeraChara*>(unit->obj)
                : nullptr;
        for (u16 j = 0; j < pera->m_G3dModel.GetShapeCount(); j++) {
            pera->m_Shapes[j]->m_UsesSceneShader = false;
        }

        gfx::ModelTranslucentComponent* translucent = pera->getComponent<gfx::ModelTranslucentComponent>();
        if (translucent == nullptr) {
            translucent = pera->addComponent<gfx::ModelTranslucentComponent>();
            translucent->attach(pera, firstTranslucent);
            firstTranslucent = translucent;
        }

        gfx::ModelReflectionComponent* reflection = pera->addComponent<gfx::ModelReflectionComponent>();
        gfx::ModelReflectionCtrl::InitArg reflArg = {};
        reflArg.m_Source = *reinterpret_cast<const gfx::ModelReflectionSource* const*>(
            reinterpret_cast<const u8*>(m_SubModel.get()) + 0x590);
        reflection->attach(pera, firstReflection, reflArg);
        if (firstReflection == nullptr) {
            firstReflection = reflection;
        }
        if (reflection->m_Ctrl != nullptr) {
            reflection->m_Ctrl->m_Enable = true;
        }

        if (gfx::ModelTranslucentComponent* tr = pera->getComponent<gfx::ModelTranslucentComponent>()) {
            tr->m_Ctrl->addAlphaModifier([pera](f32* alpha) { (void)pera; (void)alpha; });
        }
    }

    chr::SetupAfterReflection(this, "player", 6, 0x100, -2);
    m_ScriptRes = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/player/player_default.bin");
    m_PartyScriptRes = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/party/party_api.bin");

    m_HitShapeKind = 3;
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    (*reinterpret_cast<void (**)(collision::hit::ShapeObjManager*, collision::object::ObjRoot*, Player*)>(
        *reinterpret_cast<u8**>(g_Wld->m_ShapeObjManager) + 0x10))(g_Wld->m_ShapeObjManager, root, this);
    refreshHitShape();

    for (const std::unique_ptr<collision::hit::ShapeObj>& shape : root->m_Shapes) {
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_Group = 1;
    }
    root->m_Group = 1;
    for (const std::unique_ptr<collision::hit::ShapeObj>& shape : root->m_Shapes) {
        if (shape->m_Owner != nullptr) {
            shape->m_Owner->m_Dirty = true;
        }
        shape->m_CollideMask = 0x8d5a;
    }
    root->m_CollideMask = 0x8d5a;
    root->m_Name = id;

    if (m_HitObj != nullptr) {
        delete m_HitObj;
        m_HitObj = nullptr;
    }
    if (m_HitObj == nullptr) {
        m_HitObj = new chr::HitObj();
    }
    (*reinterpret_cast<void (**)(Player*)>(*reinterpret_cast<u8**>(this) + 0x228))(this);
    m_DrawFlags &= ~1u;
    (*reinterpret_cast<void (**)(Player*, s32)>(*reinterpret_cast<u8**>(this) + 0x1e8))(this, 1);
    m_SystemFlag = 0x10;

    if (m_SystemCtrl != nullptr) {
        u8* sysCtrl = reinterpret_cast<u8*>(m_SystemCtrl.get());
        *reinterpret_cast<math::Vec3*>(sysCtrl + 0x190) = m_Position;
        *reinterpret_cast<math::Vec3*>(sysCtrl + 0x1a0) = m_Position;
        *reinterpret_cast<math::Vec3*>(sysCtrl + 0x1b0) = m_Position;
        *reinterpret_cast<s32*>(sysCtrl + 0x1e0) = 0;
    }
    m_StickSpare = true;

    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::Manager::s_Instance->GetActorHandle(m_Name, 0, -1);
    }
    if (m_SoundActor.isValid()) {
        if (void* ptr = m_SoundActor.GetPtr()) {
            reinterpret_cast<snd::Actor*>(reinterpret_cast<u8*>(ptr) - 0x890)->SetUserParam(1);
        }
    }

    if (pouch::g_PouchData->side == 0) {
        std::strcpy(m_LandingSELabel, "SE_MAR_LND");
        std::strcpy(m_JumpSELabel, "SE_MAR_Jump");
        std::strcpy(m_HammerSELabel, "SE_MAR_Hammer_Hit");
        m_InSELabel = "SE_MAR_In";
        m_OutSELabel = "SE_MAR_Out";
        m_LoopSELabel = "SE_MAR_Loop";
    }
    std::strcpy(m_LandingEffectLabel, "Eff_MAR_FLD_Landing");
    std::strcpy(m_HammerEffectLabel, "Eff_MAR_FLD_Walk");
    m_HammerHitEffectLabel[0] = '\0';
    std::strcpy(m_HammerHitEffectLabel, "Eff_MAR_FLD_Hummer_Smoke");
    std::strcpy(m_HammerHitEffectLabel2, "Eff_MAR_FLD_Hummer_Wall");
    m_InEffectLabel = "Eff_MAR_FLD_Ingress_In";
    m_OutEffectLabel = "Eff_MAR_FLD_Ingress_Out";
    m_LoopEffectLabel = "Eff_MAR_FLD_Ingress_Loop";
    m_LoopStopEffectLabel = "Eff_MAR_FLD_Ingress_LoopStop";

    if (pouch::g_PouchData->side == 2) {
        m_InEffectLabel = "Eff_MAR_FLD_Ingress_In";
        m_OutEffectLabel = "Eff_MAR_FLD_Ingress_Out";
        m_LoopEffectLabel = "Eff_MAR_FLD_Ingress_Loop";
        m_LoopStopEffectLabel = "Eff_MAR_FLD_Ingress_LoopStop";
        if (m_Koopa2D) {
            m_HammerEffectLabel[0] = '\0';
            m_LandingEffectLabel[0] = '\0';
        }
    }

    m_MainLoopEffect = true;
    *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0x1c0) = 80.0f;
    reinterpret_cast<u8*>(this)[0xc7b] = 1;

    for (size_t i = 0; i < baseModel->m_Objs.size(); i++) {
        baseModel->m_CurrentObj = static_cast<s32>(i);
        base::ModelUnit* unit = baseModel->m_Objs[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = unit->obj;
        obj->enablePeraShadow(true);
        obj->m_CastOmniShadow = true;
        obj->m_PlayerSilhouette = 0xff;
        obj->m_SilhouetteVisibilitySource = true;
        nn::util::VectorSet(&obj->m_SilhouetteSize, 2.0f, 4.0f, 2.0f);
        for (size_t j = 0; j < obj->m_Shapes.size(); j++) {
            gfx::models::ShapeDraw* shapeDraw = obj->m_ShapeDraws[j].get();
            if (!reinterpret_cast<const u8*>(shapeDraw)[0x140]) {
                shapeDraw->initializeQuery(*reinterpret_cast<gfx::MemoryPoolSet* const*>(
                    reinterpret_cast<const u8*>(obj) + 0x698));
            }
        }
        f32 shadowW = modelData->m_HitWidth;
        f32 shadowD = modelData->m_HitDepth;
        obj->m_HasViewBounds = true;
        obj->m_ViewBounds.min._v = float32x4_t{shadowW * -0.5f, 0.0f, shadowD * -0.5f, 0.0f};
        obj->m_ViewBounds.max._v = float32x4_t{shadowW * 0.5f, modelData->m_HitHeight, shadowD * 0.5f, 0.0f};
    }
    baseModel->m_CurrentObj = 0;

    if (m_Pera != nullptr) {
        delete m_Pera;
    }
    m_Pera = new chr::StyleMode();
    *reinterpret_cast<Player**>(m_Pera) = this;
    m_Footprints->init(0);

    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "bom") == 0) {
        m_BomBreath = true;
    }
}

static inline f32& moveWorkF(u32 off) {
    return *reinterpret_cast<f32*>(reinterpret_cast<u8*>(&g_MoveWork) + off);
}

static inline s32& moveWorkI(u32 off) {
    return *reinterpret_cast<s32*>(reinterpret_cast<u8*>(&g_MoveWork) + off);
}

// 0x7100524b9c
void Player::updateVisibility() {
    // TODO (12.5 KB, too large for this pass): the frame's input and the actions it starts. What
    // is drafted: the key mask while the game is paused, the keys (PlayerKey::update), the stop
    // requests (0x7100543128 on m_StopWait), the menu (isEnableMenu), the damage
    // (damage, 0x7100532edc) and the state machine's update.
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_Pera->m_Type == chr::PERA_BACKGROUND || m_Koopa2D) {
        *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0x1300) = m_Position.get_z();
    }
    Chr::updateVisibility();
    applySystemFlag(&m_SubModel->m_Loads);
    applySystemFlag(&m_SubModel->m_Loads2);
    applySystemFlag(&m_SubModel->m_Loads3);
    if (pouch::g_PouchData->hp <= 0) {
        m_StatusFlags |= 0x40000;
    }
    getKey().update(this);
    m_StopWait->update(this);

    if (m_StatusFlags & chr::STATUS_MUTEKI) {
        if (m_SystemCtrl->blinkCount != 0) {
            if ((g_KeyLock & ~g_KeyLockRelease) == 0) {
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
                m_Blink.enabled = false;
                m_HouseOut = true;
                m_Blink.mode = BLINK_MODE_END;
                m_Blink.timer = 0;
                m_Blink.frame = 0;
                m_Blink.interval = 0;
                m_Blink.period = 0;
                m_StyleFlags &= ~chr::STYLE_BLINK;
                goto blink_done;
            }
        } else if (c == m_Blink.period) {
            m_Blink.frame = 0;
            bool stopBlink = false;
            if (m_Blink.mode == BLINK_MODE_SCRIPT) {
                if (!(m_StatusFlags & chr::STATUS_MUTEKI)) {
                    stopBlink = true;
                }
            } else if (m_Blink.mode == BLINK_MODE_END) {
                stopBlink = true;
            }
            if (stopBlink) {
                m_Blink.enabled = false;
                m_HouseOut = true;
                m_Blink.mode = BLINK_MODE_END;
                m_Blink.timer = 0;
                m_Blink.frame = 0;
                m_Blink.interval = 0;
                m_Blink.period = 0;
                m_StyleFlags &= ~chr::STYLE_BLINK;
                goto blink_done;
            }
        }
        if ((m_Flags->event & 0x10) != 0) {
            m_HouseOut = true;
        }
        if (((g_KeyLock & ~g_KeyLockRelease) & 0x38) != 0) {
            m_HouseOut = true;
        }
    }
blink_done:
    {
        gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
        if (reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape(".")->m_Group == 4) {
            if (obj->m_DisplayType != 7) {
                obj->m_DisplayType = 7;
            }
        } else if (!(m_Star | m_StarRequest)) {
            if (static_cast<u32>(obj->m_DisplayType - 7) <= 1) {
                obj->m_DisplayType = 0;
            }
        }
    }

    // Slit wall collision and silhouette depth fade (0x360..0xf3c).
    f32 delta = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;

    if (m_Pera->m_Type == chr::PERA_SLIT &&
        (m_StateManager->m_Current == nullptr ||
         (m_StateManager->m_Current->m_Id & ~1) != STATE_SLIT_MODE_START)) {
        moveWorkF(0x12c) = 0.8f;
        base::Model* model = m_ModelLoads.m_Model.operator->();
        f32 camAngle;
        if (cam::Manager* camMgr = model->m_CamManager) {
            camAngle = -camMgr->current()->m_ViewAngleY;
        } else {
            const gfx::cam::View* view = model->m_Scene->m_Camera->m_View;
            camAngle = math::AngleABf(view->m_Eye._v[0], view->m_Eye._v[2], view->m_At._v[0], view->m_At._v[2]);
        }
        math::Vec3 baseAxis(1.0f, 0.0f, 0.0f);
        f32 segLen = baseAxis.Length() * 2.0f;
        f32 rad = camAngle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        math::Vec3 offset(c * 0.0f - s * 1.0f, 0.0f, s * 0.0f + c * 1.0f);
        math::Vec3 headCenter = m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
        math::Vec3 footCenter = m_Position + math::Vec3(0.0f, 0.1f, 0.0f);
        math::Vec3 headA = headCenter - offset;
        math::Vec3 headB = headCenter + offset;
        math::Vec3 footA = footCenter - offset;
        math::Vec3 footB = footCenter + offset;

        CollisionResult res0;
        CollisionResult res1;
        CollisionSegment seg0(headA, headB);
        CollisionSegment seg1(footA, footB);
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                seg0, &res0, reinterpret_cast<const u64*>(&filter), nullptr, 0, 0x2000000);
        }
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                seg1, &res1, reinterpret_cast<const u64*>(&filter), nullptr, 0, 0x2000000);
        }
        CollisionResult res2;
        CollisionResult res3;
        f32 distFwd = std::fmin(res0.m_Distance, res1.m_Distance);
        bool hitAnyFwd = (res0.m_Object != nullptr || res1.m_Object != nullptr);
        f32 normFwdCalc = (distFwd / segLen) * 2.0f - 1.0f;
        f32 normFwd = hitAnyFwd ? normFwdCalc : 2.0f;
        bool fwdHit = hitAnyFwd & !(normFwd < 0.0f);

        CollisionSegment seg2(headB, headA);
        CollisionSegment seg3(footB, footA);
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                seg2, &res2, reinterpret_cast<const u64*>(&filter), nullptr, 0, 0x2000000);
        }
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                seg3, &res3, reinterpret_cast<const u64*>(&filter), nullptr, 0, 0x2000000);
        }
        f32 distBack = std::fmin(res2.m_Distance, res3.m_Distance);
        bool hitAnyBack = (res2.m_Object != nullptr || res3.m_Object != nullptr);
        f32 normBackCalc = (distBack / segLen) * 2.0f - 1.0f;
        f32 normBack = hitAnyBack ? normBackCalc : 2.0f;
        bool backHit = hitAnyBack & !(normBack < 0.0f);

        moveWorkF(0x130) = 200.0f;
        bool allowIn = true;
        bool forceInDone = false;
        s32 depth = g_MoveWork.slitDepth;
        if (fwdHit) {
            moveWorkF(0x134) += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f);
            if (!backHit) {
                moveWorkF(0x138) = 0.0f;
                f32 v = std::fmin(std::fmax(1.0f - normFwd, 0.0f), 1.0f);
                f32 d = moveWorkF(0xfc) - v;
                if (d != 0.0f) {
                    moveWorkF(0xf4) = d;
                }
                moveWorkF(0xfc) = v;
                moveWorkF(0xf8) = 0.0f;
                moveWorkF(0x100) = 0.0f;
                if (depth == -4) {
                    g_MoveWork.slitDepth = 0;
                    allowIn = false;
                }
            } else {
                moveWorkF(0x138) += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f);
                if (depth == -3) {
                    g_MoveWork.slitDepth = -4;
                    forceInDone = true;
                }
            }
        } else {
            moveWorkF(0x134) = 0.0f;
            if (backHit) {
                moveWorkF(0x138) += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f);
                f32 v = std::fmin(std::fmax(1.0f - normBack, 0.0f), 1.0f);
                f32 d = moveWorkF(0x100) - v;
                if (d != 0.0f) {
                    moveWorkF(0xf8) = d;
                }
                moveWorkF(0x100) = v;
                moveWorkF(0xf4) = 0.0f;
                moveWorkF(0xfc) = 0.0f;
                if (depth == 4) {
                    g_MoveWork.slitDepth = 1;
                    forceInDone = true;
                }
            } else {
                moveWorkF(0x138) = 0.0f;
                if (moveWorkF(0xf4) < 0.0f && depth <= -2) {
                    moveWorkF(0xfc) = 0.5f;
                    moveWorkF(0x100) = 0.0f;
                    moveWorkF(0xf4) = -2.0f;
                    moveWorkF(0xf8) = 0.0f;
                    g_MoveWork.slitDepth = -3;
                } else if (moveWorkF(0xf8) < 0.0f && depth >= 2) {
                    moveWorkF(0xfc) = 0.0f;
                    moveWorkF(0x100) = 0.5f;
                    moveWorkF(0xf4) = 0.0f;
                    moveWorkF(0xf8) = -2.0f;
                    g_MoveWork.slitDepth = 3;
                } else {
                    moveWorkF(0xfc) = 0.0f;
                    moveWorkF(0x100) = 0.0f;
                    moveWorkF(0xf4) = 0.0f;
                    moveWorkF(0xf8) = 0.0f;
                    if (depth != 0) {
                        playSE("SE_MAR_Slit_Get_Out", 1.0f, 0.0f);
                    }
                    moveWorkI(0x104) = 0;
                    moveWorkF(0x134) = 0.0f;
                    moveWorkF(0x138) = 0.0f;
                    g_MoveWork.slitDepth = 0;
                }
            }
        }
        s32 curDepth = g_MoveWork.slitDepth;
        if (!forceInDone) {
            if (curDepth >= 0) {
                if (curDepth >= 1 && !backHit && fwdHit && curDepth != 4) {
                    g_MoveWork.slitDepth = 4;
                    curDepth = 4;
                }
                if (fwdHit) {
                    if (curDepth == -3) {
                        g_MoveWork.slitDepth = -4;
                        curDepth = -4;
                    } else if (curDepth == 3) {
                        g_MoveWork.slitDepth = 4;
                        curDepth = 4;
                    }
                } else if (backHit && curDepth == 3) {
                    g_MoveWork.slitDepth = 4;
                    curDepth = 4;
                }
            } else {
                if (backHit && curDepth != -4) {
                    g_MoveWork.slitDepth = -4;
                    curDepth = -4;
                } else if (backHit && curDepth == -3) {
                    g_MoveWork.slitDepth = -4;
                    curDepth = -4;
                }
            }
        }
        if (curDepth != 4 && curDepth != -4) {
            if (!forceInDone && curDepth == 0) {
                if (!fwdHit && backHit) {
                    if (allowIn) {
                        playSE("SE_MAR_Slit_Get_In", 1.0f, 0.0f);
                    }
                    g_MoveWork.slitDepth = 1;
                    curDepth = 1;
                } else if (fwdHit && !backHit) {
                    if (allowIn) {
                        playSE("SE_MAR_Slit_Get_In", 1.0f, 0.0f);
                    }
                    g_MoveWork.slitDepth = -1;
                    curDepth = -1;
                }
            }
            if (curDepth <= -1 && fwdHit && !backHit) {
                f32 v = std::fmin(std::fmax(1.0f - normFwd, 0.0f), 1.0f);
                g_MoveWork.slitDepth = v > moveWorkF(0x12c) ? -2 : -1;
            } else if (curDepth >= 1 && !fwdHit && backHit) {
                f32 v = std::fmin(std::fmax(1.0f - normBack, 0.0f), 1.0f);
                g_MoveWork.slitDepth = v > moveWorkF(0x12c) ? 2 : 1;
            }
        }
    } else {
        if (g_MoveWork.slitDepth != 0) {
            playSE("SE_MAR_Slit_Get_Out", 1.0f, 0.0f);
        }
        moveWorkF(0xf4) = 0.0f;
        moveWorkF(0xf8) = 0.0f;
        moveWorkF(0xfc) = 0.0f;
        moveWorkF(0x100) = 0.0f;
        moveWorkI(0x104) = 0;
        g_MoveWork.slitDepth = 0;
        moveWorkF(0x134) = 0.0f;
        moveWorkF(0x138) = 0.0f;
    }

    if (m_Pera->m_Type == chr::PERA_SLIT) {
        f32 halfHeight = m_HitHeight * 0.5f;
        CollisionSegment seg(m_Position + math::Vec3(0.0f, halfHeight, 0.0f), m_Position);
        CollisionResult result;
        bool hit;
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            std::unique_ptr<FaceHitList, FaceHitListDeleter> filter;
            hit = reinterpret_cast<CollisionWorld*>(tree.get())->checkSegmentScene(
                seg, &result, reinterpret_cast<const u64*>(&filter), nullptr, 0, 0x2000000);
        }
        moveWorkF(0x110) = hit ? (1.0f - result.m_Distance / halfHeight) : 0.0f;
    } else {
        moveWorkF(0x110) = 0.0f;
    }

    if (m_Pera->m_Type == chr::PERA_SLIT && g_MoveWork.silhouetteFade > 0.0f) {
        g_MoveWork.silhouetteFade +=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (-1000.0f / 60.0f);
    } else {
        g_MoveWork.silhouetteFade = 0.0f;
    }

    moveWorkF(0xd8) = 0.02f;
    moveWorkF(0xdc) = 1.0f;
    moveWorkF(0xe0) = 8.0f;
    moveWorkF(0xe4) = 250.0f;
    moveWorkF(0xe8) = 0.3f;
    moveWorkF(0xec) = 0.04f;
    moveWorkF(0xf0) = 0.3f;

    f32 maxDepth = std::fmin(std::fmax(std::fmax(moveWorkF(0xfc), moveWorkF(0x100)), moveWorkF(0x110)), 1.0f);
    f32 blendVal = 1.0f;
    if (maxDepth > 0.0f) {
        f32 dF = moveWorkF(0xf4);
        f32 dB = moveWorkF(0xf8);
        if (dF > 0.0f || dB > 0.0f) {
            if (moveWorkI(0x118) == 1) {
                moveWorkI(0x118) = 0;
                s32 sd = g_MoveWork.slitDepth;
                cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
                if ((sd >= 1 && dF > 0.0f) || (sd < 0 && dB > 0.0f) || sd == 4 || sd == -4) {
                    blend->m_Target = 0.0f;
                    blend->m_Step = -moveWorkF(0xe8) * moveWorkF(0xf0);
                } else {
                    blend->m_Target = 0.0f;
                    blend->m_Step = -moveWorkF(0xe8) * moveWorkF(0xec);
                }
            }
            if (g_MoveWork.silhouetteFade <= 0.0f) {
                g_MoveWork.silhouetteFade = moveWorkF(0xe4);
                moveWorkF(0x120) = ::intplGetValue(1, 0.0f, 1.0f, maxDepth, 0.95f);
            }
        } else if (dF != -2.0f && dB != -2.0f && (dF < 0.0f || dB < 0.0f)) {
            blendVal = ::intplGetValue(0, 1.0f, moveWorkF(0xd8), maxDepth, 1.0f);
            if (moveWorkI(0x118) == 0) {
                moveWorkI(0x118) = 1;
                cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
                blend->m_Target = moveWorkF(0xe8);
                blend->m_Step = moveWorkF(0xe8) * moveWorkF(0xec);
            }
        }
    }
    if (g_MoveWork.silhouetteFade > 0.0f) {
        blendVal *= ::intplGetValue(4, 1.0f, 1.0f, moveWorkF(0x120) * moveWorkF(0xe0),
                                    moveWorkF(0xe4) - g_MoveWork.silhouetteFade);
    } else if (moveWorkI(0x118) == 1 && g_MoveWork.slitDepth == 0) {
        moveWorkI(0x118) = 0;
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        blend->m_Target = 0.0f;
        blend->m_Step = -moveWorkF(0xe8) * moveWorkF(0xf0);
    }
    moveWorkF(0x124) = maxDepth;
    moveWorkF(0x128) = blendVal;

    bool ototoBlocked = (m_Pera->m_Type != chr::PERA_BACKGROUND && !m_Koopa2D) ? !isCountedFall() : false;
    if (State* state = m_StateManager->m_Current) {
        ototoBlocked |= (state->m_Id < STATE_STAY || state->m_Id > STATE_RUN);
    } else {
        ototoBlocked = true;
    }
    u64 mask = getCollisionMask() & 0xffdf6fff7fffffffull;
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
            CollisionSegment wallSeg(eye, eye + out);
            bool hitWall = g_CollisionScene->checkSegment(&wall, wallSeg, nullptr, mask);
            math::Vec4 wallColor = hitWall ? math::Vec4(1.0f, 0.0f, 0.0f, 1.0f)
                                           : math::Vec4(0.0f, 1.0f, 0.0f, 1.0f);
            if (hitWall) {
                if ((wall.m_Hit.m_Attribute & (1ULL << 44)) != 0) {
                    noEdge = true;
                }
                if ((wall.m_Hit.m_Attribute & (1ULL << 47)) != 0) {
                    ignore = true;
                }
            }
            if (g_MoveWork.collideSilhouette) {
                ignore = true;
            }
            wallColor = (noEdge || ignore)
                            ? (noEdge ? math::Vec4(0.0f, 0.0f, 1.0f, 1.0f) : math::Vec4(1.0f, 0.0f, 1.0f, 1.0f))
                            : wallColor;
            bool nearEnd = true;
            // FAKE: pragma keeps the two-iteration edge probe loop rolled as in main;
            // without it clang completely unrolls near/far (~+440 bytes).
#pragma clang loop unroll(disable)
            while (true) {
                math::Vec3 step = math::Vec3Static::Zero();
                // FAKE: select MoveWork byte offsets so clang folds the indexed [x27, x8] load.
                u32 frontOff = nearEnd ? offsetof(MoveWork, edgeFrontNear) : offsetof(MoveWork, edgeFrontFar);
                u32 sideOff = nearEnd ? offsetof(MoveWork, edgeSideNear) : offsetof(MoveWork, edgeSideFar);
                math::MoveDir(step, moveWorkF(probe == 0 ? frontOff : sideOff), angle);
                math::Vec3 start = eye + step;
                math::Vec3 end = start + math::Vec3(-0.0f, -100.0f, -0.0f);
                CollisionResult floor;
                CollisionSegment floorSeg(start, end);
                bool hitFloor = g_CollisionScene->checkSegment(&floor, floorSeg, nullptr, mask);
                f32 dropHeight = g_MoveWork.edgeDropHeight;
                bool dropTooFar = !hitFloor || (floorSeg.m_Start.get_y() - floor.m_Hit.m_Pos.get_y() > dropHeight);
                bool attrEdge = hitFloor && static_cast<s32>(floor.m_Hit.m_Attribute) < 0 && floor.m_Hit.m_Word28 == 99;
                bool edge = attrEdge || (dropTooFar && dropHeight > 0.0f);
                bool canEdge = !ignore & (noEdge | (!hitWall & edge));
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
                if (collision::dbg::g_DebugFlag.m_2d0) {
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
    f32 sx = (m_DisableMoveStickX | m_DisableMoveStickXSys) ? 0.0f : m_HitOffsetY;
    f32 sy = (m_DisableMoveStickY | m_DisableMoveStickYSys) ? 0.0f : -m_HitOffsetZ;
    f32 stickAngle = StickAngle(sx, sy);
    f32 rawStickSum = std::fabs(m_HitOffsetY) + std::fabs(m_HitOffsetZ);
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
    math::Vec3 dirVec1(stickAngle + camAngle, 0.0f, 0.0f);
    if (sx == 0.0f && sy == 0.0f) {
        dirVec1.set_x(m_Dir);
    }
    s32 edge1 = probeEdge(dirVec1, !(rawStickSum < 0.1f), true);
    f32 probeAngle1 = dirVec1.get_x();

    s32 edge2 = 0;
    if (!(m_MovePowerForPaperModeGame && m_Pera->m_Type == chr::PERA_SLIT)) {
        math::Vec3 mp = m_MovePower;
        if (mp.get_x() != 0.0f || mp.get_z() != 0.0f) {
            math::Vec3 dirVec2(StickAngle(mp.get_x(), mp.get_z()), 0.0f, 0.0f);
            edge2 = probeEdge(dirVec2, true, false);
            if (edge2 > 0) {
                angle2 = dirVec2.get_x();
            }
        }
    }
    if (collision::dbg::g_DebugFlag.m_2d0) {
        dbg::DrawManager::Style* style = dbg::g_DrawManager->m_Style.get();
        style->m_Width = 0.5f;
        style->m_Mode = 2;
        style->m_Enabled = true;
        style->m_Color = math::Vec4(0.0f, 1.0f, 1.0f, 1.0f);
        math::Vec3 lineDir(0.0f, 0.0f, 0.0f);
        math::MoveDir(lineDir, 2.0f, angle2);
    }

    s32 activeEdge1 = ototoBlocked ? 0 : edge1;
    bool nearEdge2 = (edge2 > 0) && !ototoBlocked;
    g_MoveWork.groundMoveLimit = nearEdge2 ? 0.0f : 1.0f;
    s32 edgeCount = (nearEdge2 | (activeEdge1 == 2)) ? (moveWorkI(0x230) + 1) : 0;
    moveWorkI(0x230) = edgeCount;
    f32 speedScale = 1.0f;
    if (activeEdge1 >= 1) {
        s32 c = moveWorkI(0x228) + 1;
        moveWorkI(0x228) = c;
        speedScale = std::fmax(1.0f - moveWorkF(0x21c) * static_cast<f32>(c), 0.0f);
    } else {
        moveWorkI(0x228) = 0;
    }
    g_MoveWork.groundSpeedScale = speedScale;

    bool stagger = false;
    if (edgeCount >= moveWorkI(0x220)) {
        g_MoveWork.groundSpeedScale = 1.0f;
        g_MoveWork.groundMoveLimit = 1.0f;
    } else if (edgeCount > moveWorkI(0x224) && m_Pera->m_Type != chr::PERA_ROLL) {
        changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        if (!m_DisablePartyAbility) {
            playSE("V_MAR_StaggerB", 1.0f, 0.0f);
            *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0x12f4) = probeAngle1;
            m_DisablePartyAbility = true;
        }
        stagger = true;
    }
    if (!stagger) {
        if (m_DisablePartyAbility) {
            State* cur = m_StateManager->m_Current;
            if (cur != nullptr && cur->m_Id == STATE_STAY) {
                changeAnime("静止", 0.0f, 0, false, false);
            }
        }
        m_DisablePartyAbility = false;
    }

    // Starman / Star effect update (0x14b8..0x17f4 + 0x20e4..0x210c).
    if (m_StarRequest) {
        m_StarTimer = 0;
        m_Star = true;
        m_StarRequest = false;
        endBlink();
        m_ModelLoads.m_Model->getCurrentObj()->m_DisplayType = 6;
        gfx::models::DefaultObj* starObj = m_ModelLoads.m_Model->getCurrentObj();
        gfx::StarEffectComponent* star =
            static_cast<gfx::StarEffectComponent*>(starObj->m_Components.lower_bound(0x1a)->second);
        star->m_Model->m_DisplayType = 6;
        star->m_IsPaused = false;
        star->m_IsOff = false;
        star->m_State = gfx::StarEffectComponent::STATE_RUN;
        star->m_Time = 0.0f;
        star->m_Duration = 0.5f;
        star->m_Cycles = 0.5f;
    }
    if (m_Star) {
        if (m_StarRequest) {
            m_StarTimer = 0;
            m_StarRequest = false;
        }
        if ((g_KeyLock & ~g_KeyLockRelease) == 0) {
            m_StarTimer +=
                static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate);
            gfx::models::DefaultObj* starObj = m_ModelLoads.m_Model->getCurrentObj();
            gfx::StarEffectComponent* star =
                static_cast<gfx::StarEffectComponent*>(starObj->m_Components.lower_bound(0x1a)->second);
            star->m_IsPaused = false;
            star->m_IsOff = false;
        } else {
            gfx::models::DefaultObj* starObj = m_ModelLoads.m_Model->getCurrentObj();
            gfx::StarEffectComponent* star =
                static_cast<gfx::StarEffectComponent*>(starObj->m_Components.lower_bound(0x1a)->second);
            star->m_IsPaused = true;
            star->m_IsOff = true;
        }
        if (m_StarTimer >= 720) {
            if (m_Star || m_StarRequest) {
                m_Star = false;
                m_StarRequest = false;
                m_StarTimer = 0;
                m_ModelLoads.m_Model->getCurrentObj()->m_DisplayType = 0;
            }
        }
        if (m_StarTimer >= 540) {
            gfx::models::DefaultObj* starObj = m_ModelLoads.m_Model->getCurrentObj();
            gfx::StarEffectComponent* star =
                static_cast<gfx::StarEffectComponent*>(starObj->m_Components.lower_bound(0x1a)->second);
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
            m_Flags->event &= ~EVENT_DAMAGE_PARAM;
            m_Flags->event &= ~EVENT_DAMAGE_PARAM_REQUEST;
        }
    } else if (!m_Star && !m_StarRequest && !m_Blink.enabled &&
               !m_StopWait->isStop() && !isEnableMenu() &&
               !IsWinOpening()) {
        u32 mat;
        if (m_SurfaceFound) {
            mat = m_SurfaceMaterial;
        } else if (isCheckToHitMapLower()) {
            mat = m_HitFootMaterials[1];
        } else {
            mat = m_HitFootMaterials[0];
        }
        if ((m_StatusFlags & 0x206) == 0 && mat == 0x29) {
            f32 knockDir = getCameraAngle() + (m_Direction.isLeft() ? 90.0f : 270.0f);
            damage(5, 4, 60, 1.0f, chr::ChrHandle(), nullptr, nullptr, false, false,
                   math::Vec3::Zero(), -1.0f, knockDir);
        }
        for (HitContact* contact : reinterpret_cast<HitShapeContacts*>(m_HitShape)->contacts) {
            if (contact->results == nullptr) {
                continue;
            }
            s32 place = reinterpret_cast<chr::HitShape::Contact*>(contact)->place;
            collision::result::ResultMeshHit* hit = static_cast<collision::result::ResultMeshHit*>(
                contact->results->Get(typeid(collision::result::ResultMeshHit)));
            if (hit != nullptr && (hit->flags & 0x80) != 0 && (place == 7 || place == 8)) {
                if (!(m_Flags->action & ACTION_NO_ACT) | isCheckToHitMapSide()) {
                    if (!(m_Flags->event & EVENT_PARTY_CHANGE)) {
                        startTogeFall();
                    }
                }
                break;
            }
        }
    }

    bool prevFixAnime = m_FixAnime;
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = true;
    }
    if (!m_Koopa2D || ((g_KeyLock & ~g_KeyLockRelease) & 0x10) == 0) {
        m_StateManager->update();
    }
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = false;
    }

    if (m_LockHammerDir) {
        *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0xf60) = m_Dir;
        f32 target = WrapAngle(m_HammerDir);
        f32 cur = WrapAngle(m_Dir);
        if (std::fabs(cur - target) >= 180.0f) {
            cur += cur < target ? 360.0f : -360.0f;
        }
        m_Dir = (cur - target) * 0.5f;
    }

    g_Manager->m_Param->updateBalloon();

    if (m_StopWait->request && !m_StopWait->stopped && !(m_Flags->action & 6) && (m_StopWait->flags & 3) == 3) {
        m_Position.set_x(m_SetPos.get_x());
        m_Position.set_z(m_SetPos.get_z());
    }

    if (m_StopWait->stopped) {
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
            *reinterpret_cast<f32*>(reinterpret_cast<u8*>(m_StopWait.get()) + 0x4c) +=
                sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        }
    }

    {
        f32 sx = (m_DisableMoveStickX | m_DisableMoveStickXSys) ? 0.0f : m_HitOffsetY;
        f32 sy = (m_DisableMoveStickY | m_DisableMoveStickYSys) ? 0.0f : -m_HitOffsetZ;
        auto* stickHistory =
            reinterpret_cast<std::deque<math::Vec3>*>(reinterpret_cast<u8*>(this) + 0x1258);
        stickHistory->push_back(math::Vec3(sx, 0.0f, sy));
        f32 dot = stickHistory->front().Dot(stickHistory->back());
        *reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x1288) = dot < 0.0f;
        while (stickHistory->size() > static_cast<u64>(collision::dbg::g_DebugFlag.m_MoveHistoryMax)) {
            stickHistory->pop_front();
        }
    }

    const char* mapName = pouch::g_PouchData->mapName.c_str();
    s32 isNotYuu01 = std::strcmp(mapName, "yuu_01");
    s32 isNotDou11 = std::strcmp(mapName, "dou_11");

    {
        chr::Chr* stand = m_StandMobj.get();
        chr::ChrHandle* prevStand = reinterpret_cast<chr::ChrHandle*>(reinterpret_cast<u8*>(this) + 0x1428);
        math::Vec3* vibPos0 = reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(this) + 0x1450);
        math::Vec3* vibPos1 = reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(this) + 0x1460);
        math::Vec3* vibBonePos = reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(this) + 0x1470);
        bool vibrate = false;
        if (stand == nullptr) {
            prevStand->reset();
            *vibPos0 = math::Vec3Static::Zero();
            *vibPos1 = math::Vec3Static::Zero();
            *vibBonePos = math::Vec3Static::Zero();
        } else if (prevStand->get() != stand) {
            prevStand->set(stand);
            *vibPos0 = math::Vec3(vsetq_lane_f32(0.0f, prevStand->get()->m_Position._v, 3));
            *vibPos1 = math::Vec3(vsetq_lane_f32(0.0f, prevStand->get()->m_Rot._v, 3));
            gfx::models::DefaultObj* obj = prevStand->get()->m_ModelLoads.m_Model->getCurrentObj();
            if (obj != nullptr) {
                gfx::lct::Manager* locs = obj->m_Locators;
                s32 boneIdx = gfx::lct::FindBoneIndex(locs->m_Skeleton, "Evt_Vibration");
                if (boneIdx >= 0) {
                    const nn::util::MatrixRowMajor4x3fType& mtx = locs->m_Skeleton->GetWorldMtxArray()[boneIdx];
                    *vibBonePos = math::Vec3(vsetq_lane_f32(0.0f, mtx._m.val[3], 3));
                }
            }
        } else {
            math::Vec3 curPos(vsetq_lane_f32(0.0f, stand->m_Position._v, 3));
            const math::Vec3& curRot = stand->m_Rot;
            f32 posDiff = (curPos - *vibPos0).Length();
            f32 rotDiff = (curRot - *vibPos1).Length();
            *vibPos0 = curPos;
            *vibPos1 = math::Vec3(vsetq_lane_f32(0.0f, prevStand->get()->m_Rot._v, 3));
            if (posDiff > 0.05f || rotDiff > 0.1f) {
                vibrate = true;
            } else {
                math::Vec3 prevBone = *vibBonePos;
                gfx::models::DefaultObj* obj = prevStand->get()->m_ModelLoads.m_Model->getCurrentObj();
                if (obj != nullptr) {
                    gfx::lct::Manager* locs = obj->m_Locators;
                    s32 boneIdx = gfx::lct::FindBoneIndex(locs->m_Skeleton, "Evt_Vibration");
                    if (boneIdx >= 0) {
                        math::Vec3 curBone(vsetq_lane_f32(
                            0.0f, locs->m_Skeleton->GetWorldMtxArray()[boneIdx]._m.val[3], 3));
                        *vibBonePos = curBone;
                        if ((curBone - prevBone).Length() > 0.05f) {
                            vibrate = true;
                        }
                    }
                }
            }
        }

        vibrate &= !(m_Ride != nullptr && m_Ride->chr.get() != nullptr);
        snd::Handle* vibSe = reinterpret_cast<snd::Handle*>(reinterpret_cast<u8*>(this) + 0x1418);
        bool vibPlaying = vibSe->isValid();
        if (vibrate) {
            if (!vibPlaying) {
                *vibSe = playSE("VIB_MOBJ_MoveStep", 1.0f, 0.0f);
            }
        } else if (vibPlaying) {
            // Helper gives the by-value Fade temporary scoped lifetime so it shares stack slots.
            stopVibrationSe(*vibSe);
            *vibSe = snd::Handle();
        }
        m_StandMobj.reset();
    }

    {
        snd::Handle* shipSe = reinterpret_cast<snd::Handle*>(reinterpret_cast<u8*>(this) + 0x1308);
        bool playShipLoop = false;
        if (m_Pera->m_Type == chr::PERA_SHIP && m_MoveSpeed > 0.0f && !m_StopShipModeLoopSound) {
            bool checkMove = m_StopWait->isStop() || m_StopWait->request;
            if (!checkMove || m_MoveVec.XZ_Length() >= 0.1f) {
                playShipLoop = true;
            }
        }
        if (playShipLoop) {
            if (!shipSe->isValid()) {
                *shipSe = playSE("SE_MAR_PaperShip_Move_lp", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
        } else if (shipSe->isValid()) {
            snd::HandlePtr* ptr = shipSe->GetPtr();
            snd::Voice* voice = ptr != nullptr ? reinterpret_cast<snd::Voice*>(reinterpret_cast<u8*>(ptr) - 0x890) : nullptr;
            voice->Stop(snd::Fade(snd::data::GetDefineData("SND_FADE_SHIPMODE_OUT")->value.f), false);
            *shipSe = snd::Handle();
        }
    }

    if (m_Pera->m_Type == chr::PERA_SHIP) {
        bool flipped = m_Direction.m_Pera != nullptr ? m_Direction.m_SideChanged : ((m_Direction.m_Flags & 0xf) != 0);
        if (flipped && ((g_KeyLock & ~g_KeyLockRelease) & 2) == 0) {
            playSE(m_MinigameMode ? "SE_EVT_yuu_Ship_Turn" : "SE_MAR_PaperShip_Turn",
                   isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
        }
    }

    bool inWater = (static_cast<s32>(m_HitFootFlag) < 0);
    bool isDrawn = (m_DrawFlags & chr::DRAW_FLAG_DRAWN) != 0;
    f32& lastShipY = *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0x131c);
    if (!inWater && isDrawn) {
        lastShipY = m_Position.get_y();
    }

    if (isNotYuu01 != 0) {
        bool moveCheck = m_MoveSpeed >= m_Style->m_WalkSpeed;
        if (m_StopWait->isStop() || m_StopWait->request) {
            if (m_MoveVec.XZ_Length() >= 0.1f && std::fabs(m_MoveVec.get_y()) < 0.1f) {
                moveCheck = true;
            }
        }
        u32 moveStatus = (m_StatusFlags & 1) & static_cast<u32>(moveCheck);
        if (m_Pera->m_Type == chr::PERA_SHIP && !isModeChange() && moveStatus != 0) {
            if (!m_ShipEffect.isValid() & !m_EraseEffectForPlaceShip) {
                m_ShipEffect = entryEffect("Eff_MAR_FLD_Boat_Wave", math::Vec3Static::Zero());
            }
        } else if (m_ShipEffect.isValid()) {
            if (m_MoveSpeed == 0.0f && m_StopWait->name == "PlaceShip_action") {
                eft::g_Manager->killEffect(m_ShipEffect.m_Effect);
                eft::Handle placed = entryEffectAtPos("Eff_MAR_FLD_Boat_Wave", math::Vec3::Zero());
                if (placed.isValid()) {
                    eft::g_Manager->fadeEffect(placed.m_Effect);
                }
            } else {
                eft::g_Manager->fadeEffect(m_ShipEffect.m_Effect);
            }
            m_ShipEffect = eft::Handle();
            m_ShipEffectShown = false;
        }
    } else {
        bool moving = m_MoveVec.XZ_Length() >= 0.1f;
        if (!m_StopWait->isStop()) {
            math::Vec3 mp = (m_MovePowerForPaperModeGame && m_Pera->m_Type == chr::PERA_SLIT)
                                ? math::Vec3(0.0f, 0.0f, 0.0f)
                                : m_MovePower;
            if (!(mp == math::Vec3Static::Zero())) {
                moving = true;
            }
        }
        s32 stickLv = getStateManager()->getStickLevel(hid::g_Manager->m_Sticks[0], hid::g_Manager->m_Sticks[1]);
        f32 moveDir = StickAngle(m_MoveVec.get_x(), m_MoveVec.get_z());
        bool reverse = false;
        if (stickLv != 0) {
            f32 stickA = WrapAngle(m_SystemCtrl->stickAngle);
            f32 moveA = WrapAngle(moveDir);
            f32 diff = std::fabs(moveA - stickA);
            if (diff >= 180.0f) {
                moveA += moveA < stickA ? 360.0f : -360.0f;
            }
            reverse = std::fabs(moveA - stickA) >= 60.0f;
        }
        if (((g_KeyLock & ~g_KeyLockRelease) & 0x10) == 0) {
            if (m_Pera->m_Type == chr::PERA_SHIP && !isModeChange() && moving) {
                if (reverse) {
                    if (!m_ShipEffectShown) {
                        if (m_ShipEffect.isValid()) {
                            eft::g_Manager->fadeEffect(m_ShipEffect.m_Effect);
                            m_ShipEffect = eft::Handle();
                        }
                        m_ShipEffect = entryEffect("Eff_MAR_FLD_Boat_Wave_Reverse", math::Vec3::Zero());
                        m_ShipEffectShown = true;
                    } else if (!m_ShipEffect.isValid()) {
                        m_ShipEffect = entryEffect("Eff_MAR_FLD_Boat_Wave_Reverse", math::Vec3::Zero());
                        m_ShipEffectShown = true;
                    }
                } else {
                    if (m_ShipEffectShown) {
                        if (m_ShipEffect.isValid()) {
                            eft::g_Manager->fadeEffect(m_ShipEffect.m_Effect);
                            m_ShipEffect = eft::Handle();
                        }
                        m_ShipEffect = entryEffect("Eff_MAR_FLD_Boat_Wave", math::Vec3::Zero());
                        m_ShipEffectShown = false;
                    } else if (!m_ShipEffect.isValid()) {
                        m_ShipEffect = entryEffect("Eff_MAR_FLD_Boat_Wave", math::Vec3::Zero());
                        m_ShipEffectShown = false;
                    }
                }
            } else if (m_ShipEffect.isValid()) {
                eft::g_Manager->fadeEffect(m_ShipEffect.m_Effect);
                m_ShipEffect = eft::Handle();
                m_ShipEffectShown = false;
            }
        }
    }

    {
        bool& inWaterSe = *reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x1318);
        bool inWaterDrawn = inWater && isDrawn;
        if (!inWaterSe && inWaterDrawn) {
            if (m_Pera->m_Type == chr::PERA_SHIP && ((g_KeyLock & ~g_KeyLockRelease) & 2) == 0 &&
                lastShipY != m_Position.get_y()) {
                playSE("SE_MAR_PaperShip_Water_In", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
            inWaterSe = true;
            lastShipY = m_Position.get_y();
        }
        if (inWaterSe && !inWaterDrawn) {
            if (m_Pera->m_Type == chr::PERA_SHIP && ((g_KeyLock & ~g_KeyLockRelease) & 2) == 0) {
                playSE("SE_MAR_PaperShip_Water_Out", isNotDou11 == 0 ? 0.7f : 1.0f, 0.0f);
            }
            inWaterSe = false;
        }
    }

    if (m_MovePowerForPaperModeGame && m_Pera->m_Type != chr::PERA_ROLL && m_MovePower.LengthSquared() != 0.0f) {
        chr::Wind* wind = getWind();
        if (!wind->m_Enabled) {
            wind->m_FadeMsec = 0.0f;
            wind->m_FadeTime = 0.0f;
            wind->m_State = chr::Wind::STATE_ON;
            wind->m_Enabled = true;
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
            wind->m_Phase = 0.0f;
            wind->m_FadeTime = 0.0f;
            wind->m_FadeMsec = 0.0f;
            wind->clearOffset();
        }
    }

    {
        State* st = m_StateManager->m_Current;
        if (st == nullptr || st->m_Id != STATE_YOSHI_FLYING) {
            f32& flyEnd = *reinterpret_cast<f32*>(reinterpret_cast<u8*>(this) + 0x1480);
            if (flyEnd > 0.0f) {
                flyEnd -= m_Owner->m_Clock->m_Frames;
            }
        }
    }
}

// 0x7100528984
void Player::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_Koopa2D && *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(&g_MoveWork) + 0x3c)) {
        updateKoopa2DHit();
    }
    m_DispOffsetPos = m_SystemCtrl->dispOffsetPos;
    Chr::updateHit();

    m_SystemCtrl->hammerHitModel.assign("");
    collision::object::ObjRoot* hitRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
    for (collision::hit::HitInfoUnit* info : hitRoot->m_HitInfos.m_Units) {
        if (info->m_State != collision::hit::HIT_STATE_LEAVE && info->m_Self != nullptr &&
            info->m_Self->m_Group == 0x20 && info->m_Other != nullptr && info->m_Other->m_Owner != nullptr) {
            m_SystemCtrl->hammerHitModel = info->m_Other->m_Owner->m_Name;
        }
    }

    bool prevFixAnime = m_FixAnime;
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = true;
    }
    if (!m_Koopa2D || ((g_KeyLock & ~g_KeyLockRelease) & 0x10) == 0) {
        m_StateManager->postCollision();
    }
    if (!prevFixAnime && m_DisableSysAnime) {
        m_FixAnime = false;
    }

    bool& partyFollowKeep = *reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x10a8);
    if (canAct()) {
        bool inPartyArea = false;
        math::Vec3 followPos = m_Position;
        math::Vec3 out(0.0f, 0.0f, 0.0f);
        for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
            col::BoundingShape* shape = entry.m_Shape;
            if (shape == nullptr || entry.m_Label != "Party") {
                continue;
            }
            if (shape->m_Type == col::BOUNDING_SHAPE_SPHERE) {
                const collision::shape::Sphere& sphere = shape->m_Sphere;
                math::Vec3 d = m_Position - sphere.center;
                if (d.LengthSquared() < sphere.radius * sphere.radius) {
                    d.Normalize();
                    followPos = sphere.center + d * sphere.radius;
                    inPartyArea = true;
                    break;
                }
            } else if (shape->m_Type == col::BOUNDING_SHAPE_BOX) {
                const collision::shape::OBB& box = shape->m_Box;
                math::Mtx43 rot = math::Mtx43::MakeTranspose(box.matrix);
                math::Vec3 local = rot.TransformNormal(m_Position - box.GetCenter());
                const math::Vec3& ext = box.extent;
                if (-ext.get_x() < local.get_x() && local.get_x() < ext.get_x() &&
                    -ext.get_y() < local.get_y() && local.get_y() < ext.get_y() &&
                    -ext.get_z() < local.get_z() && local.get_z() < ext.get_z()) {
                    math::Vec3 center(0.0f, 0.0f, 0.0f);
                    if (local.get_x() <= ext.get_x() && -ext.get_x() <= local.get_x() + center.get_x() &&
                        local.get_z() <= ext.get_z() && -ext.get_z() <= local.get_z() + center.get_z() &&
                        local.get_y() <= ext.get_y() && -ext.get_y() <= local.get_y() + center.get_y()) {
                        f32 dx = std::fmin(ext.get_x() - local.get_x(), local.get_x() + ext.get_x());
                        f32 dy = std::fmin(ext.get_y() - local.get_y(), local.get_y() + ext.get_y());
                        f32 dz = std::fmin(ext.get_z() - local.get_z(), local.get_z() + ext.get_z());
                        if (dx <= dy && dx <= dz) {
                            out = local;
                            out.set_x(local.get_x() > 0.0f ? ext.get_x() : -ext.get_x());
                        } else if (dy <= dx && dy <= dz) {
                            out = local;
                            out.set_y(local.get_y() > 0.0f ? ext.get_y() : -ext.get_y());
                        } else {
                            out = math::Vec3(local.get_x(), local.get_y(),
                                             local.get_z() > 0.0f ? ext.get_z() : -ext.get_z());
                        }
                    }
                    followPos = box.matrix.Transform(out);
                    inPartyArea = true;
                    break;
                }
            }
        }
        if (inPartyArea) {
            if (!partyFollowKeep) {
                m_FollowPos = followPos;
            }
            partyFollowKeep = true;
        } else {
            partyFollowKeep = false;
            m_FollowPos = m_Position;
        }
    }

    math::Vec3& floorOffset = *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(m_SystemCtrl.get()) + 0x1d0);
    if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
        floorOffset = math::Vec3(0.0f, 0.0f, 0.0f);
        if (m_HitObj != nullptr && m_HitObj->floors.count > 0) {
            f32 maxY = -std::numeric_limits<f32>::max();
            math::Vec3 sum(0.0f, 0.0f, 0.0f);
            s32 count = 0;
            for (u64 i = 0; i < m_HitObj->floors.count; i++) {
                const chr::MapContact& floor = m_HitObj->floors.data[i];
                if (floor.info.m_Mesh < -1) {
                    continue;
                }
                f32 y = floor.pos.get_y();
                if (maxY < y) {
                    maxY = y;
                    sum = math::Vec3(0.0f, 0.0f, 0.0f);
                    count = 0;
                }
                if (maxY == y) {
                    sum += floor.pos;
                    count++;
                }
            }
            if (count > 0) {
                math::Vec3 avg = sum * (1.0f / static_cast<f32>(count));
                floorOffset = avg - m_Position;
            }
        }
        if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(&g_CollisionParam) + 0xb4)) {
            floorOffset = math::Vec3(0.0f, 0.0f, 0.0f);
        }
    }

    bool allowPartyY = true;
    if ((m_Flags->event & 0x04000000u) != 0 && m_Party != nullptr) {
        allowPartyY = (m_Party->m_PartyMemberType != 2 && m_Party->m_PartyMemberType != 4);
    }

    math::Vec3 effPos = m_Position + floorOffset;
    if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
        m_SystemCtrl->setPosY = effPos.get_y();
    }
    if (g_MoveWork.waterRange > 0.0f) {
        m_SystemCtrl->setPosY = effPos.get_y();
    }
    if (m_Koopa2D) {
        f32 h = m_Style->m_HitOffsetY + m_Style->m_HitSize.get_y() * 2.0f;
        if (!col::FindHitShape("BB_Water", m_Position + math::Vec3(0.0f, h * g_MoveWork.koopaWaterCheckScale, 0.0f), 0.0f).empty() ||
            (m_Koopa2D && !col::FindHitShape("BB_Water", m_Position + math::Vec3(0.0f, h * 0.7f, 0.0f), 0.0f).empty())) {
            m_SystemCtrl->setPosY = effPos.get_y();
        }
    }

    if ((m_Flags->event & 0x200u) == 0) {
        math::Vec3 setNow = floorOffset + m_SetPos;
        math::Vec3 setPrev = floorOffset + m_SetPosPrev;
        math::Vec3 deltaEff = effPos - setNow;
        deltaEff.set_y(0.0f);
        f32 distXZ = deltaEff.Length();
        math::Vec3 deltaSet = setNow - setPrev;
        deltaSet.set_y(0.0f);
        f32 moveXZ = deltaSet.Length();
        f32 moveLimitXZ = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_MoveWork));
        f32& camOffsetXZ = *reinterpret_cast<f32*>(reinterpret_cast<u8*>(m_SystemCtrl.get()) + 0x1e0);
        if (distXZ > moveXZ) {
            camOffsetXZ += distXZ - moveXZ;
            if (camOffsetXZ > moveLimitXZ) {
                camOffsetXZ = moveLimitXZ;
            }
        } else {
            camOffsetXZ += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * -0.08f;
            camOffsetXZ = std::fmax(camOffsetXZ, 0.0f);
        }
        math::Vec3 diff = effPos - m_SystemCtrl->prevPos;
        diff.set_y(0.0f);
        f32 len = diff.Length();
        f32 limit = moveLimitXZ + camOffsetXZ;
        if (len - limit > 0.0f) {
            m_SystemCtrl->prevPos += diff * ((len - limit) / len);
        }
        bool& smooth = *reinterpret_cast<bool*>(reinterpret_cast<u8*>(m_SystemCtrl.get()) + 0x1c1);
        if (smooth) {
            f32 nextX = m_SystemCtrl->pos.get_x() + 0.2f * (m_SystemCtrl->prevPos - m_SystemCtrl->pos).get_x();
            m_SystemCtrl->pos.set_x(nextX);
            f32 nextZ = m_SystemCtrl->pos.get_z() + (m_SystemCtrl->prevPos.get_z() - m_SystemCtrl->pos.get_z()) * 0.2f;
            m_SystemCtrl->pos.set_z(nextZ);
        } else {
            m_SystemCtrl->pos.set_x(m_SystemCtrl->prevPos.get_x());
            m_SystemCtrl->pos.set_z(m_SystemCtrl->prevPos.get_z());
        }

        bool updateCenterXZ = (m_StatusFlags & chr::STATUS_GROUND) != 0 ||
                              m_SystemCtrl->riseSpeed > 0.0f ||
                              m_SystemCtrl->setPosY - 2.0f > effPos.get_y();
        const char* mapName = pouch::g_PouchData->mapName.c_str();
        if (updateCenterXZ || std::strcmp(mapName, "yuu_02") == 0) {
            math::Vec3 centerTarget = effPos;
            if ((m_StatusFlags & chr::STATUS_GROUND) != 0) {
                if (std::strcmp(mapName, "las_10") == 0) {
                    if (m_HitObj != nullptr && m_HitObj->floors.count > 0) {
                        f32 minY = std::numeric_limits<f32>::max();
                        for (u64 i = 0; i < m_HitObj->floors.count; i++) {
                            const chr::MapContact& floor = m_HitObj->floors.data[i];
                            if (floor.info.m_Mesh >= -1 && floor.pos.get_y() < minY) {
                                minY = floor.pos.get_y();
                                centerTarget = floor.pos;
                            }
                        }
                    }
                } else if (std::strcmp(mapName, "gor_00") == 0) {
                    if (m_HitObj != nullptr && m_HitObj->floors.count > 0) {
                        for (u64 i = 0; i < m_HitObj->floors.count; i++) {
                            const chr::MapContact& floor = m_HitObj->floors.data[i];
                            if (floor.info.m_Mesh >= -1) {
                                centerTarget = floor.pos;
                                break;
                            }
                        }
                    }
                } else {
                    (void)fld::g_Manager->m_PlayerManager->find("mario");
                    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
                    for (collision::hit::RelayPoint* point = table.m_Lists[7]; point != nullptr;
                         point = point->m_Next) {
                        if (point->m_Info->m_Group == 7 && (point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                            if (point->m_Info->m_State != collision::hit::HIT_STATE_LEAVE) {
                                if (const collision::result::ResultMeshHit* mesh =
                                        point->m_Info->GetResult<collision::result::ResultMeshHit>()) {
                                    if (mesh->pos.get_x() != 0.0f || mesh->pos.get_y() != 0.0f ||
                                        mesh->pos.get_z() != 0.0f) {
                                        centerTarget = mesh->pos;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            m_SystemCtrl->centerPos.set_x(centerTarget.get_x());
            m_SystemCtrl->centerPos.set_z(centerTarget.get_z());
        }

        if ((m_Flags->outside & 0x20u) == 0) {
            bool updateY = allowPartyY && ((m_StatusFlags & chr::STATUS_GROUND) != 0 || m_SystemCtrl->stopHold);
            if ((m_StatusFlags & chr::STATUS_GROUND) == 0 && m_SystemCtrl->riseSpeed <= 0.0f &&
                m_SystemCtrl->setPosY - 2.0f > effPos.get_y()) {
                updateY = true;
            }
            if (g_MoveWork.waterRange > 0.0f) {
                updateY = true;
            }
            if (m_Koopa2D) {
                f32 h = m_Style->m_HitOffsetY + m_Style->m_HitSize.get_y() * 2.0f;
                if (!col::FindHitShape("BB_Water", m_Position + math::Vec3(0.0f, h * g_MoveWork.koopaWaterCheckScale, 0.0f), 0.0f).empty() ||
                    (m_Koopa2D && !col::FindHitShape("BB_Water", m_Position + math::Vec3(0.0f, h * 0.7f, 0.0f), 0.0f).empty())) {
                    updateY = true;
                }
            }
            if (updateY) {
                m_SystemCtrl->prevPos.set_y(effPos.get_y());
                f32 curY = m_SystemCtrl->pos.get_y();
                f32 nextY = curY + (m_SystemCtrl->prevPos.get_y() - curY) * 0.2f;
                m_SystemCtrl->pos.set_y(curY == nextY ? m_SystemCtrl->prevPos.get_y() : nextY);
                m_SystemCtrl->centerPos.set_y(m_SystemCtrl->prevPos.get_y());
            }
        }
    }

    if (!m_InDamageEvent && !isRunning(m_DamageEvent) && !isRunning(m_SystemCtrlEvent) &&
        m_SystemCtrl->type != SYSTEM_CTRL_DAMAGE) {
        std::string noRecoverPosName;
        for (const col::Manager::Entry& entry : col::g_Manager->m_Entries) {
            col::BoundingShape* shape = entry.m_Shape;
            if (shape == nullptr || shape->m_Name.find("BB_NoRecover") == std::string::npos) {
                continue;
            }
            if (shape->m_Type == col::BOUNDING_SHAPE_SPHERE) {
                const collision::shape::Sphere& sphere = shape->m_Sphere;
                if ((m_Position - sphere.center).LengthSquared() < sphere.radius * sphere.radius) {
                    noRecoverPosName = entry.m_Label;
                    break;
                }
            } else if (shape->m_Type == col::BOUNDING_SHAPE_BOX) {
                const collision::shape::OBB& box = shape->m_Box;
                math::Mtx43 rot = math::Mtx43::MakeTranspose(box.matrix);
                math::Vec3 local = rot.TransformNormal(m_Position - box.GetCenter());
                const math::Vec3& ext = box.extent;
                if (-ext.get_x() < local.get_x() && local.get_x() < ext.get_x() &&
                    -ext.get_y() < local.get_y() && local.get_y() < ext.get_y() &&
                    -ext.get_z() < local.get_z() && local.get_z() < ext.get_z()) {
                    noRecoverPosName = entry.m_Label;
                    break;
                }
            }
        }
        if (!noRecoverPosName.empty()) {
            m_RecoverPos = fld::g_Manager->m_ColManager->getBoundingShapePos(noRecoverPosName);
        } else if (col::FindHitShape("BB_NoRecover", m_Position, 0.0f).empty() && isOnGround()) {
            math::Vec3 ground(0.0f, 0.0f, 0.0f);
            if (!IsBadRecoverPos(m_Position, &ground) &&
                !IsBadRecoverPos(m_Position + math::Vec3(-0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(m_Position + math::Vec3(0.5f, 0.0f, 0.0f), nullptr) &&
                !IsBadRecoverPos(m_Position + math::Vec3(0.0f, 0.0f, -0.5f), nullptr) &&
                !IsBadRecoverPos(m_Position + math::Vec3(0.0f, 0.0f, 0.5f), nullptr)) {
                m_RecoverPos = m_Position;
            }
        }
    }

    bool running = m_StateManager->m_Current != nullptr && m_StateManager->m_Current->m_Id == STATE_RUN;
    if (m_RunHistory.size() > 15) {
        m_RunHistory.pop_front();
    }
    m_RunHistory.push_back(running);
    if (m_PosHistory.size() > 15) {
        m_PosHistory.pop_front();
    }
    m_PosHistory.push_back(m_Position);

    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    renderer->m_PlayerPosition = m_Position;
    if (renderer->m_LightCastShadowMode == 1) {
        *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(renderer) + 0x30) = renderer->m_PlayerPosition;
        renderer->m_LightCastShadowMode = 2;
    }
    g_Wld->m_GfxObj->m_DistortionFilter->m_Center = *reinterpret_cast<const nn::util::Vector3fType*>(&m_Position);
    if (renderer->m_ProbeFollowMode == 0) {
        renderer->m_ProbeFollowPosition = nn::util::Vector3f::ConstantZero;
    } else if (renderer->m_ProbeFollowMode == 2) {
        renderer->m_ProbeFollowPosition = *reinterpret_cast<const nn::util::Vector3fType*>(&m_Position);
    }

    {
        CollisionResult result;
        CollisionSegment segment(m_Position + math::Vec3(0.0f, 1.0f, 0.0f),
                                 m_Position + math::Vec3(0.0f, -20.0f, 0.0f));
        g_CollisionScene->checkSegment(&result, segment, nullptr, getCollisionMask());
    }

    if ((m_StatusFlags & chr::STATUS_GROUND) != 0 && isOnGround()) {
        nn::util::Float3 pos = {m_Position.get_x(), m_Position.get_y(), m_Position.get_z()};
        f32 radius = gfx::g_Manager->m_GobjManager->m_MapParams[0];
        if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(pos, radius, 1);
        }
    }

    if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x13a8)) {
        static_cast<void>(math::Mtx43::Identity());
        math::Vec3 recoverPos = getRecoverPos();
        static_cast<void>(recoverPos);
        static_cast<void>(math::Mtx43::Identity());
    }
    if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(this) + 0x13a9)) {
        f32 worldAngle = Player::getFaceAngle() + m_ModelLoads.m_Model->getCameraAngle();
        f32 rad = nn::util::DegreeToRadian(worldAngle);
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        static_cast<void>(s);
        static_cast<void>(c);
        dbg::g_DrawManager->m_Style->m_Color = reinterpret_cast<const math::Vec4&>(nn::util::Color4f::ConstantBlue);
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

    if (m_Pera->m_Type == chr::PERA_BACKGROUND || m_Koopa2D) {
        m_Position.set_z(*reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(this) + 0x1300));
    }

    if (isOnGround() && getFootMaterial() == 12) {
        State* state = m_StateManager->m_Current;
        s32 pera = m_Pera->m_Type;
        bool stateOk = true;
        if (state != nullptr) {
            s32 id = state->m_Id;
            if (id == STATE_PLANE_MODE || (static_cast<u32>(pera - 3) < 3) ||
                (static_cast<u32>(id - STATE_JABARA_GRAB) < 7) || id == STATE_STYLE_CHANGE ||
                (id == STATE_STOP && m_StateManager->m_Prev != nullptr &&
                 m_StateManager->m_Prev->m_Id == STATE_JABARA_GRAB)) {
                stateOk = false;
            }
        } else if (static_cast<u32>(pera - 3) < 3) {
            stateOk = false;
        }
        if (stateOk && !m_Koopa2D && m_MoveSpeed > 0.0f) {
            m_Footprints->m_Type =
                std::string_view(m_Style->m_Name) == "MarioYoshiRide" ? 6 : 0;
            m_Footprints->updateHit(m_Position, m_Dir, m_MoveSpeed);
        }
    }

    m_PartyNoFollowArea = false;
    m_PartyForceRecoverArea = false;
    m_PartyNoFollowWarpPos = m_Position;
    m_PartyForceRecoverWarpPos = m_Position;
    if (m_Party != nullptr) {
        static const char* const s_NoFollowBigNames[16] = {
            "BB_NoFollowPartyBig1",  "BB_NoFollowPartyBig2",  "BB_NoFollowPartyBig3",  "BB_NoFollowPartyBig4",
            "BB_NoFollowPartyBig5",  "BB_NoFollowPartyBig6",  "BB_NoFollowPartyBig7",  "BB_NoFollowPartyBig8",
            "BB_NoFollowPartyBig9",  "BB_NoFollowPartyBig10", "BB_NoFollowPartyBig11", "BB_NoFollowPartyBig12",
            "BB_NoFollowPartyBig13", "BB_NoFollowPartyBig14", "BB_NoFollowPartyBig15", "BB_NoFollowPartyBig16",
        };
        static const char* const s_NoFollowBigPosNames[16] = {
            "BB_NoFollowPartyBig_Pos1",  "BB_NoFollowPartyBig_Pos2",  "BB_NoFollowPartyBig_Pos3",
            "BB_NoFollowPartyBig_Pos4",  "BB_NoFollowPartyBig_Pos5",  "BB_NoFollowPartyBig_Pos6",
            "BB_NoFollowPartyBig_Pos7",  "BB_NoFollowPartyBig_Pos8",  "BB_NoFollowPartyBig_Pos9",
            "BB_NoFollowPartyBig_Pos10", "BB_NoFollowPartyBig_Pos11", "BB_NoFollowPartyBig_Pos12",
            "BB_NoFollowPartyBig_Pos13", "BB_NoFollowPartyBig_Pos14", "BB_NoFollowPartyBig_Pos15",
            "BB_NoFollowPartyBig_Pos16",
        };
        static const char* const s_NoFollowNames[16] = {
            "BB_NoFollowParty1",  "BB_NoFollowParty2",  "BB_NoFollowParty3",  "BB_NoFollowParty4",
            "BB_NoFollowParty5",  "BB_NoFollowParty6",  "BB_NoFollowParty7",  "BB_NoFollowParty8",
            "BB_NoFollowParty9",  "BB_NoFollowParty10", "BB_NoFollowParty11", "BB_NoFollowParty12",
            "BB_NoFollowParty13", "BB_NoFollowParty14", "BB_NoFollowParty15", "BB_NoFollowParty16",
        };
        static const char* const s_NoFollowPosNames[16] = {
            "BB_NoFollowParty_Pos1",  "BB_NoFollowParty_Pos2",  "BB_NoFollowParty_Pos3",  "BB_NoFollowParty_Pos4",
            "BB_NoFollowParty_Pos5",  "BB_NoFollowParty_Pos6",  "BB_NoFollowParty_Pos7",  "BB_NoFollowParty_Pos8",
            "BB_NoFollowParty_Pos9",  "BB_NoFollowParty_Pos10", "BB_NoFollowParty_Pos11", "BB_NoFollowParty_Pos12",
            "BB_NoFollowParty_Pos13", "BB_NoFollowParty_Pos14", "BB_NoFollowParty_Pos15", "BB_NoFollowParty_Pos16",
        };
        static const char* const s_ForceRecoverPosNames[4] = {
            "BB_ForceRecoverPosParty_Pos1", "BB_ForceRecoverPosParty_Pos2",
            "BB_ForceRecoverPosParty_Pos3", "BB_ForceRecoverPosParty_Pos4",
        };
        bool& checked = *reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x10c0);
        bool* hasBig = reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x10c1);
        bool* hasSmall = reinterpret_cast<bool*>(reinterpret_cast<u8*>(this) + 0x10d1);
        if (!checked) {
            checked = true;
            for (s32 i = 0; i < 16; i++) {
                hasBig[i] = fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowBigNames[i]);
                hasSmall[i] = fld::g_Manager->m_ColManager->isExistBoundingShape(s_NoFollowNames[i]);
            }
        }
        if (m_Party->m_PartyMemberType == 5) {
            for (s32 i = 0; i < 16; i++) {
                if (hasBig[i] &&
                    !col::FindHitShape(s_NoFollowBigNames[i], m_Position, 0.0f).empty()) {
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
                if (hasSmall[i] &&
                    !col::FindHitShape(s_NoFollowNames[i], m_Position, 0.0f).empty()) {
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
            if (!col::FindHitShape("BB_ForceRecoverPosParty1", m_Position, 0.0f).empty()) {
                hitIdx = 0;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty2", m_Position, 0.0f).empty()) {
                hitIdx = 1;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty3", m_Position, 0.0f).empty()) {
                hitIdx = 2;
            } else if (!col::FindHitShape("BB_ForceRecoverPosParty4", m_Position, 0.0f).empty()) {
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

// A point of Bowser's head in a 2D stage, from where he was (x by his facing): a segment from it
// up by the frame's rise finds the map objects he butts. Kind 1 tests only while he jumps.
struct Koopa2DHeadProbe {
    math::Vec3 offset;
    s32 kind;
};

// A sphere of Bowser's body in a 2D stage (centre from where he was, x by his facing) that finds
// the map objects he touches. Kind 1 is off while he is on the ground, 2 while he jumps, 3 while
// he jumps or falls; kind 0 always tests.
struct Koopa2DBodyProbe {
    math::Vec3 offset;
    f32 radius;
    s32 kind;
};

// Whether a body probe of `kind` is off with Bowser's status flags.
static inline bool IsKoopa2DBodyProbeOff(s32 kind, const Player* player) {
    bool off = false;
    if (kind == 1) {
        off = (player->m_StatusFlags & 2) == 0;
    } else if (kind == 2) {
        off = (player->m_StatusFlags & 2) != 0;
    } else if (kind == 3) {
        off = (player->m_StatusFlags & 6) != 0;
    }
    return off;
}

// Whether the object is switched on (a reference, so both flags are read: `cmp`/`ccmp` in main).
static inline bool IsKoopa2DOwnerOn(const collision::object::ObjRoot& owner) {
    return owner.m_Enabled && owner.m_Active;
}

// Whether the shape is switched on, with its owner.
static inline bool IsKoopa2DShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsKoopa2DOwnerOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

// The map objects that are set up and not being removed.
__attribute__((always_inline)) static inline void AddMobjs(std::list<mobj::Mobj*>& list) {
    for (chr::Chr& chr : fld::g_Manager->m_MobjManager->m_ChrList) {
        if (chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady) {
            // chr::DynamicCast<mobj::Mobj>, inline as in main.
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = mobj::Mobj::GetStaticType();
            mobj::Mobj* found = static_cast<mobj::Mobj*>(&chr);
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
                if (type == nullptr) {
                    found = nullptr;
                }
            }
            list.push_back(found);
        }
    }
}

// The map objects that are set up and not being removed.
__attribute__((always_inline)) static inline std::list<mobj::Mobj*> GetMobjList() {
    std::list<mobj::Mobj*> list;
    for (chr::Chr& chr : fld::g_Manager->m_MobjManager->m_ChrList) {
        if (chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady) {
            // chr::DynamicCast<mobj::Mobj>, inline as in main.
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = mobj::Mobj::GetStaticType();
            mobj::Mobj* found = static_cast<mobj::Mobj*>(&chr);
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
                if (type == nullptr) {
                    found = nullptr;
                }
            }
            list.push_back(found);
        }
    }
    return list;
}

// The head probes: the map objects whose name is that of the part a segment hits from below
// (and not from above), in up to the frame's steps; a hit (but at level 3) ends the jump as a
// fall. Each object hit gets draw flag bit 31.
template <s32 N>
__attribute__((always_inline)) static inline void HitKoopa2DHead(Player* player, const Koopa2DHeadProbe (&probes)[N],
                                                                 f32 rise, f32 dir, std::vector<mobj::Mobj*>& hits) {
    s32 steps = static_cast<s32>(std::ceil(player->m_Owner->m_Clock->m_Frames));
    for (s32 i = 0; i < steps; i++) {
        bool hit = false;
        math::Vec3 up(0.0f, rise * ((i + 1.0f) / static_cast<f32>(steps)), 0.0f);
        math::Vec3 from = player->m_SetPos;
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
            u64 mask = player->getCollisionMask() | 0x200000;
            g_CollisionScene->checkSegment(&up, upSegment, nullptr, mask);
            g_CollisionScene->checkSegment(&down, downSegment, nullptr, mask);
            if (kind != 1 || (status & 2) != 0) {
                const char* name = static_cast<const char*>(up.m_Object);
                if (name != nullptr && down.m_Object == nullptr) {
                    std::string_view part(name);
                    std::list<mobj::Mobj*> chrs;
                    AddMobjs(chrs);
                    for (mobj::Mobj* chr : chrs) {
                        if (std::string_view(chr->m_Name) == part) {
                            hits.push_back(chr);
                            if (player->getKoopa2DLevel() != 3) {
                                hit = true;
                            }
                        }
                    }
                    if (hit) {
                        player->m_Jump.step = 0.0f;
                        std::memcpy(player->m_Jump.params, player->m_Jump.data->fallParams, sizeof(player->m_Jump.params));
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
        chr->m_DrawFlags |= 0x80000000;
    }
    hits.clear();
}

// The map objects whose "." shape the sphere `probe` touches.
__attribute__((always_inline)) static inline void HitKoopa2DSphere(const collision::hit::ShapeObj& probe, bool off,
                                                                   std::vector<mobj::Mobj*>& hits) {
    std::list<mobj::Mobj*> chrs = GetMobjList();
    for (mobj::Mobj* chr : chrs) {
        collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape);
        if (root == nullptr) {
            continue;
        }
        collision::hit::ShapeObj* body = root->FindShape(".");
        if (!off && IsKoopa2DShapeOn(body) &&
            collision::hit::HitShapeObj(probe, *body, math::Mtx43(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f), root->m_Matrix, nullptr)) {
            hits.push_back(chr);
        }
    }
}

// One level's probes: the head's, then the body's; each object the body touches gets draw flag
// bit 30.
template <s32 N, s32 M>
__attribute__((always_inline)) static inline void HitKoopa2DLevel(Player* player, const Koopa2DHeadProbe (&head)[N],
                                                                  const Koopa2DBodyProbe (&probes)[M],
                                                                  const math::Vec3& from, f32 rise, f32 dir,
                                                                  std::vector<mobj::Mobj*>& hits) {
    HitKoopa2DHead(player, head, rise, dir, hits);
    for (const Koopa2DBodyProbe& probe : probes) {
        bool off = IsKoopa2DBodyProbeOff(probe.kind, player);
        collision::hit::ShapeObj sphere;
        collision::shape::Sphere& shape = sphere.SetShape<collision::shape::Sphere>();
        math::Vec3 offset = probe.offset;
        offset.set_x(dir * offset.get_x());
        sphere.m_Group = 1;
        sphere.m_CollideMask = 0x8d5a;
        sphere.m_HitIndices[2] = 0;
        shape.center._v = (from + offset)._v;
        shape.radius = probe.radius;
        HitKoopa2DSphere(sphere, off, hits);
    }
    for (mobj::Mobj* chr : hits) {
        chr->m_DrawFlags |= 0x40000000;
    }
}

// Bowser's hits on the map objects of his 2D stages, by his level: the blocks his head butts
// (draw flag bit 31; the jump turns into a fall) and those his body touches (bit 30).
// 0x710052af00
void Player::updateKoopa2DHit() {
    f32 moved = m_Position.get_y() - m_SetPos.get_y();
    u32 status = m_StatusFlags;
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
    s32 level = getKoopa2DLevel();
    f32 rise;
    if ((status & 2) == 0) {
        rise = level == 0 ? 0.2f : (level == 3 ? 3.5f : 0.0f);
    } else {
        rise = moved;
        if (level == 0 && IsKoopaInWater(this)) {
            rise = 1.0f;
        }
        rise += 0.5f;
    }

    std::vector<mobj::Mobj*> hits;
    switch (getKoopa2DLevel()) {
    case 0: {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        math::Vec3 from = m_SetPos;
        f32 dir = m_Direction.isLeft() ? -1.0f : 1.0f;
        HitKoopa2DHead(this, head0, rise, dir, hits);
        {
            collision::hit::ShapeObj sphere;
            collision::shape::Sphere& shape = sphere.SetShape<collision::shape::Sphere>();
            sphere.m_Group = 1;
            sphere.m_CollideMask = 0x8d5a;
            sphere.m_HitIndices[2] = 0;
            shape.center._v = (from + math::Vec3(dir, 1.5f, 0.0f))._v;
            shape.radius = 0.6f;
            HitKoopa2DSphere(sphere, false, hits);
        }
        for (mobj::Mobj* chr : hits) {
            chr->m_DrawFlags |= 0x40000000;
        }
        break;
    }
    case 1: {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        math::Vec3 from = m_SetPos;
        f32 dir = m_Direction.isLeft() ? -1.0f : 1.0f;
        HitKoopa2DLevel(this, head1, body1, from, rise, dir, hits);
        break;
    }
    case 2: {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        math::Vec3 from = m_SetPos;
        f32 dir = m_Direction.isLeft() ? -1.0f : 1.0f;
        HitKoopa2DLevel(this, head2, body2, from, rise, dir, hits);
        break;
    }
    case 3: {
        dbg::g_DrawManager->m_Style->m_Enabled = false;
        math::Vec3 from = m_SetPos;
        f32 dir = m_Direction.isLeft() ? -1.0f : 1.0f;
        HitKoopa2DLevel(this, head3, body3, from, rise, dir, hits);
        break;
    }
    default:
        break;
    }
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
    static const math::Vec3 s_Offset = math::Vec3Static::Zero();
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
        if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return;
        }
    }
    StopWait* stop = m_StopWait.get();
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

// The scale the background takes the player back from.
static inline const math::Vec3& PlainScale() {
    static const math::Vec3 s_Scale(nn::util::Vector3f::ConstantOne);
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
        if (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) {
            m_Direction.setPeraType(2);
        } else {
            m_Direction.setPeraType(1);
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
        pouch::g_PouchData->entryMode = 0;
        break;
    }
    case 1:
        *m_Style = *FindPlayerData("DuctMario");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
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
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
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
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        pouch::g_PouchData->entryMode = 4;
        break;
    case 7:
        *m_Style = *FindPlayerData("MarioBarrelLift");
        break;
    case 8:
        *m_Style = *FindPlayerData("DotMario");
        m_Jump.data = FindJumpData(m_Style->m_JumpDataName);
        m_Direction.setPeraType(0xb);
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
    if (player->m_ModelLoads.m_MotionSource != nullptr && std::strcmp(player->m_ModelLoads.m_MotionName.c_str(), "通常") != 0) {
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
    chr::ModelCtrl& loads = player->m_ModelLoads;
    if (player->m_ModelLoads.m_ModelKind == 1 && loads.hasBackModel()) {
        player->m_Direction.setPeraType(2);
    } else {
        player->m_Direction.setPeraType(1);
    }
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
    // The music, ambience and effects come back to full volume.
    f32 fade = snd::data::GetDefineData("SND_FADE_TALKING")->value.f;
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkField;
    silent.SetTargets(1.0f);
    silent.Start(fade);
    request = false;
    restarting = true;
    if (player != nullptr) {
        player->m_SystemCtrl->type = SYSTEM_CTRL_NONE;
    }
    if (!nextNoWaitAccess) {
        Manager* manager = g_Manager;
        f32 shellTime = g_MoveWork.shellTime;
        manager->m_Param->m_ShellTime = shellTime;
    }
    nextNoWaitAccess = false;
    return true;
}

}  // namespace player
}  // namespace fld
}  // namespace wld

// The table the field's octant arctangent scales by (0x7100d18094).
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

namespace wld {
namespace fld {
namespace player {

static inline s32 StickRoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

// The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field
// uses (inline wherever the stick is read; wld::base has the same).
static inline f32 StickAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        angle *= g_AtanOctantTable[StickRoundToInt(angle + angle)];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    angle *= g_AtanOctantTable[StickRoundToInt(angle + angle)];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

// `angle` brought into [0, 360).
static inline f32 WrapAngle(f32 angle) {
    return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

// 0x710053ccc0
s32 PlayerStateManager::getStickLevel(f32 x, f32 y) {
    const StickParam* param = m_Player->m_StickParam.get();
    f32 length = math::Vec3(x, 0.0f, y).Length();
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

static inline __attribute__((always_inline)) f32 UpdateStickSpin(StickSpin& spin, f32 x, f32 y) {
    if (std::sqrt(x * x + y * y) > 0.5f) {
        f32 now = StickAngle(x, y);
        if (!spin.active) {
            spin.angle = now;
            spin.active = true;
        } else {
            spin.frames += 1.0f;
            f32 prev = WrapAngle(spin.angle);
            f32 cur = WrapAngle(now);
            if (std::fabs(cur - prev) >= 180.0f) {
                if (cur < prev) {
                    cur += 360.0f;
                } else {
                    cur -= 360.0f;
                }
            }
            if (std::fabs(cur - prev) > 30.0f) {
                spin.angle = now;
                spin.turned += std::fabs(cur - prev);
            } else {
                if (spin.frames > 5.0f) {
                    spin.done = true;
                }
                return spin.turned / 360.0f;
            }
        }
    } else {
        spin.active = false;
    }
    spin.done = false;
    spin.frames = 0.0f;
    return spin.turned / 360.0f;
}

// 0x710053e274
f32 StickSpin::update(f32 x, f32 y) {
    return UpdateStickSpin(*this, x, y);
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
        UpdateStickSpin(m_StickSpin, m_Player->m_HitOffsetY, m_Player->m_HitOffsetZ);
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
        if (!dir.Normalize()) {
            dir = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        f32 add = keep * length;
        f32 rest = whole - m_SlideVec.Length();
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
        bool swim = !col::FindHitShape("BB_Water", pos, 0.0f).empty();
        if (!swim && player->m_Koopa2D) {
            height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
            pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
            swim = !col::FindHitShape("BB_Water", pos, 0.0f).empty();
        }
        if (swim) {
            setSwimJumpData(true);
        }
    }
    player = m_Player;
    if (m_Player->isMoonGravity()) {
        if (player->m_Jump.data == FindJumpData("mario")) {
            player = m_Player;
            player->m_Jump.data = FindJumpData("mario_moon");
            player->m_JumpDataOnce = true;
        }
        if (m_Player->m_Jump.data == FindJumpData("mario_rollmode")) {
            player = m_Player;
            player->m_Jump.data = FindJumpData("mario_moon_rollmode");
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
    f32 angle = player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 s = std::sin(angle);
    f32 c = std::cos(angle);
    if (front) {
        return math::Vec3(c * 0.0f - s * length, 0.0f, s * 0.0f + c * length);
    }
    return math::Vec3(c * length - s * 0.0f, 0.0f, s * length + c * 0.0f);
}

// 0x71005400ec
bool PlayerStateManager::canEndSlitMode() {
    Player* player = m_Player;
    if (player->m_Pera->m_Type != chr::PERA_SLIT) {
        return false;
    }
    // Walls on both sides along the camera, or on both sides across it, keep the slit mode.
    math::Vec3 center = player->m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
    f32 sideAngle = player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sideSin = std::sin(sideAngle);
    f32 sideCos = std::cos(sideAngle);
    math::Vec3 side(0.0f, 0.0f, 0.0f);
    side.set_x(sideCos * 1.2f - sideSin * 0.0f);
    side.set_z(sideSin * 1.2f + sideCos * 0.0f);
    f32 frontAngle = m_Player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 frontSin = std::sin(frontAngle);
    f32 frontCos = std::cos(frontAngle);
    math::Vec3 front(0.0f, 0.0f, 0.0f);
    front.set_x(frontCos * 0.0f - frontSin * 1.2f);
    front.set_z(frontSin * 0.0f + frontCos * 1.2f);
    u64 mask = m_Player->getCollisionMask() & ~0x000c000000000300ull;
    CollisionResult resRight;
    CollisionResult resLeft;
    CollisionResult resAhead;
    CollisionResult resBehind;
    CollisionSegment segRight(center, center + side);
    CollisionSegment segLeft(center, center - side);
    CollisionSegment segAhead(center, center + front);
    CollisionSegment segBehind(center, center - front);
    bool right = g_CollisionScene->checkSegment(&resRight, segRight, nullptr, mask);
    bool left = g_CollisionScene->checkSegment(&resLeft, segLeft, nullptr, mask);
    bool ahead = g_CollisionScene->checkSegment(&resAhead, segAhead, nullptr, mask);
    bool behind = g_CollisionScene->checkSegment(&resBehind, segBehind, nullptr, mask);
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
    f32 sideAngle = player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sideSin = std::sin(sideAngle);
    f32 sideCos = std::cos(sideAngle);
    math::Vec3 side(0.0f, 0.0f, 0.0f);
    side.set_x(sideCos * 1.2f - sideSin * 0.0f);
    side.set_z(sideSin * 1.2f + sideCos * 0.0f);
    f32 frontAngle = m_Player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 frontSin = std::sin(frontAngle);
    f32 frontCos = std::cos(frontAngle);
    math::Vec3 front(0.0f, 0.0f, 0.0f);
    front.set_x(frontCos * 0.0f - frontSin * 1.2f);
    front.set_z(frontSin * 0.0f + frontCos * 1.2f);
    math::Vec3 foot = m_Player->m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
    u64 mask = m_Player->getCollisionMask() & ~0x0008000000000200ull;
    CollisionResult resRight;
    CollisionResult resLeft;
    CollisionResult resAhead;
    CollisionResult resBehind;
    CollisionResult resAbove;
    CollisionSegment segRight(center, center + side);
    CollisionSegment segLeft(center, center - side);
    CollisionSegment segAhead(center, center + front);
    CollisionSegment segBehind(center, center - front);
    CollisionSegment segAbove(foot, foot + math::Vec3(0.0f, 3.0f, 0.0f));
    bool right = g_CollisionScene->checkSegment(&resRight, segRight, nullptr, mask);
    bool left = g_CollisionScene->checkSegment(&resLeft, segLeft, nullptr, mask);
    bool ahead = g_CollisionScene->checkSegment(&resAhead, segAhead, nullptr, mask);
    bool behind = g_CollisionScene->checkSegment(&resBehind, segBehind, nullptr, mask);
    bool above = g_CollisionScene->checkSegment(&resAbove, segAbove, nullptr, mask);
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
    for (const collision::hit::HitInfoUnit* info : player->m_HitShape->hitInfos().m_Units) {
        if (info->m_Group != 2) {
            continue;
        }
        const collision::hit::ResultAreaHit* area = info->GetResult<collision::hit::ResultAreaHit>();
        if (area != nullptr) {
            if (area->m_Type != collision::hit::HIT_TYPE_MESH) {
                continue;
            }
        } else if (info->GetResult<collision::result::ResultMeshHit>() == nullptr) {
            continue;
        }
        if (info->m_State == collision::hit::HIT_STATE_LEAVE) {
            continue;
        }
        const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
        math::Vec3 normal(0.0f, 0.0f, 0.0f);
        if (mesh != nullptr) {
            normal = mesh->normal;
        }
        blockSlide(normal);
    }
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
    } else if (((player->m_HintFlags | player->m_ModeMask) & 1) == 0) {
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
            if (!m_Player->isMoonGravity()) {
                player->m_Jump.data = FindJumpData("mario_rollmode_b");
                player->m_JumpDataOnce = true;
            }
            next = STATE_JUMP;
        }
    }
    m_Player->m_SystemCtrl->jumpQueued = false;
    SystemCtrl* ctrl = m_Player->m_SystemCtrl.get();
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

// 0x710053a090
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Player::applyYoshiColor() {
    const std::vector<base::ModelUnit*>& objs = m_ModelLoads.m_Model->m_Objs;
    for (s32 i = 0; i < static_cast<s32>(objs.size()); i++) {
        gfx::models::DefaultObj* obj = objs[i]->obj;
        const char* name = obj->m_G3dModel.GetResource()->GetName();
        if (std::strncmp(name, "YOSB", 4) != 0) {
            continue;
        }
        const char* targetName = s_YoshiModels[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color][0];
        if (std::strcmp(name, targetName) == 0) {
            continue;
        }
        char path[0x100];
        std::snprintf(path, sizeof(path), "contents:/character/pera/%s.bfres", targetName);
        fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, nullptr);
        m_YoshiColorFile = std::unique_ptr<fs::ResFile, std::function<void(fs::ResFile*)>>(
            file, [](fs::ResFile* f) { f->m_Manager->release(f); });
        char bntxName[0x100];
        std::snprintf(bntxName, sizeof(bntxName), "%s.bntx", targetName);
        nn::g3d::ResFile* resFile = nn::g3d::ResFile::ResCast(m_YoshiColorFile->getData());
        const nn::g3d::ResDic* dic = resFile->GetExternalFileDic();
        if (dic == nullptr) {
            continue;
        }
        s32 texIdx = dic->FindIndex(bntxName);
        if (texIdx < 0) {
            continue;
        }
        nn::gfx::ResTextureFile* texFile =
            nn::gfx::ResTextureFile::ResCast(resFile->GetExternalFile(texIdx)->data);
        for (s32 j = 0; j < obj->m_G3dModel.GetMaterialCount(); j++) {
            nn::g3d::MaterialObj* material = obj->m_G3dModel.GetMaterial(j);
            const nn::g3d::ResMaterial* res = material->GetResource();
            for (s32 k = 0; k < res->GetTextureCount(); k++) {
                material->SetTexture(k, res->GetTexture(k));
            }
        }
        obj->setTextureFile(0, texFile);
        return;
    }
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
    f32 x = noX ? 0.0f : player->m_HitOffsetY;
    bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
    f32 y = noY ? 0.0f : player->m_HitOffsetZ;
    bool releasing = false;
    f32 dx;
    f32 dy;
    if (!keep) {
        // A stick coming back to the centre keeps its last direction, shortened.
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(m_Player->m_SystemCtrl->stick.get_x(), m_Player->m_SystemCtrl->stick.get_y()).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                f32 scale = length / prev;
                player = m_Player;
                noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
                noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
                x = noX ? 0.0f : scale * player->m_SystemCtrl->stick.get_x();
                y = noY ? 0.0f : scale * player->m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        // A small stick along one axis keeps the last one read (no flicking between axes).
        if ((x == 0.0f || y == 0.0f) && x != y && std::fabs(y) + std::fabs(x) < 0.5f) {
            if (m_Player->m_SystemCtrl->stick.get_x() == 0.0f && m_Player->m_SystemCtrl->stick.get_y() == 0.0f) {
                m_Player->m_SystemCtrl->stick.set_x(x);
                m_Player->m_SystemCtrl->stick.set_y(y);
            } else {
                m_Player->m_SystemCtrl->stick.set_x(m_Player->m_SystemCtrl->rawStick.get_x());
                m_Player->m_SystemCtrl->stick.set_y(m_Player->m_SystemCtrl->rawStick.get_y());
            }
        } else {
            m_Player->m_SystemCtrl->stick.set_x(x);
            m_Player->m_SystemCtrl->stick.set_y(y);
        }
        m_Player->m_SystemCtrl->rawStick.set_x(x);
        m_Player->m_SystemCtrl->rawStick.set_y(y);
        player = m_Player;
        dx = (player->m_DisableMoveStickX | player->m_DisableMoveStickXSys) ? 0.0f : player->m_SystemCtrl->stick.get_x();
        dy = (player->m_DisableMoveStickY | player->m_DisableMoveStickYSys) ? 0.0f : player->m_SystemCtrl->stick.get_y();
    } else {
        dx = noX ? 0.0f : player->m_SystemCtrl->lastStickX;
        dy = noY ? 0.0f : player->m_SystemCtrl->lastStickY;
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
    m_Player->m_SystemCtrl->stickAngle = WrapAngle(angle + player->m_ModelLoads.m_Model->getCamAngle());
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
    const PlayerStyle* style = player->m_Style.get();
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
        f32 angle = WrapAngle(player->m_SystemCtrl->stickAngle - player->m_ModelLoads.m_Model->getCamAngle()) *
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
#pragma clang loop unroll(full)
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
    StopWait* stop = player->m_StopWait.get();
    PlayerStateManager* states = player->getStateManager();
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
        PlayerStateManager* manager = player->getStateManager();
        bool water = false;
        if (player->m_Koopa2D) {
            math::Vec3 pos = player->m_Position;
            water = !col::FindHitShape("BB_Water", pos, 0.0f).empty();
        }
        if (water) {
            state::ChangeForce(manager, STATE_WATER_DOWN, false);
        } else if (manager->m_Current == nullptr || manager->m_Current->m_Id != STATE_PLANE_MODE) {
            state::ChangeForce(manager, STATE_AIR_DOWN, false);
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
// FAKE: __attribute__((weak)) (docs/FAKES.md): `main` defines StopWait::requestStop in a
// separate unit, so callers (Manager::encountStop) still pass `rideOff` on the stack instead
// of DAE/IPRA replacing the unused parameter with `wzr`.
__attribute__((weak)) bool StopWait::requestStop(Player* player, std::string_view name, const as::ContextHandle& context,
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
        f32 fade = snd::data::GetDefineData("SND_FADE_TALKING")->value.f;
        snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkField;
        silent.m_BGM.m_Target = snd::data::GetDefineData("SND_VOLUME_TALKING_BGM")->value.f;
        silent.m_Amb.m_Target = snd::data::GetDefineData("SND_VOLUME_TALKING_AMB")->value.f;
        silent.m_SE.m_Target = snd::data::GetDefineData("SND_VOLUME_TALKING_SE")->value.f;
        silent.Start(fade);
    }
    player->m_StatusFlags &= ~static_cast<u32>(chr::STATUS_NO_CTRL);
    request = true;
    // Waiting for the ground in the stop state: fall to it.
    PlayerStateManager* states = player->getStateManager();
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
            if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "gra_00") == 0) {
                f32 angle = m_Player->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(angle);
                f32 c = std::cos(angle);
                math::Vec3 n2 = results[2].m_Hit.m_Normal;
                math::Vec3 n3 = results[3].m_Hit.m_Normal;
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
    return std::string_view(player->m_Style->m_Name) == "MarioYoshiRide";
}

// Moves the player by the stick: the stick's level sets the target speed (walk or the most the
// style allows), the move speed turns towards the stick's direction (a sharp turn on Yoshi or a
// quick stop otherwise), and the move is taken in m_Dir; a push from SystemCtrl is added.
// Bowser's 2D stages swim under water instead.
// 0x71005408f4
// Bit 8 of Chr::m_StatusFlags: cleared as the stick moves the player (provisional name).
static const u32 STATUS_IDLE = 0x100;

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
        !(player->m_Jump.data != nullptr && std::string_view(player->m_Jump.data->name) == "mario_jumpstand")) {
        noFloat = player->m_Jump.falling != true;
        noY = noFloat;
    } else {
        noY = false;
        noFloat = true;
    }
    noY = noY || player->m_Pera->m_Type == chr::PERA_BACKGROUND || player->m_Koopa2D;
    s32 level = updateStick(false, noY);
    player = m_Player;
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    f32 dir = player->m_Dir;
    PlayerStyle* style = player->m_Style.get();
    f32 stickAngle = ctrl->stickAngle;
    f32 moveDir = dir;
    if (noY) {
        // Only left and right of the camera: the facing is turned to the nearer side.
        base::Model* model = player->m_ModelLoads.m_Model.get();
        f32 camera = model != nullptr ? model->getCamAngle() : 0.0f;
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
    math::Vec3 startPos = player->m_Position;
    f32 startX = startPos.get_x();
    f32 startZ = startPos.get_z();
    f32 frames = player->m_Owner->m_Clock->m_Frames * 0.5f;
    if (IsKoopaInWater(player)) {
        static const char* const s_KoopaSwimAccelRates[4] = {
            "KOOPA2D_SWIM_ACCEL_RATE_LV0",
            "KOOPA2D_SWIM_ACCEL_RATE_LV1",
            "KOOPA2D_SWIM_ACCEL_RATE_LV2",
            "KOOPA2D_SWIM_ACCEL_RATE_LV3",
        };
        s32 lv = m_Player->getKoopa2DLevel();
        f32 accelRate = GetParameter(s_KoopaSwimAccelRates[static_cast<u32>(lv) <= 3 ? lv : 0], 0)->m_Float;
        s32 lv2 = m_Player->getKoopa2DLevel();
        f32 speedRate = GetParameter(s_KoopaSwimSpeedRates[static_cast<u32>(lv2) <= 3 ? lv2 : 0], 0)->m_Float;
        f32 maxSpeed = m_Player->getMoveSpeedMax();
        math::Vec3 stickVec = ctrl->moveVec;
        f32 maxVel = maxSpeed * style->m_StickSpeedScale;
        if (style->m_StickSpeedScale > maxVel) {
            f32 len = stickVec.Length();
            stickVec = len != 0.0f ? stickVec * (maxVel / len) : math::Vec3Static::Zero();
        }
        math::Vec3 vel = stickVec * frames;
        math::Vec3 add;
        math::MoveDir(add, style->m_StickSpeedScale * accelRate, target);
        vel += add;
        vel.set_y(0.0f);
        if (speed == 0.0f) {
            vel *= speedRate;
        }
        f32 limit = maxVel * frames;
        f32 velLen = vel.Length();
        if (velLen > limit) {
            vel = velLen != 0.0f ? vel * (limit / velLen) : math::Vec3Static::Zero();
            velLen = vel.Length();
        }
        moveX = vel.get_x();
        moveZ = vel.get_z();
        m_Player->m_MoveSpeed = velLen;
    } else if (player->m_Pera->m_Type == chr::PERA_ROLL) {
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
    // The move is recorded, replaced by the slide on slippery ground, and held while the ship mode
    // has ended; the roll mode moves the player itself and the push is added to what it moved.
    f32 scale = g_MoveWork.groundMoveScale;
    math::Vec3 scaled(moveX * scale, 0.0f, moveZ * scale);
    m_Player->updatePosHistory(frames, scaled);
    player = m_Player;
    f32 x = scaled.get_x();
    f32 z = scaled.get_z();
    u32 material = player->m_HitFootMaterials[0] - 0xb;
    bool slippery = material < 0x39 && ((0x100000000008001ull >> material) & 1) != 0;
    if ((slippery || collision::dbg::g_DebugFlag.m_SlideAlways) && !collision::dbg::g_DebugFlag.m_NoSlide) {
        math::Vec3 slide = player->m_SlideVecPrev * frames;
        moveX = slide.get_x();
        moveZ = slide.get_z();
        x = moveX;
        z = moveZ;
    }
    if (x != 0.0f && z != 0.0f) {
        player->m_StatusFlags &= ~STATUS_IDLE;
        player = m_Player;
    }
    if (player->m_SystemCtrl->shipModeEnded) {
        x = 0.0f;
        z = 0.0f;
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        m_Roll.move(player);
        m_Roll.move(m_Player);
        player = m_Player;
        math::Vec3 moved = player->m_Position - startPos;
        moveX = moved.get_x();
        moveZ = moved.get_z();
        if (!IsKoopaInWater(player) && ctrl->pushSpeed > 0.0f) {
            math::MoveDir(moveX, moveZ, (frames + frames) * ctrl->pushSpeed, ctrl->pushDir);
        }
        x = moveX;
        z = moveZ;
    }
    f32 newX = startX + x;
    f32 newZ = startZ + z;
    if (!ctrl->moveHeld) {
        // The move is held to what the speed allows (more with a push).
        f32 dx = newX - startX;
        f32 dz = newZ - startZ;
        f32 pushSpeed = ctrl->pushSpeed;
        f32 dist = std::sqrt(dx * dx + dz * dz);
        if (ctrl->pushBoost != 0.0f) {
            speedMax = std::min(speedMax + (pushSpeed + pushSpeed), speedMax + speedMax);
        }
        f32 limit = frames * speedMax;
        f32 rate = std::fmin(std::fmax(g_MoveWork.jumpPowerNow, 0.0f), 1.0f);
        player = m_Player;
        if (player->m_Pera->m_Type == chr::PERA_ROLL && std::strcmp(pouch::g_PouchData->mapName.c_str(), "eki_04") == 0) {
            rate = 1.0f;
        }
        limit = limit * rate;
        if (dist > limit) {
            newX = startX + dx * limit / dist;
            newZ = startZ + dz * limit / dist;
        }
    } else {
        player = m_Player;
    }
    // The outside power, but not along x in the slit mode of the paper mode game.
    f32 stickScale = player->m_StickMoveScale;
    f32 stepFrames = player->m_Owner->m_Clock->m_Frames * 0.5f;
    f32 stepX = (newX - startX) * stickScale;
    f32 stepZ = (newZ - startZ) * stickScale;
    bool slitGame = player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == chr::PERA_SLIT;
    stepX += stepFrames * (slitGame ? 0.0f : player->m_MovePower.get_x());
    stepZ += stepFrames * (slitGame ? 0.0f : player->m_MovePower.get_z());
    f32 posX = startX + stepX;
    f32 posZ = startZ + stepZ;
    player->m_Position.set_x(posX);
    player = m_Player;
    player->m_Position.set_z(posZ);
    if (frames > 0.0f) {
        ctrl->moveVec = math::Vec3(posX - startX, 0.0f, posZ - startZ) / frames;
    }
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
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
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
    f32 halfFrames = frames * 0.5f;
    math::Vec3 vec = math::Vec3Static::Zero();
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
        vec = math::Vec3Static::Zero();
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
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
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
                    if (name == locate) {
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
