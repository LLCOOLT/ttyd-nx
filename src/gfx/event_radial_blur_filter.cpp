// gfx::EventRadialBlurFilter.

#include "gfx/event_filters.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"

namespace gfx {

static_assert(offsetof(EventRadialBlurFilter, m_Sampler) == 0x648, "");
static_assert(offsetof(EventRadialBlurFilter, m_UniformBuffer) == 0x6f0, "");
static_assert(offsetof(EventRadialBlurFilter, m_CenterX) == 0x790, "");

// 0x710094974c
EventRadialBlurFilter::~EventRadialBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

// 0x7100949da4
bool EventRadialBlurFilter::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        resetParams();
        setHiddenByParams(true);
    }
    return event == 1;
}

// 0x7100949de8
void EventRadialBlurFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        setHiddenByParams(true);
    }
}
// 0x71009498ac
void EventRadialBlurFilter::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_UniformBuffer.map<Params>();
    params->m_CenterX = m_CenterX;
    params->m_CenterY = m_CenterY;
    params->m_Radius = m_Radius;
    params->m_Alpha = m_Alpha;
    params->m_Sampling = m_Sampling;
    m_UniformBuffer.unmap();
}

// 0x71009493dc
EventRadialBlurFilter::EventRadialBlurFilter(Manager& manager) : ScreenSpaceObj(manager, {}) {
    // TODO: 0x71009493dc: the shaders ("filter"/"event_radialblur", "filter"/"copy"), the
    // sampler and its descriptor slot, the blend state, the uniform buffer (sizeof(Params)) and
    // m_Target = the manager's "full_r11g11b10" color buffer; then resetParams().
    resetParams();
}

// 0x7100949964
void EventRadialBlurFilter::draw(CommandBuffer& buffer) {
    // TODO: 0x7100949964: binds m_Target's texture with m_Sampler, draws a full-screen quad with
    // m_Shader and the constants, then copies the result back with m_CopyShader and m_Blend.
}

}  // namespace gfx
