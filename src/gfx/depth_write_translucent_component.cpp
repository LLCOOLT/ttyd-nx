// gfx::DepthWriteTranslucentComponent.

#include "gfx/depth_write_translucent_component.h"

#include "gfx/manager.h"
#include "gfx/util/state.h"

namespace gfx {

DepthWriteTranslucentComponent::DepthWriteTranslucentComponent() {
    util::InitializeDepthStencilState(&m_WriteState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(false);
    });
    util::InitializeDepthStencilState(&m_TestState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
    util::InitializeDepthStencilState(&m_LessState, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
}

DepthWriteTranslucentComponent::~DepthWriteTranslucentComponent() {
    m_WriteState.Finalize(&g_Manager->m_Device);
    m_TestState.Finalize(&g_Manager->m_Device);
    m_LessState.Finalize(&g_Manager->m_Device);
}

void DepthWriteTranslucentComponent::calc() {}

}  // namespace gfx
