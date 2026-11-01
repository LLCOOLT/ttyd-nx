// gfx::PlanarShadowReceiver.

#include "gfx/planar_shadow_receiver.h"

#include "gfx/manager.h"

namespace gfx {

bool PlanarShadowReceiver::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
