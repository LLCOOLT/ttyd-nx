#pragma once

// gfx::RenderParams: the render parameters a place's "fld_..." archive sets, which
// gfx::Renderer::loadRenderParams reads and its apply functions hand to the scenes, with the
// category entries the renderer keeps them in and the blend between two of them. No RTTI names
// them; the names are invented (NAME_PROVENANCE.md). The members are named after their keys in
// the archive. RenderParams has a constructor, so its derived structs place their members in its
// tail padding (its data ends at 0x46d, which is all its assignment copies).

#include <cstring>

#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

struct RenderParams {
    // The defaults (inlined into RenderParamsEntry's constructor, 0x71003532c4, and
    // RenderParamsBlend's constructor).
    RenderParams() {}
    void init();

    bool m_IsLoaded;  // 0x00: set for each category the archive has
    u8 pad_1[0x10 - 0x1];
    nn::util::Vector3fType m_BakeSunIntensityMultiplier;  // 0x10: "bakeSunIntensityMultiplier"
    nn::util::Vector3fType m_GlobalLightColor;  // 0x20: "globalLightColor"
    nn::util::Vector3fType m_GlobalLightAmbient;  // 0x30: "globalLightAmbient"
    nn::util::Vector3fType m_GlobalLightSpecAmbient;  // 0x40: "globalLightSpecAmbient"
    nn::util::Vector3fType m_GlobalLightDiffIblIntensity;  // 0x50: "globalLightDiffIblIntensity"
    nn::util::Vector3fType m_GlobalLightMetalIblIntensity;  // 0x60: "globalLightMetalIblIntensity"
    f32 m_GlobalLightAzimuth;  // 0x70: "globalLightAzimuth"
    f32 m_GlobalLightAltitude;  // 0x74: "globalLightAltitude"
    f32 m_IndirectIntensity;  // 0x78: "indirectIntensity"
    f32 m_IndirectSaturation;  // 0x7c: "indirectSaturation"
    f32 m_ProbeShadowIntensity;  // 0x80: "probeShadowIntensity"
    bool m_ProbeShadowIntensityAsBright;  // 0x84: "probeShadowIntensityAsBright"
    f32 m_ProbeShadowEnhanceLow;  // 0x88: "probeShadow_EnhanceLow"
    f32 m_ProbeShadowEnhanceHigh;  // 0x8c: "probeShadow_EnhanceHigh"
    f32 m_DynamicShadowMulBakeShadowRatio;  // 0x90: "dynamicShadowMulBakeShadowRatio"
    f32 m_ShadowCorrectBrightScale;  // 0x94: "shadowCorrect_BrightScale"
    f32 m_ShadowCorrectBrightBegin;  // 0x98: "shadowCorrect_BrightBegin"
    f32 m_HighLuminanceIntensity;  // 0x9c: "highLuminance_Intensity"
    s32 m_HighLuminanceBufferLevel;  // 0xa0: "highLuminance_BufferLevel"
    bool m_SunShadowEnable;  // 0xa4: "sunShadowEnable"
    f32 m_SunShadowDarkness;  // 0xa8: "sunShadowDarkness"
    f32 m_GlobalExposureBias;  // 0xac: "globalExposureBias"
    nn::util::Vector4fType m_BloomParams;  // 0xb0: "bloomParams"
    f32 m_CustomBloomThreshold;  // 0xc0: "customBloom_Threshold"
    f32 m_CustomBloomPower;  // 0xc4: "customBloom_Power"
    bool m_EnableCustomBloom;  // 0xc8: "enableCustomBloom"
    f32 m_DistortionAmplitude;  // 0xcc: "distortionAmplitude"
    f32 m_AoMixAlbedo;  // 0xd0: "aoMixAlbedo"
    f32 m_ExpFogDistFogStart;  // 0xd4: "expFog_distFogStart"
    f32 m_ExpFogDistFogEnd;  // 0xd8: "expFog_distFogEnd"
    f32 m_ExpFogDistFogExp1;  // 0xdc: "expFog_distFogExp1"
    f32 m_ExpFogHeightFogStart;  // 0xe0: "expFog_heightFogStart"
    f32 m_ExpFogHeightFogEnd;  // 0xe4: "expFog_heightFogEnd"
    f32 m_ExpFogHeightFogExp1;  // 0xe8: "expFog_heightFogExp1"
    f32 m_ExpFogIntensity;  // 0xec: "expFog_intensity"
    nn::util::Vector3fType m_ExpFogColor;  // 0xf0: "expFog_color"
    bool m_ExpFogVisible;  // 0x100: "expFog_visible"
    nn::util::Vector3fType m_Param3f;  // 0x110: "param3f"
    nn::util::Vector4fType m_Param4f;  // 0x120: "param4f"
    f32 m_SpecIblExposure;  // 0x130: "specIblExposure"
    f32 m_DiffIblExposure;  // 0x134: "diffIblExposure"
    f32 m_MetalIblExposure;  // 0x138: "metalIblExposure"
    f32 m_IblRotateH;  // 0x13c: "iblRotateH"
    f32 m_IblRotateV;  // 0x140: "iblRotateV"
    f32 m_IblRotateHMetal;  // 0x144: "iblRotateH_metal"
    f32 m_IblRotateVMetal;  // 0x148: "iblRotateV_metal"
    f32 m_PeraIndirectScale;  // 0x14c: "peraIndirectScale"
    f32 m_PeraCharaProbeShadowIntensity;  // 0x150: "peraCharaProbeShadowIntensity"
    f32 m_PeraEmission;  // 0x154: "peraEmission"
    f32 m_PeraIsHalfLambert;  // 0x158: "peraIsHalfLambert"
    s32 m_PeraLightingRatio;  // 0x15c: "peraLightingRatio"
    f32 m_PeraCharaDirectScale;  // 0x160: "peraCharaDirectScale"
    s32 m_ItemNonMetalBeautyLightingRatio;  // 0x164: "item_nonMetalBeautyLightingRatio"
    f32 m_ItemNonMetalExposureOnUnlit;  // 0x168: "item_nonMetalExposureOnUnlit"
    s32 m_ItemMetalIBLToGray;  // 0x16c: "item_metalIBLToGray"
    nn::util::Vector3fType m_ItemMetalIBLIntensity;  // 0x170: "item_metalIBLIntensity"
    s32 m_ItemCoatIBLToGray;  // 0x180: "item_coatIBLToGray"
    nn::util::Vector3fType m_ItemCoatIBLIntensity;  // 0x190: "item_coatIBLIntensity"
    bool m_ItemReduceSceneEV;  // 0x1a0: "item_reduceSceneEV"
    nn::util::Vector3fType m_ItemStarstoneIBLIntensity;  // 0x1b0: "item_starstoneIBLIntensity"
    f32 m_TonemapMaxBrightness;  // 0x1c0: "tonemap/maxBrightness"
    f32 m_TonemapContrast;  // 0x1c4: "tonemap/contrast"
    f32 m_TonemapLinearSectionStart;  // 0x1c8: "tonemap/linearSectionStart"
    f32 m_TonemapLinearSectionLength;  // 0x1cc: "tonemap/linearSectionLength"
    f32 m_TonemapBlackTightness;  // 0x1d0: "tonemap/blackTightness"
    f32 m_TonemapBlackPedestal;  // 0x1d4: "tonemap/blackPedestal"
    f32 m_TonemapExponent;  // 0x1d8: "tonemap/exponent"
    bool m_ArEnable;  // 0x1dc: "ar/enable"
    bool m_ArEnableSsrImageShading;  // 0x1dd: "ar/enableSsrImageShading"
    bool m_ArCategoryPlayer;  // 0x1de: "ar/category_player"
    bool m_ArCategoryNpc;  // 0x1df: "ar/category_npc"
    bool m_ArCategoryItem;  // 0x1e0: "ar/category_item"
    bool m_ArCategoryOther;  // 0x1e1: "ar/category_other"
    f32 m_SsrColorRange;  // 0x1e4: "ssr_colorRange"
    f32 m_SsrMaxTickness;  // 0x1e8: "ssr_maxTickness"
    f32 m_SsrMaxTicknessLong;  // 0x1ec: "ssr_maxTicknessLong"
    f32 m_SsrNormalYThreshold;  // 0x1f0: "ssr_normalYThreshold"
    f32 m_SsrRayZThreshold;  // 0x1f4: "ssr_rayZThreshold"
    f32 m_SsrRayMaxLength;  // 0x1f8: "ssr_rayMaxLength"
    f32 m_SsrRayMaxLength2;  // 0x1fc: "ssr_rayMaxLength2"
    s32 m_SsrBufferDiv;  // 0x200: "ssr_bufferDiv"
    s32 m_SsrBufferDivY;  // 0x204: "ssr_bufferDivY"
    bool m_SsrSkipSunSpecular;  // 0x208: "ssr_skipSunSpecular"
    bool m_SsrPrevOtherReflection;  // 0x209: "ssr_prevOtherReflection"
    bool m_SsrOnlyIBL;  // 0x20a: "ssr_onlyIBL"
    f32 m_SsrBaseBlurMin;  // 0x20c: "ssr_baseBlurMin"
    f32 m_SsrBaseBlurMax;  // 0x210: "ssr_baseBlurMax"
    f32 m_SsrIncBlurPer1cm;  // 0x214: "ssr_incBlurPer1cm"
    f32 m_SsrBlurSizeMax;  // 0x218: "ssr_blurSizeMax"
    s32 m_SsrBlurSampleCountMax;  // 0x21c: "ssr_blurSampleCountMax"
    f32 m_SsrRayMaxLengthShort;  // 0x220: "ssr_rayMaxLength_short"
    f32 m_SsrRayThicknessShort;  // 0x224: "ssr_rayThickness_short"
    f32 m_SsrRayMaxLengthLong;  // 0x228: "ssr_rayMaxLength_long"
    f32 m_SsrRayThicknessLong;  // 0x22c: "ssr_rayThickness_long"
    f32 m_SsrRayMaxLengthSide;  // 0x230: "ssr_rayMaxLength_side"
    f32 m_SsrColorIntensityBegin;  // 0x234: "ssr_colorIntensity_begin"
    f32 m_SsrColorIntensityEnd;  // 0x238: "ssr_colorIntensity_end"
    f32 m_SsrColorIntensityDistance;  // 0x23c: "ssr_colorIntensity_distance"
    f32 m_SsrColorIntensityLinearRatio;  // 0x240: "ssr_colorIntensity_linearRatio"
    bool m_SsrColorIntensityCharaEnable;  // 0x244: "ssr_colorIntensity_chara_enable"
    f32 m_SsrColorIntensityCharaBegin;  // 0x248: "ssr_colorIntensity_chara_begin"
    f32 m_SsrColorIntensityCharaEnd;  // 0x24c: "ssr_colorIntensity_chara_end"
    f32 m_SsrColorIntensityCharaDistance;  // 0x250: "ssr_colorIntensity_chara_distance"
    f32 m_SsrDirectColorRatio;  // 0x254: "ssr_directColorRatio"
    f32 m_SsrSideFaceBrightness;  // 0x258: "ssr_sideFaceBrightness"
    s32 m_SsrHideShortStep;  // 0x25c: "ssr_hideShortStep"
    f32 m_SsrStrideNearLength;  // 0x260: "ssr_strideNearLength"
    f32 m_SsrStrideShort;  // 0x264: "ssr_strideShort"
    f32 m_SsrStrideLong;  // 0x268: "ssr_strideLong"
    f32 m_SsrStartStep;  // 0x26c: "ssr_startStep"
    s32 m_SsrStepLoopLimit;  // 0x270: "ssr_stepLoopLimit"
    f32 m_SsrLengthFadeShort;  // 0x274: "ssr_lengthFade_short"
    f32 m_SsrLengthFadeLong;  // 0x278: "ssr_lengthFade_long"
    f32 m_SsrScreenFadeRange;  // 0x27c: "ssr_screenFadeRange"
    f32 m_SsrScreenEndCorrect;  // 0x280: "ssr_screenEndCorrect"
    bool m_SsrArCharaUse;  // 0x284: "ssr_ar_chara_use"
    f32 m_SsrArCharaLength;  // 0x288: "ssr_ar_chara_length"
    f32 m_SsrArCharaLengthHeightScale;  // 0x28c: "ssr_ar_chara_lengthHeightScale"
    f32 m_SsrMrefRayMaxLength;  // 0x290: "ssr_mref_rayMaxLength"
    f32 m_SsrMrefLengthFade;  // 0x294: "ssr_mref_lengthFade"
    f32 m_SsrMrefBaseAlpha;  // 0x298: "ssr_mref_baseAlpha"
    f32 m_SsrMrefShadowIntensity;  // 0x29c: "ssr_mref_shadowIntensity"
    f32 m_SsrMrefColorIntensityBegin;  // 0x2a0: "ssr_mref_colorIntensity_begin"
    f32 m_SsrMrefColorIntensityEnd;  // 0x2a4: "ssr_mref_colorIntensity_end"
    f32 m_SsrMrefColorIntensityDistance;  // 0x2a8: "ssr_mref_colorIntensity_distance"
    f32 m_SsrMrefColorIntensityChara;  // 0x2ac: "ssr_mref_colorIntensity_chara"
    f32 m_SsrOnlyImageMipOfs;  // 0x2b0: "ssr_onlyImage_mipOfs"
    f32 m_SsrOnlyImageMipScale;  // 0x2b4: "ssr_onlyImage_mipScale"
    f32 m_SsrOnlyImageCharaMipOfs;  // 0x2b8: "ssr_onlyImage_chara_mipOfs"
    f32 m_SsrOnlyImageCharaMipScale;  // 0x2bc: "ssr_onlyImage_chara_mipScale"
    bool m_SsrOnlyImageCharaMipUse;  // 0x2c0: "ssr_onlyImage_chara_mipUse"
    nn::util::Vector3fType m_SsrMrefAmbient;  // 0x2d0: "ssr_mref_ambient"
    nn::util::Vector3fType m_SsrFaceTargetEye;  // 0x2e0: "ssr_faceTarget_eye"
    nn::util::Vector3fType m_SsrFaceTargetAt;  // 0x2f0: "ssr_faceTarget_at"
    nn::util::Vector3fType m_SsrFaceTargetRenderSize;  // 0x300: "ssr_faceTarget_renderSize"
    f32 m_SsrRmapIntensity;  // 0x310: "ssr_rmap_intensity"
    nn::util::Vector3fType m_SsrRmapIntensityV;  // 0x320: "ssr_rmap_intensity_v"
    bool m_SsrRmapUseDetailTex;  // 0x330: "ssr_rmap_useDetailTex"
    f32 m_SsrRmapBakeShadowIntensity;  // 0x334: "ssr_rmap_bakeShadowIntensity"
    f32 m_SsrRmapDynamicShadowIntensity;  // 0x338: "ssr_rmap_dynamicShadowIntensity"
    bool m_SsrIsActiveModelReflection;  // 0x33c: "ssr_isActiveModelReflection"
    bool m_SsrIsActiveModelReflectionFaceTarget;  // 0x33d: "ssr_isActiveModelReflectionFaceTarget"
    bool m_SsrIsActiveModelReflectionRealTarget;  // 0x33e: "ssr_isActiveModelReflectionRealTarget"
    bool m_PeraShadowUsePeraShadowDarkness;  // 0x33f: "peraShadow_usePeraShadowDarkness"
    s32 m_PeraShadowShadowDarkness;  // 0x340: "peraShadow_shadowDarkness"
    bool m_PeraShadowEnableDarknessFade;  // 0x344: "peraShadow_enableDarknessFade"
    f32 m_PeraShadowDarknessFadeMin;  // 0x348: "peraShadow_darknessFadeMin"
    f32 m_PeraShadowDarknessFadeMax;  // 0x34c: "peraShadow_darknessFadeMax"
    bool m_PeraShadowEnableBlurFade;  // 0x350: "peraShadow_enableBlurFade"
    f32 m_PeraShadowBlurFadeMin;  // 0x354: "peraShadow_blurFadeMin"
    f32 m_PeraShadowBlurFadeMax;  // 0x358: "peraShadow_blurFadeMax"
    bool m_PeraShadowUsePeraShadowLightDir;  // 0x35c: "peraShadow_usePeraShadowLightDir"
    f32 m_PeraShadowAzimuth;  // 0x360: "peraShadow_azimuth"
    f32 m_PeraShadowAltitude;  // 0x364: "peraShadow_altitude"
    bool m_PeraShadowUseOffsetLightDir;  // 0x368: "peraShadow_useOffsetLightDir"
    f32 m_PeraShadowThresholdAngleDeg;  // 0x36c: "peraShadow_thresholdAngleDeg"
    s32 m_PeraShadowBlurSamplingCount;  // 0x370: "peraShadow_blurSamplingCount"
    f32 m_PeraShadowBlurIntensity;  // 0x374: "peraShadow_blurIntensity"
    f32 m_PeraShadowBlurBias;  // 0x378: "peraShadow_blurBias"
    bool m_UseHighLevelShadowTexForNPC;  // 0x37c: "useHighLevelShadowTexForNPC"
    char m_SubProbe[0x10];  // 0x37d: "subProbe"
    char m_Place[0x20];  // 0x38d: "place"
    char m_IblNameSpec[0x40];  // 0x3ad: "iblName_spec"
    char m_IblNameDiff[0x40];  // 0x3ed: "iblName_diff"
    char m_IblNameMetal[0x40];  // 0x42d: "iblName_metal"
};
static_assert(sizeof(RenderParams) == 0x470, "RenderParams layout");
static_assert(offsetof(RenderParams, m_ExpFogHeightFogEnd) == 0xe4, "RenderParams layout");
static_assert(offsetof(RenderParams, m_TonemapBlackPedestal) == 0x1d4, "RenderParams layout");
static_assert(offsetof(RenderParams, m_SsrColorIntensityLinearRatio) == 0x240, "RenderParams layout");
static_assert(offsetof(RenderParams, m_SsrFaceTargetEye) == 0x2e0, "RenderParams layout");
static_assert(offsetof(RenderParams, m_IblNameMetal) == 0x42d, "RenderParams layout");

inline void RenderParams::init() {
    m_IsLoaded = false;
    m_BakeSunIntensityMultiplier = {1.0f, 1.0f, 1.0f};
    m_GlobalLightColor = {0.0f, 0.0f, 0.0f};
    m_GlobalLightAmbient = {0.0f, 0.0f, 0.0f};
    m_GlobalLightSpecAmbient = {0.0f, 0.0f, 0.0f};
    m_GlobalLightDiffIblIntensity = {0.0f, 0.0f, 0.0f};
    m_GlobalLightMetalIblIntensity = {0.0f, 0.0f, 0.0f};
    m_GlobalLightAzimuth = 0.0f;
    m_GlobalLightAltitude = 90.0f;
    m_IndirectIntensity = 1.0f;
    m_IndirectSaturation = 0.0f;
    m_ProbeShadowIntensity = 1.0f;
    m_ProbeShadowIntensityAsBright = false;
    m_ProbeShadowEnhanceLow = 0.0f;
    m_ProbeShadowEnhanceHigh = 0.0f;
    m_DynamicShadowMulBakeShadowRatio = 0.0f;
    m_ShadowCorrectBrightScale = 1.0f;
    m_ShadowCorrectBrightBegin = 0.0f;
    m_HighLuminanceIntensity = 0.0f;
    m_HighLuminanceBufferLevel = 0;
    m_SunShadowEnable = true;
    m_SunShadowDarkness = 1.0f;
    m_GlobalExposureBias = 0.0f;
    m_BloomParams = {1.0f, 1.0f, 1.0f, 0.0f};
    m_CustomBloomThreshold = 1.0f;
    m_CustomBloomPower = 1.0f;
    m_EnableCustomBloom = false;
    m_DistortionAmplitude = 0.0f;
    m_AoMixAlbedo = 0.5f;
    m_ExpFogDistFogStart = 0.0f;
    m_ExpFogDistFogEnd = 100.0f;
    m_ExpFogDistFogExp1 = 2.0f;
    m_ExpFogHeightFogStart = 0.0f;
    m_ExpFogHeightFogEnd = 100.0f;
    m_ExpFogHeightFogExp1 = 2.0f;
    m_ExpFogIntensity = 1.0f;
    m_ExpFogColor = {1.0f, 1.0f, 1.0f};
    m_ExpFogVisible = false;
    m_Param3f = {0.0f, 0.0f, 0.0f};
    m_Param4f = {0.0f, 0.0f, 0.0f, 0.0f};
    m_SpecIblExposure = 1.0f;
    m_DiffIblExposure = 1.0f;
    m_MetalIblExposure = 1.0f;
    m_IblRotateH = 0.0f;
    m_IblRotateV = 0.0f;
    m_IblRotateHMetal = 0.0f;
    m_IblRotateVMetal = 0.0f;
    m_PeraIndirectScale = 1.0f;
    m_PeraCharaProbeShadowIntensity = 1.0f;
    m_PeraEmission = 0.0f;
    m_PeraIsHalfLambert = 1.0f;
    m_PeraLightingRatio = 100;
    m_PeraCharaDirectScale = 1.0f;
    m_ItemNonMetalBeautyLightingRatio = 100;
    m_ItemNonMetalExposureOnUnlit = 0.0f;
    m_ItemMetalIBLToGray = 0;
    m_ItemMetalIBLIntensity = {1.0f, 1.0f, 1.0f};
    m_ItemCoatIBLToGray = 0;
    m_ItemCoatIBLIntensity = {1.0f, 1.0f, 1.0f};
    m_ItemReduceSceneEV = false;
    m_ItemStarstoneIBLIntensity = {1.0f, 1.0f, 1.0f};
    m_TonemapMaxBrightness = 1.0f;
    m_TonemapContrast = 1.0f;
    m_TonemapLinearSectionStart = 0.22f;
    m_TonemapLinearSectionLength = 0.4f;
    m_TonemapBlackTightness = 1.33f;
    m_TonemapBlackPedestal = 0.0f;
    m_TonemapExponent = 1.0f;
    m_ArEnable = false;
    m_ArEnableSsrImageShading = false;
    m_SsrColorRange = 1.0f;
    m_SsrMaxTickness = 1.0f;
    m_SsrMaxTicknessLong = 1.0f;
    m_SsrNormalYThreshold = 1.0f;
    m_SsrRayZThreshold = 0.0f;
    m_SsrRayMaxLength = 1.0f;
    m_SsrRayMaxLength2 = 1.0f;
    m_SsrBufferDiv = 1;
    m_SsrBufferDivY = 0;
    m_SsrSkipSunSpecular = false;
    m_SsrPrevOtherReflection = false;
    m_SsrOnlyIBL = false;
    m_SsrBaseBlurMin = 0.0f;
    m_SsrBaseBlurMax = 0.0f;
    m_SsrIncBlurPer1cm = 0.0f;
    m_SsrBlurSizeMax = 0.0f;
    m_SsrBlurSampleCountMax = 32;
    m_SsrRayMaxLengthShort = 0.0f;
    m_SsrRayThicknessShort = 0.0f;
    m_SsrRayMaxLengthLong = 0.0f;
    m_SsrRayThicknessLong = 0.0f;
    m_SsrRayMaxLengthSide = 0.0f;
    m_SsrColorIntensityBegin = 0.0f;
    m_SsrColorIntensityEnd = 0.0f;
    m_SsrColorIntensityDistance = 0.0f;
    m_SsrColorIntensityLinearRatio = 0.0f;
    m_SsrColorIntensityCharaEnable = false;
    m_SsrColorIntensityCharaBegin = 0.0f;
    m_SsrColorIntensityCharaEnd = 0.0f;
    m_SsrColorIntensityCharaDistance = 0.0f;
    m_SsrDirectColorRatio = -1.0f;
    m_SsrSideFaceBrightness = 0.0f;
    m_SsrHideShortStep = 0;
    m_SsrLengthFadeShort = 0.0f;
    m_SsrLengthFadeLong = 0.0f;
    m_SsrScreenEndCorrect = 0.0f;
    m_SsrRmapIntensity = 1.0f;
    m_SsrRmapUseDetailTex = false;
    m_SsrRmapBakeShadowIntensity = 1.0f;
    m_SsrRmapDynamicShadowIntensity = 1.0f;
    m_SsrIsActiveModelReflection = false;
    m_SsrIsActiveModelReflectionFaceTarget = false;
    m_SsrIsActiveModelReflectionRealTarget = false;
    m_PeraShadowUsePeraShadowDarkness = false;
    m_PeraShadowShadowDarkness = 100;
    m_PeraShadowEnableDarknessFade = false;
    m_PeraShadowDarknessFadeMin = 0.0f;
    m_PeraShadowDarknessFadeMax = 0.0f;
    m_PeraShadowEnableBlurFade = false;
    m_PeraShadowBlurFadeMin = 0.0f;
    m_PeraShadowBlurFadeMax = 0.0f;
    m_PeraShadowUsePeraShadowLightDir = false;
    m_PeraShadowAzimuth = 125.0f;
    m_PeraShadowAltitude = 70.0f;
    m_PeraShadowUseOffsetLightDir = false;
    m_PeraShadowThresholdAngleDeg = 60.0f;
    m_PeraShadowBlurSamplingCount = 8;
    m_PeraShadowBlurIntensity = 10.0f;
    m_PeraShadowBlurBias = 20.0f;
    m_UseHighLevelShadowTexForNPC = false;
    std::memset(m_SubProbe, 0, sizeof(m_SubProbe));
    std::memset(m_Place, 0, sizeof(m_Place));
    std::memset(m_IblNameSpec, 0, sizeof(m_IblNameSpec));
    std::memset(m_IblNameDiff, 0, sizeof(m_IblNameDiff));
    std::memset(m_IblNameMetal, 0, sizeof(m_IblNameMetal));
}

// The parameters of one category of the archive (0x480 bytes): "default" and the others the
// renderer's vectors of twelve hold. Assigning one keeps its category.
struct RenderParamsEntry : public RenderParams {
    // Value-initialises the entry and sets the defaults (0x71003532c4; inline: main builds the
    // entries in Renderer::initialize in place).
    inline RenderParamsEntry() {
        std::memset(this, 0, sizeof(*this));
        init();
        std::memset(m_Category, 0, sizeof(m_Category));
    }
    RenderParamsEntry& operator=(const RenderParamsEntry& other) {
        if (this != &other) {
            RenderParams::operator=(other);
        }
        return *this;
    }

    char m_Category[0x8];  // 0x46d: the prefix of its keys ("default", ...)
};
static_assert(sizeof(RenderParamsEntry) == 0x480, "RenderParamsEntry size");
static_assert(offsetof(RenderParamsEntry, m_Category) == 0x46d, "RenderParamsEntry m_Category offset");

// A blend of two parameter sets: calc writes the parameters `m_Rate` of the way from `m_From`
// to `m_To` into the base and returns it.
struct RenderParamsBlend : public RenderParams {
    RenderParamsBlend() {
        std::memset(static_cast<RenderParams*>(this), 0, sizeof(RenderParams));
        init();
    }
    // 0x710034bda4. `snap` is not traced yet.
    const RenderParams* calc(bool snap);

    const RenderParams* m_From;  // 0x470
    const RenderParams* m_To;    // 0x478
    f32 m_Rate;                  // 0x480
};
static_assert(sizeof(RenderParamsBlend) == 0x490, "RenderParamsBlend layout");
static_assert(offsetof(RenderParamsBlend, m_From) == 0x470, "RenderParamsBlend layout");
static_assert(offsetof(RenderParamsBlend, m_Rate) == 0x480, "RenderParamsBlend layout");

}  // namespace gfx
