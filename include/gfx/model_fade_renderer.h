#pragma once

// gfx::ModelFadeRenderer: draws the fading models (the elements of RENDER_CATEGORY_FADE) into a 1600x900
// texture of its own, then resolves the texture onto the frame buffer with the "forward"/"resolve_fade"
// shader. It steps every ModelFadeComponent of its scene's models each frame. Member names are invented.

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

/** Draws the models that fade in or out, by way of a texture of its own. */
class ModelFadeRenderer : public ScreenSpaceObj {
public:
    /** What the fade's speed is read from. */
    struct Speed {
        u8 pad_0[0x10];
        f32 m_FrameRate;  // 0x10: the frames the fades step by each update
    };

    explicit ModelFadeRenderer(Manager& manager);
    ~ModelFadeRenderer() override;

    /** Finalizes the texture and the states; true: the object may be deleted at once. */
    bool destroy() override;
    /** Steps the fade of every model of m_Scene. */
    void calc() override;
    /** Draws the fading elements into m_Target and resolves it. */
    void draw(CommandBuffer& buffer) override;
    /** EVENT_RESIZE resizes m_Target. */
    bool onEvent(s32 event, const void* arg) override;

private:
    /** Picks the opaque fading elements and draws them into m_Target; true when there were any. */
    bool _drawOpaque(CommandBuffer& buffer);
    /**
     * Picks the blended fading elements and draws them into m_Target; `targetSet` is _drawOpaque's result
     * (m_Target is already cleared and bound). Returns how many elements it drew.
     */
    s32 _drawTranslucency(CommandBuffer& buffer, bool targetSet);
    /** Builds the depth-stencil and blend states. */
    void _initializeState();
    /** Clears m_Target and makes it the render target with the frame buffer's depth. */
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
    void* reserved_758 = nullptr;                   // 0x758: the scene's 3D camera; nothing reads it
    const Speed* m_Speed = nullptr;                 // 0x760: null: one frame per update
};
static_assert(sizeof(ModelFadeRenderer) == 0x770, "ModelFadeRenderer layout");
static_assert(offsetof(ModelFadeRenderer, m_Target) == 0x618, "ModelFadeRenderer layout");
static_assert(offsetof(ModelFadeRenderer, m_Speed) == 0x760, "ModelFadeRenderer layout");
static_assert(sizeof(ModelFadeRenderer::Speed) == 0x14, "ModelFadeRenderer::Speed layout");
static_assert(offsetof(ModelFadeRenderer::Speed, m_FrameRate) == 0x10, "ModelFadeRenderer::Speed layout");

}  // namespace gfx
