#pragma once

// gfx::VirtualScene (RTTI: `gfx::VirtualScene : gfx::SceneObj, private gfx::UtilMixin`): draws the
// models with a gfx::VirtualRenderComponent into the monitor textures that the field's monitor
// models show. Parameter names come from the property set ("virtual_scene"); the other member
// names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>
#include <vector>

#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class GaussianFilter;

class VirtualScene : public SceneObj, private UtilMixin {
public:
    // Empty (0x71009dc15c).
    void prepareDraw() override;
    // Event 1 makes the camera use the screen's aspect (0x71009dc70c).
    bool onEvent(s32 event, const void* arg) override;
    // The "virtual_scene" parameters (0x71009dc728).
    void exchangeParams(ParamArchive& archive) override;

    // The camera kinds of SetVirtualSceneCamera and SetVirtualSceneCameraOrtho.
    static const s32 CAMERA_PERSPECTIVE = 4;
    static const s32 CAMERA_ORTHO = 5;

    // The monitors drawn into (SetVirtualSceneMonitorCount; MonitorComponent::m_MonitorId picks one).
    static const s32 MONITOR_COUNT = 2;
    // The camera kinds calc handles besides those: 0 frames the models, 1 moves to the framed
    // position, 3 leaves the camera as it is (provisional reading).
    static const s32 CAMERA_FRAME = 0;
    static const s32 CAMERA_FRAMED = 1;
    static const s32 CAMERA_KEEP = 3;

    // What m_Constants holds (0x4c bytes; slot 11 of the vertex and pixel stages).
    struct Constants {
        nn::util::FloatColumnMajor4x4 m_ViewProj;  // 0x00: m_ViewProjMtx transposed
        nn::util::Float3 m_Eye;                    // 0x40
    };

    // The monitors' camera (names invented). One sub-object: main reaches m_Fovy through its address.
    struct CameraParam {
        nn::util::Float3 m_Eye;              // 0x00
        nn::util::Float3 m_At;               // 0x0c
        nn::util::Float3 m_Up;               // 0x18
        f32 m_Fovy = 0.0f;                   // 0x24: radians
        f32 m_Aspect = 16.0f / 9.0f;         // 0x28
        f32 m_Near = 1.0f;                   // 0x2c
        f32 m_Far = 1000.0f;                 // 0x30
        f32 m_OrthoLeft = -1.0f;             // 0x34
        f32 m_OrthoTop = 1.0f;               // 0x38
        f32 m_OrthoBottom = -1.0f;           // 0x3c
        f32 m_OrthoRight = 1.0f;             // 0x40
    };

    // The box around the models, filled by the framing camera. One sub-object: main reaches m_Dir through its address.
    struct BoundsParam {
        nn::util::Vector3fType m_Min;  // 0x00
        nn::util::Vector3fType m_Max;  // 0x10
        nn::util::Vector3fType m_Dir;  // 0x20: zeroed by calc
    };

    explicit VirtualScene(Manager& manager);  // 0x71009da8c0
    ~VirtualScene() override;                 // 0x71009dc8dc
    // Finalizes the monitors, the depth buffer and the constants, then the scene (0x71009db268).
    bool destroy() override;
    // Collects the models with a virtual render component, frames the camera and refills the
    // constants (0x71009db3e0).
    void calc() override;
    // Draws each monitor's models into its texture, blurred when m_EnablesPostEffect is set
    // (0x71009dc160).
    void draw(CommandBuffer& buffer) override;

    // Creates the monitor textures and the depth buffer (inlined into the constructor; the RTTI
    // names a lambda of it).
    void _initializeResource();

    util::TextureSet m_Monitors[MONITOR_COUNT];   // 0x700: 1024 x 1024
    util::TextureSet m_BlurTexture;               // 0x830: 256 x 256, the blur's other side
    std::unique_ptr<DepthBuffer> m_MonitorDepth;  // 0x8c8: 1024 x 1024, shared by the monitors
    s32 m_ResolutionType;                         // 0x8d0
    u8 pad_8d4[0x8d8 - 0x8d4];
    std::vector<void*> m_Spare;                   // 0x8d8: freed by the destructor, not traced
    // The scenes whose models are drawn (set by wld::GfxObj; provisional names): the field's and,
    // for the orthographic camera, the 2D layer's.
    SceneObj* m_SourceScene;                      // 0x8f0
    SceneObj* m_SourceOrthoScene;                 // 0x8f8
    CameraParam m_CameraParam;                    // 0x900
    u8 pad_944[0x950 - 0x944];
    nn::util::FloatRowMajor4x4 m_ViewProjMtx;     // 0x950
    UniformBuffer m_Constants;                    // 0x990: Constants
    bool m_IsResolutionChanged;                   // 0xa30
    u8 pad_a31[0xa40 - 0xa31];
    // The box around the models, from the components' bounds (camera kind 0).
    BoundsParam m_Bounds;                         // 0xa40
    s32 m_CameraType;                             // 0xa70
    u8 pad_a74[0xa80 - 0xa74];
    nn::util::Vector3fType m_CaptureRangeScale;   // 0xa80
    nn::util::Vector3fType m_CaptureRangeOffset;  // 0xa90
    nn::util::Vector3fType m_FramedEye;           // 0xaa0: the eye camera kind 0 found
    nn::util::Vector3fType m_CameraPos;           // 0xab0
    bool m_IsBegun;                               // 0xac0: between Begin- and EndVirtualScene
    bool m_EnablesPostEffect;                     // 0xac1
    bool m_UsesScreenAspect;                      // 0xac2
    u8 pad_ac3[0xac8 - 0xac3];
    std::unique_ptr<RenderObj> m_Spare2;          // 0xac8: cleared by the constructor, not traced
    s32 m_MonitorCount;                           // 0xad0
    s32 m_BlurSamplingCount;                      // 0xad4
    f32 m_BlurIntensity;                          // 0xad8
    f32 m_BlurBias;                               // 0xadc
    std::unique_ptr<GaussianFilter> m_GaussianFilter;  // 0xae0
    std::shared_ptr<Shader> m_CopyShader;         // 0xae8: "filter"/"copy"
    std::shared_ptr<Shader> m_Spare3;             // 0xaf8: not traced
    nn::gfx::DepthStencilState m_DepthStencil;    // 0xb08: no depth test or write
    nn::gfx::RasterizerState m_Rasterizer;        // 0xb24
    util::Sampler m_Sampler;                      // 0xb58: linear, what the blur reads with
    nn::gfx::BlendState m_Blend;                  // 0xbd8
    bool m_ClearsAlphaZero;                       // 0xc00
};
static_assert(sizeof(VirtualScene::Constants) == 0x4c, "VirtualScene::Constants layout");
static_assert(offsetof(VirtualScene::Constants, m_Eye) == 0x40, "VirtualScene::Constants layout");
static_assert(sizeof(VirtualScene::CameraParam) == 0x44, "VirtualScene::CameraParam layout");
static_assert(offsetof(VirtualScene::CameraParam, m_Fovy) == 0x24, "VirtualScene::CameraParam layout");
static_assert(offsetof(VirtualScene::CameraParam, m_OrthoRight) == 0x40, "VirtualScene::CameraParam layout");
static_assert(sizeof(VirtualScene::BoundsParam) == 0x30, "VirtualScene::BoundsParam layout");
static_assert(offsetof(VirtualScene::BoundsParam, m_Dir) == 0x20, "VirtualScene::BoundsParam layout");

static_assert(offsetof(VirtualScene, m_BlurTexture) == 0x830, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_MonitorDepth) == 0x8c8, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_ResolutionType) == 0x8d0, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_CameraParam) == 0x900, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_IsResolutionChanged) == 0xa30, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_CameraType) == 0xa70, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_CameraPos) == 0xab0, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_IsBegun) == 0xac0, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_MonitorCount) == 0xad0, "VirtualScene layout");
static_assert(offsetof(VirtualScene, m_ClearsAlphaZero) == 0xc00, "VirtualScene layout");

}  // namespace gfx
