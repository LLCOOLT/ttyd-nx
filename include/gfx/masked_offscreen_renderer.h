#pragma once

// gfx::MaskedOffscreenRenderer: marks the stencil with the models of the "offScreenScene" scene, then draws
// the elements of RENDER_CATEGORY_MASKED_OFFSCREEN of its own scene where the stencil is (or, with
// SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE, is not) marked. Member names are invented.

#include <memory>

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

namespace element {
class Manager;
}  // namespace element

/** Draws elements only where (or where not) the off-screen scene marked the stencil. */
class MaskedOffscreenRenderer : public RenderObj, private UtilMixin {
public:
    explicit MaskedOffscreenRenderer(Manager& manager);
    ~MaskedOffscreenRenderer() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    /** Views m_Elements from the off-screen scene's camera. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;

    SceneObj* m_Scene = nullptr;    // 0x5b0: whose masked elements are drawn
    Camera* m_Camera = nullptr;     // 0x5b8: whose constants those draws take
    std::unique_ptr<element::Manager> m_Elements;  // 0x5c0: the off-screen scene's models
    nn::gfx::DepthStencilState m_StencilWrite;  // 0x5c8: writes stencil 1, no depth test
    nn::gfx::DepthStencilState m_StencilTest;   // 0x5e4: draws where the stencil bit matches
    nn::gfx::DepthStencilState m_StencilClear;  // 0x600: clears the stencil bit
};
static_assert(sizeof(MaskedOffscreenRenderer) == 0x620, "MaskedOffscreenRenderer layout");
static_assert(offsetof(MaskedOffscreenRenderer, m_Scene) == 0x5b0, "MaskedOffscreenRenderer layout");
static_assert(offsetof(MaskedOffscreenRenderer, m_StencilClear) == 0x600, "MaskedOffscreenRenderer layout");

}  // namespace gfx
