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

    ~LodChangeComponent() override;  // 0x7100965b60
    // Advances m_Time by the frame time and writes the fade to both constant buffers; at the end
    // clears m_Enable (0x710096613c; not written yet).
    // Binds m_SecondConstants for type 0x12 and m_Constants for the others, for the draws with
    // variant 0x15 while m_Enable is set (0x7100965d58).
    void beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) override;

    models::DefaultObj* m_Model;       // 0x08
    f32 m_Time;                        // 0x10
    f32 m_Duration;                    // 0x14
    bool m_Enable;                     // 0x18
    std::vector<s32> m_Lods;           // 0x20: element type not known (trivially destroyed)
    UniformBuffer m_Constants;         // 0x38
    UniformBuffer m_SecondConstants;   // 0xd8
};

}  // namespace gfx
