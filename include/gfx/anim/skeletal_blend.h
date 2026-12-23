#pragma once

// gfx::anim::SkeletalBlend: the skeletal animation step of a model's animation set
// (ModelAnimSet::m_SkeletalBlend), run by gfx::models::DefaultObj::calcAnim. No RTTI names it;
// the names are invented (NAME_PROVENANCE.md). Its code is in src/gfx/final_obj.cpp, the unit
// main places it in.

#include "gfx/anim/anim_set.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_AnimObj.h"
#include "types.h"

namespace gfx {
namespace anim {

class SkeletalBlend {
public:
    // Sets the blender up over the skeleton of `animSet`'s model: a result buffer of 0x50 bytes a
    // bone from heap 3, cleared. Defined in src/gfx/final_obj.cpp, so only ThinLTO inlines it
    // into ModelAnimSet's constructor (main reloads the blender's fields after each virtual call).
    explicit SkeletalBlend(ModelAnimSet* animSet);
    // Frees the blender's work buffer, allocated from heap 3 (inlined into ~ModelAnimSet,
    // 0x7100239ebc).
    ~SkeletalBlend() {
        if (void* buffer = m_Blender.m_pBufferPtr) {
            mem::g_Manager->GetAllocator(3)->Free(buffer);
        }
    }

    // Evaluates the active skeletal animations: the only one directly, several blended by their
    // alphas (0x7100358f04).
    void calculate();
    // Writes the result into the model's skeleton and applies the bone visibility animations
    // (0x710035910c).
    void applyTo();

    // The number of animations with a skeletal resource.
    s32 countActive() const {
        s32 count = 0;
        s32 n = static_cast<s32>(m_AnimSet->m_Anims.size());
        for (s32 i = 0; i < n; i++) {
            ModelAnim* anim = m_AnimSet->m_Anims[i].get();
            if (anim != nullptr && anim->m_SkeletalAnim.HasResource()) {
                count++;
            }
        }
        return count;
    }

    ModelAnimSet* m_AnimSet;                 // 0x00
    nn::g3d::SkeletalAnimBlender m_Blender;  // 0x08 (the object is 0x30 bytes)
};
static_assert(sizeof(SkeletalBlend) == 0x30, "SkeletalBlend layout");
static_assert(offsetof(SkeletalBlend, m_Blender) == 0x8, "SkeletalBlend layout");

}  // namespace anim
}  // namespace gfx
