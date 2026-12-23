#pragma once

// gfx::LodChangeComponent (RTTI name): fades a model between two levels of detail. Member names
// are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class LodChangeComponent : public ModelComponent {
public:
    // The size of each constant buffer's draw binding.
    static const size_t CONSTANTS_SIZE = 0x10;
    // The component's key (DefaultObj::resolveShaderType looks it up for display type 12).
    static const u16 KIND = 0x1d;

    // The shader type of the materials that fade (ModelMaterial::m_Shaders), and the shader type
    // that binds m_SecondConstants.
    static const s32 SHADER_TYPE = 0x15;
    static const s32 SECOND_SHADER_TYPE = 0x12;

    // What both constant buffers hold: the fade and its complement, and 1 in the second buffer.
    struct Constants {
        f32 m_Rate;
        f32 m_InverseRate;
        f32 m_IsSecond;
        f32 m_Reserved;
    };

    LodChangeComponent();
    ~LodChangeComponent() override;  // 0x7100965b60
    // Takes the model, sets up both constant buffers and lists the materials that have a shader
    // of SHADER_TYPE (0x7100965de0).
    void attach(models::DefaultObj* model);
    // Advances m_Time by the frame time and writes the fade to both constant buffers; at the end
    // clears m_Enable (0x710096613c).
    void calc() override;
    // Binds m_SecondConstants for type 0x12 and m_Constants for the others, for the draws with
    // variant 0x15 while m_Enable is set (0x7100965d58).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    // Whether the material of shape `shapeIndex` is one that fades (0x71009660c0).
    bool isChanging(s32 shapeIndex) const;

    models::DefaultObj* m_Model;       // 0x08
    f32 m_Time;                        // 0x10
    f32 m_Duration;                    // 0x14
    bool m_Enable;                     // 0x18
    std::vector<s32> m_Lods;           // 0x20: the indices of the materials that fade
    UniformBuffer m_Constants;         // 0x38
    UniformBuffer m_SecondConstants;   // 0xd8
};
static_assert(sizeof(LodChangeComponent) == 0x178, "LodChangeComponent layout");
static_assert(offsetof(LodChangeComponent, m_Model) == 0x8, "LodChangeComponent layout");
static_assert(offsetof(LodChangeComponent, m_SecondConstants) == 0xd8, "LodChangeComponent layout");

}  // namespace gfx
