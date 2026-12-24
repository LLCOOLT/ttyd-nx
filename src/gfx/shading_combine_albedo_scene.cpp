// gfx::ShadingCombineAlbedoScene: draws the shading pass of a gfx::CombineAlbedoScene as a render object of
// its own.

#include "gfx/shading_combine_albedo_scene.h"

#include "gfx/combine_albedo_scene.h"
#include "gfx/manager.h"

namespace gfx {

static_assert(offsetof(ShadingCombineAlbedoScene, m_Scene) == 0x598, "");

ShadingCombineAlbedoScene::~ShadingCombineAlbedoScene() {}

/** Hands the object to the manager's delayed deletion. */
bool ShadingCombineAlbedoScene::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Has nothing to update. */
void ShadingCombineAlbedoScene::calc() {}

/** Draws the shading of the scene's combined albedo models. */
void ShadingCombineAlbedoScene::draw(CommandBuffer& buffer) {
    m_Scene->drawShading(buffer, -1);
}

/** Has nothing to prepare. */
void ShadingCombineAlbedoScene::prepareDraw() {}

/** Draws the same as a task on a worker thread. Always returns true. */
bool ShadingCombineAlbedoScene::drawMain(CommandBuffer& buffer, int taskIndex) {
    m_Scene->drawShading(buffer, taskIndex);
    return true;
}

/** Has nothing to do after the draw. */
void ShadingCombineAlbedoScene::drawPost(CommandBuffer& buffer) {}

}  // namespace gfx
