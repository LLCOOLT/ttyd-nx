#pragma once

// gfx::MeshFogRenderer: draws the fog meshes (the scene's elements of RENDER_CATEGORY_MESH_FOG).

#include "gfx/render_obj.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

/** Draws the fog meshes of the scene. */
class MeshFogRenderer : public RenderObj, private UtilMixin {
public:
    explicit MeshFogRenderer(Manager& manager);
    ~MeshFogRenderer() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    void calc() override;  // empty
    void draw(CommandBuffer& buffer) override;

    SceneObj* m_Scene = nullptr;           // 0x5b0: whose fog meshes are drawn
    Camera* m_Camera = nullptr;            // 0x5b8: the view the fog meshes are drawn from
    util::Sampler m_Sampler;               // 0x5c0
    nn::gfx::BlendState m_Blend;           // 0x640: alpha blending
    nn::gfx::DepthStencilState m_DepthTest;  // 0x668: tested, not written
};
static_assert(sizeof(MeshFogRenderer) == 0x690, "MeshFogRenderer layout");
static_assert(offsetof(MeshFogRenderer, m_Scene) == 0x5b0, "MeshFogRenderer layout");
static_assert(offsetof(MeshFogRenderer, m_DepthTest) == 0x668, "MeshFogRenderer layout");

}  // namespace gfx
