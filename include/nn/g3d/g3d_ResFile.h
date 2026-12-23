#pragma once

// nn::g3d::ResFile from NintendoWare g3d (statically linked into main): a model resource file.
// Only what the game reads is laid out; the names follow the runtime's API.

#include "nn/g3d/g3d_ResSceneAnim.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Texture.h"
#include "types.h"

namespace nn {
namespace g3d {

class ResModel;

// What a PreBind found: the flags of the bound and unbound targets.
class BindResult {
    u32 m_Flags;
};

// The animations of a file: PreBind binds one to a model's resource (its skeleton) ahead of the
// animation objects (unnamed nnSdk rows; the sizes are the file arrays' strides).
class ResSkeletalAnim {
public:
    BindResult PreBind(const ResSkeleton* pSkeleton);  // 0x71001f14cc

    u8 pad_00[0x4];
    u32 m_Flag;  // 0x04: bit 0 as ResLightAnim's, bits 12-14 the rotation mode
    u8 pad_08[0x44 - 0x8];
    s32 m_CurveCount;  // 0x44
    u8 pad_48[0x4c - 0x48];
    u16 m_BoneAnimCount;  // 0x4c
    u8 pad_4e[0x50 - 0x4e];
};
static_assert(sizeof(ResSkeletalAnim) == 0x50, "ResSkeletalAnim layout");
static_assert(offsetof(ResSkeletalAnim, m_BoneAnimCount) == 0x4c, "ResSkeletalAnim layout");
class ResBoneVisibilityAnim {
public:
    BindResult PreBind(const ResModel* pModel);  // 0x71001ed894

    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: as ResLightAnim's
    u8 pad_05[0x58 - 0x5];
    u16 m_BoneAnimCount;  // 0x58
    u16 m_CurveCount;  // 0x5a
    u8 pad_5c[0x60 - 0x5c];
};
static_assert(sizeof(ResBoneVisibilityAnim) == 0x60, "ResBoneVisibilityAnim layout");
static_assert(offsetof(ResBoneVisibilityAnim, m_CurveCount) == 0x5a, "ResBoneVisibilityAnim layout");
class ResMaterialAnim {
public:
    // The names of the textures its patterns use.
    const char* GetTextureName(int index) const { return m_ppTextureNames[index]->chars; }
    BindResult PreBind(const ResModel* pModel);  // 0x71001ef31c

    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: as ResLightAnim's
    u8 pad_05[0x38 - 0x5];
    const nn::util::BinString* const* m_ppTextureNames;  // 0x38
    u8 pad_40[0x62 - 0x40];
    u16 m_PerMaterialAnimCount;  // 0x62
    u16 m_CurveCount;  // 0x64
    u16 m_ShaderParamAnimCount;  // 0x66
    u16 m_TexturePatternAnimCount;  // 0x68
    u8 pad_6a[0x6c - 0x6a];
    u16 m_TextureCount;  // 0x6c
    u8 pad_6e[0x70 - 0x6e];
};
static_assert(sizeof(ResMaterialAnim) == 0x70, "ResMaterialAnim layout");
static_assert(offsetof(ResMaterialAnim, m_TextureCount) == 0x6c, "ResMaterialAnim layout");
class ResShapeAnim {
public:
    BindResult PreBind(const ResModel* pModel);  // 0x71001f0e48

    u8 pad_00[0x4];
    u8 m_Flag;  // 0x04: as ResLightAnim's
    u8 pad_05[0x4a - 0x5];
    u16 m_VertexShapeAnimCount;  // 0x4a
    u16 m_KeyShapeAnimCount;  // 0x4c
    u16 m_CurveCount;  // 0x4e
};
static_assert(sizeof(ResShapeAnim) == 0x50, "ResShapeAnim layout");
static_assert(offsetof(ResShapeAnim, m_CurveCount) == 0x4e, "ResShapeAnim layout");

// A texture a material samples: its view and descriptor slot.
struct TextureRef {
    const nn::gfx::TextureView* pTextureView;  // 0x00
    nn::gfx::DescriptorSlot descriptorSlot;    // 0x08
};
static_assert(sizeof(TextureRef) == 0x10, "TextureRef layout");
static_assert(offsetof(TextureRef, descriptorSlot) == 0x8, "TextureRef layout");

// What ResFile::BindTexture asks for each texture name.
typedef TextureRef (*TextureBindCallback)(const char* name, void* pUserData);

// A file embedded in a model file (a .bntx, for one).
struct ResExternalFile {
    void* pData;  // 0x00
    u32 size;     // 0x08
    u8 pad_0c[0x10 - 0x0c];
};
static_assert(sizeof(ResExternalFile) == 0x10, "ResExternalFile layout");
static_assert(offsetof(ResExternalFile, size) == 0x8, "ResExternalFile layout");

class ResFile {
public:
    // The embedded file called `name`, or null (0x71002508c4; out of line in the game's code).
    ResExternalFile* FindExternalFile(const char* name);
    // Binds the materials' textures to what `callback` returns for their names (0x71001eda50).
    void BindTexture(TextureBindCallback callback, void* pUserData);
    // Kept for the game: the language texture file of the model file.
    void SetUserPtr(void* ptr) { m_pUserPtr = ptr; }
    void* GetUserPtr() const { return m_pUserPtr; }

    // The file in `ptr`, relocated on first use (0x71001eda14).
    static ResFile* ResCast(void* ptr);

    // Set-up and clean-up with the device (0x71001edb88, 0x71001edb0c), and the release of the
    // textures and of the memory pool (0x71001edcbc, 0x71001edd44).
    void Setup(void* device);
    void Cleanup(void* device);
    void ReleaseTexture();
    void ReleaseMemoryPool();

    // An external file of the archive: its data and size.
    struct ExternalFile {
        u8* data;
        u64 size;
    };
    // The external files and their names (counts at 0xec), and the model count (0xdc).
    u16 GetExternalFileCount() const { return m_ExternalFileCount; }
    u16 GetModelCount() const { return m_ModelCount; }
    ExternalFile* GetExternalFile(s32 index) const { return &m_pExternalFiles[index]; }
    const ResDic* GetExternalFileDic() const { return m_pExternalFileDic; }
    const char* GetExternalFileName(s32 index) const {
        return m_pExternalFileDic != nullptr ? m_pExternalFileDic->GetKeyString(index) : nullptr;
    }

    // The file's name (its characters follow a 16-bit length).
    const char* GetName() const { return m_pName->chars; }
    // The names of the models, or null.
    const ResDic* GetModelDic() const { return m_pModelDic; }

private:
    u8 pad_00[0x20];
    const nn::util::BinString* m_pName;  // 0x20
    void* m_pModelArray;       // 0x28

public:
    // The models, or null.
    void* GetModelArray() const { return m_pModelArray; }

private:
    const ResDic* m_pModelDic;  // 0x30
    u8 pad_38[0x58 - 0x38];

public:
    // The animations of each kind and the dictionaries of their names, with the counts at
    // 0xe2-0xea (gfx::AnimTable reads them). The skeletal animations are 0x50 bytes each;
    // only their user data (0x38) is read.
    // One user data entry (0x40 bytes): `count` values at `pData`.
    struct ResUserData {
        u8 pad_00[0x08];
        const void* pData;  // 0x08
        s32 count;          // 0x10
        u8 pad_14[0x40 - 0x14];
    };
    struct ResAnim {
        u8 pad_00[0x30];
        const ResUserData* pUserData;  // 0x30
        const ResDic* pUserDataDic;  // 0x38
        u8 pad_40[0x50 - 0x40];
    };
    const ResAnim* GetSkeletalAnimArray() const { return m_pSkeletalAnimArray; }
    ResSkeletalAnim* GetSkeletalAnim(int index) {
        return reinterpret_cast<ResSkeletalAnim*>(const_cast<ResAnim*>(&m_pSkeletalAnimArray[index]));
    }
    ResBoneVisibilityAnim* GetBoneVisibilityAnim(int index) { return &m_pBoneVisibilityAnimArray[index]; }
    ResMaterialAnim* GetMaterialAnim(int index) { return &m_pMaterialAnimArray[index]; }
    ResShapeAnim* GetShapeAnim(int index) { return &m_pShapeAnimArray[index]; }
    const ResDic* GetSkeletalAnimDic() const { return m_pSkeletalAnimDic; }
    const ResDic* GetMaterialAnimDic() const { return m_pMaterialAnimDic; }
    const ResDic* GetBoneVisibilityAnimDic() const { return m_pBoneVisibilityAnimDic; }
    const ResDic* GetShapeAnimDic() const { return m_pShapeAnimDic; }
    const ResDic* GetSceneAnimDic() const { return m_pSceneAnimDic; }
    int GetSkeletalAnimCount() const { return m_SkeletalAnimCount; }
    int GetMaterialAnimCount() const { return m_MaterialAnimCount; }
    int GetBoneVisibilityAnimCount() const { return m_BoneVisibilityAnimCount; }
    int GetShapeAnimCount() const { return m_ShapeAnimCount; }

    // The scene animations (a light archive's light settings) and their count.
    const ResSceneAnim* GetSceneAnim(int index) const { return &m_pSceneAnimArray[index]; }
    // The scene animation called `name`, or null (inlined: the dictionary search). No test of the
    // array here: the caller's null test becomes it, and the index is computed before that test
    // (main's `sbfx`/`madd`; with the test inside, the index joins the multiply as an `smaddl`).
    const ResSceneAnim* FindSceneAnim(const char* name) const {
        if (m_pSceneAnimDic == nullptr) {
            return nullptr;
        }
        int index = m_pSceneAnimDic->FindIndex(name);
        if (index == -1) {
            return nullptr;
        }
        return GetSceneAnim(index);
    }
    int GetSceneAnimCount() const { return m_SceneAnimCount; }

private:
    const ResAnim* m_pSkeletalAnimArray;         // 0x58
    const ResDic* m_pSkeletalAnimDic;            // 0x60
    ResMaterialAnim* m_pMaterialAnimArray;       // 0x68
    const ResDic* m_pMaterialAnimDic;            // 0x70
    ResBoneVisibilityAnim* m_pBoneVisibilityAnimArray;  // 0x78
    const ResDic* m_pBoneVisibilityAnimDic;      // 0x80
    ResShapeAnim* m_pShapeAnimArray;             // 0x88
    const ResDic* m_pShapeAnimDic;               // 0x90
    const ResSceneAnim* m_pSceneAnimArray;       // 0x98
    const ResDic* m_pSceneAnimDic;               // 0xa0
    u8 pad_a8[0xb8 - 0xa8];
    // FIXME: one array read through two views (ExternalFile and ResExternalFile have the same
    // layout).
    union {
        ExternalFile* m_pExternalFiles;          // 0xb8
        ResExternalFile* m_pExternalFileArray;   // 0xb8
    };
    const ResDic* m_pExternalFileDic;            // 0xc0
    void* m_pUserPtr;                            // 0xc8
    u8 pad_d0[0xdc - 0xd0];
    u16 m_ModelCount;                            // 0xdc
    u8 pad_de[0xe2 - 0xde];
    u16 m_SkeletalAnimCount;                     // 0xe2
    u16 m_MaterialAnimCount;                     // 0xe4
    u16 m_BoneVisibilityAnimCount;               // 0xe6
    u16 m_ShapeAnimCount;                        // 0xe8
    u16 m_SceneAnimCount;                        // 0xea
    u16 m_ExternalFileCount;                     // 0xec
};
static_assert(sizeof(ResFile) == 0xf0, "ResFile layout");
static_assert(sizeof(ResFile::ResUserData) == 0x40, "ResFile::ResUserData layout");
static_assert(offsetof(ResFile::ResUserData, count) == 0x10, "ResFile::ResUserData layout");
static_assert(sizeof(ResFile::ResAnim) == 0x50, "ResFile::ResAnim layout");
static_assert(offsetof(ResFile::ResAnim, pUserDataDic) == 0x38, "ResFile::ResAnim layout");

}  // namespace g3d
}  // namespace nn
