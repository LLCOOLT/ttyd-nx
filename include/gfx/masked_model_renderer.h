#pragma once

// gfx::MaskedModelRenderer: draws the scene's elements of RENDER_CATEGORY_EFFECT_MASK into a
// stencil mask, then those of RENDER_CATEGORY_MASKED_MODEL where the mask is set, each farthest first.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

/** Draws models only where the effects marked the stencil. */
class MaskedModelRenderer : public RenderObj, private UtilMixin {
public:
    explicit MaskedModelRenderer(Manager& manager);
    ~MaskedModelRenderer() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    void calc() override;  // empty
    void draw(CommandBuffer& buffer) override;

    SceneObj* m_Scene = nullptr;  // 0x5b0: whose elements are drawn
    Camera* m_Camera = nullptr;   // 0x5b8: whose constants the draws take
    nn::gfx::DepthStencilState m_MaskWrite;  // 0x5c0: writes stencil 1 where the depth test passes
    nn::gfx::DepthStencilState m_MaskTest;   // 0x5dc: draws where the stencil is 1
    nn::gfx::DepthStencilState m_MaskClear;  // 0x5f8: clears the stencil bit
};
static_assert(sizeof(MaskedModelRenderer) == 0x620, "MaskedModelRenderer layout");
static_assert(offsetof(MaskedModelRenderer, m_Scene) == 0x5b0, "MaskedModelRenderer layout");
static_assert(offsetof(MaskedModelRenderer, m_MaskClear) == 0x5f8, "MaskedModelRenderer layout");

}  // namespace gfx
