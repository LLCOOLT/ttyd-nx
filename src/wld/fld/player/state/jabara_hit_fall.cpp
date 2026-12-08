// The player's grab of a bar (wld::fld::player::state::JabaraGrab): Mario hangs from it and moves
// along it with the stick. Its postCollision, exit and destructor are in states.cpp.

#include <cmath>

#include "gfx/anim/anim_set.h"
#include "math/angle.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

// The first animation of the player's model, or null.
inline gfx::ModelAnim* GetModelAnime(Player* player) {
    return player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
}

// `d` wrapped into [0, 360).
f32 WrapAngle(f32 d) {
    d = std::fmod(d, 360.0f);
    return std::fmod(d + 360.0f, 360.0f) + 0.0f;
}

}  // namespace

// The grab starts still: the move animation stopped, the side kept, on the ground.
// 0x71008f2150
void JabaraGrab::enter(Player* player) {
    player->changeAnime("バーにつかまって移動", 0.0f, 0, false, false);
    if (gfx::ModelAnim* anim = GetModelAnime(player)) {
        anim->m_Speed = 0.0f;
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    player->m_Direction.m_Flags |= chr::DIRECTION_KEEP_SIDE;
    player->m_StatusFlags = (player->m_StatusFlags & ~0x87u) | chr::STATUS_GROUND;
    m_Locked = true;
    m_Side = 1.0f;
}

// While not stopped: A or B lets go (the fall), else the stick moves the player along the bar
// (its side of the camera picks the direction) and the move animation plays forwards or
// backwards with the speed.
// 0x71008f2210
void JabaraGrab::update(Player* player) {
    StopWait* stop = player->m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return;
    }
    if (!((player->m_LectureMask | player->m_ModeMask) & 0x80000) &&
        (hid::g_Manager->m_PadTrigger & (hid::PAD_A | hid::PAD_B))) {
        m_Locked = false;
        player->m_StateManager->change(STATE_FALL);
    }
    PlayerStateManager* manager = player->getStateManager();
    if (manager->m_Changed) {
        return;
    }
    Player* owner = manager->m_Player;
    if (owner->m_InDamageEvent || Player::isRunning(owner->m_DamageEvent) ||
        Player::isRunning(owner->m_SystemCtrlEvent)) {
        return;
    }
    s32 level = manager->updateStick(false, true);
    // The stick's direction (left or right only): 90 or 270.
    f32 stickDir = 0.0f;
    if (!player->m_DisableMoveStickX && !player->m_DisableMoveStickXSys) {
        f32 x = player->m_HitOffsetY;
        if (x != 0.0f) {
            stickDir = x >= 0.0f ? 90.0f : 270.0f;
        }
    }
    f32 camera = WrapAngle(player->m_ModelLoads.m_Model->getCamAngle() + 180.0f);
    stickDir = WrapAngle(stickDir);
    f32 view = WrapAngle(camera);
    if (std::fabs(view - stickDir) >= 180.0f) {
        view += stickDir <= view ? -360.0f : 360.0f;
    }
    f32 moveDir = camera + (view - stickDir >= 0.0f ? -90.0f : 90.0f);
    f32 frameScale = player->m_Owner->m_Clock->m_Frames;
    static const math::Vec3 s_Zero = nn::util::Vector3f::ConstantZero;
    math::Vec3 step = s_Zero;
    math::Vec3 hitStep = s_Zero;
    f32 moveSpeed = 0.0f;
    if (static_cast<u32>(level - 1) < 2) {
        moveSpeed = frameScale * 0.5f * 0.2f;
    }
    if (moveSpeed > 0.0f) {
        math::MoveDir(step, moveSpeed, moveDir);
        math::MoveDir(hitStep, player->m_Style->m_HitSize.get_x(), moveDir);
    }
    if (!m_Anime.empty()) {
        f32 yOffset = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
        math::Vec3 checkPos = player->m_Position + math::Vec3(0.0f, yOffset, 0.0f) + step + hitStep;
        if (!fld::g_Manager->m_ColManager->isContainBoundingBox(m_Anime, checkPos, 0.0f)) {
            step = s_Zero;
        }
    }
    player->m_Position += step;
    math::Vec3 move = player->m_MoveVec;
    f32 speed = move.Length() >= 0.01f ? moveSpeed : 0.0f;
    if (!player->m_Direction.isLeft()) {
        speed = -speed;
    }
    f32 dir = WrapAngle(moveDir);
    f32 base = WrapAngle(camera);
    if (std::fabs(base - dir) >= 180.0f) {
        base += dir <= base ? -360.0f : 360.0f;
    }
    if (base - dir >= 0.0f) {
        speed = -speed;
    }
    const char* nextAnime = nullptr;
    if (speed < 0.0f) {
        if (m_Side > 0.0f) {
            nextAnime = "バーにつかまって移動逆";
        }
    } else if (speed > 0.0f) {
        if (m_Side < 0.0f) {
            nextAnime = "バーにつかまって移動";
        }
    }
    if (nextAnime != nullptr) {
        gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        f32 frame = 0.0f;
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frame = anim->m_FrameCtrl->m_EndFrame - anim->m_FrameCtrl->m_Frame;
        }
        player->changeAnime(nextAnime, 0.0f, 0, false, false);
        player->m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
        m_Side = speed;
        if (gfx::ModelAnim* newAnim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            newAnim->m_Speed = 1.0f;
        }
    } else if (speed != 0.0f) {
        m_Side = speed;
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = 1.0f;
        }
    } else {
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = 0.0f;
        }
    }
}

JabaraHitFall::JabaraHitFall(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
