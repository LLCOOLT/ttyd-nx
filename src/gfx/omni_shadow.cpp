// gfx::OmniShadow.

#include "gfx/omni_shadow.h"

#include "gfx/manager.h"

namespace gfx {

bool OmniShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
