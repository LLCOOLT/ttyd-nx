#pragma once

// Parts of NintendoWare g3d's material runtime (linked into the game): a material's resource, its shader
// parameters, and the material object that holds their values. Only what game code uses is here; the
// offsets are read off the inlined accessors.

#include <cstring>

#include "nn/g3d/g3d_ResFile.h"
#include "nn/g3d/g3d_ResUserData.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace nn {
namespace g3d {

/** A shader parameter of a material resource (0x20 bytes). */
class ResShaderParam {
public:
    /** Where the parameter sits in the material's source parameter block. */
    int GetSrcOffset() const { return m_SrcOffset; }
    /** Where it sits in the uniform block; negative when the shader does not use it. */
    int GetOffset() const { return m_Offset; }
    /** The parameter whose converted value depends on this one. */
    int GetDependedIndex() const { return m_DependedIndex; }

private:
    u8 pad_0[0x12];
    u16 m_SrcOffset;      // 0x12
    s32 m_Offset;         // 0x14
    u16 m_DependedIndex;  // 0x18
    u8 pad_1a[0x20 - 0x1a];
};
static_assert(sizeof(ResShaderParam) == 0x20, "ResShaderParam layout");

// TextureRef (a texture view and its descriptor slot) is in nn/g3d/g3d_ResFile.h.

// ResUserData is in nn/g3d/g3d_ResUserData.h.

/** A render info of a material resource (0x18 bytes): a named array of values. */
class ResRenderInfo {
public:
    enum Type {
        Type_Int = 0,
        Type_Float = 1,
        Type_String = 2,
    };

    int GetArrayLength() const { return m_ArrayLength; }
    Type GetType() const { return static_cast<Type>(m_Type); }
    const s32* GetInt() const { return static_cast<const s32*>(m_pData); }
    const float* GetFloat() const { return static_cast<const float*>(m_pData); }
    /** String `index` of a string render info. */
    const char* GetString(int index) const {
        return static_cast<const nn::util::BinString* const*>(m_pData)[index]->chars;
    }

private:
    u8 pad_0[0x8];
    const void* m_pData;  // 0x08
    u16 m_ArrayLength;    // 0x10
    u8 m_Type;            // 0x12
    u8 pad_13[0x18 - 0x13];
};
static_assert(sizeof(ResRenderInfo) == 0x18, "ResRenderInfo size");

/** A material resource (0xa8 bytes). */
class ResMaterial {
public:
    /** The render info called `name`, or null. */
    const ResRenderInfo* FindRenderInfo(const char* name) const;
    /** The user data called `name`, or null. */
    const ResUserData* FindUserData(const char* name) const;
    /**
     * The same lookup written out: main inlines it at some of its callers, with a check of the data array
     * (name invented).
     */
    const ResUserData* FindUserDataInline(const char* name) const {
        if (m_pUserDataDic == nullptr) {
            return nullptr;
        }
        int index = m_pUserDataDic->FindIndex(name);
        return index != -1 && m_pUserDataArray != nullptr ? &m_pUserDataArray[index] : nullptr;
    }

    const char* GetName() const { return m_pName->chars; }
    /** The names of the render infos, or null. */
    const ResDic* GetRenderInfoDic() const { return m_pRenderInfoDic; }
    const ResRenderInfo* GetRenderInfo(int index) const { return &m_pRenderInfoArray[index]; }
    const ResShaderParam* GetShaderParam(int paramIndex) const { return &m_pShaderParamArray[paramIndex]; }
    /** The names of the shader parameters, or null. */
    const ResDic* GetShaderParamDic() const { return m_pShaderParamDic; }
    int GetTextureCount() const { return m_TextureCount; }
    const class ResShaderAssign* GetShaderAssign() const { return m_pShaderAssign; }
    /** The name of texture `textureIndex` of the material. */
    const char* GetTextureName(int textureIndex) const { return m_pTextureNameArray[textureIndex]->chars; }
    /** The texture `textureIndex` of the material. */
    TextureRef GetTexture(int textureIndex) const {
        TextureRef ref;
        ref.pTextureView = m_pTextureArray[textureIndex];
        ref.descriptorSlot = m_pTextureSlotArray[textureIndex];
        return ref;
    }
    int GetSamplerCount() const { return m_SamplerCount; }
    /** The name of sampler `samplerIndex` of the material. */
    const char* GetSamplerName(int samplerIndex) const { return m_pSamplerDic->GetKeyString(samplerIndex); }
    /** The descriptor slot of sampler `samplerIndex` (registered by the model's setup). */
    const nn::gfx::DescriptorSlot& GetSamplerSlot(int samplerIndex) const { return m_pSamplerSlotArray[samplerIndex]; }
    /** The names of the samplers, or null. */
    const ResDic* GetSamplerDic() const { return m_pSamplerDic; }
    /** The samplers (made by the model's setup), or null. */
    const nn::gfx::Sampler* GetSamplerArray() const { return m_pSamplerArray; }
    /**
     * The descriptor slots of the samplers, which the model's setup fills in (the resource is
     * otherwise read-only).
     */
    nn::gfx::DescriptorSlot* GetSamplerSlotArray() const { return m_pSamplerSlotArray; }
    /** The index of the sampler called `name`, or -1. */
    int FindSamplerIndex(const char* name) const {
        return m_pSamplerDic != nullptr ? m_pSamplerDic->FindIndex(name) : -1;
    }
    bool IsVisible() const { return (m_Flag & 1) != 0; }

private:
    u8 pad_0[0x4];
    u32 m_Flag;  // 0x4
    const nn::util::BinString* m_pName;  // 0x8
    const ResRenderInfo* m_pRenderInfoArray;  // 0x10
    const ResDic* m_pRenderInfoDic;            // 0x18
    const class ResShaderAssign* m_pShaderAssign;  // 0x20
    const nn::gfx::TextureView* const* m_pTextureArray;  // 0x28
    const nn::util::BinString* const* m_pTextureNameArray;  // 0x30
    const nn::gfx::Sampler* m_pSamplerArray;  // 0x38
    u8 pad_40[0x48 - 0x40];
    const ResDic* m_pSamplerDic;           // 0x48
    ResShaderParam* m_pShaderParamArray;  // 0x50
    const ResDic* m_pShaderParamDic;       // 0x58
    const void* m_pSrcParam;              // 0x60
    const ResUserData* m_pUserDataArray;  // 0x68
    const ResDic* m_pUserDataDic;         // 0x70
    u8 pad_78[0x88 - 0x78];
    nn::gfx::DescriptorSlot* m_pSamplerSlotArray;  // 0x88
    nn::gfx::DescriptorSlot* m_pTextureSlotArray;  // 0x90
    u8 pad_98[0x9c - 0x98];
    u8 m_SamplerCount;  // 0x9c
    u8 m_TextureCount;  // 0x9d
    u8 pad_9e[0xa2 - 0x9e];
    u16 m_SrcParamSize;  // 0xa2
    u8 pad_a4[0xa8 - 0xa4];

public:
    const void* GetSrcParam() const { return m_pSrcParam; }
    size_t GetSrcParamSize() const { return m_SrcParamSize; }
};
static_assert(sizeof(ResMaterial) == 0xa8, "ResMaterial layout");

/** A material instance of a model (0x80 bytes). */
class MaterialObj {
public:
    /** The index of the shader parameter called `name`, or -1. */
    int FindShaderParamIndex(const char* name) const;

    /** Binds `textureRef` as texture `textureIndex`; the texture callback hears of a change. */
    void SetTexture(int textureIndex, const TextureRef& textureRef) {
        const nn::gfx::TextureView* oldView = m_pTextureArray[textureIndex];
        nn::gfx::DescriptorSlot oldSlot = m_pTextureSlotArray[textureIndex];
        m_pTextureArray[textureIndex] = textureRef.pTextureView;
        nn::gfx::DescriptorSlot newSlot = textureRef.descriptorSlot;
        m_pTextureSlotArray[textureIndex] = newSlot;
        if (m_pTextureChangeCallback != nullptr &&
            (oldView != textureRef.pTextureView ||
             std::memcmp(&oldSlot, &m_pTextureSlotArray[textureIndex], sizeof(nn::gfx::DescriptorSlot)) != 0)) {
            m_pTextureChangeCallback(this, textureIndex);
        }
    }

    /** The texture bound as texture `textureIndex`. */
    TextureRef GetTexture(int textureIndex) const {
        TextureRef textureRef;
        textureRef.pTextureView = m_pTextureArray[textureIndex];
        textureRef.descriptorSlot = m_pTextureSlotArray[textureIndex];
        return textureRef;
    }

    const ResMaterial* GetResource() const { return m_pRes; }

    /**
     * The value of a shader parameter, to be written; marks it (and the parameter that depends on
     * it) for conversion.
     */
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

    /** The value of a shader parameter, read only. */
    const void* GetShaderParam(int paramIndex) const {
        return static_cast<const u8*>(m_pSrcParam) + m_pRes->GetShaderParam(paramIndex)->GetSrcOffset();
    }
    void* GetSrcParam() { return m_pSrcParam; }
    void ClearDirtyFlag();
    void UpdateSrcParamPtr();

    /** The material's uniform block for buffer `bufferIndex`, when it has one. */
    bool IsBlockBufferValid() const { return (m_BlockFlag & BLOCK_BUFFER_VALID) != 0; }
    const nn::gfx::Buffer* GetMaterialBlockArray() const { return m_pMaterialBlockArray; }
    const nn::gfx::Buffer* GetMaterialBlock(int bufferIndex) const { return &m_pMaterialBlockArray[bufferIndex]; }
    size_t GetMaterialBlockSize() const { return m_MaterialBlockSize; }
    void SetUserPtr(void* pUserPtr) { m_pUserPtr = pUserPtr; }
    void* GetUserPtr() const { return m_pUserPtr; }
    void SetTextureChangeCallback(void (*pCallback)(MaterialObj* material, int textureIndex)) {
        m_pTextureChangeCallback = pCallback;
    }
    // The alignment of the uniform blocks (0x71001eace4).
    size_t GetBlockBufferAlignment(nn::gfx::Device* device) const;

private:
    static const u8 BLOCK_DIRTY = 0x1;
    static const u16 BLOCK_BUFFER_VALID = 0x1;

    void SetDirtyFlag(int paramIndex) {
        m_pDirtyFlagArray[paramIndex >> 5] |= 1 << (paramIndex & 0x1f);
        m_Flag |= BLOCK_DIRTY;
    }

    ResMaterial* m_pRes;  // 0x0
    u16 m_BlockFlag;      // 0x8
    u8 pad_a[0x10 - 0xa];
    u32* m_pDirtyFlagArray;  // 0x10
    u8 pad_18[0x20 - 0x18];
    // The material's shader assignment (gfx::TessellationComponent::setup reads the archive,
    // the shading model and the options through it).
    const class ResShaderAssign* m_pShaderAssign;  // 0x20
    u8 pad_28[0x2c - 0x28];
    u8 m_Flag;  // 0x2c
    u8 pad_2d[0x40 - 0x2d];
    nn::gfx::Buffer* m_pMaterialBlockArray;  // 0x40: one per buffer
    void* m_pSrcParam;  // 0x48
    const nn::gfx::TextureView** m_pTextureArray;     // 0x50
    nn::gfx::DescriptorSlot* m_pTextureSlotArray;     // 0x58
    size_t m_MaterialBlockSize;  // 0x60
    void* m_pUserPtr;  // 0x68
    u8 pad_70[0x78 - 0x70];
    // Called when a texture binding changes.
    void (*m_pTextureChangeCallback)(MaterialObj* material, int textureIndex);  // 0x78
};
static_assert(sizeof(MaterialObj) == 0x80, "MaterialObj size");

/**
 * The shader a material resource is drawn with: its shader archive, its shading model and the
 * values of its static options (0x48 bytes).
 */
class ResShaderAssign {
public:
    const char* GetShaderArchiveName() const { return m_pShaderArchiveName->chars; }
    const char* GetShadingModelName() const { return m_pShadingModelName->chars; }
    int GetShaderOptionCount() const { return m_ShaderOptionCount; }
    /** The value of the option called `name`, or null. */
    const char* FindShaderOption(const char* name) const;
    /** The value of option `optionIndex`, as a string. */
    const char* GetShaderOptionValue(int optionIndex) const { return m_pShaderOptionArray[optionIndex]->chars; }
    /** The name of option `optionIndex`, or null when the options have no names. */
    const char* GetShaderOptionName(int optionIndex) const {
        return m_pShaderOptionDic != nullptr ? m_pShaderOptionDic->GetKeyString(optionIndex) : nullptr;
    }
    /** The name of the vertex attribute assigned to the shading model's attribute `id`, or null. */
    const char* FindAttrAssign(const char* id) const {
        if (m_pAttrAssignDic == nullptr) {
            return nullptr;
        }
        int index = m_pAttrAssignDic->FindIndex(std::string_view(id, id != nullptr ? std::strlen(id) : 0));
        return index != -1 && m_pAttrAssignArray != nullptr ? m_pAttrAssignArray[index]->chars : nullptr;
    }
    /** The name of the material sampler assigned to the shading model's sampler `id`, or null. */
    const char* FindSamplerAssign(const char* id) const {
        if (m_pSamplerAssignDic == nullptr) {
            return nullptr;
        }
        int index = m_pSamplerAssignDic->FindIndex(id);
        return index != -1 ? m_pSamplerAssignArray[index]->chars : nullptr;
    }

private:
    const nn::util::BinString* m_pShaderArchiveName;  // 0x0
    const nn::util::BinString* m_pShadingModelName;   // 0x8
    // The vertex attribute names, keyed by the shading model's attribute ids.
    const nn::util::BinString* const* m_pAttrAssignArray;  // 0x10
    const ResDic* m_pAttrAssignDic;                         // 0x18
    // The material sampler names, keyed by the shading model's sampler ids.
    const nn::util::BinString* const* m_pSamplerAssignArray;  // 0x20
    const ResDic* m_pSamplerAssignDic;                         // 0x28
    const nn::util::BinString* const* m_pShaderOptionArray;  // 0x30
    const ResDic* m_pShaderOptionDic;                         // 0x38
    u8 pad_40[0x46 - 0x40];
    u16 m_ShaderOptionCount;  // 0x46
};
static_assert(sizeof(ResShaderAssign) == 0x48, "ResShaderAssign layout");

}  // namespace g3d
}  // namespace nn
