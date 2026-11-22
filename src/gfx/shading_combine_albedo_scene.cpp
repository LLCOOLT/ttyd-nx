// gfx::ShadingCombineAlbedoScene.

#include "gfx/shading_combine_albedo_scene.h"

#include "gfx/combine_albedo_scene.h"
#include "gfx/manager.h"

namespace gfx {

static_assert(offsetof(ShadingCombineAlbedoScene, m_Scene) == 0x598, "");

ShadingCombineAlbedoScene::~ShadingCombineAlbedoScene() {}

bool ShadingCombineAlbedoScene::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void ShadingCombineAlbedoScene::draw(CommandBuffer& buffer) {
    m_Scene->drawShading(buffer, -1);
}

bool ShadingCombineAlbedoScene::drawMain(CommandBuffer& buffer, int taskIndex) {
    m_Scene->drawShading(buffer, taskIndex);
    return true;
}

}  // namespace gfx
