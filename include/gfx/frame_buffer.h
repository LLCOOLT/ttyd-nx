#pragma once

// gfx::FrameBuffer (RTTI name, from std::shared_ptr<gfx::FrameBuffer>): up to eight color buffers
// and a depth buffer, owned. Member names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/texture.h"
#include "types.h"

namespace gfx {

class FrameBuffer {
public:
    static const s32 COLOR_COUNT_MAX = 8;

    // Destroys and frees every buffer.
    void finalize() {
        for (s32 i = 0; i < m_ColorCount; i++) {
            if (m_Colors[i]) {
                m_Colors[i]->finalize();
                m_Colors[i].reset();
            }
        }
        if (m_Depth) {
            m_Depth->finalize();
            m_Depth.reset();
        }
    }

    u8 pad_00[0x10];
    s32 m_ColorCount;  // 0x10
    u8 pad_14[0x28 - 0x14];
    std::unique_ptr<ColorBuffer> m_Colors[COLOR_COUNT_MAX];  // 0x28
    std::unique_ptr<DepthBuffer> m_Depth;                    // 0x68
};

}  // namespace gfx
