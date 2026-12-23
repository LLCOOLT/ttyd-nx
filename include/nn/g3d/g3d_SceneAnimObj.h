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
    bool HasResource() const { return m_pRes != nullptr; }

    u8 pad_58[0x60 - 0x58];
    const ResLightAnim* m_pRes;  // 0x60
};
static_assert(sizeof(LightAnimObj) == 0x68, "");
static_assert(sizeof(LightAnimObj::Builder) == 0x58, "LightAnimObj::Builder layout");
static_assert(sizeof(LightAnimObj::Builder::MemoryBlock) == 0x20, "LightAnimObj::Builder::MemoryBlock layout");
static_assert(offsetof(LightAnimObj::Builder::MemoryBlock, m_Offset) == 0x18,
              "LightAnimObj::Builder::MemoryBlock layout");

// A camera animation (0x68 bytes).
class CameraAnimObj : public SceneAnimObj {
public:
    // Sizes the work memory of an animation object.
    class Builder {
    public:
        struct MemoryBlock {
            size_t m_Size = 0;        // 0x00
            size_t m_Alignment = 8;   // 0x08
            void* m_Ptr = nullptr;    // 0x10
            ptrdiff_t m_Offset = -1;  // 0x18
        };

        Builder() {}
        void Reserve(const ResCameraAnim* pRes) {
            m_CurveCount = pRes->m_CurveCount;
            m_IsBuilt = (~pRes->m_Flag & 1) != 0;
        }
        // 0x71001f16b4
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }
        // Initialises `pObj` over `buffer` (0x71001f1718).
        static bool Build(CameraAnimObj* pObj, const Builder& builder, void* buffer, size_t size);

    private:
        s32 m_CurveCount = -1;             // 0x00
        bool m_HasLoop = true;             // 0x04
        bool m_IsBuilt = false;            // 0x05
        size_t m_WorkMemorySize = 0;       // 0x08
        size_t m_WorkMemoryAlignment = 0;  // 0x10
        MemoryBlock m_MemoryBlocks[2];     // 0x18
    };

    CameraAnimObj() : pad_58(), m_pRes(nullptr) {}
    // Slots 0 and 1: the complete and the deleting destructor (0x71001f1d38).
    ~CameraAnimObj() override {}
    void Reserved1() override;
    // Evaluates the animation at its frame (slot 3).
    void Calculate() override;

    // Binds the animation to `pRes` (0x71001f17d8).
    void SetResource(const ResCameraAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }

    u8 pad_58[0x60 - 0x58];
    const ResCameraAnim* m_pRes;  // 0x60
};
static_assert(sizeof(CameraAnimObj) == 0x68, "");
static_assert(sizeof(CameraAnimObj::Builder) == 0x58, "CameraAnimObj::Builder layout");
static_assert(sizeof(CameraAnimObj::Builder::MemoryBlock) == 0x20, "CameraAnimObj::Builder::MemoryBlock layout");
static_assert(offsetof(CameraAnimObj::Builder::MemoryBlock, m_Offset) == 0x18,
              "CameraAnimObj::Builder::MemoryBlock layout");

// A fog animation (0x68 bytes).
class FogAnimObj : public SceneAnimObj {
public:
    // Sizes the work memory of an animation object.
    class Builder {
    public:
        struct MemoryBlock {
            size_t m_Size = 0;        // 0x00
            size_t m_Alignment = 8;   // 0x08
            void* m_Ptr = nullptr;    // 0x10
            ptrdiff_t m_Offset = -1;  // 0x18
        };

        Builder() {}
        void Reserve(const ResFogAnim* pRes) {
            m_CurveCount = pRes->m_CurveCount;
            m_IsBuilt = (~pRes->m_Flag & 1) != 0;
        }
        // 0x71001f1b0c
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }
        // Initialises `pObj` over `buffer` (0x71001f1b70).
        static bool Build(FogAnimObj* pObj, const Builder& builder, void* buffer, size_t size);

    private:
        s32 m_CurveCount = -1;             // 0x00
        bool m_HasLoop = true;             // 0x04
        bool m_IsBuilt = false;            // 0x05
        size_t m_WorkMemorySize = 0;       // 0x08
        size_t m_WorkMemoryAlignment = 0;  // 0x10
        MemoryBlock m_MemoryBlocks[2];     // 0x18
    };

    FogAnimObj() : pad_58(), m_pRes(nullptr) {}
    // Slots 0 and 1: the complete and the deleting destructor (0x71001f1d40).
    ~FogAnimObj() override {}
    void Reserved1() override;
    // Evaluates the animation at its frame (slot 3).
    void Calculate() override;

    // Binds the animation to `pRes` (0x71001f1c30).
    void SetResource(const ResFogAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }

    u8 pad_58[0x60 - 0x58];
    const ResFogAnim* m_pRes;  // 0x60
};
static_assert(sizeof(FogAnimObj) == 0x68, "");
static_assert(sizeof(FogAnimObj::Builder) == 0x58, "FogAnimObj::Builder layout");
static_assert(sizeof(FogAnimObj::Builder::MemoryBlock) == 0x20, "FogAnimObj::Builder::MemoryBlock layout");
static_assert(offsetof(FogAnimObj::Builder::MemoryBlock, m_Offset) == 0x18, "FogAnimObj::Builder::MemoryBlock layout");

}  // namespace g3d
}  // namespace nn
