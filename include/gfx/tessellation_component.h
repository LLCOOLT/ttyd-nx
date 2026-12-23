#pragma once

// gfx::TessellationComponent (RTTI name): draws a model's materials with the "tessellation"
// shaders of the same names, the paper models' with their yflip bits. Member names are invented
// (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class TessellationComponent : public ModelComponent {
public:
    static const u16 KIND = 0x34;

    // The domain shader's constants (0x14 bytes).
    struct Constants {
        f32 m_Position[3];  // 0x00: the model's translation
        f32 m_Factor;       // 0x0c
        u32 m_YFlipBits;    // 0x10: the paper model's m_YFlipBits as bits 0-9
    };

    // FAKE: defaulted out of line in src/gfx/tessellation_component.cpp: an inline constructor in
    // Model::setup gives that unit an available_externally copy of the vtable, which then loses
    // dso_local and the destructors reach it through the GOT.
    TessellationComponent();
    ~TessellationComponent() override;  // 0x71009560f4
    // Creates a "tessellation" shader for each material of `model`, named "<archive>_<model>" of
    // the material's shader and given its options, and the constants (0x7100956340).
    void setup(models::DefaultObj* model);
    // Writes the constants (slot 2, 0x71009566cc).
    void calc() override;
    // Binds the material's tessellation shader, the patch and levels and the constants for the
    // draws of type 9 and 11 (slot 3, 0x71009567c0).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Unbinds the hull and domain shaders again (slot 4, 0x7100956a08).
    void endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    bool m_Enabled = true;                           // 0x08
    u8 pad_9[0x10 - 0x9];
    models::DefaultObj* m_Model = nullptr;           // 0x10
    std::vector<std::shared_ptr<Shader>> m_Shaders;  // 0x18: one per material, null without one
    UniformBuffer m_Constants;                       // 0x30
    f32 m_OuterLevel = 8.0f;                         // 0xd0
    f32 m_InnerLevel = 8.0f;                         // 0xd4
    f32 m_Factor = 2.3f;                             // 0xd8
};
static_assert(sizeof(TessellationComponent) == 0xe0, "TessellationComponent layout");
static_assert(offsetof(TessellationComponent, m_Enabled) == 0x8, "TessellationComponent layout");
static_assert(offsetof(TessellationComponent, m_Factor) == 0xd8, "TessellationComponent layout");
static_assert(sizeof(TessellationComponent::Constants) == 0x14, "TessellationComponent::Constants layout");
static_assert(offsetof(TessellationComponent::Constants, m_YFlipBits) == 0x10,
              "TessellationComponent::Constants layout");

}  // namespace gfx
