#pragma once

// gfx::LdrCorrectionComponent: draws one shape of a model with the "correct_preview" filter
// shader, reading the "pre_hud" colour buffer and the "LdrCorrectionFilter" render object's constants. Member
// names are invented.

#include <memory>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

class ColorBuffer;

/** Draws one shape of a model as a preview of the screen correction. */
class LdrCorrectionComponent : public ModelComponent {
public:
    LdrCorrectionComponent();
    ~LdrCorrectionComponent() override;
    void calc() override;  // (empty)
    /** Loads m_Shader and binds the filter's constants and m_PreHud for shape m_ShapeIndex. */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model = nullptr;  // 0x08: not read by the component's functions
    s32 m_ShapeIndex;                       // 0x10: the shape drawn with the filter
    std::shared_ptr<Shader> m_Shader;       // 0x18
    ColorBuffer* m_PreHud = nullptr;        // 0x28: the "pre_hud" colour buffer
};
static_assert(sizeof(LdrCorrectionComponent) == 0x30, "LdrCorrectionComponent layout");
static_assert(offsetof(LdrCorrectionComponent, m_Model) == 0x8, "LdrCorrectionComponent layout");
static_assert(offsetof(LdrCorrectionComponent, m_PreHud) == 0x28, "LdrCorrectionComponent layout");

}  // namespace gfx
