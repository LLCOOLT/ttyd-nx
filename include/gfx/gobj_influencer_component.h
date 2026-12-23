#pragma once

// gfx::GobjInfluencerComponent (RTTI name): lets bones of a model push the "Grass" render object's
// grass aside. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class GobjInfluencerComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0xc;
    // Only inlined in main (DefaultObj::_createComponents builds it); declared so that the
    // vtable stays its own unit's.
    GobjInfluencerComponent();
    ~GobjInfluencerComponent() override;  // 0x71003a99e0
    // Hands the position of each visible bone of m_Bones, with its radius, to the grass
    // (0x71003a9b04; not written yet).
    void calc() override;
    // Binds the component to `model` and takes the bones and their radii.
    void initialize(models::DefaultObj* model, const std::vector<s32>& bones, const std::vector<f32>& radii);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<s32> m_Bones;               // 0x10
    std::vector<f32> m_Radii;               // 0x28: one per bone
};
static_assert(sizeof(GobjInfluencerComponent) == 0x40, "GobjInfluencerComponent layout");
static_assert(offsetof(GobjInfluencerComponent, m_Model) == 0x8, "GobjInfluencerComponent layout");
static_assert(offsetof(GobjInfluencerComponent, m_Radii) == 0x28, "GobjInfluencerComponent layout");

}  // namespace gfx
