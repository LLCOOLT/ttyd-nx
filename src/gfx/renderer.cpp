// gfx::Renderer, which keeps the render objects in the order of their draw priorities.

#include <stdio.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>

#include "fake.h"
#include "fs/manager.h"
#include "gfx/grid_light_probe.h"
#include "gfx/env2d_obj.h"
#include "gfx/env_obj.h"
#include "gfx/event_distortion_filter.h"
#include "gfx/uniform_buffer.h"
#include "gfx/exponential_fog.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/pera_obj_shadow.h"
#include "gfx/post/bloom.h"
#include "gfx/post/tonemap.h"
#include "gfx/reflection_obj.h"
#include "gfx/render_obj.h"
#include "gfx/render_params.h"
#include "gfx/shadow_receiver.h"
#include "gfx/task.h"
#include "gfx/texture.h"
#include "math/interp.h"
#include "scene/startup_data.h"
#include "sys/time/manager.h"
#include "nn/util/util_StringUtil.h"
#include "gfx/extra_materials.h"

namespace gfx {

/** Loads the light probes `name`; see GridLightProbe::load. */
bool LoadGridLightProbe(GridLightProbe& probes, bool keepLevels, const char* name);
/** Whether the header of the probes `name` exists in one of the search paths. */
// FAKE: an invented function of src/gfx/grid_light_probe.cpp, as UnloadProbes.
bool HasProbeHeader(const GridLightProbe& probes, const char* name);

namespace {

/** The extra material slots Renderer::calc fills (ExtraMaterials::m_Entries). */
const s32 EXTRA_SLOT_ITEM_NON_METAL = 6;
const s32 EXTRA_SLOT_ITEM_METAL = 7;
const s32 EXTRA_SLOT_ITEM_COAT = 8;
const s32 EXTRA_SLOT_CHARA = 14;  // and 15
const s32 EXTRA_SLOT_STARSTONE = 16;
const s32 EXTRA_SLOT_ITEM_STARSTONE = 17;
const s32 EXTRA_SLOT_EFFECT_NON_METAL = 18;
const s32 EXTRA_SLOT_EFFECT_METAL = 19;
const s32 EXTRA_SLOT_EFFECT_OTHER = 20;

}  // namespace

namespace {

/** Gives `compare` back as it is. */
// FAKE: a template that does nothing; it keeps the numbers the compiler gives the lambdas of this file.
template <class F>
auto MakeCompare(F&& compare) {
    return static_cast<F&&>(compare);
}

/**
 * The argument of EVENT_LIGHT_PROBES_LOADED when loadRenderParams sends it: the name of the set just loaded;
 * the rest is zero.
 */
struct LightProbesLoadedArg {
    u8 pad_00[0x28] = {};
    s32 pad_28 = 0;
    u64 pad_30 = 0;
    std::string m_Name;  // 0x38
};

/** A number at `rate` (0 to 1) between `from` and `to`. */
f32 Lerp(f32 from, f32 to, f32 rate) {
    return from + rate * (to - from);
}
/** A vector at `rate` between `from` and `to`. */
float32x4_t VectorLerp(float32x4_t from, float32x4_t to, f32 rate) {
    return vaddq_f32(from, vmulq_n_f32(vsubq_f32(to, from), rate));
}
/** An angle in degrees, the short way round (unless the blend is done). */
f32 LerpAngle(f32 from, f32 to, f32 rate) {
    if (rate == 1.0f) {
        return to;
    }
    f32 delta = to - from;
    while (delta >= 180.0f) {
        delta -= 360.0f;
    }
    while (delta < -180.0f) {
        delta += 360.0f;
    }
    return Lerp(from, from + delta, rate);
}
/** A whole number between `from` and `to`, rounded towards zero. */
s32 LerpInt(s32 from, s32 to, f32 rate) {
    return static_cast<s32>(static_cast<f32>(from) + rate * static_cast<f32>(to - from));
}
/** True unless the blend of the two values, as 0 and 1, is exactly 0. */
bool LerpBool(bool from, bool to, f32 rate) {
    return static_cast<f32>(from) + rate * static_cast<f32>(to - from) != 0.0f;
}
/** Down to a fifth of `from` by half way, then up to `to`. */
f32 DipLerp(f32 from, f32 to, f32 rate) {
    if (rate < 0.5f) {
        return (rate * 2.0f * -0.8f + 1.0f) * from;
    }
    return ((rate - 0.5f) * 2.0f * 0.8f + 0.2f) * to;
}

/**
 * Copies `value` into `target`, or with `fetch` `target` into `value` (applyRenderParams, for each member it
 * shares with an object).
 */
template <class T>
void Sync(bool fetch, T& value, T& target) {
    if (fetch) {
        value = target;
    } else {
        target = value;
    }
}

/** Copies the text `name` into the fixed-size string `value`, cut to fit. */
template <size_t N>
void CopyName(char (&value)[N], const char* name) {
    strncpy(value, name, N);
    value[N - 1] = '\0';
}

/** Reads or writes the fixed-size string `value` as `name`. A missing name reads as empty. */
// FAKE: always_inline, so that it is inlined at every use.
template <size_t size>
__attribute__((always_inline)) inline void ExchangeString(ParamArchive& archive, const char* name,
                                                          char (&value)[size]) {
    if (fs::ArchiveProperties::Property* property = archive.m_Property) {
        fs::ArchiveProperties::Value* entry = property->get(name, true, false);
        if (!archive.m_IsReading) {
            // The text itself is passed as the format.
            entry->set(value);
        } else if (entry->m_Text.get() != nullptr) {
            strncpy(value, entry->m_Text.get(), size);
            value[size - 1] = '\0';
        } else {
            memset(value, 0, size);
        }
    } else if (ParamTable* table = archive.m_Table) {
        if (archive.m_IsReading) {
            ParamTable::StringEntry* entry = table->findString(table->getHash(name));
            if (entry != nullptr) {
                strncpy(value, entry->m_Value, size);
            } else {
                memset(value, 0, size);
            }
            value[size - 1] = '\0';
        } else {
            table->setString(name, value, size);
        }
    }
}

/** Takes the last directory off the archive's prefix. False without a property or a table. */
// FAKE: an invented function: ParamArchive::popPrefix with other reads, which the exchange before it already
// did.
inline bool PopLastPrefix(ParamArchive& archive) {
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
    } else {
        return false;
    }
    return true;
}

/**
 * The members of one category, as loadRenderParams exchanges them. Writing skips the groups the renderer or
 * the category has turned off.
 */
void ExchangeRenderParams(ParamArchive& archive, RenderParamsEntry& params, const Renderer& renderer) {
    archive.exchange("globalLightAzimuth", &params.m_GlobalLightAzimuth, params.m_GlobalLightAzimuth);
    archive.exchange("globalLightAltitude", &params.m_GlobalLightAltitude, params.m_GlobalLightAltitude);
    archive.exchange("indirectIntensity", &params.m_IndirectIntensity, params.m_IndirectIntensity);
    archive.exchange("indirectSaturation", &params.m_IndirectSaturation, params.m_IndirectSaturation);
    archive.exchange("probeShadowIntensity", &params.m_ProbeShadowIntensity, params.m_ProbeShadowIntensity);
    archive.exchange("probeShadowIntensityAsBright", &params.m_ProbeShadowIntensityAsBright, params.m_ProbeShadowIntensityAsBright);
    archive.exchange("probeShadow_EnhanceLow", &params.m_ProbeShadowEnhanceLow, params.m_ProbeShadowEnhanceLow);
    archive.exchange("probeShadow_EnhanceHigh", &params.m_ProbeShadowEnhanceHigh, params.m_ProbeShadowEnhanceHigh);
    archive.exchange("dynamicShadowMulBakeShadowRatio", &params.m_DynamicShadowMulBakeShadowRatio, params.m_DynamicShadowMulBakeShadowRatio);
    archive.exchange("shadowCorrect_BrightScale", &params.m_ShadowCorrectBrightScale, params.m_ShadowCorrectBrightScale);
    archive.exchange("shadowCorrect_BrightBegin", &params.m_ShadowCorrectBrightBegin, params.m_ShadowCorrectBrightBegin);
    archive.exchange("highLuminance_Intensity", &params.m_HighLuminanceIntensity, params.m_HighLuminanceIntensity);
    archive.exchange("highLuminance_BufferLevel", &params.m_HighLuminanceBufferLevel, params.m_HighLuminanceBufferLevel);
    archive.exchange("sunShadowDarkness", &params.m_SunShadowDarkness, params.m_SunShadowDarkness);
    archive.exchange("sunShadowEnable", &params.m_SunShadowEnable, params.m_SunShadowEnable);
    archive.exchange("globalExposureBias", &params.m_GlobalExposureBias, params.m_GlobalExposureBias);
    archive.exchange("distortionAmplitude", &params.m_DistortionAmplitude, params.m_DistortionAmplitude);
    archive.exchange("aoMixAlbedo", &params.m_AoMixAlbedo, params.m_AoMixAlbedo);
    if (archive.m_IsReading) {
        params.m_ExpFogVisible = false;
    }
    if (archive.m_IsReading || params.m_ExpFogVisible) {
        archive.exchange("expFog_distFogStart", &params.m_ExpFogDistFogStart, params.m_ExpFogDistFogStart);
        archive.exchange("expFog_distFogEnd", &params.m_ExpFogDistFogEnd, params.m_ExpFogDistFogEnd);
        archive.exchange("expFog_distFogExp1", &params.m_ExpFogDistFogExp1, params.m_ExpFogDistFogExp1);
        archive.exchange("expFog_heightFogStart", &params.m_ExpFogHeightFogStart, params.m_ExpFogHeightFogStart);
        archive.exchange("expFog_heightFogEnd", &params.m_ExpFogHeightFogEnd, params.m_ExpFogHeightFogEnd);
        archive.exchange("expFog_heightFogExp1", &params.m_ExpFogHeightFogExp1, params.m_ExpFogHeightFogExp1);
        archive.exchange("expFog_intensity", &params.m_ExpFogIntensity, params.m_ExpFogIntensity);
        archive.exchange("expFog_color", &params.m_ExpFogColor, params.m_ExpFogColor);
        archive.exchange("expFog_visible", &params.m_ExpFogVisible, params.m_ExpFogVisible);
    }
    archive.exchange("bakeSunIntensityMultiplier", &params.m_BakeSunIntensityMultiplier, params.m_BakeSunIntensityMultiplier);
    archive.exchange("globalLightColor", &params.m_GlobalLightColor, params.m_GlobalLightColor);
    archive.exchange("globalLightAmbient", &params.m_GlobalLightAmbient, params.m_GlobalLightAmbient);
    archive.exchange("globalLightSpecAmbient", &params.m_GlobalLightSpecAmbient, params.m_GlobalLightSpecAmbient);
    archive.exchange("globalLightDiffIblIntensity", &params.m_GlobalLightDiffIblIntensity, params.m_GlobalLightDiffIblIntensity);
    archive.exchange("globalLightMetalIblIntensity", &params.m_GlobalLightMetalIblIntensity, params.m_GlobalLightMetalIblIntensity);
    archive.exchange("bloomParams", &params.m_BloomParams, params.m_BloomParams);
    archive.exchange("customBloom_Power", &params.m_CustomBloomPower, params.m_CustomBloomPower);
    archive.exchange("customBloom_Threshold", &params.m_CustomBloomThreshold, params.m_CustomBloomThreshold);
    archive.exchange("enableCustomBloom", &params.m_EnableCustomBloom, params.m_EnableCustomBloom);
    archive.exchange("param3f", &params.m_Param3f, params.m_Param3f);
    archive.exchange("param4f", &params.m_Param4f, params.m_Param4f);
    archive.exchange("specIblExposure", &params.m_SpecIblExposure, params.m_SpecIblExposure);
    archive.exchange("diffIblExposure", &params.m_DiffIblExposure, params.m_DiffIblExposure);
    archive.exchange("metalIblExposure", &params.m_MetalIblExposure, params.m_MetalIblExposure);
    archive.exchange("iblRotateH", &params.m_IblRotateH, params.m_IblRotateH);
    archive.exchange("iblRotateV", &params.m_IblRotateV, params.m_IblRotateV);
    archive.exchange("iblRotateH_metal", &params.m_IblRotateHMetal, params.m_IblRotateHMetal);
    archive.exchange("iblRotateV_metal", &params.m_IblRotateVMetal, params.m_IblRotateVMetal);
    if (renderer.m_PeraCharaUseSubSetting || archive.m_IsReading) {
        archive.exchange("peraIndirectScale", &params.m_PeraIndirectScale, params.m_PeraIndirectScale);
        archive.exchange("peraCharaProbeShadowIntensity", &params.m_PeraCharaProbeShadowIntensity, params.m_PeraCharaProbeShadowIntensity);
        archive.exchange("peraEmission", &params.m_PeraEmission, params.m_PeraEmission);
        archive.exchange("peraIsHalfLambert", &params.m_PeraIsHalfLambert, params.m_PeraIsHalfLambert);
        archive.exchange("peraLightingRatio", &params.m_PeraLightingRatio, params.m_PeraLightingRatio);
        archive.exchange("peraCharaDirectScale", &params.m_PeraCharaDirectScale, params.m_PeraCharaDirectScale);
    }
    if (archive.m_IsReading | renderer.m_ItemUseSubSetting) {
        archive.exchange("item_nonMetalBeautyLightingRatio", &params.m_ItemNonMetalBeautyLightingRatio, params.m_ItemNonMetalBeautyLightingRatio);
        archive.exchange("item_nonMetalExposureOnUnlit", &params.m_ItemNonMetalExposureOnUnlit, params.m_ItemNonMetalExposureOnUnlit);
        archive.exchange("item_metalIBLToGray", &params.m_ItemMetalIBLToGray, params.m_ItemMetalIBLToGray);
        archive.exchange("item_metalIBLIntensity", &params.m_ItemMetalIBLIntensity, params.m_ItemMetalIBLIntensity);
        archive.exchange("item_coatIBLToGray", &params.m_ItemCoatIBLToGray, params.m_ItemCoatIBLToGray);
        archive.exchange("item_coatIBLIntensity", &params.m_ItemCoatIBLIntensity, params.m_ItemCoatIBLIntensity);
        archive.exchange("item_starstoneIBLIntensity", &params.m_ItemStarstoneIBLIntensity, params.m_ItemStarstoneIBLIntensity);
        archive.exchange("item_reduceSceneEV", &params.m_ItemReduceSceneEV, params.m_ItemReduceSceneEV);
    }
    archive.pushItemPrefix("tonemap");
    archive.exchange("maxBrightness", &params.m_TonemapMaxBrightness, params.m_TonemapMaxBrightness);
    archive.exchange("contrast", &params.m_TonemapContrast, params.m_TonemapContrast);
    archive.exchange("linearSectionStart", &params.m_TonemapLinearSectionStart, params.m_TonemapLinearSectionStart);
    archive.exchange("linearSectionLength", &params.m_TonemapLinearSectionLength, params.m_TonemapLinearSectionLength);
    archive.exchange("blackTightness", &params.m_TonemapBlackTightness, params.m_TonemapBlackTightness);
    archive.exchange("blackPedestal", &params.m_TonemapBlackPedestal, params.m_TonemapBlackPedestal);
    archive.exchange("exponent", &params.m_TonemapExponent, params.m_TonemapExponent);
    if (PopLastPrefix(archive)) {
        archive.pushItemPrefix("ar");
    }
    archive.exchange("enable", &params.m_ArEnable, params.m_ArEnable);
    archive.exchange("enableSsrImageShading", &params.m_ArEnableSsrImageShading, params.m_ArEnableSsrImageShading);
    {
        std::string key = "category_";
        key += "player";
        archive.exchange(key.c_str(), &params.m_ArCategoryPlayer, params.m_ArCategoryPlayer);
    }
    {
        std::string key = "category_";
        key += "npc";
        archive.exchange(key.c_str(), &params.m_ArCategoryNpc, params.m_ArCategoryNpc);
    }
    {
        std::string key = "category_";
        key += "item";
        archive.exchange(key.c_str(), &params.m_ArCategoryItem, params.m_ArCategoryItem);
    }
    {
        std::string key = "category_";
        key += "other";
        archive.exchange(key.c_str(), &params.m_ArCategoryOther, params.m_ArCategoryOther);
    }
    archive.popPrefix();
    archive.exchange("ssr_colorRange", &params.m_SsrColorRange, params.m_SsrColorRange);
    archive.exchange("ssr_maxTickness", &params.m_SsrMaxTickness, params.m_SsrMaxTickness);
    archive.exchange("ssr_maxTicknessLong", &params.m_SsrMaxTicknessLong, params.m_SsrMaxTicknessLong);
    archive.exchange("ssr_normalYThreshold", &params.m_SsrNormalYThreshold, params.m_SsrNormalYThreshold);
    archive.exchange("ssr_rayZThreshold", &params.m_SsrRayZThreshold, params.m_SsrRayZThreshold);
    archive.exchange("ssr_rayMaxLength", &params.m_SsrRayMaxLength, params.m_SsrRayMaxLength);
    archive.exchange("ssr_rayMaxLength2", &params.m_SsrRayMaxLength2, params.m_SsrRayMaxLength2);
    archive.exchange("ssr_bufferDiv", &params.m_SsrBufferDiv, params.m_SsrBufferDiv);
    archive.exchange("ssr_bufferDivY", &params.m_SsrBufferDivY, params.m_SsrBufferDivY);
    archive.exchange("ssr_skipSunSpecular", &params.m_SsrSkipSunSpecular, params.m_SsrSkipSunSpecular);
    archive.exchange("ssr_prevOtherReflection", &params.m_SsrPrevOtherReflection, params.m_SsrPrevOtherReflection);
    archive.exchange("ssr_onlyIBL", &params.m_SsrOnlyIBL, params.m_SsrOnlyIBL);
    archive.exchange("ssr_baseBlurMin", &params.m_SsrBaseBlurMin, params.m_SsrBaseBlurMin);
    archive.exchange("ssr_baseBlurMax", &params.m_SsrBaseBlurMax, params.m_SsrBaseBlurMax);
    archive.exchange("ssr_incBlurPer1cm", &params.m_SsrIncBlurPer1cm, params.m_SsrIncBlurPer1cm);
    archive.exchange("ssr_blurSizeMax", &params.m_SsrBlurSizeMax, params.m_SsrBlurSizeMax);
    archive.exchange("ssr_blurSampleCountMax", &params.m_SsrBlurSampleCountMax, params.m_SsrBlurSampleCountMax);
    archive.exchange("ssr_rayMaxLength_short", &params.m_SsrRayMaxLengthShort, params.m_SsrRayMaxLengthShort);
    archive.exchange("ssr_rayThickness_short", &params.m_SsrRayThicknessShort, params.m_SsrRayThicknessShort);
    archive.exchange("ssr_rayMaxLength_long", &params.m_SsrRayMaxLengthLong, params.m_SsrRayMaxLengthLong);
    archive.exchange("ssr_rayThickness_long", &params.m_SsrRayThicknessLong, params.m_SsrRayThicknessLong);
    archive.exchange("ssr_rayMaxLength_side", &params.m_SsrRayMaxLengthSide, params.m_SsrRayMaxLengthSide);
    archive.exchange("ssr_colorIntensity_begin", &params.m_SsrColorIntensityBegin, params.m_SsrColorIntensityBegin);
    archive.exchange("ssr_colorIntensity_end", &params.m_SsrColorIntensityEnd, params.m_SsrColorIntensityEnd);
    archive.exchange("ssr_colorIntensity_distance", &params.m_SsrColorIntensityDistance, params.m_SsrColorIntensityDistance);
    archive.exchange("ssr_colorIntensity_linearRatio", &params.m_SsrColorIntensityLinearRatio, params.m_SsrColorIntensityLinearRatio);
    archive.exchange("ssr_colorIntensity_chara_enable", &params.m_SsrColorIntensityCharaEnable, params.m_SsrColorIntensityCharaEnable);
    archive.exchange("ssr_colorIntensity_chara_begin", &params.m_SsrColorIntensityCharaBegin, params.m_SsrColorIntensityCharaBegin);
    archive.exchange("ssr_colorIntensity_chara_end", &params.m_SsrColorIntensityCharaEnd, params.m_SsrColorIntensityCharaEnd);
    archive.exchange("ssr_colorIntensity_chara_distance", &params.m_SsrColorIntensityCharaDistance, params.m_SsrColorIntensityCharaDistance);
    archive.exchange("ssr_directColorRatio", &params.m_SsrDirectColorRatio, params.m_SsrDirectColorRatio);
    archive.exchange("ssr_sideFaceBrightness", &params.m_SsrSideFaceBrightness, params.m_SsrSideFaceBrightness);
    archive.exchange("ssr_hideShortStep", &params.m_SsrHideShortStep, params.m_SsrHideShortStep);
    archive.exchange("ssr_strideNearLength", &params.m_SsrStrideNearLength, params.m_SsrStrideNearLength);
    archive.exchange("ssr_strideShort", &params.m_SsrStrideShort, params.m_SsrStrideShort);
    archive.exchange("ssr_strideLong", &params.m_SsrStrideLong, params.m_SsrStrideLong);
    archive.exchange("ssr_startStep", &params.m_SsrStartStep, params.m_SsrStartStep);
    archive.exchange("ssr_stepLoopLimit", &params.m_SsrStepLoopLimit, params.m_SsrStepLoopLimit);
    archive.exchange("ssr_lengthFade_short", &params.m_SsrLengthFadeShort, params.m_SsrLengthFadeShort);
    archive.exchange("ssr_lengthFade_long", &params.m_SsrLengthFadeLong, params.m_SsrLengthFadeLong);
    archive.exchange("ssr_screenFadeRange", &params.m_SsrScreenFadeRange, params.m_SsrScreenFadeRange);
    archive.exchange("ssr_screenEndCorrect", &params.m_SsrScreenEndCorrect, params.m_SsrScreenEndCorrect);
    archive.exchange("ssr_ar_chara_use", &params.m_SsrArCharaUse, params.m_SsrArCharaUse);
    archive.exchange("ssr_ar_chara_length", &params.m_SsrArCharaLength, params.m_SsrArCharaLength);
    archive.exchange("ssr_ar_chara_lengthHeightScale", &params.m_SsrArCharaLengthHeightScale, params.m_SsrArCharaLengthHeightScale);
    if (archive.m_IsReading || params.m_SsrIsActiveModelReflection) {
        archive.exchange("ssr_mref_rayMaxLength", &params.m_SsrMrefRayMaxLength, params.m_SsrMrefRayMaxLength);
        archive.exchange("ssr_mref_lengthFade", &params.m_SsrMrefLengthFade, params.m_SsrMrefLengthFade);
        archive.exchange("ssr_mref_baseAlpha", &params.m_SsrMrefBaseAlpha, params.m_SsrMrefBaseAlpha);
        archive.exchange("ssr_mref_shadowIntensity", &params.m_SsrMrefShadowIntensity, params.m_SsrMrefShadowIntensity);
        archive.exchange("ssr_mref_colorIntensity_begin", &params.m_SsrMrefColorIntensityBegin, params.m_SsrMrefColorIntensityBegin);
        archive.exchange("ssr_mref_colorIntensity_end", &params.m_SsrMrefColorIntensityEnd, params.m_SsrMrefColorIntensityEnd);
        archive.exchange("ssr_mref_colorIntensity_distance", &params.m_SsrMrefColorIntensityDistance, params.m_SsrMrefColorIntensityDistance);
        archive.exchange("ssr_mref_colorIntensity_chara", &params.m_SsrMrefColorIntensityChara, params.m_SsrMrefColorIntensityChara);
        archive.exchange("ssr_onlyImage_mipOfs", &params.m_SsrOnlyImageMipOfs, params.m_SsrOnlyImageMipOfs);
        archive.exchange("ssr_onlyImage_mipScale", &params.m_SsrOnlyImageMipScale, params.m_SsrOnlyImageMipScale);
        archive.exchange("ssr_onlyImage_chara_mipOfs", &params.m_SsrOnlyImageCharaMipOfs, params.m_SsrOnlyImageCharaMipOfs);
        archive.exchange("ssr_onlyImage_chara_mipScale", &params.m_SsrOnlyImageCharaMipScale, params.m_SsrOnlyImageCharaMipScale);
        archive.exchange("ssr_onlyImage_chara_mipUse", &params.m_SsrOnlyImageCharaMipUse, params.m_SsrOnlyImageCharaMipUse);
        archive.exchange("ssr_mref_ambient", &params.m_SsrMrefAmbient, params.m_SsrMrefAmbient);
        archive.exchange("ssr_faceTarget_eye", &params.m_SsrFaceTargetEye, params.m_SsrFaceTargetEye);
        archive.exchange("ssr_faceTarget_at", &params.m_SsrFaceTargetAt, params.m_SsrFaceTargetAt);
        archive.exchange("ssr_faceTarget_renderSize", &params.m_SsrFaceTargetRenderSize, params.m_SsrFaceTargetRenderSize);
    }
    archive.exchange("ssr_rmap_intensity", &params.m_SsrRmapIntensity, params.m_SsrRmapIntensity);
    archive.exchange("ssr_rmap_intensity_v", &params.m_SsrRmapIntensityV, params.m_SsrRmapIntensityV);
    archive.exchange("ssr_rmap_useDetailTex", &params.m_SsrRmapUseDetailTex, params.m_SsrRmapUseDetailTex);
    archive.exchange("ssr_rmap_bakeShadowIntensity", &params.m_SsrRmapBakeShadowIntensity, params.m_SsrRmapBakeShadowIntensity);
    archive.exchange("ssr_rmap_dynamicShadowIntensity", &params.m_SsrRmapDynamicShadowIntensity, params.m_SsrRmapDynamicShadowIntensity);
    archive.exchange("ssr_isActiveModelReflection", &params.m_SsrIsActiveModelReflection, params.m_SsrIsActiveModelReflection);
    archive.exchange("ssr_isActiveModelReflectionFaceTarget", &params.m_SsrIsActiveModelReflectionFaceTarget, params.m_SsrIsActiveModelReflectionFaceTarget);
    archive.exchange("ssr_isActiveModelReflectionRealTarget", &params.m_SsrIsActiveModelReflectionRealTarget, params.m_SsrIsActiveModelReflectionRealTarget);
    archive.exchange("peraShadow_usePeraShadowDarkness", &params.m_PeraShadowUsePeraShadowDarkness, params.m_PeraShadowUsePeraShadowDarkness);
    archive.exchange("peraShadow_shadowDarkness", &params.m_PeraShadowShadowDarkness, params.m_PeraShadowShadowDarkness);
    archive.exchange("peraShadow_enableDarknessFade", &params.m_PeraShadowEnableDarknessFade, params.m_PeraShadowEnableDarknessFade);
    archive.exchange("peraShadow_darknessFadeMin", &params.m_PeraShadowDarknessFadeMin, params.m_PeraShadowDarknessFadeMin);
    archive.exchange("peraShadow_darknessFadeMax", &params.m_PeraShadowDarknessFadeMax, params.m_PeraShadowDarknessFadeMax);
    archive.exchange("peraShadow_enableBlurFade", &params.m_PeraShadowEnableBlurFade, params.m_PeraShadowEnableBlurFade);
    archive.exchange("peraShadow_blurFadeMin", &params.m_PeraShadowBlurFadeMin, params.m_PeraShadowBlurFadeMin);
    archive.exchange("peraShadow_blurFadeMax", &params.m_PeraShadowBlurFadeMax, params.m_PeraShadowBlurFadeMax);
    archive.exchange("peraShadow_usePeraShadowLightDir", &params.m_PeraShadowUsePeraShadowLightDir, params.m_PeraShadowUsePeraShadowLightDir);
    archive.exchange("peraShadow_azimuth", &params.m_PeraShadowAzimuth, params.m_PeraShadowAzimuth);
    archive.exchange("peraShadow_altitude", &params.m_PeraShadowAltitude, params.m_PeraShadowAltitude);
    archive.exchange("peraShadow_useOffsetLightDir", &params.m_PeraShadowUseOffsetLightDir, params.m_PeraShadowUseOffsetLightDir);
    archive.exchange("peraShadow_thresholdAngleDeg", &params.m_PeraShadowThresholdAngleDeg, params.m_PeraShadowThresholdAngleDeg);
    archive.exchange("peraShadow_blurSamplingCount", &params.m_PeraShadowBlurSamplingCount, params.m_PeraShadowBlurSamplingCount);
    archive.exchange("peraShadow_blurIntensity", &params.m_PeraShadowBlurIntensity, params.m_PeraShadowBlurIntensity);
    archive.exchange("peraShadow_blurBias", &params.m_PeraShadowBlurBias, params.m_PeraShadowBlurBias);
    archive.exchange("useHighLevelShadowTexForNPC", &params.m_UseHighLevelShadowTexForNPC, params.m_UseHighLevelShadowTexForNPC);
    ExchangeString(archive, "subProbe", params.m_SubProbe);
    ExchangeString(archive, "place", params.m_Place);
    ExchangeString(archive, "iblName_spec", params.m_IblNameSpec);
    ExchangeString(archive, "iblName_diff", params.m_IblNameDiff);
    ExchangeString(archive, "iblName_metal", params.m_IblNameMetal);
}

}  // namespace

/**
 * Adds `obj` to the objects the renderer draws, as `name`, at draw priority `priority`. The renderer destroys
 * the object when the entry goes.
 */
void Renderer::_addImpl(RenderObj* obj, const char* name, s32 priority) {
    Entry entry(name, priority, obj, [](RenderObj* obj) {
        if (obj->destroy()) {
            delete obj;
        }
    });
    nn::util::Strlcpy(obj->m_Name, name, sizeof(obj->m_Name));
    m_Entries.push_back(std::move(entry));
    std::stable_sort(m_Entries.begin(), m_Entries.end(), MakeCompare([](const Entry& a, const Entry& b) {
                         return a.m_Priority < b.m_Priority;
                     }));
}

/** The render object called `name`, or null. */
RenderObj* Renderer::findObj(const char* name) {
    std::vector<Entry>::iterator it = m_Entries.begin();
    std::vector<Entry>::iterator end = m_Entries.end();
    for (; it != end; ++it) {
        if (strcmp(it->m_Name, name) == 0) {
            break;
        }
    }
    if (it == end) {
        return nullptr;
    }
    return it->m_Obj.get();
}

/** Moves the render object called `name` to `priority`. */
void Renderer::setDrawPriority(const char* name, s32 priority) {
    std::vector<Entry>::iterator it = m_Entries.begin();
    std::vector<Entry>::iterator end = m_Entries.end();
    for (; it != end; ++it) {
        if (strcmp(it->m_Name, name) == 0) {
            break;
        }
    }
    if (it == end) {
        return;
    }
    it->m_Priority = priority;
    std::stable_sort(m_Entries.begin(), m_Entries.end(), MakeCompare([](const Entry& a, const Entry& b) {
                         return a.m_Priority < b.m_Priority;
                     }));
}

/** Removes the render object called `name`. */
void Renderer::remove(const char* name) {
    m_Entries.erase(std::remove_if(m_Entries.begin(), m_Entries.end(),
                                   [name](const Entry& entry) { return strcmp(entry.m_Name, name) == 0; }),
                    m_Entries.end());
}

/**
 * Loads the light probes of the place of `params`; for the "default" category without a place, the default
 * ones.
 */
void Renderer::applyLightProbe(const RenderParamsEntry& params) {
    const char* name;
    if (params.m_Place[0] != '\0') {
        name = params.m_Place;
    } else {
        // FAKE: FAKE_VALUE has no effect; it keeps the call of strcmp.
        const char* category = params.m_Category;
        FAKE_VALUE(category);
        if (strcmp(category, "default") == 0) {
            name = m_DefaultLightProbeName.c_str();
        } else {
            return;
        }
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        LoadGridLightProbe(*probes, true, name);
    }
    m_LightProbeName.assign(name);
}

/** Gives the "Environment" object the cube maps `params` names. */
void Renderer::applyIblTextures(const RenderParams& params) {
    EnvObj* env = find<EnvObj>("Environment");
    if (env == nullptr) {
        return;
    }
    if (params.m_IblNameSpec[0] != '\0') {
        env->loadCubeMap(params.m_IblNameSpec, EnvObj::IBL_SPECULAR);
    }
    if (params.m_IblNameDiff[0] != '\0') {
        env->loadCubeMap(params.m_IblNameDiff, EnvObj::IBL_DIFFUSE);
    }
    if (params.m_IblNameMetal[0] != '\0') {
        env->loadCubeMap(params.m_IblNameMetal, EnvObj::IBL_METAL);
    }
}

/** Passes `event` with `arg` to every render object. */
void Renderer::sendEvent(s32 event, const void* arg) {
    bool sendToTarget = false;
    switch (event) {
    case EVENT_RESET_SCRIPT_SETTINGS:
        m_LightCastShadowMode = LIGHT_CAST_SHADOW_PLAYER;
        break;
    case EVENT_LIGHT_PROBES_LOADED: {
        // The baked sun of the probes just loaded becomes the "Bake Sun Info" light.
        f32 azimuth = 0.0f;
        f32 altitude = 0.0f;
        f32 red = 0.0f;
        f32 green = 0.0f;
        f32 blue = 0.0f;
        {
            std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
            probes->getBakeSun(azimuth, altitude, red, green, blue);
        }
        m_BakeSunLight.m_Handle.setDirection(azimuth, altitude);
        nn::util::Vector3fType color;
        color._v = nn::util::neon::VectorSetLanes(red, green, blue);
        m_BakeSunLight.m_Handle.setColor(color);
        sendToTarget = true;
        break;
    }
    case EVENT_TO_TARGET:
        sendToTarget = true;
        break;
    case EVENT_STARTUP:
        startup();
        sendToTarget = true;
        break;
    case EVENT_BEGIN_FILTERS:
        m_FirstDrawPriority = m_StartDrawPriority;
        break;
    case EVENT_END_FILTERS:
        m_FirstDrawPriority = 0;
        break;
    }
    if (sendToTarget) {
        m_EventTarget->onEvent(event, arg);
    }
    for (Entry& entry : m_Entries) {
        entry.m_Obj->onEvent(event, arg);
    }
}

/** A new light group called `name`, which the renderer keeps until destroyLightGroup. */
std::shared_ptr<LightGroup> Renderer::createLightGroup(const char* name) {
    std::shared_ptr<LightGroup> group = std::make_shared<LightGroup>(name);
    m_LightGroups.emplace_back(group);
    return group;
}

/** Takes a light group off the renderer. */
void Renderer::destroyLightGroup(const std::shared_ptr<LightGroup>& group) {
    struct IsGroup {
        const std::shared_ptr<LightGroup>& group;
        bool operator()(const std::shared_ptr<LightGroup>& g) const { return group == g; }
    };
    m_LightGroups.erase(std::remove_if(m_LightGroups.begin(), m_LightGroups.end(), IsGroup{group}),
                        m_LightGroups.end());
}

/** Whether `sphere` is in the view of `pass`; for the cull sphere's pass, whether the two spheres touch. */
bool Renderer::isVisible(u64 pass, const nn::g3d::Sphere& sphere) const {
    if (pass == PASS_CULL_SPHERE) {
        f32 radius = sphere.radius + m_CullSphere.radius;
        float32x4_t offset = vsubq_f32(sphere.center._v, m_CullSphere.center._v);
        return nn::util::neon::VectorLengthSquared(offset) < radius * radius;
    }
    return m_Views[pass].TestIntersection(sphere);
}

/** Whether `aabb` is in the view of `pass`; for the cull sphere's pass, whether `sphere` touches that one. */
bool Renderer::isVisible(u64 pass, const nn::g3d::Aabb& aabb, const nn::g3d::Sphere& sphere) const {
    if (pass == PASS_CULL_SPHERE) {
        f32 radius = sphere.radius + m_CullSphere.radius;
        float32x4_t offset = vsubq_f32(sphere.center._v, m_CullSphere.center._v);
        return nn::util::neon::VectorLengthSquared(offset) < radius * radius;
    }
    return m_Views[pass].TestIntersection(aabb);
}

/** Forgets what the calling draw thread bound last, so that the next element drawn binds everything again. */
void Renderer::clearDrawCache() {
    m_DrawCaches[m_Manager->getDrawThreadIndex()] = {};
}

/** Binds the uniform block of `material` unless the draw thread bound it last. */
void Renderer::bindMaterialBlock(CommandBuffer& buffer, const nn::g3d::MaterialObj& material, s32 bufferIndex) {
    bool valid = material.IsBlockBufferValid();
    const nn::gfx::Buffer* block =
        material.GetMaterialBlockArray() != nullptr ? material.GetMaterialBlock(bufferIndex) : nullptr;
    if (!valid) {
        block = nullptr;
    }
    size_t thread = m_Manager->getDrawThreadIndex();
    if (m_UsesDrawCache[thread]) {
        if (block == nullptr || m_DrawCaches[thread].m_Bound[2] == block) {
            return;
        }
        m_DrawCaches[thread].m_Bound[2] = block;
    }
    if (material.IsBlockBufferValid()) {
        size_t size = material.GetMaterialBlockSize();
        s32 current = buffer.m_Current;
        // FAKE: FAKE_BARRIER has no effect on what the code does; it settles the order the values are handled
        // in.
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        nn::gfx::GpuAddress address;
        block->GetGpuAddress(&address);
        nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
        commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, size);
        commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, size);
    }
}

/**
 * Binds `block`, a model instance set's own copy of the uniform block of `material`, as the material block of
 * the vertex and pixel stages.
 */
void Renderer::bindMaterialBlock(CommandBuffer& buffer, const nn::g3d::MaterialObj& material, const UniformBuffer& block) {
    s32 current = buffer.m_Current;
    const UniformBuffer::Slot& written = block.m_Buffers[block.m_Current];
    size_t size = material.GetMaterialBlockSize();
    nn::gfx::GpuAddress address;
    written.m_Buffer.GetGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, size);
    commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, size);
}

/** Reads the flags of `id` (OPTIMIZATION_*) from the "optimization" settings. */
void Renderer::loadOptimization(const std::string& id) {
    m_OptimizationId = id;
    if (m_OptimizationId.empty()) {
        return;
    }
    const bool isLong = (reinterpret_cast<const u8&>(m_OptimizationId) & 1) != 0;
    struct Scope {
        s32 kind;
        ParamArchive archive;
        fs::ArchiveProperties::Property* property;
        union {
            std::string name;
        };
        Scope() {}
        ~Scope() {}
    } scope;
    scope.archive.m_Property = nullptr;
    scope.archive.m_Table = nullptr;
    scope.archive.m_IsReading = false;
    m_OptimizationFlags = m_OptimizationFlags >> 32 << 32;
    const char* longPtr = nullptr;
    memcpy(&longPtr, reinterpret_cast<const u8*>(&m_OptimizationId) + 16, sizeof(longPtr));
    scope.kind = scene::StartupData::KIND_OTHER;
    scope.property = nullptr;
    new (&scope.name) std::string();
    ParamArchive& archive = scope.archive;
    [&] {
        scene::StartupData::PropertyRef optimization =
            scene::g_StartupData->getProperty(scope.kind, "optimization", 12, true);
        scope.property = optimization.m_Property;
        scope.name = optimization.m_Name;
        if (optimization.m_Property != nullptr) {
            archive.m_Property = optimization.m_Property;
            archive.m_Table = nullptr;
            archive.m_IsReading = true;
        }
    }();
    m_OptimizationFlags = m_OptimizationFlags >> 32 << 32;
    if (scope.property != nullptr) {
        u32 flags = 0;
        const char* key = isLong ? longPtr : reinterpret_cast<const char*>(&m_OptimizationId) + 1;
        archive.exchange(key, &flags, 0);
        m_OptimizationFlags = flags;
    }
    scope.name.~basic_string();
}

void UnloadProbes(GridLightProbe* probes);

/**
 * Forgets the light probes, the render parameters and their files, and puts the characters' and items'
 * settings back to their defaults.
 */
void Renderer::startup() {
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        UnloadProbes(probes.get());
    }
    for (s32 i = 0; i < 2; i++) {
        auto& files = m_ParamsFiles[i];
        for (fs::File* file : files) {
            file->m_Manager->release(file);
        }
        files.clear();
    }
    m_ManualSunEnable = true;
    reserved_24a[0] = false;
    reserved_24a[1] = false;
    reserved_24a[2] = false;
    m_SavedEnvParams.reset();
    m_OptimizationId.clear();
    m_SavedOptimizationId.clear();
    m_ParamsFileIndex = 0;
    m_HasRenderParams = false;
    resetCharaSettings();
    m_PeraCharaEnableAddColorParam = false;
    resetItemSettings();
}

/** Drops what the last parameters loaded and loads `id` again; whether it loaded. */
bool Renderer::reloadRenderParams(const std::string& id, bool apply, bool resetEnv) {
    for (fs::File* file : m_ParamsFiles[m_ParamsFileIndex]) {
        file->m_Manager->release(file);
    }
    m_ParamsFiles[m_ParamsFileIndex].clear();
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->reset(0);
    }
    if (resetEnv) {
        resetCharaSettings();
        resetItemSettings();
    }
    return m_HasRenderParams = loadRenderParams(id, apply, false);
}

/** Sets the state of the sub settings of `place`. */
void Renderer::setSubSettingPlaceState(std::string place, s32 state) {
    if (m_SubSettingPlaceStates.find(place) != m_SubSettingPlaceStates.end()) {
        m_SubSettingPlaceStates[place] = state;
    } else {
        m_SubSettingPlaceStates.emplace(place, state);
    }
}

/**
 * Looks the settings `id` up in the start-up data and connects the archive of `scope` to them: to read them
 * with `immediate`, else to write them.
 */
template <typename Scope>
static inline void FindProperty(Scope& scope, const char* id, size_t length, bool immediate) {
    std::string& name = scope.name;
    scene::StartupData::PropertyRef ref = scene::g_StartupData->getProperty(scope.kind, id, length, immediate);
    scope.property = ref.m_Property;
    name = ref.m_Name;
    if (ref.m_Property != nullptr) {
        scope.archive.m_Property = ref.m_Property;
        scope.archive.m_Table = nullptr;
        scope.archive.m_IsReading = immediate;
    }
}

/**
 * Switches to the characters' render parameters `id`. With `reset` the defaults come first. False when
 * `tryOther` is set and the archive has no such parameters.
 */
bool Renderer::changeCharaParams(const char* id, size_t length, bool reset, bool tryOther) {
    if (tryOther && !scene::g_StartupData->hasProperty(scene::StartupData::KIND_CHARA, id, length)) {
        return false;
    }
    // The set named after the room (chara.data: "P_<id>", else "Default"). With `reset` the defaults
    // come first and the set is read; otherwise (the script natives) the current values are written
    // into it.
    if (reset) {
        resetCharaSettings();
    }
    struct {
        s32 kind = scene::StartupData::KIND_CHARA;
        ParamArchive archive = {nullptr, nullptr, false};
        fs::ArchiveProperties::Property* property = nullptr;
        std::string name;
    } scope;
    ParamArchive& archive = scope.archive;
    FindProperty(scope, id, length, reset);
    if (scope.property != nullptr) {
        // useSubSetting: the room's sub render parameters (peraIndirectScale, ...) override the values below.
        archive.exchange("peraCharaUseSubSetting", &m_PeraCharaUseSubSetting, m_PeraCharaUseSubSetting);
        archive.exchange("peraCharaIndirectIntensity", &m_PeraCharaIndirectIntensity, m_PeraCharaIndirectIntensity);
        archive.exchange("peraCharaProbeShadowIntensity", &m_PeraCharaProbeShadowIntensity,
                         m_PeraCharaProbeShadowIntensity);
        archive.exchange("peraCharaEmission", &m_PeraCharaEmission, m_PeraCharaEmission);
        archive.exchange("peraCharaShadingType", &m_PeraCharaShadingType, m_PeraCharaShadingType);
        archive.exchange("peraCharaLightingRatio", &m_PeraCharaLightingRatio, m_PeraCharaLightingRatio);
        archive.exchange("peraCharaAddColorParam", &m_PeraCharaAddColorParam, m_PeraCharaAddColorParam);
        archive.exchange("peraCharaEnableAddColorParam", &m_PeraCharaEnableAddColorParam,
                         m_PeraCharaEnableAddColorParam);
        archive.exchange("peraCharaDirectIntensity", &m_PeraCharaDirectIntensity, m_PeraCharaDirectIntensity);
        m_CharaParamsId = scope.name;
    }
    // While the room is on its "default" category the new values are applied at once (the sub
    // parameters that override them are blended in by the renderer's update).
    if (reset && m_SubParamsFrom != nullptr && strcmp(m_SubParamsFrom->m_Category, "default") == 0) {
        m_CurrentParams->m_IsLoaded = false;
        applyRenderParams(*m_CurrentParams, true, true);
    }
    m_PeraCharaSubSettingApplied = m_PeraCharaUseSubSetting;
    return true;
}

/**
 * Takes the item settings `id` from the start-up data. With `reset` the defaults come first; with `tryOther`
 * nothing happens when there is no such set.
 */
bool Renderer::changeItemParams(const char* id, size_t length, bool reset, bool other, bool tryOther) {
    if (tryOther && !scene::g_StartupData->hasProperty(scene::StartupData::KIND_ITEM, id, length)) {
        return false;
    }
    if (reset) {
        // FAKE: resetItemSettings without the applied flag, which is set again below.
        bool applied = m_ItemSubSettingApplied;
        resetItemSettings();
        m_ItemSubSettingApplied = applied;
        m_ItemParamsId.clear();
    }
    // FAKE: a type of its own, whose constructor empties the archive before the other members of the scope.
    struct EmptyArchive : ParamArchive {
        EmptyArchive() {
            m_Property = nullptr;
            m_Table = nullptr;
            m_IsReading = false;
        }
    };
    struct {
        s32 kind = scene::StartupData::KIND_ITEM;
        EmptyArchive archive;
        fs::ArchiveProperties::Property* property = nullptr;
        std::string name;
    } scope{};
    ParamArchive& archive = scope.archive;
    FindProperty(scope, id, length, reset);
    if (scope.property != nullptr) {
        archive.pushPrefix("0");
        // FAKE: m_ItemUseSubSetting, reached from the address of an earlier member.
        bool& useSubSettingRef = reinterpret_cast<bool*>(&m_ItemNonMetalBeautyLightingRatio)[0x41];
        bool useSubSetting = useSubSettingRef;
        if (other) {
            useSubSetting = false;
        }
        archive.exchange("nonMetalBeautyLightingRatio", &m_ItemNonMetalBeautyLightingRatio,
                         m_ItemNonMetalBeautyLightingRatio);
        archive.exchange("nonMetalExposureOnUnlit", &m_ItemNonMetalExposureOnUnlit, m_ItemNonMetalExposureOnUnlit);
        archive.exchange("metalIBLToGray", &m_ItemMetalIBLToGray, m_ItemMetalIBLToGray);
        archive.exchange("metalIBLIntensity", &m_ItemMetalIBLIntensity, m_ItemMetalIBLIntensity);
        archive.exchange("coatIBLToGray", &m_ItemCoatIBLToGray, m_ItemCoatIBLToGray);
        archive.exchange("coatIBLIntensity", &m_ItemCoatIBLIntensity, m_ItemCoatIBLIntensity);
        archive.exchange("starstoneIBLIntensity", &m_ItemStarstoneIBLIntensity, m_ItemStarstoneIBLIntensity);
        archive.exchange("reduceSceneEV", &m_ItemReduceSceneEV, m_ItemReduceSceneEV);
        archive.exchange("useSubSetting", &useSubSetting, useSubSetting);
        if (other) {
            useSubSettingRef = false;
        } else {
            useSubSettingRef = useSubSetting;
        }
        // FAKE: ParamArchive::popPrefix written out, with a plain read of m_Property.
        {
            fs::ArchiveProperties::Property* property = archive.m_Property;
            if (property != nullptr) {
                std::string& prefix = property->m_Prefix;
                size_t pos = prefix.find_last_of("/", prefix.size() - 2);
                if (pos != std::string::npos) {
                    prefix.erase(pos + 1);
                }
            } else if (ParamTable* table = archive.loadTable()) {
                std::string& prefix = table->m_Prefix;
                size_t pos = prefix.find_last_of("/", prefix.size() - 2);
                if (pos != std::string::npos) {
                    prefix.erase(pos + 1);
                }
            }
        }
        m_ItemParamsId = scope.name;
    }
    m_ItemSubSettingApplied = m_ItemUseSubSetting;
    if (reset && m_SubParamsFrom != nullptr && strcmp(m_SubParamsFrom->m_Category, "default") == 0) {
        m_CurrentParams->m_IsLoaded = false;
        applyRenderParams(*m_CurrentParams, true, true);
    }
    return true;
}

/**
 * The render parameters of `category`, or the current ones (Renderer::findParams with a copy of the name).
 */
static inline const RenderParamsEntry* FindParams(const Renderer* renderer, const std::string& category) {
    std::vector<RenderParamsEntry>::const_iterator it =
        std::find_if(renderer->m_Params.begin(), renderer->m_Params.end(), [category](const RenderParamsEntry& entry) {
            return strcmp(entry.m_Category, category.c_str()) == 0;
        });
    return it != renderer->m_Params.end() ? &*it : renderer->m_CurrentParams.get();
}

/** Blends towards the sub render parameters `id` over `sec` seconds. False without render parameters. */
bool Renderer::changeSubRenderParams(std::string id, f32 sec, s32 mode, s32 ease) {
    bool loaded = m_HasRenderParams;
    if (!loaded) {
        return false;
    }
    const RenderParamsEntry* next = FindParams(this, id);
    m_SubBlendFrame = 0;
    m_SubBlendEase = ease;
    const RenderParamsEntry* previous = m_SubParamsTo;
    m_SubBlendFlags[0] = false;
    m_SubBlendFlags[1] = false;
    m_SubParamsTo = next;
    m_SubParamsFrom = previous;
    m_SubBlendFrames = sec * 60.0f;
    if (static_cast<s32>(sec * 60.0f) == 0) {
        m_SubParamsFrom = next;
        applyRenderParams(*next, false, false);
        if ((mode & 1) == 0) {
            applyLightProbe(*m_SubParamsTo);
        }
        applyIblTextures(*m_SubParamsTo);
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->selectSubProbe(m_SubParamsTo->m_SubProbe);
    }
    // The baked sun's colour of the probes in use (black without probes).
    f32 red = 0.0f;
    f32 green = 0.0f;
    f32 blue = 0.0f;
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->getSunColor(red, green, blue);
    }
    nn::util::Vector3fType color;
    color._v = nn::util::neon::VectorSetLanes(red, green, blue);
    m_BakeSunLight.m_Handle.setColor(color);
    m_SubBlendState = 0;
    return loaded;
}

/** The name of the sub render parameters in use, "Undefined" before any. */
std::string Renderer::getSubRenderParamsName() const {
    const RenderParamsEntry* current = m_SubParamsTo;
    if (current != nullptr) {
        return current->m_Category;
    }
    return "Undefined";
}

/**
 * Mixes the sub render parameters `id` into the current ones by `rate` (0 to 1). At 1 they become the current
 * ones, unless `noFinish` is set.
 */
bool Renderer::changeSubRenderParamsDirect(const std::string& id, f32 rate, bool noFinish) {
    bool loaded = m_HasRenderParams;
    if (loaded) {
        std::vector<RenderParamsEntry>::const_iterator it =
            std::find_if(m_Params.begin(), m_Params.end(), [id](const RenderParamsEntry& entry) {
                return strcmp(entry.m_Category, id.c_str()) == 0;
            });
        const RenderParamsEntry* target = it != m_Params.end() ? &*it : m_CurrentParams.get();
        applyIblTextures(rate >= 0.5f ? *target : *m_SubParamsTo);
        const RenderParamsEntry* from = m_SubParamsTo;
        RenderParamsBlend blend;
        blend.m_From = from;
        blend.m_To = target;
        blend.m_Rate = rate;
        if (rate >= 1.0f && !noFinish) {
            m_SubParamsTo = target;
            m_SubParamsFrom = target;
        }
        applyRenderParams(*blend.calc(false), false, false);
    }
    return loaded;
}

/**
 * Blends over `sec` seconds towards the sub render parameters of `place` that its present state asks for.
 * False without render parameters.
 */
bool Renderer::changeSubRenderParamsByPlace(std::string place, f32 sec) {
    if (!m_HasRenderParams) {
        return false;
    }
    std::string key = place;
    const std::map<std::string, s32>& states = m_SubSettingPlaceStates;
    std::map<std::string, s32>::const_iterator state = states.find(key);
    s32 wanted = state != states.end() ? state->second : 0;
    s32 count = 0;
    for (size_t i = 0; m_Params.size() > i; i++) {
        if (key == m_Params[i].m_Place) {
            if (count == wanted) {
                const RenderParamsEntry* base = m_Params.data();
                if (base == nullptr) {
                    return false;
                }
                return changeSubRenderParams(std::string(base[static_cast<u32>(i)].m_Category), sec, 0, 0);
            }
            count++;
        }
    }
    return false;
}

/** Switches the light probes to `id` and the baked sun to their colour. */
void Renderer::changeGridLightProbe(const char* id, size_t length) {
    if (!m_HasRenderParams) {
        return;
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        LoadGridLightProbe(*probes, true, id);
    }
    m_LightProbeName.assign(id, length);
    if (m_SubParamsFrom != nullptr && strcmp(m_SubParamsFrom->m_Category, "default") == 0) {
        m_DefaultLightProbeName = m_LightProbeName;
    }
    // The baked sun's colour of the probes in use (black without probes).
    f32 red = 0.0f;
    f32 green = 0.0f;
    f32 blue = 0.0f;
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->getSunColor(red, green, blue);
    }
    nn::util::Vector3fType color;
    color._v = nn::util::neon::VectorSetLanes(red, green, blue);
    m_BakeSunLight.m_Handle.setColor(color);
}

/**
 * Keeps a copy of the render parameters in use, before others are loaded for a while; endOtherRenderParams
 * puts it back. One level only: what an earlier call kept is put back first.
 */
void Renderer::saveRenderParams() {
    if (!m_HasRenderParams) {
        return;
    }
    if (!m_SavedOptimizationId.empty()) {
        endOtherRenderParams();
    }
    m_ParamsFileIndex++;
    m_SavedOptimizationId = m_OptimizationId;
    m_SavedRenderParamsId = m_RenderParamsId;
    m_SavedLightProbeName = m_LightProbeName;
    m_SavedDefaultLightProbeName = m_DefaultLightProbeName;
    fs::ArchiveProperties::Property* params = new fs::ArchiveProperties::Property();
    // FAKE: the member is set again, after its constructor has stored 1.
    params->m_HashedKeys = false;
    m_SavedEnvParams.reset(params);
    exchangeEnvParams(m_SavedEnvParams.get(), false);
    m_SavedParams = m_Params;
    m_SavedSubParamsTo = m_SubParamsTo;
    m_SavedSubSettingPlaceStates = std::move(m_SubSettingPlaceStates);
    m_SubSettingPlaceStates.clear();
    *m_SavedCurrentParams = *m_CurrentParams;
    std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
    probes->m_Depth = std::min(probes->m_Depth + 1, 1);
}

/** Switches `renderer` to the sub render parameters `category` at once. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline void ChangeSubParams(Renderer* renderer, const char* category) {
    renderer->changeSubRenderParams(std::string(category), 0.0f, 1, 0);
}

/** Puts back the render parameters that saveRenderParams kept, with their light probes. */
void Renderer::endOtherRenderParams() {
    if (!m_HasRenderParams || m_SavedOptimizationId.empty()) {
        return;
    }
    if (m_SavedEnvParams == nullptr) {
        struct {
            s32 kind = scene::StartupData::KIND_RENDER_PARAMS;
            ParamArchive archive = {nullptr, nullptr, false};
            fs::ArchiveProperties::Property* property = nullptr;
            std::string name;
        } scope;
        FindProperty(scope, m_SavedOptimizationId.c_str(), m_SavedOptimizationId.size(), true);
        if (scope.property != nullptr) {
            exchangeEnvParams(scope.property, true);
        }
    }
    m_ParamsFileIndex = std::max(m_ParamsFileIndex - 1, 0);
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->pop();
    }
    loadOptimization(m_SavedOptimizationId);
    m_RenderParamsId = m_SavedRenderParamsId;
    m_LightProbeName = m_SavedLightProbeName;
    m_DefaultLightProbeName = m_SavedDefaultLightProbeName;
    *m_CurrentParams = *m_SavedCurrentParams;
    if (m_SavedOptimizationId.empty()) {
        if (m_SavedEnvParams != nullptr) {
            exchangeEnvParams(m_SavedEnvParams.get(), true);
        }
        return;
    }
    // The sub probes of the saved categories, each once.
    m_SubProbeNames.clear();
    for (RenderParamsEntry& params : m_SavedParams) {
        if (params.m_SubProbe[0] != '\0') {
            m_SubProbeNames.emplace_back(params.m_SubProbe);
        }
    }
    std::sort(m_SubProbeNames.begin(), m_SubProbeNames.end());
    std::string* last = std::unique(m_SubProbeNames.data(), m_SubProbeNames.data() + m_SubProbeNames.size());
    std::vector<std::string>::iterator first = m_SubProbeNames.begin() + (last - m_SubProbeNames.data());
    // FAKE: std::vector::erase written out; the distance is computed before the test.
    ptrdiff_t n = m_SubProbeNames.end() - first;
    FAKE_ASSUME_NONNEG(n);
    m_SubProbeNames.erase(first, m_SubProbeNames.end());
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        LoadGridLightProbe(*probes, true, m_SavedLightProbeName.c_str());
    }
    m_Params = m_SavedParams;
    if (m_SavedSubParamsTo != nullptr) {
        m_SubSettingPlaceStates = std::move(m_SavedSubSettingPlaceStates);
        ChangeSubParams(this, m_SavedSubParamsTo->m_Category);
        m_SavedSubParamsTo = nullptr;
    }
    m_SavedSubSettingPlaceStates.clear();
    if (m_SavedEnvParams != nullptr) {
        exchangeEnvParams(m_SavedEnvParams.get(), true);
    }
    {
        LightProbesLoadedArg arg;
        arg.m_Name = m_SavedOptimizationId;
        sendEvent(EVENT_LIGHT_PROBES_LOADED, &arg);
    }
    m_SavedOptimizationId.clear();
    m_SavedRenderParamsId.clear();
    m_SavedLightProbeName.clear();
    m_SavedDefaultLightProbeName.clear();
}

/**
 * Whether the render object of `entry` takes part in this frame's draw at its priority: it is not hidden and
 * its range of priorities is enabled.
 */
u8 Renderer::isDrawnAt(const Entry& entry) const {
    u8 drawn = !entry.m_Obj->isHidden();
    s32 mask = m_Manager->m_DrawMask;
    s32 priority = entry.m_Priority;
    if ((mask & Manager::DRAW_MASK_SCENES) == 0) {
        drawn = static_cast<u32>(priority - 0x20) > 0x6f && drawn;
    }
    if ((mask & Manager::DRAW_MASK_2D) == 0) {
        drawn = priority < 0xe0 ? drawn : priority > 0xef && drawn;
    }
    if (!m_EnablesPostEffects && priority >= 0x70) {
        if (priority >= 0x80) {
            if (priority >= 0x90) {
                if (priority >= 0xa0) {
                    if (priority >= 0xb0) {
                        drawn = (priority > 0xbf) & drawn;
                    }
                } else {
                    drawn = false;
                }
            }
        } else {
            drawn = false;
        }
    }
    return drawn;
}

/** Draws the render objects in the order of their priorities. */
void Renderer::draw(CommandBuffer& buffer) {
    s32 current = buffer.m_Current;
    m_HasDepthShadow = false;
    m_HasDepthShadowNonBase = false;
    m_HasSsao = false;
    m_HasSsaoCharaOnly = false;
    {
        nn::gfx::GpuAddress address;
        m_Constants.getGpuAddress(&address);
        nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
        commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Vertex, address, 0x400);
        commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Pixel, address, 0x400);
        commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Compute, address, 0x400);
    }
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    ExtraMaterials* extra = m_ExtraMaterials.get();
    {
        nn::gfx::GpuAddress materials;
        extra->m_Buffer.getGpuAddress(&materials);
        s32 index = buffer.m_Current;
        size_t size = extra->getSize();
        buffer.m_Buffers[index].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Vertex, materials, size);
    }
    {
        nn::gfx::GpuAddress materials;
        extra->m_Buffer.getGpuAddress(&materials);
        s32 index = buffer.m_Current;
        size_t size = extra->getSize();
        buffer.m_Buffers[index].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, materials, size);
    }
    {
        nn::gfx::GpuAddress materials;
        extra->m_Buffer.getGpuAddress(&materials);
        s32 index = buffer.m_Current;
        size_t size = extra->getSize();
        buffer.m_Buffers[index].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Compute, materials, size);
    }
    if (!m_IsDummyTargetCleared) {
        s32 index = buffer.m_Current;
        nn::gfx::ColorTargetView* view = &m_DummyTarget->m_Targets[0];
        buffer.m_Buffers[index].ClearColor(view, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        m_IsDummyTargetCleared = true;
    }
    nn::gfx::DescriptorSlot texture = m_DummyTextureSlot;
    nn::gfx::DescriptorSlot sampler = m_DummySamplerSlot;
    for (s32 i = 0; i < 0x20; i++) {
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Vertex, texture, sampler);
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Pixel, texture, sampler);
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Compute, texture, sampler);
    }

    u64 prepassFlags = m_OptimizationFlags;
    u64 prepassMask =
        m_Manager->m_IsDocked ? OPTIMIZATION_DEPTH_FIRST_DOCKED : OPTIMIZATION_DEPTH_FIRST_HANDHELD;
    bool parallel = (prepassMask & prepassFlags) == 0;
    bool threaded = (m_Manager->m_UpdateFlags & UPDATE_DRAWS_AS_TASKS) != 0;
    parallel = threaded && parallel;
    TaskManager* tasks = g_TaskManager;
    for (Entry& entry : m_Entries) {
        u8 drawn = isDrawnAt(entry);
        if (entry.m_Obj->m_IsShown && entry.m_Priority >= m_FirstDrawPriority && drawn) {
            entry.m_Obj->prepareDraw();
        }
    }
    if (parallel) {
        // The objects with their own command buffers record them on the worker threads.
        for (Entry& entry : m_Entries) {
            u8 drawn = isDrawnAt(entry);
            if (entry.m_Obj->m_IsShown && entry.m_Priority >= m_FirstDrawPriority && drawn &&
                entry.m_Obj->m_CommandBuffer != nullptr && !entry.m_Obj->m_NoDrawTask) {
                entry.m_Obj->makeDrawTask();
            }
        }
        tasks->kick();
    }

    bool reachedFilters = false;
    for (Entry& entry : m_Entries) {
        u8 drawn = isDrawnAt(entry);
        bool isPastFirst = entry.m_Priority >= m_FirstDrawPriority;
        bool visible = (entry.m_Obj->m_IsShown && isPastFirst) & drawn;
        // FAKE: the bool is read as a byte, which decides how it is tested.
        const u8 skipsHidden = *reinterpret_cast<const u8*>(&entry.m_Obj->m_SkipsHidden);
        if (!reachedFilters) {
            if (entry.m_Priority < 0xe8) {
                reachedFilters = false;
            } else {
                // The event target draws once, before the first filter.
                m_EventTarget->draw(buffer);
                reachedFilters = true;
            }
        }
        if ((visible | !skipsHidden) == 1) {
            RenderObj* obj = entry.m_Obj.get();
            if (!visible) {
                obj->drawHidden(buffer);
            } else if (obj->m_IsDrawn) {
                s32 index = buffer.m_Current;
                CommandBuffer* nested = obj->m_CommandBuffer;
                s32 nestedIndex = nested->m_Current;
                buffer.m_Buffers[index].CallCommandBuffer(&nested->m_Buffers[nestedIndex]);
                obj->drawPost(buffer);
                obj->m_IsDrawn = false;
                obj->m_IsDrawDone = true;
            } else {
                obj->draw(buffer);
            }
        }
    }
}

/**
 * Reads or writes the renderer's own "after_ref", "env", "event" and "etc" settings; `reset` puts the
 * defaults back first.
 */
void Renderer::exchangeEnvParams(fs::ArchiveProperties::Property* property, bool reset) {
    ParamArchive archive;
    archive.m_Property = nullptr;
    archive.m_Table = nullptr;
    archive.m_IsReading = false;
    if (property != nullptr) {
        archive.m_Property = property;
        archive.m_Table = nullptr;
        if (reset) {
            archive.m_IsReading = true;
            m_ManualSunEnable = true;
            m_DynamicShadowEnable = true;
            reserved_24a[0] = false;
            reserved_24a[1] = false;
            reserved_24a[2] = false;
            m_EnablesAfterReflection = true;
            m_AfterReflectionSsrImageShading = true;
            m_AfterReflectionCategories[AFTER_REFLECTION_PLAYER] = true;
            m_AfterReflectionCategories[AFTER_REFLECTION_NPC] = true;
            m_AfterReflectionCategories[AFTER_REFLECTION_ITEM] = false;
            m_AfterReflectionCategories[AFTER_REFLECTION_OTHER] = true;
            for (s32 i = 0; i < 4; i++) {
                m_SpecularGroupIntensity[i] = 1.0f;
            }
            m_DisablePlayerSil = false;
            m_DistributeEffectFixPreModel = false;
            for (s32 i = 0; i < 4; i++) {
                m_SpecularGroupToGray[i] = 0.0f;
            }
            m_EventShadowLightEnable = false;
            m_BakeSunIntensityMultiplier._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
            m_EventShadowLight.m_Owner->m_Azimuth = 225.0f;
            m_EventShadowLight.m_Owner->m_Altitude = 45.0f;
            m_EventShadowLight.m_Owner->m_Color._v = nn::util::neon::VectorSet(0.5f, 0.5f, 0.5f, 0.0f);
            m_EnablesDarkFlame = false;
        } else {
            archive.m_IsReading = false;
        }
    }

    // The first directory. No table has been read yet.
    if (archive.m_Property != nullptr) {
        archive.m_Property->pushPrefix("after_ref");
    } else if (ParamTable* table = archive.m_Table) {
        table->m_Prefix.append("after_ref");
        table->m_Prefix.append("/");
    }
    archive.exchange("enable", &m_EnablesAfterReflection, m_EnablesAfterReflection);
    archive.exchange("ssrImageShading", &m_AfterReflectionSsrImageShading, m_AfterReflectionSsrImageShading);
    archive.pushItemPrefix("category");
    archive.exchange("player",
                     &m_AfterReflectionCategories[AFTER_REFLECTION_PLAYER],
                     m_AfterReflectionCategories[AFTER_REFLECTION_PLAYER]);
    archive.exchange("npc",
                     &m_AfterReflectionCategories[AFTER_REFLECTION_NPC],
                     m_AfterReflectionCategories[AFTER_REFLECTION_NPC]);
    archive.exchange("item",
                     &m_AfterReflectionCategories[AFTER_REFLECTION_ITEM],
                     m_AfterReflectionCategories[AFTER_REFLECTION_ITEM]);
    archive.exchange("other",
                     &m_AfterReflectionCategories[AFTER_REFLECTION_OTHER],
                     m_AfterReflectionCategories[AFTER_REFLECTION_OTHER]);
    archive.popPrefix();
    archive.popPrefix();

    archive.pushPrefix("env");
    // The probe follow settings go through locals: a reset reads them from zero.
    s32 followFlag = reset ? 0 : static_cast<s32>(m_ProbeFollowFlags);
    s32 followChannel = reset ? 0 : m_ProbeFollowMode;
    archive.exchange("manualSunEnable", &m_ManualSunEnable, m_ManualSunEnable);
    archive.exchange("bakeSunIntensityMultiplier", &m_BakeSunIntensityMultiplier, m_BakeSunIntensityMultiplier);
    archive.exchange("specularGroupIntensity0", &m_SpecularGroupIntensity[0], m_SpecularGroupIntensity[0]);
    archive.exchange("specularGroupIntensity1", &m_SpecularGroupIntensity[1], m_SpecularGroupIntensity[1]);
    archive.exchange("specularGroupIntensity2", &m_SpecularGroupIntensity[2], m_SpecularGroupIntensity[2]);
    archive.exchange("specularGroupIntensity3", &m_SpecularGroupIntensity[3], m_SpecularGroupIntensity[3]);
    archive.exchange("specularGroupToGray0", &m_SpecularGroupToGray[0], m_SpecularGroupToGray[0]);
    archive.exchange("specularGroupToGray1", &m_SpecularGroupToGray[1], m_SpecularGroupToGray[1]);
    archive.exchange("probeBaseOffsetFollowFlag", &followFlag, followFlag);
    archive.exchange("probeFollowChannel", &followChannel, followChannel);
    archive.exchange("dynamicShadowEnable", &m_DynamicShadowEnable, m_DynamicShadowEnable);
    if (archive.m_IsReading) {
        archive.exchange("darkFrameEnable", &m_EnablesDarkFlame, m_EnablesDarkFlame);
    } else if (m_EnablesDarkFlame) {
        archive.exchange("darkFrameEnable", &m_EnablesDarkFlame, true);
    }
    if (reset) {
        m_ProbeFollowFlags = followFlag & (PROBE_FOLLOW_X | PROBE_FOLLOW_Y | PROBE_FOLLOW_Z);
        m_ProbeFollowMode = followChannel;
        m_LightProbeBaseOffset = nn::util::Vector3f::ConstantZero;
    }
    archive.popPrefix();

    for (Entry& entry : m_Entries) {
        entry.m_Obj->exchangeParams(archive);
    }

    archive.pushItemPrefix("event");
    archive.exchange("shadowLightEnable", &m_EventShadowLightEnable, m_EventShadowLightEnable);
    archive.exchange("shadowLightAzimuth", &m_EventShadowLight.m_Owner->m_Azimuth, m_EventShadowLight.m_Owner->m_Azimuth);
    archive.exchange("shadowLightAltitude", &m_EventShadowLight.m_Owner->m_Altitude,
                     m_EventShadowLight.m_Owner->m_Altitude);
    archive.exchange("shadowLightColor", &m_EventShadowLight.m_Owner->m_Color, m_EventShadowLight.m_Owner->m_Color);
    if (reset) {
        f32 azimuth = m_EventShadowLight.m_Owner->m_Azimuth;
        f32 altitude = m_EventShadowLight.m_Owner->m_Altitude;
        if (m_EventShadowLight.m_Handle.isValid()) {
            m_EventShadowLight.m_Handle.m_Light->m_Azimuth = azimuth;
            m_EventShadowLight.m_Handle.m_Light->m_Altitude = altitude;
            m_EventShadowLight.m_Handle.m_Light->m_Direction = CalcLightDirection(azimuth, altitude);
        }
    }
    archive.popPrefix();

    archive.pushPrefix("etc");
    archive.exchange("disablePlayerSil", &m_DisablePlayerSil, m_DisablePlayerSil);
    archive.exchange("distributeEffectFixPreModel", &m_DistributeEffectFixPreModel, m_DistributeEffectFixPreModel);
    archive.popPrefix();
}

/** Blends a number for RenderParamsBlend::calc. */
struct Blend {
    void operator()(f32 RenderParams::* m) const {
        m_Blend->*m = Lerp(m_Blend->m_From->*m, m_Blend->m_To->*m, m_Blend->m_Rate);
    }
    RenderParamsBlend* m_Blend;
};
/** Blends an angle in degrees the short way round. */
struct BlendAngle {
    void operator()(f32 RenderParams::* m) const {
        m_Blend->*m = LerpAngle(m_Blend->m_From->*m, m_Blend->m_To->*m, m_Blend->m_Rate);
    }
    RenderParamsBlend* m_Blend;
};
/** Blends a whole number. */
struct BlendInt {
    void operator()(s32 RenderParams::* m) const {
        m_Blend->*m = LerpInt(m_Blend->m_From->*m, m_Blend->m_To->*m, m_Blend->m_Rate);
    }
    RenderParamsBlend* m_Blend;
};
/** Blends a switch: on unless the blend is exactly 0. */
struct BlendBool {
    void operator()(bool RenderParams::* m) const {
        m_Blend->*m = LerpBool(m_Blend->m_From->*m, m_Blend->m_To->*m, m_Blend->m_Rate);
    }
    RenderParamsBlend* m_Blend;
};
/** Blends a vector or a colour. */
struct BlendVector {
    template <class T>
    void operator()(T RenderParams::* m) const {
        (m_Blend->*m)._v = VectorLerp((m_Blend->m_From->*m)._v, (m_Blend->m_To->*m)._v, m_Blend->m_Rate);
    }
    RenderParamsBlend* m_Blend;
};
/** Has no effect. */
// FAKE: stores a vector's own value back, which has no effect; the number of stores in the function decides
// how it is compiled.
struct Restore {
    template <class T>
    void operator()(T RenderParams::* m, float32x4_t v) const {
        (m_Blend->*m)._v = v;
    }
    RenderParamsBlend* m_Blend;
};

/**
 * The parameters between m_From and m_To at m_Rate. With `dipIndirect` the probes' lighting is dimmed on the
 * way. The bloom and fog flags are taken from the end.
 */
const RenderParams* RenderParamsBlend::calc(bool dipIndirect) {
    Blend blend{this};
    BlendAngle blendAngle{this};
    BlendInt blendInt{this};
    BlendBool blendBool{this};
    BlendVector blendVector{this};
    Restore restore{this};
#define BLEND_VECTOR(m)              \
    {                                \
        blendVector(m);              \
        restore(m, (this->*(m))._v); \
        restore(m, (this->*(m))._v); \
    }
    BLEND_VECTOR(&RenderParams::m_BakeSunIntensityMultiplier)
    BLEND_VECTOR(&RenderParams::m_GlobalLightColor)
    // FAKE: no effect, see Restore.
    restore(&RenderParams::m_GlobalLightColor, m_GlobalLightColor._v);
    blendAngle(&RenderParams::m_GlobalLightAzimuth);
    blend(&RenderParams::m_GlobalLightAltitude);
    BLEND_VECTOR(&RenderParams::m_GlobalLightAmbient)
    BLEND_VECTOR(&RenderParams::m_GlobalLightSpecAmbient)
    BLEND_VECTOR(&RenderParams::m_GlobalLightDiffIblIntensity)
    BLEND_VECTOR(&RenderParams::m_GlobalLightMetalIblIntensity)
    m_IndirectIntensity = dipIndirect ? DipLerp(m_From->m_IndirectIntensity, m_To->m_IndirectIntensity, m_Rate) : Lerp(m_From->m_IndirectIntensity, m_To->m_IndirectIntensity, m_Rate);
    blend(&RenderParams::m_IndirectSaturation);
    blend(&RenderParams::m_ProbeShadowIntensity);
    blendBool(&RenderParams::m_ProbeShadowIntensityAsBright);
    blend(&RenderParams::m_ProbeShadowEnhanceLow);
    blend(&RenderParams::m_ProbeShadowEnhanceHigh);
    blend(&RenderParams::m_DynamicShadowMulBakeShadowRatio);
    blend(&RenderParams::m_ShadowCorrectBrightScale);
    blend(&RenderParams::m_ShadowCorrectBrightBegin);
    blend(&RenderParams::m_HighLuminanceIntensity);
    blendInt(&RenderParams::m_HighLuminanceBufferLevel);
    blend(&RenderParams::m_SunShadowDarkness);
    blendBool(&RenderParams::m_SunShadowEnable);
    blend(&RenderParams::m_AoMixAlbedo);
    blend(&RenderParams::m_GlobalExposureBias);
    blend(&RenderParams::m_SpecIblExposure);
    blend(&RenderParams::m_DiffIblExposure);
    blend(&RenderParams::m_MetalIblExposure);
    blendAngle(&RenderParams::m_IblRotateH);
    blendAngle(&RenderParams::m_IblRotateV);
    blendAngle(&RenderParams::m_IblRotateHMetal);
    blendAngle(&RenderParams::m_IblRotateVMetal);
    blend(&RenderParams::m_PeraIndirectScale);
    blend(&RenderParams::m_PeraCharaProbeShadowIntensity);
    blend(&RenderParams::m_PeraEmission);
    blend(&RenderParams::m_PeraIsHalfLambert);
    blendInt(&RenderParams::m_PeraLightingRatio);
    blend(&RenderParams::m_PeraCharaDirectScale);
    blendInt(&RenderParams::m_ItemNonMetalBeautyLightingRatio);
    blend(&RenderParams::m_ItemNonMetalExposureOnUnlit);
    blendInt(&RenderParams::m_ItemMetalIBLToGray);
    BLEND_VECTOR(&RenderParams::m_ItemMetalIBLIntensity)
    blendInt(&RenderParams::m_ItemCoatIBLToGray);
    BLEND_VECTOR(&RenderParams::m_ItemCoatIBLIntensity)
    BLEND_VECTOR(&RenderParams::m_ItemStarstoneIBLIntensity)
    blendBool(&RenderParams::m_ItemReduceSceneEV);
    blend(&RenderParams::m_TonemapMaxBrightness);
    blend(&RenderParams::m_TonemapContrast);
    blend(&RenderParams::m_TonemapLinearSectionStart);
    blend(&RenderParams::m_TonemapLinearSectionLength);
    blend(&RenderParams::m_TonemapBlackTightness);
    blend(&RenderParams::m_TonemapBlackPedestal);
    blend(&RenderParams::m_TonemapExponent);
    blendBool(&RenderParams::m_ArEnable);
    blendBool(&RenderParams::m_ArEnableSsrImageShading);
    blendBool(&RenderParams::m_ArCategoryPlayer);
    blendBool(&RenderParams::m_ArCategoryNpc);
    blendBool(&RenderParams::m_ArCategoryItem);
    blendBool(&RenderParams::m_ArCategoryOther);
    blend(&RenderParams::m_SsrColorRange);
    blend(&RenderParams::m_SsrMaxTickness);
    blend(&RenderParams::m_SsrMaxTicknessLong);
    blend(&RenderParams::m_SsrNormalYThreshold);
    blend(&RenderParams::m_SsrRayZThreshold);
    blend(&RenderParams::m_SsrRayMaxLength);
    blend(&RenderParams::m_SsrRayMaxLength2);
    blendInt(&RenderParams::m_SsrBufferDiv);
    blendInt(&RenderParams::m_SsrBufferDivY);
    blendBool(&RenderParams::m_SsrSkipSunSpecular);
    blendBool(&RenderParams::m_SsrPrevOtherReflection);
    blendBool(&RenderParams::m_SsrOnlyIBL);
    blend(&RenderParams::m_SsrBaseBlurMin);
    blend(&RenderParams::m_SsrBaseBlurMax);
    blend(&RenderParams::m_SsrIncBlurPer1cm);
    blend(&RenderParams::m_SsrBlurSizeMax);
    blendInt(&RenderParams::m_SsrBlurSampleCountMax);
    blend(&RenderParams::m_SsrRayMaxLengthShort);
    blend(&RenderParams::m_SsrRayThicknessShort);
    blend(&RenderParams::m_SsrRayMaxLengthLong);
    blend(&RenderParams::m_SsrRayThicknessLong);
    blend(&RenderParams::m_SsrRayMaxLengthSide);
    blend(&RenderParams::m_SsrColorIntensityBegin);
    blend(&RenderParams::m_SsrColorIntensityEnd);
    blend(&RenderParams::m_SsrColorIntensityDistance);
    blend(&RenderParams::m_SsrColorIntensityLinearRatio);
    blendBool(&RenderParams::m_SsrColorIntensityCharaEnable);
    blend(&RenderParams::m_SsrColorIntensityCharaBegin);
    blend(&RenderParams::m_SsrColorIntensityCharaEnd);
    blend(&RenderParams::m_SsrColorIntensityCharaDistance);
    blend(&RenderParams::m_SsrDirectColorRatio);
    blend(&RenderParams::m_SsrSideFaceBrightness);
    blendInt(&RenderParams::m_SsrHideShortStep);
    blend(&RenderParams::m_SsrStrideNearLength);
    blend(&RenderParams::m_SsrStrideShort);
    blend(&RenderParams::m_SsrStrideLong);
    blend(&RenderParams::m_SsrStartStep);
    blendInt(&RenderParams::m_SsrStepLoopLimit);
    blend(&RenderParams::m_SsrLengthFadeShort);
    blend(&RenderParams::m_SsrLengthFadeLong);
    blend(&RenderParams::m_SsrScreenFadeRange);
    blend(&RenderParams::m_SsrScreenEndCorrect);
    blendBool(&RenderParams::m_SsrArCharaUse);
    blend(&RenderParams::m_SsrArCharaLength);
    blend(&RenderParams::m_SsrArCharaLengthHeightScale);
    blend(&RenderParams::m_SsrMrefRayMaxLength);
    blend(&RenderParams::m_SsrMrefLengthFade);
    blend(&RenderParams::m_SsrMrefBaseAlpha);
    blend(&RenderParams::m_SsrMrefShadowIntensity);
    blend(&RenderParams::m_SsrMrefColorIntensityBegin);
    blend(&RenderParams::m_SsrMrefColorIntensityEnd);
    blend(&RenderParams::m_SsrMrefColorIntensityDistance);
    blend(&RenderParams::m_SsrMrefColorIntensityChara);
    blend(&RenderParams::m_SsrOnlyImageMipOfs);
    blend(&RenderParams::m_SsrOnlyImageMipScale);
    blend(&RenderParams::m_SsrOnlyImageCharaMipOfs);
    blend(&RenderParams::m_SsrOnlyImageCharaMipScale);
    blendBool(&RenderParams::m_SsrOnlyImageCharaMipUse);
    BLEND_VECTOR(&RenderParams::m_SsrMrefAmbient)
    BLEND_VECTOR(&RenderParams::m_SsrFaceTargetEye)
    BLEND_VECTOR(&RenderParams::m_SsrFaceTargetAt)
    BLEND_VECTOR(&RenderParams::m_SsrFaceTargetRenderSize)
    blend(&RenderParams::m_SsrRmapIntensity);
    BLEND_VECTOR(&RenderParams::m_SsrRmapIntensityV)
    blendBool(&RenderParams::m_SsrRmapUseDetailTex);
    blend(&RenderParams::m_SsrRmapBakeShadowIntensity);
    blend(&RenderParams::m_SsrRmapDynamicShadowIntensity);
    blendBool(&RenderParams::m_SsrIsActiveModelReflection);
    blendBool(&RenderParams::m_SsrIsActiveModelReflectionFaceTarget);
    blendBool(&RenderParams::m_SsrIsActiveModelReflectionRealTarget);
    BLEND_VECTOR(&RenderParams::m_BloomParams)
    blend(&RenderParams::m_CustomBloomThreshold);
    blend(&RenderParams::m_CustomBloomPower);
    m_EnableCustomBloom = m_To->m_EnableCustomBloom;
    BLEND_VECTOR(&RenderParams::m_Param3f)
    BLEND_VECTOR(&RenderParams::m_Param4f)
    blend(&RenderParams::m_DistortionAmplitude);
    blend(&RenderParams::m_ExpFogDistFogStart);
    blend(&RenderParams::m_ExpFogDistFogEnd);
    blend(&RenderParams::m_ExpFogDistFogExp1);
    blend(&RenderParams::m_ExpFogHeightFogStart);
    blend(&RenderParams::m_ExpFogHeightFogEnd);
    blend(&RenderParams::m_ExpFogHeightFogExp1);
    blend(&RenderParams::m_ExpFogIntensity);
    BLEND_VECTOR(&RenderParams::m_ExpFogColor)
    m_ExpFogVisible = m_To->m_ExpFogVisible;
    blend(&RenderParams::m_PeraShadowAltitude);
    blendAngle(&RenderParams::m_PeraShadowAzimuth);
    blend(&RenderParams::m_PeraShadowBlurBias);
    blend(&RenderParams::m_PeraShadowBlurFadeMax);
    blend(&RenderParams::m_PeraShadowBlurFadeMin);
    blend(&RenderParams::m_PeraShadowBlurIntensity);
    blendInt(&RenderParams::m_PeraShadowBlurSamplingCount);
    blend(&RenderParams::m_PeraShadowDarknessFadeMax);
    blend(&RenderParams::m_PeraShadowDarknessFadeMin);
    blendBool(&RenderParams::m_PeraShadowEnableBlurFade);
    blendBool(&RenderParams::m_PeraShadowEnableDarknessFade);
    blendInt(&RenderParams::m_PeraShadowShadowDarkness);
    blend(&RenderParams::m_PeraShadowThresholdAngleDeg);
    blendBool(&RenderParams::m_PeraShadowUseOffsetLightDir);
    blendBool(&RenderParams::m_PeraShadowUsePeraShadowDarkness);
    blendBool(&RenderParams::m_PeraShadowUsePeraShadowLightDir);
    blendBool(&RenderParams::m_UseHighLevelShadowTexForNPC);
#undef BLEND_VECTOR
    return this;
}

/**
 * Loads the render parameters of a room. render_params.data's set `id` holds the renderer's own settings
 * (exchangeEnvParams), and sub_render_params.data's set "<id>_Sub" the categories C1..C12, each in its
 * directory ("C3/indirectIntensity"). Every category, and the "default" parameters, start as a snapshot of
 * what the renderer and its objects hold now (applyRenderParams with `fetch`), so a category only overrides
 * the keys it names. The blend then starts at "default".
 */
bool Renderer::loadRenderParams(const std::string& id, bool withOptimization, bool inheritProbe) {
    if (id.empty()) {
        return false;
    }
    // The low half holds the depth prepass flags of the set (loadOptimization).
    m_OptimizationFlags = m_OptimizationFlags >> 32 << 32;
    if (withOptimization) {
        loadOptimization(id);
    }
    {
        struct {
            s32 kind = scene::StartupData::KIND_RENDER_PARAMS;
            ParamArchive archive = {nullptr, nullptr, false};
            fs::ArchiveProperties::Property* property = nullptr;
            std::string name;
        } env;
        FindProperty(env, id.c_str(), id.size(), true);
        if (env.property == nullptr) {
            return false;
        }
        exchangeEnvParams(env.property, true);
    }
    m_RenderParamsId = id;
    m_SubProbeNames.clear();
    m_SubSettingPlaceStates.clear();
    for (RenderParamsEntry& params : m_Params) {
        params.m_IsLoaded = false;
        applyRenderParams(params, true, true);
    }
    m_CurrentParams->m_IsLoaded = false;
    applyRenderParams(*m_CurrentParams, true, true);
    {
        struct {
            s32 kind = scene::StartupData::KIND_SUB_RENDER_PARAMS;
            ParamArchive archive = {nullptr, nullptr, false};
            fs::ArchiveProperties::Property* property = nullptr;
            std::string name;
        } sub;
        FindProperty(sub, id.c_str(), id.size(), true);
        if (fs::ArchiveProperties::Property* property = sub.property) {
            for (RenderParamsEntry& params : m_Params) {
                params.m_IsLoaded = true;
                ParamArchive archive = {property, nullptr, true};
                archive.pushItemPrefix(params.m_Category);
                ExchangeRenderParams(archive, params, *this);
                PopLastPrefix(archive);
                if (params.m_SubProbe[0] != '\0') {
                    m_SubProbeNames.emplace_back(params.m_SubProbe);
                }
            }
        }
        m_SubParamsTo = m_CurrentParams.get();
        m_SubParamsFrom = m_CurrentParams.get();
    }
    // The light probes called `id`, with the categories' sub probes; inside other parameters
    // (BeginOtherRenderParams) they are pushed as a second level instead.
    if (!inheritProbe) {
        const char* name = id.c_str();
        if (m_SavedOptimizationId.empty()) {
            std::sort(m_SubProbeNames.begin(), m_SubProbeNames.end());
            std::string* last = std::unique(m_SubProbeNames.data(), m_SubProbeNames.data() + m_SubProbeNames.size());
            std::vector<std::string>::iterator first = m_SubProbeNames.begin() + (last - m_SubProbeNames.data());
            // FAKE: std::vector::erase written out; the distance is computed before the test.
            ptrdiff_t n = m_SubProbeNames.end() - first;
            FAKE_ASSUME_NONNEG(n);
            m_SubProbeNames.erase(first, m_SubProbeNames.end());
            {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                probes->load(false, name, m_SubProbeNames);
            }
            m_LightProbeName = id;
        } else {
            size_t length = strlen(name);
            {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                LoadGridLightProbe(*probes, true, name);
            }
            m_LightProbeName.assign(name, length);
        }
        if (m_SubParamsFrom != nullptr && strcmp(m_SubParamsFrom->m_Category, "default") == 0) {
            m_DefaultLightProbeName = m_LightProbeName;
        }
    }
    {
        // The probes of the categories' places, loaded ahead.
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        for (RenderParamsEntry& params : m_Params) {
            if (params.m_Place[0] != '\0') {
                probes->push(params.m_Place);
            }
        }
        // Every render object hears of the new probes, with the set's name.
        LightProbesLoadedArg arg;
        arg.m_Name = id;
        sendEvent(EVENT_LIGHT_PROBES_LOADED, &arg);
    }
    return true;
}

// FAKE: an unknown type for the objects found by name below (never defined).
struct FoundObj;

/**
 * Gives `params` to everything that uses them: the renderer's own lights and settings, "Environment"
 * (exposure, image-based light, shadow correction), "ExponentialFog", "Tonemap", "ReflectionObj" (the
 * reflections on the screen and the model, face and real reflection targets), "PeraObjShadow" (the paper
 * characters' shadow), "Bloom", "EventDistortionFilter" and "ShadowReceiver". With `fetch` it reads their
 * values into `params` instead. ssr_baseBlurMin is read and blended but not used here.
 */
void Renderer::applyRenderParams(const RenderParams& params, bool fetch, bool clearProbes) {
    // With `fetch` the function writes into `params` (see the declaration).
    RenderParams& values = const_cast<RenderParams&>(params);
    EnvObj* env = find<EnvObj>("Environment");
    ShadowReceiver* shadowReceiver = find<ShadowReceiver>("ShadowReceiver");
    // FAKE: FAKE_VALUE has no effect, and the pointer's type is unknown: the members are reached through a
    // cast.
    FoundObj* reflectionObj = reinterpret_cast<FoundObj*>(find<ReflectionObj>("ReflectionObj"));
    FAKE_VALUE(reflectionObj);
    ReflectionObj* reflection = reinterpret_cast<ReflectionObj*>(reflectionObj);
    ExponentialFog* fog = find<ExponentialFog>("ExponentialFog");
    // FAKE: FAKE_VALUE has no effect, and the pointer's type is unknown.
    FoundObj* peraObj = reinterpret_cast<FoundObj*>(find<PeraObjShadow>("PeraObjShadow"));
    FAKE_VALUE(peraObj);
    PeraObjShadow* peraObjShadow = reinterpret_cast<PeraObjShadow*>(peraObj);
    post::Tonemap* tonemap = find<post::Tonemap>("Tonemap");

    // The sun ("Sun Directional Light"), the baked sun's scale, and the ambient and IBL
    // multipliers, which are the colours of the renderer's ambient lights.
    Sync(fetch, values.m_BakeSunIntensityMultiplier, m_BakeSunIntensityMultiplier);
    Sync(fetch, values.m_GlobalLightColor, m_GlobalLight.m_Owner->m_Color);
    Sync(fetch, values.m_GlobalLightAzimuth, m_GlobalLight.m_Owner->m_Azimuth);
    Sync(fetch, values.m_GlobalLightAltitude, m_GlobalLight.m_Owner->m_Altitude);
    Sync(fetch, values.m_GlobalLightAmbient, m_DiffuseAmbientLight.m_Owner->m_Color);
    Sync(fetch, values.m_GlobalLightSpecAmbient, m_SpecularIblMultiplier.m_Owner->m_Color);
    Sync(fetch, values.m_GlobalLightDiffIblIntensity, m_DiffuseIblMultiplier.m_Owner->m_Color);
    Sync(fetch, values.m_GlobalLightMetalIblIntensity, m_SpecularIblMetalMultiplier.m_Owner->m_Color);
    // The probe lighting, which the renderer's constants carry.
    Sync(fetch, values.m_IndirectIntensity, m_IndirectIntensity);
    Sync(fetch, values.m_IndirectSaturation, m_IndirectSaturation);
    Sync(fetch, values.m_ProbeShadowIntensity, m_ProbeShadowIntensity);
    Sync(fetch, values.m_ProbeShadowIntensityAsBright, m_ProbeShadowIntensityAsBright);
    Sync(fetch, values.m_ProbeShadowEnhanceLow, m_ProbeShadowEnhanceLow);
    Sync(fetch, values.m_ProbeShadowEnhanceHigh, m_ProbeShadowEnhanceHigh);
    // The sun's depth shadow cascades (gfx::DepthShadowObj).
    Sync(fetch, values.m_SunShadowEnable, m_EnablesDepthShadow);
    // The paper characters' and the items' lighting, only while their own settings (chara.data,
    // item.data) ask for the sub settings.
    if (m_PeraCharaUseSubSetting) {
        Sync(fetch, values.m_PeraIndirectScale, m_PeraCharaIndirectIntensity);
        Sync(fetch, values.m_PeraCharaProbeShadowIntensity, m_PeraCharaProbeShadowIntensity);
        Sync(fetch, values.m_PeraEmission, m_PeraCharaEmission);
        Sync(fetch, values.m_PeraIsHalfLambert, m_PeraCharaShadingType);
        Sync(fetch, values.m_PeraLightingRatio, m_PeraCharaLightingRatio);
        Sync(fetch, values.m_PeraCharaDirectScale, m_PeraCharaDirectIntensity);
    }
    if (m_ItemUseSubSetting) {
        Sync(fetch, values.m_ItemNonMetalBeautyLightingRatio, m_ItemNonMetalBeautyLightingRatio);
        Sync(fetch, values.m_ItemNonMetalExposureOnUnlit, m_ItemNonMetalExposureOnUnlit);
        Sync(fetch, values.m_ItemMetalIBLToGray, m_ItemMetalIBLToGray);
        Sync(fetch, values.m_ItemMetalIBLIntensity, m_ItemMetalIBLIntensity);
        Sync(fetch, values.m_ItemCoatIBLToGray, m_ItemCoatIBLToGray);
        Sync(fetch, values.m_ItemCoatIBLIntensity, m_ItemCoatIBLIntensity);
        Sync(fetch, values.m_ItemStarstoneIBLIntensity, m_ItemStarstoneIBLIntensity);
        Sync(fetch, values.m_ItemReduceSceneEV, m_ItemReduceSceneEV);
    }
    // The after-reflection scene: the "ar/" keys override the room's "after_ref" settings.
    Sync(fetch, values.m_ArEnable, m_EnablesAfterReflection);
    Sync(fetch, values.m_ArEnableSsrImageShading, m_AfterReflectionSsrImageShading);
    Sync(fetch, values.m_ArCategoryPlayer, m_AfterReflectionCategories[AFTER_REFLECTION_PLAYER]);
    Sync(fetch, values.m_ArCategoryNpc, m_AfterReflectionCategories[AFTER_REFLECTION_NPC]);
    Sync(fetch, values.m_ArCategoryItem, m_AfterReflectionCategories[AFTER_REFLECTION_ITEM]);
    Sync(fetch, values.m_ArCategoryOther, m_AfterReflectionCategories[AFTER_REFLECTION_OTHER]);
    // The distance and height fog; "expFog_visible" shows or hides the fog object.
    if (fog != nullptr) {
        ExponentialFog::Params& fogParams = fog->m_Params;
        Sync(fetch, values.m_ExpFogDistFogStart, fogParams.m_DistFogStart);
        Sync(fetch, values.m_ExpFogDistFogEnd, fogParams.m_DistFogEnd);
        Sync(fetch, values.m_ExpFogDistFogExp1, fogParams.m_DistFogExp);
        Sync(fetch, values.m_ExpFogHeightFogStart, fogParams.m_HeightFogStart);
        Sync(fetch, values.m_ExpFogHeightFogEnd, fogParams.m_HeightFogEnd);
        Sync(fetch, values.m_ExpFogHeightFogExp1, fogParams.m_HeightFogExp);
        Sync(fetch, values.m_ExpFogIntensity, fogParams.m_Intensity);
        Sync(fetch, values.m_ExpFogColor, fogParams.m_Color);
        if (fetch) {
            values.m_ExpFogVisible = !fog->isHiddenByParams();
        } else {
            fog->setHiddenByParams(!values.m_ExpFogVisible);
        }
    }
    // The tone map curve.
    if (tonemap != nullptr) {
        // The seven values, m_TonemapMaxBrightness to m_TonemapExponent, are a curve: copied whole.
        static_assert(offsetof(RenderParams, m_TonemapExponent) - offsetof(RenderParams, m_TonemapMaxBrightness) ==
                          offsetof(post::Tonemap::Curve, m_Exponent),
                      "RenderParams' tone map values");
        if (fetch) {
            std::memcpy(&values.m_TonemapMaxBrightness, &tonemap->m_Curve, sizeof(tonemap->m_Curve));
        } else {
            std::memcpy(&tonemap->m_Curve, &values.m_TonemapMaxBrightness, sizeof(tonemap->m_Curve));
        }
    }
    // The screen-space reflections ("ssr_"), the model reflections ("ssr_mref_"), the
    // reflection map ("ssr_rmap_") and the face and real targets.
    if (reflection != nullptr) {
        Sync(fetch, values.m_SsrColorRange, reflection->m_ColorRange);
        Sync(fetch, values.m_SsrRayMaxLength, reflection->m_RayMaxLength);
        Sync(fetch, values.m_SsrRayMaxLength2, reflection->m_RayMaxLength2);
        Sync(fetch, values.m_SsrMaxTickness, reflection->m_MaxThickness);
        Sync(fetch, values.m_SsrMaxTicknessLong, reflection->m_MaxThicknessLong);
        Sync(fetch, values.m_SsrNormalYThreshold, reflection->m_NormalYThreshold);
        Sync(fetch, values.m_SsrRayZThreshold, reflection->m_RayZThreshold);
        Sync(fetch, values.m_SsrBufferDiv, reflection->m_BufferDiv);
        Sync(fetch, values.m_SsrBufferDivY, reflection->m_BufferDivY);
        Sync(fetch, values.m_SsrSkipSunSpecular, reflection->m_SkipsSunSpecular);
        Sync(fetch, values.m_SsrPrevOtherReflection, reflection->m_UsesPrevOtherReflection);
        Sync(fetch, values.m_SsrOnlyIBL, reflection->m_IsOnlyIbl);
        Sync(fetch, values.m_SsrBaseBlurMax, reflection->m_BaseBlurMax);
        Sync(fetch, values.m_SsrIncBlurPer1cm, reflection->m_IncBlurPer1cm);
        Sync(fetch, values.m_SsrBlurSizeMax, reflection->m_BlurSizeMax);
        Sync(fetch, values.m_SsrBlurSampleCountMax, reflection->m_BlurSampleCountMax);
        Sync(fetch, values.m_SsrRayMaxLengthShort, reflection->m_RayMaxLengthShort);
        Sync(fetch, values.m_SsrRayThicknessShort, reflection->m_RayThicknessShort);
        Sync(fetch, values.m_SsrRayMaxLengthLong, reflection->m_RayMaxLengthLong);
        Sync(fetch, values.m_SsrRayThicknessLong, reflection->m_RayThicknessLong);
        Sync(fetch, values.m_SsrRayMaxLengthSide, reflection->m_RayMaxLengthSide);
        Sync(fetch, values.m_SsrColorIntensityBegin, reflection->m_ColorIntensityBegin);
        Sync(fetch, values.m_SsrColorIntensityEnd, reflection->m_ColorIntensityEnd);
        Sync(fetch, values.m_SsrColorIntensityDistance, reflection->m_ColorIntensityDistance);
        Sync(fetch, values.m_SsrColorIntensityLinearRatio, reflection->m_ColorIntensityLinearRatio);
        Sync(fetch, values.m_SsrColorIntensityCharaEnable, reflection->m_IsCharaColorIntensityEnabled);
        Sync(fetch, values.m_SsrColorIntensityCharaBegin, reflection->m_CharaColorIntensityBegin);
        Sync(fetch, values.m_SsrColorIntensityCharaEnd, reflection->m_CharaColorIntensityEnd);
        Sync(fetch, values.m_SsrColorIntensityCharaDistance, reflection->m_CharaColorIntensityDistance);
        Sync(fetch, values.m_SsrDirectColorRatio, reflection->m_DirectColorRatio);
        Sync(fetch, values.m_SsrSideFaceBrightness, reflection->m_SideFaceBrightness);
        Sync(fetch, values.m_SsrHideShortStep, reflection->m_HideShortStep);
        Sync(fetch, values.m_SsrStrideNearLength, reflection->m_StrideNearLength);
        Sync(fetch, values.m_SsrStrideShort, reflection->m_StrideShort);
        Sync(fetch, values.m_SsrStrideLong, reflection->m_StrideLong);
        Sync(fetch, values.m_SsrStartStep, reflection->m_StartStep);
        Sync(fetch, values.m_SsrStepLoopLimit, reflection->m_StepLoopLimit);
        Sync(fetch, values.m_SsrLengthFadeShort, reflection->m_LengthFadeShort);
        Sync(fetch, values.m_SsrLengthFadeLong, reflection->m_LengthFadeLong);
        Sync(fetch, values.m_SsrScreenFadeRange, reflection->m_ScreenFadeRange);
        // A number in the archive, a switch in the reflection.
        bool correctsScreenEnd = values.m_SsrScreenEndCorrect != 0.0f;
        Sync(fetch, correctsScreenEnd, reflection->m_CorrectsScreenEnd);
        if (fetch) {
            values.m_SsrScreenEndCorrect = correctsScreenEnd ? 1.0f : 0.0f;
        }
        Sync(fetch, values.m_SsrArCharaUse, reflection->m_UsesChara);
        Sync(fetch, values.m_SsrArCharaLength, reflection->m_CharaLength);
        Sync(fetch, values.m_SsrArCharaLengthHeightScale, reflection->m_CharaLengthHeightScale);
        Sync(fetch, values.m_SsrMrefRayMaxLength, reflection->m_ModelRayMaxLength);
        Sync(fetch, values.m_SsrMrefLengthFade, reflection->m_ModelLengthFade);
        Sync(fetch, values.m_SsrMrefBaseAlpha, reflection->m_ModelBaseAlpha);
        Sync(fetch, values.m_SsrMrefShadowIntensity, reflection->m_ModelShadowIntensity);
        Sync(fetch, values.m_SsrMrefColorIntensityBegin, reflection->m_ModelColorIntensityBegin);
        Sync(fetch, values.m_SsrMrefColorIntensityEnd, reflection->m_ModelColorIntensityEnd);
        Sync(fetch, values.m_SsrMrefColorIntensityDistance, reflection->m_ModelColorIntensityDistance);
        Sync(fetch, values.m_SsrMrefColorIntensityChara, reflection->m_ModelCharaColorIntensity);
        Sync(fetch, values.m_SsrOnlyImageMipOfs, reflection->m_ModelMipOffset);
        Sync(fetch, values.m_SsrOnlyImageMipScale, reflection->m_ModelMipScale);
        Sync(fetch, values.m_SsrOnlyImageCharaMipOfs, reflection->m_ModelCharaMipOffset);
        Sync(fetch, values.m_SsrOnlyImageCharaMipScale, reflection->m_ModelCharaMipScale);
        Sync(fetch, values.m_SsrOnlyImageCharaMipUse, reflection->m_ModelUsesCharaMip);
        Sync(fetch, values.m_SsrMrefAmbient, reflection->m_ModelAmbient);
        Sync(fetch, values.m_SsrFaceTargetEye, reflection->m_FaceTargetEye);
        Sync(fetch, values.m_SsrFaceTargetAt, reflection->m_FaceTargetAt);
        Sync(fetch, values.m_SsrFaceTargetRenderSize, reflection->m_FaceTargetRenderSize);
        Sync(fetch, values.m_SsrRmapIntensity, reflection->m_RmapIntensity);
        Sync(fetch, values.m_SsrRmapIntensityV, reflection->m_RmapIntensityV);
        Sync(fetch, values.m_SsrRmapUseDetailTex, reflection->m_RmapUsesDetailTex);
        Sync(fetch, values.m_SsrRmapBakeShadowIntensity, reflection->m_RmapBakeShadowIntensity);
        Sync(fetch, values.m_SsrRmapDynamicShadowIntensity, reflection->m_RmapDynamicShadowIntensity);
        Sync(fetch, values.m_SsrIsActiveModelReflection, reflection->m_IsModelReflectionEnabled);
        Sync(fetch, values.m_SsrIsActiveModelReflectionFaceTarget, reflection->m_IsFaceTargetEnabled);
        Sync(fetch, values.m_SsrIsActiveModelReflectionRealTarget, reflection->m_IsRealTargetEnabled);
    }
    // The paper characters' shadows: the first channel and the blur.
    if (peraObjShadow != nullptr) {
        PeraObjShadow::Channel& channel = peraObjShadow->m_Channels[0];
        Sync(fetch, values.m_PeraShadowUsePeraShadowDarkness, channel.m_UsesDarkness);
        Sync(fetch, values.m_PeraShadowShadowDarkness, channel.m_Darkness);
        Sync(fetch, values.m_PeraShadowEnableDarknessFade, channel.m_EnableDarknessFade);
        Sync(fetch, values.m_PeraShadowDarknessFadeMin, channel.m_DarknessMinRate);
        Sync(fetch, values.m_PeraShadowDarknessFadeMax, channel.m_DarknessMaxRate);
        Sync(fetch, values.m_PeraShadowEnableBlurFade, channel.m_EnableBlurFade);
        Sync(fetch, values.m_PeraShadowBlurFadeMin, channel.m_BlurMinRate);
        Sync(fetch, values.m_PeraShadowBlurFadeMax, channel.m_BlurMaxRate);
        Sync(fetch, values.m_PeraShadowUsePeraShadowLightDir, channel.m_UsesDir);
        Sync(fetch, values.m_PeraShadowAzimuth, channel.m_Azimuth);
        Sync(fetch, values.m_PeraShadowAltitude, channel.m_Altitude);
        Sync(fetch, values.m_PeraShadowUseOffsetLightDir, channel.m_UseOffsetLightDir);
        Sync(fetch, values.m_PeraShadowThresholdAngleDeg, channel.m_ThresholdAngleDeg);
        Sync(fetch, values.m_PeraShadowBlurSamplingCount, peraObjShadow->m_BlurSamplingCount);
        Sync(fetch, values.m_PeraShadowBlurIntensity, peraObjShadow->m_BlurIntensity);
        Sync(fetch, values.m_PeraShadowBlurBias, peraObjShadow->m_BlurBias);
        Sync(fetch, values.m_UseHighLevelShadowTexForNPC, peraObjShadow->m_UsesHighQualityForNpc);
    }

    if (!fetch) {
        m_GlobalLight.m_Owner->m_Direction =
            CalcLightDirection(m_GlobalLight.m_Owner->m_Azimuth, m_GlobalLight.m_Owner->m_Altitude);
        if (env != nullptr) {
            env->m_GlobalExposureBias = values.m_GlobalExposureBias;
            env->m_SpecIblExposure = values.m_SpecIblExposure;
            env->m_DiffIblExposure = values.m_DiffIblExposure;
            env->m_MetalIblExposure = values.m_MetalIblExposure;
            env->m_IblRotateH = values.m_IblRotateH;
            env->m_IblRotateV = values.m_IblRotateV;
            env->m_IblRotateHMetal = values.m_IblRotateHMetal;
            env->m_IblRotateVMetal = values.m_IblRotateVMetal;
            env->m_DynamicShadowMulBakeShadowRatio = values.m_DynamicShadowMulBakeShadowRatio;
            env->m_ShadowCorrectBrightScale = values.m_ShadowCorrectBrightScale;
            env->m_ShadowCorrectBrightBegin = values.m_ShadowCorrectBrightBegin;
            env->m_HighLuminanceIntensity = values.m_HighLuminanceIntensity;
            env->m_HighLuminanceBufferLevel = values.m_HighLuminanceBufferLevel;
            env->m_AoMixAlbedo = values.m_AoMixAlbedo;
        }
        // "bloomParams" is the threshold, the power, the blend factor and whether the bloom is
        // drawn (w > 0).
        if (post::Bloom* bloom = find<post::Bloom>("Bloom")) {
            f32 threshold = vgetq_lane_f32(values.m_BloomParams._v, 0);
            f32 power = vgetq_lane_f32(values.m_BloomParams._v, 1);
            f32 blendFactor = vgetq_lane_f32(values.m_BloomParams._v, 2);
            f32 customThreshold = values.m_CustomBloomThreshold;
            f32 customPower = values.m_CustomBloomPower;
            bool enableCustom = values.m_EnableCustomBloom;
            bloom->m_Settings.m_BlendFactor = blendFactor;
            bloom->m_UsesMeshBloomMask = enableCustom;
            bloom->m_Settings.m_Threshold = threshold;
            bloom->m_Settings.m_Power = power;
            bloom->m_Settings.m_CustomThreshold = customThreshold;
            bloom->m_Settings.m_CustomPower = customPower;
            bloom->setHiddenByParams(!(vgetq_lane_f32(values.m_BloomParams._v, 3) > 0.0f));
        }
        if (m_SetParam3f) {
            m_SetParam3f(values.m_Param3f);
        }
        if (m_SetParam4f) {
            m_SetParam4f(values.m_Param4f);
        }
        if (EventDistortionFilter* distortion = find<EventDistortionFilter>("EventDistortionFilter")) {
            distortion->m_Amplitude = values.m_DistortionAmplitude;
        }
        if (shadowReceiver != nullptr) {
            shadowReceiver->m_SunShadowDarkness = static_cast<s32>(values.m_SunShadowDarkness);
        }
        return;
    }

    {
        EnvObj* exposure = find<EnvObj>("Environment");
        values.m_GlobalExposureBias = exposure != nullptr ? exposure->m_GlobalExposureBias : 0.0f;
    }
    {
        post::Bloom* bloom = find<post::Bloom>("Bloom");
        if (bloom != nullptr) {
            const post::Bloom::Settings& settings = bloom->m_Settings;
            values.m_BloomParams._v = nn::util::neon::VectorSet(settings.m_Threshold, settings.m_Power,
                                                                settings.m_BlendFactor,
                                                                bloom->isHiddenByParams() ? 0.0f : 1.0f);
        } else {
            values.m_BloomParams._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
        }
    }
    if (post::Bloom* bloom = find<post::Bloom>("Bloom")) {
        f32 threshold = bloom->m_Settings.m_CustomThreshold;
        f32 power = bloom->m_Settings.m_CustomPower;
        values.m_CustomBloomThreshold = threshold;
        values.m_CustomBloomPower = power;
        values.m_EnableCustomBloom = bloom->m_UsesMeshBloomMask;
    }
    values.m_Param3f = m_GetParam3f ? m_GetParam3f() : static_cast<const nn::util::Vector3fType&>(nn::util::Vector3f::ConstantZero);
    values.m_Param4f = m_GetParam4f ? m_GetParam4f() : static_cast<const nn::util::Vector4fType&>(nn::util::Vector4f::ConstantZero);
    if (env != nullptr) {
        values.m_SpecIblExposure = env->m_SpecIblExposure;
        values.m_DiffIblExposure = env->m_DiffIblExposure;
        values.m_MetalIblExposure = env->m_MetalIblExposure;
        values.m_IblRotateH = env->m_IblRotateH;
        values.m_IblRotateV = env->m_IblRotateV;
        values.m_IblRotateHMetal = env->m_IblRotateHMetal;
        values.m_IblRotateVMetal = env->m_IblRotateVMetal;
        values.m_DynamicShadowMulBakeShadowRatio = env->m_DynamicShadowMulBakeShadowRatio;
        values.m_ShadowCorrectBrightScale = env->m_ShadowCorrectBrightScale;
        values.m_ShadowCorrectBrightBegin = env->m_ShadowCorrectBrightBegin;
        values.m_HighLuminanceIntensity = env->m_HighLuminanceIntensity;
        values.m_HighLuminanceBufferLevel = env->m_HighLuminanceBufferLevel;
        values.m_AoMixAlbedo = env->m_AoMixAlbedo;
        CopyName(values.m_IblNameSpec, env->m_IblNames[EnvObj::IBL_SPECULAR].c_str());
        CopyName(values.m_IblNameDiff, env->m_IblNames[EnvObj::IBL_DIFFUSE].c_str());
        CopyName(values.m_IblNameMetal, env->m_IblNames[EnvObj::IBL_METAL].c_str());
    }
    if (clearProbes) {
        memset(values.m_SubProbe, 0, sizeof(values.m_SubProbe));
        memset(values.m_Place, 0, sizeof(values.m_Place));
    } else {
        // The sub probe set in use, if any.
        std::string subProbe = GetSubProbeName(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
        CopyName(values.m_SubProbe, subProbe.c_str());
    }
    {
        EventDistortionFilter* distortion = find<EventDistortionFilter>("EventDistortionFilter");
        values.m_DistortionAmplitude = distortion != nullptr ? distortion->m_Amplitude : 0.0f;
    }
    if (shadowReceiver != nullptr) {
        values.m_SunShadowDarkness = static_cast<f32>(shadowReceiver->m_SunShadowDarkness);
    }
}

/** Reads the scene's exposure bias when there is an environment. */
// FAKE: `hasEnv` says the same as `env`; it keeps the two tests apart.
static inline f32 ReadExposureBias(f32 bias, const EnvObj* env, bool hasEnv) {
    if (hasEnv) {
        bias = env->m_AppliedExposureBias;
    }
    return bias;
}

/** Runs the render objects' calc and blends the render parameters. */
void Renderer::calc() {
    m_SilhouetteDrawPass = 0;
    m_EnablesDepthPrepass = true;
    m_HasAfterReflection = false;
    // The sub render parameters' blend, from m_SubParamsFrom to m_SubParamsTo over
    // m_SubBlendFrames frames of the base timer (of the root timer while m_SubBlendState is set),
    // along the curve m_SubBlendEase (math::MOVE_TYPE_*; 0 is linear).
    if (m_SubParamsFrom != m_SubParamsTo) {
        if (m_SubBlendState != 0) {
            m_SubBlendFrame += sys::time::g_TimeManager->m_Timers[0].m_Rate;
        } else {
            m_SubBlendFrame += sys::time::g_TimeManager->m_Timers[1].m_Rate;
        }
        f32 frame = m_SubBlendFrame;
        bool placeChanges = strcmp(m_SubParamsFrom->m_Place, m_SubParamsTo->m_Place) != 0;
        f32 frames = m_SubBlendFrames;
        f32 rate;
        if (frame >= frames) {
            rate = 1.0f;
        } else if (m_SubBlendEase != 0) {
            rate = intplGetValue(m_SubBlendEase, 0.0f, 1.0f, frame, frames);
        } else {
            rate = frame / frames;
        }
        // Between two places with light probes, the probes change half way, while the probe
        // lighting is dimmed (RenderParamsBlend::calc's `dipIndirect`).
        bool changesProbes = false;
        if (placeChanges) {
            bool fromHasProbes = false;
            if (m_SubParamsFrom->m_Place[0] != '\0') {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                fromHasProbes = HasProbeHeader(*probes, m_SubParamsFrom->m_Place);
            }
            bool toHasProbes = false;
            if (m_SubParamsTo->m_Place[0] != '\0') {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                toHasProbes = HasProbeHeader(*probes, m_SubParamsTo->m_Place);
            }
            changesProbes = fromHasProbes || toHasProbes;
            if (changesProbes && !m_SubBlendFlags[0] && rate >= 0.5f) {
                applyLightProbe(*m_SubParamsTo);
                m_SubBlendFlags[0] = true;
            }
        }
        // The cube maps change half way too, if they differ.
        const RenderParamsEntry* from = m_SubParamsFrom;
        const RenderParamsEntry* to = m_SubParamsTo;
        bool changesIbl = false;
        changesIbl |= strcmp(from->m_IblNameSpec, to->m_IblNameSpec) != 0;
        changesIbl |= strcmp(from->m_IblNameDiff, to->m_IblNameDiff) != 0;
        changesIbl |= strcmp(from->m_IblNameMetal, to->m_IblNameMetal) != 0;
        if (changesIbl && !m_SubBlendFlags[1] && rate >= 0.5f) {
            applyIblTextures(*to);
            m_SubBlendFlags[1] = true;
        }
        if (frame >= frames) {
            m_SubParamsFrom = m_SubParamsTo;
        }
        // FAKE: locals for the two sets, read before the blend's constructor.
        const RenderParamsEntry* blendFrom = m_SubParamsFrom;
        const RenderParamsEntry* blendTo = m_SubParamsTo;
        RenderParamsBlend blend;
        blend.m_From = blendFrom;
        blend.m_To = blendTo;
        blend.m_Rate = rate;
        applyRenderParams(*blend.calc(changesProbes), false, false);
    }
    // When the sun in use (the manual or the baked one) has turned, every render object hears of it.
    {
        const DirectionalLight& sun = m_ManualSunEnable ? m_GlobalLight.m_Handle : m_BakeSunLight.m_Handle;
        if (sun.m_Light->m_Azimuth != m_LastSunAzimuth || sun.m_Light->m_Altitude != m_LastSunAltitude) {
            m_LastSunAzimuth = sun.m_Light->m_Azimuth;
            m_LastSunAltitude = sun.m_Light->m_Altitude;
            SceneDrawEvent event;
            for (Entry& entry : m_Entries) {
                entry.m_Obj->onEvent(EVENT_SUN_MOVED, &event);
            }
        }
    }
    // The paper shadows draw this frame while their object is shown.
    m_HasPeraShadow = false;
    if (PeraObjShadow* peraShadow = find<PeraObjShadow>("PeraObjShadow")) {
        m_HasPeraShadow = !peraShadow->isHidden();
    }

    if ((m_Manager->m_UpdateFlags & UPDATE_AS_TASKS) != 0) {
        TaskManager* tasks = g_TaskManager;
        for (Entry& entry : m_Entries) {
            if (entry.m_Obj->isHidden() || entry.m_Obj->m_IsPaused ||
                entry.m_Obj->m_UpdateMode == RenderObj::UPDATE_MODE_NONE) {
                continue;
            }
            entry.m_Obj->m_IsUpdateDone = false;
            entry.m_Obj->makeUpdateTask();
        }
        tasks->kick();
    }
    for (Entry& entry : m_Entries) {
        entry.m_Obj->m_IsShown = !entry.m_Obj->isHidden();
        if (entry.m_Obj->isHidden() || entry.m_Obj->m_IsPaused) {
            continue;
        }
        entry.m_Obj->m_IsUpdateDone = true;
        entry.m_Obj->calc();
    }

    // The probes follow the position along the axes the flags pick.
    // FAKE: the reference has no effect on the result.
    nn::util::Vector3fType& followPosition = m_ProbeFollowPosition;
    math::Vec3 follow;
    if ((m_ProbeFollowFlags & PROBE_FOLLOW_X) != 0) {
        follow.set_x(vgetq_lane_f32(followPosition._v, 0));
    }
    if ((m_ProbeFollowFlags & PROBE_FOLLOW_Y) != 0) {
        follow.set_y(vgetq_lane_f32(followPosition._v, 1));
    }
    if ((m_ProbeFollowFlags & PROBE_FOLLOW_Z) != 0) {
        follow.set_z(vgetq_lane_f32(followPosition._v, 2));
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->m_BaseOffset._v = vaddq_f32(follow._v, m_LightProbeBaseOffset._v);
    }
    // The followed position is set again before the next frame (ProbeTranslateComponent::calc).
    followPosition = nn::util::Vector3f::Zero();

    // The environment's constants, then the 2D environments' that start from them.
    EnvObj* env = find<EnvObj>("Environment");
    if (env != nullptr) {
        env->apply();
    }
    static_cast<Env2dObj*>(m_EventTarget.get())->m_Base = env;
    m_EventTarget->calc();

    // The renderer's own constants (from m_SunShadowColor), into the buffer of this frame.
    if (void* data = m_Constants.map<void>()) {
        memcpy(data, &m_SunShadowColor, 0x400);
        m_Constants.unmap();
    }

    // The characters' extra materials (slots 14 and 15) take the character parameters.
    for (s32 slot = EXTRA_SLOT_CHARA; slot < EXTRA_SLOT_CHARA + 2; slot++) {
        ExtraMaterials::Entry& chara = m_ExtraMaterials->m_Entries[slot];
        chara.m_Specular = m_PeraCharaIndirectIntensity;
        chara.m_Direction = m_PeraCharaDirection;
        chara.m_HalfLambert = m_PeraCharaShadingType;
        chara.m_Intensity = m_PeraCharaLightingRatio * 0.01f;
        chara.m_UsesMask = true;
        chara.m_NoLighting = true;
        chara.m_Softness = m_PeraCharaSoftness;
        chara.m_Emission = m_PeraCharaAddColorParam;
        chara.m_HasEmission = m_PeraCharaEnableAddColorParam;
        chara.m_TransFsPow = m_PeraCharaDirectIntensity;
        chara.m_Alpha = m_PeraCharaDirectSpecularScale;
        chara.m_ColcorNo = 0;
    }

    // The items' extra materials. With "reduceSceneEV" the IBL colours are taken back by the
    // scene's exposure, and the non-metal exposure is relative to it. Under a black sun the
    // lighting ratio and the exposure only go half way from neutral.
    f32 sceneExposureBias = 0.0f;
    f32 exposure = 1.0f;
    if (m_ItemReduceSceneEV) {
        sceneExposureBias = 0.0f;
        sceneExposureBias = ReadExposureBias(sceneExposureBias, env, env != nullptr);
        exposure = exp2f(sceneExposureBias);
    }
    f32 inverseExposure = 1.0f / exposure;
    const DirectionalLight& sun = m_ManualSunEnable ? m_GlobalLight.m_Handle : m_BakeSunLight.m_Handle;
    f32 sunLuminance = vget_lane_f32(
        nn::util::neon::VectorDot(sun.m_Light->m_Color._v, nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f)), 0);
    f32 sunShare = sunLuminance > 1.1920929e-07f ? 1.0f : 0.5f;
    {
        ExtraMaterials::Entry& nonMetal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_NON_METAL];
        nonMetal.m_Intensity = Lerp(1.0f, m_ItemNonMetalBeautyLightingRatio * 0.01f, sunShare);
        nonMetal.m_Exposure = Lerp(0.0f, m_ItemNonMetalExposureOnUnlit - sceneExposureBias, sunShare);
        nonMetal.m_BloomMask = 1.0f;
    }
    {
        ExtraMaterials::Entry& metal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_METAL];
        metal.m_HasColor = true;
        metal.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemMetalIBLIntensity._v, inverseExposure));
        metal.m_ToGray = m_ItemMetalIBLToGray * 0.01f;
        metal.m_BloomMask = 1.0f;
        if (metal.m_Texture.empty()) {
            metal.m_Texture = "Env0_Specular-CC";
        }
    }
    {
        ExtraMaterials::Entry& coat = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_COAT];
        coat.m_HasColor = true;
        coat.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemCoatIBLIntensity._v, inverseExposure));
        coat.m_ToGray = m_ItemCoatIBLToGray * 0.01f;
        coat.m_BloomMask = 1.0f;
        if (coat.m_Texture.empty()) {
            coat.m_Texture = "Env0_Specular-CC";
        }
    }
    {
        ExtraMaterials::Entry& starstone = m_ExtraMaterials->m_Entries[EXTRA_SLOT_STARSTONE];
        starstone.m_HasColor = true;
        starstone.m_Color._v =
            nn::util::neon::VectorMaskW(vmulq_n_f32(nn::util::Vector3f::One()._v, inverseExposure));
        starstone.m_ToGray = 0.0f;
        starstone.m_BloomMask = 1.0f;
        if (starstone.m_Texture.empty()) {
            starstone.m_Texture = "StarStone_Metal_Specular-CC";
        }
        starstone.m_TransHdr = 0.0f;
    }
    {
        ExtraMaterials::Entry& starstone = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_STARSTONE];
        starstone.m_HasColor = true;
        starstone.m_Color._v =
            nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemStarstoneIBLIntensity._v, inverseExposure));
        starstone.m_ToGray = 0.0f;
        starstone.m_BloomMask = 1.0f;
        if (starstone.m_Texture.empty()) {
            starstone.m_Texture = "StarStone_Metal_Specular-CC";
        }
        starstone.m_TransHdr = 0.0f;
    }

    // The effects' extra materials (slots 18 to 20), the same way from the effect parameters.
    const EffectParamsSet* effect = m_EffectParams.get();
    nn::util::Vector3fType effectMetalIntensity = effect->m_MetalIBLIntensity;
    f32 effectExposureOnUnlit = effect->m_NonMetalExposureOnUnlit;
    s32 effectLightingRatio = effect->m_NonMetalBeautyLightingRatio;
    s32 effectMetalToGray = effect->m_MetalIBLToGray;
    if (effect->m_ReduceSceneEV) {
        sceneExposureBias = ReadExposureBias(sceneExposureBias, env, env != nullptr);
        inverseExposure = 1.0f / exp2f(sceneExposureBias);
    }
    f32 effectIntensity;
    f32 effectExposure;
    {
        ExtraMaterials::Entry& nonMetal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_NON_METAL];
        effectIntensity = Lerp(1.0f, effectLightingRatio * 0.01f, sunShare);
        nonMetal.m_Intensity = effectIntensity;
        effectExposure = Lerp(0.0f, effectExposureOnUnlit - sceneExposureBias, sunShare);
        nonMetal.m_Exposure = effectExposure;
        nonMetal.m_TransHdr = 0.0f;
        nonMetal.m_Softness = 0.2f;
    }
    {
        ExtraMaterials::Entry& metal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_METAL];
        metal.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(effectMetalIntensity._v, inverseExposure));
        metal.m_TransHdr = 0.0f;
        metal.m_HasColor = true;
        metal.m_Softness = 0.2f;
        metal.m_ToGray = effectMetalToGray * 0.01f;
    }
    {
        ExtraMaterials::Entry& other = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_OTHER];
        other.m_Intensity = effectIntensity;
        other.m_Exposure = effectExposure;
        other.m_TransHdr = 0.0f;
        other.m_Softness = 0.2f;
    }
    m_ExtraMaterials->update();
}

}  // namespace gfx
