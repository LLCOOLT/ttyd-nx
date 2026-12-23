#pragma once

// gfx::TwoPassTransparent (RTTI names): draws the scene's elements of shader type 0x17 (the
// two-pass transparent models) farthest first, in two passes: their depth alone, then their colour
// where the depth is equal. Member names are invented (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

class TwoPassTransparent : public RenderObj {
public:
    // The shader type of the elements drawn.
    static const s32 SHADER_TYPE = 0x17;

    explicit TwoPassTransparent(Manager& manager);  // 0x71003ad40c
    ~TwoPassTransparent() override;                 // 0x71003ad7e4

    // Nothing to wait for: the caller may delete the object at once (0x71003adf04).
    bool destroy() override;
    // Clears the constants (0x71003ad998).
    void calc() override;
    void draw(CommandBuffer& buffer) override;          // 0x71003ad9ec
    bool onEvent(s32 event, const void* arg) override;  // 0x71003adefc: false

    SceneObj* m_Scene = nullptr;              // 0x598: whose elements are drawn
    Camera* m_Camera = nullptr;               // 0x5a0
    nn::gfx::BlendState m_DepthPassBlend;     // 0x5a8: blend mode 0
    nn::gfx::BlendState m_ColorPassBlend;     // 0x5d0: blend mode 1
    nn::gfx::DepthStencilState m_DepthWrite;  // 0x5f8: tests less, writes
    nn::gfx::DepthStencilState m_DepthEqual;  // 0x614: tests equal, does not write
    UniformBuffer m_Constants;                // 0x630: 0x40 bytes, slot 10 of the pixel stage
};
static_assert(sizeof(TwoPassTransparent) == 0x6d0, "TwoPassTransparent layout");
static_assert(offsetof(TwoPassTransparent, m_Scene) == 0x598, "TwoPassTransparent layout");
static_assert(offsetof(TwoPassTransparent, m_Constants) == 0x630, "TwoPassTransparent layout");

}  // namespace gfx
