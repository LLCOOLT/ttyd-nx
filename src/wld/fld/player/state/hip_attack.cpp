// The hip attack (wld::fld::player::state::HipAttack).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "gfx/camera.h"
#include "gfx/cam/viewproj.h"
#include "gfx/lct/locator.h"
#include "global/c_collision_scene.h"
#include "script/game.h"
#include "math/interp.h"
#include "nn/os/os_Tick.h"
#include "sys/time/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/fld/player/activate_shape.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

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
namespace state {

// The hip attack's fall speed outside Bowser's 2D stages.
static const f32 HIP_ATTACK_FALL_SPEED = -2.4f;

// The player's jump.
static chr::Jump& GetJump(Player* player) {
    return player->m_Jump;
}

// The collision object starts its fall: no push, nothing resolved.
static void ResetHitObjForFall(Player* player) {
    player->m_HitObj->m_Rising = false;
    chr::HitObj* hit = player->m_HitObj;
    hit->isResolved = false;
    hit->m_Airborne = true;
    hit->pushCount = 0;
    for (math::Vec3& push : hit->pushes) {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
    }
}

// Lowers the "Export" bone by `offset` (0 puts it back).
static void SetExportOffset(Player* player, f32 offset, bool enable) {
    gfx::lct::Locator* locator = FindLocator(player, "Export");
    if (locator != nullptr) {
        locator->m_Translate->setY(offset);
        locator->m_IsEnabled = enable;
    }
}

// 0x71008e1270
void HipAttack::enter(Player* player) {
    player->setDirFromCamera(true);
    player->changeAnime("クルリンジャンプ開始", 0, 0.0f, false, false);
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = true;
    hit->isResolved = false;
    for (math::Vec3& push : hit->pushes) {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    hit->pushCount = 0;
    player->m_HitObj->m_Airborne = false;
    player->m_HitObj->hipAttack = true;
    player->m_Direction.m_CorrectAngle = 0.0f;
    m_Step = 0;
    m_Time = 0;
    m_NoSave = false;
    m_YSaved = false;
    m_PassedSavedY = false;
    m_SavedY = 0.0f;
    m_Speed = m_StartSpeed;
    gfx::lct::Locator* locator = FindLocator(player, "Export");
    if (locator != nullptr) {
        locator->m_IsEnabled = true;
        locator->m_Translate->setY(m_Speed - m_SpeedMax);
        player->m_Position = player->m_Position + math::Vec3(0.0f, m_SpeedMax, 0.0f);
    }
    m_WaitTime = 0.0f;
    player->m_SucceededHipAttackNow = true;
}

// 0x71008e13b4
void HipAttack::update(Player* player) {
    m_Time += nn::os::ConvertToTimeSpan(sys::time::g_TimeManager->m_Timers[1].m_DeltaTicks).GetMilliSeconds();
    switch (m_Step) {
    case 0: {
        // In the air: the model rises to its height, then the fall starts.
        s64 wait = player->m_Koopa2D ? static_cast<s32>(GetParameter("KOOPA2D_HIPATTACK_AIR_WAIT", 0)->m_Float) : 400;
        if (m_Speed < m_SpeedMax) {
            m_Speed = std::fmin(m_Speed + m_SpeedAdd, m_SpeedMax);
            gfx::lct::Locator* locator = FindLocator(player, "Export");
            if (locator != nullptr) {
                locator->m_Translate->setY(m_Speed - m_SpeedMax);
            }
        }
        if (m_Time > wait) {
            SetExportOffset(player, 0.0f, false);
            m_Time = 0;
            m_Step = 1;
            ResetHitObjForFall(player);
            const chr::JumpData* data = player->m_Jump.data;
            std::memcpy(&player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
            player->m_Jump.falling = true;
            player->m_Jump.step = 0;
            GetJump(player).skipTo(player->m_Koopa2D ? GetParameter("KOOPA2D_HIPATTACK_FALL_SPEED", 0)->m_Float
                                                     : HIP_ATTACK_FALL_SPEED);
            player->changeAnime("クルリンジャンプ落下中", 0, 0.0f, false, false);
        }
        break;
    }
    case 1:
        // Falling.
        player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_FALL;
        player->getStateManager()->updateHeight();
        player->getStateManager()->updateHeight();
        if (player->m_Koopa2D) {
            // Bowser sinks into the 2D stages' water.
            PlayerStyle* style = player->m_Style.get();
            f32 sizeY = style->m_HitSize.get_y();
            f32 offsetY = style->m_HitOffsetY;
            math::Vec3 playerPos = player->m_Position;
            math::Vec3 checkPos =
                playerPos + math::Vec3(0.0f, g_MoveWork.koopaWaterCheckScale * (offsetY + sizeY * 2.0f), 0.0f);
            if (!fld::col::FindHitShape("BB_Water", checkPos, 0.0f).empty()) {
                player->m_StateManager->change(STATE_WATER_DOWN);
                break;
            }
        }
        break;
    case 2: {
        // Landed: the impact.
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
        if (!player->m_InDamageEvent && !Player::isRunning(player->m_DamageEvent) &&
            !Player::isRunning(player->m_SystemCtrlEvent)) {
            player->changeAnime("クルリンジャンプ着地", 0, 0.0f, false, false);
        }
        if (player->getStateManager()->canHammerHitEffect()) {
            gfx::cam::Shake* cameraShake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
            cameraShake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
            cameraShake->m_Channels[0].m_Width = 0.1f;
            cameraShake->m_Channels[0].m_Height = 0.1f;
            cameraShake->m_Channels[0].m_Count = 6.0f;
            cameraShake->m_Channels[0].m_Frames = 6.0f;
        }
        // The two cylinders the impact hits with.
        {
            collision::shape::AACylinder shake;
            shake.center = math::Vec3Static::Zero();
            shake.radius = 5.0f;
            shake.height = 3.0f;
            ActivateHammerShape(player, "hipattack_shake", shake, collision::hit::SHAPE_KIND_AACYLINDER, 0x20000);
        }
        {
            collision::shape::AACylinder impact;
            impact.center = math::Vec3Static::Zero();
            impact.radius = 2.0f;
            impact.height = 2.0f;
            ActivateHammerShape(player, "hipattack_impact", impact, collision::hit::SHAPE_KIND_AACYLINDER, 0x20000);
        }
        player->m_Flags->action |= ACTION_HIP_ATTACK;
        m_Time = 0;
        m_Step = 3;
        break;
    }
    case 3: {
        f32 wait = player->m_Koopa2D ? GetParameter("KOOPA2D_HIPATTACK_LAND_WAIT", 0)->m_Float
                                     : g_MoveWork.hipAttackLandWait;
        if (static_cast<f32>(m_Time) > wait) {
            m_Time = 0;
            if (player->m_Koopa2D) {
                // FAKE: the draw flags are read as a whole (a volatile read; see FAKES.md).
                const volatile u32& drawFlags = player->m_DrawFlags;
                if (m_PassedSavedY && m_YSaved && (drawFlags & 0x80) == 0) {
                    // Bowser broke through: the fall goes on.
                    m_YSaved = false;
                    m_PassedSavedY = false;
                    m_NoSave = false;
                    m_Step = 1;
                    ResetHitObjForFall(player);
                    const chr::JumpData* data = player->m_Jump.data;
                    std::memcpy(&player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
                    player->m_Jump.falling = true;
                    player->m_Jump.step = 0;
                    GetJump(player).skipTo(player->m_Koopa2D
                                               ? GetParameter("KOOPA2D_HIPATTACK_FALL_SPEED", 0)->m_Float
                                               : HIP_ATTACK_FALL_SPEED);
                    player->changeAnime("クルリンジャンプ落下中", 0, 0.0f, false, false);
                    break;
                }
                m_YSaved = false;
                m_PassedSavedY = false;
            }
            player->m_StateManager->change(STATE_STAY);
            break;
        }
        break;
    }
    default:
        goto end;
    }
    if (m_Step == 1) {
        // A fall far below the map for three seconds puts the player back.
        f32 waitTime = sys::time::g_TimeManager->m_Timers[2].m_Rate + m_WaitTime;
        m_WaitTime = waitTime;
        f32 y = player->m_Position.get_y();
        // The lowest height of the map: the bottom of the collision scene's mesh.
        f32 bottom = std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree)
                           ->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
        if (waitTime >= 180.0f && y < bottom - 5.0f && !g_MoveWork.collideSilhouette) {
            player->m_SetPosPrev = player->m_SetPos;
            player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
            player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->setPos(player->m_Position);
            }
            if (player->m_GroundInfo != nullptr) {
                player->m_GroundInfo->isResolved = false;
            }
            m_WaitTime = 0.0f;
        }
    }
end:
    if (m_YSaved) {
        m_YSaved = (hid::g_Manager->m_PadHold & hid::PAD_A) != 0;
    }
}

// 0x71008e1d3c
void HipAttack::postCollision(Player* player) {
    if (m_Step != 1) {
        return;
    }
    u32 drawFlags = player->m_DrawFlags;
    if (drawFlags & 0x80) {
        // Bowser in the 2D stages (level 2 or more) whose height fell under the previous one,
        // with A held, goes on falling when he touches a floor that lets him through.
        if ((hid::g_Manager->m_PadHold & hid::PAD_A) && !(m_PrevY <= player->m_Position.get_y()) && player->m_Koopa2D &&
            player->getKoopa2DLevel() >= 2) {
            chr::ContactList<chr::MapContact>& floors = player->m_HitObj->floors;
            // A counted walk guarded by the 32-bit count (main tests w8, then steps the pointer).
            chr::MapContact* floor = floors.begin();
            s32 n = static_cast<s32>(floors.count);
            if (n != 0) {
                chr::MapContact* end = floor + n;
                do {
                    if (floor->info.m_Mesh >= -1 && (floor->info.m_Attribute & 0x400000) != 0) {
                        goto afterLanding;
                    }
                } while (++floor != end);
            }
        }
        player->m_Flags->action &= ~ACTION_MOVE;
        m_NoSave = true;
        player->updateDispModel(false);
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
afterLanding:
    m_PrevY = player->m_Position.get_y();
    player->getStateManager()->postCollisionCommon();
    // Bowser's level is asked again at each test (main calls getKoopa2DLevel each time).
    if (player->m_Koopa2D && player->getKoopa2DLevel() >= 2 && (drawFlags & 0x80) && !m_YSaved && !m_NoSave) {
        m_YSaved = true;
        m_SavedY = player->m_Position.get_y();
    }
    if (m_Step != 1) {
        return;
    }
    if (!m_NoSave) {
        if (!player->m_Koopa2D || player->getKoopa2DLevel() < 2 || !m_YSaved ||
            !(player->m_Position.get_y() < m_SavedY)) {
            return;
        }
        m_PassedSavedY = true;
    } else if (player->m_Koopa2D && player->getKoopa2DLevel() >= 2 && m_YSaved) {
        m_PassedSavedY = true;
    }
    m_Step = 2;
}

// 0x71008e2128
void HipAttack::exit(Player* player) {
    player->m_HitShape->findPart("hipattack_shake")->enabled = false;
    player->m_HitShape->findPart("hipattack_impact")->enabled = false;
    player->m_HitObj->hipAttack = false;
    SetExportOffset(player, 0.0f, false);
    player->m_SucceededHipAttack = true;
    player->m_Flags->action &= ~ACTION_HIP_ATTACK;
}

HipAttack::HipAttack(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
