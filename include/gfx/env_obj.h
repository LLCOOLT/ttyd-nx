#pragma once

// gfx::EnvObj (RTTI names): the "Environment" render object. It holds the scene's environment
// (the sun and the effect light, the ambient and image-based lighting, exposure, the clear
// colour, the shadow and probe controls) and writes it every frame into one constant buffer,
// slot 0 of every stage, that the deferred lighting (gfx::TileBasedObj) and the forward shaders
// read. Layout from the constructor (0x710032aa74), apply and exchangeParams. The parameter
// names follow the keys of the "env", "exposure", "edgeColorCorrection" and "light" property
// sets; the others are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <string>

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "sys/time/manager.h"

namespace gfx {

class EnvObj : public RenderObj {
public:
    // The constant buffer apply writes (0x1e0 bytes, slot 0 of the vertex, pixel, compute and
    // domain stages). Colours are linear; "×π" marks a light colour multiplied by π so that the
    // shader's Lambert term needs no 1/π.
    struct Constants {
        nn::util::Float3 m_SunDirection;    // 0x000: unit vector the sun shines along
        // The renderer's "probeShadowIntensity" when the probes have a "shadowLight" texture,
        // else 0; negated when "probeShadowIntensityAsBright" is set.
        f32 m_ProbeShadowIntensity;          // 0x00c
        nn::util::Float3 m_SunColor;        // 0x010: ×π
        f32 m_IndirectIntensity;             // 0x01c: the renderer's "indirectIntensity"
        nn::util::Float3 m_Ambient;          // 0x020: "globalLightAmbient"
        f32 m_CharaProbeShadowIntensity;     // 0x02c: the character parameters' probe shadow
        // "globalLightSpecAmbient" times "specIblExposure".
        nn::util::Float3 m_SpecularIbl;      // 0x030
        f32 m_CharaEmission;                 // 0x03c: the character parameters' emission
        nn::util::Float4 m_Reserved40;       // 0x040: m_Reserved950 (zero; no writer found)
        // The screen: width, height, 1/width, 1/height.
        nn::util::Float4 m_ScreenSize;       // 0x050
        // The probe grid, in (x, z, y) order: minus its origin, one over its extent (one over
        // the cell size without the probe textures) and half a texel (0.5 / count).
        nn::util::Float3 m_ProbeGridOffset;  // 0x060
        f32 m_TimeOfDay;                     // 0x06c: seconds, 0 to 86400
        nn::util::Float3 m_ProbeGridScale;   // 0x070
        f32 m_IndirectSaturation;            // 0x07c: the renderer's "indirectSaturation"
        nn::util::Float3 m_ProbeGridHalfTexel;  // 0x080
        f32 m_Reserved8c;                    // 0x08c: m_Reserved980 (-0.5)
        // 2^"exposure/bias", 1, 0, 1.
        nn::util::Float4 m_Exposure;         // 0x090
        // "sceneParams" (z: the lit neon's distance, w: its width).
        nn::util::Float4 m_SceneParams;      // 0x0a0
        // "globalLightDiffIblIntensity" times "diffIblExposure", and the renderer's alpha.
        nn::util::Float3 m_DiffuseIbl;       // 0x0b0
        f32 m_DiffuseIblAlpha;               // 0x0bc
        // "globalLightSpecAmbient_metal" times "specIblExposure_metal", and the renderer's alpha.
        nn::util::Float3 m_MetalIbl;         // 0x0c0
        f32 m_MetalIblAlpha;                 // 0x0cc
        // "iblRotateH", "iblRotateV", "iblRotateH_metal", "iblRotateV_metal" (degrees).
        nn::util::Float4 m_IblRotation;      // 0x0d0
        // The local cube map of a ReflectionMap shape: its capture bone's matrix and inverse
        // (3x4, transposed), and its capture point (w -1 when there is none).
        nn::util::FloatColumnMajor4x3 m_CaptureMatrix;  // 0x0e0
        nn::util::FloatColumnMajor4x3 m_CaptureInverseMatrix;  // 0x110
        nn::util::Float4 m_CapturePoint;             // 0x140
        // The manager's "clearColor", sRGB to linear, over the exposure; w m_Reserved6fc (1).
        nn::util::Float3 m_ClearColor;       // 0x150
        f32 m_ClearAlpha;                    // 0x15c
        nn::util::Float3 m_EffectLightDirection;  // 0x160
        f32 m_EdgeColorCorrectionNear;       // 0x16c
        nn::util::Float3 m_EffectLightColor;  // 0x170: ×π
        f32 m_UsesDistanceEdgeColorCorrection;  // 0x17c: 0 or 1
        nn::util::Float3 m_EffectLightAmbient;  // 0x180
        f32 m_UsesAngleEdgeColorCorrection;  // 0x18c: 0 or 1
        f32 m_ShadowCorrectBrightScale;      // 0x190
        f32 m_ShadowCorrectBrightBegin;      // 0x194
        f32 m_HighLuminanceIntensity;        // 0x198
        // "highLuminance_BufferLevel" / 255 (0 while the intensity is 0), 1 / (1 - level) (1 at
        // level 1 and up) and 1 / level (1 at 0).
        f32 m_HighLuminanceLevel;            // 0x19c
        f32 m_HighLuminanceInvRange;         // 0x1a0
        f32 m_HighLuminanceInvLevel;         // 0x1a4
        f32 m_DynamicShadowForDiffIbl;       // 0x1a8
        f32 m_DynamicShadowForDiffIblExponent;  // 0x1ac
        f32 m_ProbeShadowEnhanceLow;         // 0x1b0
        f32 m_ProbeShadowEnhanceHigh;        // 0x1b4
        f32 m_DynamicShadowMulBakeShadowRatio;  // 0x1b8
        u8 pad_1bc[0x1c0 - 0x1bc];
        // Bindless handles of the specular and metal cube maps (the renderer's default texture
        // when there is none).
        u64 m_SpecularIblHandle;             // 0x1c0
        u64 m_MetalIblHandle;                // 0x1c8
        f32 m_AoMixAlbedo;                   // 0x1d0
        // m_FixedReflectance, m_FixedGlossiness when m_UsesFixedReflectance, else -1 and -1.
        f32 m_FixedReflectance;              // 0x1d4
        f32 m_FixedGlossiness;               // 0x1d8
        f32 m_Reserved1dc;                   // 0x1dc: m_Reserved710 (-1)
    };

    explicit EnvObj(Manager& manager);  // 0x710032aa74
    ~EnvObj() override;                 // 0x710032b65c
    // Hands the object to the manager's delayed deletion (0x710032d170).
    bool destroy() override;
    // Advances the time of day and takes the renderer's lights and the screen size
    // (0x710032b900).
    void calc() override;
    // Binds the constants, the IBL cubes and the "PreDFG" table for the frame (0x710032cf38).
    void draw(CommandBuffer& buffer) override;
    // Event 8 looks the IBL textures up again, 9 clears them, 13 binds the light cookie at the
    // slot the event names (0x710032d238).
    bool onEvent(s32 event, const void* arg) override;
    // The "env", "exposure", "edgeColorCorrection" and "light" parameters (0x710032d378).
    void exchangeParams(ParamArchive& archive) override;

    // Names the IBL texture `index` (0: specular, 1: diffuse, 2: metal) and looks it up; an
    // empty name takes the specular one's, the diffuse one with "Diffuse-CC" for "Specular-CC"
    // (0x710032b334).
    void setIblTexture(const char* name, s32 index);
    // The name Renderer::applyIblTextures calls setIblTexture by.
    void loadCubeMap(const char* name, s32 index) { setIblTexture(name, index); }
    // Names the light cookie and looks it up (inlined in the constructor and exchangeParams). `fromProperty` is
    // only for a fake in the body.
    void setLightCookie(const char* name, bool fromProperty);
    void setCaptureIbl(const char* name, s32 index);
    // Writes the constants (0x710032bad4; Renderer::calc calls it on the "Environment" object
    // each frame).
    void apply();
    // Binds the specular, diffuse and metal cubes to slots 13, 30 and 28 (0x710032d058).
    void setTextures(CommandBuffer& buffer);

    static const s32 IBL_COUNT = 3;

    UniformBuffer m_Uniform;  // 0x598: Constants
    f32 m_GlobalLightAzimuth = 0.0f;   // 0x638: of the sun in use (calc)
    f32 m_GlobalLightAltitude = 0.0f;  // 0x63c
    nn::util::Vector3fType m_GlobalLightColor;              // 0x640
    nn::util::Vector3fType m_GlobalLightDirection;          // 0x650
    nn::util::Vector3fType m_GlobalLightAmbient;            // 0x660
    nn::util::Vector3fType m_GlobalLightSpecAmbient;        // 0x670
    nn::util::Vector3fType m_GlobalLightSpecAmbientMetal;   // 0x680
    nn::util::Vector3fType m_GlobalLightDiffIblIntensity;   // 0x690
    f32 m_EffectLightAzimuth = 0.0f;   // 0x6a0
    f32 m_EffectLightAltitude = 0.0f;  // 0x6a4
    u8 pad_6a8[0x6b0 - 0x6a8];
    nn::util::Vector3fType m_EffectLightColor;      // 0x6b0
    nn::util::Vector3fType m_EffectLightDirection;  // 0x6c0
    nn::util::Vector3fType m_EffectLightAmbient;    // 0x6d0
    // What Renderer::applyRenderParams copies from the render parameters of the same names.
    f32 m_SpecIblExposure = 1.0f;    // 0x6e0
    f32 m_MetalIblExposure = 1.0f;   // 0x6e4
    f32 m_DiffIblExposure = 1.0f;    // 0x6e8
    f32 m_IblRotateH = 0.0f;         // 0x6ec
    f32 m_IblRotateV = 0.0f;         // 0x6f0
    f32 m_IblRotateHMetal = 0.0f;    // 0x6f4
    f32 m_IblRotateVMetal = 0.0f;    // 0x6f8
    // Constants without a writer found besides the constructor (provisional names).
    f32 m_Reserved6fc = 1.0f;        // 0x6fc: 1, the clear colour's w
    f32 m_AoMixAlbedo = 0.5f;        // 0x700: "aoMixAlbedo"
    bool m_Reserved704 = false;       // 0x704: false, not read
    bool m_UsesFixedReflectance = false;  // 0x705: false
    u8 pad_706[0x708 - 0x706];
    f32 m_FixedReflectance;   // 0x708: 0.04
    f32 m_FixedGlossiness;    // 0x70c: 1
    f32 m_Reserved710;        // 0x710: -1
    // The manager's screen size when calc last looked.
    s32 m_ScreenWidth = 0;   // 0x714
    s32 m_ScreenHeight = 0;  // 0x718
    f32 m_EdgeColorCorrectionNear = 30.0f;              // 0x71c: "edgeColorCorrectionNear", 30
    bool m_UsesDistanceEdgeColorCorrection = false;     // 0x720
    bool m_UsesAngleEdgeColorCorrection = false;        // 0x721
    u8 pad_722[0x724 - 0x722];
    f32 m_DynamicShadowMulBakeShadowRatio;  // 0x724
    f32 m_ShadowCorrectBrightScale = 1.0f;         // 0x728
    f32 m_ShadowCorrectBrightBegin = 0.0f;         // 0x72c
    f32 m_HighLuminanceIntensity = 0.0f;           // 0x730
    s32 m_HighLuminanceBufferLevel = 1;         // 0x734
    f32 m_DynamicShadowForDiffIbl;          // 0x738: "dynamicShadowForDiffIbl"
    f32 m_DynamicShadowForDiffIblExponent;  // 0x73c
    util::Sampler m_Sampler;                   // 0x740: the IBL cubes' (its slot at 0x7b8)
    nn::gfx::DescriptorSlot m_IblSlots[IBL_COUNT];  // 0x7c0
    std::string m_IblNames[IBL_COUNT];         // 0x7d8: "ibl", "ibl_diffuse", "ibl_metal"
    // The cubes of the visible ReflectionMap capture apply found, which replace m_IblSlots
    // while valid.
    nn::gfx::DescriptorSlot m_CaptureIblSlots[IBL_COUNT];  // 0x820
    std::string m_CaptureIblNames[IBL_COUNT];              // 0x838
    nn::gfx::DescriptorSlot m_PreDfgSlot;      // 0x880: the "PreDFG" texture, bound to slot 31
    nn::gfx::Sampler m_CookieSampler;          // 0x888
    nn::gfx::DescriptorSlot m_CookieSamplerSlot;  // 0x900
    // "light/cookie0": the texture event 13 binds, "Cmn_Dummy_LightCookie" when it is missing.
    nn::gfx::DescriptorSlot m_LightCookieSlot;  // 0x908
    struct LightCookie {
        std::string m_Name;     // 0x00
        std::string m_Texture;  // 0x18

        const char* getName() const { return m_Name.c_str(); }
    };
    LightCookie m_LightCookie;  // 0x910
    // Frames apply still writes the constants for (set to 2 on a change).
    s32 m_DirtyCount = 0;  // 0x940
    f32 m_AppliedExposureBias = 0.0f;  // 0x944: m_GlobalExposureBias as apply last took it
    f32 m_GlobalExposureBias = 0.0f;   // 0x948: "exposure/bias" (EV)
    u8 pad_94c[0x950 - 0x94c];
    nn::util::Vector4fType m_Reserved950;  // 0x950: zero (provisional name)
    // Seconds of the day, advanced by m_Timer.
    f32 m_Time = 0.0f;                  // 0x960
    sys::time::Timer* m_Timer;   // 0x968
    // "sceneParams"; z and w are set by the SetLitNeonZDist and SetLitNeonZWidth natives.
    union {
        nn::util::Vector4fType m_SceneParams;  // 0x970
        struct {
            f32 m_SceneParamX;    // 0x970
            f32 m_SceneParamY;    // 0x974
            f32 m_LitNeonZDist;   // 0x978
            f32 m_LitNeonZWidth;  // 0x97c
        };
    };
    f32 m_Reserved980 = 0.0f;  // 0x980: -0.5 (provisional name)
};
static_assert(sizeof(EnvObj::LightCookie) == 0x30, "EnvObj::LightCookie layout");
static_assert(offsetof(EnvObj::LightCookie, m_Texture) == 0x18, "EnvObj::LightCookie layout");

}  // namespace gfx

static_assert(sizeof(gfx::EnvObj::Constants) == 0x1e0, "EnvObj::Constants layout");
static_assert(offsetof(gfx::EnvObj::Constants, m_IndirectSaturation) == 0x7c, "EnvObj::Constants layout");
static_assert(offsetof(gfx::EnvObj, m_Uniform) == 0x598, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_Sampler) == 0x740, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_PreDfgSlot) == 0x880, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_LightCookieSlot) == 0x908, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_DirtyCount) == 0x940, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_GlobalExposureBias) == 0x948, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_Timer) == 0x968, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_LitNeonZDist) == 0x978, "EnvObj layout");
static_assert(offsetof(gfx::EnvObj, m_Reserved980) == 0x980, "EnvObj layout");
