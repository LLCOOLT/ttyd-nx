// An NPC's Fall state (wld::fld::npc::state::Fall).

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "math/matrix.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Fall::Fall(const char* name, s32 id) : NpcState(name, id), m_Angle(0.0f) {}

void Fall::enter(Npc* npc) {}

void Fall::postCollision(Npc* npc) {}

void Fall::exit(Npc* npc) {}

void Fall::update(Npc* npc) {
    // The NPC's turn and the fall's tilt as matrices; nothing reads them.
    math::Mtx43 turn = math::Mtx43::Identity();
    math::Vec3 turnAngles(0.0f, npc->m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180), 0.0f);
    turn.SetRotate(turnAngles);
    math::Mtx43 tilt = math::Mtx43::Identity();
    (void)tilt;
    f32 tiltRad = m_Angle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    (void)std::sinf(tiltRad);
    (void)std::cosf(tiltRad);

    f32 angle = std::fmax(m_Angle + 3.0f, 0.0f);
    m_Angle = std::fmin(angle, 90.0f);
    npc->m_FallAngle = m_Angle;
    if (npc->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) {
        npc->m_FallSpeed = 0.0f;
        npc->hide();
        npc->runAction(ACTION_TYPE_EXIT, npc->m_ActionRunCtrl);
        npc->changeState(NPC_STATE_EXIT, false);
    } else {
        f32 accel = -3.0f * 0.033333f;
        f32 speed = npc->m_FallSpeed + accel;
        npc->m_FallSpeed = speed;
        f32 delta = (speed + accel * 0.5f) * 0.033333f;
        npc->m_Position.set_y(npc->m_Position.get_y() + delta);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
