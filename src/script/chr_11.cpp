// The script namespace `chr`: a character's model (textures, locators, shadows, lights, clipping and
// fades).

#include <algorithm>
#include <functional>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/models/default_obj.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/color.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;
using gfx::models::DefaultObj;
using gfx::models::ModelMaterial;
using gfx::models::StencilShadow;

#define HIDDEN __attribute__((visibility("hidden")))

// Script constants (registered by address).
static const s32 UpdateOptimizeMode_Disable = 0;
static const s32 UpdateOptimizeMode_Enable_MdlSrt_BV = 1;
static const s32 UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt = 2;

// FAKE: wld::Handle::get() and util::HandleBase::get() with the handle's serial read into a local:
// the natives of this file load it before the slot's (docs/FAKES.md).
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

// Calls `func` with each of the character's render objects.
static void ForEachModel(ChrHandle handle, const std::function<void(DefaultObj*)>& func) {
    wld::chr::ForEachModel(GetObject(handle), func);
}

// Sets the colour drawn over the character's current render object, or over all of them.
void SetAlbedoAndEmission_Internal(ChrHandle handle, bool all_model, math::Vec3& albedo, f32 alpha, f32 emission,
                                   f32 emission_alpha) {
    std::function<void(DefaultObj*)> func = [&albedo, &alpha, &emission, &emission_alpha](DefaultObj* model) {
        gfx::OverWriteColorComponent* color = model->getComponent<gfx::OverWriteColorComponent>();
        color->m_Enable = true;
        color->m_Albedo = albedo;
        color->m_Alpha = alpha;
        if (emission >= 0.0f) {
            color->m_Emission = emission;
            color->m_EmissionAlpha = emission_alpha;
        } else {
            color->m_EmissionAlpha = 0.0f;
        }
    };
    if (all_model) {
        wld::chr::ForEachModel(GetObject(handle), func);
    } else if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            func(model);
        }
    }
}

// Removes that colour again.
void SetDisableAlbedoAndEmission_Internal(ChrHandle handle, bool all_model) {
    std::function<void(DefaultObj*)> func = [](DefaultObj* model) {
        gfx::OverWriteColorComponent* color = model->getComponent<gfx::OverWriteColorComponent>();
        color->m_Enable = false;
        color->m_EnableToTargetNode = false;
    };
    if (all_model) {
        wld::chr::ForEachModel(GetObject(handle), func);
    } else if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            func(model);
        }
    }
}

// FAKE: natives not decompiled yet, declared for their registration records.
static void SetMainAlbedoTexture(ChrHandle handle, const as::string& color) {
    GetObject(GetObject(handle)->m_Model)->replaceTexture("Main_Albedo", color.c_str());
    as::Context::current()->done();
}

static void ReplaceTexture(ChrHandle handle, as::string base_name, as::string sub_name) {
    as::Context::current()->done();
    GetObject(GetObject(handle)->m_Model)->replaceTexture(base_name.c_str(), sub_name.c_str());
}

HIDDEN math::Vec3 GetLctPos(ChrHandle, const as::string&);
HIDDEN math::Vec3 GetLctRot(ChrHandle, const as::string&);
HIDDEN math::Mtx43 GetLctMtx(ChrHandle, const as::string&);
HIDDEN void EditLctLocal(ChrHandle, const as::string&, const math::Mtx43&);
HIDDEN as::string GetLctName(ChrHandle, s32);
HIDDEN bool IsValidLct(ChrHandle, const as::string&);
HIDDEN bool IsLctVisible(ChrHandle, const as::string&, bool);
HIDDEN void TrySetLctVisible(ChrHandle, const as::string&, bool);
HIDDEN void SetLctVisible(ChrHandle, const as::string&, bool);
HIDDEN void SetLctPosition(ChrHandle, const as::string&, math::Vec3);
HIDDEN void SetLctPositionX(ChrHandle, const as::string&, f32);
HIDDEN void SetLctPositionY(ChrHandle, const as::string&, f32);
HIDDEN void SetLctPositionZ(ChrHandle, const as::string&, f32);
HIDDEN void SetLctScale(ChrHandle, const as::string&, math::Vec3);
HIDDEN void SetLctScaleX(ChrHandle, const as::string&, f32);
HIDDEN void SetLctScaleY(ChrHandle, const as::string&, f32);
HIDDEN void SetLctScaleZ(ChrHandle, const as::string&, f32);
HIDDEN void SetLctRot(ChrHandle, const as::string&, math::Vec3);
HIDDEN void SetLctRotX(ChrHandle, const as::string&, f32);
HIDDEN void SetLctRotY(ChrHandle, const as::string&, f32);
HIDDEN void SetLctRotZ(ChrHandle, const as::string&, f32);
HIDDEN void SetLctMatrix(ChrHandle, const as::string&, const math::Mtx43&);
static void SetCastShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_CastShadow = enable;
        }
    }
    as::Context::current()->done();
}

static void SetStencilShadowLength(ChrHandle handle, f32 length) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Length = std::min(std::max(length, 0.5f), 1000.0f);
            }
        }
    }
    as::Context::current()->done();
}

static void SetStencilShadowDarkness(ChrHandle handle, f32 darkness) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Darkness = std::min(std::max(darkness, 0.0f), 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

static void SetStencilShadowBlur(ChrHandle handle, f32 blur) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Blur = std::min(std::max(blur, 0.0f), 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

static void SetStencilShadowRadius(ChrHandle handle, f32 radius) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Radius = std::max(radius, 0.0f);
            }
        }
    }
    as::Context::current()->done();
}

static void SetCastSunShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_CastShadow = enable;
        }
    }
    as::Context::current()->done();
}

static void SetCastOmniShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_CastOmniShadow = enable;
        }
    }
    as::Context::current()->done();
}

static void SetCastStencilShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_CastStencilShadow = enable;
        }
    }
    as::Context::current()->done();
}

static void SetReceiveStencilShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_ReceiveStencilShadow = enable;
        }
    }
    as::Context::current()->done();
}

static void SetForceCalcBounding(ChrHandle handle) {
    as::Context::current()->done();
}

static void ChangeLayer(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_LAYER;
        }
    }
    as::Context::current()->done();
}

static void ResetChangeLayer(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
    }
    as::Context::current()->done();
}

static void RenderPassAfter2D(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_RenderPass = DefaultObj::RENDER_PASS_AFTER_2D;
        }
    }
    as::Context::current()->done();
}

static void SetDrawType(ChrHandle handle, s32 drawType) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            s32 count = model->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                ModelMaterial* material = model->m_Materials[i];
                if (material->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER ||
                    (model->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER &&
                     model->m_RenderPass == DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType = drawType;
                }
            }
        }
    }
    as::Context::current()->done();
}

static void SetDefaultDrawType(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            s32 count = model->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                ModelMaterial* material = model->m_Materials[i];
                if (material->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER ||
                    (model->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER &&
                     model->m_RenderPass == DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType = -1;
                }
            }
        }
    }
    as::Context::current()->done();
}

static void UsePlayerSilhouette(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_PlayerSilhouette = 0xff;
        }
    }
    as::Context::current()->done();
}

static void NoUsePlayerSilhouette(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_PlayerSilhouette = 0;
        }
    }
    as::Context::current()->done();
}

static void SetLightCastShadowEnable(ChrHandle handle, const as::string& light_name, bool enable_cast_shadow) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, enable_cast_shadow](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_CastShadow = enable_cast_shadow;
                }
            });
        }
    }
    as::Context::current()->done();
}

static void SetLightApplyBackSurface(ChrHandle handle, const as::string& light_name, bool apply_back_surface) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, apply_back_surface](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_ApplyBackSurface = apply_back_surface;
                }
            });
        }
    }
    as::Context::current()->done();
}

static void FadeInLight(ChrHandle handle, const as::string& light_name, s32 frame) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            const char* name = light_name.c_str();
            if (model->m_LightAnim == nullptr) {
                for (gfx::models::ModelLight& light : model->m_Lights) {
                    if (light.m_Name == name) {
        if (frame <= 0) {
                            light.m_Fade = 1.0f;
                        } else {
                            light.m_Fade = 0.0f;
                            light.m_FadeStep = 1.0f / frame;
                        }
                        break;
                    }
                }
            }
        }
    }
    as::Context::current()->done();
}

static void FadeOutLight(ChrHandle handle, const as::string& light_name, s32 frame) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            const char* name = light_name.c_str();
            if (model->m_LightAnim == nullptr) {
                for (gfx::models::ModelLight& light : model->m_Lights) {
                    if (light.m_Name == name) {
                        if (frame <= 0) {
                            light.m_Fade = 0.0f;
                        } else {
                            light.m_Fade = 1.0f;
                            light.m_FadeStep = -1.0f / frame;
                        }
                        break;
                    }
                }
            }
        }
    }
    as::Context::current()->done();
}

static void SetLightVisible(ChrHandle handle, const as::string& light_name, bool visible) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, visible](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_Visible = visible;
                }
            });
        }
    }
    as::Context::current()->done();
}

static void SetLightVisibleAll(ChrHandle handle, bool visible) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->forEachLight([visible](const std::string& light, gfx::LightInfo& info) { info.m_Visible = visible; });
        }
    }
    as::Context::current()->done();
}

static void SetLightIntensitySubMul(ChrHandle handle, const as::string& light_name, f32 intensity) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, intensity](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_IntensitySubMul = intensity;
                }
            });
        }
    }
    as::Context::current()->done();
}

static void SetLightIntensitySubMulAll(ChrHandle handle, f32 intensity) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->forEachLight(
                [intensity](const std::string& light, gfx::LightInfo& info) { info.m_IntensitySubMul = intensity; });
        }
    }
    as::Context::current()->done();
}

static void EnableLightRadiusScale(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->forEachLight([](const std::string& light, gfx::LightInfo& info) { info.m_RadiusScale = true; });
        }
    }
    as::Context::current()->done();
}

static void MaskFromGfxFilter(ChrHandle handle) {
    ForEachModel(handle, [](DefaultObj* model) { model->m_MaskFromGfxFilter = true; });
    as::Context::current()->done();
}

static void UnmaskFromGfxFilter(ChrHandle handle) {
    ForEachModel(handle, [](DefaultObj* model) { model->m_MaskFromGfxFilter = false; });
    as::Context::current()->done();
}

static void MaskFromGfxFilter_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        model->setNodeCategory(std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_GFX_FILTER_MASK);
    });
    as::Context::current()->done();
}

static void UnmaskFromGfxFilter_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        model->setNodeCategory(std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_NONE);
    });
    as::Context::current()->done();
}

static void MaskFromAfterUI_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        model->setNodeCategory(std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_AFTER_UI);
    });
    as::Context::current()->done();
}

HIDDEN void SetLongSsrTarget(ChrHandle, const as::string&, bool);
HIDDEN void EntryVirtualScene(ChrHandle, bool, f32, bool);
HIDDEN void SetTargetMonitorID(ChrHandle, s32);
HIDDEN void SetMonitorId(ChrHandle, s32);
HIDDEN void EnableMonitorFilter(ChrHandle);
HIDDEN void DisableMonitorFilter(ChrHandle);
HIDDEN void SetMonitorFilterParams(ChrHandle, math::Vec3, f32, f32);
static void ChangeDisplayTypeToPhoto(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_PHOTO;
        }
    }
    as::Context::current()->done();
}

HIDDEN void ChangeDisplayTypeToOceanClip(ChrHandle);
HIDDEN void ChangeDisplayTypeToOceanClipAsFillColor(ChrHandle, math::Vec3);
HIDDEN void ChangeDisplayTypeToDefault(ChrHandle);
static void SetUpdateOptimizedMode(ChrHandle handle, s32 mode) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_UpdateOptimizeMode = mode;
        }
    }
    as::Context::current()->done();
}

HIDDEN void SetPlaneClipLessThan(ChrHandle, f32);
HIDDEN void SetPlaneClipGreaterThan(ChrHandle, f32);
HIDDEN void DisablePlaneClip(ChrHandle);
HIDDEN void EnableModelFade_OriginalOpacity(ChrHandle);
static void SetModelFadeToDefault(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->setModelFadeToDefault();
    }
    as::Context::current()->done();
}

static void StartModelFadeIn(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->startModelFadeIn();
    }
    as::Context::current()->done();
}

static void StartModelFadeOut(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->startModelFadeOut();
    }
    as::Context::current()->done();
}

HIDDEN bool IsModelFadeOut(ChrHandle);
HIDDEN void LockModelFade(ChrHandle);
HIDDEN void UnlockModelFadeOut(ChrHandle);
static void ShadowOffOnModelFade(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            if (gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(model)) {
                fade->m_OnFadeOutStart = std::function<void(DefaultObj*)>([](DefaultObj* obj) {
                    if (obj != nullptr) {
                        obj->m_CastShadow = false;
                    }
                });
                fade->m_OnFadeInEnd = std::function<void(DefaultObj*)>([](DefaultObj* obj) {
                    if (obj != nullptr) {
                        obj->m_CastShadow = true;
                    }
                });
                fade->m_OnFadeOutEnd = std::function<void(DefaultObj*)>([](DefaultObj* obj) {
                    if (obj != nullptr && obj->m_CastShadow) {
                        obj->m_CastShadow = false;
                    }
                });
            }
        }
    }
    as::Context::current()->done();
}

static void SetRealIceModelMaskEnable(ChrHandle handle, bool enable) {
    as::Context::current()->done();
}

static void SetRealIceDistortionOnMask(ChrHandle handle, f32 distortion) {
    as::Context::current()->done();
}

HIDDEN void SetLctForProbe(ChrHandle, const as::string&);
HIDDEN void SetEnableReflectionMap(ChrHandle, bool);
HIDDEN void GetBoudingBox(ChrHandle, math::Vec3&, math::Vec3&);
static void SetTranslucentOpacity(ChrHandle handle, f32 opacity) {
    handle->m_Model->getObj()->setTranslucentOpacity(opacity);
    as::Context::current()->done();
}

HIDDEN void SetTranslucentBlendColor(ChrHandle, const math::Vec3&);
HIDDEN void SetTranslucentBlendColor(ChrHandle, const math::Vec3&, f32);
static void SetEmission(ChrHandle handle, const as::string& name, f32 emission) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    model->setEmission(name.c_str(), emission);
    as::Context::current()->done();
}

static void SetOpacity(ChrHandle handle, const as::string& name, f32 opacity) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    model->setOpacity(name.c_str(), opacity);
    as::Context::current()->done();
}

static void SetBakeFade(ChrHandle handle, const as::string& name, f32 bake_fade) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    model->setBakeFade(name.c_str(), bake_fade);
    as::Context::current()->done();
}

static void SetEmission_AllModel_AllMaterial(ChrHandle handle, f32 emission) {
    ForEachModel(handle, [&emission](DefaultObj* model) { model->setEmissionAllMaterial(emission); });
    as::Context::current()->done();
}

static void SetFakeHighlight_AnisoSpin(ChrHandle handle, const as::string& name, f32 fake_highlight_rate) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    model->setFakeHighlightAnisoSpin(name.c_str(), fake_highlight_rate);
    as::Context::current()->done();
}

HIDDEN void SetOpacityToDecal(ChrHandle, const as::string&, f32);
static void SetParam0f(ChrHandle handle, const as::string& name, f32 param_0f) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    model->setParam0f(name.c_str(), param_0f);
    as::Context::current()->done();
}

static void SetLOD1(ChrHandle handle, f32 dist) {
    handle->m_LOD1Dist = dist;
    as::Context::current()->done();
}

static void SetLOD2(ChrHandle handle, f32 dist) {
    handle->m_LOD2Dist = dist;
    as::Context::current()->done();
}

static void SetStainEffectWrinkleAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

static void SetStainEffectWhiteAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

static void SetStainEffectDirtAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

HIDDEN void SetHologramEffectLevel(ChrHandle, s32, bool);
HIDDEN void SetHologramEffectShow(ChrHandle, s32);
HIDDEN void SetHologramEffectHide(ChrHandle, s32);
static void SkipFrustumCulling(ChrHandle handle, bool skip) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_SkipFrustumCulling = skip;
        }
    }
    as::Context::current()->done();
}

static void SetAlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission) {
    SetAlbedoAndEmission_Internal(handle, false, albedo, alpha, emission, 1.0f);
    as::Context::current()->done();
}

static void SetAlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission, f32 emission_alpha) {
    SetAlbedoAndEmission_Internal(handle, false, albedo, alpha, emission, emission_alpha);
    as::Context::current()->done();
}

static void SetAllModel_AlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission,
                                          f32 emission_alpha) {
    SetAlbedoAndEmission_Internal(handle, true, albedo, alpha, emission, emission_alpha);
    as::Context::current()->done();
}

static void SetDisableAlbedoAndEmission(ChrHandle handle) {
    SetDisableAlbedoAndEmission_Internal(handle, false);
    as::Context::current()->done();
}

static void SetDisableAllModel_AlbedoAndEmission(ChrHandle handle) {
    SetDisableAlbedoAndEmission_Internal(handle, true);
    as::Context::current()->done();
}

HIDDEN void AlbedoAndEmissionToTargetNode(ChrHandle, const as::string&);
static void SetBlendType_OverWriteColor(ChrHandle handle, s32 blend_type) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_Model->getCurrentObj() : nullptr;
    if (gfx::OverWriteColorComponent* color = gfx::FindComponent<gfx::OverWriteColorComponent>(model)) {
        color->m_BlendType = blend_type;
    }
    as::Context::current()->done();
}

HIDDEN void SetMaskedOffscreenEnable(ChrHandle, const as::string&, bool, bool);
HIDDEN void SetFixZEnable(ChrHandle, bool);
HIDDEN void SetEffectGray(ChrHandle, bool, f32);
HIDDEN void SetReflectionFaceTarget(ChrHandle, bool);
HIDDEN void SetAfterReflectionEnable(ChrHandle, bool);
static void SetAfterReflectionIgnoreCategoryFlag(ChrHandle handle, bool ignore) {
    if (Chr* chr = handle.get()) {
        DefaultObj* model = chr->m_Model->getCurrentObj();
        if (gfx::AfterReflectionComponent* reflection = gfx::FindComponent<gfx::AfterReflectionComponent>(model)) {
            reflection->m_Setting->m_IgnoreCategoryFlag = true;
        }
    }
    as::Context::current()->done();
}

HIDDEN void ClearAfterReflectionShapeList(ChrHandle);
HIDDEN void AddAfterReflectionShape(ChrHandle, const as::string&);
static void SetBadgeColor(ChrHandle handle) {
    wld::chr::color::SetBadgeColor(handle);
    as::Context::current()->done();
}

static void SetBadgeColor(ChrHandle handle, s32 color) {
    wld::chr::color::SetBadgeColor(handle, color);
    as::Context::current()->done();
}

static s32 GetBadgeColor() {
    as::Context::current()->done();
    return wld::chr::color::GetBadgeColor();
}

HIDDEN void SetBadgeGold(ChrHandle);
HIDDEN void SetDecalIntensity(ChrHandle, const as::string&, f32);
HIDDEN f32 GetDecalIntensity(ChrHandle, const as::string&);
HIDDEN void SetDecalVisible(ChrHandle, const as::string&, bool);
HIDDEN void IsDecalVisible(ChrHandle, const as::string&);
HIDDEN void ChangeDecalPass(ChrHandle, const as::string&);
HIDDEN void SetSpecularIBL(ChrHandle, const as::string&, const as::string&);
HIDDEN void SetMetalSpecularIBL(ChrHandle, const as::string&, const as::string&);
HIDDEN void SetupChangeIBL(ChrHandle, const as::string&, const as::string&, const as::string&);
HIDDEN void SetCastPeraShadowEnable(ChrHandle, bool);
static void SetChannelPeraShadow(ChrHandle handle, s32 channel) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            if (gfx::PeraShadowComponent* shadow = gfx::FindComponent<gfx::PeraShadowComponent>(model)) {
                shadow->m_Channel = channel;
            }
        }
    }
    as::Context::current()->done();
}

HIDDEN void SetDarknessFilter_ForceFar(ChrHandle, const as::string&);
HIDDEN void SetDarknessFilter_NearFilterReceiver(ChrHandle, const as::string&);
HIDDEN void SetEventFilterLayer(ChrHandle, s32);
HIDDEN void SetForemostDrawCoating(ChrHandle, bool);
HIDDEN void SetDepthRWType(ChrHandle, const as::string&, s32);
HIDDEN void SetupDarknessEvent(ChrHandle);
HIDDEN void SetExEmissionParam(ChrHandle, f32, f32);
HIDDEN void SetAlphaToTargetShapes(ChrHandle, f32);
static void ResetSilhouetteVisibilitySource(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_Model->getCurrentObj()) {
            model->m_SilhouetteVisibilitySource = false;
        }
    }
}

HIDDEN void SetSilhouetteVisibilitySource(ChrHandle);

static as::RegisterGlobalProperty s_UpdateOptimizeMode_Disable("chr", "const as_s32 UpdateOptimizeMode_Disable", &UpdateOptimizeMode_Disable);
static as::RegisterGlobalProperty s_UpdateOptimizeMode_Enable_MdlSrt_BV("chr", "const as_s32 UpdateOptimizeMode_Enable_MdlSrt_BV", &UpdateOptimizeMode_Enable_MdlSrt_BV);
static as::RegisterGlobalProperty s_UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt("chr", "const as_s32 UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt", &UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt);
static as::RegisterGlobalFunction s_SetMainAlbedoTexture("chr", asFUNCTION(SetMainAlbedoTexture), "void SetMainAlbedoTexture(Handle handle, const ::string& color)");
static as::RegisterGlobalFunction s_ReplaceTexture("chr", asFUNCTION(ReplaceTexture), "void ReplaceTexture(Handle handle, string base_name, string sub_name)");
static as::RegisterGlobalFunction s_GetLctPos("chr", asFUNCTION(GetLctPos), "math::Vec3 GetLctPos(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_GetLctRot("chr", asFUNCTION(GetLctRot), "math::Vec3 GetLctRot(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_GetLctMtx("chr", asFUNCTION(GetLctMtx), "math::Mtx43 GetLctMtx(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_EditLctLocal("chr", asFUNCTION(EditLctLocal), "void EditLctLocal(Handle handle, const ::string& lct_name, const math::Mtx43& local)");
static as::RegisterGlobalFunction s_GetLctName("chr", asFUNCTION(GetLctName), "string GetLctName(Handle handle, int index = 0)");
static as::RegisterGlobalFunction s_IsValidLct("chr", asFUNCTION(IsValidLct), "bool IsValidLct(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_IsLctVisible("chr", asFUNCTION(IsLctVisible), "bool IsLctVisible(Handle handle, const ::string& bone_name, bool recursive)");
static as::RegisterGlobalFunction s_TrySetLctVisible("chr", asFUNCTION(TrySetLctVisible), "void TrySetLctVisible(Handle handle, const ::string& bone_name, bool visible)");
static as::RegisterGlobalFunction s_SetLctVisible("chr", asFUNCTION(SetLctVisible), "void SetLctVisible(Handle handle, const ::string& bone_name, bool visible)");
static as::RegisterGlobalFunction s_SetLctPosition("chr", asFUNCTION(SetLctPosition), "void SetLctPosition(Handle handle, const ::string& bone_name, math::Vec3 pos)");
static as::RegisterGlobalFunction s_SetLctPositionX("chr", asFUNCTION(SetLctPositionX), "void SetLctPositionX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctPositionY("chr", asFUNCTION(SetLctPositionY), "void SetLctPositionY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctPositionZ("chr", asFUNCTION(SetLctPositionZ), "void SetLctPositionZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctScale("chr", asFUNCTION(SetLctScale), "void SetLctScale(Handle handle, const ::string& bone_name, math::Vec3 scale)");
static as::RegisterGlobalFunction s_SetLctScaleX("chr", asFUNCTION(SetLctScaleX), "void SetLctScaleX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctScaleY("chr", asFUNCTION(SetLctScaleY), "void SetLctScaleY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctScaleZ("chr", asFUNCTION(SetLctScaleZ), "void SetLctScaleZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctRot("chr", asFUNCTION(SetLctRot), "void SetLctRot(Handle handle, const ::string& bone_name, math::Vec3 deg)");
static as::RegisterGlobalFunction s_SetLctRotX("chr", asFUNCTION(SetLctRotX), "void SetLctRotX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctRotY("chr", asFUNCTION(SetLctRotY), "void SetLctRotY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctRotZ("chr", asFUNCTION(SetLctRotZ), "void SetLctRotZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctMatrix("chr", asFUNCTION(SetLctMatrix), "void SetLctMatrix(Handle handle, const ::string& bone_name, const math::Mtx43& mtx)");
static as::RegisterGlobalFunction s_SetCastShadowEnable("chr", asFUNCTION(SetCastShadowEnable), "void SetCastShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetStencilShadowLength("chr", asFUNCTION(SetStencilShadowLength), "void SetStencilShadowLength(Handle handle, f32 length)");
static as::RegisterGlobalFunction s_SetStencilShadowDarkness("chr", asFUNCTION(SetStencilShadowDarkness), "void SetStencilShadowDarkness(Handle handle, f32 darkness)");
static as::RegisterGlobalFunction s_SetStencilShadowBlur("chr", asFUNCTION(SetStencilShadowBlur), "void SetStencilShadowBlur(Handle handle, f32 blur)");
static as::RegisterGlobalFunction s_SetStencilShadowRadius("chr", asFUNCTION(SetStencilShadowRadius), "void SetStencilShadowRadius(Handle handle, f32 radius)");
static as::RegisterGlobalFunction s_SetCastSunShadowEnable("chr", asFUNCTION(SetCastSunShadowEnable), "void SetCastSunShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCastOmniShadowEnable("chr", asFUNCTION(SetCastOmniShadowEnable), "void SetCastOmniShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCastStencilShadowEnable("chr", asFUNCTION(SetCastStencilShadowEnable), "void SetCastStencilShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetReceiveStencilShadowEnable("chr", asFUNCTION(SetReceiveStencilShadowEnable), "void SetReceiveStencilShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetForceCalcBounding("chr", asFUNCTION(SetForceCalcBounding), "void SetForceCalcBounding(Handle handle)");
static as::RegisterGlobalFunction s_ChangeLayer("chr", asFUNCTION(ChangeLayer), "void ChangeLayer(Handle handle)");
static as::RegisterGlobalFunction s_ResetChangeLayer("chr", asFUNCTION(ResetChangeLayer), "void ResetChangeLayer(Handle handle)");
static as::RegisterGlobalFunction s_RenderPassAfter2D("chr", asFUNCTION(RenderPassAfter2D), "void RenderPassAfter2D(Handle handle)");
static as::RegisterGlobalFunction s_SetDrawType("chr", asFUNCTION(SetDrawType), "void SetDrawType(Handle handle, int drawType)");
static as::RegisterGlobalFunction s_SetDefaultDrawType("chr", asFUNCTION(SetDefaultDrawType), "void SetDefaultDrawType(Handle handle)");
static as::RegisterGlobalFunction s_UsePlayerSilhouette("chr", asFUNCTION(UsePlayerSilhouette), "void UsePlayerSilhouette(Handle handle)");
static as::RegisterGlobalFunction s_NoUsePlayerSilhouette("chr", asFUNCTION(NoUsePlayerSilhouette), "void NoUsePlayerSilhouette(Handle handle)");
static as::RegisterGlobalFunction s_SetLightCastShadowEnable("chr", asFUNCTION(SetLightCastShadowEnable), "void SetLightCastShadowEnable(Handle handle, const ::string& light_name, bool enable_cast_shadow)");
static as::RegisterGlobalFunction s_SetLightApplyBackSurface("chr", asFUNCTION(SetLightApplyBackSurface), "void SetLightApplyBackSurface(Handle handle, const ::string& light_name, bool apply_back_surface )");
static as::RegisterGlobalFunction s_FadeInLight("chr", asFUNCTION(FadeInLight), "void FadeInLight(Handle handle, const ::string& light_name, int frame)");
static as::RegisterGlobalFunction s_FadeOutLight("chr", asFUNCTION(FadeOutLight), "void FadeOutLight(Handle handle, const ::string& light_name, int frame)");
static as::RegisterGlobalFunction s_SetLightVisible("chr", asFUNCTION(SetLightVisible), "void SetLightVisible(Handle handle, const ::string& light_name, bool visible)");
static as::RegisterGlobalFunction s_SetLightVisibleAll("chr", asFUNCTION(SetLightVisibleAll), "void SetLightVisibleAll(Handle handle, bool visible )");
static as::RegisterGlobalFunction s_SetLightIntensitySubMul("chr", asFUNCTION(SetLightIntensitySubMul), "void SetLightIntensitySubMul(Handle handle, const ::string& light_name, float intensity)");
static as::RegisterGlobalFunction s_SetLightIntensitySubMulAll("chr", asFUNCTION(SetLightIntensitySubMulAll), "void SetLightIntensitySubMulAll(Handle handle, float intensity)");
static as::RegisterGlobalFunction s_EnableLightRadiusScale("chr", asFUNCTION(EnableLightRadiusScale), "void EnableLightRadiusScale(Handle handle)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("chr", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(Handle handle)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter("chr", asFUNCTION(UnmaskFromGfxFilter), "void UnmaskFromGfxFilter(Handle handle)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter_Node("chr", asFUNCTION(MaskFromGfxFilter_Node), "void MaskFromGfxFilter_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter_Node("chr", asFUNCTION(UnmaskFromGfxFilter_Node), "void UnmaskFromGfxFilter_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_MaskFromAfterUI_Node("chr", asFUNCTION(MaskFromAfterUI_Node), "void MaskFromAfterUI_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_SetLongSsrTarget("chr", asFUNCTION(SetLongSsrTarget), "void SetLongSsrTarget(Handle handle, const ::string& node_name, bool enable)");
static as::RegisterGlobalFunction s_EntryVirtualScene("chr", asFUNCTION(EntryVirtualScene), "void EntryVirtualScene(Handle handle, bool isDisableHit=true,float fixFrontDit=1.0, bool isVisibleFldScene=false )");
static as::RegisterGlobalFunction s_SetTargetMonitorID("chr", asFUNCTION(SetTargetMonitorID), "void SetTargetMonitorID(Handle handle, int targetMonitorId )");
static as::RegisterGlobalFunction s_SetMonitorId("chr", asFUNCTION(SetMonitorId), "void SetMonitorId(Handle handle, int monitorId )");
static as::RegisterGlobalFunction s_EnableMonitorFilter("chr", asFUNCTION(EnableMonitorFilter), "void EnableMonitorFilter(Handle handle)");
static as::RegisterGlobalFunction s_DisableMonitorFilter("chr", asFUNCTION(DisableMonitorFilter), "void DisableMonitorFilter(Handle handle)");
static as::RegisterGlobalFunction s_SetMonitorFilterParams("chr", asFUNCTION(SetMonitorFilterParams), "void SetMonitorFilterParams(Handle handle, math::Vec3 color, float blend, float brightness )");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToPhoto("chr", asFUNCTION(ChangeDisplayTypeToPhoto), "void ChangeDisplayTypeToPhoto(Handle handle)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToOceanClip("chr", asFUNCTION(ChangeDisplayTypeToOceanClip), "void ChangeDisplayTypeToOceanClip(Handle handle)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToOceanClipAsFillColor("chr", asFUNCTION(ChangeDisplayTypeToOceanClipAsFillColor), "void ChangeDisplayTypeToOceanClipAsFillColor(Handle handle, math::Vec3 color)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToDefault("chr", asFUNCTION(ChangeDisplayTypeToDefault), "void ChangeDisplayTypeToDefault(Handle handle)");
static as::RegisterGlobalFunction s_SetUpdateOptimizedMode("chr", asFUNCTION(SetUpdateOptimizedMode), "void SetUpdateOptimizedMode(Handle handle, int mode)");
static as::RegisterGlobalFunction s_SetPlaneClipLessThan("chr", asFUNCTION(SetPlaneClipLessThan), "void SetPlaneClipLessThan(Handle handle, f32 worldY)");
static as::RegisterGlobalFunction s_SetPlaneClipGreaterThan("chr", asFUNCTION(SetPlaneClipGreaterThan), "void SetPlaneClipGreaterThan(Handle handle, f32 worldY)");
static as::RegisterGlobalFunction s_DisablePlaneClip("chr", asFUNCTION(DisablePlaneClip), "void DisablePlaneClip(Handle handle)");
static as::RegisterGlobalFunction s_EnableModelFade_OriginalOpacity("chr", asFUNCTION(EnableModelFade_OriginalOpacity), "void EnableModelFade_OriginalOpacity(Handle handle)");
static as::RegisterGlobalFunction s_SetModelFadeToDefault("chr", asFUNCTION(SetModelFadeToDefault), "void SetModelFadeToDefault(Handle handle)");
static as::RegisterGlobalFunction s_StartModelFadeIn("chr", asFUNCTION(StartModelFadeIn), "void StartModelFadeIn(Handle handle)");
static as::RegisterGlobalFunction s_StartModelFadeOut("chr", asFUNCTION(StartModelFadeOut), "void StartModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_IsModelFadeOut("chr", asFUNCTION(IsModelFadeOut), "bool IsModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_LockModelFade("chr", asFUNCTION(LockModelFade), "void LockModelFade(Handle handle)");
static as::RegisterGlobalFunction s_UnlockModelFadeOut("chr", asFUNCTION(UnlockModelFadeOut), "void UnlockModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_ShadowOffOnModelFade("chr", asFUNCTION(ShadowOffOnModelFade), "void ShadowOffOnModelFade(Handle handle)");
static as::RegisterGlobalFunction s_SetRealIceModelMaskEnable("chr", asFUNCTION(SetRealIceModelMaskEnable), "void SetRealIceModelMaskEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetRealIceDistortionOnMask("chr", asFUNCTION(SetRealIceDistortionOnMask), "void SetRealIceDistortionOnMask(Handle handle, float distortion)");
static as::RegisterGlobalFunction s_SetLctForProbe("chr", asFUNCTION(SetLctForProbe), "void SetLctForProbe(Handle handle, const string& lct_name)");
static as::RegisterGlobalFunction s_SetEnableReflectionMap("chr", asFUNCTION(SetEnableReflectionMap), "void SetEnableReflectionMap(Handle handle, bool enable )");
static as::RegisterGlobalFunction s_GetBoudingBox("chr", asFUNCTION(GetBoudingBox), "void GetBoudingBox(Handle handle,  math::Vec3& pos, math::Vec3& size )");
static as::RegisterGlobalFunction s_SetTranslucentOpacity("chr", asFUNCTION(SetTranslucentOpacity), "void SetTranslucentOpacity(Handle handle, f32 opacity)");
static as::RegisterGlobalFunction s_SetTranslucentBlendColor("chr", asFUNCTIONPR(SetTranslucentBlendColor, (ChrHandle, const math::Vec3&), void), "void SetTranslucentBlendColor(Handle handle, const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetTranslucentBlendColor2("chr", asFUNCTIONPR(SetTranslucentBlendColor, (ChrHandle, const math::Vec3&, f32), void), "void SetTranslucentBlendColor(Handle handle, const math::Vec3& color, float a)");
static as::RegisterGlobalFunction s_SetEmission("chr", asFUNCTION(SetEmission), "void SetEmission(Handle handle, const string& name, f32 emission)");
static as::RegisterGlobalFunction s_SetOpacity("chr", asFUNCTION(SetOpacity), "void SetOpacity(Handle handle, const string& name, f32 opacity)");
static as::RegisterGlobalFunction s_SetBakeFade("chr", asFUNCTION(SetBakeFade), "void SetBakeFade(Handle handle, const string& name, f32 bake_fade)");
static as::RegisterGlobalFunction s_SetEmission_AllModel_AllMaterial("chr", asFUNCTION(SetEmission_AllModel_AllMaterial), "void SetEmission_AllModel_AllMaterial(Handle handle, f32 emission)");
static as::RegisterGlobalFunction s_SetFakeHighlight_AnisoSpin("chr", asFUNCTION(SetFakeHighlight_AnisoSpin), "void SetFakeHighlight_AnisoSpin(Handle handle, const string& name, f32 fake_highlight_rate)");
static as::RegisterGlobalFunction s_SetOpacityToDecal("chr", asFUNCTION(SetOpacityToDecal), "void SetOpacityToDecal(Handle handle, const string& name, f32 opacity)");
static as::RegisterGlobalFunction s_SetParam0f("chr", asFUNCTION(SetParam0f), "void SetParam0f(Handle handle, const string& name, f32 param_0f)");
static as::RegisterGlobalFunction s_SetLOD1("chr", asFUNCTION(SetLOD1), "void SetLOD1(Handle handle, f32 dist)");
static as::RegisterGlobalFunction s_SetLOD2("chr", asFUNCTION(SetLOD2), "void SetLOD2(Handle handle, f32 dist)");
static as::RegisterGlobalFunction s_SetStainEffectWrinkleAlpha("chr", asFUNCTION(SetStainEffectWrinkleAlpha), "void SetStainEffectWrinkleAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetStainEffectWhiteAlpha("chr", asFUNCTION(SetStainEffectWhiteAlpha), "void SetStainEffectWhiteAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetStainEffectDirtAlpha("chr", asFUNCTION(SetStainEffectDirtAlpha), "void SetStainEffectDirtAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetHologramEffectLevel("chr", asFUNCTION(SetHologramEffectLevel), "void SetHologramEffectLevel(Handle handle, int level, bool noise = false)");
static as::RegisterGlobalFunction s_SetHologramEffectShow("chr", asFUNCTION(SetHologramEffectShow), "void SetHologramEffectShow(Handle handle, int msec)");
static as::RegisterGlobalFunction s_SetHologramEffectHide("chr", asFUNCTION(SetHologramEffectHide), "void SetHologramEffectHide(Handle handle, int msec)");
static as::RegisterGlobalFunction s_SkipFrustumCulling("chr", asFUNCTION(SkipFrustumCulling), "void SkipFrustumCulling(Handle handle, bool skip)");
static as::RegisterGlobalFunction s_SetAlbedoAndEmission("chr", asFUNCTIONPR(SetAlbedoAndEmission, (ChrHandle, math::Vec3&, f32, f32), void), "void SetAlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha = 1.0f, float emission = -1.0f )");
static as::RegisterGlobalFunction s_SetAlbedoAndEmission2("chr", asFUNCTIONPR(SetAlbedoAndEmission, (ChrHandle, math::Vec3&, f32, f32, f32), void), "void SetAlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha, float emission, float emission_alpha )");
static as::RegisterGlobalFunction s_SetAllModel_AlbedoAndEmission("chr", asFUNCTION(SetAllModel_AlbedoAndEmission), "void SetAllModel_AlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha, float emission, float emission_alpha )");
static as::RegisterGlobalFunction s_SetDisableAlbedoAndEmission("chr", asFUNCTION(SetDisableAlbedoAndEmission), "void SetDisableAlbedoAndEmission(Handle handle )");
static as::RegisterGlobalFunction s_SetDisableAllModel_AlbedoAndEmission("chr", asFUNCTION(SetDisableAllModel_AlbedoAndEmission), "void SetDisableAllModel_AlbedoAndEmission(Handle handle )");
static as::RegisterGlobalFunction s_AlbedoAndEmissionToTargetNode("chr", asFUNCTION(AlbedoAndEmissionToTargetNode), "void AlbedoAndEmissionToTargetNode(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_SetBlendType_OverWriteColor("chr", asFUNCTION(SetBlendType_OverWriteColor), "void SetBlendType_OverWriteColor(Handle handle, int blend_type)");
static as::RegisterGlobalFunction s_SetMaskedOffscreenEnable("chr", asFUNCTION(SetMaskedOffscreenEnable), "void SetMaskedOffscreenEnable(Handle handle,  const string& node_name, bool enable, bool useInverse )");
static as::RegisterGlobalFunction s_SetFixZEnable("chr", asFUNCTION(SetFixZEnable), "void SetFixZEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetEffectGray("chr", asFUNCTION(SetEffectGray), "void SetEffectGray(Handle handle, bool enable, float bright)");
static as::RegisterGlobalFunction s_SetReflectionFaceTarget("chr", asFUNCTION(SetReflectionFaceTarget), "void SetReflectionFaceTarget(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetAfterReflectionEnable("chr", asFUNCTION(SetAfterReflectionEnable), "void SetAfterReflectionEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetAfterReflectionIgnoreCategoryFlag("chr", asFUNCTION(SetAfterReflectionIgnoreCategoryFlag), "void SetAfterReflectionIgnoreCategoryFlag(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_ClearAfterReflectionShapeList("chr", asFUNCTION(ClearAfterReflectionShapeList), "void ClearAfterReflectionShapeList(Handle handle)");
static as::RegisterGlobalFunction s_AddAfterReflectionShape("chr", asFUNCTION(AddAfterReflectionShape), "void AddAfterReflectionShape(Handle handle, const ::string& node_name )");
static as::RegisterGlobalFunction s_SetBadgeColor("chr", asFUNCTIONPR(SetBadgeColor, (ChrHandle), void), "void SetBadgeColor(Handle handle)");
static as::RegisterGlobalFunction s_SetBadgeColor2("chr", asFUNCTIONPR(SetBadgeColor, (ChrHandle, s32), void), "void SetBadgeColor(Handle handle, int color)");
static as::RegisterGlobalFunction s_GetBadgeColor("chr", asFUNCTION(GetBadgeColor), "int GetBadgeColor(void)");
static as::RegisterGlobalFunction s_SetBadgeGold("chr", asFUNCTION(SetBadgeGold), "void SetBadgeGold(Handle handle)");
static as::RegisterGlobalFunction s_SetDecalIntensity("chr", asFUNCTION(SetDecalIntensity), "void SetDecalIntensity(Handle handle, const string& decal_name, float intensity )");
static as::RegisterGlobalFunction s_GetDecalIntensity("chr", asFUNCTION(GetDecalIntensity), "float GetDecalIntensity(Handle handle, const string& decal_name )");
static as::RegisterGlobalFunction s_SetDecalVisible("chr", asFUNCTION(SetDecalVisible), "void SetDecalVisible(Handle handle, const string& decal_name, bool visible )");
static as::RegisterGlobalFunction s_IsDecalVisible("chr", asFUNCTION(IsDecalVisible), "void IsDecalVisible(Handle handle, const string& decal_name)");
static as::RegisterGlobalFunction s_ChangeDecalPass("chr", asFUNCTION(ChangeDecalPass), "void ChangeDecalPass(Handle handle, const string& pass_name )");
static as::RegisterGlobalFunction s_SetSpecularIBL("chr", asFUNCTION(SetSpecularIBL), "void SetSpecularIBL(Handle handle, const string& node_name, const string& spec_ibl)");
static as::RegisterGlobalFunction s_SetMetalSpecularIBL("chr", asFUNCTION(SetMetalSpecularIBL), "void SetMetalSpecularIBL(Handle handle, const string& node_name, const string& spec_ibl)");
static as::RegisterGlobalFunction s_SetupChangeIBL("chr", asFUNCTION(SetupChangeIBL), "void SetupChangeIBL(Handle handle, const string& node_name, const string& spec_ibl, const string& diff_ibl )");
static as::RegisterGlobalFunction s_SetCastPeraShadowEnable("chr", asFUNCTION(SetCastPeraShadowEnable), "void SetCastPeraShadowEnable(Handle handle, bool enable )");
static as::RegisterGlobalFunction s_SetChannelPeraShadow("chr", asFUNCTION(SetChannelPeraShadow), "void SetChannelPeraShadow(Handle handle, int channel )");
static as::RegisterGlobalFunction s_SetDarknessFilter_ForceFar("chr", asFUNCTION(SetDarknessFilter_ForceFar), "void SetDarknessFilter_ForceFar(Handle handle, const string& node_name )");
static as::RegisterGlobalFunction s_SetDarknessFilter_NearFilterReceiver("chr", asFUNCTION(SetDarknessFilter_NearFilterReceiver), "void SetDarknessFilter_NearFilterReceiver(Handle handle, const string& node_name )");
static as::RegisterGlobalFunction s_SetEventFilterLayer("chr", asFUNCTION(SetEventFilterLayer), "void SetEventFilterLayer(Handle handle, int layer_id )");
static as::RegisterGlobalFunction s_SetForemostDrawCoating("chr", asFUNCTION(SetForemostDrawCoating), "void SetForemostDrawCoating(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetDepthRWType("chr", asFUNCTION(SetDepthRWType), "void SetDepthRWType(Handle handle, const string& node_name, int depthRWType)");
static as::RegisterGlobalFunction s_SetupDarknessEvent("chr", asFUNCTION(SetupDarknessEvent), "void SetupDarknessEvent(Handle handle)");
static as::RegisterGlobalFunction s_SetExEmissionParam("chr", asFUNCTION(SetExEmissionParam), "void SetExEmissionParam(Handle handle, float colorBlend, float emission )");
static as::RegisterGlobalFunction s_SetAlphaToTargetShapes("chr", asFUNCTION(SetAlphaToTargetShapes), "void SetAlphaToTargetShapes(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_ResetSilhouetteVisibilitySource("chr", asFUNCTION(ResetSilhouetteVisibilitySource), "void ResetSilhouetteVisibilitySource(Handle handle)");
static as::RegisterGlobalFunction s_SetSilhouetteVisibilitySource("chr", asFUNCTION(SetSilhouetteVisibilitySource), "void SetSilhouetteVisibilitySource(Handle handle)");
