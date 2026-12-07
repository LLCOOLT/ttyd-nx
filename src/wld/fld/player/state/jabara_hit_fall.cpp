// The player's grab of a bar (wld::fld::player::state::JabaraGrab): Mario hangs from it and moves
// along it with the stick. Its postCollision, exit and destructor are in states.cpp.

#include <cmath>

#include "gfx/anim/anim_set.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

// The first animation of the player's model, or null.
gfx::ModelAnim* GetModelAnime(Player* player) {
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
    // TODO: the speed (the walk speed of the model's motion data at 0x6a8 -> 0x20 -> 0x10, by
    // a tenth of its half while the stick level is 1 or 2), the step along moveDir
    // (math::MoveDir) and the style's hit radius ahead; when m_Anime names a mesh the step is
    // tested against it (0x71003dc3c8 on the field's collision at 0x48) and dropped when it
    // leaves it. The position takes the step.
    math::Vec3 move = player->m_MoveVec;
    f32 speed = move.Length() >= 0.01f ? 1.0f : 0.0f;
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
    if (speed > 0.0f && m_Side < 0.0f) {
        player->changeAnime("バーにつかまって移動", 0.0f, 0, false, false);
    } else if (speed < 0.0f && m_Side > 0.0f) {
        player->changeAnime("バーにつかまって移動逆", 0.0f, 0, false, false);
    }
    // TODO: the animation keeps its frame across the change, its speed follows `speed`, and
    // m_Side takes the sign (from 0x71008f27b0).
}

JabaraHitFall::JabaraHitFall(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
