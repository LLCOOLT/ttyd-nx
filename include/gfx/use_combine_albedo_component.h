#pragma once

// gfx::UseCombineAlbedoComponent (RTTI name): shapes of a model drawn with the albedo that a
// gfx::CombineAlbedoScene combined. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class UseCombineAlbedoComponent : public ModelComponent {
public:
    // One shape and the names it uses (0x38 bytes).
    struct Shape {
        s32 m_ShapeIndex;    // 0x00
        std::string m_Names[2];  // 0x08
    };

    ~UseCombineAlbedoComponent() override;  // 0x7100a841f4

    models::DefaultObj* m_Model;  // 0x08
    std::vector<Shape> m_Shapes;  // 0x10
};

}  // namespace gfx
