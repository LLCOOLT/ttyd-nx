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

        s32 m_ShapeIndex = 0;      // 0x00
        s32 m_Type = TYPE_PLANE;   // 0x04: a Type
        s32 m_AlphaSampler = -1;   // 0x08: the material's "_a0" sampler, -1 for none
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
static_assert(sizeof(DecalShieldComponent) == 0x28, "DecalShieldComponent layout");
static_assert(offsetof(DecalShieldComponent, m_Model) == 0x8, "DecalShieldComponent layout");
static_assert(offsetof(DecalShieldComponent, m_Entries) == 0x10, "DecalShieldComponent layout");
static_assert(sizeof(DecalShieldComponent::Entry) == 0x28, "DecalShieldComponent::Entry layout");
static_assert(offsetof(DecalShieldComponent::Entry, m_Names) == 0x10, "DecalShieldComponent::Entry layout");

}  // namespace gfx
