#pragma once

// gfx::ChargeComponent: binds the "CharaEnv" object's texture to a list of the model's shapes
// while it is on. Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Shows the charge effect: binds the texture of gfx::CharaEnvObj to chosen shapes of a model. */
class ChargeComponent : public ModelComponent {
public:
    static const u16 KIND = 0x3b;

    // FAKE: defined in src/gfx/charge_component.cpp and not here, so that it is only inlined at the link.
    ChargeComponent();
    ~ChargeComponent() override;
    /**
     * While on, binds the "CharaEnv" object's rainbow texture for the shapes of m_Shapes drawn with
     * MODEL_SHADER_CHARGE.
     */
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
