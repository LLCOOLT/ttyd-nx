// wld::fld::player::state::AirDown and AirUp: their own unit in main (0x7100515fc0-0x7100518400; the
// unit's basic_string throw stub and AirUp's std::function members end it). Split from player.cpp; helpers shared with player.cpp are in player_local.h.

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

// 0x7100515fc0
void AirDown::enter(Player* player) {
    u32 statusFlags = player->m_StatusFlags;
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    math::Vec3 pos = player->m_Position;
    g_MoveWork.fallStartPos = pos;

    if (!player->isAnime("下から叩く") && !player->isAnime("紙解除")) {
        // FAKE: keeps SimplifyCFG from folding the airborne test into the second isAnime's result,
        // so jump threading sends both of its false paths straight to the test (FAKES.md).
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
    for (s32 i = 0; i < 5; i++) {
        hit->pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }

    const chr::JumpData* jump = player->m_Jump.data;
    std::memcpy(player->m_Jump.params, jump->fallParams, sizeof(player->m_Jump.params));
    player->m_Jump.falling = true;
    player->m_Jump.step = 0.0f;
    m_Time = 0.0f;
    player->m_FallStartY = (statusFlags & chr::STATUS_AIRBORNE) ? player->m_Position.get_y() + 5.0f
                                                                : player->m_Position.get_y();
    m_Once = false;
}

// The body stood on the ground `frames` frames ago; with 0, it stands there now.
static inline bool IsHitObjOnGround(const chr::HitObj& hit, const s32& frames) {
    if (frames != 0) {
        return ((hit.groundHistory >> (frames - 1)) & 1) != 0;
    }
    return !(hit.m_Airborne || hit.m_Rising);
}

// Whether two animation names are the same, as an int: main tests the result with `cbz w`, where a
// bool result gives `eor; tbnz`.
static inline s32 IsSameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return 0;
    }
    return a.compare(b) == 0;
}

// The fall started in the walk or run state (Player::m_FallFromWalk).
static inline bool IsFallFromWalk(const Player* player) {
    return player->m_FallFromWalk;
}

// In the air and falling faster than MoveWork::jumpFallSpeed. Not static: a file-local helper gets
// the speed as a value, and the compare then takes its operands the other way round.
inline bool IsFallingFast(const Player& player) {
    return (player.m_StatusFlags & chr::STATUS_AIRBORNE) && player.m_Jump.params[0] < g_MoveWork.jumpFallSpeed;
}

static inline f32 GetPositionY(const Player* player) {
    return player->m_Position.get_y();
}

// Puts the player at the origin, keeping the last set position as the previous one.
static inline void PlaceAtOrigin(Player* player) {
    math::Vec3 setPos = player->m_SetPos;
    player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
    player->m_SetPosPrev = setPos;
}

// Bowser's feet are in the water of a 2D stage ("BB_Water").
static inline bool IsKoopaFeetInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    math::Vec3 pos = player->m_Position;
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

// The same at his height scaled by MoveWork::koopaWaterCheckScale.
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
        if (!(player->m_Flags->event & 0x400000) && player->getStateManager()->isStartJump() &&
            !(player->m_StatusFlags & chr::STATUS_NO_HIT_MAP)) {
            if (IsHitObjOnGround(*player->m_HitObj, jump->groundFrames)) {
                player->getStateManager()->change(STATE_JUMP, false);
                player->m_Flags->action |= 0x40;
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
    if (time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.collideSilhouette) {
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
    u32 disabled = player->m_DisabledButtons;
    if (start) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Buttons & BUTTON_HIP_ATTACK) && !(disabled & BUTTON_HIP_ATTACK)) {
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

// 0x7100516f64
void AirUp::update(Player* player) {
    player->getStateManager()->updateHeight();
    if (!player->isJumpStandData() &&
        !(hid::g_Manager->m_PadHold & KEY_JUMP) && !player->m_Jump.started) {
        f32 boundAdd = player->m_Jump.data->boundAdd;
        player->m_Jump.started = true;
        player->m_Jump.params[0] = std::max(boundAdd + player->m_Jump.params[0], 0.0f);
    }
    if (m_JabaraTime >= 0.0f) {
        m_JabaraTime += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (m_JabaraTime > 30.0f) {
            const chr::JumpData* data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_Jump.data = data;
            std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
            player->m_Jump.step = 0;
            player->m_Jump.falling = true;
        }
    }
    player->getStateManager()->updateStickMove();
    player->getStateManager()->updateAirStick();
    if (*reinterpret_cast<const u8*>(&player->getStateManager()->m_Player->m_Jump.falling) == 1) {
        if (std::strcmp(player->m_Jump.data->name, "mario_jabarajump") == 0) {
            player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
        }
        player->m_StateManager->change(STATE_AIR_DOWN);
    }
    bool start = player->getStateManager()->isStartHipAttack();
    u32 disabled = player->m_DisabledButtons;
    if (start) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Buttons & BUTTON_HIP_ATTACK) && !(disabled & BUTTON_HIP_ATTACK)) {
        player->m_FailedHipAttack = true;
    }
}

// 0x7100517258
void AirUp::postCollision(Player* player) {
    collision::hit::RelayPoint* found1 = nullptr;
    for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[1]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == 1) {
            found1 = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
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
    if (!player->isAnime("下から叩く") && collision::hit::GetRelayTable().findKind(1, 0) != nullptr) {
        if (!player->changeAnime("下から叩く", 0, 0.0f, false, false)) {
            player->m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
        }
        player->m_StatusFlags |= 0x400;
    }
    if (player->m_Koopa2D) {
        collision::hit::RelayPoint* found11 = nullptr;
        for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[11]; point != nullptr; point = point->m_Next) {
            if (point->m_Info->m_Group == 11) {
                found11 = point;
                if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                    break;
                }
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
    for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[9]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == 9) {
            found9 = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    bool hitGrab = false;
    math::Vec3 grabPos;
    if (found9 != nullptr && std::string_view(player->m_Jump.data->name) == "mario_jabarajump") {
        // The point is looked up again; its mesh tells a bar to grab (bit 52) from a wall to fall
        // down from (bit 34).
        collision::hit::RelayPoint* point9 = nullptr;
        for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[9]; point != nullptr;
             point = point->m_Next) {
            if (point->m_Info->m_Group == 9) {
                point9 = point;
                if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                    break;
                }
            }
        }
        const collision::result::ResultMeshHit* mesh =
            point9->m_Info->GetResult<collision::result::ResultMeshHit>();
        const collision::result::ResultMeshHit* wallMesh;
        if (mesh != nullptr && (mesh->flags & (1ull << 52)) != 0) {
            const collision::result::ResultMeshHit* barMesh =
                point9->m_Info->GetResult<collision::result::ResultMeshHit>();
            grabPos = barMesh != nullptr ? barMesh->pos : math::Vec3(0.0f, 0.0f, 0.0f);
            hitGrab = true;
        } else if ((wallMesh = point9->m_Info->GetResult<collision::result::ResultMeshHit>()) == nullptr ||
                   (wallMesh->flags & (1ull << 34)) == 0) {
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
        CollisionResult result;
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 17; i++) {
            const math::Vec3& offset = *reinterpret_cast<const math::Vec3*>(&s_Offsets[i]);
            math::Vec3 start = player->m_Position + offset;
            math::Vec3 end = player->m_Position + math::Vec3(0.0f, height, 0.0f) + offset;
            if (g_CollisionScene->checkSegment(&result, CollisionSegment(start, end), nullptr)) {
                if ((result.m_Hit.m_Attribute & (1ull << 52)) != 0) {
                    grabPos = result.m_Hit.m_Pos;
                    hitGrab = true;
                    break;
                }
            }
        }
    }
    if (hitGrab) {
        std::string_view shape = col::FindHitShape("BB_Grab", grabPos, 0.0f);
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
    player->getStateManager()->postCollisionCommon();
}

AirDown::AirDown(const char* name, s32 id) : State(name, id) {}

AirUp::AirUp(const char* name, s32 id) : State(name, id) {}

void AirDown::exit(Player* player) {
    player->m_FallFromWalk = false;
    if (player->m_HitObj != nullptr) {
        player->m_HitObj->fallFromWalk = false;
    }
    player->m_SystemCtrl->fallLimitY = std::numeric_limits<f32>::infinity();
}

void AirUp::enter(Player* player) {
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    if (!player->isAnime("紙解除")) {
        player->changeAnime("ジャンプ", 0, 0.0f, false, false);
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

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
