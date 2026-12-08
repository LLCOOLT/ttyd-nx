#pragma once

// The light animations of NintendoWare g3d's scene animation runtime (statically linked into
// main): the resources a light archive (fs::LightResFile) holds and the animation objects
// gfx::LightAnimSet plays. Only what the game reads is laid out; the names follow the runtime's
// API.

#include <cstddef>

#include "gfx/anim/anim_set.h"
#include "nn/g3d/g3d_AnimObj.h"
#include "nn/g3d/g3d_ResSceneAnim.h"
#include "types.h"

namespace nn {
namespace g3d {

// A light animation bound to its resource (0x68 bytes).
class LightAnimObj {
public:
    // Sizes the work memory of an animation object (inlined into gfx::LightAnimSet::bindAnim).
    class Builder {
    public:
        struct MemoryBlock {
            size_t m_Size = 0;        // 0x00
            size_t m_Alignment = 8;   // 0x08
            void* m_Ptr = nullptr;    // 0x10
            ptrdiff_t m_Offset = -1;  // 0x18
        };

        Builder() {}
        void Reserve(const ResLightAnim* pRes) {
            m_CurveCount = pRes->m_CurveCount;
            m_IsBuilt = (~pRes->m_Flag & 1) != 0;
        }
        // 0x71001f18e0
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }
        // Initialises `pObj` over `buffer` (0x71001f1944).
        static bool Build(LightAnimObj* pObj, const Builder& builder, void* buffer, size_t size);

    private:
        s32 m_CurveCount = -1;             // 0x00
        bool m_HasLoop = true;             // 0x04
        bool m_IsBuilt = false;            // 0x05
        size_t m_WorkMemorySize = 0;       // 0x08
        size_t m_WorkMemoryAlignment = 0;  // 0x10
        MemoryBlock m_MemoryBlocks[2];     // 0x18
    };

    // Slots 0 and 1: the complete and the deleting destructor (0x71001f1d3c).
    virtual ~LightAnimObj() {}
    virtual void Reserved1();
    // Evaluates the animation at its frame (slot 3).
    virtual void Calculate();

    // Binds the animation to `pRes` (0x71001f1a04).
    void SetResource(const ResLightAnim* pRes);

    // The frame controller in use: its own, or one shared with others.
    ::gfx::AnimFrameCtrl* m_pFrameCtrl;    // 0x08
    ::gfx::AnimFrameCtrl m_DefaultFrameCtrl;  // 0x10
    u8 pad_30[0x48 - 0x30];
    LightAnimResult* m_pResult;  // 0x48
    // The work memory given to Build, freed by its owner (heap 3).
    void* m_pBufferPtr;     // 0x50
    u8 pad_58[0x60 - 0x58];
    const ResLightAnim* m_pRes;  // 0x60
};
static_assert(sizeof(LightAnimObj) == 0x68, "");

}  // namespace g3d
}  // namespace nn
