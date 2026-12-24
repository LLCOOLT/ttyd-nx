#pragma once

// gfx::DepthWriteTranslucentComponent: draws a translucent model with depth writes. Member names are
// invented.

#include "gfx/model_component.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

/** Has a translucent model write its depth. */
class DepthWriteTranslucentComponent : public ModelComponent {
public:
    static const u16 KIND = 0x37;

    DepthWriteTranslucentComponent();
    ~DepthWriteTranslucentComponent() override;
    void calc() override;
    /**
     * In the scenes' own pass, the shapes marked SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT are tested against the
     * depth they have written; in the pass before it (COLLECT_TYPE_DEPTH_WRITE_TRANSLUCENT) the shape writes
     * its depth alone, into the frame buffer's depth target.
     */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    void endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    // The model the component belongs to.
    models::DefaultObj* m_Model = nullptr;  // 0x08
    // Less-equal with depth writes, less-equal without, and less without (beginShape and
    // endShape bind them).
    nn::gfx::DepthStencilState m_WriteState;    // 0x10
    nn::gfx::DepthStencilState m_TestState;     // 0x2c
    nn::gfx::DepthStencilState m_LessState;     // 0x48
};
static_assert(sizeof(DepthWriteTranslucentComponent) == 0x68, "DepthWriteTranslucentComponent layout");
static_assert(offsetof(DepthWriteTranslucentComponent, m_Model) == 0x8, "DepthWriteTranslucentComponent layout");
static_assert(offsetof(DepthWriteTranslucentComponent, m_LessState) == 0x48, "DepthWriteTranslucentComponent layout");

}  // namespace gfx
