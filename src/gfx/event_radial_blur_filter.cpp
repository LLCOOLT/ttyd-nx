// gfx::EventRadialBlurFilter.

#include "gfx/event_filters.h"
#include "gfx/manager.h"

namespace gfx {

static_assert(offsetof(EventRadialBlurFilter, m_Sampler) == 0x648, "");
static_assert(offsetof(EventRadialBlurFilter, m_UniformBuffer) == 0x6f0, "");
static_assert(offsetof(EventRadialBlurFilter, m_CenterX) == 0x790, "");

EventRadialBlurFilter::~EventRadialBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

}  // namespace gfx
