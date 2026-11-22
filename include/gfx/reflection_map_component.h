#pragma once

// gfx::ReflectionMapComponent (RTTI name): shapes of a model that reflect a map of their own.
// Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ModelObj;

class ReflectionMapComponent : public ModelComponent {
public:
    // One shape's reflection (0x78 bytes).
    struct Shape {
        s32 m_ShapeIndex;  // 0x00
        u8 pad_4[0x28 - 0x4];
        std::string m_TextureNames[3];  // 0x28
        bool m_IsCulled;   // 0x70: set by calc (0x7100a7f1e8)
        u8 pad_71[0x78 - 0x71];
    };

    ~ReflectionMapComponent() override;  // 0x7100a7de9c

    ModelObj* m_Model;            // 0x08
    std::vector<Shape> m_Shapes;  // 0x10
};

}  // namespace gfx
