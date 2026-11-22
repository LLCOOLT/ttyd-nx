#pragma once

// gfx::DepthWriteTranslucentComponent: draws a translucent model with depth writes (RTTI name).
// It owns three depth-stencil states. Member names are invented (NAME_PROVENANCE.md).

#include "gfx/model_component.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

class DepthWriteTranslucentComponent : public ModelComponent {
public:
    static const u16 KIND = 0x37;

    DepthWriteTranslucentComponent();            // 0x710095d430
    ~DepthWriteTranslucentComponent() override;  // 0x710095d64c
    void calc() override;                        // 0x710095d774

    // The model the component belongs to (set by the model); slot 4 reaches its shapes
    // through it.
    models::DefaultObj* m_Model = nullptr;  // 0x08
    // Less-equal with depth writes, less-equal without, and less without (the slot 3 and 4
    // overrides, 0x710095d778 and 0x710095d900, bind them; not decompiled yet).
    nn::gfx::DepthStencilState m_WriteState;    // 0x10
    nn::gfx::DepthStencilState m_TestState;     // 0x2c
    nn::gfx::DepthStencilState m_LessState;     // 0x48
};

}  // namespace gfx
