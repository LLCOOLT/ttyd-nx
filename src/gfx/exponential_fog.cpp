// gfx::ExponentialFog and its parameter object.

#include "gfx/exponential_fog.h"

#include "gfx/param_archive.h"

namespace gfx {

namespace {

// The constant buffer slot the fog parameters are bound to, and the size bound there.
const s32 PARAMS_SLOT = 6;
const size_t PARAMS_BOUND_SIZE = 0x70;

}  // namespace

void ExponentialFog::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("expfog");
    if (exchangeVisible(archive)) {
        Params& params = m_Params;
        archive.exchange("color", &params.m_Color, nn::util::Vector3f::ConstantOne);
        archive.exchange("intensity", &params.m_Intensity, 1.0f);
        archive.exchange("blend", &params.m_Blend, 0);
        archive.exchange("distFogEnable", &m_DistFogEnable, false);
        archive.exchange("distFogStart", &params.m_DistFogStart, 0.0f);
        archive.exchange("distFogEnd", &params.m_DistFogEnd, 100.0f);
        archive.exchange("distFogExp", &params.m_DistFogExp, 2.0f);
        archive.exchange("heightEnable", &m_HeightFogEnable, false);
        archive.exchange("heightFogStartType", &params.m_HeightFogStartType, 0);
        archive.exchange("heightFogStart", &params.m_HeightFogStart, 0.0f);
        archive.exchange("heightFogEnd", &params.m_HeightFogEnd, 0.0f);
        archive.exchange("heightFogExp", &params.m_HeightFogExp, 2.0f);
        archive.exchange("heightFogFarZClip", &params.m_HeightFogFarZClip, -500.0f);
        archive.exchange("heightFogAzimuth", &params.m_HeightFogAzimuth, 0.0f);
        archive.exchange("heightFogAltitude", &params.m_HeightFogAltitude, -90.0f);
    }
    archive.popPrefix();
}

void EventFog::exchangeParams(ParamArchive& archive) {}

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
