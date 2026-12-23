// gfx::DepthWriteTranslucentComponent.

#include "gfx/depth_write_translucent_component.h"

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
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

/** Has nothing to update. */
void DepthWriteTranslucentComponent::calc() {}

/**
 * Shader type 9 (translucent): the depth-tested states for the shapes marked
 * SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT; 0x18: depth writes into the frame buffer's depth target alone, then
 * its colour targets back (variant 0 only).
 */
void DepthWriteTranslucentComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType,
                                                s32 shapeIndex) {
    if (shaderType != 0) {
        return;
    }
    if (collectType == 0x18) {
        // The depth-only pass: write depth into the frame buffer's depth target alone.
        buffer.current().SetDepthStencilState(&m_WriteState);
        std::shared_ptr<FrameBuffer>(g_Manager->m_FrameBuffer)->setDepthTarget(buffer);
    } else if (collectType == 9) {
        // The translucent pass: only the shapes marked for depth writes test against them.
        if ((m_Model->m_Shapes[static_cast<u32>(shapeIndex)]->m_SpecialMask &
             Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) != 0) {
            buffer.current().SetDepthStencilState(&m_TestState);
        }
    }
}

/**
 * After the shape: puts back the depth-stencil state and, after the depth pass (collect type 0x18), the frame
 * buffer's colour targets.
 */
void DepthWriteTranslucentComponent::endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType,
                                              s32 shapeIndex) {
    if (shaderType != 0) {
        return;
    }
    if (collectType == 0x18) {
        // Back to the frame buffer's colour targets.
        buffer.current().SetDepthStencilState(&m_TestState);
        std::shared_ptr<FrameBuffer>(g_Manager->m_FrameBuffer)->setRenderTargets(buffer);
    } else if (collectType == 9) {
        if ((m_Model->m_Shapes[static_cast<u32>(shapeIndex)]->m_SpecialMask &
             Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) != 0) {
            buffer.current().SetDepthStencilState(&m_LessState);
        }
    }
}

}  // namespace gfx
