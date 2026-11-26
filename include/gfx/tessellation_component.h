#pragma once

// gfx::TessellationComponent (RTTI name). Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class TessellationComponent : public ModelComponent {
public:
    ~TessellationComponent() override;  // 0x71009560f4
    // Slots 2-4 (0x71009566cc, 0x71009567c0, 0x7100956a08) are not written yet. Slot 2 writes
    // the model's position, a mask of its ten bools at 0x93c and m_Factor to m_Constants.

    u8 pad_8[0x10 - 0x8];
    models::DefaultObj* m_Model;                   // 0x10
    std::vector<std::shared_ptr<Shader>> m_Shaders;  // 0x18
    UniformBuffer m_Constants;                     // 0x30
    u8 pad_d0[0xd8 - 0xd0];
    f32 m_Factor;                                  // 0xd8
};

}  // namespace gfx
