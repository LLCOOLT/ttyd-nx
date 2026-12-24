// gfx::EnvObj: the environment (sun and effect lights, ambient and image-based lighting,
// exposure, clear colour, probe and shadow controls) that every scene's shaders read from
// constant buffer slot 0.
//
// Per frame: Renderer::calc runs EnvObj::calc (take the renderer's lights) and then apply
// (write the constants). The deferred lighting (TileBasedObj) and the forward shaders then read
// Constants; draw binds them with the IBL cubes before the scenes.

#include "fake.h"
#include "gfx/grid_light_probe.h"
#include "gfx/env_obj.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>

#include "fs/archive_property_file.h"
#include "gfx/lct/locator.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/reflection_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/extra_materials.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

/** The bindless handle of `texture` read with `sampler`. */
inline u64 TextureHandle(Manager* manager, const nn::gfx::DescriptorSlot& texture,
                         const nn::gfx::DescriptorSlot& sampler) {
    return nvnDeviceGetTextureHandle(manager->m_Device.ToNvnDevice(), texture.GetIndex(), sampler.GetIndex());
}

/**
 * nn::util::neon::MatrixInverse4x3 with its steps in the order apply has them (the copy in
 * wld/chr/pera_calculator.cpp).
 */
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: __builtin_annotation: rank r0 and r2_yzxw late so Reassociate keeps
    // (r1_zxyw * r0) * r2_yzxw, without an asm that would hold back the transpose's zips.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: the annotation hides `vgetq_lane_u64(r2Bits, 1)` from the optimiser.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2Ranked));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

namespace {

/**
 * What sendEvent passes with event 13: the texture slot to bind, as a float (TileBasedObj::drawEx sends 12),
 * and the command buffer (the scenes' event 12 has the buffer at the same place).
 */
struct TextureSlotEvent {
    f32 m_Slot;
    u8 pad_4[0x30 - 0x4];
    CommandBuffer* m_Buffer;  // 0x30
};

/** The textures an IBL slot falls back on when its name is not found. */
const char* const sDefaultIblNames[EnvObj::IBL_COUNT] = {
    "Env0_Specular-CC",
    "Env0_Diffuse-CC",
    "nok_01_Specular-CC",
};

/** The extra material slots apply gives "sceneParams" to (clamped: xyz to 0-100, w to 0-1). */
const s32 SCENE_PARAMS_MATERIALS[2] = {9, 10};


/** `value` kept within `min` and `max`. */
inline f32 Clamp(f32 value, f32 min, f32 max) {
    return std::min(std::max(value, min), max);
}

/** Stores a member vector, read once. */
inline void StoreVector(nn::util::Float3* out, nn::util::Vector3fType vector) {
    nn::util::VectorStore(out, vector);
}

/** One sRGB channel to linear. */
inline f32 SrgbToLinear(f32 value) {
    if (!(value <= 0.04045f)) {
        return powf((value + 0.055f) / 1.055f, 2.4f);
    }
    return value / 12.92f;
}

/** The slot of the IBL texture `name`, invalid for an empty name. */
inline nn::gfx::DescriptorSlot FindIblTexture(TextureLibrary* library, const std::string& name) {
    if (name.empty() && name == "") {
        return nn::gfx::DescriptorSlot();
    }
    return library->findTexture(1, name.c_str());
}

/**
 * Reads or writes the text `name` of the archive through `text` (64 characters), then calls `read` when
 * reading.
 */
template <typename Read>
inline void ExchangeText(ParamArchive& archive, const char* name, char (&text)[0x40], Read read) {
    fs::ArchiveProperties::Property* property = archive.m_Property;
    if (property == nullptr) {
        if (ParamTable* table = archive.m_Table) {
            if (!archive.m_IsReading) {
                table->setString(name, text, sizeof(text));
            } else {
                u32 hash = table->getHash(name);
                if (ParamTable::StringEntry* entry = table->findString(hash)) {
                    strncpy(text, entry->m_Value, sizeof(text));
                } else {
                    std::memset(text, 0, sizeof(text));
                }
                text[sizeof(text) - 1] = '\0';
            }
        }
        if (archive.m_IsReading) {
            read(false);
        }
    } else {
        fs::ArchiveProperties::Value* value = property->get(name, true, false);
        if (!archive.m_IsReading) {
            // BUG: the text is passed as the format, so a % in it would be read as a format code.
            value->set(text);
        } else if (value->m_Text != nullptr) {
            strncpy(text, value->m_Text.get(), sizeof(text));
            text[sizeof(text) - 1] = '\0';
        } else {
            std::memset(text, 0, sizeof(text));
        }
        // FAKE: volatile read: keeps this test apart from the one above, as the original has it on every
        // path.
        if (*const_cast<const volatile bool*>(&archive.m_IsReading)) {
            read(true);
        }
    }
}

}  // namespace

/** The light cookie's texture by name, "Cmn_Dummy_LightCookie" when it is missing. */
inline void EnvObj::setLightCookie(const char* name, bool fromProperty) {
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    m_LightCookie.m_Name = name;
    nn::gfx::DescriptorSlot cookie = library->findTexture(0, name);
    if (!cookie.IsValid()) {
        name = "Cmn_Dummy_LightCookie";
        cookie = library->findTexture(0, name);
        // FAKE: the annotation keeps the copy inlined on the property path apart from the table path's, as
        // the original's register choices need; the stored value does not change.
        if (fromProperty) {
            cookie.ToData()->value = __builtin_annotation(cookie.ToData()->value, "fake");
        }
    }
    m_LightCookie.m_Texture = name;
    m_LightCookieSlot = cookie;
}

/**
 * The constants' buffers (zeroed), the sun's and the effect light's defaults handed to the renderer's lights
 * (as exchangeParams does on reading), the IBL cubes' sampler, the default cubes and the light cookie.
 */
EnvObj::EnvObj(Manager& manager) : RenderObj(manager) {
    nn::util::Vector4fType& reserved = reserved_950;
    m_SceneParams._v = nn::util::neon::VectorZero();

    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(Constants));

    // The sun: white from azimuth 135, altitude 50, with a 0.1 grey ambient and neutral IBL
    // multipliers.
    const nn::util::Vector3fType white = {{1.0f, 1.0f, 1.0f, 0.0f}};
    const nn::util::Vector3fType ambient = {{0.1f, 0.1f, 0.1f, 0.0f}};
    m_GlobalLightColor = white;
    m_GlobalLightAmbient = ambient;
    m_GlobalLightSpecAmbient = white;
    m_GlobalLightSpecAmbientMetal = white;
    m_GlobalLightDiffIblIntensity = white;
    m_GlobalLightAzimuth = 135.0f;
    m_GlobalLightAltitude = 50.0f;
    m_GlobalLightDirection = CalcLightDirection(m_GlobalLightAzimuth, m_GlobalLightAltitude);
    m_DirtyCount = 2;
    Renderer* renderer = m_Manager->m_Renderer;
    renderer->m_GlobalLight.m_Handle.setDirection(m_GlobalLightAzimuth, m_GlobalLightAltitude);
    renderer->m_GlobalLight.m_Handle.setColor(m_GlobalLightColor);
    renderer = m_Manager->m_Renderer;
    renderer->m_DiffuseAmbientLight.m_Handle.setColor(m_GlobalLightAmbient);
    renderer = m_Manager->m_Renderer;
    renderer->m_SpecularIblMultiplier.m_Handle.setColor(m_GlobalLightSpecAmbient);
    renderer = m_Manager->m_Renderer;
    renderer->m_SpecularIblMetalMultiplier.m_Handle.setColor(m_GlobalLightSpecAmbientMetal);
    renderer = m_Manager->m_Renderer;
    renderer->m_DiffuseIblMultiplier.m_Handle.setColor(m_GlobalLightDiffIblIntensity);

    // The effects' light: white from azimuth 180 on the horizon, with the same ambient.
    m_EffectLightColor = white;
    m_EffectLightAmbient = ambient;
    m_EffectLightAzimuth = 180.0f;
    m_EffectLightAltitude = 0.0f;
    m_EffectLightDirection = CalcLightDirection(m_EffectLightAzimuth, m_EffectLightAltitude);
    m_DirtyCount = 2;
    renderer = m_Manager->m_Renderer;
    renderer->m_EffectLight.m_Handle.setDirection(m_EffectLightAzimuth, m_EffectLightAltitude);
    renderer->m_EffectLight.m_Handle.setColor(m_EffectLightColor);
    renderer = m_Manager->m_Renderer;
    renderer->m_EffectDiffuseAmbientLight.m_Handle.setColor(m_EffectLightAmbient);

    m_Uniform.zero();
    m_DirtyCount = 2;

    // The IBL cubes' sampler (the defaults).
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {});

    reserved = nn::util::Vector4f::ConstantZero;
    for (s32 i = 0; i < IBL_COUNT; i++) {
        setIblTexture("", i);
    }
    setLightCookie("", false);
    reserved_980 = -0.5f;
    m_AppliedExposureBias = 0.0f;
    m_GlobalExposureBias = 0.0f;
    m_FixedReflectance = 0.04f;
    m_FixedGlossiness = 1.0f;
    reserved_710 = -1.0f;
}

EnvObj::~EnvObj() {
    Manager* manager = g_Manager;
    m_Sampler.m_Sampler.Finalize(&manager->m_Device);
    m_Uniform.finalize();
}


/** Replaces the first `from` in `text` with `to`. */
static inline void ReplaceFirst(std::string& text, const char* fromName, const char* toName) {
    std::string from = fromName;
    std::string to = toName;
    size_t pos = text.find(from);
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
}

/**
 * Names the IBL texture `index` (0: specular, 1: diffuse, 2: metal) and looks it up; an empty name takes the
 * specular one's, the diffuse one with "Diffuse-CC" for "Specular-CC".
 */
void EnvObj::setIblTexture(const char* name, s32 index) {
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    std::string& texture = m_IblNames[index];
    texture = name;
    if (texture == "") {
        const char* base = m_IblNames[0].c_str();
        if (index == 1) {
            // The diffuse texture of the specular one.
            std::string diffuse = base;
            ReplaceFirst(diffuse, "Specular-CC", "Diffuse-CC");
            texture = std::move(diffuse);
        } else {
            texture = base;
        }
    }
    nn::gfx::DescriptorSlot slot = library->findTexture(1, texture.c_str());
    if (!slot.IsValid()) {
        slot = library->findTexture(1, sDefaultIblNames[index]);
    }
    m_IblSlots[index] = slot;
    if (!m_PreDfgSlot.IsValid()) {
        m_PreDfgSlot = library->findTexture(1, "PreDFG");
    }
}

/** Advances the time of day and takes the renderer's lights and the screen size. */
void EnvObj::calc() {
    f32 dt = m_Timer->m_Rate * 0.0167f;
    f32 time = m_Time + dt;
    m_Time = time > 86400.0f ? time - 86400.0f : time;
    if (m_ScreenWidth != m_Manager->m_Width || m_ScreenHeight != m_Manager->m_Height) {
        m_ScreenWidth = m_Manager->m_Width;
        m_ScreenHeight = m_Manager->m_Height;
        m_DirtyCount = 2;
    }
    // The sun: the manual light ("Sun Directional Light") when the render parameters ask for
    // it, else the baked sun of the probes ("Bake Sun Info") scaled by the bake intensity.
    Renderer* renderer = m_Manager->m_Renderer;
    {
        const LightData* sun = (renderer->m_ManualSunEnable ? renderer->m_GlobalLight.m_Handle : renderer->m_BakeSunLight.m_Handle).m_Light;
        f32 azimuth = sun->m_Azimuth;
        f32 altitude = sun->m_Altitude;
        m_GlobalLightAltitude = altitude;
        m_GlobalLightAzimuth = azimuth;
        m_GlobalLightDirection = CalcLightDirection(azimuth, altitude);
        m_DirtyCount = 2;
    }
    {
        renderer = m_Manager->m_Renderer;
        const LightData* sun = (renderer->m_ManualSunEnable ? renderer->m_GlobalLight.m_Handle : renderer->m_BakeSunLight.m_Handle).m_Light;
        float32x4_t one = vdupq_n_f32(1.0f);
        float32x4_t bakeScale = renderer->m_SunColorScale._v;
        float32x4_t scale = renderer->m_ManualSunEnable ? one : bakeScale;
        float32x4_t color = vmulq_f32(sun->m_Color._v, scale);
        nn::util::VectorSet(&m_GlobalLightColor, vgetq_lane_f32(color, 0), vgetq_lane_f32(color, 1),
                            vgetq_lane_f32(color, 2));
    }
    renderer = m_Manager->m_Renderer;
    {
        const LightData* light = renderer->m_EffectLight.m_Handle.m_Light;
        f32 azimuth = light->m_Azimuth;
        f32 altitude = light->m_Altitude;
        m_EffectLightAltitude = altitude;
        m_EffectLightAzimuth = azimuth;
        m_EffectLightDirection = CalcLightDirection(azimuth, altitude);
        m_DirtyCount = 2;
        m_EffectLightColor._v = renderer->m_EffectLight.m_Handle.m_Light->m_Color._v;
    }
    m_GlobalLightAmbient = m_Manager->m_Renderer->m_DiffuseAmbientLight.m_Handle.m_Light->m_Color;
    m_EffectLightAmbient = m_Manager->m_Renderer->m_EffectDiffuseAmbientLight.m_Handle.m_Light->m_Color;
    m_GlobalLightSpecAmbient = m_Manager->m_Renderer->m_SpecularIblMultiplier.m_Handle.m_Light->m_Color;
    m_GlobalLightSpecAmbientMetal = m_Manager->m_Renderer->m_SpecularIblMetalMultiplier.m_Handle.m_Light->m_Color;
    m_GlobalLightDiffIblIntensity = m_Manager->m_Renderer->m_DiffuseIblMultiplier.m_Handle.m_Light->m_Color;
}

namespace {

/** The g3d model behind a model object. */
inline const nn::g3d::ModelObj* GetG3dModel(ModelObj* model) {
    return static_cast<const nn::g3d::ModelObj*>(model->getG3dModel());
}

}  // namespace

/** The IBL texture `index` of the ReflectionMap shape in use, by name (none for an empty name). */
inline void EnvObj::setCaptureIbl(const char* name, s32 index) {
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    m_CaptureIblNames[index] = name;
    m_CaptureIblSlots[index] = FindIblTexture(library, m_CaptureIblNames[index]);
}

/** Writes the constants (Renderer::calc calls it on the "Environment" object each frame). */
void EnvObj::apply() {
    // The probe grid: where the probe textures are sampled. The shader gets it in (x, z, y)
    // order.
    nn::util::Vector3fType gridOffset;
    nn::util::VectorZero(&gridOffset);
    nn::util::Vector3fType gridHalfTexel;
    nn::util::VectorSet(&gridHalfTexel, 0.5f, 0.5f, 0.5f);
    nn::util::Vector3fType gridScale;
    nn::util::VectorZero(&gridScale);
    f32 probeShadow = 0.0f;
    if (IsProbeHeaderLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes))) {
        nn::util::Vector3fType origin = GetProbeOrigin(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
        bool hasTextures = AreProbesLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
        gridOffset._v = nn::util::neon::VectorSetLanes(-nn::util::VectorGetX(origin), -nn::util::VectorGetZ(origin),
                            -nn::util::VectorGetY(origin));
        s32 countX;
        s32 countY;
        s32 countZ;
        {
            std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
            // getLevelHeader's choice, made on the header's address.
            const GridLightProbe::Header* const* slot = &probes->m_Header;
            size_t index = probes->m_SubProbeIndex - 1;
            if (index < probes->m_SubProbes.size()) {
                slot = &probes->m_SubProbes[index].m_Header;
            }
            const GridLightProbe::Header* header = *slot;
            countZ = header->m_CountZ;
            countY = header->m_CountY;
            countX = header->m_CountX;
        }
        nn::util::Vector3fType spacing = GetProbeSpacing(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
        f32 spacingX = nn::util::VectorGetX(spacing);
        f32 spacingY = nn::util::VectorGetY(spacing);
        f32 spacingZ = nn::util::VectorGetZ(spacing);
        if (!hasTextures) {
            gridScale._v = nn::util::neon::VectorSetLanes(1.0f / spacingX, 1.0f / spacingZ, 1.0f / spacingY);
        } else {
            // From world position to texture coordinates over the whole grid.
            gridScale._v = nn::util::neon::VectorSetLanes(1.0f / (spacingX * countX), 1.0f / (spacingZ * countZ),
                                                           1.0f / (spacingY * countY));
            gridHalfTexel._v = nn::util::neon::VectorSetLanes(0.5f / countX, 0.5f / countZ, 0.5f / countY);
        }
        // The probes carry a baked shadow of the sun ("shadowLight").
        probeShadow = HasProbeShadowLight(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)) ? 1.0f : 0.0f;
    }

    Renderer* renderer = g_Manager->m_Renderer;
    f32 indirectIntensity = renderer->m_IndirectIntensity;
    f32 indirectSaturation = renderer->m_IndirectSaturation;
    f32 probeShadowIntensity = renderer->m_ProbeShadowIntensity;
    m_AppliedExposureBias = m_GlobalExposureBias;

    // "sceneParams" also drive two extra material slots (the lit neon).
    ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
    for (s32 slot : SCENE_PARAMS_MATERIALS) {
        ExtraMaterials::Entry& entry = materials->m_Entries[slot];
        entry.m_HasColor = true;
        const nn::util::Vector4fType& params = m_SceneParams;
        nn::util::VectorSet(&entry.m_Color, Clamp(nn::util::VectorGetX(params), 0.0f, 100.0f),
                            Clamp(nn::util::VectorGetY(params), 0.0f, 100.0f),
                            Clamp(nn::util::VectorGetZ(params), 0.0f, 100.0f));
        entry.m_Value = Clamp(nn::util::VectorGetW(params), 0.0f, 1.0f);
    }

    // A visible cube-type ReflectionMap shape of the reflection scene replaces the IBL cubes
    // with its own and gives the shader its capture point (parallax correction); the last one
    // found wins.
    nn::util::MatrixRowMajor4x3fType captureMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    nn::util::MatrixRowMajor4x3fType captureInverse = captureMatrix;
    nn::util::Vector4fType capturePoint = nn::util::Vector4f::ConstantZero;
    for (s32 i = 0; i < IBL_COUNT; i++) {
        setCaptureIbl("", i);
    }
    capturePoint._v[3] = -1.0f;
    if (ReflectionObj* reflection = m_Manager->m_Renderer->find<ReflectionObj>("ReflectionObj")) {
        SceneObj* scene = reflection->m_Scene;
        scene->waitUpdateTask();
        for (ModelObj* model : scene->m_Models) {
            if ((model->m_HideFlags & RenderObj::HIDE_MASK) != 0) {
                continue;
            }
            ReflectionMapComponent* component = FindComponent<ReflectionMapComponent>(model);
            if (component == nullptr) {
                continue;
            }
            for (ReflectionMapComponent::Shape& shape : component->m_Shapes) {
                // FAKE: __builtin_annotation: keeps the drawn shape as the branch's first successor, which
                // lets MachineLICM hoist the inverse's table constants out of the loop as in the original.
                s32 isTarget = __builtin_annotation((shape.m_Targets & ReflectionMapComponent::TARGET_BASE) != 0, "fake");
                if (isTarget == 0 || shape.m_IsCulled) {
                    continue;
                }
                {
                    const nn::g3d::ModelObj* g3d = GetG3dModel(component->m_Model);
                    const nn::g3d::ResShape* res = g3d->GetShape(shape.m_ShapeIndex)->GetResource();
                    if (!g3d->IsMatVisible(res->GetMaterialIndex()) || !g3d->IsBoneVisible(res->GetBoneIndex())) {
                        continue;
                    }
                }
                {
                    s32 boneIndex = GetG3dModel(component->m_Model)->GetShape(shape.m_ShapeIndex)->GetResource()->GetBoneIndex();
                    if (!component->m_Model->m_Locators->isBoneVisible(boneIndex, true)) {
                        continue;
                    }
                }
                if (shape.m_Type != ReflectionMapComponent::TYPE_CUBE) {
                    continue;
                }
                s32 boneIndex = GetG3dModel(component->m_Model)->GetShape(shape.m_ShapeIndex)->GetResource()->GetBoneIndex();
                captureMatrix = GetG3dModel(component->m_Model)->GetSkeleton()->GetWorldMtxArray()[boneIndex];
                capturePoint._v = component->getCapturePoint(shape);
                setCaptureIbl(shape.m_TextureNames[0].c_str(), 0);
                setCaptureIbl(shape.m_TextureNames[1].c_str(), 1);
                setCaptureIbl(shape.m_TextureNames[2].c_str(), 2);
                captureInverse._m = MatrixInverse4x3Local(captureMatrix._m);
            }
        }
    }

    m_DirtyCount = 2;
    Manager* manager = m_Manager;
    Constants* constants = m_Uniform.map<Constants>();
    renderer = m_Manager->m_Renderer;

    // The cubes the forward shaders sample without texture bindings.
    u64 dummy = renderer->m_DummyTextureSlot.IsValid()
                    ? TextureHandle(manager, renderer->m_DummyTextureSlot, m_Sampler.m_Slot)
                    : 0;
    constants->m_SpecularIblHandle = dummy;
    constants->m_MetalIblHandle = dummy;
    const nn::gfx::DescriptorSlot& specular = m_CaptureIblSlots[0].IsValid() ? m_CaptureIblSlots[0] : m_IblSlots[0];
    if (specular.IsValid()) {
        constants->m_SpecularIblHandle = TextureHandle(manager, specular, m_Sampler.m_Slot);
    }
    probeShadow *= probeShadowIntensity;
    const nn::gfx::DescriptorSlot& metal = m_CaptureIblSlots[2].IsValid() ? m_CaptureIblSlots[2] : m_IblSlots[2];
    if (metal.IsValid()) {
        constants->m_MetalIblHandle = TextureHandle(manager, metal, m_Sampler.m_Slot);
    }

    // The sun, the ambient and the IBL terms.
    StoreVector(&constants->m_SunDirection, m_GlobalLightDirection);
    nn::util::Vector3fType sunColor;
    nn::util::VectorMultiply(&sunColor, m_GlobalLightColor, nn::util::FloatPi);
    nn::util::VectorStore(&constants->m_SunColor, sunColor);
    constants->m_IndirectIntensity = indirectIntensity;
    constants->m_IndirectSaturation = indirectSaturation;
    StoreVector(&constants->m_Ambient, m_GlobalLightAmbient);
    nn::util::Vector3fType ibl;
    nn::util::VectorMultiply(&ibl, m_GlobalLightSpecAmbient, m_SpecIblExposure);
    nn::util::VectorStore(&constants->m_SpecularIbl, ibl);
    nn::util::VectorMultiply(&ibl, m_GlobalLightSpecAmbientMetal, m_MetalIblExposure);
    nn::util::VectorStore(&constants->m_MetalIbl, ibl);
    nn::util::VectorMultiply(&ibl, m_GlobalLightDiffIblIntensity, m_DiffIblExposure);
    nn::util::VectorStore(&constants->m_DiffuseIbl, ibl);
    constants->m_CharaProbeShadowIntensity = renderer->m_PeraCharaProbeShadowIntensity;
    constants->m_CharaEmission = renderer->m_PeraCharaEmission;
    constants->reserved_8c = reserved_980;
    constants->m_MetalIblAlpha = renderer->m_SpecAmbientMetalAlpha;
    constants->m_DiffuseIblAlpha = renderer->m_DiffIblAlpha;
    nn::util::VectorStore(&constants->reserved_40, reserved_950);
    constants->m_TimeOfDay = m_Time;
    constants->m_ProbeShadowIntensity = renderer->m_ProbeShadowIntensityAsBright ? -probeShadow : probeShadow;
    constants->m_ProbeShadowEnhanceLow = renderer->m_ProbeShadowEnhanceLow;
    constants->m_ProbeShadowEnhanceHigh = renderer->m_ProbeShadowEnhanceHigh;
    nn::util::VectorStore(&constants->m_ProbeGridOffset, gridOffset);
    nn::util::VectorStore(&constants->m_ProbeGridScale, gridScale);
    nn::util::VectorStore(&constants->m_ProbeGridHalfTexel, gridHalfTexel);

    // The effect light (lighting of the effects).
    StoreVector(&constants->m_EffectLightDirection, m_EffectLightDirection);
    nn::util::Vector3fType effectColor;
    nn::util::VectorMultiply(&effectColor, m_EffectLightColor, nn::util::FloatPi);
    nn::util::VectorStore(&constants->m_EffectLightColor, effectColor);
    StoreVector(&constants->m_EffectLightAmbient, m_EffectLightAmbient);

    {
        f32 width = static_cast<f32>(m_ScreenWidth);
        f32 height = static_cast<f32>(m_ScreenHeight);
        nn::util::Vector4fType screenSize;
        nn::util::VectorSet(&screenSize, width, height, 1.0f / width, 1.0f / height);
        nn::util::VectorStore(&constants->m_ScreenSize, screenSize);
    }
    // The probes are copied once more, and nothing is done with the copy.
    if (IsProbeHeaderLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes))) {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
    }

    // Exposure: 2 to the power of the bias, in the shader's units.
    f32 exposure = exp2f(m_AppliedExposureBias);
    nn::util::Vector4fType exposureParams;
    nn::util::VectorSet(&exposureParams, exposure, 1.0f, 0.0f, 1.0f);
    nn::util::VectorStore(&constants->m_Exposure, exposureParams);
    nn::util::VectorStore(&constants->m_SceneParams, m_SceneParams);
    nn::util::Vector4fType iblRotation;
    nn::util::VectorSet(&iblRotation, m_IblRotateH, m_IblRotateV, m_IblRotateHMetal, m_IblRotateVMetal);
    nn::util::VectorStore(&constants->m_IblRotation, iblRotation);

    // The clear (sky) colour is given in sRGB; the lighting output is pre-exposure, so it is
    // divided by the exposure here.
    const nn::util::Vector3fType& clear = m_Manager->m_ClearColor;
    nn::util::Vector3fType linear;
    nn::util::VectorSet(&linear, SrgbToLinear(clear._v[0]), SrgbToLinear(clear._v[1]), SrgbToLinear(clear._v[2]));
    nn::util::VectorMultiply(&linear, linear, 1.0f / exposure);
    nn::util::VectorStore(&constants->m_ClearColor, linear);
    constants->m_ClearAlpha = m_ClearAlpha;

    constants->m_AoMixAlbedo = m_AoMixAlbedo;
    if (m_UsesFixedReflectance) {
        constants->m_FixedReflectance = m_FixedReflectance;
        constants->m_FixedGlossiness = m_FixedGlossiness;
    } else {
        constants->m_FixedReflectance = -1.0f;
        constants->m_FixedGlossiness = -1.0f;
    }
    constants->reserved_1dc = reserved_710;
    constants->m_EdgeColorCorrectionNear = m_EdgeColorCorrectionNear;
    constants->m_UsesDistanceEdgeColorCorrection = m_UsesDistanceEdgeColorCorrection ? 1.0f : 0.0f;
    f32 usesAngle = m_UsesAngleEdgeColorCorrection ? 1.0f : 0.0f;
    nn::util::MatrixStore(&constants->m_CaptureMatrix, captureMatrix);
    nn::util::MatrixStore(&constants->m_CaptureInverseMatrix, captureInverse);
    vst1q_f32(&constants->m_CapturePoint.x, capturePoint._v);
    constants->m_UsesAngleEdgeColorCorrection = usesAngle;

    // Shadow and high-luminance (emission) controls.
    constants->m_DynamicShadowMulBakeShadowRatio = m_DynamicShadowMulBakeShadowRatio;
    constants->m_ShadowCorrectBrightScale = m_ShadowCorrectBrightScale;
    constants->m_ShadowCorrectBrightBegin = m_ShadowCorrectBrightBegin;
    constants->m_HighLuminanceIntensity = m_HighLuminanceIntensity;
    f32 level = m_HighLuminanceIntensity != 0.0f ? m_HighLuminanceBufferLevel / 255.0f : 0.0f;
    constants->m_HighLuminanceLevel = level;
    FAKE_BARRIER();  // FAKE: keeps jump threading from splitting off the 0 case
    constants->m_HighLuminanceInvRange = level >= 1.0f ? 1.0f : 1.0f / (1.0f - level);
    constants->m_HighLuminanceInvLevel = level != 0.0f ? 1.0f / level : 1.0f;
    constants->m_DynamicShadowForDiffIbl = m_DynamicShadowForDiffIbl;
    constants->m_DynamicShadowForDiffIblExponent = m_DynamicShadowForDiffIblExponent;
    m_Uniform.unmap();

    m_DirtyCount = m_DirtyCount > 0 ? m_DirtyCount - 1 : 0;
}

/** Binds the constants, the IBL cubes and the "PreDFG" table for the frame. */
void EnvObj::draw(CommandBuffer& buffer) {
    nn::gfx::GpuAddress address;
    m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Vertex, address, 0x1e0);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Pixel, address, 0x1e0);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Compute, address, 0x1e0);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Domain, address, 0x1e0);
    setTextures(buffer);
    buffer.current().SetTextureAndSampler(31, nn::gfx::ShaderStage_Pixel, m_PreDfgSlot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(31, nn::gfx::ShaderStage_Compute, m_PreDfgSlot, m_Sampler.m_Slot);
}

/**
 * Binds the three textures of the image based lighting for the pixel and compute stages; the first one can
 * come from a reflection map capture.
 */
void EnvObj::setTextures(CommandBuffer& buffer) {
    nn::gfx::DescriptorSlot slot = m_IblSlots[0];
    if (m_CaptureIblSlots[0].IsValid()) {
        slot = m_CaptureIblSlots[0];
    }
    s32 index = buffer.m_Current;
    const nn::gfx::DescriptorSlot& sampler = m_Sampler.m_Slot;
    buffer.m_Buffers[index].SetTextureAndSampler(13, nn::gfx::ShaderStage_Pixel, slot, sampler);
    buffer.current().SetTextureAndSampler(13, nn::gfx::ShaderStage_Compute, slot, m_Sampler.m_Slot);
    slot = m_IblSlots[1];
    buffer.current().SetTextureAndSampler(30, nn::gfx::ShaderStage_Pixel, slot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(30, nn::gfx::ShaderStage_Compute, slot, m_Sampler.m_Slot);
    slot = m_IblSlots[2];
    buffer.current().SetTextureAndSampler(28, nn::gfx::ShaderStage_Pixel, slot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(28, nn::gfx::ShaderStage_Compute, slot, m_Sampler.m_Slot);
}

/** Hands the object to the manager's delayed deletion. */
bool EnvObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/**
 * Event 8 looks the IBL textures up again, 9 clears them, 13 binds the light cookie at the slot the event
 * names.
 */
bool EnvObj::onEvent(s32 event, const void* arg) {
    bool ret = false;
    switch (event) {
    case 9:
        setIblTexture("", 0);
        setIblTexture("", 1);
        setIblTexture("", 2);
        ret = true;
        break;
    case 8:
        setIblTexture(m_IblNames[0].c_str(), 0);
        setIblTexture(m_IblNames[1].c_str(), 1);
        setIblTexture(m_IblNames[2].c_str(), 2);
        ret = true;
        break;
    case 13: {
        const TextureSlotEvent* bind = static_cast<const TextureSlotEvent*>(arg);
        s32 slot = static_cast<s32>(bind->m_Slot);
        const nn::gfx::DescriptorSlot& tex = m_LightCookieSlot;
        nn::gfx::CommandBuffer& current = bind->m_Buffer->current();
        current.SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, tex, m_Sampler.m_Slot);
        current.SetTextureAndSampler(slot, nn::gfx::ShaderStage_Compute, tex, m_Sampler.m_Slot);
        ret = true;
        break;
    }
    }
    return ret;
}

/**
 * The "env" lights are not EnvObj's own: reading them sets the renderer's lights ("Sun Directional Light",
 * "Effect Directional Light" and the ambient and IBL multipliers), which calc reads back every frame. The
 * probe settings go to the renderer too.
 */
void EnvObj::exchangeParams(ParamArchive& archive) {
    Renderer* renderer = m_Manager->m_Renderer;
    const LightData* sun = renderer->m_GlobalLight.m_Handle.m_Light;
    const LightData* effect = renderer->m_EffectLight.m_Handle.m_Light;
    f32 azimuth = sun->m_Azimuth;
    f32 altitude = sun->m_Altitude;
    nn::util::Vector3fType sunColor;
    sunColor._v = sun->m_Color._v;
    f32 effectAzimuth = effect->m_Azimuth;
    f32 effectAltitude = effect->m_Altitude;
    nn::util::Vector3fType effectColor;
    effectColor._v = effect->m_Color._v;
    f32 indirectIntensity = renderer->m_IndirectIntensity;
    f32 indirectSaturation = renderer->m_IndirectSaturation;
    f32 probeShadowIntensity = renderer->m_ProbeShadowIntensity;
    bool probeShadowAsBright = renderer->m_ProbeShadowIntensityAsBright;
    f32 probeShadowLow = renderer->m_ProbeShadowEnhanceLow;
    f32 probeShadowHigh = renderer->m_ProbeShadowEnhanceHigh;
    bool sunShadowEnable = renderer->m_EnablesDepthShadow;
    nn::util::Vector3fType clearColor = m_Manager->m_ClearColor;
    if (archive.m_IsReading) {
        // The defaults of a set that leaves a key out. The order of the statements is inferred from the match only: it
        // is not the order of all the keys below (that one does not match), and a few other orders give the same code.
        azimuth = 135.0f;
        altitude = 50.0f;
        sunColor._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
        indirectIntensity = 1.0f;
        indirectSaturation = 0.0f;
        probeShadowIntensity = 1.0f;
        probeShadowAsBright = false;
        probeShadowLow = 0.0f;
        probeShadowHigh = 0.0f;
        sunShadowEnable = true;
        m_DynamicShadowMulBakeShadowRatio = 0.0f;
        m_HighLuminanceIntensity = 0.0f;
        m_HighLuminanceBufferLevel = 128;
        m_DynamicShadowForDiffIbl = 0.0f;
        m_DynamicShadowForDiffIblExponent = 1.0f;
        m_AoMixAlbedo = 0.5f;
        effectAzimuth = 180.0f;
        effectAltitude = 0.0f;
        m_GlobalLightAmbient._v = nn::util::neon::VectorZero();
        m_GlobalLightSpecAmbient._v = sunColor._v;
        m_GlobalLightSpecAmbientMetal._v = sunColor._v;
        m_GlobalLightDiffIblIntensity._v = sunColor._v;
        effectColor._v = sunColor._v;
        m_EffectLightAmbient._v = nn::util::neon::VectorZero();
        clearColor._v = nn::util::neon::VectorSet(0.142f, 0.142f, 0.142f, 0.0f);
        m_SceneParams = nn::util::Vector4f::ConstantZero;
        m_GlobalExposureBias = 0.0f;
    }

    archive.pushPrefix("env");
    archive.exchange("azimuth", &azimuth, azimuth);
    archive.exchange("altitude", &altitude, altitude);
    archive.exchange("globalLightColor", &sunColor, sunColor);
    archive.exchange("globalLightAmbient", &m_GlobalLightAmbient, m_GlobalLightAmbient);
    archive.exchange("globalLightSpecAmbient", &m_GlobalLightSpecAmbient, m_GlobalLightSpecAmbient);
    archive.exchange("globalLightSpecAmbient_metal", &m_GlobalLightSpecAmbientMetal, m_GlobalLightSpecAmbientMetal);
    archive.exchange("globalLightDiffIblIntensity", &m_GlobalLightDiffIblIntensity, m_GlobalLightDiffIblIntensity);
    archive.exchange("effectLight_azimuth", &effectAzimuth, effectAzimuth);
    archive.exchange("effectLight_altitude", &effectAltitude, effectAltitude);
    archive.exchange("effectLightColor", &effectColor, effectColor);
    archive.exchange("effectLightAmbient", &m_EffectLightAmbient, m_EffectLightAmbient);
    archive.exchange("specIblExposure", &m_SpecIblExposure, m_SpecIblExposure);
    archive.exchange("specIblExposure_metal", &m_MetalIblExposure, m_MetalIblExposure);
    archive.exchange("diffIblExposure", &m_DiffIblExposure, m_DiffIblExposure);
    archive.exchange("iblRotateH", &m_IblRotateH, m_IblRotateH);
    archive.exchange("iblRotateV", &m_IblRotateV, m_IblRotateV);
    archive.exchange("iblRotateH_metal", &m_IblRotateHMetal, m_IblRotateHMetal);
    archive.exchange("iblRotateV_metal", &m_IblRotateVMetal, m_IblRotateVMetal);
    archive.exchange("dynamicShadowForDiffIbl", &m_DynamicShadowForDiffIbl, m_DynamicShadowForDiffIbl);
    archive.exchange("dynamicShadowForDiffIblExponent", &m_DynamicShadowForDiffIblExponent,
                     m_DynamicShadowForDiffIblExponent);
    archive.exchange("indirectIntensity", &indirectIntensity, indirectIntensity);
    archive.exchange("indirectSaturation", &indirectSaturation, indirectSaturation);
    archive.exchange("probeShadowIntensity", &probeShadowIntensity, probeShadowIntensity);
    archive.exchange("probeShadowIntensityAsBright", &probeShadowAsBright, probeShadowAsBright);
    archive.exchange("probeShadow_EnhanceLow", &probeShadowLow, probeShadowLow);
    archive.exchange("probeShadow_EnhanceHigh", &probeShadowHigh, probeShadowHigh);
    archive.exchange("sunShadowEnable", &sunShadowEnable, sunShadowEnable);
    archive.exchange("dynamicShadowMulBakeShadowRatio", &m_DynamicShadowMulBakeShadowRatio,
                     m_DynamicShadowMulBakeShadowRatio);
    archive.exchange("shadowCorrect_BrightScale", &m_ShadowCorrectBrightScale, m_ShadowCorrectBrightScale);
    archive.exchange("shadowCorrect_BrightBegin", &m_ShadowCorrectBrightBegin, m_ShadowCorrectBrightBegin);
    archive.exchange("highLuminance_Intensity", &m_HighLuminanceIntensity, m_HighLuminanceIntensity);
    archive.exchange("highLuminance_BufferLevel", &m_HighLuminanceBufferLevel, m_HighLuminanceBufferLevel);
    archive.exchange("aoMixAlbedo", &m_AoMixAlbedo, m_AoMixAlbedo);
    archive.exchange("clearColor", &clearColor, clearColor);
    if (archive.m_IsReading) {
        m_Manager->m_ClearColor = clearColor;
    }
    // The IBL cubes, by name.
    {
        char name[0x40];
        snprintf(name, sizeof(name), "%s", m_IblNames[0].c_str());
        ExchangeText(archive, "ibl", name, [&](bool) {
            setIblTexture(name, 0);
        });
    }
    {
        char name[0x40];
        snprintf(name, sizeof(name), "%s", m_IblNames[1].c_str());
        ExchangeText(archive, "ibl_diffuse", name, [&](bool) {
            setIblTexture(name, 1);
        });
    }
    {
        char name[0x40];
        snprintf(name, sizeof(name), "%s", m_IblNames[2].c_str());
        ExchangeText(archive, "ibl_metal", name, [&](bool) {
            setIblTexture(name, 2);
        });
    }
    archive.pushPrefix("exposure");
    archive.exchange("bias", &m_GlobalExposureBias, m_GlobalExposureBias);
    archive.popPrefix();
    archive.exchange("sceneParams", &m_SceneParams, m_SceneParams);
    archive.pushPrefix("edgeColorCorrection");
    archive.exchange("edgeColorCorrectionNear", &m_EdgeColorCorrectionNear, m_EdgeColorCorrectionNear);
    archive.exchange("useDistanceEdgeColorCorrection", &m_UsesDistanceEdgeColorCorrection,
                     m_UsesDistanceEdgeColorCorrection);
    archive.exchange("useAngleEdgeColorCorrection", &m_UsesAngleEdgeColorCorrection, m_UsesAngleEdgeColorCorrection);
    archive.popPrefix();
    archive.popPrefix();
    // The light cookie the lamps project.
    archive.pushPrefix("light");
    {
        char name[0x40];
        snprintf(name, sizeof(name), "%s", m_LightCookie.getName());
        ExchangeText(archive, "cookie0", name, [&](bool fromProperty) {
            setLightCookie(name, fromProperty);
        });
    }
    archive.popPrefix();
    if (!archive.m_IsReading) {
        return;
    }

    // Hand the read values on.
    m_AppliedExposureBias = m_GlobalExposureBias;
    Manager* manager = m_Manager;
    bool asBright = probeShadowAsBright;
    manager->m_Renderer->m_IndirectIntensity = indirectIntensity;
    m_Manager->m_Renderer->m_IndirectSaturation = indirectSaturation;
    m_Manager->m_Renderer->m_ProbeShadowIntensity = probeShadowIntensity;
    m_Manager->m_Renderer->m_ProbeShadowIntensityAsBright = asBright;
    manager = m_Manager;
    bool shadowEnable = sunShadowEnable;
    manager->m_Renderer->m_ProbeShadowEnhanceLow = probeShadowLow;
    m_Manager->m_Renderer->m_ProbeShadowEnhanceHigh = probeShadowHigh;
    m_Manager->m_Renderer->m_EnablesDepthShadow = shadowEnable;
    {
        LightBase& light = m_Manager->m_Renderer->m_GlobalLight.m_Handle;
        light.setDirection(azimuth, altitude);
        if (light.isValid()) {
            light.m_Light->m_Color = sunColor;
        }
    }
    m_GlobalLightAzimuth = azimuth;
    m_GlobalLightAltitude = altitude;
    m_GlobalLightDirection = CalcLightDirection(azimuth, altitude);
    m_DirtyCount = 2;
    m_GlobalLightColor = sunColor;
    {
        LightBase& light = m_Manager->m_Renderer->m_DiffuseAmbientLight.m_Handle;
        if (light.isValid()) {
            light.m_Light->m_Color = m_GlobalLightAmbient;
        }
    }
    {
        LightBase& light = m_Manager->m_Renderer->m_SpecularIblMultiplier.m_Handle;
        if (light.isValid()) {
            light.m_Light->m_Color = m_GlobalLightSpecAmbient;
        }
    }
    {
        LightBase& light = m_Manager->m_Renderer->m_SpecularIblMetalMultiplier.m_Handle;
        if (light.isValid()) {
            light.m_Light->m_Color = m_GlobalLightSpecAmbientMetal;
        }
    }
    {
        LightBase& light = m_Manager->m_Renderer->m_DiffuseIblMultiplier.m_Handle;
        if (light.isValid()) {
            light.m_Light->m_Color = m_GlobalLightDiffIblIntensity;
        }
    }
    {
        LightBase& light = m_Manager->m_Renderer->m_EffectLight.m_Handle;
        light.setDirection(effectAzimuth, effectAltitude);
        if (light.isValid()) {
            light.m_Light->m_Color = effectColor;
        }
    }
    m_EffectLightAzimuth = effectAzimuth;
    m_EffectLightAltitude = effectAltitude;
    m_EffectLightDirection = CalcLightDirection(effectAzimuth, effectAltitude);
    m_DirtyCount = 2;
    m_EffectLightColor = effectColor;
    {
        LightBase& light = m_Manager->m_Renderer->m_EffectDiffuseAmbientLight.m_Handle;
        if (light.isValid()) {
            light.m_Light->m_Color = m_EffectLightAmbient;
        }
    }
    m_DirtyCount = 2;
}

/** Puts "`name`/" in front of the parameter names that follow. */
// FAKE: ParamArchive::pushPrefix and popPrefix with plain reads, for CaptureParamTable::load in
// scene_obj.cpp. They are in this file to be inlined at the link only.
void EnterParamPrefix(ParamArchive& archive, const char* name) {
    if (fs::ArchiveProperties::Property* property = archive.m_Property) {
        property->pushPrefix(name);
    } else if (ParamTable* table = archive.m_Table) {
        std::string& prefix = table->m_Prefix;
        prefix.append(name);
        prefix.append("/");
    }
}

/** Takes the last part off the prefix of the parameter names. */
// FAKE: always_inline: it is over the link's inline threshold.
__attribute__((always_inline)) void LeaveParamPrefix(ParamArchive& archive) {
    if (fs::ArchiveProperties::Property* property = archive.m_Property) {
        std::string& prefix = property->m_Prefix;
        size_t pos = prefix.find_last_of("/", prefix.size() - 2);
        if (pos != std::string::npos) {
            prefix.erase(pos + 1);
        }
    } else if (ParamTable* table = archive.m_Table) {
        std::string& prefix = table->m_Prefix;
        size_t pos = prefix.find_last_of("/", prefix.size() - 2);
        if (pos != std::string::npos) {
            prefix.erase(pos + 1);
        }
    }
}

}  // namespace gfx
