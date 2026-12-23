#pragma once

// Parts of NintendoWare g3d's shader resources (statically linked into main). Only what game code
// uses is here.

#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_CommandBuffer.h"
#include "types.h"

namespace nn {
namespace g3d {

class ResMaterial;
class ResShaderProgram;
class ResShadingModel;

// Helpers that tie a material resource to the shading model that draws it.
class ShaderUtility {
public:
    // Gives each shader parameter of `material` its offset in the material uniform block of
    // `shadingModel` (-1 where the block has no such variable) and records the block size
    // (0x71001fda7c; the name is provisional).
    static void BindShaderParam(ResMaterial* material, const ResShadingModel* shadingModel);
};

// A static or dynamic option of a shading model.
class ResShaderOption {
public:
    // Writes the bits of choice `choiceIndex` into `key` (0x71001fd4e4).
    void WriteStaticKey(int* key, int choiceIndex) const;
    // The default choice of the option.
    int GetDefaultIndex() const { return m_DefaultIndex; }
    // The option's name and number of choices (inlined in main; the layout is not mapped).
    const char* GetName() const { return m_pName->chars; }
    int GetChoiceCount() const { return m_ChoiceCount; }

private:
    const util::BinString* m_pName;  // 0x00
    u8 m_Reserved08[0x18 - 0x08];
    u8 m_ChoiceCount;                // 0x18
    u8 m_DefaultIndex;               // 0x19
    u8 m_Reserved1a[0x28 - 0x1a];
};
static_assert(sizeof(ResShaderOption) == 0x28, "ResShaderOption layout");

// A vertex attribute of a shading model.
struct ResShaderAttr {
    s8 m_Index;     // 0x0
    s8 m_Location;  // 0x1: the shader's slot
};
static_assert(sizeof(ResShaderAttr) == 0x2, "ResShaderAttr layout");
static_assert(offsetof(ResShaderAttr, m_Location) == 0x1, "ResShaderAttr layout");

// A shading model of an archive (0x100 bytes): its options, programs and samplers.
class ResShadingModel {
public:
    int GetShaderProgramCount() const { return m_ShaderProgramCount; }
    ResShaderProgram* GetShaderProgram(int index);
    int GetSamplerCount() const { return m_SamplerCount; }
    int GetAttrCount() const { return m_AttrCount; }
    // The name of vertex attribute `attrIndex`, or null when the attributes have no names.
    const char* GetAttrName(int attrIndex) const {
        return m_pAttrDic != nullptr ? m_pAttrDic->GetKeyString(attrIndex) : nullptr;
    }
    const ResShaderAttr* GetAttrArray() const { return m_pAttrArray; }
    // The static option called `name`, or null (an SDK inline; main emits a copy at 0x71003680f4).
    const ResShaderOption* FindStaticOption(const char* name) const {
        if (m_pStaticOptionDic == nullptr) {
            return nullptr;
        }
        int index = m_pStaticOptionDic->FindIndex(name);
        if (index == -1) {
            return nullptr;
        }
        return GetStaticOption(index);
    }
    // The index of the program for static key `key`, negative when there is none (0x71001fd50c).
    int FindProgramIndex(const int* key) const;
    // The number of ints of a static key.
    int GetStaticKeyLength() const { return m_StaticKeyLength + m_DynamicKeyLength; }
    // The names of the static options (null when there are none).
    const ResDic* GetStaticOptionDic() const { return m_pStaticOptionDic; }
    int GetStaticOptionCount() const { return m_StaticOptionCount; }
    const ResShaderOption* GetStaticOption(int index) const { return &m_pStaticOptionArray[index]; }
    // The program used when none matches the key (negative: none).
    int GetDefaultProgramIndex() const { return m_DefaultProgramIndex; }
    const char* GetSamplerName(int samplerIndex) const { return m_pSamplerDic->GetKeyString(samplerIndex); }
    // The sampler ids of the shading model, or null.
    const ResDic* GetSamplerDic() const { return m_pSamplerDic; }

private:
    u8 m_Reserved00[0x08];
    const ResShaderOption* m_pStaticOptionArray;  // 0x08: 0x28 bytes each
    const ResDic* m_pStaticOptionDic;         // 0x10
    u8 m_Reserved18[0x28 - 0x18];
    const ResShaderAttr* m_pAttrArray;        // 0x28
    const ResDic* m_pAttrDic;                 // 0x30
    u8 m_Reserved38[0x40 - 0x38];
    const ResDic* m_pSamplerDic;              // 0x40
    u8 m_Reserved48[0x88 - 0x48];
    ResShaderProgram* m_pShaderProgramArray;  // 0x88
    u8 m_Reserved90[0xe0 - 0x90];
    s32 m_DefaultProgramIndex;                // 0xe0
    u16 m_StaticOptionCount;                  // 0xe4
    u8 m_ReservedE6[0xe8 - 0xe6];
    u16 m_ShaderProgramCount;                 // 0xe8
    u8 m_StaticKeyLength;                     // 0xea
    u8 m_DynamicKeyLength;                    // 0xeb
    u8 m_AttrCount;                           // 0xec
    u8 m_SamplerCount;                        // 0xed
    u8 m_ReservedEE[0x100 - 0xee];
};
static_assert(sizeof(ResShadingModel) == 0x100, "ResShadingModel layout");

// One program of a shading model: the shaders built for a set of option values.
class ResShaderProgram {
public:
    // The stages a program records a location for, in the order of its tables.
    enum Stage {
        Stage_Vertex = 0,
        Stage_Geometry = 1,
        Stage_Pixel = 2,
        Stage_Compute = 3,
        Stage_End = 6,
    };

    // The location of sampler `index` in stage `stage`, -1 when the stage does not sample it.
    int GetSamplerLocation(int index, Stage stage) const { return m_pSamplerTable[index * Stage_End + stage]; }

    // Makes the program's shaders the ones `commandBuffer` draws with (0x71001fd44c).
    void Load(nn::gfx::CommandBuffer* commandBuffer) const;
    // Makes the program's shaders ready on `device` (0x71001fd398).
    void Update(nn::gfx::Device* device);
    // The program's nn::gfx shader (0x71001fd49c).
    const void* GetShader() const;

private:
    const s32* m_pSamplerTable;  // 0x00: Stage_End locations per sampler
    u8 m_Reserved08[0x40 - 0x08];
};
static_assert(sizeof(ResShaderProgram) == 0x40, "ResShaderProgram layout");

// Programs are 0x40 bytes apart (Shader::selectProgram indexes the array with a shift by 6).
inline ResShaderProgram* ResShadingModel::GetShaderProgram(int index) { return &m_pShaderProgramArray[index]; }

// A shader archive (.bfsha): its shading models.
class ResShaderArchive {
public:
    // The shading model called `name`, or null (an SDK inline: a lookup in the dictionary at
    // 0x18).
    ResShadingModel* FindShadingModel(const char* name) const {
        if (m_pShadingModelDic == nullptr) {
            return nullptr;
        }
        int index = m_pShadingModelDic->FindIndex(name);
        if (index == -1) {
            return nullptr;
        }
        return &m_pShadingModelArray[index];
    }
    // The same, out of line in the game's code (0x710024fdc8).
    ResShadingModel* FindShadingModel(const char* name);
    // Sets the archive up on `device` (0x71001fd5f8): the memory pool and its offset (main passes
    // null and 0 in x2 and x3).
    void Setup(nn::gfx::Device* device, void* memoryPool, ptrdiff_t memoryPoolOffset);

    int GetShadingModelCount() const { return m_ShadingModelCount; }
    ResShadingModel* GetShadingModel(int index) { return &m_pShadingModelArray[index]; }
    void SetUserPtr(void* value) { m_pUserPtr = value; }

private:
    u8 m_Reserved00[0x10];
    ResShadingModel* m_pShadingModelArray;  // 0x10
    const ResDic* m_pShadingModelDic;       // 0x18
    void* m_pUserPtr;                       // 0x20
    u8 m_Reserved28[0x40 - 0x28];
    u16 m_ShadingModelCount;                // 0x40
};
static_assert(sizeof(ResShaderArchive) == 0x48, "ResShaderArchive layout");

// A shader file's header and its archive.
class ResShaderFile {
public:
    // The file at `ptr`, relocated (0x71001fd9e0).
    static ResShaderFile* ResCast(void* ptr);
    ResShaderArchive* GetResShaderArchive() { return m_pShaderArchive; }

private:
    u8 m_Reserved00[0x20];
    ResShaderArchive* m_pShaderArchive;  // 0x20
};
static_assert(sizeof(ResShaderFile) == 0x28, "ResShaderFile layout");

}  // namespace g3d
}  // namespace nn
