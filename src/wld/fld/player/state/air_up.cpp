// The state of the player rising from a jump.

#include "types.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>

#include "collision/hit/relay_point.h"
#include "gfx/cam/viewproj.h"
#include "global/c_collision_scene.h"
#include "msg/message.h"
#include "math/vector.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "ui/hud/hud.h"
#include "wld/manager.h"

#include "../player_local.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

AirUp::AirUp(const char* name, s32 id) : PlayerState(name, id) {}

/** Starts the way up of a jump. */
void AirUp::enter(Player* player) {
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    if (!player->isAnime("紙解除")) {
        player->changeAnime("ジャンプ", 0, 0.0f, false, false);
    }
    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->setSubModelAnime("ジャンプ", true);
    }
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    player->m_SystemCtrl->downDokanWait = 0.0f;
}

/** Moves Mario up; letting go of the button ends the jump early, the top starts the fall. */
void AirUp::update(Player* player) {
    player->getStateManager()->updateHeight();
    if (!player->isJumpStandData() &&
        !(hid::g_Manager->m_PadHold & hid::PAD_A) && !player->m_Jump.started) {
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
    // FAKE: the flag is compared as a byte.
    if (*reinterpret_cast<const u8*>(&player->getStateManager()->m_Player->m_Jump.falling) == 1) {
        if (std::strcmp(player->m_Jump.data->name, "mario_jabarajump") == 0) {
            player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
        }
        player->m_StateManager->change(STATE_AIR_DOWN);
    }
    bool start = player->getStateManager()->isStartHipAttack();
    u32 disabled = player->m_Key.disabled;
    if (start) {
        player->m_StateManager->change(STATE_HIP_ATTACK);
    } else if ((player->m_Key.keys.trigger & KEY_HIP_ATTACK) && !(disabled & KEY_HIP_ATTACK)) {
        player->m_FailedHipAttack = true;
    }
}

/** What the jump meets: a pipe to hang on to, water, a ceiling. */
void AirUp::postCollision(Player* player) {
    math::Vec3 grabPos(0.0f, 0.0f, 0.0f);
    collision::hit::RelayPoint* headHit = nullptr;
    for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[collision::hit::HIT_PLACE_HEAD];
         point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == collision::hit::HIT_PLACE_HEAD) {
            headHit = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    if (headHit != nullptr && !(player->isJumpStandData() &&
                                headHit->getObjType() == collision::hit::HITOBJTYPE_AREA)) {
        g_MoveWork.waterRange = 0.0f;
        if (!col::FindHitShape("BB_HIT_FALL", math::Vec3(player->m_Position), 0.0f).empty()) {
            std::memcpy(player->m_Jump.params, player->m_Jump.data->fallParams,
                        sizeof(player->m_Jump.params));
            player->m_Jump.falling = true;
            player->m_Jump.step = 0.0f;
            player->m_FallFromWalk = false;
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->fallFromWalk = false;
            }
        }
    }
    if (!player->isAnime("下から叩く") &&
        collision::hit::GetRelayTable().findObjType(collision::hit::HIT_PLACE_HEAD,
                                                    collision::hit::HITOBJTYPE_MOBJ) != nullptr) {
        if (!player->changeAnime("下から叩く", 0, 0.0f, false, false)) {
            player->m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
            player->m_StatusFlags |= chr::STATUS_NO_HIP_ATTACK;
        }
    }
    if (player->m_Koopa2D) {
        collision::hit::RelayPoint* knockUp = nullptr;
        for (collision::hit::RelayPoint* point =
                 collision::hit::GetRelayTable().m_Lists[collision::hit::HIT_PLACE_KNOCKUP];
             point != nullptr;
             point = point->m_Next) {
            if (point->m_Info->m_Place == collision::hit::HIT_PLACE_KNOCKUP) {
                knockUp = point;
                if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                    break;
                }
            }
        }
        if (knockUp != nullptr && player->getKoopa2DLevel() != 3) {
            std::memcpy(player->m_Jump.params, player->m_Jump.data->fallParams,
                        sizeof(player->m_Jump.params));
            player->m_Jump.step = 0.0f;
            player->m_Jump.falling = true;
        }
    }
    collision::hit::RelayPoint* ceiling = nullptr;
    for (collision::hit::RelayPoint* point = collision::hit::GetRelayTable().m_Lists[collision::hit::HIT_PLACE_ONCEIL];
         point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == collision::hit::HIT_PLACE_ONCEIL) {
            ceiling = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    bool hitGrab = false;
    if (ceiling != nullptr && player->isJabaraJumpData()) {
        // The point is looked up again; its mesh tells a bar to grab from a ceiling
        // that ends the jump with a plain fall; any other flattens Mario.
        collision::hit::RelayPoint* ceilingPoint = nullptr;
        for (collision::hit::RelayPoint* point =
                 collision::hit::GetRelayTable().m_Lists[collision::hit::HIT_PLACE_ONCEIL];
             point != nullptr;
             point = point->m_Next) {
            if (point->m_Info->m_Place == collision::hit::HIT_PLACE_ONCEIL) {
                ceilingPoint = point;
                if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                    break;
                }
            }
        }
        const collision::result::ResultMeshHit* mesh =
            ceilingPoint->m_Info->GetResult<collision::result::ResultMeshHit>();
        const collision::result::ResultMeshHit* wallMesh;
        if (mesh != nullptr && (mesh->flags & ATTRIBUTE_JABARA_GRAB_SOLID) != 0) {
            const collision::result::ResultMeshHit* barMesh =
                ceilingPoint->m_Info->GetResult<collision::result::ResultMeshHit>();
            grabPos = barMesh != nullptr ? barMesh->pos : math::Vec3(0.0f, 0.0f, 0.0f);
            hitGrab = true;
        } else if ((wallMesh = ceilingPoint->m_Info->GetResult<collision::result::ResultMeshHit>()) == nullptr ||
                   (wallMesh->flags & COL_FLAG_JABARA_FALL) == 0) {
            player->m_StateManager->change(STATE_JABARA_HIT_FALL);
        } else {
            const chr::JumpData* data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_Jump.data = data;
            std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
            player->m_Jump.falling = true;
            player->m_Jump.step = 0.0f;
            player->m_StateManager->change(STATE_AIR_DOWN);
            gfx::cam::Shake* shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
            shake->m_Channels[0].m_Width = 0.1f;
            shake->m_Channels[0].m_Height = 0.1f;
            shake->m_Channels[0].m_Count = 6.0f;
            shake->m_Channels[0].m_Frames = 6.0f;
            shake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
        }
    }
    if (!hitGrab && player->isJabaraJumpData()) {
        // The places around Mario where a spring jump looks for a bar to hang on to.
        static constexpr float32x4_t s_Offsets[17] = {
            {0.0f, 0.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, -0.25f, 0.0f},
            {0.0f, 0.0f, 0.25f, 0.0f},
            {0.0f, 0.0f, -0.5f, 0.0f},
            {0.0f, 0.0f, 0.5f, 0.0f},
            {0.0f, 0.0f, -0.75f, 0.0f},
            {0.0f, 0.0f, 0.75f, 0.0f},
            {0.0f, 0.0f, -1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f, 0.0f},
            {0.0f, 0.0f, -1.25f, 0.0f},
            {0.0f, 0.0f, 1.25f, 0.0f},
            {0.0f, 0.0f, -1.5f, 0.0f},
            {0.0f, 0.0f, 1.5f, 0.0f},
            {0.0f, 0.0f, -1.75f, 0.0f},
            {0.0f, 0.0f, 1.75f, 0.0f},
            {0.0f, 0.0f, -2.0f, 0.0f},
            {0.0f, 0.0f, 2.0f, 0.0f},
        };
        f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
        math::Vec3 bottom = player->m_Position;
        math::Vec3 top = player->m_Position + math::Vec3(0.0f, height, 0.0f);
        CollisionResult result;
// Kept (possibly original): the loop is unrolled in the game.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 17; i++) {
            // FAKE: the table holds the SDK's vectors, so that it is a constant.
            const math::Vec3& offset = *reinterpret_cast<const math::Vec3*>(&s_Offsets[i]);
            CollisionSegment segment(bottom + offset, top + offset);
            if (g_CollisionScene->checkSegment(&result, segment, nullptr)) {
                if ((result.m_Hit.m_Attribute & ATTRIBUTE_JABARA_GRAB_SOLID) != 0) {
                    grabPos = result.m_Hit.m_Pos;
                    hitGrab = true;
                    break;
                }
            }
        }
    }
    if (hitGrab) {
        std::string bar(fld::g_Manager->m_ColManager->findHitShape("BB_Grab", grabPos, 0.0f));
        if (!bar.empty()) {
            math::Vec3 boundPos = fld::g_Manager->m_ColManager->getBoundingShapePos(bar);
            math::Vec3 boundSize = fld::g_Manager->m_ColManager->getBoundingShapeSize(bar);
            // The player is held on the bar, 1.2 away from its ends.
            f32 halfX = boundSize.get_x() - 1.2f;
            f32 x = grabPos.get_x();
            f32 low = boundPos.get_x() - halfX;
            f32 high = boundPos.get_x() + halfX;
            x = std::fmax(x, low);
            x = std::fmin(x, high);
            grabPos.set_x(x);
            bool spin = std::strcmp(player->m_ModelLoads.m_AnimeNames[0].c_str(), "バーにつかまって回転") != 0;
            PlayerStateManager* manager = player->getStateManager();
            if (spin) {
                manager->setStyleChange("バーにつかまって回転", "通常", "通常", []() {});
                player->playSE("SE_MAR_Rod_Catch", 1.0f, 0.0f);
            } else {
                manager->setStyleChange("バーにつかまる", "通常", "通常", []() {});
            }
            static_cast<StyleChange*>(player->m_StateManager->m_States[STATE_STYLE_CHANGE].get())->m_NextId = STATE_JABARA_GRAB;
            player->m_StateManager->change(STATE_STYLE_CHANGE);
            player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_AIR_MASK | chr::STATUS_AIRBORNE)) | chr::STATUS_GROUND;
            f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
            player->m_Position = math::Vec3(grabPos.get_x(), boundPos.get_y() - height, boundPos.get_z()) +
                                 math::Vec3(0.0f, -0.5f, 0.0f);
            static_cast<JabaraGrab*>(player->m_StateManager->m_States[STATE_JABARA_GRAB].get())->m_BarShape = bar;
            player->m_Direction.m_CorrectAngle = 0.0f;
        }
    }
    player->getStateManager()->postCollisionCommon();
}

/** Ends the spring jump's time. */
void AirUp::exit(Player* player) {
    g_MoveWork.waterRange = 0.0f;
    m_JabaraTime = -1.0f;
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
