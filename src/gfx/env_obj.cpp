// gfx::EnvObj.

#include "gfx/env_obj.h"

#include "gfx/manager.h"

namespace gfx {

bool EnvObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
