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

// The evaluation cache of an animation object: one entry (12 bytes) per curve and the frame they
// were evaluated at (AnimObj + 0x30).
class AnimContext {
public:
    AnimContext() : m_pFrameCacheArray(nullptr), m_MaxFrameCache(0), m_FrameCacheCount(0), m_LastFrame(0.0f) {}

    void* m_pFrameCacheArray;  // 0x00: set with its capacity by SetFrameCacheBuffer (0x71001e8cdc)
    s32 m_MaxFrameCache;       // 0x08
    s32 m_FrameCacheCount;     // 0x0c: the curves of the bound resource
    f32 m_LastFrame;           // 0x10
};

// The base of all animation objects (no vtable in main): the frame controller, the evaluation
// cache, the result and the work memory. Its constructor is inlined into the array new of each
// derived object.
class AnimObj {
public:
    AnimObj()
        : m_pFrameCtrl(&m_DefaultFrameCtrl),
          m_DefaultFrameCtrl{0.0f, 0.0f, 0.0f, 1.0f, PlayPolicy_Onetime, nullptr},
          m_pResult(nullptr),
          m_pBufferPtr(nullptr) {}
    virtual ~AnimObj() {}
    virtual void Reserved1() = 0;
    virtual void Calculate() = 0;

    // Restarts the default frame controller over [0, frameCount] (0x71001e8cf0).
    void ResetFrameCtrl(int frameCount, bool loop);

    // The frame controller in use: its own, or one shared with others.
    ::gfx::AnimFrameCtrl* m_pFrameCtrl;       // 0x08
    ::gfx::AnimFrameCtrl m_DefaultFrameCtrl;  // 0x10
    AnimContext m_Context;                    // 0x30
    LightAnimResult* m_pResult;               // 0x48
    // The work memory given to Build, freed by its owner (heap 3).
    void* m_pBufferPtr;  // 0x50
};

// The camera, light and fog animations (no members of its own; no vtable in main).
class SceneAnimObj : public AnimObj {};

// A light animation bound to its resource (0x68 bytes).
class LightAnimObj : public SceneAnimObj {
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

    LightAnimObj() : pad_58(), m_pRes(nullptr) {}
    // Slots 0 and 1: the complete and the deleting destructor (0x71001f1d3c).
    ~LightAnimObj() override {}
    void Reserved1() override;
    // Evaluates the animation at its frame (slot 3).
    void Calculate() override;

    // Binds the animation to `pRes` (0x71001f1a04).
    void SetResource(const ResLightAnim* pRes);

    u8 pad_58[0x60 - 0x58];
    const ResLightAnim* m_pRes;  // 0x60
};
static_assert(sizeof(LightAnimObj) == 0x68, "");

}  // namespace g3d
}  // namespace nn
