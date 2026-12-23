#pragma once

// gfx::ModelFadeRenderer (RTTI: derived from gfx::ScreenSpaceObj): draws the fading models (the
// elements of shader type 0x18) into a 1600x900 texture of its own, then resolves the texture onto
// the frame buffer with the "forward"/"resolve_fade" shader. It steps every ModelFadeComponent of
// its scene's models each frame. The method names with an underscore come from the lambdas' RTTI;
// member names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Renderer;
class SceneObj;

class ModelFadeRenderer : public ScreenSpaceObj {
public:
    // What the fade's speed is read from (the class is not mapped).
    struct Speed {
        u8 pad_0[0x10];
        f32 m_FrameRate;  // 0x10: the frames the fades step by each update
    };

    explicit ModelFadeRenderer(Manager& manager);  // 0x710095dd18
    ~ModelFadeRenderer() override;                 // 0x710095ea1c

    // Finalizes the texture and the states; true: the object may be deleted at once
    // (0x710095e0ac).
    bool destroy() override;
    // Steps the fade of every model of m_Scene (0x710095e198).
    void calc() override;
    // Draws the fading elements into m_Target and resolves it (0x710095e25c).
    void draw(CommandBuffer& buffer) override;
    // Event 0 (the screen size changed) resizes m_Target (0x710095e950).
    bool onEvent(s32 event, const void* arg) override;

private:
    // Picks the opaque fading elements and draws them into m_Target; true when there were any.
    // Only inlined copies exist.
    bool _drawOpaque(CommandBuffer& buffer);
    // The same for the blended ones; `targetSet` is _drawOpaque's result (m_Target is already
    // cleared and bound). Only inlined copies exist.
    // Returns how many elements it drew.
    s32 _drawTranslucency(CommandBuffer& buffer, bool targetSet);
    // Builds the depth-stencil and blend states (inlined into the constructor).
    void _initializeState();
    // Clears m_Target and makes it the render target with the frame buffer's depth.
    void bindTarget(CommandBuffer& buffer);

public:
    util::TextureSet m_Target;                      // 0x618: 1600x900, format 0x1505
    std::shared_ptr<Shader> m_Shader;               // 0x6b0: "forward"/"resolve_fade"
    nn::gfx::DepthStencilState m_OpaqueDepth;       // 0x6c0: tests and writes depth
    nn::gfx::DepthStencilState m_TranslucentDepth;  // 0x6dc: tests depth only
    nn::gfx::BlendState m_TranslucentBlend;         // 0x6f8: alpha blending
    nn::gfx::BlendState m_OpaqueBlend;              // 0x720
    Renderer* m_Renderer;                           // 0x748: the manager's
    SceneObj* m_Scene = nullptr;                    // 0x750: whose models fade
    void* pad_758 = nullptr;                        // 0x758
    const Speed* m_Speed = nullptr;                 // 0x760: null: one frame per update
};
static_assert(sizeof(ModelFadeRenderer) == 0x770, "ModelFadeRenderer layout");
static_assert(offsetof(ModelFadeRenderer, m_Target) == 0x618, "ModelFadeRenderer layout");
static_assert(offsetof(ModelFadeRenderer, m_Speed) == 0x760, "ModelFadeRenderer layout");
static_assert(sizeof(ModelFadeRenderer::Speed) == 0x14, "ModelFadeRenderer::Speed layout");
static_assert(offsetof(ModelFadeRenderer::Speed, m_FrameRate) == 0x10, "ModelFadeRenderer::Speed layout");

}  // namespace gfx
