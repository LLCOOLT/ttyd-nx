// gfx::ShadingCombineAlbedoScene.

#include "gfx/shading_combine_albedo_scene.h"

#include "gfx/manager.h"

namespace gfx {

bool ShadingCombineAlbedoScene::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
