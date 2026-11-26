#pragma once

// gfx::ChargeComponent (RTTI name): binds the "CharaEnv" object's texture to a list of the
// model's shapes while it is on. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ChargeComponent : public ModelComponent {
public:
    ~ChargeComponent() override;  // 0x7100a8d3b8
    // While on, binds the "CharaEnv" object's rainbow texture for the shapes of m_Shapes drawn
    // with variant 0x23 (0x7100a8d46c).
    void beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) override;

    u8 pad_8[0x10 - 0x8];
    std::vector<s32> m_Shapes;              // 0x10
    bool m_Enable = false;                  // 0x28
};

}  // namespace gfx
