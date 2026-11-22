#include "wld/cam/manager.h"

namespace wld {
namespace cam {

nn::util::Vector3f StaticTarget::getPos() { return m_Pos; }

nn::util::Vector3f StaticTarget::getRaisedPos() {
    nn::util::Vector3f pos;
    pos._v = nn::util::neon::VectorSet(m_Pos._v[0], m_Pos._v[1] + 0.1f, m_Pos._v[2]);
    return pos;
}

f32 StaticTarget::getOffsetY() { return 0.0f; }

f32 StaticTarget::getOffsetZ() { return 0.0f; }

chr::Chr* StaticTarget::getChr() { return nullptr; }

TargetHandle::~TargetHandle() {}

}  // namespace cam
}  // namespace wld
