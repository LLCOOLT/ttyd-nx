#pragma once

// gfx::TwoPassTransparent: draws the scene's elements of RENDER_CATEGORY_TWO_PASS_TRANSPARENT
// (the two-pass transparent models) farthest first, in two passes: their depth alone, then their colour where
// the depth is equal. Member names are invented.

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

/** Draws transparent models in two passes: their depth, then their nearest surface. */
class TwoPassTransparent : public RenderObj {
public:

    explicit TwoPassTransparent(Manager& manager);
    ~TwoPassTransparent() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    /** Clears the constants. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    bool onEvent(s32 event, const void* arg) override;  // false

    SceneObj* m_Scene = nullptr;              // 0x598: whose elements are drawn
    Camera* m_Camera = nullptr;               // 0x5a0
    nn::gfx::BlendState m_DepthPassBlend;     // 0x5a8: BLEND_MODE_OPAQUE
    nn::gfx::BlendState m_ColorPassBlend;     // 0x5d0: BLEND_MODE_ALPHA
    nn::gfx::DepthStencilState m_DepthWrite;  // 0x5f8: tests less, writes
    nn::gfx::DepthStencilState m_DepthEqual;  // 0x614: tests equal, does not write
    UniformBuffer m_Constants;                // 0x630: 0x40 bytes, slot 10 of the pixel stage
};
static_assert(sizeof(TwoPassTransparent) == 0x6d0, "TwoPassTransparent layout");
static_assert(offsetof(TwoPassTransparent, m_Scene) == 0x598, "TwoPassTransparent layout");
static_assert(offsetof(TwoPassTransparent, m_Constants) == 0x630, "TwoPassTransparent layout");

}  // namespace gfx
