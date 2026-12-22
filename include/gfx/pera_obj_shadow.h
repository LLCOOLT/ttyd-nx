#pragma once

// gfx::PeraObjShadow (RTTI names): the shadows of the paper characters ("pera"). Only part of
// the members are mapped.

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gfx/cam/viewproj.h"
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

// gfx::Volume (RTTI names, from its lambdas): the placing of a caster's shadow volume, a cube mesh
// put on the light's view volume, in a constant buffer.
class Volume {
public:
    // What the buffers hold (0x60 bytes): the world matrix of the volume's cube and its inverse,
    // each as 3 columns of 4.
    struct Data {
        nn::util::FloatColumnMajor4x3 m_World;    // 0x00
        nn::util::FloatColumnMajor4x3 m_Inverse;  // 0x30
    };
    static_assert(sizeof(Data) == 0x60);

    // Both buffers start as the identity (inlined into PeraObjShadow's constructor).
    explicit Volume(Manager& manager);
    // Finalizes the buffers (inlined into PeraObjShadow's destructor).
    ~Volume() { m_Buffer.finalize(); }
    // Writes the other buffer (inlined into PeraObjShadow::calc).
    void update(const nn::util::MatrixRowMajor4x3f& world, const nn::util::MatrixRowMajor4x3f& inverse);

    UniformBuffer m_Buffer;  // 0x00
};

class PeraObjShadow : public RenderObj, private UtilMixin {
public:
    // The full-screen quad the shadows are resolved with: two buffers and its vertex state
    // (0xc8 bytes; the class name is not known).
    struct Mesh;
    // The shadow of one caster, by name (0x230 bytes; the class name is not known). The first part
    // is what the model's calcView is handed to gather the box of its shapes (the same layout as
    // models::CalcViewArg, whose bounds start at 0x10).
    struct Caster {
        s32 m_State = 1;                        // 0x000: 0xc (the pass the models collect for) once made
        u8 m_Byte4 = 0;                         // 0x004: cleared by the constructor (use not traced)
        u8 pad_5[0x10 - 0x5];
        nn::g3d::Aabb m_Bounds;                 // 0x010: the box of the shapes of a mass-instanced model
        // Six lists the caster fills while the views are fitted (their element types are not
        // traced; only their destruction is seen).
        std::vector<u8> m_Lists[6];             // 0x030
        // 0x0c0: six bytes the constructor clears (their use is not traced; main's map operator[]
        // stores them, with every member initialiser below, after zeroing the new node)
        s32 m_Unk0c0 = 0;
        s16 m_Unk0c4 = 0;
        u8 pad_c6[0xd0 - 0xc6];
        std::unique_ptr<element::Manager> m_Elements;  // 0x0d0
        ModelObj* m_Model = nullptr;            // 0x0d8
        cam::RenderView m_View;                 // 0x0e0: the caster's light view
        u8 pad_1d0[0x210 - 0x1d0];
        s32 m_Slot;                             // 0x210: the order the casters were found in; picks the constant buffers
        s32 m_Index = -1;                       // 0x214: the same, kept for the passes
        bool m_Enable = false;                  // 0x218: inside the camera's view (always, for a mass-instanced model)
        bool m_IsMainKind = true;               // 0x219: the component's kind is 0 or 2, not the NPC kind
        u8 pad_21a[0x21c - 0x21a];
        s32 m_Kind = 0;                         // 0x21c: the component's kind (PeraShadowComponent::m_Kind)
        // 0x220: what calcShadowMtxs returned, a skinned (non-rigid) shape cast (picks the larger
        // map; calcShadowMtxsFromBounds' result for a mass-instanced model)
        bool m_HasSkinnedShape = false;
        u8 pad_221[0x224 - 0x221];
        s32 m_Channel = 0;                      // 0x224: the channel's settings the shadow uses
        bool m_Flag228 = false;                 // 0x228: the component's byte 0x75
        bool m_UsesDarknessFade = true;         // 0x229: PeraShadowComponent::m_UsesDarknessFade
        bool m_IsMassInstanced = false;         // 0x22a: the model's name holds "ExtObj"
        u8 pad_22b[0x230 - 0x22b];
    };

    explicit PeraObjShadow(Manager& manager);  // 0x71009e1e9c (not finished)
    ~PeraObjShadow() override;                 // 0x71009e3b30
    // Gathers the casters and fits the shadow views (0x71009e4468; not finished).
    void calc() override;
    // Copies the views to the renderer and collects each enabled caster's model (0x71009e806c).
    void prepareDraw() override;
    // Event 1 forgets every caster and resets each channel's occlusion (0x71009e8d54).
    bool onEvent(s32 event, const void* arg) override;
    // Hands the object to the manager's delayed deletion (0x71009e43a0).
    bool destroy() override;
    void draw(CommandBuffer& buffer) override;                   // 0x71009e6ed0
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71009e8288
    // Binds the shadow texture and its sampler to texture slot 11 of the pixel and compute stages
    // (0x71009e82a4; slot 10, called by the "AR_PeraObjShadow" transfer object).
    void drawPost(CommandBuffer& buffer) override;
    // The "pera_shadow" parameters (0x71009e8374).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the shadows (0x71009e6f10; name from its lambdas, the flag is not traced).
    void _drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);
    // Writes the stencil mask of the elements that take no sun shadow (inlined into _drawCore).
    void _createDisableSunShadowMask(CommandBuffer& buffer, bool afterReflection);
    // Builds the eight depth-stencil states of the passes (inlined into the constructor in main).
    void _initializeDepthStencilState();

    // The shadow settings of one channel (the pera shadow natives' `channel`).
    struct alignas(16) Channel {
        // Handed to the shaders with the two mapping values; not set by the parameters (names
        // invented).
        f32 m_ShaderValue0 = 0.4f;          // 0x00
        f32 m_ShadowMappingNear = 0.0f;     // 0x04
        f32 m_ShaderValue8 = 1.0f;          // 0x08
        f32 m_DarknessMappingMin = 0.0f;    // 0x0c
        bool m_UsesDarkness = false;        // 0x10: "usePeraShadowDarkness"
        s32 m_Darkness = 100;               // 0x14: "peraShadowDarkness"
        s32 m_Field18 = 0;                  // 0x18: cleared by the constructor (use not traced)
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
    // The shadow maps of one size (128, 64, 256 and 512 texels square, in this order; 0x140 bytes,
    // the type name is not known): two textures, the blur frame buffer and the Gaussian blur.
    struct SizeLevel {
        util::TextureSet m_Maps[2];                  // 0x000
        std::unique_ptr<FrameBuffer> m_BlurBuffer;   // 0x130
        std::unique_ptr<GaussianFilter> m_Gaussian;  // 0x138
    };
    // A texture before the levels (not finalized by the destructor; use not traced).
    util::TextureSet m_ExtraMap;                    // 0x7e8
    SizeLevel m_Levels[TEXTURE_SIZE_COUNT];         // 0x880
    // The blend and depth-stencil states and the rasterizers of the shadow passes (names invented).
    nn::gfx::BlendState m_Blend;            // 0xd80: blend mode 0
    nn::gfx::BlendState m_MaskBlend;        // 0xda8: blend mode 10, red and alpha written
    // The depth-stencil states (_initializeDepthStencilState). The pairs are arrays of their own:
    // main's destructor destroys each pair as a two element array. Each pair's [1] is the one used
    // after the reflection.
    nn::gfx::DepthStencilState m_ClearDs;           // 0xdd0: no depth or stencil test
    nn::gfx::DepthStencilState m_VolumeMaskDs[2];   // 0xdec: marks the shadow volume's cube
    nn::gfx::DepthStencilState m_ReceiverDs;        // 0xe24: marks the receivers
    nn::gfx::DepthStencilState m_ReceiveDs[2];      // 0xe40: the receive draw
    nn::gfx::DepthStencilState m_LastReceiveDs[2];  // 0xe78: the last caster's receive draw
    nn::gfx::RasterizerState m_Rasterizer;        // 0xeb0
    nn::gfx::RasterizerState m_ScissorRasterizer;  // 0xee0
    util::Sampler m_ShadowSampler;          // 0xf10 (provisional name)
    util::Sampler m_BorderLinearSampler;    // 0xf90: clamped to a white border, linear
    util::Sampler m_BorderPointSampler;     // 0x1010: clamped to a white border, point
    s32 m_BlurSamplingCount;                // 0x1090
    f32 m_BlurIntensity;                    // 0x1094
    f32 m_BlurBias;                         // 0x1098: the variance of the blur's Gaussian
    s32 m_MaxCasterCount;                   // 0x109c: MAX_CASTERS, reset by calc
    // m_ReceiveConstants' layout (0xc0 bytes; names invented).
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
    // m_CasterConstants' layout (0x6c bytes; names invented).
    struct CasterConstants {
        nn::util::FloatColumnMajor4x4 m_ViewProj;  // 0x00
        f32 m_Mapping[4];        // 0x40: the channel's first three values, then 0
        f32 m_LightDir[4];       // 0x50
        nn::util::Float3 m_Center;  // 0x60: the shadow camera's eye (the centre of its near plane)
    };
    // Per caster slot: for the full-screen receive draw (slot 4), the shadow view and its inverse,
    // the fade and blur settings and the light direction; for the casters' draw into the map
    // (slot 11, 0x6c bytes), the view-projection with the mapping values; and the blur scale.
    std::array<UniformBuffer, MAX_CASTERS> m_ReceiveConstants;    // 0x10a0
    std::array<UniformBuffer, MAX_CASTERS> m_CasterConstants;     // 0x38a0
    std::array<UniformBuffer, MAX_CASTERS> m_BlurScaleConstants;  // 0x60a0
    Texture* m_ShadowTexture;               // 0x88a0 (provisional name)
    // Six shaders of the shadow passes (their types are not traced).
    std::shared_ptr<Shader> m_Shaders[6];  // 0x88a8
    s32 m_CasterCount;                      // 0x8908: casters whose shadow volume is not empty this frame
    s32 m_Flag75CasterCount;                // 0x890c: of them, those whose component has byte 0x75
    s32 m_MaxChannelCount;                  // 0x8910
    u8 pad_8914[0x8920 - 0x8914];
    static const s32 CHANNEL_COUNT = 2;
    Channel m_Channels[CHANNEL_COUNT];      // 0x8920
    // Set by the constructor; nothing is known to read it (the same 0.8 as calcShadowMtxs' circle
    // fit, which uses its own constant; name a guess).
    f32 m_CircleScale = 0.8f;               // 0x8a00
    // How far before the box (toward the light) the shadow camera's near plane is, and how far past
    // it its far plane is, in world units (calcShadowMtxs' offset and depth). Set only by the
    // constructor: no parameter key reads them.
    f32 m_NearOffset = 0.5f;                // 0x8a04
    f32 m_FarDepth = 0.0f;                  // 0x8a08
    // The sun shadow's "to occlusion" percentage (ShadowReceiver's, scaled by the channel's).
    s32 m_SunShadowToOcclusion;             // 0x8a0c
    // 0x8a10-0x8a15: set by the constructor (uses not traced but for m_LimitBreakMode).
    bool m_Flag8a10 = true;                 // 0x8a10
    bool m_Flag8a11 = true;                 // 0x8a11
    // The casters of the NPC kind (and the like) shadow only while this is set.
    bool m_LimitBreakMode;                  // 0x8a12
    bool m_Flag8a13 = true;                 // 0x8a13
    bool m_Flag8a14 = true;                 // 0x8a14
    bool m_Flag8a15 = true;                 // 0x8a15
    bool m_UsesHighQualityForNpc;           // 0x8a16: "useHighLevelShadowTexForNPC"
    // Picks the 64 texel map in place of the 128 one where m_UsesHighQualityForNpc allows a choice.
    bool m_UsesSmallTexture;                // 0x8a17
    bool m_DisableScaleOffsetVolumeForNpc;  // 0x8a18
};

// Read off its unique_ptr reset (0x71009e4240): both buffers are finalized with m_Device, then the
// layout's vertex state (and its memory).
struct PeraObjShadow::Mesh {
    explicit Mesh(nn::gfx::Device* device) : m_Device(device) {}
    // FAKE: the global operator new's body as a class one (see eft::Emitter::operator new): main keeps the counts'
    // zero stores before it reads the manager's memory, so the new mesh is not known to be apart from the manager.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }
    ~Mesh();  // inlined in the reset (src/gfx/pera_obj_shadow.cpp)

    nn::gfx::Device* m_Device;       // 0x00
    // Two members, not an array: main forms the index buffer's +0x50 without an array's +8.
    nn::gfx::Buffer m_VertexBuffer;  // 0x08
    nn::gfx::Buffer m_IndexBuffer;   // 0x50
    util::VertexLayout m_Layout;     // 0x98
    // The sizes of the buffers' contents (names invented; the constructor clears only the counts).
    // A count is a struct of its own: main keeps its zeroing apart from the later store of the value.
    struct Count {
        s32 m_Value;
    };
    Count m_VertexCount = Count();   // 0xd0
    s32 m_VertexBufferSize;          // 0xd4
    Count m_IndexCount = Count();    // 0xd8
    s32 m_IndexBufferSize;           // 0xdc
};

}  // namespace gfx
