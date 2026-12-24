#pragma once

// gfx::PeraObjShadow: the shadows of the paper characters ("pera"). Each caster gets a small
// shadow map of its own.

#include <stddef.h>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gfx/cam/viewproj.h"
#include "gfx/models/default_obj.h"
#include "gfx/render_obj.h"
#include "gfx/texture.h"
#include "gfx/util/sampler.h"
#include "gfx/util/state.h"
#include "gfx/util_mixin.h"
#include "gfx/uniform_buffer.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_Bounding.h"

namespace gfx {

namespace element {
class Manager;
}
class FrameBuffer;
class GaussianFilter;
class ModelObj;
class SceneObj;
class Shader;

/**
 * gfx::Volume: where a caster's shadow volume is: a cube mesh put on the light's view volume, in
 * a constant buffer.
 */
class Volume {
public:
    /**
     * What the buffers hold (0x60 bytes): the world matrix of the volume's cube and its inverse, each as 3
     * columns of 4.
     */
    struct Data {
        nn::util::FloatColumnMajor4x3 m_World;    // 0x00
        nn::util::FloatColumnMajor4x3 m_Inverse;  // 0x30
    };
    static_assert(sizeof(Data) == 0x60);

    /** Both buffers start as the identity. */
    explicit Volume(Manager& manager);
    /** Finalizes the buffers. */
    ~Volume() { m_Buffer.finalize(); }
    /** Writes the other buffer. */
    void update(const nn::util::MatrixRowMajor4x3f& world, const nn::util::MatrixRowMajor4x3f& inverse);

    UniformBuffer m_Buffer;  // 0x00
};
static_assert(sizeof(Volume) == 0xa0, "Volume layout");

/**
 * The shadows of the paper characters ("pera_shadow"). Each caster gets a small map of its own, drawn from the
 * light's side; the pixels behind it are darkened in m_ShadowTexture, which the lighting reads.
 */
class PeraObjShadow : public RenderObj, private UtilMixin {
public:
    // The mesh the shadow volume is drawn with. Unknown: the game's name of the class.
    struct Mesh;
    /** What a caster is made from: the model, the bounds it gathers and the elements it collects. */
    struct CasterModel {
        // What the model's calcView is given (TYPE_PERA_SHADOW); a mass-instanced model adds the boxes of its
        // instances to it.
        models::CalcViewArg m_Arg;
        std::unique_ptr<element::Manager> m_Elements;  // 0x0d0
        ModelObj* m_Model = nullptr;            // 0x0d8
    };
    /** The shadow of one caster, by name (0x230 bytes; the class name is not known). */
    struct Caster : CasterModel {
        cam::RenderView m_View;                 // 0x0e0: the caster's light view
        u8 pad_1d0[0x210 - 0x1d0];
        s32 m_Slot;                             // 0x210: the order the casters were found in; picks the constant buffers
        s32 m_Index = -1;                       // 0x214: the same, kept for the passes
        bool m_Enable = false;                  // 0x218: inside the camera's view (always, for a mass-instanced model)
        bool m_IsMainKind = true;               // 0x219: any kind but PeraShadowComponent::CASTER_NPC
        u8 pad_21a[0x21c - 0x21a];
        s32 m_Kind = 0;                         // 0x21c: the component's kind (PeraShadowComponent::m_Kind)
        // 0x220: a skinned shape casts, which picks the larger map (what calcShadowMtxs returned).
        bool m_HasSkinnedShape = false;
        u8 pad_221[0x224 - 0x221];
        s32 m_Channel = 0;                      // 0x224: the channel's settings the shadow uses
        bool m_CastsAfterReflection = false;                 // 0x228: PeraShadowComponent's flag of the same name
        bool m_UsesDarknessFade = true;         // 0x229: PeraShadowComponent::m_UsesDarknessFade
        bool m_IsMassInstanced = false;         // 0x22a: the model's name holds "ExtObj"
    };

    explicit PeraObjShadow(Manager& manager);
    ~PeraObjShadow() override;
    /** Gathers the casters and fits a light camera to each. */
    void calc() override;
    /** Copies the views to the renderer and collects each enabled caster's model. */
    void prepareDraw() override;
    /** EVENT_RESET_SCRIPT_SETTINGS forgets every caster and resets each channel's occlusion. */
    bool onEvent(s32 event, const void* arg) override;
    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    /** Draws the shadows and binds the result for the lighting. */
    void draw(CommandBuffer& buffer) override;
    /** Draws the shadows of the casters that come before the reflection. Always returns true. */
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    /**
     * Binds the shadow texture and its sampler to texture slot 11 of the pixel and compute stages (the
     * "AR_PeraObjShadow" transfer object calls it too).
     */
    void drawPost(CommandBuffer& buffer) override;
    /** Exchanges the "pera_shadow" parameters with `archive`. */
    void exchangeParams(ParamArchive& archive) override;
    /**
     * Draws the shadows of the casters that come before the reflection, or those after it. Always returns
     * true.
     */
    bool _drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);
    /** Darkens the scene behind one caster's shadow map, isLast for the last caster of the pass. */
    void _drawReceive(CommandBuffer& buffer, DepthBuffer* sceneDepth, s32 casterIndex, s32 sizeIndex, s32 channel,
                      bool usesDarknessFade, bool afterReflection, bool isLast);
    /** Marks the elements that take no sun shadow in the stencil. */
    void _createDisableSunShadowMask(CommandBuffer& buffer, bool afterReflection);
    /** Builds the depth-stencil states of the passes. */
    void _initializeDepthStencilState();

    /** The shadow settings of one channel (the pera shadow natives' `channel`). */
    struct alignas(16) Channel {
        // Handed to the shaders with the two mapping values; not set by the parameters.
        f32 m_ShaderValue0 = 0.4f;          // 0x00
        f32 m_ShadowMappingNear = 0.0f;     // 0x04
        f32 m_ShaderValue8 = 1.0f;          // 0x08
        f32 m_DarknessMappingMin = 0.0f;    // 0x0c
        bool m_UsesDarkness = false;        // 0x10: "usePeraShadowDarkness"
        s32 m_Darkness = 100;               // 0x14: "peraShadowDarkness"
        s32 reserved_18 = 0;                  // 0x18
        f32 m_SunShadowToOcclusion = 1.0f;  // 0x1c
        bool m_UseOffsetLightDir = true;    // 0x20
        f32 m_ThresholdAngleDeg = 60.0f;    // 0x24
        bool m_EnableBlurFade = true;       // 0x28
        f32 m_BlurMinRate = 0.2f;           // 0x2c
        f32 m_BlurMaxRate = 2.0f;           // 0x30
        bool m_UsesDir = false;             // 0x34: "usePeraShadowLightDir"
        f32 m_Azimuth = 125.0f;             // 0x38
        f32 m_Altitude = 70.0f;             // 0x3c
        u8 pad_40[0x50 - 0x40];
        bool m_EnableDarknessFade = true;   // 0x50
        f32 m_DarknessMinRate = 0.0f;       // 0x54
        f32 m_DarknessMaxRate = 8.0f;       // 0x58
        bool m_EnableCutY = false;          // 0x5c
        f32 m_ThresholdCutY = 0.0f;         // 0x60
        bool m_IgnoreMinimumVariance = true;  // 0x64
        Channel() {}
    };

    // The shadow maps come in four sizes, picked per caster by Caster::m_Kind, the size of its shadow
    // volume and the two "NPC" switches: 128, 64, 256 and 512 texels square, in this order.
    static const s32 TEXTURE_SIZE_COUNT = 4;
    static const s32 TEXTURE_SIZES[TEXTURE_SIZE_COUNT];
    // At most this many casters shadow at once (the constant buffer sets below).
    static const s32 MAX_CASTERS = 64;

    std::unique_ptr<Mesh> m_Mesh;           // 0x5b0
    // One constant buffer per caster slot, bound while the slot's shadow map is drawn.
    std::unique_ptr<Volume> m_SlotConstants[MAX_CASTERS];  // 0x5b8
    std::unique_ptr<element::Manager> m_ElementManager;     // 0x7b8: the elements of the casters' models
    std::map<std::string, Caster> m_Casters;  // 0x7c0
    // The scene whose models cast (waitUpdateTask is called before the models are read).
    SceneObj* m_CasterScene;                // 0x7d8
    cam::Viewproj* m_Camera;                // 0x7e0: the view the scene is drawn from
    /**
     * The shadow maps of one size (128, 64, 256 and 512 texels square, in this order; 0x140 bytes, the type
     * name is not known): two textures, the blur frame buffer and the Gaussian blur.
     */
    struct SizeLevel {
        util::TextureSet m_Maps[2];                  // 0x000
        std::unique_ptr<FrameBuffer> m_BlurBuffer;   // 0x130
        std::unique_ptr<GaussianFilter> m_Gaussian;  // 0x138
    };
    // A texture before the levels. The destructor does not finalize it. Unknown: its use.
    util::TextureSet m_ExtraMap;                    // 0x7e8
    SizeLevel m_Levels[TEXTURE_SIZE_COUNT];         // 0x880
    // The blend and depth-stencil states and the rasterizers of the shadow passes.
    nn::gfx::BlendState m_Blend;            // 0xd80: no blending
    nn::gfx::BlendState m_MaskBlend;        // 0xda8: the smaller value; writes red and alpha
    // The depth-stencil states (_initializeDepthStencilState). Each pair's [1] is the one used after the
    // reflection.
    nn::gfx::DepthStencilState m_ClearDs;           // 0xdd0: no depth or stencil test
    nn::gfx::DepthStencilState m_VolumeMaskDs[2];   // 0xdec: marks the shadow volume's cube
    nn::gfx::DepthStencilState m_NoShadowDs;        // 0xe24: marks the elements that take no shadow
    nn::gfx::DepthStencilState m_ReceiveDs[2];      // 0xe40: the receive draw
    nn::gfx::DepthStencilState m_LastReceiveDs[2];  // 0xe78: the last caster's receive draw
    nn::gfx::RasterizerState m_Rasterizer;        // 0xeb0
    nn::gfx::RasterizerState m_ScissorRasterizer;  // 0xee0
    util::Sampler m_ShadowSampler;  // 0xf10
    util::Sampler m_BorderLinearSampler;    // 0xf90: clamped to a white border, linear
    util::Sampler m_BorderPointSampler;     // 0x1010: clamped to a white border, point
    s32 m_BlurSamplingCount;                // 0x1090
    f32 m_BlurIntensity;                    // 0x1094
    f32 m_BlurBias;                         // 0x1098: the variance of the blur's Gaussian
    s32 m_MaxCasterCount;                   // 0x109c: MAX_CASTERS, reset by calc
    /** m_ReceiveConstants' layout (0xc0 bytes). */
    struct ReceiveConstants {
        nn::util::FloatColumnMajor4x4 m_ViewProj;         // 0x00
        nn::util::FloatColumnMajor4x4 m_InverseViewProj;  // 0x40
        f32 m_LightKept;        // 0x80: 1 - darkness / 100
        f32 m_DarknessMinRate;  // 0x84
        f32 m_DarknessMaxRate;  // 0x88
        f32 m_DarknessFade;     // 0x8c: 1 with the darkness fade on
        f32 m_BlurMinRate;      // 0x90
        f32 m_BlurMaxRate;      // 0x94
        f32 m_BlurFade;         // 0x98: 1 with the blur fade on
        f32 m_ToOcclusion;      // 0x9c: m_SunShadowToOcclusion / 100, 0 to 1
        f32 m_LightDir[4];      // 0xa0
        f32 m_Mapping[4];       // 0xb0: the channel's first four values (shadow mapping near, darkness mapping min)
    };
    /** m_CasterConstants' layout (0x6c bytes). */
    struct CasterConstants {
        nn::util::FloatColumnMajor4x4 m_ViewProj;  // 0x00
        f32 m_Mapping[4];        // 0x40: the channel's first three values, then 0
        f32 m_LightDir[4];       // 0x50
        nn::util::Float3 m_Center;  // 0x60: the shadow camera's eye (the centre of its near plane)
    };
    // Per caster: for the full-screen receive draw, the light's view and its inverse, the fade and blur
    // settings and the light direction; for the casters' draw into the map, the view-projection with the
    // mapping values; and the blur scale.
    std::array<UniformBuffer, MAX_CASTERS> m_ReceiveConstants;    // 0x10a0
    std::array<UniformBuffer, MAX_CASTERS> m_CasterConstants;     // 0x38a0
    std::array<UniformBuffer, MAX_CASTERS> m_BlurScaleConstants;  // 0x60a0
    Texture* m_ShadowTexture;  // 0x88a0
    // [0-3] "receive_pera_shadow": 1 with the darkness fade, 2 without a minimum variance; [4] the copies of
    // the blur, [5] the mask of the volume.
    std::shared_ptr<Shader> m_Shaders[6];  // 0x88a8
    // [0] the casters whose shadow volume is not empty this frame, [1] those of them that cast after the
    // reflection.
    s32 m_CasterCounts[2];                  // 0x8908
    s32 m_MaxChannelCount;                  // 0x8910
    u8 pad_8914[0x8920 - 0x8914];
    static const s32 CHANNEL_COUNT = 2;
    Channel m_Channels[CHANNEL_COUNT];      // 0x8920
    // Guess: the name. Nothing reads it; calcShadowMtxs has the same 0.8 for its circle as a constant.
    f32 m_CircleScale = 0.8f;               // 0x8a00
    // How far before the box (toward the light) the shadow camera's near plane is, and how far past it its
    // far plane is, in world units. Only the constructor sets them.
    f32 m_NearOffset = 0.5f;                // 0x8a04
    f32 m_FarDepth = 0.0f;                  // 0x8a08
    // The sun shadow's "to occlusion" percentage (ShadowReceiver's, scaled by the channel's).
    s32 m_SunShadowToOcclusion;             // 0x8a0c
    // Switches that only the constructor sets: the maps are blurred, the receive draw tests the depth.
    bool m_BlursMap = true;                 // 0x8a10
    bool m_TestsDepth = true;                 // 0x8a11
    // The casters of the NPC kind (and the like) shadow only while this is set.
    bool m_LimitBreakMode;                  // 0x8a12
    bool m_ReceivesLinear = true;                 // 0x8a13
    bool m_BlursLinear = true;                 // 0x8a14
    bool reserved_8a15 = true;                 // 0x8a15
    bool m_UsesHighQualityForNpc;           // 0x8a16: "useHighLevelShadowTexForNPC"
    // Picks the 64 texel map in place of the 128 one where m_UsesHighQualityForNpc allows a choice.
    bool m_UsesSmallTexture;                // 0x8a17
    bool m_DisableScaleOffsetVolumeForNpc;  // 0x8a18
};
static_assert(sizeof(PeraObjShadow) == 0x8a20, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_Mesh) == 0x5b0, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_MaskBlend) == 0xda8, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_BorderLinearSampler) == 0xf90, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_ShadowTexture) == 0x88a0, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_BlursMap) == 0x8a10, "PeraObjShadow layout");
static_assert(offsetof(PeraObjShadow, m_DisableScaleOffsetVolumeForNpc) == 0x8a18, "PeraObjShadow layout");
static_assert(sizeof(PeraObjShadow::CasterModel) == 0xe0, "PeraObjShadow::CasterModel layout");
static_assert(offsetof(PeraObjShadow::CasterModel, m_Model) == 0xd8, "PeraObjShadow::CasterModel layout");
static_assert(sizeof(PeraObjShadow::Caster) == 0x230, "PeraObjShadow::Caster layout");
static_assert(offsetof(PeraObjShadow::Caster, m_View) == 0xe0, "PeraObjShadow::Caster layout");
static_assert(offsetof(PeraObjShadow::Caster, m_Kind) == 0x21c, "PeraObjShadow::Caster layout");
static_assert(offsetof(PeraObjShadow::Caster, m_IsMassInstanced) == 0x22a, "PeraObjShadow::Caster layout");
static_assert(sizeof(PeraObjShadow::Channel) == 0x70, "PeraObjShadow::Channel layout");
static_assert(offsetof(PeraObjShadow::Channel, m_SunShadowToOcclusion) == 0x1c, "PeraObjShadow::Channel layout");
static_assert(offsetof(PeraObjShadow::Channel, m_Azimuth) == 0x38, "PeraObjShadow::Channel layout");
static_assert(offsetof(PeraObjShadow::Channel, m_IgnoreMinimumVariance) == 0x64, "PeraObjShadow::Channel layout");
static_assert(sizeof(PeraObjShadow::SizeLevel) == 0x140, "PeraObjShadow::SizeLevel layout");
static_assert(offsetof(PeraObjShadow::SizeLevel, m_Gaussian) == 0x138, "PeraObjShadow::SizeLevel layout");
static_assert(sizeof(PeraObjShadow::ReceiveConstants) == 0xc0, "PeraObjShadow::ReceiveConstants layout");
static_assert(offsetof(PeraObjShadow::ReceiveConstants, m_BlurMinRate) == 0x90,
              "PeraObjShadow::ReceiveConstants layout");
static_assert(offsetof(PeraObjShadow::ReceiveConstants, m_Mapping) == 0xb0, "PeraObjShadow::ReceiveConstants layout");
static_assert(sizeof(PeraObjShadow::CasterConstants) == 0x6c, "PeraObjShadow::CasterConstants layout");
static_assert(offsetof(PeraObjShadow::CasterConstants, m_Center) == 0x60, "PeraObjShadow::CasterConstants layout");

/** The cube the shadow volumes are drawn with: its two buffers and their vertex state. */
struct PeraObjShadow::Mesh {
    explicit Mesh(nn::gfx::Device* device) : m_Device(device) {}
    /** Allocates from the global heap. */
    // FAKE: the global operator new written out as one of the class, which decides the
    // order of the constructor's first writes.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }
    /** Releases the buffers, the vertex state and its memory. */
    ~Mesh();

    nn::gfx::Device* m_Device;       // 0x00
    nn::gfx::Buffer m_VertexBuffer;  // 0x08
    nn::gfx::Buffer m_IndexBuffer;   // 0x50
    util::VertexLayout m_Layout;     // 0x98
    /** The size of a buffer's contents; the constructor clears only the counts. */
    struct Count {
        s32 m_Value;
    };
    Count m_VertexCount = Count();   // 0xd0
    s32 m_VertexBufferSize;          // 0xd4
    Count m_IndexCount = Count();    // 0xd8
    s32 m_IndexBufferSize;           // 0xdc
};
static_assert(sizeof(PeraObjShadow::Mesh) == 0xe0, "PeraObjShadow::Mesh layout");
static_assert(offsetof(PeraObjShadow::Mesh, m_IndexBufferSize) == 0xdc, "PeraObjShadow::Mesh layout");

}  // namespace gfx
