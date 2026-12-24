#pragma once

// gfx::Env2dComponent: binds the constants of gfx::Env2dObj's slots to the shapes of a model that
// were given one. Member names are invented.

#include <map>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Binds the constants of gfx::Env2dObj to chosen shapes of a model. */
class Env2dComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0x3e;
    Env2dComponent();
    ~Env2dComponent() override;
    /**
     * For the material's own shader (MODEL_SHADER_BASE) and MODEL_SHADER_DEPTH_EQUAL, binds the constants and
     * textures of the Env2dObj slot of the shape being drawn, and the first slot's again after it.
     */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    void endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    /** Gives shape `shapeIndex` the Env2dObj slot `slot`, unless it has one. */
    void addShape(s32 shapeIndex, s32 slot);

    std::map<s32, s32> m_ShapeSlots;  // 0x08: Env2dObj slot by shape index
};
static_assert(sizeof(Env2dComponent) == 0x20, "Env2dComponent layout");
static_assert(offsetof(Env2dComponent, m_ShapeSlots) == 0x8, "Env2dComponent layout");

}  // namespace gfx
