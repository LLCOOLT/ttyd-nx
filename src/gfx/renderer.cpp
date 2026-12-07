// gfx::Renderer, which keeps the render objects in the order of their draw priorities.

#include <stdio.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>

#include "fs/manager.h"
#include "gfx/env2d_obj.h"
#include "gfx/env_obj.h"
#include "gfx/event_distortion_filter.h"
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

namespace {

// The extra material slots Renderer::calc fills (ExtraMaterials::m_Entries; provisional names).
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

// FAKE: hands the compare lambda back through a deduced return type, so that clang numbers it
// while the file is parsed: main numbers both sorts' lambdas ($_0, $_1) before add's deleter
// ($_2), as for element::MakeCompare.
template <class F>
auto MakeCompare(F&& compare) {
    return static_cast<F&&>(compare);
}

// The argument of EVENT_LIGHT_PROBES_LOADED when loadRenderParams sends it: the name of the
// set just loaded (the rest is zero; not traced further).
struct LightProbesLoadedArg {
    u8 pad_00[0x38] = {};
    std::string m_Name;  // 0x38
};

// The blends of RenderParamsBlend::calc, by member type (inlined).
f32 Lerp(f32 from, f32 to, f32 rate) {
    return from + rate * (to - from);
}
// A vector the same way, lane by lane.
float32x4_t VectorLerp(float32x4_t from, float32x4_t to, f32 rate) {
    return vaddq_f32(from, vmulq_n_f32(vsubq_f32(to, from), rate));
}
// An angle in degrees, the short way round (unless the blend is done).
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
s32 LerpInt(s32 from, s32 to, f32 rate) {
    return static_cast<s32>(static_cast<f32>(from) + rate * static_cast<f32>(to - from));
}
bool LerpBool(bool from, bool to, f32 rate) {
    return (from ? 1.0f : 0.0f) + rate * static_cast<f32>(to - from) != 0.0f;
}
// Down to a fifth of `from` by half way, then up to `to`.
f32 DipLerp(f32 from, f32 to, f32 rate) {
    if (rate < 0.5f) {
        return (rate * 2.0f * -0.8f + 1.0f) * from;
    }
    return ((rate - 0.5f) * 2.0f * 0.8f + 0.2f) * to;
}

// Whether the light probes of `place` exist in one of the probe search paths (inlined into
// Renderer::calc).
bool HasProbes(Manager& manager, const char* place) {
    if (place[0] == '\0') {
        return false;
    }
    std::shared_ptr<LightProbeManager> probes = manager.m_LightProbes;
    for (std::vector<std::string>::iterator it = probes->m_SearchPaths.begin(); it != probes->m_SearchPaths.end();
         ++it) {
        char path[0x100];
        snprintf(path, sizeof(path), "%s/%s.probe.header", it->c_str(), place);
        if (fs::g_Manager->exists(path)) {
            return true;
        }
    }
    return false;
}

// Copies `value` into `target`, or with `fetch` `target` into `value` (applyRenderParams, for
// each member it shares with an object).
template <class T>
void Sync(bool fetch, T& value, T& target) {
    if (fetch) {
        value = target;
    } else {
        target = value;
    }
}

// Copies the text `name` into the fixed-size string `value`, cut to fit.
template <size_t N>
void CopyName(char (&value)[N], const char* name) {
    strncpy(value, name, N);
    value[N - 1] = '\0';
}

// Reads or writes the fixed-size string `value` of `size` bytes as `name` (inlined into
// loadRenderParams for each string member). A missing name reads as empty.
void ExchangeString(ParamArchive& archive, const char* name, char* value, size_t size) {
    if (fs::ArchiveProperties::Property* property = archive.m_Property) {
        fs::ArchiveProperties::Value* entry = property->get(name, true, false);
        if (!archive.m_IsReading) {
            // The text is passed as the format, as the original does.
            entry->set(value);
        } else if (entry->m_Text.get() != nullptr) {
            strncpy(value, entry->m_Text.get(), size);
            value[size - 1] = '\0';
        } else {
            memset(value, 0, size);
        }
    } else if (ParamTable* table = archive.m_Table) {
        if (!archive.m_IsReading) {
            table->setString(name, value, size);
            return;
        }
        ParamTable::StringEntry* entry = table->findString(table->getHash(name));
        if (entry != nullptr) {
            strncpy(value, entry->m_Value, size);
            value[size - 1] = '\0';
        } else {
            memset(value, 0, size);
        }
    }
}

// The members of one category, as loadRenderParams exchanges them (inlined).
void ExchangeRenderParams(ParamArchive& archive, RenderParamsEntry& params) {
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
    archive.exchange("expFog_distFogStart", &params.m_ExpFogDistFogStart, params.m_ExpFogDistFogStart);
    archive.exchange("expFog_distFogEnd", &params.m_ExpFogDistFogEnd, params.m_ExpFogDistFogEnd);
    archive.exchange("expFog_distFogExp1", &params.m_ExpFogDistFogExp1, params.m_ExpFogDistFogExp1);
    archive.exchange("expFog_heightFogStart", &params.m_ExpFogHeightFogStart, params.m_ExpFogHeightFogStart);
    archive.exchange("expFog_heightFogEnd", &params.m_ExpFogHeightFogEnd, params.m_ExpFogHeightFogEnd);
    archive.exchange("expFog_heightFogExp1", &params.m_ExpFogHeightFogExp1, params.m_ExpFogHeightFogExp1);
    archive.exchange("expFog_intensity", &params.m_ExpFogIntensity, params.m_ExpFogIntensity);
    archive.exchange("expFog_color", &params.m_ExpFogColor, params.m_ExpFogColor);
    if (archive.m_IsReading) {
        params.m_ExpFogVisible = false;
    }
    if (archive.m_IsReading || params.m_ExpFogVisible) {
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
    archive.exchange("peraIndirectScale", &params.m_PeraIndirectScale, params.m_PeraIndirectScale);
    archive.exchange("peraCharaProbeShadowIntensity", &params.m_PeraCharaProbeShadowIntensity, params.m_PeraCharaProbeShadowIntensity);
    archive.exchange("peraEmission", &params.m_PeraEmission, params.m_PeraEmission);
    archive.exchange("peraIsHalfLambert", &params.m_PeraIsHalfLambert, params.m_PeraIsHalfLambert);
    archive.exchange("peraLightingRatio", &params.m_PeraLightingRatio, params.m_PeraLightingRatio);
    archive.exchange("peraCharaDirectScale", &params.m_PeraCharaDirectScale, params.m_PeraCharaDirectScale);
    archive.exchange("item_nonMetalBeautyLightingRatio", &params.m_ItemNonMetalBeautyLightingRatio, params.m_ItemNonMetalBeautyLightingRatio);
    archive.exchange("item_nonMetalExposureOnUnlit", &params.m_ItemNonMetalExposureOnUnlit, params.m_ItemNonMetalExposureOnUnlit);
    archive.exchange("item_metalIBLToGray", &params.m_ItemMetalIBLToGray, params.m_ItemMetalIBLToGray);
    archive.exchange("item_metalIBLIntensity", &params.m_ItemMetalIBLIntensity, params.m_ItemMetalIBLIntensity);
    archive.exchange("item_coatIBLToGray", &params.m_ItemCoatIBLToGray, params.m_ItemCoatIBLToGray);
    archive.exchange("item_coatIBLIntensity", &params.m_ItemCoatIBLIntensity, params.m_ItemCoatIBLIntensity);
    archive.exchange("item_starstoneIBLIntensity", &params.m_ItemStarstoneIBLIntensity, params.m_ItemStarstoneIBLIntensity);
    archive.exchange("item_reduceSceneEV", &params.m_ItemReduceSceneEV, params.m_ItemReduceSceneEV);
    archive.pushItemPrefix("tonemap");
    archive.exchange("maxBrightness", &params.m_TonemapMaxBrightness, params.m_TonemapMaxBrightness);
    archive.exchange("contrast", &params.m_TonemapContrast, params.m_TonemapContrast);
    archive.exchange("linearSectionStart", &params.m_TonemapLinearSectionStart, params.m_TonemapLinearSectionStart);
    archive.exchange("linearSectionLength", &params.m_TonemapLinearSectionLength, params.m_TonemapLinearSectionLength);
    archive.exchange("blackTightness", &params.m_TonemapBlackTightness, params.m_TonemapBlackTightness);
    archive.exchange("blackPedestal", &params.m_TonemapBlackPedestal, params.m_TonemapBlackPedestal);
    archive.exchange("exponent", &params.m_TonemapExponent, params.m_TonemapExponent);
    archive.popPrefix();
    archive.pushItemPrefix("ar");
    archive.exchange("enable", &params.m_ArEnable, params.m_ArEnable);
    archive.exchange("enableSsrImageShading", &params.m_ArEnableSsrImageShading, params.m_ArEnableSsrImageShading);
    archive.exchange((std::string("category_") + "player").c_str(), &params.m_ArCategoryPlayer, params.m_ArCategoryPlayer);
    archive.exchange((std::string("category_") + "npc").c_str(), &params.m_ArCategoryNpc, params.m_ArCategoryNpc);
    archive.exchange((std::string("category_") + "item").c_str(), &params.m_ArCategoryItem, params.m_ArCategoryItem);
    archive.exchange((std::string("category_") + "other").c_str(), &params.m_ArCategoryOther, params.m_ArCategoryOther);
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
    ExchangeString(archive, "subProbe", params.m_SubProbe, sizeof(params.m_SubProbe));
    ExchangeString(archive, "place", params.m_Place, sizeof(params.m_Place));
    ExchangeString(archive, "iblName_spec", params.m_IblNameSpec, sizeof(params.m_IblNameSpec));
    ExchangeString(archive, "iblName_diff", params.m_IblNameDiff, sizeof(params.m_IblNameDiff));
    ExchangeString(archive, "iblName_metal", params.m_IblNameMetal, sizeof(params.m_IblNameMetal));
}

}  // namespace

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

// 0x7100347da4 (DirectionalLight)
// 0x7100347fac (AmbientLight)
template <class T>
void OwnedLight<T>::create(const char* name) {
    std::shared_ptr<LightData> data = std::make_shared<LightData>();
    data->m_Type = T::TYPE;
    data->setName(name);
    m_Owner = data;
    this->m_Data = data;
    this->m_Light = data.get();
}

template struct OwnedLight<DirectionalLight>;
template struct OwnedLight<AmbientLight>;

// 0x7100349ee4
void Renderer::remove(const char* name) {
    m_Entries.erase(std::remove_if(m_Entries.begin(), m_Entries.end(),
                                   [name](const Entry& entry) { return strcmp(entry.m_Name, name) == 0; }),
                    m_Entries.end());
}

// 0x710034a38c
void Renderer::applyLightProbe(const RenderParamsEntry& params) {
    const char* name;
    if (params.m_Place[0] != '\0') {
        name = params.m_Place;
    } else if (strcmp(params.m_Category, "default") == 0) {
        name = m_DefaultLightProbeName.c_str();
    } else {
        return;
    }
    std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
    probes->load(1, name, std::vector<std::string>());
    m_LightProbeName.assign(name);
}

// 0x710034a498
void Renderer::applyIblTextures(const RenderParams& params) {
    EnvObj* env = find<EnvObj>("Environment");
    if (env == nullptr) {
        return;
    }
    if (params.m_IblNameSpec[0] != '\0') {
        env->loadCubeMap(params.m_IblNameSpec, 0);
    }
    if (params.m_IblNameDiff[0] != '\0') {
        env->loadCubeMap(params.m_IblNameDiff, 1);
    }
    if (params.m_IblNameMetal[0] != '\0') {
        env->loadCubeMap(params.m_IblNameMetal, 2);
    }
}

// 0x710034d214
void Renderer::sendEvent(s32 event, const void* arg) {
    bool sendToTarget = false;
    switch (event) {
    case EVENT_RESET_LIGHT_CAST_SHADOW:
        m_LightCastShadowMode = 0;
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
            const LightProbeManager::Header* header = probes->m_Header;
            if (header != nullptr) {
                red = header->m_SunColor[0];
                green = header->m_SunColor[1];
                blue = header->m_SunColor[2];
                for (s32 i = 0; i < header->m_ProbeCount; i++) {
                    const LightProbeManager::Probe* probe = probes->m_Probes[i].get();
                    if (probe->m_HasSun != 0) {
                        azimuth = probe->m_SunAzimuth;
                        altitude = probe->m_SunAltitude;
                        break;
                    }
                }
            }
        }
        if (m_BakeSunLight.isValid()) {
            m_BakeSunLight.m_Light->m_Azimuth = azimuth;
            m_BakeSunLight.m_Light->m_Altitude = altitude;
            m_BakeSunLight.m_Light->m_Direction = CalcLightDirection(azimuth, altitude);
        }
        if (m_BakeSunLight.isValid()) {
            m_BakeSunLight.m_Light->m_Color._v = nn::util::neon::VectorSetLanes(red, green, blue);
        }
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
    for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
        it->m_Obj->onEvent(event, arg);
    }
}

// 0x710034d528
std::shared_ptr<LightGroup> Renderer::createLightGroup(const char* name) {
    std::shared_ptr<LightGroup> group = std::make_shared<LightGroup>(name);
    m_LightGroups.emplace_back(group);
    return group;
}

// 0x710034d720
void Renderer::destroyLightGroup(const std::shared_ptr<LightGroup>& group) {
    struct IsGroup {
        const std::shared_ptr<LightGroup>& group;
        bool operator()(const std::shared_ptr<LightGroup>& g) const { return group == g; }
    };
    m_LightGroups.erase(std::remove_if(m_LightGroups.begin(), m_LightGroups.end(), IsGroup{group}),
                        m_LightGroups.end());
}

// 0x710034d8d4
bool Renderer::isVisible(u64 pass, const nn::g3d::Sphere& sphere) const {
    if (pass == PASS_CULL_SPHERE) {
        f32 radius = sphere.radius + m_CullSphere.radius;
        float32x4_t offset = vsubq_f32(sphere.center._v, m_CullSphere.center._v);
        return nn::util::neon::VectorLengthSquared(offset) < radius * radius;
    }
    return m_Views[pass].TestIntersection(sphere);
}

// 0x710034d928
bool Renderer::isVisible(u64 pass, const nn::g3d::Aabb& aabb, const nn::g3d::Sphere& sphere) const {
    if (pass == PASS_CULL_SPHERE) {
        f32 radius = sphere.radius + m_CullSphere.radius;
        float32x4_t offset = vsubq_f32(sphere.center._v, m_CullSphere.center._v);
        return nn::util::neon::VectorLengthSquared(offset) < radius * radius;
    }
    return m_Views[pass].TestIntersection(aabb);
}

// 0x710034d97c is the out-of-line copy of clearDrawCache (include/gfx/manager.h).

// 0x710034d9f8
void Renderer::bindMaterialBlock(CommandBuffer& buffer, const nn::g3d::MaterialObj& material, s32 bufferIndex) {
    const nn::gfx::Buffer* block = nullptr;
    if (material.IsBlockBufferValid() && material.GetMaterialBlockArray() != nullptr) {
        block = material.GetMaterialBlock(bufferIndex);
    }
    size_t thread = m_Manager->getDrawThreadIndex();
    if (m_UsesDrawCache[thread]) {
        if (block == nullptr || m_DrawCaches[thread].m_Bound[0] == block) {
            return;
        }
        m_DrawCaches[thread].m_Bound[0] = block;
    }
    if (material.IsBlockBufferValid()) {
        size_t size = material.GetMaterialBlockSize();
        nn::gfx::CommandBuffer& commands = buffer.current();
        nn::gfx::GpuAddress address;
        block->GetGpuAddress(&address);
        commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, size);
        commands.SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, size);
    }
}

// 0x710034db24
void Renderer::loadOptimization(const std::string& id) {
    m_OptimizationId = id;
    if (m_OptimizationId.empty()) {
        return;
    }
    m_DepthPrepassFlags = m_DepthPrepassFlags >> 32 << 32;
    struct {
        s32 kind;
        ParamArchive archive;
        fs::ArchiveProperties::Property* property;
        std::string name;
    } scope = {scene::StartupData::KIND_OTHER, {nullptr, nullptr, false}, nullptr, std::string()};
    ParamArchive& archive = scope.archive;
    {
        scene::StartupData::PropertyRef optimization =
            scene::g_StartupData->getProperty(scope.kind, "optimization", 12, true);
        scope.property = optimization.m_Property;
        scope.name = optimization.m_Name;
        if (scope.property != nullptr) {
            archive.m_Property = scope.property;
            archive.m_Table = nullptr;
            archive.m_IsReading = true;
        }
    }
    m_DepthPrepassFlags = m_DepthPrepassFlags >> 32 << 32;
    if (scope.property != nullptr) {
        u32 flags = 0;
        archive.exchange(m_OptimizationId.c_str(), &flags, 0);
        m_DepthPrepassFlags = flags;
    }
}

// 0x710034ddf0
void Renderer::startup() {
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        while (probes->m_Depth > 0) {
            probes->pop();
        }
        probes->reset(0);
    }
    for (s32 i = 0; i < 2; i++) {
        std::vector<fs::File*>& files = m_ParamsFiles[i];
        for (std::vector<fs::File*>::iterator it = files.begin(); it != files.end(); ++it) {
            (*it)->m_Manager->release(*it);
        }
        files.clear();
    }
    fs::ArchiveProperties::Property* saved = m_SavedEnvParams;
    m_ManualSunEnable = true;
    m_StartupFlags[0] = false;
    m_StartupFlags[1] = false;
    m_StartupFlags[2] = false;
    m_SavedEnvParams = nullptr;
    delete saved;
    m_OptimizationId.clear();
    m_SavedOptimizationId.clear();
    resetCharaSettings();
    resetItemSettings();
    m_ParamsFileIndex = 0;
    m_HasRenderParams = false;
}

// 0x710034e04c
bool Renderer::reloadRenderParams(const std::string& id, bool apply, bool resetEnv) {
    std::vector<fs::File*>& files = m_ParamsFiles[m_ParamsFileIndex];
    for (std::vector<fs::File*>::iterator it = files.begin(); it != files.end(); ++it) {
        (*it)->m_Manager->release(*it);
    }
    files.clear();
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

// 0x7100351e3c
void Renderer::setSubSettingPlaceState(std::string place, s32 state) {
    if (m_SubSettingPlaceStates.find(place) != m_SubSettingPlaceStates.end()) {
        m_SubSettingPlaceStates[place] = state;
    } else {
        m_SubSettingPlaceStates.emplace(place, state);
    }
}

// 0x7100350c78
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
    // TODO: main keeps the archive, the property and the name in one block above the property ref and
    // also stores the constant 2 at the bottom of it; the frame here comes out 24 bytes larger
    // (736 against 712) and the exchange calls take the archive from a different slot.
    ParamArchive archive = {nullptr, nullptr, false};
    fs::ArchiveProperties::Property* property = nullptr;
    std::string name;
    {
        scene::StartupData::PropertyRef chara =
            scene::g_StartupData->getProperty(scene::StartupData::KIND_CHARA, id, length, reset);
        property = chara.m_Property;
        name = chara.m_Name;
        if (property != nullptr) {
            archive.m_Property = property;
            archive.m_Table = nullptr;
            archive.m_IsReading = reset;
        }
    }
    if (property != nullptr) {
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
        m_CharaParamsId = name;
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

// 0x7100350f40
bool Renderer::changeItemParams(const char* id, size_t length, bool reset, bool other, bool tryOther) {
    if (tryOther && !scene::g_StartupData->hasProperty(scene::StartupData::KIND_ITEM, id, length)) {
        return false;
    }
    if (reset) {
        resetItemSettings();
        m_ItemParamsId.clear();
    }
    ParamArchive archive = {nullptr, nullptr, false};
    std::string name;
    {
        scene::StartupData::PropertyRef item =
            scene::g_StartupData->getProperty(scene::StartupData::KIND_ITEM, id, length, reset);
        name = item.m_Name;
        if (item.m_Property != nullptr) {
            archive.m_Property = item.m_Property;
            archive.m_Table = nullptr;
            archive.m_IsReading = reset;
        }
    }
    if (archive.m_Property != nullptr || archive.m_Table != nullptr) {
        archive.pushPrefix("0");
        bool useSubSetting = other ? false : m_ItemUseSubSetting;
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
        if (!other) {
            m_ItemUseSubSetting = useSubSetting;
        }
        archive.popPrefix();
        m_ItemParamsId = name;
    }
    if (reset && m_SubParamsFrom != nullptr && strcmp(m_SubParamsFrom->m_Category, "default") == 0) {
        m_CurrentParams->m_IsLoaded = false;
        applyRenderParams(*m_CurrentParams, true, true);
    }
    // TODO: the tail after the exchanges (0x7100350f40 +0x340..) also sets m_ItemSubSettingApplied;
    // not traced.
    m_ItemSubSettingApplied = m_ItemUseSubSetting;
    return true;
}

// 0x710035133c
bool Renderer::changeSubRenderParams(std::string id, s32 mode, s32 ease, f32 sec) {
    bool loaded = m_HasRenderParams;
    if (!loaded) {
        return false;
    }
    const RenderParamsEntry* next;
    {
        std::string category = id;
        next = findParams(category.c_str());
    }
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
        if (probes->m_Header != nullptr) {
            const LightProbeManager::Header* header = probes->getLevelHeader();
            red = header->m_SunColor[0];
            green = header->m_SunColor[1];
            blue = header->m_SunColor[2];
        }
    }
    if (m_BakeSunLight.isValid()) {
        m_BakeSunLight.m_Light->m_Color._v = nn::util::neon::VectorSetLanes(red, green, blue);
    }
    m_SubBlendState = 0;
    return loaded;
}

// 0x710035181c
bool Renderer::changeSubRenderParamsDirect(std::string id, bool noFinish, f32 rate) {
    bool loaded = m_HasRenderParams;
    if (loaded) {
        const RenderParamsEntry* target;
        {
            std::string category = id;
            target = findParams(category.c_str());
        }
        applyIblTextures(rate >= 0.5f ? *target : *m_SubParamsTo);
        const RenderParamsEntry* from = m_SubParamsTo;
        RenderParamsBlend blend;
        if (rate >= 1.0f && !noFinish) {
            m_SubParamsTo = target;
            m_SubParamsFrom = target;
        }
        blend.m_From = from;
        blend.m_To = target;
        blend.m_Rate = rate;
        applyRenderParams(*blend.calc(false), false, false);
    }
    return loaded;
}

// 0x7100351be0
bool Renderer::changeSubRenderParamsByPlace(std::string place, f32 sec) {
    if (!m_HasRenderParams) {
        return false;
    }
    std::string key = place;
    const std::map<std::string, s32>& states = m_SubSettingPlaceStates;
    std::map<std::string, s32>::const_iterator state = states.find(key);
    s32 wanted = state != states.end() ? state->second : 0;
    s32 count = 0;
    for (size_t i = 0; i < m_Params.size(); i++) {
        if (key == m_Params[i].m_Place) {
            if (count == wanted) {
                return changeSubRenderParams(std::string(m_Params[i].m_Category), 0, 0, sec);
            }
            count++;
        }
    }
    return false;
}

// 0x7100351fa8
void Renderer::changeGridLightProbe(const char* id, size_t length) {
    if (!m_HasRenderParams) {
        return;
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->load(1, id, std::vector<std::string>());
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
        if (probes->m_Header != nullptr) {
            const LightProbeManager::Header* header = probes->getLevelHeader();
            red = header->m_SunColor[0];
            green = header->m_SunColor[1];
            blue = header->m_SunColor[2];
        }
    }
    if (m_BakeSunLight.isValid()) {
        m_BakeSunLight.m_Light->m_Color._v = nn::util::neon::VectorSetLanes(red, green, blue);
    }
}

// 0x710035226c
void Renderer::clearOtherRenderParams() {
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
    params->m_HashedKeys = false;
    fs::ArchiveProperties::Property* previous = m_SavedEnvParams;
    m_SavedEnvParams = params;
    delete previous;
    exchangeEnvParams(m_SavedEnvParams, false);
    m_SavedParams.assign(m_Params.begin(), m_Params.end());
    m_SavedSubParamsTo = m_SubParamsTo;
    m_SavedSubSettingPlaceStates = std::move(m_SubSettingPlaceStates);
    m_SubSettingPlaceStates.clear();
    // FAKE: the self-assignment test is probably RenderParams::operator='s (a header of 800 includers).
    const RenderParamsEntry* current = m_CurrentParams;
    if (m_SavedCurrentParams != current) {
        *m_SavedCurrentParams = *current;
    }
    std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
    probes->m_Depth = std::min(probes->m_Depth + 1, 1);
}

// 0x71003524dc
void Renderer::endOtherRenderParams() {
    if (!m_HasRenderParams || m_SavedOptimizationId.empty()) {
        return;
    }
    if (m_SavedEnvParams == nullptr) {
        scene::StartupData::PropertyRef env = scene::g_StartupData->getProperty(
            scene::StartupData::KIND_RENDER_PARAMS, m_SavedOptimizationId.c_str(), m_SavedOptimizationId.size(), true);
        if (env.m_Property != nullptr) {
            exchangeEnvParams(env.m_Property, true);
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
    // FAKE: as in clearOtherRenderParams.
    const RenderParamsEntry* saved = m_SavedCurrentParams;
    if (m_CurrentParams != saved) {
        *m_CurrentParams = *saved;
    }
    if (m_SavedOptimizationId.empty()) {
        if (m_SavedEnvParams != nullptr) {
            exchangeEnvParams(m_SavedEnvParams, true);
        }
        return;
    }
    // The sub probes of the saved categories, each once.
    m_SubProbeNames.clear();
    for (std::vector<RenderParamsEntry>::iterator it = m_SavedParams.begin(); it != m_SavedParams.end(); ++it) {
        if (it->m_SubProbe[0] != '\0') {
            m_SubProbeNames.emplace_back(it->m_SubProbe);
        }
    }
    std::sort(m_SubProbeNames.begin(), m_SubProbeNames.end());
    m_SubProbeNames.erase(std::unique(m_SubProbeNames.begin(), m_SubProbeNames.end()), m_SubProbeNames.end());
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->load(true, m_SavedLightProbeName.c_str(), std::vector<std::string>());
    }
    m_Params.assign(m_SavedParams.begin(), m_SavedParams.end());
    if (m_SavedSubParamsTo != nullptr) {
        m_SubSettingPlaceStates = std::move(m_SavedSubSettingPlaceStates);
        changeSubRenderParams(std::string(m_SavedSubParamsTo->m_Category), 1, 0, 0.0f);
        m_SavedSubParamsTo = nullptr;
    }
    m_SavedSubSettingPlaceStates.clear();
    if (m_SavedEnvParams != nullptr) {
        exchangeEnvParams(m_SavedEnvParams, true);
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

// Whether the render object `obj` at draw priority `priority` takes part in this frame's draw:
// it is not hidden and its range of priorities is enabled (inlined into each loop of draw).
bool Renderer::isDrawnAt(const RenderObj* obj, s32 priority) const {
    bool drawn = !obj->isHidden();
    if ((m_Manager->m_StartupMask & 1) == 0) {
        drawn = static_cast<u32>(priority - 0x20) > 0x6f && drawn;
    }
    bool late = priority > 0xdf ? priority > 0xef && drawn : drawn;
    if ((m_Manager->m_StartupMask & 2) == 0) {
        drawn = late;
    }
    if (!m_StartupSwitches[1] && priority > 0x6f) {
        if (priority < 0x80) {
            drawn = false;
        } else if (priority < 0x90) {
        } else if (priority < 0xa0) {
            drawn = false;
        } else if (priority >= 0xb0) {
            drawn = priority > 0xbf && drawn;
        }
    }
    return drawn;
}

// 0x710034909c
void Renderer::draw(CommandBuffer& buffer) {
    m_HasDepthShadow = false;
    m_HasDepthShadowNonBase = false;
    m_DrawFlags[0] = false;
    m_DrawFlags[1] = false;
    nn::gfx::CommandBuffer& commands = buffer.current();

    nn::gfx::GpuAddress address;
    m_ConstantBuffers[m_ConstantsCurrent].GetGpuAddress(&address);
    commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Vertex, address, 0x400);
    commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Pixel, address, 0x400);
    commands.SetConstantBuffer(1, nn::gfx::ShaderStage_Compute, address, 0x400);
    m_ExtraMaterials->m_Buffer.getGpuAddress(&address);
    commands.SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Vertex, address, m_ExtraMaterials->getSize());
    m_ExtraMaterials->m_Buffer.getGpuAddress(&address);
    commands.SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, m_ExtraMaterials->getSize());
    m_ExtraMaterials->m_Buffer.getGpuAddress(&address);
    commands.SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Compute, address, m_ExtraMaterials->getSize());
    if (!m_IsDummyTargetCleared) {
        commands.ClearColor(&m_DummyTarget->m_Targets[0], 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        m_IsDummyTargetCleared = true;
    }
    nn::gfx::DescriptorSlot texture = m_DummyTextureSlot;
    nn::gfx::DescriptorSlot sampler = m_DummySamplerSlot;
    for (s32 i = 0; i < 0x20; i++) {
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Vertex, texture, sampler);
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Pixel, texture, sampler);
        commands.SetTextureAndSampler(i, nn::gfx::ShaderStage_Compute, texture, sampler);
    }

    u64 prepassMask = m_Manager->m_IsDocked ? 1 : 2;
    u64 prepassFlags = m_DepthPrepassFlags;
    bool parallel = (m_Manager->m_UpdateFlags & 2) != 0;
    for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
        RenderObj* obj = it->m_Obj.get();
        bool drawn = isDrawnAt(obj, it->m_Priority);
        if (obj->m_IsShown && m_FirstDrawPriority <= it->m_Priority && drawn) {
            obj->prepareDraw();
        }
    }
    if ((prepassMask & prepassFlags) == 0 && parallel) {
        // The objects with their own command buffers record them on the worker threads.
        for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
            RenderObj* obj = it->m_Obj.get();
            bool drawn = isDrawnAt(obj, it->m_Priority);
            if (obj->m_IsShown && m_FirstDrawPriority <= it->m_Priority && drawn && obj->m_CommandBuffer != nullptr &&
                !obj->m_NoDrawTask) {
                obj->makeDrawTask();
            }
        }
        g_TaskManager->kick();
    }

    bool reachedFilters = false;
    for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
        RenderObj* obj = it->m_Obj.get();
        s32 priority = it->m_Priority;
        bool drawn = isDrawnAt(obj, priority);
        if (!reachedFilters && priority > 0xe7) {
            // The event target draws once, before the first filter.
            m_EventTarget->draw(buffer);
            reachedFilters = true;
        }
        drawn = obj->m_IsShown && m_FirstDrawPriority <= priority && drawn;
        if (!drawn && obj->m_SkipsHidden) {
            continue;
        }
        if (!drawn) {
            obj->drawHidden(buffer);
        } else if (obj->m_IsDrawn) {
            commands.CallCommandBuffer(&obj->m_CommandBuffer->current());
            obj->drawPost(buffer);
            obj->m_IsDrawn = false;
            obj->m_IsDrawDone = true;
        } else {
            obj->draw(buffer);
        }
    }
}

// 0x71003503d0
void Renderer::exchangeEnvParams(fs::ArchiveProperties::Property* property, bool reset) {
    ParamArchive archive = {nullptr, nullptr, false};
    if (property != nullptr) {
        archive.m_Property = property;
        archive.m_Table = nullptr;
        if (reset) {
            m_ManualSunEnable = true;
            m_DynamicShadowEnable = true;
            m_StartupFlags[2] = false;
            m_EnablesAfterReflection = true;
            m_AfterReflectionSsrImageShading = true;
            m_AfterReflectionCategories[0] = true;
            m_AfterReflectionCategories[1] = true;
            m_AfterReflectionCategories[2] = false;
            m_AfterReflectionCategories[3] = true;
            for (s32 i = 0; i < 4; i++) {
                m_SpecularGroupIntensity[i] = 1.0f;
            }
            m_DisablePlayerSil = false;
            m_DistributeEffectFixPreModel = false;
            m_SpecularGroupToGray[0] = 0.0f;
            m_SpecularGroupToGray[1] = 0.0f;
            m_EventShadowLightEnable = false;
            m_BakeSunIntensityMultiplier._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
            m_EventShadowLight.m_Owner->m_Azimuth = 225.0f;
            m_EventShadowLight.m_Owner->m_Altitude = 45.0f;
            // TODO: the default colour is the constant at 0x7100c36850.
            m_EventShadowLight.m_Owner->m_Color._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
            m_EnablesDarkFlame = false;
        }
        archive.m_IsReading = reset;
    }

    archive.pushPrefix("after_ref");
    archive.exchange("enable", &m_EnablesAfterReflection, m_EnablesAfterReflection);
    archive.exchange("ssrImageShading", &m_AfterReflectionSsrImageShading, m_AfterReflectionSsrImageShading);
    archive.pushItemPrefix("category");
    archive.exchange("player", &m_AfterReflectionCategories[0], m_AfterReflectionCategories[0]);
    archive.exchange("npc", &m_AfterReflectionCategories[1], m_AfterReflectionCategories[1]);
    archive.exchange("item", &m_AfterReflectionCategories[2], m_AfterReflectionCategories[2]);
    archive.exchange("other", &m_AfterReflectionCategories[3], m_AfterReflectionCategories[3]);
    archive.popPrefix();
    archive.popPrefix();

    archive.pushItemPrefix("env");
    archive.exchange("manualSunEnable", &m_ManualSunEnable, m_ManualSunEnable);
    archive.exchange("bakeSunIntensityMultiplier", &m_BakeSunIntensityMultiplier, m_BakeSunIntensityMultiplier);
    archive.exchange("specularGroupIntensity0", &m_SpecularGroupIntensity[0], m_SpecularGroupIntensity[0]);
    archive.exchange("specularGroupIntensity1", &m_SpecularGroupIntensity[1], m_SpecularGroupIntensity[1]);
    archive.exchange("specularGroupIntensity2", &m_SpecularGroupIntensity[2], m_SpecularGroupIntensity[2]);
    archive.exchange("specularGroupIntensity3", &m_SpecularGroupIntensity[3], m_SpecularGroupIntensity[3]);
    archive.exchange("specularGroupToGray0", &m_SpecularGroupToGray[0], m_SpecularGroupToGray[0]);
    archive.exchange("specularGroupToGray1", &m_SpecularGroupToGray[1], m_SpecularGroupToGray[1]);
    // The probe follow settings go through locals: a reset reads them from zero.
    s32 followFlag = reset ? 0 : static_cast<s32>(m_ProbeFollowFlags);
    s32 followChannel = reset ? 0 : m_ProbeFollowMode;
    archive.exchange("probeBaseOffsetFollowFlag", &followFlag, followFlag);
    archive.exchange("probeFollowChannel", &followChannel, followChannel);
    archive.exchange("dynamicShadowEnable", &m_DynamicShadowEnable, m_DynamicShadowEnable);
    if (archive.m_IsReading || m_EnablesDarkFlame) {
        archive.exchange("darkFrameEnable", &m_EnablesDarkFlame, m_EnablesDarkFlame);
    }
    if (reset) {
        m_ProbeFollowFlags = followFlag & 7;
        m_ProbeFollowMode = followChannel;
        m_LightProbeBaseOffset = nn::util::Vector3f::ConstantZero;
    }
    archive.popPrefix();

    archive.pushItemPrefix("event");
    archive.exchange("shadowLightEnable", &m_EventShadowLightEnable, m_EventShadowLightEnable);
    LightData* shadowLight = m_EventShadowLight.m_Owner.get();
    archive.exchange("shadowLightAzimuth", &shadowLight->m_Azimuth, shadowLight->m_Azimuth);
    archive.exchange("shadowLightAltitude", &shadowLight->m_Altitude, shadowLight->m_Altitude);
    archive.exchange("shadowLightColor", &shadowLight->m_Color, shadowLight->m_Color);
    if (reset && m_EventShadowLight.isValid()) {
        f32 azimuth = m_EventShadowLight.m_Owner->m_Azimuth;
        f32 altitude = m_EventShadowLight.m_Owner->m_Altitude;
        m_EventShadowLight.m_Light->m_Azimuth = azimuth;
        m_EventShadowLight.m_Light->m_Altitude = altitude;
        m_EventShadowLight.m_Light->m_Direction = CalcLightDirection(azimuth, altitude);
    }
    archive.popPrefix();

    archive.pushItemPrefix("etc");
    archive.exchange("disablePlayerSil", &m_DisablePlayerSil, m_DisablePlayerSil);
    archive.exchange("distributeEffectFixPreModel", &m_DistributeEffectFixPreModel, m_DistributeEffectFixPreModel);
    archive.popPrefix();
}

// 0x710034bda4
// The members are blended in main's order (not the layout's); the bloom and fog flags are the
// end's. TODO: stays U: main reads m_From, m_To and m_Rate again before m_SsrColorIntensityLinearRatio
// (and m_To before m_EnableCustomBloom), which ours keeps from the first reads.
const RenderParams* RenderParamsBlend::calc(bool dipIndirect) {
    const RenderParams& from = *m_From;
    const RenderParams& to = *m_To;
    f32 rate = m_Rate;
    m_BakeSunIntensityMultiplier._v = VectorLerp(from.m_BakeSunIntensityMultiplier._v, to.m_BakeSunIntensityMultiplier._v, rate);
    m_GlobalLightColor._v = VectorLerp(from.m_GlobalLightColor._v, to.m_GlobalLightColor._v, rate);
    m_GlobalLightAzimuth = LerpAngle(from.m_GlobalLightAzimuth, to.m_GlobalLightAzimuth, rate);
    m_GlobalLightAltitude = Lerp(from.m_GlobalLightAltitude, to.m_GlobalLightAltitude, rate);
    m_GlobalLightAmbient._v = VectorLerp(from.m_GlobalLightAmbient._v, to.m_GlobalLightAmbient._v, rate);
    m_GlobalLightSpecAmbient._v = VectorLerp(from.m_GlobalLightSpecAmbient._v, to.m_GlobalLightSpecAmbient._v, rate);
    m_GlobalLightDiffIblIntensity._v = VectorLerp(from.m_GlobalLightDiffIblIntensity._v, to.m_GlobalLightDiffIblIntensity._v, rate);
    m_GlobalLightMetalIblIntensity._v = VectorLerp(from.m_GlobalLightMetalIblIntensity._v, to.m_GlobalLightMetalIblIntensity._v, rate);
    m_IndirectIntensity = dipIndirect ? DipLerp(from.m_IndirectIntensity, to.m_IndirectIntensity, rate) : Lerp(from.m_IndirectIntensity, to.m_IndirectIntensity, rate);
    m_IndirectSaturation = Lerp(from.m_IndirectSaturation, to.m_IndirectSaturation, rate);
    m_ProbeShadowIntensity = Lerp(from.m_ProbeShadowIntensity, to.m_ProbeShadowIntensity, rate);
    m_ProbeShadowIntensityAsBright = LerpBool(from.m_ProbeShadowIntensityAsBright, to.m_ProbeShadowIntensityAsBright, rate);
    m_ProbeShadowEnhanceLow = Lerp(from.m_ProbeShadowEnhanceLow, to.m_ProbeShadowEnhanceLow, rate);
    m_ProbeShadowEnhanceHigh = Lerp(from.m_ProbeShadowEnhanceHigh, to.m_ProbeShadowEnhanceHigh, rate);
    m_DynamicShadowMulBakeShadowRatio = Lerp(from.m_DynamicShadowMulBakeShadowRatio, to.m_DynamicShadowMulBakeShadowRatio, rate);
    m_ShadowCorrectBrightScale = Lerp(from.m_ShadowCorrectBrightScale, to.m_ShadowCorrectBrightScale, rate);
    m_ShadowCorrectBrightBegin = Lerp(from.m_ShadowCorrectBrightBegin, to.m_ShadowCorrectBrightBegin, rate);
    m_HighLuminanceIntensity = Lerp(from.m_HighLuminanceIntensity, to.m_HighLuminanceIntensity, rate);
    m_HighLuminanceBufferLevel = LerpInt(from.m_HighLuminanceBufferLevel, to.m_HighLuminanceBufferLevel, rate);
    m_SunShadowDarkness = Lerp(from.m_SunShadowDarkness, to.m_SunShadowDarkness, rate);
    m_SunShadowEnable = LerpBool(from.m_SunShadowEnable, to.m_SunShadowEnable, rate);
    m_AoMixAlbedo = Lerp(from.m_AoMixAlbedo, to.m_AoMixAlbedo, rate);
    m_GlobalExposureBias = Lerp(from.m_GlobalExposureBias, to.m_GlobalExposureBias, rate);
    m_SpecIblExposure = Lerp(from.m_SpecIblExposure, to.m_SpecIblExposure, rate);
    m_DiffIblExposure = Lerp(from.m_DiffIblExposure, to.m_DiffIblExposure, rate);
    m_MetalIblExposure = Lerp(from.m_MetalIblExposure, to.m_MetalIblExposure, rate);
    m_IblRotateH = LerpAngle(from.m_IblRotateH, to.m_IblRotateH, rate);
    m_IblRotateV = LerpAngle(from.m_IblRotateV, to.m_IblRotateV, rate);
    m_IblRotateHMetal = LerpAngle(from.m_IblRotateHMetal, to.m_IblRotateHMetal, rate);
    m_IblRotateVMetal = LerpAngle(from.m_IblRotateVMetal, to.m_IblRotateVMetal, rate);
    m_PeraIndirectScale = Lerp(from.m_PeraIndirectScale, to.m_PeraIndirectScale, rate);
    m_PeraCharaProbeShadowIntensity = Lerp(from.m_PeraCharaProbeShadowIntensity, to.m_PeraCharaProbeShadowIntensity, rate);
    m_PeraEmission = Lerp(from.m_PeraEmission, to.m_PeraEmission, rate);
    m_PeraIsHalfLambert = Lerp(from.m_PeraIsHalfLambert, to.m_PeraIsHalfLambert, rate);
    m_PeraLightingRatio = LerpInt(from.m_PeraLightingRatio, to.m_PeraLightingRatio, rate);
    m_PeraCharaDirectScale = Lerp(from.m_PeraCharaDirectScale, to.m_PeraCharaDirectScale, rate);
    m_ItemNonMetalBeautyLightingRatio = LerpInt(from.m_ItemNonMetalBeautyLightingRatio, to.m_ItemNonMetalBeautyLightingRatio, rate);
    m_ItemNonMetalExposureOnUnlit = Lerp(from.m_ItemNonMetalExposureOnUnlit, to.m_ItemNonMetalExposureOnUnlit, rate);
    m_ItemMetalIBLToGray = LerpInt(from.m_ItemMetalIBLToGray, to.m_ItemMetalIBLToGray, rate);
    m_ItemMetalIBLIntensity._v = VectorLerp(from.m_ItemMetalIBLIntensity._v, to.m_ItemMetalIBLIntensity._v, rate);
    m_ItemCoatIBLToGray = LerpInt(from.m_ItemCoatIBLToGray, to.m_ItemCoatIBLToGray, rate);
    m_ItemCoatIBLIntensity._v = VectorLerp(from.m_ItemCoatIBLIntensity._v, to.m_ItemCoatIBLIntensity._v, rate);
    m_ItemStarstoneIBLIntensity._v = VectorLerp(from.m_ItemStarstoneIBLIntensity._v, to.m_ItemStarstoneIBLIntensity._v, rate);
    m_ItemReduceSceneEV = LerpBool(from.m_ItemReduceSceneEV, to.m_ItemReduceSceneEV, rate);
    m_TonemapMaxBrightness = Lerp(from.m_TonemapMaxBrightness, to.m_TonemapMaxBrightness, rate);
    m_TonemapContrast = Lerp(from.m_TonemapContrast, to.m_TonemapContrast, rate);
    m_TonemapLinearSectionStart = Lerp(from.m_TonemapLinearSectionStart, to.m_TonemapLinearSectionStart, rate);
    m_TonemapLinearSectionLength = Lerp(from.m_TonemapLinearSectionLength, to.m_TonemapLinearSectionLength, rate);
    m_TonemapBlackTightness = Lerp(from.m_TonemapBlackTightness, to.m_TonemapBlackTightness, rate);
    m_TonemapBlackPedestal = Lerp(from.m_TonemapBlackPedestal, to.m_TonemapBlackPedestal, rate);
    m_TonemapExponent = Lerp(from.m_TonemapExponent, to.m_TonemapExponent, rate);
    m_ArEnable = LerpBool(from.m_ArEnable, to.m_ArEnable, rate);
    m_ArEnableSsrImageShading = LerpBool(from.m_ArEnableSsrImageShading, to.m_ArEnableSsrImageShading, rate);
    m_ArCategoryPlayer = LerpBool(from.m_ArCategoryPlayer, to.m_ArCategoryPlayer, rate);
    m_ArCategoryNpc = LerpBool(from.m_ArCategoryNpc, to.m_ArCategoryNpc, rate);
    m_ArCategoryItem = LerpBool(from.m_ArCategoryItem, to.m_ArCategoryItem, rate);
    m_ArCategoryOther = LerpBool(from.m_ArCategoryOther, to.m_ArCategoryOther, rate);
    m_SsrColorRange = Lerp(from.m_SsrColorRange, to.m_SsrColorRange, rate);
    m_SsrMaxTickness = Lerp(from.m_SsrMaxTickness, to.m_SsrMaxTickness, rate);
    m_SsrMaxTicknessLong = Lerp(from.m_SsrMaxTicknessLong, to.m_SsrMaxTicknessLong, rate);
    m_SsrNormalYThreshold = Lerp(from.m_SsrNormalYThreshold, to.m_SsrNormalYThreshold, rate);
    m_SsrRayZThreshold = Lerp(from.m_SsrRayZThreshold, to.m_SsrRayZThreshold, rate);
    m_SsrRayMaxLength = Lerp(from.m_SsrRayMaxLength, to.m_SsrRayMaxLength, rate);
    m_SsrRayMaxLength2 = Lerp(from.m_SsrRayMaxLength2, to.m_SsrRayMaxLength2, rate);
    m_SsrBufferDiv = LerpInt(from.m_SsrBufferDiv, to.m_SsrBufferDiv, rate);
    m_SsrBufferDivY = LerpInt(from.m_SsrBufferDivY, to.m_SsrBufferDivY, rate);
    m_SsrSkipSunSpecular = LerpBool(from.m_SsrSkipSunSpecular, to.m_SsrSkipSunSpecular, rate);
    m_SsrPrevOtherReflection = LerpBool(from.m_SsrPrevOtherReflection, to.m_SsrPrevOtherReflection, rate);
    m_SsrOnlyIBL = LerpBool(from.m_SsrOnlyIBL, to.m_SsrOnlyIBL, rate);
    m_SsrBaseBlurMin = Lerp(from.m_SsrBaseBlurMin, to.m_SsrBaseBlurMin, rate);
    m_SsrBaseBlurMax = Lerp(from.m_SsrBaseBlurMax, to.m_SsrBaseBlurMax, rate);
    m_SsrIncBlurPer1cm = Lerp(from.m_SsrIncBlurPer1cm, to.m_SsrIncBlurPer1cm, rate);
    m_SsrBlurSizeMax = Lerp(from.m_SsrBlurSizeMax, to.m_SsrBlurSizeMax, rate);
    m_SsrBlurSampleCountMax = LerpInt(from.m_SsrBlurSampleCountMax, to.m_SsrBlurSampleCountMax, rate);
    m_SsrRayMaxLengthShort = Lerp(from.m_SsrRayMaxLengthShort, to.m_SsrRayMaxLengthShort, rate);
    m_SsrRayThicknessShort = Lerp(from.m_SsrRayThicknessShort, to.m_SsrRayThicknessShort, rate);
    m_SsrRayMaxLengthLong = Lerp(from.m_SsrRayMaxLengthLong, to.m_SsrRayMaxLengthLong, rate);
    m_SsrRayThicknessLong = Lerp(from.m_SsrRayThicknessLong, to.m_SsrRayThicknessLong, rate);
    m_SsrRayMaxLengthSide = Lerp(from.m_SsrRayMaxLengthSide, to.m_SsrRayMaxLengthSide, rate);
    m_SsrColorIntensityBegin = Lerp(from.m_SsrColorIntensityBegin, to.m_SsrColorIntensityBegin, rate);
    m_SsrColorIntensityEnd = Lerp(from.m_SsrColorIntensityEnd, to.m_SsrColorIntensityEnd, rate);
    m_SsrColorIntensityDistance = Lerp(from.m_SsrColorIntensityDistance, to.m_SsrColorIntensityDistance, rate);
    m_SsrColorIntensityLinearRatio = Lerp(from.m_SsrColorIntensityLinearRatio, to.m_SsrColorIntensityLinearRatio, rate);
    m_SsrColorIntensityCharaEnable = LerpBool(from.m_SsrColorIntensityCharaEnable, to.m_SsrColorIntensityCharaEnable, rate);
    m_SsrColorIntensityCharaBegin = Lerp(from.m_SsrColorIntensityCharaBegin, to.m_SsrColorIntensityCharaBegin, rate);
    m_SsrColorIntensityCharaEnd = Lerp(from.m_SsrColorIntensityCharaEnd, to.m_SsrColorIntensityCharaEnd, rate);
    m_SsrColorIntensityCharaDistance = Lerp(from.m_SsrColorIntensityCharaDistance, to.m_SsrColorIntensityCharaDistance, rate);
    m_SsrDirectColorRatio = Lerp(from.m_SsrDirectColorRatio, to.m_SsrDirectColorRatio, rate);
    m_SsrSideFaceBrightness = Lerp(from.m_SsrSideFaceBrightness, to.m_SsrSideFaceBrightness, rate);
    m_SsrHideShortStep = LerpInt(from.m_SsrHideShortStep, to.m_SsrHideShortStep, rate);
    m_SsrStrideNearLength = Lerp(from.m_SsrStrideNearLength, to.m_SsrStrideNearLength, rate);
    m_SsrStrideShort = Lerp(from.m_SsrStrideShort, to.m_SsrStrideShort, rate);
    m_SsrStrideLong = Lerp(from.m_SsrStrideLong, to.m_SsrStrideLong, rate);
    m_SsrStartStep = Lerp(from.m_SsrStartStep, to.m_SsrStartStep, rate);
    m_SsrStepLoopLimit = LerpInt(from.m_SsrStepLoopLimit, to.m_SsrStepLoopLimit, rate);
    m_SsrLengthFadeShort = Lerp(from.m_SsrLengthFadeShort, to.m_SsrLengthFadeShort, rate);
    m_SsrLengthFadeLong = Lerp(from.m_SsrLengthFadeLong, to.m_SsrLengthFadeLong, rate);
    m_SsrScreenFadeRange = Lerp(from.m_SsrScreenFadeRange, to.m_SsrScreenFadeRange, rate);
    m_SsrScreenEndCorrect = Lerp(from.m_SsrScreenEndCorrect, to.m_SsrScreenEndCorrect, rate);
    m_SsrArCharaUse = LerpBool(from.m_SsrArCharaUse, to.m_SsrArCharaUse, rate);
    m_SsrArCharaLength = Lerp(from.m_SsrArCharaLength, to.m_SsrArCharaLength, rate);
    m_SsrArCharaLengthHeightScale = Lerp(from.m_SsrArCharaLengthHeightScale, to.m_SsrArCharaLengthHeightScale, rate);
    m_SsrMrefRayMaxLength = Lerp(from.m_SsrMrefRayMaxLength, to.m_SsrMrefRayMaxLength, rate);
    m_SsrMrefLengthFade = Lerp(from.m_SsrMrefLengthFade, to.m_SsrMrefLengthFade, rate);
    m_SsrMrefBaseAlpha = Lerp(from.m_SsrMrefBaseAlpha, to.m_SsrMrefBaseAlpha, rate);
    m_SsrMrefShadowIntensity = Lerp(from.m_SsrMrefShadowIntensity, to.m_SsrMrefShadowIntensity, rate);
    m_SsrMrefColorIntensityBegin = Lerp(from.m_SsrMrefColorIntensityBegin, to.m_SsrMrefColorIntensityBegin, rate);
    m_SsrMrefColorIntensityEnd = Lerp(from.m_SsrMrefColorIntensityEnd, to.m_SsrMrefColorIntensityEnd, rate);
    m_SsrMrefColorIntensityDistance = Lerp(from.m_SsrMrefColorIntensityDistance, to.m_SsrMrefColorIntensityDistance, rate);
    m_SsrMrefColorIntensityChara = Lerp(from.m_SsrMrefColorIntensityChara, to.m_SsrMrefColorIntensityChara, rate);
    m_SsrOnlyImageMipOfs = Lerp(from.m_SsrOnlyImageMipOfs, to.m_SsrOnlyImageMipOfs, rate);
    m_SsrOnlyImageMipScale = Lerp(from.m_SsrOnlyImageMipScale, to.m_SsrOnlyImageMipScale, rate);
    m_SsrOnlyImageCharaMipOfs = Lerp(from.m_SsrOnlyImageCharaMipOfs, to.m_SsrOnlyImageCharaMipOfs, rate);
    m_SsrOnlyImageCharaMipScale = Lerp(from.m_SsrOnlyImageCharaMipScale, to.m_SsrOnlyImageCharaMipScale, rate);
    m_SsrOnlyImageCharaMipUse = LerpBool(from.m_SsrOnlyImageCharaMipUse, to.m_SsrOnlyImageCharaMipUse, rate);
    m_SsrMrefAmbient._v = VectorLerp(from.m_SsrMrefAmbient._v, to.m_SsrMrefAmbient._v, rate);
    m_SsrFaceTargetEye._v = VectorLerp(from.m_SsrFaceTargetEye._v, to.m_SsrFaceTargetEye._v, rate);
    m_SsrFaceTargetAt._v = VectorLerp(from.m_SsrFaceTargetAt._v, to.m_SsrFaceTargetAt._v, rate);
    m_SsrFaceTargetRenderSize._v = VectorLerp(from.m_SsrFaceTargetRenderSize._v, to.m_SsrFaceTargetRenderSize._v, rate);
    m_SsrRmapIntensity = Lerp(from.m_SsrRmapIntensity, to.m_SsrRmapIntensity, rate);
    m_SsrRmapIntensityV._v = VectorLerp(from.m_SsrRmapIntensityV._v, to.m_SsrRmapIntensityV._v, rate);
    m_SsrRmapUseDetailTex = LerpBool(from.m_SsrRmapUseDetailTex, to.m_SsrRmapUseDetailTex, rate);
    m_SsrRmapBakeShadowIntensity = Lerp(from.m_SsrRmapBakeShadowIntensity, to.m_SsrRmapBakeShadowIntensity, rate);
    m_SsrRmapDynamicShadowIntensity = Lerp(from.m_SsrRmapDynamicShadowIntensity, to.m_SsrRmapDynamicShadowIntensity, rate);
    m_SsrIsActiveModelReflection = LerpBool(from.m_SsrIsActiveModelReflection, to.m_SsrIsActiveModelReflection, rate);
    m_SsrIsActiveModelReflectionFaceTarget = LerpBool(from.m_SsrIsActiveModelReflectionFaceTarget, to.m_SsrIsActiveModelReflectionFaceTarget, rate);
    m_SsrIsActiveModelReflectionRealTarget = LerpBool(from.m_SsrIsActiveModelReflectionRealTarget, to.m_SsrIsActiveModelReflectionRealTarget, rate);
    m_BloomParams._v = VectorLerp(from.m_BloomParams._v, to.m_BloomParams._v, rate);
    m_CustomBloomThreshold = Lerp(from.m_CustomBloomThreshold, to.m_CustomBloomThreshold, rate);
    m_CustomBloomPower = Lerp(from.m_CustomBloomPower, to.m_CustomBloomPower, rate);
    m_EnableCustomBloom = m_To->m_EnableCustomBloom;
    m_Param3f._v = VectorLerp(from.m_Param3f._v, to.m_Param3f._v, rate);
    m_Param4f._v = VectorLerp(from.m_Param4f._v, to.m_Param4f._v, rate);
    m_DistortionAmplitude = Lerp(from.m_DistortionAmplitude, to.m_DistortionAmplitude, rate);
    m_ExpFogDistFogStart = Lerp(from.m_ExpFogDistFogStart, to.m_ExpFogDistFogStart, rate);
    m_ExpFogDistFogEnd = Lerp(from.m_ExpFogDistFogEnd, to.m_ExpFogDistFogEnd, rate);
    m_ExpFogDistFogExp1 = Lerp(from.m_ExpFogDistFogExp1, to.m_ExpFogDistFogExp1, rate);
    m_ExpFogHeightFogStart = Lerp(from.m_ExpFogHeightFogStart, to.m_ExpFogHeightFogStart, rate);
    m_ExpFogHeightFogEnd = Lerp(from.m_ExpFogHeightFogEnd, to.m_ExpFogHeightFogEnd, rate);
    m_ExpFogHeightFogExp1 = Lerp(from.m_ExpFogHeightFogExp1, to.m_ExpFogHeightFogExp1, rate);
    m_ExpFogIntensity = Lerp(from.m_ExpFogIntensity, to.m_ExpFogIntensity, rate);
    m_ExpFogColor._v = VectorLerp(from.m_ExpFogColor._v, to.m_ExpFogColor._v, rate);
    m_ExpFogVisible = m_To->m_ExpFogVisible;
    m_PeraShadowAltitude = Lerp(from.m_PeraShadowAltitude, to.m_PeraShadowAltitude, rate);
    m_PeraShadowAzimuth = LerpAngle(from.m_PeraShadowAzimuth, to.m_PeraShadowAzimuth, rate);
    m_PeraShadowBlurBias = Lerp(from.m_PeraShadowBlurBias, to.m_PeraShadowBlurBias, rate);
    m_PeraShadowBlurFadeMax = Lerp(from.m_PeraShadowBlurFadeMax, to.m_PeraShadowBlurFadeMax, rate);
    m_PeraShadowBlurFadeMin = Lerp(from.m_PeraShadowBlurFadeMin, to.m_PeraShadowBlurFadeMin, rate);
    m_PeraShadowBlurIntensity = Lerp(from.m_PeraShadowBlurIntensity, to.m_PeraShadowBlurIntensity, rate);
    m_PeraShadowBlurSamplingCount = LerpInt(from.m_PeraShadowBlurSamplingCount, to.m_PeraShadowBlurSamplingCount, rate);
    m_PeraShadowDarknessFadeMax = Lerp(from.m_PeraShadowDarknessFadeMax, to.m_PeraShadowDarknessFadeMax, rate);
    m_PeraShadowDarknessFadeMin = Lerp(from.m_PeraShadowDarknessFadeMin, to.m_PeraShadowDarknessFadeMin, rate);
    m_PeraShadowEnableBlurFade = LerpBool(from.m_PeraShadowEnableBlurFade, to.m_PeraShadowEnableBlurFade, rate);
    m_PeraShadowEnableDarknessFade = LerpBool(from.m_PeraShadowEnableDarknessFade, to.m_PeraShadowEnableDarknessFade, rate);
    m_PeraShadowShadowDarkness = LerpInt(from.m_PeraShadowShadowDarkness, to.m_PeraShadowShadowDarkness, rate);
    m_PeraShadowThresholdAngleDeg = Lerp(from.m_PeraShadowThresholdAngleDeg, to.m_PeraShadowThresholdAngleDeg, rate);
    m_PeraShadowUseOffsetLightDir = LerpBool(from.m_PeraShadowUseOffsetLightDir, to.m_PeraShadowUseOffsetLightDir, rate);
    m_PeraShadowUsePeraShadowDarkness = LerpBool(from.m_PeraShadowUsePeraShadowDarkness, to.m_PeraShadowUsePeraShadowDarkness, rate);
    m_PeraShadowUsePeraShadowLightDir = LerpBool(from.m_PeraShadowUsePeraShadowLightDir, to.m_PeraShadowUsePeraShadowLightDir, rate);
    m_UseHighLevelShadowTexForNPC = LerpBool(from.m_UseHighLevelShadowTexForNPC, to.m_UseHighLevelShadowTexForNPC, rate);
    return this;
}

// 0x710034e1f0
// The room's set: render_params.data's set `id` holds the renderer's own settings
// (exchangeEnvParams), and sub_render_params.data's set "<id>_Sub" the categories C1..C12, each
// in its directory ("C3/indirectIntensity"). Every category, and the "default" parameters, start
// as a snapshot of what the renderer and its objects hold now (applyRenderParams with `fetch`),
// so a category only overrides the keys it names. The blend then starts at "default".
// TODO: not compiled against main yet.
bool Renderer::loadRenderParams(const std::string& id, bool withOptimization, bool inheritProbe) {
    if (id.empty()) {
        return false;
    }
    // The low half holds the depth prepass flags of the set (loadOptimization).
    m_DepthPrepassFlags = m_DepthPrepassFlags >> 32 << 32;
    if (withOptimization) {
        loadOptimization(id);
    }
    {
        scene::StartupData::PropertyRef env =
            scene::g_StartupData->getProperty(scene::StartupData::KIND_RENDER_PARAMS, id.c_str(), id.size(), true);
        if (env.m_Property == nullptr) {
            return false;
        }
        exchangeEnvParams(env.m_Property, true);
    }
    m_RenderParamsId = id;
    m_SubProbeNames.clear();
    m_SubSettingPlaceStates.clear();
    for (std::vector<RenderParamsEntry>::iterator it = m_Params.begin(); it != m_Params.end(); ++it) {
        it->m_IsLoaded = false;
        applyRenderParams(*it, true, true);
    }
    m_CurrentParams->m_IsLoaded = false;
    applyRenderParams(*m_CurrentParams, true, true);
    {
        scene::StartupData::PropertyRef sub =
            scene::g_StartupData->getProperty(scene::StartupData::KIND_SUB_RENDER_PARAMS, id.c_str(), id.size(), true);
        if (sub.m_Property != nullptr) {
            for (std::vector<RenderParamsEntry>::iterator it = m_Params.begin(); it != m_Params.end(); ++it) {
                it->m_IsLoaded = true;
                ParamArchive archive = {sub.m_Property, nullptr, true};
                archive.pushPrefix(it->m_Category);
                ExchangeRenderParams(archive, *it);
                archive.popPrefix();
                if (it->m_SubProbe[0] != '\0') {
                    m_SubProbeNames.emplace_back(it->m_SubProbe);
                }
            }
        }
    }
    m_SubParamsTo = m_CurrentParams;
    m_SubParamsFrom = m_CurrentParams;
    // The light probes called `id`, with the categories' sub probes; inside other parameters
    // (BeginOtherRenderParams) they are pushed as a second level instead.
    if (!inheritProbe) {
        const char* name = id.c_str();
        if (m_SavedOptimizationId.empty()) {
            std::sort(m_SubProbeNames.begin(), m_SubProbeNames.end());
            m_SubProbeNames.erase(std::unique(m_SubProbeNames.begin(), m_SubProbeNames.end()), m_SubProbeNames.end());
            {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                probes->load(false, name, m_SubProbeNames);
            }
            m_LightProbeName = id;
        } else {
            size_t length = strlen(name);
            {
                std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
                probes->load(true, name, std::vector<std::string>());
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
        for (std::vector<RenderParamsEntry>::iterator it = m_Params.begin(); it != m_Params.end(); ++it) {
            if (it->m_Place[0] != '\0') {
                probes->push(it->m_Place);
            }
        }
        // Every render object hears of the new probes, with the set's name.
        LightProbesLoadedArg arg;
        arg.m_Name = id;
        sendEvent(EVENT_LIGHT_PROBES_LOADED, &arg);
    }
    return true;
}

// 0x710034a574
// The parameters' consumers: the renderer's own lights and settings, "Environment" (exposure,
// IBL, shadow correction), "ExponentialFog", "Tonemap", "ReflectionObj" (the screen-space
// reflections and the model, face and real reflection targets), "PeraObjShadow" (the paper
// characters' shadow), "Bloom", "EventDistortionFilter" and "ShadowReceiver". ssr_baseBlurMin is
// read and blended but used nowhere here.
// TODO: not compiled against main yet; the Sync pairs are main's (a csel of the two addresses
// per member), in main's order.
void Renderer::applyRenderParams(const RenderParams& params, bool fetch, bool clearProbes) {
    // With `fetch` the function writes into `params` (see the declaration).
    RenderParams& values = const_cast<RenderParams&>(params);
    EnvObj* env = find<EnvObj>("Environment");
    ShadowReceiver* shadowReceiver = find<ShadowReceiver>("ShadowReceiver");
    ReflectionObj* reflection = find<ReflectionObj>("ReflectionObj");
    ExponentialFog* fog = find<ExponentialFog>("ExponentialFog");
    PeraObjShadow* peraObjShadow = find<PeraObjShadow>("PeraObjShadow");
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
    Sync(fetch, values.m_ArCategoryPlayer, m_AfterReflectionCategories[0]);
    Sync(fetch, values.m_ArCategoryNpc, m_AfterReflectionCategories[1]);
    Sync(fetch, values.m_ArCategoryItem, m_AfterReflectionCategories[2]);
    Sync(fetch, values.m_ArCategoryOther, m_AfterReflectionCategories[3]);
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
        post::Tonemap::Curve& curve = tonemap->m_Curve;
        Sync(fetch, values.m_TonemapMaxBrightness, curve.m_MaxBrightness);
        Sync(fetch, values.m_TonemapContrast, curve.m_Contrast);
        Sync(fetch, values.m_TonemapLinearSectionStart, curve.m_LinearSectionStart);
        Sync(fetch, values.m_TonemapLinearSectionLength, curve.m_LinearSectionLength);
        Sync(fetch, values.m_TonemapBlackTightness, curve.m_BlackTightness);
        Sync(fetch, values.m_TonemapBlackPedestal, curve.m_BlackPedestal);
        Sync(fetch, values.m_TonemapExponent, curve.m_Exponent);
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
            bloom->m_Settings.m_Threshold = vgetq_lane_f32(values.m_BloomParams._v, 0);
            bloom->m_Settings.m_Power = vgetq_lane_f32(values.m_BloomParams._v, 1);
            bloom->m_UsesMeshBloomMask = values.m_EnableCustomBloom;
            bloom->m_Settings.m_CustomThreshold = values.m_CustomBloomThreshold;
            bloom->m_Settings.m_CustomPower = values.m_CustomBloomPower;
            bloom->m_Settings.m_BlendFactor = vgetq_lane_f32(values.m_BloomParams._v, 2);
            bloom->setHiddenByParams(vgetq_lane_f32(values.m_BloomParams._v, 3) <= 0.0f);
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
        values.m_CustomBloomThreshold = bloom->m_Settings.m_CustomThreshold;
        values.m_CustomBloomPower = bloom->m_Settings.m_CustomPower;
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
        CopyName(values.m_IblNameSpec, env->m_IblNames[0].c_str());
        CopyName(values.m_IblNameDiff, env->m_IblNames[1].c_str());
        CopyName(values.m_IblNameMetal, env->m_IblNames[2].c_str());
    }
    if (clearProbes) {
        memset(values.m_SubProbe, 0, sizeof(values.m_SubProbe));
        memset(values.m_Place, 0, sizeof(values.m_Place));
    } else {
        // The sub probe set in use, if any.
        std::string subProbe;
        {
            std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
            size_t index = probes->m_SubProbeIndex - 1;
            if (index < probes->m_SubProbes.size()) {
                subProbe = probes->m_SubProbes[index].m_Name;
            }
        }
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

// 0x71003481b4
void Renderer::calc() {
    m_SilhouetteDrawPass = 0;
    m_EnablesDepthPrepass = true;
    m_HasAfterReflection = false;
    // The sub render parameters' blend, from m_SubParamsFrom to m_SubParamsTo over
    // m_SubBlendFrames frames of the base timer (of the root timer while m_SubBlendState is set),
    // along the curve m_SubBlendEase (math::MOVE_TYPE_*; 0 is linear).
    if (m_SubParamsFrom != m_SubParamsTo) {
        const sys::time::Manager* time = sys::time::g_TimeManager;
        f32 frame = m_SubBlendFrame + (m_SubBlendState != 0 ? time->m_Timers[0].m_Rate : time->m_Timers[1].m_Rate);
        m_SubBlendFrame = frame;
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
        if (strcmp(m_SubParamsFrom->m_Place, m_SubParamsTo->m_Place) != 0) {
            bool fromHasProbes = HasProbes(*m_Manager, m_SubParamsFrom->m_Place);
            bool toHasProbes = HasProbes(*m_Manager, m_SubParamsTo->m_Place);
            changesProbes = fromHasProbes || toHasProbes;
            if (changesProbes && !m_SubBlendFlags[0] && rate >= 0.5f) {
                applyLightProbe(*m_SubParamsTo);
                m_SubBlendFlags[0] = true;
            }
        }
        // The cube maps change half way too, if they differ.
        const RenderParamsEntry* from = m_SubParamsFrom;
        const RenderParamsEntry* to = m_SubParamsTo;
        if ((strcmp(from->m_IblNameSpec, to->m_IblNameSpec) != 0 || strcmp(from->m_IblNameDiff, to->m_IblNameDiff) != 0 ||
             strcmp(from->m_IblNameMetal, to->m_IblNameMetal) != 0) &&
            !m_SubBlendFlags[1] && rate >= 0.5f) {
            applyIblTextures(*to);
            m_SubBlendFlags[1] = true;
        }
        if (frame >= frames) {
            m_SubParamsFrom = m_SubParamsTo;
        }
        RenderParamsBlend blend;
        blend.m_From = m_SubParamsFrom;
        blend.m_To = m_SubParamsTo;
        blend.m_Rate = rate;
        applyRenderParams(*blend.calc(changesProbes), false, false);
    }
    // When the sun in use (the manual or the baked one) has turned, every render object hears of it.
    {
        const DirectionalLight& sun = m_ManualSunEnable ? m_GlobalLight : m_BakeSunLight;
        if (sun.m_Light->m_Azimuth != m_LastSunAzimuth || sun.m_Light->m_Altitude != m_LastSunAltitude) {
            m_LastSunAzimuth = sun.m_Light->m_Azimuth;
            m_LastSunAltitude = sun.m_Light->m_Altitude;
            SceneDrawEvent event;
            for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
                it->m_Obj->onEvent(EVENT_SUN_MOVED, &event);
            }
        }
    }
    // The paper shadows draw this frame while their object is shown.
    m_HasPeraShadow = false;
    if (PeraObjShadow* peraShadow = find<PeraObjShadow>("PeraObjShadow")) {
        m_HasPeraShadow = !peraShadow->isHidden();
    }

    if ((m_Manager->m_UpdateFlags & 1) != 0) {
        for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
            RenderObj* obj = it->m_Obj.get();
            if (obj->isHidden() || obj->m_IsPaused || obj->m_UpdateMode == 2) {
                continue;
            }
            obj->m_IsUpdateDone = false;
            obj->makeUpdateTask();
        }
        g_TaskManager->kick();
    }
    for (std::vector<Entry>::iterator it = m_Entries.begin(); it != m_Entries.end(); ++it) {
        RenderObj* obj = it->m_Obj.get();
        obj->m_IsShown = !obj->isHidden();
        if (obj->isHidden() || obj->m_IsPaused) {
            continue;
        }
        obj->m_IsUpdateDone = true;
        obj->calc();
    }

    // The probes follow the position along the axes the flags pick.
    float32x4_t follow = vdupq_n_f32(0.0f);
    if ((m_ProbeFollowFlags & 1) != 0) {
        follow = vsetq_lane_f32(vgetq_lane_f32(m_ProbeFollowPosition._v, 0), follow, 0);
    }
    if ((m_ProbeFollowFlags & 2) != 0) {
        follow = vsetq_lane_f32(vgetq_lane_f32(m_ProbeFollowPosition._v, 1), follow, 1);
    }
    if ((m_ProbeFollowFlags & 4) != 0) {
        follow = vsetq_lane_f32(vgetq_lane_f32(m_ProbeFollowPosition._v, 2), follow, 2);
    }
    {
        std::shared_ptr<LightProbeManager> probes = m_Manager->m_LightProbes;
        probes->m_BaseOffset._v = vaddq_f32(follow, m_LightProbeBaseOffset._v);
    }
    // The followed position is set again before the next frame (ProbeTranslateComponent::calc).
    m_ProbeFollowPosition = nn::util::Vector3f::Zero();

    // The environment's constants, then the 2D environments' that start from them.
    EnvObj* env = find<EnvObj>("Environment");
    if (env != nullptr) {
        env->apply();
    }
    static_cast<Env2dObj*>(m_EventTarget)->m_Base = env;
    m_EventTarget->calc();

    // The renderer's own constants (from m_SunShadowColor), into the buffer of this frame.
    m_ConstantsCurrent ^= 1;
    if (void* data = m_ConstantBuffers[m_ConstantsCurrent].Map()) {
        memcpy(data, &m_SunShadowColor, 0x400);
        m_ConstantBuffers[m_ConstantsCurrent].FlushMappedRange(0, m_ConstantsSize);
        m_ConstantBuffers[m_ConstantsCurrent].Unmap();
    }

    // The characters' extra materials (slots 14 and 15) take the character parameters.
    for (s32 slot = EXTRA_SLOT_CHARA; slot < EXTRA_SLOT_CHARA + 2; slot++) {
        ExtraMaterials::Entry& chara = m_ExtraMaterials->m_Entries[slot];
        chara.m_Specular = m_PeraCharaIndirectIntensity;
        chara.m_Direction = m_PeraCharaDirection;
        chara.m_Threshold = m_PeraCharaShadingType;
        chara.m_UsesMask = true;
        chara.m_NoLighting = true;
        chara.m_Intensity = m_PeraCharaLightingRatio * 0.01f;
        chara.m_Softness = m_PeraCharaSoftness;
        chara.m_Emission = m_PeraCharaAddColorParam;
        chara.m_HasEmission = m_PeraCharaEnableAddColorParam;
        chara.m_Front[2] = m_PeraCharaDirectIntensity;
        chara.m_Type = 0;
        chara.m_Alpha = m_PeraCharaDirectSpecularScale;
    }

    // The items' extra materials. With "reduceSceneEV" the IBL colours are taken back by the
    // scene's exposure, and the non-metal exposure is relative to it. Under a black sun the
    // lighting ratio and the exposure only go half way from neutral.
    f32 sceneExposureBias = 0.0f;
    f32 exposure = 1.0f;
    if (m_ItemReduceSceneEV) {
        sceneExposureBias = 0.0f;
        if (env != nullptr) {
            sceneExposureBias = env->m_AppliedExposureBias;
        }
        exposure = exp2f(sceneExposureBias);
    }
    f32 inverseExposure = 1.0f / exposure;
    const DirectionalLight& sun = m_ManualSunEnable ? m_GlobalLight : m_BakeSunLight;
    f32 sunLuminance = vget_lane_f32(
        nn::util::neon::VectorDot(sun.m_Light->m_Color._v, nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f)), 0);
    f32 sunShare = sunLuminance > 1.1920929e-07f ? 1.0f : 0.5f;
    {
        ExtraMaterials::Entry& nonMetal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_NON_METAL];
        nonMetal.m_Intensity = Lerp(1.0f, m_ItemNonMetalBeautyLightingRatio * 0.01f, sunShare);
        nonMetal.m_Metalness = 1.0f;
        nonMetal.m_Exposure = Lerp(0.0f, m_ItemNonMetalExposureOnUnlit - sceneExposureBias, sunShare);
    }
    {
        ExtraMaterials::Entry& metal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_METAL];
        metal.m_HasColor = true;
        metal.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemMetalIBLIntensity._v, inverseExposure));
        metal.m_Metalness = 1.0f;
        metal.m_Value = m_ItemMetalIBLToGray * 0.01f;
        if (metal.m_Texture.empty()) {
            metal.m_Texture = "Env0_Specular-CC";
        }
    }
    {
        ExtraMaterials::Entry& coat = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_COAT];
        coat.m_HasColor = true;
        coat.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemCoatIBLIntensity._v, inverseExposure));
        coat.m_Metalness = 1.0f;
        coat.m_Value = m_ItemCoatIBLToGray * 0.01f;
        if (coat.m_Texture.empty()) {
            coat.m_Texture = "Env0_Specular-CC";
        }
    }
    {
        ExtraMaterials::Entry& starstone = m_ExtraMaterials->m_Entries[EXTRA_SLOT_STARSTONE];
        starstone.m_HasColor = true;
        starstone.m_Value = 0.0f;
        starstone.m_Metalness = 1.0f;
        starstone.m_Color._v =
            nn::util::neon::VectorMaskW(vmulq_n_f32(nn::util::Vector3f::One()._v, inverseExposure));
        if (starstone.m_Texture.empty()) {
            starstone.m_Texture = "StarStone_Metal_Specular-CC";
        }
        starstone.m_Front[0] = 0.0f;
    }
    {
        ExtraMaterials::Entry& starstone = m_ExtraMaterials->m_Entries[EXTRA_SLOT_ITEM_STARSTONE];
        starstone.m_HasColor = true;
        starstone.m_Value = 0.0f;
        starstone.m_Metalness = 1.0f;
        starstone.m_Color._v =
            nn::util::neon::VectorMaskW(vmulq_n_f32(m_ItemStarstoneIBLIntensity._v, inverseExposure));
        if (starstone.m_Texture.empty()) {
            starstone.m_Texture = "StarStone_Metal_Specular-CC";
        }
        starstone.m_Front[0] = 0.0f;
    }

    // The effects' extra materials (slots 18 to 20), the same way from the effect parameters.
    const EffectParamsSet* effect = m_EffectParams;
    nn::util::Vector3fType effectMetalIntensity = effect->m_MetalIBLIntensity;
    f32 effectExposureOnUnlit = effect->m_NonMetalExposureOnUnlit;
    s32 effectLightingRatio = effect->m_NonMetalBeautyLightingRatio;
    s32 effectMetalToGray = effect->m_MetalIBLToGray;
    if (effect->m_ReduceSceneEV) {
        if (env != nullptr) {
            sceneExposureBias = env->m_AppliedExposureBias;
        }
        inverseExposure = 1.0f / exp2f(sceneExposureBias);
    }
    f32 effectIntensity = Lerp(1.0f, effectLightingRatio * 0.01f, sunShare);
    f32 effectExposure = Lerp(0.0f, effectExposureOnUnlit - sceneExposureBias, sunShare);
    {
        ExtraMaterials::Entry& nonMetal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_NON_METAL];
        nonMetal.m_Front[0] = 0.0f;
        nonMetal.m_Softness = 0.2f;
        nonMetal.m_Intensity = effectIntensity;
        nonMetal.m_Exposure = effectExposure;
    }
    {
        ExtraMaterials::Entry& metal = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_METAL];
        metal.m_Color._v = nn::util::neon::VectorMaskW(vmulq_n_f32(effectMetalIntensity._v, inverseExposure));
        metal.m_Front[0] = 0.0f;
        metal.m_HasColor = true;
        metal.m_Softness = 0.2f;
        metal.m_Value = effectMetalToGray * 0.01f;
    }
    {
        ExtraMaterials::Entry& other = m_ExtraMaterials->m_Entries[EXTRA_SLOT_EFFECT_OTHER];
        other.m_Intensity = effectIntensity;
        other.m_Exposure = effectExposure;
        other.m_Front[0] = 0.0f;
        other.m_Softness = 0.2f;
    }
    m_ExtraMaterials->update();
}

// 0x71003532c4
RenderParamsEntry::RenderParamsEntry() : RenderParams(), m_Category() {}

inline RenderParams::RenderParams()
    : m_IsLoaded(false),
      m_BakeSunIntensityMultiplier{1.0f, 1.0f, 1.0f},
      m_GlobalLightColor{0.0f, 0.0f, 0.0f},
      m_GlobalLightAmbient{0.0f, 0.0f, 0.0f},
      m_GlobalLightSpecAmbient{0.0f, 0.0f, 0.0f},
      m_GlobalLightDiffIblIntensity{0.0f, 0.0f, 0.0f},
      m_GlobalLightMetalIblIntensity{0.0f, 0.0f, 0.0f},
      m_GlobalLightAzimuth(0.0f),
      m_GlobalLightAltitude(90.0f),
      m_IndirectIntensity(1.0f),
      m_IndirectSaturation(0.0f),
      m_ProbeShadowIntensity(1.0f),
      m_ProbeShadowIntensityAsBright(false),
      m_ProbeShadowEnhanceLow(0.0f),
      m_ProbeShadowEnhanceHigh(0.0f),
      m_DynamicShadowMulBakeShadowRatio(0.0f),
      m_ShadowCorrectBrightScale(1.0f),
      m_ShadowCorrectBrightBegin(0.0f),
      m_HighLuminanceIntensity(0.0f),
      m_HighLuminanceBufferLevel(0),
      m_SunShadowEnable(true),
      m_SunShadowDarkness(1.0f),
      m_GlobalExposureBias(0.0f),
      m_BloomParams{1.0f, 1.0f, 1.0f, 0.0f},
      m_CustomBloomThreshold(1.0f),
      m_CustomBloomPower(1.0f),
      m_EnableCustomBloom(false),
      m_DistortionAmplitude(0.0f),
      m_AoMixAlbedo(0.5f),
      m_ExpFogDistFogStart(0.0f),
      m_ExpFogDistFogEnd(100.0f),
      m_ExpFogDistFogExp1(2.0f),
      m_ExpFogHeightFogStart(0.0f),
      m_ExpFogHeightFogEnd(100.0f),
      m_ExpFogHeightFogExp1(2.0f),
      m_ExpFogIntensity(1.0f),
      m_ExpFogColor{1.0f, 1.0f, 1.0f},
      m_ExpFogVisible(false),
      m_Param3f{0.0f, 0.0f, 0.0f},
      m_Param4f{0.0f, 0.0f, 0.0f, 0.0f},
      m_SpecIblExposure(1.0f),
      m_DiffIblExposure(1.0f),
      m_MetalIblExposure(1.0f),
      m_IblRotateH(0.0f),
      m_IblRotateV(0.0f),
      m_IblRotateHMetal(0.0f),
      m_IblRotateVMetal(0.0f),
      m_PeraIndirectScale(1.0f),
      m_PeraCharaProbeShadowIntensity(1.0f),
      m_PeraEmission(1.0f),
      m_PeraIsHalfLambert(1.0f),
      m_PeraLightingRatio(100),
      m_PeraCharaDirectScale(1.0f),
      m_ItemNonMetalBeautyLightingRatio(100),
      m_ItemNonMetalExposureOnUnlit(0.0f),
      m_ItemMetalIBLToGray(0),
      m_ItemMetalIBLIntensity{1.0f, 1.0f, 1.0f},
      m_ItemCoatIBLToGray(0),
      m_ItemCoatIBLIntensity{1.0f, 1.0f, 1.0f},
      m_ItemReduceSceneEV(false),
      m_ItemStarstoneIBLIntensity{1.0f, 1.0f, 1.0f},
      m_TonemapMaxBrightness(1.0f),
      m_TonemapContrast(1.0f),
      m_TonemapLinearSectionStart(0.22f),
      m_TonemapLinearSectionLength(0.4f),
      m_TonemapBlackTightness(1.33f),
      m_TonemapBlackPedestal(0.0f),
      m_TonemapExponent(1.0f),
      m_ArEnable(false),
      m_ArEnableSsrImageShading(false),
      m_ArCategoryPlayer(false),
      m_ArCategoryNpc(false),
      m_ArCategoryItem(false),
      m_ArCategoryOther(false),
      m_SsrColorRange(1.0f),
      m_SsrMaxTickness(1.0f),
      m_SsrMaxTicknessLong(1.0f),
      m_SsrNormalYThreshold(1.0f),
      m_SsrRayZThreshold(1.0f),
      m_SsrRayMaxLength(1.0f),
      m_SsrRayMaxLength2(1.0f),
      m_SsrBufferDiv(1),
      m_SsrBufferDivY(0),
      m_SsrSkipSunSpecular(false),
      m_SsrPrevOtherReflection(false),
      m_SsrOnlyIBL(false),
      m_SsrBaseBlurMin(0.0f),
      m_SsrBaseBlurMax(0.0f),
      m_SsrIncBlurPer1cm(0.0f),
      m_SsrBlurSizeMax(0.0f),
      m_SsrBlurSampleCountMax(32),
      m_SsrRayMaxLengthShort(0.0f),
      m_SsrRayThicknessShort(0.0f),
      m_SsrRayMaxLengthLong(0.0f),
      m_SsrRayThicknessLong(0.0f),
      m_SsrRayMaxLengthSide(0.0f),
      m_SsrColorIntensityBegin(0.0f),
      m_SsrColorIntensityEnd(0.0f),
      m_SsrColorIntensityDistance(0.0f),
      m_SsrColorIntensityLinearRatio(0.0f),
      m_SsrColorIntensityCharaEnable(false),
      m_SsrColorIntensityCharaBegin(0.0f),
      m_SsrColorIntensityCharaEnd(0.0f),
      m_SsrColorIntensityCharaDistance(0.0f),
      m_SsrDirectColorRatio(-1.0f),
      m_SsrSideFaceBrightness(0.0f),
      m_SsrHideShortStep(0),
      m_SsrStrideNearLength(0.0f),
      m_SsrStrideShort(0.0f),
      m_SsrStrideLong(0.0f),
      m_SsrStartStep(0.0f),
      m_SsrStepLoopLimit(0),
      m_SsrLengthFadeShort(0.0f),
      m_SsrLengthFadeLong(0.0f),
      m_SsrScreenFadeRange(0.0f),
      m_SsrScreenEndCorrect(0.0f),
      m_SsrArCharaUse(false),
      m_SsrArCharaLength(0.0f),
      m_SsrArCharaLengthHeightScale(0.0f),
      m_SsrMrefRayMaxLength(0.0f),
      m_SsrMrefLengthFade(0.0f),
      m_SsrMrefBaseAlpha(0.0f),
      m_SsrMrefShadowIntensity(0.0f),
      m_SsrMrefColorIntensityBegin(0.0f),
      m_SsrMrefColorIntensityEnd(0.0f),
      m_SsrMrefColorIntensityDistance(0.0f),
      m_SsrMrefColorIntensityChara(0.0f),
      m_SsrOnlyImageMipOfs(0.0f),
      m_SsrOnlyImageMipScale(0.0f),
      m_SsrOnlyImageCharaMipOfs(0.0f),
      m_SsrOnlyImageCharaMipScale(0.0f),
      m_SsrOnlyImageCharaMipUse(false),
      m_SsrMrefAmbient{0.0f, 0.0f, 0.0f},
      m_SsrFaceTargetEye{0.0f, 0.0f, 0.0f},
      m_SsrFaceTargetAt{0.0f, 0.0f, 0.0f},
      m_SsrFaceTargetRenderSize{0.0f, 0.0f, 0.0f},
      m_SsrRmapIntensity(1.0f),
      m_SsrRmapIntensityV{0.0f, 0.0f, 0.0f},
      m_SsrRmapUseDetailTex(false),
      m_SsrRmapBakeShadowIntensity(1.0f),
      m_SsrRmapDynamicShadowIntensity(1.0f),
      m_SsrIsActiveModelReflection(false),
      m_SsrIsActiveModelReflectionFaceTarget(false),
      m_SsrIsActiveModelReflectionRealTarget(false),
      m_PeraShadowUsePeraShadowDarkness(false),
      m_PeraShadowShadowDarkness(100),
      m_PeraShadowEnableDarknessFade(false),
      m_PeraShadowDarknessFadeMin(0.0f),
      m_PeraShadowDarknessFadeMax(0.0f),
      m_PeraShadowEnableBlurFade(false),
      m_PeraShadowBlurFadeMin(0.0f),
      m_PeraShadowBlurFadeMax(0.0f),
      m_PeraShadowUsePeraShadowLightDir(false),
      m_PeraShadowAzimuth(125.0f),
      m_PeraShadowAltitude(70.0f),
      m_PeraShadowUseOffsetLightDir(false),
      m_PeraShadowThresholdAngleDeg(60.0f),
      m_PeraShadowBlurSamplingCount(8),
      m_PeraShadowBlurIntensity(10.0f),
      m_PeraShadowBlurBias(20.0f),
      m_UseHighLevelShadowTexForNPC(false),
      m_SubProbe(),
      m_Place(),
      m_IblNameSpec(),
      m_IblNameDiff(),
      m_IblNameMetal() {}

DirectionalLight::~DirectionalLight() {}

AmbientLight::~AmbientLight() {}

}  // namespace gfx
