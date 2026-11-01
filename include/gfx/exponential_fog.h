#pragma once

// gfx::ExponentialFog and the objects around it (RTTI names: gfx::ExponentialFog derives from
// gfx::ScreenSpaceObj, gfx::EventFog from gfx::ExponentialFog; gfx::ExponentialFogParamsObj keeps
// the fog parameters in a uniform buffer). Member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class ExponentialFogParamsObj : public RenderObj {
public:
    static const s32 PARAM_COUNT = 8;

    // The uniform block, as the pixel shaders read it (slot 6).
    struct Block {
        float32x4_t m_Params[PARAM_COUNT];  // 0x00
        float32x4_t m_Pulses;               // 0x80: the two one-frame flags as 0 or 1
    };

    ~ExponentialFogParamsObj() override;  // 0x710038856c

    // Finalizes the uniform buffer (0x710038865c).
    bool destroy() override;
    // Writes the parameters and the two flags into the next uniform buffer, then clears the
    // flags (0x71003886b0).
    void calc() override;
    // Binds the uniform buffer to the pixel shaders' slot 6 (0x7100388784).
    void draw(CommandBuffer& buffer) override;

    UniformBuffer m_Uniform;                  // 0x598
    bool m_Pulse0;                            // 0x638: one-frame flags, cleared by calc
    bool m_Pulse1;                            // 0x639
    float32x4_t m_Params[PARAM_COUNT];        // 0x640: not traced further
};

}  // namespace gfx
