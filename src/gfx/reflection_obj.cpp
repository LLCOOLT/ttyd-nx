// gfx::ReflectionObj.
//
// Lambda numbers: main numbers the element filters of draw and its helpers $_0-$_12 and the
// constructor's state lambdas $_13-$_40, so the constructor comes last here.

#include "gfx/reflection_obj.h"

#include <algorithm>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(ReflectionObj, m_Scene) == 0x630, "");
static_assert(offsetof(ReflectionObj, m_StencilStates) == 0xaa0, "");
static_assert(offsetof(ReflectionObj, m_EqualDepth) == 0xdc0, "");
static_assert(offsetof(ReflectionObj, m_UniformBuffers) == 0xdf8, "");
static_assert(offsetof(ReflectionObj, m_PointSampler) == 0xfd8, "");
static_assert(offsetof(ReflectionObj, m_IsForwardEnabled) == 0x1311, "");

namespace {

// The model shaders whose elements take part in the reflections (a bit test in main).
bool IsReflectedShader(s32 type) {
    switch (type) {
    case 0:
    case 2:
    case 4:
    case 15:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 27:
    case 32:
    case 36:
    case 37:
    case 41:
    case 42:
        return true;
    default:
        return false;
    }
}

// The same set and shader 43, for the plane reflection.
bool IsPlaneReflectedShader(s32 type) {
    switch (type) {
    case 0:
    case 2:
    case 4:
    case 15:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 27:
    case 32:
    case 36:
    case 37:
    case 41:
    case 42:
    case 43:
        return true;
    default:
        return false;
    }
}

// Gives the vertex and pixel shaders the view constants of `camera`.
inline void SetCameraConstants(CommandBuffer& buffer, const Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
}

// Runs the compute shader over half of `width` x `height`, in groups of 8 x 8.
inline void DispatchHalf(CommandBuffer& buffer, s32 width, s32 height) {
    s32 halfWidth = width / 2;
    s32 halfHeight = height / 2;
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().Dispatch((halfWidth + 7) / 8, (halfHeight + 7) / 8, 1);
}

}  // namespace

// Incomplete: only the element pickups (and their filters, $_0-$_4) are written; the passes
// around them are not decompiled yet, so the function stays U.
void ReflectionObj::draw(CommandBuffer& buffer) {
    if (!m_IsDeferredEnabled) {
        return;
    }
    element::Manager* elements = m_Scene->m_ElementManager.get();
    u32 mask = m_IsForwardEnabled && m_IsSsrEnabled ? 0x101 : 0x100;
    bool picksOverlay = m_SkipsArPixel;
    elements->pickup(
        [mask, picksOverlay](const element::Element* e) {
            if (e->m_ShaderType == 0x2e) {
                return true;
            }
            if (picksOverlay && e->m_CollectType == 0x100) {
                return true;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & mask) != 0;
        },
        0);
    elements->pickup(
        [mask, picksOverlay](const element::Element* e) {
            if (e->m_ShaderType == 0x2e) {
                return true;
            }
            if (picksOverlay && e->m_CollectType == 0x100) {
                return true;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & mask) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (!IsReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 0x80) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType != 1 || !IsReflectedShader(e->m_ShaderType)) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 2) != 0;
        },
        0);
    elements->pickup(
        [](const element::Element* e) {
            if (!IsPlaneReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && shape->m_PlaneReflectionCount > 0;
        },
        0);
    if (_isExistForwardReflectionFace()) {
        _pickupForForward();
    }
    _drawPlaneReflectionDepth(buffer);
}

// Incomplete: only the pickup is written (the function stays U).
bool ReflectionObj::_drawReflectionCoating(CommandBuffer& buffer, ColorBuffer* color, ColorBuffer* depth) {
    if (color == nullptr) {
        return false;
    }
    u32 mask = 8;
    s32 count = m_Scene->m_ElementManager->pickup(
        [mask](const element::Element* e) {
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (e->m_CollectType & 1) != 0 && (shape->m_SpecialMask & mask) != 0;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    return count >= 1;
}

bool ReflectionObj::_drawRealReflection(CommandBuffer& buffer) {
    bool isDrawn = false;
    if (isFaceTargetEnabled() && m_FaceTargetRenderSize._v[0] > 0.0f && m_FaceTargetRenderSize._v[1] > 0.0f &&
        m_FaceTargetRenderSize._v[2] > 0.0f) {
    if (m_RealFrame != nullptr) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType == 1 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 0x10) != 0) {
                return true;
            }
            return false;
        },
        0);
    m_RealFrame->clearColors(buffer);
    if (count > 0) {
    m_RealFrame->clearDepthStencil(buffer);
    m_RealFrame->setRenderTargets(buffer);
    m_RealFrame->setViewport(buffer);
    SetCameraConstants(buffer, m_RealCamera);
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, 0, 0x25);
    // The compute shader fills mip levels 1 to 3 from the first.
    m_RealMipShader->load(buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, m_RealFrame->m_Colors[0]->getImageSlot(0),
                                          m_LinearSampler.m_Slot);
    buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, m_RealFrame->m_Colors[0]->getImageSlot(1));
    buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute, m_RealFrame->m_Colors[0]->getImageSlot(2));
    buffer.current().SetImage(2, nn::gfx::ShaderStage_Compute, m_RealFrame->m_Colors[0]->getImageSlot(3));
    DispatchHalf(buffer, m_RealFrame->m_Colors[0]->m_Info->GetWidth(), m_RealFrame->m_Colors[0]->m_Info->GetHeight());
    isDrawn = true;
    }
    }
    }
    if (!isRealTargetEnabled()) {
        return isDrawn;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            if (e->m_CollectType == 1 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 0x10) != 0) {
                return true;
            }
            return false;
        },
        1);
    buffer.current().ClearColor(m_RealPlaneColor->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    if (count > 0) {
        buffer.current().ClearDepthStencil(m_RealPlaneDepth->m_Targets.get(), 1.0f, 0,
                                           nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        const nn::gfx::ColorTargetView* target = m_RealPlaneColor->m_Targets.get();
        buffer.current().SetRenderTargets(target != nullptr ? 1 : 0, &target, m_RealPlaneDepth->m_Targets.get());
        s32 width = std::min(m_RealPlaneDepth->m_Info->GetWidth(), m_RealPlaneWidth);
        s32 height = std::min(m_RealPlaneDepth->m_Info->GetHeight(), m_RealPlaneHeight);
        m_Manager->setViewport(buffer, width, height);
        SetCameraConstants(buffer, m_RealPlaneCamera);
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, 0, m_RealTargetUsesShading ? 0x20 : 0x25);
        isDrawn = true;
    }
    if (m_RealTargetUsesMipmap && m_RealPlaneColor->m_ViewCount >= 4) {
        m_RealPlaneMipShader->load(buffer.current());
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Compute, m_RealPlaneColor->getImageSlot(0),
                                              m_LinearSampler.m_Slot);
        buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, m_RealPlaneColor->getImageSlot(1));
        buffer.current().SetImage(1, nn::gfx::ShaderStage_Compute, m_RealPlaneColor->getImageSlot(2));
        buffer.current().SetImage(2, nn::gfx::ShaderStage_Compute, m_RealPlaneColor->getImageSlot(3));
        DispatchHalf(buffer, m_RealPlaneWidth, m_RealPlaneHeight);
    }
    return isDrawn;
}

// Incomplete: only the pickup is written.
void ReflectionObj::_drawPlaneReflectionDepth(CommandBuffer& buffer) {
    m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            if (!IsPlaneReflectedShader(e->m_ShaderType) || e->m_CollectType != 1) {
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && shape->m_PlaneReflectionCount > 0;
        },
        0);
}

s32 ReflectionObj::_pickupForForward() const {
    return m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            Shape* shape = e->m_Owner.get<Shape>();
            return shape != nullptr && (shape->m_SpecialMask & 1) != 0;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
}

bool ReflectionObj::_isExistForwardReflectionFace() const {
    return m_Scene->m_ElementManager->pickup(
               [](const element::Element* e) {
                   return e->m_CollectType == 2 && IsReflectedShader(e->m_ShaderType) && (e->m_Flags & 2) != 0;
               },
               0) > 0;
}

void ReflectionObj::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        resetParams();
    }
    archive.pushPrefix("ssr");
    exchangeVisible(archive);
    archive.exchange("isActiveSSR", &m_IsSsrEnabled, m_IsSsrEnabled);
    archive.exchange("isActiveDefferd", &m_IsDeferredEnabled, m_IsDeferredEnabled);
    archive.exchange("isActiveOnForward", &m_IsForwardEnabled, m_IsForwardEnabled);
    archive.exchange("isActiveModelReflection", &m_IsModelReflectionEnabled, m_IsModelReflectionEnabled);
    archive.exchange("isActiveModelReflectionFaceTarget", &m_IsFaceTargetEnabled, m_IsFaceTargetEnabled);
    archive.exchange("isActiveModelReflectionRealTarget", &m_IsRealTargetEnabled, m_IsRealTargetEnabled);
    archive.exchange("colorRange", &m_ColorRange, m_ColorRange);
    archive.exchange("rayMaxLength", &m_RayMaxLength, m_RayMaxLength);
    archive.exchange("rayStepLength", &m_RayStepLength, m_RayStepLength);
    archive.exchange("rayMaxLength2", &m_RayMaxLength2, m_RayMaxLength2);
    archive.exchange("rayStepLength2", &m_RayStepLength2, m_RayStepLength2);
    archive.exchange("maxTickness", &m_MaxThickness, m_MaxThickness);
    archive.exchange("maxTicknessLong", &m_MaxThicknessLong, m_MaxThicknessLong);
    archive.exchange("maskByDetail", &m_MasksByDetail, m_MasksByDetail);
    archive.exchange("normalYThreshold", &m_NormalYThreshold, m_NormalYThreshold);
    archive.exchange("normalYAbs", &m_IsNormalYAbs, m_IsNormalYAbs);
    archive.exchange("rayZThreshold", &m_RayZThreshold, m_RayZThreshold);
    archive.pushPrefix("new");
    archive.exchange("bufferDiv", &m_BufferDiv, m_BufferDiv);
    archive.exchange("bufferDivY", &m_BufferDivY, m_BufferDivY);
    archive.exchange("skipSunSpecular", &m_SkipsSunSpecular, m_SkipsSunSpecular);
    archive.exchange("skipSunSpecular_ssr", &m_SkipsSunSpecularSsr, m_SkipsSunSpecularSsr);
    archive.exchange("prevOtherReflection", &m_UsesPrevOtherReflection, m_UsesPrevOtherReflection);
    archive.exchange("onlyIBL", &m_IsOnlyIbl, m_IsOnlyIbl);
    archive.exchange("skipARPixel", &m_SkipsArPixel, m_SkipsArPixel);
    archive.exchange("useFillEdge", &m_UsesFillEdge, m_UsesFillEdge);
    archive.exchange("baseBlurMin", &m_BaseBlurMin, m_BaseBlurMin);
    archive.exchange("baseBlurMax", &m_BaseBlurMax, m_BaseBlurMax);
    archive.exchange("incBlurPer1cm", &m_IncBlurPer1cm, m_IncBlurPer1cm);
    archive.exchange("blurSizeMax", &m_BlurSizeMax, m_BlurSizeMax);
    archive.exchange("blurSampleCountMax", &m_BlurSampleCountMax, m_BlurSampleCountMax);
    archive.exchange("blurEx", &m_IsBlurEx, m_IsBlurEx);
    archive.exchange("rayMaxLength_short", &m_RayMaxLengthShort, m_RayMaxLengthShort);
    archive.exchange("rayThickness_short", &m_RayThicknessShort, m_RayThicknessShort);
    archive.exchange("rayMaxLength_long", &m_RayMaxLengthLong, m_RayMaxLengthLong);
    archive.exchange("rayThickness_long", &m_RayThicknessLong, m_RayThicknessLong);
    archive.exchange("rayMaxLength_side", &m_RayMaxLengthSide, m_RayMaxLengthSide);
    archive.exchange("colorIntensity_begin", &m_ColorIntensityBegin, m_ColorIntensityBegin);
    archive.exchange("colorIntensity_end", &m_ColorIntensityEnd, m_ColorIntensityEnd);
    archive.exchange("colorIntensity_distance", &m_ColorIntensityDistance, m_ColorIntensityDistance);
    archive.exchange("colorIntensity_linearRatio", &m_ColorIntensityLinearRatio, m_ColorIntensityLinearRatio);
    archive.exchange("colorIntensity_chara_enable", &m_IsCharaColorIntensityEnabled,
                     m_IsCharaColorIntensityEnabled);
    archive.exchange("colorIntensity_chara_onlyAR", &m_IsCharaColorIntensityOnlyAr, m_IsCharaColorIntensityOnlyAr);
    archive.exchange("colorIntensity_chara_begin", &m_CharaColorIntensityBegin, m_CharaColorIntensityBegin);
    archive.exchange("colorIntensity_chara_end", &m_CharaColorIntensityEnd, m_CharaColorIntensityEnd);
    archive.exchange("colorIntensity_chara_distance", &m_CharaColorIntensityDistance,
                     m_CharaColorIntensityDistance);
    archive.exchange("directColorRatio", &m_DirectColorRatio, m_DirectColorRatio);
    archive.exchange("sideFaceBrightness", &m_SideFaceBrightness, m_SideFaceBrightness);
    archive.exchange("hideShortStep", &m_HideShortStep, m_HideShortStep);
    archive.exchange("blockingSlipThrough", &m_IsBlockingSlipThrough, m_IsBlockingSlipThrough);
    archive.exchange("lengthFade_short", &m_LengthFadeShort, m_LengthFadeShort);
    archive.exchange("lengthFade_long", &m_LengthFadeLong, m_LengthFadeLong);
    archive.exchange("strideNearLength", &m_StrideNearLength, m_StrideNearLength);
    archive.exchange("strideShort", &m_StrideShort, m_StrideShort);
    archive.exchange("strideLong", &m_StrideLong, m_StrideLong);
    archive.exchange("startStep", &m_StartStep, m_StartStep);
    archive.exchange("stepLoopLimit", &m_StepLoopLimit, m_StepLoopLimit);
    archive.exchange("disableUpperRange", &m_DisableUpperRange, m_DisableUpperRange);
    archive.exchange("screenFadeRange", &m_ScreenFadeRange, m_ScreenFadeRange);
    archive.exchange("screenEndCorrect", &m_CorrectsScreenEnd, m_CorrectsScreenEnd);
    archive.exchange("clearColorAlpha", &m_ClearColorAlpha, m_ClearColorAlpha);
    archive.pushPrefix("ar");
    archive.exchange("chara_use", &m_UsesChara, m_UsesChara);
    archive.exchange("chara_length", &m_CharaLength, m_CharaLength);
    archive.exchange("chara_lengthHeightScale", &m_CharaLengthHeightScale, m_CharaLengthHeightScale);
    archive.popPrefix();
    archive.pushPrefix("model_ref");
    archive.exchange("rayMaxLength", &m_ModelRayMaxLength, m_ModelRayMaxLength);
    archive.exchange("lengthFade", &m_ModelLengthFade, m_ModelLengthFade);
    archive.exchange("mref_baseAlpha", &m_ModelBaseAlpha, m_ModelBaseAlpha);
    archive.exchange("shadowIntensity", &m_ModelShadowIntensity, m_ModelShadowIntensity);
    archive.exchange("colorIntensity_distance", &m_ModelColorIntensityDistance, m_ModelColorIntensityDistance);
    archive.exchange("colorIntensity_begin", &m_ModelColorIntensityBegin, m_ModelColorIntensityBegin);
    archive.exchange("colorIntensity_end", &m_ModelColorIntensityEnd, m_ModelColorIntensityEnd);
    archive.exchange("colorIntensity_chara", &m_ModelCharaColorIntensity, m_ModelCharaColorIntensity);
    archive.exchange("useCharaFront", &m_ModelUsesCharaFront, m_ModelUsesCharaFront);
    archive.exchange("mipOfs", &m_ModelMipOffset, m_ModelMipOffset);
    archive.exchange("mipScale", &m_ModelMipScale, m_ModelMipScale);
    archive.exchange("chara_mipOfs", &m_ModelCharaMipOffset, m_ModelCharaMipOffset);
    archive.exchange("chara_mipScale", &m_ModelCharaMipScale, m_ModelCharaMipScale);
    archive.exchange("chara_mipUse", &m_ModelUsesCharaMip, m_ModelUsesCharaMip);
    archive.exchange("ambient", &m_ModelAmbient, m_ModelAmbient);
    bool isReading = false;
    if (m_IsFaceTargetEnabled || archive.m_IsReading) {
        archive.exchange("faceTarget_eye", &m_FaceTargetEye, m_FaceTargetEye);
        archive.exchange("faceTarget_at", &m_FaceTargetAt, m_FaceTargetAt);
        archive.exchange("faceTarget_renderSize", &m_FaceTargetRenderSize, m_FaceTargetRenderSize);
        isReading = archive.m_IsReading;
    }
    if (m_IsRealTargetEnabled || isReading) {
        archive.exchange("realTarget_normal", &m_RealTargetNormal, m_RealTargetNormal);
        archive.exchange("realTarget_point", &m_RealTargetPoint, m_RealTargetPoint);
        archive.exchange("realTarget_useMipmap", &m_RealTargetUsesMipmap, m_RealTargetUsesMipmap);
        archive.exchange("realTarget_useShading", &m_RealTargetUsesShading, m_RealTargetUsesShading);
        archive.exchange("realTarget_resolution_level", &m_RealTargetResolutionLevel, m_RealTargetResolutionLevel);
    }
    archive.popPrefix();
    archive.pushPrefix("plane_depth");
    bool isEnabled = m_IsPlaneDepthEnabled;
    if (archive.m_IsReading) {
        isEnabled = true;
    }
    archive.exchange("planeDepth_enable", &m_IsPlaneDepthEnabled, isEnabled);
    archive.exchange("planeDepth_yBase", &m_PlaneDepthYBase, m_PlaneDepthYBase);
    archive.exchange("planeDepth_yRange", &m_PlaneDepthYRange, m_PlaneDepthYRange);
    archive.popPrefix();
    archive.popPrefix();
    archive.exchange("rmap_intensity", &m_RmapIntensity, m_RmapIntensity);
    archive.exchange("rmap_intensity_v", &m_RmapIntensityV, m_RmapIntensityV);
    archive.exchange("rmap_useDetailTex", &m_RmapUsesDetailTex, m_RmapUsesDetailTex);
    archive.exchange("rmap_bakeShadowIntensity", &m_RmapBakeShadowIntensity, m_RmapBakeShadowIntensity);
    archive.exchange("rmap_dynamicShadowIntensity", &m_RmapDynamicShadowIntensity, m_RmapDynamicShadowIntensity);
    archive.popPrefix();
}

// Incomplete: the shaders, uniform buffers, textures and parameters set up before the states are
// not decompiled yet (the function stays U); the states and samplers are in main's order.
ReflectionObj::ReflectionObj(Manager& manager)
    : ScreenSpaceObj(manager, {0, true, 0, 7, 7, nn::gfx::ComparisonFunction_Always, true}) {
    util::InitializeDepthStencilState(
        &m_StencilStates[0],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[1],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[2],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x44);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[3],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[4],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0x46);
            info.SetStencilWriteMask(5);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(3);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[5],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(6);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Greater);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[11],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[12],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[13],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(0xf);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[9],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Invert);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[10],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(2);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[14],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[15],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0xb);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[16],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(5);
            info.SetStencilWriteMask(0);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[17],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[18],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            info.SetStencilWriteMask(8);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(9);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[6],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(0);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[7],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(4);
            info.SetStencilWriteMask(4);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(4);
            back.SetStencilRef(4);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[8],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(2);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            front.SetStencilRef(2);
            back.SetStencilRef(2);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[0],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[1],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetStencilRef(1);
            back.SetStencilRef(1);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthStates[2],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilStates[19],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_EqualDepth,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        },
        &m_Finalizer);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    m_BilinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipPoint);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
}

ReflectionObj::~ReflectionObj() {
    m_Finalizer.finalize();
}

}  // namespace gfx
