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
    ~UiGrayScaleComponent() override;  // 0x7100946db4
    // Writes the rates to the shapes after a change (0x7100946f40).
    void calc() override;

    // Binds the component to `model`, every material at rate 0 (0x7100946e68).
    void initialize(models::DefaultObj* model);

    models::DefaultObj* m_Model;              // 0x08
    std::unique_ptr<f32[]> m_MaterialRates;   // 0x10: one per g3d material
    f32 m_Rate;                               // 0x18: the whole model's, used while not 0
    bool m_IsDirty;                           // 0x1c: a rate changed since the last calc
};

}  // namespace gfx
