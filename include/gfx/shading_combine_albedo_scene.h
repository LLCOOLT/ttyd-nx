#pragma once

// gfx::ShadingCombineAlbedoScene: draws the shading pass of a gfx::CombineAlbedoScene as a
// render object of its own. Member names are invented.

#include <stddef.h>

#include "gfx/render_obj.h"

namespace gfx {

class CombineAlbedoScene;

/** Runs the shading pass of a gfx::CombineAlbedoScene at a place of its own in the drawing order. */
class ShadingCombineAlbedoScene : public RenderObj {
public:
    /** Made by wld::GfxObj::initialize ("CombineAlbedo_Shading"). */
    explicit ShadingCombineAlbedoScene(Manager& manager) : RenderObj(manager), m_Scene(nullptr) {}
    ~ShadingCombineAlbedoScene() override;
    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;

    CombineAlbedoScene* m_Scene;  // 0x598: the scene whose shading is drawn
};
static_assert(sizeof(ShadingCombineAlbedoScene) == 0x5a0, "ShadingCombineAlbedoScene layout");
static_assert(offsetof(ShadingCombineAlbedoScene, m_Scene) == 0x598, "ShadingCombineAlbedoScene layout");

}  // namespace gfx
