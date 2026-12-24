// A partner's Return state (wld::fld::party::state::Return).

#include <cmath>

#include "math/angle.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Return::Return(const char* name, s32 id) : PartyState(name, id) {}

/** The steps all partner states share after the collision. */
void Return::postCollision(Party* party) {
    party->postCollisionCommon();
}

/** Starts the way back to the last good place. */
void Return::enter(Party* party) {
    party->m_FollowReset.m_Current = false;
    party->m_ReturnCount = 0;
    party->m_Returned = false;
    party->m_ReturnPos = party->m_ValidHomePos;
    StopJump(party);
    party->changeAnime(IsTired(party) ? "走り(ヘロヘロ)" : "走り", 0, 4.0f, false, false);
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("走り", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("走り", true);
    }
    party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                           chr::STATUS_GROUND;
}

/** Moves the partner to the place step by step; after m_ReturnLimit steps it is put there. */
void Return::update(Party* party) {
    math::Vec3 dest = party->m_ReturnPos;
    math::Vec3 pos = party->m_Position;
    s32 count = party->m_ReturnCount;
    s32 limit = party->m_ReturnLimit;
    f32 speed = player::GetMario() != nullptr ? 0.45f : 0.0f;
    chr::Chr* target = party->m_Target.get();
    if (target != nullptr && !target->isGrounded()) {
        party->changeState(STATE_JUMP);
        return;
    }
    f32 destZ = dest.get_z();
    f32 posZ = pos.get_z();
    if (count <= limit) {
        math::Vec3 diff = dest - pos;
        f32 dx = diff.get_x();
        f32 dz = destZ - posZ;
        if (!(std::sqrt(dx * dx + dz * dz) < speed)) {
            f32 dir = math::CalcDir(dx, dz);
            party->m_Dir = dir;
            f32 x = pos.get_x();
            f32 z = posZ;
            math::MoveDir(x, z, speed, dir);
            pos.set_x(x);
            pos.set_z(z);
            party->m_Position = pos;
            if (party->m_TargetDistance > 3.0f) {
                party->changeState(STATE_WALK);
            }
            party->m_ReturnCount++;
            return;
        }
    }
    // There (or out of steps): stand at the destination, facing the target.
    party->m_Position.set_z(destZ);
    party->m_Position.set_x(dest.get_x());
    if (target != nullptr) {
        party->m_Dir = math::CalcDir(target->m_Position.get_x() - dest.get_x(), target->m_Position.get_z() - dest.get_z());
    }
    party->changeState(STATE_STAY);
}

/** Follows again, facing its target. */
void Return::exit(Party* party) {
    party->m_FollowReset.m_Current = true;
    party->m_Returned = true;
    party->changeAnime("静止", 0, 0.0f, false, false);
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("静止", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("静止", true);
    }
    math::Vec3 pos = party->m_Position;
    pos.set_y(0.0f);
    chr::Chr* target = party->m_Target.get();
    if (target != nullptr) {
        math::Vec3 targetPos = target->m_Position;
        targetPos.set_y(0.0f);
        f32 dir = math::AngleABf(pos, targetPos);
        dir = std::fmod(dir, 360.0f);
        dir = std::fmod(dir + 360.0f, 360.0f);
        party->m_Dir = dir + 0.0f;
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
