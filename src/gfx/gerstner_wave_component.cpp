// gfx::GerstnerWaveComponent.

#include "gfx/gerstner_wave_component.h"

namespace gfx {

GerstnerWaveComponent::GerstnerWaveComponent() {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {});
}

GerstnerWaveComponent::~GerstnerWaveComponent() {
    for (Shape& shape : m_Shapes) {
        shape.m_Uniform->finalize();
        delete shape.m_Uniform;
    }
    m_Sampler.finalize();
}

}  // namespace gfx
