#pragma once

// gfx::ChargeComponent (RTTI name): binds the "CharaEnv" object's texture to a list of the
// model's shapes while it is on. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ChargeComponent : public ModelComponent {
public:
    static const u16 KIND = 0x3b;

    // FAKE: out of line in src/gfx/charge_component.cpp: main inlines the construction (ModelObj::addComponent<ChargeComponent>), and a
    // constructor inline in the header gives that unit an available_externally copy of the vtable,
    // which then loses dso_local and the destructors reach it through the GOT instead of directly.
    ChargeComponent();
    ~ChargeComponent() override;  // 0x7100a8d3b8
    // While on, binds the "CharaEnv" object's rainbow texture for the shapes of m_Shapes drawn
    // with variant 0x23 (0x7100a8d46c).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    // The model the component is on (btl::unit::SetGfxCharge sets its default shader type).
    models::DefaultObj* m_Model;            // 0x08
    std::vector<s32> m_Shapes;              // 0x10
    bool m_Enable = false;                  // 0x28
};
static_assert(sizeof(ChargeComponent) == 0x30, "ChargeComponent layout");
static_assert(offsetof(ChargeComponent, m_Model) == 0x8, "ChargeComponent layout");
static_assert(offsetof(ChargeComponent, m_Enable) == 0x28, "ChargeComponent layout");

}  // namespace gfx
