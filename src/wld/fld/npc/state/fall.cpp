// An NPC's Fall state (wld::fld::npc::state::Fall).

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "math/matrix.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Angle(0.0f) {}

void Fall::enter(Npc* npc) {}

void Fall::postCollision(Npc* npc) {}

void Fall::exit(Npc* npc) {}

// 0x7100545e94
void Fall::update(Npc* npc) {
    // The NPC's turn and the fall's tilt as matrices; nothing reads them.
    math::Mtx43 turn = math::Mtx43::Identity();
    math::Vec3 turnAngles(0.0f, npc->m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180), 0.0f);
    turn.SetRotate(turnAngles);
    math::Mtx43 tilt = math::Mtx43::Identity();
    // FIXME: main builds the z rotation from the angle in radians inline.
    tilt.SetRotateAxis('z', m_Angle);

    f32 angle = m_Angle + 3.0f;
    if (angle <= 0.0f) {
        angle = 0.0f;
    }
    m_Angle = std::fmin(angle, 90.0f);
    npc->m_FallAngle = m_Angle;
    if (npc->m_DrawFlags & 0x80) {
        npc->m_FallSpeed = 0.0f;
        npc->hide();
        npc->runAction(ACTION_TYPE_EXIT, npc->m_ActionStopMode);
        npc->changeState(NPC_STATE_EXIT, false);
    } else {
        f32 speed = npc->m_FallSpeed;
        npc->m_FallSpeed = speed - 0.099999f;
        npc->m_Position.set_y(npc->m_Position.get_y() + (speed - 0.099999f - 0.0499995f) * 0.033333f);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
