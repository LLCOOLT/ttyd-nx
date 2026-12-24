// The player's grab of a bar (wld::fld::player::state::JabaraGrab): Mario hangs from it and moves
// along it with the stick. The constructor of the fall that a hit causes (JabaraHitFall) is here too.

#include <cmath>
#include <cstring>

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

/** The first animation of the player's model, or null. */
inline gfx::ModelAnim* GetModelAnime(Player* player) {
    return player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
}

/** The stick's direction (left or right only: 90 or 270), 0 when the stick's X is off or centred. */
f32 StickDir(Player* player) {
    f32 dir = 0.0f;
    if (!player->isDisableMoveStickX()) {
        f32 x = player->m_Key.keys.stickX;
        if (x < 0.0f || x > 0.0f) {
            dir = math::CalcDir(x, 0.0f);
        }
    }
    return dir;
}

}  // namespace

/** The grab starts still: the move animation stopped, the side kept, on the ground. */
void JabaraGrab::enter(Player* player) {
    player->changeAnime("バーにつかまって移動", 0, 0.0f, false, false);
    if (gfx::ModelAnim* anim = GetModelAnime(player)) {
        anim->m_Speed = 0.0f;
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    player->m_Direction.m_Flags |= chr::DIRECTION_KEEP_SIDE;
    player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL |
                                                       chr::STATUS_AIRBORNE)) |
                            chr::STATUS_GROUND;
    m_Locked = true;
    m_Side = 1.0f;
}

/**
 * While not stopped: A or B lets go (the fall), else the stick moves the player along the bar
 * (its side of the camera picks the direction) and the move animation plays forwards or
 * backwards with the speed.
 */
void JabaraGrab::update(Player* player) {
    StopWait* stop = player->m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return;
    }
    if (!((player->m_Key.modeMask | player->m_LectureMask) & KEY_MODE_END) &&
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
    f32 stickDir = StickDir(player);
    f32 camera = math::CorrectDeg(player->m_ModelLoads.m_Model->getCamAngle() + 180.0f);
    f32 moveDir = camera + (math::CompareAngle(stickDir, camera) < 0.0f ? 90.0f : -90.0f);
    f32 frameScale = player->m_Owner->m_Clock->m_Frames;
    bool moving = static_cast<u32>(level - 1) < 2;
    math::Vec3 step = math::Vec3Static::Zero();
    math::Vec3 hitStep = math::Vec3Static::Zero();
    f32 moveSpeed = 0.0f;
    if (moving) {
        moveSpeed = frameScale * 0.5f * 0.2f;
    }
    if (moveSpeed > 0.0f) {
        math::MoveDir(step, moveSpeed, moveDir);
        math::MoveDir(hitStep, player->m_Style->m_HitSize.get_x(), moveDir);
    }
    if (m_BarShape != "") {
        f32 yOffset = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
        math::Vec3 checkPos = player->m_Position + math::Vec3(0.0f, yOffset, 0.0f) - math::Vec3(0.0f, -0.5f, 0.0f) + step + hitStep;
        if (!fld::g_Manager->m_ColManager->isContainBoundingBox(m_BarShape, checkPos, 0.0f)) {
            step = math::Vec3Static::Zero();
        }
    }
    player->m_Position = player->m_Position + step;
    math::Vec3 move = player->m_MoveVec;
    f32 speed = move.Length() < 0.01f ? 0.0f : moveSpeed;
    if (!player->m_Direction.isLeft()) {
        speed = -speed;
    }
    speed = math::CompareAngle(moveDir, camera) < 0.0f ? speed : -speed;
    f32 animSpeed;
    const char* nextAnime = nullptr;
    f32* side;
    if (speed < 0.0f) {
        side = &m_Side;
        if (*side > 0.0f) {
            nextAnime = "バーにつかまって移動逆";
        }
    } else if (speed > 0.0f) {
        side = &m_Side;
        if (*side < 0.0f) {
            nextAnime = "バーにつかまって移動";
        }
    } else if (speed == 0.0f) {
        animSpeed = 0.0f;
        goto apply;
    } else {
        return;
    }
    if (nextAnime != nullptr) {
        gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        f32 frame = 0.0f;
        f32 end = 0.0f;
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frame = anim->m_FrameCtrl->m_Frame;
            end = anim->m_FrameCtrl->m_EndFrame;
        }
        f32 left = end - frame;
        player->changeAnime(nextAnime, 0, 0.0f, false, false);
        player->m_ModelLoads.m_Model->setAnimeFrame(left, 0);
    }
    *side = speed;
    animSpeed = 1.0f;
apply:
    if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
        anim->m_Speed = animSpeed;
    }
}

JabaraHitFall::JabaraHitFall(const char* name, s32 id) : PlayerState(name, id) {}

JabaraGrab::JabaraGrab(const char* name, s32 id) : PlayerState(name, id) {}

void JabaraGrab::postCollision(Player* player) {}

/** Gives Mario his plain jump back. */
void JabaraGrab::exit(Player* player) {
    player->m_Direction.m_Flags &= ~chr::DIRECTION_KEEP_SIDE;
    const char* name = player->m_Style->m_JumpDataName;
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (;; data++) {
            if (data->name == nullptr) {
                data = nullptr;
                break;
            }
            if (std::strcmp(data->name, name) == 0) {
                break;
            }
        }
    }
    player->m_Jump.data = data;
    player->m_SystemCtrl->partyHelloPending = true;
}

JabaraGrab::~JabaraGrab() {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
