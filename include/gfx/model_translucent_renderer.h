#pragma once

// gfx::ModelTranslucentRenderer (RTTI: gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618):
// resolves the translucent models ("forward"/"resolve_translucent" shaders, options "phase" 0 to
// 2) that have a gfx::ModelTranslucentComponent. Only the members that decompiled code uses are
// mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/model_component.h"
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

// The component of a model drawn by ModelTranslucentRenderer (RTTI name). Not mapped yet.
class ModelTranslucentComponent : public ModelComponent {
public:
    static const u16 KIND = 7;

    ~ModelTranslucentComponent() override;  // 0x7100a89834
};

class ModelTranslucentRenderer : public ScreenSpaceObj, private UtilMixin {
public:
    static const s32 PHASE_COUNT = 3;

    explicit ModelTranslucentRenderer(Manager& manager);  // 0x7100a87e40
    ~ModelTranslucentRenderer() override;                 // 0x7100a88b54

    void draw(CommandBuffer& buffer) override;  // 0x7100a885c0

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
