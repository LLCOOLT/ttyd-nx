// gfx::EventFeedbackBlurFilter.

#include "gfx/manager.h"
#include "gfx/script_targets.h"

namespace gfx {

static_assert(offsetof(EventFeedbackBlurFilter, m_Sampler) == 0x638, "");
static_assert(offsetof(EventFeedbackBlurFilter, m_UniformBuffer) == 0x6b8, "");
static_assert(offsetof(EventFeedbackBlurFilter, m_Msec) == 0x758, "");

EventFeedbackBlurFilter::~EventFeedbackBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

}  // namespace gfx
