#pragma once

// gfx::anim::SkeletalBlend: the skeletal animation step of a model's animation set
// (ModelAnimSet::m_SkeletalBlend), run by gfx::models::DefaultObj::calcAnim.

#include "gfx/anim/anim_set.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_AnimObj.h"
#include "types.h"

namespace gfx {
namespace anim {

/** Blends the skeletal animations of a model's animation set into its skeleton. */
class SkeletalBlend {
public:
    /**
     * Sets the blender up over the skeleton of `animSet`'s model, with a cleared result buffer of 0x50 bytes
     * a bone from heap 3.
     */
    explicit SkeletalBlend(ModelAnimSet* animSet);
    /** Frees the blender's work buffer, allocated from heap 3. */
    ~SkeletalBlend() {
        if (void* buffer = m_Blender.m_pBufferPtr) {
            mem::g_Manager->GetAllocator(3)->Free(buffer);
        }
    }

    /** Evaluates the active skeletal animations: the only one directly, several blended by their alphas. */
    void calculate();
    /** Writes the result into the model's skeleton and applies the bone visibility animations. */
    void applyTo();

    /** The number of animations with a skeletal resource. */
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
