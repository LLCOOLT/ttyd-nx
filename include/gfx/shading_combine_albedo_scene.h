#pragma once

// gfx::ShadingCombineAlbedoScene (RTTI names): draws the shading pass of a gfx::CombineAlbedoScene
// as a render object of its own. Member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>

#include "gfx/render_obj.h"

namespace gfx {

class CombineAlbedoScene;

class ShadingCombineAlbedoScene : public RenderObj {
public:
    // Inlined into wld::GfxObj::initialize ("CombineAlbedo_Shading").
    explicit ShadingCombineAlbedoScene(Manager& manager) : RenderObj(manager), m_Scene(nullptr) {}
    ~ShadingCombineAlbedoScene() override;  // 0x7100a8293c
    // Hands the object to the manager's delayed deletion (0x7100a829ec).
    bool destroy() override;
    void calc() override;         // 0x7100a82ab4
    void draw(CommandBuffer& buffer) override;  // 0x7100a82ab8
    void prepareDraw() override;  // 0x7100a82ac4
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x7100a82ac8
    void drawPost(CommandBuffer& buffer) override;  // 0x7100a82ae4

    CombineAlbedoScene* m_Scene;  // 0x598: the scene whose shading is drawn
};
static_assert(sizeof(ShadingCombineAlbedoScene) == 0x5a0, "ShadingCombineAlbedoScene layout");
static_assert(offsetof(ShadingCombineAlbedoScene, m_Scene) == 0x598, "ShadingCombineAlbedoScene layout");

}  // namespace gfx
