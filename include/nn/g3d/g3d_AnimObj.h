#pragma once

// Play policies of NintendoWare's g3d animation runtime (statically linked into main): what a
// frame controller does with a frame outside the animation's range.

#include <cstddef>
#include <cstring>

#include "nn/g3d/g3d_ResFile.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace gfx {

// The frame controller of one model animation; m_PlayPolicy is a g3d play policy function.
struct AnimFrameCtrl {
    f32 m_Frame;       // 0x0
    f32 m_StartFrame;  // 0x4
    f32 m_EndFrame;    // 0x8
    f32 m_Step;        // 0xc: added to the frame each update (1 by default)
    f32 (*m_PlayPolicy)(f32 frame, f32 start, f32 end, void* userData);  // 0x10
    void* m_UserData;  // 0x18
};
static_assert(sizeof(AnimFrameCtrl) == 0x20, "AnimFrameCtrl layout");
static_assert(offsetof(AnimFrameCtrl, m_UserData) == 0x18, "AnimFrameCtrl layout");

}  // namespace gfx

namespace nn {
namespace g3d {

// Clamps the frame to [start, end] (0x71001e8b18).
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData);
// Wraps the frame into [start, end] (0x71001e8b2c).
f32 PlayPolicy_Loop(f32 frame, f32 start, f32 end, void* userData);

class ModelObj;
class ResBoneVisibilityAnim;
class ResMaterialAnim;
class ResModel;
class ResShapeAnim;
class ResSkeletalAnim;
class ResSkeleton;
class SkeletonObj;
struct LightAnimResult;

// A block of the work memory of an animation object.
struct AnimMemoryBlock {
    size_t m_Size = 0;        // 0x00
    size_t m_Alignment = 8;   // 0x08
    void* m_Ptr = nullptr;    // 0x10
    ptrdiff_t m_Offset = -1;  // 0x18
};
static_assert(sizeof(AnimMemoryBlock) == 0x20, "AnimMemoryBlock layout");
static_assert(offsetof(AnimMemoryBlock, m_Offset) == 0x18, "AnimMemoryBlock layout");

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
static_assert(sizeof(AnimContext) == 0x18, "AnimContext layout");
static_assert(offsetof(AnimContext, m_LastFrame) == 0x10, "AnimContext layout");

// The base of all animation objects (no vtable in main): the frame controller, the evaluation
// cache, the result and the work memory. Its constructor is inlined into the array new of each
// derived object.
class AnimObj {
public:
    AnimObj()
        : m_pFrameCtrl(nullptr),
          m_DefaultFrameCtrl{0.0f, 0.0f, 0.0f, 1.0f, PlayPolicy_Onetime, nullptr},
          m_pResult(nullptr),
          m_pBufferPtr(nullptr) {
        m_pFrameCtrl = &m_DefaultFrameCtrl;
    }
    virtual ~AnimObj() {}
    virtual void Reserved1() = 0;
    virtual void Calculate() = 0;

    // The frame controller in use: its own, or one shared with others.
    ::gfx::AnimFrameCtrl* m_pFrameCtrl;       // 0x08
    ::gfx::AnimFrameCtrl m_DefaultFrameCtrl;  // 0x10
    AnimContext m_Context;                    // 0x30
    LightAnimResult* m_pResult;               // 0x48
    // The work memory given to Build, freed by its owner (heap 3).
    void* m_pBufferPtr;  // 0x50
};
static_assert(sizeof(AnimObj) == 0x58, "AnimObj layout");
static_assert(offsetof(AnimObj, m_pBufferPtr) == 0x50, "AnimObj layout");

// The animations bound to a model: the bind table (per animated target, its index in the model in the
// low 15 bits; 0x7fff: not bound), a flags word (bit 0: bound). The derived objects follow
// with the resource and what they evaluate.
class ModelAnimObj : public AnimObj {
public:
    ModelAnimObj()
        : m_pBindTable(nullptr), m_Flag(0), pad_62(), m_BindCount(0), pad_66() {}
    ~ModelAnimObj() override {}
    virtual void Bind(const ResModel* pModel) = 0;      // slot 4
    virtual void Bind(const ModelObj* pModel) = 0;      // slot 5
    virtual void BindFast(const ResModel* pModel) = 0;  // slot 6
    virtual void ApplyTo(ModelObj* pModel) const = 0;   // slot 7

    const u32* m_pBindTable;  // 0x58
    u16 m_Flag;               // 0x60
    u8 pad_62[0x64 - 0x62];
    u16 m_BindCount;  // 0x64: the entries of m_pBindTable
    u8 pad_66[0x68 - 0x66];
};
static_assert(sizeof(ModelAnimObj) == 0x68, "ModelAnimObj layout");
static_assert(offsetof(ModelAnimObj, m_pBindTable) == 0x58, "ModelAnimObj layout");
static_assert(offsetof(ModelAnimObj, m_BindCount) == 0x64, "ModelAnimObj layout");

// A skeletal animation bound to a skeleton.
class SkeletalAnimObj : public ModelAnimObj {
public:
    enum BindFlag {
    };

    // What the object is made for, and the work memory it takes.
    struct InitializeArgument {
        InitializeArgument() {}
        // 0x71001f8e30
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }

        s32 m_MaxBoneCount = 0;  // 0x00
        s32 m_MaxBoneAnimCount = 0;  // 0x04
        s32 m_MaxCurveCount = -1;  // 0x08
        bool m_HasLoop = true;  // 0x0c
        bool m_IsBuilt = false; // 0x0d
        bool m_IsRetargeting = false;  // 0x0e
        size_t m_WorkMemorySize = 0;       // 0x10
        size_t m_WorkMemoryAlignment = 0;  // 0x18
        AnimMemoryBlock m_MemoryBlocks[4];  // 0x20
    };

    SkeletalAnimObj() : m_pRes(nullptr), pad_70() {}
    ~SkeletalAnimObj() override {}
    void Reserved1() override;
    void Calculate() override;
    void Bind(const ResModel* pModel) override;
    void Bind(const ModelObj* pModel) override;
    void BindFast(const ResModel* pModel) override;
    void ApplyTo(ModelObj* pModel) const override;
    // Writes the evaluated result into `skeleton` (0x71001f9574).
    void ApplyTo(SkeletonObj* skeleton) const;
    // Enables or disables binding of the bone subtree rooted at `boneIndex` (0x71001f9454).
    void SetBindFlag(const ResSkeleton* pSkeleton, int boneIndex, BindFlag flag);

    // Takes `pBuffer` as its work memory (0x71001f8f1c).
    bool Initialize(const InitializeArgument& arg, void* pBuffer, size_t bufferSize);
    // Plays `pRes` (0x71001f9040).
    void SetResource(const ResSkeletalAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }
    // Forgets the resource; the caller frees the buffer (inlined in main).
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    const ResSkeletalAnim* m_pRes;  // 0x68
    u8 pad_70[0x90 - 0x70];
};
static_assert(sizeof(SkeletalAnimObj) == 0x90, "");
static_assert(sizeof(SkeletalAnimObj::InitializeArgument) == 0xa0, "SkeletalAnimObj::InitializeArgument layout");
static_assert(offsetof(SkeletalAnimObj::InitializeArgument, m_MemoryBlocks) == 0x20,
              "SkeletalAnimObj::InitializeArgument layout");

// Blends several skeletal animations into one result (inlined in main; the blend and apply
// steps go through the member function tables s_pFuncBlend/s_pFuncApplyTo). 0x28 bytes (the
// owner allocates it within a 0x30-byte object).
class SkeletalAnimBlender final {
public:
    typedef void (SkeletalAnimBlender::*BlendFunc)(SkeletalAnimObj*, f32);
    typedef void (SkeletalAnimBlender::*ApplyToFunc)(SkeletonObj*) const;

    void ClearResult() {
        m_Flag |= 0xc;
        std::memset(m_pResultBuffer, 0, sizeof(u8) * 0x50 * m_BoneCount);
        Blend(nullptr, 1.0f);
    }
    void Blend(SkeletalAnimObj* anim, f32 weight) {
        m_Flag &= ~4;
        u32 resFlag = anim != nullptr ? anim->m_pRes->m_Flag
                                      : m_pSkeleton->GetResource()->GetFlag();
        u32 idx = ((resFlag >> 12) & 7) | (m_Flag & 2) | (m_pCallback != nullptr ? 4 : 0);
        (this->*s_pFuncBlend[idx])(anim, weight);
    }
    void ApplyTo(SkeletonObj* skeleton) const {
        (this->*s_pFuncApplyTo[(m_Flag & 3) | ((m_Flag >> 2) & 1)])(skeleton);
        m_Flag |= 4;
    }

    void* m_pResultBuffer;     // 0x00
    u16 m_MaxBoneCount;        // 0x08
    u16 m_BoneCount;           // 0x0a
    mutable u32 m_Flag;        // 0x0c
    void* m_pBufferPtr;        // 0x10: the work buffer, freed by the owner
    void* m_pCallback;         // 0x18
    SkeletonObj* m_pSkeleton;  // 0x20

    static const BlendFunc s_pFuncBlend[8];
    static const ApplyToFunc s_pFuncApplyTo[4];

private:
    // The steps the tables hold (src/unknown/7100370d0c.cpp): blend one animation into the
    // result by the rotation mode and slerp/callback bits, and write the result into the local
    // matrices.
    template <int Mode>
    void BlendImpl(SkeletalAnimObj* anim, f32 weight);
    template <int Mode>
    void ApplyToImpl(SkeletonObj* skeleton) const;
    template <int Mode>
    static void SlerpImpl(void* pResult, const void* pTarget, f32 weight);
};
static_assert(sizeof(SkeletalAnimBlender) == 0x28, "SkeletalAnimBlender layout");
static_assert(offsetof(SkeletalAnimBlender, m_pSkeleton) == 0x20, "SkeletalAnimBlender layout");

// A bone visibility animation.
class BoneVisibilityAnimObj : public ModelAnimObj {
public:
    // What the object is made for, and the work memory it takes.
    struct InitializeArgument {
        InitializeArgument() {}
        // 0x71001e8d24
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }

        s32 m_MaxBoneCount = 0;  // 0x00
        s32 m_MaxBoneAnimCount = 0;  // 0x04
        s32 m_MaxCurveCount = 0;  // 0x08
        bool m_HasLoop = true;  // 0x0c
        bool m_IsBuilt = false; // 0x0d
        size_t m_WorkMemorySize = 0;       // 0x10
        size_t m_WorkMemoryAlignment = 0;  // 0x18
        AnimMemoryBlock m_MemoryBlocks[3];  // 0x20
    };

    BoneVisibilityAnimObj() : m_pRes(nullptr), pad_70() {}
    ~BoneVisibilityAnimObj() override {}
    void Reserved1() override;
    void Calculate() override;
    void Bind(const ResModel* pModel) override;
    void Bind(const ModelObj* pModel) override;
    void BindFast(const ResModel* pModel) override;
    void ApplyTo(ModelObj* pModel) const override;

    // Takes `pBuffer` as its work memory (0x71001e8dec).
    bool Initialize(const InitializeArgument& arg, void* pBuffer, size_t bufferSize);
    // Plays `pRes` (0x71001e8ef4).
    void SetResource(const ResBoneVisibilityAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }
    // Forgets the resource; the caller frees the buffer (inlined in main).
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    const ResBoneVisibilityAnim* m_pRes;  // 0x68
    u8 pad_70[0x80 - 0x70];
};
static_assert(sizeof(BoneVisibilityAnimObj) == 0x80, "");
static_assert(sizeof(BoneVisibilityAnimObj::InitializeArgument) == 0x80,
              "BoneVisibilityAnimObj::InitializeArgument layout");
static_assert(offsetof(BoneVisibilityAnimObj::InitializeArgument, m_MemoryBlocks) == 0x20,
              "BoneVisibilityAnimObj::InitializeArgument layout");

// A material animation: shader parameters, texture patterns and visibility.
class MaterialAnimObj : public ModelAnimObj {
public:
    // What the object is made for, and the work memory it takes.
    struct InitializeArgument {
        InitializeArgument() {}
        // 0x71001e9588
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }

        s32 m_MaxMatCount = 0;  // 0x00
        s32 m_MaxMatAnimCount = 0;  // 0x04
        s32 m_MaxSubBindCount = 0;  // 0x08
        s32 m_MaxTextureCount = 0;  // 0x0c
        s32 m_MaxCurveCount = 0;  // 0x10
        bool m_HasLoop = true;  // 0x14
        bool m_IsBuilt = false; // 0x15
        size_t m_WorkMemorySize = 0;       // 0x18
        size_t m_WorkMemoryAlignment = 0;  // 0x20
        AnimMemoryBlock m_MemoryBlocks[6];  // 0x28
    };

    MaterialAnimObj() : m_pRes(nullptr), pad_70(), m_TextureCount(0), pad_84(), m_pTextureArray(nullptr), m_pDescriptorSlotArray(nullptr) {}
    ~MaterialAnimObj() override {}
    void Reserved1() override;
    void Calculate() override;
    void Bind(const ResModel* pModel) override;
    void Bind(const ModelObj* pModel) override;
    void BindFast(const ResModel* pModel) override;
    void ApplyTo(ModelObj* pModel) const override;

    // Takes `pBuffer` as its work memory (0x71001e96ac).
    bool Initialize(const InitializeArgument& arg, void* pBuffer, size_t bufferSize);
    // Plays `pRes` (0x71001e9824).
    void SetResource(const ResMaterialAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }
    // Forgets the resource; the caller frees the buffer (inlined in main).
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    const ResMaterialAnim* m_pRes;  // 0x68
    u8 pad_70[0x80 - 0x70];
    s32 m_TextureCount;  // 0x80
    u8 pad_84[0x90 - 0x84];
    const nn::gfx::TextureView** m_pTextureArray;     // 0x90
    nn::gfx::DescriptorSlot* m_pDescriptorSlotArray;  // 0x98
};
static_assert(sizeof(MaterialAnimObj) == 0xa0, "");
static_assert(sizeof(MaterialAnimObj::InitializeArgument) == 0xe8, "MaterialAnimObj::InitializeArgument layout");
static_assert(offsetof(MaterialAnimObj::InitializeArgument, m_HasLoop) == 0x14,
              "MaterialAnimObj::InitializeArgument layout");
static_assert(offsetof(MaterialAnimObj::InitializeArgument, m_MemoryBlocks) == 0x28,
              "MaterialAnimObj::InitializeArgument layout");

// A shape animation: the blend weights of the key shapes.
class ShapeAnimObj : public ModelAnimObj {
public:
    // What the object is made for, and the work memory it takes.
    struct InitializeArgument {
        InitializeArgument() {}
        // 0x71001f1d44
        void CalculateMemorySize();
        size_t GetWorkMemorySize() const { return m_WorkMemorySize; }

        s32 m_MaxShapeCount = 0;  // 0x00
        s32 m_MaxVertexShapeAnimCount = 0;  // 0x04
        s32 m_MaxKeyShapeAnimCount = 0;  // 0x08
        s32 m_MaxCurveCount = 0;  // 0x0c
        bool m_HasLoop = true;  // 0x10
        bool m_IsBuilt = false; // 0x11
        size_t m_WorkMemorySize = 0;       // 0x18
        size_t m_WorkMemoryAlignment = 0;  // 0x20
        AnimMemoryBlock m_MemoryBlocks[4];  // 0x28
    };

    ShapeAnimObj() : m_pRes(nullptr), pad_70() {}
    ~ShapeAnimObj() override {}
    void Reserved1() override;
    void Calculate() override;
    void Bind(const ResModel* pModel) override;
    void Bind(const ModelObj* pModel) override;
    void BindFast(const ResModel* pModel) override;
    void ApplyTo(ModelObj* pModel) const override;

    // Takes `pBuffer` as its work memory (0x71001f1e28).
    bool Initialize(const InitializeArgument& arg, void* pBuffer, size_t bufferSize);
    // Plays `pRes` (0x71001f1f74).
    void SetResource(const ResShapeAnim* pRes);
    bool HasResource() const { return m_pRes != nullptr; }
    // Forgets the resource; the caller frees the buffer (inlined in main).
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    const ResShapeAnim* m_pRes;  // 0x68
    u8 pad_70[0x88 - 0x70];
};
static_assert(sizeof(ShapeAnimObj) == 0x88, "");
static_assert(sizeof(ShapeAnimObj::InitializeArgument) == 0xa8, "ShapeAnimObj::InitializeArgument layout");
static_assert(offsetof(ShapeAnimObj::InitializeArgument, m_MemoryBlocks) == 0x28,
              "ShapeAnimObj::InitializeArgument layout");

}  // namespace g3d
}  // namespace nn
