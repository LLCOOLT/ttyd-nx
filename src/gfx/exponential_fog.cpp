// gfx::ExponentialFog and its parameter object.

#include "gfx/exponential_fog.h"

namespace gfx {

namespace {

// The constant buffer slot the fog parameters are bound to, and the size bound there.
const s32 PARAMS_SLOT = 6;
const size_t PARAMS_BOUND_SIZE = 0x70;

}  // namespace

ExponentialFogParamsObj::~ExponentialFogParamsObj() {}

bool ExponentialFogParamsObj::destroy() {
    m_Uniform.finalize();
    return true;
}

void ExponentialFogParamsObj::calc() {
    Block* block = m_Uniform.map<Block>();
    for (s32 i = 0; i < PARAM_COUNT; i++) {
        block->m_Params[i] = m_Params[i];
    }
    block->m_Pulses = float32x4_t{m_Pulse0 ? 1.0f : 0.0f, m_Pulse1 ? 1.0f : 0.0f, 0.0f, 0.0f};
    m_Uniform.unmap();
    m_Pulse0 = false;
    m_Pulse1 = false;
}

void ExponentialFogParamsObj::draw(CommandBuffer& buffer) {
    nn::gfx::GpuAddress address;
    m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(PARAMS_SLOT, nn::gfx::ShaderStage_Pixel, address, PARAMS_BOUND_SIZE);
}

}  // namespace gfx
