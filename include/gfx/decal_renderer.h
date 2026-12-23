#pragma once

// gfx::DecalRenderer, gfx::DecalRendererOnShadow (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include <stddef.h>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx/render_obj.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util/state.h"
#include "gfx/util_mixin.h"
#include "util/ptr_holder.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class Camera;
class ColorBuffer;
class SceneObj;
class Shader;

// The variations of one shader of the "decal" archive and the number of values of each of its
// options, which give a variation's index (provisional names; NAME_PROVENANCE.md).
struct DecalShader {
    // Finds the shader `name` in the "decal" archive, records its options' value counts and
    // loads its variations (0x710039a94c).
    void load(const std::string& name);

    // The variation of the option values `values` (one per option, in the options' order): the
    // variations are stored by the values as digits of the options' counts.
    const std::shared_ptr<Shader>& find(const std::vector<s32>& values) const {
        s32 index = 0;
        s32 stride = 1;
        s32 option = 0;
        for (s32 value : values) {
            index += stride * value;
            stride *= m_OptionCounts[option];
            option++;
        }
        return m_Variations[index];
    }

    // The same, out of line (decal_shader.cpp): main's draws keep the vector of the option values,
    // so it was opaque to them until the link.
    const std::shared_ptr<Shader>& select(const std::vector<s32>& values) const;

    std::vector<std::shared_ptr<Shader>> m_Variations;  // 0x00
    std::vector<s32> m_OptionCounts;                    // 0x18
};
static_assert(sizeof(DecalShader) == 0x30, "DecalShader layout");
static_assert(offsetof(DecalShader, m_OptionCounts) == 0x18, "DecalShader layout");

class DecalRenderer : public RenderObj, private UtilMixin {
public:
    // The receive-mask states are built for each of these (provisional name).
    static const s32 MASK_VARIANT_COUNT = 4;

    explicit DecalRenderer(Manager& manager);  // 0x710039ae04
    ~DecalRenderer() override;                 // 0x710039d28c
    // Gathers the decals of the scene's models and writes their constants (0x710039ef84).
    void calc() override;
    // Binds the G-buffer's colour buffers as textures 2-4 of the pixel stage (0x71003a396c; also
    // DecalRendererOnOcclusion::draw).
    void bindGBuffer(CommandBuffer& buffer);
    // Binds the textures and constants of decal `index` and draws it: `mode` 0 draws the box
    // (the indexed unit box of m_BoxVertices), 1 a triangle over the whole screen (the camera
    // is inside the box) (0x71003a3c04; the name is older than what is known of it).
    void bindTextures(CommandBuffer& buffer, s32 index, s32 mode);
    // Which decals drawEx draws (RTTI names the type; the values are invented after their callers).
    enum DrawPass : s32 {
        DRAW_PASS_DEFAULT = 0,          // draw's
        DRAW_PASS_KURURIN = 1,          // "KururinDecal"
        DRAW_PASS_AFTER_GRASS = 2,      // "DeferredDecalAfterGrass"
        DRAW_PASS_SHADOW = 3,           // DecalRendererOnShadow's
        DRAW_PASS_POST_LIGHTING = 4,    // "PostLightingDecal", "AR_PostLightingDecal"
        DRAW_PASS_POST_REFLECTION = 5,  // "PostReflectionDecal"
        DRAW_PASS_FORWARD = 6,          // "ForwardDecal"
        DRAW_PASS_OVERRIDE = 7,         // OverWriteColor::draw's, into m_OverrideTarget
    };
    // m_BoxIndices' triangles: two per face of the unit box (main's 0x7100d231c8).
    static const u32 BOX_INDICES[36];

    // The kinds of decal (the "kind" DecalParams value is not this: calc maps each decal's kind
    // name to it), in the order of the "decal" shader archive's models (provisional names).
    enum Kind : s32 {
        KIND_ANY = 0,              // "_any": the name calc maps every other name to
        KIND_BASE = 1,             // "base": an albedo sticker (alpha-blended into the G-buffer albedo)
        KIND_OCCLUSION = 2,        // "occlusion": black with alpha, darkens the albedo (a contact shadow)
        KIND_DETAIL = 3,           // "detail": writes albedo, normal and material parameters (three G-buffer targets)
        KIND_MULTIMAP = 4,         // "multimap": darkens the albedo and writes a channel of the material target
        KIND_MULTIMAP_HDR = 5,     // "multimap_hdr": the same for the HDR path
        KIND_FAKE_REFLECTION = 6,  // "fake_reflection": adds a fake reflection colour, masked by the G-buffer
        KIND_SHADOW = 7,           // "shadow": a grey shadow value (drawn by DecalRendererOnShadow)
        KIND_OCCLUSION_EX = 8,     // "occlusion_ex": a grey occlusion value (drawn by DecalRendererOnOcclusion)
        KIND_LIGHT = 9,            // "light": a projected light, lit from the G-buffer, added to the HDR scene
        KIND_KURURIN = 10,         // "kururin": a grey edge-colour mask (m_KururinEdgeColor) under stencil tests
        KIND_DARK_FLAME = 11,      // "dark_flame": an alpha-blended colour like "base"
        KIND_COUNT = 12,
    };
    // One decal the scene's models have this frame, as calc writes it (0x1d0 bytes); drawEx
    // passes it to its filter. The box is the decal's unit square (on the bone's x-z plane) and
    // its height along the bone's y axis, scaled by DecalParams 1-3 (provisional names).
    struct LocalData {
        static const s32 TEXTURE_COUNT = 4;
        struct TextureSlot {
            nn::gfx::DescriptorSlot m_Texture;
            nn::gfx::DescriptorSlot m_Sampler;
        };
        // A point left as it is by default: the constructor clears the first corner only.
        struct Corner : nn::util::Vector3f {
            Corner() {}
            Corner(const nn::util::Vector3f& v) : nn::util::Vector3f(v) {}
        };
        Corner m_Corners[4] = {nn::util::Vector3f::ConstantZero};  // 0x00: the square's corners in world space
        nn::util::Vector3f m_Center = nn::util::Vector3f::ConstantZero;  // 0x40: the box's translation
        nn::util::Vector3f m_Normal = nn::util::Vector3f::ConstantZero;  // 0x50: the box's y axis (normalised, by the inverse transpose)
        nn::util::Vector3f m_Tangent = nn::util::Vector3f::ConstantZero;  // 0x60: its x axis, the same way
        f32 m_Height = 0.0f;            // 0x70: the length of the box's y axis
        s32 m_PasteType = 0;            // 0x74: DecalComponent::Decal::m_Param8 (DecalParams 8), the "paste_type" option value
        s32 m_ParamKind = 0;            // 0x78: DecalComponent::Decal's m_Kind (DecalParams 11)
        // Which surfaces the decal leaves alone or targets, chosen by m_ParamKind (kind 5 takes
        // the decal's own flags).
        bool m_ExcludesMap = false;  // 0x7c
        bool m_ExcludesObj = false;  // 0x7d
        bool m_ExcludesChara = false;  // 0x7e
        bool m_TargetsReceiver = false;  // 0x7f
        bool m_TargetsReceiverOnForward = false;  // 0x80
        // The kind's name: the shading model of the decal's material ("occlusion_ex", ...; the
        // last byte is 0).
        char m_KindName[0x20] = {};  // 0x81
        u8 pad_a1[0xa4 - 0xa1];
        Kind m_KindId = KIND_ANY;               // 0xa4: what m_KindName maps to
        TextureSlot m_Textures[TEXTURE_COUNT];  // 0xa8: the _a0, _n0, _d0 and _m0 samplers
        u8 pad_e8[0xf0 - 0xe8];
        nn::util::Vector4f m_Params = nn::util::Vector4f::ConstantZero;  // 0xf0: the intensity and DecalParams 10, 12 and 13
        // The same with the material's "opacity" in w.
        nn::util::Vector4f m_ParamsOpacity = nn::util::Vector4f::ConstantZero;  // 0x100
        // The material's "texsrt0" as the shader takes it (identity without one).
        f32 m_TexSrt[6];  // 0x110
        u8 pad_128[0x130 - 0x128];
        // The material's "emission" and the decal's two apply rates.
        nn::util::Vector4f m_EmissionRates = nn::util::Vector4f::ConstantZero;  // 0x130
        nn::util::MatrixRowMajor4x3fType m_InvBox;  // 0x140: world to the box's space
        s32 m_Pass = 0;            // 0x180: DecalComponent::Decal::Pass
        s32 m_LightParam = 0;      // 0x184: DecalComponent::Decal's
        bool m_UsesDistanceAtten = false;  // 0x188
        std::vector<std::string> m_Shields;  // 0x190: the decal's "Decal_Shield" tags
        // The decal's "Decal_Tag" tags ("owc_mask", ...; provisional name).
        std::vector<std::string> m_Kinds;  // 0x1a8
        // 1 when one of m_Shields named a shield this frame.
        s32 m_UsesDecalShield = 0;  // 0x1c0: the "use_decal_shield" option value
        u8 pad_1c4[0x1d0 - 0x1c4];
    };
    // At most this many shields are kept per frame, and this many reach one decal.
    static const s32 SHIELD_COUNT = 16;
    static const s32 DECAL_SHIELD_COUNT = 12;
    // The number of decals the renderer holds (provisional: the space between the records and
    // the next member).
    static const s32 DECAL_TABLE_COUNT = 80;
    // The "detail" decals' options, by decal (the decal's DecalComponent::Decal flags).
    struct DetailOptions {
        bool m_UsesAlbedo;       // 0x00
        bool m_UsesNormal;       // 0x01
        bool m_UsesDetail;       // 0x02
        bool m_AppliesEmission;  // 0x03
    };
    // What drawEx last set on the command buffer, so that it sets each state once per change.
    struct DrawCache {
        const nn::gfx::BlendState* m_Blend = nullptr;      // 0x00
        const nn::gfx::DepthStencilState* m_DepthStencil = nullptr;  // 0x08
        const nn::gfx::RasterizerState* m_Rasterizer = nullptr;      // 0x10
        const std::shared_ptr<Shader>* m_Shader = nullptr;  // 0x18
        // drawEx's flags (the decals are drawn inside the receive mask; the mask states test the
        // stencil bit 8 too).
        bool m_UsesReceiveMask = false;  // 0x20
        bool m_TestsStencil = false;     // 0x21
    };
    // The "kururin" states (provisional names). drawEx draws with the first two when it uses the
    // receive mask, marks the mask with the third, and clears it with the last four. They are one
    // object: the constructor and the destructor address them from its start.
    struct KururinStates {
        nn::gfx::RasterizerState m_Rasterizer;      // 0x00
        nn::gfx::DepthStencilState m_MaskWrite;     // 0x30
        nn::gfx::DepthStencilState m_MaskTest;      // 0x4c
        nn::gfx::BlendState m_Blend;                // 0x68
        nn::gfx::RasterizerState m_DrawRasterizer;  // 0x90
        nn::gfx::DepthStencilState m_Draw;          // 0xc0
        // The shader of the screen triangle that clears the receive mask (provisional name).
        std::shared_ptr<Shader> m_MaskClearShader;  // 0xe0
    };
    // Nothing to wait for: the caller may delete the object at once (0x71003a57cc).
    bool destroy() override;
    // The "decal" parameters, with the "kururin" ones inside (0x71003a3e54).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the default pass, without a filter (0x71003a156c).
    void draw(CommandBuffer& buffer) override;

    // Draws the decals of `pass` that `filter` accepts, or all of them without one; with
    // `usesReceiveMask` only on the elements that receive decals (marked in the stencil first),
    // with `testsStencil` only where the stencil bit 8 is set (0x71003a159c).
    void drawEx(CommandBuffer& buffer, DrawPass pass, bool usesReceiveMask, bool testsStencil,
                std::function<bool(const LocalData&)> filter);
    // Draws the decals of `pass` unless the renderer is hidden, without a filter (the transfer
    // objects' draw lambdas of wld::GfxObj; defined in the .cpp, where the empty filter's destructor
    // folds away, and inlined into them at the link; provisional name).
    void drawPassIfShown(CommandBuffer& buffer, DrawPass pass);
    // Draws the decals of `pass` that `filter` accepts into `target` with `blend`, unless the
    // renderer is hidden (inlined into OverWriteColor::draw; provisional name).
    void drawOverriddenIfShown(CommandBuffer& buffer, DrawPass pass, ColorBuffer* target,
                               const nn::gfx::BlendState* blend,
                               std::function<bool(const LocalData&)> filter) {
        if ((m_HideFlags & 7) == 0) {
            m_OverrideTarget = target;
            m_OverrideBlend = blend;
            drawEx(buffer, pass, false, false, filter);
            m_OverrideTarget = nullptr;
            m_OverrideBlend = nullptr;
        }
    }
    // Marks the elements that receive the decals in the stencil bit 1 of the depth buffer of the
    // frame buffer (`onFrameBuffer`) or of the G-buffer; returns how many there are (inlined into
    // drawEx).
    s32 _drawReceiveMask(CommandBuffer& buffer, bool onFrameBuffer);

    SceneObj* m_Scene;  // 0x5b0: whose elements receive the decals
    Camera* m_Camera;   // 0x5b8: whose constants the decals are drawn with
    // "full_r8g8b8a8": the target of the shadow pass.
    ColorBuffer* m_ShadowTarget = nullptr;  // 0x5c0
    // A target and blend state OverWriteColor::draw sets around its drawEx (provisional names).
    ColorBuffer* m_OverrideTarget = nullptr;  // 0x5c8
    // Separate members, not arrays: main's destructor destroys them without an array's base
    // address (the same for the rasterizer, depth-stencil and receive-mask states below).
    nn::gfx::BlendState m_BaseBlend;              // 0x5d0: "base" and fake reflection decals
    nn::gfx::BlendState m_GBufferBlend;           // 0x5f8: detail (no emission), kururin, dark flame
    nn::gfx::BlendState m_OcclusionBlend;         // 0x620
    nn::gfx::BlendState m_MultimapBlend;          // 0x648: into the G-buffer
    nn::gfx::BlendState m_ShadowBlend;            // 0x670
    nn::gfx::BlendState m_ShadowForwardBlend;     // 0x698
    nn::gfx::BlendState m_MultimapForwardBlend;   // 0x6c0: into the albedo when forward
    nn::gfx::BlendState m_LightBlend;             // 0x6e8
    nn::gfx::BlendState m_UnusedBlend;            // 0x710: initialized, not read yet
    nn::gfx::BlendState m_EmissionBlend;          // 0x738: detail with emission
    nn::gfx::BlendState m_EmissionNormalBlend;    // 0x760: detail with emission and normal
    const nn::gfx::BlendState* m_OverrideBlend = nullptr;  // 0x788: see m_OverrideTarget
    nn::gfx::RasterizerState m_Rasterizer;          // 0x790: the default
    nn::gfx::RasterizerState m_CullBackRasterizer;  // 0x7c0
    nn::gfx::DepthStencilState m_StencilWrite;         // 0x7f0: writes the stencil reference 4
    nn::gfx::DepthStencilState m_UnusedDepthStencil;   // 0x80c: not initialized or read yet
    // The receive-mask states, by what the decal is kept off, each in MASK_VARIANT_COUNT variants
    // (provisional names).
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskAll;  // 0x828: excludes nothing
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskBits;  // 0x898: provisional name
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskBit7;  // 0x908: provisional name
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoMap;  // 0x978
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoObj;  // 0x9e8
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoChara;  // 0xa58
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoMapObj;  // 0xac8
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoMapChara;  // 0xb38
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskNoObjChara;  // 0xba8
    std::array<nn::gfx::DepthStencilState, MASK_VARIANT_COUNT> m_MaskForward;  // 0xc18: forward decals
    nn::gfx::DepthStencilState m_DepthTest;     // 0xc88
    nn::gfx::DepthStencilState m_DepthTestOff;  // 0xca4
    // The unit box the decals are drawn with: x and z from -0.5 to 0.5, y from -1 to 0.
    util::VertexLayout m_BoxLayout;   // 0xcc0
    nn::gfx::Buffer m_BoxVertices;    // 0xcf8: float4 positions
    nn::gfx::Buffer m_BoxIndices;     // 0xd40: 32-bit triangle list
    s32 m_BoxVertexCount;             // 0xd88: 8
    s32 m_BoxIndexCount;              // 0xd8c: 36
    DecalShader m_DecalShader;  // 0xd90: "base" (provisional name)
    // Two more shaders the destructor releases (after the kind shaders, in reverse); their use is
    // not traced yet.
    std::shared_ptr<Shader> m_ExtraShaders[2];  // 0xdc0
    // The shaders of the other kinds of decal (provisional names). Separate members, not an array:
    // main's constructor keeps the address of each from their initialization to their load.
    DecalShader m_OcclusionShader;    // 0xde0
    DecalShader m_DetailShader;       // 0xe10
    DecalShader m_ShadowShader;       // 0xe40
    DecalShader m_MultimapShader;     // 0xe70
    DecalShader m_MultimapHdrShader;  // 0xea0
    DecalShader m_LightShader;        // 0xed0
    DecalShader m_KururinShader;      // 0xf00
    DecalShader m_DarkFlameShader;    // 0xf30
    // "fill", by paste type, screen quad (2) and for-forward (4) option.
    std::array<std::shared_ptr<Shader>, 8> m_FillShaders;  // 0xf60
    // "fake_reflection" by paste type, then "pass", the stencil-only shader. One array (provisional name): main's
    // constructor does not keep the address of the last one, as it does for a member of its own.
    static const s32 PASS_SHADER = 2;
    std::array<std::shared_ptr<Shader>, 3> m_ScreenShaders;  // 0xfe0
    // The sampler of the G-buffer textures and of the depth texture (provisional name).
    util::Sampler m_GBufferSampler;  // 0x1010
    // Each decal's constants (UniformBlocks; bindTextures binds decal i's).
    UniformBuffer m_DecalConstants[DECAL_TABLE_COUNT];  // 0x1090
    LocalData m_Decals[DECAL_TABLE_COUNT];  // 0x4290
    DetailOptions m_DetailOptions[DECAL_TABLE_COUNT];  // 0xd390
    // ExtraBlocks: one with an opacity of 1, one with m_OnForwardShadowOpacity (provisional names).
    UniformBuffer m_OpaqueExtra;  // 0xd4d0
    UniformBuffer m_ShadowExtra;  // 0xd570
    f32 m_OnForwardShadowOpacity = 0.5f;  // 0xd610: "OnForward_ShadowOpacity"
    s32 m_DecalTableCount = 0;     // 0xd614: those of m_Decals in use
    DrawCache m_DrawCache;         // 0xd618 (0x28 bytes)
    KururinStates m_Kururin;  // 0xd640
    f32 m_KururinEdgeColor = 1.0f; // 0xd730: "kururin/EdgeColor"
    // Cleared by the constructor and never set in the code seen so far (provisional names).
    // Clear: every decal is drawn with the "base" shader, and only in the default and forward
    // passes; set: by its kind's shader in the passes of its kind, and calc gives
    // "fake_reflection" decals their parameters over the box height and "kururin" decals the
    // edge colour.
    bool m_UsesKindShaders = false;  // 0xd734
    // Set: calc culls the decals by the camera's view volume.
    bool m_CullsDecals = false;  // 0xd735
};
static_assert(sizeof(DecalRenderer) == 0xd740, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_Scene) == 0x5b0, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_UnusedBlend) == 0x710, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_MaskNoObj) == 0x9e8, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_ExtraShaders) == 0xdc0, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_GBufferSampler) == 0x1010, "DecalRenderer layout");
static_assert(offsetof(DecalRenderer, m_CullsDecals) == 0xd735, "DecalRenderer layout");
static_assert(sizeof(DecalRenderer::LocalData) == 0x1d0, "DecalRenderer::LocalData layout");
static_assert(offsetof(DecalRenderer::LocalData, m_ExcludesObj) == 0x7d, "DecalRenderer::LocalData layout");
static_assert(offsetof(DecalRenderer::LocalData, m_TexSrt) == 0x110, "DecalRenderer::LocalData layout");
static_assert(offsetof(DecalRenderer::LocalData, m_UsesDecalShield) == 0x1c0, "DecalRenderer::LocalData layout");
static_assert(sizeof(DecalRenderer::DetailOptions) == 0x4, "DecalRenderer::DetailOptions layout");
static_assert(offsetof(DecalRenderer::DetailOptions, m_AppliesEmission) == 0x3, "DecalRenderer::DetailOptions layout");
static_assert(sizeof(DecalRenderer::DrawCache) == 0x28, "DecalRenderer::DrawCache layout");
static_assert(offsetof(DecalRenderer::DrawCache, m_TestsStencil) == 0x21, "DecalRenderer::DrawCache layout");
static_assert(sizeof(DecalRenderer::KururinStates) == 0xf0, "DecalRenderer::KururinStates layout");
static_assert(offsetof(DecalRenderer::KururinStates, m_MaskClearShader) == 0xe0, "DecalRenderer::KururinStates layout");

class DecalRendererOnShadow : public RenderObj, private UtilMixin {
public:
    // Draws the shadow pass of `renderer` (0x71003a40b8).
    DecalRendererOnShadow(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer);
    ~DecalRendererOnShadow() override;  // 0x71003a422c
    // Nothing to wait for: the caller may delete the object at once (0x71003a57d4).
    bool destroy() override;
    // Nothing to update (0x71003a444c).
    void calc() override;
    // Draws the shadow pass of the decal renderer it belongs to (0x71003a4450).
    void draw(CommandBuffer& buffer) override;

    // Draws the decals of the shadow pass and their receive masks; `skipsSecond` leaves out the
    // second drawEx (0x71003a4458; provisional name).
    void drawShadow(CommandBuffer& buffer, bool skipsSecond);

    DecalRenderer* m_Renderer;  // 0x5b0: the decal renderer it belongs to
    void* m_Reserved;           // 0x5b8: set to null by the constructor, never read
    // The shadow texture bound to texture slot 11 after the decals, with m_ShadowSampler
    // (provisional names; the use of m_Sampler is not traced).
    Texture* m_ShadowTexture;       // 0x5c0
    util::Sampler m_Sampler;        // 0x5c8
    util::Sampler m_ShadowSampler;  // 0x648
};
static_assert(sizeof(DecalRendererOnShadow) == 0x6d0, "DecalRendererOnShadow layout");
static_assert(offsetof(DecalRendererOnShadow, m_Renderer) == 0x5b0, "DecalRendererOnShadow layout");
static_assert(offsetof(DecalRendererOnShadow, m_ShadowSampler) == 0x648, "DecalRendererOnShadow layout");

}  // namespace gfx
