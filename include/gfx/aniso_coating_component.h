#pragma once

// gfx::AnisoCoatingComponent (RTTI name): writes per-material settings of the anisotropic coating
// to the shapes' effect and clip parameters. Member names are invented (NAME_PROVENANCE.md).

#include <unordered_map>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class AnisoCoatingComponent : public ModelComponent {
public:
    // The settings of one material (0x1c bytes).
    struct MaterialParams {
        // Written to the effect parameters in the order 0, 2, 1.
        f32 m_Effect[3];  // 0x00
        f32 m_Clip[4];    // 0x0c
    };

    ~AnisoCoatingComponent() override;  // 0x71009e12cc
    // Writes the settings of each shape's material, if it has some (0x71009e1414).
    void calc() override;

    models::DefaultObj* m_Model = nullptr;                 // 0x08
    std::unordered_map<s32, MaterialParams> m_Materials;  // 0x10: by material index
};

}  // namespace gfx
