// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include "gfx/manager.h"

namespace gfx {

bool PeraObjShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
