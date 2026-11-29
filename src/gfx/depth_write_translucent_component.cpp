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

void DepthWriteTranslucentComponent::calc() {}

// 0x710095d778
void DepthWriteTranslucentComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type,
                                                s32 shapeIndex) {
    if (variant != 0) {
        return;
    }
    if (type == 9) {
        // The translucent pass: only the shapes marked for depth writes test against them.
        if ((m_Model->m_Shapes[shapeIndex]->m_SpecialMask & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) != 0) {
            buffer.current().SetDepthStencilState(&m_TestState);
        }
    } else if (type == 0x18) {
        // The depth-only pass: write depth into the frame buffer's depth target alone.
        buffer.current().SetDepthStencilState(&m_WriteState);
        std::shared_ptr<FrameBuffer> frame = g_Manager->m_FrameBuffer;
        nn::gfx::DepthStencilView* depth = FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth);
        if (depth != nullptr) {
            buffer.current().SetRenderTargets(0, nullptr, depth);
        }
    }
}

// 0x710095d900
void DepthWriteTranslucentComponent::endShape(CommandBuffer& buffer, u64 variant, ModelShaderType type,
                                              s32 shapeIndex) {
    if (variant != 0) {
        return;
    }
    if (type == 9) {
        if ((m_Model->m_Shapes[shapeIndex]->m_SpecialMask & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) != 0) {
            buffer.current().SetDepthStencilState(&m_LessState);
        }
    } else if (type == 0x18) {
        // Back to the frame buffer's colour targets.
        buffer.current().SetDepthStencilState(&m_TestState);
        std::shared_ptr<FrameBuffer> frame = g_Manager->m_FrameBuffer;
        buffer.current().SetRenderTargets(frame->m_ColorCount, frame->m_ColorTargets,
                                          FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth));
    }
}

}  // namespace gfx
