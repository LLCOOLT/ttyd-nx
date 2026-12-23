#pragma once

// gfx::TileBasedObj (RTTI names): the tile-based deferred lighting ("lighting"/"tile_based" and
// its after-reflection and dark flame variations), with the caustics under the sea and the dark
// flame's colour. The parameter names come from its property sets ("caustics", the startup data's
// "dark_flame"); the other member names are invented (NAME_PROVENANCE.md). Layout from the
// constructor (0x710037a6a0).

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "gfx/render_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util/state.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/gfx/util/gfx_PrimitiveShape.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Camera;

// A shading model whose program is picked per draw from static option values (0x38 bytes;
// 0x7100a8c310 looks the model up, 0x7100a8c794 picks; names invented).
class ShaderSelector {
public:
    // An option value select is given (0x18 bytes).
    struct OptionValue {
        const char* m_Name;  // 0x00
        size_t m_Length;     // 0x08: 0 skips the entry
        s32 m_Value;         // 0x10: negative values pick 0
    };

    // Builds the programs of every combination of the static options of shading model `name` of
    // `archive` (0x7100a8c310).
    void initialize(const char* archive, size_t archiveLength, const char* name, size_t nameLength);
    void initialize(const char* archive, size_t archiveLength, const char* name) {
        initialize(archive, archiveLength, name, std::strlen(name));
    }
    // The program for the option values `values` (options not among them take 0).
    const std::shared_ptr<Shader>& select(const OptionValue* values, size_t count) const;
    void setOption(const char* name, s32 value);
    // The program of the option values `values` (one per option, in the options' order): the
    // programs are stored by the values as digits of the options' counts. Only inlined copies
    // exist (gfx::OffScreenShadowObj::draw; provisional name).
    const Shader* find(const s32* values, size_t count) const;

    // The programs of every combination of option values (filled by initialize).
    std::vector<std::shared_ptr<Shader>> m_Programs;  // 0x00
    std::vector<s32> m_OptionCounts;                  // 0x18: the values each option takes
    const nn::g3d::ResShadingModel* m_ShadingModel = nullptr;  // 0x30
};
static_assert(sizeof(ShaderSelector) == 0x38, "ShaderSelector layout");
static_assert(offsetof(ShaderSelector, m_ShadingModel) == 0x30, "ShaderSelector layout");
static_assert(sizeof(ShaderSelector::OptionValue) == 0x18, "ShaderSelector::OptionValue layout");
static_assert(offsetof(ShaderSelector::OptionValue, m_Value) == 0x10, "ShaderSelector::OptionValue layout");

class TileBasedObj : public RenderObj, private UtilMixin {
public:
    explicit TileBasedObj(Manager& manager);  // 0x710037a6a0
    ~TileBasedObj() override;                 // 0x710037b764

    // Hands the object to the manager's delayed deletion (0x710037bf14).
    bool destroy() override;
    // Finds the caustics texture and writes the caustics constants (0x710037bfdc).
    void calc() override;
    // Writes the lights' constants and the light primitives (slot 4, 0x710037c1fc).
    void calcPost() override;
    void draw(CommandBuffer& buffer) override;  // 0x710037d374
    // Event 0 resizes the tile texture; 11 and 15 set flags for the next draw; 12 binds the light
    // buffers for a scene (0x710037e4c8).
    bool onEvent(s32 event, const void* arg) override;
    // The "caustics" parameters, and on reading the startup data's "dark_flame" (0x710037e6c0).
    void exchangeParams(ParamArchive& archive) override;

    // Draws the deferred shading (0x710037d37c; provisional name, the flag is not traced).
    void drawEx(CommandBuffer& buffer, bool afterReflection);

    // The lamp list holds at most 512 lamps (spots first, then point lamps); at most 32 spot
    // cones are rasterised; the tiles are 16x16 pixels.
    static const s32 MAX_LIGHTS = 0x200;
    static const s32 MAX_PRIMITIVES = 0x20;
    static const s32 TILE_SIZE = 16;

private:
    // The cone, its buffers and the tile texture the cones are rasterised into, with their
    // states (inline in the constructor).
    void _initializeLightPrimitive();
    // The state the cones are drawn with after the reflection.
    void _initializeAfterReflection();

public:

    const Camera* m_Camera = nullptr;  // 0x5b0
    ShaderSelector m_Shader;                         // 0x5b8: "tile_based"
    ShaderSelector m_AfterReflectionShader;          // 0x5f0: "tile_based_after_reflection"
    ShaderSelector m_DarkFlameShader;                // 0x628: "tile_based_darkflame"
    ShaderSelector m_DarkFlameAfterReflectionShader;  // 0x660: "tile_based_darkflame_after_reflection"
    // The pass's constants (TileConstants in the .cpp, constant slot 4).
    UniformBuffer m_LightBuffer;        // 0x698: 0xa0 bytes
    // LmtxCaustics (constant slot 3): the matrices of up to four lights with their own matrix
    // (texture-based lights), then the caustics at 0xc0 (0xf0 bytes).
    UniformBuffer m_ParamBuffer;        // 0x738
    // The lamps (LightRecord in the .cpp, 0x70 bytes each, at most MAX_LIGHTS), storage buffer
    // 0; calcPost writes it.
    UniformBuffer m_LightListBuffer;    // 0x7d8: 0xe000 bytes
    // OutLightIndices: the per-tile light lists the shader builds (storage buffer 1; the CPU
    // only fills it with 0xff at start).
    UniformBuffer m_LightIndexBuffer;   // 0x878: 0xff0000 bytes
    s32 m_LightCount = 0;               // 0x918: lamps in m_LightListBuffer this frame
    // Set by calcPost (provisional names): a spot lamp is in the list, a lamp with
    // LightInfo::m_UsesAltFalloff, one without it.
    bool m_HasSpotLights = false;       // 0x91c
    bool m_HasAltFalloffLights = false;  // 0x91d
    bool m_HasPlainFalloffLights = false;  // 0x91e
    u8 pad_91f[0x920 - 0x91f];
    // Lamps with LightInfo::m_ApplyBackSurface ("apply_back_shading").
    s32 m_BackShadingLightCount = 0;    // 0x920
    u8 pad_924[0x926 - 0x924] = {0, 1};  // main sets the second byte (not traced)
    bool m_DrawsDepthFirst = false;     // 0x926: "light_culling_check_depth"
    // A lamp with its own matrix is in the list ("use_texture_based_light").
    bool m_UsesTextureBasedLight = false;  // 0x927
    bool m_HasReflection = false;       // 0x928: event 15
    bool m_HasReflectionLight = false;  // 0x929: event 15 with 1
    bool m_AppliesCaustics = false;     // 0x92a: "applyCaustics"
    bool m_SkipsDraw = false;           // 0x92b: event 11
    bool m_HasAsymmetricFrustum = false;  // 0x92c: the projection is off centre
    // The spot lamps' cones are rasterised into m_TileTexture first ("use_light_primitive").
    bool m_UsesLightPrimitive = false;  // 0x92d (the constructor sets it)
    bool m_PrimitiveFlag0 = false;  // 0x92e: the cone draw's depth bounds (not traced)
    bool m_PrimitiveFlag1 = false;  // 0x92f
    // The startup data's "dark_flame": its colour, and per channel the weights of "weight/org" and
    // "weight/spc" (the third of each is not read).
    f32 m_DarkFlameHSV[3];              // 0x930: "H", "S", "V"
    u8 pad_93c[0x940 - 0x93c];
    f32 m_DarkFlameRGB[3];              // 0x940: "R", "G", "B"
    u8 pad_94c[0x950 - 0x94c];
    s32 m_WeightH[3];                 // 0x950
    s32 m_WeightS[3];                 // 0x95c
    s32 m_WeightV[3];                 // 0x968
    s32 m_WeightR[3];                 // 0x974
    s32 m_WeightG[3];                 // 0x980
    s32 m_WeightB[3];                 // 0x98c
    f32 m_BrightRGB[3];                 // 0x998: "bright"
    f32 m_BrightIntensity;              // 0x9a4
    nn::gfx::DescriptorSlot m_CausticsSlot;  // 0x9a8: found by calc
    util::Sampler m_CausticsSampler;    // 0x9b0
    f32 m_SeaY = 200.0f;                // 0xa30: "seaY"
    f32 m_TenthLightDist = 1000.0f;     // 0xa34
    f32 m_CausticsLodMaxDist = 1000.0f;  // 0xa38
    f32 m_CausticsIntensity = 1.0f;     // 0xa3c: "causticsIntencity"
    f32 m_CausticsAzimuth = 0.0f;       // 0xa40
    f32 m_CausticsAltitude = 90.0f;     // 0xa44
    u8 pad_a48[0xa50 - 0xa48];
    nn::util::Vector3fType m_CausticsDirection = {{0.0f, 1.0f, 0.0f, 0.0f}};  // 0xa50: from the azimuth and altitude
    f32 m_CausticsLightDist = 200.0f;   // 0xa60
    f32 m_CausticsTimeScale = 5.0f;     // 0xa64
    std::string m_CausticsTexture = "";  // 0xa68: "Caustics" when the one named is missing
    // The cone the spot lamps are drawn as (the vertices and indices of m_VertexBuffer and
    // m_IndexBuffer).
    std::unique_ptr<nn::gfx::util::PrimitiveShape> m_Primitives;  // 0xa80
    nn::gfx::Buffer m_VertexBuffer;     // 0xa88
    nn::gfx::Buffer m_IndexBuffer;      // 0xad0
    util::VertexLayout m_VertexLayout;  // 0xb18
    nn::gfx::BlendState m_Blend;              // 0xb50
    nn::gfx::DepthStencilState m_DepthStencil;  // 0xb78
    nn::gfx::RasterizerState m_Rasterizer;      // 0xb94
    u8 pad_bc4[0xbc8 - 0xbc4];
    util::TextureSet m_TileTexture;     // 0xbc8: one texel per 16x16 tile of the screen
    std::shared_ptr<Shader> m_PrimitiveShader;  // 0xc60: "tile_primitive" (the pointer at 0xc68)
    // The spot cones' instance matrices (3x4, at most MAX_PRIMITIVES; constant slot 4 of the cone
    // draw).
    UniformBuffer m_PrimitiveBuffer;    // 0xc70: 0x600 bytes
    s32 m_PrimitiveCount;               // 0xd10: cones written this frame
    u8 pad_d14[0xd18 - 0xd14];
    nn::gfx::BlendState m_PrimitiveBlend;              // 0xd18
    nn::gfx::DepthStencilState m_PrimitiveDepthStencil;  // 0xd40
    nn::gfx::RasterizerState m_PrimitiveRasterizer;      // 0xd5c
    util::Sampler m_PointSampler;       // 0xd90
};

}  // namespace gfx

static_assert(offsetof(gfx::TileBasedObj, m_LightCount) == 0x918, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_BackShadingLightCount) == 0x920, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_UsesLightPrimitive) == 0x92d, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_DarkFlameHSV) == 0x930, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_CausticsSlot) == 0x9a8, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_TileTexture) == 0xbc8, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_PrimitiveCount) == 0xd10, "TileBasedObj layout");
static_assert(offsetof(gfx::TileBasedObj, m_PrimitiveBlend) == 0xd18, "TileBasedObj layout");
