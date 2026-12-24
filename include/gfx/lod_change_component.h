#pragma once

// gfx::LodChangeComponent: fades a model between two levels of detail. Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

/** Fades a model between two levels of detail. */
class LodChangeComponent : public ModelComponent {
public:
    // The size of each constant buffer's draw binding.
    static const size_t CONSTANTS_SIZE = 0x10;
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0x1d;

    /** What both constant buffers hold: the fade and its complement, and 1 in the second buffer. */
    struct Constants {
        f32 m_Rate;
        f32 m_InverseRate;
        f32 m_IsSecond;
        f32 m_Reserved;
    };

    LodChangeComponent();
    ~LodChangeComponent() override;
    /**
     * Takes the model, sets up both constant buffers and lists the materials that have a
     * MODEL_SHADER_LOD_DITHER shader.
     */
    void attach(models::DefaultObj* model);
    /**
     * Advances m_Time by the frame time and writes the fade to both constant buffers; at the end clears
     * m_Enable.
     */
    void calc() override;
    /**
     * Binds the constants for the draws with MODEL_SHADER_LOD_DITHER while m_Enable is set: m_SecondConstants
     * for collect type COLLECT_TYPE_LOD_CHANGE, m_Constants for the others.
     */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;
    /** Whether the material of shape `shapeIndex` is one that fades. */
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
