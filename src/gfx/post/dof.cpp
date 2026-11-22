// gfx::post::Dof, gfx::post::EventDof.
//
// Lambda numbers: main's constructor lambdas are $_0 (the constant buffer's fill, which left no
// code) and the depth-stencil states' $_1-$_2.

#include "gfx/post/dof.h"

#include <cstring>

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
