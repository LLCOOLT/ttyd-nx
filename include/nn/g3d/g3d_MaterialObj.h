#pragma once

// Parts of NintendoWare g3d's material runtime (statically linked into main): a material's
// resource, its shader parameters, and the material object that holds their values. Only what
// game code uses is here; the offsets are read off the inlined accessors.

#include "nn/g3d/g3d_SkeletonObj.h"
#include "types.h"

namespace nn {
namespace g3d {

// A shader parameter of a material resource (0x20 bytes).
class ResShaderParam {
public:
    // Where the parameter sits in the material's source parameter block.
    int GetSrcOffset() const { return m_SrcOffset; }
    // Where it sits in the uniform block; negative when the shader does not use it.
    int GetOffset() const { return m_Offset; }
    // The parameter whose converted value depends on this one.
    int GetDependedIndex() const { return m_DependedIndex; }

private:
    u8 pad_0[0x12];
    u16 m_SrcOffset;      // 0x12
    s32 m_Offset;         // 0x14
    u16 m_DependedIndex;  // 0x18
    u8 pad_1a[0x20 - 0x1a];
};

// A material resource (0xa8 bytes).
class ResMaterial {
public:
    const char* GetName() const { return m_pName->chars; }
    const ResShaderParam* GetShaderParam(int paramIndex) const { return &m_pShaderParamArray[paramIndex]; }
    // The names of the shader parameters, or null.
    const ResDic* GetShaderParamDic() const { return m_pShaderParamDic; }

private:
    u8 pad_0[0x8];
    const nn::util::BinString* m_pName;  // 0x8
    u8 pad_10[0x50 - 0x10];
    ResShaderParam* m_pShaderParamArray;  // 0x50
    const ResDic* m_pShaderParamDic;       // 0x58
    u8 pad_60[0xa8 - 0x60];
};

// A material instance of a model (0x80 bytes).
class MaterialObj {
public:
    // The index of the shader parameter called `name`, or -1 (0x710026cb58).
    int FindShaderParamIndex(const char* name) const;

    const ResMaterial* GetResource() const { return m_pRes; }

    // The value of a shader parameter, to be written; marks it (and the parameter that depends on
    // it) for conversion.
    void* EditShaderParam(int paramIndex) {
        const ResShaderParam* pParam = m_pRes->GetShaderParam(paramIndex);
        if (pParam->GetOffset() >= 0) {
            SetDirtyFlag(paramIndex);
        }
        int dependedIndex = pParam->GetDependedIndex();
        if (m_pRes->GetShaderParam(dependedIndex)->GetOffset() >= 0) {
            SetDirtyFlag(dependedIndex);
        }
        return static_cast<u8*>(m_pSrcParam) + pParam->GetSrcOffset();
    }

private:
    static const u8 BLOCK_DIRTY = 0x1;

    void SetDirtyFlag(int paramIndex) {
        m_pDirtyFlagArray[static_cast<u32>(paramIndex) >> 5] |= 1 << (paramIndex & 0x1f);
        m_Flag |= BLOCK_DIRTY;
    }

    ResMaterial* m_pRes;  // 0x0
    u8 pad_8[0x10 - 0x8];
    u32* m_pDirtyFlagArray;  // 0x10
    u8 pad_18[0x2c - 0x18];
    u8 m_Flag;  // 0x2c
    u8 pad_2d[0x48 - 0x2d];
    void* m_pSrcParam;  // 0x48
    u8 pad_50[0x80 - 0x50];
};

// The shader a material resource is drawn with: its shader archive, its shading model and the
// values of its static options (0x48 bytes).
class ResShaderAssign {
public:
    const char* GetShaderArchiveName() const { return m_pShaderArchiveName->chars; }
    const char* GetShadingModelName() const { return m_pShadingModelName->chars; }
    int GetShaderOptionCount() const { return m_ShaderOptionCount; }
    // The value of option `optionIndex`, as a string.
    const char* GetShaderOptionValue(int optionIndex) const { return m_pShaderOptionArray[optionIndex]->chars; }
    // The name of option `optionIndex`, or null when the options have no names.
    const char* GetShaderOptionName(int optionIndex) const {
        return m_pShaderOptionDic != nullptr ? m_pShaderOptionDic->GetKeyString(optionIndex) : nullptr;
    }

private:
    const nn::util::BinString* m_pShaderArchiveName;  // 0x0
    const nn::util::BinString* m_pShadingModelName;   // 0x8
    u8 pad_10[0x30 - 0x10];
    const nn::util::BinString* const* m_pShaderOptionArray;  // 0x30
    const ResDic* m_pShaderOptionDic;                         // 0x38
    u8 pad_40[0x46 - 0x40];
    u16 m_ShaderOptionCount;  // 0x46
};

}  // namespace g3d
}  // namespace nn
