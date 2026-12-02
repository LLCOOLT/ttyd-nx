#pragma once

// gfx::DecalShieldComponent (RTTI name): the shapes of a model that keep the decals off; its
// virtual slots are the base's. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DecalShieldComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x39;
    // One entry of m_Entries (0x28 bytes): a shape that shields from the decals.
    struct Entry {
        // The "Type" values of the bone's "DecalShield" data.
        enum Type : s32 {
            TYPE_PLANE = 0,  // "Plane", the only one
        };

        s32 m_ShapeIndex;    // 0x00
        s32 m_Type;          // 0x04: a Type
        s32 m_AlphaSampler;  // 0x08: the material's "_a0" sampler, -1 for none
        u8 pad_0c[0x10 - 0x0c];
        std::vector<std::string> m_Names;  // 0x10: the "Tag" values of the bone's "DecalShield" data
    };

    DecalShieldComponent();
    ~DecalShieldComponent() override;  // 0x71009f0d68
    // Adds shape `shapeIndex` of `model` with the tags of its bone (0x71009f1004; name invented,
    // called by DefaultObj::_createComponents).
    void addShape(models::DefaultObj* model, s32 shapeIndex);
    // The "opacity" shader parameter of the entry's material, 1 without one (0x71009f1e2c; name
    // invented, called by DecalRenderer::calc).
    f32 getOpacity(const Entry& entry) const;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<Entry> m_Entries;  // 0x10
};

}  // namespace gfx
