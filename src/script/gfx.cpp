// The script namespace `gfx`: natives that drive the renderer from the scripts. They switch render
// parameter sets, create and set lights, and change the event filters (fog, depth of field,
// distortion, radial blur, the monitor look, glow, ...) that the world's graphics object keeps.

#include <algorithm>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/manager.h"
#include "fade/fade.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/darkness_filter.h"
#include "gfx/decal_component.h"
#include "gfx/house_door_filter.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/monitor_scene.h"
#include "gfx/event_distortion_filter.h"
#include "gfx/event_filters.h"
#include "gfx/exponential_fog.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/post/bloom.h"
#include "gfx/post/dof.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/env_obj.h"
#include "gfx/depth_shadow_obj.h"
#include "gfx/off_screen_shadow_obj.h"
#include "gfx/pera_obj_shadow.h"
#include "gfx/pre_hud.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/virtual_scene.h"
#include "gfx/shadow_receiver.h"
#include "gfx/ssao_obj.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/gfx_obj.h"
#include "wld/gfx_obj_event.h"
#include "wld/manager.h"

/** The renderer's object called `name`, if it is a T. */
template <class T>
static T* FindRenderObj(const char* name) {
    return gfx::g_Manager->m_Renderer->find<T>(name);
}

/** What scripts run to make, copy and destroy a light that shines in all directions. */
static void ConstructPointLight(gfx::PointLight* self) {
    new (self) gfx::PointLight();
}

static void CopyConstructPointLight(const gfx::PointLight& other, gfx::PointLight* self) {
    new (self) gfx::PointLight(other);
}

static void DestructPointLight(gfx::PointLight* self) {
    self->~PointLight();
}

/** What scripts run to make, copy and destroy a spotlight. */
static void ConstructSpotLight(gfx::SpotLight* self) {
    new (self) gfx::SpotLight();
}

static void CopyConstructSpotLight(const gfx::SpotLight& other, gfx::SpotLight* self) {
    new (self) gfx::SpotLight(other);
}

static void DestructSpotLight(gfx::SpotLight* self) {
    self->~SpotLight();
}

/** Loads the picture settings `id` ahead of time. */
static void PreLoadRenderParams(const as::string& id) {
    g_Wld->m_GfxObj->preLoadRenderParams(id.c_str());
    as::Context::current()->done();
}

/** Changes to the picture settings `id`. */
static void ChangeRenderParams(const as::string& id, bool inheritProbe) {
    g_Wld->m_GfxObj->changeRenderParams(id.c_str(), inheritProbe);
    as::Context::current()->done();
}

/**
 * Changes to the picture settings `id`, and to the characters', items' and effects' settings of that name if
 * they exist.
 */
static void ChangeRenderParamsAndTryOther(const as::string& id, bool inheritProbe) {
    g_Wld->m_GfxObj->changeRenderParams(id.c_str(), inheritProbe);
    const char* name = id.c_str();
    gfx::g_Manager->m_Renderer->changeCharaParams(name, strlen(name), true, true);
    gfx::g_Manager->m_Renderer->changeItemParams(name, strlen(name), true, false, true);
    gfx::g_Manager->m_Renderer->m_EffectParams->change(name, strlen(name), true, true);
    as::Context::current()->done();
}

/** Uses the picture settings `id` until EndOtherRenderParams. */
static void BeginOtherRenderParams(const as::string& id, bool inheritProbe) {
    g_Wld->m_GfxObj->beginOtherRenderParams(id.c_str(), inheritProbe);
    as::Context::current()->done();
}

/** Goes back to the picture settings from before BeginOtherRenderParams. */
static void EndOtherRenderParams() {
    gfx::g_Manager->m_Renderer->endOtherRenderParams();
    as::Context::current()->done();
}

/** Changes to the second picture settings `id` over `msec` milliseconds. */
static void ChangeSubRenderParams(const as::string& id, f32 msec) {
    gfx::g_Manager->m_Renderer->changeSubRenderParams(std::string(id.c_str()), msec * 0.001f, 0, 0);
    as::Context::current()->done();
}

/** Changes to the second picture settings `id` over `msec` milliseconds, slow at the start and the end. */
static void ChangeSubRenderParamsEaseInOut(const as::string& id, f32 msec) {
    gfx::g_Manager->m_Renderer->changeSubRenderParams(std::string(id.c_str()), msec * 0.001f, 0, 16);
    as::Context::current()->done();
}

/** Changes to the second picture settings of the place `place` over `msec` milliseconds. */
static void ChangeSubRenderParamsByPlace(const as::string& place, f32 msec) {
    gfx::g_Manager->m_Renderer->changeSubRenderParamsByPlace(std::string(place.c_str()), msec * 0.001f);
    as::Context::current()->done();
}

/** Mixes the second picture settings `id` in at `rate`. */
static void ChangeSubRenderParamsDirect(const as::string& id, f32 rate) {
    gfx::g_Manager->m_Renderer->changeSubRenderParamsDirect(std::string(id.c_str()), rate, false);
    as::Context::current()->done();
}

/** Mixes the second picture settings `id` in at `rate`, without ending the change at the full rate. */
static void ChangeSubRenderParamsDirectNoFinish(const as::string& id, f32 rate) {
    gfx::g_Manager->m_Renderer->changeSubRenderParamsDirect(std::string(id.c_str()), rate, true);
    as::Context::current()->done();
}

/** Changes to the light probes `id`. */
static void ChangeGridLightProbe(const as::string& id) {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    const char* name = id.c_str();
    renderer->changeGridLightProbe(name, strlen(name));
    as::Context::current()->done();
}

/** Sets the state of a place that has second picture settings. */
static void SetSubSettingPlaceState(const as::string& place, s32 state) {
    gfx::g_Manager->m_Renderer->setSubSettingPlaceState(std::string(place.c_str()), state);
    as::Context::current()->done();
}

/** Sets whether reflections are drawn afterwards. */
static void SetEnableAfterReflection(bool enable) {
    gfx::g_Manager->m_Renderer->m_EnablesAfterReflection = enable;
    as::Context::current()->done();
}

/** Sets the colour of the sun. */
static void SetGlobalLightColor(const math::Vec3& color) {
    gfx::DirectionalLight& light = gfx::g_Manager->m_Renderer->m_GlobalLight.m_Handle;
    if (light.isValid()) {
        light.m_Light->m_Color = color;
    }
    as::Context::current()->done();
}

/** Sets the direction of the sun. */
static void SetGlobalLightDirection(f32 azimuth, f32 altitude) {
    gfx::DirectionalLight& light = gfx::g_Manager->m_Renderer->m_GlobalLight.m_Handle;
    if (light.isValid()) {
        light.m_Light->m_Azimuth = azimuth;
        light.m_Light->m_Altitude = altitude;
        light.m_Light->m_Direction = gfx::CalcLightDirection(azimuth, altitude);
    }
    as::Context::current()->done();
}

/** Makes a light that shines in all directions. */
static gfx::PointLight CreatePointLight(const math::Vec3& pos, f32 radius) {
    gfx::PointLight light = g_Wld->m_GfxObj->getLightGroup()->createPointLight();
    if (light.isValid()) {
        light.m_Light->m_Position = pos;
    }
    if (light.isValid()) {
        light.m_Light->m_InnerRadius = radius;
        light.m_Light->m_OuterRadius = radius;
    }
    as::Context::current()->done();
    return light;
}

/** Deletes a light that shines in all directions. */
static void DestroyLight(gfx::PointLight handle) {
    g_Wld->m_GfxObj->getLightGroup()->destroyLight(handle);
    as::Context::current()->done();
}

/** Shows or hides a light. */
static inline void SetLightDataVisible(gfx::LightData* light, bool visible) {
    light->m_Visible = visible;
}

/** Turns a light that shines in all directions on or off. */
static void SetLightVisible(gfx::PointLight handle, bool visible) {
    if (handle.isValid()) {
        SetLightDataVisible(handle.m_Light, visible);
    }
    as::Context::current()->done();
}

/** Names a light that shines in all directions. */
static void SetLightName(gfx::PointLight handle, const as::string& name) {
    if (handle.isValid()) {
        handle.m_Light->setName(name.c_str());
    }
    as::Context::current()->done();
}

/** Sets the colour of a light that shines in all directions. */
static void SetLightColor(gfx::PointLight handle, const math::Vec3& color) {
    if (handle.isValid()) {
        handle.m_Light->m_Color = color;
    }
    as::Context::current()->done();
}

/** Moves a light that shines in all directions. */
static void SetLightPosition(gfx::PointLight handle, const math::Vec3& pos) {
    if (handle.isValid()) {
        handle.m_Light->m_Position = pos;
    }
    as::Context::current()->done();
}

/** Sets how far a light shines. */
static void SetLightRadius(gfx::PointLight handle, f32 radius) {
    if (handle.isValid()) {
        handle.m_Light->m_InnerRadius = radius;
        handle.m_Light->m_OuterRadius = radius;
    }
    as::Context::current()->done();
}

/** Sets how far a light shines at full strength, and at all. */
static void SetLightInOutRadius(gfx::PointLight handle, f32 innerRadius, f32 outerRadius) {
    if (handle.isValid()) {
        handle.m_Light->m_InnerRadius = innerRadius;
    }
    if (handle.isValid()) {
        handle.m_Light->m_OuterRadius = outerRadius;
    }
    as::Context::current()->done();
}

/** Sets how strong a light is. */
static void SetLightIntensity(gfx::PointLight handle, f32 intensity) {
    if (handle.isValid()) {
        handle.m_Light->m_Intensity = intensity;
    }
    as::Context::current()->done();
}

/** Makes a spotlight. */
static gfx::SpotLight CreateSpotLight(const math::Vec3& pos, f32 length) {
    gfx::SpotLight light = g_Wld->m_GfxObj->getLightGroup()->createSpotLight();
    if (light.isValid()) {
        light.m_Light->m_Position = pos;
    }
    if (light.isValid()) {
        light.m_Light->m_InnerRadius = length;
        light.m_Light->m_OuterRadius = length;
    }
    as::Context::current()->done();
    return light;
}

/** Deletes a spotlight. */
static void DestroyLight(gfx::SpotLight handle) {
    g_Wld->m_GfxObj->getLightGroup()->destroyLight(handle);
    as::Context::current()->done();
}

/** Turns a spotlight on or off. */
static void SetLightVisible(gfx::SpotLight handle, bool visible) {
    if (handle.isValid()) {
        SetLightDataVisible(handle.m_Light, visible);
    }
    as::Context::current()->done();
}

/** Names a spotlight. */
static void SetLightName(gfx::SpotLight handle, const as::string& name) {
    if (handle.isValid()) {
        handle.m_Light->setName(name.c_str());
    }
    as::Context::current()->done();
}

/** Sets the colour of a spotlight. */
static void SetLightColor(gfx::SpotLight handle, const math::Vec3& color) {
    if (handle.isValid()) {
        handle.m_Light->m_Color = color;
    }
    as::Context::current()->done();
}

/** Moves a spotlight. */
static void SetLightPosition(gfx::SpotLight handle, const math::Vec3& pos) {
    if (handle.isValid()) {
        handle.m_Light->m_Position = pos;
    }
    as::Context::current()->done();
}

/** Turns a spotlight. */
static void setLightDirection(gfx::SpotLight handle, f32 azimuth, f32 altitude) {
    if (handle.isValid()) {
        handle.m_Light->m_Azimuth = azimuth;
        handle.m_Light->m_Altitude = altitude;
        handle.m_Light->m_Direction = gfx::CalcLightDirection(azimuth, altitude);
    }
    as::Context::current()->done();
}

/** Sets how far a spotlight shines. */
static void setLightLength(gfx::SpotLight handle, f32 length) {
    if (handle.isValid()) {
        handle.m_Light->m_InnerRadius = 0.0f;
        handle.m_Light->m_OuterRadius = length;
    }
    as::Context::current()->done();
}

/** Sets how far a spotlight shines at full strength, and at all. */
static void setLightLength(gfx::SpotLight handle, f32 near, f32 far) {
    if (handle.isValid()) {
        handle.m_Light->m_InnerRadius = near;
        handle.m_Light->m_OuterRadius = far;
    }
    as::Context::current()->done();
}

/** Sets how wide a spotlight is, at full strength and at all. */
static void setLightConeAngle(gfx::SpotLight handle, f32 innerConeAngle, f32 outerConeAngle) {
    if (handle.isValid()) {
        handle.m_Light->m_InnerConeAngle = innerConeAngle;
        handle.m_Light->m_OuterConeAngle = outerConeAngle;
    }
    as::Context::current()->done();
}

/** Sets whether the lights called `name` throw shadows. */
static void SetLightCastShadow(const as::string& name, bool flag) {
    for (const std::shared_ptr<gfx::LightGroup>& group : gfx::g_Manager->m_Renderer->m_LightGroups) {
        if (!group->m_IsEnabled) {
            continue;
        }
        for (size_t i = 0; i < group->getLightCount(); i++) {
            gfx::LightInfo* light = group->m_Lights[i].get();
            if (light->isNamed(name)) {
                light->m_CastShadow = flag;
                break;
            }
        }
    }
    as::Context::current()->done();
}

/** Lets the lights called `name` throw shadows as at first. */
static void SetLightCastShadowToDefault(const as::string& name) {
    for (const std::shared_ptr<gfx::LightGroup>& group : gfx::g_Manager->m_Renderer->m_LightGroups) {
        if (!group->m_IsEnabled) {
            continue;
        }
        for (size_t i = 0; i < group->getLightCount(); i++) {
            gfx::LightInfo* light = group->m_Lights[i].get();
            if (light->isNamed(name)) {
                light->m_CastShadow = light->m_DefaultCastShadow;
                break;
            }
        }
    }
    as::Context::current()->done();
}

/** Scales how strong the lights called `name` are. */
static void SetLightIntensitySubMul(const as::string& name, f32 intensity) {
    for (const std::shared_ptr<gfx::LightGroup>& group : gfx::g_Manager->m_Renderer->m_LightGroups) {
        if (!group->m_IsEnabled) {
            continue;
        }
        for (size_t i = 0; i < group->getLightCount(); i++) {
            gfx::LightInfo* light = group->m_Lights[i].get();
            if (light->isNamed(name)) {
                light->m_IntensitySubMul = intensity;
                break;
            }
        }
    }
    as::Context::current()->done();
}

/** Sets whether the lights that throw shadows stay the same. */
static void SetFixedModeForLightCastShadow(bool isFixedMode) {
    gfx::g_Manager->m_Renderer->m_LightCastShadowMode = isFixedMode;
    as::Context::current()->done();
}

/** Sets how dark the stencil shadows are. */
static void SetStencilShadowDarkness(f32 darkness) {
    if (gfx::StencilShadowObj* shadow = g_Wld->m_GfxObj->m_StencilShadow) {
        shadow->m_Darkness = std::min(std::max(darkness, 0.0f), 1.0f);
    }
    as::Context::current()->done();
}

/** Moves all light probes. */
static void SetLightProbeBaseOffsetDirect(math::Vec3 pos) {
    gfx::g_Manager->m_Renderer->m_LightProbeBaseOffset = pos;
    as::Context::current()->done();
}

/** Puts all light probes back. */
static void ResetLightProbeBaseOffsetDirect() {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    renderer->m_LightProbeBaseOffset = math::Vec3Static::Zero();
    as::Context::current()->done();
}

/** The colour the picture starts with. */
static math::Vec3 GetClearColor() {
    float32x4_t color = gfx::g_Manager->m_ClearColor._v;
    as::Context::current()->done();
    return math::Vec3(color);
}

/** Sets what the filter of a scene works on. */
static void SetFilterPassMode(s32 filterPassMode) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_PassMode = filterPassMode;
    }
    as::Context::current()->done();
}

/** Sets what the filter of a scene leaves out. */
static void SetFilterMaskMode(s32 maskMode) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_MaskMode = maskMode;
    }
    as::Context::current()->done();
}

/** Sets whether what the filter leaves out is drawn without a look at the depth. */
static void SetFilterNoDepthTestWhenMask(bool enable) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_NoDepthTestWhenMask = enable;
    }
    as::Context::current()->done();
}

/**
 * Shows the event filter with its layers, masks and dark frames reset (the same reset as
 * EventFilter::onEvent's event 1, without the hiding).
 */
static inline void ResetEventFilter(wld::GfxObj* gfx) {
    gfx->m_EventFilter->setHiddenByScript(false);
    gfx->m_EventFilter->reset();
}

/** Starts the filter of a scene, with effects of its own. */
static void BeginFilter() {
    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    ResetEventFilter(gfx);
    // The effects drawn over the filter get a category of their own until EndFilter.
    eft::g_Manager->pushCategory(gfx->getSceneObj(), gfx->m_Scenes[0].m_SceneObj2d, gfx->m_Scenes[0].m_Scene2dEarly);
    gfx->m_PushedEftCategory = true;
    gfx->m_Dof->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    as::Context::current()->done();
}

/** Starts the filter of a scene, without effects of its own. */
static void BeginFilter_NoPushEffect() {
    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    ResetEventFilter(gfx);
    gfx->m_Dof->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    as::Context::current()->done();
}

/** Starts the filter of a scene and leaves the effects in the scene they are in. */
static void BeginFilterKeepEffectScene() {
    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    ResetEventFilter(gfx);
    gfx->m_Dof->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    as::Context::current()->done();
}

/** Sets how many layers the filter of a scene has. */
static void SetEventFilterLayerCount(s32 layerCount) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_LayerCount = layerCount;
    }
    as::Context::current()->done();
}

/** Ends the filter of a scene. */
static void EndFilter() {
    g_Wld->m_GfxObj->endFilter();
    as::Context::current()->done();
}

/** Sets how bright the filter's first layer is, from -8 to 8. */
static void FilterBrightness(f32 brightness) {
    gfx::EventFilter::Layer& layer = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    layer.m_Brightness = std::min(std::max(brightness, -8.0f), 8.0f);
    layer.m_FillType = gfx::EventFilter::FILL_NONE;
    as::Context::current()->done();
}

/** Fills a layer of the filter with a colour. */
static void FilterFillColorForLayer(f32 r, f32 g, f32 b, s32 layer) {
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[layer];
    fill.m_FillType = gfx::EventFilter::FILL_COLOR;
    fill.m_Color = math::Vec3(r, g, b);
    as::Context::current()->done();
}

/** Sets how solid the colour of a layer of the filter is. */
static void FilterFillAlphaForLayer(f32 a, s32 layer) {
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[layer];
    fill.m_Alpha = a;
    fill.m_FillType = gfx::EventFilter::FILL_COLOR;
    as::Context::current()->done();
}

/** Fills the filter's first layer with a colour. */
static void FilterFillColor(f32 r, f32 g, f32 b) {
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    fill.m_FillType = gfx::EventFilter::FILL_COLOR;
    fill.m_Color = math::Vec3(r, g, b);
    as::Context::current()->done();
}

/** Sets how solid the colour of the filter's first layer is. */
static void FilterFillAlpha(f32 a) {
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    fill.m_Alpha = a;
    fill.m_FillType = gfx::EventFilter::FILL_COLOR;
    as::Context::current()->done();
}

// The fade channel the event filter's background fills are drawn by.
static const u32 FADE_CH_FILTER_BG = 4;

/**
 * Fills layer 0 with the background fade `id` (run on the fade channel 4, or the fade queued there by
 * NextRun).
 */
static void FilterFillBg(const as::string& id) {
    fade::g_Manager->runOrNext(FADE_CH_FILTER_BG, id.c_str(), 0, math::Vec3());
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    fill.m_Alpha = 1.0f;
    fill.m_FillType = gfx::EventFilter::FILL_BG;
    as::Context::current()->done();
}

/** Fills the filter's first layer with the background `id`. */
static void FilterFillBg(const as::string& id, f32 a) {
    fade::g_Manager->runOrNext(FADE_CH_FILTER_BG, id.c_str(), 0, math::Vec3());
    gfx::EventFilter::Layer& fill = g_Wld->m_GfxObj->m_EventFilter->m_Layers[0];
    fill.m_Alpha = a;
    fill.m_FillType = gfx::EventFilter::FILL_BG;
    as::Context::current()->done();
}

/** Sets whether the filter works out anew which characters it leaves out. */
static void FilterDynamicPeraMaskFlag(bool flag) {
    g_Wld->m_GfxObj->m_UsesDynamicPeraMask = flag;
    as::Context::current()->done();
}

/** Turns the fog of a scene on. */
static void EnableDistFog() {
    g_Wld->m_GfxObj->applyEventFog([](gfx::EventFog& fog) { fog.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** Turns the fog of a scene off. */
static void DisableDistFog() {
    g_Wld->m_GfxObj->applyEventFog([](gfx::EventFog& fog) { fog.m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** Sets the colour of the fog. */
static void DistFogColor(f32 r, f32 g, f32 b) {
    g_Wld->m_GfxObj->applyEventFog([r, g, b](gfx::EventFog& fog) {
        math::Vec3 color;
        color.set_x(std::min(std::max(r, 0.0f), 1.0f));
        color.set_y(std::min(std::max(g, 0.0f), 1.0f));
        color.set_z(std::min(std::max(b, 0.0f), 1.0f));
        fog.m_Params.m_Color = color;
    });
    as::Context::current()->done();
}

/** Sets how thick the fog is, up to 100. */
static void DistFogIntensity(f32 intensity) {
    g_Wld->m_GfxObj->applyEventFog([intensity](gfx::EventFog& fog) {
        fog.m_Params.m_Intensity = std::min(std::max(intensity, 0.0f), 100.0f);
    });
    as::Context::current()->done();
}

/** Sets where the fog begins and where it is full. */
static void DistFogBeginEnd(f32 begin, f32 end) {
    g_Wld->m_GfxObj->applyEventFog([begin, end](gfx::EventFog& fog) {
        fog.setDistFogRange(begin, end);
    });
    as::Context::current()->done();
}

/** Sets how the fog is mixed with the picture. */
static void DistFogBlendType(s32 type) {
    g_Wld->m_GfxObj->applyEventFog([type](gfx::EventFog& fog) { fog.m_Params.m_Blend = type; });
    as::Context::current()->done();
}

/** Turns the blur of near and far things on. */
static void EnableDof() {
    g_Wld->m_GfxObj->applyEventDof([](gfx::post::EventDof& dof) { dof.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** Turns the blur of near and far things off. */
static void DisableDof() {
    g_Wld->m_GfxObj->applyEventDof([](gfx::post::EventDof& dof) { dof.m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** Sets whether the blur of near and far things takes no notice of translucent things. */
static void Dof_SetEnableIgnoreTranslucent(bool enable) {
    u8 flag = enable;
    g_Wld->m_GfxObj->applyEventDof([flag](gfx::post::EventDof& dof) { dof.m_IgnoresTranslucent = flag; });
    as::Context::current()->done();
}

/** Sets where the blur of near things begins and is full. */
static void DofNearBeginEnd(f32 begin, f32 end) {
    g_Wld->m_GfxObj->applyEventDof([begin, end](gfx::post::EventDof& dof) {
        dof.setNearRange(begin, end);
    });
    as::Context::current()->done();
}

/** Sets where the blur of far things begins and is full. */
static void DofFarBeginEnd(f32 begin, f32 end) {
    g_Wld->m_GfxObj->applyEventDof([begin, end](gfx::post::EventDof& dof) {
        dof.setFarRange(begin, end);
    });
    as::Context::current()->done();
}

/** Sets how strong the blur of near and far things is. */
static void DofBlurSize(f32 size) {
    g_Wld->m_GfxObj->applyEventDof([size](gfx::post::EventDof& dof) { dof.m_BlurSize = size; });
    as::Context::current()->done();
}

/** Turns the glow around bright things on. */
static void EnableBloom() {
    g_Wld->m_GfxObj->applyBloom([](gfx::post::Bloom& bloom) { bloom.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** Turns the glow around bright things off. */
static void DisableBloom() {
    g_Wld->m_GfxObj->applyBloom([](gfx::post::Bloom& bloom) { bloom.m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT; });
    as::Context::current()->done();
}

/** A model's component of kind T, or null. */
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

/** Sets how a map object shines by itself. */
static void SetExEmissionParam(wld::fld::mobj::MobjHandle handle, f32 colorBlend, f32 emission) {
    gfx::models::DefaultObj* model = handle->m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::ExtraEmissionComponent* ex = FindModelComponent<gfx::ExtraEmissionComponent>(model)) {
        ex->m_Emission = emission;
        ex->m_ColorBlend = colorBlend;
        ex->m_Enable = true;
    }
    as::Context::current()->done();
}

/** Draws the shadows of things that do not move anew. */
static void UpdateStaticObjShadow() {
    g_Wld->m_GfxObj->updateStaticObjShadow();
    as::Context::current()->done();
}

/** Stops the motion of the map's own objects. */
static void PauseGobjAnime() {
    gfx::g_Manager->m_GobjManager->m_IsAnimePaused = true;
    as::Context::current()->done();
}

/** Lets the map's own objects move again. */
static void ResumeGobjAnime() {
    gfx::g_Manager->m_GobjManager->m_IsAnimePaused = false;
    as::Context::current()->done();
}

/** Turns the drawing of map object models on or off. */
static inline void SetDrawsModel(gfx::GobjManager* gobj, bool draws) {
    gobj->m_DrawsModel = draws;
}

/** Shows or hides the map's own objects. */
static void SetGobjDrawModelEnable(bool enable) {
    SetDrawsModel(gfx::g_Manager->m_GobjManager, enable);
}

/** Does nothing in this version. */
static void SetWaterAlbedoFilterLut(const as::string& name) {
    // The release build only reads the name.
    name.c_str();
    as::Context::current()->done();
}

/** Freezes the screen into a blur: the early 2D scenes are hidden while it shows. */
static void RequestStopBlurFilter(s32 blurLevel, s32 frame, bool enableFade, f32 alphaTo) {
    g_Wld->m_GfxObj->requestStopBlur(blurLevel, frame, enableFade, alphaTo);
    as::Context::current()->done();
}

/** Ends the blur of the paused picture. */
static void ReleaseStopBlurFilter() {
    g_Wld->m_GfxObj->releaseStopBlur();
    as::Context::current()->done();
}

/** Shows or hides the player's outline behind things. */
static void SetPlayerSilhouetteVisibility(bool flag) {
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    // Shown again: the silhouette fades in.
    if ((silhouette->m_HideFlags & gfx::RenderObj::HIDE_MASK) != 0 && flag) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;
    }
    silhouette->setHiddenByScript(!flag);
    as::Context::current()->done();
}

/** Shows or hides the outline that scenes use. */
static void SetEventSilhouetteVisibility(bool flag) {
    g_Wld->m_GfxObj->m_EventSilhouette->setHiddenByScript(!flag);
    as::Context::current()->done();
}

/** Shows or hides the second outline that scenes use. */
static void SetEventSilhouette2Visibility(bool flag) {
    g_Wld->m_GfxObj->m_EventSilhouette2->setHiddenByScript(!flag);
    as::Context::current()->done();
}

/** Sets from when on the player's outline shows. */
static void ChangePlayerSilhouetteThreshold(f32 threshold) {
    if (gfx::filters::Silhouette* silhouette = FindRenderObj<gfx::filters::Silhouette>("PlayerSilhouette")) {
        silhouette->setThreshold(threshold);
    }
    as::Context::current()->done();
}

/** Shows or hides all outlines. */
static void SetSilhouetteResolverVisibility(bool flag) {
    if (gfx::RenderObj* resolver = g_Wld->m_GfxObj->m_SilhouetteResolver) {
        resolver->m_HideFlags = (resolver->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !flag;
    }
    as::Context::current()->done();
}

/** Keeps the player's outline as it is, or lets it change again. */
static void FixPlayerSilhouette(bool flag) {
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    if (flag) {
        silhouette->m_FixMode = gfx::filters::Silhouette::FIX_FIXED;
    } else if (silhouette->m_FixMode == gfx::filters::Silhouette::FIX_FIXED) {
        silhouette->m_FixMode = gfx::filters::Silhouette::FIX_RELEASED;
    }
    as::Context::current()->done();
}

/** Shows or hides the fog over the sea. */
static void SetOceanFogVisible(bool flag) {
    if (gfx::ShapedFog* fog = FindRenderObj<gfx::ShapedFog>("OceanFog")) {
        fog->m_HideFlags = (fog->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !flag;
    }
    as::Context::current()->done();
}

/** Sets the kind of the fog over the sea. */
static void SetOceanFogMode(s32 mode) {
    gfx::ShapedFog* fog = FindRenderObj<gfx::ShapedFog>("OceanFog");
    if (fog != nullptr) {
        if (mode == gfx::ShapedFog::MODE_DEFAULT) {
            fog->m_Mode = gfx::ShapedFog::MODE_DEFAULT;
        } else if (mode == gfx::ShapedFog::MODE_ALPHA) {
            fog->m_Mode = gfx::ShapedFog::MODE_ALPHA;
        }
    }
    as::Context::current()->done();
}

/** Sets how solid the fog over the sea is. */
static void SetOceanFogAlpha(f32 alpha) {
    gfx::ShapedFog* fog = FindRenderObj<gfx::ShapedFog>("OceanFog");
    if (fog != nullptr && fog->m_Mode == gfx::ShapedFog::MODE_ALPHA) {
        fog->m_Alpha = alpha;
    }
    as::Context::current()->done();
}

/** Sets how much the height counts in the fog over the sea. */
static void SetOceanFogHeightAlpha(f32 alpha) {
    gfx::ShapedFog* fog = FindRenderObj<gfx::ShapedFog>("OceanFog");
    if (fog != nullptr && fog->m_Mode == gfx::ShapedFog::MODE_ALPHA) {
        fog->m_HeightAlphaBegin = fog->m_HeightAlphaBase;
        fog->m_HeightAlphaEnd = fog->m_HeightAlphaBase * alpha;
    }
    as::Context::current()->done();
}

/** Sets how far away the neon lights are lit. */
static void SetLitNeonZDist(f32 distance) {
    if (gfx::EnvObj* env = FindRenderObj<gfx::EnvObj>("Environment")) {
        env->m_LitNeonZDist = distance;
    }
    as::Context::current()->done();
}

/** Sets over which distance the neon lights come on. */
static void SetLitNeonZWidth(f32 width) {
    if (gfx::EnvObj* env = FindRenderObj<gfx::EnvObj>("Environment")) {
        env->m_LitNeonZWidth = width;
    }
    as::Context::current()->done();
}

/** Turns the wavy picture on. */
static void EnableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Turns the wavy picture off. */
static void DisableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Sets how far the waves go. */
static void SetDistortionAmplitude(f32 amplitude) {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [amplitude](gfx::EventDistortionFilter& filter) { filter.m_Amplitude = amplitude; });
    as::Context::current()->done();
}

/** Sets how strong the waves are. */
static void SetDistortionIntesity(f32 intensity) {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [intensity](gfx::EventDistortionFilter& filter) { filter.m_Intensity = intensity; });
    as::Context::current()->done();
}

/** Sets how many waves there are. */
static void SetHorizontalDistortionCycleUV(f32 u, f32 v) {
    g_Wld->m_GfxObj->applyDistortionFilter([u, v](gfx::EventDistortionFilter& filter) {
        filter.setHorizontalDistortionCycle(u, v);
    });
    as::Context::current()->done();
}

/** Sets how fast the waves run. */
static void SetDistortionSpeed(f32 speed) {
    g_Wld->m_GfxObj->applyDistortionFilter([speed](gfx::EventDistortionFilter& filter) { filter.m_Speed = speed; });
    as::Context::current()->done();
}

/** Turns the blur around a point on, in the middle of the screen. */
static void EnableEventRadialBlurFilter() {
    g_Wld->m_GfxObj->applyRadialBlurFilter([](gfx::EventRadialBlurFilter& filter) {
        filter.m_CenterX = 0.5f;
        filter.m_CenterY = 0.5f;
        filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS;
        filter.m_Alpha = 0.8f;
        filter.m_Radius = 0.3f;
        filter.m_Sampling = 8;
    });
    as::Context::current()->done();
}

/** Turns the blur around a point off. */
static void DisableEventRadialBlurFilter() {
    g_Wld->m_GfxObj->applyRadialBlurFilter(
        [](gfx::EventRadialBlurFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Sets how far the blur around a point goes. */
static void SetEventRadialBlurFilterRadius(f32 radius) {
    g_Wld->m_GfxObj->applyRadialBlurFilter([radius](gfx::EventRadialBlurFilter& filter) { filter.m_Radius = radius; });
    as::Context::current()->done();
}

/** Sets how solid the blur around a point is. */
static void SetEventRadialBlurFilterAlpha(f32 alpha) {
    g_Wld->m_GfxObj->applyRadialBlurFilter([alpha](gfx::EventRadialBlurFilter& filter) { filter.m_Alpha = alpha; });
    as::Context::current()->done();
}

/** Sets how fine the blur around a point is. */
static void SetEventRadialBlurFilterSampling(s32 sampling) {
    g_Wld->m_GfxObj->applyRadialBlurFilter(
        [sampling](gfx::EventRadialBlurFilter& filter) { filter.m_Sampling = sampling; });
    as::Context::current()->done();
}

/** Sets the point that the blur around a point has as its middle, on the screen from 0 to 1. */
static void SetEventRadialBlurFilterCenter(f32 x, f32 y) {
    g_Wld->m_GfxObj->applyRadialBlurFilter([x, y](gfx::EventRadialBlurFilter& filter) {
        filter.setCenter(x, y);
    });
    as::Context::current()->done();
}

/** Changes to the shadow settings `presetName`. */
static void ChangeSunShadowPreset(const as::string& presetName) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->changePreset(presetName.c_str());
    }
    as::Context::current()->done();
}

/** Shows the monitor scene and creates its texture the first time. */
static void StartupMonitorScene() {
    if (gfx::MonitorScene* scene = FindRenderObj<gfx::MonitorScene>("monitorScene")) {
        if ((scene->m_HideFlags & (gfx::RenderObj::HIDE_BY_SCRIPT | gfx::RenderObj::HIDE_BY_PARAMS |
                                   gfx::RenderObj::HIDE_BY_LAYER)) != 0) {
            scene->setHiddenByScript(false);
        }
        scene->_setupResource();
    }
    as::Context::current()->done();
}

/** Starts the virtual scene, whose picture the monitors show. */
static void BeginVirtualScene() {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        scene->m_IsBegun = true;
    }
    as::Context::current()->done();
}

/** Sets whether the virtual scene starts see-through. */
static void VirtualScene_ClearAlphaZero(bool enable) {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        scene->m_ClearsAlphaZero = enable;
    }
    as::Context::current()->done();
}

/** Sets how many monitors show the virtual scene. */
static void SetVirtualSceneMonitorCount(s32 monitorCount) {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        scene->m_MonitorCount = monitorCount;
    }
    as::Context::current()->done();
}

/** Ends the virtual scene: the source scene's shown models get their own albedo back. */
static void EndVirtualScene() {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        if (scene->m_IsBegun) {
            gfx::SceneObj* source = scene->m_SourceScene;
            source->waitUpdateTask();
            for (gfx::ModelObj* model : source->m_Models) {
                if ((model->m_HideFlags & (gfx::RenderObj::HIDE_BY_SCRIPT | gfx::RenderObj::HIDE_BY_PARAMS |
                                           gfx::RenderObj::HIDE_BY_LAYER)) != 0) {
                    continue;
                }
                gfx::ReplaceAlbedoComponent* albedo = gfx::FindComponent<gfx::ReplaceAlbedoComponent>(model);
                if (albedo != nullptr && albedo->m_State == 0) {
                    albedo->restoreTexture();
                }
            }
        }
        scene->m_IsBegun = false;
    }
    as::Context::current()->done();
}

/** Sets how fine the virtual scene is. */
static void SetVirtualSceneResolutionType(s32 resolutionType) {
    gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene");
    if (scene != nullptr && scene->m_ResolutionType != resolutionType) {
        scene->m_ResolutionType = resolutionType;
        scene->m_IsResolutionChanged = true;
    }
    as::Context::current()->done();
}

/** Sets the camera of the virtual scene; an `aspect` of 0 takes that of the screen. */
static void SetVirtualSceneCamera(const math::Vec3& cameraPos, f32 aspect) {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        scene->m_CameraPos._v = cameraPos._v;
        scene->m_UsesScreenAspect = true;
        if (aspect > 0.0f) {
            scene->m_CameraParam.m_Aspect = aspect;
            scene->m_UsesScreenAspect = false;
        }
        scene->m_CameraType = gfx::VirtualScene::CAMERA_PERSPECTIVE;
    }
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void VirtualScene_EnableEditMode(bool enableEditMode) {
    // The edit mode is a debug feature: the release build only looks the scene up.
    FindRenderObj<gfx::VirtualScene>("virtualScene");
    as::Context::current()->done();
}

/** Lets the camera of the virtual scene show no perspective. */
static void SetVirtualSceneCameraOrtho() {
    if (gfx::VirtualScene* scene = FindRenderObj<gfx::VirtualScene>("virtualScene")) {
        scene->m_CameraType = gfx::VirtualScene::CAMERA_ORTHO;
    }
    as::Context::current()->done();
}

/** Turns the shading of corners on or off. */
static void SetSSAOVisible(bool visible) {
    if (gfx::SsaoObj* ssao = FindRenderObj<gfx::SsaoObj>("SSAO")) {
        ssao->m_IsHidden = !visible;
    }
    as::Context::current()->done();
}

/** Sets how strong the shading of corners is. */
static void SetSSAOAlpha(f32 alpha) {
    if (gfx::SsaoObj* ssao = FindRenderObj<gfx::SsaoObj>("SSAO")) {
        ssao->m_Intensity = std::min(std::max(alpha, 0.0f), 1.0f);
    }
    as::Context::current()->done();
}

/** Sets whether the shading of corners is kept to the characters. */
static void SetSSAOFlagOnlyChara(bool flag) {
    if (gfx::SsaoObj* ssao = FindRenderObj<gfx::SsaoObj>("SSAO")) {
        ssao->m_AppliesOnlyToChara = flag;
    }
    as::Context::current()->done();
}

/** Sets whether the shading of corners works only on the material's own shading. */
static void SetSSAOApplyOnlyAR(bool applyOnlyAr) {
    if (gfx::SsaoObj* ssao = FindRenderObj<gfx::SsaoObj>("SSAO")) {
        ssao->m_AppliesOnlyToAR = applyOnlyAr;
    }
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void StopFieldTimeForCaptureScene() {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void StartFieldTimeForCaptureScene() {
    as::Context::current()->done();
}

/** Sets which captured picture is used. */
static void SetCaptureImageIndex(s32 index) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_CaptureIndex = index;
    }
    as::Context::current()->done();
}

/** Clears the captured pictures. */
static void ClearCaptureImage() {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_StackIndex = 0;
        capture->m_IsCleared = true;
    }
    as::Context::current()->done();
}

/** Changes between the two captured pictures. */
static void PushCaptureImage() {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_StackIndex = 1 - capture->m_StackIndex;
    }
    as::Context::current()->done();
}

/** Sets the outside mask of the captured picture. */
static void SetCaptureExtMaskType(s32 extMaskType) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_ExtMaskType = extMaskType;
    }
    as::Context::current()->done();
}

/** Sets how the capture's stencil mask is drawn: 0 with the depth test, anything else without it. */
static void SetCaptureCreateMaskType(s32 createMaskType) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_CreateMaskType = createMaskType;
    }
    as::Context::current()->done();
}

/** Sets the part of the screen that is captured. */
static void CaptureSetViewport(f32 x, f32 y, f32 width, f32 height) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->m_UsesViewport = true;
        capture->m_Viewport = math::Vec4(x, y, width, height);
    }
    as::Context::current()->done();
}

/** The part of the screen that was captured. */
static math::Vec4 GetCurrentCaptureRange() {
    gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage");
    math::Vec4 range(0.0f, 0.0f, 0.0f, 0.0f);
    if (capture != nullptr) {
        range = capture->m_Viewport;
    }
    as::Context::current()->done();
    return range;
}

/** Captures the picture, as `copyType` says. */
static void CaptureScene(s32 copyType) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->requestCapture(copyType);
    }
    as::Context::current()->done();
}

/** Captures only what is in the mask. */
static void CaptureSceneOnlyMask() {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->requestCapture(0);
    }
    as::Context::current()->done();
}

/** Captures everything but what is in the mask. */
static void CaptureSceneExcludeMask() {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->requestCapture(1);
    }
    as::Context::current()->done();
}

/** Captures the whole picture. */
static void CaptureSceneAll() {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->requestCapture(2);
    }
    as::Context::current()->done();
}

/** Captures the picture with the interface. */
static void CaptureSceneUI() {
    gfx::CaptureImageUI* captureUi = FindRenderObj<gfx::CaptureImageUI>("CaptureImageUI");
    gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage");
    if (captureUi != nullptr && capture != nullptr) {
        capture->m_IsCleared = false;
        capture->m_StackIndex = 0;
        captureUi->m_IsCaptureRequested = true;
    }
    as::Context::current()->done();
}

/** Captures the picture after the scene that is drawn apart. */
static void CaptureScene_AfterOffscreen() {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_CapturesAfterDraw = true;
    }
    as::Context::current()->done();
}

/** Shows the captured picture on a model of the scene that is drawn apart. */
static void CaptureSet(const as::string& modelName) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "offScreenScene", nullptr, "_a0", false);
    }
    as::Context::current()->done();
}

/** Shows the captured picture on a model of the map. */
static void CaptureSet_Fld3D(const as::string& modelName) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "fldScene3d", nullptr, "_a0", false);
    }
    as::Context::current()->done();
}

/** Shows the captured picture on a model of the battle. */
static void CaptureSet_Btl3D(const as::string& modelName) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "btlScene3d", nullptr, "_a0", false);
    }
    as::Context::current()->done();
}

/** Shows the captured picture on one material of a model of the field. */
static void CaptureSet_Fld3D(const as::string& modelName, const as::string& materialName) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "fldScene3d", materialName.c_str(), "_a0", false);
    }
    as::Context::current()->done();
}

/** Shows the captured picture on one material of a model of the battle. */
static void CaptureSet_Btl3D(const as::string& modelName, const as::string& materialName) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "btlScene3d", materialName.c_str(), "_a0", false);
    }
    as::Context::current()->done();
}

/** Shows one of the two captured pictures on a model of the scene that is drawn apart. */
static void CaptureSet(const as::string& modelName, bool useStackTex) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "offScreenScene", nullptr, "_a0", useStackTex);
    }
    as::Context::current()->done();
}

/** Shows one of the two captured pictures on one material of a model of the scene that is drawn apart. */
static void CaptureSet(const as::string& modelName, const as::string& materialName, bool useStackTex) {
    if (gfx::CaptureImage* capture = FindRenderObj<gfx::CaptureImage>("CaptureImage")) {
        capture->setToModel(modelName.c_str(), "offScreenScene", materialName.c_str(), "_a0", useStackTex);
    }
    as::Context::current()->done();
}

/** Lets the scene that is drawn apart mix with the captured picture. */
static void Offscreen_BeginBlendCaptureImage() {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_BlendsCaptureImage = true;
        scene->m_CaptureImageAlpha = 1.0f;
    }
    as::Context::current()->done();
}

/** Ends the mix with the captured picture. */
static void Offscreen_EndBlendCaptureImage() {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_CaptureImageAlpha = 0.0f;
        scene->m_BlendsCaptureImage = false;
    }
    as::Context::current()->done();
}

/** Sets how solid the captured picture is in the mix. */
static void Offscreen_SetBlendCaptureImageAlpha(f32 alpha) {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_CaptureImageAlpha = alpha;
    }
    as::Context::current()->done();
}

/** Marks the scene that is drawn apart as one of the tutorial. */
static void Offscreen_SetTutorialEventFlag(bool tutorialEvetFlag) {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_IsTutorialEvent = tutorialEvetFlag;
    }
    as::Context::current()->done();
}

/** Sets how much the light counts in the scene that is drawn apart. */
static void Offscreen_SetBlendLightingRate(f32 blendRate) {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_Params.m_LightingBlendRate = blendRate;
    }
    as::Context::current()->done();
}

/** Lets the shadows of the scene that is drawn apart have settings of their own. */
static void OffscreenShadow_EnableOverwriteParams() {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_OverwritesParams = true;
    }
    as::Context::current()->done();
}

/** Ends the own settings of the shadows of the scene that is drawn apart. */
static void OffscreenShadow_DisableOverwriteParams() {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_OverwritesParams = false;
    }
    as::Context::current()->done();
}

/** Sets whether the shadows of the scene that is drawn apart end close behind it. */
static void OffscreenShadow_TightClipFar(bool enable) {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_TightClipsFar = enable;
    }
    as::Context::current()->done();
}

/** Turns the shadows of the scene that is drawn apart on or off. */
static void OffscreenShadow_SetEnabled(bool enable) {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_IsEnabled = enable;
    }
    as::Context::current()->done();
}

/** Lets the scene that is drawn apart have settings of its own. */
static void Offscreen_EnableOverwriteParams() {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_OverwritesParams = true;
    }
    as::Context::current()->done();
}

/** Ends the own settings of the scene that is drawn apart. */
static void Offscreen_DisableOverwriteParams() {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_OverwritesParams = false;
    }
    as::Context::current()->done();
}

/** Sets how near and how far the scene that is drawn apart is drawn. */
static void Offscreen_SetCameraParam(f32 near, f32 far) {
    if (gfx::SceneObjOffscreen* scene = FindRenderObj<gfx::SceneObjOffscreen>("offScreenScene")) {
        scene->m_CameraNear = near;
        scene->m_CameraFar = far;
        scene->m_UsesCameraParam = true;
    }
    as::Context::current()->done();
}

/** Sets whether the light of the scene that is drawn apart comes from the other side. */
static void OffscreenShadow_SetReverseLightDir(bool enable) {
    if (gfx::OffScreenShadowObj* shadow = FindRenderObj<gfx::OffScreenShadowObj>("dropShadowObj")) {
        shadow->m_ReversesLightDir = enable;
    }
    as::Context::current()->done();
}

/** Takes the door's shape away, so that the whole map shows. */
static void HouseDoorFilterBegin_Map(math::Vec3 clearColor) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_DoorShape = nullptr;
    }
    as::Context::current()->done();
}

/** Starts the filter on the door of the map object `handle` (`clearColor` is not read). */
static void HouseDoorFilterBegin(const math::Vec3& clearColor, wld::fld::mobj::MobjHandle handle) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        gfx::models::DefaultObj* door = handle->m_ModelLoads.m_Model->getCurrentObj();
        filter->m_DoorShape = door;
        if (door != nullptr) {
            filter->setBakeFadeModel(door);
        }
    }
    as::Context::current()->done();
}

/** Sets the mask used when a house opens. */
static void HouseDoorFilterSetMask(s32 stencilMaskMode) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_StencilMaskMode = stencilMaskMode;
    }
    as::Context::current()->done();
}

/** Starts the fade between the inside and the outside of a house. */
static void HouseDoorFilterFadeStart(f32 fadetimeSec, f32 beginAlpha, f32 endAlpha) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_UsesExtAlphaFade = false;
        filter->m_Fade.m_Time = fadetimeSec;
        filter->m_IsFading = true;
        filter->m_FadeType = gfx::HouseDoorFilter::FADE_NORMAL;
        filter->m_Fade.m_BeginAlpha = beginAlpha;
        filter->m_Fade.m_EndAlpha = endAlpha;
        filter->m_Fade.m_Elapsed = 0.0f;
        filter->m_Fade.m_IsActive = true;
    }
    as::Context::current()->done();
}

/** Sets the curve by which the picture behind a house door fades (its exponent). */
static void HouseDoorFilterSetExtAlphaFade(f32 expornent) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_ExtAlphaExponent = expornent;
        filter->m_UsesExtAlphaFade = true;
    }
    as::Context::current()->done();
}

/** Ends the fade of the picture behind a house door. */
static void HouseDoorFilterFadeEnd() {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_IsFading = false;
        filter->m_Fade.m_Time = 0.0f;
        filter->m_Fade.m_Elapsed = 0.0f;
        filter->m_UsesExtAlphaFade = false;
        filter->m_Fade.m_BeginAlpha = 0.0f;
        filter->m_Fade.m_EndAlpha = 1.0f;
        filter->m_Fade.m_IsActive = false;
        filter->m_BakeFade.m_Time = 0.0f;
        filter->m_BakeFade.m_Elapsed = 0.0f;
        filter->m_BakeFade.m_BeginAlpha = 0.0f;
        filter->m_BakeFade.m_EndAlpha = 1.0f;
        filter->m_BakeFade.m_IsActive = false;
    }
    as::Context::current()->done();
}

/** Starts the fade of the light baked into the map. */
static void HouseDoorFilterBakeFadeStart(f32 fadetimeSec, f32 beginAlpha, f32 endAlpha) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->m_UsesExtAlphaFade = false;
        filter->m_IsFading = true;
        filter->m_FadeType = gfx::HouseDoorFilter::FADE_BAKE;
        filter->m_BakeFade.m_Time = fadetimeSec;
        filter->m_BakeFade.m_BeginAlpha = beginAlpha;
        filter->m_BakeFade.m_EndAlpha = endAlpha;
        filter->m_BakeFade.m_Elapsed = 0.0f;
        filter->m_BakeFade.m_IsActive = true;
    }
    as::Context::current()->done();
}

/** Shows the whole map again. */
static void HouseDoorFilterShowMapAll() {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->showMapAll();
    }
    as::Context::current()->done();
}

/** Shows the shapes of the node `nodeName` on the map and on the door. */
static void HouseDoorFilterShowMapShape(const as::string& nodeName) {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        const char* name = nodeName.c_str();
        wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
        filter->showMapShape(gmap->m_ModelLoads.m_Model->getCurrentObj(), name);
    }
    as::Context::current()->done();
}

/** Hides the parts of the map that the mask does not capture. */
static void HouseDoorFilterHideMapShape_NotCaptureMask() {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->hideMapShapeNotCaptureMask();
    }
    as::Context::current()->done();
}

/** Ends the view into a house. */
static void HouseDoorFilterEnd() {
    if (gfx::HouseDoorFilter* filter = FindRenderObj<gfx::HouseDoorFilter>("HouseDoorFilter")) {
        filter->end();
    }
    as::Context::current()->done();
}

/** Lets the picture start at the filters. */
static void SetStartDrawPriotiryToFilter() {
    gfx::g_Manager->m_Renderer->m_StartDrawPriority = 208;
    as::Context::current()->done();
}

/** Lets the picture start at the interface. */
static void SetStartDrawPriotiryToHudUi() {
    gfx::g_Manager->m_Renderer->m_StartDrawPriority = 224;
    as::Context::current()->done();
}

/** Shows or hides the drawing step `name`. */
static void SetRenderObjVisible(const as::string& name, bool visible) {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    if (gfx::RenderObj* obj = renderer->findObj(name.c_str())) {
        obj->m_HideFlags = (obj->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | !visible;
    }
    as::Context::current()->done();
}

/** Turns the picture of an old monitor on. */
static void EnableEventMonitorFilter() {
    g_Wld->m_GfxObj->applyMonitorFilter([](gfx::EventMonitorFilter& filter) {
        filter.m_ScrollElapsed = 0.0f;
        filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS;
    });
    as::Context::current()->done();
}

/** Turns the picture of an old monitor off. */
static void DisableEventMonitorFilter() {
    g_Wld->m_GfxObj->applyMonitorFilter(
        [](gfx::EventMonitorFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Sets whether the picture of an old monitor is made before the bright colours are brought down. */
static void SetEventMonitorFilterHdrPass(bool enable) {
    // The filter is drawn before the HDR passes when it is one of them, else after the 2D layer.
    gfx::g_Manager->m_Renderer->setDrawPriority("EventMonitorFilter", enable ? 142 : 233);
    u8 flag = enable;
    g_Wld->m_GfxObj->applyMonitorFilter([flag](gfx::EventMonitorFilter& filter) {
        bool hdr = flag;
        filter.m_IsHdrPass = hdr;
        filter.m_Source = filter.m_Manager->findColorBuffer(hdr ? "full_r11g11b10" : "pre_hud");
    });
    as::Context::current()->done();
}

/** Sets how far the red and the blue of the event monitor's picture are moved. */
static void SetEventMonitorCromaticAberration(bool enable, f32 ur, f32 vr, f32 ub, f32 vb) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, ur, vr, ub, vb](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesCromaticAberration = enable;
        filter.setCromaticAberration(ur, vr, ub, vb);
    });
    as::Context::current()->done();
}

/** Sets how strong the colours of the event monitor's picture are. */
static void SetEventMonitorSaturation(bool enable, f32 scale) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, scale](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesSaturation = enable;
        filter.m_SaturationScale = scale;
    });
    as::Context::current()->done();
}

/** Sets how bright the event monitor's picture is. */
static void SetEventMonitorValue(bool enable, f32 scale) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, scale](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesValue = enable;
        filter.m_ValueScale = scale;
    });
    as::Context::current()->done();
}

/** Sets how much the frames of the event monitor's picture run into each other. */
static void SetEventMonitorMotionBlur(bool enable, f32 alpha) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, alpha](gfx::EventMonitorFilter& filter) {
        filter.setMotionBlurEnabled(enable);
        filter.m_MotionBlurAlpha = alpha;
    });
    as::Context::current()->done();
}

/** Sets the lines of the event monitor's picture. */
static void SetEventMonitorScanline(bool enable, f32 alpha) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, alpha](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesScanline = enable;
        filter.m_ScanlineAlpha = alpha;
    });
    as::Context::current()->done();
}

/** Sets the noise of the event monitor's picture. */
static void SetEventMonitorNoise(bool enable, f32 alpha) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, alpha](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesNoise = enable;
        filter.m_NoiseAlpha = alpha;
    });
    as::Context::current()->done();
}

/** Sets the colour bars of the event monitor's picture. */
static void SetEventMonitorColorbar(bool enable, f32 alpha) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, alpha](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesColorbar = enable;
        filter.m_ColorbarAlpha = alpha;
    });
    as::Context::current()->done();
}

/** Sets how the event monitor's picture runs up or down. */
static void SetEventMonitorScroll(bool enable, f32 speed, f32 threshold, f32 time) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, speed, threshold, time](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesScroll = enable;
        filter.m_ScrollSpeed = speed;
        filter.m_ScrollThreshold = threshold;
        filter.m_ScrollTime = time;
    });
    as::Context::current()->done();
}

/** Starts the event monitor's running picture anew. */
static void ResetEventMonitorScrollTime() {
    g_Wld->m_GfxObj->applyMonitorFilter([](gfx::EventMonitorFilter& filter) { filter.m_ScrollElapsed = 0.0f; });
    as::Context::current()->done();
}

/** Sets how round the event monitor's picture is. */
static void SetEventMonitorCurve(bool enable, f32 rate) {
    g_Wld->m_GfxObj->applyMonitorFilter([enable, rate](gfx::EventMonitorFilter& filter) {
        filter.m_EnablesCurve = enable;
        filter.m_CurveRate = rate;
    });
    as::Context::current()->done();
}

/** Sets whether the picture is made sharper in another way. */
static void SetSharpFilterExMode(bool enable) {
    if (gfx::PreHUD* preHud = FindRenderObj<gfx::PreHUD>("PreHUD")) {
        preHud->m_UsesSharpFilterExMode = enable;
    }
    as::Context::current()->done();
}

/** Starts the blur that mixes the last pictures in, over `msec` milliseconds. */
static void envBlurOn(s32 msec) {
    gfx::EventFeedbackBlurFilter* filter = FindRenderObj<gfx::EventFeedbackBlurFilter>("EventFeedbackBlurFilter");
    if (as::Context::running()->isFirstCall()) {
        filter->m_Msec = msec;
        filter->m_Mode = gfx::EventFeedbackBlurFilter::MODE_CONTINUOUS;
        filter->m_Elapsed = 0.0f;
        filter->m_IsActive = true;
        filter->m_IsCaptured = false;
        filter->m_IsStarting = true;
        filter->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS;
    } else {
        msec = filter->m_Msec;
    }
    // Waits until the time is up.
    if (msec >= 1 && filter->m_Elapsed >= msec) {
        filter->m_IsActive = false;
        filter->m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS;
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}

/** Starts the blur that mixes the last pictures in, once, over `msec` milliseconds. */
static void envBlurOnceOn(s32 msec) {
    gfx::EventFeedbackBlurFilter* filter = FindRenderObj<gfx::EventFeedbackBlurFilter>("EventFeedbackBlurFilter");
    if (as::Context::running()->isFirstCall()) {
        filter->m_Msec = msec;
        filter->m_Mode = gfx::EventFeedbackBlurFilter::MODE_ONCE;
        filter->m_Elapsed = 0.0f;
        filter->m_IsActive = true;
        filter->m_IsCaptured = false;
        filter->m_IsStarting = true;
        filter->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS;
    } else {
        msec = filter->m_Msec;
    }
    // Waits until the time is up.
    if (msec >= 1 && filter->m_Elapsed >= msec) {
        filter->m_IsActive = false;
        filter->m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS;
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}

/** Ends the blur that mixes the last pictures in. */
static void envBlurStop() {
    gfx::EventFeedbackBlurFilter* filter = dynamic_cast<gfx::EventFeedbackBlurFilter*>(
        gfx::g_Manager->m_Renderer->findObj("EventFeedbackBlurFilter"));
    filter->m_IsActive = false;
    filter->m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS;
    as::Context::current()->done();
}

/** Sets how brown the picture is. */
static void SetSepiaColorFilter(f32 alpha) {
    if (gfx::filters::Fxaa* fxaa = FindRenderObj<gfx::filters::Fxaa>("FXAA")) {
        fxaa->m_SepiaAlpha = alpha;
    }
    as::Context::current()->done();
}

/** Changes to the characters' settings `id`. */
static void ChangeCharaParams(const as::string& id) {
    const char* name = id.c_str();
    gfx::g_Manager->m_Renderer->changeCharaParams(name, strlen(name), true, false);
    as::Context::current()->done();
}

/** The characters' settings in use. */
static as::string GetCurrentCharaParamsId() {
    return as::string(gfx::g_Manager->m_Renderer->m_CharaParamsId.c_str());
}

/** Changes to the items' settings `id`. */
static void ChangeItemParams(const as::string& id) {
    const char* name = id.c_str();
    gfx::g_Manager->m_Renderer->changeItemParams(name, strlen(name), true, false, false);
    as::Context::current()->done();
}

/** The items' settings in use. */
static as::string GetCurrentItemParamsId() {
    return as::string(gfx::g_Manager->m_Renderer->m_ItemParamsId.c_str());
}

/** Changes to the effects' settings `id`. */
static void ChangeEffectParams(const as::string& id) {
    const char* name = id.c_str();
    gfx::g_Manager->m_Renderer->m_EffectParams->change(name, strlen(name), true, false);
    as::Context::current()->done();
}

/** The effects' settings in use. */
static as::string GetCurrentEffectParamsId() {
    return as::string(gfx::g_Manager->m_Renderer->m_EffectParams->m_Id.c_str());
}

/** Changes to the settings `id` of the characters, items and effects, if they exist. */
static void TryChangeOtherParams(const as::string& id) {
    const char* name = id.c_str();
    gfx::g_Manager->m_Renderer->changeCharaParams(name, strlen(name), true, true);
    gfx::g_Manager->m_Renderer->changeItemParams(name, strlen(name), true, false, true);
    gfx::g_Manager->m_Renderer->m_EffectParams->change(name, strlen(name), true, true);
    as::Context::current()->done();
}

/** Sets how much the shadow works on the decals with the tag `tag`. */
static void SetApplyRateToDecalWithTag_Shadow(const as::string& tag, f32 applyRate) {
    gfx::SceneObj* scene = g_Wld->m_GfxObj->getSceneObj();
    scene->waitUpdateTask();
    std::vector<gfx::ModelObj*> models = scene->m_Models;
    for (gfx::ModelObj* model : models) {
        if (model == nullptr) {
            continue;
        }
        auto it = model->m_Components.find(gfx::DecalComponent::KIND);
        if (it == model->m_Components.end() || it->second == nullptr) {
            continue;
        }
        static_cast<gfx::DecalComponent*>(it->second)
            ->setApplyRateWithTag(0, std::string(tag.c_str()), nullptr, applyRate);
    }
    as::Context::current()->done();
}

/** Sets how much the shading of corners works on the decals with the tag `tag`. */
static void SetApplyRateToDecalWithTag_Occlusion(const as::string& tag, f32 applyRate) {
    gfx::SceneObj* scene = g_Wld->m_GfxObj->getSceneObj();
    scene->waitUpdateTask();
    std::vector<gfx::ModelObj*> models = scene->m_Models;
    for (gfx::ModelObj* model : models) {
        if (model == nullptr) {
            continue;
        }
        auto it = model->m_Components.find(gfx::DecalComponent::KIND);
        if (it == model->m_Components.end() || it->second == nullptr) {
            continue;
        }
        static_cast<gfx::DecalComponent*>(it->second)
            ->setApplyRateWithTag(1, std::string(tag.c_str()), nullptr, applyRate);
    }
    as::Context::current()->done();
}

/** Sets how much the light works on the decals with the tag `tag`. */
static void SetApplyRateToDecalWithTag_Light(const as::string& tag, f32 applyRate) {
    gfx::SceneObj* scene = g_Wld->m_GfxObj->getSceneObj();
    scene->waitUpdateTask();
    std::vector<gfx::ModelObj*> models = scene->m_Models;
    for (gfx::ModelObj* model : models) {
        if (model == nullptr) {
            continue;
        }
        auto it = model->m_Components.find(gfx::DecalComponent::KIND);
        if (it == model->m_Components.end() || it->second == nullptr) {
            continue;
        }
        static_cast<gfx::DecalComponent*>(it->second)
            ->setApplyRateWithTag(0, std::string(tag.c_str()),
                                  [](const std::string& kind) { return kind == "light"; }, applyRate);
    }
    as::Context::current()->done();
}

/** Sets where the shadow maps begin when they are divided by themselves. */
static void SetCascadeAutoSplitNear_DynamicObjShadow(f32 autoSplitNear) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CascadeAutoSplitNear = autoSplitNear;
    }
    as::Context::current()->done();
}

/** Sets where the shadow maps end when they are divided by themselves. */
static void SetCascadeAutoSplitFar_DynamicObjShadow(f32 autoSplitFar) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CascadeAutoSplitFar = autoSplitFar;
    }
    as::Context::current()->done();
}

/** Sets whether the shadow maps are divided by themselves. */
static void SetAutoSplitCascade_DynamicObjShadow(bool enable) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_AutoSplitsCascade = enable;
    }
    as::Context::current()->done();
}

/** Sets where the near shadow map changes to the middle one. */
static void SetCascadeSplitNearMiddle_DynamicObjShadow(f32 splitNearMiddle) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CascadeSplitNearMiddle = splitNearMiddle;
    }
    as::Context::current()->done();
}

/** Sets where the middle shadow map changes to the far one. */
static void SetCascadeSplitMiddleFar_DynamicObjShadow(f32 splitMiddleFar) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CascadeSplitMiddleFar = splitMiddleFar;
    }
    as::Context::current()->done();
}

/** Sets where the far shadow map fades out. */
static void SetCascadeSplitFarFadeOut_DynamicObjShadow(f32 splitFarFadeOut) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CascadeSplitFarFadeOut = splitFarFadeOut;
    }
    as::Context::current()->done();
}

/** Sets how soft the shadows are. */
static void SetBlurIntensity_DynamicObjShadow(f32 blurIntenisty) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_BlurIntensity = blurIntenisty;
    }
    as::Context::current()->done();
}

/** Sets the depth offset of the soft shadows. */
static void SetBlurBias_DynamicObjShadow(f32 blurBias) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_BlurBias = blurBias;
    }
    as::Context::current()->done();
}

/** Sets how far the shadow volumes reach. */
static void SetVolumeExtrudeDist_DynamicObjShadow(f32 volumeExtrudeDist) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_VolumeExtrudeDist = volumeExtrudeDist;
    }
    as::Context::current()->done();
}

/** Sets a direction of their own for the shadows. */
static void SetCustomLightDir_DynamicObjShadow(f32 azimuth, f32 altitude) {
    if (gfx::DepthShadowObj* shadow = FindRenderObj<gfx::DepthShadowObj>("DynamicObjShadow")) {
        shadow->m_CustomLightAzimuth = azimuth;
        shadow->m_CustomLightAltitude = altitude;
        shadow->m_UsesCustomLightDir = true;
    }
    as::Context::current()->done();
}

/** Lets the scene draw its late models. */
static void SetEnablePostDraw_ForwardDefault() {
    if (gfx::SceneObjForwardDefault* scene = FindRenderObj<gfx::SceneObjForwardDefault>("fldForwardDefault")) {
        scene->m_EnablesPostDraw = true;
    }
    as::Context::current()->done();
}

/** Keeps the scene from drawing its late models. */
static void SetDisablePostDraw_ForwardDefault() {
    if (gfx::SceneObjForwardDefault* scene = FindRenderObj<gfx::SceneObjForwardDefault>("fldForwardDefault")) {
        scene->m_EnablesPostDraw = false;
    }
    as::Context::current()->done();
}

/** Sets whether the shadows of NPCs are finer. */
static void SetHighQualityPeraShadowForNPC(bool useHighQuality) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        shadow->m_UsesHighQualityForNpc = useHighQuality;
    }
    as::Context::current()->done();
}

/** Sets how dark the characters' shadows of a channel are. */
static void SetPeraShadowDarkness(s32 channel, s32 peraShadowDarkness) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        shadow->m_Channels[channel].m_Darkness = peraShadowDarkness;
    }
    as::Context::current()->done();
}

/** How dark the characters' shadows of a channel are, or -1. */
static s32 GetPeraShadowDarkness(s32 channel) {
    s32 darkness = -1;
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        darkness = shadow->m_Channels[channel].m_Darkness;
    }
    as::Context::current()->done();
    return darkness;
}

/** Sets how much the sun's shadow counts as shading, for a channel. */
static void SetSunShadowToOcclusionIntensity(s32 channel, f32 intensity) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        shadow->m_Channels[channel].m_SunShadowToOcclusion = static_cast<s32>(intensity);
    }
    as::Context::current()->done();
}

/** Copies the shadow settings of one channel to another. */
static void CopyPeraShadowParams(s32 dstChannel, s32 srcChannel) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        shadow->m_Channels[dstChannel] = shadow->m_Channels[srcChannel];
    }
    as::Context::current()->done();
}

/** Sets whether the characters' shadows of a channel have a direction of their own. */
static void SetEnablePeraShadowDir(s32 channel, bool enable) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        shadow->m_Channels[channel].m_UsesDir = enable;
    }
    as::Context::current()->done();
}

/** Sets the direction the shadows of paper characters on `channel` fall in. */
static void SetPeraShadowDir(s32 channel, f32 azimuth, f32 altitude) {
    if (gfx::PeraObjShadow* shadow = FindRenderObj<gfx::PeraObjShadow>("PeraObjShadow")) {
        gfx::PeraObjShadow::Channel& params = shadow->m_Channels[channel];
        params.m_Altitude = altitude;
        params.m_Azimuth = azimuth;
    }
    as::Context::current()->done();
}

/** Sets how dark the sun's shadows are. */
static void SetSunShadowDarkness(s32 sunShadowDarkness) {
    if (gfx::ShadowReceiver* receiver = FindRenderObj<gfx::ShadowReceiver>("ShadowReceiver")) {
        receiver->m_SunShadowDarkness = sunShadowDarkness;
    }
    as::Context::current()->done();
}

/** How dark the sun's shadows are, or -1. */
static s32 GetSunShadowDarkness() {
    s32 darkness = -1;
    if (gfx::ShadowReceiver* receiver = FindRenderObj<gfx::ShadowReceiver>("ShadowReceiver")) {
        darkness = receiver->m_SunShadowDarkness;
    }
    as::Context::current()->done();
    return darkness;
}

/** Sets how much the sun's shadow counts as shading. */
static void SetSunShadowToOcclusion(s32 sunShadowToOcclusion) {
    if (gfx::ShadowReceiver* receiver = FindRenderObj<gfx::ShadowReceiver>("ShadowReceiver")) {
        receiver->m_SunShadowToOcclusion = sunShadowToOcclusion;
    }
    as::Context::current()->done();
}

/** How much the sun's shadow counts as shading, or -1. */
static s32 GetSunShadowToOcclusion() {
    s32 occlusion = -1;
    if (gfx::ShadowReceiver* receiver = FindRenderObj<gfx::ShadowReceiver>("ShadowReceiver")) {
        occlusion = receiver->m_SunShadowToOcclusion;
    }
    as::Context::current()->done();
    return occlusion;
}

/** Sets how much the paper characters shine in direct light. */
static void SetPeraCharaDirectSpecularScale(f32 peraCharaDirectSpecularScale) {
    gfx::g_Manager->m_Renderer->m_PeraCharaDirectSpecularScale = peraCharaDirectSpecularScale;
    as::Context::current()->done();
}

/** How much the paper characters shine in direct light. */
static f32 GetPeraCharaDirectSpecularScale() {
    as::Context::current()->done();
    return gfx::g_Manager->m_Renderer->m_PeraCharaDirectSpecularScale;
}

/** Turns the glow on. */
static void EnableGlowFilter() {
    g_Wld->m_GfxObj->applyGlowFilter(
        [](gfx::GlowFilter& filter) { filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Sets how strong the glow is. */
static void SetPowerGlowFilter(f32 power) {
    g_Wld->m_GfxObj->applyGlowFilter([power](gfx::GlowFilter& filter) { filter.m_Power = power; });
    as::Context::current()->done();
}

/** Sets how much of the glow is mixed in. */
static void SetBlendFactorGlowFilter(f32 blendfactor) {
    g_Wld->m_GfxObj->applyGlowFilter([blendfactor](gfx::GlowFilter& filter) { filter.m_BlendFactor = blendfactor; });
    as::Context::current()->done();
}

/** Turns the glow off. */
static void DisableGlowFilter() {
    g_Wld->m_GfxObj->applyGlowFilter(
        [](gfx::GlowFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Turns the dark flame on or off. */
static void SetEnableDarkFlame(bool enable) {
    gfx::g_Manager->m_Renderer->m_EnablesDarkFlame = enable;
    as::Context::current()->done();
}

/**
 * Starts the darkness filter: loads its hand texture once, takes the saved state back and restarts its
 * events.
 */
static void StartDarknessFilter() {
    if (gfx::DarknessFilter* filter = FindRenderObj<gfx::DarknessFilter>("DarknessFilter")) {
        gfx::DarknessFilter::LoadedFile* file = filter->m_LoadedFile.get();
        filter->m_IsStarted = true;
        if (file->m_File == nullptr) {
            file->m_File = fs::g_Manager->open<fs::BntxFile>("contents:/graphics/textures/DarknessHand.bntx",
                                                            &fs::g_Memory);
        }
        memcpy(&filter->m_EventState, &filter->m_ParamState, sizeof(filter->m_EventState));
        if (gfx::DarknessFilter::EventPlayer* player = filter->m_EventPlayer.get()) {
            player->restart();
        }
    }
    as::Context::current()->done();
}

/** Switches the filter's mode between fill (7) and normal (3), then skips its events ahead. */
static void SetFillMode_DarknssFilter(bool enable) {
    if (gfx::DarknessFilter* filter = FindRenderObj<gfx::DarknessFilter>("DarknessFilter")) {
        s32 mode = enable ? 7 : 3;
        gfx::DarknessFilter::EventPlayer* player = filter->m_EventPlayer.get();
        filter->m_Applied.m_Mode = mode;
        if (static_cast<s32>(player->m_Events.size()) != 0) {
            for (s32 i = 0; i < 1000; i++) {
                player->play(nullptr, nullptr);
            }
        }
        filter->m_KeepsMode = true;
    }
    as::Context::current()->done();
}

/** Moves the lit spot of the dark picture. */
static void SetLightnessPosition_DarknssFilter(const math::Vec3& pos) {
    if (gfx::DarknessFilter* filter = FindRenderObj<gfx::DarknessFilter>("DarknessFilter")) {
        filter->m_Lights[0].m_Position = pos;
    }
    as::Context::current()->done();
}

/** Sets how big the lit spot of the dark picture is. */
static void SetLightnessRadius_DarknssFilter(f32 radius) {
    if (gfx::DarknessFilter* filter = FindRenderObj<gfx::DarknessFilter>("DarknessFilter")) {
        filter->m_Lights[0].m_Radius = radius;
    }
    as::Context::current()->done();
}

/** Sets how strong the lit spot of the dark picture is. */
static void SetLightnessIntensity_DarknssFilter(f32 lightIntensity) {
    if (gfx::DarknessFilter* filter = FindRenderObj<gfx::DarknessFilter>("DarknessFilter")) {
        filter->m_LightIntensity = lightIntensity;
    }
    as::Context::current()->done();
}

/** Turns the other way to mix the colour that covers the map on. */
static void EnableBlendEX_OverWriteColor() {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_EnablesBlendEX = true;
    }
    as::Context::current()->done();
}

/** Turns the other way to mix the colour that covers the map off. */
static void DisableBlendEX_OverWriteColor() {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_EnablesBlendEX = false;
    }
    as::Context::current()->done();
}

/** Sets where the colour that covers the map begins. */
static void SetPosition_OverWriteColor(const math::Vec3& pos) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_Position = pos;
    }
    as::Context::current()->done();
}

/** Where the colour that covers the map begins. */
static math::Vec3 GetPosition_OverWriteColor() {
    gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor");
    math::Vec3 pos;
    if (color != nullptr) {
        pos = math::Vec3(color->m_Settings.m_Position._v);
    }
    as::Context::current()->done();
    return pos;
}

/** Sets the direction in which the covering colour spreads over the map. */
static void SetDirection_OverWriteColor(f32 azimuth, f32 altitude) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_Azimuth = azimuth;
        color->m_Settings.m_Altitude = altitude;
    }
    as::Context::current()->done();
}

/** Sets how wide and how sharp the edge of the covering colour is. */
static void SetBlendParams_OverWriteColor(f32 blendWidth, f32 blendPower) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_BlendPower = blendPower;
        color->m_Settings.m_BlendWidth = blendWidth;
    }
    as::Context::current()->done();
}

/** Sets the waves of the edge of the covering colour. */
static void SetBlendWave_OverWriteColor(f32 frequency, f32 amplitude, f32 speed) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_WaveFrequency = frequency;
        color->m_Settings.m_WaveAmplitude = amplitude;
        color->m_Settings.m_WaveSpeed = speed;
    }
    as::Context::current()->done();
}

/** Moves the edge of the covering colour. */
static void SetPositionOffset_OverWriteColor(f32 positionOffset) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_PositionOffset = positionOffset;
    }
    as::Context::current()->done();
}

/** Sets whether the edge of the covering colour uses a texture. */
static void SetEnableBlendTexture_OverWriteColor(bool enable) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_EnablesBlendTexture = enable;
    }
    as::Context::current()->done();
}

/** Sets whether the covering colour is mixed along z too. */
static void SetEnableAxisZBlend_OverWriteColor(bool enable) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_EnablesAxisZBlend = enable;
    }
    as::Context::current()->done();
}

/** Moves the pattern of the edge of the covering colour. */
static void SetSeedOffset_OverWriteColor(const math::Vec3& seedOffset) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_Settings.m_SeedOffset._v = seedOffset._v;
    }
    as::Context::current()->done();
}

/** Sets whether the covering colour covers everything. */
static void SetFillMode_OverWriteColor(bool enable) {
    if (gfx::OverWriteColor* color = FindRenderObj<gfx::OverWriteColor>("OverWriteColor")) {
        color->m_IsFillMode = enable;
    }
    as::Context::current()->done();
}

/** Does nothing in this version; false. */
static bool SaveLoad_DarkFrameTestParam(bool isSave, const math::Vec4&, const math::Vec4&, const math::Vec4&,
                                        const math::Vec4&, const math::Vec4&) {
    // A debug feature: the release build saves and loads nothing.
    as::Context::current()->done();
    return false;
}

/** Darkens the picture but for the spots of AddDarkFrameData. */
static void SetSpecialDarkFrame(const math::Vec3& color, f32 alpha) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_UsesSpecialDarkFrame = true;
        filter->m_SpecialDarkColor = color;
        filter->m_SpecialDarkAlpha = alpha;
    }
    as::Context::current()->done();
}

/** Adds a spot that stays bright, and gives its number, or -1. */
static s32 AddDarkFrameData(const math::Vec3& pos, f32 initRadius) {
    s32 index = -1;
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        gfx::EventFilter::DarkFrame& frame = filter->m_DarkFrames[++filter->m_DarkFrameCount];
        // The position and the radius are stored as one vector.
        nn::util::VectorStore(reinterpret_cast<nn::util::Float4*>(&frame),
                              math::Vec4(pos.get_x(), pos.get_y(), pos.get_z(), initRadius));
        index = filter->m_DarkFrameCount;
    }
    as::Context::current()->done();
    return index;
}

/** Sets how big the dark frame's spot `index` is. */
static void EditSpecialDarkFrame_Radius(s32 index, f32 radius) {
    if (gfx::EventFilter* filter = FindRenderObj<gfx::EventFilter>("EventFilter")) {
        filter->m_DarkFrames[index].m_Radius = radius;
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("gfx");
static as::RegisterObjectType s_PointLight("gfx", "PointLight", sizeof(gfx::PointLight), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_ConstructPointLight("gfx", "PointLight", asFUNCTION(ConstructPointLight), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_CopyConstructPointLight("gfx", "PointLight", asFUNCTION(CopyConstructPointLight), "void f(const PointLight&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DestructPointLight("gfx", "PointLight", asFUNCTION(DestructPointLight), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_PointLight_opAssign("gfx", "PointLight", asMETHODPR(gfx::PointLight, operator=, (const gfx::PointLight&), gfx::PointLight&), "PointLight &opAssign(const PointLight&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_PointLight_isValid("gfx", "PointLight", asMETHOD(gfx::PointLight, isValid), "bool isValid(void) const", asCALL_THISCALL);
static as::RegisterObjectType s_SpotLight("gfx", "SpotLight", sizeof(gfx::SpotLight), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_ConstructSpotLight("gfx", "SpotLight", asFUNCTION(ConstructSpotLight), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_CopyConstructSpotLight("gfx", "SpotLight", asFUNCTION(CopyConstructSpotLight), "void f(const SpotLight&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DestructSpotLight("gfx", "SpotLight", asFUNCTION(DestructSpotLight), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_SpotLight_opAssign("gfx", "SpotLight", asMETHODPR(gfx::SpotLight, operator=, (const gfx::SpotLight&), gfx::SpotLight&), "SpotLight &opAssign(const SpotLight&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_SpotLight_isValid("gfx", "SpotLight", asMETHOD(gfx::SpotLight, isValid), "bool isValid(void) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_PreLoadRenderParams("gfx", asFUNCTION(PreLoadRenderParams), "void PreLoadRenderParams(const ::string& id)");
static as::RegisterGlobalFunction s_ChangeRenderParams("gfx", asFUNCTION(ChangeRenderParams), "void ChangeRenderParams(const ::string& id, bool inherit_probe)");
static as::RegisterGlobalFunction s_ChangeRenderParamsAndTryOther("gfx", asFUNCTION(ChangeRenderParamsAndTryOther), "void ChangeRenderParamsAndTryOther(const ::string& id, bool inherit_probe)");
static as::RegisterGlobalFunction s_BeginOtherRenderParams("gfx", asFUNCTION(BeginOtherRenderParams), "void BeginOtherRenderParams( const ::string& id, bool inherit_probe )");
static as::RegisterGlobalFunction s_EndOtherRenderParams("gfx", asFUNCTION(EndOtherRenderParams), "void EndOtherRenderParams()");
static as::RegisterGlobalFunction s_ChangeSubRenderParams("gfx", asFUNCTION(ChangeSubRenderParams), "void ChangeSubRenderParams(const ::string& id, float msec)");
static as::RegisterGlobalFunction s_ChangeSubRenderParamsEaseInOut("gfx", asFUNCTION(ChangeSubRenderParamsEaseInOut), "void ChangeSubRenderParamsEaseInOut(const ::string& id, float msec)");
static as::RegisterGlobalFunction s_ChangeSubRenderParamsByPlace("gfx", asFUNCTION(ChangeSubRenderParamsByPlace), "void ChangeSubRenderParamsByPlace(const ::string& place, float msec)");
static as::RegisterGlobalFunction s_ChangeSubRenderParamsDirect("gfx", asFUNCTION(ChangeSubRenderParamsDirect), "void ChangeSubRenderParamsDirect(const ::string& id, float rate)");
static as::RegisterGlobalFunction s_ChangeSubRenderParamsDirectNoFinish("gfx", asFUNCTION(ChangeSubRenderParamsDirectNoFinish), "void ChangeSubRenderParamsDirectNoFinish(const ::string& id, float rate)");
static as::RegisterGlobalFunction s_ChangeGridLightProbe("gfx", asFUNCTION(ChangeGridLightProbe), "void ChangeGridLightProbe(const ::string& id)");
static as::RegisterGlobalFunction s_SetSubSettingPlaceState("gfx", asFUNCTION(SetSubSettingPlaceState), "void SetSubSettingPlaceState(const ::string& place, int state)");
static as::RegisterGlobalFunction s_SetEnableAfterReflection("gfx", asFUNCTION(SetEnableAfterReflection), "void SetEnableAfterReflection(bool enable)");
static as::RegisterGlobalFunction s_SetGlobalLightColor("gfx", asFUNCTION(SetGlobalLightColor), "void SetGlobalLightColor(const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetGlobalLightDirection("gfx", asFUNCTION(SetGlobalLightDirection), "void SetGlobalLightDirection(float azimuth, float altitude)");
static as::RegisterGlobalFunction s_CreatePointLight("gfx", asFUNCTION(CreatePointLight), "gfx::PointLight CreatePointLight(const math::Vec3& pos, float radius)");
static as::RegisterGlobalFunction s_DestroyLight("gfx", asFUNCTIONPR(DestroyLight, (gfx::PointLight), void), "void DestroyLight(gfx::PointLight handle)");
static as::RegisterGlobalFunction s_SetLightVisible("gfx", asFUNCTIONPR(SetLightVisible, (gfx::PointLight, bool), void), "void SetLightVisible(gfx::PointLight handle, bool visible)");
static as::RegisterGlobalFunction s_SetLightName("gfx", asFUNCTIONPR(SetLightName, (gfx::PointLight, const as::string&), void), "void SetLightName(gfx::PointLight handle, const string& name)");
static as::RegisterGlobalFunction s_SetLightColor("gfx", asFUNCTIONPR(SetLightColor, (gfx::PointLight, const math::Vec3&), void), "void SetLightColor(gfx::PointLight handle, const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetLightPosition("gfx", asFUNCTIONPR(SetLightPosition, (gfx::PointLight, const math::Vec3&), void), "void SetLightPosition(gfx::PointLight handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetLightRadius("gfx", asFUNCTION(SetLightRadius), "void SetLightRadius(gfx::PointLight handle, float radius)");
static as::RegisterGlobalFunction s_SetLightInOutRadius("gfx", asFUNCTION(SetLightInOutRadius), "void SetLightInOutRadius(gfx::PointLight handle, float innerRadius, float outerRadius)");
static as::RegisterGlobalFunction s_SetLightIntensity("gfx", asFUNCTION(SetLightIntensity), "void SetLightIntensity(gfx::PointLight handle, float intensity )");
static as::RegisterGlobalFunction s_CreateSpotLight("gfx", asFUNCTION(CreateSpotLight), "gfx::SpotLight CreateSpotLight(const math::Vec3& pos, float length)");
static as::RegisterGlobalFunction s_DestroyLight_2("gfx", asFUNCTIONPR(DestroyLight, (gfx::SpotLight), void), "void DestroyLight(gfx::SpotLight handle)");
static as::RegisterGlobalFunction s_SetLightVisible_2("gfx", asFUNCTIONPR(SetLightVisible, (gfx::SpotLight, bool), void), "void SetLightVisible(gfx::SpotLight handle, bool visible)");
static as::RegisterGlobalFunction s_SetLightName_2("gfx", asFUNCTIONPR(SetLightName, (gfx::SpotLight, const as::string&), void), "void SetLightName(gfx::SpotLight handle, const string& name)");
static as::RegisterGlobalFunction s_SetLightColor_2("gfx", asFUNCTIONPR(SetLightColor, (gfx::SpotLight, const math::Vec3&), void), "void SetLightColor(gfx::SpotLight handle, const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetLightPosition_2("gfx", asFUNCTIONPR(SetLightPosition, (gfx::SpotLight, const math::Vec3&), void), "void SetLightPosition(gfx::SpotLight handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_setLightDirection("gfx", asFUNCTION(setLightDirection), "void setLightDirection(gfx::SpotLight handle, float azimuth, float altitude )");
static as::RegisterGlobalFunction s_setLightLength("gfx", asFUNCTIONPR(setLightLength, (gfx::SpotLight, f32), void), "void setLightLength(gfx::SpotLight handle, float length )");
static as::RegisterGlobalFunction s_setLightLength_2("gfx", asFUNCTIONPR(setLightLength, (gfx::SpotLight, f32, f32), void), "void setLightLength(gfx::SpotLight handle, float near, float far )");
static as::RegisterGlobalFunction s_setLightConeAngle("gfx", asFUNCTION(setLightConeAngle), "void setLightConeAngle(gfx::SpotLight handle, float innerConeAngle, float outerConeAngle )");
static as::RegisterGlobalFunction s_SetLightCastShadow("gfx", asFUNCTION(SetLightCastShadow), "void SetLightCastShadow(const string& name, bool flag)");
static as::RegisterGlobalFunction s_SetLightCastShadowToDefault("gfx", asFUNCTION(SetLightCastShadowToDefault), "void SetLightCastShadowToDefault(const string& name)");
static as::RegisterGlobalFunction s_SetLightIntensitySubMul("gfx", asFUNCTION(SetLightIntensitySubMul), "void SetLightIntensitySubMul(const string& name, float intensity)");
static as::RegisterGlobalFunction s_SetFixedModeForLightCastShadow("gfx", asFUNCTION(SetFixedModeForLightCastShadow), "void SetFixedModeForLightCastShadow(bool isFixedMode)");
static as::RegisterGlobalFunction s_SetStencilShadowDarkness("gfx", asFUNCTION(SetStencilShadowDarkness), "void SetStencilShadowDarkness(f32 darkness)");
static as::RegisterGlobalFunction s_SetLightProbeBaseOffsetDirect("gfx", asFUNCTION(SetLightProbeBaseOffsetDirect), "void SetLightProbeBaseOffsetDirect(math::Vec3 pos)");
static as::RegisterGlobalFunction s_ResetLightProbeBaseOffsetDirect("gfx", asFUNCTION(ResetLightProbeBaseOffsetDirect), "void ResetLightProbeBaseOffsetDirect()");
static as::RegisterGlobalFunction s_GetClearColor("gfx", asFUNCTION(GetClearColor), "math::Vec3 GetClearColor()");
static as::RegisterGlobalFunction s_SetFilterPassMode("gfx", asFUNCTION(SetFilterPassMode), "void SetFilterPassMode( int filterPassMode )");
static as::RegisterGlobalFunction s_SetFilterMaskMode("gfx", asFUNCTION(SetFilterMaskMode), "void SetFilterMaskMode( int maskMode )");
static as::RegisterGlobalFunction s_SetFilterNoDepthTestWhenMask("gfx", asFUNCTION(SetFilterNoDepthTestWhenMask), "void SetFilterNoDepthTestWhenMask(bool enable)");
static as::RegisterGlobalFunction s_BeginFilter("gfx", asFUNCTION(BeginFilter), "void BeginFilter()");
static as::RegisterGlobalFunction s_BeginFilter_NoPushEffect("gfx", asFUNCTION(BeginFilter_NoPushEffect), "void BeginFilter_NoPushEffect()");
static as::RegisterGlobalFunction s_BeginFilterKeepEffectScene("gfx", asFUNCTION(BeginFilterKeepEffectScene), "void BeginFilterKeepEffectScene()");
static as::RegisterGlobalFunction s_SetEventFilterLayerCount("gfx", asFUNCTION(SetEventFilterLayerCount), "void SetEventFilterLayerCount(int layer_count )");
static as::RegisterGlobalFunction s_EndFilter("gfx", asFUNCTION(EndFilter), "void EndFilter()");
static as::RegisterGlobalFunction s_FilterBrightness("gfx", asFUNCTION(FilterBrightness), "void FilterBrightness(f32 brightness)");
static as::RegisterGlobalFunction s_FilterFillColorForLayer("gfx", asFUNCTION(FilterFillColorForLayer), "void FilterFillColorForLayer(f32 r, f32 g, f32 b, int layer )");
static as::RegisterGlobalFunction s_FilterFillAlphaForLayer("gfx", asFUNCTION(FilterFillAlphaForLayer), "void FilterFillAlphaForLayer(f32 a, int layer )");
static as::RegisterGlobalFunction s_FilterFillColor("gfx", asFUNCTION(FilterFillColor), "void FilterFillColor(f32 r, f32 g, f32 b)");
static as::RegisterGlobalFunction s_FilterFillAlpha("gfx", asFUNCTION(FilterFillAlpha), "void FilterFillAlpha(f32 a)");
static as::RegisterGlobalFunction s_FilterFillBg("gfx", asFUNCTIONPR(FilterFillBg, (const as::string&), void), "void FilterFillBg(const ::string& id)");
static as::RegisterGlobalFunction s_FilterFillBg_2("gfx", asFUNCTIONPR(FilterFillBg, (const as::string&, f32), void), "void FilterFillBg(const ::string& id, f32 a)");
static as::RegisterGlobalFunction s_FilterDynamicPeraMaskFlag("gfx", asFUNCTION(FilterDynamicPeraMaskFlag), "void FilterDynamicPeraMaskFlag(bool flag)");
static as::RegisterGlobalFunction s_EnableDistFog("gfx", asFUNCTION(EnableDistFog), "void EnableDistFog()");
static as::RegisterGlobalFunction s_DisableDistFog("gfx", asFUNCTION(DisableDistFog), "void DisableDistFog()");
static as::RegisterGlobalFunction s_DistFogColor("gfx", asFUNCTION(DistFogColor), "void DistFogColor(f32 r, f32 g, f32 b)");
static as::RegisterGlobalFunction s_DistFogIntensity("gfx", asFUNCTION(DistFogIntensity), "void DistFogIntensity(f32 intensity)");
static as::RegisterGlobalFunction s_DistFogBeginEnd("gfx", asFUNCTION(DistFogBeginEnd), "void DistFogBeginEnd(f32 begin, f32 end)");
static as::RegisterGlobalFunction s_DistFogBlendType("gfx", asFUNCTION(DistFogBlendType), "void DistFogBlendType( int type )");
static as::RegisterGlobalFunction s_EnableDof("gfx", asFUNCTION(EnableDof), "void EnableDof()");
static as::RegisterGlobalFunction s_DisableDof("gfx", asFUNCTION(DisableDof), "void DisableDof()");
static as::RegisterGlobalFunction s_Dof_SetEnableIgnoreTranslucent("gfx", asFUNCTION(Dof_SetEnableIgnoreTranslucent), "void Dof_SetEnableIgnoreTranslucent( bool enable )");
static as::RegisterGlobalFunction s_DofNearBeginEnd("gfx", asFUNCTION(DofNearBeginEnd), "void DofNearBeginEnd( f32 begin, f32 end )");
static as::RegisterGlobalFunction s_DofFarBeginEnd("gfx", asFUNCTION(DofFarBeginEnd), "void DofFarBeginEnd( f32 begin, f32 end )");
static as::RegisterGlobalFunction s_DofBlurSize("gfx", asFUNCTION(DofBlurSize), "void DofBlurSize( f32 size )");
static as::RegisterGlobalFunction s_EnableBloom("gfx", asFUNCTION(EnableBloom), "void EnableBloom()");
static as::RegisterGlobalFunction s_DisableBloom("gfx", asFUNCTION(DisableBloom), "void DisableBloom()");
static as::RegisterGlobalFunction s_SetExEmissionParam("gfx", asFUNCTION(SetExEmissionParam), "void SetExEmissionParam(mobj::Handle handle, float colorBlend, float emission )");
static as::RegisterGlobalFunction s_UpdateStaticObjShadow("gfx", asFUNCTION(UpdateStaticObjShadow), "void UpdateStaticObjShadow()");
static as::RegisterGlobalFunction s_PauseGobjAnime("gfx", asFUNCTION(PauseGobjAnime), "void PauseGobjAnime()");
static as::RegisterGlobalFunction s_ResumeGobjAnime("gfx", asFUNCTION(ResumeGobjAnime), "void ResumeGobjAnime()");
static as::RegisterGlobalFunction s_SetGobjDrawModelEnable("gfx", asFUNCTION(SetGobjDrawModelEnable), "void SetGobjDrawModelEnable(bool enable)");
static as::RegisterGlobalFunction s_SetWaterAlbedoFilterLut("gfx", asFUNCTION(SetWaterAlbedoFilterLut), "void SetWaterAlbedoFilterLut(const string& name)");
static as::RegisterGlobalFunction s_RequestStopBlurFilter("gfx", asFUNCTION(RequestStopBlurFilter), "void RequestStopBlurFilter( int blurLevel, int frame, bool enableFade, float alphaTo )");
static as::RegisterGlobalFunction s_ReleaseStopBlurFilter("gfx", asFUNCTION(ReleaseStopBlurFilter), "void ReleaseStopBlurFilter()");
static as::RegisterGlobalFunction s_SetPlayerSilhouetteVisibility("gfx", asFUNCTION(SetPlayerSilhouetteVisibility), "void SetPlayerSilhouetteVisibility(bool flag)");
static as::RegisterGlobalFunction s_SetEventSilhouetteVisibility("gfx", asFUNCTION(SetEventSilhouetteVisibility), "void SetEventSilhouetteVisibility(bool flag)");
static as::RegisterGlobalFunction s_SetEventSilhouette2Visibility("gfx", asFUNCTION(SetEventSilhouette2Visibility), "void SetEventSilhouette2Visibility(bool flag)");
static as::RegisterGlobalFunction s_ChangePlayerSilhouetteThreshold("gfx", asFUNCTION(ChangePlayerSilhouetteThreshold), "void ChangePlayerSilhouetteThreshold(float threshold)");
static as::RegisterGlobalFunction s_SetSilhouetteResolverVisibility("gfx", asFUNCTION(SetSilhouetteResolverVisibility), "void SetSilhouetteResolverVisibility(bool flag)");
static as::RegisterGlobalFunction s_FixPlayerSilhouette("gfx", asFUNCTION(FixPlayerSilhouette), "void FixPlayerSilhouette(bool flag)");
static as::RegisterGlobalFunction s_SetOceanFogVisible("gfx", asFUNCTION(SetOceanFogVisible), "void SetOceanFogVisible(bool flag)");
static as::RegisterGlobalFunction s_SetOceanFogMode("gfx", asFUNCTION(SetOceanFogMode), "void SetOceanFogMode(int mode)");
static as::RegisterGlobalFunction s_SetOceanFogAlpha("gfx", asFUNCTION(SetOceanFogAlpha), "void SetOceanFogAlpha(f32 alpha)");
static as::RegisterGlobalFunction s_SetOceanFogHeightAlpha("gfx", asFUNCTION(SetOceanFogHeightAlpha), "void SetOceanFogHeightAlpha(f32 alpha)");
static as::RegisterGlobalFunction s_SetLitNeonZDist("gfx", asFUNCTION(SetLitNeonZDist), "void SetLitNeonZDist(f32 distance)");
static as::RegisterGlobalFunction s_SetLitNeonZWidth("gfx", asFUNCTION(SetLitNeonZWidth), "void SetLitNeonZWidth(f32 width)");
static as::RegisterGlobalFunction s_EnableDistortionFilter("gfx", asFUNCTION(EnableDistortionFilter), "void EnableDistortionFilter()");
static as::RegisterGlobalFunction s_DisableDistortionFilter("gfx", asFUNCTION(DisableDistortionFilter), "void DisableDistortionFilter()");
static as::RegisterGlobalFunction s_SetDistortionAmplitude("gfx", asFUNCTION(SetDistortionAmplitude), "void SetDistortionAmplitude(f32 amplitude)");
static as::RegisterGlobalFunction s_SetDistortionIntesity("gfx", asFUNCTION(SetDistortionIntesity), "void SetDistortionIntesity(f32 intensity)");
static as::RegisterGlobalFunction s_SetHorizontalDistortionCycleUV("gfx", asFUNCTION(SetHorizontalDistortionCycleUV), "void SetHorizontalDistortionCycleUV(f32 u, f32 v)");
static as::RegisterGlobalFunction s_SetDistortionSpeed("gfx", asFUNCTION(SetDistortionSpeed), "void SetDistortionSpeed(f32 speed)");
static as::RegisterGlobalFunction s_EnableEventRadialBlurFilter("gfx", asFUNCTION(EnableEventRadialBlurFilter), "void EnableEventRadialBlurFilter()");
static as::RegisterGlobalFunction s_DisableEventRadialBlurFilter("gfx", asFUNCTION(DisableEventRadialBlurFilter), "void DisableEventRadialBlurFilter()");
static as::RegisterGlobalFunction s_SetEventRadialBlurFilterRadius("gfx", asFUNCTION(SetEventRadialBlurFilterRadius), "void SetEventRadialBlurFilterRadius(f32 radius)");
static as::RegisterGlobalFunction s_SetEventRadialBlurFilterAlpha("gfx", asFUNCTION(SetEventRadialBlurFilterAlpha), "void SetEventRadialBlurFilterAlpha(f32 alpha )");
static as::RegisterGlobalFunction s_SetEventRadialBlurFilterSampling("gfx", asFUNCTION(SetEventRadialBlurFilterSampling), "void SetEventRadialBlurFilterSampling(int sampling)");
static as::RegisterGlobalFunction s_SetEventRadialBlurFilterCenter("gfx", asFUNCTION(SetEventRadialBlurFilterCenter), "void SetEventRadialBlurFilterCenter(f32 x, f32 y)");
static as::RegisterGlobalFunction s_ChangeSunShadowPreset("gfx", asFUNCTION(ChangeSunShadowPreset), "void ChangeSunShadowPreset(const ::string& presetName)");
static as::RegisterGlobalFunction s_StartupMonitorScene("gfx", asFUNCTION(StartupMonitorScene), "void StartupMonitorScene()");
static as::RegisterGlobalFunction s_BeginVirtualScene("gfx", asFUNCTION(BeginVirtualScene), "void BeginVirtualScene()");
static as::RegisterGlobalFunction s_VirtualScene_ClearAlphaZero("gfx", asFUNCTION(VirtualScene_ClearAlphaZero), "void VirtualScene_ClearAlphaZero( bool enable )");
static as::RegisterGlobalFunction s_SetVirtualSceneMonitorCount("gfx", asFUNCTION(SetVirtualSceneMonitorCount), "void SetVirtualSceneMonitorCount( int monitorCount )");
static as::RegisterGlobalFunction s_EndVirtualScene("gfx", asFUNCTION(EndVirtualScene), "void EndVirtualScene()");
static as::RegisterGlobalFunction s_SetVirtualSceneResolutionType("gfx", asFUNCTION(SetVirtualSceneResolutionType), "void SetVirtualSceneResolutionType(int resolutionType )");
static as::RegisterGlobalFunction s_SetVirtualSceneCamera("gfx", asFUNCTION(SetVirtualSceneCamera), "void SetVirtualSceneCamera(const math::Vec3& camera_pos, float aspect=-1.0)");
static as::RegisterGlobalFunction s_VirtualScene_EnableEditMode("gfx", asFUNCTION(VirtualScene_EnableEditMode), "void VirtualScene_EnableEditMode(bool enableEditMode )");
static as::RegisterGlobalFunction s_SetVirtualSceneCameraOrtho("gfx", asFUNCTION(SetVirtualSceneCameraOrtho), "void SetVirtualSceneCameraOrtho()");
static as::RegisterGlobalFunction s_SetSSAOVisible("gfx", asFUNCTION(SetSSAOVisible), "void SetSSAOVisible(bool visible)");
static as::RegisterGlobalFunction s_SetSSAOAlpha("gfx", asFUNCTION(SetSSAOAlpha), "void SetSSAOAlpha(f32 alpha)");
static as::RegisterGlobalFunction s_SetSSAOFlagOnlyChara("gfx", asFUNCTION(SetSSAOFlagOnlyChara), "void SetSSAOFlagOnlyChara(bool flag)");
static as::RegisterGlobalFunction s_SetSSAOApplyOnlyAR("gfx", asFUNCTION(SetSSAOApplyOnlyAR), "void SetSSAOApplyOnlyAR(bool apply_only_ar)");
static as::RegisterGlobalFunction s_StopFieldTimeForCaptureScene("gfx", asFUNCTION(StopFieldTimeForCaptureScene), "void StopFieldTimeForCaptureScene()");
static as::RegisterGlobalFunction s_StartFieldTimeForCaptureScene("gfx", asFUNCTION(StartFieldTimeForCaptureScene), "void StartFieldTimeForCaptureScene()");
static as::RegisterGlobalFunction s_SetCaptureImageIndex("gfx", asFUNCTION(SetCaptureImageIndex), "void SetCaptureImageIndex( int index )");
static as::RegisterGlobalFunction s_ClearCaptureImage("gfx", asFUNCTION(ClearCaptureImage), "void ClearCaptureImage()");
static as::RegisterGlobalFunction s_PushCaptureImage("gfx", asFUNCTION(PushCaptureImage), "void PushCaptureImage()");
static as::RegisterGlobalFunction s_SetCaptureExtMaskType("gfx", asFUNCTION(SetCaptureExtMaskType), "void SetCaptureExtMaskType(int ext_mask_type )");
static as::RegisterGlobalFunction s_SetCaptureCreateMaskType("gfx", asFUNCTION(SetCaptureCreateMaskType), "void SetCaptureCreateMaskType(int create_mask_type)");
static as::RegisterGlobalFunction s_CaptureSetViewport("gfx", asFUNCTION(CaptureSetViewport), "void CaptureSetViewport( float x, float y, float width, float height )");
static as::RegisterGlobalFunction s_GetCurrentCaptureRange("gfx", asFUNCTION(GetCurrentCaptureRange), "math::Vec4 GetCurrentCaptureRange()");
static as::RegisterGlobalFunction s_CaptureScene("gfx", asFUNCTION(CaptureScene), "void CaptureScene(int copy_type)");
static as::RegisterGlobalFunction s_CaptureSceneOnlyMask("gfx", asFUNCTION(CaptureSceneOnlyMask), "void CaptureSceneOnlyMask()");
static as::RegisterGlobalFunction s_CaptureSceneExcludeMask("gfx", asFUNCTION(CaptureSceneExcludeMask), "void CaptureSceneExcludeMask()");
static as::RegisterGlobalFunction s_CaptureSceneAll("gfx", asFUNCTION(CaptureSceneAll), "void CaptureSceneAll()");
static as::RegisterGlobalFunction s_CaptureSceneUI("gfx", asFUNCTION(CaptureSceneUI), "void CaptureSceneUI()");
static as::RegisterGlobalFunction s_CaptureScene_AfterOffscreen("gfx", asFUNCTION(CaptureScene_AfterOffscreen), "void CaptureScene_AfterOffscreen()");
static as::RegisterGlobalFunction s_CaptureSet("gfx", asFUNCTIONPR(CaptureSet, (const as::string&), void), "void CaptureSet(const ::string& model_name)");
static as::RegisterGlobalFunction s_CaptureSet_Fld3D("gfx", asFUNCTIONPR(CaptureSet_Fld3D, (const as::string&), void), "void CaptureSet_Fld3D(const ::string& model_name)");
static as::RegisterGlobalFunction s_CaptureSet_Btl3D("gfx", asFUNCTIONPR(CaptureSet_Btl3D, (const as::string&), void), "void CaptureSet_Btl3D(const ::string& model_name)");
static as::RegisterGlobalFunction s_CaptureSet_Fld3D_2("gfx", asFUNCTIONPR(CaptureSet_Fld3D, (const as::string&, const as::string&), void), "void CaptureSet_Fld3D(const ::string& model_name, const ::string& material_name )");
static as::RegisterGlobalFunction s_CaptureSet_Btl3D_2("gfx", asFUNCTIONPR(CaptureSet_Btl3D, (const as::string&, const as::string&), void), "void CaptureSet_Btl3D(const ::string& model_name, const ::string& material_name )");
static as::RegisterGlobalFunction s_CaptureSet_2("gfx", asFUNCTIONPR(CaptureSet, (const as::string&, bool), void), "void CaptureSet(const ::string& model_name, bool use_stack_tex)");
static as::RegisterGlobalFunction s_CaptureSet_3("gfx", asFUNCTIONPR(CaptureSet, (const as::string&, const as::string&, bool), void), "void CaptureSet(const ::string& model_name, const ::string& material_name, bool use_stack_tex)");
static as::RegisterGlobalFunction s_Offscreen_BeginBlendCaptureImage("gfx", asFUNCTION(Offscreen_BeginBlendCaptureImage), "void Offscreen_BeginBlendCaptureImage()");
static as::RegisterGlobalFunction s_Offscreen_EndBlendCaptureImage("gfx", asFUNCTION(Offscreen_EndBlendCaptureImage), "void Offscreen_EndBlendCaptureImage()");
static as::RegisterGlobalFunction s_Offscreen_SetBlendCaptureImageAlpha("gfx", asFUNCTION(Offscreen_SetBlendCaptureImageAlpha), "void Offscreen_SetBlendCaptureImageAlpha(float alpha)");
static as::RegisterGlobalFunction s_Offscreen_SetTutorialEventFlag("gfx", asFUNCTION(Offscreen_SetTutorialEventFlag), "void Offscreen_SetTutorialEventFlag(bool tutorialEvetFlag )");
static as::RegisterGlobalFunction s_Offscreen_SetBlendLightingRate("gfx", asFUNCTION(Offscreen_SetBlendLightingRate), "void Offscreen_SetBlendLightingRate(float blendRate )");
static as::RegisterGlobalFunction s_OffscreenShadow_EnableOverwriteParams("gfx", asFUNCTION(OffscreenShadow_EnableOverwriteParams), "void OffscreenShadow_EnableOverwriteParams()");
static as::RegisterGlobalFunction s_OffscreenShadow_DisableOverwriteParams("gfx", asFUNCTION(OffscreenShadow_DisableOverwriteParams), "void OffscreenShadow_DisableOverwriteParams()");
static as::RegisterGlobalFunction s_OffscreenShadow_TightClipFar("gfx", asFUNCTION(OffscreenShadow_TightClipFar), "void OffscreenShadow_TightClipFar( bool enable )");
static as::RegisterGlobalFunction s_OffscreenShadow_SetEnabled("gfx", asFUNCTION(OffscreenShadow_SetEnabled), "void OffscreenShadow_SetEnabled(bool enable)");
static as::RegisterGlobalFunction s_Offscreen_EnableOverwriteParams("gfx", asFUNCTION(Offscreen_EnableOverwriteParams), "void Offscreen_EnableOverwriteParams()");
static as::RegisterGlobalFunction s_Offscreen_DisableOverwriteParams("gfx", asFUNCTION(Offscreen_DisableOverwriteParams), "void Offscreen_DisableOverwriteParams()");
static as::RegisterGlobalFunction s_Offscreen_SetCameraParam("gfx", asFUNCTION(Offscreen_SetCameraParam), "void Offscreen_SetCameraParam(float near, float far)");
static as::RegisterGlobalFunction s_OffscreenShadow_SetReverseLightDir("gfx", asFUNCTION(OffscreenShadow_SetReverseLightDir), "void OffscreenShadow_SetReverseLightDir( bool enable )");
static as::RegisterGlobalFunction s_HouseDoorFilterBegin_Map("gfx", asFUNCTION(HouseDoorFilterBegin_Map), "void HouseDoorFilterBegin_Map(math::Vec3 clear_color )");
static as::RegisterGlobalFunction s_HouseDoorFilterBegin("gfx", asFUNCTION(HouseDoorFilterBegin), "void HouseDoorFilterBegin(const math::Vec3& clear_color, mobj::Handle handle )");
static as::RegisterGlobalFunction s_HouseDoorFilterSetMask("gfx", asFUNCTION(HouseDoorFilterSetMask), "void HouseDoorFilterSetMask(int stencilMaskMode )");
static as::RegisterGlobalFunction s_HouseDoorFilterFadeStart("gfx", asFUNCTION(HouseDoorFilterFadeStart), "void HouseDoorFilterFadeStart(float fadetime_sec, float begin_alpha, float end_alpha)");
static as::RegisterGlobalFunction s_HouseDoorFilterSetExtAlphaFade("gfx", asFUNCTION(HouseDoorFilterSetExtAlphaFade), "void HouseDoorFilterSetExtAlphaFade( float expornent )");
static as::RegisterGlobalFunction s_HouseDoorFilterFadeEnd("gfx", asFUNCTION(HouseDoorFilterFadeEnd), "void HouseDoorFilterFadeEnd()");
static as::RegisterGlobalFunction s_HouseDoorFilterBakeFadeStart("gfx", asFUNCTION(HouseDoorFilterBakeFadeStart), "void HouseDoorFilterBakeFadeStart(float fadetime_sec, float begin_alpha, float end_alpha)");
static as::RegisterGlobalFunction s_HouseDoorFilterShowMapAll("gfx", asFUNCTION(HouseDoorFilterShowMapAll), "void HouseDoorFilterShowMapAll()");
static as::RegisterGlobalFunction s_HouseDoorFilterShowMapShape("gfx", asFUNCTION(HouseDoorFilterShowMapShape), "void HouseDoorFilterShowMapShape(const ::string& node_name)");
static as::RegisterGlobalFunction s_HouseDoorFilterHideMapShape_NotCaptureMask("gfx", asFUNCTION(HouseDoorFilterHideMapShape_NotCaptureMask), "void HouseDoorFilterHideMapShape_NotCaptureMask()");
static as::RegisterGlobalFunction s_HouseDoorFilterEnd("gfx", asFUNCTION(HouseDoorFilterEnd), "void HouseDoorFilterEnd()");
static as::RegisterGlobalFunction s_SetStartDrawPriotiryToFilter("gfx", asFUNCTION(SetStartDrawPriotiryToFilter), "void SetStartDrawPriotiryToFilter()");
static as::RegisterGlobalFunction s_SetStartDrawPriotiryToHudUi("gfx", asFUNCTION(SetStartDrawPriotiryToHudUi), "void SetStartDrawPriotiryToHudUi()");
static as::RegisterGlobalFunction s_SetRenderObjVisible("gfx", asFUNCTION(SetRenderObjVisible), "void SetRenderObjVisible(const ::string& name, bool visible)");
static as::RegisterGlobalFunction s_EnableEventMonitorFilter("gfx", asFUNCTION(EnableEventMonitorFilter), "void EnableEventMonitorFilter()");
static as::RegisterGlobalFunction s_DisableEventMonitorFilter("gfx", asFUNCTION(DisableEventMonitorFilter), "void DisableEventMonitorFilter()");
static as::RegisterGlobalFunction s_SetEventMonitorFilterHdrPass("gfx", asFUNCTION(SetEventMonitorFilterHdrPass), "void SetEventMonitorFilterHdrPass(bool enable)");
static as::RegisterGlobalFunction s_SetEventMonitorCromaticAberration("gfx", asFUNCTION(SetEventMonitorCromaticAberration), "void SetEventMonitorCromaticAberration(bool enable, float ur, float vr, float ub, float vb)");
static as::RegisterGlobalFunction s_SetEventMonitorSaturation("gfx", asFUNCTION(SetEventMonitorSaturation), "void SetEventMonitorSaturation(bool enable, float scale)");
static as::RegisterGlobalFunction s_SetEventMonitorValue("gfx", asFUNCTION(SetEventMonitorValue), "void SetEventMonitorValue(bool enable, float scale)");
static as::RegisterGlobalFunction s_SetEventMonitorMotionBlur("gfx", asFUNCTION(SetEventMonitorMotionBlur), "void SetEventMonitorMotionBlur(bool enable, float alpha)");
static as::RegisterGlobalFunction s_SetEventMonitorScanline("gfx", asFUNCTION(SetEventMonitorScanline), "void SetEventMonitorScanline(bool enable, float alpha)");
static as::RegisterGlobalFunction s_SetEventMonitorNoise("gfx", asFUNCTION(SetEventMonitorNoise), "void SetEventMonitorNoise(bool enable, float alpha)");
static as::RegisterGlobalFunction s_SetEventMonitorColorbar("gfx", asFUNCTION(SetEventMonitorColorbar), "void SetEventMonitorColorbar(bool enable, float alpha)");
static as::RegisterGlobalFunction s_SetEventMonitorScroll("gfx", asFUNCTION(SetEventMonitorScroll), "void SetEventMonitorScroll(bool enable, float speed, float threshold, float time)");
static as::RegisterGlobalFunction s_ResetEventMonitorScrollTime("gfx", asFUNCTION(ResetEventMonitorScrollTime), "void ResetEventMonitorScrollTime()");
static as::RegisterGlobalFunction s_SetEventMonitorCurve("gfx", asFUNCTION(SetEventMonitorCurve), "void SetEventMonitorCurve(bool enable, float rate)");
static as::RegisterGlobalFunction s_SetSharpFilterExMode("gfx", asFUNCTION(SetSharpFilterExMode), "void SetSharpFilterExMode(bool enable)");
static as::RegisterGlobalFunction s_envBlurOn("gfx", asFUNCTION(envBlurOn), "void envBlurOn(int msec)");
static as::RegisterGlobalFunction s_envBlurOnceOn("gfx", asFUNCTION(envBlurOnceOn), "void envBlurOnceOn(int msec)");
static as::RegisterGlobalFunction s_envBlurStop("gfx", asFUNCTION(envBlurStop), "void envBlurStop()");
static as::RegisterGlobalFunction s_SetSepiaColorFilter("gfx", asFUNCTION(SetSepiaColorFilter), "void SetSepiaColorFilter(float alpha)");
static as::RegisterGlobalFunction s_ChangeCharaParams("gfx", asFUNCTION(ChangeCharaParams), "void ChangeCharaParams(const ::string& id)");
static as::RegisterGlobalFunction s_GetCurrentCharaParamsId("gfx", asFUNCTION(GetCurrentCharaParamsId), "::string GetCurrentCharaParamsId()");
static as::RegisterGlobalFunction s_ChangeItemParams("gfx", asFUNCTION(ChangeItemParams), "void ChangeItemParams(const ::string& id)");
static as::RegisterGlobalFunction s_GetCurrentItemParamsId("gfx", asFUNCTION(GetCurrentItemParamsId), "::string GetCurrentItemParamsId()");
static as::RegisterGlobalFunction s_ChangeEffectParams("gfx", asFUNCTION(ChangeEffectParams), "void ChangeEffectParams(const ::string& id)");
static as::RegisterGlobalFunction s_GetCurrentEffectParamsId("gfx", asFUNCTION(GetCurrentEffectParamsId), "::string GetCurrentEffectParamsId()");
static as::RegisterGlobalFunction s_TryChangeOtherParams("gfx", asFUNCTION(TryChangeOtherParams), "void TryChangeOtherParams(const ::string& id)");
static as::RegisterGlobalFunction s_SetApplyRateToDecalWithTag_Shadow("gfx", asFUNCTION(SetApplyRateToDecalWithTag_Shadow), "void SetApplyRateToDecalWithTag_Shadow(const string& tag, f32 apply_rate)");
static as::RegisterGlobalFunction s_SetApplyRateToDecalWithTag_Occlusion("gfx", asFUNCTION(SetApplyRateToDecalWithTag_Occlusion), "void SetApplyRateToDecalWithTag_Occlusion(const string& tag, f32 apply_rate)");
static as::RegisterGlobalFunction s_SetApplyRateToDecalWithTag_Light("gfx", asFUNCTION(SetApplyRateToDecalWithTag_Light), "void SetApplyRateToDecalWithTag_Light(const string& tag, f32 apply_rate)");
static as::RegisterGlobalFunction s_SetCascadeAutoSplitNear_DynamicObjShadow("gfx", asFUNCTION(SetCascadeAutoSplitNear_DynamicObjShadow), "void SetCascadeAutoSplitNear_DynamicObjShadow(float autoSplitNear)");
static as::RegisterGlobalFunction s_SetCascadeAutoSplitFar_DynamicObjShadow("gfx", asFUNCTION(SetCascadeAutoSplitFar_DynamicObjShadow), "void SetCascadeAutoSplitFar_DynamicObjShadow(float autoSplitFar)");
static as::RegisterGlobalFunction s_SetAutoSplitCascade_DynamicObjShadow("gfx", asFUNCTION(SetAutoSplitCascade_DynamicObjShadow), "void SetAutoSplitCascade_DynamicObjShadow(bool enable)");
static as::RegisterGlobalFunction s_SetCascadeSplitNearMiddle_DynamicObjShadow("gfx", asFUNCTION(SetCascadeSplitNearMiddle_DynamicObjShadow), "void SetCascadeSplitNearMiddle_DynamicObjShadow(float splitNearMiddle)");
static as::RegisterGlobalFunction s_SetCascadeSplitMiddleFar_DynamicObjShadow("gfx", asFUNCTION(SetCascadeSplitMiddleFar_DynamicObjShadow), "void SetCascadeSplitMiddleFar_DynamicObjShadow(float splitMiddleFar)");
static as::RegisterGlobalFunction s_SetCascadeSplitFarFadeOut_DynamicObjShadow("gfx", asFUNCTION(SetCascadeSplitFarFadeOut_DynamicObjShadow), "void SetCascadeSplitFarFadeOut_DynamicObjShadow(float splitFarFadeOut)");
static as::RegisterGlobalFunction s_SetBlurIntensity_DynamicObjShadow("gfx", asFUNCTION(SetBlurIntensity_DynamicObjShadow), "void SetBlurIntensity_DynamicObjShadow(float blurIntenisty)");
static as::RegisterGlobalFunction s_SetBlurBias_DynamicObjShadow("gfx", asFUNCTION(SetBlurBias_DynamicObjShadow), "void SetBlurBias_DynamicObjShadow(float blurBias)");
static as::RegisterGlobalFunction s_SetVolumeExtrudeDist_DynamicObjShadow("gfx", asFUNCTION(SetVolumeExtrudeDist_DynamicObjShadow), "void SetVolumeExtrudeDist_DynamicObjShadow(float volumeExtrudeDist)");
static as::RegisterGlobalFunction s_SetCustomLightDir_DynamicObjShadow("gfx", asFUNCTION(SetCustomLightDir_DynamicObjShadow), "void SetCustomLightDir_DynamicObjShadow(float azimuth, float altitude)");
static as::RegisterGlobalFunction s_SetEnablePostDraw_ForwardDefault("gfx", asFUNCTION(SetEnablePostDraw_ForwardDefault), "void SetEnablePostDraw_ForwardDefault()");
static as::RegisterGlobalFunction s_SetDisablePostDraw_ForwardDefault("gfx", asFUNCTION(SetDisablePostDraw_ForwardDefault), "void SetDisablePostDraw_ForwardDefault()");
static as::RegisterGlobalFunction s_SetHighQualityPeraShadowForNPC("gfx", asFUNCTION(SetHighQualityPeraShadowForNPC), "void SetHighQualityPeraShadowForNPC(bool useHighQuality)");
static as::RegisterGlobalFunction s_SetPeraShadowDarkness("gfx", asFUNCTION(SetPeraShadowDarkness), "void SetPeraShadowDarkness( int channel, int pera_shadow_darkness)");
static as::RegisterGlobalFunction s_GetPeraShadowDarkness("gfx", asFUNCTION(GetPeraShadowDarkness), "int GetPeraShadowDarkness(int channel)");
static as::RegisterGlobalFunction s_SetSunShadowToOcclusionIntensity("gfx", asFUNCTION(SetSunShadowToOcclusionIntensity), "void SetSunShadowToOcclusionIntensity(int channel, float intensity)");
static as::RegisterGlobalFunction s_CopyPeraShadowParams("gfx", asFUNCTION(CopyPeraShadowParams), "void CopyPeraShadowParams(int dst_channel, int src_channel )");
static as::RegisterGlobalFunction s_SetEnablePeraShadowDir("gfx", asFUNCTION(SetEnablePeraShadowDir), "void SetEnablePeraShadowDir(int channel, bool enable )");
static as::RegisterGlobalFunction s_SetPeraShadowDir("gfx", asFUNCTION(SetPeraShadowDir), "void SetPeraShadowDir(int channel, float azimuth, float altitude )");
static as::RegisterGlobalFunction s_SetSunShadowDarkness("gfx", asFUNCTION(SetSunShadowDarkness), "void SetSunShadowDarkness(int sun_shadow_darkness)");
static as::RegisterGlobalFunction s_GetSunShadowDarkness("gfx", asFUNCTION(GetSunShadowDarkness), "int GetSunShadowDarkness()");
static as::RegisterGlobalFunction s_SetSunShadowToOcclusion("gfx", asFUNCTION(SetSunShadowToOcclusion), "void SetSunShadowToOcclusion(int sun_shadow_to_occlusion)");
static as::RegisterGlobalFunction s_GetSunShadowToOcclusion("gfx", asFUNCTION(GetSunShadowToOcclusion), "int GetSunShadowToOcclusion()");
static as::RegisterGlobalFunction s_SetPeraCharaDirectSpecularScale("gfx", asFUNCTION(SetPeraCharaDirectSpecularScale), "void SetPeraCharaDirectSpecularScale(float pera_chara_direct_specular_scale )");
static as::RegisterGlobalFunction s_GetPeraCharaDirectSpecularScale("gfx", asFUNCTION(GetPeraCharaDirectSpecularScale), "float GetPeraCharaDirectSpecularScale()");
static as::RegisterGlobalFunction s_EnableGlowFilter("gfx", asFUNCTION(EnableGlowFilter), "void EnableGlowFilter()");
static as::RegisterGlobalFunction s_SetPowerGlowFilter("gfx", asFUNCTION(SetPowerGlowFilter), "void SetPowerGlowFilter( float power )");
static as::RegisterGlobalFunction s_SetBlendFactorGlowFilter("gfx", asFUNCTION(SetBlendFactorGlowFilter), "void SetBlendFactorGlowFilter( float blendfactor )");
static as::RegisterGlobalFunction s_DisableGlowFilter("gfx", asFUNCTION(DisableGlowFilter), "void DisableGlowFilter()");
static as::RegisterGlobalFunction s_SetEnableDarkFlame("gfx", asFUNCTION(SetEnableDarkFlame), "void SetEnableDarkFlame(bool enable)");
static as::RegisterGlobalFunction s_StartDarknessFilter("gfx", asFUNCTION(StartDarknessFilter), "void StartDarknessFilter()");
static as::RegisterGlobalFunction s_SetFillMode_DarknssFilter("gfx", asFUNCTION(SetFillMode_DarknssFilter), "void SetFillMode_DarknssFilter(bool enable)");
static as::RegisterGlobalFunction s_SetLightnessPosition_DarknssFilter("gfx", asFUNCTION(SetLightnessPosition_DarknssFilter), "void SetLightnessPosition_DarknssFilter(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetLightnessRadius_DarknssFilter("gfx", asFUNCTION(SetLightnessRadius_DarknssFilter), "void SetLightnessRadius_DarknssFilter(float radius)");
static as::RegisterGlobalFunction s_SetLightnessIntensity_DarknssFilter("gfx", asFUNCTION(SetLightnessIntensity_DarknssFilter), "void SetLightnessIntensity_DarknssFilter(float light_intensity)");
static as::RegisterGlobalFunction s_EnableBlendEX_OverWriteColor("gfx", asFUNCTION(EnableBlendEX_OverWriteColor), "void EnableBlendEX_OverWriteColor()");
static as::RegisterGlobalFunction s_DisableBlendEX_OverWriteColor("gfx", asFUNCTION(DisableBlendEX_OverWriteColor), "void DisableBlendEX_OverWriteColor()");
static as::RegisterGlobalFunction s_SetPosition_OverWriteColor("gfx", asFUNCTION(SetPosition_OverWriteColor), "void SetPosition_OverWriteColor( const math::Vec3& pos )");
static as::RegisterGlobalFunction s_GetPosition_OverWriteColor("gfx", asFUNCTION(GetPosition_OverWriteColor), "math::Vec3 GetPosition_OverWriteColor()");
static as::RegisterGlobalFunction s_SetDirection_OverWriteColor("gfx", asFUNCTION(SetDirection_OverWriteColor), "void SetDirection_OverWriteColor( float azimuth, float altitude )");
static as::RegisterGlobalFunction s_SetBlendParams_OverWriteColor("gfx", asFUNCTION(SetBlendParams_OverWriteColor), "void SetBlendParams_OverWriteColor(float blend_width, float blend_power )");
static as::RegisterGlobalFunction s_SetBlendWave_OverWriteColor("gfx", asFUNCTION(SetBlendWave_OverWriteColor), "void SetBlendWave_OverWriteColor(float frequency, float amplitude, float speed)");
static as::RegisterGlobalFunction s_SetPositionOffset_OverWriteColor("gfx", asFUNCTION(SetPositionOffset_OverWriteColor), "void SetPositionOffset_OverWriteColor(float position_offset)");
static as::RegisterGlobalFunction s_SetEnableBlendTexture_OverWriteColor("gfx", asFUNCTION(SetEnableBlendTexture_OverWriteColor), "void SetEnableBlendTexture_OverWriteColor(bool enable)");
static as::RegisterGlobalFunction s_SetEnableAxisZBlend_OverWriteColor("gfx", asFUNCTION(SetEnableAxisZBlend_OverWriteColor), "void SetEnableAxisZBlend_OverWriteColor(bool enable)");
static as::RegisterGlobalFunction s_SetSeedOffset_OverWriteColor("gfx", asFUNCTION(SetSeedOffset_OverWriteColor), "void SetSeedOffset_OverWriteColor(const math::Vec3& seed_offset)");
static as::RegisterGlobalFunction s_SetFillMode_OverWriteColor("gfx", asFUNCTION(SetFillMode_OverWriteColor), "void SetFillMode_OverWriteColor(bool enable)");
static as::RegisterGlobalFunction s_SaveLoad_DarkFrameTestParam("gfx", asFUNCTION(SaveLoad_DarkFrameTestParam), "bool SaveLoad_DarkFrameTestParam(bool is_save, const math::Vec4& param1, const math::Vec4& param2,const math::Vec4& param3, const math::Vec4& param4,const math::Vec4& param5 )");
static as::RegisterGlobalFunction s_SetSpecialDarkFrame("gfx", asFUNCTION(SetSpecialDarkFrame), "void SetSpecialDarkFrame( const math::Vec3& color, float alpha )");
static as::RegisterGlobalFunction s_AddDarkFrameData("gfx", asFUNCTION(AddDarkFrameData), "int AddDarkFrameData( const math::Vec3& pos, float init_radius )");
static as::RegisterGlobalFunction s_EditSpecialDarkFrame_Radius("gfx", asFUNCTION(EditSpecialDarkFrame_Radius), "void EditSpecialDarkFrame_Radius(int index, float radius )");
