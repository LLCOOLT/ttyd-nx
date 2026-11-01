// gfx::TileBasedObj.

#include "gfx/tile_based_obj.h"

#include "gfx/manager.h"

namespace gfx {

bool TileBasedObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
