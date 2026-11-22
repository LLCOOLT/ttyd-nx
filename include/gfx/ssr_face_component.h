#pragma once

// gfx::SsrFaceComponent (RTTI name): the shapes of a model whose material asks for the
// screen-space reflection ("apply_reflection_face", "apply_ssr_texture" in its user data).
// Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class SsrFaceComponent : public ModelComponent {
public:
    // One shape's settings (8 bytes).
    struct Shape {
        s32 m_ShapeIndex;            // 0x0
        bool m_ApplyReflectionFace;  // 0x4
        bool m_ApplySsrTexture;      // 0x5
    };

    ~SsrFaceComponent() override;  // 0x7100a7d1c8

    void* m_Renderer;             // 0x08: read by slot 3 (0x7100a7d464, not decompiled)
    models::DefaultObj* m_Model;  // 0x10
    std::vector<Shape> m_Shapes;  // 0x18
};

}  // namespace gfx
