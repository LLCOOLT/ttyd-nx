// gfx::ReflectionCoatingComponent.

#include "gfx/reflection_coating_component.h"

namespace gfx {

ReflectionCoatingComponent::ReflectionCoatingComponent() {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
}

ReflectionCoatingComponent::~ReflectionCoatingComponent() {
    m_Sampler.finalize();
}

}  // namespace gfx
