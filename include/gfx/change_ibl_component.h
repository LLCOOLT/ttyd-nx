#pragma once

// gfx::ChangeIblComponent (RTTI name): shapes of a model drawn with image-based lighting
// textures of their own. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ChangeIblComponent : public ModelComponent {
public:
    // One shape's textures (0x50 bytes), bound at slots 0xd, 0x1e and 0x1c when named.
    struct Shape {
        s32 m_ShapeIndex;               // 0x00
        std::string m_TextureNames[3];  // 0x08
    };

    ~ChangeIblComponent() override;  // 0x7100a7d5ec

    models::DefaultObj* m_Model;  // 0x08
    std::vector<Shape> m_Shapes;  // 0x10
    bool m_IsDisabled;            // 0x28: the textures are not bound while set
};

}  // namespace gfx
