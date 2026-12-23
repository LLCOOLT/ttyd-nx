// wld::fld::player::PlayerStateManager: the unit after Player's in main (0x710053b324-0x7100543870; its
// constructor reaches the basic states' vtables, defined with Player, through the GOT). Also StickSpin::update,
// the state name table and StopWait. Helpers shared with player.cpp are in player_local.h.

#include "as/context.h"
#include "as/handle.h"
// FAKE (docs/FAKES.md): the handle assignment made visible to this unit's own optimisation, so
// that StopWait::update's erase of the restarted stops needs no reload of the vector's begin
// (main moves the restarts with the assignment inlined and the erase based at the element).
namespace as {
template <>
inline Handle<Context>& Handle<Context>::operator=(const Handle& handle) {
    m_Serial = handle.m_Serial;
    m_Index = handle.m_Index;
    m_Ptr = get();
    return *this;
}
}  // namespace as
#include "wld/chr/kind_cast.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/move_level.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include <algorithm>
#include "fake.h"
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>
#include "collision/dynamic_tuple.h"
#include "nn/util/util_VectorZeroW.h"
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
#include "global/c_collision_scene.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/grass_draw_obj.h"
#include "nn/util/util_Color.h"
#include "wld/base/model.h"
#include "gfx/lct/locator.h"
#include "wld/fld/col/manager.h"
#include "math/angle.h"
#include "wld/res/manager.h"
#include "wld/cam/manager.h"
#include "collision/hit/relay_point.h"
#include "math/interp.h"
#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "wld/fld/player/hammer.h"
#include <limits>
#include "player_local.h"

template class wld::base::StateManager<wld::fld::player::Player, wld::fld::player::PlayerStateId>;

// FAKE: an annotation on a bool (as u32) that ranks it above later loads in Reassociate; nothing
// is emitted for it. Without MATCHING it is the plain value.
#if MATCHING
#define FAKE_ORDER_FLAG(x) static_cast<bool>(__builtin_annotation(static_cast<u32>(x), "fake"))
#else
#define FAKE_ORDER_FLAG(x) (x)
#endif

namespace wld {
namespace fld {
namespace player {

namespace {

// The part of the stick's speed Bowser's swimming move gains each frame, by his level; 0 without one.
f32 KoopaSwimAccelRate(Player* player) {
    const char* name;
    // main asks for the level twice: once for level 0, once for the others.
    if (player->getKoopa2DLevel() == 0) {
        name = "KOOPA2D_SWIM_ACCEL_RATE_LV0";
    } else {
        FAKE_VALUE(player);  // FAKE: keeps the second call apart from the first (docs/FAKES.md).
        switch (player->getKoopa2DLevel()) {
        case 1:
            name = "KOOPA2D_SWIM_ACCEL_RATE_LV1";
            break;
        case 2:
            name = "KOOPA2D_SWIM_ACCEL_RATE_LV2";
            break;
        case 3:
            name = "KOOPA2D_SWIM_ACCEL_RATE_LV3";
            break;
        default:
            return 0.0f;
        }
    }
    return GetParameter(name, 0)->m_Float;
}

// What his swimming move is scaled by each frame without the stick, by his level; 0 without one.
f32 KoopaSwimDecelRate(Player* player) {
    const char* name;
    switch (player->getKoopa2DLevel()) {
    case 0:
        name = "KOOPA2D_SWIM_DECEL_RATE_LV0";
        break;
    case 1:
        name = "KOOPA2D_SWIM_DECEL_RATE_LV1";
        break;
    case 2:
        name = "KOOPA2D_SWIM_DECEL_RATE_LV2";
        break;
    case 3:
        name = "KOOPA2D_SWIM_DECEL_RATE_LV3";
        break;
    default:
        return 0.0f;
    }
    return GetParameter(name, 0)->m_Float;
}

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

}  // namespace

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

static bool StickXOn(const Player& p) { return !p.m_DisableMoveStickX && !p.m_DisableMoveStickXSys; }

static bool StickYOn(const Player& p) { return !p.m_DisableMoveStickY && !p.m_DisableMoveStickYSys; }

// The slippery mesh attributes (11, 26 and 67).
static inline bool IsIceAttribute(u32 attribute) {
    switch (static_cast<u8>(attribute)) {
    case 11:
    case 26:
    case 67:
        return true;
    }
    return false;
}

// Whether the down pipe `link` still owns its handle slot (inlined handle test).
static inline bool IsLinkAlive(const maplink::LinkNode* link) {
    return link != nullptr && link->m_Index != util::HANDLE_INDEX_NONE &&
           util::g_HandleSlots[link->m_Type][link->m_Index].object == link;
}

// Bits of Player::m_Buttons and m_DisabledButtons that the mode changes test.
const u32 BUTTON_PLANE_MODE = 0x200;

const u32 BUTTON_ROLL_END = 0x80000;

const u32 BUTTON_KOOPA_BREATH_DISABLED = 0x100000;

// Bit of Player::m_PartyAbilityButtons that starts Bowser's breath.
const u8 PARTY_ABILITY_BUTTON_BREATH = 0x10;

// The slit mode's button (Player::m_Buttons, PlayerKey::keys.hold and disabled).
const u32 BUTTON_SLIT_MODE = 0x400;

// 0x710053b324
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

// 0x710053c7a8
void PlayerStateManager::updateMoveSpeed() {
    if ((m_Player->m_StatusFlags & chr::STATUS_NO_CTRL) != 0) {
        m_Player->m_SystemCtrl->stopTime = 0.0f;
        return;
    }
    // On ice (or with the debug flag) the speed takes longer to change, by its own curve.
    collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
    bool ice = IsIceAttribute(collision::hit::GetRelayMeshAttribute(7)) || flags.m_SlideAlways;
    bool slide = ice && !flags.m_NoSlide;
    Player* player = m_Player;
    PlayerKey& key = player->getKey();
    bool walkOnly = (key.keys.hold & KEY_WALK) == 0 || (key.disabled & KEY_WALK) != 0;
    bool background = player->m_Pera->m_Type == chr::PERA_BACKGROUND;
    bool koopa2D = player->m_Koopa2D;
    bool flat = background || koopa2D;
    s32 level = updateStick(walkOnly, flat || walkOnly);
    player = m_Player;
    const PlayerStyle* style = player->m_Style.get();
    u32 stopFrames = style->m_SpeedFrames[2];
    u32 frames;
    f32 target;
    if (level == 1) {
        frames = style->m_SpeedFrames[0];
        target = player->getWalkSpeed();
    } else if (level == 2) {
        frames = style->m_SpeedFrames[1];
        target = player->getRunSpeed();
    } else {
        frames = 0;
        target = 0.0f;
    }
    u32 accelFrames = frames;
    if (slide) {
        accelFrames = static_cast<u32>(flags.m_IceSpeedFrameScale * static_cast<f32>(frames));
    }
    f32 runSpeed = m_Player->m_Style->m_RunSpeed;
    s32 curve = 0;
    if (IsIceAttribute(collision::hit::GetRelayMeshAttribute(7))) {
        curve = flags.m_IceSpeedCurve;
    }
    player = m_Player;
    if (player->m_Pera->m_Type == chr::PERA_SHIP) {
        curve = 16;
    }
    f32* speed = &player->m_MoveSpeed;
    if (*speed > target && stopFrames != 0) {
        *speed = std::fmax(*speed - (runSpeed - target) / static_cast<f32>(stopFrames), target);
    } else {
        // The first step of the curve past the current speed.
        f32 next = 0.0f;
        if (*speed >= 0.0f && accelFrames != 0) {
            u32 i = 1;
            bool more;
            do {
                next = ::intplGetValue(curve, 0.0f, target, static_cast<f32>(i),
                                           static_cast<f32>(accelFrames));
                speed = &m_Player->m_MoveSpeed;
                more = i < accelFrames;
                i++;
            } while (*speed >= next && more);
        }
        *speed = std::fmin(std::fmax(next, *speed), target);
    }
    player = m_Player;
    f32 moveSpeed = player->m_MoveSpeed;
    if (moveSpeed > 0.0f && level != 0) {
        player->m_Dir = player->m_SystemCtrl->stickAngle;
        player = m_Player;
    }
    // The side of the camera the stick points to.
    if (player->m_MoveSpeed > 0.0f) {
        f32 angle = WrapAngle(player->m_SystemCtrl->stickAngle - player->m_ModelLoads.m_Model->getCamAngle()) *
                    (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 c = nn::util::CosEst(angle);
        f32 limit = nn::util::CosEst((nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * 45.0f);
        s32 side = 0;
        if (c > limit) {
            side = -1;
        } else if (c < -limit) {
            side = 1;
        }
        m_Player->m_SystemCtrl->stickSide = side;
    } else {
        m_Player->m_SystemCtrl->stickSide = 0;
    }
    // Walking sideways leans the model toward the camera.
    f32 correct = 0.0f;
    if (moveSpeed > 0.0f) {
        const Manager* manager = g_Manager;
        player = m_Player;
        s32 lean = 0;
        if (manager->m_DebugInfo.m_CorrectAngle) {
            lean = player->m_SystemCtrl->stickSide != 0;
        }
        s32 pera = player->m_Pera->m_Type;
        if (g_MoveWork.outerMoveX == 0.0f && g_MoveWork.outerMoveZ == 0.0f && pera != chr::PERA_DOT &&
            pera != chr::PERA_BACKGROUND && !player->m_Koopa2D && lean) {
            player->m_Direction.m_Flags |= chr::DIRECTION_CORRECT_ANGLE;
            correct = manager->m_DebugInfo.m_CorrectAngleLimit;
        }
    }
    m_Player->m_Direction.m_CorrectAngle = correct;
}

// 0x710053cef0
s32 PlayerStateManager::getStickLevel(f32 x, f32 y) {
    const StickParam* param = m_Player->m_StickParam.get();
    f32 length = math::Vec3(x, 0.0f, y).Length();
    s32 level = 0;
    bool none = true;
    if (length >= param->runLevel) {
        none = false;
        level = 2;
        if (pouch::g_PouchData->isSlowGo() || m_Player->getWalkSpeed() > m_Player->getRunSpeed()) {
            level = 1;
        }
    } else if (length >= param->walkLevel) {
        none = false;
        level = 1;
    }
    if (!(m_Player->m_NoStickUpAngle > 0.0f)) {
        return level;
    }
    // The stick held within 30 degrees of straight up does not move the player.
    f32 angle = WrapAngle(StickAngle(x, y));
    f32 up = 180.0f;
    if (std::fabs(180.0f - angle) >= 180.0f) {
        up = -180.0f;
        if (angle > 180.0f) {
            up = 540.0f;
        }
    }
    if (none || std::fabs(up - angle) < 30.0f) {
        level = 0;
    }
    return level;
}

// FAKE: the inverse of Player::isPlainStage as a unit-local helper, so the `||` is formed inside the inlined
// body; with `!isPlainStage()` in the caller InstCombine swaps the select instead and the fcsel polarity
// flips (docs/FAKES.md).
static inline bool IsFlatStage(const Player& player) {
    s32 type = player.m_Pera->m_Type;
    bool koopa = player.m_Koopa2D;
    return type == chr::PERA_BACKGROUND || koopa;
}

// 0x710053d154
void PlayerStateManager::updateStickDir(bool keep) {
    Player* player = m_Player;
    bool noX = player->isDisableMoveStickX();
    // FIXME: the stick is read from the words the header calls the hit offsets.
    f32 x = noX ? 0.0f : player->m_HitOffsetY;
    bool noY = player->isDisableMoveStickY();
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
                x = player->isDisableMoveStickX() ? 0.0f : scale * player->m_SystemCtrl->stick.get_x();
                y = player->isDisableMoveStickY() ? 0.0f : scale * player->m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        // A small stick along one axis keeps the last one read (no flicking between axes).
        if ((x == 0.0f || y == 0.0f) && x != y && std::fabs(x) + std::fabs(y) < 0.5f) {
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
        dx = player->isDisableMoveStickX() ? 0.0f : player->m_SystemCtrl->stick.get_x();
        dy = player->isDisableMoveStickY() ? 0.0f : player->m_SystemCtrl->stick.get_y();
    } else {
        dx = noX ? 0.0f : player->m_SystemCtrl->lastStick.get_x();
        dy = noY ? 0.0f : player->m_SystemCtrl->lastStick.get_y();
    }
    // Bowser's 2D stages and the background move along x only.
    if (IsFlatStage(*player)) {
        dy = 0.0f;
    }
    // A stick held almost sideways counts as sideways.
    if (!releasing && std::fabs(dx) > std::fabs(dy) && std::fabs(dy) < 0.375f) {
        if (std::fabs(dy) < 0.1875f) {
            dy = 0.0f;
        } else {
            dy *= 0.5f;
        }
    }
    f32 angle = StickAngle(dx, -dy);
    m_Player->m_SystemCtrl->stickAngle = WrapAngle(angle + player->m_ModelLoads.m_Model->getCamAngle());
}

// 0x710053d3a8
bool PlayerStateManager::canHammerHitEffect() {
    gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
    Player* player = m_Player;
    if (player->m_LectureMode) {
        return false;
    }
    if (!player->isPlainStage() && gmap != nullptr && std::string_view(gmap->m_Data->m_MapId) == "pik_02") {
        return false;
    }
    if (gmap == nullptr) {
        return true;
    }
    if (std::string_view(gmap->m_Data->m_MapId) == "gra_05" && player->m_Position.get_y() < -5.0f) {
        return false;
    }
    return true;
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
    player->changeAnime("静止", 0, 0.0f, false, false);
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
    m_Player->changeAnime("静止", 0, 0.0f, false, false);
}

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
    m_Player->changeAnime("静止", 0, 0.0f, false, false);
    change(STATE_FALL);
}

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

// 0x710053dd14
void PlayerStateManager::endJabaraJumpImmediate() {
    ResetMotion(this);
    m_Player->m_SystemCtrl->shipModeEnded = true;
    m_Player->m_StateManager->change(STATE_STAY);
}

// 0x710053de68
void PlayerStateManager::endHammerKaitenImmediate() {
    ResetMotion(this);
    m_Player->m_StateManager->change(STATE_STAY);
}

bool PlayerStateManager::isSlitModeChange() const {
    return m_Current != nullptr &&
           (m_Current->m_Id == STATE_SLIT_MODE_START || m_Current->m_Id == STATE_SLIT_MODE_END);
}

bool PlayerStateManager::isHammerKaiten() const {
    return m_Current != nullptr &&
           (m_Current->m_Id == STATE_KAITEN_HAMMER_SWING || m_Current->m_Id == STATE_KAITEN_HAMMER_START);
}

bool PlayerStateManager::isJabaraJump() const {
    return m_Current != nullptr && m_Current->m_Id == STATE_JABARA_JUMP;
}

// 0x710053dfb0
void PlayerStateManager::updateAirStick() {
    // With the bellows the stick's turns count in the air (the spring jump).
    if (pouch::g_PouchData->getBootsLv() == 3) {
        // FIXME: the words at 0xfcc and 0xfd0 are read as the stick's x and y here; the header
        // names them the hit offsets (getHitOffsetY, getHitOffsetZ).
        UpdateStickSpin(m_StickSpin, m_Player->m_HitOffsetY, m_Player->m_HitOffsetZ);
    }
}

// 0x710053e274
f32 StickSpin::update(f32 x, f32 y) {
    return UpdateStickSpin(*this, x, y);
}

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

// The swim jump data for each of Bowser's levels. FAKE: kept with `used`, or link-time optimisation
// turns it into a table of relative offsets.
__attribute__((used)) static const char* const s_SwimJumpNames[] = {
    "koopa_swim_lv0", "koopa_swim_lv1", "koopa_swim_lv2", "koopa_swim_lv3",
};

// 0x710053e708
void PlayerStateManager::updateJumpData() {
    Player* player = m_Player;
    // Bowser swims when the water reaches up his body (or seven tenths of it).
    if (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWater(player, 0.7f)) {
        player = m_Player;
        s32 level = player->getKoopa2DLevel();
        if ((u32)level <= 3) {
            FAKE_VALUE(level);  // FAKE: keeps the index signed (`sxtw`, as in main)
            player->m_Jump.data = FindJumpData(s_SwimJumpNames[level]);
            player->m_JumpDataOnce = true;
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

// 0x710053ee70
void PlayerStateManager::checkModeChange() {
    bool jump = isStartJump();
    Player* player = m_Player;
    s32 next = STATE_NUM;
    if (!jump && !player->m_SystemCtrl->jumpQueued) {
        if (isStartHammer()) {
            next = STATE_HAMMER;
        } else if (!m_Changed) {
            s32 planes = pouch::g_PouchData->checkItem("ITEM_KEY_PLANE");
            player = m_Player;
            u32 disabled = player->m_DisabledButtons;
            if (planes > 0 && (player->m_Buttons & BUTTON_PLANE_MODE) != 0 &&
                (disabled & BUTTON_PLANE_MODE) == 0) {
                // TODO: the ground eight units below is looked for and its result dropped; the
                // plane mode's start is not decided here.
                CollisionSegment segment(
                    math::Vec3(nn::util::neon::VectorZeroW((player->m_Position + math::Vec3(0.0f, 0.1f, 0.0f))._v)),
                    math::Vec3(nn::util::neon::VectorZeroW((player->m_Position + math::Vec3(0.0f, -8.0f, 0.0f))._v)));
                CollisionResult result;
                g_CollisionScene->checkSegment(&result, segment, nullptr, 0x210b6e080110b1dull);
            }
        }
    } else if (((player->m_HintFlags | player->m_ModeMask) & 1) == 0) {
        player->m_StatusFlags |= 0x80;
        next = STATE_JUMP;
        if (g_Manager->m_Param->m_ShellTime > 0.0f) {
            Player* shell = m_Player;
            // FAKE: main sets the jump state again right after reloading the player here, so the
            // block does not end in the same `mov #5` as the other arm and is not tail-merged.
            FAKE_VALUE(next);
            shell->m_StatusFlags |= 0x400;
        }
    }
    s32 side = pouch::g_PouchData->side;
    player = m_Player;
    u32 party = player->m_PartyAbilityButtons;
    u32 disabledButtons = player->m_DisabledButtons;
    if (side == pouch::SIDE_KOOPA) {
        if ((party >> 4) & 1) {
            if ((disabledButtons & BUTTON_KOOPA_BREATH_DISABLED) == 0) {
                next = STATE_KOOPA_BREATH;
            }
        }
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
        (hid::g_Manager->m_PadTrigger & hid::PAD_B) != 0) {
        next = STATE_ROLL_MODE_START;
    }
    player = m_Player;
    u32 disabled = player->m_DisabledButtons;
    if (player->m_Pera->m_Type == chr::PERA_ROLL && (player->m_Buttons & BUTTON_ROLL_END) != 0 &&
        (disabled & BUTTON_ROLL_END) == 0) {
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

// 0 standing, 1 walking, 2 running, 3 faster. Not static: updateMoveLevel below inlines it here, but the scripts'
// crowds (gon_03::updateSenkaron, 0x7100a33210) only at the link.
s32 GetMoveLevel(PlayerStateManager* manager) {
    f32 speed = manager->m_Player->m_MoveSpeed;
    if (speed <= 0.0f) {
        return 0;
    }
    if (speed <= manager->m_Player->getWalkSpeed()) {
        return 1;
    }
    if (speed <= manager->m_Player->getRunSpeed()) {
        return 2;
    }
    return 3;
}

// 0x710053f29c
void PlayerStateManager::updateMoveLevel() {
    s32 move = GetMoveLevel(this);
    Player* player = m_Player;
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (StickXOn(*player)) {
        x = player->m_HitOffsetY;
    }
    if (StickYOn(*player)) {
        y = player->m_HitOffsetZ;
    }
    if (IsFlatStage(*player)) {
        y = 0.0f;
    }
    s32 stick = getStickLevel(x, y);
    f32 noStick = m_Player->m_NoStickUpAngle;
    if (noStick > 0.0f) {
        m_Player->m_NoStickUpAngle = stick == 0 ? noStick - sys::time::g_TimeManager->m_Timers[1].m_Rate : 0.0f;
    }
    PlayerStateId next;
    if (move == 0) {
        next = stick == 0 ? STATE_STAY : (stick == 1 ? STATE_WALK : STATE_RUN);
    } else if (move == 1) {
        switch (stick) {
        case 0:
        case 1:
            next = STATE_WALK;
            break;
        default:
            next = STATE_RUN;
            break;
        }
    } else {
        next = STATE_RUN;
    }
    change(next);
}

// 0x710053f42c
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
        ctrl->lastStick.set_x(x);
        m_Player->m_SystemCtrl->lastStick.set_y(y);
        m_Player->m_SystemCtrl->stopTime = g_ActionParam.stopTime;
    }
    m_Player->m_SystemCtrl->stickOn = level != 0;
    return level;
}

// Whether the jump button is pressed and not disabled.
static bool JumpPressed(const Player& player) {
    return (player.m_Buttons & BUTTON_JUMP) && !(player.m_DisabledButtons & BUTTON_JUMP);
}

// Whether the Y-access mode is on (bit 0 of the flags and a non-zero mode).
static bool YAccessOn(const PlayerParam& param) {
    return (param.m_YAccessFlags & 1) && param.m_YAccess != 0;
}

// 0x710053f714
// FAKE: weak (docs/FAKES.md): keeps function-attribute inference off it, so PlayerKey::update reads
// keys.mask again after the call as main does.
__attribute__((weak)) bool PlayerStateManager::isStartJump() {
    if (m_Changed) {
        return false;
    }
    bool yaccess = YAccessOn(*g_Manager->m_Param);
    Player* player = m_Player;
    bool opening = IsWinOpening();
    u32 event = player->m_Flags->event;
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent)) {
        return false;
    }
    bool systemCtrl = Player::isRunning(player->m_SystemCtrlEvent);
    if (yaccess || (event & EVENT_NO_JUMP) || opening || systemCtrl) {
        return false;
    }
    return JumpPressed(*player);
}

// Whether the hammer button is not pressed or disabled.
static bool HammerBlocked(const Player& player) {
    return !(player.m_Buttons & BUTTON_HAMMER) || (player.m_DisabledButtons & BUTTON_HAMMER);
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
    bool blocked = HammerBlocked(*player) || opening;
    return !(blocked || busy);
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

// 0x710053fa60
bool PlayerStateManager::canBeginSlitMode() {
    bool can = false;
    bool decided = false;
    if (!m_Changed && pouch::g_PouchData->checkItem("ITEM_KEY_SLIT") > 0) {
        Player* player = m_Player;
        if (!g_MoveWork.slitToggle) {
            PlayerKey& key = player->getKey();
            can = decided = (key.keys.hold & BUTTON_SLIT_MODE) != 0 && (key.disabled & BUTTON_SLIT_MODE) == 0;
        } else {
            if ((player->m_Buttons & BUTTON_SLIT_MODE) != 0) {
                g_MoveWork.slitToggleOn = !g_MoveWork.slitToggleOn;
            }
            if (g_MoveWork.slitToggleOn) {
                can = decided = true;
            }
        }
    }
    // FAKE: the address of m_Player taken separately on both paths, for main's merged pointer at
    // the final event test.
    Player** owner;
    if (decided) {
        owner = &m_Player;
    } else if (owner = &m_Player; (*owner)->m_Pera->m_Type == chr::PERA_SLIT) {
        // In the slit mode: kept while the gap is narrow ahead of the player or behind.
        math::Vec3 center = (*owner)->m_Position + math::Vec3(0.0f, 2.0f, 0.0f);
        f32 sideAngle = (*owner)->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 sideSin = std::sin(sideAngle);
        f32 sideCos = std::cos(sideAngle);
        math::Vec3 side(0.0f, 0.0f, 0.0f);
        side.set_x(sideCos * 2.4f - sideSin * 0.0f);
        side.set_z(sideSin * 2.4f + sideCos * 0.0f);
        f32 frontAngle = (*owner)->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 frontSin = std::sin(frontAngle);
        f32 frontCos = std::cos(frontAngle);
        math::Vec3 front(0.0f, 0.0f, 0.0f);
        front.set_x(frontCos * 0.0f - frontSin * 1.1f);
        front.set_z(frontSin * 0.0f + frontCos * 1.1f);
        u64 mask = (*owner)->getCollisionMask() & ~0x0004000000000100ull;
        CollisionResult res0;
        CollisionResult res1;
        CollisionResult res2;
        CollisionResult res3;
        math::Vec3 ahead = center + front;
        math::Vec3 behind = center - front;
        CollisionSegment seg0(ahead, ahead + side);
        CollisionSegment seg1(ahead, ahead - side);
        CollisionSegment seg2(behind, behind + side);
        CollisionSegment seg3(behind, behind - side);
        bool hits[4];
        hits[0] = g_CollisionScene->checkSegment(&res0, seg0, nullptr, mask);
        hits[1] = g_CollisionScene->checkSegment(&res1, seg1, nullptr, mask);
        hits[2] = g_CollisionScene->checkSegment(&res2, seg2, nullptr, mask);
        hits[3] = g_CollisionScene->checkSegment(&res3, seg3, nullptr, mask);
        const CollisionResult* results[4] = {&res0, &res1, &res2, &res3};
        f32 dist[4];
        for (s32 i = 0; i < 4; i++) {
            dist[i] = hits[i] ? results[i]->m_Distance : 100.0f;
        }
        bool narrow = false;
        if (dist[2] + dist[3] < 2.4f) {
            // gra_00: walls across the camera do not count.
            if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "gra_00") != 0) {
                narrow = true;
            } else {
                math::Vec3 n2 = res2.m_Hit.m_Normal;
                f32 angle2 = (*owner)->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s2 = std::sin(angle2);
                f32 c2 = std::cos(angle2);
                f32 across2 = c2 * n2.get_x() - s2 * n2.get_z();
                math::Vec3 n3 = res3.m_Hit.m_Normal;
                f32 angle3 = (*owner)->m_ModelLoads.m_Model->getCamAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s3 = std::sin(angle3);
                f32 c3 = std::cos(angle3);
                f32 across3 = c3 * n3.get_x() - s3 * n3.get_z();
                if (std::fabs(across2) > 0.5f && std::fabs(across3) > 0.5f) {
                    narrow = true;
                }
            }
        }
        if (!narrow) {
            FAKE_BARRIER();  // FAKE: keeps this test in one block of its own, not folded into the test above.
            narrow = dist[0] + dist[1] < 2.4f;
        }
        if (narrow) {
            can = true;
        } else if ((*owner)->m_Pera->m_Type != chr::PERA_SLIT) {
            // Out in the open: kept only as fixed, or for the counted stops.
            can = false;
        } else if (g_MoveWork.fixedSlitMode) {
            can = true;
        } else if (m_Prev == nullptr || m_Prev->m_Id != STATE_STOP || g_MoveWork.slitStopCount < 1) {
            can = false;
        } else {
            g_MoveWork.slitStopCount--;
            can = true;
        }
    }
    bool free = !(*owner)->m_InDamageEvent && !Player::isRunning((*owner)->m_DamageEvent) &&
                !Player::isRunning((*owner)->m_SystemCtrlEvent);
    return can && free;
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

// 0x71005407ec
u8 PlayerStateManager::updateHeight() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return false;
    }
    Player* player = m_Player;
    f32 y = player->m_Position.get_y();
    bool inRange = g_MoveWork.waterRange > 0.0f;
    bool belowSurface = y - g_MoveWork.waterBaseY < g_MoveWork.waterRange;
    bool notFalling = __builtin_annotation(static_cast<u8>(player->m_Jump.falling), "f") == 0;
    s32 nf = __builtin_annotation(static_cast<s32>(notFalling), "nf");
    s32 water0 = __builtin_annotation(nf & inRange, "w");
    bool water = water0 & belowSurface;
    f32 height = player->m_Jump.calcHeight(y, player, false, water);
    if (g_MoveWork.heightDamping > 0.0f) {
        f32 now = m_Player->m_Position.get_y();
        f32 rate = g_MoveWork.heightDamping * -0.9f + 1.0f;
        height = now + rate * (height - now);
    }
    player = m_Player;
    f32 step = player->m_Owner->m_Clock->m_Frames * 0.5f;
    f32 power = player->m_MovePowerForPaperModeGame && player->isPeraType(chr::PERA_SLIT) ? 0.0f
                                                                                          : player->m_MovePowerY;
    player->m_Position.set_y(height + step * power);
    return m_Player->m_Jump.falling;
}

// Bit 8 of Chr::m_StatusFlags: cleared as the stick moves the player (provisional name).
static const u32 STATUS_IDLE = 0x100;

// Moves the player by the stick: the stick's level sets the target speed (walk or the most the
// style allows), the move speed turns towards the stick's direction (a sharp turn on Yoshi or a
// quick stop otherwise), and the move is taken in m_Dir; a push from SystemCtrl is added.
// Bowser's 2D stages swim under water instead.
// 0x7100540b24
void PlayerStateManager::updateStickMove() {
    if (collision::dbg::g_DebugFlag.m_NoPlayerHeight) {
        return;
    }
    // The stick's vertical axis is ignored while Yoshi rises (but not in his stand jump), in the
    // background and in Bowser's 2D stages. While Yoshi falls the facing is kept without the stick.
    bool noY = false;
    bool notFalling = true;
    if (m_Player->isYoshiRide() && !m_Player->isJumpStandData()) {
        notFalling = m_Player->m_Jump.falling != true;
        noY = notFalling;
    }
    bool background = m_Player->m_Pera->m_Type == chr::PERA_BACKGROUND;
    bool koopa2D = m_Player->m_Koopa2D;
    // Whether the vertical axis is ignored; an integer, as main compares it with 1.
    s32 fixed = (noY | background) || koopa2D;
    s32 level = updateStick(false, fixed);
    SystemCtrl* ctrl = m_Player->m_SystemCtrl.get();
    f32 dir = m_Player->m_Dir;
    PlayerStyle* style = m_Player->m_Style.get();
    f32 angle = ctrl->stickAngle;
    if (fixed == 1) {
        // Only left and right of the camera: the facing and the stick are turned to the nearer side.
        f32 camera = math::CorrectDeg(m_Player->m_ModelLoads.m_Model->getCamAngle() + 180.0f);
        dir = math::CompareAngle(dir, camera) < 0.0f ? camera + 90.0f : camera - 90.0f;
        if (ctrl->stickOn) {
            if (math::CompareAngle(angle, camera) < 0.0f) {
                angle = camera + 90.0f;
            } else {
                FAKE_BARRIER();  // FAKE: a branch, not a select (docs/FAKES.md).
                angle = camera - 90.0f;
            }
        } else {
            angle = dir;
        }
        ctrl->stickAngle = angle;
    }
    if (!notFalling && !ctrl->stickOn) {
        angle = dir;
    }
    f32 speedMax = m_Player->getMoveSpeedMax();
    f32 speed = 0.0f;
    if (level == 2) {
        speed = speedMax * style->m_StickSpeedScale;
    } else if (level == 1) {
        speed = m_Player->getWalkSpeed() * style->m_StickSpeedScale;
    }
    f32 moveX = 0.0f;
    f32 moveZ = 0.0f;
    f32 frames = m_Player->m_Owner->m_Clock->m_Frames * 0.5f;
    math::Vec3 startPos = m_Player->m_Position;
    speed *= frames;
    bool swim = IsKoopaInWater(m_Player);
    Player* player = m_Player;
    if (swim) {
        // Swimming: the last move, held to the most the style allows, plus the stick's.
        f32 accelRate = KoopaSwimAccelRate(player);
        f32 decelRate = KoopaSwimDecelRate(m_Player);
        f32 maxVel = m_Player->getMoveSpeedMax() * style->m_StickSpeedScale;
        math::Vec3 vel = ctrl->moveVec;
        if (vel.Length() > maxVel) {
            vel.Normalize();
            vel *= maxVel;
        }
        vel *= frames;
        math::Vec3 add = math::Vec3Static::Zero();
        math::MoveDir(add, speed * accelRate, angle);
        vel += add;
        vel.set_y(0.0f);
        if (speed == 0.0f) {
            vel *= decelRate;
        }
        f32 length = vel.Length();
        f32 limit = frames * maxVel;
        if (length > limit) {
            vel.Normalize();
            vel *= limit;
        }
        moveX = vel.get_x();
        moveZ = vel.get_z();
        m_Player->m_MoveSpeed = vel.Length();
    } else {
        if (player->m_Pera->m_Type == chr::PERA_ROLL) {
            math::MoveDir(moveX, moveZ, frames * player->m_MoveSpeed, dir);
        } else if (speed > 0.0f) {
            // How far the stick turns from the facing.
            f32 turn = (angle - dir) * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            if (nn::util::CosEst(turn) <= 0.0f) {
                // Turned back: the move goes the new way at once.
                math::MoveDir(moveX, moveZ, speed, angle);
            } else if (m_Player->isYoshiRide() && g_MoveWork.yoshiTurnKeepsSpeed) {
                f32 yoshiSpeed = m_Player->getMoveSpeedMax();
                if (pouch::g_PouchData->isSlowGo()) {
                    yoshiSpeed = m_Player->getWalkSpeed();
                }
                m_Player->m_MoveSpeed = yoshiSpeed;
            } else {
                // The side part of the stick turns the move; the front part speeds it up.
                math::MoveDir(moveX, moveZ, speed * nn::util::SinEst(turn), dir + 90.0f);
                if (speed > m_Player->m_MoveSpeed) {
                    math::MoveDir(moveX, moveZ, (speed - m_Player->m_MoveSpeed) * nn::util::CosEst(turn), dir);
                }
            }
            if (m_Player->isYoshiRide() && m_Player->m_Dir != angle) {
                m_Player->m_Dir = angle;
            }
        } else {
            // No stick: the move speed runs down.
            m_Player->m_MoveSpeed = std::fmax(m_Player->m_MoveSpeed - 0.02f, 0.0f);
        }
        if (m_Player->m_MoveSpeed > 0.0f) {
            math::MoveDir(moveX, moveZ, frames * m_Player->m_MoveSpeed, dir);
        }
        if (ctrl->pushSpeed > 0.0f) {
            math::MoveDir(moveX, moveZ, (frames + frames) * ctrl->pushSpeed, ctrl->pushDir);
        }
    }
    // The move is recorded, replaced by the slide on slippery ground, and dropped while the ship mode
    // has ended; the roll mode moves the player itself and the push is added to what it moved.
    f32 scale = g_MoveWork.groundMoveScale;
    moveX *= scale;
    moveZ *= scale;
    m_Player->updatePosHistory(frames, math::Vec3(moveX, 0.0f, moveZ));
    u32 material = m_Player->m_HitFootMaterials[0] - 0xb;
    bool slippery = material < 0x39 && ((0x100000000008001ull >> material) & 1) != 0;
    bool onSlide = slippery || collision::dbg::g_DebugFlag.m_SlideAlways;
    bool keep = onSlide && !collision::dbg::g_DebugFlag.m_NoSlide;
    if (keep) {
        math::Vec3 slide = m_Player->m_SlideVecPrev * frames;
        moveX = slide.get_x();
        moveZ = slide.get_z();
    }
    if (moveX != 0.0f && moveZ != 0.0f) {
        m_Player->m_StatusFlags &= ~STATUS_IDLE;
    }
    f32 startX = startPos.get_x();
    f32 startZ = startPos.get_z();
    if (m_Player->m_SystemCtrl->shipModeEnded) {
        moveX = 0.0f;
        moveZ = 0.0f;
    }
    if (m_Player->m_Pera->m_Type == chr::PERA_ROLL) {
        m_Roll.move(m_Player);
        m_Roll.move(m_Player);
        math::Vec3 moved = m_Player->m_Position - startPos;
        moveX = moved.get_x();
        moveZ = moved.get_z();
        if (!IsKoopaInWater(m_Player) && ctrl->pushSpeed > 0.0f) {
            math::MoveDir(moveX, moveZ, (frames + frames) * ctrl->pushSpeed, ctrl->pushDir);
        }
    }
    f32 newX = startX + moveX;
    f32 newZ = startZ + moveZ;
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
        if (m_Player->m_Pera->m_Type == chr::PERA_ROLL && IsMapEki04()) {
            rate = 1.0f;
        }
        limit = limit * rate;
        if (dist > limit) {
            dx = dx * limit / dist;
            dz = dz * limit / dist;
            newX = startX + dx;
            newZ = startZ + dz;
        }
    }
    // The outside power, but not in the slit mode of the paper mode game.
    moveX = (newX - startX) * m_Player->m_StickMoveScale;
    moveZ = (newZ - startZ) * m_Player->m_StickMoveScale;
    f32 stepFrames = m_Player->m_Owner->m_Clock->m_Frames * 0.5f;
    moveX += stepFrames * m_Player->getMovePower().get_x();
    moveZ += stepFrames * m_Player->getMovePower().get_z();
    f32 posX = startX + moveX;
    f32 posZ = startZ + moveZ;
    m_Player->m_Position.set_x(posX);
    m_Player->m_Position.set_z(posZ);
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
    SystemCtrl* ctrl = m_Player->m_SystemCtrl.get();
    // The mesh of relay group 7 the player stands on, if any.
    collision::hit::RelayPoint* relay = collision::hit::GetRelayTable().findKind(7, collision::hit::RELAY_PLACE_MESH);
    math::Vec3 normal;
    if (relay != nullptr) {
        const collision::result::ResultMeshHit* hit = relay->m_Info->GetResult<collision::result::ResultMeshHit>();
        normal = hit != nullptr ? hit->normal : math::Vec3(0.0f, 0.0f, 0.0f);
    } else {
        normal = math::Vec3(0.0f, 0.0f, 0.0f);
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
        if (!(ctrl->downDokanWait > 0.0f)) {
            move *= collision::dbg::g_DebugFlag.m_DownDokanMoveScale;
        } else {
            move = 0.0f;
        }
    }
    f32 halfFrames = frames * 0.5f;
    f32 len = move * g_MoveWork.groundSpeedScale;
    math::Vec3 vec = math::Vec3Static::Zero();
    const math::Vec3& zero = math::Vec3Static::Zero();  // not used; main tests its guard a second time
    if (len > 0.0f) {
        len = halfFrames * len;
    }
    if (len > 0.0f) {
        if (relay != nullptr) {
            // FAKE: the odds (the compiler's own guess is 0.625) only change how the block frequencies are rounded,
            // which decides a tie between the registers of `halfFrames` and `move` (docs/FAKES.md).
            if (__builtin_expect_with_probability(normal.get_y() != 0.0f, 1, 0.7)) {
                // Along the slope: the direction projected onto the mesh's plane.
                math::MoveDir(vec, 1.0f, m_Player->m_Dir);
                // FIXME: the first operand is the constant at 0x7100c372c0 (read as the up axis).
                math::Vec3 side;
                side = math::Vec3(0.0f, 1.0f, 0.0f).Cross(vec);
                vec = side.Cross(normal);
                const math::Vec3& none = math::Vec3Static::Zero();
                if (!vec.Normalize()) {
                    vec = none;
                }
                vec *= len;
            } else {
                math::MoveDir(vec, len, m_Player->m_Dir);
            }
        } else {
            math::MoveDir(vec, len, m_Player->m_Dir);
        }
    }
    m_Player->updatePosHistory(halfFrames, vec);
    Player* player = m_Player;
    // Slippery ground (the foot materials 11, 26 and 67) or the debug switch: the slide instead.
    u32 material = player->m_HitFootMaterials[0] - 0xb;
    bool slippery = material < 0x39 && ((0x100000000008001ull >> material) & 1) != 0;
    bool slide = slippery || collision::dbg::g_DebugFlag.m_SlideAlways;
    bool keep = slide && !collision::dbg::g_DebugFlag.m_NoSlide;
    if (keep) {
        math::Vec3 slideVec = player->m_SlideVecPrev * halfFrames;
        vec = math::Vec3(slideVec.get_x(), vec.get_y(), slideVec.get_z());
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        m_Roll.move(player);
        m_Roll.move(m_Player);
        vec = math::Vec3Static::Zero();
        player = m_Player;
    }
    if (player->m_DisableMoveX[0] && vec.get_x() > 0.0f) {
        vec.set_x(0.0f);
        // FAKE: vec is read again for the second test, not carried over from the first (docs/FAKES.md).
        FAKE_CLOBBER();
    }
    if (player->m_DisableMoveX[1] && vec.get_x() < 0.0f) {
        vec.set_x(0.0f);
    }
    f32 stickScale = player->m_StickMoveScale;
    f32 stepFrames = player->m_Owner->m_Clock->m_Frames * 0.5f;
    vec.set_x(vec.get_x() * stickScale);
    vec.set_z(vec.get_z() * stickScale);
    vec.set_x(vec.get_x() + stepFrames * player->getMovePower().get_x());
    vec.set_z(vec.get_z() + stepFrames * player->getMovePower().get_z());
    if (g_MoveWork.groundMoveLimit < 1.0f) {
        f32 limit = stepFrames * player->getRunSpeed() * g_MoveWork.groundMoveLimit;
        if (vec.Length() > limit) {
            vec.Normalize();
            vec *= limit;
        }
    }
    player = m_Player;
    player->m_Position = player->m_Position + vec;
}

// The horizontal distance from `pos` to `center` (0 if it is not a number).
static inline f32 DownDokanDistance(const math::Vec3& pos, const math::Vec3& center) {
    math::Vec3 p = pos;
    p.set_y(center.get_y());
    return math::Vec3Static::Distance(p, center);
}
// A copy of a shape of the map's collision data.
// FAKE: stands for CBShapeData::Shape's copy constructor (docs/FAKES.md): main copies every member
// but the index, which the implicit copy does not do.
struct ShapeCopy {
    ShapeCopy(const CBShapeData::Shape& o)
        : m_Aabb(o.m_Aabb), m_Obb(o.m_Obb), m_Hull(o.m_Hull), m_Mark(o.m_Mark), m_Attribute(o.m_Attribute),
          m_Group(o.m_Group), m_Name(o.m_Name) {}
    CBShapeData::Aabb* m_Aabb;
    CBShapeData::Obb* m_Obb;
    ConvexHull* m_Hull;
    u32 m_Index;
    u8* m_Mark;
    u64* m_Attribute;
    u16* m_Group;
    std::string m_Name;
};
static inline ShapeCopy GetAabb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetAabb(i);
    return s;
}
// The index of the box `name` of `shapes` (not of its children), or -1.
static inline s32 FindBox(const CBShapeData& shapes, const char* name) {
    if (shapes.m_NameOffsets != nullptr) {
        for (u32 i = 0; i < shapes.m_Aabbs.m_Count; i++) {
            if (strcmp(shapes.m_NamePool + shapes.m_NameOffsets[i], name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

// Finds the down pipe the player stands over: the area box of each down pipe's locate name in
// the map's bounding shapes ("parent/child/box" names are searched through every child); a pipe
// is found when the player is 0.5 to 5 units above the box's centre and within
// CollisionParam::m_DownDokanRadius of it, and left beyond m_DownDokanLeaveRadius.
// 0x7100541e28
void PlayerStateManager::checkArea(Player* player) {
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->downDokanName == "") {
        if (player->m_StopWait->isStop()) {
            return;
        }
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        s32 count = static_cast<s32>(wld::fld::g_Manager->m_MaplinkManager->m_DownDokanCount);
        if (count < 1) {
            return;
        }
        const CBShapeData& shapes = tree->m_MeshData->m_Scene->m_ShapeData;
        for (u32 i = 0; static_cast<s32>(i) < count; i++) {
            bool next = false;  // the box is off or the player is not at its height
            maplink::LinkNode* link = i < wld::fld::g_Manager->m_MaplinkManager->m_DownDokanCount
                                          ? wld::fld::g_Manager->m_MaplinkManager->m_DownDokans[i]
                                          : nullptr;
            if (!IsLinkAlive(link)) {
                continue;
            }
            const char* locate = link->locateOrNull();
            s32 index = -1;
            if (strchr(locate, '/') != nullptr) {
                // A full name: compare it with each box's name.
                bool match = false;
                for (u64 j = 0; !match && shapes.CountAabbs() > j; j++) {
                    ShapeCopy shape = GetAabb(shapes, j);
                    match = shape.m_Name == locate;
                    if (match) {
                        index = static_cast<s32>(j);
                    }
                }
            } else {
                index = FindBox(shapes, locate);
            }
            if (index == -1) {
                continue;
            }
            u32 tooFar = 1;  // at the pipe's height, but not over it
            {
                ShapeCopy shape = GetAabb(shapes, index);
                // FAKE: m_Center is a Float3 in c_b_shape_data.h (wide); main loads the whole vector.
                const math::Vec3& center = *reinterpret_cast<const math::Vec3*>(&shape.m_Aabb->m_Center);
                if (*shape.m_Mark != 0xff || player->m_Position.get_y() - 0.5f < center.get_y() ||
                    player->m_Position.get_y() - 5.0f > center.get_y()) {
                    tooFar = 0;
                    next = true;
                } else if (DownDokanDistance(player->m_Position, center) < g_CollisionParam.m_DownDokanRadius) {
                    // Only the horizontal distance counts.
                    ctrl->downDokanName.assign(locate);
                    ctrl->onDownDokan = true;
                    ctrl->downDokanPos = math::Vec3(center);
                    ctrl->downDokanEntered = true;
                    ctrl->downDokanWait = g_CollisionParam.m_DownDokanWait;
                    tooFar = 0;
                }
            }
            FAKE_VALUE(tooFar);  // FAKE: the flag stays a whole register, tested as `cbnz` (docs/FAKES.md).
            if (tooFar != 0) {
                continue;
            }
            FAKE_BARRIER();  // FAKE: keeps this test in a block of its own (docs/FAKES.md).
            if (!next) {
                break;
            }
        }
        return;
    }
    // A pipe was found: is the player still on it?
    f32 dist = DownDokanDistance(player->m_Position, ctrl->downDokanPos);
    f32 radius = g_CollisionParam.m_DownDokanRadius;
    f32 leave = g_CollisionParam.m_DownDokanLeaveRadius;
    if (ctrl->downDokanEntered && !(dist < leave) && player->m_MoveSpeed != 0.0f) {
        ctrl->downDokanEntered = false;
        ctrl->onDownDokan = false;
    // FAKE: the constant_p test (always true) goes away only in the link; until then the distance test
    // below is not folded with the one above (docs/FAKES.md).
    } else if (!__builtin_constant_p(dist) && dist < leave) {
        ctrl->downDokanEntered = false;
        ctrl->onDownDokan = true;
    } else if (!ctrl->downDokanEntered) {
        ctrl->onDownDokan = false;
    }
    if (!(dist < radius) || player->m_StopWait->isStop()) {
        ctrl->downDokanName.assign("");
        ctrl->onDownDokan = false;
        ctrl->downDokanEntered = false;
        ctrl->downDokanWait = 0.0f;
    }
}

// 0x7100542410
// Normalises `v`; a vector with no length becomes (0, 0, 0) (the select main keeps after the mask).
static inline void NormalizeOrZero(math::Vec3& v) {
    f32 lengthSquared;
    v._v = nn::util::neon::VectorNormalize(&lengthSquared, v._v);
    if (lengthSquared != 0.0f) {
        return;
    }
    v.set_x(0.0f);
    v.set_y(0.0f);
    v.set_z(0.0f);
    v._v = vsetq_lane_f32(0.0f, v._v, 3);
}

void PlayerStateManager::postCollisionCommon() {
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (!m_Player->isDisableMoveStickX()) {
        x = m_Player->m_HitOffsetY;  // FIXME: read as the stick's x (see updateAirStick)
    }
    if (!m_Player->isDisableMoveStickY()) {
        y = m_Player->m_HitOffsetZ;  // FIXME: and its y
    }
    s32 level = getStickLevel(x, y);
    Player* player = m_Player;
    // The stick in the ground plane: its second word along x, its first along z (main's lane order).
    math::Vec3 stick(y, 0.0f, x);
    NormalizeOrZero(stick);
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
        // The slide loses what runs into a wall of normal `normal`: against the stick, as much as
        // the stick points along the slide.
        math::Vec3 slide = m_Player->m_SlideVecPrev;
        const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
        math::Vec3 normal = mesh != nullptr ? mesh->normal : math::Vec3(0.0f, 0.0f, 0.0f);
        NormalizeOrZero(normal);
        f32 into = slide.Dot(normal);
        if (level != 0) {
            math::Vec3 dir = slide;
            NormalizeOrZero(dir);
            into *= std::fabs(stick.Dot(dir));
        }
        if (into < 0.0f) {
            math::Vec3 rest = slide - normal * into;
            Player* owner = m_Player;
            owner->m_SlideVecPrev = rest.XZ();
            owner->m_SlideVec = rest.XZ();
        }
    }
    player = m_Player;
    // The slippery grounds (materials 11, 26 and 67), or any ground when the setting says so.
    u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - 11;
    bool ice = material < 57 && ((0x100000000008001ull >> material) & 1) != 0;
    collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
    bool slide = ice || flags.m_SlideAlways;
    bool keep = slide && !flags.m_NoSlide;
    // FAKE: FAKE_ORDER_FLAG keeps the or as airborne | rising (Reassociate otherwise puts the
    // later-loaded rising flag first; main `orr w10, w11, w10`). docs/FAKES.md.
    if (keep && (player->m_SlideWithStick || level == 0) &&
        !(FAKE_ORDER_FLAG(player->m_HitObj->m_Airborne) | player->m_HitObj->m_Rising)) {
        player->m_MoveSpeed = 0.0f;
        f32 speed = m_Player->m_SlideVecPrev.Length();
        flags.m_Friction = speed < flags.m_SlideFastSpeed ? flags.m_SlideFriction : flags.m_SlideFrictionFast;
    }
}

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
    std::string& own = this->name;
    bool take;
    // FAKE: branch weight. Main lays the `take = false` block out before this reset (docs/FAKES.md).
    if ((!stopped || restarting) && __builtin_expect_with_probability(request, 1, 0.7) == 0) {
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
        take = (flags & STOP_WAIT_DEFER) != 0 && std::string_view(own) == name;
    }
    // Another script's stop: the player is put in the stop state at once.
    if (as::Context* own = context.get()) {
        if (!restarts.empty() && std::find_if(restarts.begin(), restarts.end(), [own](StopRestart& other) {
                return other.context.get() != nullptr && other.context.get() != own;
            }) != restarts.end()) {
            player->m_StateManager->change(STATE_STOP);
        }
    }
    if (!take) {
        return false;
    }
    stopFrames = 0;
    sys::SetSystemFlag(sys::SYSTEM_FLAG_STOP, true);
    restarting = false;
    own.assign(name.data(), name.size());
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
    if ((player->m_Flags->event & 2) == 0 && (player->m_Flags->event & 4) == 0 && priority != 800 && name != "npc_encount" && name != "Encount Stop") {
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

// 0x7100543128
void StopWait::update(Player* player) {
    StopWait* stop = player->m_StopWait.get();
    // A requested stop starts once the player may stop.
    if (stop->request && !stop->stopped && (stop->flags & STOP_WAIT_DEFER) == 0) {
        bool wait = false;
        if ((stop->flags & STOP_WAIT_STATE) != 0) {
            wait = player->isModeChange();
            if (!wait) {
                bool special = false;
                if (State* current = player->getStateManager()->m_Current) {
                    special = (current->m_Id == STATE_KAITEN_HAMMER_START) | (current->m_Id == STATE_JABARA_JUMP);
                }
                wait = special | ((player->m_Flags->action & 6) != 0);
            }
        }
        if (!wait && ((stop->flags & STOP_WAIT_LANDING) == 0 || (player->m_StatusFlags & chr::STATUS_GROUND) != 0)) {
            if ((stop->flags & STOP_WAIT_STATE) == 0) {
                player->getStateManager()->m_Current->m_Locked = false;
            }
            stop->partyAbilityStop = player->getStateManager()->m_Current->m_Id == STATE_PARTY_ABILITY;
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
        bool water = false;
        if (player->m_Koopa2D) {
            math::Vec3 pos = player->m_Position;
            water = !col::FindHitShape("BB_Water", pos, 0.0f).empty();
        }
        PlayerStateManager* manager = player->getStateManager();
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
