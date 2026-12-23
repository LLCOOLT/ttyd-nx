#pragma once

// gfx::OmniShadow (RTTI name): the shadows of point and spot lights. Each frame it picks up to
// two shadow-casting lights of the renderer's light groups, nearest first, renders their depth
// into the layers of one shadow map with a PointLightShadowRenderer (two faces) or a
// SpotLightShadowRenderer, and blurs the layers. Parameter names come from its property set
// ("omni_shadow"); the other names are invented (NAME_PROVENANCE.md).

#include <functional>
#include <memory>

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;
class FrameBuffer;
class Renderer;
class SceneObj;
class Shader;

namespace element {
class Manager;
}

// What a shadow renderer is set up from for one light (built on the stack by OmniShadow::calc).
struct ShadowLightInfo {
    s32 m_Type;                         // 0x00: LightInfo::Type (1 point, 2 spot)
    u8 pad_04[0x10 - 0x04];
    nn::util::Vector4fType m_Position;  // 0x10
    // A spot light's azimuth and altitude, then its cone angles across and down; for a point
    // light the direction its first face looks along.
    f32 m_Direction[4];                 // 0x20
    f32 m_Near;                         // 0x30: 0.99, or the range less 0.01 below 1
    f32 m_Range;                        // 0x34
    s32 m_Layers[2];                    // 0x38: of the shadow map (a point light uses both)
    f32 m_ClipDistance;                 // 0x40: OmniShadow::m_ClipDistance (point lights)
};
static_assert(sizeof(ShadowLightInfo) == 0x50, "ShadowLightInfo layout");
static_assert(offsetof(ShadowLightInfo, m_ClipDistance) == 0x40, "ShadowLightInfo layout");

// The base of the shadow renderers (vtable: calc, draw, blur, deactivate).
class OmniShadowRendererBase {
public:
    virtual ~OmniShadowRendererBase();  // 0x710039248c
    // Writes the constants for a shadow map of `width` x `height` (slot 2).
    virtual void calc(s32 width, s32 height) = 0;
    // Draws the depth of the scene's models into the light's layers of `target` (slot 3).
    virtual s32 draw(Manager& manager, Renderer& renderer, CommandBuffer& buffer, SceneObj* scene,
                     FrameBuffer* target) = 0;
    // Blurs the light's layers of `source` through `work` (slot 4).
    virtual void blur(CommandBuffer& buffer, FrameBuffer& source, FrameBuffer& work, const util::Sampler& sampler) = 0;
    // Takes the renderer out of use (slot 5).
    virtual void deactivate();  // 0x7100392484

    bool m_IsActive = false;  // 0x08: set by setLight
    u8 pad_09[0x10 - 0x09];
    // The elements the renderer draws (0xd20 bytes, its own manager).
    std::unique_ptr<element::Manager> m_Elements;  // 0x10
    u8 pad_18[0x20 - 0x18];
    nn::util::Vector4fType m_Position;  // 0x20
    s32 m_Type;                         // 0x30: the light's
    f32 m_Near = 0.0f;                  // 0x34
    f32 m_Far = 0.0f;                   // 0x38
    s32 m_Layer = -1;                   // 0x3c: the first layer of the shadow map, -1 for none
    // The light's view matrix (a point light's first face).
    nn::util::MatrixRowMajor4x3fType m_ViewMatrix;  // 0x40
};
static_assert(sizeof(OmniShadowRendererBase) == 0x80, "OmniShadowRendererBase layout");
static_assert(offsetof(OmniShadowRendererBase, m_ViewMatrix) == 0x40, "OmniShadowRendererBase layout");

class PointLightShadowRenderer : public OmniShadowRendererBase {
public:
    // What the vertex and geometry shaders read at slot 11 for one face (0x3c bytes).
    struct ShadowBlock {
        nn::util::FloatColumnMajor4x3 m_ViewMatrix;  // 0x00
        f32 m_Near;                                  // 0x30
        f32 m_InverseDepthRange;                     // 0x34: 1 / (far - near)
        f32 m_Layer;                                 // 0x38
    };
    // What the blur reads at slot 4: the step across or down, and the layer (0xc bytes).
    struct BlurBlock {
        f32 m_Step[2];  // 0x00
        f32 m_Layer;    // 0x08
    };

    explicit PointLightShadowRenderer(Manager& manager);  // 0x710038e350
    ~PointLightShadowRenderer() override;                  // 0x710038eb88

    void calc(s32 width, s32 height) override;  // 0x710038edd8
    s32 draw(Manager& manager, Renderer& renderer, CommandBuffer& buffer, SceneObj* scene,
             FrameBuffer* target) override;  // 0x710038f460
    void blur(CommandBuffer& buffer, FrameBuffer& source, FrameBuffer& work,
              const util::Sampler& sampler) override;  // 0x710038f890
    // Takes the light: the two faces look along the info's direction and away from it
    // (0x710038f104).
    void setLight(const ShadowLightInfo& info);

    // The second face's view matrix.
    nn::util::MatrixRowMajor4x3fType m_BackViewMatrix;  // 0x80
    UniformBuffer m_Shadows[2];     // 0xc0: a ShadowBlock per face
    UniformBuffer m_FrontBlurs[2];  // 0x200: across, down (BlurBlock)
    UniformBuffer m_BackBlurs[2];   // 0x340
    s32 m_FaceLayers[2] = {-1, -1};  // 0x480
    // The square of this is the least depth an element is drawn at (ShadowLightInfo::m_ClipDistance).
    f32 m_ClipDistance = 0.0f;      // 0x488
};
static_assert(sizeof(PointLightShadowRenderer) == 0x490, "PointLightShadowRenderer layout");
static_assert(offsetof(PointLightShadowRenderer, m_BackViewMatrix) == 0x80, "PointLightShadowRenderer layout");
static_assert(offsetof(PointLightShadowRenderer, m_ClipDistance) == 0x488, "PointLightShadowRenderer layout");
static_assert(sizeof(PointLightShadowRenderer::ShadowBlock) == 0x3c, "PointLightShadowRenderer::ShadowBlock layout");
static_assert(offsetof(PointLightShadowRenderer::ShadowBlock, m_Layer) == 0x38,
              "PointLightShadowRenderer::ShadowBlock layout");
static_assert(sizeof(PointLightShadowRenderer::BlurBlock) == 0xc, "PointLightShadowRenderer::BlurBlock layout");
static_assert(offsetof(PointLightShadowRenderer::BlurBlock, m_Layer) == 0x8,
              "PointLightShadowRenderer::BlurBlock layout");

class SpotLightShadowRenderer : public OmniShadowRendererBase {
public:
    // What the vertex shader reads at slot 11 (0x44 bytes).
    struct ShadowBlock {
        nn::util::FloatColumnMajor4x3 m_ViewMatrix;  // 0x00
        nn::util::Float4 m_Projection;               // 0x30: SpotLightShadowRenderer::m_Projection
        f32 m_Layer;                                 // 0x40
    };

    explicit SpotLightShadowRenderer(Manager& manager);  // 0x710038f900
    ~SpotLightShadowRenderer() override;                  // 0x710038fdc8

    void calc(s32 width, s32 height) override;  // 0x71003902a4
    s32 draw(Manager& manager, Renderer& renderer, CommandBuffer& buffer, SceneObj* scene,
             FrameBuffer* target) override;  // 0x710039043c
    void blur(CommandBuffer& buffer, FrameBuffer& source, FrameBuffer& work,
              const util::Sampler& sampler) override;  // 0x71003906b0
    // Takes the light: looks from its position along its azimuth and altitude (0x710038ff58).
    void setLight(const ShadowLightInfo& info);

    UniformBuffer m_Shadow;    // 0x80: a ShadowBlock
    UniformBuffer m_Blurs[2];  // 0x120: across, down (PointLightShadowRenderer::BlurBlock)
    // Near, 1 / (far - near) and 1 / sin of half of each cone angle.
    nn::util::Vector4fType m_Projection;  // 0x260
    f32 m_Angles[2] = {0.0f, 0.0f};   // 0x270: azimuth, altitude
    f32 m_Cones[2] = {90.0f, 90.0f};  // 0x278: across, down (the constructor then sets 45, 45)
};
static_assert(sizeof(SpotLightShadowRenderer) == 0x280, "SpotLightShadowRenderer layout");
static_assert(offsetof(SpotLightShadowRenderer, m_Shadow) == 0x80, "SpotLightShadowRenderer layout");
static_assert(offsetof(SpotLightShadowRenderer, m_Cones) == 0x278, "SpotLightShadowRenderer layout");
static_assert(sizeof(SpotLightShadowRenderer::ShadowBlock) == 0x44, "SpotLightShadowRenderer::ShadowBlock layout");
static_assert(offsetof(SpotLightShadowRenderer::ShadowBlock, m_Layer) == 0x40,
              "SpotLightShadowRenderer::ShadowBlock layout");

// The lights whose depth is drawn this frame (0xd0 bytes).
class OmniShadowCasters {
public:
    struct Entry {
        OmniShadowRendererBase* m_Renderer;  // 0x00
        u8 pad_08[0x10 - 0x08];
        nn::util::MatrixRowMajor4x3fType m_ViewMatrix;  // 0x10
        f32 m_Near;   // 0x50: 0.99
        f32 m_Far;    // 0x54: 1
        s32 m_Kind;   // 0x58: 0 point, 1 spot, -1 none
        s32 m_Index;  // 0x5c: among the entries of its kind
    };

    // Adds `renderer` if `mode` takes lights of its type (0 points, 2 spots, 1 one of each;
    // 0x7100391e74).
    void add(OmniShadowRendererBase* renderer, s32 mode);

    // Every entry empty (inlined into OmniShadow's constructor).
    OmniShadowCasters() {
        for (Entry& entry : m_Entries) {
            entry.m_Near = 0.99f;
            entry.m_Far = 1.0f;
            entry.m_Kind = -1;
            entry.m_ViewMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
            entry.m_Index = -1;
            entry.m_Renderer = nullptr;
        }
        m_Count = 0;
        m_PointCount = 0;
        m_SpotCount = 0;
    }

    Entry m_Entries[2];  // 0x00
    s32 m_Count;         // 0xc0
    s32 m_PointCount;    // 0xc4
    s32 m_SpotCount;     // 0xc8
};
static_assert(sizeof(OmniShadowCasters) == 0xd0, "OmniShadowCasters layout");
static_assert(offsetof(OmniShadowCasters, m_SpotCount) == 0xc8, "OmniShadowCasters layout");
static_assert(sizeof(OmniShadowCasters::Entry) == 0x60, "OmniShadowCasters::Entry layout");
static_assert(offsetof(OmniShadowCasters::Entry, m_Index) == 0x5c, "OmniShadowCasters::Entry layout");

class OmniShadow : public RenderObj, private UtilMixin {
public:
    // A shadow-casting light of the renderer's light groups (0xc bytes).
    struct Candidate {
        s32 m_Group;        // 0x00
        s32 m_Light;        // 0x04
        f32 m_DistanceSq;   // 0x08: from the camera
    };
    // A light picked this frame (0x10 bytes).
    struct Caster {
        s32 m_Group = -1;  // 0x00: -1 for none
        s32 m_Light = -1;  // 0x04
        s32 m_Slot = -1;   // 0x08: the order it was picked in
        s32 m_Type = 0;    // 0x0c: LightInfo::Type
    };

    explicit OmniShadow(Manager& manager);  // 0x71003906d0
    ~OmniShadow() override;                 // 0x7100390e38
    // Hands the object to the manager's delayed deletion (0x7100392238).
    bool destroy() override;
    // Picks the lights and sets up their renderers (slot 3).
    void calc() override;  // 0x71003911f4
    // Draws and blurs the shadow map (slot 7).
    void draw(CommandBuffer& buffer) override;  // 0x7100391fd8
    bool onEvent(s32 event, const void* arg) override;  // 0x7100392230
    // The "omni_shadow" parameters (0x7100392300).
    void exchangeParams(ParamArchive& archive) override;

    Renderer* m_Renderer;  // 0x5b0: the manager's
    SceneObj* m_Scene = nullptr;  // 0x5b8: whose models cast the shadows
    Camera* m_Camera = nullptr;   // 0x5c0
    nn::gfx::BlendState m_BlendState;                // 0x5c8
    nn::gfx::DepthStencilState m_DepthWriteState;    // 0x5f0: depth test and write
    // 0x610: three functions the constructor leaves empty and the destructor destroys; nothing
    // traced calls them (signature not known).
    std::function<void()> m_Callbacks[3];
    util::Sampler m_Sampler;  // 0x6a0: linear, clamped to the border
    std::unique_ptr<PointLightShadowRenderer> m_PointRenderers[2];  // 0x720
    std::unique_ptr<SpotLightShadowRenderer> m_SpotRenderers[2];    // 0x730
    // 0x1c0 x 0x1c0, one colour buffer cleared to white; the shadow map has a depth buffer and
    // view kind 4, the blur map neither (view kind 1).
    std::unique_ptr<FrameBuffer> m_ShadowMap;  // 0x740
    std::unique_ptr<FrameBuffer> m_BlurMap;    // 0x748
    s32 m_PointCount;  // 0x750: of the lights picked
    s32 m_SpotCount;   // 0x754
    // Which lights the casters take (OmniShadowCasters::add's mode; 3 for none).
    s32 m_Mode;        // 0x758
    u8 pad_75c[0x760 - 0x75c];
    std::unique_ptr<OmniShadowCasters> m_Casters;  // 0x760
    nn::gfx::DepthStencilState m_NoDepthState;  // 0x768: no depth test or write
    nn::gfx::RasterizerState m_Rasterizer;      // 0x784
    u8 pad_7b4[0x7b8 - 0x7b4];
    std::shared_ptr<Shader> m_BlurShader;  // 0x7b8: "filter" / "blur_depth2_layer"
    Caster m_Picked[2];                    // 0x7c8
    bool m_HasShadow = false;              // 0x7e8: a light was picked this frame
    u8 pad_7e9[0x7ec - 0x7e9];
    f32 m_SpotLightShadowDarkness = 100.0f;  // 0x7ec: "spotLightShdowDarkness"
    f32 m_OmniShadowBias = 0.25f;            // 0x7f0
    f32 m_ClipDistance = 0.5f;               // 0x7f4
    bool m_OffsetsOmniCameraDir = false;     // 0x7f8: "offsetOmniCameraDir"
};
static_assert(sizeof(OmniShadow) == 0x800, "OmniShadow layout");
static_assert(offsetof(OmniShadow, m_Renderer) == 0x5b0, "OmniShadow layout");
static_assert(offsetof(OmniShadow, m_SpotRenderers) == 0x730, "OmniShadow layout");
static_assert(offsetof(OmniShadow, m_Rasterizer) == 0x784, "OmniShadow layout");
static_assert(offsetof(OmniShadow, m_OffsetsOmniCameraDir) == 0x7f8, "OmniShadow layout");
static_assert(sizeof(OmniShadow::Candidate) == 0xc, "OmniShadow::Candidate layout");
static_assert(offsetof(OmniShadow::Candidate, m_DistanceSq) == 0x8, "OmniShadow::Candidate layout");
static_assert(sizeof(OmniShadow::Caster) == 0x10, "OmniShadow::Caster layout");
static_assert(offsetof(OmniShadow::Caster, m_Type) == 0xc, "OmniShadow::Caster layout");

}  // namespace gfx
