#pragma once

// gfx::ModelTranslucentRenderer (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618):
// resolves the translucent models ("forward"/"resolve_translucent" shaders, options "phase" 0 to
// 2) that have a gfx::ModelTranslucentComponent. Only the members that decompiled code uses are
// mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/finalizer.h"
#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class DepthBuffer;
class SceneObj;

// What a ModelTranslucentComponent shares with its copies (RTTI: the shared pointer's control
// block). Only the members its owner's destructor finalizes are mapped.
class ModelTranslucentCtrl {
public:
    Finalizer m_Finalizer;        // 0x000
    u8 pad_18[0x20 - 0x18];
    UniformBuffer m_Uniforms[2];  // 0x020
    u8 pad_160[0x170 - 0x160];
    nn::util::Vector3f m_BlendColor;  // 0x170 (chr::SetTranslucentBlendColor)
    // The colour and its alpha the second chr::SetTranslucentBlendColor sets.
    nn::util::Vector3f m_AlphaBlendColor;  // 0x180
    f32 m_BlendAlpha;                      // 0x190
    u8 pad_194[0x248 - 0x194];
    GpuMemory* m_Memory;          // 0x248: what the uniform buffers are in
};

// The component of a model drawn by ModelTranslucentRenderer (RTTI name).
class ModelTranslucentComponent : public ModelComponent {
public:
    static const u16 KIND = 7;

    ~ModelTranslucentComponent() override;  // 0x7100a89834

    // Draws the model's translucent pass (0x7100a8a588; the element DefaultObj::collect adds as
    // "modelTranslucent").
    void drawTranslucent(CommandBuffer& buffer);

    std::shared_ptr<ModelTranslucentCtrl> m_Ctrl;  // 0x08
};

class ModelTranslucentRenderer : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 PHASE_COUNT = 3;

    explicit ModelTranslucentRenderer(Manager& manager);  // 0x7100a87e40
    ~ModelTranslucentRenderer() override;                 // 0x7100a88b54

    void calc() override;                       // 0x7100a885bc (empty)
    void draw(CommandBuffer& buffer) override;  // 0x7100a885c0
    bool onEvent(s32 event, const void* arg) override;  // 0x7100a88b4c (returns false)

    std::shared_ptr<Shader> m_Shaders[PHASE_COUNT];  // 0x630: option "phase" 0, 1 and 2
    nn::gfx::RasterizerState m_Rasterizer;           // 0x660
    nn::gfx::DepthStencilState m_DepthTestWrite;     // 0x690
    nn::gfx::DepthStencilState m_DepthWrite;         // 0x6ac: writes without testing
    nn::gfx::DepthStencilState m_NoDepth;            // 0x6c8
    u8 pad_6e4[0x6e8 - 0x6e4];
    nn::gfx::BlendState m_Blend;                     // 0x6e8
    void* m_DepthTarget;                             // 0x710: the manager's "full_d24s8"
    void* pad_718;                                   // 0x718
    util::Sampler m_Sampler;                         // 0x720
    void* pad_7a0;                                   // 0x7a0
    SceneObj* m_Scene;                               // 0x7a8: whose models are resolved
};

}  // namespace gfx
