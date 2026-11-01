// gfx::Env2dObj.

#include "gfx/env2d_obj.h"

#include "gfx/manager.h"

namespace gfx {

bool Env2dObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
