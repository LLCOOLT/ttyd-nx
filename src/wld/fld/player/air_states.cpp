// The state of the player falling or in the air (wld::fld::player::state::AirDown). AirUp has a unit of its
// own (state/air_up.cpp).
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
#include "player_local.h"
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

namespace wld {
namespace fld {
namespace player {
namespace state {

/** Starts the fall from where Mario is. */
void AirDown::enter(Player* player) {
    u32 statusFlags = player->m_StatusFlags;
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    math::Vec3 pos = player->m_Position;
    g_MoveWork.fallStartPos = pos;

    if (!player->isAnime("下から叩く") && !player->isAnime("紙解除")) {
        // FAKE: keeps SimplifyCFG from folding the airborne test into the second isAnime's result,
        // so jump threading sends both of its false paths straight to the test.
        FAKE_BARRIER_VOLATILE();
        if (!(statusFlags & chr::STATUS_AIRBORNE)) {
            if (player->isYoshiRide() &&
                pouch::g_PouchData->isSlowGo()) {
                player->changeAnime("乗せてふんばりノロノロ", 0, 0.0f, false, false);
            } else if (!player->m_FixAnime) {
                player->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
            }
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->setSubModelAnime("ジャンプ下り", true);
    }

    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_FALL;
    player->m_HitObj->m_Rising = false;
    chr::HitObj* hit = player->m_HitObj;
    hit->isResolved = false;
    hit->m_Airborne = true;
    hit->pushCount = 0;
    hit->clearPushes();

    const chr::JumpData* jump = player->m_Jump.data;
    std::memcpy(player->m_Jump.params, jump->fallParams, sizeof(player->m_Jump.params));
    player->m_Jump.falling = true;
    player->m_Jump.step = 0.0f;
    m_Time = 0.0f;
    player->m_FallStartY = (statusFlags & chr::STATUS_AIRBORNE) ? player->m_Position.get_y() + 5.0f
                                                                : player->m_Position.get_y();
    m_Once = false;
}

/** The body stood on the ground `frames` frames ago; with 0, it stands there now. */
static inline bool IsHitObjOnGround(const chr::HitObj& hit, const s32& frames) {
    if (frames != 0) {
        return ((hit.groundHistory >> (frames - 1)) & 1) != 0;
    }
    return !(hit.m_Airborne || hit.m_Rising);
}

/** Whether two animation names are the same. */
static inline s32 IsSameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return 0;
    }
    return a.compare(b) == 0;
}

/** The fall started in the walk or run state (Player::m_FallFromWalk). */
static inline bool IsFallFromWalk(const Player* player) {
    return player->m_FallFromWalk;
}

/**
 * In the air and falling faster than MoveWork::jumpFallSpeed. Not static: a file-local helper gets
 * the speed as a value, and the compare then takes its operands the other way round.
 */
inline bool IsFallingFast(const Player& player) {
    return (player.m_StatusFlags & chr::STATUS_AIRBORNE) && player.m_Jump.params[0] < g_MoveWork.jumpFallSpeed;
}

/** Mario's height. */
static inline f32 GetPositionY(const Player* player) {
    return player->m_Position.get_y();
}

/** Puts the player at the origin, keeping the last set position as the previous one. */
static inline void PlaceAtOrigin(Player* player) {
    math::Vec3 setPos = player->m_SetPos;
    player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
    player->m_SetPosPrev = setPos;
}

/** Bowser's feet are in the water of a 2D stage ("BB_Water"). */
static inline bool IsKoopaFeetInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    math::Vec3 pos = player->m_Position;
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

/** The same at his height scaled by MoveWork::koopaWaterCheckScale. */
static inline bool IsKoopaBodyInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    math::Vec3 base = player->m_Position;
    PlayerStyle* style = player->m_Style.get();
    f32 height = style->m_HitSize.get_y() * 2.0f + style->m_HitOffsetY;
    math::Vec3 pos = base + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

/** Moves Mario by the fall and the stick. A menu ends the fall. */
void AirDown::update(Player* player) {
    if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
        player->m_Flags->action &= ~ACTION_JUMP;
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->getStateManager()->updateAirStick();
    if (IsFallFromWalk(player)) {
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
        if (!IsHitObjOnGround(*player->m_HitObj, jump->groundFrames)) {
            player->m_FallFromWalk = false;
            player->m_HitObj->fallFromWalk = false;
        }
        if (!(player->m_Flags->event & EVENT_NG_FALL_JUMP) && player->getStateManager()->isStartJump() &&
            !(player->m_StatusFlags & chr::STATUS_NO_HIT_MAP)) {
            if (IsHitObjOnGround(*player->m_HitObj, jump->groundFrames)) {
                player->getStateManager()->change(STATE_JUMP, false);
                player->m_Flags->action |= ACTION_MODE_CHANGE;
            }
        }
    }
    bool isJump = IsSameName(player->m_ModelLoads.m_AnimeNames[0].c_str(), "ジャンプ");
    if (IsFallingFast(*player) && isJump) {
        player->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
    }
    f32 damping = g_MoveWork.heightDamping;
    if (damping != 0.0f && std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) != "隙間入る上") {
        player->changeAnime("隙間入る上", 0, 0.0f, false, false);
    } else if (damping == 0.0f && std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "隙間入る上") {
        player->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
    }
    f32 rate = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    f32 time = rate + m_Time;
    m_Time = time;
    f32 y = GetPositionY(player);
    f32 bottom;
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        bottom = tree->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
    }
    if (time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.fallProof) {
        PlaceAtOrigin(player);
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->setPos(player->m_Position);
        }
        if (player->m_GroundInfo != nullptr) {
            player->m_GroundInfo->isResolved = false;
        }
        m_Time = 0.0f;
    }
    bool start = player->getStateManager()->isStartHipAttack();
    u32 disabled = player->m_Key.disabled;
    if (start) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Key.keys.trigger & BUTTON_HIP_ATTACK) && !(disabled & BUTTON_HIP_ATTACK)) {
        player->m_FailedHipAttack = true;
    }
    if (IsKoopaFeetInWater(player) && !m_Once) {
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
    if (IsKoopaBodyInWater(player)) {
        player->m_StateManager->change(STATE_WATER_DOWN);
    }
    f32 curY = player->m_Position.get_y();
    if (curY - g_MoveWork.fallStartPos.get_y() > 0.0f || pouch::g_PouchData->side != 0) {
        g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    } else if (g_MoveWork.waterBaseY >= curY) {
        if (player->isYoshiRide()) {
            g_MoveWork.jumpPowerNow -= g_MoveWork.jumpPowerSubYoshi;
        } else {
            g_MoveWork.jumpPowerNow -= g_MoveWork.jumpPowerSub;
        }
    }
    g_MoveWork.fallStartPos = math::Vec3(player->m_Position);
}

/** Mario lands. On slippery ground he keeps sliding. */
void AirDown::postCollision(Player* player) {
    if (player->isOnGround()) {
        player->m_Flags->action &= ~ACTION_JUMP;
        player->m_StateManager->change(STATE_STAY);
        if (player->m_Pera->m_Type != chr::PERA_DOT) {
            player->updateDispModel(false);
        }
        // The slippery grounds keep the slide of the last frames.
        u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - 11;
        bool ice = material < 57 && ((0x100000000008001ull >> material) & 1) != 0;
        collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
        bool slide = ice || flags.m_SlideAlways;
        bool keep = slide && !flags.m_NoSlide;
        if (!player->m_NoLandSlide && keep) {
            math::Vec3 move;
            if (player->m_MoveHistory.empty()) {
                move._v = math::Vec3Static::Zero()._v;
            } else {
                auto it = player->m_MoveHistory.begin();
                auto end = player->m_MoveHistory.end();
                move._v = math::Vec3Static::Zero()._v;
                for (; it != end; ++it) {
                    move = move + *it;
                }
                move._v = (move / static_cast<f32>(player->m_MoveHistory.size()))._v;
            }
            f32 speed = move.Length();
            f32 scale = 0.1f;
            if (speed > 0.1f) {
                scale = intplGetValue(2, 0.3f, 1.0f, speed, player->getRunSpeed());
            }
            player->setSlideVec(player->m_SlideVecPrev * scale);
        }
    }
    player->getStateManager()->postCollisionCommon();
}

AirDown::AirDown(const char* name, s32 id) : State(name, id) {}

/** Forgets where the fall began. */
void AirDown::exit(Player* player) {
    player->m_FallFromWalk = false;
    if (player->m_HitObj != nullptr) {
        player->m_HitObj->fallFromWalk = false;
    }
    player->m_SystemCtrl->fallLimitY = std::numeric_limits<f32>::infinity();
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
