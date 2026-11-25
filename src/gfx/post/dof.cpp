// gfx::post::Dof, gfx::post::EventDof.
//
// Lambda numbers: main's constructor lambdas are $_0 (the constant buffer's fill, which left no
// code) and the depth-stencil states' $_1-$_2.

#include "gfx/post/dof.h"

#include <cstring>

#include <algorithm>

#include "gfx/camera.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"

namespace gfx {
namespace post {

static_assert(offsetof(Dof, m_ParamBuffer) == 0x660, "");
static_assert(offsetof(Dof, m_StencilWrite) == 0x780, "");
static_assert(offsetof(Dof, m_NearStart) == 0x8b8, "");

namespace {

// Lets `setup` write both buffers of `buffer`.
void FillBuffers(UniformBuffer& buffer, const std::function<void(void*, size_t)>& setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

}  // namespace

// Incomplete: the shaders, the sampler, the rasterizer state and the vertex buffers are not
// written yet, only the constant buffer and the depth-stencil states, so the function stays U.
Dof::Dof(Manager& manager)
    : ScreenSpaceObj(manager, {0, true, 1, 7, 7, nn::gfx::ComparisonFunction_Equal, false}) {
    m_ParamBuffer.initialize(m_Manager->m_BufferMemory, 0x20);
    FillBuffers(m_ParamBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    util::InitializeDepthStencilState(&m_StencilWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(1);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
}

// Stays U: identical but for the register of the flushed buffer (x20 here, x19 in main), as
// Tonemap::calc.
void Dof::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_ParamBuffer.map<Params>();
    if (params != nullptr) {
        const cam::Projection* projection = m_Camera->m_Projection;
        f32 cameraNear = projection->m_Near;
        f32 cameraFar = projection->m_Far;
        params->m_NearStart = m_NearStart;
        params->m_NearScale = m_NearEnd;
        params->m_FarStart = m_FarStart;
        params->m_FarScale = m_FarEnd;
        params->m_NearScale = 1.0f / std::max(params->m_NearScale - params->m_NearStart, 0.1f);
        params->m_FarScale = 1.0f / std::max(params->m_FarScale - params->m_FarStart, 0.1f);
        params->m_CameraNear = cameraNear;
        params->m_CameraFar = cameraFar;
        params->m_BlurSize = m_BlurSize;
        params->m_FarDiagonal = m_FarStart * 1.4142f;
        m_ParamBuffer.unmap();
    }
}

void Dof::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_NearStart = 0.0f;
        m_NearEnd = 10.0f;
        m_FarStart = 100.0f;
        m_FarEnd = 1000.0f;
        m_BlurSize = 4.0f;
        m_OnlyFarOptimization = false;
    }
    archive.pushPrefix("dof");
    if (exchangeVisible(archive)) {
        archive.exchange("nearStart", &m_NearStart, m_NearStart);
        archive.exchange("nearEnd", &m_NearEnd, m_NearEnd);
        archive.exchange("farStart", &m_FarStart, m_FarStart);
        archive.exchange("farEnd", &m_FarEnd, m_FarEnd);
        archive.exchange("blurSize", &m_BlurSize, m_BlurSize);
        archive.exchange("onlyFarOptimization", &m_OnlyFarOptimization, m_OnlyFarOptimization);
    }
    archive.popPrefix();
}

void EventDof::exchangeParams(ParamArchive& archive) {}

}  // namespace post
}  // namespace gfx
