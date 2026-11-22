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

void ShadingCombineAlbedoScene::calc() {}

void ShadingCombineAlbedoScene::draw(CommandBuffer& buffer) {
    m_Scene->drawShading(buffer, -1);
}

void ShadingCombineAlbedoScene::prepareDraw() {}

bool ShadingCombineAlbedoScene::drawMain(CommandBuffer& buffer, int taskIndex) {
    m_Scene->drawShading(buffer, taskIndex);
    return true;
}

void ShadingCombineAlbedoScene::drawPost(CommandBuffer& buffer) {}

}  // namespace gfx
