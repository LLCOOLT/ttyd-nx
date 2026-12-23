// A partner's FallDir state (wld::fld::party::state::FallDir).

// FAKE: sinf and cosf declared const before <cmath>, so the calls are the llvm.sin/llvm.cos intrinsics
// (no errno) and Reassociate keeps `x * cos + z * sin` in source order, as main has it.
extern "C" float sinf(float) __attribute__((const));
extern "C" float cosf(float) __attribute__((const));

#include <cmath>
#include <cstring>

#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

FallDir::FallDir(const char* name, s32 id) : State(name, id), m_Time(0.0f) {}

/** Starts to fall straight ahead. */
void FallDir::enter(Party* party) {
    f32 dir = party->m_Dir;
    party->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
    party->m_Dir = dir;
    // The copy of the collision object is reset, not the object.
    chr::HitObj hitObj(*party->m_HitObj);
    hitObj.isResolved = false;
    hitObj.m_Rising = false;
    hitObj.m_Airborne = true;
    hitObj.clearPushes();
    hitObj.pushCount = 0;
    const chr::JumpData* data = party->m_Jump.data;
    std::memcpy(party->m_Jump.params, data->fallParams, sizeof(party->m_Jump.params));
    party->m_Jump.step = 0;
    party->m_Jump.falling = true;
    party->m_Following = true;
    party->m_FollowJump = false;
    party->m_AirTime = 0;
    if (party->m_StyleFlags & chr::STYLE_SLIT_MODE) {
        party->changeAnime("ジャンプ下り", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("ジャンプ下り", true);
    }
    m_Time = 0.0f;
    party->m_StatusFlags = (party->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                           chr::STATUS_JUMP | chr::STATUS_FALL;
}

/** A fall of three seconds brings the partner back to Mario. */
void FallDir::update(Party* party) {
    if (!player::GetMario()->m_StopWait->isStop()) {
        m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    if (m_Time > 180.0f) {
        party->returnToTarget();
        party->changeState(STATE_RETURN);
    }
    ApplyMoonAnimeSpeed(party);
}

/** The partner falls forward until it is on the ground. */
void FallDir::postCollision(Party* party) {
    // A step of 0.25 along z, turned by the partner's direction (as JumpDir).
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

/** Shows the model again, unless it stays hidden. */
void FallDir::exit(Party* party) {
    if (party->m_KeepHidden) {
        return;
    }
    party->updateDispModel(true);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
