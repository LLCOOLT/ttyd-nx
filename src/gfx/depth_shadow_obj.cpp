// gfx::DepthShadowObj.

#include "gfx/depth_shadow_obj.h"

#include "gfx/manager.h"

namespace gfx {

bool DepthShadowObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
