#pragma once

// gfx::MeshFogRenderer (RTTI names): draws the fog meshes (the scene's elements of shader type
// 0x26). Only the members that decompiled code uses are mapped; their names are invented
// (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class SceneObj;

class MeshFogRenderer : public RenderObj, private UtilMixin {
public:
    explicit MeshFogRenderer(Manager& manager);  // 0x7100946324
    ~MeshFogRenderer() override;                 // 0x7100946568

    // Nothing to wait for: the caller may delete the object at once (0x7100946b20).
    bool destroy() override;
    void calc() override;                       // 0x7100946890: empty
    void draw(CommandBuffer& buffer) override;  // 0x7100946894

    SceneObj* m_Scene = nullptr;           // 0x5b0: whose fog meshes are drawn
    void* m_Target = nullptr;              // 0x5b8
    util::Sampler m_Sampler;               // 0x5c0
    nn::gfx::BlendState m_Blend;           // 0x640
    nn::gfx::DepthStencilState m_DepthTest;  // 0x668: tested, not written
};

}  // namespace gfx
