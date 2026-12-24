#pragma once

// gfx::util::Sampler (from the Finalizer's lambdas): an nn::gfx sampler and the slot
// the manager gave it in the sampler descriptor pool. Member names are invented.

#include <functional>

#include "gfx/finalizer.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {
namespace util {

/** An nn::gfx sampler and its descriptor slot. */
class Sampler {
public:
    /**
     * Builds the sampler from the default description changed by `setup` and registers it; with a finalizer,
     * also hands the sampler to it.
     */
    void initialize(const std::function<void(nn::gfx::SamplerInfo&)>& setup, Finalizer* finalizer = nullptr) {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        if (setup) {
            setup(info);
        }
        m_Sampler.Initialize(&g_Manager->m_Device, info);
        m_Slot = g_Manager->registerSampler(&m_Sampler);
        if (finalizer != nullptr) {
            *finalizer += this;
        }
    }

    /** Frees the sampler. */
    void finalize() {
        nn::gfx::Device* device = &g_Manager->m_Device;
        m_Sampler.Finalize(device);
    }

    nn::gfx::Sampler m_Sampler;     // 0x00
    nn::gfx::DescriptorSlot m_Slot;  // 0x78
};
static_assert(sizeof(Sampler) == 0x80, "Sampler layout");
static_assert(offsetof(Sampler, m_Slot) == 0x78, "Sampler layout");

}  // namespace util
}  // namespace gfx
