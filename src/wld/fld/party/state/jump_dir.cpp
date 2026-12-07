// A partner's JumpDir state (wld::fld::party::state::JumpDir).

// FAKE: sinf and cosf declared const before <cmath>, so the calls are the llvm.sin/llvm.cos intrinsics
// (no errno) and Reassociate keeps `x * cos + z * sin` in source order, as main has it.
extern "C" float sinf(float) __attribute__((const));
extern "C" float cosf(float) __attribute__((const));

#include <cstring>

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

JumpDir::JumpDir(const char* name, s32 id) : State(name, id) {}

void JumpDir::exit(Party* party) {}

// 0x7100574498
void JumpDir::enter(Party* party) {
    f32 dir = party->m_Dir;
    party->changeAnime("ジャンプ", 0.0f, 0, false, false);
    party->m_Dir = dir;
    // Main copies the collision object and resets the copy (not the object).
    chr::HitObj hitObj(*party->m_HitObj);
    hitObj.isResolved = false;
    hitObj.m_Rising = true;
    hitObj.m_Airborne = false;
    for (s32 i = 0; i < 5; i++) {
        hitObj.pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    hitObj.pushCount = 0;
    const chr::JumpData* data = party->m_Jump.data;
    std::memcpy(party->m_Jump.params, data->params, sizeof(party->m_Jump.params));
    party->m_Jump.falling = false;
    party->m_Jump.started = false;
    party->m_Jump.step = 0;
    party->m_Following = true;
    party->m_FollowJump = false;
    party->m_AirTime = 0;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("ジャンプ", true);
    }
    party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                           chr::STATUS_JUMP;
}

// 0x71005745b4
void JumpDir::update(Party* party) {
    if (!party->isDrawn() && party->m_Following &&
        (party->m_FloatState == nullptr || !party->m_FloatState->floating) &&
        party->m_Jump.falling) {
        party->changeState(STATE_FALL_DIR);
    }
    ApplyMoonAnimeSpeed(party);
}

// 0x71005746f4
void JumpDir::postCollision(Party* party) {
    // A step of 0.25 along z, turned by the partner's direction.
    f32 angle = party->m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    f32 sin = std::sin(angle);
    f32 cos = std::cos(angle);
    f32 x = 0.0f;
    f32 z = 0.25f;
    f32 dx = x * cos + z * sin;
    f32 dz = x * sin - z * cos;
    party->m_Position.set_x(party->m_Position.get_x() + dx);
    party->m_Position.set_z(party->m_Position.get_z() + dz);
    if (party->isDrawn()) {
        party->changeState(STATE_STAY);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
