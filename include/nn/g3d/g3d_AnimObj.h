#pragma once

// Play policies of NintendoWare's g3d animation runtime (statically linked into main): what a
// frame controller does with a frame outside the animation's range.

#include "types.h"

namespace nn {
namespace g3d {

// Clamps the frame to [start, end] (0x71001e8b18).
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData);
// Wraps the frame into [start, end] (0x71001e8b2c).
f32 PlayPolicy_Loop(f32 frame, f32 start, f32 end, void* userData);

class ResSkeleton;
class SkeletonObj;

// A skeletal animation bound to a skeleton (only what gfx::anim::SkeletalBlend uses).
class SkeletalAnimObj {
public:
    enum BindFlag {
        BindFlag_Enabled = 0,
        BindFlag_Disabled = 1,
    };

    virtual ~SkeletalAnimObj() {}
    virtual void Reserved1();
    virtual void Reserved2();
    // Evaluates the animation at its frame (slot 3).
    virtual void Calculate();
    // Writes the evaluated result into `skeleton` (0x71001f9574).
    void ApplyTo(SkeletonObj* skeleton) const;
    // Enables or disables binding of the bone subtree rooted at `boneIndex` (0x71001f9454).
    void SetBindFlag(const ResSkeleton* pSkeleton, int boneIndex, BindFlag flag);

    bool HasResource() const { return m_pRes != nullptr; }
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    u8 pad_08[0x3c - 0x08];
    // Not traced: DefaultObj::calcAttachments takes a non-zero value for a pose still moving.
    s32 m_State;  // 0x3c
    u8 pad_40[0x50 - 0x40];
    void* m_pBufferPtr;  // 0x50
    const u32* m_pBindTable;  // 0x58
    u16 m_Flag;               // 0x60
    u8 pad_62[0x64 - 0x62];
    u16 m_BindCount;  // 0x64
    u8 pad_66[0x68 - 0x66];
    const void* m_pRes;  // 0x68 (the object is 0x70 bytes)
};

// Blends several skeletal animations into one result (inlined in main; the blend and apply
// steps go through the member function tables s_pFuncBlend/s_pFuncApplyTo). 0x28 bytes (the
// owner allocates it within a 0x30-byte object); only the work buffer is mapped.
class SkeletalAnimBlender {
public:
    typedef void (SkeletalAnimBlender::*ApplyToFunc)(SkeletonObj*) const;

    void ClearResult();
    void Blend(SkeletalAnimObj* anim, f32 weight);
    void ApplyTo(SkeletonObj* skeleton) const {
        (this->*s_pFuncApplyTo[(m_Flag & 3) | ((m_Flag >> 2) & 1)])(skeleton);
        m_Flag |= 4;
    }

    u8 pad_00[0x0c];
    mutable u32 m_Flag;  // 0x0c
    void* m_pBufferPtr;  // 0x10: the work buffer, freed by the owner
    u8 pad_18[0x28 - 0x18];

    static const ApplyToFunc s_pFuncApplyTo[4];
};

// The model animations other than skeletal ones, as gfx::anim::Anim holds them: the work buffer
// at 0x50 (freed by its owner), a flags word at 0x60 (bit 0: bound) and the resource at 0x68.
class ModelAnimObj {
public:
    virtual ~ModelAnimObj() {}
    virtual void Reserved1();
    virtual void Calculate();  // slot 3 (+0x18)

    bool HasResource() const { return m_pRes != nullptr; }
    // Forgets the resource; the caller frees the buffer.
    void ResetResource() {
        m_pRes = nullptr;
        m_Flag &= ~1;
    }

    u8 pad_08[0x50 - 0x08];
    void* m_pBufferPtr;  // 0x50
    // The bind table: per animated target, its index in the model (low 15 bits; 0x7fff: not
    // bound).
    const u32* m_pBindTable;  // 0x58
    u16 m_Flag;          // 0x60
    u8 pad_62[0x64 - 0x62];
    u16 m_BindCount;  // 0x64: the entries of m_pBindTable
    u8 pad_66[0x68 - 0x66];
    const void* m_pRes;  // 0x68
};

// The material animations (shader parameter, texture pattern and visibility; 0x68 bytes): the
// buffer at 0x50 and the resource at 0x60.
class MaterialAnimObj {
public:
    virtual ~MaterialAnimObj() {}
    virtual void Reserved1();
    virtual void Calculate();  // slot 3 (+0x18)

    bool HasResource() const { return m_pRes != nullptr; }

    u8 pad_08[0x50 - 0x08];
    void* m_pBufferPtr;  // 0x50
    u8 pad_58[0x60 - 0x58];
    const void* m_pRes;  // 0x60
};

}  // namespace g3d
}  // namespace nn
