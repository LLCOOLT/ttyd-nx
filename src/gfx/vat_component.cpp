// gfx::VatComponent.

#include "gfx/vat_component.h"

namespace gfx {

VatComponent::VatComponent() {
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
            info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        },
        &m_Finalizer);
}

VatComponent::~VatComponent() {
    m_Finalizer.finalize();
}

}  // namespace gfx
