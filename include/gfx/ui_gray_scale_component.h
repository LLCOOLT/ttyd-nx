#pragma once

// gfx::UiGrayScaleComponent (RTTI name): draws a model in grey, the whole model at one rate or
// each material at its own. The rate goes to every shape's effect parameters. Member names are
// invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class UiGrayScaleComponent : public ModelComponent {
public:
    // Its key in the model's components (the pause menu's units look it up).
    static const u16 KIND = 0x2a;

    ~UiGrayScaleComponent() override;  // 0x7100946db4
    // Writes the rates to the shapes after a change (0x7100946f40).
    void calc() override;

    // Binds the component to `model`, every material at rate 0 (0x7100946e68).
    void initialize(models::DefaultObj* model);
    // Sets the rate of the material called `material` (0x7100947034).
    void setMaterialRate(const char* material, f32 rate);

    models::DefaultObj* m_Model = nullptr;    // 0x08
    std::unique_ptr<f32[]> m_MaterialRates;   // 0x10: one per g3d material
    f32 m_Rate = 0.0f;                        // 0x18: the whole model's, used while not 0
    bool m_IsDirty = false;                   // 0x1c: a rate changed since the last calc
};
static_assert(sizeof(UiGrayScaleComponent) == 0x20, "UiGrayScaleComponent layout");
static_assert(offsetof(UiGrayScaleComponent, m_Model) == 0x8, "UiGrayScaleComponent layout");
static_assert(offsetof(UiGrayScaleComponent, m_IsDirty) == 0x1c, "UiGrayScaleComponent layout");

}  // namespace gfx
