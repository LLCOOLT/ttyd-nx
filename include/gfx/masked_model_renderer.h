#pragma once

// gfx::MaskedModelRenderer (RTTI names): draws the scene's elements of shader type 0x10 into a
// stencil mask, then those of shader type 0x27 where the mask is set, each farthest first. Only
// the members that decompiled code uses are mapped; their names are invented
// (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

class MaskedModelRenderer : public RenderObj, private UtilMixin {
public:
    explicit MaskedModelRenderer(Manager& manager);  // 0x710094f694
    ~MaskedModelRenderer() override;                 // 0x710094f924

    // Nothing to wait for: the caller may delete the object at once (0x71009502bc).
    bool destroy() override;
    void calc() override;                       // 0x710094faac: empty
    void draw(CommandBuffer& buffer) override;  // 0x710094fab0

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
