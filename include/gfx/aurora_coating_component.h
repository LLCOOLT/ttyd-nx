#pragma once

// gfx::AuroraCoatingComponent: draws chosen shapes of a model with the "aurora_coating" shading
// model of the "aurora_sheet" archive and writes its settings to their effect and clip parameters. Member
// names are invented.

#include <memory>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "types.h"

namespace gfx {

/** Draws chosen shapes of a model with the aurora coating. */
class AuroraCoatingComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0x2e;
    AuroraCoatingComponent();
    ~AuroraCoatingComponent() override;
    /** Writes the settings to the parameters of every shape of m_Shapes. */
    void calc() override;
    /** Loads m_Shader for the shapes of m_Shapes drawn with the material's own shader (MODEL_SHADER_BASE). */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    /**
     * Takes the settings from the user data of shape `shapeIndex`'s material and the shader options from its
     * shader assignment.
     */
    void initialize(models::DefaultObj* model, s32 shapeIndex);
    /** Marks shape `shapeIndex` as drawn with the coating. */
    void addShape(s32 shapeIndex);

    models::DefaultObj* m_Model;       // 0x08
    // The component is 16-byte aligned (0x70 bytes).
    alignas(16) u8 pad_10[0x20 - 0x10];
    std::shared_ptr<Shader> m_Shader;  // 0x20
    // The effect parameters: x, then y as 1 or 0, then z.
    f32 m_EffectX = 1.5f;      // 0x30
    bool m_EffectY = false;    // 0x34
    f32 m_EffectZ = 1.5f;      // 0x38
    f32 m_ClipX = 1.0f;        // 0x3c
    std::vector<bool> m_Shapes;  // 0x40: by shape index, the shapes drawn with the coating
    // The clip parameters y, then z and w.
    f32 m_ClipY = 0.0f;        // 0x58
    f32 m_ClipZW[2] = {};      // 0x5c
};

static_assert(sizeof(AuroraCoatingComponent) == 0x70, "AuroraCoatingComponent size");

}  // namespace gfx
