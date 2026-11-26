// A partner's JumpDir state (wld::fld::party::state::JumpDir).

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

JumpDir::JumpDir(const char* name, s32 id) : State(name, id) {}

void JumpDir::exit(Party* party) {}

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
