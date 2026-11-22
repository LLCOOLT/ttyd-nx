// wld::GfxObj, the world's graphics (see include/wld/gfx_obj.h). Only the helpers that the gfx
// natives inline are decompiled so far.

#include "wld/gfx_obj.h"

#include "gfx/manager.h"

namespace wld {

GfxObj::~GfxObj() {}

void GfxObj::changeRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
    m_RenderParamsIds[m_SceneIndex] = id;
}

void GfxObj::beginOtherRenderParams(const char* id, bool inheritProbe) {
    gfx::g_Manager->m_Renderer->clearOtherRenderParams();
    gfx::g_Manager->m_Renderer->loadRenderParams(id, true, inheritProbe);
}

// Runs `func` on `obj` if there is one.
template <class T>
static void Apply(T* obj, const std::function<void(T&)>& func) {
    if (obj != nullptr) {
        func(*obj);
    }
}

void GfxObj::applyEventFog(const std::function<void(gfx::EventFog&)>& func) {
    Apply(m_EventFog, func);
}

void GfxObj::applyEventDof(const std::function<void(gfx::post::EventDof&)>& func) {
    Apply(m_EventDof, func);
}

void GfxObj::applyBloom(const std::function<void(gfx::post::Bloom&)>& func) {
    Apply(m_Bloom, func);
}

void GfxObj::applyDistortionFilter(const std::function<void(gfx::EventDistortionFilter&)>& func) {
    Apply(m_DistortionFilter, func);
}

void GfxObj::applyRadialBlurFilter(const std::function<void(gfx::EventRadialBlurFilter&)>& func) {
    Apply(m_RadialBlurFilter, func);
}

void GfxObj::applyMonitorFilter(const std::function<void(gfx::EventMonitorFilter&)>& func) {
    Apply(m_MonitorFilter, func);
}

void GfxObj::applyGlowFilter(const std::function<void(gfx::GlowFilter&)>& func) {
    Apply(m_GlowFilter, func);
}

}  // namespace wld
