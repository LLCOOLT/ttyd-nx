// Sinking into water: Bowser's 2D stages (wld::fld::player::state::WaterDown).

#include <cstring>
#include <memory>

#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "global/c_collision_scene.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// Bowser stands in the water of a 2D stage ("BB_Water"), looked for at his height scaled by
// MoveWork::koopaWaterCheckScale, then at 0.7 of it (as player.cpp's).
static bool IsKoopaInWater(Player* player) {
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

// The entry `name` of wld::chr::s_jumpData (as player.cpp's).
static const chr::JumpData* FindJumpData(const char* name) {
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

// 0x71008fa39c
void WaterDown::enter(Player* player) {
    f32 speed = player->m_JumpParams[0];
    player->m_StateManager->setSwimJumpData(true);
    player->changeAnime("水中下降", 0.0f, 0, false, false);
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_FALL;
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = false;
    hit->isResolved = false;
    hit->pushCount = 0;
    for (s32 i = 0; i < 5; i++) {
        hit->pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    player->m_HitObj->m_Airborne = true;
    const chr::JumpData* data = player->m_JumpData;
    player->m_Culled = true;  // FIXME: chr::Jump::falling (0x9a0)
    player->m_JumpFrame = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        player->m_JumpParams[i] = data->fallParams[i];
    }
    // Already falling faster than the fall starts: the fall goes on from the frame it reaches
    // that speed (the jump steps every other frame).
    if (speed < 0.0f && player->m_JumpParams[0] > speed) {
        f32 frame = 0.0f;
        do {
            frame += 1.0f;
            if (static_cast<s32>(frame) & 1) {
                player->m_JumpParams[2] += player->m_JumpParams[3];
                player->m_JumpParams[1] += player->m_JumpParams[2];
                player->m_JumpParams[0] += player->m_JumpParams[1];
            }
        } while (player->m_JumpParams[0] > speed);
        player->m_JumpFrame = frame;
    }
    m_Time = 0.0f;
}

// 0x71008fa4d4
void WaterDown::update(Player* player) {
    player->m_StateManager->updateMoveSpeed();
    player->m_StateManager->updateHeight();
    player->m_StateManager->updateStickMove();
    m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    f32 y = player->m_Position.get_y();
    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    f32 bottom = tree->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
    // Sunk far under the map for three seconds: back to the origin.
    if (m_Time >= 180.0f && y < bottom - 50.0f && !g_MoveWork.noWaterDownReset) {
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
    if (hid::g_Manager->m_PadTrigger & hid::PAD_A) {
        if (IsKoopaInWater(player)) {
            player->m_StateManager->change(STATE_WATER_UP);
        } else {
            player->m_JumpDataOnce = false;
            player->m_JumpData = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_StateManager->change(STATE_JUMP);
            player->m_StatusFlags |= chr::STATUS_NO_HIP_ATTACK;
        }
    }
    if ((hid::g_Manager->m_PadTrigger & hid::PAD_B) && IsKoopaInWater(player)) {
        player->m_StateManager->change(STATE_KOOPA_BREATH);
    }
}

// 0x71008fa9a8
void WaterDown::postCollision(Player* player) {
    u32 drawFlags = player->m_DrawFlags;
    if (drawFlags & chr::DRAW_FLAG_DRAWN) {
        // Landed on the bottom.
        player->m_Flags->action &= ~1u;
        player->m_StateManager->change(STATE_STAY);
        player->updateDispModel(false);
        switch (player->getKoopa2DLevel()) {
        case 0:
            player->playSE("SE_KPA_Landing_Small_Water", 1.0f, 0.0f);
            break;
        case 1:
            player->playSE("SE_KPA_Landing_Water", 1.0f, 0.0f);
            break;
        case 2: {
            player->playSE("SE_KPA_Landing_Large1_Water", 1.0f, 0.0f);
            // The large Bowsers shake the screen.
            gfx::cam::Shake::Channel& shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake->m_Channels[0];
            shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
            shake.m_Width = 0.1f;
            shake.m_Height = 0.1f;
            shake.m_Count = 6.0f;
            shake.m_Frames = 6.0f;
            break;
        }
        case 3: {
            player->playSE("SE_KPA_Landing_Large2_Water", 1.0f, 0.0f);
            // The large Bowsers shake the screen.
            gfx::cam::Shake::Channel& shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake->m_Channels[0];
            shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
            shake.m_Width = 0.1f;
            shake.m_Height = 0.1f;
            shake.m_Count = 6.0f;
            shake.m_Frames = 6.0f;
            break;
        }
        default:
            break;
        }
    }
    // FIXME: m_DrawFlags bit 8 is not named.
    if (drawFlags & 0x100) {
        static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
        player->m_SystemCtrl->moveVec = s_Zero;
    }
}

WaterDown::WaterDown(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
