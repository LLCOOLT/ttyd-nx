// gfx::GIVolumes.

#include "gfx/gi_volumes.h"

#include "gfx/manager.h"

namespace gfx {

bool GIVolumes::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
